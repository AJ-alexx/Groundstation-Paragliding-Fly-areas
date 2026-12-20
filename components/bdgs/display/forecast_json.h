#pragma once
#include "forecast_model.h"
namespace flat {
bool parseSunsets(char* json, size_t length, int64_t now, SunsetForecast& result,
                  char* error, size_t errorSize);
bool parseForecast(char* json, size_t length, int64_t now, Forecast& result,
                   char* error, size_t errorSize,
                   int elevationM = INT16_MIN, bool siteForecast = false,
                   SiteForecastTimeline* timeline = nullptr);
// One model's wind column for a launch site (windColumnUrl): the wind at
// `launchElevationM` for every hour 09-20 h that the cell of the answer can
// supply. The answer must name the cell's terrain height and lie around
// `latitude`/`longitude`. `result` changes only on success.
bool parseWindColumn(char* json, size_t length, int64_t now, double latitude, double longitude,
                     int launchElevationM, SiteWindColumn& result, char* error,
                     size_t errorSize);
}
