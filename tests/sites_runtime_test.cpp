// Host test of the launch-site runtime (sites.cpp): persistence, the save
// validation, the nearby/search handlers and the cached 3-day view - all on
// the real generated database. The firmware services are header stubs the
// test harness provides (see tests/test_sites.py).
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <map>
#include <set>
#include <string>

#include "esp_heap_caps.h"
#include "sites.h"

int allocationLimit = -1, allocationCount = 0;
std::map<void*, size_t> psramAllocations;
size_t psramLive = 0, psramPeak = 0, psramLargest = 0;
std::map<std::string, std::string> nvsStore;
bool nvsOpenable = true;

void forecastRead(flat::Forecast& result, double, double) { result = flat::Forecast(); }

namespace {
// The next due site forecast. Wind-column requests that come first are
// answered as failed and not asked again, so the checks written for the
// forecasts alone see exactly those; checkLaunchColumns() covers the columns.
bool nextSiteWeather(double lat, double lon, bool valid, uint32_t nowMs,
                     SiteForecastRequest& request) {
  while (sitesNextForecast(lat, lon, valid, nowMs, request)) {
    if (request.kind == flat::SiteFetchKind::Weather) return true;
    sitesFinishColumn(request, nullptr, 0x7FFFFFFF);
  }
  return false;
}
}
namespace {

// Zugspitze region; the database is Germany-wide, so plenty of sites around.
const double LAT = 47.5, LON = 11.0;

float km(int index) {
  return flat::siteDistanceKm(LAT, LON, flat::kSiteDb[index].latE6 / 1e6,
                              flat::kSiteDb[index].lonE6 / 1e6);
}

uint32_t unknownId() {
  for (uint32_t candidate = 1;; ++candidate)
    if (flat::siteIndexById(candidate) < 0 && flat::sitesEffectiveIndexById(candidate) < 0)
      return candidate;
}

void checkDatabase() {
  assert(flat::kSiteDbCount == 982);
  int unknownDirections = 0, hangstart = 0, schlepp = 0;
  for (int i = 0; i < flat::kSiteDbCount; ++i) {
    const auto& site = flat::kSiteDb[i];
    assert(site.name && site.name[0]);
    assert(site.kind == flat::SITE_TOWING || site.kind == flat::SITE_SLOPE);
    site.kind == flat::SITE_SLOPE ? ++hangstart : ++schlepp;
    // DHV data is Germany-centric but holds a few foreign sites (e.g. Moel
    // Wnion in Wales): plausibility only, central/western Europe.
    assert(site.latE6 > 44000000 && site.latE6 < 56000000);
    assert(site.lonE6 > -11000000 && site.lonE6 < 20000000);
    if (!site.directions) ++unknownDirections;
    for (int j = i + 1; j < flat::kSiteDbCount; ++j)
      assert(site.id != flat::kSiteDb[j].id);
    // UTF-8 well-formed (the panel helper expects it).
    for (const unsigned char* c = (const unsigned char*)site.name; *c;) {
      if (*c < 0x80) { ++c; continue; }
      assert((*c & 0xE0) == 0xC0 && (c[1] & 0xC0) == 0x80);  // two-byte letters only
      c += 2;
    }
  }
  assert(hangstart == 551 && schlepp == 431);
  assert(unknownDirections == 4);
}

bool save(JsonDocument& request, char* error, size_t size) {
  error[0] = '\0';
  return sitesSaveSettings(request.as<JsonVariantConst>(), error, size);
}

void checkDefaultsAndValidation() {
  // The old layout stored an 8-bit radius followed by a zero reserved byte.
  flat::SitesSelection legacy;
  legacy.version = 1;
  legacy.checkedCount = 1;
  legacy.checked[0] = flat::kSiteDb[0].id;
  for (const int radius : {100, 300}) {
    legacy.radiusKm = radius;
    nvsStore["config"] = std::string(reinterpret_cast<const char*>(&legacy),
                                   offsetof(flat::SitesSelection, hiddenKinds));
    assert(static_cast<unsigned char>(nvsStore["config"][6]) == (radius & 255));
    assert(static_cast<unsigned char>(nvsStore["config"][7]) == (radius >> 8));
    sitesBegin(false);
    JsonDocument migrated;
    sitesReadSettings(migrated);
    assert(migrated["sitesRadius"] == radius && migrated["sitesChecked"].size() == 1);
    assert(migrated["sitesChecked"][0].as<uint32_t>() == legacy.checked[0]);
    assert(migrated["sitesShowSlope"] == true && migrated["sitesShowTowing"] == true);
  }
  sitesBegin(true);
  JsonDocument settings;
  sitesReadSettings(settings);
  assert(settings["sitesEnabled"] == true);
  assert(settings["sitesShowSlope"] == true && settings["sitesShowTowing"] == true);
  assert(settings["sitesRadius"] == 30);
  assert(settings["sitesLimitsConfigured"] == false);
  assert(settings["sitesConsiderSunset"] == false);
  assert(settings["sitesChecked"].size() == 0);   // nothing watched initially
  assert(settings["sitesFavorites"].size() == 0);
  assert(strstr(settings["sitesStatus"].as<const char*>(), "982"));

  char error[160];
  JsonDocument request;
  // The enable flag and a sane radius are required.
  assert(!save(request, error, sizeof(error)) && strstr(error, "Anzeige an/aus"));
  request["sitesEnabled"] = true;
  request["sitesRadius"] = 4;
  assert(!save(request, error, sizeof(error)) && strstr(error, "5 bis 300"));
  request["sitesRadius"] = 301;
  assert(!save(request, error, sizeof(error)) && strstr(error, "5 bis 300"));
  request["sitesRadius"] = 300;
  request["sitesConsiderSunset"] = "ja";
  assert(!save(request, error, sizeof(error)) && strstr(error, "Sonnenuntergang"));
  request["sitesConsiderSunset"] = true;
  assert(save(request, error, sizeof(error)));
  sitesBegin(false);
  JsonDocument wideRadius;
  sitesReadSettings(wideRadius);
  assert(wideRadius["sitesRadius"] == 300);
  assert(wideRadius["sitesConsiderSunset"] == true);
  request.remove("sitesConsiderSunset");  // old backups preserve the current choice
  request["sitesRadius"] = 30;
  request["sitesShowSlope"] = "ja";
  assert(!save(request, error, sizeof(error)) && strstr(error, "Gelaendearten"));
  request["sitesShowSlope"] = nullptr;
  assert(!save(request, error, sizeof(error)) && strstr(error, "Gelaendearten"));
  request.remove("sitesShowSlope");
  // Unknown IDs never create phantom sites - a hard error, not a skip.
  request["sitesChecked"].to<JsonArray>().add(unknownId());
  assert(!save(request, error, sizeof(error)) && strstr(error, "unbekannte Gelaende-ID"));
  request.remove("sitesChecked");
  // Text instead of an ID list fails.
  request["sitesFavorites"] = "Brauneck";
  assert(!save(request, error, sizeof(error)) && strstr(error, "Liste von IDs"));
  request.remove("sitesFavorites");
  // Wind limits: all three together, finite, ordered.
  request["sitesMinWind"] = 10;
  assert(!save(request, error, sizeof(error)) && strstr(error, "alle drei Windgrenzen"));
  request["sitesMaxWind"] = 5;
  request["sitesMaxGust"] = 40;
  assert(!save(request, error, sizeof(error)) && strstr(error, "Windgrenzen in km/h"));
  request["sitesMaxWind"] = 400;
  assert(!save(request, error, sizeof(error)));
  request["sitesMaxWind"] = 40;
  assert(save(request, error, sizeof(error)));

  JsonDocument saved;
  sitesReadSettings(saved);
  assert(saved["sitesLimitsConfigured"] == true);
  assert(saved["sitesMinWind"].as<float>() == 10);
  assert(saved["sitesMaxWind"].as<float>() == 40);
  assert(saved["sitesMaxGust"].as<float>() == 40);
  assert(saved["sitesConsiderSunset"] == true);
}

void checkSelectionPersistenceAndInfo() {
  // Nearest database sites from the real data, computed independently.
  int nearest = -1, second = -1;
  for (int i = 0; i < flat::kSiteDbCount; ++i) {
    if (nearest < 0 || km(i) < km(nearest)) { second = nearest; nearest = i; }
    else if (second < 0 || km(i) < km(second)) second = i;
  }
  assert(km(nearest) <= 30);  // the region has nearby sites
  int far = -1;  // a site far beyond the radius as outside favorite
  for (int i = 0; i < flat::kSiteDbCount; ++i)
    if (km(i) > 100 && (far < 0 || km(i) < km(far))) far = i;
  const uint32_t nearId = flat::kSiteDb[nearest].id, secondId = flat::kSiteDb[second].id,
      farId = flat::kSiteDb[far].id;

  char error[160];
  JsonDocument request;
  request["sitesEnabled"] = true;
  request["sitesRadius"] = 30;
  JsonArray checked = request["sitesChecked"].to<JsonArray>();
  checked.add(nearId);
  checked.add(secondId);
  checked.add(nearId);  // duplicates collapse silently
  request["sitesFavorites"].to<JsonArray>().add(farId);
  assert(save(request, error, sizeof(error)));

  JsonDocument settings;
  sitesReadSettings(settings);
  assert(settings["sitesChecked"].size() == 2);
  assert(settings["sitesFavorites"].size() == 1);
  // Descriptions are paged separately, nearest first, including favorites.
  JsonDocument selectedRequest, selectedResponse;
  selectedRequest["generation"] = 42;
  sitesSelected(selectedRequest.as<JsonVariantConst>(), selectedResponse, LAT, LON, true);
  const auto info = selectedResponse["sitesList"];
  assert(info.size() == 3 && selectedResponse["generation"] == 42);
  assert(info[0]["id"].as<uint32_t>() == nearId);
  assert(!strcmp(info[0]["name"].as<const char*>(), flat::kSiteDb[nearest].name));
  assert(info[0]["checked"] == true && info[0]["favorite"] == false);
  assert(info[0]["km"].as<double>() <= info[1]["km"].as<double>());
  assert(info[2]["id"].as<uint32_t>() == farId && info[2]["favorite"] == true);
  assert(info[2]["km"].as<double>() > 100);

  // "Regen beruecksichtigen": off until switched on, also on a device set up
  // before the option existed (no key in NVS, whatever the old blob holds).
  assert(settings["sitesConsiderRain"] == false);
  {
    assert(nvsStore.count("rain"));
    nvsStore.erase("rain");
    std::string& blob = nvsStore["config"];
    assert(blob.size() == sizeof(flat::SitesSelection));
    // The byte the option occupies in memory was undefined padding on disk.
    blob[offsetof(flat::SitesSelection, considerRain)] = char(0xA5);
    sitesBegin(false);
    JsonDocument old;
    sitesReadSettings(old);
    assert(old["sitesConsiderRain"] == false && old["sitesChecked"].size() == 2);
    // Switched on: stored, and it survives a restart.
    request["sitesConsiderRain"] = true;
    assert(save(request, error, sizeof(error)));
    sitesBegin(false);
    JsonDocument on;
    sitesReadSettings(on);
    assert(on["sitesConsiderRain"] == true && on["sitesChecked"].size() == 2);
    // A request without the field (an older backup) keeps the choice ...
    request.remove("sitesConsiderRain");
    assert(save(request, error, sizeof(error)));
    JsonDocument kept;
    sitesReadSettings(kept);
    assert(kept["sitesConsiderRain"] == true);
    // ... anything but on/off is refused, and off is stored like on.
    request["sitesConsiderRain"] = "ja";
    assert(!save(request, error, sizeof(error)) && strstr(error, "Regen"));
    request["sitesConsiderRain"] = false;
    assert(save(request, error, sizeof(error)));
    sitesBegin(false);
    JsonDocument off;
    sitesReadSettings(off);
    assert(off["sitesConsiderRain"] == false);
    request.remove("sitesConsiderRain");
  }
  // Height-wind diagram switches: off for every site until ticked. This is
  // also the state of a device set up before the switch existed.
  assert(settings["sitesDiagrams"].size() == 0);
  assert(info[0]["diagram"] == false && info[2]["diagram"] == false);
  assert(nvsStore.count("diagrams") && nvsStore.count("config"));
  nvsStore.erase("diagrams");  // as stored by the previous firmware
  sitesBegin(false);
  JsonDocument updated;
  sitesReadSettings(updated);
  assert(updated["sitesDiagrams"].size() == 0 && updated["sitesChecked"].size() == 2);
  // Ticked for a watched site and a favorite; a site that is not watched
  // cannot carry a switch, an unknown ID is refused.
  JsonArray diagrams = request["sitesDiagrams"].to<JsonArray>();
  diagrams.add(secondId);
  diagrams.add(farId);
  assert(save(request, error, sizeof(error)));
  JsonDocument ticked, tickedInfo;
  sitesReadSettings(ticked);
  assert(ticked["sitesDiagrams"].size() == 2);
  sitesSelected(selectedRequest.as<JsonVariantConst>(), tickedInfo, LAT, LON, true);
  assert(tickedInfo["sitesList"][0]["diagram"] == false);
  assert(tickedInfo["sitesList"][1]["diagram"] == true);
  assert(tickedInfo["sitesList"][2]["diagram"] == true);
  diagrams.add(4294967295u);
  assert(!save(request, error, sizeof(error)) && strstr(error, "sitesDiagrams"));
  diagrams.remove(2);

  // Survives a restart (NVS), limits kept when a backup omits them.
  sitesBegin(false);
  JsonDocument reloaded;
  sitesReadSettings(reloaded);
  assert(reloaded["sitesDiagrams"].size() == 2);
  assert(reloaded["sitesDiagrams"][0].as<uint32_t>() == secondId);
  assert(reloaded["sitesChecked"].size() == 2);
  assert(reloaded["sitesFavorites"].size() == 1);
  assert(reloaded["sitesLimitsConfigured"] == true);
  assert(reloaded["sitesMaxGust"].as<float>() == 40);
  JsonDocument withoutLimits;
  withoutLimits["sitesEnabled"] = true;
  withoutLimits["sitesRadius"] = 30;
  JsonArray keep = withoutLimits["sitesChecked"].to<JsonArray>();
  keep.add(nearId);
  keep.add(secondId);
  withoutLimits["sitesFavorites"].to<JsonArray>().add(farId);
  assert(save(withoutLimits, error, sizeof(error)));
  JsonDocument after;
  sitesReadSettings(after);
  assert(after["sitesLimitsConfigured"] == true);  // an older backup keeps them
  assert(after["sitesDiagrams"].size() == 2);      // and the diagram switches
  // Removing a site from the watch list removes its switch; an empty list
  // switches every diagram off again.
  JsonDocument fewer;
  fewer["sitesEnabled"] = true;
  fewer["sitesRadius"] = 30;
  fewer["sitesChecked"].to<JsonArray>().add(nearId);
  fewer["sitesFavorites"].to<JsonArray>().add(farId);
  assert(save(fewer, error, sizeof(error)));
  JsonDocument dropped;
  sitesReadSettings(dropped);
  assert(dropped["sitesDiagrams"].size() == 1 &&
         dropped["sitesDiagrams"][0].as<uint32_t>() == farId);
  fewer["sitesDiagrams"].to<JsonArray>();
  assert(save(fewer, error, sizeof(error)));
  JsonDocument none;
  sitesReadSettings(none);
  assert(none["sitesDiagrams"].size() == 0);
  assert(save(withoutLimits, error, sizeof(error)));
  assert(after["sitesMinWind"].as<float>() == 10);
  withoutLimits["sitesLimitsConfigured"] = false;
  assert(save(withoutLimits, error, sizeof(error)));
  sitesBegin(false);
  JsonDocument cleared;
  sitesReadSettings(cleared);
  assert(cleared["sitesLimitsConfigured"] == false);
  assert(cleared["sitesChecked"].size() == 2);
  assert(cleared["sitesFavorites"].size() == 1);
  withoutLimits["sitesLimitsConfigured"] = true;
  assert(!save(withoutLimits, error, sizeof(error)));
}

void checkNearbyAndSearch() {
  JsonDocument request, response;
  // Nearby needs the station position.
  sitesNearby(request.as<JsonVariantConst>(), response, 0, 0, false);
  assert(strstr(response["sitesError"].as<const char*>(), "Stationskoordinaten"));

  response.clear();
  sitesNearby(request.as<JsonVariantConst>(), response, LAT, LON, true);
  const int total = response["sitesTotal"].as<int>();
  int expected = 0;
  for (int i = 0; i < flat::kSiteDbCount; ++i)
    if (km(i) <= 30) ++expected;
  assert(total == expected && total > 2);
  const auto list = response["sitesList"];
  for (size_t i = 1; i < list.size(); ++i)  // ascending distance, nearest first
    assert(list[i - 1]["km"].as<double>() <= list[i]["km"].as<double>());

  // A preview radius does not alter the stored selection.
  JsonDocument preview, previewOut, unchanged;
  preview["radius"] = 300;
  preview["generation"] = 7;
  sitesNearby(preview.as<JsonVariantConst>(), previewOut, LAT, LON, true);
  assert(previewOut["sitesRadius"] == 300 && previewOut["generation"] == 7);
  assert(previewOut["sitesTotal"].as<int>() > total);
  int expectedWide = 0;
  for (int i = 0; i < flat::kSiteDbCount; ++i) if (km(i) <= 300) ++expectedWide;
  assert(previewOut["sitesTotal"] == expectedWide);
  std::set<uint32_t> ids;
  int offset = 0;
  while (offset < expectedWide) {
    preview["offset"] = offset;
    previewOut.clear();
    sitesNearby(preview.as<JsonVariantConst>(), previewOut, LAT, LON, true);
    assert(previewOut["sitesOffset"] == offset && measureJson(previewOut) < 8192);
    JsonArrayConst entries = previewOut["sitesList"].as<JsonArrayConst>();
    assert(!entries.isNull() && entries.size() > 0 && entries.size() <= 20);
    for (JsonVariantConst entry : entries) {
      assert(ids.insert(entry["id"].as<uint32_t>()).second);
      ++offset;
    }
  }
  assert(ids.size() == size_t(expectedWide));
  sitesReadSettings(unchanged);
  assert(unchanged["sitesRadius"] == 30);
  preview["radius"] = 301;
  previewOut.clear();
  sitesNearby(preview.as<JsonVariantConst>(), previewOut, LAT, LON, true);
  assert(!previewOut["sitesError"].isNull());

  // Paging: the second page starts where the first ended.
  if (total > 20) {
    JsonDocument paged, pagedResponse;
    paged["offset"] = 20;
    sitesNearby(paged.as<JsonVariantConst>(), pagedResponse, LAT, LON, true);
    assert(pagedResponse["sitesOffset"] == 20);
    assert(pagedResponse["sitesList"].size() == size_t(std::min(total - 20, 20)));
  }

  // Search: partial names, case- and umlaut-tolerant, never phantom results.
  JsonDocument query, found;
  query["query"] = "a";
  sitesSearch(query.as<JsonVariantConst>(), found, LAT, LON, true);
  assert(strstr(found["sitesError"].as<const char*>(), "zwei Zeichen"));
  found.clear();
  query["query"] = "brauneck";
  sitesSearch(query.as<JsonVariantConst>(), found, LAT, LON, true);
  assert(found["sitesTotal"].as<int>() >= 1);
  assert(strstr(found["sitesList"][0]["name"].as<const char*>(), "Brauneck"));
  // Mueller finds Müller-style names and the other way round: fold both ways.
  JsonDocument folded, foldedOut, umlaut, umlautOut;
  folded["query"] = "ruecken";
  sitesSearch(folded.as<JsonVariantConst>(), foldedOut, LAT, LON, true);
  bool foundUmlautName = false;
  for (JsonVariantConst entry : foldedOut["sitesList"].as<JsonArrayConst>())
    foundUmlautName = foundUmlautName ||
        strstr(entry["name"].as<const char*>(), "Aasr\u00fccken") != nullptr;
  assert(foldedOut["sitesTotal"].as<int>() >= 1);
  umlaut["query"] = "AASR\u00dcCKEN";  // upper-case query with umlaut
  sitesSearch(umlaut.as<JsonVariantConst>(), umlautOut, LAT, LON, true);
  assert(umlautOut["sitesTotal"].as<int>() >= 1);
  assert(strstr(umlautOut["sitesList"][0]["name"].as<const char*>(), "Aasr\u00fccken"));
  // Gibberish: zero results (the UI explains the database-snapshot wording).
  JsonDocument none, noneOut;
  none["query"] = "qqxyzzynotasite";
  sitesSearch(none.as<JsonVariantConst>(), noneOut, LAT, LON, true);
  assert(noneOut["sitesTotal"].as<int>() == 0 && noneOut["sitesList"].size() == 0);
}

void checkViewAndInvalidation() {
  // Fresh start: one checked site with known directions.
  sitesBegin(true);
  int chosen = -1;
  for (int i = 0; i < flat::kSiteDbCount; ++i)
    if (flat::kSiteDb[i].directions && flat::kSiteDb[i].directions != 0xFFFF && km(i) <= 30 &&
        (chosen < 0 || km(i) < km(chosen))) chosen = i;
  assert(chosen >= 0);
  const auto& site = flat::kSiteDb[chosen];
  int sector = 0;
  while (!(site.directions & (1u << sector))) ++sector;

  char error[160];
  JsonDocument request;
  request["sitesEnabled"] = true;
  request["sitesRadius"] = 30;
  request["sitesChecked"].to<JsonArray>().add(site.id);
  request["sitesMinWind"] = 5;
  request["sitesMaxWind"] = 40;
  request["sitesMaxGust"] = 60;
  assert(save(request, error, sizeof(error)));
  JsonDocument elevationEdit, elevationSaved;
  elevationEdit["id"] = site.id;
  elevationEdit["name"] = site.name;
  elevationEdit["lat"] = site.latE6 / 1e6;
  elevationEdit["lon"] = site.lonE6 / 1e6;
  elevationEdit["kind"] = site.kind;
  elevationEdit["dirs"] = site.directions;
  elevationEdit["elevation"] = 1340;
  assert(sitesSaveSite(elevationEdit.as<JsonVariantConst>(), elevationSaved,
                       error, sizeof(error)));
  sitesBegin(false);  // the saved selection must also drive the page after reboot

  flat::Forecast forecast;
  forecast.available = true;
  forecast.fetchedAt = time(nullptr);
  strcpy(forecast.days[0].date, "2024-05-01");
  forecast.days[0].winds[0].valid = true;
  forecast.days[0].winds[0].direction = sector * 22.5f;
  forecast.days[0].winds[0].speed = 20;
  forecast.days[0].winds[0].gust = 30;

  flat::SitesView view;
  SiteForecastRequest weatherRequest;
  assert(nextSiteWeather(LAT, LON, true, 100, weatherRequest));
  assert(weatherRequest.id == site.id);
  assert(weatherRequest.elevationM == 1340);
  sitesFinishForecast(weatherRequest, nullptr, 15000);
  SiteForecastRequest retry;
  assert(!nextSiteWeather(LAT, LON, true, 15099, retry));
  assert(nextSiteWeather(LAT, LON, true, 15100, retry));
  assert(retry.id == weatherRequest.id);
  sitesFinishForecast(weatherRequest, &forecast, 10800000);
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.watched == 1 && view.days[0].matched == 1);
  assert(!strcmp(view.days[0].rows[0].name, site.name));

  // Saving the kind filter invalidates the cached view without removing the site.
  request["sitesShowSlope"] = site.kind != flat::SITE_SLOPE;
  request["sitesShowTowing"] = site.kind != flat::SITE_TOWING;
  assert(save(request, error, sizeof(error)));
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.watched == 1 && view.days[0].matched == 0);
  assert(view.roseCount == (site.kind == flat::SITE_SLOPE ? 1 : 0));
  sitesBegin(false);
  JsonDocument filtered;
  sitesReadSettings(filtered);
  assert(filtered["sitesShowSlope"].as<bool>() == (site.kind != flat::SITE_SLOPE));
  assert(filtered["sitesShowTowing"].as<bool>() == (site.kind != flat::SITE_TOWING));
  assert(filtered["sitesChecked"].size() == 1);
  request.remove("sitesShowSlope");
  request.remove("sitesShowTowing");
  assert(save(request, error, sizeof(error)));  // legacy clients preserve filters
  JsonDocument legacy;
  sitesReadSettings(legacy);
  assert(legacy["sitesShowSlope"].as<bool>() == (site.kind != flat::SITE_SLOPE));
  assert(legacy["sitesShowTowing"].as<bool>() == (site.kind != flat::SITE_TOWING));
  request["sitesShowSlope"] = true;
  request["sitesShowTowing"] = true;
  assert(save(request, error, sizeof(error)));
  assert(nextSiteWeather(LAT, LON, true, 15100, weatherRequest));
  sitesFinishForecast(weatherRequest, &forecast, 10800000);
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.days[0].matched == 1);

  // A re-fetch with identical weather: the cached view is reused, only the
  // "as of" time moves.
  forecast.fetchedAt -= 60;
  sitesFinishForecast(weatherRequest, &forecast, 10800000);
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.forecastFetchedAt == forecast.fetchedAt);
  assert(view.days[0].matched == 1);

  // A gust now above the limit after a real weather change: no proposals.
  forecast.days[0].winds[0].gust = 80;
  sitesFinishForecast(weatherRequest, &forecast, 10800000);
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.days[0].matched == 0);
  assert(flat::sitesTodayAssessedNoMatch(view, 1700000010));
  forecast.days[0].winds[0].gust = 30;
  sitesFinishForecast(weatherRequest, &forecast, 10800000);

  // Unchecking promptly invalidates: saved selection empties the view.
  JsonDocument clear;
  clear["sitesEnabled"] = true;
  clear["sitesRadius"] = 30;
  clear["sitesChecked"].to<JsonArray>();
  assert(save(clear, error, sizeof(error)));
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.watched == 0 && view.days[0].matched == 0);

  // Station moves far away: the formerly nearby site is no longer watched.
  JsonDocument again;
  again["sitesEnabled"] = true;
  again["sitesRadius"] = 30;
  again["sitesChecked"].to<JsonArray>().add(site.id);
  assert(save(again, error, sizeof(error)));
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.watched == 1);
  sitesRead(view, LAT + 5, LON, true, forecast);
  assert(view.watched == 0);  // checked, but not a favorite: radius applies

  JsonDocument changedElevation, changedElevationResponse;
  changedElevation["id"] = site.id;
  changedElevation["name"] = site.name;
  changedElevation["lat"] = site.latE6 / 1e6;
  changedElevation["lon"] = site.lonE6 / 1e6;
  changedElevation["kind"] = site.kind;
  changedElevation["dirs"] = site.directions;
  changedElevation["elevation"] = 1341;
  assert(sitesSaveSite(changedElevation.as<JsonVariantConst>(), changedElevationResponse,
                       error, sizeof(error)));
  SiteForecastRequest updatedElevationRequest;
  assert(nextSiteWeather(LAT, LON, true, 20000, updatedElevationRequest));
  assert(updatedElevationRequest.elevationM == 1341);
}

// Per-site reload: every three hours, individual retries, and the last
// successfully loaded forecast of a site stays until a newer one arrived.
void checkForecastRetention() {
  sitesBegin(true);
  int a = -1, b = -1;
  for (int i = 0; i < flat::kSiteDbCount; ++i) {
    if (!flat::kSiteDb[i].directions || flat::kSiteDb[i].directions == 0xFFFF || km(i) > 30)
      continue;
    if (a < 0 || km(i) < km(a)) { b = a; a = i; }
    else if (b < 0 || km(i) < km(b)) b = i;
  }
  assert(a >= 0 && b >= 0 && km(a) < km(b));
  const auto& siteA = flat::kSiteDb[a];
  const auto& siteB = flat::kSiteDb[b];
  const auto sectorOf = [](const flat::SiteRecord& site) {
    int sector = 0;
    while (!(site.directions & (1u << sector))) ++sector;
    return sector;
  };
  char error[160];
  JsonDocument request;
  request["sitesEnabled"] = true;
  request["sitesRadius"] = 30;
  request["sitesChecked"].to<JsonArray>().add(siteA.id);
  request["sitesChecked"].add(siteB.id);
  request["sitesMinWind"] = 5;
  request["sitesMaxWind"] = 40;
  request["sitesMaxGust"] = 60;
  assert(save(request, error, sizeof(error)));

  const int64_t now = time(nullptr);
  const auto weather = [&](const flat::SiteRecord& site, float speed, int64_t fetchedAt) {
    flat::Forecast forecast;
    forecast.available = true;
    forecast.fetchedAt = fetchedAt;
    forecast.error[0] = '\0';
    strcpy(forecast.days[0].date, "2024-05-01");
    forecast.days[0].winds[0].valid = true;
    forecast.days[0].winds[0].direction = sectorOf(site) * 22.5f;
    forecast.days[0].winds[0].speed = speed;
    forecast.days[0].winds[0].gust = speed + 5;
    return forecast;
  };
  const flat::Forecast station = weather(siteA, 20, now);  // fresh, would also match A
  flat::SitesView view;
  const auto row = [&](const flat::SiteRecord& site) -> const flat::SiteRow* {
    for (int i = 0; i < view.days[0].rowCount; ++i)
      if (!strcmp(view.days[0].rows[i].name, site.name)) return &view.days[0].rows[i];
    return nullptr;
  };
  const auto status = [&](const char* text) {
    JsonDocument response;
    sitesReadStatus(response);
    return strstr(response["sitesStatus"].as<const char*>(), text) != nullptr;
  };

  // Nearest first. A was loaded more than three hours ago, B fails at once.
  SiteForecastRequest first, second, none;
  assert(nextSiteWeather(LAT, LON, true, 1000, first) && first.id == siteA.id);
  const flat::Forecast oldA = weather(siteA, 15, now - flat::FORECAST_VALID_SECONDS - 1);
  flat::SiteForecastTimeline timelineA;
  timelineA.available = true;
  strcpy(timelineA.days[0].date, oldA.days[0].date);
  timelineA.days[0].hours[7].wind.valid = true;
  timelineA.days[0].hours[7].wind.speed = 17;
  sitesFinishForecast(first, &oldA, flat::FORECAST_REFRESH_MS, &timelineA);
  assert(nextSiteWeather(LAT, LON, true, 1000, second) && second.id == siteB.id);
  sitesFinishForecast(second, nullptr, 300000);
  assert(!nextSiteWeather(LAT, LON, true, 1000, none));
  sitesRead(view, LAT, LON, true, station);
  // A keeps its own old values with the mark instead of the station's.
  assert(row(siteA) && row(siteA)->localOld && !row(siteA)->stationFallback);
  assert(row(siteA)->winds[0].speed == 15);
  // B never had a forecast of its own: station substitute.
  assert(view.forecastOld == 1 && view.forecastFallback == 1);
  assert(status("1 geladen, 1 nicht aktuell") && status("1 letzter Abruf ohne Ergebnis"));

  {
    // "Jetzt aktualisieren": both sites are due at once, nearest first, each
    // exactly once; their stored forecasts stay in use meanwhile.
    assert(sitesRefreshPending() == 0);
    sitesRequestRefresh();
    sitesRequestRefresh();  // asked twice: still one fetch per site
    assert(sitesRefreshPending() == 2);
    sitesRead(view, LAT, LON, true, station);
    assert(row(siteA) && row(siteA)->winds[0].speed == 15);
    SiteForecastRequest again, other, nothing;
    assert(nextSiteWeather(LAT, LON, true, 2000, again) && again.id == siteA.id);
    assert(sitesRefreshPending() == 1);
    assert(nextSiteWeather(LAT, LON, true, 2000, other) && other.id == siteB.id);
    assert(sitesRefreshPending() == 0);
    assert(!nextSiteWeather(LAT, LON, true, 2000, nothing));
    // The outcome is recorded as for every fetch: A fails and keeps its old
    // forecast, B stays without one.
    sitesFinishForecast(again, nullptr, 300000);
    sitesFinishForecast(other, nullptr, 300000);
    sitesRead(view, LAT, LON, true, station);
    assert(row(siteA) && row(siteA)->localOld && row(siteA)->winds[0].speed == 15);
    // Taken back (the weather service is rate-limited): nothing stays open.
    sitesRequestRefresh();
    sitesCancelRefresh();
    assert(sitesRefreshPending() == 0);
    // Restore the times the following checks build on.
    assert(nextSiteWeather(LAT, LON, true, 1000, again) && again.id == siteA.id);
    sitesFinishForecast(again, &oldA, flat::FORECAST_REFRESH_MS, &timelineA);
    assert(nextSiteWeather(LAT, LON, true, 1000, other) && other.id == siteB.id);
    sitesFinishForecast(other, nullptr, 300000);
    assert(!nextSiteWeather(LAT, LON, true, 1000, nothing));
    sitesRead(view, LAT, LON, true, station);
  }
  // B is retried on its own after five minutes; A is not asked again yet.
  assert(!nextSiteWeather(LAT, LON, true, 300999, none));
  assert(nextSiteWeather(LAT, LON, true, 301000, second) && second.id == siteB.id);
  const flat::Forecast freshB = weather(siteB, 18, now);
  sitesFinishForecast(second, &freshB, flat::FORECAST_REFRESH_MS);
  sitesRead(view, LAT, LON, true, station);
  assert(row(siteB) && !row(siteB)->localOld && !row(siteB)->stationFallback);
  assert(row(siteB)->winds[0].speed == 18 && view.forecastFallback == 0);
  assert(row(siteA) && row(siteA)->localOld && row(siteA)->winds[0].speed == 15);

  // Three hours after its last attempt A is due - not one millisecond earlier.
  assert(!nextSiteWeather(LAT, LON, true, 1000 + flat::FORECAST_REFRESH_MS - 1, none));
  assert(nextSiteWeather(LAT, LON, true, 1000 + flat::FORECAST_REFRESH_MS, first));
  assert(first.id == siteA.id);
  // The reload fails (no answer, empty or invalid data): nothing is lost,
  // neither A's old forecast nor B's successful update.
  sitesFinishForecast(first, nullptr, 300000);
  sitesRead(view, LAT, LON, true, station);
  assert(row(siteA) && row(siteA)->localOld && !row(siteA)->stationFallback);
  assert(row(siteA)->winds[0].speed == 15);
  assert(row(siteB) && !row(siteB)->localOld && row(siteB)->winds[0].speed == 18);
  assert(view.forecastOld == 1 && view.forecastFallback == 0);
  assert(status("2 geladen, 1 nicht aktuell") && status("1 letzter Abruf ohne Ergebnis"));

  // A deferred attempt (15 s) and a second failure change nothing either.
  assert(!nextSiteWeather(LAT, LON, true, 1000 + flat::FORECAST_REFRESH_MS + 299999, none));
  assert(nextSiteWeather(LAT, LON, true, 1000 + flat::FORECAST_REFRESH_MS + 300000, first));
  sitesFinishForecast(first, nullptr, 15000);
  assert(nextSiteWeather(LAT, LON, true, 1000 + flat::FORECAST_REFRESH_MS + 315000, first));
  assert(first.id == siteA.id);
  sitesRead(view, LAT, LON, true, station);
  assert(row(siteA) && row(siteA)->localOld && row(siteA)->winds[0].speed == 15);

  // Finally a newer local forecast arrives: it replaces the old one, unmarked.
  const flat::Forecast freshA = weather(siteA, 25, now);
  sitesFinishForecast(first, &freshA, flat::FORECAST_REFRESH_MS);
  sitesRead(view, LAT, LON, true, station);
  assert(row(siteA) && !row(siteA)->localOld && !row(siteA)->stationFallback);
  assert(row(siteA)->winds[0].speed == 25);
  assert(view.forecastOld == 0 && view.forecastFallback == 0);
  assert(status("2 geladen, 0 nicht aktuell") && status("0 letzter Abruf ohne Ergebnis"));

  // Actual limit: the forecasts live in RAM only. After a restart they are
  // gone, both sites are fetched again and use the station forecast meanwhile.
  sitesBegin(false);
  sitesRead(view, LAT, LON, true, station);
  assert(view.watched == 2 && view.forecastOld == 0 && view.forecastFallback == 2);
  assert(status("0 geladen"));
  assert(nextSiteWeather(LAT, LON, true, 0, first) && first.id == siteA.id);
}

// The launch-height wind needs two more requests per site: the ICON-D2 and
// the ICON-EU wind column. They follow the site's forecast, need a known
// launch height, keep their last result when a fetch fails, and the
// station's hourly winds only stand in for the coordinates they belong to.
void checkLaunchColumns() {
  sitesBegin(true);
  const auto km = [](int i) {
    return flat::siteDistanceKm(LAT, LON, flat::kSiteDb[i].latE6 / 1e6,
                                flat::kSiteDb[i].lonE6 / 1e6);
  };
  int a = -1, b = -1;
  for (int i = 0; i < flat::kSiteDbCount; ++i) {
    const auto& site = flat::kSiteDb[i];
    if (!site.directions || site.directions == 0xFFFF || km(i) > 30 ||
        site.elevationM == flat::SITE_ELEVATION_UNKNOWN) continue;
    if (a < 0 || km(i) < km(a)) { b = a; a = i; }
    else if (b < 0 || km(i) < km(b)) b = i;
  }
  assert(a >= 0 && b >= 0 && km(a) < km(b));
  const auto& siteA = flat::kSiteDb[a];
  const auto& siteB = flat::kSiteDb[b];
  const auto bearing = [](const flat::SiteRecord& site) {
    int sector = 0;
    while (!(site.directions & (1u << sector))) ++sector;
    return sector * 22.5f;
  };
  char error[160];
  JsonDocument request;
  request["sitesEnabled"] = true;
  request["sitesRadius"] = 30;
  request["sitesChecked"].to<JsonArray>().add(siteA.id);
  request["sitesChecked"].add(siteB.id);
  request["sitesMinWind"] = 5;
  request["sitesMaxWind"] = 40;
  request["sitesMaxGust"] = 60;
  assert(save(request, error, sizeof(error)));

  const int64_t now = time(nullptr);
  flat::Forecast station;
  station.available = true;
  station.fetchedAt = now;
  station.error[0] = '\0';
  strcpy(station.days[0].date, "2024-05-01");
  // A site forecast with the ground wind at 09 h and nothing later.
  const auto weather = [&](const flat::SiteRecord& site, flat::SiteForecastTimeline& timeline) {
    flat::Forecast forecast = station;
    timeline = flat::SiteForecastTimeline();
    timeline.available = true;
    strcpy(timeline.days[0].date, "2024-05-01");
    flat::SiteForecastHour& hour = timeline.days[0].hours[0];
    hour.wind.valid = true;
    hour.wind.speed = 12;
    hour.wind.gust = 20;
    hour.wind.direction = bearing(site);
    hour.launch = hour.wind;
    hour.launchBasis = flat::LaunchBasis::Ground;
    return forecast;
  };
  const auto column = [&](const flat::SiteRecord& site, float speed, float gust) {
    flat::SiteWindColumn result;
    result.available = true;
    result.fetchedAt = now;
    result.modelElevationM = 900;
    strcpy(result.dates[0], "2024-05-01");
    result.hours[0][0].computed = result.hours[0][0].wind.valid = true;
    result.hours[0][0].wind.speed = speed;
    result.hours[0][0].wind.gust = gust;
    result.hours[0][0].wind.direction = bearing(site);
    return result;
  };
  flat::SitesView view;
  const auto row = [&](const flat::SiteRecord& site) -> const flat::SitePlanRow* {
    for (int i = 0; i < view.today.count; ++i)
      if (!strcmp(view.today.rows[i].name, site.name)) return &view.today.rows[i];
    return nullptr;
  };
  const auto status = [&](const char* text) {
    JsonDocument response;
    sitesReadStatus(response);
    return strstr(response["sitesStatus"].as<const char*>(), text) != nullptr;
  };
  using Kind = flat::SiteFetchKind;
  const uint8_t marks = flat::SITE_CELL_GROUND | flat::SITE_CELL_STATION | flat::SITE_CELL_OLD;

  // A's forecast fails: no column is asked for a site without a forecast.
  SiteForecastRequest ask, none;
  assert(sitesNextForecast(LAT, LON, true, 1000, ask) && ask.id == siteA.id &&
         ask.kind == Kind::Weather);
  sitesFinishForecast(ask, nullptr, 300000);
  // B: forecast first, then ICON-D2, then ICON-EU - one request each, for
  // the same site, coordinates and launch height.
  flat::SiteForecastTimeline timeline;
  assert(sitesNextForecast(LAT, LON, true, 1000, ask) && ask.id == siteB.id &&
         ask.kind == Kind::Weather);
  const flat::Forecast forecastB = weather(siteB, timeline);
  sitesFinishForecast(ask, &forecastB, flat::FORECAST_REFRESH_MS, &timeline);
  // Only the ground wind so far: judged, marked "*", and said so in the status.
  sitesRead(view, LAT, LON, true, station);
  assert(row(siteB) && row(siteB)->cells[0].flyable() && row(siteB)->cells[0].speed == 12 &&
         (row(siteB)->cells[0].flags & marks) == flat::SITE_CELL_GROUND);
  assert(status("Starthoehenwind: 0 berechnet, 1 nur Bodenwind (*)"));
  SiteForecastRequest d2, eu;
  assert(sitesNextForecast(LAT, LON, true, 1000, d2) && d2.id == siteB.id &&
         d2.kind == Kind::ColumnD2 && d2.latE6 == siteB.latE6 && d2.lonE6 == siteB.lonE6 &&
         d2.elevationM == siteB.elevationM);
  assert(sitesNextForecast(LAT, LON, true, 1000, eu) && eu.id == siteB.id &&
         eu.kind == Kind::ColumnEU);
  assert(!sitesNextForecast(LAT, LON, true, 1000, none));
  // ICON-EU answers first, then ICON-D2: ICON-D2 is used once it is there.
  const flat::SiteWindColumn columnEU = column(siteB, 25, 35);
  sitesFinishColumn(eu, &columnEU, flat::FORECAST_REFRESH_MS);
  sitesRead(view, LAT, LON, true, station);
  assert(row(siteB)->cells[0].speed == 25 && row(siteB)->cells[0].gust == 35 &&
         !(row(siteB)->cells[0].flags & marks));
  const flat::SiteWindColumn columnD2 = column(siteB, 22, 30);
  sitesFinishColumn(d2, &columnD2, flat::FORECAST_REFRESH_MS);
  sitesRead(view, LAT, LON, true, station);
  assert(row(siteB)->cells[0].speed == 22 && row(siteB)->cells[0].gust == 30 &&
         !(row(siteB)->cells[0].flags & marks) && !row(siteB)->localOld);
  assert(status("Starthoehenwind: 1 berechnet, 0 nur Bodenwind (*), 0 Windprofil-Abruf ohne"));
  // A has neither forecast nor station winds: not listed.
  assert(!row(siteA) && view.today.count == 1);

  // The station's hourly winds stand in for A ("**") - for these coordinates only.
  flat::SiteForecastTimeline stationHours;
  stationHours.available = true;
  strcpy(stationHours.days[0].date, "2024-05-01");
  stationHours.days[0].hours[1].wind.valid = true;
  stationHours.days[0].hours[1].wind.speed = 18;
  stationHours.days[0].hours[1].wind.gust = 26;
  stationHours.days[0].hours[1].wind.direction = bearing(siteA);
  sitesSetStationWinds(LAT, LON, station, &stationHours);
  sitesRead(view, LAT, LON, true, station);
  assert(row(siteA) && row(siteA)->localOld && row(siteA)->cells[1].flyable() &&
         row(siteA)->cells[1].speed == 18 && row(siteA)->cells[1].gust == 26 &&
         (row(siteA)->cells[1].flags & marks) == flat::SITE_CELL_STATION);
  assert(!(row(siteA)->cells[0].flags & flat::SITE_CELL_WIND));  // no station hour at 09 h
  assert(row(siteB)->cells[0].speed == 22);                      // B keeps its own wind
  {
    std::vector<std::string> blocks;
    assert(sitesReportBlocks(LAT, LON, true, 0, blocks));  // the same sources reach ntfy
  }
  sitesRead(view, LAT + 0.0001, LON, true, station);  // the station was moved
  assert(!row(siteA) && row(siteB));
  sitesSetStationWinds(LAT, LON, station, nullptr);   // no hourly winds available
  sitesRead(view, LAT, LON, true, station);
  assert(!row(siteA));
  sitesSetStationWinds(LAT, LON, station, &stationHours);

  // Three hours later everything of B is due again, in the same order. The
  // ICON-D2 column fails (no answer, invalid cell, ...): the stored column
  // stays in use and the failure is counted.
  const uint32_t due = 1000 + flat::FORECAST_REFRESH_MS;
  assert(!sitesNextForecast(LAT, LON, true, 300999, none));
  assert(sitesNextForecast(LAT, LON, true, due, ask) && ask.id == siteA.id);
  sitesFinishForecast(ask, nullptr, 0x7FFFFFFF);
  assert(sitesNextForecast(LAT, LON, true, due, ask) && ask.id == siteB.id &&
         ask.kind == Kind::Weather);
  sitesFinishForecast(ask, &forecastB, flat::FORECAST_REFRESH_MS, &timeline);
  // The new forecast alone changes nothing about the calculated wind.
  sitesRead(view, LAT, LON, true, station);
  assert(row(siteB)->cells[0].speed == 22 && !(row(siteB)->cells[0].flags & marks));
  assert(sitesNextForecast(LAT, LON, true, due, d2) && d2.kind == Kind::ColumnD2);
  sitesFinishColumn(d2, nullptr, 300000);
  assert(sitesNextForecast(LAT, LON, true, due, eu) && eu.kind == Kind::ColumnEU);
  sitesFinishColumn(eu, &columnEU, flat::FORECAST_REFRESH_MS);
  assert(!sitesNextForecast(LAT, LON, true, due, none));
  sitesRead(view, LAT, LON, true, station);
  assert(row(siteB)->cells[0].speed == 22 && row(siteB)->cells[0].gust == 30);
  assert(status("1 Windprofil-Abruf ohne Ergebnis"));
  // The failed column alone is retried after five minutes.
  assert(!sitesNextForecast(LAT, LON, true, due + 299999, none));
  assert(sitesNextForecast(LAT, LON, true, due + 300000, d2) && d2.id == siteB.id &&
         d2.kind == Kind::ColumnD2);
  sitesFinishColumn(d2, &columnD2, flat::FORECAST_REFRESH_MS);
  assert(status("0 Windprofil-Abruf ohne Ergebnis"));

  // "Jetzt aktualisieren": the forecasts count as open, the columns follow
  // them without being counted on their own.
  sitesRequestRefresh();
  assert(sitesRefreshPending() == 2);
  int weatherAsked = 0, columnsAsked = 0;
  while (sitesNextForecast(LAT, LON, true, due + 400000, ask)) {
    if (ask.kind == Kind::Weather) {
      ++weatherAsked;
      sitesFinishForecast(ask, ask.id == siteB.id ? &forecastB : nullptr, 0x7FFFFFFF,
                          ask.id == siteB.id ? &timeline : nullptr);
    } else {
      assert(ask.id == siteB.id);
      ++columnsAsked;
      sitesFinishColumn(ask, ask.kind == Kind::ColumnD2 ? &columnD2 : &columnEU, 0x7FFFFFFF);
    }
    assert(weatherAsked + columnsAsked <= 4);
  }
  assert(weatherAsked == 2 && columnsAsked == 2 && sitesRefreshPending() == 0);

  // A changed launch height drops the forecast and both columns: a wind
  // calculated for another height is never shown.
  JsonDocument edit, edited;
  edit["id"] = siteB.id;
  edit["name"] = siteB.name;
  edit["lat"] = siteB.latE6 / 1e6;
  edit["lon"] = siteB.lonE6 / 1e6;
  edit["kind"] = siteB.kind;
  edit["dirs"] = siteB.directions;
  edit["elevation"] = siteB.elevationM + 300;
  assert(sitesSaveSite(edit.as<JsonVariantConst>(), edited, error, sizeof(error)));
  SiteForecastRequest fresh;
  bool asked = false;
  while (sitesNextForecast(LAT, LON, true, due + 500000, fresh)) {
    if (fresh.id != siteB.id) { sitesFinishForecast(fresh, nullptr, 0x7FFFFFFF); continue; }
    asked = true;
    break;
  }
  assert(asked && fresh.kind == Kind::Weather && fresh.elevationM == siteB.elevationM + 300);
  sitesRead(view, LAT, LON, true, station);
  assert(!row(siteB));  // nothing of the old height is left
  // A column answer that arrives for the old height is not stored.
  sitesFinishColumn(d2, &columnD2, flat::FORECAST_REFRESH_MS);
  sitesFinishForecast(fresh, &forecastB, flat::FORECAST_REFRESH_MS, &timeline);
  sitesRead(view, LAT, LON, true, station);
  assert(row(siteB) && (row(siteB)->cells[0].flags & marks) == flat::SITE_CELL_GROUND);

  // A site without a stored launch height: its forecast only, never a column.
  sitesBegin(true);
  int unknown = -1;
  for (int i = 0; i < flat::kSiteDbCount && unknown < 0; ++i)
    if (flat::kSiteDb[i].elevationM == flat::SITE_ELEVATION_UNKNOWN && flat::kSiteDb[i].directions)
      unknown = i;
  assert(unknown >= 0);
  const auto& bare = flat::kSiteDb[unknown];
  const double lat = bare.latE6 / 1e6, lon = bare.lonE6 / 1e6;
  JsonDocument only;
  only["sitesEnabled"] = true;
  only["sitesRadius"] = 5;
  only["sitesChecked"].to<JsonArray>().add(bare.id);
  only["sitesMinWind"] = 5;
  only["sitesMaxWind"] = 40;
  only["sitesMaxGust"] = 60;
  assert(save(only, error, sizeof(error)));
  assert(!sitesInitialLoadComplete(lat, lon, false));
  assert(!sitesInitialLoadComplete(lat, lon, true));
  int requests = 0;
  while (sitesNextForecast(lat, lon, true, 1000, ask)) {
    assert(ask.kind == Kind::Weather && ++requests < 50);
    if (ask.id != bare.id) { sitesFinishForecast(ask, nullptr, 0x7FFFFFFF); continue; }
    const flat::Forecast forecast = weather(bare, timeline);
    sitesFinishForecast(ask, &forecast, flat::FORECAST_REFRESH_MS, &timeline);
  }
  assert(sitesInitialLoadComplete(lat, lon, true));
  sitesRead(view, lat, lon, true, station);
  assert(row(bare) && row(bare)->cells[0].flyable() &&
         (row(bare)->cells[0].flags & marks) == flat::SITE_CELL_GROUND);

  sitesBegin(true);
  JsonDocument oneHeight;
  oneHeight["sitesEnabled"] = true;
  oneHeight["sitesRadius"] = 5;
  oneHeight["sitesChecked"].to<JsonArray>().add(siteB.id);
  oneHeight["sitesMinWind"] = 5;
  oneHeight["sitesMaxWind"] = 40;
  oneHeight["sitesMaxGust"] = 60;
  assert(save(oneHeight, error, sizeof(error)));
  const double siteLat = siteB.latE6 / 1e6, siteLon = siteB.lonE6 / 1e6;
  assert(!sitesInitialLoadComplete(siteLat, siteLon, true));
  assert(sitesNextForecast(siteLat, siteLon, true, 1000, ask) && ask.id == siteB.id);
  sitesFinishForecast(ask, &forecastB, flat::FORECAST_REFRESH_MS, &timeline);
  assert(!sitesInitialLoadComplete(siteLat, siteLon, true));
  assert(sitesNextForecast(siteLat, siteLon, true, 1000, d2) && d2.kind == Kind::ColumnD2);
  sitesFinishColumn(d2, &columnD2, flat::FORECAST_REFRESH_MS);
  assert(!sitesInitialLoadComplete(siteLat, siteLon, true));
  assert(sitesNextForecast(siteLat, siteLon, true, 1000, eu) && eu.kind == Kind::ColumnEU);
  sitesFinishColumn(eu, &columnEU, flat::FORECAST_REFRESH_MS);
  assert(sitesInitialLoadComplete(siteLat, siteLon, true));
  sitesRequestRefresh();
  assert(sitesInitialLoadComplete(siteLat, siteLon, true));
  assert(!sitesInitialLoadComplete(siteLat, siteLon, true, true));
  assert(sitesNextForecast(siteLat, siteLon, true, 2000, ask));
  assert(!sitesInitialLoadComplete(siteLat, siteLon, true, true));
  sitesFinishForecast(ask, &forecastB, flat::FORECAST_REFRESH_MS, &timeline);
  assert(!sitesInitialLoadComplete(siteLat, siteLon, true, true));
  assert(sitesNextForecast(siteLat, siteLon, true, 2000, d2) && d2.kind == Kind::ColumnD2);
  sitesFinishColumn(d2, &columnD2, flat::FORECAST_REFRESH_MS);
  assert(!sitesInitialLoadComplete(siteLat, siteLon, true, true));
  assert(sitesNextForecast(siteLat, siteLon, true, 2000, eu) && eu.kind == Kind::ColumnEU);
  sitesFinishColumn(eu, nullptr, 300000);
  assert(!sitesInitialLoadComplete(siteLat, siteLon, true, true));
  assert(sitesNextForecast(siteLat, siteLon, true, 302000, eu) && eu.kind == Kind::ColumnEU);
  sitesFinishColumn(eu, &columnEU, flat::FORECAST_REFRESH_MS);
  assert(sitesInitialLoadComplete(siteLat, siteLon, true, true));
}

void checkFullSelection() {
  sitesBegin(true);
  constexpr double lat = 48.0, lon = 10.0;
  JsonDocument request;
  request["sitesEnabled"] = true;
  request["sitesRadius"] = 100;
  request["sitesMinWind"] = 5;
  request["sitesMaxWind"] = 40;
  request["sitesMaxGust"] = 60;
  JsonArray checked = request["sitesChecked"].to<JsonArray>();
  JsonArray favorites = request["sitesFavorites"].to<JsonArray>();
  int chosen[flat::SITES_MAX_ACTIVE];
  int count = 0;
  bool selected[982] = {};
  for (int i = 0; i < flat::kSiteDbCount && count < flat::SITES_MAX_CHECKED; ++i) {
    const auto& site = flat::kSiteDb[i];
    if (flat::siteDistanceKm(lat, lon, site.latE6 / 1e6, site.lonE6 / 1e6) > 100) continue;
    checked.add(site.id);
    selected[i] = true;
    chosen[count++] = i;
  }
  assert(count == flat::SITES_MAX_CHECKED);
  for (int i = 0; i < flat::kSiteDbCount && count < flat::SITES_MAX_ACTIVE; ++i) {
    if (selected[i]) continue;
    favorites.add(flat::kSiteDb[i].id);
    chosen[count++] = i;
  }
  assert(count == flat::SITES_MAX_ACTIVE);
  char error[160];
  assert(save(request, error, sizeof(error)));
  sitesBegin(false);

  JsonDocument settings;
  sitesReadSettings(settings);
  assert(settings["sitesChecked"].size() == flat::SITES_MAX_CHECKED);
  assert(settings["sitesFavorites"].size() == flat::SITES_MAX_FAVORITES);
  assert(measureJson(settings) < 2500);
  bool seen[flat::SITES_MAX_ACTIVE] = {};
  int received = 0;
  while (received < count) {
    JsonDocument pageRequest, page;
    pageRequest["offset"] = received;
    pageRequest["generation"] = 17;
    sitesSelected(pageRequest.as<JsonVariantConst>(), page, lat, lon, true);
    assert(page["sitesTotal"] == count && page["sitesOffset"] == received);
    assert(page["generation"] == 17 && measureJson(page) < 8192);
    JsonArrayConst entries = page["sitesList"].as<JsonArrayConst>();
    assert(entries.size() > 0 && entries.size() <= 20);
    for (JsonVariantConst entry : entries) {
      int index = 0;
      while (index < count && flat::kSiteDb[chosen[index]].id != entry["id"].as<uint32_t>())
        ++index;
      assert(index < count && !seen[index]);
      seen[index] = true;
      ++received;
    }
  }
  assert(received == count);

  flat::Forecast forecast;
  forecast.available = true;
  forecast.fetchedAt = time(nullptr);
  for (int day = 0; day < 3; ++day) {
    snprintf(forecast.days[day].date, sizeof(forecast.days[day].date),
             "2024-05-%02d", day + 1);
    for (int slot = 0; slot < 3; ++slot) {
      auto& wind = forecast.days[day].winds[slot];
      wind.valid = true;
      wind.direction = slot * 90.0f;
      wind.speed = 20;
      wind.gust = 30;
    }
  }
  int expected[3] = {}, unionCount = 0;
  for (int i = 0; i < count; ++i) {
    const uint16_t directions = flat::kSiteDb[chosen[i]].directions;
    if (directions & 0x0111) ++unionCount;
    for (int slot = 0; slot < 3; ++slot)
      if (directions & (1u << (slot * 4))) ++expected[slot];
  }
  flat::SitesView view;
  for (int i = 0; i < count; ++i) {
    SiteForecastRequest weatherRequest;
    assert(nextSiteWeather(lat, lon, true, 100, weatherRequest));
    sitesFinishForecast(weatherRequest, &forecast, 10800000);
  }
  SiteForecastRequest none;
  assert(!nextSiteWeather(lat, lon, true, 100, none));
  const size_t before = psramLive;
  for (int iteration = 0; iteration < 20; ++iteration) {
    sitesRead(view, lat, lon, true, forecast);
    assert(view.watched == flat::SITES_MAX_ACTIVE);
    for (const auto& day : view.days) {
      assert(day.matched == unionCount && day.rowCount == unionCount);
      for (int slot = 0; slot < 3; ++slot) {
        int rows = 0;
        for (int i = 0; i < day.rowCount; ++i) rows += (day.rows[i].slots >> slot) & 1;
        assert(rows == expected[slot]);
      }
      for (int i = 1; i < day.rowCount; ++i)
        assert(day.rows[i - 1].km <= day.rows[i].km);
    }
  }
  assert(psramLive == before);
}

int searchTotal(const char* text) {
  JsonDocument query, out;
  query["query"] = text;
  sitesSearch(query.as<JsonVariantConst>(), out, LAT, LON, true);
  return out["sitesTotal"].as<int>();
}

int nearbyTotal() {
  JsonDocument query, out;
  sitesNearby(query.as<JsonVariantConst>(), out, LAT, LON, true);
  return out["sitesTotal"].as<int>();
}

void fillSiteFields(JsonDocument& request, const char* name, double lat, double lon,
                    int kind, int dirs) {
  request["name"] = name;
  request["lat"] = lat;
  request["lon"] = lon;
  request["kind"] = kind;
  request["dirs"] = dirs;
}

void checkEditorPersistence() {
  sitesBegin(true);
  char error[160];
  // Every field of a base record is editable; the ID stays the identity.
  int nearest = 0;
  for (int i = 1; i < flat::kSiteDbCount; ++i)
    if (km(i) < km(nearest)) nearest = i;
  const uint32_t baseId = flat::kSiteDb[nearest].id;
  JsonDocument edit, response;
  edit["id"] = baseId;
  fillSiteFields(edit, "Testwiese Pr\u00fcfstand", LAT + 0.01, LON + 0.01,
                 flat::kSiteDb[nearest].kind == flat::SITE_SLOPE ? flat::SITE_TOWING
                                                                 : flat::SITE_SLOPE,
                 0x0101);
  JsonDocument invalidElevation, invalidElevationResponse;
  invalidElevation["id"] = baseId;
  fillSiteFields(invalidElevation, flat::kSiteDb[nearest].name,
                 flat::kSiteDb[nearest].latE6 / 1e6,
                 flat::kSiteDb[nearest].lonE6 / 1e6,
                 flat::kSiteDb[nearest].kind, flat::kSiteDb[nearest].directions);
  invalidElevation["elevation"] = 9001;
  assert(!sitesSaveSite(invalidElevation.as<JsonVariantConst>(),
                        invalidElevationResponse, error, sizeof(error)));
  assert(strstr(error, "zwischen -500 und 9000"));
  edit["elevation"] = 1234;
  assert(sitesSaveSite(edit.as<JsonVariantConst>(), response, error, sizeof(error)));
  assert(response["sitesSavedId"].as<uint32_t>() == baseId);
  assert(response["sitesUserCount"].as<int>() == 1);
  flat::EffectiveSite effective;
  assert(flat::sitesEffectiveById(baseId, effective));
  assert(!strcmp(effective.name, "Testwiese Pr\u00fcfstand"));
  assert(effective.directions == 0x0101 && !effective.custom);
  assert(effective.elevationM == 1234);
  assert(searchTotal("pr\u00fcfstand") == 1);  // the effective database answers

  // Survives a restart; the overlay is the persisted source of the edit.
  sitesBegin(false);
  assert(flat::sitesEffectiveById(baseId, effective));
  assert(!strcmp(effective.name, "Testwiese Pr\u00fcfstand"));
  assert(effective.elevationM == 1234);

  // Reverting to the exact base values drops the stored override.
  JsonDocument revert, revertOut;
  revert["id"] = baseId;
  fillSiteFields(revert, flat::kSiteDb[nearest].name, flat::kSiteDb[nearest].latE6 / 1e6,
                 flat::kSiteDb[nearest].lonE6 / 1e6, flat::kSiteDb[nearest].kind,
                 flat::kSiteDb[nearest].directions);
  assert(sitesSaveSite(revert.as<JsonVariantConst>(), revertOut, error, sizeof(error)));
  assert(revertOut["sitesUserCount"].as<int>() == 0);
  assert(searchTotal("pr\u00fcfstand") == 0);

  // A new user site gets a collision-free stable ID and is a real database
  // row: name search and the nearby list both find it.
  const int nearbyBefore = nearbyTotal();
  JsonDocument create, created;
  fillSiteFields(create, "Hauswiese \u00dcbungshang", LAT + 0.02, LON - 0.02,
                 flat::SITE_SLOPE, 0x8001);
  assert(sitesSaveSite(create.as<JsonVariantConst>(), created, error, sizeof(error)));
  const uint32_t customId = created["sitesSavedId"].as<uint32_t>();
  assert(customId && flat::siteIndexById(customId) < 0);
  assert(created["site"]["custom"] == true);
  assert(searchTotal("\u00fcbungshang") == 1);
  assert(nearbyTotal() == nearbyBefore + 1);
  sitesBegin(false);  // restart: still there
  assert(flat::sitesEffectiveById(customId, effective) && effective.custom);

  // Validation: explicit errors, nothing written.
  struct { const char* name; double lat; int kind, dirs; const char* message; } bad[] = {
      {"", LAT, 1, 1, "Name"},
      {"Ok", 95.0, 1, 1, "Breite"},
      {"Ok", LAT, 2, 1, "Art"},
      {"Ok", LAT, 1, 70000, "Startrichtungen"},
  };
  for (const auto& probe : bad) {
    JsonDocument invalid, out;
    fillSiteFields(invalid, probe.name, probe.lat, LON, probe.kind, probe.dirs);
    assert(!sitesSaveSite(invalid.as<JsonVariantConst>(), out, error, sizeof(error)));
    assert(strstr(error, probe.message));
  }
  JsonDocument unknown, unknownOut;
  unknown["id"] = unknownId();
  fillSiteFields(unknown, "Ok", LAT, LON, 1, 1);
  assert(!sitesSaveSite(unknown.as<JsonVariantConst>(), unknownOut, error, sizeof(error)));
  assert(strstr(error, "unbekannte Gelaende-ID"));

  // A failing NVS write keeps the previous database (atomic save).
  nvsOpenable = false;
  JsonDocument blocked, blockedOut;
  fillSiteFields(blocked, "Nie gespeichert", LAT, LON, 1, 1);
  assert(!sitesSaveSite(blocked.as<JsonVariantConst>(), blockedOut, error, sizeof(error)));
  assert(strstr(error, "alte Daten bleiben erhalten"));
  nvsOpenable = true;
  assert(searchTotal("nie gespeichert") == 0);
  sitesBegin(false);
  assert(flat::sitesEffectiveById(customId, effective));  // unharmed

  // Capacity is the real overlay limit, with an explicit error beyond it.
  for (int i = 1; flat::sitesEffectiveCount() - flat::kSiteDbCount < flat::SITES_USER_MAX; ++i) {
    JsonDocument more, moreOut;
    char name[32];
    snprintf(name, sizeof(name), "Feld %d", i);
    fillSiteFields(more, name, 45.0 + (i % 400) * 0.01, 5.0 + (i / 400) * 0.01, 1, 1);
    assert(sitesSaveSite(more.as<JsonVariantConst>(), moreOut, error, sizeof(error)));
  }
  JsonDocument full, fullOut;
  fillSiteFields(full, "Einer zu viel", LAT, LON, 1, 1);
  assert(!sitesSaveSite(full.as<JsonVariantConst>(), fullOut, error, sizeof(error)));
  assert(strstr(error, "Speicher voll"));
}

void checkDeleteAndImport() {
  sitesBegin(true);
  char error[160];
  int nearest = 0, second = -1;
  for (int i = 1; i < flat::kSiteDbCount; ++i)
    if (km(i) < km(nearest)) { second = nearest; nearest = i; }
    else if (second < 0 || km(i) < km(second)) second = i;
  const uint32_t deleteId = flat::kSiteDb[nearest].id, keepId = flat::kSiteDb[second].id;

  // Watch the soon-to-be-deleted base site (checked and favorite).
  JsonDocument select;
  select["sitesEnabled"] = true;
  select["sitesRadius"] = 30;
  JsonArray checked = select["sitesChecked"].to<JsonArray>();
  checked.add(deleteId);
  checked.add(keepId);
  select["sitesFavorites"].to<JsonArray>().add(deleteId);
  assert(save(select, error, sizeof(error)));

  const int nearbyBefore = nearbyTotal();
  const int effectiveBefore = flat::sitesEffectiveCount();

  // Deleting a base site stores a tombstone; the flash database is untouched
  // but the effective database, search, nearby and the selection drop it.
  JsonDocument remove, removed;
  remove["id"] = deleteId;
  assert(sitesDeleteSite(remove.as<JsonVariantConst>(), removed, error, sizeof(error)));
  assert(removed["sitesDeletedId"].as<uint32_t>() == deleteId);
  assert(flat::sitesEffectiveIndexById(deleteId) < 0);
  assert(flat::siteIndexById(deleteId) == nearest);  // base data untouched
  assert(flat::sitesEffectiveCount() == effectiveBefore - 1);
  assert(nearbyTotal() == nearbyBefore - 1);
  JsonDocument settings;
  sitesReadSettings(settings);
  assert(settings["sitesChecked"].size() == 1);
  assert(settings["sitesChecked"][0].as<uint32_t>() == keepId);
  assert(settings["sitesFavorites"].size() == 0);

  // Deleted means deleted - across restarts, in the index space and for the
  // editor (restore only via backup import).
  sitesBegin(false);
  assert(flat::sitesEffectiveIndexById(deleteId) < 0);
  for (int i = 0; i < flat::sitesEffectiveCount(); ++i)
    assert(flat::sitesEffectiveByIndex(i).id != deleteId);
  JsonDocument reloaded;
  sitesReadSettings(reloaded);
  assert(reloaded["sitesChecked"].size() == 1 && reloaded["sitesFavorites"].size() == 0);
  JsonDocument again, againOut;
  again["id"] = deleteId;
  assert(!sitesDeleteSite(again.as<JsonVariantConst>(), againOut, error, sizeof(error)));
  assert(strstr(error, "bereits geloescht"));
  JsonDocument editDeleted, editOut;
  editDeleted["id"] = deleteId;
  fillSiteFields(editDeleted, "Zombie", LAT, LON, 1, 1);
  assert(!sitesSaveSite(editDeleted.as<JsonVariantConst>(), editOut, error, sizeof(error)));
  assert(strstr(error, "geloescht"));
  JsonDocument ghost, ghostOut;
  ghost["id"] = unknownId();
  assert(!sitesDeleteSite(ghost.as<JsonVariantConst>(), ghostOut, error, sizeof(error)));
  assert(strstr(error, "unbekannte Gelaende-ID"));

  // A deleted user-created site never hands its ID to a later new site.
  JsonDocument createA, createdA;
  fillSiteFields(createA, "Kurzzeitwiese", LAT, LON, 1, 1);
  assert(sitesSaveSite(createA.as<JsonVariantConst>(), createdA, error, sizeof(error)));
  const uint32_t firstCustom = createdA["sitesSavedId"].as<uint32_t>();
  JsonDocument removeA, removedA;
  removeA["id"] = firstCustom;
  assert(sitesDeleteSite(removeA.as<JsonVariantConst>(), removedA, error, sizeof(error)));
  assert(flat::sitesEffectiveIndexById(firstCustom) < 0);
  JsonDocument createB, createdB;
  fillSiteFields(createB, "Nachfolgewiese", LAT, LON, 1, 1);
  assert(sitesSaveSite(createB.as<JsonVariantConst>(), createdB, error, sizeof(error)));
  assert(createdB["sitesSavedId"].as<uint32_t>() > firstCustom);

  // A failing NVS write keeps the site alive (atomic delete).
  nvsOpenable = false;
  JsonDocument blocked, blockedOut;
  blocked["id"] = keepId;
  assert(!sitesDeleteSite(blocked.as<JsonVariantConst>(), blockedOut, error, sizeof(error)));
  assert(strstr(error, "alte Daten bleiben erhalten"));
  nvsOpenable = true;
  assert(flat::sitesEffectiveIndexById(keepId) >= 0);

  // The backup dump lists tombstones (ID only) next to real records.
  JsonDocument listRequest, listed;
  sitesUserList(listRequest.as<JsonVariantConst>(), listed);
  const int userTotal = listed["sitesUserTotal"].as<int>();
  assert(userTotal == 3);  // base tombstone, custom tombstone, one live custom
  int tombstones = 0, live = 0;
  for (JsonVariantConst entry : listed["sitesUserDb"].as<JsonArrayConst>()) {
    if (entry["del"].as<bool>()) {
      ++tombstones;
      assert(entry["name"].isNull());
      assert(entry["id"].as<uint32_t>() == deleteId || entry["custom"] == true);
    } else {
      ++live;
      assert(entry["name"].is<const char*>());
    }
  }
  assert(tombstones == 2 && live == 1);

  // Import restores the full overlay atomically: a factory-fresh station fed
  // with the backup keeps base deletions and the custom ID space.
  JsonDocument backup;
  backup.set(listed["sitesUserDb"]);
  sitesBegin(true);
  assert(flat::sitesEffectiveIndexById(deleteId) >= 0);  // fresh: nothing deleted
  JsonDocument sliceOne;
  sliceOne["sitesUserTotal"] = userTotal;
  sliceOne["sitesUserOffset"] = 0;
  JsonArray firstRecords = sliceOne["sitesUserDb"].to<JsonArray>();
  firstRecords.add(backup[0]);
  firstRecords.add(backup[1]);
  assert(sitesImportUserDb(sliceOne.as<JsonVariantConst>(), error, sizeof(error)));
  assert(flat::sitesEffectiveIndexById(deleteId) >= 0);  // not committed yet
  JsonDocument sliceTwo;
  sliceTwo["sitesUserTotal"] = userTotal;
  sliceTwo["sitesUserOffset"] = 2;
  sliceTwo["sitesUserDb"].to<JsonArray>().add(backup[2]);
  assert(sitesImportUserDb(sliceTwo.as<JsonVariantConst>(), error, sizeof(error)));
  assert(flat::sitesEffectiveIndexById(deleteId) < 0);  // deletion restored
  assert(flat::sitesEffectiveIndexById(firstCustom) < 0);
  assert(searchTotal("nachfolgewiese") == 1);
  sitesBegin(false);
  assert(flat::sitesEffectiveIndexById(deleteId) < 0);  // and persisted
  JsonDocument fresh, freshOut;
  fillSiteFields(fresh, "Ganz neu", LAT, LON, 1, 1);
  assert(sitesSaveSite(fresh.as<JsonVariantConst>(), freshOut, error, sizeof(error)));
  assert(freshOut["sitesSavedId"].as<uint32_t>() > firstCustom);  // IDs stay unique

  // A malformed import rejects before any write and keeps the database.
  const int before = flat::sitesEffectiveCount();
  JsonDocument broken;
  broken["sitesUserTotal"] = 2;
  broken["sitesUserOffset"] = 0;
  JsonArray brokenRecords = broken["sitesUserDb"].to<JsonArray>();
  JsonObject dupA = brokenRecords.add<JsonObject>();
  dupA["id"] = 777000111; dupA["del"] = true;
  JsonObject dupB = brokenRecords.add<JsonObject>();
  dupB["id"] = 777000111; dupB["del"] = true;
  assert(!sitesImportUserDb(broken.as<JsonVariantConst>(), error, sizeof(error)));
  assert(strstr(error, "doppelte Gelaende-ID"));
  JsonDocument outOfOrder;
  outOfOrder["sitesUserTotal"] = 5;
  outOfOrder["sitesUserOffset"] = 3;  // no transfer in progress
  outOfOrder["sitesUserDb"].to<JsonArray>();
  assert(!sitesImportUserDb(outOfOrder.as<JsonVariantConst>(), error, sizeof(error)));
  assert(strstr(error, "unvollstaendig"));
  assert(flat::sitesEffectiveCount() == before);
  assert(flat::sitesEffectiveIndexById(deleteId) < 0);

  // A backup record that equals the current base record is kept explicitly,
  // so the restore can read every entry back; the same ID twice is rejected
  // even then. Backups without the "custom" metadata import the same way.
  const flat::SiteRecord& base = flat::kSiteDb[1];
  const auto addBase = [&](JsonArray records) {
    JsonObject entry = records.add<JsonObject>();
    entry["id"] = base.id;
    entry["name"] = std::string("  ") + base.name + " ";
    entry["lat"] = base.latE6 / 1e6;
    entry["lon"] = base.lonE6 / 1e6;
    entry["kind"] = base.kind;
    entry["dirs"] = base.directions;
  };
  JsonDocument twice;
  twice["sitesUserTotal"] = 2;
  twice["sitesUserOffset"] = 0;
  addBase(twice["sitesUserDb"].to<JsonArray>());
  addBase(twice["sitesUserDb"].as<JsonArray>());
  assert(!sitesImportUserDb(twice.as<JsonVariantConst>(), error, sizeof(error)));
  assert(strstr(error, "doppelte Gelaende-ID"));
  assert(flat::sitesEffectiveIndexById(deleteId) < 0);  // old overlay kept
  JsonDocument same;
  same["sitesUserTotal"] = 1;
  same["sitesUserOffset"] = 0;
  addBase(same["sitesUserDb"].to<JsonArray>());
  assert(sitesImportUserDb(same.as<JsonVariantConst>(), error, sizeof(error)));
  sitesBegin(false);  // persisted and valid after a restart
  JsonDocument all, kept;
  sitesUserList(all.as<JsonVariantConst>(), kept);
  assert(kept["sitesUserTotal"] == 1 && kept["sitesUserDb"][0]["id"] == base.id);
  assert(strcmp(kept["sitesUserDb"][0]["name"] | "", base.name) == 0);
  assert(kept["sitesUserDb"][0]["lat"].as<double>() == base.latE6 / 1e6);
  assert(kept["sitesUserDb"][0]["dirs"] == base.directions);
  assert(kept["sitesUserDb"][0]["custom"] == false);
  const flat::EffectiveSite site =
      flat::sitesEffectiveByIndex(flat::sitesEffectiveIndexById(base.id));
  assert(strcmp(site.name, base.name) == 0 && site.latE6 == base.latE6);
  // The editor keeps its behaviour: saving the base values drops the override.
  JsonDocument resave, resaveOut;
  fillSiteFields(resave, base.name, base.latE6 / 1e6, base.lonE6 / 1e6, base.kind,
                 base.directions);
  resave["id"] = base.id;
  assert(sitesSaveSite(resave.as<JsonVariantConst>(), resaveOut, error, sizeof(error)));
  assert(resaveOut["sitesUserCount"] == 0);
}

void checkFullBackupRoundtrip() {
  sitesBegin(true);
  char error[160];
  int index = -1;
  for (int i = 0; i < flat::kSiteDbCount; ++i)
    if (strlen(flat::kSiteDb[i].name) >= flat::SITE_NAME_BYTES) { index = i; break; }
  assert(index >= 0);
  const auto& base = flat::kSiteDb[index];
  JsonDocument edit, edited;
  edit["id"] = base.id;
  fillSiteFields(edit, base.name, base.latE6 / 1e6, base.lonE6 / 1e6,
                 base.kind, base.directions ^ 1);
  assert(sitesSaveSite(edit.as<JsonVariantConst>(), edited, error, sizeof(error)));
  JsonDocument create, created;
  fillSiteFields(create, "Eigene Wiese", LAT, LON, 1, 7);
  assert(sitesSaveSite(create.as<JsonVariantConst>(), created, error, sizeof(error)));
  const uint32_t customId = created["sitesSavedId"].as<uint32_t>();
  const uint32_t deletedId = flat::kSiteDb[(index + 1) % flat::kSiteDbCount].id;
  JsonDocument remove, removed;
  remove["id"] = deletedId;
  assert(sitesDeleteSite(remove.as<JsonVariantConst>(), removed, error, sizeof(error)));
  JsonDocument request, backup;
  sitesUserList(request.as<JsonVariantConst>(), backup);
  assert(backup["sitesUserTotal"] == 3);
  std::string file;
  serializeJson(backup["sitesUserDb"], file);
  JsonDocument fromFile;
  assert(!deserializeJson(fromFile, file));
  sitesBegin(true);
  JsonDocument restore;
  restore["sitesUserTotal"] = 3;
  restore["sitesUserOffset"] = 0;
  restore["sitesUserDb"].set(fromFile);
  assert(sitesImportUserDb(restore.as<JsonVariantConst>(), error, sizeof(error)));
  sitesBegin(false);
  flat::EffectiveSite restored;
  assert(flat::sitesEffectiveById(base.id, restored));
  assert(!strcmp(restored.name, base.name));
  assert(restored.directions == (base.directions ^ 1));
  assert(flat::sitesEffectiveById(customId, restored));
  assert(!strcmp(restored.name, "Eigene Wiese") && restored.directions == 7);
  assert(flat::sitesEffectiveIndexById(deletedId) < 0);
}

void checkLegacyUserDbUpgrade() {
  struct LegacyHeader {
    uint32_t version;
    uint16_t count, reserved;
    uint32_t nextCustomId;
  };
  struct LegacyRecord {
    uint32_t id;
    int32_t latE6, lonE6;
    uint16_t directions;
    uint8_t kind, flags;
    char name[flat::SITE_NAME_BYTES];
  };
  struct LegacyDb {
    LegacyHeader header;
    LegacyRecord record;
  };
  static_assert(sizeof(LegacyHeader) == flat::SITES_USER_HEADER);
  static_assert(sizeof(LegacyRecord) == 16 + flat::SITE_NAME_BYTES);

  sitesBegin(true);
  const flat::SiteRecord& base = flat::kSiteDb[0];
  LegacyDb legacy = {};
  legacy.header.version = 1;
  legacy.header.count = 1;
  legacy.header.nextCustomId = 1;
  legacy.record.id = base.id;
  legacy.record.latE6 = base.latE6;
  legacy.record.lonE6 = base.lonE6;
  legacy.record.directions = base.directions;
  legacy.record.kind = base.kind;
  nvsStore["user1"] = std::string(reinterpret_cast<const char*>(&legacy), sizeof(legacy));

  sitesBegin(false);
  flat::EffectiveSite restored;
  assert(flat::sitesEffectiveById(base.id, restored));
  assert(base.elevationM != flat::SITE_ELEVATION_UNKNOWN);
  assert(restored.elevationM == base.elevationM);
  assert(nvsStore["user1"].size() ==
         flat::SITES_USER_HEADER + sizeof(flat::UserSiteRecord));
  uint32_t version = 0;
  memcpy(&version, nvsStore["user1"].data(), sizeof(version));
  assert(version == 2);
}

}  // namespace

int main() {
  checkDatabase();
  checkDefaultsAndValidation();
  checkSelectionPersistenceAndInfo();
  checkNearbyAndSearch();
  checkViewAndInvalidation();
  checkForecastRetention();
  checkLaunchColumns();
  checkFullSelection();
  checkEditorPersistence();
  checkLegacyUserDbUpgrade();
  checkDeleteAndImport();
  checkFullBackupRoundtrip();
  {
    // The ntfy report reads the same stored selection and forecasts and always answers.
    std::vector<std::string> blocks;
    assert(sitesReportBlocks(47.0, 11.0, true, 0, blocks) && !blocks.empty());
    assert(blocks[0].find("Fluggel\xC3\xA4nde heute") == 0);
    assert(sitesReportBlocks(47.0, 11.0, false, 1, blocks) && blocks.size() == 1);
    assert(blocks[0].find("Stationskoordinaten fehlen") != std::string::npos);
  }
  // Bounded PSRAM state (selection + user overlay + the cached full view with
  // every match and its hourly data travelling in it), including 144 local
  // timelines. All request scratch must be returned.
  assert(psramLive < 1280*1024);
  printf("sites PSRAM state: %zu bytes\n", psramLive);
  printf("sites runtime tests passed\n");
  return 0;
}
