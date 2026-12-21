#pragma once

#include <stddef.h>
#include <stdint.h>

namespace flat {

constexpr int MAX_WIDGETS = 12;
constexpr int WIDGET_WIDTH = 660;
constexpr int WIDGET_HEIGHT = 336;
constexpr int WIDGET_PAGE_SIZE = 4;
constexpr uint32_t WIDGET_REFRESH_MS = 60000;
constexpr uint32_t WIDGET_STALE_MS = 900000;

struct WidgetConfig {
  uint32_t station = 0;
  uint16_t minutes = 120;
  uint8_t style = 0;  // Bit 0: windrose; bit 1: hide timeline.
  uint8_t unit = 0;
  bool page = true;  // Retained for old NVS layout; all configured stations now rotate.
  char timezone[41] = "Europe/Berlin";
  uint8_t provider = 0;  // Former tail padding; version 9 and older migrate to Breezedude.
};

enum class ForecastView : uint8_t { Daily = 0, Alternating = 1, Periods = 2 };
// Bits 2, 4 and 8 held the former switches of the wind rose and of the two
// image pages; the group switches replaced them. Stored values keep the bits.
constexpr uint8_t HIDE_CLOUDS = 1;

struct WidgetSettings {
  WidgetConfig slots[MAX_WIDGETS];
  uint16_t intervalSeconds = 30;
  uint8_t radarSlot = 0;
  bool grid = false;
  bool forecast = true;
  ForecastView forecastView = ForecastView::Periods;
  bool clock = false;
  uint8_t hiddenPages = 0;
};
// The page flags occupy old tail padding; existing NVS offsets stay intact.
static_assert(offsetof(WidgetSettings, clock) == 630 &&
              offsetof(WidgetSettings, hiddenPages) == 631 && sizeof(WidgetSettings) == 632,
              "Keep the stored widget settings layout.");

struct WidgetImage {
  const uint8_t* pixels = nullptr;
  uint32_t ageMs = 0;
  uint32_t measurementAgeMs = UINT32_MAX;
  bool loading = false;
  char error[96] = {};
};

enum class DisplayPageKind { Radar, Widgets, Forecast, Clouds, Empty, Ogn, Status, Clock, Dhv, Sites, SitesIntro, DhvIntro, ReceptionIntro, StationsIntro, WeatherIntro,
                             Rose, CompassIntro, SiteList };

// Page groups. Each has an image page on which a long button press opens or
// closes it; of a closed group only that image remains in every rotation.
// A group switched off in the settings has neither image nor pages.
constexpr uint8_t GROUP_RECEPTION = 1, GROUP_STATIONS = 2, GROUP_WEATHER = 4,
    GROUP_SITES = 8, GROUP_DHV = 16, GROUP_COMPASS = 32, GROUP_ALL = 63;
// The group whose image page this is; 0 for every other page.
uint8_t displayGroup(DisplayPageKind kind);
// The group this content page belongs to; 0 for image pages and for pages
// outside every group (clock, station overview, empty page).
uint8_t displayContentGroup(DisplayPageKind kind);
// The image page of a group.
DisplayPageKind displayGroupImage(uint8_t group);
const char* displayGroupName(uint8_t group);
struct WidgetPage {
  DisplayPageKind kind = DisplayPageKind::Empty;
  ForecastView forecastView = ForecastView::Periods;
  int slots[WIDGET_PAGE_SIZE] = {};
  int count = 0;
  int index = 0, pages = 1;
  int dhv = 0;    // page within the DHV-XC section
  int sites = 0;  // page within the launch-sites section
};

bool sameWidget(const WidgetConfig& a, const WidgetConfig& b);
bool validTimezone(const char* zone);
bool widgetStationId(const char* text, uint32_t& station);
bool widgetUrl(const WidgetConfig& config, char* output, size_t capacity);
WidgetPage widgetPage(const WidgetSettings& config, int targetCount, uint32_t elapsedMs,
                      int ognCount = 0, int dhvPages = 0, int sitesPages = 0,
                      uint8_t closedGroups = 0, bool manual = false, int rosePages = 0,
                      bool sitesEnabled = false, uint8_t enabledGroups = GROUP_ALL);

}  // namespace flat
