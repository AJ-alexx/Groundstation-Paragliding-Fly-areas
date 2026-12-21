#include "station_widget.h"

#include <cassert>
#include <cstring>
#include <fstream>
#include <string>

static void checkDirectionArrows() {
  const char* tips[] = {"278.0,51.0", "264.0,37.0", "278.0,23.0", "292.0,37.0"};
  for (unsigned provider = 1; provider <= 2; ++provider) {
    flat::StationHistory history;
    flat::StationMeasurement sample;
    sample.timestamp = 1735689600;
    sample.hasDirection = true;
    for (unsigned i = 0; i < 4; ++i) {
      sample.direction = float(i * 90);
      history.count = 0;
      history.add(sample);
      const std::string svg = flat::stationWidgetSvg(provider, 123, history);
      assert(svg.find(std::string("<polygon points=\"") + tips[i]) != std::string::npos);
      assert(svg.find("°") == std::string::npos);
    }
    sample.hasDirection = false;
    history.count = 0;
    history.add(sample);
    assert(flat::stationWidgetSvg(provider, 123, history).find("<polygon") == std::string::npos);
  }
}

int main(int argc, char** argv) {
  checkDirectionArrows();
  const int64_t now = 1735689600;
  const char* holfuy =
      R"({"units":{"wind":{"speed":"km/h","direction":"degrees"}},"data":[{"stationId":123,"stationName":"Test & Berg","dateTime":"2025-01-01T01:00:00+01:00","wind":{"speed":9,"gust":15,"direction":164}}]})";
  const char* windbird =
      R"({"data":{"id":456,"meta":{"name":"Test"},"measurements":{"date":"2025-01-01T00:00:00.000Z","wind_speed_avg":8,"wind_speed_max":12,"wind_heading":270}}})";
  const char* noData =
      R"({"units":{"wind":{"speed":"km/h","direction":"degrees"}},"data":[{"stationId":123,"error":"no_data"}]})";
  flat::StationMeasurement measurement;
  char error[128] = {};
  assert(flat::parseStationMeasurement(1, 123, holfuy, now, measurement, error, sizeof(error)));
  assert(measurement.timestamp == now && measurement.speed == 9 && measurement.gust == 15);
  assert(measurement.hasDirection && measurement.direction == 164);
  flat::StationHistory history;
  for (int i = 0; i < 9; ++i) {
    measurement.timestamp = now + i * 300;
    history.add(measurement);
  }
  assert(history.count == 7 && history.samples[0].timestamp == now + 600);
  history.add(measurement);
  assert(history.count == 7);
  measurement.timestamp += 60;
  history.add(measurement);
  assert(history.count == 7 && history.samples[6].timestamp == now + 2460);
  const std::string svg = flat::stationWidgetSvg(1, 123, history);
  assert(svg.find("Test &amp; Berg") != std::string::npos);
  assert(svg.find("<polygon") != std::string::npos && svg.find("-30 min") != std::string::npos);
  if (argc > 1) {
    std::ofstream output(argv[1]);
    output << svg;
    assert(output);
  }
  assert(!flat::parseStationMeasurement(1, 123, noData, now, measurement, error, sizeof(error)));
  assert(strstr(error, "no_data"));
  assert(!flat::parseStationMeasurement(1, 321, holfuy, now, measurement, error, sizeof(error)));
  assert(flat::parseStationMeasurement(2, 456, windbird, now, measurement, error, sizeof(error)));
  assert(measurement.timestamp == now && measurement.speed == 8 && measurement.direction == 270);
  assert(!flat::parseStationMeasurement(2, 456, windbird, now - 121, measurement, error, sizeof(error)));
  assert(!flat::parseStationMeasurement(2, 456, "{}", now, measurement, error, sizeof(error)));
  const char* badDate =
      R"({"data":{"id":456,"measurements":{"date":"2025-02-31T00:00:00Z","wind_speed_avg":8,"wind_speed_max":12}}})";
  assert(!flat::parseStationMeasurement(2, 456, badDate, now, measurement, error, sizeof(error)));
  const char* batch =
      R"({"units":{"wind":{"speed":"km/h","direction":"degrees"}},"data":[{"stationId":3,"error":"no_data"},{"stationId":123,"dateTime":"2025-01-01T00:00:00Z","wind":{"speed":5,"gust":9}}]})";
  assert(flat::parseStationMeasurement(1, 123, batch, now, measurement, error, sizeof(error)));
  assert(!measurement.hasDirection && measurement.speed == 5);
  assert(!flat::parseStationMeasurement(1, 4, batch, now, measurement, error, sizeof(error)));
}
