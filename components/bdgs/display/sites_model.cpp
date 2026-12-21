#include "sites_model.h"

#include <algorithm>
#include <time.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace flat {

namespace {
const char* const kSectors[16] = {"N", "NNO", "NO", "ONO", "O", "OSO", "SO", "SSO",
                                  "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};
}

int siteWindSector(float degrees) {
  if (!isfinite(degrees)) return -1;
  float value = fmodf(degrees, 360.0f);
  if (value < 0) value += 360.0f;
  return int((value + 11.25f) / 22.5f) % 16;
}

bool siteMatchesWind(uint16_t directions, float degrees) {
  const int sector = siteWindSector(degrees);
  return sector >= 0 && (directions & (1u << sector));
}

const char* siteSectorName(int sector) {
  return sector >= 0 && sector < 16 ? kSectors[sector] : "?";
}

void siteDirectionsText(uint16_t directions, char* output, size_t capacity) {
  if (!capacity) return;
  output[0] = '\0';
  if (!directions) { snprintf(output, capacity, "keine Angabe"); return; }
  if (directions == 0xFFFF) { snprintf(output, capacity, "alle"); return; }
  // Maximal clockwise runs; scan after a gap so wraps across north stay one
  // run, then emit the runs in natural compass order.
  int start = 0;
  while (directions & (1u << start)) ++start;  // a gap exists: mask != 0xFFFF
  int runStart[8], runLength[8], runs = 0;
  for (int step = 0; step < 16; ++step) {
    const int sector = (start + step) % 16;
    if (!(directions & (1u << sector))) continue;
    int length = 1;
    while (length < 16 && (directions & (1u << ((sector + length) % 16)))) ++length;
    runStart[runs] = sector;
    runLength[runs] = length;
    ++runs;
    step += length - 1;
  }
  // Insertion sort of the runs by start sector for natural compass order.
  for (int i = 1; i < runs; ++i)
    for (int j = i; j > 0 && runStart[j - 1] > runStart[j]; --j) {
      std::swap(runStart[j - 1], runStart[j]);
      std::swap(runLength[j - 1], runLength[j]);
    }
  size_t used = 0;
  for (int i = 0; i < runs; ++i) {
    char run[12];
    if (runLength[i] == 1) snprintf(run, sizeof(run), "%s", kSectors[runStart[i]]);
    else snprintf(run, sizeof(run), "%s-%s", kSectors[runStart[i]],
                  kSectors[(runStart[i] + runLength[i] - 1) % 16]);
    const int count = snprintf(output + used, capacity - used, "%s%s", used ? " " : "", run);
    if (count < 0 || size_t(count) >= capacity - used) return;
    used += size_t(count);
  }
}

const char* siteKindText(uint8_t kind) {
  return kind == SITE_SLOPE ? "Hangstart" : "Schlepp";
}

int siteIndexById(uint32_t id) {
  for (int i = 0; i < kSiteDbCount; ++i)
    if (kSiteDb[i].id == id) return i;
  return -1;
}

// --- effective database (base + user overlay) --------------------------------
namespace {
const UserSitesDb* userDb = nullptr;

// Deleted base records, cached when the overlay is (re)installed so the
// enumeration below stays cheap. 2048 bits cover the 982-record base database
// with room to grow; a larger base would need this bound raised.
constexpr int SITES_BASE_BITSET = 2048;
uint8_t baseDeletedBits[SITES_BASE_BITSET / 8];
int deletedBaseCount = 0;

bool baseDeleted(int index) {
  if (index < 0 || index >= SITES_BASE_BITSET) return false;
  return baseDeletedBits[index >> 3] & uint8_t(1u << (index & 7));
}

const UserSiteRecord* userOverride(uint32_t id) {
  if (!userDb) return nullptr;
  const int count = std::min<int>(userDb->count, SITES_USER_MAX);
  for (int i = 0; i < count; ++i) {
    const UserSiteRecord& record = userDb->records[i];
    if (!record.custom() && !record.deleted() && record.id == id) return &record;
  }
  return nullptr;
}

EffectiveSite effectiveFromBase(int index) {
  const SiteRecord& base = kSiteDb[index];
  EffectiveSite site;
  site.id = base.id;
  site.latE6 = base.latE6;
  site.lonE6 = base.lonE6;
  site.elevationM = base.elevationM;
  site.directions = base.directions;
  site.kind = base.kind;
  site.name = base.name;
  if (const UserSiteRecord* edit = userOverride(base.id)) {
    site.edited = true;
    site.latE6 = edit->latE6;
    site.lonE6 = edit->lonE6;
    site.elevationM = edit->elevationM;
    site.directions = edit->directions;
    site.kind = edit->kind;
    if (edit->name[0]) site.name = edit->name;  // empty keeps the base name
  }
  return site;
}

EffectiveSite effectiveFromCustom(const UserSiteRecord& record) {
  EffectiveSite site;
  site.id = record.id;
  site.latE6 = record.latE6;
  site.lonE6 = record.lonE6;
  site.elevationM = record.elevationM;
  site.directions = record.directions;
  site.kind = record.kind;
  site.custom = true;
  site.name = record.name;
  return site;
}
}  // namespace

void sitesSetUserDb(const UserSitesDb* overlay) {
  userDb = overlay;
  memset(baseDeletedBits, 0, sizeof(baseDeletedBits));
  deletedBaseCount = 0;
  if (!userDb) return;
  const int count = std::min<int>(userDb->count, SITES_USER_MAX);
  for (int i = 0; i < count; ++i) {
    const UserSiteRecord& record = userDb->records[i];
    if (!record.deleted() || record.custom()) continue;
    const int index = siteIndexById(record.id);
    if (index < 0 || index >= SITES_BASE_BITSET || baseDeleted(index)) continue;
    baseDeletedBits[index >> 3] |= uint8_t(1u << (index & 7));
    ++deletedBaseCount;
  }
}

const UserSitesDb* sitesUserDbOverlay() { return userDb; }

int sitesEffectiveCount() {
  int customs = 0;
  if (userDb) {
    const int count = std::min<int>(userDb->count, SITES_USER_MAX);
    for (int i = 0; i < count; ++i)
      if (userDb->records[i].custom() && !userDb->records[i].deleted()) ++customs;
  }
  return kSiteDbCount - deletedBaseCount + customs;
}

EffectiveSite sitesEffectiveByIndex(int index) {
  const int liveBase = kSiteDbCount - deletedBaseCount;
  if (index >= 0 && index < liveBase) {
    if (!deletedBaseCount) return effectiveFromBase(index);
    int live = 0;
    for (int i = 0; i < kSiteDbCount; ++i) {
      if (baseDeleted(i)) continue;
      if (live++ == index) return effectiveFromBase(i);
    }
  }
  int custom = index - liveBase;
  if (userDb && custom >= 0) {
    const int count = std::min<int>(userDb->count, SITES_USER_MAX);
    for (int i = 0; i < count; ++i) {
      if (!userDb->records[i].custom() || userDb->records[i].deleted()) continue;
      if (custom-- == 0) return effectiveFromCustom(userDb->records[i]);
    }
  }
  return EffectiveSite();
}

int sitesEffectiveIndexById(uint32_t id) {
  const int base = siteIndexById(id);
  if (base >= 0) {
    if (baseDeleted(base)) return -1;
    if (!deletedBaseCount) return base;
    int live = 0;
    for (int i = 0; i < base; ++i)
      if (!baseDeleted(i)) ++live;
    return live;
  }
  if (!userDb) return -1;
  const int count = std::min<int>(userDb->count, SITES_USER_MAX);
  int custom = 0;
  for (int i = 0; i < count; ++i) {
    if (!userDb->records[i].custom() || userDb->records[i].deleted()) continue;
    if (userDb->records[i].id == id) return kSiteDbCount - deletedBaseCount + custom;
    ++custom;
  }
  return -1;
}

bool sitesEffectiveById(uint32_t id, EffectiveSite& out) {
  const int index = sitesEffectiveIndexById(id);
  if (index < 0) return false;
  out = sitesEffectiveByIndex(index);
  return true;
}

void siteCopyName(char* output, size_t capacity, const char* name) {
  if (!capacity) return;
  size_t length = name ? strlen(name) : 0;
  if (length >= capacity) {
    length = capacity - 1;
    // Never cut inside a multi-byte sequence.
    while (length && (static_cast<unsigned char>(name[length]) & 0xC0) == 0x80) --length;
  }
  if (length) memcpy(output, name, length);
  output[length] = '\0';
}

float siteDistanceKm(double lat1, double lon1, double lat2, double lon2) {
  // Same haversine as the radar (display_model.cpp), kept in double here so
  // the 30 km cutoff and the nearest-first order are stable at the boundary.
  constexpr double RAD = 3.14159265358979323846 / 180.0;
  const double a = pow(sin((lat2 - lat1) * RAD / 2), 2) +
      cos(lat1 * RAD) * cos(lat2 * RAD) * pow(sin((lon2 - lon1) * RAD / 2), 2);
  return static_cast<float>(12742.0 * asin(sqrt(std::min(1.0, std::max(0.0, a)))));
}

bool validSiteLimits(float minWind, float maxWind, float maxGust) {
  return isfinite(minWind) && isfinite(maxWind) && isfinite(maxGust) &&
      minWind >= 0 && maxWind >= 0 && maxGust >= 0 &&
      maxWind <= SITES_WIND_LIMIT_MAX && maxGust <= SITES_WIND_LIMIT_MAX &&
      minWind <= maxWind;
}

SlotState siteSlotState(const ForecastWind& wind, const SitesSelection& selection) {
  if (!wind.valid || !isfinite(wind.direction) || !isfinite(wind.speed) ||
      wind.speed < 0) return SlotState::Missing;
  if (!selection.limitsConfigured ||
      !validSiteLimits(selection.minWind, selection.maxWind, selection.maxGust))
    return SlotState::NoLimits;
  if (wind.speed < selection.minWind) return SlotState::WindLow;
  if (wind.speed > selection.maxWind) return SlotState::WindHigh;
  // A missing or broken gust value is never read as "no gusts".
  if (!isfinite(wind.gust) || wind.gust < 0) return SlotState::GustMissing;
  if (wind.gust > selection.maxGust) return SlotState::GustHigh;
  return SlotState::Eligible;
}

SiteHourCheck siteHourCheck(const SiteForecastHour& hour, uint16_t directions,
                            const SitesSelection& selection) {
  SiteHourCheck check;
  check.state = siteSlotState(hour.launch, selection);
  check.direction = check.state != SlotState::Missing &&
      siteMatchesWind(directions, hour.launch.direction);
  if (selection.considerRain && check.state == SlotState::Eligible &&
      precipitationWeatherCode(hour.weatherCode)) check.state = SlotState::Precipitation;
  return check;
}

int siteFlyableHours(const SiteForecastDay& day, uint16_t directions,
                     const SitesSelection& selection, int firstHour, int step, int count) {
  int flyable = 0;
  if (!day.date[0] || step < 1) return 0;
  for (int i = 0; i < count; ++i) {
    const int index = firstHour + i*step - SITE_FORECAST_FIRST_HOUR;
    if (index < 0 || index >= SITE_FORECAST_HOURS) continue;
    flyable += siteHourCheck(day.hours[index], directions, selection).flyable();
  }
  return flyable;
}

int sitesActive(const SitesSelection& selection, double lat, double lon,
                ActiveSite* output, int capacity) {
  int count = 0;
  const auto add = [&](uint32_t id, bool favorite) {
    const int index = sitesEffectiveIndexById(id);
    if (index < 0) return;  // unknown ID (older database); kept stored, not watched
    for (int i = 0; i < count; ++i) {
      if (output[i].index != index) continue;
      output[i].favorite = output[i].favorite || favorite;
      return;
    }
    const EffectiveSite site = sitesEffectiveByIndex(index);
    const float km = siteDistanceKm(lat, lon, site.latE6 / 1e6, site.lonE6 / 1e6);
    if (!favorite && km > float(selection.radiusKm)) return;
    if (count >= capacity) return;
    output[count].index = index;
    output[count].km = km;
    output[count].favorite = favorite;
    ++count;
  };
  const int checked = std::min<int>(selection.checkedCount, SITES_MAX_CHECKED);
  for (int i = 0; i < checked; ++i) add(selection.checked[i], false);
  const int favorites = std::min<int>(selection.favoriteCount, SITES_MAX_FAVORITES);
  for (int i = 0; i < favorites; ++i) add(selection.favorites[i], true);
  std::sort(output, output + count, [](const ActiveSite& a, const ActiveSite& b) {
    if (a.km != b.km) return a.km < b.km;
    const EffectiveSite left = sitesEffectiveByIndex(a.index);
    const EffectiveSite right = sitesEffectiveByIndex(b.index);
    const int names = strcmp(left.name, right.name);
    if (names) return names < 0;
    return left.id < right.id;
  });
  return count;
}

static void sitesAddRose(SitesView& view, const EffectiveSite& site, const ActiveSite& active) {
  if (view.listCount < SITES_MAX_ACTIVE) {
    SiteListRow& entry = view.list[view.listCount++];
    siteCopyName(entry.name, sizeof(entry.name), site.name);
    entry.km = active.km;
    entry.directions = site.directions;
    entry.elevationM = site.elevationM;
    entry.kind = site.kind;
    entry.favorite = active.favorite;
  }
  if (site.kind != SITE_SLOPE) return;
  SiteRow& row = view.rose[view.roseCount++];
  siteCopyName(row.name, sizeof(row.name), site.name);
  row.km = active.km;
  row.directions = site.directions;
  row.kind = site.kind;
  row.favorite = active.favorite;
}

void sitesCompute(SitesView& view, const SitesSelection& selection, bool stationValid,
                  double lat, double lon, const Forecast& forecast) {
  sitesResetView(view);
  view.enabled = selection.enabled;
  view.stationValid = stationValid;
  view.limitsConfigured = selection.limitsConfigured &&
      validSiteLimits(selection.minWind, selection.maxWind, selection.maxGust);
  view.radiusKm = selection.radiusKm;
  view.hiddenKinds = selection.hiddenKinds;
  view.minWind = selection.minWind;
  view.maxWind = selection.maxWind;
  view.maxGust = selection.maxGust;
  view.considerSunset = selection.considerSunset;
  view.forecastAvailable = forecast.available;
  view.forecastStale = forecast.stale;
  view.forecastFetchedAt = forecast.fetchedAt;
  if (!stationValid) return;
  ActiveSite active[SITES_MAX_ACTIVE];
  const int count = sitesActive(selection, lat, lon, active, SITES_MAX_ACTIVE);
  view.watched = uint16_t(count);
  for (int i = 0; i < count; ++i) {
    const EffectiveSite site = sitesEffectiveByIndex(active[i].index);
    if (!site.directions) ++view.unknownDirection;
    sitesAddRose(view, site, active[i]);
  }
  for (int day = 0; day < 3; ++day) {
    SitesDay& target = view.days[day];
    const ForecastDay& source = forecast.days[day];
    memcpy(target.date, source.date, sizeof(target.date));
    target.date[sizeof(target.date) - 1] = '\0';
    uint8_t eligible = 0;
    for (int slot = 0; slot < SITES_SLOTS; ++slot) {
      const ForecastWind& wind = source.winds[slot];
      SitesSlot& state = target.slots[slot];
      state.state = forecast.available ? siteSlotState(wind, selection) : SlotState::Missing;
      state.valid = state.state != SlotState::Missing;
      if (state.valid) {
        state.direction = wind.direction;
        state.speed = wind.speed;
        state.hasGust = isfinite(wind.gust) && wind.gust >= 0;
        state.gust = state.hasGust ? wind.gust : 0;
      }
      const int sunset = selection.considerSunset
          ? sunsetMinute(forecast.sunsets, source.date, forecast.utcOffset,
                         forecast.available ? forecast.utcOffset : INT32_MIN) : -1;
      if (state.state == SlotState::Eligible &&
          (sunset < 0 || FORECAST_PERIOD_HOURS[slot]*60 < sunset))
        eligible |= uint8_t(1) << slot;
    }
    // A stale forecast still shows its reported winds, but never recommends.
    if (forecast.stale) eligible = 0;
    if (!eligible) continue;
    for (int i = 0; i < count; ++i) {
      const EffectiveSite site = sitesEffectiveByIndex(active[i].index);
      if ((site.kind == SITE_SLOPE && (selection.hiddenKinds & SITE_HIDE_SLOPE)) ||
          (site.kind == SITE_TOWING && (selection.hiddenKinds & SITE_HIDE_TOWING))) continue;
      if (!site.directions) continue;  // not assessable, counted separately
      uint8_t slots = 0;
      for (int slot = 0; slot < SITES_SLOTS; ++slot) {
        if (!(eligible & (uint8_t(1) << slot))) continue;
        if (siteMatchesWind(site.directions, target.slots[slot].direction))
          slots |= uint8_t(1) << slot;
      }
      if (!slots) continue;
      ++target.matched;
      if (target.rowCount >= SITES_DAY_ROWS) continue;
      SiteRow& row = target.rows[target.rowCount++];
      siteCopyName(row.name, sizeof(row.name), site.name);
      row.km = active[i].km;
      row.directions = site.directions;
      row.kind = site.kind;
      row.favorite = active[i].favorite;
      row.slots = slots;
    }
  }
}

void siteResolveLaunch(SiteForecast& entry) {
  entry.launchFetchedAt = 0;
  if (!entry.timeline.available) return;
  for (int d = 0; d < 3; ++d) {
    SiteForecastDay& day = entry.timeline.days[d];
    const SiteColumnHour* columnDay[SITE_WIND_MODELS] = {};
    for (int model = 0; model < SITE_WIND_MODELS; ++model) {
      const SiteWindColumn& column = entry.columns[model];
      if (!column.available || !entry.forecast.available ||
          column.utcOffset != entry.forecast.utcOffset || !day.date[0]) continue;
      for (int i = 0; i < 3; ++i)
        if (!strcmp(column.dates[i], day.date)) columnDay[model] = column.hours[i];
    }
    for (int h = 0; h < SITE_FORECAST_HOURS; ++h) {
      SiteForecastHour& hour = day.hours[h];
      hour.launch = ForecastWind();
      hour.launchBasis = LaunchBasis::Model;
      hour.launchSource = ForecastSource::None;
      for (int model = 0; model < SITE_WIND_MODELS; ++model) {
        if (!columnDay[model] || !columnDay[model][h].computed) continue;
        hour.launch = columnDay[model][h].wind;
        hour.launchBasis = LaunchBasis::Model;
        hour.launchSource = model ? ForecastSource::IconEU : ForecastSource::IconD2;
        const int64_t fetched = entry.columns[model].fetchedAt;
        if (!entry.launchFetchedAt || fetched < entry.launchFetchedAt)
          entry.launchFetchedAt = fetched;
        break;
      }
      if (!hour.launch.valid && hour.wind.valid) {
        hour.launch = hour.wind;
        hour.launchBasis = LaunchBasis::Ground;
        hour.launchSource = hour.source;
      }
    }
    for (ForecastDay& summary : entry.forecast.days) {
      if (strcmp(summary.date, day.date)) continue;
      for (int period = 0; period < 3; ++period) {
        const ForecastWind& launch =
            day.hours[FORECAST_PERIOD_HOURS[period]-SITE_FORECAST_FIRST_HOUR].launch;
        if (launch.valid) summary.winds[period] = launch;
      }
    }
  }
}

SiteForecastHour siteShownHour(const SiteForecastHour* own, bool ownOld, const char* date,
                               int hourIndex, int32_t siteOffset, const StationWinds* station,
                               int64_t now) {
  SiteForecastHour shown;
  if (own) shown = *own;
  shown.launchOld = false;
  if (shown.launch.valid) {
    shown.launchOld = ownOld;
    return shown;
  }
  shown.launch = ForecastWind();
  shown.launchBasis = LaunchBasis::Model;
  shown.launchSource = ForecastSource::None;
  if (!station || !station->available || !station->timeline.available || !date || !date[0] ||
      hourIndex < 0 || hourIndex >= SITE_FORECAST_HOURS || station->fetchedAt <= 0 ||
      now < station->fetchedAt || now - station->fetchedAt > FORECAST_VALID_SECONDS ||
      (siteOffset != INT32_MIN && siteOffset != station->utcOffset)) return shown;
  for (const SiteForecastDay& day : station->timeline.days) {
    if (strcmp(day.date, date) || !day.hours[hourIndex].wind.valid) continue;
    shown.launch = day.hours[hourIndex].wind;
    shown.launchBasis = LaunchBasis::Station;
    shown.launchSource = day.hours[hourIndex].source;
    break;
  }
  return shown;
}

namespace {
SitePlanCell planCell(const SiteForecastHour& hour, uint16_t directions,
                      const SitesSelection& selection) {
  SitePlanCell cell;
  cell.weatherCode = hour.weatherCode;
  if (hour.night) cell.flags |= SITE_CELL_NIGHT;
  const SiteHourCheck check = siteHourCheck(hour, directions, selection);
  if (check.state == SlotState::Missing) return cell;
  cell.flags |= SITE_CELL_WIND;
  if (hour.launchBasis == LaunchBasis::Ground) cell.flags |= SITE_CELL_GROUND;
  if (hour.launchBasis == LaunchBasis::Station) cell.flags |= SITE_CELL_STATION;
  if (hour.launchOld) cell.flags |= SITE_CELL_OLD;
  cell.speed = uint8_t(std::min(255L, lroundf(hour.launch.speed)));
  float direction = fmodf(hour.launch.direction, 360.0f);
  if (direction < 0) direction += 360.0f;
  cell.direction = uint16_t(lroundf(direction)) % 360;
  if (isfinite(hour.launch.gust) && hour.launch.gust >= 0) {
    cell.flags |= SITE_CELL_GUST;
    cell.gust = uint8_t(std::min(255L, lroundf(hour.launch.gust)));
  }
  if (check.flyable()) cell.flags |= SITE_CELL_FLYABLE;
  return cell;
}

const SiteForecastDay* timelineDay(const SiteForecastTimeline& timeline, const char* date) {
  if (!date[0]) return nullptr;
  for (const SiteForecastDay& day : timeline.days)
    if (!strcmp(day.date, date)) return &day;
  return nullptr;
}

void addPlanRow(SitePlan& plan, const SitePlanRow& row) {
  if (!row.flyable || plan.count >= SITES_MAX_ACTIVE) return;
  // Most flyable hours first; sites arrive nearest first, so ties keep that order.
  int at = plan.count++;
  while (at > 0 && plan.rows[at-1].flyable < row.flyable) {
    plan.rows[at] = plan.rows[at-1];
    --at;
  }
  plan.rows[at] = row;
}

// The hours of one site against the limits, for the today and the two-day
// page: its own forecast (`timeline`, null without one) and, for hours
// without a wind of its own, the station's.
void addSitePlans(SitesView& view, const EffectiveSite& site, const ActiveSite& active,
                  const SiteForecastTimeline* timeline, const SitesSelection& selection,
                  bool localOld, const Forecast* weather, bool diagram,
                  const StationWinds* station, int64_t now, const SunsetForecast& sunsets,
                  int32_t stationOffset) {
  static SitePlanRow row;  // large; the display task builds one view at a time
  static SiteForecastDay shown;
  const int32_t siteOffset = weather ? weather->utcOffset : INT32_MIN;
  const auto start = [&]() {
    row = SitePlanRow();
    siteCopyName(row.name, sizeof(row.name), site.name);
    row.km = active.km;
    row.directions = site.directions;
    row.localOld = localOld;
    if (weather) row.utcOffset = weather->utcOffset;
    else if (station && station->available) row.utcOffset = station->utcOffset;
  };
  // False when neither the site nor the station has this day.
  const auto resolve = [&](const char* date) {
    const SiteForecastDay* own = timeline ? timelineDay(*timeline, date) : nullptr;
    shown = SiteForecastDay();
    snprintf(shown.date, sizeof(shown.date), "%s", date);
    bool any = own != nullptr;
    for (int h = 0; h < SITE_FORECAST_HOURS; ++h) {
      shown.hours[h] = siteShownHour(own ? &own->hours[h] : nullptr, localOld, date, h,
                                     siteOffset, station, now);
      any |= shown.hours[h].launch.valid;
    }
    return any;
  };
  if (view.days[0].date[0] && resolve(view.days[0].date)) {
    start();
    const int sunset = selection.considerSunset
        ? sunsetMinute(sunsets, shown.date, row.utcOffset, stationOffset) : -1;
    bool delivered = false;
    for (int i = 0; i < SITES_TODAY_HOURS; ++i) {
      const int index = SITES_TODAY_FIRST_HOUR + i - SITE_FORECAST_FIRST_HOUR;
      row.cells[i] = planCell(shown.hours[index], site.directions, selection);
      if (sunset >= 0 && (SITES_TODAY_FIRST_HOUR + i)*60 >= sunset)
        row.cells[i].flags &= ~SITE_CELL_FLYABLE;
      delivered |= (row.cells[i].flags & SITE_CELL_WIND) != 0;
      row.flyable += row.cells[i].flyable();
    }
    if (delivered) ++view.todayChecked;
    if (diagram && row.flyable >= SITES_DIAGRAM_MIN_HOURS && view.hourlyCount < SITES_DAY_ROWS) {
      row.hourly = int16_t(view.hourlyCount++);
      SiteHourly& detail = view.hourly[row.hourly];
      detail.forecast = shown;
      detail.latE6 = site.latE6;
      detail.lonE6 = site.lonE6;
      detail.elevationM = site.elevationM;
      detail.utcOffset = row.utcOffset == INT32_MIN ? 0 : row.utcOffset;
      detail.fetchedAt = weather ? weather->fetchedAt : 0;
    }
    addPlanRow(view.today, row);
  }
  start();
  for (int d = 0; d < 2; ++d) {
    if (!view.days[d+1].date[0] || !resolve(view.days[d+1].date)) continue;
    const int sunset = selection.considerSunset
        ? sunsetMinute(sunsets, shown.date, row.utcOffset, stationOffset) : -1;
    for (int i = 0; i < SITES_AHEAD_TIMES; ++i) {
      const int index = SITES_AHEAD_FIRST_HOUR + i*SITES_AHEAD_STEP - SITE_FORECAST_FIRST_HOUR;
      SitePlanCell& cell = row.cells[d*SITES_AHEAD_TIMES + i];
      cell = planCell(shown.hours[index], site.directions, selection);
      if (sunset >= 0 && (SITES_AHEAD_FIRST_HOUR + i*SITES_AHEAD_STEP)*60 >= sunset)
        cell.flags &= ~SITE_CELL_FLYABLE;
      row.flyable += cell.flyable();
    }
  }
  addPlanRow(view.ahead, row);
}
}  // namespace

bool sitesDiagramSelected(const SitesDiagrams* diagrams, uint32_t id) {
  if (!diagrams) return false;
  const int count = std::min<int>(diagrams->count, SITES_MAX_ACTIVE);
  for (int i = 0; i < count; ++i)
    if (diagrams->ids[i] == id) return true;
  return false;
}

int sitesPlanPageCount(const SitePlan& plan) {
  return (plan.count + SITES_PLAN_PAGE_ROWS - 1) / SITES_PLAN_PAGE_ROWS;
}

void sitesComputeLocal(SitesView& view, const SitesSelection& selection, bool stationValid,
                       double lat, double lon, const Forecast& station,
                       const SiteForecast* forecasts, int forecastCount, int64_t now,
                       const SitesDiagrams* diagrams, const StationWinds* stationWinds) {
  sitesResetView(view);
  view.enabled = selection.enabled;
  view.stationValid = stationValid;
  view.limitsConfigured = selection.limitsConfigured &&
      validSiteLimits(selection.minWind, selection.maxWind, selection.maxGust);
  view.radiusKm = selection.radiusKm;
  view.hiddenKinds = selection.hiddenKinds;
  view.minWind = selection.minWind;
  view.maxWind = selection.maxWind;
  view.maxGust = selection.maxGust;
  view.considerRain = selection.considerRain;
  view.considerSunset = selection.considerSunset;
  for (int day = 0; day < 3; ++day) {
    if (station.days[day].date[0]) {
      memcpy(view.days[day].date, station.days[day].date, sizeof(view.days[day].date));
    } else {
      const time_t stamp = static_cast<time_t>(now + day * 86400);
      struct tm local;
      if (localtime_r(&stamp, &local))
        strftime(view.days[day].date, sizeof(view.days[day].date), "%Y-%m-%d", &local);
    }
  }
  if (!stationValid) return;
  ActiveSite active[SITES_MAX_ACTIVE];
  const int count = sitesActive(selection, lat, lon, active, SITES_MAX_ACTIVE);
  view.watched = uint16_t(count);
  bool stale = false;
  const bool stationFresh = station.available && !station.stale && station.fetchedAt > 0 &&
      now >= station.fetchedAt && now - station.fetchedAt <= FORECAST_VALID_SECONDS;
  for (int i = 0; i < count; ++i) {
    const EffectiveSite site = sitesEffectiveByIndex(active[i].index);
    if (!site.directions) ++view.unknownDirection;
    sitesAddRose(view, site, active[i]);
    const Forecast* weather = nullptr;
    const SiteForecastTimeline* timeline = nullptr;
    int64_t launchFetchedAt = 0;
    for (int j = 0; j < forecastCount; ++j) {
      if (forecasts[j].id == site.id && forecasts[j].latE6 == site.latE6 &&
          forecasts[j].lonE6 == site.lonE6 &&
          forecasts[j].elevationM == site.elevationM) {
        weather = &forecasts[j].forecast;
        timeline = &forecasts[j].timeline;
        launchFetchedAt = forecasts[j].launchFetchedAt;
        break;
      }
    }
    // The last successfully loaded local forecast stays in use while it
    // still covers a displayed day, however old it is; it is only marked.
    bool usable = false;
    if (weather && weather->available) {
      for (const auto& candidate : weather->days)
        for (const SitesDay& shown : view.days)
          usable = usable || (shown.date[0] && !strcmp(candidate.date, shown.date));
    }
    const auto aged = [now](int64_t fetched) {
      return now < fetched || now - fetched > FORECAST_VALID_SECONDS;
    };
    bool stationFallback = false, localOld = false;
    if (usable) {
      localOld = aged(weather->fetchedAt) || (launchFetchedAt && aged(launchFetchedAt));
      if (localOld) ++view.forecastOld;
    } else {
      ++view.forecastMissing;
      stale |= weather && weather->available;
    }
    const bool shownKind = site.directions &&
        !((site.kind == SITE_SLOPE && (selection.hiddenKinds & SITE_HIDE_SLOPE)) ||
          (site.kind == SITE_TOWING && (selection.hiddenKinds & SITE_HIDE_TOWING)));
    // Hours without a wind of the site's own are filled from the station's
    // hourly wind ("**"); a site without any forecast of its own is "?".
    const bool ownTimeline = usable && timeline && timeline->available;
    if (shownKind && (ownTimeline || stationWinds))
      addSitePlans(view, site, active[i], ownTimeline ? timeline : nullptr, selection,
                   ownTimeline ? localOld : true, ownTimeline ? weather : nullptr,
                   sitesDiagramSelected(diagrams, site.id), stationWinds, now, station.sunsets,
                   station.available ? station.utcOffset : INT32_MIN);
    if (!usable) {
      if (!stationFresh) continue;
      weather = &station;
      stationFallback = true;
      ++view.forecastFallback;
    }
    view.forecastAvailable = true;
    if (!view.forecastFetchedAt || weather->fetchedAt < view.forecastFetchedAt)
      view.forecastFetchedAt = weather->fetchedAt;
    if (!shownKind) continue;
    bool incomplete = false;
    for (int day = 0; day < 3; ++day) {
      SitesDay& target = view.days[day];
      const ForecastDay* source = nullptr;
      for (const auto& candidate : weather->days)
        if (target.date[0] && !strcmp(candidate.date, target.date)) source = &candidate;
      if (!source) { incomplete = true; continue; }
      const int sunset = selection.considerSunset
          ? sunsetMinute(station.sunsets, target.date, weather->utcOffset,
                         station.available ? station.utcOffset : INT32_MIN) : -1;
      SitesSlot slots[SITES_SLOTS];
      uint8_t eligible = 0;
      for (int slot = 0; slot < SITES_SLOTS; ++slot) {
        const ForecastWind& wind = source->winds[slot];
        slots[slot].state = siteSlotState(wind, selection);
        if (slots[slot].state == SlotState::Missing ||
            slots[slot].state == SlotState::GustMissing) incomplete = true;
        slots[slot].valid = slots[slot].state != SlotState::Missing;
        if (slots[slot].valid) {
          slots[slot].direction = wind.direction;
          slots[slot].speed = wind.speed;
          slots[slot].hasGust = isfinite(wind.gust) && wind.gust >= 0;
          slots[slot].gust = slots[slot].hasGust ? wind.gust : 0;
        }
        if (slots[slot].state == SlotState::Eligible &&
            siteMatchesWind(site.directions, wind.direction) &&
            (sunset < 0 || FORECAST_PERIOD_HOURS[slot]*60 < sunset))
          eligible |= uint8_t(1) << slot;
      }
      if (!eligible) continue;
      ++target.matched;
      if (target.rowCount >= SITES_DAY_ROWS) continue;
      const int rowIndex = target.rowCount++;
      SiteRow& row = target.rows[rowIndex];
      siteCopyName(row.name, sizeof(row.name), site.name);
      row.km = active[i].km;
      row.directions = site.directions;
      row.kind = site.kind;
      row.favorite = active[i].favorite;
      row.slots = eligible;
      row.stationFallback = stationFallback;
      row.localOld = localOld;
      for (int slot = 0; slot < SITES_SLOTS; ++slot) row.winds[slot] = slots[slot];
    }
    if (incomplete && !stationFallback) ++view.forecastMissing;
  }
  view.forecastStale = !view.forecastAvailable && stale;
}

uint32_t sitesForecastFingerprint(const Forecast& forecast) {
  uint32_t hash = 2166136261u;
  const auto mix = [&hash](const void* data, size_t size) {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) {
      hash ^= bytes[i];
      hash *= 16777619u;
    }
  };
  const uint8_t flags = uint8_t(forecast.available ? 1 : 0) |
      uint8_t(forecast.stale ? 2 : 0);
  mix(&flags, sizeof(flags));
  mix(forecast.sunsets.times, sizeof(forecast.sunsets.times));
  mix(&forecast.sunsets.utcOffset, sizeof(forecast.sunsets.utcOffset));
  mix(&forecast.utcOffset, sizeof(forecast.utcOffset));
  for (int day = 0; day < 3; ++day) {
    const ForecastDay& source = forecast.days[day];
    mix(source.date, sizeof(source.date));
    for (int slot = 0; slot < SITES_SLOTS; ++slot) {
      const ForecastWind& wind = source.winds[slot];
      const uint8_t valid = wind.valid ? 1 : 0;
      mix(&valid, sizeof(valid));
      if (!wind.valid) continue;
      mix(&wind.direction, sizeof(wind.direction));
      mix(&wind.speed, sizeof(wind.speed));
      mix(&wind.gust, sizeof(wind.gust));
    }
  }
  return hash;
}

int sitesPageCount(const SitesView& view) {
  return sitesPlanPageCount(view.today) + sitesPlanPageCount(view.ahead) +
      std::min<int>(view.hourlyCount, SITES_DAY_ROWS);
}

SitesPagePosition sitesPagePosition(const SitesView& view, int page) {
  SitesPagePosition position;
  if (page < 0) return position;
  const int today = sitesPlanPageCount(view.today), ahead = sitesPlanPageCount(view.ahead);
  if (page < today) {
    position.kind = SitesPageKind::Today;
    position.part = page;
    position.parts = today;
    return position;
  }
  page -= today;
  // Diagram pages keep the order of the today list.
  for (int row = 0; row < std::min<int>(view.today.count, SITES_MAX_ACTIVE); ++row) {
    if (view.today.rows[row].hourly < 0) continue;
    if (!page--) {
      position.kind = SitesPageKind::Diagram;
      position.row = row;
      return position;
    }
  }
  if (page < ahead) {
    position.kind = SitesPageKind::Ahead;
    position.part = page;
    position.parts = ahead;
    return position;
  }
  return position;
}

bool siteTodayStillFlyable(const SitesView& view, const SitePlanRow& row, int64_t now) {
  const char* date = view.days[0].date;
  if (now <= 1700000000 || row.utcOffset < -50400 || row.utcOffset > 50400 ||
      strlen(date) != 10) return false;
  for (int i = 0; i < 10; ++i)
    if (i == 4 || i == 7 ? date[i] != '-' : date[i] < '0' || date[i] > '9') return false;
  for (int i = 0; i < SITES_TODAY_HOURS; ++i)
    if (row.cells[i].flyable() &&
        !forecastHourPassed(date, SITES_TODAY_FIRST_HOUR + i, now, row.utcOffset))
      return true;
  return false;
}

bool sitesTodayAssessedNoMatch(const SitesView& view, int64_t now) {
  for (int i = 0; i < std::min<int>(view.today.count, SITES_MAX_ACTIVE); ++i)
    if (siteTodayStillFlyable(view, view.today.rows[i], now)) return false;
  return true;
}

bool sitesTodayNoForecast(const SitesView& view) {
  return view.todayChecked == 0;
}

uint64_t sitesIntroListSignature(const SitesView& view, int64_t now) {
  const int count = std::min<int>(view.today.count, SITES_MAX_ACTIVE);
  uint64_t hash = 14695981039346656037ULL;
  for (int i = 0; i < count; ++i) {
    if (!siteTodayStillFlyable(view, view.today.rows[i], now)) continue;
    hash = (hash ^ 0xff) * 1099511628211ULL;
    for (const char c : view.today.rows[i].name) {
      hash = (hash ^ static_cast<uint8_t>(c)) * 1099511628211ULL;
      if (!c) break;
    }
  }
  return hash;
}

int sitesRoseMidpoint(uint16_t directions) {
  if (!directions) return -1;
  if (directions == 0xFFFF) return 0;
  int start = 0, longest = 0;
  for (int sector = 0; sector < 16; ++sector) {
    if (!(directions & (1u << sector)) ||
        (directions & (1u << ((sector + 15) % 16)))) continue;
    int length = 1;
    while (length < 16 && (directions & (1u << ((sector + length) % 16)))) ++length;
    if (length > longest) { start = sector; longest = length; }
  }
  return (start * 2 + longest - 1) % 32;
}

void sitesRoseLabels(const SitesView& view, SitesRoseLabels& labels) {
  labels = SitesRoseLabels();
  for (int i = 0; i < std::min<int>(view.roseCount, SITES_MAX_ACTIVE); ++i) {
    const int angle = sitesRoseMidpoint(view.rose[i].directions);
    int side = angle > 0 && angle < 16 ? 1 : angle > 16 ? 0 :
        (labels.counts[0] <= labels.counts[1] ? 0 : 1);
    if (labels.counts[side] == SITES_ROSE_LABELS_PER_SIDE) side = 1 - side;
    if (labels.counts[side] == SITES_ROSE_LABELS_PER_SIDE) { ++labels.omitted; continue; }
    labels.indices[side][labels.counts[side]++] = i;
  }
  for (int side = 0; side < 2; ++side) {
    std::sort(labels.indices[side], labels.indices[side] + labels.counts[side],
              [&](int a, int b) {
      const int left = sitesRoseMidpoint(view.rose[a].directions);
      const int right = sitesRoseMidpoint(view.rose[b].directions);
      if (left < 0 || right < 0) return left >= 0 && right < 0;
      const int leftY = std::min(left, 32 - left);
      const int rightY = std::min(right, 32 - right);
      return leftY == rightY ? a < b : leftY < rightY;
    });
  }
}

int sitesRosePageCount(const SitesView&) { return 1; }

int sitesListPageCount(const SitesView& view) {
  return (std::min<int>(view.listCount, SITES_MAX_ACTIVE) + SITES_LIST_PAGE_ROWS - 1) /
      SITES_LIST_PAGE_ROWS;
}

}  // namespace flat
