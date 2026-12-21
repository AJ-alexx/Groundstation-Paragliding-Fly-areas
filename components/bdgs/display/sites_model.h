#pragma once

#include <stddef.h>
#include <stdint.h>
#include <new>
#include "forecast_model.h"

// DHV launch-site database and the "Windprognose & Fluggelände" page.
// Model data is indicative only; nothing here is a flight clearance.

namespace flat {

constexpr int SITES_MAX_CHECKED = 120;   // nearby selections (worst case 48 within 30 km)
constexpr int SITES_MAX_FAVORITES = 24;  // hand-picked sites beyond the radius
constexpr int SITES_MAX_ACTIVE = SITES_MAX_CHECKED + SITES_MAX_FAVORITES;
// Every watched match travels in the view (PSRAM only), so the per-day pages
// can show all of them; nothing is silently dropped.
constexpr int SITES_DAY_ROWS = SITES_MAX_ACTIVE;
constexpr int SITES_SLOTS = 3;           // forecast wind hours 9/12/18
constexpr uint16_t SITES_RADIUS_DEFAULT = 30, SITES_RADIUS_MIN = 5, SITES_RADIUS_MAX = 300;
constexpr float SITES_WIND_LIMIT_MAX = 300;  // km/h, sanity bound for settings

// kind values of SiteRecord
constexpr uint8_t SITE_TOWING = 0;  // Schleppgelaende: GS without SP/LP marker
constexpr uint8_t SITE_SLOPE = 1;   // Hangstart: SP with GS
constexpr uint8_t SITE_HIDE_SLOPE = 1;
constexpr uint8_t SITE_HIDE_TOWING = 2;
constexpr int16_t SITE_ELEVATION_UNKNOWN = INT16_MIN;
constexpr int SITE_ELEVATION_MIN = -500, SITE_ELEVATION_MAX = 9000;

// One site of the generated read-only database (sites_db.inc, in flash).
struct SiteRecord {
  uint32_t id;           // FNV-1a over the source fields; stable across rebuilds
  int32_t latE6, lonE6;  // WGS84 degrees * 1e6
  uint16_t directions;   // launch sectors, bit 0 = N ... bit 15 = NNW; 0 = no data
  uint8_t kind;          // SITE_TOWING or SITE_SLOPE
  const char* name;      // UTF-8, lives in flash for the program's lifetime
  int16_t elevationM = SITE_ELEVATION_UNKNOWN;  // metres above sea level; unknown until sourced
  SiteRecord(uint32_t id, int32_t lat, int32_t lon, uint16_t directions, uint8_t kind,
             const char* name, int16_t elevation = SITE_ELEVATION_UNKNOWN)
      : id(id), latE6(lat), lonE6(lon), directions(directions), kind(kind), name(name),
        elevationM(elevation) {}
};
extern const SiteRecord kSiteDb[];
extern const int kSiteDbCount;
extern const char kSiteDbSource[];

// --- user database overlay ---------------------------------------------------
// Edits of base records and user-created sites. The compiled base database in
// flash stays untouched; the overlay is one NVS blob ("flat_sites"/"user1")
// and lives in PSRAM at runtime.
constexpr int SITES_USER_MAX = 200;     // overlay records (edits + new sites), NVS budget
constexpr int SITE_NAME_BYTES = 64;     // user-entered names incl. NUL
constexpr int SITE_ROW_NAME_BYTES = 88; // row copies; longest base name is 85 bytes

// Record flags: a record is an edit of a base site (no flags), a user-created
// site (CUSTOM), a tombstone deleting a base site (DELETED), or a deleted
// user-created site (CUSTOM|DELETED - kept so its ID is never reused).
constexpr uint8_t SITE_USER_CUSTOM = 1;
constexpr uint8_t SITE_USER_DELETED = 2;

struct UserSiteRecord {
  uint32_t id = 0;
  int32_t latE6 = 0, lonE6 = 0;      // WGS84 degrees * 1e6
  uint16_t directions = 0;           // same sector mask as SiteRecord
  uint8_t kind = 0;                  // SITE_TOWING or SITE_SLOPE
  uint8_t flags = 0;                 // SITE_USER_CUSTOM | SITE_USER_DELETED
  char name[SITE_NAME_BYTES] = {};   // UTF-8; empty on an edit keeps the base name
  int16_t elevationM = SITE_ELEVATION_UNKNOWN;
  bool custom() const { return flags & SITE_USER_CUSTOM; }
  bool deleted() const { return flags & SITE_USER_DELETED; }
};
static_assert(sizeof(UserSiteRecord) == 20 + SITE_NAME_BYTES,
              "Keep the stored user-site record layout.");

struct UserSitesDb {
  uint32_t version = 2;
  uint16_t count = 0;
  uint16_t reserved = 0;
  uint32_t nextCustomId = 1;  // monotonic; IDs never reused after deletion-free edits
  UserSiteRecord records[SITES_USER_MAX];
};
constexpr size_t SITES_USER_HEADER = 12;  // stored bytes before the records
static_assert(sizeof(UserSitesDb) == SITES_USER_HEADER + sizeof(UserSiteRecord)*SITES_USER_MAX,
              "Keep the stored user-database layout.");

// One record of the effective database: base overlaid with user edits plus
// user-created sites. The name points into flash or into the installed
// overlay, which is allocated once and never freed at runtime.
struct EffectiveSite {
  uint32_t id = 0;
  int32_t latE6 = 0, lonE6 = 0;
  int16_t elevationM = SITE_ELEVATION_UNKNOWN;
  uint16_t directions = 0;
  uint8_t kind = 0;
  bool custom = false;  // user-created site
  bool edited = false;  // base record with a stored edit
  const char* name = nullptr;
};

// Installs the overlay used by all effective-database accessors (nullptr =
// base only). The runtime owns the pointed-to storage; host tests inject one.
// Re-install after changing the overlay in place: installation also refreshes
// the cached map of deleted base records.
void sitesSetUserDb(const UserSitesDb* overlay);
const UserSitesDb* sitesUserDbOverlay();
int sitesEffectiveCount();                       // live base + user-created sites
EffectiveSite sitesEffectiveByIndex(int index);  // 0..count-1: base order, then customs
int sitesEffectiveIndexById(uint32_t id);        // -1 when unknown or deleted
bool sitesEffectiveById(uint32_t id, EffectiveSite& out);

// Stored selection and wind limits; one NVS blob, PSRAM at runtime.
struct SitesSelection {
  uint32_t version = 2;
  bool enabled = true;
  // The wind limits have no invented defaults: until the user saves valid
  // values, no site is ever recommended ("Windgrenzen einstellen").
  bool limitsConfigured = false;
  uint16_t radiusKm = SITES_RADIUS_DEFAULT;  // uses the former zeroed reserved byte
  float minWind = 0, maxWind = 0, maxGust = 0;  // km/h, inclusive bounds
  uint16_t checkedCount = 0, favoriteCount = 0;
  uint32_t checked[SITES_MAX_CHECKED] = {};    // watched while within the radius
  uint32_t favorites[SITES_MAX_FAVORITES] = {};  // watched at any distance
  uint8_t hiddenKinds = 0;  // appended in version 2; zero keeps both kinds visible
  // "Regen berücksichtigen": an hour with forecast rain or snow at the site is
  // not flyable. Lives in former tail padding, whose stored content is not
  // defined: the value is kept under its own NVS key and set after loading.
  bool considerRain = false;
  bool considerSunset = false;
};
static_assert(sizeof(SitesSelection) == 28 + 4*SITES_MAX_CHECKED + 4*SITES_MAX_FAVORITES,
              "Keep the stored launch-site settings layout.");
static_assert(offsetof(SitesSelection, radiusKm) == 6 &&
              offsetof(SitesSelection, minWind) == 8,
              "Preserve the little-endian stored selection layout.");

// An active (watched) site resolved against the database.
struct ActiveSite {
  int index = -1;      // into kSiteDb
  float km = 0;        // great-circle distance to the station
  bool favorite = false;
};

// Why a forecast hour can or cannot recommend sites.
enum class SlotState : uint8_t {
  Missing = 0,     // no wind data for this hour
  NoLimits,        // wind limits not configured yet
  WindLow,         // mean wind below the configured minimum
  WindHigh,        // mean wind above the configured maximum
  GustMissing,     // no gust value delivered: never treated as zero
  GustHigh,        // gust above the configured maximum
  Precipitation,   // rain or snow forecast for the hour, with the option switched on
  Eligible,
};

struct SitesSlot {
  bool valid = false;            // wind (direction + speed) delivered
  bool hasGust = false;
  float direction = 0, speed = 0, gust = 0;
  SlotState state = SlotState::Missing;
};

// One matched site row; the name is a copy, so rows stay valid in snapshot
// copies even while the user edits the overlay.
struct SiteRow {
  char name[SITE_ROW_NAME_BYTES] = {};
  float km = 0;
  uint16_t directions = 0;
  uint8_t kind = 0;
  bool favorite = false;
  uint8_t slots = 0;  // eligible hours whose wind direction the site allows
  bool stationFallback = false;  // wind values came from the station forecast
  SitesSlot winds[SITES_SLOTS];  // local forecast for this site and hour
  bool localOld = false;  // shown from a local forecast older than 3 hours
};

constexpr int SITE_WIND_MODELS = 2;  // ICON-D2, ICON-EU
struct SiteFetchState {
  uint32_t attemptedMs = 0, retryMs = 0;
  bool attempted = false, failed = false, refreshSucceeded = false;
};
// The last successfully fetched forecast of one watched site. A failed,
// empty or invalid fetch never changes `forecast`; only a later successful
// fetch replaces it. RAM only: nothing here survives a restart.
struct SiteForecast {
  uint32_t id = 0;
  int32_t latE6 = 0, lonE6 = 0;
  int16_t elevationM = SITE_ELEVATION_UNKNOWN;
  Forecast forecast;
  SiteForecastTimeline timeline;
  uint32_t attemptedMs = 0, retryMs = 0;
  bool attempted = false;
  bool failed = false;  // the latest finished fetch did not deliver a forecast
  bool refreshSucceeded = false;
  bool refresh = false;  // asked to fetch again now ("Jetzt aktualisieren"), not started yet
  // The wind columns of ICON-D2 and ICON-EU above the model cell nearest to
  // the site, each from its own request and kept like `forecast`: a failed
  // fetch never changes the stored column.
  SiteWindColumn columns[SITE_WIND_MODELS];
  SiteFetchState columnFetch[SITE_WIND_MODELS];
  // Fetch time of the oldest column a launch wind of `timeline` was taken
  // from; 0 when none is in use.
  int64_t launchFetchedAt = 0;
};
// Writes the wind every hour of entry.timeline is judged with: the wind at
// launch height from the ICON-D2 column, else from the ICON-EU column, else
// the site's ground wind (LaunchBasis::Ground). A column is only used when
// its UTC offset is the forecast's and it has the hour's date; speed,
// direction and gust always come from the same source. Also refreshes the
// 09/12/18 h winds of entry.forecast. Call after any of the three changed.
void siteResolveLaunch(SiteForecast& entry);
// Which request of a site is due next: its forecast first, then the columns,
// which need a known launch height and a loaded forecast.
enum class SiteFetchKind : uint8_t { Weather, ColumnD2, ColumnEU };

// The station's own hourly wind of its weather report, for hours a site has
// no wind of its own. Never mixed with a site's values within one hour.
struct StationWinds {
  bool available = false;
  int64_t fetchedAt = 0;
  int32_t utcOffset = 0;
  SiteForecastTimeline timeline;
};
// The hour as it is judged and shown. `own` (may be null) is the site's hour
// with its resolved launch wind; `ownOld` says its sources are older than
// FORECAST_VALID_SECONDS. Without a wind of its own the station's wind,
// direction and gust of the same date and hour stand in (LaunchBasis::Station)
// when the station forecast is not older than FORECAST_VALID_SECONDS and its
// UTC offset is the site's (`siteOffset`; INT32_MIN = the site has none).
// Weather code and profiles stay the site's own. Nothing fitting: no wind.
SiteForecastHour siteShownHour(const SiteForecastHour* own, bool ownOld, const char* date,
                               int hourIndex, int32_t siteOffset, const StationWinds* station,
                               int64_t now);

// Today and two-day pages: one row per site whose own forecast has at least
// one flyable hour, one cell per shown hour. Station forecasts never fill
// these rows; a cell without delivered wind stays "no data".
constexpr int SITES_TODAY_FIRST_HOUR = 9, SITES_TODAY_HOURS = 11;       // 09-19 h hourly
constexpr int SITES_AHEAD_FIRST_HOUR = 9, SITES_AHEAD_STEP = 3, SITES_AHEAD_TIMES = 4;  // 09/12/15/18 h
constexpr int SITES_AHEAD_CELLS = 2*SITES_AHEAD_TIMES;                  // tomorrow, then the day after
constexpr int SITES_PLAN_PAGE_ROWS = 6;
constexpr uint8_t SITE_CELL_WIND = 1,     // wind at launch height delivered
    SITE_CELL_GUST = 2,                   // ground gust delivered
    SITE_CELL_FLYABLE = 4,                // inside the limits and a launch sector
    SITE_CELL_NIGHT = 8,                  // the weather service reports night
    SITE_CELL_GROUND = 16,                // "*": the site's ground wind stands in
    SITE_CELL_STATION = 32,               // "**": the station's wind stands in
    SITE_CELL_OLD = 64;                   // "?": the wind's source is older than 3 hours
struct SitePlanCell {
  uint8_t speed = 0, gust = 0;   // km/h, rounded
  uint16_t direction = 0;        // degrees the wind comes from
  int8_t weatherCode = -1;       // this site's own WMO code; -1 = not delivered
  uint8_t flags = 0;             // SITE_CELL_*
  bool flyable() const { return flags & SITE_CELL_FLYABLE; }
};
struct SitePlanRow {
  char name[SITE_ROW_NAME_BYTES] = {};
  float km = 0;
  uint16_t directions = 0;
  uint8_t flyable = 0;    // flyable cells of this row
  // "?": the site's own forecast is older than 3 hours or was never loaded.
  bool localOld = false;
  int16_t hourly = -1;    // SitesView::hourly entry of its diagram page, or none
  // UTC offset of the site's own forecast, for marking hours that are over;
  // INT32_MIN = not known, nothing is marked.
  int32_t utcOffset = INT32_MIN;
  SitePlanCell cells[SITES_TODAY_HOURS];
};
static_assert(SITES_AHEAD_CELLS <= SITES_TODAY_HOURS, "Both pages share the row type.");
struct SitePlan {
  uint16_t count = 0;  // rows: most flyable hours first, then the nearer site
  SitePlanRow rows[SITES_MAX_ACTIVE];
};

// Sites whose height-wind diagram page the user switched on. Its own NVS
// blob: a device without it (every device before this switch existed) has
// no diagram pages until the user ticks a site.
struct SitesDiagrams {
  uint32_t version = 1;
  uint16_t count = 0, reserved = 0;
  uint32_t ids[SITES_MAX_ACTIVE] = {};
};
static_assert(sizeof(SitesDiagrams) == 8 + 4*SITES_MAX_ACTIVE,
              "Keep the stored diagram selection layout.");
bool sitesDiagramSelected(const SitesDiagrams* diagrams, uint32_t id);
// A diagram page needs its switch and this many flyable hours today.
constexpr int SITES_DIAGRAM_MIN_HOURS = 2;

// Hourly forecast of one row of the today list, for its height-wind diagram page.
struct SiteHourly {
  SiteForecastDay forecast;
  int32_t latE6 = 0, lonE6 = 0, utcOffset = 0;
  int16_t elevationM = SITE_ELEVATION_UNKNOWN;
  int64_t fetchedAt = 0;  // 0: the site has no forecast of its own
};

// One watched site of the list in the group "Kompass Fluggebiete": what the
// database says about it, nothing derived from a forecast.
constexpr int SITES_LIST_PAGE_ROWS = 18;  // two columns of nine
struct SiteListRow {
  char name[SITE_ROW_NAME_BYTES] = {};
  float km = 0;                                  // to the ground station
  uint16_t directions = 0;                       // 0 = no launch sectors in the database
  int16_t elevationM = SITE_ELEVATION_UNKNOWN;   // launch height; unknown stays unknown
  uint8_t kind = 0;
  bool favorite = false;
};

struct SitesDay {
  char date[11] = {};
  SitesSlot slots[SITES_SLOTS];
  uint16_t matched = 0;   // all matching watched sites of this day
  uint8_t rowCount = 0;   // nearest-first rows kept for the panel
  SiteRow rows[SITES_DAY_ROWS];
};

// Travels in the display snapshot; plain data plus flash name pointers.
struct SitesView {
  bool enabled = false;
  bool stationValid = false;
  bool limitsConfigured = false;
  uint16_t radiusKm = SITES_RADIUS_DEFAULT;
  uint8_t hiddenKinds = 0;
  float minWind = 0, maxWind = 0, maxGust = 0;
  bool considerRain = false;      // rain or snow at the site rules an hour out
  bool considerSunset = false;
  uint16_t watched = 0;           // checked within radius + favorites
  uint16_t unknownDirection = 0;  // of these without source launch directions
  uint16_t forecastMissing = 0;   // sites without a usable or complete local forecast
  uint16_t forecastFallback = 0;  // of these, sites using a fresh station forecast
  uint16_t forecastOld = 0;       // sites shown from a local forecast older than 3 hours
  bool forecastAvailable = false, forecastStale = false;
  int64_t forecastFetchedAt = 0;
  SitesDay days[3];
  // Diagram pages: rows of `today` point here with SitePlanRow::hourly.
  SiteHourly hourly[SITES_DAY_ROWS];
  uint16_t hourlyCount = 0;
  SitePlan today, ahead;
  // Watched sites whose own forecast delivered wind for at least one of
  // today's hours. Zero means: nothing could be checked for today.
  uint16_t todayChecked = 0;
  uint16_t roseCount = 0;
  SiteRow rose[SITES_MAX_ACTIVE];  // selected slopes, independent of forecast eligibility
  // Every watched site, nearest first, whatever its kind or forecast.
  uint16_t listCount = 0;
  SiteListRow list[SITES_MAX_ACTIVE];
};

// In-place resets: SitesView and UserSitesDb are tens of kilobytes; a value
// assignment from a default-constructed temporary would materialize that
// temporary on the (small) task stack. Reconstructing in place does not.
inline void sitesResetView(SitesView& view) {
  view.~SitesView();
  new (&view) SitesView();
}
inline void sitesResetUserDb(UserSitesDb& db) {
  db.~UserSitesDb();
  new (&db) UserSitesDb();
}

// 16-sector compass index (N = 0, clockwise) of a meteorological wind
// direction in degrees (where the wind comes FROM, no inversion). Sector i
// covers [i*22.5 - 11.25, i*22.5 + 11.25) degrees.
int siteWindSector(float degrees);
bool siteMatchesWind(uint16_t directions, float degrees);
const char* siteSectorName(int sector);
// Compact text of a direction mask, e.g. "NW-N", "N O S W", "alle", "keine Angabe".
void siteDirectionsText(uint16_t directions, char* output, size_t capacity);
const char* siteKindText(uint8_t kind);
int siteIndexById(uint32_t id);  // -1 when the ID is not in the database
float siteDistanceKm(double lat1, double lon1, double lat2, double lon2);

bool validSiteLimits(float minWind, float maxWind, float maxGust);
SlotState siteSlotState(const ForecastWind& wind, const SitesSelection& selection);
// Limit check of one site and hour. `state` judges wind and gust like
// siteSlotState(); `direction` says whether the wind comes from one of the
// site's launch sectors. Missing wind data is never flyable. With
// SitesSelection::considerRain an hour that passes the wind check and whose
// own weather code reports rain or snow becomes Precipitation; an hour
// without a delivered weather code is judged by the wind alone - its
// weather stays unknown and is shown as such.
struct SiteHourCheck {
  SlotState state = SlotState::Missing;
  bool direction = false;
  bool flyable() const { return state == SlotState::Eligible && direction; }
};
SiteHourCheck siteHourCheck(const SiteForecastHour& hour, uint16_t directions,
                            const SitesSelection& selection);
// Flyable hours of a day from `firstHour` on, every `step` hours, `count` times.
int siteFlyableHours(const SiteForecastDay& day, uint16_t directions,
                     const SitesSelection& selection, int firstHour, int step, int count);

// Union of checked sites within the radius and favorites at any distance,
// nearest first (unrounded distance, then name bytes, then ID). Unknown and
// duplicate IDs are skipped. Returns the count written (<= capacity).
int sitesActive(const SitesSelection& selection, double lat, double lon,
                ActiveSite* output, int capacity);

// Builds the 3-day view from the already fetched station forecast. Never
// fetches anything and never recommends from an ineligible hour.
void sitesCompute(SitesView& view, const SitesSelection& selection, bool stationValid,
                  double lat, double lon, const Forecast& forecast);
void sitesComputeLocal(SitesView& view, const SitesSelection& selection, bool stationValid,
                       double lat, double lon, const Forecast& station,
                       const SiteForecast* forecasts, int forecastCount, int64_t now,
                       const SitesDiagrams* diagrams = nullptr,
                       const StationWinds* stationWinds = nullptr);

// Fingerprint of the forecast fields this feature depends on: availability,
// staleness, dates and per-hour wind validity/direction/speed/gust. A re-fetch
// with identical weather keeps the fingerprint, so cached proposals are reused
// instead of rescanning the database; fetch time and unrelated fields such as
// clouds or temperature are excluded. The dates make a local day roll and the
// stale flag makes forecast expiry invalidate even without a fresh fetch.
uint32_t sitesForecastFingerprint(const Forecast& forecast);

// Pages of the today / two-day lists; zero when a list is empty.
int sitesPlanPageCount(const SitePlan& plan);
// Pages of the launch-sites group: the today list, one diagram page per
// selected site in today-list order, then the two-day list. A list
// without rows has no page.
int sitesPageCount(const SitesView& view);
enum class SitesPageKind : uint8_t { None, Today, Ahead, Diagram };
struct SitesPagePosition {
  SitesPageKind kind = SitesPageKind::None;
  int part = 0, parts = 0;  // list pages: part of its own list
  int row = -1;             // diagram pages: row of the today list
};
SitesPagePosition sitesPagePosition(const SitesView& view, int page);

// Intro list and image use the same current-or-future hourly conditions.
bool siteTodayStillFlyable(const SitesView& view, const SitePlanRow& row, int64_t now);
bool sitesTodayAssessedNoMatch(const SitesView& view, int64_t now);
// No watched site delivered a forecast for today: nothing could be checked.
bool sitesTodayNoForecast(const SitesView& view);
uint64_t sitesIntroListSignature(const SitesView& view, int64_t now);

constexpr int SITES_ROSE_LABELS_PER_SIDE = 18;
struct SitesRoseLabels {
  int indices[2][SITES_ROSE_LABELS_PER_SIDE] = {};
  int counts[2] = {};
  int omitted = 0;
};
// Half-sector units (11.25 degrees), or -1 without a direction.
int sitesRoseMidpoint(uint16_t directions);
void sitesRoseLabels(const SitesView& view, SitesRoseLabels& labels);
int sitesRosePageCount(const SitesView& view);
// Pages of the watched-sites list; zero without a watched site.
int sitesListPageCount(const SitesView& view);

// UTF-8 safe bounded copy (never cuts inside a multi-byte sequence).
void siteCopyName(char* output, size_t capacity, const char* name);

}  // namespace flat
