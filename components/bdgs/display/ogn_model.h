#pragma once

#include <stddef.h>
#include <stdint.h>

namespace flat {
constexpr int OGN_FAVORITES = 15;
constexpr uint32_t OGN_TTL_SECONDS = 180;
constexpr size_t OGN_LINE_LIMIT = 512;
constexpr const char* OGN_HOST = "aprs.glidernet.org";
constexpr uint16_t OGN_PORT = 14580;

struct OgnFavorite {
  bool enabled = false;
  char callsign[10] = {};
};

enum class OgnFlightState : uint8_t { Unknown, Ground, Flying };
struct OgnPosition {
  double lat = 0, lon = 0;
  float altitude = 0;
  int64_t timestamp = 0;
  bool available = false, hasAltitude = false;
  OgnFlightState state = OgnFlightState::Unknown;
};
enum class OgnParseResult { Invalid, Position, Hidden };

bool validOgnCallsign(const char* text);
bool ognLogin(const OgnFavorite* favorites, char* output, size_t capacity);
bool ognFresh(const OgnPosition& position, int64_t now);
OgnParseResult parseOgnPosition(const char* line, int64_t now, OgnPosition& position);
}
