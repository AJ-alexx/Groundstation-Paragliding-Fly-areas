#pragma once

#include <stddef.h>
#include <stdint.h>

// Club flight lists of the DHV-XC. The request and the meaning of the fields
// follow the official web component @dhvde/widgets 1.1.4; see docs/dhv-xc.md.

namespace flat {

constexpr int DHV_CLUBS = 2;
constexpr int DHV_GENERAL = DHV_CLUBS;
constexpr int DHV_LISTS = DHV_CLUBS + 1;
constexpr int DHV_PAGE_FLIGHTS = 6;
// At most twelve flights of a club's newest flying day are shown: two pages.
constexpr int DHV_DAY_FLIGHTS = 12;
// One flight more is asked for and kept; it tells whether the day had more.
constexpr int DHV_FETCH_LIMIT = DHV_DAY_FLIGHTS+1;
constexpr int DHV_MAX_REQUESTS = 16;   // per refresh, for a service that returns less than asked
constexpr size_t DHV_BODY_LIMIT = 131072;
constexpr size_t DHV_URL_CAPACITY = 320;
constexpr uint32_t DHV_REFRESH_MS = 1800000, DHV_RETRY_MS = 300000, DHV_BUSY_MS = 15000;
constexpr uint32_t DHV_REFRESH_BUDGET_MS = 120000;

constexpr size_t DHV_ID_CAPACITY = 12;

struct DhvClubConfig {
  // Club ID as in the club attribute of the official widget, sent as clubid.
  // Empty = not configured. Kept as text: it is passed on unchanged.
  char id[DHV_ID_CAPACITY] = {};
  char label[49] = {};  // own display name only; it never selects a club
};

struct DhvConfig {
  uint32_t version = 1;
  DhvClubConfig clubs[DHV_CLUBS];
};

struct DhvFlight {
  uint32_t id = 0;
  char date[11] = {};                   // FlightDate, YYYY-MM-DD
  char start[6] = {}, landing[6] = {};  // HH:MM as delivered; empty = not delivered
  char pilot[41] = {}, place[41] = {};
  float points = 0, km = 0;             // BestTaskPoints, BestTaskDistance/1000
  uint32_t duration = 0;                // FlightDuration, seconds
  bool hasPoints = false, hasKm = false, hasDuration = false;
};

struct DhvClub {
  char name[65] = {};      // ClubName as delivered; empty = the service named no club
  uint16_t count = 0;      // loaded flights
  uint16_t latest = 0;     // of these on the newest flying day, at most DHV_DAY_FLIGHTS
  uint16_t shown = 0;      // newest day, topped up to one page with older flights
  bool truncated = false;  // the newest day has more flights: the best twelve are shown
  bool unsorted = false;   // flights of one day did not arrive with most points first
  DhvFlight flights[DHV_FETCH_LIMIT];
};

struct DhvBatch {
  int received = 0;
  int64_t total = -1;  // meta.totalCount, -1 = not delivered
};

// What the panel shows for one configured club. data stays in PSRAM and is only
// set and valid between dhvLock() and dhvUnlock().
struct DhvClubView {
  const DhvClub* data = nullptr;
  bool loading = false;
  int64_t fetched = 0;  // Unix time of data, 0 = none yet
  const char* id = "";
  const char* label = "";
  const char* error = "";
};

// Whether the configured clubs have flights dated today, for the group
// image. None only when every configured club's list was fetched
// successfully and recently and holds no flight of today; a failed, old or
// pending fetch is Unknown, never an empty day.
enum class DhvToday : uint8_t { Unknown, None, Flights };
constexpr int64_t DHV_TODAY_VALID_SECONDS = 3600;  // two refresh intervals
bool dhvHasFlightOn(const DhvClub& club, const char* date);

// Travels in the display snapshot: page counts only.
struct DhvView {
  DhvToday today = DhvToday::Unknown;
  uint8_t pages[DHV_LISTS] = {};
  DhvClubView clubs[DHV_LISTS];
};

// A whole number as the widget's club attribute takes it; empty = no club.
// A club is never looked up or guessed from a name.
bool dhvClubId(const char* text, char* output, size_t capacity);
bool dhvUrl(const char* id, int start, char* output, size_t capacity);
bool dhvGeneralUrl(int start, char* output, size_t capacity);
// What follows an answer: the offset of the next request, or one of these.
constexpr int DHV_DONE = -1;      // the list is complete for display
constexpr int DHV_UNSORTED = -2;  // more than twelve flights, but not ordered by points
constexpr int DHV_ENDLESS = -3;   // the request budget is used up without an end
int dhvNextStart(const DhvClub& club, const DhvBatch& batch, int requestedStart, int requests);
void dhvFinish(DhvClub& club);
// XC distance over the whole flight time, from the two fields whose units the
// official widget documents. The service's own speed field is not used.
bool dhvAverageSpeed(const DhvFlight& flight, float& kmh);
void dhvDate(const char* iso, char* output, size_t capacity, bool year = true);
void dhvDuration(uint32_t seconds, char* output, size_t capacity);

inline int dhvPages(int shownFlights) {
  return shownFlights <= DHV_PAGE_FLIGHTS ? 1 :
      (shownFlights+DHV_PAGE_FLIGHTS-1)/DHV_PAGE_FLIGHTS;
}

inline int dhvPageCount(const DhvView& view) {
  int pages = 0;
  for (const auto count : view.pages) pages += count;
  return pages;
}

// Resolves a page of the DHV section; false when there is no such page.
inline bool dhvLocate(const DhvView& view, int index, int& club, int& page) {
  if (index < 0) return false;
  for (club = 0; club < DHV_LISTS; ++club) {
    if (index < view.pages[club]) { page = index; return true; }
    index -= view.pages[club];
  }
  return false;
}

}  // namespace flat
