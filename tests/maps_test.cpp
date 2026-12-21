#include "maps.h"
#include <cassert>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <new>
#include <string>

using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_FAIL = -1, HTTP_EVENT_ON_HEADER = 1;
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2, portMAX_DELAY = -1;
using SemaphoreHandle_t = int*;
static int semaphore = 0, lockDepth = 0, downloads = 0, connections = 0, cleanups = 0,
    receiveTicks = 0, failOpens = 0;
static bool wifiConnected = true, otaUploadInProgress = false, otaBusy = false;
static bool complete = true, decodeOk = true, failAlloc = false, runNetwork = true;
static int netAllowance = -1;  // >= 0: net-task jobs still allowed, then busy
static uint32_t clockMs = 1000;
static int64_t clockUs = 0, readUs = 0;
static time_t clockTime = 1800000000;
static int http = 200;
static int64_t responseLength = -2;
static std::string payload = "PNG";
static std::map<std::string, std::string> headers, sent;
static std::map<void*, size_t> allocations;
static uint32_t millis() { return clockMs; }
static time_t mockTime(time_t*) { return clockTime; }
static int64_t esp_timer_get_time() { return clockUs; }
static SemaphoreHandle_t xSemaphoreCreateMutex() { return &semaphore; }
static void xSemaphoreTake(SemaphoreHandle_t handle, int) {
  assert(handle && lockDepth++ == 0);
}
static void xSemaphoreGive(SemaphoreHandle_t handle) { assert(handle && --lockDepth == 0); }
static bool ota_gs_busy() { return otaBusy; }
static void bd_net_receive_tick() { ++receiveTicks; }
template<class F> bool bd_net_run(F&& f, uint32_t timeout) {
  assert(timeout == 250);
  if (!runNetwork || netAllowance == 0) return false;
  if (netAllowance > 0) --netAllowance;
  f();
  return true;
}
#define ESP_LOGE(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
struct esp_http_client_event_t {
  int event_id;
  void* user_data;
  const char* header_key;
  const char* header_value;
};
struct esp_http_client_config_t {
  const char* url;
  const char* user_agent;
  esp_err_t (*crt_bundle_attach)(void*);
  int timeout_ms, buffer_size, buffer_size_tx;
  bool disable_auto_redirect;
  esp_err_t (*event_handler)(esp_http_client_event_t*);
  void* user_data;
};
struct Client {
  esp_http_client_config_t options;
  size_t offset = 0;
};
using esp_http_client_handle_t = Client*;
static esp_err_t esp_crt_bundle_attach(void*) { return ESP_OK; }
static const char* esp_err_to_name(esp_err_t) { return "ESP_FAIL"; }
static void checkUrl(const std::string& url) {
  assert(url.find("https://tiles.openfreemap.org/planet/latest/") == 0);
  assert(url.find(".pbf") != std::string::npos);
}
static Client* esp_http_client_init(const esp_http_client_config_t* options) {
  assert(options->crt_bundle_attach && options->disable_auto_redirect);
  assert(options->timeout_ms == 3000 && options->buffer_size == 1024);
  checkUrl(options->url);
  assert(std::string(options->user_agent).find("xiaoBreezeGSflat/") == 0);
  sent.clear();
  ++connections;
  return new Client{*options};
}
static esp_err_t esp_http_client_set_url(Client*, const char* url) {
  checkUrl(url);
  return ESP_OK;
}
static void esp_http_client_set_header(Client*, const char* key, const char* value) {
  sent[key] = value;
}
static void esp_http_client_delete_header(Client*, const char* key) { sent.erase(key); }
static esp_err_t esp_http_client_open(Client* client, int) {
  if (failOpens > 0) { --failOpens; return ESP_FAIL; }
  client->offset = 0;
  ++downloads;
  return ESP_OK;
}
static int64_t esp_http_client_fetch_headers(Client* client) {
  for (const auto& pair : headers) {
    esp_http_client_event_t event{HTTP_EVENT_ON_HEADER, client->options.user_data,
                                 pair.first.c_str(), pair.second.c_str()};
    client->options.event_handler(&event);
  }
  return responseLength == -2 ? int64_t(payload.size()) : responseLength;
}
static int esp_http_client_get_status_code(Client*) { return http; }
static int esp_http_client_read(Client* client, char* output, int capacity) {
  clockUs += readUs;
  const auto count = std::min(payload.size()-client->offset, size_t(capacity));
  memcpy(output, payload.data()+client->offset, count);
  client->offset += count;
  return int(count);
}
static bool esp_http_client_is_complete_data_received(Client* client) {
  return complete && client->offset == payload.size();
}
static void esp_http_client_close(Client*) {}
static void esp_http_client_cleanup(Client* client) { ++cleanups; delete client; }
static void* heap_caps_malloc(size_t size, int capabilities) {
  assert(capabilities == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (failAlloc) return nullptr;
  void* memory = malloc(size);
  assert(memory);
  allocations[memory] = size;
  return memory;
}
static void* heap_caps_calloc(size_t count, size_t size, int capabilities) {
  void* memory = heap_caps_malloc(count*size, capabilities);
  if (memory) memset(memory, 0, count*size);
  return memory;
}
static void trackedFree(void* memory) {
  if (memory) { assert(allocations.erase(memory) == 1); free(memory); }
}
namespace flat {
bool decodeVectorMap(const void*, size_t, uint8_t* mono, MapPlaces& places, char* error, size_t size) {
  places.count = 1;
  places.items[0].x = places.items[0].y = 128;
  strcpy(places.items[0].name, "Testort");
  if (decodeOk) memset(mono, 0xff, 8192);
  else {
    places.count = 0;  // like the real decoder on failure
    snprintf(error, size, "bad PNG");
  }
  return decodeOk;
}
}
#define free trackedFree
#define time mockTime
#include "maps_runtime.inc"
#undef time
#undef free

static void reset() {
  if (state) {
    for (auto& tile : state->cache) trackedFree(tile.pixels);
    trackedFree(state->front);
    state->~MapState();
    trackedFree(state);
    state = nullptr;
  }
  dropConnection();
  assert(connections == cleanups);
  assert(allocations.empty() && lockDepth == 0);
  headers.clear();
  sent.clear();
  clockMs = 1000;
  clockUs = readUs = 0;
  clockTime = 1800000000;
  complete = decodeOk = wifiConnected = runNetwork = true;
  otaBusy = otaUploadInProgress = failAlloc = false;
  responseLength = -2;
  failOpens = 0;
  netAllowance = -1;
  http = 200;
  payload = "PNG";
}

static flat::Snapshot favorite(double lat = 50, double lon = 8) {
  flat::Snapshot s;
  s.config.enabled = true;
  s.config.ogn[0].enabled = true;
  strcpy(s.config.ogn[0].callsign, "FLRABCDEF");
  s.ogn[0].available = true;
  s.ogn[0].lat = lat;
  s.ogn[0].lon = lon;
  s.now = s.ogn[0].timestamp = clockTime;
  s.ognCount = 1;
  return s;
}

static void ready() {
  const int before = downloads, links = connections;
  mapsTick();
  assert(state->front && state->front[100] == 0xff);
  // Every missing tile loads in one pass over a single kept-alive connection,
  // which is closed once the assembly is done. This view spans one tile.
  const int core = downloads;
  assert(core-before >= 1);
  assert(connections-links == 1);
  // The next otherwise idle tick prefetches the spare one-tile ring around
  // the view over one further connection, so a later recentre needs no
  // download at all.
  mapsTick();
  clockMs += 1000;
  assert(downloads > core);
  assert(connections-links == 2);
  assert(connections == cleanups);
}

int main() {
  for (double lat : {0.0, 50.0, 80.0, -50.0}) {
    for (double lon : {8.0, 179.999, -179.999}) {
      const auto view = flat::favoriteMap(lat, lon);
      assert(view.valid && view.step > 0 && view.step <= 1);
      assert(flat::mapContains(view, lat, lon, 64));
      const double ground = flat::MAP_CIRCUMFERENCE*std::cos(lat*M_PI/180)/
          (256U << view.zoom)*view.step*flat::MAP_WIDTH;
      assert(std::abs(ground-10000) < 20);
      const auto point = flat::mapPixel(view, lat, lon);
      const auto north = flat::mapPixel(view, lat+0.001, lon);
      const auto east = flat::mapPixel(view, lat, lon+0.001 > 180 ? lon-0.001 : lon+0.001);
      assert(north.y < point.y && std::abs(north.x-point.x) < 0.001);
      assert(std::abs(east.y-point.y) < 0.001);
    }
  }
  assert(!flat::favoriteMap(NAN, 8).valid && !flat::favoriteMap(90, 8).valid);
  for (int interval : {30, 60, 120}) {
    auto rotating = favorite();
    rotating.targetCount = 1;
    rotating.ognCount = flat::FAVORITES;
    rotating.config.widgets.intervalSeconds = interval;
    for (int i = 0; i < flat::FAVORITES; ++i) {
      rotating.ognOrder[i] = i;
      rotating.config.ogn[i].enabled = true;
      rotating.ogn[i] = rotating.ogn[0];
    }
    unsigned seen = 0;
    for (uint32_t t = 0; t < 2400000; t += 10000) {
      rotating.elapsedMs = t;
      if (flat::displayPage(rotating).kind == flat::DisplayPageKind::Ogn)
        seen |= 1U << flat::ognMapFavorite(rotating);
    }
    assert(seen == (1U << flat::FAVORITES)-1);
  }
  auto crossing = flat::favoriteMap(50, 179.999);
  assert(flat::mapContains(crossing, 50, -179.999));

  mapsBegin();
  auto s = favorite();
  mapsRequest(s);
  const int networkBefore = downloads;
  wifiConnected = false;
  mapsTick();
  wifiConnected = true;
  otaBusy = true;
  mapsTick();
  otaBusy = false;
  assert(downloads == networkBefore);
  ready();
  assert(receiveTicks > 0 && connections == cleanups);
  for (auto& tile : state->cache) tile.places.count = 0;
  for (int i = 0; i < 6; ++i) {
    const int wx = int(state->ready.left+(i%2 ? 262 : 90)*state->ready.step);
    const int wy = int(state->ready.top+(80+i/2*80)*state->ready.step);
    auto& tile = tileFor(state->ready.zoom, wx/256, wy/256);
    auto& place = tile.places.items[tile.places.count++];
    place.x = wx & 255;
    place.y = wy & 255;
    place.rank = i;
    snprintf(place.name, sizeof(place.name), "Ort %d", i);
  }
  state->frontExpires = clockTime-1;
  clockMs += 61000;
  mapsRequest(s);
  mapsTick();
  assert(mapsLock(s));
  assert(s.map.places && s.map.places->count == flat::MAP_VIEW_PLACES);
  for (int i = 0; i < flat::MAP_VIEW_PLACES; ++i)
    assert(s.map.places->items[i].rank == i);
  mapsUnlock();
  const int initialDownloads = downloads;
  for (int i = 0; i < 15; ++i) mapsTick();
  assert(downloads == initialDownloads);
  s.ogn[0].lat += 0.001;
  const auto view = state->requested;
  mapsRequest(s);
  assert(flat::sameMap(view, state->requested));
  assert(mapsLock(s));
  assert(s.map.pixels && !s.map.error[0]);
  assert(s.map.places && s.map.places->count <= flat::MAP_VIEW_PLACES);
  mapsUnlock();
  s.config.ogn[1].enabled = true;
  s.ogn[1] = s.ogn[0];
  s.ogn[1].lon = 9;
  s.ognOrder[1] = 1;
  s.ognCount = 2;
  s.elapsedMs = 60000;  // reception round: group image, first and second OGN pilot
  assert(flat::ognMapFavorite(s) == 1);
  s.ogn[1].available = false;
  assert(flat::ognMapFavorite(s) == -1);
  s.ognCount = 1;
  s.ogn[0].available = false;
  mapsRequest(s);
  assert(!state->requested.valid);
  assert(mapsLock(s) && !s.map.pixels);
  mapsUnlock();
  const auto cached = allocations.size();
  mapsTick();
  assert(downloads == initialDownloads && allocations.size() == cached);
  s = favorite();
  mapsRequest(s);
  mapsTick();
  assert(downloads == initialDownloads);
  s.now += 180;
  mapsRequest(s);
  assert(!state->requested.valid);
  s = favorite();
  mapsRequest(s);
  s.notice.visible = true;
  mapsRequest(s);
  // A visible notice no longer suppresses the map: it keeps loading behind
  // the notice so the OGN page is ready once the notice is dismissed.
  assert(state->requested.valid);
  s.notice.visible = false;
  mapsRequest(s);
  clockMs += 180001;
  mapsTick();
  assert(downloads == initialDownloads);
  reset();

  // A view across tile borders: four tiles in one tick over one connection,
  // instead of a second of waiting plus a TLS handshake per tile. The spare
  // ring (12 neighbours) follows on the next otherwise idle tick.
  s = favorite(46.03, 7.0);
  mapsRequest(s);
  {
    const int before = downloads, links = connections;
    mapsTick();
    assert(state->front);
    assert(downloads-before == 4 && connections-links == 1);
    mapsTick();
    assert(downloads-before == 16 && connections-links == 2);
    assert(connections == cleanups);
    mapsTick();
    assert(downloads-before == 16);  // ring complete; ticks stay idle
  }
  reset();

  // Preload: a fresh favourite starts loading while the radar page (or any
  // other page) is on the panel; the OGN page then opens with the finished
  // image and no further download.
  s = favorite();
  s.targetCount = 1;
  s.elapsedMs = 30000;  // the radar page follows the group image
  assert(flat::displayPage(s).kind == flat::DisplayPageKind::Radar);
  mapsRequest(s);
  assert(state->requested.valid);
  ready();
  {
    const int preloaded = downloads;
    s.targetCount = 0;
    assert(flat::displayPage(s).kind == flat::DisplayPageKind::Ogn);
    mapsRequest(s);
    mapsTick();
    assert(downloads == preloaded);
    assert(mapsLock(s) && s.map.pixels && !s.map.error[0]);
    mapsUnlock();
    // A pilot far away requests a different view; the prefetched image is
    // never presented for it.
    s.ogn[0].lat = 47;
    s.ogn[0].lon = 11;
    mapsRequest(s);
    assert(mapsLock(s) && !s.map.pixels);
    mapsUnlock();
  }
  reset();

  // Recentring on a pilot who leaves the central margin assembles entirely
  // from the prefetched ring: no download before the new front is ready.
  // This fails without the speculative ring.
  s = favorite();
  mapsRequest(s);
  ready();
  {
    auto firstColumn = [](const flat::MapView& v) { return int(std::floor(v.left/256)); };
    auto lastColumn = [](const flat::MapView& v) {
      return int(std::floor((v.left+(flat::MAP_WIDTH-1)*v.step)/256));
    };
    const int oldFirst = firstColumn(state->ready), oldLast = lastColumn(state->ready);
    double lon = 8;
    // Move east (same quantised latitude keeps zoom and step identical)
    // until the view needs a tile column it never displayed before.
    while (firstColumn(state->requested) == oldFirst &&
           lastColumn(state->requested) == oldLast) {
      while (flat::mapContains(state->requested, 50, lon, 64)) lon += 0.005;
      s.ogn[0].lon = lon;
      mapsRequest(s);
      const int cachedCore = downloads;
      mapsTick();  // the shifted view assembles offline from cache and ring
      assert(downloads == cachedCore);
      assert(state->front && flat::sameMap(state->ready, state->requested));
      mapsTick();  // the ring tops up eastwards for the next shift
    }
    assert(mapsLock(s) && s.map.pixels && !s.map.error[0]);
    mapsUnlock();
    // The ring tiles promoted into the view are no longer speculative.
    for (auto& tile : state->cache)
      if (tile.pixels && tile.zoom == state->ready.zoom &&
          tile.x >= firstColumn(state->ready) && tile.x <= lastColumn(state->ready))
        assert(!tile.speculative ||
               tile.y < int(std::floor(state->ready.top/256)) ||
               tile.y > int(std::floor((state->ready.top+
                   (flat::MAP_HEIGHT-1)*state->ready.step)/256)));
  }
  reset();

  // A busy net task or OTA interrupts the spare ring without any failure
  // state or 5min backoff; later ticks resume and finish it. The published
  // front stays available throughout.
  s = favorite();
  mapsRequest(s);
  mapsTick();
  assert(state->front);
  {
    const int core = downloads;
    netAllowance = 2;  // two ring tiles, then the net task is busy
    mapsTick();
    assert(downloads == core+2 && !state->failed && !state->error[0]);
    assert(mapsLock(s) && s.map.pixels);
    mapsUnlock();
    otaBusy = true;  // OTA pauses even speculative work
    netAllowance = -1;
    mapsTick();
    assert(downloads == core+2);
    otaBusy = false;
    mapsTick();  // closes the leftover connection, resumes the ring
    mapsTick();
    const int ring = downloads;
    assert(ring > core+2);
    mapsTick();
    assert(downloads == ring);  // complete; ticks stay idle
  }
  reset();

  // Spare ring tiles only ever evict empty or other spare slots, never the
  // recently assembled view of this or another favourite.
  s = favorite();
  mapsRequest(s);
  ready();
  {
    int views = 0;
    for (auto& tile : state->cache) views += tile.pixels && !tile.speculative;
    assert(views >= 1);
    for (int i = 0; i < CACHE_TILES+8; ++i) {
      auto& spare = tileFor(10, 100+i, 200, true);
      if (!spare.pixels)
        spare.pixels = static_cast<uint8_t*>(
            heap_caps_malloc(8192, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    }
    int survivors = 0;
    for (auto& tile : state->cache) survivors += tile.pixels && !tile.speculative;
    assert(survivors == views);
  }
  reset();

  Tile tile;
  tile.zoom = 12;
  tile.x = 1;
  tile.y = 2;
  headers = {{"Cache-Control", "public, max-age=42"}, {"Age", "2"}, {"ETag", "\"one\""}};
  auto direct = [&](bool expected) {
    uint8_t* body = nullptr;
    size_t size = 0;
    Response response;
    bool unchanged = false;
    char error[96] = {};
    assert(download(tile, body, size, response, unchanged, error, sizeof(error)) == expected);
    if (expected) assert(response.maxAge == 42 && response.age == 2);
    else assert(error[0] && !connection);  // failures tear the connection down
    trackedFree(body);
    dropConnection();
    assert(connections == cleanups);
  };
  direct(true);
  responseLength = MAX_BODY+1;
  direct(false);
  responseLength = -1;
  direct(false);
  responseLength = 0;  // chunked / unknown length, with completeness verification
  direct(true);
  payload.assign(MAX_BODY+1, 'x');
  direct(false);
  payload = "PNG";
  responseLength = 2;
  direct(false);
  responseLength = 0;
  failAlloc = true;
  direct(false);
  failAlloc = false;
  complete = false;
  direct(false);
  complete = true;
  readUs = 13000000;
  direct(false);
  readUs = 0;
  http = 429;
  direct(false);
  http = 200;
  headers["Cache-Control"] = "no-store";
  direct(false);
  reset();

  s = favorite();
  headers = {{"Cache-Control", "max-age=0"}, {"ETag", "\"one\""}};
  mapsRequest(s);
  ready();
  clockMs += 61000;
  mapsRequest(s);
  http = 304;
  const int before = downloads;
  for (int i = 0; i < 12; ++i) {
    mapsTick();
    ++clockMs;
    if (!state->rebuilding && downloads > before) break;
  }
  assert(downloads > before && !state->rebuilding);
  assert(sent["If-None-Match"] == "\"one\"");
  reset();

  // A failed refresh keeps the cached tile, so it must keep that tile's labels too.
  s = favorite();
  headers = {{"Cache-Control", "max-age=0"}, {"ETag", "\"one\""}};
  mapsRequest(s);
  ready();
  int labelled = 0, kept = 0;
  for (auto& tile : state->cache) labelled += tile.pixels && tile.places.count == 1;
  assert(labelled > 0);
  decodeOk = false;
  clockMs += 61000;
  mapsRequest(s);
  mapsTick();
  assert(state->failed);
  for (auto& tile : state->cache)
    kept += tile.pixels && tile.places.count == 1 && !strcmp(tile.places.items[0].name, "Testort");
  assert(kept == labelled);
  reset();

  s = favorite();
  mapsRequest(s);
  http = 503;
  mapsTick();
  const int failed = downloads;
  assert(state->failed && state->error[0]);
  mapsTick();
  assert(downloads == failed);
  clockMs += 300001;
  mapsRequest(s);
  mapsTick();
  assert(downloads == failed+1);
  reset();

  // A busy net task is no service failure: no 5min pause, the next tick loads.
  s = favorite();
  mapsRequest(s);
  runNetwork = false;
  mapsTick();
  assert(state && !state->failed && !state->front);
  runNetwork = true;
  ready();
  reset();

  // The server may drop the kept-alive connection between tiles: one silent
  // reconnect finishes the batch instead of failing it.
  {
    Tile first, second;
    first.zoom = second.zoom = 12;
    first.x = 1;
    second.x = 2;
    first.y = second.y = 2;
    uint8_t* body = nullptr;
    size_t size = 0;
    Response response;
    bool unchanged = false;
    char error[96] = {};
    assert(download(first, body, size, response, unchanged, error, sizeof(error)));
    trackedFree(body);
    assert(connection);  // kept alive for the next tile
    const int links = connections;
    failOpens = 1;
    body = nullptr;
    size = 0;
    Response retried;
    assert(download(second, body, size, retried, unchanged, error, sizeof(error)));
    trackedFree(body);
    assert(connections == links+1);
    dropConnection();
    assert(connections == cleanups && !connection);
  }
  reset();
  s = favorite();
  failAlloc = true;
  mapsRequest(s);
  assert(!state && mapsLock(s));
  assert(!s.map.pixels && strstr(s.map.error, "PSRAM"));
  mapsUnlock();
  reset();
  printf("map geometry, privacy, cache, deadlines, HTTPS bounds and PSRAM errors: ok\n");
}
