#include "forecast_model.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include <math.h>

namespace flat {
bool sunsetUrl(double latitude, double longitude, char* output, size_t capacity) {
  if (!isfinite(latitude) || !isfinite(longitude) || latitude < -90 || latitude > 90 ||
      longitude < -180 || longitude > 180 || !capacity) return false;
  const int length = snprintf(output, capacity,
      "https://api.open-meteo.com/v1/forecast?latitude=%.6f&longitude=%.6f&"
      "daily=sunset&timezone=auto&forecast_days=5", latitude, longitude);
  return length >= 0 && static_cast<size_t>(length) < capacity;
}

int sunsetMinute(const SunsetForecast& sunsets, const char* date, int32_t utcOffset,
                 int32_t stationOffset) {
  if (!date || strlen(date) != 10 || utcOffset < -50400 || utcOffset > 50400) return -1;
  if (stationOffset == INT32_MIN) stationOffset = sunsets.utcOffset;
  if (stationOffset < -50400 || stationOffset > 50400) return -1;
  for (int i = 0; i < 10; ++i)
    if (i == 4 || i == 7 ? date[i] != '-' : date[i] < '0' || date[i] > '9') return -1;
  int64_t fallback = 0;
  for (const int64_t stamp : sunsets.times) {
    if (stamp <= 1700000000) continue;
    const time_t local = static_cast<time_t>(stamp + utcOffset - stationOffset);
    struct tm value;
    char candidate[11];
    if (!gmtime_r(&local, &value) || !strftime(candidate, sizeof(candidate), "%Y-%m-%d", &value))
      continue;
    if (!strcmp(candidate, date)) return value.tm_hour * 60 + value.tm_min;
    if (stamp > fallback) fallback = stamp;
  }
  if (!fallback) return -1;
  const time_t local = static_cast<time_t>(fallback + utcOffset - stationOffset);
  struct tm value;
  return gmtime_r(&local, &value) ? value.tm_hour * 60 + value.tm_min : -1;
}

bool forecastUrl(double latitude, double longitude, char* output, size_t capacity,
                 int elevationM, bool siteForecast) {
  if (!isfinite(latitude) || !isfinite(longitude) || latitude < -90 || latitude > 90 ||
      longitude < -180 || longitude > 180 || !capacity ||
      (elevationM != INT16_MIN && (elevationM < -500 || elevationM > 9000))) return false;
  int length = snprintf(output, capacity,
      "https://api.open-meteo.com/v1/forecast?latitude=%.6f&longitude=%.6f&",
      latitude, longitude);
  if (length < 0 || static_cast<size_t>(length) >= capacity) return false;
  if (elevationM != INT16_MIN) {
    const int added = snprintf(output + length, capacity - size_t(length),
                               "elevation=%d&", elevationM);
    if (added < 0 || static_cast<size_t>(added) >= capacity - size_t(length)) return false;
    length += added;
  }
  int added = snprintf(output + length, capacity - size_t(length),
      "hourly=temperature_2m,precipitation,weather_code,wind_speed_10m,wind_gusts_10m,wind_direction_10m"
      ",cloud_cover_low,cloud_cover_mid,cloud_cover_high");
  if (added < 0 || static_cast<size_t>(added) >= capacity - size_t(length)) return false;
  length += added;
  if (siteForecast) {
    added = snprintf(output + length, capacity - size_t(length), ",is_day,surface_pressure");
    if (added < 0 || static_cast<size_t>(added) >= capacity - size_t(length)) return false;
    length += added;
    for (int level : FORECAST_WIND_LEVELS) {
      added = snprintf(output + length, capacity - size_t(length),
                       ",wind_speed_%dhPa,wind_direction_%dhPa,geopotential_height_%dhPa",
                       level, level, level);
      if (added < 0 || static_cast<size_t>(added) >= capacity - size_t(length)) return false;
      length += added;
    }
  }
  added = snprintf(output + length, capacity - size_t(length),
      "&models=icon_d2,icon_eu&forecast_days=3&timezone=auto"
      "&wind_speed_unit=kmh&temperature_unit=celsius&precipitation_unit=mm");
  if (added < 0 || static_cast<size_t>(added) >= capacity - size_t(length)) return false;
  return true;
}

bool windColumnUrl(double latitude, double longitude, int model, char* output, size_t capacity) {
  if (!isfinite(latitude) || !isfinite(longitude) || latitude < -90 || latitude > 90 ||
      longitude < -180 || longitude > 180 || !capacity || model < 0 || model > 1) return false;
  // elevation=nan: the nearest model cell, and its terrain height in the answer.
  int length = snprintf(output, capacity,
      "https://api.open-meteo.com/v1/forecast?latitude=%.6f&longitude=%.6f&elevation=nan&"
      "hourly=wind_speed_10m,wind_gusts_10m,wind_direction_10m,surface_pressure",
      latitude, longitude);
  if (length < 0 || static_cast<size_t>(length) >= capacity) return false;
  for (size_t i = 0; i < SITE_COLUMN_LEVEL_COUNT; ++i) {
    const int level = FORECAST_WIND_LEVELS[i];
    const int added = snprintf(output + length, capacity - size_t(length),
                               ",wind_speed_%dhPa,wind_direction_%dhPa,geopotential_height_%dhPa",
                               level, level, level);
    if (added < 0 || static_cast<size_t>(added) >= capacity - size_t(length)) return false;
    length += added;
  }
  const int added = snprintf(output + length, capacity - size_t(length),
      "&models=%s&forecast_days=3&timezone=auto&wind_speed_unit=kmh",
      model ? "icon_eu" : "icon_d2");
  return added >= 0 && static_cast<size_t>(added) < capacity - size_t(length);
}

const char* launchBasisMark(LaunchBasis basis) {
  return basis == LaunchBasis::Ground ? "*" : basis == LaunchBasis::Station ? "**" : "";
}

bool launchWindFromColumn(int launchM, float modelElevationM, const ForecastWind& ground,
                          float surfacePressure, const ColumnLevel* levels, size_t count,
                          float& speed, float& direction) {
  if (!ground.valid || !isfinite(modelElevationM) || !isfinite(ground.speed) ||
      !isfinite(ground.direction) || ground.speed < 0) return false;
  const float groundHeight = modelElevationM + MODEL_WIND_HEIGHT_M;
  const float launch = float(launchM);
  if (fabsf(launch - groundHeight) <= LAUNCH_GROUND_TOLERANCE_M) {
    speed = ground.speed;
    direction = ground.direction >= 360 ? 0 : ground.direction;
    return true;
  }
  if (launch < groundHeight || !isfinite(surfacePressure)) return false;
  // Upwards from the ground wind; the first known level at or above the
  // launch height ends the search.
  float belowHeight = groundHeight, belowSpeed = ground.speed, belowDirection = ground.direction;
  for (size_t i = 0; i < count; ++i) {
    const ColumnLevel& level = levels[i];
    if (level.pressure >= surfacePressure) continue;  // below the model surface
    if (!level.valid) return false;                   // a gap is not bridged
    if (level.height <= groundHeight) continue;       // no higher than the ground wind
    if (level.height <= belowHeight) return false;    // heights must rise
    if (level.height < launch) {
      belowHeight = level.height;
      belowSpeed = level.speed;
      belowDirection = level.direction;
      continue;
    }
    const float fraction = (launch - belowHeight) / (level.height - belowHeight);
    constexpr float radians = 0.017453292519943295f;
    const float x = belowSpeed * sinf(belowDirection * radians) * (1 - fraction) +
                    level.speed * sinf(level.direction * radians) * fraction;
    const float y = belowSpeed * cosf(belowDirection * radians) * (1 - fraction) +
                    level.speed * cosf(level.direction * radians) * fraction;
    speed = hypotf(x, y);
    if (speed < 0.001f) return false;
    direction = atan2f(x, y) / radians;
    if (direction < 0) direction += 360;
    if (direction >= 360) direction = 0;
    return true;
  }
  return false;
}

const char* forecastSource(ForecastSource source) {
  switch (source) {
    case ForecastSource::IconD2: return "ICON-D2";
    case ForecastSource::IconEU: return "ICON-EU";
    default: return "Keine Daten";
  }
}
bool knownWeatherCode(int code) {
  switch (code) {
    case 0: case 1: case 2: case 3: case 45: case 48:
    case 51: case 53: case 55: case 56: case 57:
    case 61: case 63: case 65: case 66: case 67:
    case 71: case 73: case 75: case 77: case 80: case 81: case 82:
    case 85: case 86: case 95: case 96: case 97: case 99: return true;
    default: return false;
  }
}
static int severity(int code) {
  if (code >= 95) return 9;
  if (code == 56 || code == 57 || code == 66 || code == 67) return 8;
  if (code >= 71 && code <= 86) return 7;
  if (code >= 61) return 6;
  if (code >= 51) return 5;
  if (code >= 45) return 4;
  return code;
}
const ForecastHour& preferredForecastHour(const ForecastHour& d2, const ForecastHour& eu) {
  return d2.valid && (d2.hasDirection || !(eu.valid && eu.hasDirection)) ? d2 : eu;
}
void addForecastHour(ForecastDay& day, const ForecastHour& d2, const ForecastHour& eu,
                     int localHour) {
  ++day.expectedHours;
  const auto cloudCount = [](const ForecastCloud& clouds) {
    return int(clouds.valid[0])+int(clouds.valid[1])+int(clouds.valid[2]);
  };
  const ForecastHour& cloud = cloudCount(d2.clouds) >= cloudCount(eu.clouds) ? d2 : eu;
  for (int i = 0; i < 6; ++i)
    if (localHour == FORECAST_CLOUD_HOURS[i]) day.clouds[i] = cloud.clouds;
  const ForecastHour& hour = preferredForecastHour(d2, eu);
  if (!hour.valid) return;
  if (!day.d2Hours && !day.euHours) day.low = day.high = hour.temperature;
  day.low = std::min(day.low, hour.temperature);
  day.high = std::max(day.high, hour.temperature);
  day.rain += hour.precipitation;
  day.wind = std::max(day.wind, hour.wind);
  day.gust = std::max(day.gust, hour.gust);
  if (day.code < 0 || severity(hour.code) > severity(day.code)) day.code = hour.code;
  if (&hour == &d2) ++day.d2Hours;
  else ++day.euHours;
  const ForecastHour& wind = hour;
  for (int i = 0; i < 3; ++i) {
    if (localHour == FORECAST_PERIOD_HOURS[i]) {
      day.weatherCodes[i] = hour.code;
      if (wind.hasDirection) {
        day.winds[i].speed = wind.wind;
        day.winds[i].gust = wind.gust;
        day.winds[i].direction = wind.direction;
        day.winds[i].valid = true;
      }
    }
  }
}
const char* forecastWindDirection(float direction) {
  static const char* const compass[] = {"N", "NO", "O", "SO", "S", "SW", "W", "NW"};
  return compass[static_cast<int>((direction + 22.5f) / 45) % 8];
}
const char* forecastModel(const ForecastDay& day) {
  if (day.d2Hours && day.euHours) return "ICON-D2 + ICON-EU";
  if (day.d2Hours) return "ICON-D2";
  if (day.euHours) return "ICON-EU";
  return "Keine Modelldaten";
}
const char* weatherText(int code) {
  if (code < 0) return "Keine Daten";
  if (code >= 95) return "Gewitter";
  if (code == 56 || code == 57 || code == 66 || code == 67) return "Glatteisregen";
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return "Schnee";
  if (code >= 80) return "Regenschauer";
  if (code >= 61) return "Regen";
  if (code >= 51) return "Nieselregen";
  if (code >= 45) return "Nebel";
  if (code == 3) return "Bedeckt";
  if (code == 2) return "Wolkig";
  if (code == 1) return "Meist sonnig";
  return "Sonnig";
}
int cloudForecastDay(const Forecast& forecast, int64_t now) {
  const time_t local = static_cast<time_t>(now + forecast.utcOffset);
  struct tm date;
  gmtime_r(&local, &date);
  return date.tm_hour >= 12 ? 1 : 0;
}

bool forecastHourPassed(const char* date, int hour, int64_t now, int32_t utcOffset) {
  if (!date || now <= 1700000000 || utcOffset < -50400 || utcOffset > 50400 ||
      hour < 0 || hour > 23 || strlen(date) != 10) return false;
  for (int i = 0; i < 10; ++i)
    if (i == 4 || i == 7 ? date[i] != '-' : date[i] < '0' || date[i] > '9') return false;
  const time_t local = static_cast<time_t>(now + utcOffset);
  struct tm clock;
  char today[11];
  if (!gmtime_r(&local, &clock) || !strftime(today, sizeof(today), "%Y-%m-%d", &clock))
    return false;
  const int order = strcmp(date, today);
  return order < 0 || (!order && hour < clock.tm_hour);
}

void rollForecast(Forecast& forecast, int64_t now) {
  if (!forecast.available) return;
  ForecastDay next[3];
  const time_t local = static_cast<time_t>(now + forecast.utcOffset);
  for (int i = 0; i < 3; ++i) {
    time_t dayTime = local + i * 86400;
    struct tm date;
    gmtime_r(&dayTime, &date);
    strftime(next[i].date, sizeof(next[i].date), "%Y-%m-%d", &date);
    for (const ForecastDay& day : forecast.days)
      if (!strcmp(day.date, next[i].date)) next[i] = day;
  }
  for (int i = 0; i < 3; ++i) forecast.days[i] = next[i];
  forecast.stale = now < forecast.fetchedAt || now - forecast.fetchedAt > FORECAST_VALID_SECONDS;
}
bool showForecast(int targets, int weather, uint32_t sequence) {
  return !targets && (!weather || (sequence / 3) % 2);
}
}
