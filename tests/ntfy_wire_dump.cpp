// Prints, for test_ntfy_wire.py, what the station would put on the wire for
// "Fluggelände heute": the report blocks (B), every POST body (P) and, as
// the reproduction of the fault, the messages of the earlier packing (O:
// several sites in one message of up to 3600 bytes) as hex lines.
// Everything from sitesReport() to the request body is production code; only
// the HTTP client is replaced.
#include <stdio.h>
#include <string.h>

#include "ntfy_service.h"
#include "sites_report.h"

namespace flat {
const SiteRecord kSiteDb[] = {
    {1, 47002000, 11000000, 0x0300, SITE_SLOPE, "Alpha"},
    {2, 47004000, 11000000, 0x0300, SITE_SLOPE, "Br\xC3\xA4uhang \"S\xC3\xBC" "d\" \\ Gipfel"},
    {3, 47006000, 11000000, 0xFFFF, SITE_SLOPE, "Neub\xC3\xBCrg"},
    {4, 47008000, 11000000, 0x0F00, SITE_SLOPE,
     "Gro\xC3\x9F" "er \xC3\x96lberg \xE2\x80\x93 S\xC3\xBC" "dwest-Startplatz <oben> & \"Wiese\" hinter der H\xC3\xBCtte"},
    {5, 47010000, 11000000, 0x0300, SITE_SLOPE, "E"}, {6, 47012000, 11000000, 0x0300, SITE_SLOPE, "F"},
    {7, 47014000, 11000000, 0x0300, SITE_SLOPE, "G"}, {8, 47016000, 11000000, 0x0300, SITE_SLOPE, "H"},
    {9, 47018000, 11000000, 0x0300, SITE_SLOPE, "I"}, {10, 47020000, 11000000, 0x0300, SITE_SLOPE, "J"},
    {11, 47022000, 11000000, 0x0300, SITE_SLOPE, "K"}, {12, 47024000, 11000000, 0x0300, SITE_SLOPE, "L"},
    {13, 47026000, 11000000, 0x0300, SITE_SLOPE, "M"}, {14, 47028000, 11000000, 0x0300, SITE_SLOPE, "N"},
    {15, 47030000, 11000000, 0x0300, SITE_SLOPE, "O"}, {16, 47032000, 11000000, 0x0300, SITE_SLOPE, "P"},
    {17, 47034000, 11000000, 0x0300, SITE_SLOPE, "Q"}, {18, 47036000, 11000000, 0x0300, SITE_SLOPE, "R"},
    {19, 47038000, 11000000, 0x0300, SITE_SLOPE, "S"}, {20, 47040000, 11000000, 0x0300, SITE_SLOPE, "T"},
    {21, 47042000, 11000000, 0x0300, SITE_TOWING, "Schleppgel\xC3\xA4nde"},
};
const int kSiteDbCount = int(sizeof(kSiteDb) / sizeof(kSiteDb[0]));
const char kSiteDbSource[] = "test";
}  // namespace flat

using namespace flat;

namespace {
const int64_t MORNING = 1700031600;  // 2023-11-15 08:00 at UTC+1
const int SLOPES = 20;
// The longest topic name the station accepts.
const char* TOPIC = "thema_0123456789_0123456789_0123456789_0123456789_0123456789_012";

void hex(char kind, const std::string& bytes) {
  printf("%c ", kind);
  for (const char c : bytes) printf("%02x", static_cast<unsigned char>(c));
  printf("\n");
}

struct Wire : NtfyIo {
  HttpReply post(const std::string&, const std::string&, const std::string& json) override {
    hex('P', json);
    HttpReply reply;
    reply.transport = true;
    reply.status = 200;
    return reply;
  }
  uint64_t nowMs() override { return 100000; }
  int64_t epoch() override { return MORNING; }
  void wait(uint32_t) override {}
  bool active() override { return true; }
};

struct Station : NtfyData {
  std::vector<std::string> blocks;
  bool sitesBlocks(int, std::vector<std::string>& output) override { output = blocks; return true; }
  void sightings(FavoriteSightings& output) override { output = FavoriteSightings(); }
  void status(const char* text) override { hex('E', text); }
};

// `passing` slope sites with eleven passing hours each, the others without
// a forecast value; the towing site is selected too and its kind hidden.
void scenario(int passing) {
  SitesSelection selection;
  selection.limitsConfigured = true;
  selection.minWind = 10;
  selection.maxWind = 30;
  selection.maxGust = 40;
  selection.hiddenKinds = SITE_HIDE_TOWING;
  for (int i = 0; i < kSiteDbCount; ++i) selection.checked[i] = kSiteDb[i].id;
  selection.checkedCount = kSiteDbCount;
  static SiteForecast forecasts[SLOPES];
  const int codes[] = {0, 1, 2, 3, 45, 61, 71, 80, 95, -1, 2};  // every symbol, also the unknown one
  for (int i = 0; i < SLOPES; ++i) {
    SiteForecast& entry = forecasts[i];
    entry = SiteForecast();
    entry.id = kSiteDb[i].id;
    entry.latE6 = kSiteDb[i].latE6;
    entry.lonE6 = kSiteDb[i].lonE6;
    entry.forecast.available = true;
    entry.forecast.utcOffset = 3600;
    entry.forecast.fetchedAt = MORNING - 600;
    entry.timeline.available = true;
    strcpy(entry.timeline.days[0].date, "2023-11-15");
    for (int hour = 9; hour < 20 && i < passing; ++hour) {
      SiteForecastHour& target = entry.timeline.days[0].hours[hour-9];
      target.launch.valid = true;
      target.launch.direction = 200;  // SSW
      target.launch.speed = 15;
      target.launch.gust = 23;
      target.weatherCode = int8_t(codes[hour-9]);
    }
  }
  Station station;
  sitesReport(selection, true, 47.0, 11.0, forecasts, SLOPES, MORNING, 0, station.blocks);
  printf("S\n");
  for (const std::string& block : station.blocks) hex('B', block);
  Wire wire;
  NtfyResponder responder;
  NtfyCommand command;
  command.command = NoticeCommand::SitesToday;
  command.sent = MORNING;
  responder.run(wire, station, {"https://ntfy.example", TOPIC, ""}, {command});
  for (const std::string& old : ntfyParts(station.blocks, 3600)) hex('O', old);
}
}  // namespace

int main() {
  scenario(0);       // nothing passes: the heading alone
  scenario(1);
  scenario(6);       // the reported case: several sites, the later ones were cut
  scenario(SLOPES);
  scenario(2);
}
