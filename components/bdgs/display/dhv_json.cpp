#include "dhv_json.h"

#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

// Answer as read by the official web component @dhvde/widgets 1.1.4:
//   {"success":true,"data":[{IDFlight, FlightStartTime, FirstName, LastName,
//    ClubName, BestTaskDistance (metres), BestTaskPoints, FlightDuration
//    (seconds), TakeoffWaypointName, TakeoffLocation, ...}]}
// FlightDate is the sort key of its request. FlightEndTime and meta.totalCount
// are used the way public clients of the same service do. Numbers arrive as
// JSON strings. Nothing here was confirmed against the live service.

namespace flat {
namespace {

#ifdef ESP_PLATFORM
// Flight lists are large: PSRAM only, without a fallback into internal RAM.
class PsramAllocator final : public ArduinoJson::Allocator {
 public:
  void* allocate(size_t size) override {
    return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  }
  void deallocate(void* pointer) override { heap_caps_free(pointer); }
  void* reallocate(void* pointer, size_t size) override {
    if (!size) { heap_caps_free(pointer); return nullptr; }
    void* next = heap_caps_realloc(pointer, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    // ArduinoJson takes for granted that shrinking cannot fail: keep the block then.
    return next || !pointer || size > heap_caps_get_allocated_size(pointer) ? next : pointer;
  }
};
#endif

bool digits(const char* text, int count) {
  for (int i = 0; i < count; ++i)
    if (text[i] < '0' || text[i] > '9') return false;
  return true;
}

bool validDate(const char* text) {
  if (strlen(text) < 10 || !digits(text, 4) || text[4] != '-' || !digits(text+5, 2) ||
      text[7] != '-' || !digits(text+8, 2)) return false;
  const int month = (text[5]-'0')*10+text[6]-'0', day = (text[8]-'0')*10+text[9]-'0';
  return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

// "YYYY-MM-DD HH:MM[:SS]" -> "HH:MM", exactly as delivered: no time zone is applied.
void clockText(const char* text, char* output) {
  output[0] = '\0';
  if (strlen(text) < 16 || !validDate(text) || (text[10] != ' ' && text[10] != 'T') ||
      !digits(text+11, 2) || text[13] != ':' || !digits(text+14, 2)) return;
  if ((text[11]-'0')*10+text[12]-'0' > 23 || text[14] > '5') return;
  memcpy(output, text+11, 5);
  output[5] = '\0';
}

void copyText(char* output, size_t capacity, const char* text) {
  size_t used = 0;
  while (*text == ' ') ++text;
  for (; *text && used+1 < capacity; ++text) {
    const unsigned char c = static_cast<unsigned char>(*text);
    output[used++] = c < 32 || c == 127 ? ' ' : *text;
  }
  // Never end inside a UTF-8 sequence.
  if ((static_cast<unsigned char>(*text) & 0xC0) == 0x80) {
    while (used && (static_cast<unsigned char>(output[used-1]) & 0xC0) == 0x80) --used;
    if (used) --used;
  }
  while (used && output[used-1] == ' ') --used;
  output[used] = '\0';
}

const char* textOf(JsonVariantConst value) {
  return value.is<const char*>() ? value.as<const char*>() : "";
}

bool numberOf(JsonVariantConst value, double& output) {
  if (value.is<const char*>()) {
    const char* text = value.as<const char*>();
    char* end = nullptr;
    output = strtod(text, &end);
    return end != text && !*end && isfinite(output);
  }
  if (!value.is<double>()) return false;
  output = value.as<double>();
  return isfinite(output);
}

}  // namespace

bool dhvParse(const char* json, size_t length, DhvClub& club, DhvBatch& batch,
              char* error, size_t errorSize, bool general) {
  batch = DhvBatch();
  const auto fail = [&](const char* message) {
    snprintf(error, errorSize, "%s", message);
    return false;
  };
#ifdef ESP_PLATFORM
  PsramAllocator allocator;
  JsonDocument filter(&allocator), doc(&allocator);
#else
  JsonDocument filter, doc;
#endif
  filter["success"] = true;
  filter["message"] = true;
  filter["meta"]["totalCount"] = true;
  JsonObject wanted = filter["data"].add<JsonObject>();
  for (const char* key : {"IDFlight", "FlightDate", "FlightStartTime", "FlightEndTime",
                          "FlightDuration", "FirstName", "LastName", "ClubName",
                          "TakeoffWaypointName", "TakeoffLocation", "BestTaskPoints",
                          "BestTaskDistance"})
    wanted[key] = true;
  if (filter.overflowed()) return fail("DHV-XC: kein PSRAM fuer die Auswertung");
  const DeserializationError status =
      deserializeJson(doc, json, length, DeserializationOption::Filter(filter));
  if (status == DeserializationError::NoMemory)
    return fail("DHV-XC: kein PSRAM fuer die Auswertung");
  // With a filter, text that is no JSON at all is skipped without an error.
  if (status || !doc.is<JsonObjectConst>()) return fail("DHV-XC: Antwort ist kein gueltiges JSON");
  if (!doc["success"].is<bool>() || !doc["success"].as<bool>()) {
    char message[64];
    copyText(message, sizeof(message), textOf(doc["message"]));
    snprintf(error, errorSize, "DHV-XC meldet Fehler%s%s", message[0] ? ": " : "", message);
    return false;
  }
  if (!doc["data"].is<JsonArrayConst>()) return fail("DHV-XC: Antwort ohne Flugliste");
  double total = 0;
  if (numberOf(doc["meta"]["totalCount"], total) && total >= 0 && total < 1e12)
    batch.total = int64_t(total);
  for (JsonVariantConst item : doc["data"].as<JsonArrayConst>()) {
    ++batch.received;
    DhvFlight flight;
    double number = 0;
    if (!numberOf(item["IDFlight"], number) || number < 1 || number > 4294967295.0 ||
        number != floor(number))
      return fail("DHV-XC: Flug ohne gueltige Nummer");
    flight.id = uint32_t(number);
    const char* started = textOf(item["FlightStartTime"]);
    const char* date = textOf(item["FlightDate"]);
    if (!validDate(date)) date = started;
    if (!validDate(date)) return fail("DHV-XC: Flug ohne gueltiges Datum");
    memcpy(flight.date, date, 10);
    clockText(started, flight.start);
    clockText(textOf(item["FlightEndTime"]), flight.landing);
    // Every flight names its club. A list naming several clubs is not the list
    // of one club, e.g. because the service ignored the club filter.
    char name[sizeof(club.name)];
    copyText(name, sizeof(name), textOf(item["ClubName"]));
    if (!general) {
      if (!club.count && batch.received == 1) memcpy(club.name, name, sizeof(name));
      else if (strcmp(club.name, name))
        return fail("DHV-XC: Liste nennt mehrere Vereine - Vereins-ID pruefen");
    }
    if (club.count && strcmp(flight.date, club.flights[club.count-1].date) > 0)
      return fail("DHV-XC: Liste nicht nach Datum sortiert");
    bool known = false;
    for (int i = 0; i < club.count; ++i) known = known || club.flights[i].id == flight.id;
    if (known || club.count == DHV_FETCH_LIMIT) continue;
    char first[41], last[41], pilot[84];
    copyText(first, sizeof(first), textOf(item["FirstName"]));
    copyText(last, sizeof(last), textOf(item["LastName"]));
    snprintf(pilot, sizeof(pilot), "%s%s%s", first, first[0] && last[0] ? " " : "", last);
    copyText(flight.pilot, sizeof(flight.pilot), pilot);
    const char* place = textOf(item["TakeoffWaypointName"]);
    copyText(flight.place, sizeof(flight.place),
             *place ? place : textOf(item["TakeoffLocation"]));
    if (numberOf(item["BestTaskPoints"], number) && number >= 0 && number < 100000) {
      flight.points = float(number);
      flight.hasPoints = true;
    }
    if (numberOf(item["BestTaskDistance"], number) && number >= 0 && number < 1e7) {
      flight.km = float(number/1000);
      flight.hasKm = true;
    }
    if (numberOf(item["FlightDuration"], number) && number >= 0 && number < 172800) {
      flight.duration = uint32_t(number);
      flight.hasDuration = true;
    }
    if (club.count) {
      const DhvFlight& previous = club.flights[club.count-1];
      if (!strcmp(flight.date, previous.date) && flight.hasPoints &&
          (!previous.hasPoints || flight.points > previous.points)) club.unsorted = true;
    }
    club.flights[club.count++] = flight;
  }
  return true;
}

}  // namespace flat
