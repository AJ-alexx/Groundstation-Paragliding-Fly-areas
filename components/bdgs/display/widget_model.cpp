#include "widget_model.h"

#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace flat {

bool sameWidget(const WidgetConfig& a, const WidgetConfig& b) {
  return a.station == b.station && a.provider == b.provider && a.minutes == b.minutes && a.style == b.style &&
      a.unit == b.unit && !strcmp(a.timezone, b.timezone);
}

bool validTimezone(const char* zone) {
  const size_t length = strlen(zone);
  if (!length || length > 40 || zone[0] == '/' || zone[length-1] == '/' ||
      strstr(zone, "..") || strstr(zone, "//")) return false;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(zone); *p; ++p)
    if (!isalnum(*p) && *p != '/' && *p != '_' && *p != '-' && *p != '+') return false;
  return true;
}

bool widgetStationId(const char* text, uint32_t& station) {
  station = 0;
  if (*text == 'w' || *text == 'W') ++text;
  if (!*text) return false;
  while (*text) {
    if (*text < '0' || *text > '9') return false;
    const unsigned digit = *text++-'0';
    if (station > (UINT32_MAX-digit)/10) return false;
    station = station*10+digit;
  }
  return station != 0;
}

bool widgetUrl(const WidgetConfig& config, char* output, size_t capacity) {
  if (config.provider == 1 || config.provider == 2) {
    if (!config.station || !capacity) return false;
    const int length = config.provider == 1
        ? snprintf(output, capacity, "https://api.holfuy.com/?s=%lu&info",
                   static_cast<unsigned long>(config.station))
        : snprintf(output, capacity, "https://api.pioupiou.fr/v1/live/%lu",
                   static_cast<unsigned long>(config.station));
    return length > 0 && static_cast<size_t>(length) < capacity;
  }
  if (config.provider != 0) return false;
  if (!config.station || config.style > 3 || config.unit > 2 ||
      config.minutes < 30 || config.minutes > 360 || config.minutes % 30 ||
      !validTimezone(config.timezone)) return false;
  char zone[123];
  size_t used = 0;
  for (const char* p = config.timezone; *p; ++p) {
    if (*p == '+') { memcpy(zone+used, "%2B", 3); used += 3; }
    else zone[used++] = *p;
  }
  zone[used] = '\0';
  const char* units[] = {"kmh", "kt", "ms"};
  const int length = snprintf(output, capacity,
      "https://breezedude.de/widget/%lu.svg?style=%s&theme=light&t=%u&unit=%s&lang=de&tz=%s",
      static_cast<unsigned long>(config.station), (config.style & 1) ? "rose" : "timeline",
      unsigned(config.minutes), units[config.unit], zone);
  return length > 0 && static_cast<size_t>(length) < capacity;
}

uint8_t displayGroup(DisplayPageKind kind) {
  return kind == DisplayPageKind::ReceptionIntro ? GROUP_RECEPTION :
      kind == DisplayPageKind::StationsIntro ? GROUP_STATIONS :
      kind == DisplayPageKind::WeatherIntro ? GROUP_WEATHER :
      kind == DisplayPageKind::SitesIntro ? GROUP_SITES :
      kind == DisplayPageKind::CompassIntro ? GROUP_COMPASS :
      kind == DisplayPageKind::DhvIntro ? GROUP_DHV : 0;
}

uint8_t displayContentGroup(DisplayPageKind kind) {
  switch (kind) {
    case DisplayPageKind::Radar: case DisplayPageKind::Ogn: return GROUP_RECEPTION;
    case DisplayPageKind::Widgets: return GROUP_STATIONS;
    case DisplayPageKind::Forecast: case DisplayPageKind::Clouds: return GROUP_WEATHER;
    case DisplayPageKind::Sites: return GROUP_SITES;
    case DisplayPageKind::Rose: case DisplayPageKind::SiteList: return GROUP_COMPASS;
    case DisplayPageKind::Dhv: return GROUP_DHV;
    default: return 0;
  }
}

DisplayPageKind displayGroupImage(uint8_t group) {
  return group == GROUP_RECEPTION ? DisplayPageKind::ReceptionIntro :
      group == GROUP_STATIONS ? DisplayPageKind::StationsIntro :
      group == GROUP_WEATHER ? DisplayPageKind::WeatherIntro :
      group == GROUP_SITES ? DisplayPageKind::SitesIntro :
      group == GROUP_COMPASS ? DisplayPageKind::CompassIntro :
      group == GROUP_DHV ? DisplayPageKind::DhvIntro : DisplayPageKind::Empty;
}

const char* displayGroupName(uint8_t group) {
  return group == GROUP_RECEPTION ? "Empfang" :
      group == GROUP_STATIONS ? "Wetterstationen" :
      group == GROUP_WEATHER ? "Wetterbericht" :
      group == GROUP_SITES ? "Fluggel\u00e4nde" :
      group == GROUP_COMPASS ? "Kompass Fluggebiete" :
      group == GROUP_DHV ? "DHV-XC" : "";
}

WidgetPage widgetPage(const WidgetSettings& config, int targetCount, uint32_t elapsedMs, int ognCount,
                      int dhvPages, int sitesPages, uint8_t closedGroups, bool manual,
                      int rosePages, bool sitesEnabled, uint8_t enabledGroups) {
  WidgetPage page;
  if (targetCount) { page.kind = DisplayPageKind::Radar; return page; }
  int eligible[MAX_WIDGETS], count = 0;
  for (int i = 0; i < MAX_WIDGETS; ++i)
    if (config.slots[i].station) eligible[count++] = i;
  const int size = config.grid ? WIDGET_PAGE_SIZE : 1;
  int widgetPages = (count+size-1)/size;
  int forecastPages = !config.forecast ? 0 :
      config.forecastView == ForecastView::Alternating ? 2 : 1;
  int cloudPages = (config.hiddenPages & HIDE_CLOUDS) ? 0 : 1;
  // A group switched off in the settings has neither image nor pages.
  if (!(enabledGroups & GROUP_STATIONS)) widgetPages = 0;
  if (!(enabledGroups & GROUP_WEATHER)) forecastPages = cloudPages = 0;
  if (!(enabledGroups & GROUP_SITES)) { sitesPages = 0; sitesEnabled = false; }
  if (!(enabledGroups & GROUP_COMPASS)) rosePages = 0;
  if (!(enabledGroups & GROUP_DHV)) dhvPages = 0;
  // Every group with pages has its image, open or closed.
  const bool stationsImage = widgetPages != 0;
  const bool weatherImage = forecastPages+cloudPages != 0;
  // The launch-sites image stays while the feature is on: without a list
  // page it is the only place that says why.
  const bool sitesImage = sitesPages || sitesEnabled;
  const bool dhvImage = dhvPages != 0;
  const bool compassImage = rosePages != 0;  // the wind rose of the launch sites
  if (closedGroups & GROUP_STATIONS) widgetPages = 0;
  if (closedGroups & GROUP_WEATHER) forecastPages = cloudPages = 0;
  if (sitesImage && (closedGroups & GROUP_SITES)) sitesPages = 0;
  if (dhvImage && (closedGroups & GROUP_DHV)) dhvPages = 0;
  if (closedGroups & GROUP_COMPASS) rosePages = 0;
  // Manual paging places the reception image itself, after radar and OGN.
  const int receptionIntro = manual || !(enabledGroups & GROUP_RECEPTION) ? 0 : 1;
  // Paging manually, the image returns after the last page of an open
  // group, so the group can be closed right after looking through it.
  const int stationsEnd = manual && stationsImage && widgetPages ? 1 : 0;
  const int weatherEnd = manual && weatherImage && forecastPages+cloudPages ? 1 : 0;
  const int sitesEnd = manual && sitesImage && sitesPages ? 1 : 0;
  const int dhvEnd = manual && dhvImage && dhvPages ? 1 : 0;
  const int compassEnd = manual && compassImage && rosePages ? 1 : 0;
  const int ognPages = ognCount ? 1 : 0;
  // The launch-sites page follows the weather pages (forecast, then cloud
  // layers); with the forecast disabled it simply moves up like every other
  // optional page.
  const int stationsFirst = receptionIntro;
  const int widgetFirst = stationsFirst + (stationsImage ? 1 : 0);
  const int weatherFirst = widgetFirst + widgetPages + stationsEnd;
  const int forecastFirst = weatherFirst + (weatherImage ? 1 : 0);
  const int sitesFirst = forecastFirst + forecastPages + cloudPages + weatherEnd;
  const int sitePagesFirst = sitesFirst + (sitesImage ? 1 : 0);
  const int compassFirst = sitePagesFirst + sitesPages + sitesEnd;
  const int rosePagesFirst = compassFirst + (compassImage ? 1 : 0);
  const int ognFirst = rosePagesFirst + rosePages + compassEnd;
  const int dhvFirst = ognFirst + ognPages;
  const int dhvPagesFirst = dhvFirst + (dhvImage ? 1 : 0);
  const int clockFirst = dhvPagesFirst + dhvPages + dhvEnd;
  page.pages = std::max(1, clockFirst + (config.clock ? 1 : 0));
  // Nothing to show: an empty page, never a widget page without widgets.
  if (clockFirst + (config.clock ? 1 : 0) == 0) return page;
  const uint32_t interval = std::max(10u, unsigned(config.intervalSeconds))*1000;
  page.index = (elapsedMs/interval) % page.pages;
  const int index = page.index;
  if (index < stationsFirst) {
    page.kind = DisplayPageKind::ReceptionIntro;
  } else if (index < weatherFirst) {
    const int widget = index-widgetFirst;
    if (widget < 0 || widget >= widgetPages) page.kind = DisplayPageKind::StationsIntro;
    else {
      page.kind = DisplayPageKind::Widgets;
      for (int i = widget*size; i < std::min(count, (widget+1)*size); ++i)
        page.slots[page.count++] = eligible[i];
    }
  } else if (index < sitesFirst) {
    const int weather = index-forecastFirst;
    if (weather < 0 || weather >= forecastPages+cloudPages) {
      page.kind = DisplayPageKind::WeatherIntro;
    } else if (weather < forecastPages) {
      page.kind = DisplayPageKind::Forecast;
      page.forecastView = config.forecastView == ForecastView::Alternating ?
          (weather == 0 ? ForecastView::Daily : ForecastView::Periods) : config.forecastView;
    } else {
      page.kind = DisplayPageKind::Clouds;
    }
  } else if (index >= compassFirst && index < ognFirst) {
    const int rose = index-rosePagesFirst;
    page.kind = rose < 0 || rose >= rosePages ? DisplayPageKind::CompassIntro : DisplayPageKind::Rose;
    if (page.kind == DisplayPageKind::Rose) page.sites = rose;  // page within the compass group
  } else if (index < compassFirst) {
    const int site = index-sitePagesFirst;
    if (site < 0 || site >= sitesPages) page.kind = DisplayPageKind::SitesIntro;
    else {
      page.kind = DisplayPageKind::Sites;
      page.sites = site;
    }
  } else if (index < dhvFirst) {
    page.kind = DisplayPageKind::Ogn;
  } else if (index < clockFirst) {
    const int club = index-dhvPagesFirst;
    if (club < 0 || club >= dhvPages) page.kind = DisplayPageKind::DhvIntro;
    else {
      page.kind = DisplayPageKind::Dhv;
      page.dhv = club;
    }
  } else if (config.clock) {
    page.kind = DisplayPageKind::Clock;
  }
  return page;
}

}  // namespace flat
