// Host test for the ntfy answers "Fluggelände heute" / "Fluggelände morgen".
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ntfy_model.h"
#include "sites_report.h"

namespace flat {
const SiteRecord kSiteDb[] = {
    {1, 47050000, 11000000, 0x0300, SITE_SLOPE, "Alpha"},              // S + SSW, ~5.6 km
    {2, 47100000, 11000000, 0x0001, SITE_SLOPE, "Br\xC3\xA4" "uhang"},  // N, ~11 km
    {3, 47150000, 11000000, 0x0001, SITE_SLOPE, "Charlie"},            // no forecast
    {4, 47200000, 11000000, 0x0000, SITE_SLOPE, "Delta"},              // no launch sectors
    {5, 47250000, 11000000, 0x0001, SITE_TOWING, "Echo"},              // towing site
    {6, 47260000, 11000000, 0x0001, SITE_SLOPE, "Foxtrot"},            // forecast of another day
};
const int kSiteDbCount = int(sizeof(kSiteDb) / sizeof(kSiteDb[0]));
const char kSiteDbSource[] = "test";
}  // namespace flat

using namespace flat;

namespace {
const double LAT = 47.0, LON = 11.0;
// 2023-11-15 08:00 local time at UTC+1.
const int64_t MORNING = 1700031600;

ForecastWind wind(float direction, float speed, float gust) {
  ForecastWind w;
  w.valid = true;
  w.direction = direction;
  w.speed = speed;
  w.gust = gust;
  return w;
}

SiteForecast forecastFor(int index, int64_t fetchedAt) {
  SiteForecast entry;
  entry.id = kSiteDb[index].id;
  entry.latE6 = kSiteDb[index].latE6;
  entry.lonE6 = kSiteDb[index].lonE6;
  entry.forecast.available = true;
  entry.forecast.utcOffset = 3600;
  entry.forecast.fetchedAt = fetchedAt;
  entry.timeline.available = true;
  strcpy(entry.timeline.days[0].date, "2023-11-15");
  strcpy(entry.timeline.days[1].date, "2023-11-16");
  strcpy(entry.timeline.days[2].date, "2023-11-17");
  return entry;
}

void set(SiteForecast& entry, int day, int hour, float direction, float speed, float gust,
         int code, bool night = false) {
  SiteForecastHour& target = entry.timeline.days[day].hours[hour-9];
  target.launch = wind(direction, speed, gust);
  target.weatherCode = int8_t(code);
  target.night = night;
}

std::string joined(const std::vector<std::string>& blocks) {
  std::string all;
  for (const std::string& block : blocks) all += block + "\n\n";
  return all;
}
bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

SitesSelection selection() {
  SitesSelection s;
  s.limitsConfigured = true;
  s.minWind = 10;
  s.maxWind = 30;
  s.maxGust = 40;
  for (int i = 0; i < 6; ++i) s.checked[i] = kSiteDb[i].id;
  s.checkedCount = 6;
  return s;
}

void testReport() {
  SitesSelection chosen = selection();
  SiteForecast local[3] = {forecastFor(0, MORNING-600), forecastFor(1, MORNING-4*3600),
                           forecastFor(5, MORNING-600)};
  strcpy(local[2].timeline.days[0].date, "2023-11-10");
  strcpy(local[2].timeline.days[1].date, "2023-11-11");
  strcpy(local[2].timeline.days[2].date, "2023-11-12");
  // Alpha today: 09 h passes (SSW 202.5), 10 h rain, 11 h wrong direction,
  // 12 h too windy, 13 h gust missing, 14 h passes without a weather code.
  set(local[0], 0, 9, 202.5f, 15, 23, 2);
  set(local[0], 0, 10, 180, 15, 23, 61);
  set(local[0], 0, 11, 90, 15, 23, 0);
  set(local[0], 0, 12, 180, 35, 38, 0);
  set(local[0], 0, 13, 180, 15, NAN, 0);
  set(local[0], 0, 14, 180, 12.4f, 18.6f, -1);
  // Bräuhang today: four passing hours, so it is listed first although farther away.
  for (int hour = 15; hour <= 18; ++hour) set(local[1], 0, hour, 0, 20, 25, 0, hour >= 17);
  // Tomorrow only Alpha at 19 h.
  set(local[0], 1, 19, 180, 11, 12, 3);

  std::vector<std::string> blocks;
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING, 0, blocks);
  std::string text = joined(blocks);
  assert(has(blocks[0], "Fluggel\xC3\xA4nde heute, 15.11.2023"));
  assert(has(blocks[0], "2 von 6 ausgew\xC3\xA4hlten"));
  assert(has(blocks[0], "Wind 10\xE2\x80\x93" "30 km/h") && has(blocks[0], "bis 40 km/h"));
  assert(!has(blocks[0], "Regen oder Schnee"));
  assert(has(blocks[0], "Zeiten in Ortszeit") && has(blocks[0], "keine Flugfreigabe"));
  assert(!has(text, "UTC"));
  assert(has(blocks[0], "09 bis 20 Uhr") && !has(blocks[0], "sind vorbei"));
  assert(has(blocks[0], "1 Ortsprognose ist \xC3\xA4lter als 3 Stunden"));
  // Order: most passing hours first.
  assert(has(blocks[1], "Br\xC3\xA4uhang (11 km, Start N)") && has(blocks[1], "4 passende Stunden"));
  assert(has(blocks[1], "Ortsprognose von 04:00 Uhr") && has(blocks[1], "\xC3\xA4lter als 3 h"));
  // Its forecast is four hours old: the last loaded values stay and are
  // judged, each with "?" at wind and gust, and the mark is explained.
  assert(has(blocks[1], "15\xE2\x80\x93" "16 Uhr \xE2\x98\x80\xEF\xB8\x8F Sonnig \xC2\xB7 N Wind 20? \xC2\xB7 B\xC3\xB6" "en 25? km/h"));
  assert(has(blocks[1], "? \xC3\xA4lter als 3 h") &&
         has(blocks[1], "? = letzter geladener Wert, \xC3\xA4lter als 3 h."));
  assert(has(blocks[0], "? = letzter Wert, \xC3\xA4lter als 3 h."));
  assert(!has(blocks[2], "?") && !has(blocks[2], "*"));  // fresh model wind: no mark
  assert(has(blocks[1], "17\xE2\x80\x93" "18 Uhr \xF0\x9F\x8C\x99 Klar"));
  assert(has(blocks[2], "Alpha (6 km, Start S-SSW)") && has(blocks[2], "3 passende Stunden"));
  assert(has(blocks[2], "Ortsprognose von 07:50 Uhr") && !has(blocks[2], "\xC3\xA4lter"));
  // The user's format example.
  assert(has(blocks[2], "09\xE2\x80\x93" "10 Uhr \xE2\x9B\x85 Wolkig \xC2\xB7 SSW Wind 15 \xC2\xB7 B\xC3\xB6" "en 23 km/h"));
  // Rain hour passes without the option; the wrong direction and too much wind never do.
  assert(has(blocks[2], "10\xE2\x80\x93" "11 Uhr \xF0\x9F\x8C\xA7\xEF\xB8\x8F Regen"));
  assert(!has(blocks[2], "11\xE2\x80\x93" "12 Uhr") && !has(blocks[2], "12\xE2\x80\x93" "13 Uhr"));
  assert(has(blocks[2], "Ohne B\xC3\xB6" "enwert (nicht bewertet): 13 Uhr"));
  // No weather code: listed by wind, marked unknown, never called dry.
  assert(has(blocks[2], "14\xE2\x80\x93" "15 Uhr \xE2\x9D\x93 Wetter unbekannt \xC2\xB7 S Wind 12 \xC2\xB7 B\xC3\xB6" "en 19 km/h"));
  assert(has(blocks[2], "kein Wetterwert geliefert.") && !has(blocks[2], "nur nach Wind"));
  assert(has(blocks[2], "Ohne Winddaten (nicht bewertet): 15, 16, 17, 18, 19 Uhr"));
  // Everything that was not judged is named.
  // Each site block can be read alone: day, units, time zone, model warning.
  for (int site = 1; site <= 2; ++site) {
    assert(has(blocks[site], "\nHeute, 15.11.2023\n"));
    assert(has(blocks[site], "Wind f\xC3\xBCr Startplatzh\xC3\xB6he gesch\xC3\xA4tzt, B\xC3\xB6" "en wie "
                             "gemeldet (Boden), Ortszeit. Modellprognose, keine Flugfreigabe."));
  }
  assert(has(blocks[0], "Je Gel\xC3\xA4nde folgt eine eigene Mitteilung."));
  // Everything that was not judged is named, one block per reason.
  assert(blocks.size() == 6);
  assert(blocks[3].find("Hinweis: Ohne eigene Ortsprognose, nicht bewertet (2):\nCharlie, Echo\n") == 0);
  assert(blocks[4] == "Hinweis: Ortsprognose enth\xC3\xA4lt diesen Tag nicht, nicht bewertet (1):\nFoxtrot");
  assert(blocks[5] == "Hinweis: Ohne Startrichtungen in der Datenbank, nicht bewertet (1):\nDelta");

  // "Regen berücksichtigen": the rain hour drops out, the unknown hour stays
  // and says that only the wind was judged.
  chosen.considerRain = true;
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING, 0, blocks);
  assert(has(blocks[0], "kein gemeldeter Regen oder Schnee"));
  assert(has(blocks[2], "Alpha") && has(blocks[2], "1 passende Stunde \xC2\xB7") == false);
  assert(has(blocks[2], "2 passende Stunden") && !has(blocks[2], "10\xE2\x80\x93" "11 Uhr"));
  assert(has(blocks[2], "diese Stunde ist nur nach Wind bewertet"));
  chosen.considerRain = false;

  // Later the same day: hours that have ended are left out and said so.
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING + 6*3600 + 1800, 0, blocks);  // 14:30
  text = joined(blocks);
  assert(has(blocks[0], "Stunden vor 14 Uhr sind vorbei"));
  assert(has(text, "14\xE2\x80\x93" "15 Uhr") && !has(text, "09\xE2\x80\x93" "10 Uhr"));
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING + 11*3600, 0, blocks);  // 19:00
  text = joined(blocks);
  assert(has(blocks[0], "0 von 6"));
  assert(has(blocks[0], "Kein bewertetes Gel\xC3\xA4nde hat in den verbleibenden Stunden"));
  assert(!has(blocks[0], "folgt eine eigene Mitteilung"));
  assert(blocks[1] == "Hinweis: Nur in bereits vergangenen Stunden passend (2):\nAlpha, Br\xC3\xA4uhang");

  // Tomorrow, by the site's own calendar day.
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING, 1, blocks);
  text = joined(blocks);
  assert(has(blocks[0], "Fluggel\xC3\xA4nde morgen, 16.11.2023") && has(blocks[0], "1 von 6"));
  assert(has(blocks[1], "19\xE2\x80\x93" "20 Uhr \xE2\x98\x81\xEF\xB8\x8F Bedeckt \xC2\xB7 S Wind 11 \xC2\xB7 B\xC3\xB6" "en 12 km/h"));
  assert(!has(text, "sind vorbei") && !has(text, "Br\xC3\xA4uhang ("));
  assert(has(blocks[1], "\nMorgen, 16.11.2023\n"));
  // Just before local midnight "tomorrow" is still the next local day.
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING + 15*3600 + 3540, 1, blocks);  // 23:59
  assert(has(blocks[0], "16.11.2023"));
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING + 16*3600, 0, blocks);  // 00:00 next day
  assert(has(blocks[0], "heute, 16.11.2023"));

  // A kind the user switched off is not judged, not counted and not
  // mentioned: that is a wish, not a gap. Real gaps stay named.
  for (int amount = 1; amount <= 2; ++amount) {
    chosen.hiddenKinds = SITE_HIDE_TOWING;
    sitesReport(chosen, true, LAT, LON, local, 3, MORNING, 0, blocks);
    text = joined(blocks);
    assert(!has(text, "ausgeblendet") && !has(text, "Echo") && !has(text, "Schlepp"));
    assert(has(blocks[0], "2 von 5 ausgew\xC3\xA4hlten") && blocks.size() == 6);
    assert(has(text, "Ohne eigene Ortsprognose, nicht bewertet (1):\nCharlie\n"));
    assert(has(text, "nicht bewertet (1):\nFoxtrot") && has(text, "nicht bewertet (1):\nDelta"));
  }
  // Slopes switched off: only the towing site is left, and it has no forecast.
  chosen.hiddenKinds = SITE_HIDE_SLOPE;
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING, 0, blocks);
  text = joined(blocks);
  assert(blocks.size() == 2 && has(blocks[0], "0 von 1 ausgew\xC3\xA4hlten"));
  assert(has(blocks[1], "nicht bewertet (1):\nEcho") && !has(text, "Alpha") && !has(text, "ausgeblendet"));
  // Everything selected is switched off: one plain sentence, no list.
  chosen.hiddenKinds = SITE_HIDE_SLOPE | SITE_HIDE_TOWING;
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING, 0, blocks);
  assert(blocks.size() == 1 && has(blocks[0], "kein Gel\xC3\xA4nde zur Auswertung ausgew\xC3\xA4hlt"));
  chosen.hiddenKinds = 0;
  // Nothing to report beyond the sites: no note at all.
  {
    SitesSelection two = selection();
    two.checkedCount = 2;
    SiteForecast both[2] = {forecastFor(0, MORNING-600), forecastFor(1, MORNING-600)};
    set(both[0], 0, 12, 180, 15, 20, 0);
    set(both[1], 0, 12, 0, 15, 20, 0);
    sitesReport(two, true, LAT, LON, both, 2, MORNING, 0, blocks);
    assert(blocks.size() == 3 && !has(joined(blocks), "Hinweis"));
  }

  // The station forecast is no input at all: without site forecasts nothing is judged.
  sitesReport(chosen, true, LAT, LON, nullptr, 0, MORNING, 0, blocks);
  text = joined(blocks);
  assert(has(blocks[0], "0 von 6") && has(text, "Ohne eigene Ortsprognose, nicht bewertet (5)"));
  assert(!has(text, "Uhr \xE2"));
}

void testSunsetReport() {
  SitesSelection chosen = selection();
  chosen.checkedCount = 1;
  SiteForecast local = forecastFor(0, MORNING-600);
  for (int hour = 16; hour <= 19; ++hour) set(local, 0, hour, 180, 15, 23, 0);
  SunsetForecast sunsets;
  sunsets.times[0] = MORNING + 9*3600 + 35*60;
  std::vector<std::string> blocks;
  chosen.considerSunset = true;
  sitesReport(chosen, true, LAT, LON, &local, 1, MORNING, 0, blocks, nullptr, &sunsets);
  assert(has(blocks[0], "Sonnenuntergang aktiviert"));
  std::string text = joined(blocks);
  assert(has(text, "2 passende Stunden"));
  assert(has(text, "17:00\xE2\x80\x93" "17:35 Uhr"));
  assert(!has(text, "18\xE2\x80\x93" "19 Uhr"));
  sitesReport(chosen, true, LAT, LON, &local, 1, MORNING+9*3600+35*60, 0,
              blocks, nullptr, &sunsets);
  assert(!has(joined(blocks), "17:00\xE2\x80\x93" "17:35 Uhr"));
  chosen.considerRain = true;
  for (int day = 0; day <= 1; ++day) {
    sitesReport(chosen, true, LAT, LON, &local, 1, MORNING, day, blocks, nullptr, &sunsets);
    assert(has(blocks[0], "Sonnenuntergang aktiviert, kein gemeldeter Regen oder Schnee"));
    assert(has(ntfyMessages(blocks)[0],
               "Sonnenuntergang aktiviert, kein gemeldeter Regen oder Schnee"));
  }
  // The text describes the setting even before sunset data has been loaded.
  sitesReport(chosen, true, LAT, LON, &local, 1, MORNING, 0, blocks);
  assert(has(blocks[0], "Sonnenuntergang aktiviert, kein gemeldeter Regen oder Schnee"));
  chosen.considerRain = false;
  chosen.considerSunset = false;
  sitesReport(chosen, true, LAT, LON, &local, 1, MORNING, 0, blocks, nullptr, &sunsets);
  assert(has(joined(blocks), "4 passende Stunden"));
  assert(!has(blocks[0], "Sonnenuntergang aktiviert"));
}

void testRefusals() {
  std::vector<std::string> blocks;
  SitesSelection chosen = selection();
  sitesReport(chosen, true, LAT, LON, nullptr, 0, 1000, 0, blocks);
  assert(blocks.size() == 1 && has(blocks[0], "noch keine Uhrzeit"));
  sitesReport(chosen, false, LAT, LON, nullptr, 0, MORNING, 0, blocks);
  assert(blocks.size() == 1 && has(blocks[0], "Stationskoordinaten fehlen"));
  chosen.limitsConfigured = false;
  sitesReport(chosen, true, LAT, LON, nullptr, 0, MORNING, 1, blocks);
  assert(blocks.size() == 1 && has(blocks[0], "morgen: Es sind noch keine Windgrenzen"));
  chosen = selection();
  chosen.enabled = false;
  sitesReport(chosen, true, LAT, LON, nullptr, 0, MORNING, 0, blocks);
  assert(blocks.size() == 1 && has(blocks[0], "ausgeschaltet"));
  chosen = selection();
  chosen.checkedCount = 0;
  sitesReport(chosen, true, LAT, LON, nullptr, 0, MORNING, 0, blocks);
  assert(blocks.size() == 1 && has(blocks[0], "kein Gel\xC3\xA4nde ausgew\xC3\xA4hlt"));
}

bool validUtf8(const std::string& text) {
  for (size_t i = 0; i < text.size();) {
    const unsigned char c = text[i];
    const int size = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 :
        (c & 0xF8) == 0xF0 ? 4 : 0;
    if (!size || i+size > text.size()) return false;
    for (int k = 1; k < size; ++k)
      if ((static_cast<unsigned char>(text[i+k]) & 0xC0) != 0x80) return false;
    i += size;
  }
  return true;
}

std::string firstLine(const std::string& text) { return text.substr(0, text.find('\n')); }
std::string afterFirstLine(const std::string& text) { return text.substr(text.find('\n')+1); }

// Undoes ntfyMessages(): the blocks again, from the messages alone.
std::vector<std::string> blocksOf(const std::vector<std::string>& messages, size_t limit) {
  std::vector<std::string> blocks;
  for (size_t i = 0; i < messages.size(); ++i) {
    assert(validUtf8(messages[i]) && ntfyWireBytes(messages[i]) <= limit);
    std::string body = messages[i];
    if (messages.size() > 1) {
      char head[48];
      snprintf(head, sizeof(head), "Mitteilung %u/%u", unsigned(i+1), unsigned(messages.size()));
      assert(firstLine(body) == head);
      body = afterFirstLine(body);
    }
    unsigned piece = 0, pieces = 0;
    if (sscanf(body.c_str(), "Teil %u/%u", &piece, &pieces) == 2) {
      const std::string label = firstLine(body);
      body = afterFirstLine(body);
      if (piece == 1) {
        assert(has(label, "dieses Abschnitts"));
        blocks.push_back(body);
      } else {
        // The continuation names the block it belongs to.
        const std::string name = label.substr(label.find(" von: ")+6);
        const std::string start = name.substr(0, name.size() < 20 ? name.size() : 20);
        assert(blocks.back().compare(0, start.size(), start) == 0);
        blocks.back() += "\n" + body;
      }
      assert(piece <= pieces);
    } else {
      blocks.push_back(body);
    }
  }
  return blocks;
}

// One message per site, numbered; nothing is lost and no site shares a message.
void testMessages() {
  SitesSelection chosen = selection();
  chosen.checkedCount = 3;
  SiteForecast local[2] = {forecastFor(0, MORNING), forecastFor(1, MORNING)};
  for (int hour = 9; hour <= 19; ++hour) {
    set(local[0], 0, hour, 180, 15, 20, 80);   // the longest symbol and a long word
    set(local[1], 0, hour, 0, 15, 20, 67);
  }
  std::vector<std::string> blocks;
  sitesReport(chosen, true, LAT, LON, local, 2, MORNING, 0, blocks);
  assert(blocks.size() == 4);
  std::vector<std::string> messages = ntfyMessages(blocks);
  // A site with all eleven hours fits one message of the production size.
  assert(messages.size() == 4);
  assert(messages[0].find("Mitteilung 1/4\nFluggel\xC3\xA4nde heute, 15.11.2023") == 0);
  assert(messages[1].find("Mitteilung 2/4\nAlpha (") == 0 && !has(messages[1], "Br\xC3\xA4uhang"));
  assert(messages[2].find("Mitteilung 3/4\nBr\xC3\xA4uhang (") == 0 && !has(messages[2], "Alpha"));
  assert(messages[3].find("Mitteilung 4/4\nHinweis: Ohne eigene Ortsprognose") == 0);
  for (int site = 1; site <= 2; ++site) {
    assert(has(messages[site], "09\xE2\x80\x93" "10 Uhr") && has(messages[site], "19\xE2\x80\x93" "20 Uhr"));
    assert(has(messages[site], "keine Flugfreigabe"));
  }
  assert(blocksOf(messages, NTFY_MESSAGE_BYTES) == blocks);
  // A single message has no numbering.
  assert(ntfyMessages({"Nur eine"}) == std::vector<std::string>{"Nur eine"});
  assert(ntfyMessages({}).empty() && ntfyMessages({"", ""}).empty());

  // A site that does not fit one message continues at a line break; every
  // piece says which site it belongs to. Tried at many sizes (every line of
  // the report still fits a piece), so that the cut falls everywhere.
  for (size_t limit = 450; limit <= 900; ++limit) {
    messages = ntfyMessages(blocks, limit);
    assert(blocksOf(messages, limit) == blocks);
    bool continued = false;
    for (const std::string& message : messages)
      continued = continued || (has(message, "\nTeil 2/") &&
                                has(message, " von: Alpha (6 km, Start S-SSW)\n"));
    assert(continued || limit > 700);
  }

  // One line longer than a message: cut between characters, nothing dropped.
  std::string line = "Kopf";
  for (int i = 0; i < 300; ++i) line += "\xF0\x9F\x8C\xA6\xEF\xB8\x8F\xC3\xA4\"<&\\";
  for (size_t limit = 256; limit <= 300; ++limit) {
    messages = ntfyMessages({line}, limit);
    std::string all;
    for (const std::string& message : messages) {
      assert(validUtf8(message) && ntfyWireBytes(message) <= limit);
      all += afterFirstLine(afterFirstLine(message));
    }
    assert(all == line && messages.size() > 10);
  }
  // A very long first line is shortened in the label only, on a character.
  std::string longName(400, 'x');
  longName += "\xC3\xA4\nZeile\nZeile";
  messages = ntfyMessages({longName + std::string(600, 'y')}, 400);
  assert(has(messages[1], "\xE2\x80\xA6\n") && validUtf8(messages[1]));

  // There is no upper number of messages.
  std::vector<std::string> many(400, std::string(200, 'x'));
  messages = ntfyMessages(many, 400);
  assert(messages.size() == 400 && messages[399].compare(0, 19, "Mitteilung 400/400\n") == 0);
}

std::string withoutBreaks(const std::string& text) {
  std::string plain;
  for (const char c : text) if (c != '\n') plain += c;
  return plain;
}

// Random reports through both packers: no message above the limit, no broken
// character, nothing lost, nothing twice, no two blocks in one message.
void testRandomReports() {
  const char* pieces[] = {"a", "Wind", " ", " ", "\xC3\xA4", "\xC3\x9F", "\xE2\x80\x93", "\xC2\xB7",
                          "\xE2\x9B\x85", "\xF0\x9F\x8C\xA6\xEF\xB8\x8F", "\xE2\x9D\x93", "\"", "\\",
                          "<", ">", "&", "\t", "12", "km/h", "(", ")"};
  const int kinds = int(sizeof(pieces)/sizeof(pieces[0]));
  uint32_t seed = 12345;
  const auto next = [&](uint32_t below) {
    seed = seed*1664525u + 1013904223u;
    return (seed >> 8) % below;
  };
  for (int round = 0; round < 3000; ++round) {
    std::vector<std::string> blocks;
    const int count = 1 + int(next(8));
    for (int b = 0; b < count; ++b) {
      std::string block;
      char name[40];
      snprintf(name, sizeof(name), "Gel\xC3\xA4nde %d-%d", round, b);  // unlike any other block
      block = name;
      const int lines = int(next(40));
      for (int l = 0; l < lines; ++l) {
        block += '\n';
        const int words = int(next(30));  // also empty lines
        for (int w = 0; w < words; ++w) block += pieces[next(kinds)];
      }
      block += "\nEnde.";  // outer line breaks are no content, see below
      blocks.push_back(block);
    }
    const size_t limit = 700 + next(700);
    // One message per block; every line fits, so the blocks come back exactly.
    const std::vector<std::string> messages = ntfyMessages(blocks, limit);
    assert(messages.size() >= blocks.size());
    assert(blocksOf(messages, limit) == blocks);
    for (const std::string& message : messages) {
      size_t names = 0;
      for (size_t at = message.find("Gel\xC3\xA4nde "); at != std::string::npos;
           at = message.find("Gel\xC3\xA4nde ", at+1)) ++names;
      assert(names <= 2);  // the block's own name, and once more in a continuation label
    }
    // Packed: the same text, in order, when the numbering and the breaks are taken out.
    const std::vector<std::string> parts = ntfyParts(blocks, limit);
    std::string packed, plain;
    for (const std::string& part : parts) {
      assert(validUtf8(part) && ntfyWireBytes(part) <= limit);
      packed += withoutBreaks(parts.size() > 1 ? afterFirstLine(part) : part);
    }
    for (const std::string& block : blocks) plain += withoutBreaks(block);
    assert(packed == plain);
  }
  // Line breaks around a block are dropped (the server trims them), no more.
  assert(ntfyMessages({"\n\nEins\nZwei\n\n", "\n", "Drei"}) ==
         (std::vector<std::string>{"Mitteilung 1/2\nEins\nZwei", "Mitteilung 2/2\nDrei"}));
  // Limits down to the smallest allowed, with lines longer than a message.
  for (size_t limit = 256; limit < 420; ++limit) {
    std::string block = "Kopf";
    for (int i = 0; i < 40; ++i) {
      block += i % 7 ? "" : "\n";
      for (int w = 0; w < 25; ++w) block += pieces[next(kinds)];
    }
    std::string all;
    for (const std::string& message : ntfyMessages({block, "Ende"}, limit)) {
      assert(validUtf8(message) && ntfyWireBytes(message) <= limit);
      const std::string body = afterFirstLine(message);
      all += withoutBreaks(body.compare(0, 5, "Teil ") ? body : afterFirstLine(body));
    }
    assert(all == withoutBreaks(block) + "Ende");
  }
}

// What the server's push JSON costs, and ntfyParts for the other answers.
void testParts() {
  assert(ntfyWireBytes("") == 0 && ntfyWireBytes("abc") == 3);
  assert(ntfyWireBytes("a\nb\tc\r") == 9 && ntfyWireBytes("\"\\") == 4);
  assert(ntfyWireBytes("<>&") == 18 && ntfyWireBytes("\x01") == 6);
  assert(ntfyWireBytes("\xC3\xA4\xE2\x80\x93\xF0\x9F\x8C\xA6\xEF\xB8\x8F") == 12);

  std::vector<std::string> blocks = {"Kopf", std::string(500, 'a'), std::string(500, 'b'),
                                     std::string(500, 'c')};
  std::vector<std::string> parts = ntfyParts(blocks);
  assert(parts.size() == 2 && parts[0].compare(0, 9, "Teil 1/2\n") == 0);
  for (const std::string& part : parts) assert(ntfyWireBytes(part) <= NTFY_MESSAGE_BYTES);
  assert(ntfyParts({"Eins", "Zwei"}) == std::vector<std::string>{"Eins\n\nZwei"});
  // Line breaks count twice: the same bytes with many breaks need more parts.
  const std::vector<std::string> breaks(3, std::string(350, '\n') + "x");
  assert(ntfyParts(breaks).size() == 3 && ntfyParts({std::string(1053, 'x')}).size() == 1);

  // One block longer than a message continues at a line break, never inside a character.
  std::string longBlock;
  for (int i = 0; i < 60; ++i) longBlock += "Gel\xC3\xA4nde \xE2\x9B\x85 Zeile\n";
  parts = ntfyParts({longBlock}, 400);
  assert(parts.size() > 1);
  size_t count = 0;
  for (const std::string& part : parts) {
    assert(ntfyWireBytes(part) <= 400 && validUtf8(part));
    for (size_t at = part.find("Zeile"); at != std::string::npos; at = part.find("Zeile", at+1)) ++count;
  }
  assert(count == 60);

  // There is no upper number of parts: everything arrives.
  std::vector<std::string> many(400, std::string(200, 'x'));
  parts = ntfyParts(many, 400);
  assert(parts.size() == 400 && parts[399].compare(0, 13, "Teil 400/400\n") == 0);
  for (const std::string& part : parts) assert(part.size() <= 400 && part.size() >= 200);
  assert(ntfyParts({}).empty());

  // A plain text: split between paragraphs, complete.
  const std::string help = ntfyHelp();
  parts = ntfyTextParts(help);
  assert(parts.size() == 2);
  std::string all;
  for (size_t i = 0; i < parts.size(); ++i) {
    assert(ntfyWireBytes(parts[i]) <= NTFY_MESSAGE_BYTES && validUtf8(parts[i]));
    all += (i ? "\n\n" : "") + afterFirstLine(parts[i]);
  }
  assert(all == help);
  assert(ntfyTextParts("Kurz.") == std::vector<std::string>{"Kurz."});
}
}  // namespace

// Sources of the judged wind in the ntfy answer: "*" the site's ground wind,
// "**" the station's wind of the same hour, "?" a last value older than
// three hours. Marked hours are judged; missing ones are named as missing.
void testSources() {
  SitesSelection chosen = selection();
  chosen.checkedCount = 3;  // Alpha (S, SSW), Bräuhang (N), Charlie (N)
  SiteForecast local[2] = {forecastFor(0, MORNING-600), forecastFor(1, MORNING-4*3600)};
  // Alpha: 09 h the wind at launch height, 10 h only its ground wind,
  // 11 h nothing of its own.
  set(local[0], 0, 9, 180, 15, 23, 2);
  set(local[0], 0, 10, 180, 14, 21, 2);
  local[0].timeline.days[0].hours[1].launchBasis = LaunchBasis::Ground;
  // Bräuhang, four hours old: ground wind at 15 h, nothing at 16 h.
  set(local[1], 0, 15, 0, 20, 25, 0);
  local[1].timeline.days[0].hours[6].launchBasis = LaunchBasis::Ground;

  StationWinds station;
  station.available = station.timeline.available = true;
  station.fetchedAt = MORNING - 1800;  // 07:30
  station.utcOffset = 3600;
  strcpy(station.timeline.days[0].date, "2023-11-15");
  strcpy(station.timeline.days[1].date, "2023-11-16");
  // The station's hours: 11 h south 16/24, 16 h north 18/27, 12 h north.
  station.timeline.days[0].hours[2].wind = wind(180, 16, 24);
  station.timeline.days[0].hours[7].wind = wind(0, 18, 27);
  station.timeline.days[0].hours[3].wind = wind(0, 19, 28);
  station.timeline.days[0].hours[2].weatherCode = 61;  // never the site's weather

  std::vector<std::string> blocks;
  sitesReport(chosen, true, LAT, LON, local, 2, MORNING, 0, blocks, &station);
  const std::string text = joined(blocks);
  // Charlie has no forecast of its own: judged by the station's wind alone.
  assert(has(blocks[0], "3 von 3 ausgew\xC3\xA4hlten"));
  assert(has(blocks[0], "* = Bodenwind des Gel\xC3\xA4ndes statt Starth\xC3\xB6henwind."));
  assert(has(blocks[0], "** = Wind vom Wetterbericht des Stationsorts."));
  assert(has(blocks[0], "? = letzter Wert, \xC3\xA4lter als 3 h."));
  assert(has(blocks[0], "unsicherer") && has(blocks[0], "keine Flugfreigabe"));
  std::string alpha, brau, charlie;
  for (const std::string& block : blocks) {
    if (block.rfind("Alpha", 0) == 0) alpha = block;
    if (block.rfind("Br\xC3\xA4uhang", 0) == 0) brau = block;
    if (block.rfind("Charlie", 0) == 0) charlie = block;
  }
  assert(has(alpha, "3 passende Stunden"));
  assert(has(alpha, "\xC2\xB7 S Wind 15 \xC2\xB7 B\xC3\xB6" "en 23 km/h"));       // unmarked
  assert(has(alpha, "\xC2\xB7 S Wind 14* \xC2\xB7 B\xC3\xB6" "en 21* km/h"));     // ground wind
  // 11 h: the station's wind, direction and gust together, the weather unknown.
  assert(has(alpha, "11\xE2\x80\x93" "12 Uhr \xE2\x9D\x93 Wetter unbekannt \xC2\xB7 S Wind 16** \xC2\xB7 "
                    "B\xC3\xB6" "en 24** km/h"));
  assert(!has(alpha, "Regen"));
  assert(has(alpha, "* = Wind in Startplatzh\xC3\xB6he nicht berechenbar") &&
         has(alpha, "** = kein Wind des Gel\xC3\xA4ndes") &&
         has(alpha, "Stationsort von 07:30 Uhr"));
  assert(!has(alpha, "\xC3\xA4lter") && !has(alpha, "*?"));
  // 12 h: the station's north wind is judged and does not fit Alpha: not listed.
  assert(!has(alpha, "12\xE2\x80\x93" "13 Uhr"));
  assert(has(alpha, "Ohne Winddaten (nicht bewertet): 13, 14, 15, 17, 18, 19 Uhr"));
  // Bräuhang: its old ground wind keeps both marks, the fresh station hours none of "?".
  assert(has(brau, "15\xE2\x80\x93" "16 Uhr") && has(brau, "N Wind 20*? \xC2\xB7 B\xC3\xB6" "en 25*? km/h"));
  assert(has(brau, "N Wind 18** \xC2\xB7 B\xC3\xB6" "en 27** km/h") && !has(brau, "**?"));
  assert(has(brau, "N Wind 19** \xC2\xB7 B\xC3\xB6" "en 28** km/h"));
  assert(has(brau, "? = letzter geladener Wert, \xC3\xA4lter als 3 h."));
  // Charlie: only station hours, said so.
  assert(has(charlie, "2 passende Stunden \xC2\xB7 ? keine eigene Ortsprognose geladen"));
  assert(has(charlie, "N Wind 19** \xC2\xB7 B\xC3\xB6" "en 28** km/h") && !has(charlie, "Wind 16"));
  assert(has(charlie, "Wind f\xC3\xBCr Startplatzh\xC3\xB6he gesch\xC3\xA4tzt") &&
         has(charlie, "keine Flugfreigabe"));
  assert(!has(text, "Ohne eigene Ortsprognose"));
  for (const std::string& message : ntfyMessages(blocks))
    assert(ntfyWireBytes(message) <= NTFY_MESSAGE_BYTES);

  // A station forecast older than three hours stands in for nothing: the
  // hours are missing again and Charlie is named as not judged.
  station.fetchedAt = MORNING - FORECAST_VALID_SECONDS - 1;
  sitesReport(chosen, true, LAT, LON, local, 2, MORNING, 0, blocks, &station);
  const std::string stale = joined(blocks);
  assert(!has(stale, "**") && has(blocks[0], "2 von 3 ausgew\xC3\xA4hlten"));
  assert(has(stale, "Ohne eigene Ortsprognose, nicht bewertet (1):\nCharlie"));
  assert(has(stale, "Wind 14* ") && has(stale, "Wind 20*? "));
  // Another time zone at the station: its hours are other hours.
  station.fetchedAt = MORNING - 1800;
  station.utcOffset = 7200;
  sitesReport(chosen, true, LAT, LON, local, 2, MORNING, 0, blocks, &station);
  for (const std::string& block : blocks) {
    // Sites with their own forecast take nothing from it; Charlie, which has
    // only the station's hours, is shown in the station's time.
    if (block.rfind("Alpha", 0) == 0 || block.rfind("Br\xC3\xA4uhang", 0) == 0)
      assert(!has(block, "**"));
    if (block.rfind("Charlie", 0) == 0) assert(has(block, "**") && has(block, "Ortszeit"));
    assert(!has(block, "UTC"));
  }
  assert(has(blocks[0], "Ortszeit des jeweiligen Gel\xC3\xA4ndes"));
  // Without station winds nothing changes for sites with their own values.
  sitesReport(chosen, true, LAT, LON, local, 2, MORNING, 0, blocks);
  assert(has(joined(blocks), "Wind 14* ") && !has(joined(blocks), "**"));
  // Tomorrow: the station has the day but no hour: nothing is invented.
  sitesReport(chosen, true, LAT, LON, local, 2, MORNING, 1, blocks, &station);
  assert(!has(joined(blocks), "**") && has(blocks[0], "0 von 3"));
}

int main() {
  testSources();
  testReport();
  testSunsetReport();
  testRefusals();
  testMessages();
  testRandomReports();
  testParts();
  printf("sites report ok\n");
}
