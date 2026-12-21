// Host test for the launch-site model: sectors, direction text, distance,
// wind limits and the 3-day matching behind "Windprognose & Fluggelände".
// Uses its own small database instead of the generated sites_db.cpp so the
// expectations stay readable.
#include <initializer_list>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "sites_model.h"

namespace flat {

// bit 0 = N, clockwise; 0xC001 = NW+NNW+N (wrap across north).
const SiteRecord kSiteDb[] = {
    {1, 47050000, 11000000, 0x0001, SITE_SLOPE, "Alpha"},         // ~5.6 km N
    {2, 47200000, 11000000, 0xC001, SITE_TOWING, "Bravo"},        // ~22.2 km NW-N
    {3, 47500000, 11000000, 0x0001, SITE_SLOPE, "Charlie"},       // ~55.6 km N
    {4, 47100000, 11000000, 0x0000, SITE_TOWING, "Delta"},        // ~11.1 km no dirs
    {9, 46900000, 11000000, 0x0100, SITE_SLOPE, "Echo"},          // ~11.1 km S
    {7, 47150000, 11000000, 0x0001, SITE_SLOPE, "Aaa"},           // tie pair...
    {8, 47150000, 11000000, 0x0001, SITE_SLOPE, "Aab"},           // ...same spot
    {10, 47010000, 11000000, 0x0001, SITE_SLOPE, "R1"},
    {11, 47020000, 11000000, 0x0001, SITE_SLOPE, "R2"},
    {12, 47030000, 11000000, 0x0001, SITE_SLOPE, "R3"},
    {13, 47040000, 11000000, 0x0001, SITE_SLOPE, "R4"},
    {14, 47060000, 11000000, 0x0001, SITE_SLOPE, "R5"},
    {15, 47070000, 11000000, 0x0001, SITE_SLOPE, "R6"},
    {16, 47080000, 11000000, 0x0001, SITE_SLOPE, "R7", 1250},     // the only known launch height
};
const int kSiteDbCount = int(sizeof(kSiteDb) / sizeof(kSiteDb[0]));
const char kSiteDbSource[] = "test";

}  // namespace flat

using namespace flat;

namespace {

const double LAT = 47.0, LON = 11.0;

ForecastWind wind(float direction, float speed, float gust) {
  ForecastWind w;
  w.valid = true;
  w.direction = direction;
  w.speed = speed;
  w.gust = gust;
  return w;
}

SitesSelection limits_10_30_40() {
  SitesSelection s;
  s.limitsConfigured = true;
  s.minWind = 10;
  s.maxWind = 30;
  s.maxGust = 40;
  return s;
}

void testSectors() {
  assert(siteWindSector(0) == 0);
  assert(siteWindSector(360) == 0);
  assert(siteWindSector(-11.25f) == 0);       // == 348.75
  assert(siteWindSector(11.24f) == 0);        // sector edge is exclusive
  assert(siteWindSector(11.25f) == 1);
  assert(siteWindSector(348.74f) == 15);
  assert(siteWindSector(348.75f) == 0);
  assert(siteWindSector(180) == 8);
  assert(siteWindSector(NAN) == -1);
  assert(siteWindSector(INFINITY) == -1);
  assert(strcmp(siteSectorName(1), "NNO") == 0);
  assert(strcmp(siteSectorName(-1), "?") == 0);
  assert(siteMatchesWind(0x0001, 5));
  assert(!siteMatchesWind(0x0001, 20));
  assert(!siteMatchesWind(0x0001, NAN));
  assert(!siteMatchesWind(0, 0));  // no source data never matches
}

void testDirectionsText() {
  char out[64];
  siteDirectionsText(0, out, sizeof(out));
  assert(strcmp(out, "keine Angabe") == 0);
  siteDirectionsText(0xFFFF, out, sizeof(out));
  assert(strcmp(out, "alle") == 0);
  siteDirectionsText(0xC001, out, sizeof(out));  // wrap stays one run
  assert(strcmp(out, "NW-N") == 0);
  siteDirectionsText(0x1111, out, sizeof(out));  // N O S W singles
  assert(strcmp(out, "N O S W") == 0);
  siteDirectionsText(0x0040, out, sizeof(out));
  assert(strcmp(out, "SO") == 0);
  siteDirectionsText(0x001C, out, sizeof(out));  // NO-O
  assert(strcmp(out, "NO-O") == 0);
}

void testDistance() {
  // 0.05 deg latitude = 5.56 km on the 12742 km sphere.
  const float km = siteDistanceKm(LAT, LON, 47.05, 11.0);
  assert(fabsf(km - 5.56f) < 0.02f);
  assert(siteDistanceKm(LAT, LON, LAT, LON) == 0);
  assert(fabsf(siteDistanceKm(0, 179.9, 0, -179.9) - 22.24f) < 0.1f);  // antimeridian
}

void testLimits() {
  assert(validSiteLimits(0, 40, 50));
  assert(validSiteLimits(10, 10, 0));  // min == max allowed
  assert(!validSiteLimits(41, 40, 50));
  assert(!validSiteLimits(-1, 40, 50));
  assert(!validSiteLimits(0, 301, 50));
  assert(!validSiteLimits(0, 40, 301));
  assert(!validSiteLimits(NAN, 40, 50));
  assert(!validSiteLimits(0, INFINITY, 50));
}

void testSlotState() {
  const SitesSelection s = limits_10_30_40();
  ForecastWind off;
  assert(siteSlotState(off, s) == SlotState::Missing);
  SitesSelection open;  // limits never configured
  assert(siteSlotState(wind(0, 20, 25), open) == SlotState::NoLimits);
  assert(siteSlotState(wind(0, 5, 5), s) == SlotState::WindLow);
  assert(siteSlotState(wind(0, 70, 80), s) == SlotState::WindHigh);  // the 70 km/h case
  assert(siteSlotState(wind(0, 20, NAN), s) == SlotState::GustMissing);
  assert(siteSlotState(wind(0, 20, -1), s) == SlotState::GustMissing);
  assert(siteSlotState(wind(0, 20, 50), s) == SlotState::GustHigh);  // gust-only violation
  assert(siteSlotState(wind(0, 10, 40), s) == SlotState::Eligible);  // inclusive bounds
  assert(siteSlotState(wind(0, 30, 40), s) == SlotState::Eligible);
  assert(siteSlotState(wind(NAN, 20, 25), s) == SlotState::Missing);
}

// Hourly check: wind at launch height and ground gust against the limits,
// wind direction against the site's 16 launch sectors. Missing data, missing
// limits and sites without direction data are never flyable.
void testHourCheck() {
  const SitesSelection s = limits_10_30_40();
  const uint16_t south = 1u << 8, ssw = 1u << 9, sw = 1u << 10;
  SiteForecastHour hour;
  assert(!siteHourCheck(hour, 0xFFFF, s).flyable());  // nothing delivered
  assert(siteHourCheck(hour, 0xFFFF, s).state == SlotState::Missing);
  hour.wind = wind(180, 20, 25);  // the 10 m wind alone does not count
  assert(!siteHourCheck(hour, south, s).flyable());
  hour.launch = wind(180, 20, 25);
  assert(siteHourCheck(hour, south, s).flyable());
  // S, SSW and SW are three different sectors of 22.5 degrees each.
  assert(!siteHourCheck(hour, ssw, s).flyable() && !siteHourCheck(hour, sw, s).flyable());
  hour.launch.direction = 191;  // still S (168.75 to 191.25)
  assert(siteHourCheck(hour, south, s).flyable() && !siteHourCheck(hour, ssw, s).flyable());
  hour.launch.direction = 192;  // SSW
  assert(!siteHourCheck(hour, south, s).flyable() && siteHourCheck(hour, ssw, s).flyable());
  hour.launch.direction = 225;  // SW
  assert(siteHourCheck(hour, sw, s).flyable() && !siteHourCheck(hour, ssw, s).flyable());
  assert(siteHourCheck(hour, south | sw, s).flyable());  // separate sectors
  assert(siteHourCheck(hour, 0xFFFF, s).flyable());      // all-round
  assert(!siteHourCheck(hour, 0, s).flyable());          // no direction data
  assert(siteHourCheck(hour, 0, s).state == SlotState::Eligible && !siteHourCheck(hour, 0, s).direction);
  // Limits as in the daily check.
  hour.launch = wind(225, 31, 35);
  assert(siteHourCheck(hour, sw, s).state == SlotState::WindHigh && !siteHourCheck(hour, sw, s).flyable());
  hour.launch = wind(225, 20, 41);
  assert(siteHourCheck(hour, sw, s).state == SlotState::GustHigh && !siteHourCheck(hour, sw, s).flyable());
  hour.launch = wind(225, 20, NAN);
  assert(siteHourCheck(hour, sw, s).state == SlotState::GustMissing && !siteHourCheck(hour, sw, s).flyable());
  hour.launch = wind(225, 20, 25);
  SitesSelection open;  // limits never configured
  assert(siteHourCheck(hour, sw, open).state == SlotState::NoLimits && !siteHourCheck(hour, sw, open).flyable());

  // Counting: today 09-19 h hourly, later days 09/12/15/18 h.
  SiteForecastDay day;
  assert(siteFlyableHours(day, sw, s, 9, 1, 11) == 0);  // no date: no forecast
  strcpy(day.date, "2026-07-12");
  for (int i = 0; i < SITE_FORECAST_HOURS; ++i) day.hours[i].launch = wind(225, 20, 25);
  assert(siteFlyableHours(day, sw, s, 9, 1, 11) == 11);  // 20 h is not counted
  assert(siteFlyableHours(day, sw, s, 9, 3, 4) == 4);
  assert(siteFlyableHours(day, south, s, 9, 1, 11) == 0);
  day.hours[6].launch = ForecastWind();            // 15 h missing
  day.hours[3].launch.direction = 180;             // 12 h from S
  assert(siteFlyableHours(day, sw, s, 9, 1, 11) == 9);
  assert(siteFlyableHours(day, sw, s, 9, 3, 4) == 2);    // 09 and 18 h
  assert(siteFlyableHours(day, sw, s, 8, 1, 30) == 10);  // out-of-range hours are ignored
  assert(siteFlyableHours(day, sw, s, 9, 0, 4) == 0);
}

void testActive() {
  SitesSelection s = limits_10_30_40();
  s.checked[0] = 1; s.checked[1] = 2; s.checked[2] = 3; s.checked[3] = 4;
  s.checked[4] = 1;    // duplicate
  s.checked[5] = 999;  // unknown ID from an older database: skipped
  s.checkedCount = 6;
  ActiveSite active[SITES_MAX_ACTIVE];
  int count = sitesActive(s, LAT, LON, active, SITES_MAX_ACTIVE);
  assert(count == 3);  // Charlie (55.6 km) is beyond the 30 km radius
  assert(kSiteDb[active[0].index].id == 1);  // Alpha 5.6 km
  assert(kSiteDb[active[1].index].id == 4);  // Delta 11.1 km
  assert(kSiteDb[active[2].index].id == 2);  // Bravo 22.2 km
  assert(!active[0].favorite);

  // A favorite is watched at any distance but never jumps ahead of closer sites.
  s.favorites[0] = 3;
  s.favoriteCount = 1;
  count = sitesActive(s, LAT, LON, active, SITES_MAX_ACTIVE);
  assert(count == 4);
  assert(kSiteDb[active[0].index].id == 1);
  assert(kSiteDb[active[3].index].id == 3 && active[3].favorite);

  // Checked and favorite at once stays one entry, flagged as favorite.
  s.favorites[1] = 1;
  s.favoriteCount = 2;
  count = sitesActive(s, LAT, LON, active, SITES_MAX_ACTIVE);
  assert(count == 4);
  assert(kSiteDb[active[0].index].id == 1 && active[0].favorite);

  // Equal distance: deterministic name tiebreak.
  SitesSelection tie = limits_10_30_40();
  tie.checked[0] = 8; tie.checked[1] = 7;
  tie.checkedCount = 2;
  count = sitesActive(tie, LAT, LON, active, SITES_MAX_ACTIVE);
  assert(count == 2);
  assert(strcmp(kSiteDb[active[0].index].name, "Aaa") == 0);
  assert(strcmp(kSiteDb[active[1].index].name, "Aab") == 0);
}

Forecast baseForecast() {
  Forecast f;
  f.available = true;
  f.stale = false;
  f.fetchedAt = 1700000000;
  strcpy(f.days[0].date, "2024-05-01");
  strcpy(f.days[1].date, "2024-05-02");
  strcpy(f.days[2].date, "2024-05-03");
  return f;
}

void testCompute() {
  SitesSelection s = limits_10_30_40();
  s.checked[0] = 1; s.checked[1] = 2; s.checked[2] = 9; s.checked[3] = 4;
  s.checkedCount = 4;
  s.favorites[0] = 3;
  s.favoriteCount = 1;

  Forecast f = baseForecast();
  f.days[0].winds[0] = wind(0, 20, 25);     // N, eligible
  f.days[0].winds[1] = wind(180, 20, 25);   // S, eligible
  //      winds[2] stays invalid -> Missing
  for (int slot = 0; slot < 3; ++slot) f.days[1].winds[slot] = wind(0, 70, 80);  // too strong
  f.days[2].winds[0] = wind(0, 20, 50);     // gust above limit
  f.days[2].winds[1] = wind(0, 20, NAN);    // gust missing, never treated as calm

  SitesView view;
  sitesCompute(view, s, true, LAT, LON, f);
  assert(view.enabled && view.stationValid && view.limitsConfigured);
  assert(view.watched == 5);
  assert(view.roseCount == 3);
  assert(!strcmp(view.rose[0].name, "Alpha"));
  assert(view.rose[2].favorite && !strcmp(view.rose[2].name, "Charlie"));
  assert(view.unknownDirection == 1);  // Delta has no source directions
  assert(strcmp(view.days[0].date, "2024-05-01") == 0);

  // Day 0: Alpha/Bravo/Charlie match the 8h north wind, Echo the 12h south
  // wind; Delta (no directions) never matches. Nearest first.
  const SitesDay& d0 = view.days[0];
  assert(d0.slots[0].state == SlotState::Eligible);
  assert(d0.slots[1].state == SlotState::Eligible);
  assert(d0.slots[2].state == SlotState::Missing);
  assert(d0.matched == 4 && d0.rowCount == 4);
  assert(strcmp(d0.rows[0].name, "Alpha") == 0 && d0.rows[0].slots == 0x1);
  assert(strcmp(d0.rows[1].name, "Echo") == 0 && d0.rows[1].slots == 0x2);
  assert(strcmp(d0.rows[2].name, "Bravo") == 0);  // NW-N wrap covers N
  assert(strcmp(d0.rows[3].name, "Charlie") == 0 && d0.rows[3].favorite);
  assert(fabsf(d0.rows[0].km - 5.56f) < 0.02f);
  assert(d0.rows[0].kind == SITE_SLOPE && d0.rows[2].kind == SITE_TOWING);

  // Filter proposals, including distant favorites, on every forecast day.
  f.days[1].winds[0] = wind(0, 20, 25);
  s.favorites[1] = 2;
  s.favoriteCount = 2;
  s.hiddenKinds = SITE_HIDE_TOWING;
  sitesCompute(view, s, true, LAT, LON, f);
  assert(view.watched == 5 && view.days[0].matched == 3 && view.days[1].matched == 2);
  for (int day = 0; day < 2; ++day)
    for (int i = 0; i < view.days[day].rowCount; ++i)
      assert(view.days[day].rows[i].kind == SITE_SLOPE);
  s.hiddenKinds = SITE_HIDE_SLOPE;
  sitesCompute(view, s, true, LAT, LON, f);
  assert(view.roseCount == 3);
  assert(view.days[0].matched == 1 && view.days[1].matched == 1);
  assert(view.days[0].rows[0].kind == SITE_TOWING && view.days[0].rows[0].favorite);
  s.hiddenKinds = SITE_HIDE_SLOPE | SITE_HIDE_TOWING;
  sitesCompute(view, s, true, LAT, LON, f);
  assert(view.watched == 5 && view.days[0].matched == 0 && view.days[1].matched == 0);
  s.hiddenKinds = 0;
  s.favoriteCount = 1;
  f.days[1].winds[0] = wind(0, 70, 80);
  sitesCompute(view, s, true, LAT, LON, f);

  // Day 1: every hour above the limit - nothing recommended.
  assert(view.days[1].slots[0].state == SlotState::WindHigh);
  assert(view.days[1].matched == 0 && view.days[1].rowCount == 0);
  assert(view.days[1].slots[0].speed == 70);  // header still shows the report

  // Day 2: gust violation and missing gust - nothing recommended.
  assert(view.days[2].slots[0].state == SlotState::GustHigh);
  assert(view.days[2].slots[1].state == SlotState::GustMissing);
  assert(!view.days[2].slots[1].hasGust);
  assert(view.days[2].matched == 0);

  // Stale forecast: winds still shown, matching fully suppressed.
  f.stale = true;
  sitesCompute(view, s, true, LAT, LON, f);
  assert(view.forecastStale);
  assert(view.days[0].slots[0].state == SlotState::Eligible);
  assert(view.days[0].matched == 0 && view.days[0].rowCount == 0);
  f.stale = false;

  // Limits not configured: states report it, nothing recommended.
  SitesSelection open = s;
  open.limitsConfigured = false;
  sitesCompute(view, open, true, LAT, LON, f);
  assert(!view.limitsConfigured);
  assert(view.days[0].slots[0].state == SlotState::NoLimits);
  assert(view.days[0].matched == 0);

  // No forecast at all.
  Forecast none;
  sitesCompute(view, s, true, LAT, LON, none);
  assert(!view.forecastAvailable);
  assert(view.days[0].slots[0].state == SlotState::Missing);
  assert(view.days[0].matched == 0);

  // Station not configured.
  sitesCompute(view, s, false, LAT, LON, f);
  assert(!view.stationValid && view.watched == 0);

  // Empty selection.
  SitesSelection empty = limits_10_30_40();
  sitesCompute(view, empty, true, LAT, LON, f);
  assert(view.watched == 0 && view.days[0].matched == 0);

  // Many matches: every one of them travels in the view (no silent cap), so
  // the day pages can show all; nearest first.
  SitesSelection many = limits_10_30_40();
  const uint32_t ids[] = {1, 10, 11, 12, 13, 14, 15, 16};
  for (int i = 0; i < 8; ++i) many.checked[i] = ids[i];
  many.checkedCount = 8;
  Forecast north = baseForecast();
  north.days[0].winds[0] = wind(0, 20, 25);
  sitesCompute(view, many, true, LAT, LON, north);
  assert(view.days[0].matched == 8);
  assert(view.days[0].rowCount == 8);
  assert(strcmp(view.days[0].rows[0].name, "R1") == 0);  // nearest of the batch
}

void testRosePages() {
  SitesView view;
  view.stationValid = true;
  assert(sitesRosePageCount(view) == 1);
  view.roseCount = 5;
  view.rose[0].directions = 0x0001;
  view.rose[1].directions = 0x8000;
  view.rose[2].directions = 0x0004;
  view.rose[3].directions = 0;
  view.rose[4].directions = 0x0001;
  assert(sitesRosePageCount(view) == 1);
  assert(sitesRoseMidpoint(0) == -1);
  assert(sitesRoseMidpoint(0xC001) == 30);  // NW, NNW, N -> NNW
  assert(sitesRoseMidpoint(0x0003) == 1);   // N-NNO -> half-sector midpoint
  assert(sitesRoseMidpoint(0xFFFF) == 0);
  SitesRoseLabels labels;
  sitesRoseLabels(view, labels);
  assert(labels.counts[0] + labels.counts[1] == 5 && labels.omitted == 0);
  view.roseCount = SITES_MAX_ACTIVE;
  for (int i = 0; i < SITES_MAX_ACTIVE; ++i) view.rose[i].directions = 0x0001;
  sitesRoseLabels(view, labels);
  assert(sitesRosePageCount(view) == 1);
  assert(labels.counts[0] == 18 && labels.counts[1] == 18 && labels.omitted == 108);
  bool seen[36] = {};
  for (int side = 0; side < 2; ++side)
    for (int i = 0; i < labels.counts[side]; ++i) {
      const int index = labels.indices[side][i];
      assert(index >= 0 && index < 36 && !seen[index]);
      seen[index] = true;
    }
}

// The list of the group "Kompass Fluggebiete": every watched site as the
// database has it, nearest first.
void testSiteList() {
  SitesSelection s = limits_10_30_40();
  Forecast none;  // the list needs no forecast at all
  SitesView view;
  sitesComputeLocal(view, s, true, LAT, LON, none, nullptr, 0, 1700000010);
  assert(view.listCount == 0 && sitesListPageCount(view) == 0);

  // Slope and towing sites, with and without launch sectors or height.
  s.checked[0] = 2;   // Bravo, towing, 22.2 km
  s.checked[1] = 16;  // R7, 8.9 km, 1250 m
  s.checked[2] = 4;   // Delta, towing, 11.1 km, no launch sectors
  s.checked[3] = 3;   // Charlie, 55.6 km: outside the radius, not watched
  s.checkedCount = 4;
  sitesComputeLocal(view, s, true, LAT, LON, none, nullptr, 0, 1700000010);
  assert(view.listCount == 3 && sitesListPageCount(view) == 1);
  assert(!strcmp(view.list[0].name, "R7") && !strcmp(view.list[1].name, "Delta") &&
         !strcmp(view.list[2].name, "Bravo"));
  for (int i = 1; i < view.listCount; ++i) assert(view.list[i-1].km <= view.list[i].km);
  assert(fabsf(view.list[0].km - 8.9f) < 0.1f && fabsf(view.list[2].km - 22.2f) < 0.1f);
  // Known values are the database's; missing ones stay missing.
  assert(view.list[0].elevationM == 1250 && view.list[0].directions == 0x0001);
  assert(view.list[1].elevationM == SITE_ELEVATION_UNKNOWN && view.list[1].directions == 0);
  assert(view.list[2].elevationM == SITE_ELEVATION_UNKNOWN && view.list[2].directions == 0xC001);
  assert(view.list[2].kind == SITE_TOWING && !view.list[2].favorite);
  // The kind filter of the forecast pages does not thin out the list.
  s.hiddenKinds = SITE_HIDE_TOWING | SITE_HIDE_SLOPE;
  sitesComputeLocal(view, s, true, LAT, LON, none, nullptr, 0, 1700000010);
  assert(view.listCount == 3);
  s.hiddenKinds = 0;

  // A favorite beyond the radius is added in its place by distance.
  s.favorites[0] = 3;
  s.favoriteCount = 1;
  sitesComputeLocal(view, s, true, LAT, LON, none, nullptr, 0, 1700000010);
  assert(view.listCount == 4 && !strcmp(view.list[3].name, "Charlie") && view.list[3].favorite);
  // Removed from the selection: gone from the list, the others keep their order.
  s.checked[1] = s.checked[2];
  s.checkedCount = 2;
  sitesComputeLocal(view, s, true, LAT, LON, none, nullptr, 0, 1700000010);
  assert(view.listCount == 3 && !strcmp(view.list[0].name, "Delta") &&
         !strcmp(view.list[1].name, "Bravo") && !strcmp(view.list[2].name, "Charlie"));

  // Eighteen sites per page; a page exists only for entries.
  const int counts[] = {1, 18, 19, 36, 37, SITES_MAX_ACTIVE};
  for (int count : counts) {
    view.listCount = uint16_t(count);
    assert(sitesListPageCount(view) == (count+17)/18);
  }
}

void testFingerprint() {
  Forecast f = baseForecast();
  f.days[0].winds[0] = wind(0, 20, 25);
  const uint32_t base = sitesForecastFingerprint(f);
  assert(base == sitesForecastFingerprint(f));  // deterministic

  // A re-fetch with identical weather keeps the fingerprint: no rebuild.
  Forecast refetch = f;
  refetch.fetchedAt += 6 * 3600;
  refetch.fetching = true;
  refetch.days[0].clouds[0].cover[0] = 80;  // unrelated fields excluded
  assert(sitesForecastFingerprint(refetch) == base);

  // Every matching-relevant change invalidates.
  Forecast changed = f;
  changed.days[0].winds[0].direction = 90;
  assert(sitesForecastFingerprint(changed) != base);
  changed = f;
  changed.days[0].winds[0].speed = 21;
  assert(sitesForecastFingerprint(changed) != base);
  changed = f;
  changed.days[0].winds[0].gust = 60;  // gust-limit transition
  assert(sitesForecastFingerprint(changed) != base);
  changed = f;
  changed.days[0].winds[0].valid = false;  // wind data removed
  assert(sitesForecastFingerprint(changed) != base);
  changed = f;
  changed.stale = true;  // expiry works without a fresh fetch
  assert(sitesForecastFingerprint(changed) != base);
  changed = f;
  changed.available = false;
  assert(sitesForecastFingerprint(changed) != base);
  changed = f;  // local day roll shifts the dates
  strcpy(changed.days[0].date, "2024-05-02");
  assert(sitesForecastFingerprint(changed) != base);
}

void testPages() {
  SitesView view;
  // Nothing flyable: no page at all, and nothing to draw for any index.
  assert(sitesPageCount(view) == 0);
  assert(sitesPagePosition(view, 0).kind == SitesPageKind::None);
  assert(sitesTodayAssessedNoMatch(view, 1700000010) && sitesTodayNoForecast(view));

  // Today list, diagram pages in today's order, then the two-day list.
  view.today.count = 7;  // two parts
  view.ahead.count = 13; // three parts
  view.today.rows[1].hourly = 1;
  view.today.rows[4].hourly = 0;
  view.hourlyCount = 2;
  view.todayChecked = 9;
  strcpy(view.days[0].date, "2023-11-15");
  view.today.rows[0].utcOffset = 0;
  view.today.rows[0].cells[0].flags = SITE_CELL_FLYABLE;
  assert(sitesPageCount(view) == 2 + 3 + 2);
  assert(!sitesTodayAssessedNoMatch(view, 1700000010) && !sitesTodayNoForecast(view));
  for (int page = 0; page < 7; ++page) {
    const SitesPagePosition at = sitesPagePosition(view, page);
    if (page < 2) assert(at.kind == SitesPageKind::Today && at.part == page && at.parts == 2);
    else if (page < 4) assert(at.kind == SitesPageKind::Diagram && at.row == (page == 2 ? 1 : 4));
    else assert(at.kind == SitesPageKind::Ahead && at.part == page-4 && at.parts == 3);
  }
  assert(sitesPagePosition(view, 7).kind == SitesPageKind::None);
  assert(sitesPagePosition(view, -1).kind == SitesPageKind::None);

  // An empty list has no page; the other one keeps its own part count.
  view.today.count = 0;
  view.hourlyCount = 0;
  assert(sitesPageCount(view) == 3);
  assert(sitesPagePosition(view, 0).kind == SitesPageKind::Ahead &&
         sitesPagePosition(view, 0).parts == 3);
  // Checked but nothing flyable: sitting pilot without the missing-data hint.
  assert(sitesTodayAssessedNoMatch(view, 1700000010) && !sitesTodayNoForecast(view));
}

void testIntroRemainingHours() {
  SitesView view;
  strcpy(view.days[0].date, "2024-05-01");
  view.today.count = 2;
  view.today.rows[0].utcOffset = view.today.rows[1].utcOffset = 3600;
  strcpy(view.today.rows[0].name, "Frueh");
  strcpy(view.today.rows[1].name, "Spaeter");
  view.today.rows[0].cells[0].flags = SITE_CELL_FLYABLE; // 09
  view.today.rows[1].cells[3].flags = SITE_CELL_FLYABLE; // 12
  const int64_t at0830utc = 1714550400 + 1800;
  assert(siteTodayStillFlyable(view, view.today.rows[0], at0830utc));
  assert(siteTodayStillFlyable(view, view.today.rows[1], at0830utc));
  const uint64_t before = sitesIntroListSignature(view, at0830utc);
  const int64_t at0930utc = at0830utc + 3600;
  assert(!siteTodayStillFlyable(view, view.today.rows[0], at0930utc));
  assert(siteTodayStillFlyable(view, view.today.rows[1], at0930utc));
  assert(!sitesTodayAssessedNoMatch(view, at0930utc));
  assert(before != sitesIntroListSignature(view, at0930utc));
  assert(sitesTodayAssessedNoMatch(view, at0830utc + 4*3600));
  assert(sitesTodayAssessedNoMatch(view, 0));
  view.today.rows[1].utcOffset = INT32_MIN;
  assert(sitesTodayAssessedNoMatch(view, at0930utc));
}

void testLocalForecasts() {
  SitesSelection selection = limits_10_30_40();
  selection.checked[0] = 1;
  selection.checked[1] = 9;
  selection.checkedCount = 2;
  Forecast station = baseForecast();
  station.days[0].winds[0] = wind(0, 20, 25);
  SiteForecast local[2];
  local[0].id = 1;
  local[0].latE6 = kSiteDb[0].latE6;
  local[0].lonE6 = kSiteDb[0].lonE6;
  local[0].forecast = baseForecast();
  local[0].forecast.days[0].winds[0] = wind(0, 15, 25);
  local[1].id = 9;
  local[1].latE6 = kSiteDb[4].latE6;
  local[1].lonE6 = kSiteDb[4].lonE6;
  local[1].forecast = baseForecast();
  local[1].forecast.days[0].winds[0] = wind(180, 18, 30);
  for (int i = 0; i < 2; ++i) {
    local[i].timeline.available = true;
    // The forecast cache may have rolled its dates since the timeline was fetched.
    strcpy(local[i].timeline.days[2].date, local[i].forecast.days[0].date);
    local[i].timeline.days[2].hours[0].wind.valid = true;
    local[i].timeline.days[2].hours[0].wind.speed = 12+i;
    local[i].timeline.days[2].hours[0].weatherCode = i ? 0 : 61;
    local[i].timeline.days[2].hours[0].night = i;
  }
  SitesView view;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.days[0].matched == 2);
  assert(view.days[0].rows[0].winds[0].speed == 15);
  assert(view.days[0].rows[1].winds[0].direction == 180);
  assert(view.forecastFallback == 0 && !view.days[0].rows[0].stationFallback);
  local[0].forecast.available = false;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.days[0].matched == 2 && view.forecastMissing == 2 && view.forecastFallback == 1);
  assert(view.days[0].rows[0].stationFallback && view.days[0].rows[0].winds[0].speed == 20);
  assert(!view.days[0].rows[1].stationFallback && view.days[0].rows[1].winds[0].speed == 18);
  station.stale = true;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.days[0].matched == 1 && view.forecastFallback == 0);
  station.stale = false;
  station.fetchedAt = 1700000020;  // never use a future timestamp
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.days[0].matched == 1 && view.forecastFallback == 0);
  station.fetchedAt = 1700000000;
  local[0].forecast.available = true;
  local[1].forecast.days[0].winds[0].gust = 60;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.days[0].matched == 1);
  local[0].latE6++;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.days[0].matched == 1 && view.forecastMissing >= 1);
  assert(view.days[0].rows[0].stationFallback);
  local[0].latE6--;
  // Past three hours the local forecasts stay in use and are only marked;
  // the gust limit still excludes the second site.
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700010801);
  assert(view.days[0].matched == 1 && view.forecastOld == 2 && view.forecastFallback == 0);
  assert(view.days[0].rows[0].localOld && !view.days[0].rows[0].stationFallback);
  selection.hiddenKinds = SITE_HIDE_SLOPE | SITE_HIDE_TOWING;
  selection.checked[2] = 2;  // towing stays watched, never enters the rose
  selection.checkedCount = 3;
  selection.favorites[0] = 3;  // distant Hangstart, beyond the fixed radius
  selection.favoriteCount = 1;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.days[0].matched == 0 && view.watched == 4 && view.roseCount == 3);
  assert(view.rose[2].favorite && view.rose[2].km > view.radiusKm);
  sitesComputeLocal(view, selection, true, LAT, LON, station, nullptr, 0, 1700000010);
  assert(view.forecastAvailable && view.forecastFallback == 4 && view.roseCount == 3);
}

// The last successfully loaded forecast of a site is kept and shown with a
// mark once it is older than three hours; it is never replaced by the
// station forecast and the usual wind and direction filters keep applying.
// Today and two-day lists: each site's own hourly forecast, sorted by flyable
// hours, then distance; nothing from the station forecast, nothing guessed.
void testSitePlans() {
  SitesSelection selection = limits_10_30_40();
  selection.checked[0] = 1;
  selection.checked[1] = 9;
  selection.checkedCount = 2;
  Forecast station = baseForecast();
  SiteForecast local[2];
  const int index[2] = {0, 4};
  for (int i = 0; i < 2; ++i) {
    local[i].id = i ? 9 : 1;
    local[i].latE6 = kSiteDb[index[i]].latE6;
    local[i].lonE6 = kSiteDb[index[i]].lonE6;
    local[i].forecast = baseForecast();
    local[i].timeline.available = true;
    for (int d = 0; d < 3; ++d) strcpy(local[i].timeline.days[d].date, station.days[d].date);
  }
  SitesView view;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  // Forecasts without any hourly wind: nothing checked, nothing listed.
  assert(view.today.count == 0 && view.ahead.count == 0 && view.todayChecked == 0);
  assert(sitesPlanPageCount(view.today) == 0 && sitesPlanPageCount(view.ahead) == 0);

  // A wind each site can launch into: its first allowed sector.
  float fits[2];
  for (int i = 0; i < 2; ++i) {
    const EffectiveSite site = sitesEffectiveByIndex(sitesEffectiveIndexById(local[i].id));
    int sector = 0;
    while (!(site.directions & (1u << sector))) ++sector;
    fits[i] = sector*22.5f;
  }
  const auto set = [&](int site, int day, int hour, float speed, float gust, int code) {
    SiteForecastHour& target = local[site].timeline.days[day].hours[hour-9];
    target.launch = wind(fits[site], speed, gust);
    target.weatherCode = int8_t(code);
  };
  // Site 0: flyable 10 and 11 h, too windy 12 h. Site 1: flyable 09-13 h.
  set(0, 0, 10, 20, 25, 2);
  set(0, 0, 11, 22, 30, 61);
  set(0, 0, 12, 35, 38, 3);
  for (int hour = 9; hour <= 13; ++hour) set(1, 0, hour, 15, 20, 1);
  local[1].timeline.days[0].hours[20-9].launch = wind(fits[1], 15, 20);  // 20 h is not shown
  local[1].timeline.days[0].hours[0].night = true;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.todayChecked == 2 && view.today.count == 2);
  assert(view.today.rows[0].flyable == 5 && view.today.rows[1].flyable == 2);  // longest first
  const SitePlanRow& longer = view.today.rows[0];
  const SitePlanRow& shorter = view.today.rows[1];
  assert(longer.km > shorter.km);  // the farther site leads because it is flyable longer
  assert(longer.cells[0].flyable() && longer.cells[0].speed == 15 && longer.cells[0].gust == 20);
  assert(longer.cells[0].weatherCode == 1 && (longer.cells[0].flags & SITE_CELL_NIGHT));
  assert(longer.cells[0].direction == uint16_t(fits[1]));
  assert(!longer.cells[5].flyable() && !(longer.cells[5].flags & SITE_CELL_WIND));  // 14 h: no data
  assert(longer.cells[5].weatherCode == -1);
  assert(!shorter.cells[0].flyable() && shorter.cells[1].flyable() && shorter.cells[2].flyable());
  assert(shorter.cells[2].weatherCode == 61 && shorter.cells[2].speed == 22 && shorter.cells[2].gust == 30);
  // 12 h: delivered and judged, outside the limits; its weather stays shown.
  assert((shorter.cells[3].flags & SITE_CELL_WIND) && !shorter.cells[3].flyable());
  assert(shorter.cells[3].speed == 35 && shorter.cells[3].weatherCode == 3);
  assert(sitesPlanPageCount(view.today) == 1 && view.ahead.count == 0);

  // Diagram pages: never without the site's switch.
  assert(view.hourlyCount == 0 && longer.hourly < 0 && shorter.hourly < 0);
  assert(sitesPageCount(view) == 1);
  SitesDiagrams diagrams;
  diagrams.ids[diagrams.count++] = 1;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010, &diagrams);
  // Two flyable hours are enough; the page shows that site's own hours.
  assert(view.hourlyCount == 1 && view.today.rows[0].hourly < 0 && view.today.rows[1].hourly == 0);
  assert(sitesPageCount(view) == 2 && sitesPagePosition(view, 1).kind == SitesPageKind::Diagram &&
         sitesPagePosition(view, 1).row == 1);
  assert(view.hourly[0].forecast.hours[2].weatherCode == 61);
  assert(view.hourly[0].forecast.hours[2].launch.speed == 22);
  assert(view.hourly[0].latE6 == local[0].latE6);
  // Both switched on: the pages follow the today list, longest first.
  diagrams.ids[diagrams.count++] = 9;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010, &diagrams);
  assert(view.hourlyCount == 2 && sitesPageCount(view) == 3);
  assert(sitesPagePosition(view, 1).row == 0 && sitesPagePosition(view, 2).row == 1);
  assert(view.hourly[view.today.rows[0].hourly].forecast.hours[0].night);
  assert(view.hourly[view.today.rows[0].hourly].latE6 == local[1].latE6);
  // One flyable hour is not enough, switch or not; a missing hour never counts.
  local[0].timeline.days[0].hours[11-9].launch = ForecastWind();
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010, &diagrams);
  assert(view.today.count == 2 && view.today.rows[1].flyable == 1);
  assert(view.hourlyCount == 1 && view.today.rows[1].hourly < 0 && view.today.rows[0].hourly == 0);
  set(0, 0, 11, 22, 30, 61);

  // Equal hours: the nearer site first.
  for (int hour = 12; hour <= 14; ++hour) set(0, 0, hour, 20, 25, 2);
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.today.rows[0].flyable == 5 && view.today.rows[1].flyable == 5);
  assert(view.today.rows[0].km < view.today.rows[1].km);

  // Two days ahead: 09/12/15/18 h of tomorrow, then of the day after.
  set(0, 1, 12, 20, 25, 80);
  set(0, 2, 18, 12, 15, 95);
  set(0, 1, 13, 20, 25, 2);   // not one of the shown times
  set(1, 2, 9, 50, 60, 3);    // judged, outside the limits
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.ahead.count == 1 && view.ahead.rows[0].flyable == 2);
  const SitePlanRow& ahead = view.ahead.rows[0];
  assert(ahead.cells[1].flyable() && ahead.cells[1].weatherCode == 80);
  assert(ahead.cells[7].flyable() && ahead.cells[7].weatherCode == 95 && ahead.cells[7].speed == 12);
  const int others[] = {0, 2, 3, 4, 5, 6};
  for (int i : others) assert(!ahead.cells[i].flyable());

  // Wind from a direction the site does not allow is judged, not flyable.
  for (int day = 0; day < 3; ++day)
    for (auto& hour : local[0].timeline.days[day].hours)
      if (hour.launch.valid) hour.launch.direction = fits[0]+180;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.today.count == 1 && view.ahead.count == 0 && view.todayChecked == 2);

  // No limits configured: checked, but never flyable.
  SitesSelection open = selection;
  open.limitsConfigured = false;
  sitesComputeLocal(view, open, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.today.count == 0 && view.todayChecked == 2);

  // A site on the station forecast never enters the lists.
  local[1].forecast.available = false;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010);
  assert(view.today.count == 0 && view.todayChecked == 1);

  // Paging: six sites per page.
  SitePlan plan;
  const int counts[] = {1, 6, 7, 12, 13};
  for (int count : counts) {
    plan.count = uint16_t(count);
    assert(sitesPlanPageCount(plan) == (count+5)/6);
  }
}

// "Regen beruecksichtigen": with the switch an hour with rain or snow at the
// site is not flyable; without it only the wind counts, as before.
void testSunsetPlans() {
  SitesSelection selection = limits_10_30_40();
  selection.checked[0] = 1;
  selection.checkedCount = 1;
  Forecast station = baseForecast();
  strcpy(station.days[0].date, "2023-11-15");
  strcpy(station.days[1].date, "2023-11-16");
  strcpy(station.days[2].date, "2023-11-17");
  station.sunsets.times[0] = 1700066100;  // 17:35 at UTC+1
  SiteForecast local;
  local.id = 1;
  local.latE6 = kSiteDb[0].latE6;
  local.lonE6 = kSiteDb[0].lonE6;
  local.forecast = station;
  local.forecast.utcOffset = 3600;
  local.timeline.available = true;
  for (int d = 0; d < 3; ++d) {
    strcpy(local.timeline.days[d].date, station.days[d].date);
    for (int h = 16; h <= 19; ++h)
      local.timeline.days[d].hours[h-9].launch = wind(0, 20, 25);
  }
  SitesView view;
  const auto compute = [&]() {
    sitesComputeLocal(view, selection, true, LAT, LON, station, &local, 1, 1700031600);
  };
  compute();
  assert(view.today.count == 1 && view.today.rows[0].flyable == 4);
  selection.considerSunset = true;
  compute();
  assert(view.today.count == 1 && view.today.rows[0].flyable == 2);
  assert(view.today.rows[0].cells[17-9].flyable());
  assert(!view.today.rows[0].cells[18-9].flyable());
  assert(!view.ahead.count);  // the sampled 18 h is after sunset on both days
  station.sunsets = SunsetForecast();
  compute();
  assert(view.today.rows[0].flyable == 4 && view.ahead.count == 1);
}

void testConsiderRain() {
  // The weather codes of the service: what counts as rain or snow.
  for (const int code : {51, 53, 55, 56, 57, 61, 63, 65, 66, 67, 71, 73, 75, 77,
                         80, 81, 82, 85, 86, 95, 96, 99})
    assert(precipitationWeatherCode(code));
  for (const int code : {-1, 0, 1, 2, 3, 45, 48}) assert(!precipitationWeatherCode(code));

  SitesSelection selection = limits_10_30_40();
  SiteForecastHour hour;
  hour.launch = wind(0, 20, 25);
  const uint16_t north = 0x0001;
  for (const bool consider : {false, true}) {
    selection.considerRain = consider;
    // Dry and fitting wind: flyable either way.
    for (const int code : {0, 2, 3, 45}) {
      hour.weatherCode = int8_t(code);
      assert(siteHourCheck(hour, north, selection).flyable());
    }
    // Rain, drizzle, snow, showers, thunderstorm: ruled out only with the switch.
    for (const int code : {51, 61, 66, 71, 77, 80, 85, 95, 99}) {
      hour.weatherCode = int8_t(code);
      const SiteHourCheck check = siteHourCheck(hour, north, selection);
      assert(check.flyable() == !consider);
      assert(check.state == (consider ? SlotState::Precipitation : SlotState::Eligible));
      assert(check.direction);  // the wind itself was judged and fits
    }
    // No weather code delivered: judged by the wind alone, also with the
    // switch. The code stays unknown; nothing claims the hour is dry.
    hour.weatherCode = -1;
    assert(siteHourCheck(hour, north, selection).flyable());
    assert(siteHourCheck(hour, north, selection).state == SlotState::Eligible);
    // The wind rules stay first: too strong, wrong direction or missing
    // wind is never flyable, whatever the weather code says.
    hour.weatherCode = 0;
    hour.launch = wind(0, 35, 38);
    assert(siteHourCheck(hour, north, selection).state == SlotState::WindHigh);
    hour.launch = wind(180, 20, 25);
    assert(!siteHourCheck(hour, north, selection).flyable());
    hour.launch = ForecastWind();
    hour.weatherCode = 61;
    assert(siteHourCheck(hour, north, selection).state == SlotState::Missing);
    hour.launch = wind(0, 20, 25);
  }

  // The lists, their order, the group image and the diagram pages follow.
  selection = limits_10_30_40();
  selection.checked[0] = 1;
  selection.checked[1] = 9;
  selection.checkedCount = 2;
  Forecast station = baseForecast();
  SiteForecast local[2];
  const int index[2] = {0, 4};
  float fits[2];
  for (int i = 0; i < 2; ++i) {
    local[i].id = i ? 9 : 1;
    local[i].latE6 = kSiteDb[index[i]].latE6;
    local[i].lonE6 = kSiteDb[index[i]].lonE6;
    local[i].forecast = baseForecast();
    local[i].timeline.available = true;
    for (int d = 0; d < 3; ++d) strcpy(local[i].timeline.days[d].date, station.days[d].date);
    const EffectiveSite site = sitesEffectiveByIndex(sitesEffectiveIndexById(local[i].id));
    int sector = 0;
    while (!(site.directions & (1u << sector))) ++sector;
    fits[i] = sector*22.5f;
  }
  const auto set = [&](int site, int day, int hour, int code) {
    SiteForecastHour& target = local[site].timeline.days[day].hours[hour-9];
    target.launch = wind(fits[site], 20, 25);
    target.weatherCode = int8_t(code);
  };
  // The nearer site: wind fits 09-13 h, rain 10-12 h, snow at 13 h.
  set(0, 0, 9, 2); set(0, 0, 10, 61); set(0, 0, 11, 80); set(0, 0, 12, 53); set(0, 0, 13, 73);
  // The farther site: wind fits 09-11 h, dry, the code of 11 h missing.
  set(1, 0, 9, 1); set(1, 0, 10, 3); set(1, 0, 11, -1);
  // Tomorrow: both fit at 12 h, the nearer one in a thunderstorm.
  set(0, 1, 12, 95); set(1, 1, 12, 0);
  SitesDiagrams diagrams;
  diagrams.ids[diagrams.count++] = 1;
  diagrams.ids[diagrams.count++] = 9;
  SitesView view;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010, &diagrams);
  // Switch off: wind alone. Five hours lead three; both have a diagram page.
  assert(!view.considerRain && view.today.count == 2 && view.todayChecked == 2);
  assert(view.today.rows[0].flyable == 5 && view.today.rows[1].flyable == 3);
  assert(view.today.rows[0].km < view.today.rows[1].km);
  assert(view.hourlyCount == 2 && view.ahead.count == 2);
  assert(!sitesTodayAssessedNoMatch(view, 1700000010));

  selection.considerRain = true;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010, &diagrams);
  assert(view.considerRain && view.today.count == 2 && view.todayChecked == 2);
  // Now the dry site leads with three hours; the other keeps its one dry hour.
  const SitePlanRow& dry = view.today.rows[0];
  const SitePlanRow& wet = view.today.rows[1];
  assert(dry.flyable == 3 && wet.flyable == 1 && dry.km > wet.km);
  // Rain and snow hours: judged (wind delivered), not flyable, their own
  // weather code still shown.
  for (int cell = 1; cell <= 4; ++cell) {
    assert(!wet.cells[cell].flyable() && (wet.cells[cell].flags & SITE_CELL_WIND));
    assert(precipitationWeatherCode(wet.cells[cell].weatherCode));
  }
  assert(wet.cells[0].flyable() && wet.cells[0].weatherCode == 2);
  // The hour without a weather code: flyable by wind, its code stays unknown.
  assert(dry.cells[2].flyable() && dry.cells[2].weatherCode == -1);
  // One dry hour is not enough for a diagram page; three are.
  assert(view.hourlyCount == 1 && dry.hourly == 0 && wet.hourly < 0);
  assert(sitesPageCount(view) == 1 + 1 + 1);
  // Two days ahead: the thunderstorm rules the nearer site out.
  assert(view.ahead.count == 1 && view.ahead.rows[0].km == dry.km);

  // Rain at every fitting hour of both sites: nothing listed today; the
  // sitting pilot, and no "no forecast data" hint - the day was checked.
  for (int hour = 9; hour <= 11; ++hour) set(1, 0, hour, 63);
  set(0, 0, 9, 61);
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010, &diagrams);
  assert(view.today.count == 0 && view.hourlyCount == 0 && view.todayChecked == 2);
  assert(sitesTodayAssessedNoMatch(view, 1700000010) && !sitesTodayNoForecast(view));
  // Switched off again: the old result returns unchanged.
  selection.considerRain = false;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, 1700000010, &diagrams);
  assert(view.today.count == 2 && view.today.rows[0].flyable == 5 && view.hourlyCount == 2);
}

void testOldLocalForecasts() {
  SitesSelection selection = limits_10_30_40();
  selection.checked[0] = 1;  // launches N
  selection.checked[1] = 9;  // launches S
  selection.checkedCount = 2;
  // Complete data for all nine hours; calm wind recommends nothing by itself.
  const auto complete = []() {
    Forecast f = baseForecast();
    for (auto& day : f.days)
      for (auto& slot : day.winds) slot = wind(90, 2, 3);
    return f;
  };
  Forecast station = complete();
  station.days[0].winds[0] = wind(0, 20, 25);
  SiteForecast local[2];
  local[0].id = 1;
  local[0].latE6 = kSiteDb[0].latE6;
  local[0].lonE6 = kSiteDb[0].lonE6;
  local[0].forecast = complete();
  local[0].forecast.days[0].winds[0] = wind(0, 15, 25);
  local[1].id = 9;
  local[1].latE6 = kSiteDb[4].latE6;
  local[1].lonE6 = kSiteDb[4].lonE6;
  local[1].forecast = complete();
  local[1].forecast.days[0].winds[0] = wind(180, 18, 30);
  const int64_t fetched = 1700000000;
  SitesView view;

  // Exactly three hours old is still current; one second more is marked.
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2,
                    fetched + FORECAST_VALID_SECONDS);
  assert(view.days[0].matched == 2 && view.forecastOld == 0 && view.forecastMissing == 0);
  assert(!view.days[0].rows[0].localOld && !view.days[0].rows[1].localOld);
  station.fetchedAt = fetched + FORECAST_VALID_SECONDS;  // a fresh station forecast exists
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2,
                    fetched + FORECAST_VALID_SECONDS + 1);
  assert(view.days[0].matched == 2 && view.forecastOld == 2);
  assert(view.forecastMissing == 0 && view.forecastFallback == 0);
  for (int i = 0; i < 2; ++i) {
    assert(view.days[0].rows[i].localOld && !view.days[0].rows[i].stationFallback);
    assert(view.days[0].rows[i].slots == 1);
  }
  // Still the local values, not the station's 20 km/h from the north.
  assert(view.days[0].rows[0].winds[0].speed == 15);
  assert(view.days[0].rows[1].winds[0].speed == 18 &&
         view.days[0].rows[1].winds[0].direction == 180);
  assert(view.forecastAvailable && view.forecastFetchedAt == fetched);

  // The mark is a hint, not a filter - but the filters themselves stay.
  local[0].forecast.days[0].winds[0] = wind(180, 15, 25);  // wrong direction
  local[1].forecast.days[0].winds[0] = wind(180, 18, 60);  // gust above the limit
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, fetched + 20000);
  assert(view.days[0].matched == 0 && view.forecastOld == 2 && view.forecastFallback == 0);
  local[0].forecast.days[0].winds[0] = wind(0, 15, 25);
  local[1].forecast.days[0].winds[0] = wind(180, 18, 30);

  // One site refreshed successfully: only the other one keeps its mark.
  local[1].forecast.fetchedAt = fetched + 19990;
  local[1].forecast.days[0].winds[0] = wind(180, 22, 30);
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, fetched + 20000);
  assert(view.days[0].matched == 2 && view.forecastOld == 1);
  assert(view.days[0].rows[0].localOld && view.days[0].rows[0].winds[0].speed == 15);
  assert(!view.days[0].rows[1].localOld && view.days[0].rows[1].winds[0].speed == 22);
  // ... and later the first one as well: no mark is left.
  local[0].forecast.fetchedAt = fetched + 20000;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, fetched + 20000);
  assert(view.forecastOld == 0 && !view.days[0].rows[0].localOld);

  // A fetch time in the future (clock set back) is not trusted as current.
  local[0].forecast.fetchedAt = fetched + 30000;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, fetched + 20000);
  assert(view.days[0].matched == 2 && view.days[0].rows[0].localOld && view.forecastOld == 1);
  local[0].forecast.fetchedAt = fetched;

  // Station substitute only without any usable local forecast: never loaded,
  // or so old that it covers none of the displayed days any more.
  station.fetchedAt = fetched + 20000;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local + 1, 1, fetched + 20000);
  assert(view.days[0].matched == 2 && view.forecastFallback == 1 && view.forecastMissing == 1);
  assert(view.days[0].rows[0].stationFallback && !view.days[0].rows[0].localOld);
  assert(view.days[0].rows[0].winds[0].speed == 20);
  for (auto& day : local[0].forecast.days) strcpy(day.date, "2024-04-01");
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, fetched + 20000);
  assert(view.forecastFallback == 1 && view.forecastOld == 0);
  assert(view.days[0].rows[0].stationFallback && !view.days[0].rows[0].localOld);
  // Without a fresh station forecast such a site is counted as missing data.
  station.fetchedAt = fetched;
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 2, fetched + 20000);
  assert(view.days[0].matched == 1 && view.forecastFallback == 0 && view.forecastMissing == 1);
  assert(!view.days[0].rows[0].stationFallback && !view.days[0].rows[0].localOld);

  // An old local forecast that still covers part of the displayed days is
  // used for those days and never mixed with the station forecast.
  station.fetchedAt = fetched + 90000;
  strcpy(station.days[0].date, "2024-05-02");
  strcpy(station.days[1].date, "2024-05-03");
  strcpy(station.days[2].date, "2024-05-04");
  station.days[0].winds[0] = wind(0, 20, 25);
  station.days[2].winds[0] = wind(0, 20, 25);
  local[0].forecast = complete();
  local[0].forecast.days[1].winds[0] = wind(0, 12, 20);  // 2024-05-02, now "today"
  selection.checkedCount = 1;  // only this site
  sitesComputeLocal(view, selection, true, LAT, LON, station, local, 1, fetched + 90000);
  assert(view.days[0].matched == 1 && view.days[0].rows[0].localOld);
  assert(view.days[0].rows[0].winds[0].speed == 12);
  assert(view.days[2].matched == 0);       // no station values for the uncovered day
  assert(view.forecastOld == 1 && view.forecastFallback == 0);
  assert(view.forecastMissing == 1);       // counted once as incomplete
}

}  // namespace

// Where the wind a site is judged with comes from, hour by hour: the wind at
// launch height from the ICON-D2 column, else from the ICON-EU column, else
// the site's ground wind ("*"), else the station's wind of the same hour
// ("**"), else nothing. Speed, direction and gust always come from one source.
void testLaunchSources() {
  SiteForecast entry;
  entry.id = 9;  // Echo, launch S
  entry.latE6 = kSiteDb[4].latE6;
  entry.lonE6 = kSiteDb[4].lonE6;
  entry.forecast = baseForecast();
  entry.forecast.utcOffset = 3600;
  entry.timeline.available = true;
  for (int d = 0; d < 3; ++d) strcpy(entry.timeline.days[d].date, entry.forecast.days[d].date);
  // The site's own ground wind 09-12 h: from the south-west, 12 with gust 18.
  for (int h = 0; h < 4; ++h) {
    SiteForecastHour& hour = entry.timeline.days[0].hours[h];
    hour.wind = wind(225, 12, 18);
    hour.source = ForecastSource::IconD2;
    hour.weatherCode = 1;
  }
  const auto column = [&](int model, int day, int h, float direction, float speed, float gust) {
    SiteWindColumn& target = entry.columns[model];
    target.available = true;
    target.utcOffset = 3600;
    target.fetchedAt = 1700000000 + model;
    for (int d = 0; d < 3; ++d) strcpy(target.dates[d], entry.forecast.days[d].date);
    target.hours[day][h].wind = wind(direction, speed, gust);
    target.hours[day][h].computed = true;
  };
  column(0, 0, 0, 180, 20, 31);   // 09 h: ICON-D2 has the wind at launch height
  column(1, 0, 0, 90, 99, 99);    //       ICON-EU as well, but ICON-D2 goes first
  column(1, 0, 1, 190, 22, 33);   // 10 h: only ICON-EU
  //                                 11 h: no column, the ground wind stands in
  //                                 13 h: nothing of the site's own
  siteResolveLaunch(entry);
  const SiteForecastDay& day = entry.timeline.days[0];
  assert(day.hours[0].launchBasis == LaunchBasis::Model &&
         day.hours[0].launchSource == ForecastSource::IconD2);
  // All three values are the ICON-D2 column's: its gust, not the site's 18
  // and not ICON-EU's 99.
  assert(day.hours[0].launch.speed == 20 && day.hours[0].launch.direction == 180 &&
         day.hours[0].launch.gust == 31);
  assert(day.hours[0].wind.speed == 12 && day.hours[0].wind.gust == 18);  // ground wind kept
  assert(day.hours[1].launchBasis == LaunchBasis::Model &&
         day.hours[1].launchSource == ForecastSource::IconEU);
  assert(day.hours[1].launch.speed == 22 && day.hours[1].launch.gust == 33);
  assert(day.hours[2].launch.valid && day.hours[2].launchBasis == LaunchBasis::Ground);
  assert(day.hours[2].launch.speed == 12 && day.hours[2].launch.direction == 225 &&
         day.hours[2].launch.gust == 18 && day.hours[2].launchSource == ForecastSource::IconD2);
  assert(!day.hours[4].launch.valid);
  assert(entry.launchFetchedAt == 1700000000);  // the older of the columns in use
  // The 09 h summary wind is the judged one.
  assert(entry.forecast.days[0].winds[0].speed == 20 && entry.forecast.days[0].winds[0].gust == 31);

  // A column of another time zone or another day never supplies an hour.
  SiteForecast shifted = entry;
  shifted.columns[0].utcOffset = 7200;
  siteResolveLaunch(shifted);
  assert(shifted.timeline.days[0].hours[0].launchSource == ForecastSource::IconEU &&
         shifted.timeline.days[0].hours[0].launch.speed == 99);
  shifted.columns[1].utcOffset = 0;
  siteResolveLaunch(shifted);
  assert(shifted.timeline.days[0].hours[0].launchBasis == LaunchBasis::Ground &&
         shifted.timeline.days[0].hours[0].launch.speed == 12 && !shifted.launchFetchedAt);
  SiteForecast otherDay = entry;
  for (auto& model : otherDay.columns) strcpy(model.dates[0], "2024-04-30");
  siteResolveLaunch(otherDay);
  assert(otherDay.timeline.days[0].hours[0].launchBasis == LaunchBasis::Ground);
  // Resolving again after a column is gone falls back, it keeps nothing stale.
  SiteForecast without = entry;
  without.columns[0] = SiteWindColumn();
  without.columns[1] = SiteWindColumn();
  siteResolveLaunch(without);
  assert(without.timeline.days[0].hours[1].launchBasis == LaunchBasis::Ground &&
         without.timeline.days[0].hours[1].launch.gust == 18);

  // The station's hourly winds: 09-13 h from the south, 15 with gust 22.
  StationWinds station;
  station.available = station.timeline.available = true;
  station.fetchedAt = 1700000000;
  station.utcOffset = 3600;
  for (int d = 0; d < 3; ++d) strcpy(station.timeline.days[d].date, entry.forecast.days[d].date);
  for (int h = 0; h < 5; ++h) {
    station.timeline.days[0].hours[h].wind = wind(180, 15, 22);
    station.timeline.days[0].hours[h].source = ForecastSource::IconEU;
    station.timeline.days[0].hours[h].weatherCode = 61;
  }
  const int64_t now = 1700000100;
  const char* date = entry.forecast.days[0].date;
  // An hour with a wind of the site's own never takes the station's.
  SiteForecastHour shown = siteShownHour(&day.hours[2], false, date, 2, 3600, &station, now);
  assert(shown.launchBasis == LaunchBasis::Ground && shown.launch.speed == 12 && !shown.launchOld);
  shown = siteShownHour(&day.hours[2], true, date, 2, 3600, &station, now);
  assert(shown.launchBasis == LaunchBasis::Ground && shown.launchOld);  // old stays the site's
  // 13 h: the station's wind, direction and gust together; the weather is
  // not the station's.
  shown = siteShownHour(&day.hours[4], false, date, 4, 3600, &station, now);
  assert(shown.launch.valid && shown.launchBasis == LaunchBasis::Station && !shown.launchOld);
  assert(shown.launch.speed == 15 && shown.launch.direction == 180 && shown.launch.gust == 22);
  assert(shown.launchSource == ForecastSource::IconEU && shown.weatherCode == -1);
  // A site without any forecast of its own.
  shown = siteShownHour(nullptr, true, date, 4, INT32_MIN, &station, now);
  assert(shown.launchBasis == LaunchBasis::Station && shown.launch.speed == 15 && !shown.launchOld);
  // Only the same hour of the same day, in the same time zone, from a
  // station forecast that is not older than three hours.
  assert(!siteShownHour(&day.hours[4], false, date, 5, 3600, &station, now).launch.valid);
  assert(!siteShownHour(&day.hours[4], false, "2024-05-02", 4, 3600, &station, now).launch.valid);
  assert(!siteShownHour(&day.hours[4], false, date, 4, 7200, &station, now).launch.valid);
  assert(siteShownHour(nullptr, true, date, 4, INT32_MIN, &station,
                       station.fetchedAt + FORECAST_VALID_SECONDS).launch.valid);
  assert(!siteShownHour(nullptr, true, date, 4, INT32_MIN, &station,
                        station.fetchedAt + FORECAST_VALID_SECONDS + 1).launch.valid);
  assert(!siteShownHour(nullptr, true, date, 4, INT32_MIN, &station, station.fetchedAt - 1)
              .launch.valid);
  assert(!siteShownHour(nullptr, true, date, 4, INT32_MIN, nullptr, now).launch.valid);
  StationWinds off = station;
  off.available = false;
  assert(!siteShownHour(nullptr, true, date, 4, INT32_MIN, &off, now).launch.valid);

  // The pages: every source is judged by the same limits and carries its
  // mark; a missing hour is neither flyable nor "outside the limits".
  SitesSelection selection = limits_10_30_40();
  selection.checked[0] = 9;
  selection.checkedCount = 1;
  Forecast weather = baseForecast();
  weather.utcOffset = 3600;
  SitesView view;
  sitesComputeLocal(view, selection, true, LAT, LON, weather, &entry, 1, now, nullptr, &station);
  assert(view.today.count == 1 && view.todayChecked == 1);
  const SitePlanRow& row = view.today.rows[0];
  const uint8_t marks = SITE_CELL_GROUND | SITE_CELL_STATION | SITE_CELL_OLD;
  assert(row.cells[0].flyable() && !(row.cells[0].flags & marks) && row.cells[0].gust == 31);
  assert(row.cells[1].flyable() && !(row.cells[1].flags & marks) && row.cells[1].speed == 22);
  // 11 and 12 h: the ground wind from the south-west is judged and does not
  // fit the launch to the south - "outside", with its "*".
  for (int cell = 2; cell < 4; ++cell) {
    assert((row.cells[cell].flags & marks) == SITE_CELL_GROUND && !row.cells[cell].flyable());
    assert((row.cells[cell].flags & SITE_CELL_WIND) && row.cells[cell].speed == 12 &&
           row.cells[cell].gust == 18 && row.cells[cell].direction == 225);
  }
  // 13 h: the station's south wind fits: flyable, with its "**" and
  // without the station's rain.
  assert((row.cells[4].flags & marks) == SITE_CELL_STATION && row.cells[4].flyable());
  assert(row.cells[4].speed == 15 && row.cells[4].gust == 22 && row.cells[4].weatherCode == -1);
  // 14 h: nobody has a wind: not available, which is not "not flyable".
  assert(!(row.cells[5].flags & (SITE_CELL_WIND | marks)) && !row.cells[5].flyable());
  assert(row.flyable == 3 && !row.localOld && row.utcOffset == 3600);
  // A marked hour that fits counts like any other: a site flyable only by
  // its ground wind is listed.
  SiteForecast ground = without;
  for (int h = 0; h < 4; ++h) ground.timeline.days[0].hours[h].wind = wind(180, 12, 18);
  siteResolveLaunch(ground);
  sitesComputeLocal(view, selection, true, LAT, LON, weather, &ground, 1, now);
  assert(view.today.count == 1 && view.today.rows[0].flyable == 4);
  for (int cell = 0; cell < 4; ++cell)
    assert((view.today.rows[0].cells[cell].flags & marks) == SITE_CELL_GROUND &&
           view.today.rows[0].cells[cell].flyable());
  assert(!(view.today.rows[0].cells[4].flags & SITE_CELL_WIND));  // no station: 13 h missing

  // The diagram page shows the same hours with the same sources.
  SitesDiagrams diagrams;
  diagrams.ids[diagrams.count++] = 9;
  sitesComputeLocal(view, selection, true, LAT, LON, weather, &entry, 1, now, &diagrams, &station);
  assert(view.hourlyCount == 1 && view.today.rows[0].hourly == 0);
  const SiteForecastDay& detail = view.hourly[0].forecast;
  assert(detail.hours[0].launchBasis == LaunchBasis::Model && detail.hours[0].launch.gust == 31);
  assert(detail.hours[2].launchBasis == LaunchBasis::Ground);
  assert(detail.hours[4].launchBasis == LaunchBasis::Station && detail.hours[4].launch.speed == 15);
  assert(!detail.hours[5].launch.valid);

  // Old data. The site's forecast and its columns are kept and marked old;
  // the old station forecast no longer stands in, so 13 h is missing.
  const int64_t later = now + FORECAST_VALID_SECONDS + 1;
  sitesComputeLocal(view, selection, true, LAT, LON, weather, &entry, 1, later, nullptr, &station);
  assert(view.today.count == 1 && view.today.rows[0].localOld && view.forecastOld == 1);
  assert(view.today.rows[0].cells[0].flyable() &&
         (view.today.rows[0].cells[0].flags & marks) == SITE_CELL_OLD);
  assert((view.today.rows[0].cells[2].flags & marks) == (SITE_CELL_GROUND | SITE_CELL_OLD));
  assert(!(view.today.rows[0].cells[4].flags & SITE_CELL_WIND));
  // Only the column is old (the forecast was reloaded, the column fetch
  // failed): the calculated winds are last values and the row says so.
  SiteForecast staleColumn = entry;
  staleColumn.forecast.fetchedAt = later - 60;
  sitesComputeLocal(view, selection, true, LAT, LON, weather, &staleColumn, 1, later);
  assert(view.today.count == 1 && view.today.rows[0].localOld);
  assert(view.today.rows[0].cells[0].flags & SITE_CELL_OLD);

  // No forecast of the site's own at all: the station's hours stand in
  // where they fit, the row is marked as not loaded, nothing else is made up.
  sitesComputeLocal(view, selection, true, LAT, LON, weather, nullptr, 0, now, &diagrams, &station);
  assert(view.today.count == 1 && view.today.rows[0].localOld && view.forecastMissing == 1);
  for (int cell = 0; cell < 5; ++cell) {
    const SitePlanCell& value = view.today.rows[0].cells[cell];
    assert((value.flags & marks) == SITE_CELL_STATION && value.flyable() &&
           value.speed == 15 && value.gust == 22 && value.weatherCode == -1);
  }
  for (int cell = 5; cell < SITES_TODAY_HOURS; ++cell)
    assert(!(view.today.rows[0].cells[cell].flags & SITE_CELL_WIND));
  assert(view.hourlyCount == 1 && view.hourly[0].fetchedAt == 0 &&
         view.hourly[0].utcOffset == 3600);
  // Neither the site nor the station: no row, and the site is counted as
  // without forecast - not as "nothing flyable".
  sitesComputeLocal(view, selection, true, LAT, LON, weather, nullptr, 0, now);
  assert(view.today.count == 0 && view.todayChecked == 0 && view.forecastMissing == 1);
  assert(sitesTodayNoForecast(view));
  // The station's wind does not fit the launch: judged, not listed, but checked.
  StationWinds north = station;
  for (auto& hour : north.timeline.days[0].hours) hour.wind.direction = 0;
  sitesComputeLocal(view, selection, true, LAT, LON, weather, nullptr, 0, now, nullptr, &north);
  assert(view.today.count == 0 && view.todayChecked == 1 && !sitesTodayNoForecast(view));
}

int main() {
  testSectors();
  testDirectionsText();
  testDistance();
  testLimits();
  testSlotState();
  testHourCheck();
  testActive();
  testCompute();
  testRosePages();
  testSiteList();
  testFingerprint();
  testPages();
  testIntroRemainingHours();
  testLocalForecasts();
  testSitePlans();
  testSunsetPlans();
  testConsiderRain();
  testOldLocalForecasts();
  testLaunchSources();
  printf("sites model tests passed\n");
  return 0;
}
