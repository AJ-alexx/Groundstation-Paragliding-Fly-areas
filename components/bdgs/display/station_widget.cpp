#include "station_widget.h"

#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace flat {

void StationHistory::add(const StationMeasurement& sample) {
  if (count && sample.timestamp <= samples[count - 1].timestamp) return;
  if (count && sample.timestamp / 300 == samples[count - 1].timestamp / 300) {
    samples[count - 1] = sample;
    return;
  }
  while (count && (sample.timestamp - samples[0].timestamp > 1800 || count == 7)) {
    for (unsigned i = 1; i < count; ++i) samples[i - 1] = samples[i];
    --count;
  }
  samples[count++] = sample;
}

static int64_t timestamp(const char* text) {
  if (!text) return 0;
  int year, month, day, hour, minute, second, consumed = 0;
  if (sscanf(text, "%d-%d-%dT%d:%d:%d%n", &year, &month, &day,
             &hour, &minute, &second, &consumed) != 6 ||
      year < 1970 || year > 2100 || month < 1 || month > 12 || day < 1 ||
      day > 31 || hour < 0 || hour > 23 || minute < 0 || minute > 59 ||
      second < 0 || second > 59) return 0;
  const char* tail = text + consumed;
  if (*tail == '.') {
    ++tail;
    if (*tail < '0' || *tail > '9') return 0;
    while (*tail >= '0' && *tail <= '9') ++tail;
  }
  int offset = 0;
  if (*tail == 'Z' && !tail[1]) {
    ++tail;
  } else {
    int hours = 0, minutes = 0, end = 0;
    if ((*tail != '+' && *tail != '-') ||
        sscanf(tail + 1, "%2d:%2d%n", &hours, &minutes, &end) != 2 ||
        hours < 0 || hours > 23 || minutes < 0 || minutes > 59 || tail[1 + end]) return 0;
    offset = (hours * 60 + minutes) * 60 * (*tail == '+' ? 1 : -1);
    tail += 1 + end;
  }
  if (*tail) return 0;
  int y = year - (month <= 2);
  const int era = y / 400;
  const unsigned yoe = unsigned(y - era * 400);
  const unsigned shifted = unsigned(month + (month > 2 ? -3 : 9));
  const unsigned doy = (153 * shifted + 2) / 5 + unsigned(day) - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const int64_t local = int64_t(era * 146097 + int(doe) - 719468) * 86400 +
      hour * 3600 + minute * 60 + second;
  const time_t check = static_cast<time_t>(local);
  struct tm decoded;
  if (!gmtime_r(&check, &decoded) || decoded.tm_year != year - 1900 ||
      decoded.tm_mon != month - 1 || decoded.tm_mday != day) return 0;
  return local - offset;
}

bool parseStationMeasurement(unsigned provider, uint32_t station, const char* json,
                             int64_t now, StationMeasurement& out, char* error, size_t size) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) {
    snprintf(error, size, "Wetterstation: ungueltige JSON-Antwort");
    return false;
  }
  JsonVariantConst data;
  if (provider == 1) {
    if (strcmp(doc["units"]["wind"]["speed"] | "", "km/h") ||
        strcmp(doc["units"]["wind"]["direction"] | "", "degrees")) {
      snprintf(error, size, "Holfuy: unbekannte Windeinheit");
      return false;
    }
    JsonArrayConst list = doc["data"];
    if (!list.size() || list.size() > 5) {
      snprintf(error, size, "Holfuy: ungueltige Stationsantwort");
      return false;
    }
    for (JsonVariantConst entry : list) {
      if (entry["stationId"].is<uint32_t>() &&
          entry["stationId"].as<uint32_t>() == station) {
        data = entry;
        break;
      }
    }
    if (data.isNull()) {
      snprintf(error, size, "Holfuy: Station fehlt in der Antwort");
      return false;
    }
    if (data["error"].is<const char*>()) {
      snprintf(error, size, "Holfuy: %.60s", data["error"].as<const char*>());
      return false;
    }
  } else if (provider == 2) {
    data = doc["data"];
  } else {
    snprintf(error, size, "Wetterstation: ungueltiger Anbieter");
    return false;
  }
  const char* idKey = provider == 1 ? "stationId" : "id";
  JsonVariantConst id = data[idKey];
  if (!id.is<uint32_t>() || id.as<uint32_t>() != station) {
    snprintf(error, size, "Wetterstation: Stationsnummer stimmt nicht");
    return false;
  }
  JsonVariantConst values = data[provider == 1 ? "wind" : "measurements"];
  JsonVariantConst speed = values[provider == 1 ? "speed" : "wind_speed_avg"];
  JsonVariantConst gust = values[provider == 1 ? "gust" : "wind_speed_max"];
  JsonVariantConst direction = values[provider == 1 ? "direction" : "wind_heading"];
  const char* date = provider == 1 ? data["dateTime"].as<const char*>()
                                   : values["date"].as<const char*>();
  const int64_t measured = timestamp(date);
  if (!speed.is<float>() || !gust.is<float>() || !measured || measured > now + 120 ||
      !isfinite(speed.as<float>()) || speed.as<float>() < 0 || speed.as<float>() > 400 ||
      !isfinite(gust.as<float>()) || gust.as<float>() < 0 || gust.as<float>() > 500) {
    snprintf(error, size, "Wetterstation: Wind oder Messzeit fehlt/ungueltig");
    return false;
  }
  StationMeasurement result;
  result.timestamp = measured;
  result.speed = speed.as<float>();
  result.gust = gust.as<float>();
  if (direction.is<float>() && isfinite(direction.as<float>()) &&
      direction.as<float>() >= 0 && direction.as<float>() <= 360) {
    result.hasDirection = true;
    result.direction = direction.as<float>();
  }
  const char* name = provider == 1 ? data["stationName"].as<const char*>()
                                   : data["meta"]["name"].as<const char*>();
  if (name) snprintf(result.name, sizeof(result.name), "%s", name);
  out = result;
  return true;
}

static std::string escape(const char* value) {
  std::string result;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(value); *p; ++p) {
    if (*p == '&') result += "&amp;";
    else if (*p == '<') result += "&lt;";
    else if (*p == '>') result += "&gt;";
    else if (*p == '"') result += "&quot;";
    else if (*p >= 32 && *p != 127) result += char(*p);
  }
  return result;
}

std::string stationWidgetSvg(unsigned provider, uint32_t station, const StationHistory& history) {
  if (!history.count) return {};
  const StationMeasurement& latest = history.samples[history.count - 1];
  char line[512];
  std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"330\" height=\"168\""
                    " viewBox=\"0 0 330 168\"><style>text{font-family:sans-serif;fill:#000}</style>"
                    "<rect x=\"0\" y=\"0\" width=\"330\" height=\"168\" fill=\"#fff\"/>";
  snprintf(line, sizeof(line), "<text x=\"10\" y=\"17\" font-size=\"11\" font-weight=\"bold\">%s · ",
           provider == 1 ? "HOLFUY" : "WINDBIRD");
  svg += line;
  if (*latest.name) svg += escape(latest.name);
  else {
    snprintf(line, sizeof(line), "Station %lu", static_cast<unsigned long>(station));
    svg += line;
  }
  svg += "</text>";
  const time_t stamp = static_cast<time_t>(latest.timestamp);
  struct tm utc;
  gmtime_r(&stamp, &utc);
  snprintf(line, sizeof(line),
           "<text x=\"10\" y=\"48\" font-size=\"27\" font-weight=\"bold\">%.0f</text>"
           "<text x=\"64\" y=\"48\" font-size=\"12\">km/h</text>"
           "<text x=\"120\" y=\"35\" font-size=\"11\">Boe %.0f km/h</text>"
           "<text x=\"120\" y=\"51\" font-size=\"11\">Messung %02d:%02d UTC</text>",
           latest.speed, latest.gust, utc.tm_hour, utc.tm_min);
  svg += line;
  if (latest.hasDirection) {
    const float angle = latest.direction * 0.01745329252f;
    const float dx = -sinf(angle), dy = cosf(angle);
    const float x = 278, y = 37;
    snprintf(line, sizeof(line),
             "<polygon points=\"%.1f,%.1f %.1f,%.1f %.1f,%.1f %.1f,%.1f "
             "%.1f,%.1f %.1f,%.1f %.1f,%.1f\" fill=\"#000\"/>",
             x + 14*dx, y + 14*dy,
             x + 2*dx - 8*dy, y + 2*dy + 8*dx,
             x + 2*dx - 3*dy, y + 2*dy + 3*dx,
             x - 13*dx - 3*dy, y - 13*dy + 3*dx,
             x - 13*dx + 3*dy, y - 13*dy - 3*dx,
             x + 2*dx + 3*dy, y + 2*dy - 3*dx,
             x + 2*dx + 8*dy, y + 2*dy - 8*dx);
    svg += line;
  }
  if (provider == 1)
    snprintf(line, sizeof(line), "<text x=\"115\" y=\"64\" font-size=\"7\">holfuy.com/en/data/%lu/</text>",
             static_cast<unsigned long>(station));
  else
    snprintf(line, sizeof(line), "<text x=\"115\" y=\"64\" font-size=\"7\">openwindmap.org</text>");
  svg += line;
  float highest = 20;
  for (unsigned i = 0; i < history.count; ++i) {
    if (history.samples[i].gust > highest) highest = history.samples[i].gust;
    if (history.samples[i].speed > highest) highest = history.samples[i].speed;
  }
  highest = ceilf(highest / 10) * 10;
  snprintf(line, sizeof(line),
           "<text x=\"1\" y=\"72\" font-size=\"7\">%.0f</text>"
           "<text x=\"1\" y=\"103\" font-size=\"7\">%.0f</text>"
           "<text x=\"1\" y=\"132\" font-size=\"7\">0</text>"
           "<line x1=\"22\" y1=\"70\" x2=\"320\" y2=\"70\" stroke=\"#bbb\" stroke-width=\"0.5\"/>"
           "<line x1=\"22\" y1=\"101\" x2=\"320\" y2=\"101\" stroke=\"#bbb\" stroke-width=\"0.5\"/>"
           "<line x1=\"22\" y1=\"132\" x2=\"320\" y2=\"132\" stroke=\"#000\" stroke-width=\"0.5\"/>",
           highest, highest / 2);
  svg += line;
  for (unsigned i = 0; i < history.count; ++i) {
    const StationMeasurement& point = history.samples[i];
    const int64_t age = latest.timestamp - point.timestamp;
    if (age > 1800) continue;
    const int x = 302 - int(age * 270 / 1800);
    const float maxHeight = 62;
    const int gustHeight = int(point.gust / highest * maxHeight);
    const int windHeight = int(point.speed / highest * maxHeight);
    snprintf(line, sizeof(line),
             "<rect x=\"%d\" y=\"%d\" width=\"14\" height=\"%d\" fill=\"#bbb\"/>"
             "<rect x=\"%d\" y=\"%d\" width=\"14\" height=\"%d\" fill=\"#000\"/>",
             x, 132 - gustHeight, gustHeight, x, 132 - windHeight, windHeight);
    svg += line;
    if (point.hasDirection) {
      const float angle = point.direction * 0.01745329252f;
      const float dx = -sinf(angle) * 6, dy = cosf(angle) * 6;
      snprintf(line, sizeof(line),
               "<line x1=\"%.1f\" y1=\"%.1f\" x2=\"%.1f\" y2=\"%.1f\" stroke=\"#000\" stroke-width=\"1.5\"/>"
               "<polygon points=\"%.1f,%.1f %.1f,%.1f %.1f,%.1f\" fill=\"#000\"/>",
               x + 7 - dx, 145 - dy, x + 7 + dx, 145 + dy,
               x + 7 + dx, 145 + dy,
               x + 7 + dx * 0.25f - dy * 0.45f, 145 + dy * 0.25f + dx * 0.45f,
               x + 7 + dx * 0.25f + dy * 0.45f, 145 + dy * 0.25f - dx * 0.45f);
      svg += line;
    }
  }
  svg += "<text x=\"10\" y=\"164\" font-size=\"8\">-30 min</text>"
         "<text x=\"146\" y=\"164\" font-size=\"8\">-15 min</text>"
         "<text x=\"281\" y=\"164\" font-size=\"8\">letzte</text></svg>";
  return svg;
}

}  // namespace flat
