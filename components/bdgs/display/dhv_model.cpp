#include "dhv_model.h"

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace flat {
namespace {

bool digits(const char* text, size_t count) {
  for (size_t i = 0; i < count; ++i)
    if (text[i] < '0' || text[i] > '9') return false;
  return true;
}

bool before(const DhvFlight& a, const DhvFlight& b) {
  const int date = strcmp(a.date, b.date);
  if (date) return date > 0;
  if (a.hasPoints != b.hasPoints) return a.hasPoints;
  if (a.hasPoints && a.points != b.points) return a.points > b.points;
  const int start = strcmp(a.start, b.start);
  return start ? start < 0 : a.id < b.id;
}

}  // namespace

bool dhvClubId(const char* text, char* output, size_t capacity) {
  if (capacity) output[0] = '\0';
  const size_t length = strlen(text);
  if (!length) return true;
  // The widget reads the attribute with parseInt(): a sign is passed on unchanged.
  const char* value = text[0] == '-' ? text+1 : text;
  const size_t count = strlen(value);
  if (length >= capacity || !count || count > 9 || value[0] == '0' || !digits(value, count))
    return false;
  memcpy(output, text, length+1);
  return true;
}

bool dhvUrl(const char* id, int start, char* output, size_t capacity) {
  char checked[DHV_ID_CAPACITY];
  if (!*id || !dhvClubId(id, checked, sizeof(checked)) || start < 0 ||
      start >= DHV_FETCH_LIMIT*DHV_MAX_REQUESTS) return false;
  // Host, path (including its double slash), parameter order and JSON key order
  // are what <dhv-flights club="..."> of @dhvde/widgets 1.1.4 sends.
  const int length = snprintf(output, capacity,
      "https://api.dhv.de/xc//fli/flights?navpars=%%7B%%22start%%22%%3A%d%%2C%%22sort%%22%%3A"
      "%%5B%%7B%%22field%%22%%3A%%22FlightDate%%22%%2C%%22dir%%22%%3A-1%%7D%%2C"
      "%%7B%%22field%%22%%3A%%22BestTaskPoints%%22%%2C%%22dir%%22%%3A-1%%7D%%5D%%2C"
      "%%22limit%%22%%3A%d%%7D&clubid=%s", start, DHV_FETCH_LIMIT, checked);
  return length > 0 && size_t(length) < capacity;
}

bool dhvGeneralUrl(int start, char* output, size_t capacity) {
  if (!dhvUrl("1", start, output, capacity)) return false;
  char* filter = strstr(output, "&clubid=");
  if (!filter) return false;
  *filter = '\0';
  return true;
}

int dhvNextStart(const DhvClub& club, const DhvBatch& batch, int requestedStart, int requests) {
  // Sorted by day: an older flight proves that the newest day is complete.
  const bool older = club.count &&
      strcmp(club.flights[0].date, club.flights[club.count-1].date) != 0;
  // All kept flights are of one day and there is one too many: the day has more
  // than twelve. The first twelve are its best only if they came ordered by points.
  if (club.count == DHV_FETCH_LIMIT && !older) return club.unsorted ? DHV_UNSORTED : DHV_DONE;
  // Continue behind what really arrived: a service that returns fewer flights
  // than asked for must not end the list early.
  const int next = requestedStart+batch.received;
  if (!batch.received || (batch.total >= 0 && next >= batch.total)) return DHV_DONE;
  if (older && club.count >= DHV_PAGE_FLIGHTS) return DHV_DONE;
  return requests >= DHV_MAX_REQUESTS ? DHV_ENDLESS : next;
}

void dhvFinish(DhvClub& club) {
  // Insertion sort: stable and in place for at most thirteen flights.
  for (int i = 1; i < club.count; ++i) {
    const DhvFlight flight = club.flights[i];
    int at = i;
    for (; at && before(flight, club.flights[at-1]); --at) club.flights[at] = club.flights[at-1];
    club.flights[at] = flight;
  }
  club.latest = 0;
  while (club.latest < club.count &&
         !strcmp(club.flights[club.latest].date, club.flights[0].date)) ++club.latest;
  club.truncated = club.latest > DHV_DAY_FLIGHTS;
  if (club.truncated) club.latest = DHV_DAY_FLIGHTS;
  // Older flights only fill a first page that the newest day leaves short.
  club.shown = club.latest >= DHV_PAGE_FLIGHTS ? club.latest :
      std::min<uint16_t>(club.count, DHV_PAGE_FLIGHTS);
}

bool dhvAverageSpeed(const DhvFlight& flight, float& kmh) {
  if (!flight.hasKm || !flight.hasDuration || flight.duration < 60) return false;
  kmh = flight.km*3600/flight.duration;
  return true;
}

void dhvDate(const char* iso, char* output, size_t capacity, bool year) {
  if (strlen(iso) != 10) snprintf(output, capacity, "%s", "n.v.");
  else if (year) snprintf(output, capacity, "%.2s.%.2s.%.4s", iso+8, iso+5, iso);
  else snprintf(output, capacity, "%.2s.%.2s.", iso+8, iso+5);
}

void dhvDuration(uint32_t seconds, char* output, size_t capacity) {
  snprintf(output, capacity, "%lu:%02lu h", static_cast<unsigned long>(seconds/3600),
           static_cast<unsigned long>(seconds/60%60));
}

bool dhvHasFlightOn(const DhvClub& club, const char* date) {
  if (!date || !date[0]) return false;
  for (int i = 0; i < club.count && i < DHV_FETCH_LIMIT; ++i)
    if (!strcmp(club.flights[i].date, date)) return true;
  return false;
}

}  // namespace flat
