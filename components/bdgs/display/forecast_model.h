#pragma once
#include <stddef.h>
#include <stdint.h>

namespace flat {
constexpr size_t FORECAST_BODY_LIMIT = 196608;
constexpr size_t FORECAST_URL_CAPACITY = 2048;
// A forecast older than this is marked as old; the station forecast and each
// launch-site forecast are fetched again after the same time.
constexpr int64_t FORECAST_VALID_SECONDS = 10800;
constexpr uint32_t FORECAST_REFRESH_MS = 10800000;
constexpr int FORECAST_CLOUD_HOURS[] = {9, 11, 13, 15, 17, 20};
constexpr int FORECAST_WIND_LEVELS[] = {
    1000, 975, 950, 925, 900, 850, 800, 700, 600, 500, 400, 300, 250};
constexpr size_t FORECAST_WIND_LEVEL_COUNT =
    sizeof(FORECAST_WIND_LEVELS) / sizeof(FORECAST_WIND_LEVELS[0]);
// Levels asked for in a launch site's wind column: 1000 to 600 hPa, about
// 4200 m. A launch above the highest delivered level has no calculated wind.
constexpr size_t SITE_COLUMN_LEVEL_COUNT = 9;
static_assert(SITE_COLUMN_LEVEL_COUNT <= FORECAST_WIND_LEVEL_COUNT &&
              FORECAST_WIND_LEVELS[SITE_COLUMN_LEVEL_COUNT-1] == 600, "Column levels end at 600 hPa.");
enum class ForecastSource : uint8_t { None, IconD2, IconEU };
struct ForecastCloud {
  uint8_t cover[3] = {};
  bool valid[3] = {};
  ForecastSource source = ForecastSource::None;
};
struct ForecastWind {
  float speed = 0, gust = 0, direction = 0;
  bool valid = false;
};
constexpr int FORECAST_PROFILE_HEIGHTS[] = {500, 1000, 1500, 2000};
constexpr int FORECAST_PROFILE_LEVELS = 4;
constexpr int SITE_FORECAST_FIRST_HOUR = 9, SITE_FORECAST_HOURS = 12;
// Where the wind a launch site is judged and shown with comes from.
//   Model:   the model's wind at launch height: its 10 m wind when the launch
//            lies within LAUNCH_GROUND_TOLERANCE_M of the model cell's 10 m
//            height, else between the two nearest known winds of the same
//            cell below and above. Never extrapolated.
//   Ground:  not calculable; the 10 m wind of the site's forecast stands in.
//            Marked "*" wherever it is shown or judged.
//   Station: the site has no wind of its own for the hour; the wind of the
//            station's weather report for the same hour stands in. Marked "**".
// Only meaningful while the hour's `launch` wind is valid.
enum class LaunchBasis : uint8_t { Model, Ground, Station };
const char* launchBasisMark(LaunchBasis basis);  // "", "*" or "**"
constexpr int LAUNCH_GROUND_TOLERANCE_M = 50;
constexpr int MODEL_WIND_HEIGHT_M = 10;  // the model's ground wind is its wind 10 m above the cell
struct SiteForecastHour {
  // The model's 10 m wind, direction and gust of the site's forecast request,
  // as delivered, all three from one model.
  ForecastWind wind;
  // The wind the launch-site limit check uses, with its gust: the gust is
  // always the 10 m gust the source of this wind reports, never calculated.
  ForecastWind launch;
  LaunchBasis launchBasis = LaunchBasis::Model;
  ForecastSource launchSource = ForecastSource::None;  // the model `launch` is from
  // The source of `launch` is older than FORECAST_VALID_SECONDS. Set when a
  // view or report is built, not stored.
  bool launchOld = false;
  ForecastWind profile[FORECAST_PROFILE_LEVELS];
  ForecastSource source = ForecastSource::None;
  ForecastSource profileSource[FORECAST_PROFILE_LEVELS] = {};
  // WMO code reported for this site and hour; -1 = not delivered. `night` is
  // set only when the weather service reports the hour as not daylight.
  int8_t weatherCode = -1;
  bool night = false;
};
struct SiteForecastDay {
  char date[11] = {};
  SiteForecastHour hours[SITE_FORECAST_HOURS];
};
// Kept separately from Forecast so station forecasts and task stacks stay small.
struct SiteForecastTimeline {
  SiteForecastDay days[3];
  bool available = false;
};
// One model's wind column above the grid cell nearest to a launch site: the
// answer to one single-model request without a given height, in which the
// weather service names the terrain height of the cell it took. Ground wind,
// gust, surface pressure and pressure levels all belong to that one cell.
struct SiteColumnHour {
  ForecastWind wind;      // wind at launch height with the cell's 10 m gust
  bool computed = false;  // false: this cell has no wind at launch height
};
struct SiteWindColumn {
  bool available = false;
  int16_t modelElevationM = INT16_MIN;  // terrain height of the model cell
  int32_t utcOffset = 0;
  int64_t fetchedAt = 0;
  char dates[3][11] = {};
  SiteColumnHour hours[3][SITE_FORECAST_HOURS];
};
// One pressure level of a column for one hour, in the order of
// FORECAST_WIND_LEVELS (falling pressure). `valid`: height, speed and
// direction were all delivered within their ranges.
struct ColumnLevel {
  float pressure = 0, height = 0, speed = 0, direction = 0;
  bool valid = false;
};
// Wind speed and direction at `launchM` above sea level from one cell.
// `ground` is the cell's 10 m wind at modelElevationM + MODEL_WIND_HEIGHT_M.
// Within LAUNCH_GROUND_TOLERANCE_M of that height (both ends included) the
// ground wind is the answer. Above, the wind vectors of the nearest known
// point below (the ground wind or a level) and the nearest known level above
// are interpolated linearly by height. False when that is not possible: the
// launch lies below the tolerance, a level above the surface between the two
// points was not delivered, the surface pressure is unknown, heights do not
// rise with falling pressure, no level lies above, or the result is calm
// without a direction.
bool launchWindFromColumn(int launchM, float modelElevationM, const ForecastWind& ground,
                          float surfacePressure, const ColumnLevel* levels, size_t count,
                          float& speed, float& direction);
// Request for one model's column: model 0 = ICON-D2, 1 = ICON-EU.
bool windColumnUrl(double latitude, double longitude, int model, char* output, size_t capacity);
struct ForecastHour {
  float temperature = 0, precipitation = 0, wind = 0, gust = 0;
  float direction = 0;
  int code = -1;
  bool valid = false, hasDirection = false;
  ForecastCloud clouds;
};
constexpr int FORECAST_PERIOD_HOURS[] = {9, 12, 18};
struct ForecastDay {
  char date[11] = {};
  float low = 0, high = 0, rain = 0, wind = 0, gust = 0;
  int code = -1;
  uint8_t d2Hours = 0, euHours = 0, expectedHours = 0;
  ForecastWind winds[3];
  int weatherCodes[3] = {-1, -1, -1};
  ForecastCloud clouds[6];
};
// Station-local calendar times encoded on a UTC-like axis, plus the offset
// reported at the station. Local clock times retain the service's DST changes.
struct SunsetForecast {
  int64_t times[5] = {};
  int32_t utcOffset = 0;
};
struct Forecast {
  ForecastDay days[3];
  SunsetForecast sunsets;
  bool available = false, stale = false, fetching = false;
  int32_t utcOffset = 0;
  int64_t fetchedAt = 0;
  char error[112] = "Warte auf WLAN, Uhrzeit und Stationskoordinaten";
};
bool sunsetUrl(double latitude, double longitude, char* output, size_t capacity);
// The sunset in the displayed date's local time, or -1 without usable data.
// Beyond the delivered dates the last loaded time of day is reused.
int sunsetMinute(const SunsetForecast& sunsets, const char* date, int32_t utcOffset,
                 int32_t stationOffset = INT32_MIN);
bool knownWeatherCode(int code);
// WMO weather codes that report rain or snow for the hour: drizzle (51-57),
// rain (61-67), snow (71-77), rain and snow showers (80-86) and
// thunderstorms (95-99), which by definition come with precipitation.
// Clear, cloudy and fog codes do not; a code that was not delivered (-1) is
// unknown and never counts as dry or as wet.
inline bool precipitationWeatherCode(int code) {
  return (code >= 51 && code <= 67) || (code >= 71 && code <= 77) ||
      (code >= 80 && code <= 86) || (code >= 95 && code <= 99);
}
const ForecastHour& preferredForecastHour(const ForecastHour& d2, const ForecastHour& eu);
void addForecastHour(ForecastDay& day, const ForecastHour& d2, const ForecastHour& eu,
                     int localHour = -1);
bool forecastUrl(double latitude, double longitude, char* output, size_t capacity,
                 int elevationM = INT16_MIN, bool siteForecast = false);
const char* forecastSource(ForecastSource source);
const char* forecastWindDirection(float direction);
const char* forecastModel(const ForecastDay& day);
const char* weatherText(int code);
void rollForecast(Forecast& forecast, int64_t now);
int cloudForecastDay(const Forecast& forecast, int64_t now);
// The hour `hour`:00 of the forecast day `date` (YYYY-MM-DD, local time of
// the forecast) is over: the forecast's local clock shows a later hour or a
// later day. Never true without a set clock, a valid date and a valid UTC
// offset: an unknown time marks nothing as past.
bool forecastHourPassed(const char* date, int hour, int64_t now, int32_t utcOffset);
bool showForecast(int targets, int weather, uint32_t sequence);
}
