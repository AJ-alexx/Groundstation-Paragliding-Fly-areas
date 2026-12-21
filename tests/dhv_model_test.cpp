#include "dhv_json.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#ifdef ESP_PLATFORM
#include <map>
int allocationLimit = -1, allocationCount = 0;
std::map<void*, size_t> psramAllocations;
size_t psramLive = 0, psramPeak = 0, psramLargest = 0;
#endif

using namespace flat;

// Fixture records only: invented pilots, clubs and numbers in the shape the
// official widget reads. Nothing here is a live DHV-XC value.
struct Row {
  int id;
  const char* date;
  const char* points;
  const char* club = "Testverein e.V.";
  const char* start = "11:42:10";
  const char* first = "Erika";
  const char* last = "Muster";
};

static std::string flight(const Row& row) {
  char text[1000];
  snprintf(text, sizeof(text),
      "{\"IDFlight\":\"%d\",\"FKPilot\":\"77\",\"FirstName\":\"%s\",\"LastName\":\"%s\","
      "\"ClubID\":\"999\",\"ClubName\":\"%s\",\"Glider\":\"Testschirm\","
      "\"FlightDate\":\"%s\",\"UtcOffset\":\"2\",\"FlightStartTime\":\"%s %s\","
      "\"FlightEndTime\":\"%s 16:05:59\",\"FlightDuration\":\"15829\","
      "\"TakeoffWaypointName\":\"Testberg\",\"TakeoffLocation\":\"Testtal\","
      "\"BestTaskDistance\":\"102345\",\"BestTaskPoints\":%s%s%s,"
      "\"BestTaskSpeed\":\"7.5\",\"BestTaskTypeKey\":\"FAI_TRIANGLE\"}",
      row.id, row.first, row.last, row.club, row.date, row.date, row.start, row.date,
      *row.points ? "\"" : "", *row.points ? row.points : "null", *row.points ? "\"" : "");
  return text;
}

static std::string answer(const std::vector<Row>& rows, long total = -1) {
  std::string text = "{\"success\":true,\"message\":\"\",";
  if (total >= 0) text += "\"meta\":{\"totalCount\":" + std::to_string(total) + "},";
  text += "\"data\":[";
  for (size_t i = 0; i < rows.size(); ++i) text += (i ? "," : "") + flight(rows[i]);
  return text + "]}";
}

using List = std::unique_ptr<DhvClub>;

static bool add(DhvClub& club, const std::string& json, DhvBatch& batch, char* error) {
  return dhvParse(json.data(), json.size(), club, batch, error, 96);
}

static List load(const std::vector<Row>& rows) {
  List club(new DhvClub());
  DhvBatch batch;
  char error[96] = {};
  assert(add(*club, answer(rows), batch, error) && batch.received == int(rows.size()));
  dhvFinish(*club);
  return club;
}

static std::vector<Row> day(const char* date, int count, int firstId, int basePoints) {
  static char points[4000][12];
  static int used = 0;
  std::vector<Row> rows;
  for (int i = 0; i < count; ++i) {
    assert(used < 4000);
    snprintf(points[used], sizeof(points[used]), "%d.5", basePoints-i);
    rows.push_back({firstId+i, date, points[used++]});
  }
  return rows;
}

static std::vector<Row> join(std::vector<Row> a, const std::vector<Row>& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

int main() {
  char text[DHV_URL_CAPACITY], id[DHV_ID_CAPACITY], error[96] = {};

  // The club ID is the widget's club attribute: a whole number, passed on unchanged.
  assert(dhvClubId("", id, sizeof(id)) && !id[0]);
  assert(dhvClubId("123", id, sizeof(id)) && !strcmp(id, "123"));
  assert(dhvClubId("999999999", id, sizeof(id)) && !strcmp(id, "999999999"));
  assert(dhvClubId("-45", id, sizeof(id)) && !strcmp(id, "-45"));
  for (const char* bad : {"0", "-", "-0", "12a", "1234567890", "012", " 12", "12 ", "1.5", "+5",
                          "Testverein", "clubid=5", "5&x=1", "--5"})
    assert(!dhvClubId(bad, id, sizeof(id)) && !id[0]);
  // Exactly the request of <dhv-flights club="123">, with another start and limit.
  assert(dhvUrl("123", 30, text, sizeof(text)));
  assert(!strcmp(text, "https://api.dhv.de/xc//fli/flights?navpars=%7B%22start%22%3A30%2C"
      "%22sort%22%3A%5B%7B%22field%22%3A%22FlightDate%22%2C%22dir%22%3A-1%7D%2C%7B%22field%22"
      "%3A%22BestTaskPoints%22%2C%22dir%22%3A-1%7D%5D%2C%22limit%22%3A13%7D&clubid=123"));
  assert(dhvUrl("-999999999", 207, text, sizeof(text)) && strstr(text, "%7D&clubid=-999999999"));
  assert(strlen(text) < DHV_URL_CAPACITY-40);
  assert(!dhvUrl("", 0, text, sizeof(text)) && !dhvUrl("x", 0, text, sizeof(text)));
  assert(!dhvUrl("7", DHV_FETCH_LIMIT*DHV_MAX_REQUESTS, text, sizeof(text)));
  assert(!dhvUrl("7", -1, text, sizeof(text)));
  assert(!dhvUrl("7", 0, text, 40));
  assert(dhvGeneralUrl(0, text, sizeof(text)));
  assert(strstr(text, "BestTaskPoints") && strstr(text, "FlightDate") &&
         !strstr(text, "clubid="));
  assert(!dhvGeneralUrl(-1, text, sizeof(text)));

  // Field semantics: metres -> km, seconds, times as delivered, no service speed field.
  auto one = load({{4711, "2026-07-12", "153.52"}});
  const DhvFlight& f = one->flights[0];
  assert(f.id == 4711 && !strcmp(f.date, "2026-07-12") && !strcmp(f.start, "11:42"));
  assert(!strcmp(f.landing, "16:05") && !strcmp(f.pilot, "Erika Muster"));
  assert(!strcmp(f.place, "Testberg") && !strcmp(one->name, "Testverein e.V."));
  assert(f.hasKm && std::fabs(f.km-102.345f) < 0.001f);
  assert(f.hasPoints && std::fabs(f.points-153.52f) < 0.001f);
  assert(f.hasDuration && f.duration == 15829);
  float speed = 0;
  assert(dhvAverageSpeed(f, speed) && std::fabs(speed-102.345f*3600/15829) < 0.01f);
  assert(std::fabs(speed-7.5f) > 10);  // not the service's field of unknown unit
  assert(one->latest == 1 && one->shown == 1 && dhvPages(one->shown) == 1 && !one->truncated);
  dhvDate(f.date, text, sizeof(text));
  assert(!strcmp(text, "12.07.2026"));
  dhvDate(f.date, text, sizeof(text), false);
  assert(!strcmp(text, "12.07."));
  dhvDate("", text, sizeof(text));
  assert(!strcmp(text, "n.v."));
  dhvDuration(f.duration, text, sizeof(text));
  assert(!strcmp(text, "4:23 h"));

  // Missing values stay missing; numbers may also arrive as JSON numbers.
  {
    List list(new DhvClub());
    DhvClub& club = *list;
    DhvBatch batch;
    const std::string json = "{\"success\":true,\"data\":[{\"IDFlight\":9,\"FlightDate\":null,"
        "\"FlightStartTime\":\"2026-07-12 09:05:00\",\"FlightEndTime\":null,"
        "\"FlightDuration\":null,\"FirstName\":null,\"LastName\":\"Solo\",\"ClubName\":\"V\","
        "\"TakeoffWaypointName\":\"\",\"TakeoffLocation\":\"Ersatzort\","
        "\"BestTaskPoints\":null,\"BestTaskDistance\":2487}]}";
    assert(add(club, json, batch, error) && batch.total == -1 && club.count == 1);
    const DhvFlight& g = club.flights[0];
    assert(!strcmp(g.date, "2026-07-12") && !strcmp(g.start, "09:05") && !g.landing[0]);
    assert(!strcmp(g.pilot, "Solo") && !strcmp(g.place, "Ersatzort"));
    assert(!g.hasPoints && !g.hasDuration && g.hasKm && std::fabs(g.km-2.487f) < 0.0001f);
    assert(!dhvAverageSpeed(g, speed));
  }

  // 6 / 7 / 12 flights on the newest day -> 1 / 2 / 2 pages, no older flight mixed in.
  for (const auto& expected : {std::pair<int, int>{6, 1}, {7, 2}, {12, 2}}) {
    auto club = load(join(day("2026-07-12", expected.first, 100, 90),
                          day("2026-07-05", DHV_FETCH_LIMIT-expected.first, 300, 50)));
    assert(club->latest == expected.first && club->shown == expected.first && !club->truncated);
    assert(dhvPages(club->shown) == expected.second && club->count == DHV_FETCH_LIMIT);
    for (int i = 1; i < club->shown; ++i)
      assert(!strcmp(club->flights[i].date, "2026-07-12") &&
             club->flights[i-1].points > club->flights[i].points);
  }
  // More than twelve on the newest day: the best twelve on two pages, marked as a selection.
  {
    auto club = load(day("2026-07-12", DHV_FETCH_LIMIT, 100, 90));
    assert(club->truncated && club->latest == 12 && club->shown == 12 && dhvPages(club->shown) == 2);
    assert(club->flights[0].points == 90.5f && club->flights[11].points == 79.5f && !club->unsorted);
  }

  // Fewer than six on the newest day: topped up with older days, each with its own
  // date, days descending and points descending within a day. Also across a year.
  {
    auto club = load(join(join(day("2027-01-02", 2, 100, 20), day("2026-12-30", 3, 200, 90)),
                          day("2026-06-28", 5, 300, 70)));
    assert(club->latest == 2 && club->shown == 6 && dhvPages(club->shown) == 1);
    const char* dates[] = {"2027-01-02", "2027-01-02", "2026-12-30", "2026-12-30",
                           "2026-12-30", "2026-06-28"};
    for (int i = 0; i < 6; ++i) assert(!strcmp(club->flights[i].date, dates[i]));
    assert(club->flights[0].points == 20.5f && club->flights[2].points == 90.5f &&
           club->flights[5].points == 70.5f);
  }
  {
    auto club = load(join(day("2026-07-12", 1, 1, 9), day("2026-07-10", 3, 10, 9)));
    assert(club->latest == 1 && club->shown == 4 && dhvPages(club->shown) == 1);  // no invented flights
    auto empty = load({});
    assert(!empty->count && !empty->shown && dhvPages(empty->shown) == 1);
  }

  // Local order: points descending, missing points last, then start time and number.
  {
    auto club = load({{3, "2026-07-12", "", "Testverein e.V.", "09:00:00"},
                      {2, "2026-07-12", "10.0", "Testverein e.V.", "12:00:00"},
                      {1, "2026-07-12", "10.0", "Testverein e.V.", "12:00:00"},
                      {4, "2026-07-12", "10.0", "Testverein e.V.", "08:30:00"},
                      {5, "2026-07-12", "55.25"}});
    const int order[] = {5, 4, 1, 2, 3};
    for (int i = 0; i < 5; ++i) assert(int(club->flights[i].id) == order[i]);
  }

  // One request for thirteen flights is enough: they are the newest day's best,
  // and the thirteenth tells that the day had more.
  {
    List club(new DhvClub());
    DhvBatch batch;
    assert(add(*club, answer(day("2026-07-12", 13, 1000, 400), 75), batch, error));
    assert(batch.received == 13 && batch.total == 75);
    assert(dhvNextStart(*club, batch, 0, 1) == DHV_DONE);
  }
  {
    // Twelve on the newest day and an older flight behind them: complete, not a selection.
    List club(new DhvClub());
    DhvBatch batch;
    assert(add(*club, answer(join(day("2026-07-12", 12, 1, 90), day("2026-07-11", 1, 99, 5)), 900),
               batch, error));
    assert(dhvNextStart(*club, batch, 0, 1) == DHV_DONE);
    dhvFinish(*club);
    assert(!club->truncated && club->latest == 12 && club->shown == 12);
  }
  {
    // Exactly twelve flights in all, and the service says so.
    List club(new DhvClub());
    DhvBatch batch;
    assert(add(*club, answer(day("2026-07-12", 12, 1, 90), 12), batch, error));
    assert(dhvNextStart(*club, batch, 0, 1) == DHV_DONE);
    dhvFinish(*club);
    assert(!club->truncated && club->latest == 12);
  }
  {
    // A service that returns fewer flights than asked for must not end the list:
    // the next request starts behind what arrived. A repeated flight counts once.
    List club(new DhvClub());
    DhvBatch batch;
    assert(add(*club, answer(day("2026-07-12", 5, 1, 90)), batch, error) && batch.total == -1);
    assert(dhvNextStart(*club, batch, 0, 1) == 5);
    assert(add(*club, answer(join(day("2026-07-12", 1, 5, 86), day("2026-07-12", 4, 6, 85))), batch, error));
    assert(club->count == 9 && dhvNextStart(*club, batch, 5, 2) == 10);
    assert(add(*club, answer({}), batch, error) && !batch.received);
    assert(dhvNextStart(*club, batch, 10, 3) == DHV_DONE);
    dhvFinish(*club);
    assert(club->latest == 9 && club->shown == 9 && !club->truncated);
  }
  {
    // Topping up continues while fewer than six flights are known.
    List club(new DhvClub());
    DhvBatch batch;
    assert(add(*club, answer(join(day("2026-07-12", 2, 1, 9), day("2026-07-01", 1, 5, 9)), 50),
               batch, error));
    assert(dhvNextStart(*club, batch, 0, 1) == 3);
  }
  {
    // More than twelve flights that did not come ordered by points: the best
    // twelve are unknown. Up to twelve, the order of arrival does not matter.
    List club(new DhvClub());
    DhvBatch batch;
    auto mixed = day("2026-07-12", 13, 1, 90);
    std::swap(mixed[3], mixed[9]);
    assert(add(*club, answer(mixed, 40), batch, error) && club->unsorted);
    assert(dhvNextStart(*club, batch, 0, 1) == DHV_UNSORTED);
    mixed.pop_back();
    auto few = load(mixed);
    assert(few->unsorted && few->latest == 12 && !few->truncated);
    for (int i = 1; i < 12; ++i) assert(few->flights[i-1].points > few->flights[i].points);
  }
  {
    // A list that never ends and never fills: given up, not shown half.
    List club(new DhvClub());
    DhvBatch batch;
    int start = 0, requests = 0;
    while (start >= 0) {
      assert(add(*club, answer(day("2026-07-12", 1, 7, 50)), batch, error));
      start = dhvNextStart(*club, batch, start, ++requests);
    }
    assert(start == DHV_ENDLESS && requests == DHV_MAX_REQUESTS && club->count == 1);
  }

  // A list naming several clubs is not one club's list: rejected as a whole.
  const auto rejected = [&](const std::string& json, const char* reason) {
    List club(new DhvClub());
    DhvBatch batch;
    error[0] = '\0';
    assert(!add(*club, json, batch, error));
    assert(strstr(error, reason));
  };
  rejected(answer({{1, "2026-07-12", "5.0"}, {2, "2026-07-12", "4.0", "Anderer Verein"}}),
           "mehrere Vereine");
  rejected(answer({{1, "2026-07-12", "5.0"}, {2, "2026-07-12", "4.0", ""}}), "mehrere Vereine");
  rejected(answer({{1, "2026-07-12", "5.0", ""}, {2, "2026-07-12", "4.0"}}), "mehrere Vereine");
  {
    List club(new DhvClub());
    DhvBatch batch;
    assert(add(*club, answer(day("2026-07-12", 30, 1, 90), 60), batch, error));
    assert(!add(*club, answer({{77, "2026-07-12", "1.0", "Anderer Verein"}}, 60), batch, error));
    assert(strstr(error, "mehrere Vereine"));
  }
  {
    // The service names no club at all: accepted, the name stays unconfirmed.
    auto club = load({{1, "2026-07-12", "5.0", ""}, {2, "2026-07-12", "4.0", ""}});
    assert(club->count == 2 && !club->name[0]);
  }
  rejected(answer({{1, "2026-07-11", "5.0"}, {2, "2026-07-12", "4.0"}}), "sortiert");
  rejected(answer({{1, "12.07.2026", "5.0", "Testverein e.V.", "x"}}), "Datum");
  rejected("{\"success\":false,\"message\":\"Limit\",\"data\":[]}", "meldet Fehler: Limit");
  rejected("{\"success\":\"true\",\"data\":[]}", "meldet Fehler");
  rejected("{\"success\":true}", "ohne Flugliste");
  rejected("{\"success\":true,\"data\":{}}", "ohne Flugliste");
  rejected("{\"success\":true,\"data\":[{\"IDFlight\":\"x\",\"FlightDate\":\"2026-07-12\"}]}",
           "Nummer");
  rejected("{\"success\":true,\"data\":[7]}", "Nummer");
  rejected("<html>503</html>", "kein gueltiges JSON");
  rejected(answer({{1, "2026-07-12", "5.0"}}).substr(0, 200), "kein gueltiges JSON");

  // Long UTF-8 names end on a character boundary; control characters become spaces.
  for (int filler : {30, 31}) {
    const std::string umlauts = "\xC3\x84\xC3\x96\xC3\x9C\xC3\xA4\xC3\xB6\xC3\xBC";
    const std::string last = std::string(filler, 'x')+umlauts+umlauts;
    auto club = load({{1, "2026-07-12", "5.0", "Testverein e.V.", "10:00:00", "A\\tB", last.c_str()}});
    const std::string pilot = club->flights[0].pilot;
    assert(pilot.compare(0, 7, "A B xxx") == 0);
    // 4 ASCII + filler + whole two-byte letters: 40 bytes, or 39 instead of half a letter.
    assert(pilot.size() == (filler == 30 ? 40u : 39u));
    assert((static_cast<unsigned char>(pilot.back()) & 0xC0) == 0x80);
    assert((static_cast<unsigned char>(pilot[pilot.size()-2]) & 0xE0) == 0xC0);
  }

  // Sections of up to five clubs: page counts map to (club, page).
  DhvView view;
  int club = 0, page = 0;
  assert(DHV_CLUBS == 5 && !dhvPageCount(view) && !dhvLocate(view, 0, club, page));
  view.pages[1] = 3;  // the second club alone
  assert(dhvPageCount(view) == 3 && dhvLocate(view, 2, club, page) && club == 1 && page == 2);
  view.pages[0] = 2;
  assert(dhvPageCount(view) == 5);
  const int clubs[] = {0, 0, 1, 1, 1}, pages[] = {0, 1, 0, 1, 2};
  for (int i = 0; i < 5; ++i)
    assert(dhvLocate(view, i, club, page) && club == clubs[i] && page == pages[i]);
  assert(!dhvLocate(view, 5, club, page) && !dhvLocate(view, -1, club, page));

#ifdef ESP_PLATFORM
  // Every PSRAM allocation may fail: an error or the complete list, never a
  // crash, a leak, half a list or internal RAM.
  const std::string json = answer(day("2026-07-12", 13, 1, 90), 13);
  List reference(new DhvClub());
  DhvBatch batch;
  assert(add(*reference, json, batch, error) && allocationCount > 10);
  bool sawFailure = false, finished = false;
  for (int limit = 0; limit < 2000 && !finished; ++limit) {
    List target(new DhvClub());
    allocationLimit = limit;
    allocationCount = 0;
    const bool ok = add(*target, json, batch, error);
    assert(psramAllocations.empty() && !psramLive);
    if (ok) {
      assert(target->count == 13 && !strcmp(target->name, reference->name));
      assert(!memcmp(target->flights, reference->flights, sizeof(reference->flights)));
      finished = allocationCount <= limit;
    } else {
      assert(strstr(error, "PSRAM"));
      sawFailure = true;
    }
  }
  assert(sawFailure && finished);
  allocationLimit = -1;
#endif
  printf("dhv-xc request, field units, club guard, paging, top-up and limits: ok\n");
}
