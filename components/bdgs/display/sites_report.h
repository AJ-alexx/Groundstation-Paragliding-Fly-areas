#pragma once

#include <string>
#include <vector>
#include "sites_model.h"

namespace flat {

// Text answer to the ntfy commands "Fluggelände heute" (day 0) and
// "Fluggelände morgen" (day 1).
//
// Only the watched sites' own hourly forecasts are used, judged by
// siteHourCheck() like the launch-site pages: wind at launch height, ground
// gust, launch sector and, with "Regen berücksichtigen", the site's weather
// code. A wind that is not the model's wind at launch height carries its
// mark with wind and gust: "*" the site's ground wind, "**" the wind of the
// station's weather report for the same hour (only while that report is not
// older than 3 hours), "?" a last loaded value older than 3 hours. Marked
// hours are judged like the others. Hours 09 to 19 h
// (ending 20 h) are covered, the same hours as the today page; of today only
// the hours that have not ended yet.
//
// Every block becomes its own ntfy message (ntfyMessages): first the
// heading with the rules, then one block per site (most passing hours first,
// then the nearer site) that can be read alone, last one block per reason why
// sites could not be judged, with their names. Sites of a kind the user
// switched off are neither judged nor counted nor mentioned.
void sitesReport(const SitesSelection& selection, bool stationValid, double lat, double lon,
                 const SiteForecast* forecasts, int forecastCount, int64_t now, int day,
                 std::vector<std::string>& blocks, const StationWinds* station = nullptr,
                 const SunsetForecast* sunsets = nullptr, int32_t stationOffset = INT32_MIN);

// Symbol and German description of a WMO weather code as reported for a
// site and hour; a code that was not delivered is named as unknown.
const char* weatherSymbol(int code, bool night);
const char* weatherWords(int code, bool night);

}  // namespace flat
