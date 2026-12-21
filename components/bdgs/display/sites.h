#pragma once

#include <ArduinoJson.h>
#include <string>
#include <vector>
#include "sites_model.h"

// Launch-site watch list ("Fluggelände"): settings, persistence and the
// cached 3-day view for the external display.

struct SiteForecastRequest {
  uint32_t id = 0;
  int32_t latE6 = 0, lonE6 = 0;
  int16_t elevationM = flat::SITE_ELEVATION_UNKNOWN;
  // The site's forecast, or one model's wind column for its launch-height wind.
  flat::SiteFetchKind kind = flat::SiteFetchKind::Weather;
};

void sitesBegin(bool resetSettings);
void sitesRead(flat::SitesView& view, double latitude, double longitude,
               bool stationValid, const flat::Forecast& forecast);
bool sitesNextForecast(double latitude, double longitude, bool stationValid,
                       uint32_t nowMs, SiteForecastRequest& request);
void sitesFinishForecast(const SiteForecastRequest& request, const flat::Forecast* forecast,
                         uint32_t retryMs, const flat::SiteForecastTimeline* timeline = nullptr);
// Result of a wind-column request (kind ColumnD2 / ColumnEU); null = failed.
// A failed fetch keeps the stored column.
void sitesFinishColumn(const SiteForecastRequest& request, const flat::SiteWindColumn* column,
                       uint32_t retryMs);
// The station's own hourly winds from its latest weather report, for hours a
// site has no wind of its own ("**"). Null timeline: none available.
void sitesSetStationWinds(double latitude, double longitude, const flat::Forecast& forecast,
                          const flat::SiteForecastTimeline* timeline);
// "Jetzt aktualisieren": every stored site forecast is due again at once;
// they are still fetched one by one through sitesNextForecast().
void sitesRequestRefresh();
// Takes the request back, for the hour the weather service is rate-limited.
void sitesCancelRefresh();
// Site forecasts of the request that have not been started yet.
int sitesRefreshPending();
// Whether every currently watched site's initial forecast and available-height
// wind models have been loaded, not merely queued or attempted.
bool sitesInitialLoadComplete(double latitude, double longitude, bool stationValid,
                              bool refreshed = false);
// Text blocks for the ntfy commands "Fluggelände heute" (day 0) and
// "Fluggelände morgen" (day 1), from the stored per-site forecasts. Fetches
// nothing. False when the service is busy or not available.
bool sitesReportBlocks(double latitude, double longitude, bool stationValid, int day,
                       std::vector<std::string>& blocks);
void sitesReadSettings(JsonDocument& response);
void sitesReadStatus(JsonDocument& response);
bool sitesSaveSettings(JsonVariantConst request, char* error, size_t errorSize);
// Paged descriptions of the saved selection, including outside favorites.
void sitesSelected(JsonVariantConst request, JsonDocument& response,
                   double latitude, double longitude, bool stationValid);
// Paged nearest-first list of database sites within the radius (settings UI).
void sitesNearby(JsonVariantConst request, JsonDocument& response,
                 double latitude, double longitude, bool stationValid);
// Paged nearest-first name search over the whole database (favorites UI).
void sitesSearch(JsonVariantConst request, JsonDocument& response,
                 double latitude, double longitude, bool stationValid);
// Creates or edits one site of the effective database (base edits and new
// user sites, NVS-persistent). On success the response echoes the record.
bool sitesSaveSite(JsonVariantConst request, JsonDocument& response,
                   char* error, size_t errorSize);
// Deletes one site of the effective database. Base sites get a persistent
// tombstone (the flash database stays untouched), user-created sites keep a
// tombstone so their ID is never reused. Also drops the ID from the stored
// watch selection and favorites.
bool sitesDeleteSite(JsonVariantConst request, JsonDocument& response,
                     char* error, size_t errorSize);
// Paged dump of the user overlay (edits + new sites) for the settings backup.
void sitesUserList(JsonVariantConst request, JsonDocument& response);
// Chunked atomic restore of the user overlay from a backup: records arrive in
// slices (sitesUserOffset/sitesUserTotal); nothing is committed before the
// last slice validated, and a failing import keeps the previous database.
bool sitesImportUserDb(JsonVariantConst request, char* error, size_t errorSize);
