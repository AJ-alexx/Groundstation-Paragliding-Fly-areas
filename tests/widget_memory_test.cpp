#include "widgets.h"
#include "station_widget.h"
#include "widget_svg.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <new>
#include <string>

constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2;
constexpr int portMAX_DELAY = -1, pdTRUE = 1, pdPASS = 1;
using SemaphoreHandle_t = int*;
static int sem, lockDepth, mapTicks, dhvTicks, generalTicks, delays, stopAfter;
static int requests, renders, allocations, frees, fontsCalls;
static bool noPsram, failMutex, failTask, failFonts, wifiConnected = true;
static void* allocated;
static void (*worker)(void*);
static flat::WidgetSettings settings;
static uint32_t clockMs = 100000;
static std::string logMessage;
static const uint8_t font[1] = {};
static const uint8_t *regularStart = font, *regularEnd = font + 1;
static const uint8_t *boldStart = font, *boldEnd = font + 1;

static int pdMS_TO_TICKS(int n) { return n; }
static uint32_t millis() { return clockMs; }
static time_t mockTime(time_t*) { return 1800000000; }
static int64_t esp_timer_get_time() { return 0; }
static SemaphoreHandle_t xSemaphoreCreateMutex() { return failMutex ? nullptr : &sem; }
static int xSemaphoreTake(SemaphoreHandle_t s, int) {
  assert(s == &sem && !lockDepth++);
  return pdTRUE;
}
static void xSemaphoreGive(SemaphoreHandle_t s) { assert(s == &sem && --lockDepth == 0); }
static int xTaskCreate(void (*fn)(void*), const char*, int, void*, int, void*) {
  assert(!lockDepth);
  if (failTask) return 0;
  worker = fn;
  return pdPASS;
}
struct Stop {};
static void vTaskDelay(int ms) {
  assert(!lockDepth);
  clockMs += ms;
  if (++delays == stopAfter) throw Stop();
}
static void mapsTick() { assert(!lockDepth); ++mapTicks; }
static void dhvTick() { assert(!lockDepth); ++dhvTicks; }
static void dhvGeneralTick() { assert(!lockDepth); ++generalTicks; }
static void* heap_caps_malloc(size_t size, int caps) {
  ++allocations;
  if (allocations == 1) {
    assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (noPsram) return nullptr;
    return allocated = malloc(size);
  }
  assert(caps == MALLOC_CAP_SPIRAM);
  return malloc(size);
}
static void heap_caps_free(void* memory) {
  assert(memory == allocated);
  ++frees;
  free(memory);
  allocated = nullptr;
}
static size_t heap_caps_get_largest_free_block(int) { return 3000000; }
#define ESP_LOGE(tag, fmt, ...) do { char b[256]; snprintf(b, sizeof(b), fmt, __VA_ARGS__); logMessage = b; } while (0)
#define ESP_LOGI(tag, fmt, ...) do { char b[256]; snprintf(b, sizeof(b), fmt, __VA_ARGS__); logMessage = b; } while (0)

bool displayWidgetSettings(flat::WidgetSettings& out, bool& enabled) {
  out = settings;
  enabled = true;
  return true;
}
static bool ota_gs_busy() { return false; }
template<class F> static bool bd_net_run(F fn) { assert(!lockDepth); fn(); return true; }
namespace flat {
bool widgetFonts(const void*, size_t, const void*, size_t) { ++fontsCalls; return !failFonts; }
bool prepareWidgetSvg(std::string&, char*, size_t) { return true; }
bool renderWidgetSvg(const std::string&, uint8_t* pixels, int, int, char*, size_t, bool) {
  ++renders;
  pixels[0] = 42;
  return true;
}
bool parseStationMeasurement(unsigned, uint32_t station, const char*, int64_t now,
                             StationMeasurement& measurement, char*, size_t) {
  measurement.timestamp = now - 10;
  measurement.speed = station;
  return true;
}
std::string stationWidgetSvg(unsigned, uint32_t, const StationMeasurement&) { return "<svg/>"; }
}

using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_TIMEOUT = 1, ESP_ERR_HTTP_MAX_REDIRECT = 2;
struct esp_http_client_config_t {
  const char* url;
  int (*crt_bundle_attach)(void*);
  int timeout_ms, buffer_size, buffer_size_tx;
  bool disable_auto_redirect;
};
static int esp_crt_bundle_attach(void*) { return 0; }
static const char* esp_err_to_name(int) { return "error"; }
static int client, reads;
static int* esp_http_client_init(const esp_http_client_config_t*) { ++requests; reads = 0; return &client; }
static int esp_http_client_open(int*, int) { return ESP_OK; }
static int64_t esp_http_client_fetch_headers(int*) { return 2; }
static int esp_http_client_get_status_code(int*) { return 200; }
static int esp_http_client_set_redirection(int*) { return ESP_OK; }
static int esp_http_client_close(int*) { return ESP_OK; }
static int esp_http_client_clear_response_buffer(int*) { return ESP_OK; }
static int esp_http_client_read(int*, char* data, int) {
  if (reads++) return 0;
  memcpy(data, "{}", 2);
  return 2;
}
static bool esp_http_client_is_complete_data_received(int*) { return true; }
static void esp_http_client_cleanup(int*) {}

#define time mockTime
#include "widget_runtime.inc"
#undef time

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string mode = argv[1];
  noPsram = mode == "no-psram";
  failMutex = mode == "mutex-failure";
  failTask = mode == "task-failure";
  failFonts = mode == "font-failure";
  widgetsBegin();
  flat::Snapshot snapshot;
  if (failMutex) {
    assert(!allocations && !worker);
    assert(!widgetsLock(snapshot));
    assert(strstr(snapshot.widgets[0].error, "Widgetdienst"));
    widgetsRequestRefresh();
    assert(!widgetsRefreshPending());
    return 0;
  }
  assert(allocations == 1);
  if (failTask) {
    assert(!storage && !allocated && frees == 1 && !worker);
    assert(widgetsLock(snapshot));
    assert(strstr(snapshot.widgets[0].error, "Widgetdienst"));
    widgetsUnlock();
    return 0;
  }
  assert(worker);
  if (noPsram || failFonts) {
    if (noPsram) assert(logMessage.find("PSRAM") != std::string::npos);
    stopAfter = 3;
    try { worker(nullptr); } catch (const Stop&) {}
    assert(mapTicks == 3 && dhvTicks == 3 && generalTicks == 3);
    assert(fontsCalls == (noPsram ? 0 : 1));
    assert(widgetsLock(snapshot));
    assert(strstr(snapshot.widgets[0].error, noPsram ? "PSRAM" : "Schrift"));
    widgetsUnlock();
    widgetsRequestRefresh();
    assert(!widgetsRefreshPending());
    assert(!requests && !renders);
    return 0;
  }
  assert(storage && allocated && !frees);
  assert(widgetsLock(snapshot));
  assert(strstr(snapshot.widgets[0].error, "startet"));
  widgetsUnlock();
  for (const auto& item : storage->cache) {
    assert(!item.key.station && !item.measurementTime && !item.pixels && !item.error[0]);
  }
  assert(!storage->holfuy.valid && storage->holfuy.body.empty());
  for (const auto& bird : storage->windbirds) assert(!bird.station && !bird.valid);
  for (int i = 0; i < flat::MAX_WIDGETS; ++i) {
    settings.slots[i].provider = i < 6 ? 1 : 2;
    settings.slots[i].station = i < 6 ? 123 : 456;
  }
  snapshot.config.widgets = settings;
  stopAfter = 24;
  try { worker(nullptr); } catch (const Stop&) {}
  assert(mapTicks == 12 && dhvTicks == 12 && generalTicks == 12);
  assert(requests == 2 && renders == 12);
  assert(widgetsLock(snapshot));
  for (int i = 0; i < flat::MAX_WIDGETS; ++i) {
    assert(snapshot.widgets[i].pixels && snapshot.widgets[i].pixels[0] == 42);
    assert(snapshot.widgets[i].measurementAgeMs == 10000);
    assert(storage->cache[i].measurementTime == 1799999990);
  }
  widgetsUnlock();
  widgetsRequestRefresh();
  assert(widgetsRefreshPending());
  assert(!widgetsRefreshSucceeded(settings));
  assert(storage->cache[0].retryMs == 60000 && storage->cache[6].retryMs == 60000);
  printf("WidgetStorage: %zu bytes; fixed caches: %zu bytes\n", sizeof(WidgetStorage),
         sizeof(storage->cache) + sizeof(storage->windbirds) + sizeof(storage->holfuy));
}
