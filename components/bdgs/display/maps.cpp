#include "maps.h"

#include <Arduino.h>
#include <algorithm>
#include <ctype.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "bd_net.h"
#include "bd_state.h"
#include "ota_gs.h"
#include "widget_svg.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace {
constexpr int CACHE_TILES = 64;
constexpr size_t MAX_BODY = 262144;
struct Tile {
  int zoom = -1, x = 0, y = 0;
  uint8_t* pixels = nullptr;
  flat::MapPlaces places;
  int64_t expires = 0, maxAge = 604800;
  uint32_t used = 0, checked = 0;
  bool speculative = false;  // spare ring tile; first choice for eviction
  char etag[128] = {}, modified[64] = {};
};
struct MapState {
  Tile cache[CACHE_TILES];
  flat::MapView requested, ready;
  uint8_t* front = nullptr;
  char error[96] = {};
  uint32_t generation = 1, useCounter = 0, requestedAt = 0, lifetimeMs = 0;
  uint32_t renderedAt = 0, failedAt = 0;
  bool failed = false, rebuilding = false, ringDone = false;
  int64_t frontExpires = 0;
};
MapState* state = nullptr;
SemaphoreHandle_t mutex = nullptr;
const char* startupError = "Kartendienst nicht verfuegbar";

struct Response {
  int64_t maxAge = 604800, expires = -1, age = 0;
  char etag[128] = {}, modified[64] = {};
  bool noStore = false, hasMaxAge = false, hasEtag = false, hasModified = false;
};

// One kept-alive HTTPS connection serves every tile of an assembly: the TLS
// handshake dominated the per-tile cost. Only the net task touches it, and
// mapsTick (a single task) is the only driver, so no lock is needed. The
// handler reads through this slot because the client outlives one response.
esp_http_client_handle_t connection = nullptr;
Response* currentResponse = nullptr;

esp_err_t header(esp_http_client_event_t* event) {
  if (event->event_id != HTTP_EVENT_ON_HEADER) return ESP_OK;
  auto& response = **static_cast<Response**>(event->user_data);
  const char* value = event->header_value;
  if (!strcasecmp(event->header_key, "ETag")) {
    response.hasEtag = true;
    snprintf(response.etag, sizeof(response.etag), "%s",
             strlen(value) < sizeof(response.etag) ? value : "");
  } else if (!strcasecmp(event->header_key, "Last-Modified")) {
    response.hasModified = true;
    snprintf(response.modified, sizeof(response.modified), "%s",
             strlen(value) < sizeof(response.modified) ? value : "");
  } else if (!strcasecmp(event->header_key, "Age")) {
    char* end = nullptr;
    const auto age = strtoll(value, &end, 10);
    if (end != value && !*end && age >= 0 && age <= UINT32_MAX) response.age = age;
  } else if (!strcasecmp(event->header_key, "Expires")) {
    struct tm date = {};
    const char* end = strptime(value, "%a, %d %b %Y %H:%M:%S GMT", &date);
    const int year = date.tm_year+1900;
    if (end && !*end && year >= 1970 && year < 10000 &&
        date.tm_mon >= 0 && date.tm_mon < 12) {
      const int months[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
      const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
      const int days = (year-1970)*365+(year-1)/4-(year-1)/100+(year-1)/400-477+
          months[date.tm_mon]+(leap && date.tm_mon > 1 ? 1 : 0)+date.tm_mday-1;
      response.expires = int64_t(days)*86400+date.tm_hour*3600+date.tm_min*60+date.tm_sec;
    }
  } else if (!strcasecmp(event->header_key, "Cache-Control")) {
    char control[256];
    if (strlen(value) >= sizeof(control)) { response.noStore = true; return ESP_OK; }
    snprintf(control, sizeof(control), "%s", value);
    for (char* c = control; *c; ++c) *c = char(tolower(static_cast<unsigned char>(*c)));
    const char* at = strstr(control, "max-age=");
    if (at && (at == control || at[-1] == ' ' || at[-1] == ',')) {
      const char* number = at+8;
      if (*number == '"') ++number;
      char* end = nullptr;
      const auto seconds = strtoll(number, &end, 10);
      if (end != number && seconds >= 0 && seconds <= UINT32_MAX) {
        response.maxAge = seconds;
        response.hasMaxAge = true;
      }
    }
    if (strstr(control, "no-cache")) {
      response.maxAge = 0;
      response.hasMaxAge = true;
    }
    response.noStore = response.noStore || strstr(control, "no-store");
  }
  return ESP_OK;
}

// Drops the kept-alive connection; from the net task only.
void dropConnection() {
  if (!connection) return;
  esp_http_client_close(connection);
  esp_http_client_cleanup(connection);
  connection = nullptr;
}

// Closes the kept-alive connection between assemblies. When the net task is
// busy the handle simply stays; the next mapsTick tries again or reuses it.
void disconnect() {
  if (!connection) return;
  bd_net_run([]() { dropConnection(); }, 250);
}

bool download(Tile& tile, uint8_t*& body, size_t& bodySize, Response& response,
              bool& unchanged, char* error, size_t size) {
  char url[128];
  snprintf(url, sizeof(url), "https://tiles.openfreemap.org/planet/latest/%d/%d/%d.pbf",
           tile.zoom, tile.x, tile.y);
  currentResponse = &response;
  for (int attempt = 0; ; ++attempt) {
    const bool reused = connection != nullptr;
    if (!reused) {
      esp_http_client_config_t options = {};
      options.url = url;
      options.user_agent = "xiaoBreezeGSflat/0.7.5-flat.35-testneobeta2 (+https://github.com/AJ-alexx/xiaoBreezeGSflat)";
      options.crt_bundle_attach = esp_crt_bundle_attach;
      options.timeout_ms = 3000;
      options.buffer_size = options.buffer_size_tx = 1024;
      options.disable_auto_redirect = true;
      options.event_handler = header;
      options.user_data = &currentResponse;
      connection = esp_http_client_init(&options);
      if (!connection) { snprintf(error, size, "Kein Speicher fuer Karten-HTTPS"); return false; }
    } else if (esp_http_client_set_url(connection, url) != ESP_OK) {
      snprintf(error, size, "Karten-URL abgelehnt");
      dropConnection();
      return false;
    }
    // Conditional headers stick to the reused client; absent values must clear them.
    if (tile.pixels && tile.etag[0])
      esp_http_client_set_header(connection, "If-None-Match", tile.etag);
    else esp_http_client_delete_header(connection, "If-None-Match");
    if (tile.pixels && tile.modified[0])
      esp_http_client_set_header(connection, "If-Modified-Since", tile.modified);
    else esp_http_client_delete_header(connection, "If-Modified-Since");
    const int64_t began = esp_timer_get_time();
    esp_err_t result = esp_http_client_open(connection, 0);
    if (result != ESP_OK && reused && attempt == 0) {
      // The server dropped the kept-alive connection between tiles: reconnect once.
      dropConnection();
      continue;
    }
    bool ok = false;
    int http = 0;
    const char* failure = nullptr;
    if (result == ESP_OK) {
      const int64_t length = esp_http_client_fetch_headers(connection);
      http = esp_http_client_get_status_code(connection);
      bd_net_receive_tick();
      unchanged = http == 304 && tile.pixels;
      if (response.noStore) failure = "Dienst erlaubt keinen Kartencache";
      else if (unchanged) ok = true;
      else if (length >= 0 && length <= int64_t(MAX_BODY) && http == 200) {
        const size_t capacity = length ? size_t(length) : MAX_BODY;
        body = static_cast<uint8_t*>(
            heap_caps_malloc(capacity, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!body) failure = "Kein PSRAM fuer Karten-Download";
        else {
          int count = 0;
          bool tooLarge = false;
          do {
            if (otaUploadInProgress || ota_gs_busy()) {
              failure = "Karte wartet auf OTA-Ende";
              count = -1;
              break;
            }
            const size_t room = capacity-bodySize;
            char extra = 0;
            char* target = room ? reinterpret_cast<char*>(body+bodySize) : &extra;
            count = esp_http_client_read(connection, target,
                                         room ? std::min(room, size_t(1024)) : 1);
            bd_net_receive_tick();
            if (count > 0) {
              if (!room || size_t(count) > room) { tooLarge = true; break; }
              bodySize += count;
            }
          } while (count > 0 && esp_timer_get_time()-began < 12000000);
          ok = !tooLarge && count >= 0 && esp_timer_get_time()-began < 12000000 &&
              esp_http_client_is_complete_data_received(connection) && bodySize;
          if (!ok && !failure) failure = tooLarge ? "Kachel groesser als Antwortlimit" :
              "Kachel unvollstaendig / Zeitlimit";
        }
      } else failure = http == 200 ? "Kachel groesser als 256 KiB / Headerfehler" : "HTTP-Fehler";
    }
    if (ok) return true;  // keep the connection alive for the next tile
    snprintf(error, size, "Karte HTTP %d: %s", http,
             failure ? failure : esp_err_to_name(result));
    dropConnection();
    return false;
  }
}

bool active() {
  return state->requested.valid && millis()-state->requestedAt < state->lifetimeMs;
}

bool wanted(uint32_t generation) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  const bool same = active() && state->generation == generation;
  xSemaphoreGive(mutex);
  return same;
}

Tile& tileFor(int zoom, int x, int y, bool speculative = false) {
  const int tiles = 1 << zoom;
  x = (x % tiles+tiles) % tiles;
  for (auto& tile : state->cache)
    if (tile.zoom == zoom && tile.x == x && tile.y == y) {
      tile.used = ++state->useCounter;
      if (!speculative) tile.speculative = false;  // promoted into a view
      return tile;
    }
  // Empty slots go first, then spare ring tiles, then the least recently used
  // view tile: speculative work never evicts the assembled views, so several
  // favourites keep their maps cached side by side.
  auto* tile = &*std::min_element(state->cache, state->cache+CACHE_TILES,
      [](const Tile& a, const Tile& b) {
        const int worthA = !a.pixels ? 0 : a.speculative ? 1 : 2;
        const int worthB = !b.pixels ? 0 : b.speculative ? 1 : 2;
        return worthA != worthB ? worthA < worthB : a.used < b.used;
      });
  free(tile->pixels);
  *tile = Tile();
  tile->zoom = zoom;
  tile->x = x;
  tile->y = y;
  tile->used = ++state->useCounter;
  tile->speculative = speculative;
  return *tile;
}

enum class Fetch { Ok, Failed, Transient };

Fetch fetch(Tile& tile, uint32_t generation, char* error, size_t size) {
  uint8_t* body = nullptr;
  size_t length = 0;
  Response response;
  bool ok = false, unchanged = false, transient = false;
  const bool ran = bd_net_run([&]() {
    if (ota_gs_busy() || otaUploadInProgress) {
      snprintf(error, size, "Karte wartet auf OTA-Ende");
      transient = true;
    } else if (wanted(generation))
      ok = download(tile, body, length, response, unchanged, error, size);
    else
      transient = true;  // the view moved on; no service failure to back off from
  }, 250);
  if (!ran) { snprintf(error, size, "Karte: Netzwerk beschaeftigt"); transient = true; }
  uint8_t* pixels = nullptr;
  // Decoded apart from the cache: a failed refresh keeps the old roads and labels together.
  flat::MapPlaces places;
  if (ok && !unchanged) {
    pixels = static_cast<uint8_t*>(heap_caps_malloc(8192, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!pixels) { ok = false; snprintf(error, size, "Kein PSRAM fuer Kartenkachel"); }
    else ok = flat::decodeVectorMap(body, length, pixels, places, error, size);
  }
  free(body);
  if (!ok) { free(pixels); return transient ? Fetch::Transient : Fetch::Failed; }
  if (!unchanged) { free(tile.pixels); tile.pixels = pixels; tile.places = places; }
  const auto now = time(nullptr);
  if (unchanged && !response.hasMaxAge && response.expires < 0)
    response.maxAge = tile.maxAge;
  tile.maxAge = !response.hasMaxAge && response.expires >= 0 ?
      std::max(int64_t(0), response.expires-now) : response.maxAge;
  tile.expires = now+std::max(int64_t(0), tile.maxAge-response.age);
  tile.checked = generation;
  if (!unchanged || response.hasEtag) snprintf(tile.etag, sizeof(tile.etag), "%s", response.etag);
  if (!unchanged || response.hasModified)
    snprintf(tile.modified, sizeof(tile.modified), "%s", response.modified);
  return Fetch::Ok;
}

// Loads the one-tile ring around the finished view, so that re-centring on a
// moving pilot (or the next zoom-identical request nearby) assembles from the
// cache without any download. Purely speculative: it runs only after the
// front is published and fresh, never touches the front or the 5min failure
// backoff, pauses for OTA or a busy net task until the next tick, and gives
// up for this generation on the first service error. Each tile is its own
// net-task job, so OGN, ntfy, weather and reconnects interleave between tiles.
void prefetchRing(const flat::MapView& view, uint32_t generation) {
  const int firstX = int(floor(view.left/256)), firstY = int(floor(view.top/256));
  const int lastX = int(floor((view.left+(flat::MAP_WIDTH-1)*view.step)/256));
  const int lastY = int(floor((view.top+(flat::MAP_HEIGHT-1)*view.step)/256));
  for (int ty = firstY-1; ty <= lastY+1; ++ty) {
    if (ty < 0 || ty >= (1 << view.zoom)) continue;
    for (int tx = firstX-1; tx <= lastX+1; ++tx) {
      if (ty >= firstY && ty <= lastY && tx >= firstX && tx <= lastX) continue;
      if (!wanted(generation)) { disconnect(); return; }
      auto& tile = tileFor(view.zoom, tx, ty, true);
      if (tile.pixels && !(tile.expires <= time(nullptr) && tile.checked != generation))
        continue;
      char error[96] = {};
      const Fetch result = fetch(tile, generation, error, sizeof(error));
      if (result == Fetch::Transient) { disconnect(); return; }  // next tick resumes
      if (result == Fetch::Failed) {
        ESP_LOGW("maps", "Vorladen einer Nachbarkachel beendet: %s", error);
        ty = lastY+2;
        break;
      }
    }
  }
  disconnect();
  xSemaphoreTake(mutex, portMAX_DELAY);
  if (state->generation == generation) state->ringDone = true;
  xSemaphoreGive(mutex);
}
}

void mapsBegin() {
  mutex = xSemaphoreCreateMutex();
  if (!mutex) ESP_LOGE("maps", "Kein Speicher fuer Kartenmutex");
}

void mapsRequest(const flat::Snapshot& snapshot) {
  if (!mutex) return;
  xSemaphoreTake(mutex, portMAX_DELAY);
  const int favorite = flat::ognMapFavorite(snapshot);
  flat::MapView next;
  // The map of the next displayable fresh favourite loads even while another
  // page or a notice is on the panel, so opening the OGN page shows it at
  // once. Without a fresh favourite (or with the display off) nothing loads.
  if (snapshot.config.enabled && favorite >= 0) {
    const auto& p = snapshot.ogn[favorite];
    next = flat::favoriteMap(p.lat, p.lon);
    if (next.valid && !state) {
      void* memory = heap_caps_malloc(sizeof(MapState), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      if (memory) state = new(memory) MapState();
      else startupError = "Kein PSRAM fuer Kartencache";
    }
    if (state && next.valid) {
      // Re-centre only when the pilot leaves the central ~6 km.
      if (flat::mapContains(state->requested, p.lat, p.lon, 64) &&
          state->requested.zoom == next.zoom)
        next = state->requested;
      else if (flat::mapContains(state->ready, p.lat, p.lon, 64) &&
               state->ready.zoom == next.zoom)
        next = state->ready;
      state->requestedAt = millis();
      state->lifetimeMs = uint32_t(flat::OGN_TTL_SECONDS-
          std::max(int64_t(0), snapshot.now-p.timestamp))*1000;
    }
  }
  if (state && !flat::sameMap(state->requested, next)) {
    state->requested = next;
    ++state->generation;
    state->rebuilding = false;
    state->ringDone = false;
  }
  xSemaphoreGive(mutex);
}

void mapsTick() {
  if (!mutex) return;
  disconnect();  // left over when the net task was busy at the end of a batch
  xSemaphoreTake(mutex, portMAX_DELAY);
  if (!state || !active() || !wifiConnected || time(nullptr) <= 1700000000 ||
      otaUploadInProgress || ota_gs_busy() ||
      (state->failed && millis()-state->failedAt < 300000)) {
    xSemaphoreGive(mutex);
    return;
  }
  const auto view = state->requested;
  const bool current = state->front && flat::sameMap(view, state->ready);
  if (current && !state->rebuilding &&
      (time(nullptr) < state->frontExpires || millis()-state->renderedAt < 60000)) {
    // The displayed view is done; spend the otherwise idle tick on the ring.
    const bool ring = !state->ringDone;
    const uint32_t generation = state->generation;
    xSemaphoreGive(mutex);
    if (ring) prefetchRing(view, generation);
    return;
  }
  if (current && !state->rebuilding) {
    // Expired tiles with no-cache must be revalidated for this assembly.
    ++state->generation;
    state->rebuilding = true;
    state->ringDone = false;
  }
  const uint32_t generation = state->generation;
  xSemaphoreGive(mutex);
  const int firstX = int(floor(view.left/256)), firstY = int(floor(view.top/256));
  const int lastX = int(floor((view.left+(flat::MAP_WIDTH-1)*view.step)/256));
  const int lastY = int(floor((view.top+(flat::MAP_HEIGHT-1)*view.step)/256));
  Tile* tiles[3][3] = {};
  int64_t expires = INT64_MAX;
  // All missing or expired tiles load in this one pass over a shared
  // kept-alive connection; previously each tick fetched a single tile with
  // its own TLS handshake and the panel waited seconds per tile.
  for (int ty = firstY; ty <= lastY; ++ty) {
    if (ty < 0 || ty >= (1 << view.zoom)) continue;
    for (int tx = firstX; tx <= lastX; ++tx) {
      if (!wanted(generation)) { disconnect(); return; }
      auto& tile = tileFor(view.zoom, tx, ty);
      tiles[ty-firstY][tx-firstX] = &tile;
      if (!tile.pixels || (tile.expires <= time(nullptr) && tile.checked != generation)) {
        char error[96] = {};
        const Fetch result = fetch(tile, generation, error, sizeof(error));
        if (result != Fetch::Ok) {
          disconnect();
          // Transient local waits (busy net task, OTA, changed view) retry on
          // the next tick; only answers from the service earn the 5min pause.
          if (result == Fetch::Transient) return;
          xSemaphoreTake(mutex, portMAX_DELAY);
          if (active() && state->generation == generation) {
            state->failed = true;
            state->failedAt = millis();
            snprintf(state->error, sizeof(state->error), "%s", error);
            ESP_LOGW("maps", "%s; neuer Versuch in 5min", error);
          }
          xSemaphoreGive(mutex);
          return;
        }
      }
      expires = std::min(expires, tile.expires);
    }
  }
  disconnect();
  constexpr size_t imageBytes = flat::MAP_STRIDE*flat::MAP_HEIGHT;
  auto* output = static_cast<uint8_t*>(heap_caps_calloc(
      1, imageBytes+sizeof(flat::MapPlaces), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!output) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    state->failed = true;
    state->failedAt = millis();
    snprintf(state->error, sizeof(state->error), "Kein PSRAM fuer Kartenansicht");
    xSemaphoreGive(mutex);
    return;
  }
  for (int y = 0; y < flat::MAP_HEIGHT; ++y) {
    const int sy = int(floor(view.top+y*view.step));
    if (sy < 0 || sy >= (256 << view.zoom)) continue;
    for (int x = 0; x < flat::MAP_WIDTH; ++x) {
      const int sx = int(floor(view.left+x*view.step));
      const int tx = int(floor(double(sx)/256));
      const auto* tile = tiles[sy/256-firstY][tx-firstX];
      if (tile && tile->pixels &&
          (tile->pixels[(sy & 255)*32+(sx & 255)/8] & (0x80 >> (sx & 7))))
        output[y*flat::MAP_STRIDE+x/8] |= 0x80 >> (x & 7);
    }
  }
  auto& labels = *new (output+imageBytes) flat::MapPlaces();
  for (int chosen = 0; chosen < flat::MAP_VIEW_PLACES; ++chosen) {
    flat::MapPlace best;
    best.rank = UINT16_MAX;
    for (int ty = firstY; ty <= lastY; ++ty) {
      for (int tx = firstX; tx <= lastX; ++tx) {
        const auto* tile = tiles[ty-firstY][tx-firstX];
        if (!tile) continue;
        for (int i = 0; i < tile->places.count; ++i) {
          auto p = tile->places.items[i];
          if (p.rank >= best.rank) continue;
          p.x = int16_t(std::lround((tx*256+p.x-view.left)/view.step));
          p.y = int16_t(std::lround((ty*256+p.y-view.top)/view.step));
          if (p.x < 76 || p.x >= flat::MAP_WIDTH-76 || p.y < 30 ||
              p.y >= flat::MAP_HEIGHT-56) continue;
          bool clash = false;
          for (int j = 0; j < labels.count; ++j) {
            const auto& other = labels.items[j];
            if (!strcmp(p.name, other.name) ||
                (std::abs(p.x-other.x) < 152 && std::abs(p.y-other.y) < 28)) clash = true;
          }
          if (!clash) best = p;
        }
      }
    }
    if (best.rank == UINT16_MAX) break;
    labels.items[labels.count++] = best;
  }
  xSemaphoreTake(mutex, portMAX_DELAY);
  if (active() && state->generation == generation) {
    free(state->front);
    state->front = output;
    output = nullptr;
    state->ready = view;
    state->frontExpires = expires;
    state->renderedAt = millis();
    state->error[0] = '\0';
    state->failed = false;
    state->rebuilding = false;
  }
  xSemaphoreGive(mutex);
  free(output);
}

bool mapsLock(flat::Snapshot& snapshot) {
  snapshot.map = flat::MapImage();
  if (!mutex) {
    snprintf(snapshot.map.error, sizeof(snapshot.map.error), "%s", startupError);
    return false;
  }
  xSemaphoreTake(mutex, portMAX_DELAY);
  if (state && state->front && active() && flat::sameMap(state->requested, state->ready)) {
    snapshot.map.pixels = state->front;
    snapshot.map.places = reinterpret_cast<const flat::MapPlaces*>(
        state->front+flat::MAP_STRIDE*flat::MAP_HEIGHT);
    snapshot.map.view = state->ready;
  }
  const char* error = !state ? startupError :
      !state->requested.valid ? "Keine frische / darstellbare OGN-Position" :
      !wifiConnected ? "Karte: offline (ggf. letzter Kartenstand)" :
      time(nullptr) <= 1700000000 ? "Karte wartet auf NTP-Uhrzeit" :
      state->error[0] ? state->error : !snapshot.map.pixels ? "Karte wird kachelweise geladen" :
      time(nullptr) >= state->frontExpires ? "Letzter Kartenstand / Cache wird geprueft" : "";
  snprintf(snapshot.map.error, sizeof(snapshot.map.error), "%s", error);
  return true;
}

void mapsUnlock() { xSemaphoreGive(mutex); }
