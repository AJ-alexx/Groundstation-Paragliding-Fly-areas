#include "ogn_model.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace flat {
static int decimal(const char* text, size_t count) {
  int value = 0;
  for (size_t i = 0; i < count; ++i) {
    if (text[i] < '0' || text[i] > '9') return -1;
    value = value*10+text[i]-'0';
  }
  return value;
}

static int hex(char c) {
  if (c >= '0' && c <= '9') return c-'0';
  if (c >= 'A' && c <= 'F') return c-'A'+10;
  if (c >= 'a' && c <= 'f') return c-'a'+10;
  return -1;
}

bool validOgnCallsign(const char* text) {
  if (strlen(text) != 9 ||
      (strncmp(text, "FLR", 3) && strncmp(text, "ICA", 3) &&
       strncmp(text, "FNT", 3) && strncmp(text, "OGN", 3))) return false;
  for (int i = 3; i < 9; ++i)
    if (!((text[i] >= '0' && text[i] <= '9') || (text[i] >= 'A' && text[i] <= 'F')))
      return false;
  return true;
}

bool ognLogin(const OgnFavorite* favorites, char* output, size_t capacity) {
  int length = snprintf(output, capacity, "user N0CALL pass -1 vers xiaoBreezeGSflat 1 filter b");
  if (length < 0 || size_t(length) >= capacity) return false;
  size_t used = length;
  int count = 0;
  for (int i = 0; i < OGN_FAVORITES; ++i) {
    if (!favorites[i].enabled) continue;
    if (!validOgnCallsign(favorites[i].callsign)) return false;
    length = snprintf(output+used, capacity-used, "/%s", favorites[i].callsign);
    if (length < 0 || size_t(length) >= capacity-used) return false;
    used += length;
    ++count;
  }
  if (!count || capacity-used < 3) return false;
  memcpy(output+used, "\r\n", 3);
  return true;
}

bool ognFresh(const OgnPosition& position, int64_t now) {
  return position.available && now > 1700000000 && position.timestamp <= now+30 &&
      now-position.timestamp < OGN_TTL_SECONDS;
}

OgnParseResult parseOgnPosition(const char* line, int64_t now, OgnPosition& position) {
  if (now <= 1700000000 || strlen(line) > OGN_LINE_LIMIT) return OgnParseResult::Invalid;
  const char* sourceEnd = strchr(line, '>');
  if (!sourceEnd || sourceEnd-line != 9) return OgnParseResult::Invalid;
  char callsign[10];
  memcpy(callsign, line, 9);
  callsign[9] = '\0';
  if (!validOgnCallsign(callsign) || strstr(line, "OGNDELAY"))
    return OgnParseResult::Invalid;
  const char* body = strchr(line, ':');
  if (!body || strlen(body+1) < 27 || body[1] != '/' || body[8] != 'h')
    return OgnParseResult::Invalid;
  ++body;
  if (strstr(body, "dly")) return OgnParseResult::Invalid;
  const char* id = strstr(body, " id");
  if (!id || strlen(id+3) < 8 || hex(id[3]) < 0 || hex(id[4]) < 0)
    return OgnParseResult::Invalid;
  for (int i = 5; i < 11; ++i)
    if (hex(id[i]) < 0 || hex(id[i]) != hex(callsign[i-2]))
      return OgnParseResult::Invalid;
  if (id[11] && id[11] != ' ' && id[11] != '\r' && id[11] != '\n')
    return OgnParseResult::Invalid;
  const int flags = hex(id[3])*16+hex(id[4]);
  if (flags & 0xC0) return OgnParseResult::Hidden;
  const int hour = decimal(body+1, 2), minute = decimal(body+3, 2), second = decimal(body+5, 2);
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59)
    return OgnParseResult::Invalid;
  int64_t timestamp = now-now%86400+hour*3600+minute*60+second;
  if (timestamp > now+30) timestamp -= 86400;
  OgnPosition next;
  next.timestamp = timestamp;
  next.available = true;
  if (!ognFresh(next, now)) return OgnParseResult::Invalid;
  const int latDeg = decimal(body+8, 2), latMin = decimal(body+10, 2);
  const int latFraction = decimal(body+13, 2);
  const int lonDeg = decimal(body+17, 3), lonMin = decimal(body+20, 2);
  const int lonFraction = decimal(body+23, 2);
  if (body[12] != '.' || body[22] != '.' ||
      latDeg < 0 || latDeg > 90 || latMin < 0 || latMin > 59 || latFraction < 0 ||
      lonDeg < 0 || lonDeg > 180 || lonMin < 0 || lonMin > 59 || lonFraction < 0 ||
      (body[15] != 'N' && body[15] != 'S') || (body[25] != 'E' && body[25] != 'W'))
    return OgnParseResult::Invalid;
  next.lat = latDeg+(latMin+latFraction/100.0)/60;
  next.lon = lonDeg+(lonMin+lonFraction/100.0)/60;
  if (next.lat > 90 || next.lon > 180) return OgnParseResult::Invalid;
  if (body[15] == 'S') next.lat = -next.lat;
  if (body[25] == 'W') next.lon = -next.lon;
  const char* altitude = strstr(body, "/A=");
  if (altitude) {
    if (strlen(altitude+3) < 6) return OgnParseResult::Invalid;
    const bool negative = altitude[3] == '-';
    const int feet = decimal(altitude+3+(negative ? 1 : 0), negative ? 5 : 6);
    if (feet < 0) return OgnParseResult::Invalid;
    next.altitude = feet*(negative ? -0.3048f : 0.3048f);
    if (next.altitude < -2000 || next.altitude > 60000) return OgnParseResult::Invalid;
    next.hasAltitude = true;
  }
  const char* ground = strstr(body, " FNT7");
  if (ground && hex(ground[5]) >= 0 &&
      (!ground[6] || ground[6] == ' ' || ground[6] == '\r' || ground[6] == '\n'))
    next.state = OgnFlightState::Ground;
  else if (((flags >> 2) & 15) == 15)
    next.state = OgnFlightState::Ground;
  // A glider symbol, speed or climb rate alone does not establish airborne state.
  position = next;
  return OgnParseResult::Position;
}
}
