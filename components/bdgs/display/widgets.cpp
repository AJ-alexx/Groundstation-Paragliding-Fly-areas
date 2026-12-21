#include "widgets.h"
#include "maps.h"
#include "dhv.h"
#include "station_widget.h"

#include <algorithm>
#include <new>
#include <string>
#include <string.h>
#include <time.h>
#include "bd_state.h"
#include "bd_net.h"
#include "ota_gs.h"
#include "widget_svg.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

extern const uint8_t regularStart[] asm("_binary_FlatWidgetSans_Regular_ttf_start");
extern const uint8_t regularEnd[] asm("_binary_FlatWidgetSans_Regular_ttf_end");
extern const uint8_t boldStart[] asm("_binary_FlatWidgetSans_Bold_ttf_start");
extern const uint8_t boldEnd[] asm("_binary_FlatWidgetSans_Bold_ttf_end");

namespace {
struct CachedWidget {
  flat::WidgetConfig key;
  int64_t measurementTime = 0;
  uint8_t* pixels = nullptr;
  uint32_t receivedMs = 0, attemptedMs = 0, retryMs = 0;
  bool attempted = false, loading = false;
  bool refresh = false;  // asked to fetch again now, not started yet
  bool refreshSucceeded = false;
  uint32_t holfuyGeneration = 0;
  char error[96] = {};
};
SemaphoreHandle_t mutex = nullptr;
const char* startupError = "Widgetdienst startet";
constexpr size_t MAX_BODY = 262144;
struct HolfuyBatch {
  std::string body;
  uint32_t ids[5] = {};
  unsigned count = 0;
  uint32_t attemptedMs = 0, generation = 0;
  bool attempted = false, valid = false;
};
struct WindbirdEntry {
  uint32_t station = 0, attemptedMs = 0;
  bool attempted = false, valid = false;
  flat::StationMeasurement measurement;
};
struct WidgetStorage {
  CachedWidget cache[flat::MAX_WIDGETS];
  WindbirdEntry windbirds[flat::MAX_WIDGETS];
  HolfuyBatch holfuy;
};
WidgetStorage* storage = nullptr;

WindbirdEntry& windbirdEntry(uint32_t station, uint32_t now) {
  auto& windbirds = storage->windbirds;
  WindbirdEntry* oldest = &windbirds[0];
  for (auto& entry : windbirds) {
    if (entry.station == station) return entry;
    if (!entry.station) oldest = &entry;
    else if (oldest->station && now - entry.attemptedMs > now - oldest->attemptedMs)
      oldest = &entry;
  }
  *oldest = WindbirdEntry();
  oldest->station = station;
  return *oldest;
}

bool download(const flat::WidgetConfig& config, std::string& svg, char* error, size_t size,
              const char* overrideUrl = nullptr) {
  char url[300];
  if (overrideUrl ? snprintf(url, sizeof(url), "%s", overrideUrl) >= int(sizeof(url))
                  : !flat::widgetUrl(config, url, sizeof(url))) {
    snprintf(error, size, "Ungueltige Widget-Einstellungen");
    return false;
  }
  esp_http_client_config_t options = {};
  options.url = url;
  options.crt_bundle_attach = esp_crt_bundle_attach;
  options.timeout_ms = 10000;
  options.buffer_size = options.buffer_size_tx = 1024;
  options.disable_auto_redirect = true;
  auto client = esp_http_client_init(&options);
  if (!client) { snprintf(error, size, "Kein Speicher fuer HTTPS"); return false; }
  const size_t bodyLimit = config.provider ? 32768 : MAX_BODY;
  bool ok = false;
  const int64_t started = esp_timer_get_time();
  esp_err_t status = ESP_OK;
  int http = 0;
  int64_t length = -1;
  for (int redirects = 0; ; ++redirects) {
    if (esp_timer_get_time()-started >= 30000000) {
      status = ESP_ERR_TIMEOUT;
      break;
    }
    status = esp_http_client_open(client, 0);
    if (status != ESP_OK) break;
    length = esp_http_client_fetch_headers(client);
    if (length < 0) {
      status = ESP_FAIL;
      break;
    }
    http = esp_http_client_get_status_code(client);
    if (http != 301 && http != 302 && http != 303 && http != 307 && http != 308) break;
    if (redirects >= 3) {
      status = ESP_ERR_HTTP_MAX_REDIRECT;
      break;
    }
    // The streaming API does not follow redirects; IDF rejects HTTPS downgrades here.
    status = esp_http_client_set_redirection(client);
    if (status != ESP_OK) break;
    esp_http_client_close(client);
    status = esp_http_client_clear_response_buffer(client);
    if (status != ESP_OK) break;
  }
  if (status == ESP_OK) {
    if (http == 200 && length <= static_cast<int64_t>(bodyLimit)) {
      svg.reserve(length > 0 ? static_cast<size_t>(length) : 32768);
      char buffer[1024];
      int count;
      bool tooLarge = false;
      do {
        count = esp_http_client_read(client, buffer, sizeof(buffer));
        if (count > 0 && svg.size()+count <= bodyLimit) svg.append(buffer, count);
        else if (count > 0) { tooLarge = true; break; }
      } while (count > 0 && esp_timer_get_time()-started < 30000000);
      ok = !tooLarge && count >= 0 && esp_timer_get_time()-started < 30000000 &&
          esp_http_client_is_complete_data_received(client) && !svg.empty() &&
          svg.size() < bodyLimit;
      if (!ok) snprintf(error, size, "Widget-Antwort zu gross, unvollstaendig oder Zeitlimit");
    } else snprintf(error, size, "Widgetdienst: HTTP %d, Laenge %lld", http,
                    static_cast<long long>(length));
  } else snprintf(error, size, "Widget-Verbindung: %s", esp_err_to_name(status));
  esp_http_client_close(client);
  esp_http_client_cleanup(client);
  return ok;
}

void runWidgets(void*) {
  const bool fontsReady = storage && flat::widgetFonts(regularStart, regularEnd-regularStart,
                                                     boldStart, boldEnd-boldStart);
  if (storage && !fontsReady) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    startupError = "Widget-Schrift konnte nicht geladen werden";
    xSemaphoreGive(mutex);
    ESP_LOGE("widgets", "%s", startupError);
  }
  xSemaphoreTake(mutex, portMAX_DELAY);
  if (fontsReady) startupError = nullptr;
  xSemaphoreGive(mutex);
  int nextSlot = 0;
  for (;;) {
    mapsTick();
    dhvTick();
    dhvGeneralTick();
    if (!fontsReady) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
    auto& cache = storage->cache;
    auto& holfuy = storage->holfuy;
    flat::WidgetSettings settings;
    bool enabled = false;
    if (!displayWidgetSettings(settings, enabled)) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
    for (int offset = 0; offset < flat::MAX_WIDGETS; ++offset) {
      const int i = (nextSlot+offset) % flat::MAX_WIDGETS;
      const auto requested = settings.slots[i];
      const bool wanted = requested.station != 0;
      const uint32_t now = millis();
      WindbirdEntry* bird = requested.provider == 2 && wanted
          ? &windbirdEntry(requested.station, now) : nullptr;
      xSemaphoreTake(mutex, portMAX_DELAY);
      CachedWidget& item = cache[i];
      if (!wanted || !flat::sameWidget(item.key, requested)) {
        const bool sameStation = item.key.station == requested.station &&
                                 item.key.provider == requested.provider;
        free(item.pixels);
        item.pixels = nullptr;
        item.error[0] = '\0';
        item.loading = false;
        if (!sameStation) {
          item.attempted = false;
          item.measurementTime = 0;
        }
        if (!wanted) item.refresh = false;
        item.key = requested;
      }
      const bool fromBatch = requested.provider == 1 && holfuy.valid && holfuy.generation &&
          now - holfuy.attemptedMs < 60000 && item.holfuyGeneration != holfuy.generation &&
          std::find(holfuy.ids, holfuy.ids + holfuy.count, requested.station) != holfuy.ids + holfuy.count;
      const bool holfuyWait = requested.provider == 1 && !fromBatch && holfuy.attempted &&
                              now - holfuy.attemptedMs < 60000;
      const bool birdRecent = bird && bird->attempted && now - bird->attemptedMs < 60000;
      const bool birdWait = birdRecent && !bird->valid;
      const bool fetch = wanted && enabled && wifiConnected && time(nullptr) > 1700000000 &&
          !holfuyWait && !birdWait &&
          (!item.attempted || now-item.attemptedMs >= item.retryMs);
      if (fetch) {
        item.loading = true;
        item.attempted = true;
        item.attemptedMs = now;
        item.refresh = false;
      }
      xSemaphoreGive(mutex);
      if (!fetch) continue;
      char error[96] = {};
      uint8_t* pixels = static_cast<uint8_t*>(
          heap_caps_malloc(flat::WIDGET_WIDTH*flat::WIDGET_HEIGHT, MALLOC_CAP_SPIRAM));
      bool ok = false;
      int64_t measurementTime = 0;
      if (!pixels) snprintf(error, sizeof(error), "Widget benoetigt freien PSRAM");
      else if (heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < 2000000)
        snprintf(error, sizeof(error), "Zu wenig freier PSRAM fuer SVG");
      else {
        std::string svg;
        flat::StationMeasurement measurement;
        if (birdRecent) {
          measurement = bird->measurement;
          ok = true;
        } else if (fromBatch) {
          svg = holfuy.body;
          ok = true;
        } else {
          char batchUrl[160] = {};
          if (requested.provider == 1) {
            holfuy.valid = false;
            holfuy.count = 0;
            holfuy.ids[holfuy.count++] = requested.station;
            xSemaphoreTake(mutex, portMAX_DELAY);
            for (int j = 0; j < flat::MAX_WIDGETS && holfuy.count < 5; ++j) {
              const auto& candidate = settings.slots[j];
              if (!candidate.station || candidate.provider != 1 ||
                  (flat::sameWidget(cache[j].key, candidate) && cache[j].attempted &&
                   now - cache[j].attemptedMs < cache[j].retryMs) ||
                  std::find(holfuy.ids, holfuy.ids + holfuy.count, candidate.station) !=
                      holfuy.ids + holfuy.count) continue;
              holfuy.ids[holfuy.count++] = candidate.station;
            }
            xSemaphoreGive(mutex);
            std::string address = "https://api.holfuy.com/?s=";
            for (unsigned j = 0; j < holfuy.count; ++j) {
              if (j) address += ",";
              address += std::to_string(holfuy.ids[j]);
            }
            address += "&info";
            snprintf(batchUrl, sizeof(batchUrl), "%s", address.c_str());
          }
          const bool ran = bd_net_run([&]() {
            if (ota_gs_busy()) {
              snprintf(error, sizeof(error), "Widget wartet auf Sensor-Update");
              return;
            }
            if (requested.provider == 1) {
              holfuy.attempted = true;
              holfuy.attemptedMs = millis();
            }
            if (bird) {
              bird->attempted = true;
              bird->attemptedMs = millis();
              bird->valid = false;
            }
            ok = download(requested, svg, error, sizeof(error),
                          requested.provider == 1 ? batchUrl : nullptr);
          });
          if (!ran) snprintf(error, sizeof(error), "Widget: Netzwerk beschaeftigt");
          if (ok && requested.provider == 1) {
            holfuy.body = svg;
            holfuy.valid = true;
            if (++holfuy.generation == 0) ++holfuy.generation;
          }
        }
        if (ok && requested.provider) {
          if (!birdRecent)
            ok = flat::parseStationMeasurement(requested.provider, requested.station,
                                               svg.c_str(), time(nullptr), measurement,
                                               error, sizeof(error));
          if (bird && !birdRecent && ok) {
            bird->measurement = measurement;
            bird->valid = true;
          }
          if (ok) {
            xSemaphoreTake(mutex, portMAX_DELAY);
            const int64_t previousMeasurement = item.measurementTime;
            xSemaphoreGive(mutex);
            if (previousMeasurement && measurement.timestamp < previousMeasurement) {
              snprintf(error, sizeof(error), "Wetterstation: Messzeit ging zurueck");
              ok = false;
            } else {
              measurementTime = measurement.timestamp;
              svg = flat::stationWidgetSvg(requested.provider, requested.station, measurement);
            }
          }
        }
        ok = ok &&
            flat::prepareWidgetSvg(svg, error, sizeof(error)) &&
            flat::renderWidgetSvg(svg, pixels, flat::WIDGET_WIDTH, flat::WIDGET_HEIGHT,
                                  error, sizeof(error), requested.provider || requested.style < 2);
      }
      xSemaphoreTake(mutex, portMAX_DELAY);
      item.loading = false;
      if (requested.provider == 1 && holfuy.generation)
        item.holfuyGeneration = holfuy.generation;
      item.retryMs = ok && !requested.provider ? flat::WIDGET_REFRESH_MS : 300000;
      if (ok) {
        free(item.pixels);
        item.pixels = pixels;
        item.receivedMs = millis();
        item.refreshSucceeded = true;
        if (requested.provider) {
          item.measurementTime = measurementTime;
        }
        item.error[0] = '\0';
      } else {
        free(pixels);
        snprintf(item.error, sizeof(item.error), "%s", error);
      }
      xSemaphoreGive(mutex);
      if (!ok) ESP_LOGE("widgets", "Station %lu: %s",
                       static_cast<unsigned long>(requested.station), error);
      // Spread SVG/TLS peaks across passes instead of refreshing twelve at once.
      nextSlot = (i+1) % flat::MAX_WIDGETS;
      vTaskDelay(pdMS_TO_TICKS(2000));
      break;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
}

void widgetsRequestRefresh() {
  if (!mutex || !storage) return;
  xSemaphoreTake(mutex, portMAX_DELAY);
  for (CachedWidget& item : storage->cache) {
    if (!item.key.station) continue;
    item.refreshSucceeded = false;
    // Due at once; the worker still loads one widget per pass.
    if (item.key.provider && item.attempted && millis() - item.attemptedMs < 60000)
      item.retryMs = 60000;
    else
      item.attempted = false;
    item.refresh = true;
  }
  xSemaphoreGive(mutex);
}

bool widgetsRefreshSucceeded(const flat::WidgetSettings& settings) {
  if (!mutex || !storage || xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return false;
  bool ready = true;
  for (int i = 0; i < flat::MAX_WIDGETS; ++i) {
    if (settings.slots[i].station &&
        (!flat::sameWidget(settings.slots[i], storage->cache[i].key) ||
         !storage->cache[i].refreshSucceeded)) ready = false;
  }
  xSemaphoreGive(mutex);
  return ready;
}

bool widgetsRefreshPending() {
  if (!mutex || !storage || xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return false;
  bool pending = false;
  for (const CachedWidget& item : storage->cache)
    pending = pending || (item.key.station && item.refresh);
  xSemaphoreGive(mutex);
  return pending;
}

void widgetsBegin() {
  mutex = xSemaphoreCreateMutex();
  if (!mutex) {
    startupError = "Kein Speicher fuer Widgetdienst";
    ESP_LOGE("widgets", "%s", startupError);
    return;
  }
  void* memory = heap_caps_malloc(sizeof(WidgetStorage), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (memory) {
    storage = new (memory) WidgetStorage();
    ESP_LOGI("widgets", "Widget-Zwischenspeicher: %u Bytes im PSRAM (kein RAM-Fallback)",
             unsigned(sizeof(WidgetStorage)));
  } else {
    startupError = "Kein PSRAM fuer Widget-Zwischenspeicher";
    ESP_LOGE("widgets", "%s", startupError);
  }
  if (xTaskCreate(runWidgets, "widgets", 24576, nullptr, 1, nullptr) != pdPASS) {
    if (storage) {
      storage->~WidgetStorage();
      heap_caps_free(storage);
      storage = nullptr;
    }
    startupError = "Kein Speicher fuer Widgetdienst";
    ESP_LOGE("widgets", "%s", startupError);
  }
}

bool widgetsLock(flat::Snapshot& snapshot) {
  for (auto& image : snapshot.widgets) image = flat::WidgetImage();
  if (!mutex) {
    for (auto& image : snapshot.widgets) snprintf(image.error, sizeof(image.error), "%s", startupError);
    return false;
  }
  xSemaphoreTake(mutex, portMAX_DELAY);
  const uint32_t now = millis();
  for (int i = 0; i < flat::MAX_WIDGETS; ++i) {
    auto& image = snapshot.widgets[i];
    if (startupError) snprintf(image.error, sizeof(image.error), "%s", startupError);
    else if (!flat::sameWidget(snapshot.config.widgets.slots[i], storage->cache[i].key))
      image.loading = true;
    else {
      const auto& item = storage->cache[i];
      image.pixels = item.pixels;
      image.ageMs = now-item.receivedMs;
      if (item.key.provider && item.measurementTime > 0) {
        const int64_t age = int64_t(time(nullptr)) - item.measurementTime;
        image.measurementAgeMs = age <= 0 ? 0 : age >= UINT32_MAX / 1000
            ? UINT32_MAX - 1 : uint32_t(age * 1000);
      }
      image.loading = item.loading;
      if (!wifiConnected) snprintf(image.error, sizeof(image.error), "Keine Internetverbindung");
      else if (time(nullptr) <= 1700000000) snprintf(image.error, sizeof(image.error), "Warte auf NTP-Uhrzeit");
      else snprintf(image.error, sizeof(image.error), "%s", item.error);
    }
  }
  return true;
}

void widgetsUnlock() { xSemaphoreGive(mutex); }
