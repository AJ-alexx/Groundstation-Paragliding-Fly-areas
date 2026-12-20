#include "forecast_json.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <ctime>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <vector>

int main(int argc, char** argv) {
  if (argc == 2 && !strcmp(argv[1], "--sunset-request")) {
    char url[flat::FORECAST_URL_CAPACITY];
    assert(flat::sunsetUrl(48.14, 11.58, url, sizeof(url)));
    std::printf("{\"url\":\"%s\",\"max_body\":%zu}\n", url, flat::FORECAST_BODY_LIMIT);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--sunsets")) {
    char url[flat::FORECAST_URL_CAPACITY], shortUrl[20];
    assert(flat::sunsetUrl(49.7085, 11.1618, url, sizeof(url)));
    assert(strstr(url, "daily=sunset") && strstr(url, "timezone=auto"));
    assert(!flat::sunsetUrl(91, 11, url, sizeof(url)));
    assert(!flat::sunsetUrl(49, 11, shortUrl, sizeof(shortUrl)));
    char json[] = "{\"utc_offset_seconds\":3600,\"daily_units\":{\"sunset\":\"iso8601\"},"
        "\"daily\":{\"sunset\":[\"2023-11-15T17:35\",\"2023-11-16T17:36\","
        "\"2023-11-17T17:36\",\"2023-11-18T17:36\",\"2023-11-19T17:36\"]}}";
    flat::SunsetForecast sunsets;
    char error[100] = {};
    assert(flat::parseSunsets(json, strlen(json), 1700031600, sunsets, error, sizeof(error)));
    assert(flat::sunsetMinute(sunsets, "2023-11-15", 3600) == 17*60+35);
    assert(flat::sunsetMinute(sunsets, "2023-11-16", 3600) == 17*60+36);
    assert(flat::sunsetMinute(sunsets, "2023-11-15", -18000) == 11*60+35);
    assert(flat::sunsetMinute(sunsets, "2023-11-30", 3600) == 17*60+36);
    assert(flat::sunsetMinute(sunsets, "bad", 3600) == -1);
    assert(flat::sunsetMinute(sunsets, "2023-11-15", INT32_MIN) == -1);
    const flat::SunsetForecast before = sunsets;
    char invalid[] = "{\"utc_offset_seconds\":0,\"daily_units\":{\"sunset\":\"iso8601\"},"
        "\"daily\":{\"sunset\":[null,null,null,null,null]}}";
    assert(!flat::parseSunsets(invalid, strlen(invalid), 1700031600, sunsets, error, sizeof(error)));
    assert(!memcmp(&sunsets, &before, sizeof(before)));
    char daylightSaving[] = "{\"utc_offset_seconds\":3600,\"daily_units\":{\"sunset\":\"iso8601\"},"
        "\"daily\":{\"sunset\":[\"2024-03-30T18:35\",\"2024-03-31T19:37\","
        "\"2024-04-01T19:38\",\"2024-04-02T19:40\",\"2024-04-03T19:41\"]}}";
    assert(flat::parseSunsets(daylightSaving, strlen(daylightSaving), 1711800000,
                              sunsets, error, sizeof(error)));
    // The local times from the service already include the DST change.
    assert(flat::sunsetMinute(sunsets, "2024-03-30", 3600, 3600) == 18*60+35);
    assert(flat::sunsetMinute(sunsets, "2024-03-31", 3600, 3600) == 19*60+37);
    assert(flat::sunsetMinute(sunsets, "2024-04-05", 7200, 7200) == 19*60+41);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--request")) {
    char url[flat::FORECAST_URL_CAPACITY];
    assert(flat::forecastUrl(48.14, 11.58, url, sizeof(url)));
    std::printf("{\"url\":\"%s\",\"max_body\":%zu}\n", url, flat::FORECAST_BODY_LIMIT);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--site-request")) {
    char url[flat::FORECAST_URL_CAPACITY];
    assert(flat::forecastUrl(48.14, 11.58, url, sizeof(url), 520, true));
    std::printf("{\"url\":\"%s\",\"max_body\":%zu}\n", url, flat::FORECAST_BODY_LIMIT);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--url")) {
    char url[flat::FORECAST_URL_CAPACITY], shortUrl[32], elevated[flat::FORECAST_URL_CAPACITY];
    assert(flat::forecastUrl(-33.123456, 151.234567, url, sizeof(url)));
    assert(strstr(url, "latitude=-33.123456&longitude=151.234567"));
    assert(flat::forecastUrl(47.5, 11, elevated, sizeof(elevated), 1340));
    assert(strstr(elevated, "longitude=11.000000&elevation=1340&hourly="));
    assert(flat::forecastUrl(47.5, 11, elevated, sizeof(elevated), 1340, true));
    assert(strstr(elevated, ",is_day,surface_pressure,wind_speed_1000hPa"));
    assert(!strstr(url, "is_day"));  // only site pages show hourly weather symbols
    assert(strstr(elevated, "wind_direction_950hPa,geopotential_height_950hPa"));
    assert(strstr(elevated, "wind_speed_250hPa"));
    assert(!flat::forecastUrl(47.5, 11, elevated, sizeof(elevated), 9001));
    assert(!flat::forecastUrl(91, 0, url, sizeof(url)));
    assert(!flat::forecastUrl(0, 0, shortUrl, sizeof(shortUrl)));
    assert(!strstr(url, "sensible_heat_flux") && !strstr(url, "visibility") &&
           !strstr(url, "geopotential_height"));
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--column-request")) {
    char d2[flat::FORECAST_URL_CAPACITY], eu[flat::FORECAST_URL_CAPACITY];
    assert(flat::windColumnUrl(47.6645, 11.7965, 0, d2, sizeof(d2)));
    assert(flat::windColumnUrl(47.6645, 11.7965, 1, eu, sizeof(eu)));
    char site[flat::FORECAST_URL_CAPACITY];
    assert(flat::forecastUrl(47.6645, 11.7965, site, sizeof(site), 1620, true));
    std::printf("{\"d2\":\"%s\",\"eu\":\"%s\",\"site\":\"%s\",\"max_body\":%zu,"
                "\"latitude\":47.6645,\"longitude\":11.7965,\"launch\":1620}\n",
                d2, eu, site, flat::FORECAST_BODY_LIMIT);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--column-url")) {
    char url[flat::FORECAST_URL_CAPACITY], small[64];
    assert(flat::windColumnUrl(47.5, 11, 0, url, sizeof(url)));
    // One model, no given height: the nearest cell and its terrain height.
    assert(strstr(url, "latitude=47.500000&longitude=11.000000&elevation=nan&hourly="));
    assert(strstr(url, "&models=icon_d2&") && !strstr(url, "icon_eu"));
    assert(strstr(url, "wind_speed_10m,wind_gusts_10m,wind_direction_10m,surface_pressure,"));
    assert(strstr(url, "geopotential_height_1000hPa") && strstr(url, "wind_direction_600hPa"));
    assert(!strstr(url, "500hPa") && !strstr(url, "temperature") && !strstr(url, "weather_code"));
    assert(strstr(url, "wind_speed_unit=kmh") && strstr(url, "timezone=auto"));
    assert(flat::windColumnUrl(47.5, 11, 1, url, sizeof(url)));
    assert(strstr(url, "&models=icon_eu&") && !strstr(url, "icon_d2"));
    assert(!flat::windColumnUrl(47.5, 11, 2, url, sizeof(url)));
    assert(!flat::windColumnUrl(91, 11, 0, url, sizeof(url)));
    assert(!flat::windColumnUrl(47.5, 11, 0, small, sizeof(small)));
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--launch")) {
    using flat::ColumnLevel;
    flat::ForecastWind ground;
    ground.speed = 10; ground.direction = 350; ground.gust = 33; ground.valid = true;
    // Model terrain 1000 m: the ground wind stands at 1010 m.
    const auto levels = [](std::initializer_list<ColumnLevel> list) {
      return std::vector<ColumnLevel>(list);
    };
    const std::vector<ColumnLevel> column = levels({
        {1000, 110, 99, 90, true},    // below the model surface: never used
        {925, 760, 99, 90, true},     // below the model surface as well
        {900, 1005, 77, 90, true},    // above the surface, but not above the ground wind
        {850, 1510, 30, 10, true},
        {800, 2010, 50, 90, true},
        {700, 3010, 60, 180, true}});
    float speed = -1, direction = -1;
    const auto at = [&](int launch, const std::vector<ColumnLevel>& c, float pressure = 905) {
      speed = direction = -1;
      return flat::launchWindFromColumn(launch, 1000, ground, pressure, c.data(), c.size(),
                                        speed, direction);
    };
    // Within 50 m of the ground wind's height, both ends included: the
    // ground wind itself, nothing calculated.
    assert(flat::LAUNCH_GROUND_TOLERANCE_M == 50);
    for (int launch : {960, 1010, 1060}) {
      assert(at(launch, column) && speed == 10 && direction == 350);
      assert(at(launch, {}, NAN) && speed == 10);   // needs no level and no pressure
    }
    // One metre outside below (51 m): nothing is extrapolated downwards.
    assert(!at(959, column));
    assert(!at(500, column));
    // One metre outside above (51 m): between the ground wind (1010 m,
    // 10 km/h from 350) and the 850 hPa level (1510 m, 30 km/h from 10), by height.
    assert(at(1061, column));
    assert(speed != 10 && direction != 350);
    {
      const float f = 51.0f/500, rad = 0.017453292519943295f;
      const float x = 10*sinf(350*rad)*(1-f) + 30*sinf(10*rad)*f;
      const float y = 10*cosf(350*rad)*(1-f) + 30*cosf(10*rad)*f;
      assert(fabsf(speed - hypotf(x, y)) < 0.001f);
      const float expected = atan2f(x, y)/rad;
      assert(fabsf(direction - (expected < 0 ? expected+360 : expected)) < 0.01f);
    }
    // 350 and 10 degrees meet at north, not at 180: halfway of equal speeds.
    {
      flat::ForecastWind north = ground;
      north.speed = 30;
      speed = direction = -1;
      assert(flat::launchWindFromColumn(1260, 1000, north, 905, column.data(), column.size(),
                                        speed, direction));
      assert(fabsf(speed - 30*cosf(10*0.017453292519943295f)) < 0.01f);
      assert(direction < 0.01f || direction > 359.99f);
    }
    // Between two levels: the nearest below and above, not the ground wind.
    assert(at(1760, column) && fabsf(speed - hypotf(15*sinf(10*0.0174532925f)+25, 15*cosf(10*0.0174532925f))) < 0.01f);
    // Exactly on a level: that level.
    assert(at(2010, column) && fabsf(speed - 50) < 0.001f && fabsf(direction - 90) < 0.01f);
    // Above the highest delivered level: nothing is extrapolated upwards.
    assert(!at(3011, column));
    assert(at(3010, column) && fabsf(speed - 60) < 0.001f);
    // A level that was not delivered between the two points is a gap: the
    // levels around it are not joined across it.
    std::vector<ColumnLevel> gap = column;
    gap[3].valid = false;
    assert(!at(1300, gap) && !at(1800, gap) && !at(2500, gap));
    assert(at(1060, gap) && speed == 10);  // the ground wind's own range is untouched
    gap = column;
    gap[4].valid = false;
    assert(at(1300, gap));                 // the gap lies above both points
    assert(!at(1800, gap) && !at(2500, gap));
    // A missing level below the model surface is no gap.
    gap = column;
    gap[0].valid = gap[1].valid = false;
    assert(at(1300, gap));
    // Unknown surface pressure: which levels are real is unknown.
    assert(!at(1300, column, NAN));
    // Heights that do not rise with falling pressure are not trusted.
    std::vector<ColumnLevel> falling = column;
    falling[4].height = 1400;
    assert(!at(1800, falling));
    // No ground wind, no model height: nothing.
    flat::ForecastWind none;
    assert(!flat::launchWindFromColumn(1010, 1000, none, 905, column.data(), column.size(),
                                       speed, direction));
    assert(!flat::launchWindFromColumn(1010, NAN, ground, 905, column.data(), column.size(),
                                       speed, direction));
    // Opposite winds of equal strength cancel halfway: calm has no direction.
    flat::ForecastWind opposite = ground;
    opposite.speed = 30; opposite.direction = 190;
    assert(!flat::launchWindFromColumn(1260, 1000, opposite, 905, column.data(), column.size(),
                                       speed, direction));
    assert(!strcmp(flat::launchBasisMark(flat::LaunchBasis::Model), ""));
    assert(!strcmp(flat::launchBasisMark(flat::LaunchBasis::Ground), "*"));
    assert(!strcmp(flat::launchBasisMark(flat::LaunchBasis::Station), "**"));
    return 0;
  }
  if (argc == 4 && !strncmp(argv[2], "column", 6)) {
    // Fixture: model terrain 1000 m, ground wind 10 km/h from 350, gust 33;
    // 850 hPa at 1510 m with 30 km/h from 10; see test_forecast.py.
    std::ifstream input(argv[1]);
    std::string json((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    const std::string mode = argv[2];
    const int launch = atoi(argv[3]);
    flat::SiteWindColumn column;
    column.available = true;       // a stored column: untouched by a failure
    column.modelElevationM = 77;
    char error[128] = {};
    const bool live = mode == "column_live";
    const bool ok = flat::parseWindColumn(&json[0], json.size(), live ? time(nullptr) : 1700000000,
                                          live ? 47.6645 : 47.0, live ? 11.7965 : 11.0,
                                          launch == -32768 ? INT16_MIN : launch, column, error,
                                          sizeof(error));
    if (!ok) std::fprintf(stderr, "%s\n", error);
    if (mode == "column_invalid") {
      assert(!ok && error[0] && column.available && column.modelElevationM == 77);
      return 0;
    }
    assert(ok && column.available && column.dates[0][0] && column.dates[2][0]);
    if (live) {
      int computed = 0, hours = 0;
      for (const auto& day : column.hours)
        for (const auto& hour : day) { ++hours; computed += hour.computed; }
      std::printf("model terrain %d m, launch %d m: %d of %d hours with a wind at launch height\n",
                  column.modelElevationM, launch, computed, hours);
      assert(column.modelElevationM > -500 && column.modelElevationM < 4000);
      return 0;
    }
    assert(column.modelElevationM == 1000 && column.utcOffset == 3600 &&
           column.fetchedAt == 1700000000 && !strcmp(column.dates[0], "2023-11-14"));
    const auto& first = column.hours[0][0];
    if (mode == "column_direct") {
      // Within 50 m: the cell's ground wind with its gust.
      for (const auto& day : column.hours)
        for (const auto& hour : day)
          assert(hour.computed && hour.wind.valid && hour.wind.speed == 10 &&
                 hour.wind.direction == 350 && hour.wind.gust == 33);
    } else if (mode == "column_between") {
      // Interpolated wind and direction; the gust is the cell's reported
      // 10 m gust, unchanged.
      assert(first.computed && first.wind.gust == 33);
      assert(first.wind.speed > 19.5f && first.wind.speed < 20.0f);
      assert(first.wind.direction < 6 && first.wind.direction > 4);
      // 12 h: the gust of this cell is missing, so the hour has nothing.
      assert(!column.hours[0][3].computed && !column.hours[0][3].wind.valid);
      // 15 h: the level above was not delivered.
      assert(!column.hours[0][6].computed);
      // 18 h: the surface pressure is missing.
      assert(!column.hours[0][9].computed);
      assert(column.hours[1][0].computed && column.hours[2][11].computed);
    } else if (mode == "column_none") {
      // Below the tolerance, above every level, or without a launch height.
      for (const auto& day : column.hours)
        for (const auto& hour : day) assert(!hour.computed && !hour.wind.valid);
    } else {
      assert(false);
    }
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--passed")) {
    const int64_t midnight = 1797120000;  // 2026-12-13 00:00 UTC
    const char* day = "2026-12-13";
    // An hour is over when the next one has started, in the forecast's time.
    assert(!flat::forecastHourPassed(day, 9, midnight + 9*3600 + 3599, 0));
    assert(flat::forecastHourPassed(day, 9, midnight + 10*3600, 0));
    assert(flat::forecastHourPassed(day, 8, midnight + 9*3600, 0));
    assert(!flat::forecastHourPassed(day, 10, midnight + 10*3600, 0));
    assert(flat::forecastHourPassed(day, 9, midnight + 9*3600, 3600));     // 10:00 at UTC+1
    assert(!flat::forecastHourPassed(day, 9, midnight + 10*3600, -3600));  // 09:00 at UTC-1
    // Date changes: 23:30 UTC is already the next day at UTC+1.
    assert(!flat::forecastHourPassed(day, 23, midnight + 23*3600 + 1800, 0));
    assert(flat::forecastHourPassed(day, 23, midnight + 23*3600 + 1800, 3600));
    assert(!flat::forecastHourPassed("2026-12-14", 0, midnight + 23*3600 + 1800, 3600));
    assert(flat::forecastHourPassed("2026-12-12", 23, midnight, 0));
    assert(!flat::forecastHourPassed(day, 0, midnight - 1, 0));
    assert(!flat::forecastHourPassed("2026-12-14", 9, midnight + 23*3600, 0));
    assert(flat::forecastHourPassed("2026-11-30", 20, midnight, 0));       // month boundary
    assert(!flat::forecastHourPassed("2027-01-01", 9, midnight + 86399, 0));
    // Unknown clock, date or offset: never past.
    assert(!flat::forecastHourPassed(day, 9, 0, 0));
    assert(!flat::forecastHourPassed(day, 9, 1700000000, 0));
    assert(!flat::forecastHourPassed("", 9, midnight + 86400, 0));
    assert(!flat::forecastHourPassed(nullptr, 9, midnight + 86400, 0));
    assert(!flat::forecastHourPassed("2026-12-1", 9, midnight + 86400, 0));
    assert(!flat::forecastHourPassed("13.12.2026", 9, midnight + 86400, 0));
    assert(!flat::forecastHourPassed(day, 9, midnight + 86400, INT32_MIN));
    assert(!flat::forecastHourPassed(day, 9, midnight + 86400, 50401));
    assert(!flat::forecastHourPassed(day, 24, midnight + 86400, 0));
    assert(!flat::forecastHourPassed(day, -1, midnight + 86400, 0));
    return 0;
  }
  assert(argc == 3);
  std::ifstream input(argv[1]);
  std::string json((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
  flat::Forecast result;
  flat::SiteForecastTimeline timeline;
  char error[128] = {};
  const std::string mode = argv[2];
  if (mode == "sunset_live") {
    flat::SunsetForecast sunsets;
    const bool ok = flat::parseSunsets(&json[0], json.size(), time(nullptr), sunsets,
                                       error, sizeof(error));
    if (!ok) std::fprintf(stderr, "%s\n", error);
    assert(ok && sunsets.times[0]);
    return 0;
  }
  const int64_t now = mode == "live" || mode == "site_live" ? time(nullptr) : 1700000000;
  const bool site = mode.compare(0, 5, "site_") == 0;
  const int elevation = mode == "site_unknown" ? INT16_MIN :
      mode == "site_live" ? 520 :
      mode == "site_profile_high" ? 2500 : mode == "site_profile_ground500" ? 500 :
      mode == "site_profile_ground550" ? 550 : 700;
  const bool ok = flat::parseForecast(&json[0], json.size(), now, result, error, sizeof(error),
                                      elevation, site, &timeline);
  if (!ok) std::fprintf(stderr, "%s\n", error);
  if (mode == "invalid" || mode == "site_invalid") {
    assert(!ok && error[0] && !result.available);
    return 0;
  }
  assert(ok && result.available && result.days[0].date[0]);
  if (mode == "daytime") {
    const auto& day = result.days[0];
    assert(day.expectedHours == 12 && day.d2Hours == 12);
    assert(day.low == -2 && day.high == 9 && day.rain == 14);
    assert(day.wind == 17 && day.gust == 27 && day.code == 2);
    for (const auto& shown : result.days) assert(shown.expectedHours == 12);
    assert(day.winds[0].direction == 135);
    return 0;
  }
  if (mode == "site_live") {
    assert(timeline.available);
    for (const auto& day : timeline.days) {
      int codes = 0, nights = 0;
      std::printf("%s site weather codes 09-20 h:", day.date);
      for (const auto& hour : day.hours) {
        std::printf(" %d%s", hour.weatherCode, hour.night ? "n" : "");
        codes += hour.weatherCode >= 0;
        nights += hour.night;
      }
      std::printf("\n");
      assert(codes > 0);
      assert(nights < flat::SITE_FORECAST_HOURS && !day.hours[3].night);  // noon is daylight
    }
    return 0;
  }
  if (site) {
    if (mode.compare(0, 12, "site_profile") == 0) {
      assert(timeline.available && !strcmp(timeline.days[0].date, result.days[0].date));
      assert(!timeline.days[0].hours[3].wind.valid);
      assert(timeline.days[0].hours[0].wind.valid);
      assert(timeline.days[0].hours[0].wind.speed == 10);  // actual 10 m wind, not height interpolation
      assert(timeline.days[0].hours[0].source == flat::ForecastSource::IconD2);
      assert(timeline.days[1].hours[3].source == flat::ForecastSource::IconEU);
      // Hourly launch-site wind: exactly the values of the daily limit
      // check at 09, 12 and 18 h; missing stays missing.
      const int slotHours[] = {0, 3, 9};
      for (int d = 0; d < 3; ++d) {
        for (int slot = 0; slot < 3; ++slot) {
          const auto& daily = result.days[d].winds[slot];
          const auto& hourly = timeline.days[d].hours[slotHours[slot]].launch;
          assert(hourly.valid == daily.valid);
          if (!daily.valid) continue;
          assert(hourly.speed == daily.speed && hourly.gust == daily.gust &&
                 hourly.direction == daily.direction);
        }
        for (const auto& hour : timeline.days[d].hours)
          if (hour.launch.valid) assert(hour.launch.gust >= 0 && hour.launch.speed >= 0);
      }
      assert(!timeline.days[0].hours[3].launch.valid);  // 12 h: no wind delivered
      assert(timeline.days[0].hours[0].launch.valid);
      const auto& day = timeline.days[0];
      // Weather symbol data per hour: D2 first, EU only where D2 has no valid code.
      assert(day.hours[0].weatherCode == 61 && !day.hours[0].night);
      assert(day.hours[1].weatherCode == 3);    // 10 h: D2 missing, ICON-EU code
      assert(day.hours[2].weatherCode == -1);   // 11 h: unknown code and no EU value
      assert(day.hours[3].weatherCode == 2);    // 12 h: code kept although the wind is missing
      assert(!day.hours[7].night && day.hours[8].night && day.hours[11].night);
      assert(timeline.days[1].hours[0].weatherCode == 2 && !timeline.days[1].hours[0].night);
      assert(timeline.days[1].hours[8].night);  // 17 h: D2 flag missing, ICON-EU reports night
      assert(timeline.days[2].hours[0].weatherCode == 2);  // beyond D2: ICON-EU
      assert(!day.hours[0].profile[0].valid);  // 500 m is below the launch site
      if (mode == "site_profile_high") {
        for (const auto& hour : day.hours)
          for (const auto& level : hour.profile) assert(!level.valid);
      } else {
        assert(day.hours[0].profile[1].valid && day.hours[0].profile[1].speed == 20);
        assert(day.hours[0].profile[2].valid && day.hours[0].profile[2].speed == 30);
        assert(day.hours[0].profile[3].valid == (mode != "site_profile_missing"));
        if (day.hours[0].profile[3].valid) {
          assert(day.hours[0].profile[3].speed == 40);  // 2000 m ASL, not site + 2000
          assert(day.hours[0].profileSource[3] == (mode == "site_profile_eu" ?
              flat::ForecastSource::IconEU : flat::ForecastSource::IconD2));
        }
      }
      return 0;
    }
    const auto& wind = result.days[0].winds[0];
    for (const auto& day : timeline.days)
      for (const auto& hour : day.hours) {
        assert(hour.weatherCode == 2 || mode == "site_models");
        assert(!hour.night);  // no day/night series delivered: never guessed
      }
    // Every hour: the limit check's values are the delivered 10 m values.
    for (const auto& day : timeline.days)
      for (const auto& hour : day.hours) {
        // Until a model column supplies the wind at launch height, the
        // ground wind stands in and says so - also without a launch height.
        assert(hour.launch.valid == hour.wind.valid);
        if (!hour.launch.valid) continue;
        assert(hour.launchBasis == flat::LaunchBasis::Ground && !hour.launchOld);
        assert(hour.launch.speed == hour.wind.speed && hour.launch.gust == hour.wind.gust &&
               hour.launch.direction == hour.wind.direction);
      }
    const auto& first = timeline.days[0].hours[0];
    if (mode == "site_unknown") {
      // No stored launch height: the ground wind, marked as such.
      assert(wind.valid && wind.speed == 14 && first.wind.valid && first.wind.speed == 14);
      assert(first.launchBasis == flat::LaunchBasis::Ground);
    } else if (mode == "site_ground") {
      // Not the 50 km/h of the pressure levels around the launch height.
      assert(wind.valid && wind.speed == 14 && wind.direction == 135 && wind.gust == 20);
      assert(first.source == flat::ForecastSource::IconD2);
      const auto& later = result.days[2].winds[0];  // beyond ICON-D2
      assert(later.valid && later.speed == 10 && later.direction == 270 && later.gust == 20);
      assert(timeline.days[2].hours[0].source == flat::ForecastSource::IconEU);
    } else if (mode == "site_raw_gust") {
      // A gust below the wind stays as delivered; the day's 40 km/h hour
      // replaces nothing.
      assert(wind.valid && wind.speed == 30 && wind.gust == 12);
      assert(first.launch.speed == 30 && first.launch.gust == 12);
      assert(timeline.days[0].hours[6].launch.speed == 40 &&
             timeline.days[0].hours[6].launch.gust == 20);
      assert(result.days[0].winds[1].speed == 14 && result.days[0].winds[1].gust == 20);
    } else if (mode == "site_models") {
      // 09 h: ICON-D2 without gust, so all three values are ICON-EU's.
      assert(wind.valid && wind.speed == 7 && wind.direction == 270 && wind.gust == 9);
      assert(first.source == flat::ForecastSource::IconEU && first.launch.gust == 9);
      // 12 h: neither model is complete, nothing is put together.
      assert(!result.days[0].winds[1].valid);
      assert(!timeline.days[0].hours[3].launch.valid && !timeline.days[0].hours[3].wind.valid);
      // 18 h: ICON-D2 wind is complete although its weather code is missing.
      const auto& evening = result.days[0].winds[2];
      assert(evening.valid && evening.speed == 14 && evening.direction == 270 &&
             evening.gust == 20);
      assert(timeline.days[0].hours[9].source == flat::ForecastSource::IconD2);
    } else {
      assert(false);
    }
    return 0;
  }
  if (mode == "live") {
    assert(result.days[0].d2Hours + result.days[1].d2Hours > 0);
    assert(result.days[2].euHours > 0);
    for (const auto& day : result.days) {
      assert(day.d2Hours+day.euHours > 0);
      std::printf("%s: %s (%d/%d hours)\n", day.date, flat::forecastModel(day),
                  day.d2Hours+day.euHours, day.expectedHours);
      assert(day.clouds[2].valid[0] && day.clouds[2].valid[1] && day.clouds[2].valid[2]);
      std::printf("  clouds %u/%u/%u %% (%s)\n", day.clouds[2].cover[0],
                  day.clouds[2].cover[1], day.clouds[2].cover[2],
                  flat::forecastSource(day.clouds[2].source));
    }
    return 0;
  }
  if (mode == "extras" || mode == "missing_cloud" || mode == "cloud_eu") {
    if (mode == "extras" || mode == "missing_cloud") {
      assert(result.days[0].clouds[0].cover[0] == 25);
      assert(result.days[0].clouds[0].cover[1] == 50);
      assert(result.days[0].clouds[0].valid[2] == (mode != "missing_cloud"));
      assert(result.days[2].clouds[0].source == flat::ForecastSource::IconEU);
    } else if (mode == "cloud_eu") {
      const auto& cloud = result.days[0].clouds[0];
      assert(cloud.source == flat::ForecastSource::IconEU);
      assert(cloud.valid[0] && cloud.valid[1] && !cloud.valid[2]);
      assert(cloud.cover[0] == 100 && cloud.cover[1] == 0);
    }
    return 0;
  }
  assert(!std::string(result.days[2].date).compare("2023-11-16"));
  // The station's own hours: its 10 m wind, direction and gust of one model
  // per hour, for launch-site hours without a wind of their own. No launch
  // wind and no height profile: a station forecast is not a site forecast.
  assert(timeline.available && !strcmp(timeline.days[0].date, result.days[0].date));
  for (int d = 0; d < 3; ++d)
    for (int h = 0; h < flat::SITE_FORECAST_HOURS; ++h) {
      const auto& hour = timeline.days[d].hours[h];
      assert(!hour.launch.valid);
      for (const auto& profile : hour.profile) assert(!profile.valid);
      if (h != 0 && h != 3 && h != 9) continue;
      const auto& daily = result.days[d].winds[h == 0 ? 0 : h == 3 ? 1 : 2];
      assert(daily.valid == hour.wind.valid);
      if (!hour.wind.valid) continue;
      assert(daily.valid && daily.speed == hour.wind.speed && daily.gust == hour.wind.gust &&
             daily.direction == hour.wind.direction);
    }
  assert(result.days[2].d2Hours == 0 && result.days[2].euHours == 12);
  assert(result.days[2].rain == 24 && result.days[2].low == 22);
  for (const auto& wind : result.days[2].winds)
    assert(wind.valid && wind.direction == 270 && wind.speed == 10 && wind.gust == 20);
  if (mode == "periods") {
    assert(result.days[0].weatherCodes[0] == 45);
    assert(result.days[0].weatherCodes[1] == 0);
    assert(result.days[0].weatherCodes[2] == 3);
    assert(result.days[0].code == 45);
  } else if (mode == "missing_period") {
    assert(result.days[0].weatherCodes[0] == 2);
    assert(result.days[0].weatherCodes[1] == -1 && !result.days[0].winds[1].valid);
    assert(result.days[0].weatherCodes[2] == 2);
  } else if (mode == "mixed") {
    assert(result.days[0].weatherCodes[0] == 2);
    assert(result.days[0].weatherCodes[1] == 95);
    assert(result.days[0].weatherCodes[2] == 2);
  } else {
    for (int code : result.days[0].weatherCodes) assert(code == 2);
  }
  for (int code : result.days[2].weatherCodes) assert(code == 2);
  if (mode == "wind") {
    assert(result.days[0].winds[0].direction == 0);
    assert(result.days[0].winds[1].direction == 270 && result.days[0].winds[1].speed == 35);
    assert(result.days[0].winds[1].gust == 50);
    assert(result.days[0].winds[2].direction == 359);
    assert(std::string(flat::forecastWindDirection(result.days[0].winds[2].direction)) == "N");
  } else if (mode == "missing_wind") {
    assert(!result.days[0].winds[0].valid);
    assert(result.days[0].winds[1].valid && result.days[0].winds[2].valid);
  } else {
    assert(result.days[0].winds[0].valid && result.days[0].winds[0].direction == 135);
    assert(result.days[0].winds[2].valid && result.days[0].winds[2].direction == 270);
  }
  if (mode == "mixed" || mode == "wind") {
    assert(result.days[0].d2Hours == 11 && result.days[0].euHours == 1);
    assert(result.days[0].rain == 13);
    if (mode == "mixed") assert(result.days[0].code == 95);
    assert(std::string(flat::forecastModel(result.days[0])) == "ICON-D2 + ICON-EU");
  } else if (mode == "partial" || mode == "missing_period") {
    assert(result.days[0].d2Hours == 11 && result.days[0].euHours == 0);
    assert(result.days[0].expectedHours == 12 && result.days[0].rain == 11);
    assert(result.days[0].low == 5);
  } else {
    assert(result.days[0].d2Hours == 12 && !result.days[0].euHours);
    assert(result.days[1].d2Hours == 12 && result.days[0].rain == 12);
    assert(result.days[0].low == 5 && result.days[1].high == 6);
  }
  flat::rollForecast(result, now+86400);
  assert(std::string(result.days[0].date) == "2023-11-15");
  assert(std::string(result.days[2].date) == "2023-11-17");
  assert(result.days[2].code == -1 && !result.days[2].euHours);
  assert(result.stale);
  assert(!result.days[2].winds[0].valid);
  assert(result.days[2].weatherCodes[0] == -1);
  assert(!result.days[2].clouds[0].valid[0]);
  assert(!flat::showForecast(1, 0, 3));
  assert(!flat::showForecast(1, 1, 3));
  assert(flat::showForecast(0, 0, 0));
  assert(!flat::showForecast(0, 1, 0));
  assert(flat::showForecast(0, 1, 3));
  assert(!flat::showForecast(0, 1, 6));
}
