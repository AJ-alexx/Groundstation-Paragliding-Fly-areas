#include "station_widget.h"

#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace flat {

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

std::string stationWidgetSvg(unsigned provider, uint32_t station, const StationMeasurement& latest) {
  char line[512];
  std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"330\" height=\"168\""
                    " viewBox=\"0 0 330 168\"><style>text{font-family:sans-serif;fill:#000}</style>"
                    "<rect x=\"0\" y=\"0\" width=\"330\" height=\"168\" fill=\"#fff\"/>";
  snprintf(line, sizeof(line), "<text x=\"10\" y=\"20\" font-size=\"12\" font-weight=\"bold\">%s · ",
           provider == 1 ? "HOLFUY" : "WINDBIRD");
  svg += line;
  if (*latest.name) svg += escape(latest.name);
  else {
    snprintf(line, sizeof(line), "Station %lu", static_cast<unsigned long>(station));
    svg += line;
  }
  svg += "</text>";
  const time_t stamp = static_cast<time_t>(latest.timestamp);
  struct tm local;
  localtime_r(&stamp, &local);
  snprintf(line, sizeof(line),
           "<text x=\"10\" y=\"83\" font-size=\"44\" font-weight=\"bold\">%.0f</text>"
           "<text x=\"100\" y=\"83\" font-size=\"15\">km/h</text>"
           "<text x=\"10\" y=\"116\" font-size=\"19\">Boe %.0f km/h</text>"
           "<text x=\"10\" y=\"143\" font-size=\"12\">Messung %02d:%02d</text>",
           latest.speed, latest.gust, local.tm_hour, local.tm_min);
  svg += line;
  if (latest.hasDirection) {
    const float angle = latest.direction * 0.01745329252f;
    const float dx = -sinf(angle), dy = cosf(angle);
    const float x = 265, y = 79;
    snprintf(line, sizeof(line),
             "<polygon points=\"%.1f,%.1f %.1f,%.1f %.1f,%.1f %.1f,%.1f "
             "%.1f,%.1f %.1f,%.1f %.1f,%.1f\" fill=\"#000\"/>",
             x + 27*dx, y + 27*dy,
             x + 4*dx - 15*dy, y + 4*dy + 15*dx,
             x + 4*dx - 6*dy, y + 4*dy + 6*dx,
             x - 25*dx - 6*dy, y - 25*dy + 6*dx,
             x - 25*dx + 6*dy, y - 25*dy - 6*dx,
             x + 4*dx + 6*dy, y + 4*dy - 6*dx,
             x + 4*dx + 15*dy, y + 4*dy - 15*dx);
    svg += line;
  }
  if (provider == 1)
    snprintf(line, sizeof(line), "<text x=\"10\" y=\"162\" font-size=\"8\">holfuy.com/en/data/%lu/</text>",
             static_cast<unsigned long>(station));
  else
    snprintf(line, sizeof(line), "<text x=\"10\" y=\"162\" font-size=\"8\">openwindmap.org</text>");
  svg += line;
  svg += "</svg>";
  return svg;
}

}  // namespace flat
