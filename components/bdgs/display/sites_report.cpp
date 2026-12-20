#include "sites_report.h"

#include <algorithm>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace flat {
namespace {

struct Entry {
  int passing = 0;
  std::string text;
};

std::string format(const char* pattern, ...) __attribute__((format(printf, 1, 2)));
std::string format(const char* pattern, ...) {
  // Sized to the text, so that no name or list is ever cut.
  va_list arguments, again;
  va_start(arguments, pattern);
  va_copy(again, arguments);
  const int length = vsnprintf(nullptr, 0, pattern, arguments);
  va_end(arguments);
  std::string text(length > 0 ? size_t(length) : 0, '\0');
  if (length > 0) vsnprintf(&text[0], size_t(length)+1, pattern, again);
  va_end(again);
  return text;
}

struct tm localDate(int64_t stamp, int32_t utcOffset) {
  const time_t local = static_cast<time_t>(stamp + utcOffset);
  struct tm date = {};
  gmtime_r(&local, &date);
  return date;
}

void addName(std::string& list, int& count, const char* name) {
  // Ten names a line, so a long list can continue in the next message.
  if (count) list += count % 10 ? ", " : ",\n";
  list += name;
  ++count;
}

void addHour(std::string& list, int hour) {
  if (!list.empty()) list += ", ";
  list += format("%02d", hour);
}

const SiteForecast* forecastOf(const EffectiveSite& site, const SiteForecast* forecasts,
                               int count) {
  for (int i = 0; i < count; ++i)
    if (forecasts[i].id == site.id && forecasts[i].latE6 == site.latE6 &&
        forecasts[i].lonE6 == site.lonE6 && forecasts[i].elevationM == site.elevationM)
      return &forecasts[i];
  return nullptr;
}

}  // namespace

const char* weatherSymbol(int code, bool night) {
  if (code < 0 || !knownWeatherCode(code)) return "\xE2\x9D\x93";            // question mark
  if (code >= 95) return "\xE2\x9B\x88\xEF\xB8\x8F";                         // thunderstorm
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return "\xF0\x9F\x8C\xA8\xEF\xB8\x8F";
  if (code >= 80) return "\xF0\x9F\x8C\xA6\xEF\xB8\x8F";                     // showers
  if (code >= 51) return "\xF0\x9F\x8C\xA7\xEF\xB8\x8F";                     // rain, drizzle
  if (code >= 45) return "\xF0\x9F\x8C\xAB\xEF\xB8\x8F";                     // fog
  if (code == 3) return "\xE2\x98\x81\xEF\xB8\x8F";                          // overcast
  if (night) return code == 2 ? "\xE2\x98\x81\xEF\xB8\x8F" : "\xF0\x9F\x8C\x99";  // cloud, moon
  if (code == 2) return "\xE2\x9B\x85";                                      // sun behind cloud
  if (code == 1) return "\xF0\x9F\x8C\xA4\xEF\xB8\x8F";                      // mostly sunny
  return "\xE2\x98\x80\xEF\xB8\x8F";                                         // sun
}

const char* weatherWords(int code, bool night) {
  if (code < 0 || !knownWeatherCode(code)) return "Wetter unbekannt";
  if (night && code == 0) return "Klar";
  if (night && code == 1) return "Meist klar";
  return weatherText(code);
}

void sitesReport(const SitesSelection& selection, bool stationValid, double lat, double lon,
                 const SiteForecast* forecasts, int forecastCount, int64_t now, int day,
                 std::vector<std::string>& blocks, const StationWinds* station,
                 const SunsetForecast* sunsets, int32_t stationOffset) {
  blocks.clear();
  const bool today = day == 0;
  const std::string title = today ? "Fluggel\xC3\xA4nde heute" : "Fluggel\xC3\xA4nde morgen";
  const auto only = [&](const char* reason) { blocks.push_back(title + ": " + reason); };
  if (now < 1700000000) return only("Die Station hat noch keine Uhrzeit.");
  if (!selection.enabled)
    return only("Die Fluggel\xC3\xA4nde-Seiten sind in den Einstellungen ausgeschaltet.");
  if (!stationValid)
    return only("Die Stationskoordinaten fehlen; ohne sie ist die Auswahl im Umkreis unbekannt.");
  if (!selection.limitsConfigured ||
      !validSiteLimits(selection.minWind, selection.maxWind, selection.maxGust))
    return only("Es sind noch keine Windgrenzen eingestellt, deshalb wird kein Gel\xC3\xA4nde bewertet.");
  std::vector<ActiveSite> active(SITES_MAX_ACTIVE);
  const int count = sitesActive(selection, lat, lon, active.data(), SITES_MAX_ACTIVE);
  if (!count) return only("Es ist kein Gel\xC3\xA4nde ausgew\xC3\xA4hlt.");

  std::vector<Entry> entries;
  std::string noForecast, noDay, noDirections, pastOnly;
  int noForecastCount = 0, noDayCount = 0, noDirectionsCount = 0, pastOnlyCount = 0;
  int shown = 0, judged = 0, old = 0;
  bool anyGround = false, anyStation = false;
  // The station's winds only stand in while they are not older than 3 hours.
  if (station && (!station->available || station->fetchedAt <= 0 || now < station->fetchedAt ||
                  now - station->fetchedAt > FORECAST_VALID_SECONDS)) station = nullptr;
  bool haveOffset = false;
  char shownDate[16] = "";
  int firstHour = SITES_TODAY_FIRST_HOUR;
  for (int i = 0; i < count; ++i) {
    const EffectiveSite site = sitesEffectiveByIndex(active[i].index);
    if ((site.kind == SITE_SLOPE && (selection.hiddenKinds & SITE_HIDE_SLOPE)) ||
        (site.kind == SITE_TOWING && (selection.hiddenKinds & SITE_HIDE_TOWING)))
      continue;  // a kind the user switched off: not judged, not counted, not mentioned
    ++shown;
    if (!site.directions) { addName(noDirections, noDirectionsCount, site.name); continue; }
    const SiteForecast* local = forecastOf(site, forecasts, forecastCount);
    if (local && (!local->forecast.available || !local->timeline.available)) local = nullptr;
    // Without a forecast of its own a site is judged by the station's wind
    // ("**"), in the station's time; without that either it is not judged.
    if (!local && !station) {
      addName(noForecast, noForecastCount, site.name);
      continue;
    }
    const int32_t siteOffset = local ? local->forecast.utcOffset : station->utcOffset;
    haveOffset = true;
    // The wanted calendar day and the running hour in the site's own time.
    const struct tm nowLocal = localDate(now, siteOffset);
    const struct tm wanted = localDate(now + (today ? 0 : 86400), siteOffset);
    char date[11], siteDate[16];
    strftime(date, sizeof(date), "%Y-%m-%d", &wanted);
    const int sunset = selection.considerSunset && sunsets
        ? sunsetMinute(*sunsets, date, siteOffset, stationOffset) : -1;
    strftime(siteDate, sizeof(siteDate), "%d.%m.%Y", &wanted);
    if (!shownDate[0]) strftime(shownDate, sizeof(shownDate), "%d.%m.%Y", &wanted);
    const SiteForecastDay* hours = nullptr;
    if (local)
      for (const SiteForecastDay& candidate : local->timeline.days)
        if (!strcmp(candidate.date, date)) hours = &candidate;
    bool stationDay = false;
    if (station)
      for (const SiteForecastDay& candidate : station->timeline.days)
        stationDay |= !strcmp(candidate.date, date);
    if (!hours && !stationDay) {
      addName(local ? noDay : noForecast, local ? noDayCount : noForecastCount, site.name);
      continue;
    }
    const auto aged = [now](int64_t fetched) {
      return now < fetched || now - fetched > FORECAST_VALID_SECONDS;
    };
    const bool stale = local && (aged(local->forecast.fetchedAt) ||
        (local->launchFetchedAt && aged(local->launchFetchedAt)));
    ++judged;
    const int from = today ? std::max(SITES_TODAY_FIRST_HOUR, nowLocal.tm_hour)
                           : SITES_TODAY_FIRST_HOUR;
    if (today && judged == 1) firstHour = from;
    Entry entry;
    std::string lines, noWind, noGust;
    int past = 0;
    bool unknownWeather = false, groundUsed = false, stationUsed = false;
    for (int h = 0; h < SITES_TODAY_HOURS; ++h) {
      const int hour = SITES_TODAY_FIRST_HOUR + h;
      const int index = hour - SITE_FORECAST_FIRST_HOUR;
      const SiteForecastHour value = siteShownHour(hours ? &hours->hours[index] : nullptr, stale,
                                                   date, index, local ? siteOffset : INT32_MIN,
                                                   station, now);
      const SiteHourCheck check = siteHourCheck(value, site.directions, selection);
      if (sunset >= 0 && (hour*60 >= sunset ||
          (today && hour == nowLocal.tm_hour && nowLocal.tm_hour*60 + nowLocal.tm_min >= sunset)))
        continue;
      if (hour < from) { past += check.flyable(); continue; }
      if (check.state == SlotState::Missing) { addHour(noWind, hour); continue; }
      if (check.state == SlotState::GustMissing) { addHour(noGust, hour); continue; }
      if (!check.flyable()) continue;
      ++entry.passing;
      const bool known = value.weatherCode >= 0 && knownWeatherCode(value.weatherCode);
      unknownWeather |= !known;
      // Wind, direction and gust of one source; its marks go with both numbers.
      const std::string mark = std::string(launchBasisMark(value.launchBasis)) +
          (value.launchOld ? "?" : "");
      anyGround |= groundUsed |= value.launchBasis == LaunchBasis::Ground;
      anyStation |= stationUsed |= value.launchBasis == LaunchBasis::Station;
      const std::string interval = sunset > hour*60 && sunset < (hour+1)*60
          ? format("%02d:00\xE2\x80\x93%02d:%02d", hour, sunset/60, sunset%60)
          : format("%02d\xE2\x80\x93%02d", hour, hour+1);
      lines += format("\n%s Uhr %s %s \xC2\xB7 %s Wind %ld%s \xC2\xB7 B\xC3\xB6" "en %ld%s km/h",
                      interval.c_str(), weatherSymbol(value.weatherCode, value.night),
                      weatherWords(value.weatherCode, value.night),
                      siteSectorName(siteWindSector(value.launch.direction)),
                      lroundf(value.launch.speed), mark.c_str(),
                      lroundf(value.launch.gust), mark.c_str());
    }
    if (!entry.passing) {
      if (past) addName(pastOnly, pastOnlyCount, site.name);
      continue;
    }
    old += stale;
    char fetchedText[24] = "";
    const auto clock = [&](int64_t fetched) {
      const struct tm fetchedLocal = localDate(fetched, siteOffset);
      strftime(fetchedText, sizeof(fetchedText),
               fetchedLocal.tm_yday == nowLocal.tm_yday && fetchedLocal.tm_year == nowLocal.tm_year
                   ? "%H:%M Uhr" : "%d.%m. %H:%M Uhr", &fetchedLocal);
    };
    char directions[80];
    siteDirectionsText(site.directions, directions, sizeof(directions));
    entry.text = format("%s (%.0f km, Start %s)", site.name, active[i].km, directions);
    entry.text += format("\n%s, %s", today ? "Heute" : "Morgen", siteDate);
    entry.text += format("\n%d passende %s", entry.passing,
                         entry.passing == 1 ? "Stunde" : "Stunden");
    if (local) {
      clock(local->forecast.fetchedAt);
      entry.text += format(" \xC2\xB7 Ortsprognose von %s%s", fetchedText,
                           stale ? " \xE2\x9A\xA0\xEF\xB8\x8F ? \xC3\xA4lter als 3 h" : "");
    } else {
      entry.text += " \xC2\xB7 ? keine eigene Ortsprognose geladen";
    }
    entry.text += lines;
    if (unknownWeather)
      entry.text += selection.considerRain
          ? "\n\xE2\x9D\x93 = kein Wetterwert geliefert; diese Stunde ist nur nach Wind bewertet."
          : "\n\xE2\x9D\x93 = kein Wetterwert geliefert.";
    if (!noWind.empty()) entry.text += "\nOhne Winddaten (nicht bewertet): " + noWind + " Uhr";
    if (!noGust.empty()) entry.text += "\nOhne B\xC3\xB6" "enwert (nicht bewertet): " + noGust + " Uhr";
    // Each site is its own message and has to be readable alone.
    if (groundUsed)
      entry.text += "\n* = Wind in Startplatzh\xC3\xB6he nicht berechenbar; bewertet mit dem "
          "Bodenwind der Ortsprognose.";
    if (stationUsed) {
      clock(station->fetchedAt);
      entry.text += std::string("\n** = kein Wind des Gel\xC3\xA4ndes; bewertet mit dem Wind des "
          "Wetterberichts am Stationsort von ") + fetchedText + ".";
    }
    if (stale)
      entry.text += "\n? = letzter geladener Wert, \xC3\xA4lter als 3 h.";
    entry.text += "\nWind f\xC3\xBCr Startplatzh\xC3\xB6he gesch\xC3\xA4tzt, B\xC3\xB6" "en wie gemeldet "
        "(Boden), Ortszeit. Modellprognose, keine Flugfreigabe.";
    entries.push_back(entry);
  }
  // Most passing hours first; sites arrive nearest first and keep that order.
  std::stable_sort(entries.begin(), entries.end(),
                   [](const Entry& a, const Entry& b) { return a.passing > b.passing; });

  if (!shown) return only("Es ist kein Gel\xC3\xA4nde zur Auswertung ausgew\xC3\xA4hlt.");
  std::string head = title;
  if (shownDate[0]) head += std::string(", ") + shownDate;
  head += format("\n%d von %d ausgew\xC3\xA4hlten Gel\xC3\xA4nden mit passenden Stunden.",
                 int(entries.size()), shown);
  if (entries.empty() && judged)
    head += today ? "\nKein bewertetes Gel\xC3\xA4nde hat in den verbleibenden Stunden eine "
                    "passende Stunde."
                  : "\nKein bewertetes Gel\xC3\xA4nde hat eine passende Stunde.";
  if (!entries.empty()) head += "\nJe Gel\xC3\xA4nde folgt eine eigene Mitteilung.";
  head += format("\nPassend = Wind %.0f\xE2\x80\x93%.0f km/h in Startplatzh\xC3\xB6he, "
                 "Bodenb\xC3\xB6" "en bis %.0f km/h, Wind aus einer Startrichtung%s%s.",
                 selection.minWind, selection.maxWind, selection.maxGust,
                 selection.considerSunset ? ", Sonnenuntergang aktiviert" : "",
                 selection.considerRain ? ", kein gemeldeter Regen oder Schnee" : "");
  if (anyGround || anyStation || old)
    head += std::string("\nZeichen an den Werten:") +
        (anyGround ? " * = Bodenwind des Gel\xC3\xA4ndes statt Starth\xC3\xB6henwind." : "") +
        (anyStation ? " ** = Wind vom Wetterbericht des Stationsorts." : "") +
        (old ? " ? = letzter Wert, \xC3\xA4lter als 3 h." : "") +
        " Auch diese Stunden sind nach den Grenzwerten bewertet, aber unsicherer.";
  if (haveOffset)
    head += "\nZeiten in Ortszeit des jeweiligen Gel\xC3\xA4ndes.";
  head += "\nBewertet wird 09 bis 20 Uhr; andere Stunden sind nicht verf\xC3\xBCgbar.";
  if (today && firstHour > SITES_TODAY_FIRST_HOUR)
    head += format(" Stunden vor %02d Uhr sind vorbei und nicht aufgef\xC3\xBChrt.", firstHour);
  head += "\nDie Werte sind st\xC3\xBCndliche Modellwerte der Ortsprognose des Gel\xC3\xA4ndes zum "
      "Beginn der genannten Stunde. Sie gelten nicht zugesichert f\xC3\xBCr die ganze Stunde und "
      "sind keine Flugfreigabe.";
  if (old)
    head += format("\n\xE2\x9A\xA0\xEF\xB8\x8F %d Ortsprognose%s \xC3\xA4lter als 3 Stunden.",
                   old, old == 1 ? " ist" : "n sind");
  blocks.push_back(head);
  for (const Entry& entry : entries) blocks.push_back(entry.text);

  // What could not be judged, one message per reason, each with the names.
  // Sites of a kind the user switched off are no gap and are not listed.
  if (pastOnlyCount)
    blocks.push_back(format("Hinweis: Nur in bereits vergangenen Stunden passend (%d):\n",
                            pastOnlyCount) + pastOnly);
  if (noForecastCount)
    blocks.push_back(format("Hinweis: Ohne eigene Ortsprognose, nicht bewertet (%d):\n",
                            noForecastCount) + noForecast +
                     "\nF\xC3\xBCr diese Gel\xC3\xA4nde hat die Station keine Ortsprognose geladen.");
  if (noDayCount)
    blocks.push_back(format("Hinweis: Ortsprognose enth\xC3\xA4lt diesen Tag nicht, nicht "
                            "bewertet (%d):\n", noDayCount) + noDay);
  if (noDirectionsCount)
    blocks.push_back(format("Hinweis: Ohne Startrichtungen in der Datenbank, nicht bewertet "
                            "(%d):\n", noDirectionsCount) + noDirections);
}

}  // namespace flat
