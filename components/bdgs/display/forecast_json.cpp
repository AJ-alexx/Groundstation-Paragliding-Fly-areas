#include "forecast_json.h"
#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <new>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include <stdlib.h>
#endif

namespace flat {
static const char* const fields[] = {
    "temperature_2m", "precipitation", "weather_code", "wind_speed_10m", "wind_gusts_10m",
    "wind_direction_10m"};
static const char* const units[] = {
    "\xc2\xb0" "C", "mm", "wmo code", "km/h", "km/h", "\xc2\xb0"};
static const char* const extras[] = {
    "cloud_cover_low", "cloud_cover_mid", "cloud_cover_high"};
static const char* const extraUnits[] = {
    "%", "%", "%"};

static bool number(JsonArrayConst values, size_t index, float low, float high, float& output) {
  JsonVariantConst value = values[index];
  if (!value.is<float>()) return false;
  const float parsed = value.as<float>();
  if (!isfinite(parsed) || parsed < low || parsed > high) return false;
  output = parsed;
  return true;
}

struct WindLevel {
  JsonArrayConst speed, direction, height;
};

// Wind at one fixed height of the height-wind diagram, between the two model
// levels around it. The launch site's own wind is not calculated here: it is
// the model's 10 m wind as delivered.
static bool profileWind(const WindLevel* levels, JsonArrayConst surfacePressure, size_t hour,
                        int elevationM, float& speed, float& direction) {
  float surface;
  if (!number(surfacePressure, hour, 300, 1100, surface)) return false;
  struct Point { float height, speed, direction; };
  Point below = {}, above = {};
  bool hasBelow = false, hasAbove = false;
  for (size_t i = 0; i < FORECAST_WIND_LEVEL_COUNT; ++i) {
    if (FORECAST_WIND_LEVELS[i] > surface) continue;
    Point point;
    if (!number(levels[i].height, hour, -1000, 20000, point.height) ||
        !number(levels[i].speed, hour, 0, 500, point.speed) ||
        !number(levels[i].direction, hour, 0, 360, point.direction)) continue;
    if (point.height <= elevationM && (!hasBelow || point.height > below.height)) {
      below = point;
      hasBelow = true;
    }
    if (point.height >= elevationM && (!hasAbove || point.height < above.height)) {
      above = point;
      hasAbove = true;
    }
  }
  if (!hasAbove || !hasBelow) return false;
  if (above.height == below.height) {
    speed = above.speed;
    direction = above.direction == 360 ? 0 : above.direction;
    return true;
  }
  const float fraction = (elevationM - below.height) / (above.height - below.height);
  constexpr float radians = 0.017453292519943295f;
  const float x = below.speed * sinf(below.direction * radians) * (1 - fraction) +
                  above.speed * sinf(above.direction * radians) * fraction;
  const float y = below.speed * cosf(below.direction * radians) * (1 - fraction) +
                  above.speed * cosf(above.direction * radians) * fraction;
  speed = hypotf(x, y);
  if (speed < 0.001f) return false;
  direction = atan2f(x, y) / radians;
  if (direction < 0) direction += 360;
  return true;
}
#ifdef ESP_PLATFORM
class ForecastAllocator final : public ArduinoJson::Allocator {
 public:
  void* allocate(size_t size) override {
    return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  }
  void deallocate(void* pointer) override { free(pointer); }
  void* reallocate(void* pointer, size_t size) override {
    if (!size) { free(pointer); return nullptr; }
    return heap_caps_realloc(pointer, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  }
};
#endif

static int64_t localTimestamp(const char* text) {
  if (!text || strlen(text) != 16) return 0;
  for (int i = 0; i < 16; ++i) {
    const char expected = i == 4 || i == 7 ? '-' : i == 10 ? 'T' : i == 13 ? ':' : 0;
    if (expected ? text[i] != expected : text[i] < '0' || text[i] > '9') return 0;
  }
  int year, month, day, hour, minute;
  if (sscanf(text, "%d-%d-%dT%d:%d", &year, &month, &day, &hour, &minute) != 5 ||
      year < 2023 || year > 2100 || month < 1 || month > 12 || day < 1 || day > 31 ||
      hour > 23 || minute > 59) return 0;
  const int adjustedYear = year - (month <= 2);
  const int era = adjustedYear / 400, yearOfEra = adjustedYear - era*400;
  const int dayOfYear = (153*(month + (month > 2 ? -3 : 9)) + 2)/5 + day - 1;
  const int dayOfEra = yearOfEra*365 + yearOfEra/4 - yearOfEra/100 + dayOfYear;
  const int64_t stamp = int64_t(era*146097 + dayOfEra - 719468)*86400 + hour*3600 + minute*60;
  const time_t check = static_cast<time_t>(stamp);
  struct tm decoded;
  return gmtime_r(&check, &decoded) && decoded.tm_year == year-1900 &&
      decoded.tm_mon == month-1 && decoded.tm_mday == day ? stamp : 0;
}

bool parseSunsets(char* json, size_t length, int64_t now, SunsetForecast& result,
                  char* error, size_t errorSize) {
  JsonDocument doc;
  const DeserializationError status = deserializeJson(doc, json, length);
  const auto fail = [&](const char* message) {
    snprintf(error, errorSize, "%s", message);
    return false;
  };
  if (status) return fail(status.c_str());
  if (doc["error"] | false) return fail(doc["reason"] | "Sonnenuntergang: Dienstfehler");
  if (!doc["utc_offset_seconds"].is<int>() ||
      doc["utc_offset_seconds"].as<int>() < -50400 || doc["utc_offset_seconds"].as<int>() > 50400 ||
      strcmp(doc["daily_units"]["sunset"] | "", "iso8601"))
    return fail("Sonnenuntergang: ungueltige Zeitzone oder Einheit");
  const JsonArrayConst values = doc["daily"]["sunset"].as<JsonArrayConst>();
  if (values.size() != 5) return fail("Sonnenuntergang: ungueltiger Zeitraum");
  SunsetForecast next;
  next.utcOffset = doc["utc_offset_seconds"].as<int>();
  int count = 0;
  int64_t previous = 0;
  for (size_t i = 0; i < values.size(); ++i) {
    if (values[i].isNull()) continue;
    const int64_t stamp = localTimestamp(values[i].as<const char*>());
    if (!stamp || stamp < now - 2*86400 || stamp > now + 7*86400 ||
        (previous && stamp <= previous))
      return fail("Sonnenuntergang: Zeitpunkt ausserhalb des Zeitraums");
    next.times[i] = stamp;
    previous = stamp;
    ++count;
  }
  if (!count) return fail("Sonnenuntergang: kein Zeitpunkt verfuegbar");
  result = next;
  return true;
}

bool parseForecast(char* json, size_t length, int64_t now, Forecast& result,
                   char* error, size_t errorSize, int elevationM, bool siteForecast,
                   SiteForecastTimeline* timeline) {
  if (timeline) {
    timeline->~SiteForecastTimeline();
    new (timeline) SiteForecastTimeline();
  }
#ifdef ESP_PLATFORM
  ForecastAllocator allocator;
  JsonDocument doc(&allocator);
#else
  JsonDocument doc;
#endif
  const DeserializationError status = deserializeJson(doc, json, length);
  const auto fail = [&](const char* message) {
    snprintf(error, errorSize, "%s", message);
    return false;
  };
  if (status) return fail(status.c_str());
  if (doc["error"] | false) return fail(doc["reason"] | "Wetterdienst meldet einen Fehler");
  if (!doc["utc_offset_seconds"].is<int>()) return fail("Zeitzonenangabe fehlt");
  JsonArrayConst times = doc["hourly"]["time"].as<JsonArrayConst>();
  const size_t count = times.size();
  if (count < 48 || count > 75) return fail("Unerwarteter Vorhersagezeitraum");
  JsonArrayConst values[2][6];
  JsonArrayConst extraValues[2][3];
  JsonArrayConst surfacePressure[2];
  JsonArrayConst isDay[2];
  WindLevel windLevels[2][FORECAST_WIND_LEVEL_COUNT];
  const auto optional = [&](const char* key, const char* expected, JsonArrayConst& array) {
    JsonVariantConst raw = doc["hourly"][key];
    if (raw.isNull()) return true;
    const char* unit = doc["hourly_units"][key].as<const char*>();
    if (!unit || strcmp(unit, expected) || !raw.is<JsonArrayConst>()) return false;
    array = raw.as<JsonArrayConst>();
    return array.size() == count;
  };
  for (int model = 0; model < 2; ++model) {
    for (int field = 0; field < 6; ++field) {
      char key[64];
      snprintf(key, sizeof(key), "%s_icon_%s", fields[field], model ? "eu" : "d2");
      const char* unit = doc["hourly_units"][key] | "";
      values[model][field] = doc["hourly"][key].as<JsonArrayConst>();
      if (strcmp(unit, units[field]) || values[model][field].size() != count)
        return fail("Modelldaten fehlen oder Einheiten sind ungueltig");
    }
    for (int field = 0; field < 3; ++field) {
      char key[64];
      snprintf(key, sizeof(key), "%s_icon_%s", extras[field], model ? "eu" : "d2");
      if (!optional(key, extraUnits[field], extraValues[model][field]))
        return fail("Zusatzdaten: Zeitachse oder Einheit ungueltig");
    }
    if (siteForecast) {
      char key[64];
      snprintf(key, sizeof(key), "surface_pressure_icon_%s", model ? "eu" : "d2");
      if (!optional(key, "hPa", surfacePressure[model]) ||
          surfacePressure[model].size() != count)
        return fail("Gelaendewetter: Luftdruck fehlt oder ist ungueltig");
      // Day/night only selects the symbol variant, so a missing or
      // mismatching series leaves the hours as "not reported as night".
      snprintf(key, sizeof(key), "is_day_icon_%s", model ? "eu" : "d2");
      JsonArrayConst daylight = doc["hourly"][key].as<JsonArrayConst>();
      if (daylight.size() == count) isDay[model] = daylight;
      for (size_t level = 0; level < FORECAST_WIND_LEVEL_COUNT; ++level) {
        WindLevel& wind = windLevels[model][level];
        const char* names[] = {"wind_speed", "wind_direction", "geopotential_height"};
        const char* levelUnits[] = {"km/h", "\xc2\xb0", "m"};
        JsonArrayConst* arrays[] = {&wind.speed, &wind.direction, &wind.height};
        for (int field = 0; field < 3; ++field) {
          snprintf(key, sizeof(key), "%s_%dhPa_icon_%s", names[field],
                   FORECAST_WIND_LEVELS[level], model ? "eu" : "d2");
          if (!optional(key, levelUnits[field], *arrays[field]) ||
              arrays[field]->size() != count)
            return fail("Gelaendewetter: Hoehenwind fehlt oder ist ungueltig");
        }
      }
    }
  }
  Forecast next;
  next.utcOffset = doc["utc_offset_seconds"].as<int>();
  if (next.utcOffset < -50400 || next.utcOffset > 50400) return fail("Ungueltige Zeitzone");
  next.fetchedAt = now;
  int dayIndex = -1, validHours = 0;
  char previous[17] = {};
  for (size_t hour = 0; hour < count; ++hour) {
    const char* stamp = times[hour] | "";
    if (strlen(stamp) != 16 || stamp[4] != '-' || stamp[7] != '-' ||
        stamp[10] != 'T' || stamp[13] != ':' ||
        (hour && strcmp(stamp, previous) <= 0)) return fail("Ungueltige Zeitachse");
    if (stamp[11] < '0' || stamp[11] > '2' || stamp[12] < '0' || stamp[12] > '9' ||
        strcmp(stamp + 13, ":00")) return fail("Ungueltige Stundenangabe");
    const int localHour = (stamp[11] - '0') * 10 + stamp[12] - '0';
    if (localHour > 23) return fail("Ungueltige Stundenangabe");
    snprintf(previous, sizeof(previous), "%s", stamp);
    if (dayIndex < 0 || strncmp(stamp, next.days[dayIndex].date, 10)) {
      if (++dayIndex >= 3) return fail("Mehr als drei Kalendertage");
      memcpy(next.days[dayIndex].date, stamp, 10);
    }
    ForecastHour models[2];
    ForecastWind ground[2];
    for (int model = 0; model < 2; ++model) {
      ground[model].valid = number(values[model][3], hour, 0, 500, ground[model].speed) &&
          number(values[model][4], hour, 0, 600, ground[model].gust) &&
          number(values[model][5], hour, 0, 360, ground[model].direction);
      if (ground[model].direction == 360) ground[model].direction = 0;
      float numbers[5];
      bool valid = true;
      for (int field = 0; field < 5; ++field) {
        JsonVariantConst value = values[model][field][hour];
        if (!value.is<float>() || !isfinite(numbers[field] = value.as<float>())) {
          valid = false;
          break;
        }
      }
      if (!valid) continue;
      if (numbers[2] < 0 || numbers[2] > 99) continue;
      const int code = static_cast<int>(numbers[2]);
      if (numbers[0] < -100 || numbers[0] > 80 || numbers[1] < 0 ||
          numbers[1] > 500 || numbers[3] < 0 || numbers[3] > 500 ||
          numbers[4] < 0 || numbers[4] > 600 ||
          numbers[2] != code || !knownWeatherCode(code)) continue;
      models[model].temperature = numbers[0];
      models[model].precipitation = numbers[1];
      models[model].code = code;
      models[model].wind = numbers[3];
      models[model].gust = numbers[4];
      JsonVariantConst direction = values[model][5][hour];
      if (direction.is<float>()) {
        const float degrees = direction.as<float>();
        if (isfinite(degrees) && degrees >= 0 && degrees <= 360) {
          models[model].direction = degrees == 360 ? 0 : degrees;
          models[model].hasDirection = true;
        }
      }
      models[model].valid = true;
      for (int layer = 0; layer < 3; ++layer) {
        float cover = 0;
        models[model].clouds.valid[layer] = number(extraValues[model][layer], hour, 0, 100, cover);
        if (models[model].clouds.valid[layer])
          models[model].clouds.cover[layer] = static_cast<uint8_t>(lroundf(cover));
      }
      models[model].clouds.source = model ? ForecastSource::IconEU : ForecastSource::IconD2;
    }
    const bool daytime = localHour >= SITE_FORECAST_FIRST_HOUR &&
        localHour < SITE_FORECAST_FIRST_HOUR+SITE_FORECAST_HOURS;
    if (daytime && (models[0].valid || models[1].valid)) ++validHours;
    if (daytime) addForecastHour(next.days[dayIndex], models[0], models[1], localHour);
    // The 10 m wind, direction and gust of the request, all three from the
    // same model (ICON-D2, else ICON-EU) and never completed from anything else.
    const int groundModel = ground[0].valid ? 0 : 1;
    if (siteForecast) {
      // Until the wind at launch height has been calculated from a model
      // column (siteResolveLaunch), the site's ground wind stands in.
      for (int period = 0; daytime && period < 3; ++period) {
        if (localHour != FORECAST_PERIOD_HOURS[period]) continue;
        next.days[dayIndex].winds[period] =
            ground[groundModel].valid ? ground[groundModel] : ForecastWind();
      }
    }
    if (timeline) {
      SiteForecastDay& day = timeline->days[dayIndex];
      memcpy(day.date, next.days[dayIndex].date, sizeof(day.date));
      if (daytime) {
        SiteForecastHour& saved = day.hours[localHour-SITE_FORECAST_FIRST_HOUR];
        if (!siteForecast) {
          // The station's hours: exactly the hour its weather report uses,
          // so wind, direction and gust are the ones shown there.
          const ForecastHour& report = preferredForecastHour(models[0], models[1]);
          if (report.valid && report.hasDirection) {
            saved.wind.speed = report.wind;
            saved.wind.gust = report.gust;
            saved.wind.direction = report.direction;
            saved.wind.valid = true;
            saved.source = &report == &models[0] ? ForecastSource::IconD2 : ForecastSource::IconEU;
          }
        } else if (ground[groundModel].valid) {
          saved.wind = ground[groundModel];
          saved.source = groundModel ? ForecastSource::IconEU : ForecastSource::IconD2;
          saved.launch = saved.wind;
          saved.launchBasis = LaunchBasis::Ground;
          saved.launchSource = saved.source;
        }
        for (int model = 0; model < 2 && saved.weatherCode < 0; ++model) {
          float code;
          if (number(values[model][2], hour, 0, 99, code) && code == int(code) &&
              knownWeatherCode(int(code))) saved.weatherCode = int8_t(code);
        }
        for (int model = 0; model < 2; ++model) {
          float daylight;
          if (!number(isDay[model], hour, 0, 1, daylight)) continue;
          saved.night = daylight == 0;
          break;
        }
        for (int level = 0; siteForecast && level < FORECAST_PROFILE_LEVELS; ++level) {
          const int height = FORECAST_PROFILE_HEIGHTS[level];
          if (elevationM == INT16_MIN || height <= elevationM) continue;
          for (int model = 0; model < 2; ++model) {
            ForecastWind& profile = saved.profile[level];
            if (!profileWind(windLevels[model], surfacePressure[model], hour, height,
                             profile.speed, profile.direction)) continue;
            profile.valid = true;
            saved.profileSource[level] = model ? ForecastSource::IconEU : ForecastSource::IconD2;
            break;
          }
        }
      }
    }
  }
  if (dayIndex != 2 || !validHours) return fail("Keine nutzbare Dreitagesvorhersage");
  next.available = true;
  next.error[0] = '\0';
  rollForecast(next, now);
  result = next;
  if (timeline) timeline->available = true;
  return true;
}

bool parseWindColumn(char* json, size_t length, int64_t now, double latitude, double longitude,
                     int launchElevationM, SiteWindColumn& result, char* error,
                     size_t errorSize) {
#ifdef ESP_PLATFORM
  ForecastAllocator allocator;
  JsonDocument doc(&allocator);
#else
  JsonDocument doc;
#endif
  const DeserializationError status = deserializeJson(doc, json, length);
  const auto fail = [&](const char* message) {
    snprintf(error, errorSize, "%s", message);
    return false;
  };
  if (status) return fail(status.c_str());
  if (doc["error"] | false) return fail(doc["reason"] | "Wetterdienst meldet einen Fehler");
  if (!doc["utc_offset_seconds"].is<int>()) return fail("Windprofil: Zeitzonenangabe fehlt");
  SiteWindColumn next;
  next.utcOffset = doc["utc_offset_seconds"].as<int>();
  if (next.utcOffset < -50400 || next.utcOffset > 50400) return fail("Windprofil: ungueltige Zeitzone");
  // The cell the service took: its terrain height is what the 10 m wind
  // stands on, and it has to be the cell around the site.
  JsonVariantConst elevation = doc["elevation"];
  if (!elevation.is<float>() || !isfinite(elevation.as<float>()) ||
      elevation.as<float>() < -500 || elevation.as<float>() > 9000)
    return fail("Windprofil: Modellhoehe der Gitterzelle fehlt");
  next.modelElevationM = int16_t(lroundf(elevation.as<float>()));
  JsonVariantConst cellLat = doc["latitude"], cellLon = doc["longitude"];
  if (!cellLat.is<float>() || !cellLon.is<float>() ||
      !(fabs(cellLat.as<double>() - latitude) <= 0.1) ||
      !(fabs(cellLon.as<double>() - longitude) <= 0.2))
    return fail("Windprofil: Gitterzelle passt nicht zum Gelaende");
  JsonArrayConst times = doc["hourly"]["time"].as<JsonArrayConst>();
  const size_t count = times.size();
  if (count < 48 || count > 75) return fail("Windprofil: unerwarteter Zeitraum");
  // Required and of one size with the time axis; a wrong unit is refused.
  const auto series = [&](const char* key, const char* expected, JsonArrayConst& array,
                          bool required) {
    JsonVariantConst raw = doc["hourly"][key];
    if (raw.isNull()) return !required;
    const char* unit = doc["hourly_units"][key].as<const char*>();
    if (!unit || strcmp(unit, expected) || !raw.is<JsonArrayConst>()) return false;
    array = raw.as<JsonArrayConst>();
    return array.size() == count;
  };
  JsonArrayConst speed10, gust10, direction10, surfacePressure;
  if (!series("wind_speed_10m", "km/h", speed10, true) ||
      !series("wind_gusts_10m", "km/h", gust10, true) ||
      !series("wind_direction_10m", "\xc2\xb0", direction10, true))
    return fail("Windprofil: Bodenwind fehlt oder Einheit ungueltig");
  if (!series("surface_pressure", "hPa", surfacePressure, false))
    return fail("Windprofil: Luftdruck ungueltig");
  WindLevel windLevels[SITE_COLUMN_LEVEL_COUNT];
  for (size_t level = 0; level < SITE_COLUMN_LEVEL_COUNT; ++level) {
    const char* names[] = {"wind_speed", "wind_direction", "geopotential_height"};
    const char* levelUnits[] = {"km/h", "\xc2\xb0", "m"};
    JsonArrayConst* arrays[] = {&windLevels[level].speed, &windLevels[level].direction,
                                &windLevels[level].height};
    for (int field = 0; field < 3; ++field) {
      char key[64];
      snprintf(key, sizeof(key), "%s_%dhPa", names[field], FORECAST_WIND_LEVELS[level]);
      if (!series(key, levelUnits[field], *arrays[field], false))
        return fail("Windprofil: Hoehenwind-Zeitachse oder Einheit ungueltig");
    }
  }
  next.fetchedAt = now;
  int dayIndex = -1;
  char previous[17] = {};
  for (size_t hour = 0; hour < count; ++hour) {
    const char* stamp = times[hour] | "";
    if (strlen(stamp) != 16 || stamp[4] != '-' || stamp[7] != '-' ||
        stamp[10] != 'T' || stamp[13] != ':' || strcmp(stamp + 13, ":00") ||
        stamp[11] < '0' || stamp[11] > '2' || stamp[12] < '0' || stamp[12] > '9' ||
        (hour && strcmp(stamp, previous) <= 0)) return fail("Windprofil: ungueltige Zeitachse");
    const int localHour = (stamp[11] - '0') * 10 + stamp[12] - '0';
    if (localHour > 23) return fail("Windprofil: ungueltige Zeitachse");
    snprintf(previous, sizeof(previous), "%s", stamp);
    if (dayIndex < 0 || strncmp(stamp, next.dates[dayIndex], 10)) {
      if (++dayIndex >= 3) return fail("Windprofil: mehr als drei Kalendertage");
      memcpy(next.dates[dayIndex], stamp, 10);
    }
    if (localHour < SITE_FORECAST_FIRST_HOUR ||
        localHour >= SITE_FORECAST_FIRST_HOUR+SITE_FORECAST_HOURS ||
        launchElevationM == INT16_MIN) continue;
    // Wind, direction and gust of this cell together, or nothing.
    ForecastWind ground;
    ground.valid = number(speed10, hour, 0, 500, ground.speed) &&
        number(gust10, hour, 0, 600, ground.gust) &&
        number(direction10, hour, 0, 360, ground.direction);
    if (!ground.valid) continue;
    float pressure = NAN;
    if (!number(surfacePressure, hour, 300, 1100, pressure)) pressure = NAN;
    ColumnLevel column[SITE_COLUMN_LEVEL_COUNT];
    for (size_t level = 0; level < SITE_COLUMN_LEVEL_COUNT; ++level) {
      column[level].pressure = float(FORECAST_WIND_LEVELS[level]);
      column[level].valid =
          number(windLevels[level].height, hour, -1000, 20000, column[level].height) &&
          number(windLevels[level].speed, hour, 0, 500, column[level].speed) &&
          number(windLevels[level].direction, hour, 0, 360, column[level].direction);
    }
    SiteColumnHour& saved = next.hours[dayIndex][localHour-SITE_FORECAST_FIRST_HOUR];
    if (!launchWindFromColumn(launchElevationM, float(next.modelElevationM), ground, pressure,
                              column, SITE_COLUMN_LEVEL_COUNT, saved.wind.speed,
                              saved.wind.direction)) continue;
    saved.wind.gust = ground.gust;
    saved.wind.valid = true;
    saved.computed = true;
  }
  if (dayIndex != 2) return fail("Windprofil: keine drei Kalendertage");
  next.available = true;
  result = next;
  return true;
}
}
