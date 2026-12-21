#include "forecast.h"
#include "forecast_json.h"
#include "fetch_policy.h"
#include "display_gs.h"
#include "sites.h"
#include "bd_state.h"
#include "bd_net.h"
#include "bd_web.h"
#include "ota_gs.h"
#include <Preferences.h>
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <atomic>
#include <math.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace {
SemaphoreHandle_t mutex;
flat::Forecast cache;
struct SunsetStore {
  uint32_t version = 2;
  int32_t latE6 = INT32_MIN, lonE6 = INT32_MIN;
  int32_t attemptedDay = -1;
  flat::SunsetForecast sunsets;
};
SunsetStore sunsetStore;
flat::SiteForecastTimeline* siteTimeline;
// The station's own hours, for launch-site hours without a wind of their own.
flat::SiteForecastTimeline* stationTimeline;
flat::SiteWindColumn* siteColumn;
double cacheLat = 1000, cacheLon = 1000;
// Why the latest launch-site forecast did not load; empty after a success.
char siteNote[112];
// The weather service answered "too many requests": no weather request of
// any kind for one hour. "Jetzt aktualisieren" never shortens this.
std::atomic<bool> rateLimited{false};
std::atomic<uint32_t> rateLimitAt{0};
// "Jetzt aktualisieren": the station forecast is due now; `refreshOpen`
// until an attempt for it has really been made.
std::atomic<bool> stationRefresh{false}, refreshOpen{false};
std::atomic<bool> refreshSucceeded{false};
std::atomic<bool> siteRequestInProgress{false};

void weatherThrottled() {
  rateLimited = true;
  rateLimitAt = millis();
  stationRefresh = refreshOpen = false;
  sitesCancelRefresh();
}
constexpr size_t MAX_BODY = flat::FORECAST_BODY_LIMIT;
// One request, from connecting to the last byte.
constexpr int64_t REQUEST_BUDGET_US = 30000000;

flat::FetchLoad fetchLoad() {
  flat::FetchLoad load;
  load.update = otaUploadInProgress || ota_gs_busy();
  load.freeInternal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  load.tracking = displayTrackingActive();
  return load;
}

bool waitText(flat::FetchWait wait, const flat::FetchLoad& load, char* error, size_t size) {
  if (wait == flat::FetchWait::None) return false;
  if (wait == flat::FetchWait::Memory)
    snprintf(error, size, "Wetterabruf wartet: interner RAM %u / %u Bytes",
             unsigned(load.freeInternal), unsigned(flat::FETCH_INTERNAL_FLOOR));
  else snprintf(error, size, "Wetterabruf wartet: %s", flat::fetchWaitText(wait));
  return true;
}

// Before a download starts: live reception spaces the downloads out.
bool deferForecastStart(char* error, size_t size) {
  const flat::FetchLoad load = fetchLoad();
  return waitText(flat::fetchPacer().startWait(load, millis()), load, error, size);
}

// During a download: reception no longer throws the started download away.
bool deferForecast(char* error, size_t size) {
  const flat::FetchLoad load = fetchLoad();
  return waitText(flat::fetchRunningWait(load), load, error, size);
}

bool download(double lat, double lon, flat::Forecast& result, char* error, size_t errorSize,
              bool& deferred, bool& throttled, int elevationM = INT16_MIN,
              bool siteForecast = false, flat::SiteForecastTimeline* timeline = nullptr,
              flat::SiteWindColumn* column = nullptr, int columnModel = 0,
              flat::SunsetForecast* sunsets = nullptr) {
  // With `column`: one model's wind column above the site instead of a
  // forecast; `result` stays untouched. Same pacing, limits and errors.
  if (deferForecastStart(error, errorSize)) { deferred = true; return false; }
  char url[flat::FORECAST_URL_CAPACITY];
  if (sunsets ? !flat::sunsetUrl(lat, lon, url, sizeof(url))
      : column ? !flat::windColumnUrl(lat, lon, columnModel, url, sizeof(url))
             : !flat::forecastUrl(lat, lon, url, sizeof(url), elevationM, siteForecast)) {
    snprintf(error, errorSize, "Wetter: Stationskoordinaten oder Anfrage ungueltig");
    return false;
  }
  esp_http_client_config_t config = {};
  config.url = url;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.timeout_ms = 5000;
  config.buffer_size = 1024;
  config.buffer_size_tx = flat::FORECAST_URL_CAPACITY+512;
  config.disable_auto_redirect = true;
  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (!client) {
    snprintf(error, errorSize, "Wetter: HTTP-Client konnte nicht gestartet werden");
    return false;
  }
  char* body = static_cast<char*>(
      heap_caps_malloc(MAX_BODY + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  bool ok = false;
  const int64_t started = esp_timer_get_time();
  esp_err_t status = body ? esp_http_client_open(client, 0) : ESP_ERR_NO_MEM;
  bd_net_receive_tick();
  if (status == ESP_OK && deferForecast(error, errorSize)) {
    deferred = true;
    status = ESP_FAIL;
  }
  if (status == ESP_OK) {
    // "Again" means that nothing arrived within one 5 s step, not that the
    // request failed: a slow answer is waited for until the request's time
    // is up, with the reception service running between the steps.
    int64_t length;
    do {
      length = esp_http_client_fetch_headers(client);
      bd_net_receive_tick();
      if (deferForecast(error, errorSize)) { deferred = true; break; }
    } while (length == -ESP_ERR_HTTP_EAGAIN && esp_timer_get_time()-started < REQUEST_BUDGET_US);
    const int http = length >= 0 ? esp_http_client_get_status_code(client) : 0;
    if (deferred) {
    } else if (length == -ESP_ERR_HTTP_EAGAIN) {
      snprintf(error, errorSize, "Wetterdienst: keine Antwort nach 30 s");
    } else if (length < 0) {
      snprintf(error, errorSize, "Wetterdienst: Verbindung endet ohne Antwort");
    } else if (http == 200 && length <= static_cast<int64_t>(MAX_BODY)) {
      size_t used = 0;
      int count = 0;
      do {
        const size_t room = MAX_BODY - used;
        count = esp_http_client_read(client, body + used, room > 1024 ? 1024 : room);
        bd_net_receive_tick();
        if (count > 0) used += count;
        if (deferForecast(error, errorSize)) { deferred = true; break; }
      } while ((count > 0 || count == -ESP_ERR_HTTP_EAGAIN) && used < MAX_BODY &&
               esp_timer_get_time()-started < REQUEST_BUDGET_US);
      if (!deferred && count >= 0 && used <= MAX_BODY &&
          esp_timer_get_time()-started < REQUEST_BUDGET_US &&
          esp_http_client_is_complete_data_received(client)) {
        body[used] = '\0';
        ok = sunsets ? flat::parseSunsets(body, used, time(nullptr), *sunsets, error, errorSize)
            : column
            ? flat::parseWindColumn(body, used, time(nullptr), lat, lon, elevationM, *column,
                                    error, errorSize)
            : flat::parseForecast(body, used, time(nullptr), result, error, errorSize,
                                  elevationM, siteForecast, timeline);
      } else if (!deferred) {
        snprintf(error, errorSize, "Wetterantwort unvollstaendig oder zu gross");
      }
    } else if (!deferred) {
      if (http == 429) throttled = true;
      snprintf(error, errorSize, "Wetterdienst: HTTP %d, Laenge %lld", http,
               static_cast<long long>(length));
    }
  } else if (!deferred) {
    snprintf(error, errorSize, "Wetterverbindung: %s", esp_err_to_name(status));
  }
  esp_http_client_close(client);
  esp_http_client_cleanup(client);
  free(body);
  // The spacing under live reception counts from here.
  flat::fetchPacer().finished(millis());
  return ok;
}

void runForecast(void*) {
  uint32_t lastAttempt = 0;
  uint32_t interval = 0;
  double requestedLat = 1000, requestedLon = 1000;
  bool wasOnline = false;
  uint32_t lastSiteAttempt = 0;
  uint32_t sitePollInterval = 3000;
  for (;;) {
    settings_lock();
    const double lat = settings.latitude, lon = settings.longitude;
    const bool ready = isRequiredSetupComplete();
    settings_unlock();
    const bool online = wifiConnected && time(nullptr) > 1700000000;
    const bool enabled = displayIsEnabled();
    const bool changed = lat != requestedLat || lon != requestedLon;
    const uint32_t now = millis();
    if (rateLimited && now - rateLimitAt >= 3600000) rateLimited = false;
    // Within the spacing under live reception nothing is attempted and
    // nothing logged. The station forecast is looked at before the launch
    // sites in every pass, so a due one gets the next free slot.
    const bool spaced = flat::fetchPacer().startWait(fetchLoad(), now) == flat::FetchWait::Tracking;
    if (!rateLimited && enabled && ready && online && !spaced &&
        (changed || !wasOnline || now - lastAttempt >= interval || stationRefresh)) {
      stationRefresh = false;
      requestedLat = lat;
      requestedLon = lon;
      lastAttempt = now;
      xSemaphoreTake(mutex, portMAX_DELAY);
      if (cacheLat != lat || cacheLon != lon) cache = flat::Forecast();
      cacheLat = lat;
      cacheLon = lon;
      cache.fetching = true;
      xSemaphoreGive(mutex);
      flat::Forecast next;
      char error[112] = {};
      bool ok = false;
      bool deferred = false, throttled = false;
      const bool ran = bd_net_run([&]() {
        ok = download(lat, lon, next, error, sizeof(error), deferred, throttled, INT16_MIN,
                      false, stationTimeline);
      });
      if (!ran) snprintf(error, sizeof(error), "Wetterabruf: Netzwerk beschaeftigt");
      settings_lock();
      const bool sameLocation = lat == settings.latitude && lon == settings.longitude;
      settings_unlock();
      xSemaphoreTake(mutex, portMAX_DELAY);
      cache.fetching = false;
      if (sameLocation) {
        if (ok) {
          cache = next;
          refreshSucceeded = true;
        }
        else snprintf(cache.error, sizeof(cache.error), "%s", error);
      }
      xSemaphoreGive(mutex);
      // A failed fetch keeps the station's last hourly winds; their age
      // decides whether they may still stand in for a launch site.
      if (ok && sameLocation) sitesSetStationWinds(lat, lon, next, stationTimeline);
      // A deferred attempt (RAM, update) comes again in 15 s and still
      // counts as the one asked for.
      if (!deferred) refreshOpen = false;
      if (throttled) weatherThrottled();
      interval = ok ? flat::FORECAST_REFRESH_MS : throttled ? 3600000 : deferred ? 15000 : 300000;
      if (ok) ESP_LOGI("forecast", "Updated ICON weather/clouds at %.6f, %.6f", lat, lon);
      else ESP_LOGE("forecast", "%s", error);
    }
    // One daily request at the station's position, independent of the much
    // more frequent weather and launch-site requests. A failed request
    // leaves the last successful data for this position intact.
    const time_t stamp = time(nullptr);
    struct tm local;
    const bool validLocation = isfinite(lat) && isfinite(lon) &&
        lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180;
    const int32_t latE6 = validLocation ? int32_t(lround(lat*1e6)) : INT32_MIN;
    const int32_t lonE6 = validLocation ? int32_t(lround(lon*1e6)) : INT32_MIN;
    const int32_t day = localtime_r(&stamp, &local) ? (local.tm_year+1900)*366 + local.tm_yday : -1;
    xSemaphoreTake(mutex, portMAX_DELAY);
    if (ready && validLocation && (sunsetStore.latE6 != latE6 || sunsetStore.lonE6 != lonE6)) {
      sunsetStore = SunsetStore();
      sunsetStore.latE6 = latE6;
      sunsetStore.lonE6 = lonE6;
    }
    const bool due = validLocation && day >= 0 && sunsetStore.attemptedDay != day;
    xSemaphoreGive(mutex);
    char sunError[112] = {};
    if (due && !rateLimited && enabled && ready && online &&
        !deferForecastStart(sunError, sizeof(sunError))) {
      flat::Forecast unused;
      flat::SunsetForecast next;
      bool ok = false, deferred = false, throttled = false;
      const bool ran = bd_net_run([&]() {
        ok = download(lat, lon, unused, sunError, sizeof(sunError), deferred, throttled,
                      INT16_MIN, false, nullptr, nullptr, 0, &next);
      });
      if (throttled) weatherThrottled();
      if (ran && !deferred) {
        settings_lock();
        const bool sameLocation = lat == settings.latitude && lon == settings.longitude;
        settings_unlock();
        if (sameLocation) {
          xSemaphoreTake(mutex, portMAX_DELAY);
          sunsetStore.attemptedDay = day;
          if (ok) sunsetStore.sunsets = next;
          SunsetStore saved = sunsetStore;
          xSemaphoreGive(mutex);
          Preferences storage;
          const bool opened = storage.begin("flat_sun", false);
          const bool savedOk = opened && storage.putBytes("daily", &saved, sizeof(saved)) == sizeof(saved);
          if (opened) storage.end();
          if (!savedOk) ESP_LOGE("forecast", "Cannot save daily sunset data");
        }
        if (!ok) ESP_LOGW("forecast", "Sonnenuntergang: %s", sunError);
      }
    }
    if (!rateLimited && enabled && ready && online && !spaced &&
        now - lastSiteAttempt >= sitePollInterval) {
      lastSiteAttempt = now;
      char error[112] = {};
      if (!deferForecastStart(error, sizeof(error))) {
        SiteForecastRequest request;
        siteRequestInProgress = true;
        if (sitesNextForecast(lat, lon, true, now, request)) {
          sitePollInterval = 3000;
          flat::Forecast next;
          bool ok = false, deferred = false, throttled = false;
          const bool weather = request.kind == flat::SiteFetchKind::Weather;
          // Every request is its own turn of the net task and keeps the
          // spacing under live reception like any other download.
          const bool ran = bd_net_run([&]() {
            if (weather)
              ok = download(request.latE6 / 1e6, request.lonE6 / 1e6, next,
                            error, sizeof(error), deferred, throttled, request.elevationM, true,
                            siteTimeline);
            else if (siteColumn)
              ok = download(request.latE6 / 1e6, request.lonE6 / 1e6, next,
                            error, sizeof(error), deferred, throttled, request.elevationM, true,
                            nullptr, siteColumn,
                            request.kind == flat::SiteFetchKind::ColumnEU ? 1 : 0);
            else snprintf(error, sizeof(error), "Windprofil: kein PSRAM");
          });
          if (!ran) snprintf(error, sizeof(error), "Gelaendewetter: Netzwerk beschaeftigt");
          if (throttled) weatherThrottled();
          const uint32_t retry =
              ok ? flat::FORECAST_REFRESH_MS : throttled ? 3600000 : deferred ? 15000 : 300000;
          if (weather) sitesFinishForecast(request, ok ? &next : nullptr, retry,
                                           ok ? siteTimeline : nullptr);
          else sitesFinishColumn(request, ok ? siteColumn : nullptr, retry);
          if (!ok) ESP_LOGW("forecast", "Gelaende %lu: %s",
                            static_cast<unsigned long>(request.id), error);
          xSemaphoreTake(mutex, portMAX_DELAY);
          if (ok) siteNote[0] = '\0';
          else snprintf(siteNote, sizeof(siteNote), "%s", error);
          xSemaphoreGive(mutex);
        } else sitePollInterval = 30000;
        siteRequestInProgress = false;
      } else sitePollInterval = 15000;
    }
    // A reconnect noticed within the spacing is acted on right after it.
    if (!spaced) wasOnline = online && enabled;
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
}

void forecastBegin() {
  void* timelineMemory = heap_caps_malloc(sizeof(flat::SiteForecastTimeline),
                                         MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (timelineMemory) siteTimeline = new (timelineMemory) flat::SiteForecastTimeline();
  else ESP_LOGE("forecast", "Insufficient PSRAM for site hourly forecasts");
  void* stationMemory = heap_caps_malloc(sizeof(flat::SiteForecastTimeline),
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (stationMemory) stationTimeline = new (stationMemory) flat::SiteForecastTimeline();
  else ESP_LOGE("forecast", "Insufficient PSRAM for the station's hourly winds");
  void* columnMemory = heap_caps_malloc(sizeof(flat::SiteWindColumn),
                                       MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (columnMemory) siteColumn = new (columnMemory) flat::SiteWindColumn();
  else ESP_LOGE("forecast", "Insufficient PSRAM for launch-height wind columns");
  mutex = xSemaphoreCreateMutex();
  Preferences storage;
  if (storage.begin("flat_sun", true)) {
    SunsetStore saved;
    if (storage.getBytesLength("daily") == sizeof(saved) &&
        storage.getBytes("daily", &saved, sizeof(saved)) == sizeof(saved) && saved.version == 2)
      sunsetStore = saved;
    storage.end();
  }
  if (!mutex || xTaskCreate(runForecast, "forecast", 8192, nullptr, 1, nullptr) != pdPASS) {
    ESP_LOGE("forecast", "Insufficient RAM for forecast task");
    if (mutex) { vSemaphoreDelete(mutex); mutex = nullptr; }
    for (flat::SiteForecastTimeline** timeline : {&siteTimeline, &stationTimeline}) {
      if (!*timeline) continue;
      (*timeline)->~SiteForecastTimeline();
      free(*timeline);
      *timeline = nullptr;
    }
    free(siteColumn);
    siteColumn = nullptr;
  }
}

bool forecastRequestRefresh() {
  refreshSucceeded = false;
  // Within the hour after "too many requests" nothing is asked for.
  if (!mutex || rateLimited) return false;
  refreshOpen = true;
  stationRefresh = true;
  sitesRequestRefresh();
  return true;
}

bool forecastRefreshPending() { return refreshOpen; }
bool forecastRefreshSucceeded() { return refreshSucceeded; }
bool forecastSiteRequestInProgress() { return siteRequestInProgress; }

void forecastSiteNote(char* output, size_t size) {
  output[0] = '\0';
  if (!mutex) return;
  xSemaphoreTake(mutex, portMAX_DELAY);
  snprintf(output, size, "%s", siteNote);
  xSemaphoreGive(mutex);
}

void forecastRead(flat::Forecast& result, double lat, double lon) {
  if (!mutex) {
    result = flat::Forecast();
    snprintf(result.error, sizeof(result.error), "Wetterdienst konnte nicht gestartet werden");
    return;
  }
  xSemaphoreTake(mutex, portMAX_DELAY);
  result = lat == cacheLat && lon == cacheLon ? cache : flat::Forecast();
  if (isfinite(lat) && isfinite(lon) && lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180 &&
      int32_t(lround(lat*1e6)) == sunsetStore.latE6 &&
      int32_t(lround(lon*1e6)) == sunsetStore.lonE6)
    result.sunsets = sunsetStore.sunsets;
  xSemaphoreGive(mutex);
  flat::rollForecast(result, time(nullptr));
}
