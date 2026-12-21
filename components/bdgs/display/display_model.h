#pragma once

#include <stddef.h>
#include <stdint.h>
#include "forecast_model.h"
#include "widget_model.h"
#include "ntfy_model.h"
#include "ogn_model.h"
#include "map_model.h"
#include "dhv_model.h"
#include "sites_model.h"
#include "refresh_model.h"

namespace flat {

constexpr int MAX_TARGETS = 20;
constexpr int MAX_WEATHER = 20;
constexpr int FAVORITES = 15;
constexpr uint32_t TARGET_TTL_MS = 180000;
constexpr uint32_t WEATHER_TTL_MS = 900000;
constexpr uint32_t REFRESH_MS = 10000;
constexpr uint32_t FULL_REFRESH_MS = 180000;
constexpr uint32_t STATIC_REFRESH_MS = 86400000;
constexpr uint32_t TRAIL_TTL_MS = 180000;
constexpr int TRAIL_POINTS = 20;

struct TrailPoint {
  float lat = 0, lon = 0;
  uint32_t ageMs = 0;
};

struct Favorite {
  char match[49] = {};
  char label[33] = {};
};

enum class DisplayBackground : uint8_t { White = 0, Black = 1, Alternating = 2 };
static_assert(sizeof(DisplayBackground) == sizeof(bool) &&
              alignof(DisplayBackground) == alignof(bool),
              "Keep the v4 background field's NVS layout.");

struct DisplayBackgroundState {
  DisplayBackground mode = DisplayBackground::White;
  uint64_t page = 0;
  uint32_t fullRefreshAt = 0;
  bool dark = false, shown = false, pendingPageChange = false;
  bool fullRefreshDue(uint32_t now) const;
  bool staticRefreshDue(uint32_t now) const;
  bool choose(DisplayBackground nextMode, uint64_t nextPage, uint32_t now) const;
  void presented(DisplayBackground nextMode, uint64_t nextPage, bool nextDark,
                 bool full, uint32_t now);
};

struct DisplayConfig {
  uint32_t version = 10;
  bool enabled = true;
  Favorite favorites[FAVORITES];
  char title[33] = {};
  uint8_t protocols = 7;
  uint8_t targetTypes = 15;
  bool favoritesOnly = false;
  bool radarWeather = true;
  WidgetSettings widgets;
  DisplayBackground background = DisplayBackground::White;
  OgnFavorite ogn[FAVORITES];
};

struct Target {
  char id[7] = {};
  char name[49] = {};
  uint8_t protocol = 0;
  uint8_t sourceMask = 0;
  char identityId[7] = {};
  char sourceIds[3][7] = {};
  uint8_t aircraft = 0;
  uint8_t groundState = 0;
  bool airborne = true;
  double lat = 0, lon = 0;
  float altitude = 0, speed = 0, climb = 0, heading = 0;
  uint32_t ageMs = 0;
  int trailCount = 0;
  TrailPoint trail[TRAIL_POINTS];
};

class TrailHistory {
 public:
  void clear();
  void update(Target& target, uint32_t receivedMs, uint32_t now);
 private:
  struct Sample {
    float lat = 0, lon = 0;
    uint32_t receivedMs = 0;
  };
  struct Record {
    char id[7] = {};
    bool used = false;
    uint32_t lastSeen = 0;
    int count = 0;
    Sample points[TRAIL_POINTS];
  };
  Record records_[MAX_TARGETS];
};

struct Weather {
  char id[7] = {};
  char name[49] = {};
  bool hasTemp = false, hasWind = false, hasHumidity = false, hasPressure = false;
  float temp = 0, wind = 0, gust = 0, direction = 0, humidity = 0, pressure = 0;
  uint32_t ageMs = 0;
};

struct ReceptionSignal {
  bool received = false;
  float rssi = 0, snr = 0;
  uint32_t ageMs = 0;
};

struct StationStatus {
  // "Jetzt aktualisieren" (double click on the overview): what was asked for.
  RefreshStatus refresh;
  char wifiSsid[64] = {}, wifiIp[16] = {}, apSsid[64] = {}, apIp[16] = {};
  char firmware[32] = {}, updateBranch[8] = {}, ntfy[96] = {};
  bool wifiConnected = false, apActive = false;
  bool keepAp = false, apAutoOff = false;
  int wifiRssi = 0;
  uint8_t receiveProtocols = 0, dutyProfile = 0;
  bool radioAvailable = false, nightActive = false, nightSaving = false;
  bool batteryPowered = false, solarPowered = false;
  float batteryVoltage = 0, noiseFloor = 0;
  bool noiseAvailable = false;
  bool sleepScheduled = false, sendAprs = false, aprsConnected = false;
  bool sendBreezedude = false, autoUpdate = false;
  bool diagnostics = false, remoteConfig = false;
  uint16_t sleepOffMinutes = 0, sleepOnMinutes = 0;
  int elevation = 0, aircraftCount = 0, aircraftByProtocol[3] = {};
  int weatherStations = 0;
  ReceptionSignal signal[3];
};

struct Snapshot {
  Notice notice;
  Forecast forecast;
  StationStatus status;
  DisplayConfig config;
  bool stationValid = false;
  double lat = 0, lon = 0;
  char station[16] = {};
  char updated[16] = "--:--:--";
  uint32_t sequence = 0;
  uint32_t elapsedMs = 0;
  uint32_t widgetElapsedMs = 0;
  bool widgetClock = false;
  uint32_t receptionElapsedMs = 0;
  bool receptionClock = false;
  int8_t ognFavorite = -1;
  int manualPage = -1;
  uint32_t manualElapsedMs = 0;
  uint8_t closedGroups = 0;  // GROUP_* bits; set by PageNavigation
  uint8_t enabledGroups = GROUP_ALL;  // GROUP_* bits switched on in the settings
  bool statusPage = false;   // station overview requested; set by PageNavigation
  int64_t now = 0;
  WidgetImage widgets[MAX_WIDGETS];
  MapImage map;
  DhvView dhv;
  SitesView sites;
  int targetCount = 0, weatherCount = 0;
  Target targets[MAX_TARGETS];
  Weather weather[MAX_WEATHER];
  OgnPosition ogn[FAVORITES];
  int ognOrder[FAVORITES] = {};
  int ognCount = 0;
};

// AllPages: held for 3 s up to 10 s, sent on release. Status: held for 10 s.
enum class PageButtonAction { None, Next, Previous, Automatic, AllPages, Status };

class PageButton {
 public:
  PageButtonAction poll(bool pressed, uint32_t now);
  bool active() const { return raw_ || pressed_ || clicks_; }
 private:
  bool raw_ = false, pressed_ = false, longPress_ = false;
  unsigned clicks_ = 0;
  uint32_t changedAt_ = 0, pressedAt_ = 0, releasedAt_ = 0;
};

class PageNavigation {
 public:
  // A long press toggles the group whose image the panel shows and, while
  // paging by hand, closes the group of the content page it shows; pass
  // imageVisible = false while something else covers that page.
  bool apply(Snapshot& snapshot, PageButtonAction action = PageButtonAction::None,
             bool imageVisible = true);
  void presented(const Snapshot& snapshot);
  uint8_t closedGroups() const { return closed_; }
  void setClosedGroups(uint8_t groups) { closed_ = groups & GROUP_ALL; }
  // A double click on the station overview the panel shows asks for
  // "Jetzt aktualisieren". True once per such double click; the overview
  // stays. On every other page the double click pages back as before.
  bool takeRefreshRequest() {
    const bool asked = refreshAsked_;
    refreshAsked_ = false;
    return asked;
  }
 private:
  uint8_t closed_ = 0;
  bool refreshAsked_ = false;
  bool status_ = false;  // station overview shown until the next paging
  DisplayPageKind shownKind_ = DisplayPageKind::Empty;
  int page_ = -1;
  WidgetPage shown_;  // last page on the panel; paging on continues from it
  bool manualRadar_ = false, manualOgn_ = false;  // reception pages at the last apply
  int8_t ognFavorite_ = -1, shownOgn_ = -1;
  uint32_t sequence_ = 0, elapsedMs_ = 0;
  uint32_t dismissedNoticeRevision_ = 0;
  bool noticeDismissed_ = false;
  bool radarReceived_ = false, ognReceived_ = false;
  bool manualReception_ = false, allPages_ = false;
  uint32_t receptionStartedMs_ = 0;
  int receptionFirst_ = 0;
};


// Give sites and intro pages a full interval after the panel refresh.
class SitesPageTimer {
 public:
  void update(Snapshot& snapshot, uint32_t now);
  void presented(const Snapshot& snapshot, uint32_t now);
 private:
  uint32_t offset_ = 0, started_ = 0, heldElapsed_ = 0;
  int sitePage_ = -1;
  DisplayPageKind pageKind_ = DisplayPageKind::Empty;
  bool pending_ = false, inSites_ = false;
};

struct ReceptionHeader {
  int radarCount = 0;
  char ognNames[FAVORITES*50] = {};
};

ReceptionHeader receptionHeader(const Snapshot& snapshot);
bool receptionImageActive(const Snapshot& snapshot);

struct Point {
  int x, y;
  Point(int x = 0, int y = 0) : x(x), y(y) {}
};

struct Rect {
  int x, y, w, h;
  Rect(int x = 0, int y = 0, int w = 0, int h = 0) : x(x), y(y), w(w), h(h) {}
};

struct RadarLabel {
  Rect rect;
  bool visible = false;
  int scale = 1;
  char text[25] = {};
};

struct RangeLabel {
  Rect rect;
  char text[20] = {};
  int scale = 2;
};

struct Layout {
  RangeLabel ranges[2];
  int order[MAX_TARGETS] = {};
  int favoriteRank[MAX_TARGETS] = {};
  int visible[MAX_TARGETS] = {};
  int visibleCount = 0, pinnedCount = 0;
  int page = 0, pages = 1, rowHeight = 0;
  float rangeKm = 1;
  Point points[MAX_TARGETS];
  RadarLabel labels[MAX_TARGETS];
};

bool validPosition(double lat, double lon);
bool isPedestrian(const Target& target);
bool targetFresh(bool received, uint32_t receivedMs, uint32_t now);
bool normalizeFavorite(const char* input, char* output, size_t capacity,
                       char* error, size_t errorSize);
void mergeDisplayTargets(Snapshot& snapshot);
void collectReceptionTargets(Snapshot& snapshot);
void filterDisplayTargets(Snapshot& snapshot);
void collectOgnFavorites(Snapshot& snapshot);
unsigned radarAuxPage(const Snapshot& snapshot);
int radarPageCount(const Snapshot& snapshot);
bool radarAuxIsOgn(const Snapshot& snapshot);
Point projectPosition(const Snapshot& snapshot, double lat, double lon, float range);
bool clipRadarSegment(Point& start, Point& end);
bool overlaps(const Rect& a, const Rect& b);
void asciiText(char* out, size_t capacity, const char* text);
int favoriteRank(const DisplayConfig& config, const Target& target);
const char* targetName(const Snapshot& snapshot, int index);
float distanceKm(double lat1, double lon1, double lat2, double lon2);
float niceRange(float km);
Layout makeLayout(const Snapshot& snapshot, uint32_t pageTick, float previousRange = 0);
WidgetPage displayPage(const Snapshot& snapshot);
int ognMapFavorite(const Snapshot& snapshot);
bool clockTime(const Snapshot& snapshot, int& hour, int& minute, char* date, size_t capacity);
uint64_t displayPageKey(const Snapshot& snapshot, const Layout& layout);

}  // namespace flat
