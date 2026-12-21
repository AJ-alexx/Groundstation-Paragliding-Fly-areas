#include "fetch_policy.h"
#include "dhv.h"

#include <Arduino.h>
#include <Preferences.h>
#include <algorithm>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "dhv_json.h"
#include "display_gs.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_tls_errors.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sdkconfig.h"

// Declared here instead of including bd_net.h, bd_state.h and ota_gs.h: those
// bring types.h along, whose String tables would cost this file about 600
// bytes of internal RAM of its own.
extern bool wifiConnected;
extern volatile bool otaUploadInProgress;
bool ota_gs_busy();
bool bd_net_call(void (*fn)(void*), void* arg, uint32_t startTimeoutMs);
void bd_net_receive_tick();

namespace {
static_assert(sizeof(flat::DhvConfig) == 312, "Keep the stored DHV-XC settings layout.");
struct LegacyDhvConfig {
  uint32_t version;
  flat::DhvClubConfig clubs[2];
};

struct Slot {
  flat::DhvClub list;  // at most thirteen flights, part of the one PSRAM block below
  bool loaded = false;
  int64_t fetched = 0;
  uint32_t attemptedMs = 0, retryMs = 0, generation = 0;
  bool attempted = false, loading = false;
  bool refresh = false;  // asked to fetch again now ("Jetzt aktualisieren"), not finished yet
  bool refreshSucceeded = false;
  bool limited = false;  // the last answer was HTTP 429: wait out the retry time
  char error[96] = {};
};
struct DhvState {
  flat::DhvConfig config;
  Slot slots[flat::DHV_CLUBS];
  Slot general;
  int next = 0;
};
DhvState* state = nullptr;
SemaphoreHandle_t mutex = nullptr;
constexpr const char* kDhvStatusKeys[flat::DHV_CLUBS] =
    {"dhvStatus1", "dhvStatus2", "dhvStatus3", "dhvStatus4", "dhvStatus5"};
constexpr const char* kDhvClubKeys[flat::DHV_CLUBS] =
    {"dhvClub1", "dhvClub2", "dhvClub3", "dhvClub4", "dhvClub5"};
constexpr const char* kDhvLabelKeys[flat::DHV_CLUBS] =
    {"dhvLabel1", "dhvLabel2", "dhvLabel3", "dhvLabel4", "dhvLabel5"};
// The net task may be in an upload of received data when a request arrives;
// it takes the request between two uploads. Waited for as long as the widget
// and forecast downloads wait.
constexpr uint32_t NET_START_WAIT_MS = 4000;

// The general list waits like the forecasts (fetch_policy.h): live
// reception spaces its refreshes out instead of holding them back for good,
// and a refresh that has started is finished. `starting` is the check before
// a refresh, otherwise the check within one.
bool generalMustWait(char* error, size_t size, bool starting) {
  flat::FetchLoad load;
  load.freeInternal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  load.tracking = displayTrackingActive();
  const flat::FetchWait wait = starting ? flat::fetchPacer().startWait(load, millis())
                                        : flat::fetchRunningWait(load);
  if (wait == flat::FetchWait::None) return false;
  if (wait == flat::FetchWait::Memory)
    snprintf(error, size, "DHV-XC wartet: interner RAM %u / %u Bytes",
             unsigned(load.freeInternal), unsigned(flat::FETCH_INTERNAL_FLOOR));
  else snprintf(error, size, "DHV-XC wartet: %s", flat::fetchWaitText(wait));
  return true;
}

void* psram(size_t size) {
  return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

bool validLabel(const char* text, bool configured) {
  const size_t length = strlen(text);
  if (length >= sizeof(flat::DhvClubConfig().label) || (length && !configured) ||
      text[0] == ' ' || (length && text[length-1] == ' ')) return false;
  for (const char* c = text; *c; ++c)
    if (static_cast<unsigned char>(*c) < 32 || *c == 127) return false;
  return true;
}

bool validConfig(flat::DhvConfig& config) {
  if (config.version != 2) return false;
  for (auto& club : config.clubs) {
    club.id[sizeof(club.id)-1] = club.label[sizeof(club.label)-1] = '\0';
    char checked[flat::DHV_ID_CAPACITY];
    if (!flat::dhvClubId(club.id, checked, sizeof(checked)) ||
        !validLabel(club.label, club.id[0])) return false;
  }
  return true;
}

// What the transport knows when there is no HTTP status: the step ESP-TLS
// failed in, the mbedTLS code, the certificate check and the socket errno.
// Empty if none of them is set; the layer is returned for the wording.
esp_err_t transportCause(esp_http_client_handle_t client, char* output, size_t size) {
  const int socketError = esp_http_client_get_errno(client);  // before the next call clears it
  int tls = 0, certificate = 0;
  const esp_err_t layer = esp_http_client_get_and_clear_last_tls_error(client, &tls, &certificate);
  output[0] = '\0';
  if (layer != ESP_OK || tls || certificate || socketError > 0)
    snprintf(output, size, " (esp 0x%X, tls -0x%04X, cert 0x%X, errno %d)", unsigned(layer),
             unsigned(tls < 0 ? -tls : tls), unsigned(certificate), socketError > 0 ? socketError : 0);
  return layer;
}

const char* statusMeaning(int http) {
  return http == 400 ? "Anfrage abgelehnt" : http == 401 || http == 403 ? "Zugriff verweigert" :
      http == 404 ? "Adresse nicht gefunden" : http == 429 ? "zu viele Anfragen" :
      http >= 500 ? "Serverfehler" : "unerwartete Antwort";
}

bool download(const char* url, uint8_t*& body, size_t& bodySize, char* error, size_t size,
              bool general, bool& deferred, bool* throttled = nullptr) {
  if (general && generalMustWait(error, size, false)) {
    deferred = true;
    return false;
  }
  esp_http_client_config_t options = {};
  options.url = url;
  options.user_agent = "xiaoBreezeGSflat/" CONFIG_APP_PROJECT_VER
      " (+https://github.com/AJ-alexx/xiaoBreezeGSflat)";
  options.crt_bundle_attach = esp_crt_bundle_attach;
  // One step: the reception service runs between steps. The whole request may
  // take the 30 s the widget fetch has; the official component sets no limit.
  options.timeout_ms = 5000;
  options.buffer_size = options.buffer_size_tx = 1024;
  options.disable_auto_redirect = true;
  auto client = esp_http_client_init(&options);
  if (!client) { snprintf(error, size, "DHV-XC: kein Speicher fuer HTTPS"); return false; }
  esp_http_client_set_header(client, "Accept", "application/json");
  const int64_t began = esp_timer_get_time();
  constexpr int64_t deadline = 30000000;
  enum { Connect, Header, Redirect, Answer } step = Connect;
  esp_err_t result = ESP_OK;
  int http = 0, redirects = 0;
  int64_t length = -1;
  for (;; ++redirects) {
    if (general && generalMustWait(error, size, false)) {
      deferred = true;
      esp_http_client_close(client);
      esp_http_client_cleanup(client);
      return false;
    }
    step = Connect;
    result = esp_http_client_open(client, 0);
    if (result != ESP_OK) break;
    step = Header;
    // "Again" means that nothing arrived within one step, not that the request
    // failed: a slow answer is waited for until the request's time is up.
    do {
      length = esp_http_client_fetch_headers(client);
      bd_net_receive_tick();
      if (general && generalMustWait(error, size, false)) {
        deferred = true;
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return false;
      }
    } while (length == -ESP_ERR_HTTP_EAGAIN && esp_timer_get_time()-began < deadline);
    if (length < 0) break;  // no status line: the status code is not valid
    step = Answer;
    http = esp_http_client_get_status_code(client);
    if (http != 301 && http != 302 && http != 303 && http != 307 && http != 308) break;
    // A browser follows these for the official widget. IDF refuses HTTPS downgrades.
    step = Redirect;
    if (redirects >= 2 || esp_timer_get_time()-began >= deadline) { result = ESP_FAIL; break; }
    result = esp_http_client_set_redirection(client);
    if (result != ESP_OK) break;
    esp_http_client_close(client);
    result = esp_http_client_clear_response_buffer(client);
    if (result != ESP_OK) break;
  }
  bool ok = false;
  const char* failure = nullptr;
  if (step == Connect || step == Header) {
    char cause[56];
    const esp_err_t layer = transportCause(client, cause, sizeof(cause));
    const bool silent = step == Header && length == -ESP_ERR_HTTP_EAGAIN;
    snprintf(error, size, "DHV-XC: %s%s",
             silent ? "keine Antwort des Servers nach 30 s" :
             step == Header ? "Verbindung endet ohne Antwort" :
             layer == ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME ? "Server per DNS nicht gefunden" :
             layer == ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST ||
             layer == ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT ? "Server nicht erreichbar" :
             layer == ESP_ERR_MBEDTLS_SSL_HANDSHAKE_FAILED ? "TLS-Handshake abgelehnt" :
             "keine Verbindung", cause);
    ESP_LOGW("dhv", "%s after %d redirect(s), %d ms: %s, header result %lld%s",
             step == Connect ? "connect failed" : "no answer header", redirects,
             int((esp_timer_get_time()-began)/1000),
             step == Connect ? esp_err_to_name(result) : silent ? "timeout" : "closed or read error",
             static_cast<long long>(length), cause);
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    return false;
  }
  if (step == Redirect) failure = "Weiterleitung nicht moeglich";
  else if (http != 200) {
    failure = statusMeaning(http);
    if (http == 429 && throttled) *throttled = true;
  }
  else if (length > int64_t(flat::DHV_BODY_LIMIT)) failure = "Antwort groesser als 128 KiB";
  else {
    // Content-Length 0 also stands for a chunked answer of unknown size.
    const size_t capacity = length ? size_t(length) : flat::DHV_BODY_LIMIT;
    body = static_cast<uint8_t*>(psram(capacity));
    if (!body) failure = "kein PSRAM fuer die Antwort";
    else {
      int count = 0;
      bool tooLarge = false;
      do {
        if (general && generalMustWait(error, size, false)) {
          deferred = true;
          failure = "interner RAM knapp";
          count = -1;
          break;
        }
        if (otaUploadInProgress || ota_gs_busy()) {
          failure = "wartet auf OTA-Ende";
          count = -1;
          break;
        }
        const size_t room = capacity-bodySize;
        char extra = 0;
        char* target = room ? reinterpret_cast<char*>(body+bodySize) : &extra;
        count = esp_http_client_read(client, target, room ? std::min(room, size_t(1024)) : 1);
        bd_net_receive_tick();
        if (count > 0) {
          if (!room || size_t(count) > room) { tooLarge = true; break; }
          bodySize += count;
        }
        // As above: a step without data is no failure while there is time left.
      } while ((count > 0 || count == -ESP_ERR_HTTP_EAGAIN) && esp_timer_get_time()-began < deadline);
      ok = !tooLarge && count >= 0 && esp_timer_get_time()-began < deadline &&
          esp_http_client_is_complete_data_received(client) && bodySize;
      if (!ok && !failure) failure = !tooLarge ? "Antwort unvollstaendig / Zeitlimit" :
          length ? "Antwort laenger als angekuendigt" : "Antwort groesser als 128 KiB";
    }
  }
  if (!ok) {
    snprintf(error, size, "DHV-XC HTTP %d: %s", http, failure);
    ESP_LOGW("dhv", "HTTP %d after %d redirect(s), %d ms, announced length %lld, read %u: %s", http,
             redirects, int((esp_timer_get_time()-began)/1000), static_cast<long long>(length),
             unsigned(bodySize), failure);
  }
  esp_http_client_close(client);
  esp_http_client_cleanup(client);
  return ok;
}

struct NetRequest {
  const char* url;
  uint8_t* body;
  size_t length;
  bool fetched;
  char* error;
  size_t errorSize;
  bool general;
  bool deferred;
  bool throttled;
};

// Runs in the net task, which owns the stack for TLS.
void dhvNetRequest(void* context) {
  auto& request = *static_cast<NetRequest*>(context);
  if (ota_gs_busy() || otaUploadInProgress)
    snprintf(request.error, request.errorSize, "DHV-XC wartet auf OTA-Ende");
  else request.fetched = download(request.url, request.body, request.length,
                                  request.error, request.errorSize, request.general, request.deferred,
                                  &request.throttled);
}

struct Usage {
  int requests = 0;
  size_t largestAnswer = 0;
};

// One complete list for one club, or nothing: never a partly loaded flying day.
bool refresh(const char* id, flat::DhvClub& list, bool& busy, Usage& usage, char* error,
             size_t size, bool general = false, bool* throttled = nullptr) {
  const int64_t began = esp_timer_get_time();
  int start = 0;
  for (int requests = 1; start >= 0; ++requests) {
    if (esp_timer_get_time()-began > int64_t(flat::DHV_REFRESH_BUDGET_MS)*1000) {
      snprintf(error, size, "DHV-XC: Abruf dauert laenger als 2 Minuten");
      return false;
    }
    char url[flat::DHV_URL_CAPACITY];
    if (!(general ? flat::dhvGeneralUrl(start, url, sizeof(url))
                  : flat::dhvUrl(id, start, url, sizeof(url)))) {
      snprintf(error, size, "DHV-XC: Anfrage ungueltig");
      return false;
    }
    NetRequest request = {url, nullptr, 0, false, error, size, general, false, false};
    // Waits for the net task to take the request; once started, until it has finished.
    if (!bd_net_call(dhvNetRequest, &request, NET_START_WAIT_MS)) {
      busy = true;
      snprintf(error, size, "DHV-XC: Netzwerk beschaeftigt, neuer Versuch folgt");
    }
    if (request.deferred) busy = true;
    if (request.throttled && throttled) *throttled = true;
    usage.requests = requests;
    usage.largestAnswer = std::max(usage.largestAnswer, request.length);
    flat::DhvBatch batch;
    const bool parsed = request.fetched &&
        flat::dhvParse(reinterpret_cast<const char*>(request.body), request.length, list, batch,
                       error, size, general);
    free(request.body);
    if (!parsed) return false;
    start = flat::dhvNextStart(list, batch, start, requests);
    if (start == flat::DHV_UNSORTED || start == flat::DHV_ENDLESS) {
      // The best twelve cannot be told: show nothing rather than any twelve.
      snprintf(error, size, start == flat::DHV_UNSORTED ?
               "DHV-XC: mehr als 12 Fluege, aber nicht nach Punkten sortiert" :
               "DHV-XC: Flugliste laesst sich nicht vollstaendig lesen");
      return false;
    }
    if (start >= 0) vTaskDelay(pdMS_TO_TICKS(1000));
  }
  flat::dhvFinish(list);
  if (general) list.shown = std::min<uint16_t>(list.latest, flat::DHV_PAGE_FLIGHTS);
  return true;
}

void describe(int index, char* output, size_t size) {
  const auto& club = state->config.clubs[index];
  const auto& slot = state->slots[index];
  output[0] = '\0';
  if (!club.id[0]) return;
  if (!slot.loaded) {
    snprintf(output, size, "%s", slot.error[0] ? slot.error :
             slot.loading ? "Flugliste wird geladen" : "Wartet auf Internet / NTP-Uhrzeit / Display");
    return;
  }
  const auto& list = slot.list;
  char stand[24] = "", date[12] = "", flights[72];
  struct tm local;
  const time_t fetched = slot.fetched;
  if (localtime_r(&fetched, &local)) strftime(stand, sizeof(stand), "%d.%m. %H:%M", &local);
  if (!list.count) snprintf(flights, sizeof(flights), "keine Fluege gefunden");
  else {
    flat::dhvDate(list.flights[0].date, date, sizeof(date));
    if (list.truncated)
      snprintf(flights, sizeof(flights), "mehr als 12 Fluege am %s, die besten 12 werden gezeigt", date);
    else snprintf(flights, sizeof(flights), "%u %s am %s", unsigned(list.latest),
                  list.latest == 1 ? "Flug" : "Fluege", date);
  }
  snprintf(output, size, "Verein laut DHV-XC: %s | %s | Stand %s%s%s",
           list.name[0] ? list.name : "(kein Name geliefert)", flights, stand,
           slot.error[0] ? " | Letzter Abruf: " : "", slot.error);
}
}

void dhvBegin(bool resetSettings) {
  mutex = xSemaphoreCreateMutex();
  void* memory = mutex ? psram(sizeof(DhvState)) : nullptr;
  if (!memory) {
    ESP_LOGE("dhv", "No mutex / PSRAM for DHV-XC; club flights unavailable");
    return;
  }
  DhvState* created = new(memory) DhvState();
  Preferences storage;
  if (!storage.begin("flat_dhv", false)) {
    ESP_LOGE("dhv", "Cannot open settings; DHV-XC unavailable");
    free(memory);
    return;
  }
  if (resetSettings) {
    if (!storage.clear()) ESP_LOGE("dhv", "Cannot reset settings");
  } else if (storage.isKey("config")) {
    flat::DhvConfig saved;
    const size_t size = storage.getBytesLength("config");
    if (size == sizeof(saved) &&
        storage.getBytes("config", &saved, sizeof(saved)) == sizeof(saved) && validConfig(saved))
      created->config = saved;
    else if (size == sizeof(LegacyDhvConfig)) {
      LegacyDhvConfig legacy;
      if (storage.getBytes("config", &legacy, sizeof(legacy)) == sizeof(legacy) &&
          legacy.version == 1) {
        flat::DhvConfig migrated;
        std::copy(legacy.clubs, legacy.clubs+2, migrated.clubs);
        if (validConfig(migrated)) {
          created->config = migrated;
          ESP_LOGI("dhv", "Loaded two legacy DHV-XC clubs; three slots start empty");
        } else ESP_LOGE("dhv", "Invalid stored legacy configuration; no club configured");
      } else ESP_LOGE("dhv", "Invalid stored configuration; no club configured");
    } else ESP_LOGE("dhv", "Invalid stored configuration; no club configured");
  }
  storage.end();
  state = created;
  ESP_LOGI("dhv", "DHV-XC: %u bytes in PSRAM for settings and flight lists (no internal fallback)",
           unsigned(sizeof(DhvState)));
}

static void dhvTickList(bool general) {
  if (!state || !wifiConnected || time(nullptr) <= 1700000000 || otaUploadInProgress ||
      ota_gs_busy() || !displayIsEnabled()) return;
  xSemaphoreTake(mutex, portMAX_DELAY);
  const uint32_t now = millis();
  int index = -1;
  for (int offset = 0; !general && offset < flat::DHV_CLUBS && index < 0; ++offset) {
    const int i = (state->next+offset) % flat::DHV_CLUBS;
    const auto& slot = state->slots[i];
    if (state->config.clubs[i].id[0] &&
        (!slot.attempted || now-slot.attemptedMs >= slot.retryMs)) index = i;
  }
  if (general) {
    const Slot& slot = state->general;
    if (!slot.attempted || now-slot.attemptedMs >= slot.retryMs) index = flat::DHV_GENERAL;
  }
  if (index < 0) { xSemaphoreGive(mutex); return; }
  Slot& slot = general ? state->general : state->slots[index];
  slot.loading = slot.attempted = true;
  slot.attemptedMs = now;
  char id[flat::DHV_ID_CAPACITY];
  if (general) id[0] = '\0';
  else memcpy(id, state->config.clubs[index].id, sizeof(id));
  const uint32_t generation = slot.generation;
  if (!general) state->next = (index+1) % flat::DHV_CLUBS;
  xSemaphoreGive(mutex);

  char deferReason[96] = {};
  if (general && generalMustWait(deferReason, sizeof(deferReason), true)) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    slot.loading = false;
    slot.retryMs = flat::DHV_BUSY_MS;
    snprintf(slot.error, sizeof(slot.error), "%s", deferReason);
    xSemaphoreGive(mutex);
    return;
  }

  char error[96] = {};
  bool ok = false, busy = false, throttled = false;
  Usage usage;
  // What this refresh costs is measured where it happens, without a buffer of its own.
  constexpr uint32_t internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  constexpr uint32_t external = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
  const unsigned freeBefore = heap_caps_get_free_size(internal);
  const unsigned lowBefore = heap_caps_get_minimum_free_size(internal);
  const unsigned psramBefore = heap_caps_get_minimum_free_size(external);
  void* memory = psram(sizeof(flat::DhvClub));
  flat::DhvClub* list = memory ? new(memory) flat::DhvClub() : nullptr;
  if (!list) snprintf(error, sizeof(error), "Kein PSRAM fuer DHV-XC-Flugliste");
  else ok = refresh(id, *list, busy, usage, error, sizeof(error), general, &throttled);
  // The spacing under live reception counts from the end of the refresh.
  if (general) flat::fetchPacer().finished(millis());

  xSemaphoreTake(mutex, portMAX_DELAY);
  // A club changed meanwhile owns this slot now; its own refresh follows.
  if (slot.generation == generation) {
    slot.loading = false;
    slot.retryMs = ok ? flat::DHV_REFRESH_MS : busy ? flat::DHV_BUSY_MS : flat::DHV_RETRY_MS;
    slot.limited = throttled;
    // A busy network is retried within seconds: the request stays open.
    if (!busy) slot.refresh = false;
    if (ok) {
      slot.list = *list;
      slot.loaded = true;
      slot.refreshSucceeded = true;
      slot.fetched = time(nullptr);
      slot.error[0] = '\0';
    } else if (!busy || !slot.loaded || general) {
      // A busy network is retried within seconds: no warning on a page that has its list.
      snprintf(slot.error, sizeof(slot.error), "%s", error);
    }
  }
  xSemaphoreGive(mutex);
  free(list);
  if (busy) return;
  ESP_LOGI("dhv", "Club %s: %s; %d request(s), largest answer %u bytes. Internal heap free %u -> %u, "
           "lowest since boot %u -> %u, largest block %u. PSRAM lowest since boot %u -> %u.",
           general ? "general" : id, ok ? "list updated" : error, usage.requests, unsigned(usage.largestAnswer),
           freeBefore, unsigned(heap_caps_get_free_size(internal)), lowBefore,
           unsigned(heap_caps_get_minimum_free_size(internal)),
           unsigned(heap_caps_get_largest_free_block(internal)), psramBefore,
           unsigned(heap_caps_get_minimum_free_size(external)));
}

bool dhvRequestRefresh() {
  if (!state) return true;
  bool blocked = false;
  xSemaphoreTake(mutex, portMAX_DELAY);
  const uint32_t now = millis();
  const auto ask = [&](Slot& slot) {
    slot.refreshSucceeded = false;
    // After "too many requests" the list waits out its retry time.
    if (slot.limited && slot.attempted && now-slot.attemptedMs < slot.retryMs) {
      blocked = true;
      return;
    }
    slot.refresh = true;
    // "Not attempted yet" makes the list due; one that is loading right now
    // finishes first and is the refresh.
    if (!slot.loading) slot.attempted = false;
  };
  for (int i = 0; i < flat::DHV_CLUBS; ++i)
    if (state->config.clubs[i].id[0]) ask(state->slots[i]);
  ask(state->general);
  xSemaphoreGive(mutex);
  return !blocked;
}

bool dhvRefreshSucceeded() {
  if (!state || xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return false;
  bool ready = state->general.refreshSucceeded;
  for (int i = 0; i < flat::DHV_CLUBS; ++i)
    if (state->config.clubs[i].id[0] && !state->slots[i].refreshSucceeded) ready = false;
  xSemaphoreGive(mutex);
  return ready;
}

bool dhvRefreshPending() {
  if (!state || xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return false;
  bool pending = state->general.refresh;
  for (int i = 0; i < flat::DHV_CLUBS; ++i)
    pending = pending || (state->config.clubs[i].id[0] && state->slots[i].refresh);
  xSemaphoreGive(mutex);
  return pending;
}

void dhvTick() { dhvTickList(false); }
void dhvGeneralTick() { dhvTickList(true); }

void dhvRead(flat::DhvView& view) {
  if (!state) { view = flat::DhvView(); return; }
  // Never stall the publisher: on contention the previous page counts stay.
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return;
  for (int i = 0; i < flat::DHV_CLUBS; ++i) {
    const auto& slot = state->slots[i];
    view.pages[i] = state->config.clubs[i].id[0] ?
        uint8_t(flat::dhvPages(slot.loaded ? slot.list.shown : 0)) : 0;
    view.clubs[i] = flat::DhvClubView();
  }
  view.pages[flat::DHV_GENERAL] = 1;
  view.clubs[flat::DHV_GENERAL] = flat::DhvClubView();
  // Flights of the configured clubs dated today, for the group image.
  const time_t now = time(nullptr);
  struct tm local;
  char today[11] = {};
  const bool clock = now > 1700000000 && localtime_r(&now, &local) &&
      strftime(today, sizeof(today), "%Y-%m-%d", &local) == 10;
  bool configured = false, flights = false, confirmed = true;
  for (int i = 0; i < flat::DHV_CLUBS; ++i) {
    if (!state->config.clubs[i].id[0]) continue;
    configured = true;
    const auto& slot = state->slots[i];
    if (slot.loaded && clock && flat::dhvHasFlightOn(slot.list, today)) flights = true;
    else if (!slot.loaded || slot.error[0] || slot.fetched > now ||
             now - slot.fetched > flat::DHV_TODAY_VALID_SECONDS) confirmed = false;
  }
  view.today = !clock || !configured ? flat::DhvToday::Unknown :
      flights ? flat::DhvToday::Flights :
      confirmed ? flat::DhvToday::None : flat::DhvToday::Unknown;
  xSemaphoreGive(mutex);
}

bool dhvLock(flat::Snapshot& snapshot) {
  for (auto& club : snapshot.dhv.clubs) club = flat::DhvClubView();
  if (!state) return false;
  xSemaphoreTake(mutex, portMAX_DELAY);
  for (int i = 0; i < flat::DHV_CLUBS; ++i) {
    const auto& club = state->config.clubs[i];
    const auto& slot = state->slots[i];
    if (!club.id[0]) continue;
    auto& view = snapshot.dhv.clubs[i];
    view.id = club.id;
    view.label = club.label;
    view.data = slot.loaded ? &slot.list : nullptr;
    view.loading = slot.loading;
    view.fetched = slot.fetched;
    view.error = slot.error[0] ? slot.error : !wifiConnected ? "Keine Internetverbindung" :
        time(nullptr) <= 1700000000 ? "Warte auf NTP-Uhrzeit" : "";
  }
  const auto& slot = state->general;
  auto& general = snapshot.dhv.clubs[flat::DHV_GENERAL];
  general.label = "DHV-XC allgemein";
  general.data = slot.loaded ? &slot.list : nullptr;
  general.loading = slot.loading;
  general.fetched = slot.fetched;
  general.error = slot.error[0] ? slot.error : !wifiConnected ? "Keine Internetverbindung" :
      time(nullptr) <= 1700000000 ? "Warte auf NTP-Uhrzeit" : "";
  return true;
}

void dhvUnlock() { xSemaphoreGive(mutex); }

void dhvReadStatus(JsonDocument& response) {
  if (!state) { response["dhvStatus1"] = "DHV-XC nicht verfuegbar (PSRAM / NVS)"; return; }
  xSemaphoreTake(mutex, portMAX_DELAY);
  for (int i = 0; i < flat::DHV_CLUBS; ++i) {
    char text[288];
    describe(i, text, sizeof(text));
    response[kDhvStatusKeys[i]] = text;
  }
  xSemaphoreGive(mutex);
}

void dhvReadSettings(JsonDocument& response) {
  dhvReadStatus(response);
  // Without the service no settings are reported: a backup must not claim "no clubs".
  if (!state) return;
  xSemaphoreTake(mutex, portMAX_DELAY);
  for (int i = 0; i < flat::DHV_CLUBS; ++i) {
    response[kDhvClubKeys[i]] = state->config.clubs[i].id;
    response[kDhvLabelKeys[i]] = state->config.clubs[i].label;
  }
  xSemaphoreGive(mutex);
}

bool dhvSaveSettings(JsonVariantConst request, char* error, size_t errorSize) {
  const auto fail = [&](const char* reason) {
    snprintf(error, errorSize, "%s", reason);
    return false;
  };
  if (!state) return fail("DHV-XC nicht verfuegbar (PSRAM / NVS).");
  flat::DhvConfig next;
  for (int i = 0; i < flat::DHV_CLUBS; ++i) {
    const JsonVariantConst id = request[kDhvClubKeys[i]];
    const JsonVariantConst label = request[kDhvLabelKeys[i]];
    if (i >= 2 && id.isNull() && label.isNull()) continue;
    if (!id.is<const char*>() || !label.is<const char*>())
      return fail("DHV-XC: bitte alle fuenf Vereine uebertragen (leere Felder sind erlaubt).");
    auto& club = next.clubs[i];
    if (!flat::dhvClubId(id.as<const char*>(), club.id, sizeof(club.id)))
      return fail("DHV-XC: Vereins-ID als ganze Zahl angeben (club-Attribut des DHV-Widgets).");
    const char* text = label.as<const char*>();
    if (!validLabel(text, club.id[0]))
      return fail("DHV-XC: Anzeigename max. 48 Bytes, ohne Steuer-/Randleerzeichen, nur mit Vereins-ID.");
    memcpy(club.label, text, strlen(text)+1);
    for (int j = 0; j < i; ++j)
      if (club.id[0] && !strcmp(next.clubs[j].id, club.id))
        return fail("DHV-XC: dieselbe Vereins-ID ist doppelt eingetragen.");
  }
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(2000)) != pdTRUE)
    return fail("DHV-XC beschaeftigt. Bitte erneut speichern.");
  Preferences storage;
  const bool opened = storage.begin("flat_dhv", false);
  const bool saved = opened && storage.putBytes("config", &next, sizeof(next)) == sizeof(next);
  if (opened) storage.end();
  if (saved) {
    for (int i = 0; i < flat::DHV_CLUBS; ++i) {
      if (!strcmp(state->config.clubs[i].id, next.clubs[i].id)) continue;
      // Another club: its predecessor's flights must never appear under its name.
      const uint32_t generation = state->slots[i].generation+1;
      state->slots[i] = Slot();
      state->slots[i].generation = generation;
    }
    state->config = next;
  }
  xSemaphoreGive(mutex);
  return saved || fail("DHV-XC-Einstellungen konnten nicht in NVS gespeichert werden.");
}
