#include "sites.h"
#include "sites_report.h"
#include "forecast.h"

#include <Preferences.h>
#include <algorithm>
#include <ctype.h>
#include <math.h>
#include <new>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace {

constexpr int NEARBY_PAGE = 20;   // settings list entries per request
constexpr int SEARCH_LIMIT = 20;  // favorite search results per request

struct SitesState {
  flat::SitesSelection selection;
  flat::SitesDiagrams diagrams;  // sites with their height-wind diagram page switched on
  flat::UserSitesDb userDb;  // edits of base records and user-created sites
  uint32_t revision = 0;  // bumped on every saved change
  // Chunked backup import: staged completely, committed only when the last
  // slice validated. A failing import never touches the stored database.
  flat::UserSitesDb* staging = nullptr;
  uint16_t stagingTotal = 0, stagingReceived = 0;
  // Cached view and bounded per-site forecasts live entirely in PSRAM.
  bool cacheValid = false;
  uint32_t cacheRevision = 0;
  double cacheLat = 0, cacheLon = 0;
  bool cacheStation = false;
  uint32_t cacheFingerprint = 0;
  uint32_t forecastRevision = 0, cacheForecastRevision = 0;
  int64_t cacheExpiry = 0, cacheComputedAt = 0;
  flat::SiteForecast forecasts[flat::SITES_MAX_ACTIVE];
  // The station's hourly winds and the coordinates they were fetched for.
  flat::StationWinds stationWinds;
  double stationLat = 1000, stationLon = 1000;
  flat::SitesView view;
};
SitesState* state = nullptr;
SemaphoreHandle_t mutex = nullptr;

struct LegacyUserSiteRecordV1 {
  uint32_t id;
  int32_t latE6, lonE6;
  uint16_t directions;
  uint8_t kind, flags;
  char name[flat::SITE_NAME_BYTES];
};
static_assert(sizeof(LegacyUserSiteRecordV1) == 16 + flat::SITE_NAME_BYTES,
              "Preserve the version-1 stored record layout.");

bool validSelection(flat::SitesSelection& config) {
  if (config.version != 2 || config.radiusKm < flat::SITES_RADIUS_MIN ||
      config.radiusKm > flat::SITES_RADIUS_MAX ||
      (config.hiddenKinds & ~(flat::SITE_HIDE_SLOPE | flat::SITE_HIDE_TOWING)) ||
      config.checkedCount > flat::SITES_MAX_CHECKED ||
      config.favoriteCount > flat::SITES_MAX_FAVORITES) return false;
  if (config.limitsConfigured &&
      !flat::validSiteLimits(config.minWind, config.maxWind, config.maxGust)) return false;
  return true;
}

// Well-formed UTF-8 without control characters; the panel and the web UI
// both rely on it. Returns the byte length, or -1 when unusable.
int validUtf8Name(const char* name) {
  if (!name) return -1;
  const unsigned char* c = reinterpret_cast<const unsigned char*>(name);
  int length = 0;
  while (*c) {
    if (*c < 0x20 || *c == 0x7F) return -1;  // control characters
    int follow = 0;
    if (*c < 0x80) follow = 0;
    else if ((*c & 0xE0) == 0xC0 && *c >= 0xC2) follow = 1;
    else if ((*c & 0xF0) == 0xE0) follow = 2;
    else if ((*c & 0xF8) == 0xF0) follow = 3;
    else return -1;
    for (int i = 1; i <= follow; ++i)
      if ((c[i] & 0xC0) != 0x80) return -1;
    c += 1 + follow;
    length += 1 + follow;
  }
  return length;
}

bool validUserRecord(const flat::UserSiteRecord& record) {
  if (!record.id ||
      (record.flags & ~uint8_t(flat::SITE_USER_CUSTOM | flat::SITE_USER_DELETED)))
    return false;
  if (record.deleted()) {
    // Tombstone of a deleted site: everything except the ID stays zeroed.
    return record.latE6 == 0 && record.lonE6 == 0 && record.directions == 0 &&
           record.kind == 0 && record.name[0] == '\0' &&
           record.elevationM == flat::SITE_ELEVATION_UNKNOWN;
  }
  if (record.kind != flat::SITE_TOWING && record.kind != flat::SITE_SLOPE) return false;
  if (record.latE6 < -90000000 || record.latE6 > 90000000 ||
      record.lonE6 < -180000000 || record.lonE6 > 180000000) return false;
  if (record.elevationM != flat::SITE_ELEVATION_UNKNOWN &&
      (record.elevationM < flat::SITE_ELEVATION_MIN ||
       record.elevationM > flat::SITE_ELEVATION_MAX)) return false;
  if (record.name[sizeof(record.name) - 1] != '\0') return false;
  const int length = validUtf8Name(record.name);
  if (length < 0) return false;
  if (record.custom() && !length) return false;  // custom sites need a name
  return true;
}

size_t userDbStoredSize(const flat::UserSitesDb& db) {
  return flat::SITES_USER_HEADER + sizeof(flat::UserSiteRecord) * size_t(db.count);
}

// Writes the overlay blob (only the used bytes). NVS replaces the key
// atomically: a failed or interrupted write keeps the previous blob.
bool persistUserDb(const flat::UserSitesDb& db) {
  Preferences storage;
  if (!storage.begin("flat_sites", false)) return false;
  const size_t size = userDbStoredSize(db);
  const bool saved = storage.putBytes("user1", &db, size) == size;
  storage.end();
  return saved;
}

bool loadUserDb(flat::UserSitesDb& db, Preferences& storage) {
  if (!storage.isKey("user1")) return true;  // nothing stored yet
  const size_t length = storage.getBytesLength("user1");
  if (length < flat::SITES_USER_HEADER || length > sizeof(db)) return false;
  if (storage.getBytes("user1", &db, flat::SITES_USER_HEADER) != flat::SITES_USER_HEADER)
    return false;
  if (db.version == 1) {
    const size_t legacyRecordSize = sizeof(LegacyUserSiteRecordV1);
    if (db.count > flat::SITES_USER_MAX ||
        length != flat::SITES_USER_HEADER + legacyRecordSize * size_t(db.count) ||
        !db.nextCustomId) return false;
    void* legacyMemory = heap_caps_malloc(length, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!legacyMemory) return false;
    const bool read = storage.getBytes("user1", legacyMemory, length) == length;
    if (!read) {
      heap_caps_free(legacyMemory);
      return false;
    }
    const auto* bytes = static_cast<const uint8_t*>(legacyMemory);
    db.version = 2;
    const auto* records = reinterpret_cast<const LegacyUserSiteRecordV1*>(
        bytes + flat::SITES_USER_HEADER);
    for (int i = 0; i < db.count; ++i) {
      flat::UserSiteRecord& target = db.records[i];
      target.id = records[i].id;
      target.latE6 = records[i].latE6;
      target.lonE6 = records[i].lonE6;
      target.directions = records[i].directions;
      target.kind = records[i].kind;
      target.flags = records[i].flags;
      memcpy(target.name, records[i].name, sizeof(target.name));
      target.elevationM = flat::SITE_ELEVATION_UNKNOWN;
      if (!target.custom() && !target.deleted()) {
        const int baseIndex = flat::siteIndexById(target.id);
        if (baseIndex >= 0) target.elevationM = flat::kSiteDb[baseIndex].elevationM;
      }
    }
    heap_caps_free(legacyMemory);
    for (int i = 0; i < db.count; ++i)
      if (!validUserRecord(db.records[i])) return false;
    const size_t upgradedSize = userDbStoredSize(db);
    if (storage.putBytes("user1", &db, upgradedSize) != upgradedSize)
      ESP_LOGW("sites", "Could not persist version-1 site database migration");
    return true;
  }
  if (db.version != 2 || db.count > flat::SITES_USER_MAX ||
      length != flat::SITES_USER_HEADER + sizeof(flat::UserSiteRecord) * size_t(db.count) ||
      storage.getBytes("user1", &db, length) != length || !db.nextCustomId) return false;
  for (int i = 0; i < db.count; ++i)
    if (!validUserRecord(db.records[i])) return false;
  return true;
}

// Collects IDs from a JSON array: deduped and bounded. Unknown IDs are a hard
// error so typed text or stale backups can never create phantom sites; a
// backup from a newer database must be re-selected via the search.
bool readIdList(JsonVariantConst value, const char* field, uint32_t* output,
                uint16_t& count, int capacity, char* error, size_t errorSize) {
  count = 0;
  if (value.isNull()) return true;  // absent field keeps the empty default
  JsonArrayConst list = value.as<JsonArrayConst>();
  if (list.isNull()) {
    snprintf(error, errorSize, "Fluggelaende: %s muss eine Liste von IDs sein.", field);
    return false;
  }
  for (JsonVariantConst entry : list) {
    if (!entry.is<uint32_t>()) {
      snprintf(error, errorSize, "Fluggelaende: %s enthaelt eine ungueltige ID.", field);
      return false;
    }
    const uint32_t id = entry.as<uint32_t>();
    if (flat::sitesEffectiveIndexById(id) < 0) {
      // Only real database sites (incl. user-created) can be watched.
      snprintf(error, errorSize,
               "Fluggelaende: unbekannte Gelaende-ID in %s - bitte ueber die Suche auswaehlen.",
               field);
      return false;
    }
    bool known = false;
    for (int i = 0; i < count && !known; ++i) known = output[i] == id;
    if (known) continue;
    if (count >= capacity) {
      snprintf(error, errorSize, "Fluggelaende: zu viele Eintraege in %s (max. %d).",
               field, capacity);
      return false;
    }
    output[count++] = id;
  }
  return true;
}

struct Candidate { float km; int index; };  // index into the effective database

// Lowercases ASCII and folds German letters so Müller finds Mueller and the
// other way round: a-umlaut and "ae" both become "ae"; stored names stay as
// they are. Other UTF-8 bytes pass through unchanged.
void foldName(const char* input, char* output, size_t capacity) {
  size_t used = 0;
  const auto put = [&](const char* text) {
    while (*text && used + 1 < capacity) output[used++] = *text++;
  };
  for (const unsigned char* c = reinterpret_cast<const unsigned char*>(input); *c;) {
    if (*c == 0xC3 && c[1]) {
      const unsigned char next = c[1];
      c += 2;
      if (next == 0xA4 || next == 0x84) put("ae");        // ä Ä
      else if (next == 0xB6 || next == 0x96) put("oe");   // ö Ö
      else if (next == 0xBC || next == 0x9C) put("ue");   // ü Ü
      else if (next == 0x9F) put("ss");                   // ß
      else if (used + 2 < capacity) { output[used++] = char(0xC3); output[used++] = char(next); }
      continue;
    }
    const char lower[2] = {char(tolower(*c)), '\0'};
    put(lower);
    ++c;
  }
  output[used] = '\0';
}

bool candidateBefore(const Candidate& a, const Candidate& b) {
  if (a.km != b.km) return a.km < b.km;
  const flat::EffectiveSite left = flat::sitesEffectiveByIndex(a.index);
  const flat::EffectiveSite right = flat::sitesEffectiveByIndex(b.index);
  const int names = strcmp(left.name, right.name);
  if (names) return names < 0;
  return left.id < right.id;
}

bool selectionHas(const uint32_t* list, int count, uint32_t id) {
  for (int i = 0; i < count; ++i)
    if (list[i] == id) return true;
  return false;
}

void describeSite(JsonObject entry, const flat::EffectiveSite& site, float km, bool withKm,
                  const flat::SitesSelection& selection) {
  entry["id"] = site.id;
  entry["name"] = site.name;  // UTF-8; flash or the installed overlay
  entry["kind"] = flat::siteKindText(site.kind);
  entry["kindId"] = site.kind;
  char directions[64];
  flat::siteDirectionsText(site.directions, directions, sizeof(directions));
  entry["dir"] = directions;
  entry["dirs"] = site.directions;  // editable sector mask
  // Full stored precision so the editor round-trips coordinates untouched.
  entry["lat"] = site.latE6 / 1000000.0;
  entry["lon"] = site.lonE6 / 1000000.0;
  if (site.elevationM != flat::SITE_ELEVATION_UNKNOWN)
    entry["elevation"] = site.elevationM;
  else
    entry["elevation"] = nullptr;
  if (withKm) entry["km"] = int(km * 10 + 0.5f) / 10.0;
  entry["checked"] = selectionHas(selection.checked, selection.checkedCount, site.id);
  entry["favorite"] = selectionHas(selection.favorites, selection.favoriteCount, site.id);
  entry["diagram"] = flat::sitesDiagramSelected(&state->diagrams, site.id);
  if (site.custom) entry["custom"] = true;
  if (site.edited) entry["edited"] = true;
}

// Bounded PSRAM scratch for one request; freed before returning.
Candidate* scratch(int count) {
  return static_cast<Candidate*>(
      heap_caps_malloc(sizeof(Candidate) * size_t(count), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
}

}  // namespace

void sitesBegin(bool resetSettings) {
  if (state) {  // re-init (tests): release the previous state cleanly
    flat::sitesSetUserDb(nullptr);
    if (state->staging) heap_caps_free(state->staging);
    SitesState* previous = state;
    state = nullptr;
    previous->~SitesState();
    heap_caps_free(previous);
  }
  if (!mutex) mutex = xSemaphoreCreateMutex();
  void* memory = mutex ? heap_caps_malloc(sizeof(SitesState),
                                          MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : nullptr;
  if (!memory) {
    ESP_LOGE("sites", "No mutex / PSRAM for launch sites; feature unavailable");
    return;
  }
  SitesState* created = new(memory) SitesState();
  Preferences storage;
  if (!storage.begin("flat_sites", false)) {
    ESP_LOGE("sites", "Cannot open settings; launch sites unavailable");
    heap_caps_free(memory);
    return;
  }
  if (resetSettings) {
    if (!storage.clear()) ESP_LOGE("sites", "Cannot reset settings");
  } else {
    if (storage.isKey("config")) {
      flat::SitesSelection saved;
      const size_t length = storage.getBytesLength("config");
      const size_t legacySize = offsetof(flat::SitesSelection, hiddenKinds);
      const bool read = (length == sizeof(saved) || length == legacySize) &&
                        storage.getBytes("config", &saved, length) == length;
      const bool format = read && ((length == legacySize && saved.version == 1) ||
                                   (length == sizeof(saved) && saved.version == 2));
      if (format) saved.version = 2;
      if (format && validSelection(saved))
        created->selection = saved;
      else ESP_LOGE("sites", "Invalid stored configuration; defaults active (nothing watched)");
    }
    // Its own key; absent on every device set up before the option existed.
    created->selection.considerRain = storage.getUChar("rain", 0) == 1;
    created->selection.considerSunset = storage.getUChar("sunset", 0) == 1;
    // Absent on every device set up before this switch existed: no diagram
    // page until the user ticks a site.
    if (storage.isKey("diagrams")) {
      flat::SitesDiagrams saved;
      if (storage.getBytesLength("diagrams") == sizeof(saved) &&
          storage.getBytes("diagrams", &saved, sizeof(saved)) == sizeof(saved) &&
          saved.version == 1 && saved.count <= flat::SITES_MAX_ACTIVE)
        created->diagrams = saved;
      else ESP_LOGE("sites", "Invalid stored diagram selection; no diagram pages");
    }
    if (!loadUserDb(created->userDb, storage)) {
      flat::sitesResetUserDb(created->userDb);
      ESP_LOGE("sites", "Invalid stored user sites; base database active");
    }
  }
  storage.end();
  state = created;
  flat::sitesSetUserDb(&state->userDb);
  ESP_LOGI("sites", "Launch sites: %d in flash (%s), %u user records, %u bytes state in PSRAM",
           flat::kSiteDbCount, flat::kSiteDbSource, unsigned(state->userDb.count),
           unsigned(sizeof(SitesState)));
}

// The station's winds only stand in while they belong to these coordinates.
static const flat::StationWinds* stationWindsFor(double latitude, double longitude) {
  return state->stationWinds.available && state->stationLat == latitude &&
      state->stationLon == longitude ? &state->stationWinds : nullptr;
}

void sitesSetStationWinds(double latitude, double longitude, const flat::Forecast& forecast,
                          const flat::SiteForecastTimeline* timeline) {
  if (!state) return;
  xSemaphoreTake(mutex, portMAX_DELAY);
  flat::StationWinds& winds = state->stationWinds;
  winds.available = timeline && timeline->available && forecast.available;
  winds.fetchedAt = forecast.fetchedAt;
  winds.utcOffset = forecast.utcOffset;
  winds.timeline.~SiteForecastTimeline();
  new (&winds.timeline) flat::SiteForecastTimeline();
  if (winds.available) winds.timeline = *timeline;
  state->stationLat = latitude;
  state->stationLon = longitude;
  ++state->forecastRevision;
  xSemaphoreGive(mutex);
}

void sitesRead(flat::SitesView& view, double latitude, double longitude,
               bool stationValid, const flat::Forecast& forecast) {
  if (!state) { flat::sitesResetView(view); return; }
  // Never stall the snapshot publisher: on contention the page shows later.
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return;
  const uint32_t fingerprint = flat::sitesForecastFingerprint(forecast);
  const int64_t now = time(nullptr);
  const bool fresh = state->cacheValid && state->cacheRevision == state->revision &&
      state->cacheLat == latitude && state->cacheLon == longitude &&
      state->cacheStation == stationValid &&
      state->cacheFingerprint == fingerprint &&
      state->cacheForecastRevision == state->forecastRevision &&
      now >= state->cacheComputedAt &&
      (!state->cacheExpiry || now < state->cacheExpiry);
  if (!fresh) {
    flat::sitesComputeLocal(state->view, state->selection, stationValid, latitude, longitude,
                            forecast, state->forecasts, flat::SITES_MAX_ACTIVE, now,
                            &state->diagrams, stationWindsFor(latitude, longitude));
    state->cacheValid = true;
    state->cacheRevision = state->revision;
    state->cacheLat = latitude;
    state->cacheLon = longitude;
    state->cacheStation = stationValid;
    state->cacheFingerprint = fingerprint;
    state->cacheForecastRevision = state->forecastRevision;
    state->cacheComputedAt = now;
    // Old forecasts stay on the page, so a boundary in the past must not
    // force a recomputation with every snapshot.
    state->cacheExpiry = now + 60;
    const int64_t boundary = state->view.forecastFetchedAt + flat::FORECAST_VALID_SECONDS + 1;
    if (state->view.forecastFetchedAt && boundary > now)
      state->cacheExpiry = std::min(state->cacheExpiry, boundary);
  }
  view = state->view;
  xSemaphoreGive(mutex);
}

bool sitesNextForecast(double latitude, double longitude, bool stationValid,
                       uint32_t nowMs, SiteForecastRequest& request) {
  if (!state || !stationValid || xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE)
    return false;
  if (!state->selection.enabled) { xSemaphoreGive(mutex); return false; }
  flat::ActiveSite active[flat::SITES_MAX_ACTIVE];
  const int count = flat::sitesActive(state->selection, latitude, longitude, active,
                                     flat::SITES_MAX_ACTIVE);
  uint32_t ids[flat::SITES_MAX_ACTIVE];
  for (int i = 0; i < count; ++i)
    ids[i] = flat::sitesEffectiveByIndex(active[i].index).id;
  for (auto& cached : state->forecasts) {
    if (!cached.id) continue;
    bool keep = false;
    for (int i = 0; i < count && !keep; ++i) {
      if (ids[i] != cached.id) continue;
      const auto site = flat::sitesEffectiveByIndex(active[i].index);
      keep = site.latE6 == cached.latE6 && site.lonE6 == cached.lonE6 &&
          site.elevationM == cached.elevationM;
    }
    if (!keep) {
      cached.~SiteForecast();
      new (&cached) flat::SiteForecast();
      ++state->forecastRevision;
    }
  }
  // Every site's own forecast first, so that each site has values soon; the
  // wind columns for the launch-height wind follow, one request per model,
  // only for a site with a launch height and a loaded forecast.
  for (int pass = 0; pass < 2; ++pass) {
    for (int i = 0; i < count; ++i) {
      const auto site = flat::sitesEffectiveByIndex(active[i].index);
      flat::SiteForecast* cached = nullptr;
      flat::SiteForecast* empty = nullptr;
      for (auto& entry : state->forecasts) {
        if (entry.id == site.id) cached = &entry;
        if (!entry.id && !empty) empty = &entry;
      }
      if (!cached) {
        if (pass) continue;
        cached = empty;
        if (!cached) break;
        cached->id = site.id;
        cached->latE6 = site.latE6;
        cached->lonE6 = site.lonE6;
        cached->elevationM = site.elevationM;
      }
      request.id = site.id;
      request.latE6 = site.latE6;
      request.lonE6 = site.lonE6;
      request.elevationM = site.elevationM;
      if (!pass) {
        if (cached->attempted && nowMs - cached->attemptedMs < cached->retryMs) continue;
        cached->refresh = false;
        cached->attempted = true;
        cached->refreshSucceeded = false;
        cached->attemptedMs = nowMs;
        cached->retryMs = 300000;
        request.kind = flat::SiteFetchKind::Weather;
        xSemaphoreGive(mutex);
        return true;
      }
      if (site.elevationM == flat::SITE_ELEVATION_UNKNOWN || !cached->forecast.available)
        continue;
      for (int model = 0; model < flat::SITE_WIND_MODELS; ++model) {
        flat::SiteFetchState& fetch = cached->columnFetch[model];
        if (fetch.attempted && nowMs - fetch.attemptedMs < fetch.retryMs) continue;
        fetch.attempted = true;
        fetch.refreshSucceeded = false;
        fetch.attemptedMs = nowMs;
        fetch.retryMs = 300000;
        request.kind = model ? flat::SiteFetchKind::ColumnEU : flat::SiteFetchKind::ColumnD2;
        xSemaphoreGive(mutex);
        return true;
      }
    }
  }
  xSemaphoreGive(mutex);
  return false;
}

void sitesFinishForecast(const SiteForecastRequest& request, const flat::Forecast* forecast,
                         uint32_t retryMs, const flat::SiteForecastTimeline* timeline) {
  if (!state) return;
  xSemaphoreTake(mutex, portMAX_DELAY);
  for (auto& entry : state->forecasts) {
    if (entry.id != request.id || entry.latE6 != request.latE6 || entry.lonE6 != request.lonE6 ||
        entry.elevationM != request.elevationM)
      continue;
    entry.retryMs = retryMs;
    entry.failed = !forecast;
    entry.refreshSucceeded = forecast != nullptr;
    // Only a successful fetch replaces the stored forecast of this site.
    if (forecast) {
      entry.forecast = *forecast;
      entry.timeline.~SiteForecastTimeline();
      new (&entry.timeline) flat::SiteForecastTimeline();
      if (timeline) entry.timeline = *timeline;
      flat::siteResolveLaunch(entry);
      ++state->forecastRevision;
    }
    break;
  }
  xSemaphoreGive(mutex);
}

void sitesFinishColumn(const SiteForecastRequest& request, const flat::SiteWindColumn* column,
                       uint32_t retryMs) {
  if (!state || request.kind == flat::SiteFetchKind::Weather) return;
  const int model = request.kind == flat::SiteFetchKind::ColumnEU ? 1 : 0;
  xSemaphoreTake(mutex, portMAX_DELAY);
  for (auto& entry : state->forecasts) {
    if (entry.id != request.id || entry.latE6 != request.latE6 || entry.lonE6 != request.lonE6 ||
        entry.elevationM != request.elevationM)
      continue;
    entry.columnFetch[model].retryMs = retryMs;
    entry.columnFetch[model].failed = !column;
    entry.columnFetch[model].refreshSucceeded = column != nullptr;
    if (column) {
      entry.columns[model] = *column;
      flat::siteResolveLaunch(entry);
      ++state->forecastRevision;
    }
    break;
  }
  xSemaphoreGive(mutex);
}

void sitesRequestRefresh() {
  if (!state) return;
  xSemaphoreTake(mutex, portMAX_DELAY);
  for (auto& entry : state->forecasts) {
    if (!entry.id) continue;
    // "Not attempted yet" is what makes a site due; its forecast stays in
    // use until the new one has loaded.
    entry.attempted = false;
    entry.refreshSucceeded = false;
    entry.refresh = true;
    // Its wind columns are due again as well. They follow the forecast and
    // are not counted on their own in sitesRefreshPending().
    for (auto& fetch : entry.columnFetch) {
      fetch.attempted = false;
      fetch.refreshSucceeded = false;
    }
  }
  xSemaphoreGive(mutex);
}

void sitesCancelRefresh() {
  if (!state) return;
  xSemaphoreTake(mutex, portMAX_DELAY);
  for (auto& entry : state->forecasts) entry.refresh = false;
  xSemaphoreGive(mutex);
}

int sitesRefreshPending() {
  if (!state || xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return 0;
  int pending = 0;
  for (const auto& entry : state->forecasts) pending += entry.id && entry.refresh;
  xSemaphoreGive(mutex);
  return pending;
}

bool sitesInitialLoadComplete(double latitude, double longitude, bool stationValid, bool refreshed) {
  if (!state || xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return false;
  if (!state->selection.enabled) { xSemaphoreGive(mutex); return true; }
  if (!stationValid) { xSemaphoreGive(mutex); return false; }
  flat::ActiveSite active[flat::SITES_MAX_ACTIVE];
  const int count = flat::sitesActive(state->selection, latitude, longitude, active,
                                      flat::SITES_MAX_ACTIVE);
  bool ready = true;
  for (int i = 0; i < count && ready; ++i) {
    const auto site = flat::sitesEffectiveByIndex(active[i].index);
    const flat::SiteForecast* found = nullptr;
    for (const auto& entry : state->forecasts)
      if (entry.id == site.id && entry.latE6 == site.latE6 && entry.lonE6 == site.lonE6 &&
          entry.elevationM == site.elevationM) { found = &entry; break; }
    if (!found || !found->forecast.available || !found->timeline.available ||
        (refreshed && (!found->attempted || !found->refreshSucceeded))) {
      ready = false;
    } else if (site.elevationM != flat::SITE_ELEVATION_UNKNOWN) {
      for (int model = 0; model < flat::SITE_WIND_MODELS; ++model)
        if (!found->columns[model].available ||
            (refreshed && (!found->columnFetch[model].attempted ||
                           !found->columnFetch[model].refreshSucceeded))) ready = false;
    }
  }
  xSemaphoreGive(mutex);
  return ready;
}

bool sitesReportBlocks(double latitude, double longitude, bool stationValid, int day,
                       std::vector<std::string>& blocks) {
  flat::Forecast stationForecast;
  forecastRead(stationForecast, latitude, longitude);
  if (!state || xSemaphoreTake(mutex, pdMS_TO_TICKS(2000)) != pdTRUE) return false;
  flat::sitesReport(state->selection, stationValid, latitude, longitude, state->forecasts,
                    flat::SITES_MAX_ACTIVE, time(nullptr), day, blocks,
                    stationWindsFor(latitude, longitude), &stationForecast.sunsets,
                    stationForecast.available ? stationForecast.utcOffset : INT32_MIN);
  xSemaphoreGive(mutex);
  return true;
}

void sitesReadStatus(JsonDocument& response) {
  if (!state) { response["sitesStatus"] = "Fluggelaende nicht verfuegbar (PSRAM / NVS)"; return; }
  xSemaphoreTake(mutex, portMAX_DELAY);
  int edited = 0, custom = 0, deleted = 0;
  for (int i = 0; i < state->userDb.count; ++i) {
    const flat::UserSiteRecord& record = state->userDb.records[i];
    if (record.deleted()) ++deleted;
    else if (record.custom()) ++custom;
    else ++edited;
  }
  // Per-site forecast state: what is stored and whose latest fetch failed.
  int loaded = 0, old = 0, failed = 0, calculated = 0, columnFailed = 0;
  const int64_t now = time(nullptr);
  for (const auto& entry : state->forecasts) {
    if (!entry.id) continue;
    if (entry.failed) ++failed;
    if (!entry.forecast.available) continue;
    ++loaded;
    // Launch-height wind: calculated from a model column for at least one
    // hour, otherwise every hour shows the ground wind with "*".
    bool model = false;
    for (const auto& day : entry.timeline.days)
      for (const auto& hour : day.hours)
        model |= hour.launch.valid && hour.launchBasis == flat::LaunchBasis::Model;
    calculated += model;
    columnFailed += entry.columnFetch[0].failed || entry.columnFetch[1].failed;
    if (now < entry.forecast.fetchedAt ||
        now - entry.forecast.fetchedAt > flat::FORECAST_VALID_SECONDS) ++old;
  }
  char text[480];
  snprintf(text, sizeof(text),
           "%d Gelaende in der Datenbank, %d geaendert, %d eigene, %d geloescht. "
           "%u im Umkreis angehakt, %u Favoriten. %s "
           "Ortsprognosen (nur im RAM, nach Neustart neu): %d geladen, "
           "%d nicht aktuell (aelter als 3 h), %d letzter Abruf ohne Ergebnis. "
           "Starthoehenwind: %d berechnet, %d nur Bodenwind (*), "
           "%d Windprofil-Abruf ohne Ergebnis.",
           flat::kSiteDbCount, edited, custom, deleted,
           unsigned(state->selection.checkedCount),
           unsigned(state->selection.favoriteCount),
           state->selection.limitsConfigured ? "Windgrenzen gesetzt."
                                             : "Windgrenzen noch nicht gesetzt.",
           loaded, old, failed, calculated, loaded - calculated, columnFailed);
  response["sitesStatus"] = text;
  xSemaphoreGive(mutex);
}

void sitesReadSettings(JsonDocument& response) {
  sitesReadStatus(response);
  // Without the service nothing is reported: a backup must not claim "nothing watched".
  if (!state) return;
  xSemaphoreTake(mutex, portMAX_DELAY);
  const flat::SitesSelection& config = state->selection;
  response["sitesEnabled"] = config.enabled;
  response["sitesShowSlope"] = !(config.hiddenKinds & flat::SITE_HIDE_SLOPE);
  response["sitesShowTowing"] = !(config.hiddenKinds & flat::SITE_HIDE_TOWING);
  response["sitesRadius"] = config.radiusKm;
  response["sitesLimitsConfigured"] = config.limitsConfigured;
  // Always present so backups stay complete; a restore only applies them
  // when sitesLimitsConfigured says the user had entered limits.
  response["sitesMinWind"] = config.minWind;
  response["sitesMaxWind"] = config.maxWind;
  response["sitesMaxGust"] = config.maxGust;
  response["sitesConsiderRain"] = config.considerRain;
  response["sitesConsiderSunset"] = config.considerSunset;
  JsonArray checked = response["sitesChecked"].to<JsonArray>();
  for (int i = 0; i < config.checkedCount; ++i) checked.add(config.checked[i]);
  JsonArray favorites = response["sitesFavorites"].to<JsonArray>();
  for (int i = 0; i < config.favoriteCount; ++i) favorites.add(config.favorites[i]);
  JsonArray diagrams = response["sitesDiagrams"].to<JsonArray>();
  for (int i = 0; i < state->diagrams.count; ++i) diagrams.add(state->diagrams.ids[i]);
  // Scalars only: the full user database is exported via paged sites_user
  // requests so the frame stays well below the WebSocket limit.
  response["sitesUserCount"] = state->userDb.count;
  response["sitesUserMax"] = flat::SITES_USER_MAX;
  xSemaphoreGive(mutex);
}

void sitesSelected(JsonVariantConst request, JsonDocument& response,
                   double latitude, double longitude, bool stationValid) {
  if (!state) { response["sitesError"] = "Fluggelaende nicht verfuegbar (PSRAM / NVS)."; return; }
  xSemaphoreTake(mutex, portMAX_DELAY);
  const flat::SitesSelection& config = state->selection;
  Candidate list[flat::SITES_MAX_ACTIVE];
  int found = 0;
  const auto add = [&](uint32_t id) {
    const int index = flat::sitesEffectiveIndexById(id);
    if (index < 0) return;
    for (int i = 0; i < found; ++i) if (list[i].index == index) return;
    const flat::EffectiveSite site = flat::sitesEffectiveByIndex(index);
    list[found].index = index;
    list[found].km = stationValid
        ? flat::siteDistanceKm(latitude, longitude, site.latE6 / 1e6, site.lonE6 / 1e6) : 0;
    ++found;
  };
  for (int i = 0; i < config.checkedCount; ++i) add(config.checked[i]);
  for (int i = 0; i < config.favoriteCount; ++i) add(config.favorites[i]);
  std::sort(list, list + found, candidateBefore);
  int offset = request["offset"].is<int>() ? request["offset"].as<int>() : 0;
  offset = std::max(0, std::min(offset, found));
  response["sitesTotal"] = found;
  response["sitesOffset"] = offset;
  response["generation"] = request["generation"].as<uint32_t>();
  JsonArray entries = response["sitesList"].to<JsonArray>();
  for (int i = offset; i < found && i < offset + NEARBY_PAGE; ++i)
    describeSite(entries.add<JsonObject>(), flat::sitesEffectiveByIndex(list[i].index),
                 list[i].km, stationValid, config);
  xSemaphoreGive(mutex);
}

bool sitesSaveSettings(JsonVariantConst request, char* error, size_t errorSize) {
  const auto fail = [&](const char* reason) {
    snprintf(error, errorSize, "%s", reason);
    return false;
  };
  if (!state) return fail("Fluggelaende nicht verfuegbar (PSRAM / NVS).");
  flat::SitesSelection next;
  const JsonVariantConst enabled = request["sitesEnabled"];
  if (!enabled.is<bool>()) return fail("Fluggelaende: Anzeige an/aus fehlt.");
  next.enabled = enabled.as<bool>();
  const JsonVariantConst showSlope = request["sitesShowSlope"];
  const JsonVariantConst showTowing = request["sitesShowTowing"];
  if ((!showSlope.isUnbound() && !showSlope.is<bool>()) ||
      (!showTowing.isUnbound() && !showTowing.is<bool>()))
    return fail("Fluggelaende: Gelaendearten muessen an/aus sein.");
  // "Regen beruecksichtigen"; a request without it (older backup) keeps the choice.
  const JsonVariantConst considerRain = request["sitesConsiderRain"];
  if (!considerRain.isUnbound() && !considerRain.is<bool>())
    return fail("Fluggelaende: Regen beruecksichtigen muss an/aus sein.");
  const JsonVariantConst considerSunset = request["sitesConsiderSunset"];
  if (!considerSunset.isUnbound() && !considerSunset.is<bool>())
    return fail("Sonnenuntergang anzeigen muss an/aus sein.");
  const JsonVariantConst radius = request["sitesRadius"];
  if (!radius.is<int>() || radius.as<int>() < flat::SITES_RADIUS_MIN ||
      radius.as<int>() > flat::SITES_RADIUS_MAX)
    return fail("Fluggelaende: Umkreis 5 bis 300 km angeben.");
  next.radiusKm = uint16_t(radius.as<int>());
  if (!readIdList(request["sitesChecked"], "sitesChecked", next.checked, next.checkedCount,
                  flat::SITES_MAX_CHECKED, error, errorSize) ||
      !readIdList(request["sitesFavorites"], "sitesFavorites", next.favorites,
                  next.favoriteCount, flat::SITES_MAX_FAVORITES, error, errorSize))
    return false;
  // Height-wind diagram switches. A request without the field (a backup made
  // before the switch existed) keeps the stored switches.
  const JsonVariantConst diagramList = request["sitesDiagrams"];
  flat::SitesDiagrams nextDiagrams;
  if (!diagramList.isNull() &&
      !readIdList(diagramList, "sitesDiagrams", nextDiagrams.ids, nextDiagrams.count,
                  flat::SITES_MAX_ACTIVE, error, errorSize))
    return false;
  const JsonVariantConst minWind = request["sitesMinWind"], maxWind = request["sitesMaxWind"],
      maxGust = request["sitesMaxGust"];
  const int provided = int(!minWind.isNull()) + int(!maxWind.isNull()) + int(!maxGust.isNull());
  const JsonVariantConst limitsConfigured = request["sitesLimitsConfigured"];
  if (!limitsConfigured.isNull() &&
      (!limitsConfigured.is<bool>() || limitsConfigured.as<bool>() != (provided == 3)))
    return fail("Fluggelaende: Windgrenzen und Schalter stimmen nicht ueberein.");
  if (provided == 3) {
    if (!minWind.is<float>() || !maxWind.is<float>() || !maxGust.is<float>() ||
        !flat::validSiteLimits(minWind.as<float>(), maxWind.as<float>(), maxGust.as<float>()))
      return fail("Fluggelaende: Windgrenzen in km/h angeben (0 bis 300, Minimum <= Maximum).");
    next.limitsConfigured = true;
    next.minWind = minWind.as<float>();
    next.maxWind = maxWind.as<float>();
    next.maxGust = maxGust.as<float>();
  } else if (provided != 0) {
    return fail("Fluggelaende: bitte alle drei Windgrenzen zusammen angeben.");
  }
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(2000)) != pdTRUE)
    return fail("Fluggelaende beschaeftigt. Bitte erneut speichern.");
  next.hiddenKinds = state->selection.hiddenKinds;
  if (!showSlope.isUnbound()) {
    if (showSlope.as<bool>()) next.hiddenKinds &= ~flat::SITE_HIDE_SLOPE;
    else next.hiddenKinds |= flat::SITE_HIDE_SLOPE;
  }
  if (!showTowing.isUnbound()) {
    if (showTowing.as<bool>()) next.hiddenKinds &= ~flat::SITE_HIDE_TOWING;
    else next.hiddenKinds |= flat::SITE_HIDE_TOWING;
  }
  if (provided == 0 && limitsConfigured.isNull() && state->selection.limitsConfigured) {
    // An older backup without the limit fields keeps the stored limits.
    next.limitsConfigured = true;
    next.minWind = state->selection.minWind;
    next.maxWind = state->selection.maxWind;
    next.maxGust = state->selection.maxGust;
  }
  next.considerRain = considerRain.isUnbound() ? state->selection.considerRain
                                               : considerRain.as<bool>();
  next.considerSunset = considerSunset.isUnbound() ? state->selection.considerSunset
                                                   : considerSunset.as<bool>();
  if (diagramList.isNull()) nextDiagrams = state->diagrams;
  // A switch belongs to a watched site; it goes with the site.
  uint16_t kept = 0;
  for (int i = 0; i < nextDiagrams.count; ++i) {
    const uint32_t id = nextDiagrams.ids[i];
    if (selectionHas(next.checked, next.checkedCount, id) ||
        selectionHas(next.favorites, next.favoriteCount, id))
      nextDiagrams.ids[kept++] = id;
  }
  for (int i = kept; i < flat::SITES_MAX_ACTIVE; ++i) nextDiagrams.ids[i] = 0;
  nextDiagrams.count = kept;
  Preferences storage;
  const bool opened = storage.begin("flat_sites", false);
  const bool saved = opened &&
      storage.putUChar("rain", next.considerRain ? 1 : 0) == 1 &&
      storage.putUChar("sunset", next.considerSunset ? 1 : 0) == 1 &&
      storage.putBytes("diagrams", &nextDiagrams, sizeof(nextDiagrams)) == sizeof(nextDiagrams) &&
      storage.putBytes("config", &next, sizeof(next)) == sizeof(next);
  if (opened) storage.end();
  if (saved) {
    state->diagrams = nextDiagrams;
    state->selection = next;
    ++state->revision;  // invalidates the cached view promptly
  }
  xSemaphoreGive(mutex);
  return saved || fail("Fluggelaende-Einstellungen konnten nicht in NVS gespeichert werden.");
}

void sitesNearby(JsonVariantConst request, JsonDocument& response,
                 double latitude, double longitude, bool stationValid) {
  response["generation"] = request["generation"].as<uint32_t>();
  if (!state) { response["sitesError"] = "Fluggelaende nicht verfuegbar (PSRAM / NVS)."; return; }
  if (!stationValid) {
    response["sitesError"] = "Stationskoordinaten fehlen; bitte zuerst Position setzen.";
    return;
  }
  const JsonVariantConst requestedRadius = request["radius"];
  if (!requestedRadius.isNull() &&
      (!requestedRadius.is<int>() || requestedRadius.as<int>() < flat::SITES_RADIUS_MIN ||
       requestedRadius.as<int>() > flat::SITES_RADIUS_MAX)) {
    response["sitesError"] = "Fluggelaende: Umkreis 5 bis 300 km angeben.";
    return;
  }
  Candidate* list = scratch(flat::sitesEffectiveCount());
  if (!list) { response["sitesError"] = "Kein PSRAM fuer die Gelaendeliste."; return; }
  xSemaphoreTake(mutex, portMAX_DELAY);
  const int radius = requestedRadius.isNull() ? state->selection.radiusKm :
      requestedRadius.as<int>();
  const int total = flat::sitesEffectiveCount();
  int count = 0;
  for (int i = 0; i < total; ++i) {
    const flat::EffectiveSite site = flat::sitesEffectiveByIndex(i);
    const float km = flat::siteDistanceKm(latitude, longitude, site.latE6 / 1e6,
                                          site.lonE6 / 1e6);
    if (km > radius) continue;
    list[count].km = km;
    list[count].index = i;
    ++count;
  }
  std::sort(list, list + count, candidateBefore);
  int offset = request["offset"].is<int>() ? request["offset"].as<int>() : 0;
  offset = std::max(0, std::min(offset, count));
  response["sitesTotal"] = count;
  response["sitesOffset"] = offset;
  response["sitesRadius"] = radius;
  JsonArray entries = response["sitesList"].to<JsonArray>();
  for (int i = offset; i < count && i < offset + NEARBY_PAGE; ++i)
    describeSite(entries.add<JsonObject>(), flat::sitesEffectiveByIndex(list[i].index),
                 list[i].km, true, state->selection);
  xSemaphoreGive(mutex);
  heap_caps_free(list);
}

void sitesSearch(JsonVariantConst request, JsonDocument& response,
                 double latitude, double longitude, bool stationValid) {
  if (!state) { response["sitesError"] = "Fluggelaende nicht verfuegbar (PSRAM / NVS)."; return; }
  const char* query = request["query"].is<const char*>() ? request["query"].as<const char*>() : "";
  char needle[64];
  foldName(query, needle, sizeof(needle));
  if (strlen(needle) < 2) {
    response["sitesError"] = "Suche: mindestens zwei Zeichen eingeben.";
    return;
  }
  Candidate* list = scratch(flat::sitesEffectiveCount());
  if (!list) { response["sitesError"] = "Kein PSRAM fuer die Suche."; return; }
  xSemaphoreTake(mutex, portMAX_DELAY);
  const int total = flat::sitesEffectiveCount();
  int count = 0;
  for (int i = 0; i < total; ++i) {
    const flat::EffectiveSite site = flat::sitesEffectiveByIndex(i);
    char hay[128];
    foldName(site.name, hay, sizeof(hay));
    if (!strstr(hay, needle)) continue;  // partial, case- and umlaut-tolerant
    list[count].km = stationValid
        ? flat::siteDistanceKm(latitude, longitude, site.latE6 / 1e6, site.lonE6 / 1e6)
        : 0;
    list[count].index = i;
    ++count;
  }
  std::sort(list, list + count, candidateBefore);
  response["sitesTotal"] = count;
  JsonArray entries = response["sitesList"].to<JsonArray>();
  for (int i = 0; i < count && i < SEARCH_LIMIT; ++i)
    describeSite(entries.add<JsonObject>(), flat::sitesEffectiveByIndex(list[i].index),
                 list[i].km, stationValid, state->selection);
  xSemaphoreGive(mutex);
  heap_caps_free(list);
}

namespace {

void trimName(char* name) {
  size_t length = strlen(name);
  while (length && (unsigned char)name[length - 1] <= ' ') name[--length] = '\0';
  size_t start = 0;
  while (name[start] && (unsigned char)name[start] <= ' ') ++start;
  if (start) memmove(name, name + start, length - start + 1);
}

bool overlayHas(const flat::UserSitesDb& db, uint32_t id, int skip = -1) {
  for (int i = 0; i < db.count; ++i)
    if (i != skip && db.records[i].id == id) return true;
  return false;
}

// Parses and validates one editor/backup entry into an overlay record.
// baseIndex >= 0 marks an edit of that base record, -1 a user-created site.
// Returns 1 = store, 0 = identical to the base record (nothing to store),
// -1 = validation error (nothing may be written).
int parseSiteFields(JsonVariantConst src, uint32_t id, int baseIndex,
                    flat::UserSiteRecord& out, char* error, size_t errorSize) {
  const auto fail = [&](const char* reason) {
    snprintf(error, errorSize, "%s", reason);
    return -1;
  };
  const char* rawName = src["name"].is<const char*>() ? src["name"].as<const char*>() : nullptr;
  if (!rawName) return fail("Fluggelaende: Name fehlt.");
  char name[128];
  snprintf(name, sizeof(name), "%s", rawName);
  trimName(name);
  const int length = validUtf8Name(name);
  if (length <= 0)
    return fail("Fluggelaende: Name ungueltig (UTF-8, keine Steuerzeichen).");
  const JsonVariantConst lat = src["lat"], lon = src["lon"];
  if (!lat.is<float>() || !lon.is<float>())
    return fail("Fluggelaende: Koordinaten fehlen.");
  const double latVal = lat.as<double>(), lonVal = lon.as<double>();
  if (!(latVal >= -90.0 && latVal <= 90.0) || !(lonVal >= -180.0 && lonVal <= 180.0))
    return fail("Fluggelaende: Breite -90..90 und Laenge -180..180 Grad angeben.");
  int16_t elevationM = flat::SITE_ELEVATION_UNKNOWN;
  const JsonVariantConst elevation = src["elevation"];
  if (elevation.isUnbound()) {
    if (baseIndex >= 0) elevationM = flat::kSiteDb[baseIndex].elevationM;
  } else if (!elevation.isNull()) {
    if (!elevation.is<int>())
      return fail("Fluggelaende: Hoehe muss eine ganze Meterzahl sein.");
    const int value = elevation.as<int>();
    if (value < flat::SITE_ELEVATION_MIN || value > flat::SITE_ELEVATION_MAX)
      return fail("Fluggelaende: Hoehe muss zwischen -500 und 9000 m liegen.");
    elevationM = int16_t(value);
  }
  const JsonVariantConst kind = src["kind"], dirs = src["dirs"];
  if (!kind.is<int>() ||
      (kind.as<int>() != flat::SITE_TOWING && kind.as<int>() != flat::SITE_SLOPE))
    return fail("Fluggelaende: Art waehlen (Hangstart oder Schleppgelaende).");
  if (!dirs.is<int>() || dirs.as<int>() < 0 || dirs.as<int>() > 0xFFFF)
    return fail("Fluggelaende: Startrichtungen ungueltig.");
  out = flat::UserSiteRecord();
  out.id = id;
  out.latE6 = int32_t(llround(latVal * 1e6));
  out.lonE6 = int32_t(llround(lonVal * 1e6));
  out.elevationM = elevationM;
  out.directions = uint16_t(dirs.as<int>());
  out.kind = uint8_t(kind.as<int>());
  if (baseIndex >= 0) {
    const flat::SiteRecord& base = flat::kSiteDb[baseIndex];
    const bool sameName = strcmp(name, base.name) == 0;
    if (!sameName && length >= flat::SITE_NAME_BYTES)
      return fail("Fluggelaende: Name zu lang (maximal 63 Bytes UTF-8).");
    out.flags = 0;
    if (!sameName) flat::siteCopyName(out.name, sizeof(out.name), name);
    if (sameName && out.latE6 == base.latE6 && out.lonE6 == base.lonE6 &&
        out.directions == base.directions && out.kind == base.kind &&
        out.elevationM == base.elevationM)
      return 0;  // matches the base record exactly; no overlay needed
    return 1;
  }
  if (length >= flat::SITE_NAME_BYTES)
    return fail("Fluggelaende: Name zu lang (maximal 63 Bytes UTF-8).");
  out.flags = flat::SITE_USER_CUSTOM;
  flat::siteCopyName(out.name, sizeof(out.name), name);
  return 1;
}

// Allocates a working copy of the overlay in PSRAM (never on the stack).
flat::UserSitesDb* overlayScratch() {
  void* memory = heap_caps_malloc(sizeof(flat::UserSitesDb),
                                  MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return memory ? new(memory) flat::UserSitesDb() : nullptr;
}

}  // namespace

bool sitesSaveSite(JsonVariantConst request, JsonDocument& response,
                   char* error, size_t errorSize) {
  const auto fail = [&](const char* reason) {
    snprintf(error, errorSize, "%s", reason);
    return false;
  };
  if (!state) return fail("Fluggelaende nicht verfuegbar (PSRAM / NVS).");
  const JsonVariantConst idValue = request["id"];
  uint32_t id = 0;
  if (!idValue.isNull()) {
    if (!idValue.is<uint32_t>() || !idValue.as<uint32_t>())
      return fail("Fluggelaende: ungueltige Gelaende-ID.");
    id = idValue.as<uint32_t>();
  }
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(2000)) != pdTRUE)
    return fail("Fluggelaende beschaeftigt. Bitte erneut speichern.");
  flat::UserSitesDb* next = overlayScratch();
  if (!next) {
    xSemaphoreGive(mutex);
    return fail("Kein PSRAM zum Speichern.");
  }
  memcpy(next, &state->userDb, sizeof(*next));
  const auto finishError = [&](const char* reason) {
    heap_caps_free(next);
    xSemaphoreGive(mutex);
    return fail(reason);
  };
  flat::UserSiteRecord record;
  if (!id) {
    // New user site: allocate a stable ID that collides with nothing.
    if (next->count >= flat::SITES_USER_MAX) {
      heap_caps_free(next);
      xSemaphoreGive(mutex);
      snprintf(error, errorSize,
               "Fluggelaende: Speicher voll (maximal %d geaenderte und eigene Gelaende).",
               flat::SITES_USER_MAX);
      return false;
    }
    uint32_t candidate = next->nextCustomId ? next->nextCustomId : 1;
    while (!candidate || flat::siteIndexById(candidate) >= 0 || overlayHas(*next, candidate))
      ++candidate;
    const int parsed = parseSiteFields(request, candidate, -1, record, error, errorSize);
    if (parsed < 0) {
      heap_caps_free(next);
      xSemaphoreGive(mutex);
      return false;
    }
    next->nextCustomId = candidate + 1;
    next->records[next->count++] = record;
    id = candidate;
  } else {
    const int baseIndex = flat::siteIndexById(id);
    int overlayAt = -1;
    for (int i = 0; i < next->count; ++i)
      if (next->records[i].id == id) { overlayAt = i; break; }
    if (overlayAt >= 0 && next->records[overlayAt].deleted())
      return finishError("Fluggelaende: Gelaende wurde geloescht; Wiederherstellen "
                         "nur ueber den Import einer Sicherung.");
    if (baseIndex < 0 && (overlayAt < 0 || !next->records[overlayAt].custom()))
      return finishError("Fluggelaende: unbekannte Gelaende-ID.");
    const int parsed = parseSiteFields(request, id, baseIndex, record, error, errorSize);
    if (parsed < 0) {
      heap_caps_free(next);
      xSemaphoreGive(mutex);
      return false;
    }
    if (parsed == 0) {
      // Edit reverted to the base values: drop a stored override, if any.
      if (overlayAt >= 0) {
        for (int i = overlayAt + 1; i < next->count; ++i)
          next->records[i - 1] = next->records[i];
        next->records[--next->count] = flat::UserSiteRecord();
      }
    } else if (overlayAt >= 0) {
      next->records[overlayAt] = record;
    } else {
      if (next->count >= flat::SITES_USER_MAX) {
        heap_caps_free(next);
        xSemaphoreGive(mutex);
        snprintf(error, errorSize,
                 "Fluggelaende: Speicher voll (maximal %d geaenderte und eigene Gelaende).",
                 flat::SITES_USER_MAX);
        return false;
      }
      next->records[next->count++] = record;
    }
  }
  // Atomic persistence first; only a confirmed NVS write changes the runtime.
  if (!persistUserDb(*next))
    return finishError("Fluggelaende: Speichern in NVS fehlgeschlagen; alte Daten bleiben erhalten.");
  memcpy(&state->userDb, next, sizeof(state->userDb));
  heap_caps_free(next);
  flat::sitesSetUserDb(&state->userDb);  // refresh the deleted-record cache
  ++state->revision;  // forecast view is recomputed with the new data
  const int effective = flat::sitesEffectiveIndexById(id);
  if (effective >= 0)
    describeSite(response["site"].to<JsonObject>(), flat::sitesEffectiveByIndex(effective),
                 0, false, state->selection);
  response["sitesSavedId"] = id;
  response["sitesUserCount"] = state->userDb.count;
  response["sitesUserMax"] = flat::SITES_USER_MAX;
  xSemaphoreGive(mutex);
  return true;
}

bool sitesDeleteSite(JsonVariantConst request, JsonDocument& response,
                     char* error, size_t errorSize) {
  const auto fail = [&](const char* reason) {
    snprintf(error, errorSize, "%s", reason);
    return false;
  };
  if (!state) return fail("Fluggelaende nicht verfuegbar (PSRAM / NVS).");
  const JsonVariantConst idValue = request["id"];
  if (!idValue.is<uint32_t>() || !idValue.as<uint32_t>())
    return fail("Fluggelaende: ungueltige Gelaende-ID.");
  const uint32_t id = idValue.as<uint32_t>();
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(2000)) != pdTRUE)
    return fail("Fluggelaende beschaeftigt. Bitte erneut loeschen.");
  flat::UserSitesDb* next = overlayScratch();
  if (!next) {
    xSemaphoreGive(mutex);
    return fail("Kein PSRAM zum Loeschen.");
  }
  memcpy(next, &state->userDb, sizeof(*next));
  const auto finishError = [&](const char* reason) {
    heap_caps_free(next);
    xSemaphoreGive(mutex);
    return fail(reason);
  };
  const int baseIndex = flat::siteIndexById(id);
  int overlayAt = -1;
  for (int i = 0; i < next->count; ++i)
    if (next->records[i].id == id) { overlayAt = i; break; }
  if (overlayAt >= 0 && next->records[overlayAt].deleted())
    return finishError("Fluggelaende: Gelaende ist bereits geloescht.");
  if (baseIndex < 0 && (overlayAt < 0 || !next->records[overlayAt].custom()))
    return finishError("Fluggelaende: unbekannte Gelaende-ID.");
  // A tombstone replaces the edit/custom record (or claims a new slot for an
  // untouched base record). Custom tombstones keep their flag so the ID is
  // never handed out again; a stale watch entry can therefore never bind to
  // a different site later.
  flat::UserSiteRecord tomb;
  tomb.id = id;
  tomb.flags = flat::SITE_USER_DELETED |
               (baseIndex < 0 ? flat::SITE_USER_CUSTOM : 0);
  if (overlayAt >= 0) {
    next->records[overlayAt] = tomb;
  } else {
    if (next->count >= flat::SITES_USER_MAX) {
      heap_caps_free(next);
      xSemaphoreGive(mutex);
      snprintf(error, errorSize,
               "Fluggelaende: Speicher voll (maximal %d geaenderte und eigene Gelaende).",
               flat::SITES_USER_MAX);
      return false;
    }
    next->records[next->count++] = tomb;
  }
  // Atomic persistence first; only a confirmed NVS write changes the runtime.
  if (!persistUserDb(*next))
    return finishError("Fluggelaende: Loeschen in NVS fehlgeschlagen; alte Daten bleiben erhalten.");
  memcpy(&state->userDb, next, sizeof(state->userDb));
  heap_caps_free(next);
  flat::sitesSetUserDb(&state->userDb);  // refresh the deleted-record cache
  // Drop the deleted ID from the stored watch selection and favorites. If
  // this second NVS write fails, the stale ID is harmless: every lookup runs
  // through the effective database and skips unknown IDs, and the next
  // settings save rewrites the selection blob.
  flat::SitesSelection cleaned = state->selection;
  bool changed = false;
  const auto dropId = [&](uint32_t* list, uint16_t& count) {
    for (int i = 0; i < count; ++i) {
      if (list[i] != id) continue;
      for (int k = i + 1; k < count; ++k) list[k - 1] = list[k];
      list[--count] = 0;
      changed = true;
      return;
    }
  };
  dropId(cleaned.checked, cleaned.checkedCount);
  dropId(cleaned.favorites, cleaned.favoriteCount);
  if (changed) {
    Preferences storage;
    const bool opened = storage.begin("flat_sites", false);
    if (opened) {
      if (storage.putBytes("config", &cleaned, sizeof(cleaned)) == sizeof(cleaned))
        state->selection = cleaned;
      storage.end();
    }
  }
  ++state->revision;  // forecast view and page plan recompute without the site
  response["sitesDeletedId"] = id;
  response["sitesUserCount"] = state->userDb.count;
  response["sitesUserMax"] = flat::SITES_USER_MAX;
  xSemaphoreGive(mutex);
  return true;
}

void sitesUserList(JsonVariantConst request, JsonDocument& response) {
  if (!state) { response["sitesError"] = "Fluggelaende nicht verfuegbar (PSRAM / NVS)."; return; }
  constexpr int PAGE = 32;  // keeps each frame well below the WebSocket limit
  xSemaphoreTake(mutex, portMAX_DELAY);
  const int total = state->userDb.count;
  int offset = request["offset"].is<int>() ? request["offset"].as<int>() : 0;
  offset = std::max(0, std::min(offset, total));
  response["sitesUserTotal"] = total;
  response["sitesUserOffset"] = offset;
  response["sitesUserMax"] = flat::SITES_USER_MAX;
  response["sitesUserRevision"] = state->revision;
  JsonArray entries = response["sitesUserDb"].to<JsonArray>();
  for (int i = offset; i < total && i < offset + PAGE; ++i) {
    const flat::UserSiteRecord& record = state->userDb.records[i];
    JsonObject entry = entries.add<JsonObject>();
    entry["id"] = record.id;
    if (record.deleted()) {
      // Tombstone: the site is removed from the effective database. The
      // backup carries it so an import cannot resurrect deleted base sites.
      entry["del"] = true;
      entry["custom"] = record.custom();
      continue;
    }
    const char* name = record.name;
    if (!name[0]) {  // edit that kept the base name: export it resolved
      const int baseIndex = flat::siteIndexById(record.id);
      if (baseIndex >= 0) name = flat::kSiteDb[baseIndex].name;
    }
    entry["name"] = name;
    entry["lat"] = record.latE6 / 1000000.0;
    entry["lon"] = record.lonE6 / 1000000.0;
    if (record.elevationM != flat::SITE_ELEVATION_UNKNOWN)
      entry["elevation"] = record.elevationM;
    else
      entry["elevation"] = nullptr;
    entry["dirs"] = record.directions;
    entry["kind"] = record.kind;
    entry["custom"] = record.custom();
  }
  xSemaphoreGive(mutex);
}

bool sitesImportUserDb(JsonVariantConst request, char* error, size_t errorSize) {
  const auto fail = [&](const char* reason) {
    snprintf(error, errorSize, "%s", reason);
    return false;
  };
  if (!state) return fail("Fluggelaende nicht verfuegbar (PSRAM / NVS).");
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(2000)) != pdTRUE)
    return fail("Fluggelaende beschaeftigt. Bitte erneut importieren.");
  const auto finishError = [&](const char* reason) {
    if (state->staging) { heap_caps_free(state->staging); state->staging = nullptr; }
    state->stagingTotal = state->stagingReceived = 0;
    xSemaphoreGive(mutex);
    return fail(reason);
  };
  const JsonVariantConst totalValue = request["sitesUserTotal"];
  const JsonVariantConst offsetValue = request["sitesUserOffset"];
  if (!totalValue.is<int>() || totalValue.as<int>() < 0 ||
      totalValue.as<int>() > flat::SITES_USER_MAX)
    return finishError("Sicherung: ungueltige Anzahl Gelaende-Eintraege.");
  if (!offsetValue.is<int>() || offsetValue.as<int>() < 0)
    return finishError("Sicherung: ungueltige Gelaende-Daten (Offset).");
  if (!request["sitesUserDb"].is<JsonArrayConst>())
    return finishError("Sicherung: Gelaende-Liste fehlt.");
  const int total = totalValue.as<int>();
  const int offset = offsetValue.as<int>();
  if (offset == 0) {
    if (!state->staging) state->staging = overlayScratch();
    if (!state->staging) return finishError("Kein PSRAM fuer den Import.");
    flat::sitesResetUserDb(*state->staging);
    state->stagingTotal = uint16_t(total);
    state->stagingReceived = 0;
  } else {
    if (!state->staging || state->stagingTotal != total || state->stagingReceived != offset)
      return finishError("Sicherung: Gelaende-Daten unvollstaendig uebertragen.");
  }
  flat::UserSitesDb* staging = state->staging;
  for (JsonVariantConst entry : request["sitesUserDb"].as<JsonArrayConst>()) {
    if (state->stagingReceived >= state->stagingTotal)
      return finishError("Sicherung: mehr Gelaende-Eintraege als angekuendigt.");
    const JsonVariantConst idValue = entry["id"];
    if (!idValue.is<uint32_t>() || !idValue.as<uint32_t>())
      return finishError("Sicherung: ungueltige Gelaende-ID.");
    const uint32_t id = idValue.as<uint32_t>();
    if (overlayHas(*staging, id))
      return finishError("Sicherung: doppelte Gelaende-ID.");
    flat::UserSiteRecord record;
    if (entry["del"].as<bool>()) {
      // Tombstone of a deleted site; only the ID matters. Whether it marks a
      // base or a custom site follows from the database, not from the file.
      if (staging->count >= flat::SITES_USER_MAX)
        return finishError("Sicherung: zu viele Gelaende-Eintraege.");
      record.id = id;
      record.flags = flat::SITE_USER_DELETED |
                     (flat::siteIndexById(id) < 0 ? flat::SITE_USER_CUSTOM : 0);
      staging->records[staging->count++] = record;
      ++state->stagingReceived;
      continue;
    }
    const int parsed =
        parseSiteFields(entry, id, flat::siteIndexById(id), record, error, errorSize);
    if (parsed < 0) {
      if (state->staging) { heap_caps_free(state->staging); state->staging = nullptr; }
      state->stagingTotal = state->stagingReceived = 0;
      xSemaphoreGive(mutex);
      return false;  // parseSiteFields already set the message
    }
    ++state->stagingReceived;
    // Unlike the editor, a restore also keeps a record that equals the
    // current base record (parsed == 0): every backup entry then reads back,
    // so a lost edit can never pass for one that needed no override.
    if (staging->count >= flat::SITES_USER_MAX)
      return finishError("Sicherung: zu viele Gelaende-Eintraege.");
    staging->records[staging->count++] = record;
  }
  if (state->stagingReceived < state->stagingTotal) {
    xSemaphoreGive(mutex);
    return true;  // waiting for the next slice; nothing committed yet
  }
  // Final slice: keep custom IDs stable and never reuse them afterwards.
  uint32_t nextId = state->userDb.nextCustomId;
  for (int i = 0; i < staging->count; ++i)
    if (staging->records[i].custom() && staging->records[i].id >= nextId)
      nextId = staging->records[i].id + 1;
  staging->nextCustomId = nextId ? nextId : 1;
  if (!persistUserDb(*staging))
    return finishError("Sicherung: Speichern in NVS fehlgeschlagen; alte Daten bleiben erhalten.");
  memcpy(&state->userDb, staging, sizeof(state->userDb));
  heap_caps_free(state->staging);
  state->staging = nullptr;
  state->stagingTotal = state->stagingReceived = 0;
  flat::sitesSetUserDb(&state->userDb);  // refresh the deleted-record cache
  ++state->revision;
  xSemaphoreGive(mutex);
  return true;
}
