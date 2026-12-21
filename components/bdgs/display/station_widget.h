#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>

namespace flat {

struct StationMeasurement {
  int64_t timestamp = 0;
  float speed = 0, gust = 0, direction = 0;
  bool hasDirection = false;
  char name[64] = {};
};

struct StationHistory {
  StationMeasurement samples[7];
  unsigned count = 0;
  void add(const StationMeasurement& sample);
};

bool parseStationMeasurement(unsigned provider, uint32_t station, const char* json,
                             int64_t now, StationMeasurement& out, char* error, size_t size);
std::string stationWidgetSvg(unsigned provider, uint32_t station, const StationHistory& history);

}  // namespace flat
