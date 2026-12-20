#include "display_model.h"

#include <algorithm>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace flat {
PageButtonAction PageButton::poll(bool pressed, uint32_t now) {
  PageButtonAction action = PageButtonAction::None;
  // A new edge inside the window belongs to this gesture, even if its
  // debounce finishes after the click deadline. Clicks of one gesture may
  // each follow within 525 ms; a recognised triple fires immediately.
  if (clicks_ && !raw_ && !pressed_ && pressed && now-releasedAt_ > 525 &&
      now-changedAt_ >= 30) {
    action = clicks_ == 1 ? PageButtonAction::Next : PageButtonAction::Previous;
    clicks_ = 0;
  }
  if (pressed != raw_) {
    raw_ = pressed;
    changedAt_ = now;
  }
  if (raw_ != pressed_ && now-changedAt_ >= 30) {
    pressed_ = raw_;
    if (pressed_) {
      pressedAt_ = changedAt_;
      longPress_ = false;
    } else if (!longPress_) {
      // Measure to the release edge, not the end of release debouncing.
      // The 3 s command waits for the release: a press held on reaches 10 s
      // and must then give the station overview alone.
      if (changedAt_-pressedAt_ >= 10000) {
        clicks_ = 0;
        return PageButtonAction::Status;
      }
      if (changedAt_-pressedAt_ >= 3000) {
        clicks_ = 0;
        return PageButtonAction::AllPages;
      }
      releasedAt_ = changedAt_;
      if (++clicks_ == 3) {
        clicks_ = 0;
        return PageButtonAction::Automatic;
      }
    }
  }
  if (pressed_ && raw_ && !longPress_ && now-pressedAt_ >= 10000) {
    longPress_ = true;
    clicks_ = 0;
    return PageButtonAction::Status;
  }
  if (clicks_ && !raw_ && !pressed_ && now-releasedAt_ >= 525 &&
      now-changedAt_ >= 30) {
    action = clicks_ == 1 ? PageButtonAction::Next : PageButtonAction::Previous;
    clicks_ = 0;
  }
  return action;
}

// Radar and OGN pages exist only in an open reception group. Switched off
// in the settings, the group stays hidden even while something is received.
static bool receptionOpen(const Snapshot& snapshot) {
  return (snapshot.enabledGroups & GROUP_RECEPTION) &&
      !(snapshot.closedGroups & GROUP_RECEPTION);
}

static bool receptionShown(const Snapshot& snapshot) {
  return receptionOpen(snapshot) && (snapshot.targetCount || snapshot.ognCount);
}

// The rotation without reception pages; manual paging adds the group images.
static WidgetPage rotationPage(const Snapshot& snapshot, uint32_t elapsedMs, bool manual) {
  const auto& config = snapshot.config.widgets;
  const int sites = snapshot.sites.enabled ? sitesPageCount(snapshot.sites) : 0;
  // The wind rose is the page of its own group "Kompass Fluggebiete".
  const int rose = snapshot.sites.enabled ? sitesRosePageCount(snapshot.sites) : 0;
  // The compass group: the wind rose, then the list of the watched sites.
  const int list = snapshot.sites.enabled ? sitesListPageCount(snapshot.sites) : 0;
  WidgetPage page = widgetPage(config, 0, elapsedMs, 0, dhvPageCount(snapshot.dhv), sites,
                               snapshot.closedGroups, manual, rose+list, snapshot.sites.enabled,
                               snapshot.enabledGroups);
  if (page.kind == DisplayPageKind::Rose && page.sites >= rose) {
    page.kind = DisplayPageKind::SiteList;
    page.sites -= rose;
  } else if (page.kind == DisplayPageKind::Rose) {
    page.sites = 0;
  }
  return page;
}

static bool manualRadarPage(const Snapshot& snapshot) {
  return receptionOpen(snapshot) && snapshot.targetCount;
}

static bool manualOgnPage(const Snapshot& snapshot) {
  return receptionOpen(snapshot) && snapshot.ognCount;
}

static WidgetPage manualDisplayPage(const Snapshot& snapshot, int selected) {
  const auto& config = snapshot.config.widgets;
  const uint32_t interval = std::max(10u, unsigned(config.intervalSeconds))*1000;
  // Radar and OGN pages exist only while their source receives; a closed
  // reception group keeps only its image page.
  const int radar = manualRadarPage(snapshot) ? 1 : 0;
  const int ogn = manualOgnPage(snapshot) ? 1 : 0;
  const int image = (snapshot.enabledGroups & GROUP_RECEPTION) ? 1 : 0;
  WidgetPage page = rotationPage(snapshot, 0, true);
  const int contentPages = page.kind == DisplayPageKind::Empty ? 0 : page.pages;
  const int pages = radar+ogn+image+contentPages;
  if (!pages) return WidgetPage();  // everything switched off
  const int index = selected % pages;
  if (index < radar) {
    page = WidgetPage();
    page.kind = DisplayPageKind::Radar;
  } else if (index < radar+ogn) {
    page = WidgetPage();
    page.kind = DisplayPageKind::Ogn;
  } else if (image && index == radar+ogn) {
    page = WidgetPage();
    page.kind = DisplayPageKind::ReceptionIntro;
  } else {
    page = rotationPage(snapshot, uint32_t(index-radar-ogn-image)*interval, true);
  }
  page.index = index;
  page.pages = pages;
  return page;
}

// Position of the first radar or OGN page in the automatic reception round.
constexpr int RECEPTION_FIRST = 1;

static WidgetPage receptionDisplayPage(const Snapshot& snapshot, uint32_t elapsedMs) {
  const bool open = receptionOpen(snapshot);
  const int radar = open && snapshot.targetCount ? radarPageCount(snapshot) : 0;
  WidgetPage page;
  const int pilots = radar+(open ? snapshot.ognCount : 0);
  // Club flights rotate only while nothing is received; reception stays radar + OGN.
  if (!pilots) return rotationPage(snapshot, snapshot.widgetClock ?
      snapshot.widgetElapsedMs : snapshot.elapsedMs, false);
  // The group image opens each round, once, before radar and OGN; a starting
  // reception enters the round behind it (RECEPTION_FIRST).
  page.pages = RECEPTION_FIRST+pilots;
  const uint32_t interval = std::max(10u, unsigned(snapshot.config.widgets.intervalSeconds))*1000;
  page.index = (elapsedMs/interval) % page.pages;
  page.kind = page.index < RECEPTION_FIRST ? DisplayPageKind::ReceptionIntro :
      page.index-RECEPTION_FIRST < radar ? DisplayPageKind::Radar : DisplayPageKind::Ogn;
  return page;
}

WidgetPage displayPage(const Snapshot& snapshot) {
  if (snapshot.statusPage) {
    // Outside every rotation: reached only with the 10 s button press.
    WidgetPage page;
    page.kind = DisplayPageKind::Status;
    return page;
  }
  if (snapshot.manualPage >= 0) return manualDisplayPage(snapshot, snapshot.manualPage);
  return receptionDisplayPage(snapshot, snapshot.receptionClock ?
      snapshot.receptionElapsedMs : snapshot.elapsedMs);
}

void SitesPageTimer::update(Snapshot& snapshot, uint32_t now) {
  const bool automatic = snapshot.config.enabled && snapshot.manualPage < 0 &&
      !snapshot.statusPage && !receptionShown(snapshot);
  if (!automatic && pending_) {
    offset_ += now - started_;
    pending_ = false;
  }
  snapshot.widgetClock = true;
  snapshot.widgetElapsedMs = pending_ ? heldElapsed_ : now - offset_;
  if (!automatic) {
    inSites_ = false;
    sitePage_ = -1;
    return;
  }
  const WidgetPage page = displayPage(snapshot);
  const bool sites = page.kind == DisplayPageKind::Sites ||
      page.kind == DisplayPageKind::Rose || page.kind == DisplayPageKind::SiteList ||
      displayGroup(page.kind);
  if (pending_ && (!sites || page.kind != pageKind_ || page.sites != sitePage_)) {
    offset_ += now - started_;
    pending_ = false;
    snapshot.widgetElapsedMs = now - offset_;
    inSites_ = false;
  }
  if (sites && (!inSites_ || page.kind != pageKind_ || page.sites != sitePage_) && !snapshot.notice.visible) {
    const uint32_t interval =
        std::max(10u, unsigned(snapshot.config.widgets.intervalSeconds)) * 1000u;
    const uint32_t phase = snapshot.widgetElapsedMs % interval;
    offset_ += phase;
    heldElapsed_ = snapshot.widgetElapsedMs - phase;
    snapshot.widgetElapsedMs = heldElapsed_;
    started_ = now;
    pending_ = true;
    inSites_ = true;
    sitePage_ = page.sites;
    pageKind_ = page.kind;
  } else if (!sites) {
    inSites_ = false;
    sitePage_ = -1;
  }
}

void SitesPageTimer::presented(const Snapshot& snapshot, uint32_t now) {
  if (!pending_ || snapshot.notice.visible || snapshot.manualPage >= 0 ||
      snapshot.statusPage || receptionShown(snapshot) ||
      displayPage(snapshot).kind != pageKind_ ||
      displayPage(snapshot).sites != sitePage_) return;
  offset_ += now - started_;
  pending_ = false;
}

int ognMapFavorite(const Snapshot& snapshot) {
  if (!snapshot.ognCount) return -1;
  for (int row = 0; row < snapshot.ognCount; ++row) {
    const int i = snapshot.ognOrder[row];
    if (i == snapshot.ognFavorite && i >= 0 && i < FAVORITES &&
        snapshot.config.ogn[i].enabled && ognFresh(snapshot.ogn[i], snapshot.now)) return i;
  }
  const auto page = receptionDisplayPage(snapshot, snapshot.receptionClock ?
      snapshot.receptionElapsedMs : snapshot.elapsedMs);
  const int radar = snapshot.targetCount ? radarPageCount(snapshot) : 0;
  const int row = snapshot.manualPage >= 0 ? 0 :
      std::max(0, page.index-RECEPTION_FIRST-radar);
  const int index = snapshot.ognOrder[row];
  return index >= 0 && index < FAVORITES && snapshot.config.ogn[index].enabled &&
      ognFresh(snapshot.ogn[index], snapshot.now) ? index : -1;
}

static int manualPageIndex(const Snapshot& snapshot, const WidgetPage& page) {
  const int pages = manualDisplayPage(snapshot, 0).pages;
  for (int i = 0; i < pages; ++i) {
    const auto candidate = manualDisplayPage(snapshot, i);
    if (candidate.kind == page.kind && candidate.slots[0] == page.slots[0] &&
        candidate.forecastView == page.forecastView && candidate.dhv == page.dhv &&
        candidate.sites == page.sites) return i;
  }
  return 0;
}

bool clockTime(const Snapshot& snapshot, int& hour, int& minute, char* date, size_t capacity) {
  const time_t epoch = snapshot.now;
  struct tm local;
  if (epoch <= 1700000000 || !localtime_r(&epoch, &local)) return false;
  hour = local.tm_hour;
  minute = local.tm_min;
  return strftime(date, capacity, "%d.%m.%Y", &local) != 0;
}

bool PageNavigation::apply(Snapshot& snapshot, PageButtonAction action, bool imageVisible) {
  snapshot.closedGroups = closed_;
  // The radar and OGN pages lead the manual order and come and go with the
  // reception. Keep a fixed selection on its page; if that page has gone,
  // show a remaining reception page, else return as before.
  const bool radarPage = manualRadarPage(snapshot), ognPage = manualOgnPage(snapshot);
  if (page_ >= 0 && (radarPage != manualRadar_ || ognPage != manualOgn_)) {
    const int before = int(manualRadar_)+int(manualOgn_), now = int(radarPage)+int(ognPage);
    if (page_ >= before) {
      page_ += now-before;
    } else {
      const bool wasRadar = manualRadar_ && page_ == 0;
      if (wasRadar ? radarPage : ognPage) {
        page_ = wasRadar ? 0 : int(radarPage);
      } else if (now) {
        page_ = 0;
        ognFavorite_ = radarPage ? -1 : snapshot.ognOrder[0];
        sequence_ = 0;
      } else if (manualReception_ && !allPages_) {
        page_ = -1;
        manualReception_ = false;
      } else {
        page_ = 0;  // the group image, now first
      }
    }
  }
  manualRadar_ = radarPage;
  manualOgn_ = ognPage;
  if (snapshot.notice.revision != dismissedNoticeRevision_)
    noticeDismissed_ = false;
  const bool noticeActive = snapshot.notice.visible && !noticeDismissed_;
  bool consumed = noticeActive && action != PageButtonAction::None;
  if (noticeActive) {
    // Any long press confirms the message, and nothing else.
    if (action == PageButtonAction::AllPages || action == PageButtonAction::Status) {
      dismissedNoticeRevision_ = snapshot.notice.revision;
      noticeDismissed_ = true;
    }
    action = PageButtonAction::None;
  }
  // On a group image the long press opens or closes that group instead of
  // releasing all pages. It counts only for the image the panel really shows.
  if (action == PageButtonAction::Status) {
    status_ = true;
    action = PageButtonAction::None;
  } else if (action == PageButtonAction::Previous && status_ && imageVisible &&
             shownKind_ == DisplayPageKind::Status) {
    // Double click on the station overview itself: "Jetzt aktualisieren".
    // The overview stays; a single click leaves it as before.
    refreshAsked_ = true;
    action = PageButtonAction::None;
    consumed = true;
  } else if (action == PageButtonAction::Next || action == PageButtonAction::Previous ||
             action == PageButtonAction::Automatic) {
    // Paging on leaves the overview; only another 10 s press returns to it.
    status_ = false;
  }
  // Long press on a radar or OGN page that reception itself brought up:
  // back to the reception group image, where the group can be closed or
  // paged on from. All pages are released as before; no splash follows.
  if (action == PageButtonAction::AllPages && imageVisible && !status_ && page_ < 0 &&
      receptionShown(snapshot) &&
      (shownKind_ == DisplayPageKind::Radar || shownKind_ == DisplayPageKind::Ogn)) {
    WidgetPage image;
    image.kind = DisplayPageKind::ReceptionIntro;
    page_ = manualPageIndex(snapshot, image);
    allPages_ = true;
    manualReception_ = true;
    action = PageButtonAction::None;
    consumed = true;
  }
  const uint8_t group = displayGroup(shownKind_);
  if (action == PageButtonAction::AllPages && imageVisible && group && !status_ &&
      (page_ < 0 || manualDisplayPage(snapshot, page_).kind == shownKind_)) {
    closed_ ^= group;
    snapshot.closedGroups = closed_;
    WidgetPage image;
    image.kind = shownKind_;
    // Stay on the image; the pages around it have moved.
    page_ = manualPageIndex(snapshot, image);
    if (group == GROUP_RECEPTION) manualReception_ = true;
    action = PageButtonAction::None;
    consumed = true;
  }
  // Paging within a group, the long press on any of its pages closes that
  // group: the display goes to the group image, which now reads "closed".
  // Only while paging by hand and only for the page the panel really shows;
  // in the automatic rotation the long press fixes the view as before.
  const uint8_t contentGroup = displayContentGroup(shownKind_);
  if (action == PageButtonAction::AllPages && imageVisible && contentGroup && !status_ &&
      page_ >= 0 && !(closed_ & contentGroup) &&
      manualDisplayPage(snapshot, page_).kind == shownKind_) {
    closed_ |= contentGroup;
    snapshot.closedGroups = closed_;
    WidgetPage image;
    image.kind = displayGroupImage(contentGroup);
    page_ = manualPageIndex(snapshot, image);
    if (contentGroup == GROUP_RECEPTION) manualReception_ = true;
    action = PageButtonAction::None;
    consumed = true;
  }
  // A closed reception group shows no radar or OGN page, also not automatically.
  const int targetCount = receptionOpen(snapshot) ? snapshot.targetCount : 0;
  const int ognCount = receptionOpen(snapshot) ? snapshot.ognCount : 0;
  const bool active = targetCount || ognCount;
  const bool newRadar = targetCount && !radarReceived_;
  const bool newOgn = ognCount && !ognReceived_;
  const bool arrived = newRadar || newOgn;
  const bool automatic = action == PageButtonAction::Automatic;
  const bool unlock = action == PageButtonAction::AllPages;
  if ((arrived && !manualReception_ && !unlock) || automatic) {
    status_ = false;
    page_ = -1;
    allPages_ = false;
    receptionStartedMs_ = snapshot.elapsedMs;
    // Show the pilots at once; the group image follows with the next round.
    receptionFirst_ = RECEPTION_FIRST + (!automatic && newOgn && !newRadar && targetCount ?
        radarPageCount(snapshot) : 0);
    ognFavorite_ = -1;
  }
  radarReceived_ = targetCount != 0;
  ognReceived_ = ognCount != 0;
  snapshot.receptionClock = active;
  const uint32_t interval = std::max(10u, unsigned(snapshot.config.widgets.intervalSeconds))*1000;
  snapshot.receptionElapsedMs = snapshot.elapsedMs-receptionStartedMs_+receptionFirst_*interval;
  snapshot.ognFavorite = -1;
  if (automatic) {
    manualReception_ = false;
    const auto page = receptionDisplayPage(snapshot, snapshot.receptionElapsedMs);
    shown_ = page;
    if (page.kind == DisplayPageKind::Radar) sequence_ = page.index-RECEPTION_FIRST;
    shownOgn_ = page.kind == DisplayPageKind::Ogn ? snapshot.ognOrder[0] : -1;
  }
  const bool next = action == PageButtonAction::Next;
  const bool previous = action == PageButtonAction::Previous;
  if (next || previous || unlock) {
    if (unlock) allPages_ = true;
    if (unlock || active) manualReception_ = true;
    if (page_ < 0) page_ = arrived && !unlock ? manualPageIndex(snapshot,
        receptionDisplayPage(snapshot, snapshot.receptionElapsedMs)) :
        manualPageIndex(snapshot, shown_);
    const int pages = manualDisplayPage(snapshot, 0).pages;
    const auto current = manualDisplayPage(snapshot, page_);
    bool stepped = false;
    if (current.kind == DisplayPageKind::Ogn && ognCount) {
      int row = 0;
      const int selected = ognFavorite_ >= 0 ? ognFavorite_ : shownOgn_;
      for (int i = 0; i < ognCount; ++i)
        if (snapshot.ognOrder[i] == selected) row = i;
      if (unlock) ognFavorite_ = snapshot.ognOrder[row];
      else if ((next && row+1 < ognCount) || (previous && row > 0)) {
        ognFavorite_ = snapshot.ognOrder[row+(previous ? -1 : 1)];
        stepped = true;
      }
    } else if (current.kind == DisplayPageKind::Radar) {
      const int count = radarPageCount(snapshot);
      const int row = sequence_%count;
      if ((next && row+1 < count) || (previous && row > 0)) {
        sequence_ = row+(previous ? -1 : 1);
        stepped = true;
      }
    }
    if ((next || previous) && !stepped) {
      for (int i = 0; i < pages; ++i) {
        page_ = (page_%pages+pages+(previous ? -1 : 1)) % pages;
        const auto candidate = manualDisplayPage(snapshot, page_);
        if (!active || allPages_ ||
            (candidate.kind == DisplayPageKind::Radar && targetCount) ||
            (candidate.kind == DisplayPageKind::Ogn && ognCount) ||
            candidate.kind == DisplayPageKind::ReceptionIntro) break;
      }
      const auto selected = manualDisplayPage(snapshot, page_);
      if (selected.kind == DisplayPageKind::ReceptionIntro) manualReception_ = true;
      else if (!active && !allPages_) manualReception_ = false;
      if (selected.kind == DisplayPageKind::Ogn && ognCount)
        ognFavorite_ = snapshot.ognOrder[previous ? ognCount-1 : 0];
      else if (selected.kind == DisplayPageKind::Radar)
        sequence_ = previous ? radarPageCount(snapshot)-1 : 0;
    }
  }
  // Opening or closing the reception group changed its pages as well.
  manualRadar_ = manualRadarPage(snapshot);
  manualOgn_ = manualOgnPage(snapshot);
  if (noticeDismissed_) snapshot.notice.visible = false;
  snapshot.statusPage = status_;
  snapshot.manualPage = page_;
  if (page_ >= 0) {
    snapshot.sequence = sequence_;
    snapshot.manualElapsedMs = elapsedMs_;
    bool found = false;
    for (int i = 0; i < ognCount; ++i)
      found = found || snapshot.ognOrder[i] == ognFavorite_;
    if (!found) ognFavorite_ = ognCount ? snapshot.ognOrder[0] : -1;
    snapshot.ognFavorite = ognFavorite_;
  } else if (active) {
    const auto page = receptionDisplayPage(snapshot, snapshot.receptionElapsedMs);
    if (page.kind == DisplayPageKind::Radar) snapshot.sequence = page.index-RECEPTION_FIRST;
  }
  return consumed;
}

void PageNavigation::presented(const Snapshot& snapshot) {
  if (snapshot.notice.visible) return;
  const WidgetPage page = displayPage(snapshot);
  shownKind_ = page.kind;
  // The overview is no page of the rotation: paging on continues from the
  // page shown before it.
  if (snapshot.statusPage) return;
  shown_ = page;
  shownOgn_ = page.kind == DisplayPageKind::Ogn ? ognMapFavorite(snapshot) : -1;
  sequence_ = snapshot.sequence;
  elapsedMs_ = snapshot.manualPage >= 0 ? snapshot.manualElapsedMs :
      snapshot.receptionClock ? snapshot.receptionElapsedMs : snapshot.elapsedMs;
}

bool receptionImageActive(const Snapshot& snapshot) {
  return snapshot.targetCount > 0 || snapshot.ognCount > 0;
}

ReceptionHeader receptionHeader(const Snapshot& snapshot) {
  ReceptionHeader header;
  const auto page = displayPage(snapshot);
  if (!snapshot.notice.visible && page.kind == DisplayPageKind::Radar) return header;
  header.radarCount = snapshot.targetCount;
  if (!snapshot.notice.visible && page.kind == DisplayPageKind::Ogn) return header;
  size_t used = 0;
  for (int i = 0; i < snapshot.ognCount; ++i) {
    const int index = snapshot.ognOrder[i];
    const auto& favorite = snapshot.config.favorites[index];
    const char* name = favorite.label[0] ? favorite.label :
        favorite.match[0] ? favorite.match : snapshot.config.ogn[index].callsign;
    const int count = snprintf(header.ognNames+used, sizeof(header.ognNames)-used,
                               "%s%s", used ? ", " : "", name);
    if (count < 0 || size_t(count) >= sizeof(header.ognNames)-used) break;
    used += size_t(count);
  }
  return header;
}

bool DisplayBackgroundState::fullRefreshDue(uint32_t now) const {
  return !shown || now-fullRefreshAt >= FULL_REFRESH_MS;
}

bool DisplayBackgroundState::staticRefreshDue(uint32_t now) const {
  return !shown || now-fullRefreshAt >= STATIC_REFRESH_MS ||
      (pendingPageChange && fullRefreshDue(now));
}

bool DisplayBackgroundState::choose(DisplayBackground nextMode, uint64_t nextPage,
                                    uint32_t now) const {
  if (nextMode != DisplayBackground::Alternating)
    return nextMode == DisplayBackground::Black;
  if (!shown || mode != nextMode) return false;
  const bool changedPage = pendingPageChange || page != nextPage;
  return changedPage && fullRefreshDue(now) ? !dark : dark;
}

void DisplayBackgroundState::presented(DisplayBackground nextMode, uint64_t nextPage,
                                       bool nextDark, bool full, uint32_t now) {
  pendingPageChange = !full && shown && mode == nextMode &&
      nextMode == DisplayBackground::Alternating && (pendingPageChange || page != nextPage);
  if (full) fullRefreshAt = now;
  mode = nextMode;
  page = nextPage;
  dark = nextDark;
  shown = true;
}

uint64_t displayPageKey(const Snapshot& snapshot, const Layout& layout) {
  if (snapshot.notice.visible) return (uint64_t(1) << 63) | snapshot.notice.revision;
  const WidgetPage page = displayPage(snapshot);
  uint64_t key = uint64_t(page.kind) << 56;
  if (page.kind == DisplayPageKind::Radar)
    return key | (uint64_t(radarAuxPage(snapshot)) << 32) | unsigned(layout.page);
  key |= uint64_t(page.index) << 32;
  if (page.kind == DisplayPageKind::Widgets) {
    for (int i = 0; i < page.count; ++i) key |= uint64_t(page.slots[i]+1) << (i*4);
  } else if (page.kind == DisplayPageKind::Forecast) {
    key |= uint64_t(page.forecastView);
  } else if (page.kind == DisplayPageKind::Clouds) {
    key |= unsigned(cloudForecastDay(snapshot.forecast, snapshot.now));
  } else if (page.kind == DisplayPageKind::Ogn) {
    key |= unsigned(ognMapFavorite(snapshot)+1);
  } else if (page.kind == DisplayPageKind::Dhv) {
    key |= unsigned(page.dhv);
  } else if (page.kind == DisplayPageKind::Sites) {
    key |= unsigned(page.sites);
  }
  return key;
}

bool isPedestrian(const Target& target) {
  if (target.airborne) return false;
  return ((target.protocol == 0 || (target.sourceMask & 1)) && target.groundState == 1) ||
      target.aircraft == 1;
}

bool targetFresh(bool received, uint32_t receivedMs, uint32_t now) {
  return received && now-receivedMs < TARGET_TTL_MS;
}

static constexpr double PI_FLAT = 3.14159265358979323846;
static constexpr double RAD = PI_FLAT / 180.0;
static constexpr int CENTER_X = 225, CENTER_Y = 282, RADIUS = 140;

bool validPosition(double lat, double lon) {
  return isfinite(lat) && isfinite(lon) && lat >= -90 && lat <= 90 &&
         lon >= -180 && lon <= 180;
}

void TrailHistory::clear() {
  for (Record& record : records_) record = Record();
}

void TrailHistory::update(Target& target, uint32_t receivedMs, uint32_t now) {
  target.trailCount = 0;
  int slot = -1;
  for (int i = 0; i < MAX_TARGETS; ++i) {
    if (records_[i].used &&
        !strcmp(records_[i].id, target.identityId[0] ? target.identityId : target.id)) {
      slot = i; break;
    }
  }
  if (!target.airborne || !validPosition(target.lat, target.lon)) {
    if (slot >= 0) records_[slot] = Record();
    return;
  }
  if (slot < 0) {
    for (int i = 0; i < MAX_TARGETS; ++i) {
      if (!records_[i].used) { slot = i; break; }
    }
    if (slot < 0) {
      slot = 0;
      for (int i = 1; i < MAX_TARGETS; ++i)
        if (now - records_[i].lastSeen > now - records_[slot].lastSeen) slot = i;
    }
    records_[slot] = Record();
    records_[slot].used = true;
    snprintf(records_[slot].id, sizeof(records_[slot].id), "%s",
             target.identityId[0] ? target.identityId : target.id);
  }
  Record& record = records_[slot];
  record.lastSeen = receivedMs;
  int keep = 0;
  for (int i = 0; i < record.count; ++i) {
    if (now - record.points[i].receivedMs <= TRAIL_TTL_MS)
      record.points[keep++] = record.points[i];
  }
  record.count = keep;
  if (now - receivedMs <= TRAIL_TTL_MS &&
      (!record.count || (now-receivedMs <= now-record.points[record.count-1].receivedMs &&
                        receivedMs-record.points[record.count-1].receivedMs >= 10000))) {
    if (record.count == TRAIL_POINTS) {
      for (int i = 1; i < record.count; ++i) record.points[i-1] = record.points[i];
      --record.count;
    }
    Sample& point = record.points[record.count++];
    point.lat = target.lat;
    point.lon = target.lon;
    point.receivedMs = receivedMs;
  }
  for (int i = 0; i < record.count; ++i) {
    target.trail[i].lat = record.points[i].lat;
    target.trail[i].lon = record.points[i].lon;
    target.trail[i].ageMs = now - record.points[i].receivedMs;
  }
  target.trailCount = record.count;
  if (record.count && target.trailCount < TRAIL_POINTS &&
      now-receivedMs < now-record.points[record.count-1].receivedMs &&
      now-receivedMs <= TRAIL_TTL_MS) {
    TrailPoint& current = target.trail[target.trailCount++];
    current.lat = target.lat;
    current.lon = target.lon;
    current.ageMs = now-receivedMs;
  }
}

bool overlaps(const Rect& a, const Rect& b) {
  return a.x < b.x + b.w && a.x + a.w > b.x &&
         a.y < b.y + b.h && a.y + a.h > b.y;
}

void asciiText(char* out, size_t capacity, const char* text) {
  if (!capacity) return;
  size_t n = 0;
  const unsigned char* p = reinterpret_cast<const unsigned char*>(text);
  while (*p && n + 1 < capacity) {
    if (*p < 128) {
      out[n++] = *p >= 32 && *p <= 126 ? static_cast<char>(*p) : ' ';
      ++p;
    } else if (*p == 0xC3 && p[1]) {
      const unsigned char next = p[1];
      const char* replacement = nullptr;
      switch (next) {
        case 0xA4: replacement = "ae"; break;
        case 0xB6: replacement = "oe"; break;
        case 0xBC: replacement = "ue"; break;
        case 0x84: replacement = "Ae"; break;
        case 0x96: replacement = "Oe"; break;
        case 0x9C: replacement = "Ue"; break;
        case 0x9F: replacement = "ss"; break;
        default: break;
      }
      if (replacement && n + 2 < capacity) {
        out[n++] = replacement[0];
        out[n++] = replacement[1];
      } else {
        out[n++] = '?';
      }
      p += 2;
    } else {
      out[n++] = '?';
      ++p;
      while ((*p & 0xC0) == 0x80) ++p;
    }
  }
  out[n] = '\0';
}

static bool equalFold(const char* a, const char* b) {
  while (*a && *b) {
    if (tolower(static_cast<unsigned char>(*a++)) !=
        tolower(static_cast<unsigned char>(*b++))) return false;
  }
  return *a == *b;
}

static bool addressToken(const char* value, size_t length, int& protocol, char id[7]) {
  while (length && isspace(static_cast<unsigned char>(*value))) { ++value; --length; }
  while (length && isspace(static_cast<unsigned char>(value[length-1]))) --length;
  const char* protocols[] = {"FANET:", "FLARM:", "ADSL:"};
  for (int p = 0; p < 3; ++p) {
    const size_t prefix = strlen(protocols[p]);
    if (length != prefix+6) continue;
    bool match = true;
    for (size_t i = 0; i < prefix; ++i)
      if (toupper(static_cast<unsigned char>(value[i])) != protocols[p][i]) match = false;
    if (!match) continue;
    for (int i = 0; i < 6; ++i) {
      const unsigned char c = value[prefix+i];
      if (!isxdigit(c)) return false;
      id[i] = toupper(c);
    }
    id[6] = '\0';
    protocol = p;
    return true;
  }
  return false;
}

bool normalizeFavorite(const char* input, char* output, size_t capacity,
                       char* error, size_t errorSize) {
  const auto fail = [&](const char* reason) {
    snprintf(error, errorSize, "%s", reason);
    return false;
  };
  size_t size = strlen(input);
  while (size && isspace(static_cast<unsigned char>(*input))) { ++input; --size; }
  while (size && isspace(static_cast<unsigned char>(input[size-1]))) --size;
  if (!memchr(input, ':', size)) {
    if (size >= capacity) return fail("Favorit: maximal 48 UTF-8-Bytes.");
    memcpy(output, input, size);
    output[size] = '\0';
    return true;
  }
  size_t used = 0, pos = 0;
  unsigned mask = 0;
  const char* protocols[] = {"FANET", "FLARM", "ADSL"};
  while (pos < size) {
    size_t end = pos;
    while (end < size && input[end] != ',') ++end;
    int protocol = -1;
    char id[7];
    if (!addressToken(input+pos, end-pos, protocol, id))
      return fail("Adressformat: FANET:ABC123,FLARM:DEF456,ADSL:123456.");
    if (mask & (1u << protocol)) return fail("Pro Pilot nur eine Adresse je Funkprotokoll.");
    mask |= 1u << protocol;
    char token[16];
    const int written = snprintf(token, sizeof(token), "%s%s:%s",
                                 used ? "," : "", protocols[protocol], id);
    if (used+written >= capacity) return fail("Favorit: maximal 48 UTF-8-Bytes.");
    memcpy(output+used, token, written);
    used += written;
    if (end < size && end+1 == size) return fail("Nach dem Komma fehlt eine Funkadresse.");
    pos = end+1;
  }
  output[used] = '\0';
  return true;
}

static bool matchesFavorite(const Favorite& favorite, const Target& target) {
  const char* value = favorite.match;
  if (!*value) return false;
  if (strchr(value, ':')) {
    do {
      const char* end = strchr(value, ',');
      int protocol;
      char id[7];
      if (!addressToken(value, end ? size_t(end-value) : strlen(value), protocol, id)) return false;
      if (equalFold(id, target.id) || equalFold(id, target.identityId)) return true;
      for (const auto& source : target.sourceIds)
        if (equalFold(id, source)) return true;
      if (!end) break;
      value = end+1;
    } while (*value);
    return false;
  }
  if (equalFold(value, target.id) || equalFold(value, target.identityId)) return true;
  for (const auto& source : target.sourceIds)
    if (equalFold(value, source)) return true;
  char clean[49];
  asciiText(clean, sizeof(clean), value);
  return target.name[0] && equalFold(clean, target.name);
}

static void canonicalIdentity(const DisplayConfig& config, const char* id, char canonical[7]) {
  char reachable[1+FAVORITES*3][7];
  int reached = 1;
  snprintf(reachable[0], 7, "%s", id);
  for (int pass = 0; pass <= FAVORITES; ++pass) {
    bool changed = false;
    for (const Favorite& favorite : config.favorites) {
      if (!strchr(favorite.match, ':') || !strchr(favorite.match, ',')) continue;
      char ids[3][7];
      int count = 0;
      const char* value = favorite.match;
      bool contains = false;
      while (*value && count < 3) {
        const char* end = strchr(value, ',');
        int protocol;
        if (!addressToken(value, end ? size_t(end-value) : strlen(value), protocol, ids[count])) break;
        for (int i = 0; i < reached; ++i)
          contains = contains || equalFold(reachable[i], ids[count]);
        ++count;
        if (!end) break;
        value = end+1;
      }
      if (!contains) continue;
      for (int i = 0; i < count; ++i) {
        bool known = false;
        for (int j = 0; j < reached; ++j) known = known || equalFold(ids[i], reachable[j]);
        if (!known && reached < 1+FAVORITES*3) {
          memcpy(reachable[reached++], ids[i], 7);
          changed = true;
        }
      }
    }
    if (!changed) break;
  }
  memcpy(canonical, reachable[0], 7);
  for (int i = 1; i < reached; ++i)
    if (strcmp(reachable[i], canonical) < 0) memcpy(canonical, reachable[i], 7);
}

void collectReceptionTargets(Snapshot& snapshot) {
  snapshot.status.aircraftCount = 0;
  memset(snapshot.status.aircraftByProtocol, 0, sizeof(snapshot.status.aircraftByProtocol));
  char identities[MAX_TARGETS][7];
  for (int i = 0; i < snapshot.targetCount; ++i) {
    const Target& target = snapshot.targets[i];
    if (!target.airborne || target.protocol > 2 || target.ageMs >= TARGET_TTL_MS) continue;
    ++snapshot.status.aircraftByProtocol[target.protocol];
    char identity[7];
    canonicalIdentity(snapshot.config, target.id, identity);
    bool known = false;
    for (int j = 0; j < snapshot.status.aircraftCount; ++j)
      known = known || !strcmp(identities[j], identity);
    if (!known) memcpy(identities[snapshot.status.aircraftCount++], identity, sizeof(identity));
  }
}

void mergeDisplayTargets(Snapshot& snapshot) {
  int count = 0;
  for (int i = 0; i < snapshot.targetCount; ++i) {
    Target incoming = snapshot.targets[i];
    if (incoming.protocol > 2 || !(snapshot.config.protocols & (1u << incoming.protocol)) ||
        incoming.ageMs >= TARGET_TTL_MS) continue;
    incoming.trailCount = 0;
    incoming.sourceMask = 1u << incoming.protocol;
    memset(incoming.sourceIds, 0, sizeof(incoming.sourceIds));
    memcpy(incoming.sourceIds[incoming.protocol], incoming.id, 7);
    canonicalIdentity(snapshot.config, incoming.id, incoming.identityId);
    int found = -1;
    for (int j = 0; j < count; ++j)
      if (!strcmp(snapshot.targets[j].identityId, incoming.identityId)) { found = j; break; }
    if (found < 0) {
      snapshot.targets[count++] = incoming;
      continue;
    }
    Target& current = snapshot.targets[found];
    char ids[3][7];
    memcpy(ids, current.sourceIds, sizeof(ids));
    snprintf(ids[incoming.protocol], 7, "%s", incoming.id);
    const uint8_t mask = current.sourceMask | incoming.sourceMask;
    if (incoming.ageMs < current.ageMs ||
        (incoming.ageMs == current.ageMs && incoming.protocol < current.protocol)) {
      if (!incoming.name[0]) snprintf(incoming.name, sizeof(incoming.name), "%s", current.name);
      if (!incoming.aircraft) incoming.aircraft = current.aircraft;
      current = incoming;
    } else {
      if (!current.name[0]) snprintf(current.name, sizeof(current.name), "%s", incoming.name);
      if (!current.aircraft) current.aircraft = incoming.aircraft;
    }
    current.sourceMask = mask;
    memcpy(current.sourceIds, ids, sizeof(ids));
  }
  snapshot.targetCount = count;
}

void filterDisplayTargets(Snapshot& snapshot) {
  int count = 0;
  for (int i = 0; i < snapshot.targetCount; ++i) {
    const Target& target = snapshot.targets[i];
    const unsigned category = isPedestrian(target) ? 4 :
        target.aircraft == 1 ? 1 : (target.airborne || target.aircraft != 0) ? 2 : 8;
    if (!(snapshot.config.targetTypes & category)) continue;
    if (snapshot.config.favoritesOnly && favoriteRank(snapshot.config, target) == FAVORITES) continue;
    snapshot.targets[count++] = target;
  }
  snapshot.targetCount = count;
}

int favoriteRank(const DisplayConfig& config, const Target& target) {
  for (int i = 0; i < FAVORITES; ++i) {
    if (matchesFavorite(config.favorites[i], target)) return i;
  }
  return FAVORITES;
}

void collectOgnFavorites(Snapshot& snapshot) {
  snapshot.ognCount = 0;
  for (int i = 0; i < FAVORITES; ++i) {
    const OgnFavorite& favorite = snapshot.config.ogn[i];
    if (!favorite.enabled || !ognFresh(snapshot.ogn[i], snapshot.now)) continue;
    bool local = false, duplicate = false;
    const int protocol = !strncmp(favorite.callsign, "FNT", 3) ? 0 :
        !strncmp(favorite.callsign, "OGN", 3) ? 2 : 1;
    for (int j = 0; j < snapshot.targetCount; ++j) {
      const Target& target = snapshot.targets[j];
      local = local || matchesFavorite(snapshot.config.favorites[i], target) ||
          (target.protocol == protocol && !strcmp(favorite.callsign+3, target.id)) ||
          !strcmp(favorite.callsign+3, target.sourceIds[protocol]);
    }
    for (int j = 0; j < snapshot.ognCount; ++j)
      duplicate = duplicate ||
          !strcmp(favorite.callsign, snapshot.config.ogn[snapshot.ognOrder[j]].callsign);
    if (!local && !duplicate) snapshot.ognOrder[snapshot.ognCount++] = i;
  }
}

unsigned radarAuxPage(const Snapshot& snapshot) {
  const auto& widgets = snapshot.config.widgets;
  const bool widget = snapshot.config.radarWeather && widgets.radarSlot &&
      widgets.radarSlot <= MAX_WIDGETS && widgets.slots[widgets.radarSlot-1].station;
  const unsigned pages = (snapshot.ognCount+2)/3 + (widget ? 1 : 0);
  const unsigned interval = std::max(10u, unsigned(widgets.intervalSeconds))*1000;
  const uint32_t elapsed = snapshot.manualPage >= 0 ?
      snapshot.manualElapsedMs : snapshot.receptionClock ?
      snapshot.receptionElapsedMs : snapshot.elapsedMs;
  uint32_t tick = elapsed/interval;
  if (snapshot.targetCount && snapshot.ognCount) {
    const unsigned receptionPages = radarPageCount(snapshot)+snapshot.ognCount;
    // Advance the inset across complete reception cycles, even with equal periods.
    tick = tick/receptionPages+tick%receptionPages;
  }
  return pages ? tick%pages : 0;
}

bool radarAuxIsOgn(const Snapshot& snapshot) {
  return snapshot.ognCount && radarAuxPage(snapshot) < unsigned((snapshot.ognCount+2)/3);
}

static int radarRowCapacity(const Snapshot& snapshot) {
  const auto& widgets = snapshot.config.widgets;
  const bool auxiliary = snapshot.ognCount || (snapshot.config.radarWeather &&
      widgets.radarSlot && widgets.radarSlot <= MAX_WIDGETS &&
      widgets.slots[widgets.radarSlot-1].station);
  return auxiliary ? 4 : snapshot.targetCount <= 4 ? 4 : snapshot.targetCount <= 7 ? 7 : 10;
}

int radarPageCount(const Snapshot& snapshot) {
  unsigned mask = 0;
  int pinned = 0;
  for (int i = 0; i < snapshot.targetCount; ++i) {
    const int rank = favoriteRank(snapshot.config, snapshot.targets[i]);
    if (rank < FAVORITES && !(mask & (1U << rank))) { mask |= 1U << rank; ++pinned; }
  }
  const int capacity = radarRowCapacity(snapshot);
  if (pinned >= capacity) pinned = 0;
  const int available = capacity-pinned;
  return std::max(1, (snapshot.targetCount-pinned+available-1)/available);
}

const char* targetName(const Snapshot& snapshot, int index) {
  const Target& target = snapshot.targets[index];
  const int rank = favoriteRank(snapshot.config, target);
  if (rank < FAVORITES && snapshot.config.favorites[rank].label[0]) {
    return snapshot.config.favorites[rank].label;
  }
  return target.name[0] ? target.name : target.id;
}

float distanceKm(double lat1, double lon1, double lat2, double lon2) {
  const double a = pow(sin((lat2 - lat1) * RAD / 2), 2) +
      cos(lat1 * RAD) * cos(lat2 * RAD) * pow(sin((lon2 - lon1) * RAD / 2), 2);
  return static_cast<float>(12742.0 * asin(sqrt(std::min(1.0, std::max(0.0, a)))));
}

float niceRange(float km) {
  const float steps[] = {1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 25000};
  for (float step : steps) {
    if (km <= step) return step;
  }
  return steps[sizeof(steps) / sizeof(steps[0]) - 1];
}

Point projectPosition(const Snapshot& snapshot, double lat, double lon, float range) {
  const double dlon = (lon - snapshot.lon) * RAD;
  const double lat1 = snapshot.lat * RAD, lat2 = lat * RAD;
  const double bearing = atan2(sin(dlon) * cos(lat2),
      cos(lat1) * sin(lat2) - sin(lat1) * cos(lat2) * cos(dlon));
  const double pixels = distanceKm(snapshot.lat, snapshot.lon, lat, lon) *
      RADIUS / range;
  Point point;
  point.x = CENTER_X + static_cast<int>(lround(pixels * sin(bearing)));
  point.y = CENTER_Y - static_cast<int>(lround(pixels * cos(bearing)));
  return point;
}

bool clipRadarSegment(Point& start, Point& end) {
  const double x = start.x - CENTER_X, y = start.y - CENTER_Y;
  const double dx = double(end.x) - start.x, dy = double(end.y) - start.y;
  const double a = dx*dx + dy*dy;
  const double c = x*x+y*y-RADIUS*RADIUS;
  if (!a) return c <= 0;
  const double b = 2*(x*dx+y*dy);
  const double discriminant = b*b-4*a*c;
  if (discriminant < 0) return false;
  const double root = sqrt(discriminant);
  const double low = std::max(0.0, (-b-root)/(2*a));
  const double high = std::min(1.0, (-b+root)/(2*a));
  if (low > high) return false;
  end = Point(int(lround(start.x+high*dx)), int(lround(start.y+high*dy)));
  start = Point(int(lround(start.x+low*dx)), int(lround(start.y+low*dy)));
  return true;
}

Layout makeLayout(const Snapshot& snapshot, uint32_t pageTick, float previousRange) {
  Layout layout;
  const int count = snapshot.targetCount;
  float farthest = 0;
  for (int i = 0; i < count; ++i) {
    layout.order[i] = i;
    layout.favoriteRank[i] = favoriteRank(snapshot.config, snapshot.targets[i]);
    if (snapshot.stationValid) {
      farthest = std::max(farthest, distanceKm(snapshot.lat, snapshot.lon,
          snapshot.targets[i].lat, snapshot.targets[i].lon));
      const Target& target = snapshot.targets[i];
      if (target.airborne) {
        for (int j = 0; j < target.trailCount; ++j) {
          if (target.trail[j].ageMs <= TRAIL_TTL_MS &&
              validPosition(target.trail[j].lat, target.trail[j].lon)) {
            farthest = std::max(farthest, distanceKm(snapshot.lat, snapshot.lon,
                target.trail[j].lat, target.trail[j].lon));
          }
        }
      }
    }
  }
  std::sort(layout.order, layout.order + count, [&](int a, int b) {
    if (layout.favoriteRank[a] != layout.favoriteRank[b]) {
      return layout.favoriteRank[a] < layout.favoriteRank[b];
    }
    const int idOrder = strcmp(snapshot.targets[a].id, snapshot.targets[b].id);
    return idOrder ? idOrder < 0 : snapshot.targets[a].protocol < snapshot.targets[b].protocol;
  });
  layout.rangeKm = niceRange(farthest * 1.15f);
  // Shrink only after substantial movement, but always expand immediately.
  if (previousRange > layout.rangeKm && farthest * 1.15f > previousRange * 0.35f) {
    layout.rangeKm = previousRange;
  }
  // Only one received target per favorite is pinned; duplicate names still page.
  bool usedFavorite[FAVORITES] = {};
  int arranged[MAX_TARGETS], rest[MAX_TARGETS], restCount = 0;
  for (int i = 0; i < count; ++i) {
    const int index = layout.order[i], rank = layout.favoriteRank[index];
    if (rank < FAVORITES && !usedFavorite[rank]) {
      usedFavorite[rank] = true;
      arranged[layout.pinnedCount++] = index;
    } else {
      rest[restCount++] = index;
    }
  }
  for (int i = 0; i < restCount; ++i) arranged[layout.pinnedCount + i] = rest[i];
  std::copy(arranged, arranged + count, layout.order);
  const WidgetSettings& widgets = snapshot.config.widgets;
  const bool radarWidget = snapshot.ognCount || (snapshot.config.radarWeather && widgets.radarSlot &&
      widgets.radarSlot <= MAX_WIDGETS &&
      widgets.slots[widgets.radarSlot-1].station);
  const int capacity = radarRowCapacity(snapshot);
  if (layout.pinnedCount >= capacity) {
    layout.pinnedCount = 0;
    restCount = count;
    std::copy(arranged, arranged+count, rest);
  }
  const int available = capacity - layout.pinnedCount;
  layout.pages = std::max(1, (restCount + available - 1) / available);
  layout.page = static_cast<int>(pageTick % layout.pages);
  for (int i = 0; i < layout.pinnedCount; ++i) {
    layout.visible[layout.visibleCount++] = arranged[i];
  }
  for (int i = layout.page * available;
       i < std::min(restCount, (layout.page + 1) * available); ++i) {
    layout.visible[layout.visibleCount++] = rest[i];
  }
  layout.rowHeight = (radarWidget ? 198 : 364) / std::max(1, std::min(count, capacity));

  if (!snapshot.stationValid) return layout;
  for (int i = 0; i < count; ++i) {
    layout.points[i] = projectPosition(snapshot, snapshot.targets[i].lat,
                                      snapshot.targets[i].lon, layout.rangeKm);
  }
  Rect occupied[MAX_TARGETS * 2 + 3];
  int occupiedCount = 0;
  occupied[occupiedCount++] = {CENTER_X-28, CENTER_Y-13, 56, 38};
  for (int i = 0; i < count; ++i) {
    occupied[occupiedCount++] = {layout.points[i].x-13, layout.points[i].y-15, 26, 31};
  }
  for (int i = 0; i < 2; ++i) {
    RangeLabel& label = layout.ranges[i];
    const float km = layout.rangeKm * (i+1) / 2;
    if (km < 1) snprintf(label.text, sizeof(label.text), "%.0f m", km*1000);
    else if (floorf(km) == km) snprintf(label.text, sizeof(label.text), "%.0f km", km);
    else snprintf(label.text, sizeof(label.text), "%.1f km", km);
    const int width = strlen(label.text)*12+8;
    const int radius = RADIUS*(i+1)/2;
    const int angles[] = {45, 135, 225, 315, 30, 150, 210, 330};
    bool placed = false;
    for (int angle : angles) {
      Rect candidate(CENTER_X+int(lround(radius*cos(angle*RAD)))-width/2,
                     CENTER_Y+int(lround(radius*sin(angle*RAD)))-12, width, 24);
      bool blocked = candidate.x < 10 || candidate.y < 144 ||
          candidate.x+candidate.w > 447 || candidate.y+candidate.h > 440;
      for (int j = 0; j < occupiedCount && !blocked; ++j)
        blocked = overlaps(candidate, occupied[j]);
      if (!blocked) { label.rect = candidate; placed = true; break; }
    }
    if (!placed) {
      char distance[20];
      snprintf(distance, sizeof(distance), "%s", label.text);
      snprintf(label.text, sizeof(label.text), "R%d %.12s", (i+1)*2, distance);
      label.scale = 1;
      label.rect = Rect(14, 151+i*20, strlen(label.text)*6+8, 14);
    }
    occupied[occupiedCount++] = label.rect;
  }
  // Favor the targets on the current list page, then label the remaining ones.
  int labelOrder[MAX_TARGETS], labelCount = 0;
  bool included[MAX_TARGETS] = {};
  for (int i = 0; i < layout.visibleCount; ++i) {
    const int index = layout.visible[i];
    labelOrder[labelCount++] = index;
    included[index] = true;
  }
  for (int i = 0; i < count; ++i) {
    if (!included[layout.order[i]]) labelOrder[labelCount++] = layout.order[i];
  }
  for (int n = 0; n < count; ++n) {
    const int i = labelOrder[n];
    RadarLabel& label = layout.labels[i];
    label.scale = count <= 7 ? 2 : 1;
    asciiText(label.text, sizeof(label.text), targetName(snapshot, i));
    const int maxChars = label.scale == 2 ? 12 : 15;
    if (static_cast<int>(strlen(label.text)) > maxChars) {
      memcpy(label.text + maxChars - 3, "...", 4);
    }
    const int width = static_cast<int>(strlen(label.text)) * 6 * label.scale + 8;
    const int height = label.scale * 8 + 8;
    const Point p = layout.points[i];
    const Rect candidates[] = {
      {p.x+16, p.y-height/2, width, height}, {p.x-width-16, p.y-height/2, width, height},
      {p.x-width/2, p.y-height-18, width, height}, {p.x-width/2, p.y+22, width, height},
      {p.x+16, p.y-height-18, width, height}, {p.x-width-16, p.y+22, width, height},
      {p.x+25, p.y+12, width, height}, {p.x-width-25, p.y-height-14, width, height}
    };
    for (const Rect& candidate : candidates) {
      if (candidate.x < 10 || candidate.y < 144 ||
          candidate.x + candidate.w > 447 || candidate.y + candidate.h > 440) continue;
      bool collision = false;
      for (int k = 0; k < occupiedCount; ++k) {
        if (overlaps(candidate, occupied[k])) {
          collision = true;
          break;
        }
      }
      if (!collision) {
        label.rect = candidate;
        label.visible = true;
        occupied[occupiedCount++] = candidate;
        break;
      }
    }
  }
  return layout;
}

}  // namespace flat
