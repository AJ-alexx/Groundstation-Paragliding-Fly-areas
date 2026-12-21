#include "forecast_model.h"
#include "forecast_json.h"
#include "fetch_policy.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <initializer_list>
#include <new>
#include <math.h>

using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_NO_MEM = -2, ESP_ERR_HTTP_EAGAIN = 0x7007;
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2, MALLOC_CAP_INTERNAL = 4;
constexpr int pdPASS = 1, pdTRUE = 1, portMAX_DELAY = -1;
using SemaphoreHandle_t = int*;
static int sem, ticks, triggerAt, closed, cleaned, parsed, httpStatus = 200, connections;
static int delayRemaining;
static uint32_t clockMs = 10000, delayAdvance;
static bool tracking, ota, otaUploadInProgress, wifiConnected = true, failPsram;
static bool expectSiteElevation;
static bool taskRun;  // station and site requests mixed: no fixed expectation
static size_t freeInternal = 65536;
static void* allocated;
// Steps of 5 s without data before the header and before the body arrive.
static int headerWaits, bodyWaits;
static int64_t clockUs = 1000;
static int lowMemoryAt;       // reception tick at which internal RAM runs short
static int sitesPending, sitesAsked, sitesLoaded, sitesFailed;
static uint32_t millis() { return clockMs; }
static bool displayTrackingActive() { return tracking; }
static bool displayIsEnabled() { return true; }
static bool ota_gs_busy() { return ota; }
static void bd_net_receive_tick() {
  if (++ticks == triggerAt) tracking = true;
  if (ticks == lowMemoryAt) freeInternal = flat::FETCH_INTERNAL_FLOOR - 1;
}
template<class F> static bool bd_net_run(F f) { f(); return true; }
static size_t heap_caps_get_free_size(int caps) {
  assert(caps == (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  return freeInternal;
}
static void* heap_caps_malloc(size_t size, int caps) {
  assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (failPsram) return nullptr;
  assert(!allocated);
  return allocated = malloc(size);
}
static void mockFree(void* pointer) {
  assert(!pointer || pointer == allocated);
  free(pointer);
  allocated = nullptr;
}
static int64_t esp_timer_get_time() { return clockUs; }
static int pdMS_TO_TICKS(int n) { return n; }
static int refreshAt;              // task second at which "Jetzt aktualisieren" is asked, twice
static void (*refreshHook)();
static int receptionPeriod;  // task seconds per half cycle of on/off reception; 0 = unchanged
static int taskSeconds;
static void vTaskDelay(int) {
  if (receptionPeriod) tracking = (++taskSeconds / receptionPeriod) % 2 == 0;
  clockMs += delayAdvance;
  if (refreshAt && delayRemaining == refreshAt && refreshHook) { refreshHook(); refreshHook(); }
  if (delayRemaining && !--delayRemaining) throw 1;
}
static SemaphoreHandle_t xSemaphoreCreateMutex() { return &sem; }
static int xSemaphoreTake(SemaphoreHandle_t, int) { return pdTRUE; }
static void xSemaphoreGive(SemaphoreHandle_t) {}
static void vSemaphoreDelete(SemaphoreHandle_t) {}
static int xTaskCreate(void (*)(void*), const char*, int, void*, int, void*) { return pdPASS; }
struct { double latitude = 47, longitude = 11; } settings;
static void settings_lock() {}
static void settings_unlock() {}
static bool isRequiredSetupComplete() { return true; }
static char storedSun[128];
static size_t storedSunLength;
struct Preferences {
  bool begin(const char*, bool) { return true; }
  void end() {}
  size_t getBytesLength(const char*) { return storedSunLength; }
  size_t getBytes(const char*, void* out, size_t size) {
    if (size != storedSunLength) return 0;
    memcpy(out, storedSun, size);
    return size;
  }
  size_t putBytes(const char*, const void* data, size_t size) {
    assert(size <= sizeof(storedSun));
    memcpy(storedSun, data, size);
    return storedSunLength = size;
  }
};
namespace flat { enum class SiteFetchKind : uint8_t { Weather, ColumnD2, ColumnEU }; }
struct SiteForecastRequest {
  uint32_t id = 0;
  int32_t latE6 = 0, lonE6 = 0;
  int16_t elevationM = INT16_MIN;
  flat::SiteFetchKind kind = flat::SiteFetchKind::Weather;
};
// With columnsPerSite = 2 every site asks for its forecast, then for the
// ICON-D2 and the ICON-EU wind column, each as its own request.
static int columnsPerSite, columnsAsked, columnsLoaded, columnsFailed, columnUrls[2];
static int stationWindsSet;
static bool expectColumn;
static void sitesSetStationWinds(double, double, const flat::Forecast& forecast,
                                 const flat::SiteForecastTimeline* timeline) {
  assert(forecast.available && timeline);
  ++stationWindsSet;
}
static void sitesFinishColumn(const SiteForecastRequest& request, const flat::SiteWindColumn* column,
                              uint32_t) {
  assert(request.kind != flat::SiteFetchKind::Weather);
  if (column) ++columnsLoaded;
  else ++columnsFailed;
}
static int siteRefreshRequests, siteRefreshCancels;
static void sitesRequestRefresh() { ++siteRefreshRequests; }
static void sitesCancelRefresh() { ++siteRefreshCancels; }
static bool sitesNextForecast(double, double, bool, uint32_t, SiteForecastRequest& request) {
  request.latE6 = 47000000;
  request.lonE6 = 11000000;
  request.elevationM = 1340;
  if (columnsAsked < sitesAsked * columnsPerSite) {
    request.id = uint32_t(sitesAsked);
    request.kind = columnsAsked++ % 2 ? flat::SiteFetchKind::ColumnEU
                                      : flat::SiteFetchKind::ColumnD2;
    return true;
  }
  if (sitesAsked >= sitesPending) return false;
  request.id = uint32_t(++sitesAsked);
  request.kind = flat::SiteFetchKind::Weather;
  return true;
}
static void sitesFinishForecast(const SiteForecastRequest&, const flat::Forecast* forecast, uint32_t,
                                const flat::SiteForecastTimeline* = nullptr) {
  if (forecast) ++sitesLoaded;
  else ++sitesFailed;
}
#define ESP_LOGE(...) ((void)0)
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)

struct esp_http_client_config_t {
  const char* url;
  int (*crt_bundle_attach)(void*);
  int timeout_ms, buffer_size, buffer_size_tx;
  bool disable_auto_redirect;
};
struct Client { int offset = 0; };
using esp_http_client_handle_t = Client*;
static Client client;
static int esp_crt_bundle_attach(void*) { return 0; }
static Client* esp_http_client_init(const esp_http_client_config_t* config) {
  assert(config->timeout_ms == 5000 && config->disable_auto_redirect);
  const bool column = strstr(config->url, "elevation=nan") != nullptr;
  if (column) {
    // A column asks one model only and never the launch height.
    const bool eu = strstr(config->url, "models=icon_eu&") != nullptr;
    assert(eu != (strstr(config->url, "models=icon_d2&") != nullptr));
    assert(!strstr(config->url, "elevation=1340") && !strstr(config->url, "weather_code"));
    ++columnUrls[eu];
  }
  assert(column == expectColumn || taskRun);
  if (taskRun) {
  } else if (column) {
  } else if (expectSiteElevation) {
    assert(strstr(config->url,
                  "latitude=47.123456&longitude=11.654321&elevation=1340&"));
    assert(strstr(config->url, "wind_speed_950hPa"));
  } else {
    assert(strstr(config->url, "latitude=47.000000&longitude=11.000000"));
  }
  ++connections;
  client.offset = 0;
  return &client;
}
static int esp_http_client_open(Client*, int) { return ESP_OK; }
static int64_t esp_http_client_fetch_headers(Client*) {
  if (headerWaits) { --headerWaits; clockUs += 5000000; return -ESP_ERR_HTTP_EAGAIN; }
  return 2;
}
static int esp_http_client_get_status_code(Client*) { return httpStatus; }
static int esp_http_client_read(Client* c, char* target, size_t size) {
  assert(size <= 1024);
  if (c->offset) return 0;
  if (bodyWaits) { --bodyWaits; clockUs += 5000000; return -ESP_ERR_HTTP_EAGAIN; }
  assert(size >= 2);
  memcpy(target, "{}", 2);
  c->offset = 2;
  return 2;
}
static bool esp_http_client_is_complete_data_received(Client* c) { return c->offset == 2; }
static void esp_http_client_close(Client*) { ++closed; }
static void esp_http_client_cleanup(Client*) { ++cleaned; }
static const char* esp_err_to_name(int) { return "error"; }
namespace flat {
static int sunsetsParsed;
bool parseSunsets(char*, size_t, int64_t now, SunsetForecast& result, char*, size_t) {
  ++sunsetsParsed;
  result.times[0] = now + 3600;
  return true;
}
bool parseForecast(char*, size_t, int64_t, Forecast& result, char*, size_t,
                   int elevationM, bool siteForecast, SiteForecastTimeline*) {
  if (!taskRun) assert(siteForecast == expectSiteElevation);
  if (siteForecast && !taskRun) assert(elevationM == 1340);
  ++parsed;
  result.available = true;
  return true;
}
static int columnsParsed;
bool parseWindColumn(char*, size_t, int64_t, double latitude, double longitude, int launch,
                     SiteWindColumn& result, char*, size_t) {
  assert(latitude == 47 && longitude == 11 && launch == 1340);
  ++columnsParsed;
  result.available = true;
  return true;
}
}
#define free mockFree
#include "forecast_runtime.inc"
#undef free

int main() {
  refreshHook = []() { forecastRequestRefresh(); };
  static flat::SiteForecastTimeline stationHours;
  static flat::SiteWindColumn columnScratch;
  stationTimeline = &stationHours;
  siteColumn = &columnScratch;
  flat::Forecast forecast;
  char error[112];
  bool deferred = false, throttled = false;
  const auto fetch = [&]() {
    deferred = throttled = false;
    error[0] = '\0';
    return download(47, 11, forecast, error, sizeof(error), deferred, throttled);
  };

  // Low internal RAM and an update hold a download back before it connects.
  freeInternal = flat::FETCH_INTERNAL_FLOOR - 1;
  assert(!fetch() && deferred && strstr(error, "interner RAM 65535 / 65536"));
  assert(!allocated && !cleaned && !connections);
  freeInternal = flat::FETCH_INTERNAL_FLOOR;
  otaUploadInProgress = true;
  assert(!fetch() && deferred && strstr(error, "Update") && !connections);
  otaUploadInProgress = false;
  ota = true;
  assert(!fetch() && deferred && !connections);
  ota = false;

  // Live reception no longer holds the forecast back for good: the first
  // download runs at once ...
  tracking = true;
  assert(fetch() && !deferred && forecast.available && parsed == 1 && connections == 1);
  // ... the next one keeps its distance, so forwarding has the net task ...
  assert(!fetch() && deferred && strstr(error, "Funkempfang") && connections == 1);
  clockMs += flat::FETCH_TRACKING_SPACING_MS - 1;
  assert(!fetch() && deferred && connections == 1);
  // ... and then runs, however long the reception lasts.
  clockMs += 1;
  assert(fetch() && !deferred && connections == 2 && parsed == 2);
  // Without reception there is no spacing.
  tracking = false;
  assert(fetch() && fetch() && connections == 4);

  // Reception starting in the middle of a download does not throw it away.
  ticks = 0; triggerAt = 1;
  assert(fetch() && !deferred && tracking && parsed == 5 && !allocated);
  tracking = false; triggerAt = 0;
  // RAM running short in the middle still stops it, without a result.
  const int closedBefore = closed;
  ticks = 0; lowMemoryAt = 2;
  assert(!fetch() && deferred && strstr(error, "interner RAM") && parsed == 5);
  assert(!allocated && closed == closedBefore + 1);
  lowMemoryAt = 0;
  freeInternal = flat::FETCH_INTERNAL_FLOOR;

  // A slow answer is waited for in 5 s steps instead of failing at the first.
  headerWaits = 3; bodyWaits = 2;
  assert(fetch() && !deferred && parsed == 6);
  // Nothing within the 30 s of one request: said so, retried later.
  clockUs = 1000; headerWaits = 6;
  assert(!fetch() && !deferred && strstr(error, "keine Antwort nach 30 s") && parsed == 6);
  assert(!allocated);
  clockUs = 1000; headerWaits = 0;

  expectSiteElevation = true; deferred = throttled = false;
  assert(download(47.123456, 11.654321, forecast, error, sizeof(error),
                  deferred, throttled, 1340, true));
  assert(parsed == 7 && !allocated);
  expectSiteElevation = false;
  // A wind column is a download like any other: its own model in the
  // request, the same spacing under reception, the same stop for an update.
  {
    flat::SiteWindColumn column;
    flat::Forecast untouched;
    expectColumn = true;
    for (int model = 0; model < 2; ++model) {
      deferred = throttled = false;
      assert(download(47, 11, untouched, error, sizeof(error), deferred, throttled, 1340, true,
                      nullptr, &column, model));
      assert(columnUrls[model] == 1 && flat::columnsParsed == model + 1 && !allocated);
    }
    assert(column.available && !untouched.available && parsed == 7);
    tracking = true;
    const int connected = connections;
    assert(!download(47, 11, untouched, error, sizeof(error), deferred, throttled, 1340, true,
                     nullptr, &column, 0) && deferred && strstr(error, "Funkempfang"));
    clockMs += flat::FETCH_TRACKING_SPACING_MS;
    ota = true; deferred = false;
    assert(!download(47, 11, untouched, error, sizeof(error), deferred, throttled, 1340, true,
                     nullptr, &column, 0) && deferred && strstr(error, "Update"));
    ota = false; deferred = false;
    assert(connections == connected);
    assert(download(47, 11, untouched, error, sizeof(error), deferred, throttled, 1340, true,
                    nullptr, &column, 0) && connections == connected + 1);
    httpStatus = 429; deferred = false;
    clockMs += flat::FETCH_TRACKING_SPACING_MS;
    assert(!download(47, 11, untouched, error, sizeof(error), deferred, throttled, 1340, true,
                     nullptr, &column, 1) && throttled && !deferred);
    httpStatus = 200; throttled = false;
    tracking = false;
    expectColumn = false;
    columnUrls[0] = columnUrls[1] = 0;
  }
  failPsram = true;
  assert(!fetch() && !deferred);
  assert(!allocated && strstr(error, "error"));
  failPsram = false; httpStatus = 429;
  assert(!fetch());
  assert(!deferred && throttled && !allocated && strstr(error, "429"));
  int before = connections;
  mutex = &sem;
  {
    const time_t stamp = time(nullptr);
    struct tm local;
    localtime_r(&stamp, &local);
    sunsetStore.latE6 = 47000000;
    sunsetStore.lonE6 = 11000000;
    sunsetStore.attemptedDay = (local.tm_year+1900)*366 + local.tm_yday;
  }
  delayAdvance = 15 * 60 * 1000;
  delayRemaining = 5;
  try { runForecast(nullptr); } catch (int) {}
  assert(connections - before == 2);  // first 429, then retry after one hour
  clockMs += 3600000;  // the hour after the second 429 passes

  // The whole task with pilots received without a break, as on a station at
  // a flying site: the station forecast and all twenty watched sites load,
  // one after the other, each at least the spacing after the one before.
  httpStatus = 200;
  taskRun = true;
  tracking = true;
  sitesPending = 20;
  sitesAsked = sitesLoaded = sitesFailed = 0;
  before = connections;
  const int parsedBefore = parsed;
  const uint32_t began = clockMs;
  delayAdvance = 1000;
  delayRemaining = 21 * 30;  // seconds of task time
  try { runForecast(nullptr); } catch (int) {}
  assert(sitesLoaded == 20 && !sitesFailed);
  assert(connections - before == 21 && parsed - parsedBefore == 21);
  // No faster than the spacing allows, and not much slower.
  assert(clockMs - began >= 20 * flat::FETCH_TRACKING_SPACING_MS);
  assert(clockMs - began <= 21 * 30 * 1000u);
  char note[112];
  forecastSiteNote(note, sizeof(note));
  assert(!note[0]);

  // Reception that comes and goes (45 s on, 45 s off): downloads run back
  // to back while it is quiet and spaced while it lasts; none is lost.
  sitesPending = 40;
  receptionPeriod = 45;
  const int loadedBefore = sitesLoaded;
  // Half the time reception without a break needs for twenty sites: less
  // reception loads quicker, as seen on the device.
  delayRemaining = 20 * int(flat::FETCH_TRACKING_SPACING_MS) / 1000 / 2;
  try { runForecast(nullptr); } catch (int) {}
  receptionPeriod = 0;
  tracking = true;
  assert(sitesLoaded - loadedBefore == 20 && !sitesFailed);
  sitesPending = 0;
  delayRemaining = 5;
  try { runForecast(nullptr); } catch (int) {}

  // A site whose forecast fails is named in the status until one loads again.
  sitesAsked = 20; sitesLoaded = 20;
  sitesPending = 22;
  httpStatus = 503;
  delayRemaining = 40;
  try { runForecast(nullptr); } catch (int) {}
  forecastSiteNote(note, sizeof(note));
  assert(sitesFailed == 1 && strstr(note, "HTTP 503"));
  httpStatus = 200;
  delayRemaining = 40;
  try { runForecast(nullptr); } catch (int) {}
  forecastSiteNote(note, sizeof(note));
  assert(sitesLoaded == 21 && !note[0]);

  // Launch-height wind: every site needs three requests (forecast, ICON-D2
  // column, ICON-EU column). Under reception without a break each of them
  // is its own download with the full spacing before it; none rides along
  // with another, and the net task is free in between.
  {
    tracking = true;
    sitesPending = sitesAsked + 4;
    columnsPerSite = 2;
    columnsAsked = sitesAsked * 2;  // the sites before have none outstanding
    columnsLoaded = columnsFailed = flat::columnsParsed = 0;
    columnUrls[0] = columnUrls[1] = 0;
    const int connectedBefore = connections, loaded = sitesLoaded;
    const uint32_t from = clockMs;
    delayAdvance = 1000;
    delayRemaining = 14 * 30;
    try { runForecast(nullptr); } catch (int) {}
    assert(sitesLoaded - loaded == 4 && columnsLoaded == 8 && !columnsFailed);
    assert(columnUrls[0] == 4 && columnUrls[1] == 4 && flat::columnsParsed == 8);
    assert(connections - connectedBefore == 13);  // and the station forecast of this start
    assert(clockMs - from >= 12 * flat::FETCH_TRACKING_SPACING_MS);
    // "Too many requests" silences every weather request for the hour, the
    // outstanding forecasts and columns included.
    sitesPending = sitesAsked + 2;
    httpStatus = 429;
    const int before429 = connections, cancels = siteRefreshCancels;
    delayRemaining = 20 * 60;
    try { runForecast(nullptr); } catch (int) {}
    assert(connections - before429 == 1 && siteRefreshCancels == cancels + 1);
    httpStatus = 200;
    clockMs += 3600000;
    delayRemaining = 8 * 30;
    try { runForecast(nullptr); } catch (int) {}
    assert(connections - before429 >= 6);
    sitesPending = sitesAsked;
    columnsAsked = sitesAsked * 2;
    columnsPerSite = 0;
    tracking = false;
    delayRemaining = 5;
    try { runForecast(nullptr); } catch (int) {}
    assert(stationWindsSet > 0);
  }

  // "Jetzt aktualisieren". Every start of the task loads the station
  // forecast once; after that it is due again in three hours.
  tracking = false;
  taskRun = true;
  sitesPending = sitesAsked;
  delayAdvance = 1000;
  const auto run = [&](int seconds, int askAt) {
    const int from = connections;
    delayRemaining = seconds;
    refreshAt = askAt;
    try { runForecast(nullptr); } catch (int) {}
    refreshAt = 0;
    return connections - from;
  };
  assert(run(60, 0) == 1 && !forecastRefreshPending());
  // A double click, and a second one before the first has been served: one
  // additional fetch, not two. The request itself fetches nothing.
  siteRefreshRequests = 0;
  assert(run(60, 40) == 2 && !forecastRefreshPending());
  assert(siteRefreshRequests == 2);  // the sites were marked as due each time
  // Without WLAN the request waits; the next fetch then serves it once.
  wifiConnected = false;
  assert(run(60, 40) == 0 && forecastRefreshPending());
  wifiConnected = true;
  assert(run(60, 0) == 1 && !forecastRefreshPending());
  // With too little internal RAM it waits as well and stays open.
  assert(forecastRequestRefresh());
  assert(!forecastRefreshSucceeded());
  freeInternal = flat::FETCH_INTERNAL_FLOOR - 1;
  assert(run(60, 0) == 0 && forecastRefreshPending());
  freeInternal = flat::FETCH_INTERNAL_FLOOR;
  assert(run(60, 0) == 1 && !forecastRefreshPending());
  assert(forecastRefreshSucceeded());
  // Under live reception it keeps the spacing like every weather fetch.
  tracking = true;
  flat::fetchPacer().finished(clockMs);
  const uint32_t asked = clockMs;
  assert(forecastRequestRefresh());
  assert(run(60, 0) == 1 && clockMs - asked >= flat::FETCH_TRACKING_SPACING_MS);
  tracking = false;
  // "Too many requests": the hour of silence holds. A request within it is
  // refused, marks nothing and takes back what was marked.
  httpStatus = 429;
  siteRefreshRequests = siteRefreshCancels = 0;
  assert(forecastRequestRefresh() && siteRefreshRequests == 1);
  assert(run(60, 0) == 1 && siteRefreshCancels == 1 && !forecastRefreshPending());
  assert(!forecastRefreshSucceeded());
  httpStatus = 200;
  assert(!forecastRequestRefresh() && !forecastRefreshPending() && siteRefreshRequests == 1);
  assert(run(600, 300) == 0 && !forecastRefreshPending());   // asked again within the hour
  assert(siteRefreshRequests == 1);
  // After the hour it works again.
  clockMs += 3600000;
  assert(run(60, 0) == 1 && forecastRequestRefresh());
  assert(run(60, 0) == 1 && !forecastRefreshPending());
  // One extra solar request per day, not one per weather refresh. Its last
  // successful answer survives a failed request and a subsequent restart.
  sunsetStore.attemptedDay = -1;
  const int sunBefore = flat::sunsetsParsed;
  assert(run(60, 0) == 2 && flat::sunsetsParsed == sunBefore + 1);
  const int64_t lastSunset = sunsetStore.sunsets.times[0];
  assert(lastSunset && storedSunLength == sizeof(sunsetStore));
  assert(run(60, 0) == 1 && flat::sunsetsParsed == sunBefore + 1);
  sunsetStore.attemptedDay = -1;
  httpStatus = 503;
  assert(run(60, 0) == 2 && sunsetStore.sunsets.times[0] == lastSunset);
  httpStatus = 200;
  assert(run(60, 0) == 1 && flat::sunsetsParsed == sunBefore + 1);
  SunsetStore persisted;
  memcpy(&persisted, storedSun, sizeof(persisted));
  assert(persisted.sunsets.times[0] == lastSunset);
  return 0;
}
