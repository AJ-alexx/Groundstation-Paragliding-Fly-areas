#include "display_model.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <cstdlib>
#include <ctime>

using namespace flat;

static PageButtonAction tap(PageButton& button, uint32_t at) {
  assert(button.poll(true, at) == PageButtonAction::None);
  assert(button.poll(true, at+30) == PageButtonAction::None);
  assert(button.poll(false, at+80) == PageButtonAction::None);
  return button.poll(false, at+110);
}

static void configureOgn(Snapshot& frame) {
  frame.now = 1800000000;
  strcpy(frame.config.favorites[0].match, "FLARM:ABC123");
  strcpy(frame.config.favorites[0].label, "Alex");
  frame.config.ogn[0].enabled = true;
  strcpy(frame.config.ogn[0].callsign, "FLRABC123");
}

static void receiveOgn(Snapshot& frame) {
  frame.ogn[0].available = true;
  frame.ogn[0].timestamp = frame.now;
  frame.ogn[0].lat = 48;
  frame.ogn[0].lon = 8;
  collectOgnFavorites(frame);
}

static void checkReceptionNavigation() {
  Snapshot frame;
  frame.now = 1800000000;
  frame.config.widgets.clock = true;
  for (int i = 0; i < 3; ++i) {
    frame.config.ogn[i].enabled = true;
    snprintf(frame.config.ogn[i].callsign, sizeof(frame.config.ogn[i].callsign), "FLRAAAAA%d", i);
    frame.ogn[i].available = true;
    frame.ogn[i].timestamp = frame.now;
  }
  frame.targetCount = 9;
  for (int i = 0; i < frame.targetCount; ++i)
    snprintf(frame.targets[i].id, sizeof(frame.targets[i].id), "%06X", unsigned(i+1)&0xffffffU);
  collectOgnFavorites(frame);
  PageNavigation navigation;
  std::set<int> visited;
  // Starting reception shows the pilots at once: three radar pages, three
  // OGN pilots. Each further round opens with the group image, once.
  int images = 0;
  for (int step = 0; step < 21; ++step) {
    frame.elapsedMs = step*30000;
    frame.sequence = 999; // Fresh snapshots must not restart or skip reception subpages.
    navigation.apply(frame);
    const auto page = displayPage(frame);
    const int position = step%7;
    if (position < 3) {
      assert(page.kind == DisplayPageKind::Radar);
      const auto layout = makeLayout(frame, frame.sequence);
      assert(layout.pages == radarPageCount(frame) && layout.page == position);
      visited.insert(layout.page);
    } else if (position < 6) {
      assert(page.kind == DisplayPageKind::Ogn && ognMapFavorite(frame) == position-3);
      visited.insert(3+ognMapFavorite(frame));
    } else {
      assert(page.kind == DisplayPageKind::ReceptionIntro && receptionImageActive(frame));
      assert(frame.manualPage < 0 && page.pages == 7);
      ++images;
    }
    navigation.presented(frame);
  }
  assert(visited.size() == 6 && images == 3);
  frame.elapsedMs = 90000;
  navigation.apply(frame);
  navigation.presented(frame);
  const uint64_t first = displayPageKey(frame, Layout());
  navigation.apply(frame, PageButtonAction::Next);
  assert(ognMapFavorite(frame) == 1 && frame.manualPage >= 0);
  assert(first != displayPageKey(frame, Layout()));
  navigation.apply(frame, PageButtonAction::Next);
  assert(ognMapFavorite(frame) == 2);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(ognMapFavorite(frame) == 1);
  frame.elapsedMs += 600000;
  frame.sequence = 888;
  navigation.apply(frame);
  assert(ognMapFavorite(frame) == 1);
  std::swap(frame.ognOrder[0], frame.ognOrder[1]);
  navigation.apply(frame);
  assert(ognMapFavorite(frame) == 1); // Identity, not an array offset.
  frame.ogn[1].available = false; // Also the result of a hidden/privacy message.
  collectOgnFavorites(frame);
  navigation.apply(frame);
  assert(ognMapFavorite(frame) == 0);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::Radar);
  assert(makeLayout(frame, frame.sequence).page == 2);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(makeLayout(frame, frame.sequence).page == 1);
  navigation.apply(frame, PageButtonAction::Next);
  assert(makeLayout(frame, frame.sequence).page == 2);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Next);
  assert(displayPage(frame).kind == DisplayPageKind::Ogn);
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.apply(frame, PageButtonAction::Previous); // A queued click after triple-click.
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::Ogn && ognMapFavorite(frame) == 2);
  frame.targetCount = 0;
  navigation.apply(frame);
  assert(ognMapFavorite(frame) == 2);
  navigation.apply(frame, PageButtonAction::Next);
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  navigation.apply(frame, PageButtonAction::Next);
  assert(ognMapFavorite(frame) == 0);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(ognMapFavorite(frame) == 2);
  frame.now += OGN_TTL_SECONDS;
  collectOgnFavorites(frame);
  navigation.apply(frame);
  assert(frame.manualPage < 0 && displayPage(frame).kind != DisplayPageKind::Ogn);

  {
    Snapshot inset = frame;
    inset.targetCount = 1;
    inset.now = 1800000000;
    inset.ogn[1].available = true;
    inset.config.widgets.radarSlot = 1;
    inset.config.widgets.slots[0].station = 47800;
    collectOgnFavorites(inset);
    PageNavigation insetNavigation;
    std::set<unsigned> auxiliary;
    for (int cycle = 0; cycle < 4; ++cycle) {
      inset.elapsedMs = cycle*150000;  // a full round: image, radar, three OGN pilots
      insetNavigation.apply(inset);
      assert(displayPage(inset).kind == DisplayPageKind::Radar);
      auxiliary.insert(radarAuxPage(inset));
      insetNavigation.presented(inset);
    }
    assert(auxiliary.size() == 2); // OGN inset and weather both remain reachable.
    const unsigned fixed = radarAuxPage(inset);
    insetNavigation.apply(inset, PageButtonAction::Next);
    insetNavigation.apply(inset, PageButtonAction::Previous);
    assert(displayPage(inset).kind == DisplayPageKind::Radar && radarAuxPage(inset) == fixed);
  }

  for (int count = 0; count <= MAX_TARGETS; ++count) {
    frame.targetCount = count;
    for (int i = 0; i < FAVORITES; ++i) {
      snprintf(frame.config.favorites[i].match, sizeof(frame.config.favorites[i].match),
               "FANET:%06X", i+1);
      for (int auxiliary : {0, 1}) {
        frame.config.widgets.radarSlot = auxiliary;
        frame.config.widgets.slots[0].station = 47800;
        assert(radarPageCount(frame) == makeLayout(frame, 0).pages);
      }
    }
  }
}

static void checkDhvPages() {
  Snapshot frame;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  frame.config.widgets.slots[0].station = 47800;
  // The automatic rotation starts with the reception and station images.
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && displayPage(frame).pages == 3);
  frame.dhv.pages[0] = 2;  // two pages for the first club,
  frame.dhv.pages[1] = 1;  // one for the second
  // Without reception every club page takes its turn in the automatic rotation.
  std::set<uint64_t> keys;
  for (int step = 0; step < 14; ++step) {
    frame.elapsedMs = step*30000;
    const auto page = displayPage(frame);
    assert(page.pages == 7 && page.index == step%7);
    if (step%7 == 0) assert(page.kind == DisplayPageKind::ReceptionIntro);
    else if (step%7 == 1) assert(page.kind == DisplayPageKind::StationsIntro);
    else if (step%7 == 2) assert(page.kind == DisplayPageKind::Widgets);
    else if (step%7 == 3) assert(page.kind == DisplayPageKind::DhvIntro);
    else {
      int club = -1, sub = -1;
      assert(page.kind == DisplayPageKind::Dhv && page.dhv == step%7-4);
      assert(dhvLocate(frame.dhv, page.dhv, club, sub));
      assert(club == (step%7 == 6 ? 1 : 0) && sub == (step%7 == 5 ? 1 : 0));
    }
    keys.insert(displayPageKey(frame, Layout()));
  }
  assert(keys.size() == 7);
  frame.config.widgets.clock = true;
  frame.elapsedMs = 7*30000;
  assert(displayPage(frame).kind == DisplayPageKind::Clock && displayPage(frame).pages == 8);
  frame.config.widgets.clock = false;
  frame.config.widgets.slots[0].station = 0;
  frame.elapsedMs = 30000;
  assert(displayPage(frame).kind == DisplayPageKind::DhvIntro && displayPage(frame).pages == 5);

  // Reception keeps its own rotation: its image, radar and OGN, never club flights.
  frame.config.widgets.slots[0].station = 47800;
  configureOgn(frame);
  receiveOgn(frame);
  frame.targetCount = 1;
  strcpy(frame.targets[0].id, "ABCDEF");
  PageNavigation navigation;
  for (int step = 0; step < 12; ++step) {
    frame.elapsedMs = step*30000;
    navigation.apply(frame);
    const auto kind = displayPage(frame).kind;
    assert(kind == DisplayPageKind::Radar || kind == DisplayPageKind::Ogn ||
           kind == DisplayPageKind::ReceptionIntro);
    assert((kind == DisplayPageKind::ReceptionIntro) == (step%3 == 2));
    navigation.presented(frame);
  }
  for (int step = 0; step < 8; ++step) {
    navigation.apply(frame, PageButtonAction::Next);
    const auto kind = displayPage(frame).kind;
    assert(kind == DisplayPageKind::Radar || kind == DisplayPageKind::Ogn ||
           kind == DisplayPageKind::ReceptionIntro);
    navigation.presented(frame);
  }
  // After releasing all pages each club page is reachable exactly once per round,
  // forwards and backwards, and a fresh snapshot does not move the selection.
  // Released from the automatic reception view: paging by hand, the long
  // press on a radar or OGN page closes the reception group instead.
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::AllPages);
  navigation.presented(frame);
  const int pages = displayPage(frame).pages;
  // Radar, OGN, reception image; station image, widget, station image again;
  // DHV image, three club pages, DHV image again. No station overview.
  assert(pages == 11);
  for (const auto action : {PageButtonAction::Next, PageButtonAction::Previous}) {
    int clubPages[3] = {}, others = 0;
    for (int step = 0; step < pages; ++step) {
      navigation.apply(frame, action);
      const auto page = displayPage(frame);
      if (page.kind == DisplayPageKind::Dhv) {
        ++clubPages[page.dhv];
        const int selected = page.dhv;
        frame.elapsedMs += 600000;
        navigation.apply(frame);
        assert(displayPage(frame).kind == DisplayPageKind::Dhv && displayPage(frame).dhv == selected);
      } else ++others;
      navigation.presented(frame);
    }
    assert(clubPages[0] == 1 && clubPages[1] == 1 && clubPages[2] == 1 && others == pages-3);
  }
  // A club page that disappears leaves a valid page selected.
  while (displayPage(frame).kind != DisplayPageKind::Dhv || displayPage(frame).dhv != 2) {
    navigation.apply(frame, PageButtonAction::Next);
    navigation.presented(frame);
  }
  frame.dhv.pages[0] = 1;
  frame.dhv.pages[1] = 0;
  navigation.apply(frame);
  const auto remaining = displayPage(frame);
  assert(remaining.pages == pages-2 && remaining.index < remaining.pages);
  int club = 0, sub = 0;
  assert(remaining.kind != DisplayPageKind::Dhv || dhvLocate(frame.dhv, remaining.dhv, club, sub));
  // Automatic mode returns to the reception rotation.
  navigation.apply(frame, PageButtonAction::Automatic);
  assert(displayPage(frame).kind == DisplayPageKind::Radar ||
         displayPage(frame).kind == DisplayPageKind::Ogn);
}

static void checkOrderedPages() {
  Snapshot frame;
  configureOgn(frame);
  frame.config.widgets.slots[0].station = 47800;
  frame.config.widgets.slots[1].station = 47801;
  frame.config.widgets.forecastView = ForecastView::Alternating;
  frame.config.widgets.clock = true;
  frame.sites.enabled = true;
  frame.sites.today.count = 1;  // one list page
  frame.dhv.pages[0] = 1;
  frame.dhv.pages[DHV_GENERAL] = 1;
  // Paging manually, every open group shows its image before its first and
  // again after its last page. The station overview is not part of it.
  const DisplayPageKind manual[] = {
      DisplayPageKind::Radar, DisplayPageKind::Ogn, DisplayPageKind::ReceptionIntro,
      DisplayPageKind::StationsIntro, DisplayPageKind::Widgets, DisplayPageKind::Widgets,
      DisplayPageKind::StationsIntro,
      DisplayPageKind::WeatherIntro,
      DisplayPageKind::Forecast, DisplayPageKind::Forecast, DisplayPageKind::Clouds,
      DisplayPageKind::WeatherIntro,
      DisplayPageKind::SitesIntro, DisplayPageKind::Sites, DisplayPageKind::SitesIntro,
      DisplayPageKind::CompassIntro, DisplayPageKind::Rose, DisplayPageKind::CompassIntro,
      DisplayPageKind::DhvIntro, DisplayPageKind::Dhv, DisplayPageKind::Dhv,
      DisplayPageKind::DhvIntro,
      DisplayPageKind::Clock};
  const int manualPages = int(sizeof(manual)/sizeof(manual[0]));
  // The radar and OGN pages exist only while their source receives.
  frame.now = 1800000000;
  frame.targetCount = 1;
  strcpy(frame.targets[0].id, "ABCDEF");
  receiveOgn(frame);
  for (int i = 0; i < manualPages; ++i) {
    frame.manualPage = i;
    const auto page = displayPage(frame);
    assert(page.kind == manual[i] && page.pages == manualPages);
    if (i == 4 || i == 5) assert(page.slots[0] == i-4);
    if (i == 13) assert(page.sites == 0);
    if (i == 19 || i == 20) assert(page.dhv == i-19);
  }
  // Without a source's reception its empty page is left out: radar only,
  // OGN only, then neither, where the reception group is its image alone.
  frame.ogn[0].available = false;
  collectOgnFavorites(frame);
  for (int i = 0; i < manualPages-1; ++i) {
    frame.manualPage = i;
    assert(displayPage(frame).kind == manual[i < 1 ? i : i+1] && displayPage(frame).pages == manualPages-1);
  }
  frame.targetCount = 0;
  receiveOgn(frame);
  for (int i = 0; i < manualPages-1; ++i) {
    frame.manualPage = i;
    assert(displayPage(frame).kind == manual[i+1] && displayPage(frame).pages == manualPages-1);
  }
  frame.ogn[0].available = false;
  collectOgnFavorites(frame);
  for (int i = 0; i < manualPages-2; ++i) {
    frame.manualPage = i;
    assert(displayPage(frame).kind == manual[i+2] && displayPage(frame).pages == manualPages-2);
  }
  // The automatic rotation without reception shows every group image once,
  // before the group's pages, and neither radar nor OGN.
  const DisplayPageKind automatic[] = {
      DisplayPageKind::ReceptionIntro,
      DisplayPageKind::StationsIntro, DisplayPageKind::Widgets, DisplayPageKind::Widgets,
      DisplayPageKind::WeatherIntro,
      DisplayPageKind::Forecast, DisplayPageKind::Forecast, DisplayPageKind::Clouds,
      DisplayPageKind::SitesIntro, DisplayPageKind::Sites,
      DisplayPageKind::CompassIntro, DisplayPageKind::Rose,
      DisplayPageKind::DhvIntro, DisplayPageKind::Dhv, DisplayPageKind::Dhv,
      DisplayPageKind::Clock};
  const int automaticPages = int(sizeof(automatic)/sizeof(automatic[0]));
  frame.manualPage = -1;
  for (int i = 0; i < 2*automaticPages; ++i) {
    frame.elapsedMs = uint32_t(i)*30000;
    const auto page = displayPage(frame);
    assert(page.kind == automatic[i%automaticPages] && page.pages == automaticPages);
  }
  // The stored bits of the former image switches no longer hide anything.
  frame.manualPage = 0;
  const int manualBefore = displayPage(frame).pages;
  frame.config.widgets.hiddenPages |= 2 | 4 | 8;
  assert(displayPage(frame).pages == manualBefore);
  frame.manualPage = -1;
  frame.elapsedMs = 0;
  assert(displayPage(frame).pages == automaticPages);
}

static int countPages(Snapshot& frame, DisplayPageKind kind, bool manual) {
  const int saved = frame.manualPage;
  const uint32_t elapsed = frame.elapsedMs;
  frame.manualPage = manual ? 0 : -1;
  frame.elapsedMs = 0;
  const int pages = displayPage(frame).pages;
  int found = 0;
  for (int i = 0; i < pages; ++i) {
    if (manual) frame.manualPage = i;
    else frame.elapsedMs = uint32_t(i)*30000;
    found += displayPage(frame).kind == kind;
  }
  frame.manualPage = saved;
  frame.elapsedMs = elapsed;
  return found;
}

static void checkGroups() {
  Snapshot frame;
  configureOgn(frame);
  frame.config.widgets.slots[0].station = 47800;
  frame.config.widgets.clock = true;
  frame.sites.enabled = true;
  frame.sites.today.count = 1;  // one list page
  frame.dhv.pages[0] = 1;
  struct Group { uint8_t bit; DisplayPageKind image, content; const char* name; };
  const Group groups[] = {
      {GROUP_RECEPTION, DisplayPageKind::ReceptionIntro, DisplayPageKind::Radar, "Empfang"},
      {GROUP_STATIONS, DisplayPageKind::StationsIntro, DisplayPageKind::Widgets, "Wetterstationen"},
      {GROUP_WEATHER, DisplayPageKind::WeatherIntro, DisplayPageKind::Forecast, "Wetterbericht"},
      {GROUP_SITES, DisplayPageKind::SitesIntro, DisplayPageKind::Sites, "Fluggel\u00e4nde"},
      {GROUP_COMPASS, DisplayPageKind::CompassIntro, DisplayPageKind::Rose, "Kompass Fluggebiete"},
      {GROUP_DHV, DisplayPageKind::DhvIntro, DisplayPageKind::Dhv, "DHV-XC"}};
  for (const Group& group : groups) {
    assert(displayGroup(group.image) == group.bit && !displayGroup(group.content));
    assert(!strcmp(displayGroupName(group.bit), group.name));
  }
  assert(!displayGroup(DisplayPageKind::Clock) && !displayGroup(DisplayPageKind::Status));

  // Model: a closed group keeps exactly its image, manually and in the
  // automatic rotation, and loses its pages; the other groups and the clock
  // are untouched. The station overview is in neither order.
  const int manualPages = (frame.manualPage = 0, displayPage(frame).pages);
  frame.manualPage = -1;
  const int automaticPages = displayPage(frame).pages;
  // No reception: the reception group is its image alone, in both orders.
  assert(manualPages == 18 && automaticPages == 13);
  for (const Group& group : groups) {
    frame.closedGroups = 0;
    // Open: image before and after the pages manually, once automatically.
    assert(countPages(frame, group.image, true) == (group.bit == GROUP_RECEPTION ? 1 : 2));
    assert(countPages(frame, group.image, false) == 1);
    frame.closedGroups = group.bit;
    assert(countPages(frame, group.image, true) == 1);
    assert(countPages(frame, group.image, false) == 1);
    assert(countPages(frame, group.content, true) == 0);
    assert(countPages(frame, group.content, false) == 0);
    for (const Group& other : groups) {
      if (other.bit == group.bit) continue;
      assert(countPages(frame, other.image, true) == (other.bit == GROUP_RECEPTION ? 1 : 2));
      assert(countPages(frame, other.image, false) == 1);
      assert(countPages(frame, other.content, true) == (other.bit == GROUP_RECEPTION ? 0 : 1) ||
             other.bit == GROUP_SITES);
    }
    assert(countPages(frame, DisplayPageKind::Clock, true) == 1);
    assert(countPages(frame, DisplayPageKind::Clock, false) == 1);
    assert(countPages(frame, DisplayPageKind::Status, true) == 0);
    assert(countPages(frame, DisplayPageKind::Status, false) == 0);
    frame.manualPage = 0;
    if (group.bit != GROUP_RECEPTION) assert(displayPage(frame).pages < manualPages);
    frame.manualPage = -1;
    if (group.bit != GROUP_RECEPTION) assert(displayPage(frame).pages < automaticPages);
  }
  // With reception the open reception group has its pages, the closed none.
  frame.now = 1800000000;
  frame.targetCount = 1;
  strcpy(frame.targets[0].id, "ABCDEF");
  receiveOgn(frame);
  frame.closedGroups = 0;
  assert(countPages(frame, DisplayPageKind::Radar, true) == 1);
  assert(countPages(frame, DisplayPageKind::Ogn, true) == 1);
  assert(countPages(frame, DisplayPageKind::ReceptionIntro, true) == 1);
  frame.closedGroups = GROUP_RECEPTION;
  assert(countPages(frame, DisplayPageKind::Radar, true) == 0);
  assert(countPages(frame, DisplayPageKind::Ogn, true) == 0);
  assert(countPages(frame, DisplayPageKind::ReceptionIntro, true) == 1);
  frame.targetCount = 0;
  frame.ogn[0].available = false;
  collectOgnFavorites(frame);
  frame.closedGroups = GROUP_WEATHER;
  assert(countPages(frame, DisplayPageKind::Clouds, true) == 0);
  assert(countPages(frame, DisplayPageKind::Clouds, false) == 0);
  frame.closedGroups = GROUP_RECEPTION;
  assert(countPages(frame, DisplayPageKind::Ogn, true) == 0);
  // Everything closed: the six images and the clock remain in both orders.
  frame.closedGroups = GROUP_ALL;
  for (const bool manual : {true, false}) {
    frame.manualPage = manual ? 0 : -1;
    assert(displayPage(frame).pages == 7 && displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    for (const Group& group : groups) assert(countPages(frame, group.image, manual) == 1);
  }
  frame.manualPage = -1;
  // A group without pages has no image, and a switched-off image cannot
  // leave its group closed and unreachable.
  frame.closedGroups = 0;
  frame.config.widgets.slots[0].station = 0;
  assert(countPages(frame, DisplayPageKind::StationsIntro, true) == 0);
  assert(countPages(frame, DisplayPageKind::StationsIntro, false) == 0);
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages = HIDE_CLOUDS;
  assert(countPages(frame, DisplayPageKind::WeatherIntro, true) == 0);
  assert(countPages(frame, DisplayPageKind::WeatherIntro, false) == 0);
  frame.config.widgets.hiddenPages = 0;
  frame.config.widgets.forecast = true;
  frame.config.widgets.slots[0].station = 47800;
  frame.closedGroups = 0;

  // Button: only a long press on the shown group image toggles the group.
  PageNavigation navigation;
  const auto show = [&](DisplayPageKind kind) {
    for (int i = 0; i < 40 && displayPage(frame).kind != kind; ++i) {
      navigation.apply(frame, PageButtonAction::Next);
      navigation.presented(frame);
    }
    assert(displayPage(frame).kind == kind);
  };
  navigation.apply(frame);
  navigation.presented(frame);
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && !navigation.closedGroups());
  show(DisplayPageKind::Widgets);
  // Paging within a group, the long press on one of its pages closes it:
  // the closed group image follows, from where it can be opened again.
  assert(navigation.apply(frame, PageButtonAction::AllPages));
  assert(navigation.closedGroups() == GROUP_STATIONS &&
         displayPage(frame).kind == DisplayPageKind::StationsIntro);
  navigation.presented(frame);
  assert(navigation.apply(frame, PageButtonAction::AllPages));
  assert(!navigation.closedGroups() && displayPage(frame).kind == DisplayPageKind::StationsIntro);
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);
  for (const Group& group : groups) {
    show(group.image);
    // Short, double and triple clicks never toggle.
    assert(!navigation.closedGroups());
    assert(navigation.apply(frame, PageButtonAction::AllPages));  // consumed: no splash
    assert(navigation.closedGroups() == group.bit && frame.closedGroups == group.bit);
    assert(displayPage(frame).kind == group.image);  // stays on the image
    navigation.presented(frame);
    // Paging on skips the closed group in both directions.
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind != group.content && displayPage(frame).kind != group.image);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == group.image);
    navigation.presented(frame);
    // The image is offered again after a full round.
    const int pages = displayPage(frame).pages;
    for (int i = 0; i < pages; ++i) {
      navigation.apply(frame, PageButtonAction::Next);
      assert(displayPage(frame).kind != group.content);
      assert(i == pages-1 || displayPage(frame).kind != group.image);
      navigation.presented(frame);
    }
    assert(displayPage(frame).kind == group.image);
    // A fresh snapshot keeps the state; a covered image does not toggle.
    frame.closedGroups = 0;
    navigation.apply(frame);
    assert(frame.closedGroups == group.bit);
    navigation.apply(frame, PageButtonAction::AllPages, false);
    assert(navigation.closedGroups() == group.bit);
    navigation.presented(frame);
    show(group.image);
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(!navigation.closedGroups() && displayPage(frame).kind == group.image);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    navigation.presented(frame);
    assert(group.bit == GROUP_RECEPTION || displayPage(frame).kind == group.content);
    if (group.bit != GROUP_RECEPTION) {
      // After the group's last page its image returns, and the group can be
      // closed right there; the single remaining image opens it again.
      int contentPages = 1;
      for (; contentPages < 6 && !displayGroup(displayPage(frame).kind); ++contentPages) {
        navigation.apply(frame, PageButtonAction::Next);
        navigation.presented(frame);
      }
      assert(displayPage(frame).kind == group.image && contentPages >= 2);
      const int last = frame.manualPage;
      navigation.apply(frame, PageButtonAction::Previous);
      assert(!displayGroup(displayPage(frame).kind));  // really the image after the pages
      navigation.apply(frame, PageButtonAction::Next);
      assert(frame.manualPage == last);
      navigation.presented(frame);
      assert(navigation.apply(frame, PageButtonAction::AllPages));
      assert(navigation.closedGroups() == group.bit && displayPage(frame).kind == group.image);
      navigation.presented(frame);
      navigation.apply(frame, PageButtonAction::Previous);
      assert(displayPage(frame).kind != group.content && displayPage(frame).kind != group.image);
      navigation.apply(frame, PageButtonAction::Next);
      navigation.presented(frame);
      assert(navigation.apply(frame, PageButtonAction::AllPages));
      assert(!navigation.closedGroups() && displayPage(frame).kind == group.image);
      navigation.presented(frame);
    }
    navigation.apply(frame, PageButtonAction::Automatic);
    navigation.presented(frame);
  }
  // A press that arrives after the panel moved on does not toggle.
  show(DisplayPageKind::SitesIntro);
  navigation.apply(frame, PageButtonAction::Next);  // not presented yet
  assert(displayPage(frame).kind == DisplayPageKind::Sites);
  navigation.apply(frame, PageButtonAction::AllPages);
  assert(!navigation.closedGroups());
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);
  // In the automatic rotation the shown image is toggled as well and stays.
  frame.elapsedMs = 30000;
  navigation.apply(frame);
  assert(frame.manualPage < 0 && displayPage(frame).kind == DisplayPageKind::StationsIntro);
  navigation.presented(frame);
  assert(navigation.apply(frame, PageButtonAction::AllPages));
  assert(navigation.closedGroups() == GROUP_STATIONS);
  assert(frame.manualPage >= 0 && displayPage(frame).kind == DisplayPageKind::StationsIntro);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);
  for (int step = 0; step < 24; ++step) {  // closed: image only, no widgets
    frame.elapsedMs = step*30000;
    navigation.apply(frame);
    assert(displayPage(frame).kind != DisplayPageKind::Widgets);
    navigation.presented(frame);
  }
  frame.elapsedMs = 0;
  show(DisplayPageKind::StationsIntro);
  navigation.apply(frame, PageButtonAction::AllPages);
  assert(!navigation.closedGroups());
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);

  // ntfy keeps priority: either long press confirms the message only.
  for (const auto action : {PageButtonAction::AllPages, PageButtonAction::Status}) {
    show(DisplayPageKind::DhvIntro);
    frame.notice.visible = true;
    ++frame.notice.revision;
    assert(navigation.apply(frame, action));
    assert(!navigation.closedGroups() && !frame.notice.visible && !frame.statusPage);
    assert(displayPage(frame).kind == DisplayPageKind::DhvIntro);
    navigation.presented(frame);
    frame.notice.visible = true;
    navigation.apply(frame);
    assert(!frame.notice.visible);  // stays confirmed
    frame.notice.visible = false;
    navigation.apply(frame, PageButtonAction::Automatic);
    navigation.presented(frame);
  }

  // Closed reception group: reception neither interrupts nor is reachable,
  // only the image stays; opening it again brings radar and OGN back.
  show(DisplayPageKind::ReceptionIntro);
  navigation.apply(frame, PageButtonAction::AllPages);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);
  frame.targetCount = 1;
  strcpy(frame.targets[0].id, "ABCDEF");
  receiveOgn(frame);
  int images = 0;
  for (int step = 0; step < 24; ++step) {
    frame.elapsedMs = step*30000;
    frame.widgetElapsedMs = frame.elapsedMs;
    frame.widgetClock = true;
    navigation.apply(frame);
    const auto kind = displayPage(frame).kind;
    assert(kind != DisplayPageKind::Radar && kind != DisplayPageKind::Ogn &&
           kind != DisplayPageKind::Empty);
    images += kind == DisplayPageKind::ReceptionIntro;
    assert(!frame.receptionClock);
    navigation.presented(frame);
  }
  assert(images == 2);  // once per round of twelve
  assert(receptionImageActive(frame));  // the image still shows the reception
  show(DisplayPageKind::ReceptionIntro);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::Clock);
  navigation.apply(frame, PageButtonAction::Next);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::AllPages);
  assert(!navigation.closedGroups() && displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::Ogn);
  navigation.apply(frame, PageButtonAction::Automatic);
  assert(displayPage(frame).kind == DisplayPageKind::Radar ||
         displayPage(frame).kind == DisplayPageKind::Ogn);
  // The stored state is restored after a restart.
  PageNavigation restarted;
  restarted.setClosedGroups(GROUP_DHV | 0x80);
  assert(restarted.closedGroups() == GROUP_DHV);
  restarted.apply(frame);
  assert(frame.closedGroups == GROUP_DHV);
}

// The station overview is reached only with the 10 s press: it is in no
// rotation, paging on leaves it, and nothing but another 10 s press returns.
static void checkStatusPage() {
  Snapshot frame;
  frame.now = 1800000000;
  configureOgn(frame);
  frame.config.widgets.slots[0].station = 47800;
  frame.config.widgets.clock = true;
  frame.sites.enabled = true;
  frame.sites.today.count = 1;  // one list page
  frame.dhv.pages[0] = 1;
  PageNavigation navigation;
  const auto never = [&]() {
    // Neither a full manual round in both directions nor the automatic
    // rotation ever shows the overview.
    for (const auto action : {PageButtonAction::Next, PageButtonAction::Previous}) {
      for (int i = 0; i < 60; ++i) {
        navigation.apply(frame, action);
        assert(displayPage(frame).kind != DisplayPageKind::Status && !frame.statusPage);
        navigation.presented(frame);
      }
    }
    // On a page outside every group (the clock): there the long press
    // still only releases all pages.
    while (displayGroup(displayPage(frame).kind) || displayContentGroup(displayPage(frame).kind)) {
      navigation.apply(frame, PageButtonAction::Next);
      navigation.presented(frame);
    }
    navigation.apply(frame, PageButtonAction::AllPages);  // all pages released
    assert(!navigation.closedGroups());
    navigation.presented(frame);
    for (int i = 0; i < 60; ++i) {
      navigation.apply(frame, PageButtonAction::Next);
      assert(displayPage(frame).kind != DisplayPageKind::Status);
      navigation.presented(frame);
    }
    navigation.apply(frame, PageButtonAction::Automatic);
    navigation.presented(frame);
    for (int step = 0; step < 60; ++step) {
      frame.elapsedMs += 30000;
      navigation.apply(frame);
      assert(displayPage(frame).kind != DisplayPageKind::Status);
      navigation.presented(frame);
    }
  };
  navigation.apply(frame);
  navigation.presented(frame);
  never();
  // From the automatic rotation: shown at once and held, also over time.
  frame.elapsedMs = 2*30000;
  navigation.apply(frame);
  navigation.presented(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Widgets && frame.manualPage < 0);
  assert(!navigation.apply(frame, PageButtonAction::Status));  // not consumed: splash stops
  assert(frame.statusPage && displayPage(frame).kind == DisplayPageKind::Status);
  navigation.presented(frame);
  for (int step = 0; step < 10; ++step) {
    frame.elapsedMs += 30000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Status);
    navigation.presented(frame);
  }
  navigation.apply(frame, PageButtonAction::Status);  // again: stays
  assert(displayPage(frame).kind == DisplayPageKind::Status);
  // Paging on continues after the page shown before and does not come back.
  navigation.apply(frame, PageButtonAction::Next);
  assert(!frame.statusPage && displayPage(frame).kind == DisplayPageKind::StationsIntro);
  assert(frame.manualPage >= 0);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::Widgets);
  navigation.presented(frame);
  never();
  // From a fixed page: backwards leaves it just the same.
  for (int i = 0; i < 40 && displayPage(frame).kind != DisplayPageKind::Clock; ++i) {
    navigation.apply(frame, PageButtonAction::Next);
    navigation.presented(frame);
  }
  assert(displayPage(frame).kind == DisplayPageKind::Clock);
  navigation.apply(frame, PageButtonAction::Status);
  navigation.presented(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Status);
  // The double click on the overview asks for "Jetzt aktualisieren" and
  // stays (checkStatusRefresh); the single click leaves it, forwards.
  assert(navigation.apply(frame, PageButtonAction::Previous));
  assert(frame.statusPage && displayPage(frame).kind == DisplayPageKind::Status);
  assert(navigation.takeRefreshRequest());
  navigation.apply(frame, PageButtonAction::Next);
  assert(!frame.statusPage && displayPage(frame).kind != DisplayPageKind::Status);
  navigation.presented(frame);
  // The triple click leaves it for the automatic rotation.
  navigation.apply(frame, PageButtonAction::Status);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Automatic);
  assert(!frame.statusPage && frame.manualPage < 0);
  assert(displayPage(frame).kind != DisplayPageKind::Status);
  navigation.presented(frame);
  // A 3 s press on the overview releases all pages; no group changes, even
  // when a group image was shown before.
  for (int i = 0; i < 40 && displayPage(frame).kind != DisplayPageKind::DhvIntro; ++i) {
    navigation.apply(frame, PageButtonAction::Next);
    navigation.presented(frame);
  }
  assert(displayPage(frame).kind == DisplayPageKind::DhvIntro);
  navigation.apply(frame, PageButtonAction::Status);
  assert(!navigation.apply(frame, PageButtonAction::AllPages));  // before the refresh
  assert(!navigation.closedGroups() && frame.statusPage);
  navigation.presented(frame);
  assert(!navigation.apply(frame, PageButtonAction::AllPages));
  assert(!navigation.closedGroups() && displayPage(frame).kind == DisplayPageKind::Status);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Next);
  assert(displayPage(frame).kind == DisplayPageKind::Dhv);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);
  // Starting reception takes over as it does from any page reached by paging.
  navigation.apply(frame, PageButtonAction::Status);
  navigation.presented(frame);
  frame.targetCount = 1;
  strcpy(frame.targets[0].id, "ABCDEF");
  navigation.apply(frame);
  assert(!frame.statusPage && displayPage(frame).kind == DisplayPageKind::Radar);
  navigation.presented(frame);
  // During reception the overview is still reachable, and paging on returns
  // to the reception pages.
  navigation.apply(frame, PageButtonAction::Status);
  assert(displayPage(frame).kind == DisplayPageKind::Status);
  navigation.presented(frame);
  frame.elapsedMs += 600000;
  navigation.apply(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Status);
  navigation.apply(frame, PageButtonAction::Next);
  const auto kind = displayPage(frame).kind;
  assert(kind == DisplayPageKind::Radar || kind == DisplayPageKind::ReceptionIntro);
  // With a closed reception group reception does not end the overview.
  frame.targetCount = 0;
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);
  PageNavigation closed;
  closed.setClosedGroups(GROUP_RECEPTION);
  closed.apply(frame);
  closed.presented(frame);
  closed.apply(frame, PageButtonAction::Status);
  closed.presented(frame);
  frame.targetCount = 1;
  closed.apply(frame);
  assert(frame.statusPage && displayPage(frame).kind == DisplayPageKind::Status);
}

// The reception image shows the antenna alone without reception and the
// antenna with the pilot for radar or OGN reception. It follows the reception
// live; the group's open or closed state never changes by itself.
static void checkReceptionImage() {
  const auto setReception = [](Snapshot& frame, bool radar, bool ogn) {
    frame.targetCount = radar ? 1 : 0;
    strcpy(frame.targets[0].id, "ABCDEF");
    if (ogn) receiveOgn(frame);
    else {
      frame.ogn[0].available = false;
      collectOgnFavorites(frame);
    }
    assert((frame.ognCount != 0) == ogn);
  };
  // Radar only, both, OGN only, none, OGN again, radar takes over, none.
  const bool sequence[][2] = {{false, false}, {true, false}, {true, true}, {false, true},
                              {false, false}, {false, true}, {true, false}, {false, false}};
  for (const bool closed : {false, true}) {
    Snapshot frame;
    frame.now = 1800000000;
    configureOgn(frame);
    frame.config.widgets.slots[0].station = 47800;
    PageNavigation navigation;
    navigation.apply(frame);
    navigation.presented(frame);
    // Fix the image by paging once round to it.
    for (int i = 0; i < 20 && (!i || displayPage(frame).kind != DisplayPageKind::ReceptionIntro); ++i) {
      navigation.apply(frame, PageButtonAction::Next);
      navigation.presented(frame);
    }
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && frame.manualPage >= 0);
    if (closed) {
      navigation.apply(frame, PageButtonAction::AllPages);
      navigation.presented(frame);
    }
    const uint8_t state = closed ? GROUP_RECEPTION : 0;
    assert(navigation.closedGroups() == state);
    // Fixed on the image: only its variant follows the reception.
    for (const auto& step : sequence) {
      setReception(frame, step[0], step[1]);
      frame.elapsedMs += 30000;
      navigation.apply(frame);
      assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
      assert(receptionImageActive(frame) == (step[0] || step[1]));
      assert(navigation.closedGroups() == state && frame.closedGroups == state);
      navigation.presented(frame);
    }
    // Opening or closing during reception keeps the variant.
    setReception(frame, true, false);
    navigation.apply(frame);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::AllPages);
    assert(navigation.closedGroups() == (state ^ GROUP_RECEPTION));
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && receptionImageActive(frame));
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::AllPages);
    assert(navigation.closedGroups() == state && receptionImageActive(frame));
    navigation.presented(frame);
    setReception(frame, false, false);
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && !receptionImageActive(frame));
  }
  // A closed group is never opened by reception, in the automatic rotation
  // or after a restart, for either source, both, or a new reception.
  for (const bool restart : {false, true}) {
    Snapshot frame;
    frame.now = 1800000000;
    configureOgn(frame);
    frame.config.widgets.slots[0].station = 47800;
    PageNavigation navigation;
    navigation.setClosedGroups(GROUP_RECEPTION);
    if (!restart) {
      navigation.apply(frame);
      navigation.presented(frame);
    }
    int images = 0, active = 0;
    for (int round = 0; round < 3; ++round) {
      for (const auto& step : sequence) {
        setReception(frame, step[0], step[1]);
        frame.elapsedMs += 30000;
        frame.widgetElapsedMs = frame.elapsedMs;
        frame.widgetClock = true;
        navigation.apply(frame);
        const auto kind = displayPage(frame).kind;
        assert(kind != DisplayPageKind::Radar && kind != DisplayPageKind::Ogn);
        assert(frame.manualPage < 0 && !frame.receptionClock);
        assert(navigation.closedGroups() == GROUP_RECEPTION);
        assert(receptionImageActive(frame) == (step[0] || step[1]));
        // The closed group's image keeps its turn and shows the reception.
        if (kind == DisplayPageKind::ReceptionIntro) {
          ++images;
          active += receptionImageActive(frame);
        }
        navigation.presented(frame);
      }
    }
    assert(images == 4 && active > 0 && active < images);
  }
}

// Automatic rotation during reception with an open reception group: the
// group image appears once per round, at the start of the group, never at
// its end as well. Manual paging keeps the image after radar and OGN.
static void checkReceptionRotation() {
  struct Source { bool radar, ogn; };
  const Source sources[] = {{true, false}, {false, true}, {true, true}};
  const auto receive = [](Snapshot& frame, const Source& source) {
    frame.targetCount = source.radar ? 1 : 0;
    strcpy(frame.targets[0].id, "ABCDEF");
    if (source.ogn) receiveOgn(frame);
    else {
      frame.ogn[0].available = false;
      collectOgnFavorites(frame);
    }
  };
  const auto pilot = [](DisplayPageKind kind) {
    return kind == DisplayPageKind::Radar || kind == DisplayPageKind::Ogn;
  };
  for (const Source& source : sources) {
    const int pilots = int(source.radar)+int(source.ogn);
    Snapshot frame;
    frame.now = 1800000000;
    configureOgn(frame);
    frame.config.widgets.slots[0].station = 47800;
    PageNavigation navigation;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && !receptionImageActive(frame));
    navigation.presented(frame);
    // Open group: the starting reception shows a pilot page at once.
    receive(frame, source);
    navigation.apply(frame);
    assert(frame.manualPage < 0 && frame.receptionClock);
    assert(displayPage(frame).kind == (source.radar ? DisplayPageKind::Radar : DisplayPageKind::Ogn));
    assert(displayPage(frame).pages == 1+pilots);
    navigation.presented(frame);
    // Every round: all pilot pages, then the next round's image, once.
    DisplayPageKind previous = displayPage(frame).kind;
    int images = 0, radarPages = 0, ognPages = 0;
    const int rounds = 4;
    for (int step = 1; step < rounds*(1+pilots); ++step) {
      frame.elapsedMs += 30000;
      navigation.apply(frame);
      const auto kind = displayPage(frame).kind;
      assert(pilot(kind) || kind == DisplayPageKind::ReceptionIntro);
      assert(frame.manualPage < 0 && !navigation.closedGroups());
      if (kind == DisplayPageKind::ReceptionIntro) {
        ++images;
        assert(receptionImageActive(frame));  // antenna with pilot
        assert(previous != DisplayPageKind::ReceptionIntro);  // never twice in a row
        assert(step % (1+pilots) == pilots);  // only where a round begins
      } else if (kind == DisplayPageKind::Radar) {
        ++radarPages;
      } else {
        ++ognPages;
      }
      previous = kind;
      navigation.presented(frame);
    }
    assert(images == rounds);
    assert(radarPages+ognPages == rounds*pilots-1);  // the first page came before the loop
    assert(source.radar || !radarPages);
    assert(source.ogn || !ognPages);
    // Manual paging: the image stands after radar and OGN, once.
    {
      Snapshot manual = frame;
      manual.manualPage = 0;
      const int pages = displayPage(manual).pages;
      int at = -1, count = 0;
      for (int i = 0; i < pages; ++i) {
        manual.manualPage = i;
        if (displayPage(manual).kind == DisplayPageKind::ReceptionIntro) { at = i; ++count; }
      }
      // Only the receiving sources have a page; the image follows them.
      assert(count == 1 && at == pilots);
      manual.manualPage = 0;
      assert(displayPage(manual).kind == (source.radar ? DisplayPageKind::Radar : DisplayPageKind::Ogn));
      manual.manualPage = pilots-1;
      assert(displayPage(manual).kind == (source.ogn ? DisplayPageKind::Ogn : DisplayPageKind::Radar));
      for (int i = 0; i < pages; ++i) {
        manual.manualPage = i;
        const auto kind = displayPage(manual).kind;
        assert(source.radar || kind != DisplayPageKind::Radar);
        assert(source.ogn || kind != DisplayPageKind::Ogn);
      }
    }
    // Paging from the reception rotation stays in the group: pilots, then
    // the image at the end, then round again.
    {
      Snapshot paged = frame;
      PageNavigation pager = navigation;
      int pagedImages = 0;
      DisplayPageKind last = DisplayPageKind::ReceptionIntro;
      for (int i = 0; i < 2*(1+pilots); ++i) {
        pager.apply(paged, PageButtonAction::Next);
        const auto kind = displayPage(paged).kind;
        assert(pilot(kind) || kind == DisplayPageKind::ReceptionIntro);
        assert(paged.manualPage >= 0);
        if (kind == DisplayPageKind::ReceptionIntro) {
          ++pagedImages;
          assert(pilot(last));
        }
        last = kind;
        pager.presented(paged);
      }
      assert(pagedImages == 2);
    }
    // ntfy keeps priority on the image: the long press confirms it only.
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && frame.manualPage < 0);
    frame.notice.visible = true;
    frame.notice.revision = 3;
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(!frame.notice.visible && !navigation.closedGroups() && frame.manualPage < 0);
    navigation.presented(frame);
    frame.notice.visible = false;
    // The long press on the image in the rotation closes the group; it then
    // stays closed during this reception and shows only its image.
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(navigation.closedGroups() == GROUP_RECEPTION);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && receptionImageActive(frame));
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Automatic);
    navigation.presented(frame);
    int closedImages = 0;
    for (int step = 0; step < 12; ++step) {  // image, station image, widget, weather image, 2 pages
      frame.elapsedMs = step*30000;
      frame.widgetElapsedMs = frame.elapsedMs;
      frame.widgetClock = true;
      navigation.apply(frame);
      const auto kind = displayPage(frame).kind;
      assert(!pilot(kind) && navigation.closedGroups() == GROUP_RECEPTION);
      if (kind == DisplayPageKind::ReceptionIntro) {
        ++closedImages;
        assert(receptionImageActive(frame));
      }
      navigation.presented(frame);
    }
    assert(closedImages == 2);
    // Reception over: the same image shows the antenna alone.
    receive(frame, Source{false, false});
    frame.elapsedMs = frame.widgetElapsedMs = 0;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && !receptionImageActive(frame));
    assert(navigation.closedGroups() == GROUP_RECEPTION);
  }
  // Open group through a whole reception: only sources that receive have
  // pages, a source that drops out loses them, and when all reception ends
  // only the antenna image remains. The group stays open throughout.
  {
    Snapshot open;
    open.now = 1800000000;
    configureOgn(open);
    open.config.widgets.forecast = false;
    open.config.widgets.hiddenPages = HIDE_CLOUDS;
    PageNavigation rotation;
    struct Phase { bool radar, ogn; };
    const Phase phases[] = {{false, false}, {true, false}, {true, true}, {false, true},
                            {false, false}, {false, true}, {true, true}, {true, false},
                            {false, false}};
    for (const Phase& phase : phases) {
      receive(open, Source{phase.radar, phase.ogn});
      assert((open.targetCount != 0) == phase.radar && (open.ognCount != 0) == phase.ogn);
      int images = 0, radarPages = 0, ognPages = 0;
      const int pages = 1+int(phase.radar)+int(phase.ogn);
      for (int step = 0; step < 3*pages; ++step) {
        open.elapsedMs += 30000;
        open.widgetElapsedMs = open.elapsedMs;
        open.widgetClock = true;
        rotation.apply(open);
        const auto page = displayPage(open);
        assert(open.manualPage < 0 && !rotation.closedGroups() && !open.closedGroups);
        assert(page.pages == pages);
        assert(receptionImageActive(open) == (phase.radar || phase.ogn));
        images += page.kind == DisplayPageKind::ReceptionIntro;
        radarPages += page.kind == DisplayPageKind::Radar;
        ognPages += page.kind == DisplayPageKind::Ogn;
        assert(displayGroup(page.kind) == GROUP_RECEPTION || pilot(page.kind));
        rotation.presented(open);
      }
      // Three rounds: the image once each, and each receiving source once.
      assert(images == 3);
      assert(radarPages == (phase.radar ? 3 : 0));
      assert(ognPages == (phase.ogn ? 3 : 0));
    }
    // A stale OGN position counts as no reception (existing freshness rule).
    receive(open, Source{false, true});
    rotation.apply(open);
    assert(receptionImageActive(open));
    open.now += OGN_TTL_SECONDS;
    collectOgnFavorites(open);
    rotation.apply(open);
    assert(!open.ognCount && !receptionImageActive(open));
    assert(displayPage(open).kind == DisplayPageKind::ReceptionIntro && !rotation.closedGroups());
  }
  // OGN joining a running radar round is shown at once, behind the radar.
  Snapshot frame;
  frame.now = 1800000000;
  configureOgn(frame);
  PageNavigation navigation;
  frame.targetCount = 1;
  strcpy(frame.targets[0].id, "ABCDEF");
  navigation.apply(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Radar);
  navigation.presented(frame);
  receiveOgn(frame);
  navigation.apply(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Ogn && frame.manualPage < 0);
  frame.elapsedMs += 30000;
  navigation.apply(frame);
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  frame.elapsedMs += 30000;
  navigation.apply(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Radar);
}

// Manual paging leaves out the radar page without radio targets and the OGN
// page without a fresh favourite, forwards and backwards.
static void checkManualReceptionPages() {
  const auto receive = [](Snapshot& frame, bool radar, bool ogn) {
    frame.targetCount = radar ? 1 : 0;
    strcpy(frame.targets[0].id, "ABCDEF");
    if (ogn) receiveOgn(frame);
    else {
      frame.ogn[0].available = false;
      collectOgnFavorites(frame);
    }
    assert((frame.ognCount != 0) == ogn);
  };
  const auto round = [](Snapshot& frame, PageNavigation& navigation, PageButtonAction action,
                        DisplayPageKind* kinds) {
    const int pages = displayPage(frame).pages;
    for (int i = 0; i < pages; ++i) {
      navigation.apply(frame, action);
      kinds[i] = displayPage(frame).kind;
      assert(frame.manualPage >= 0 && displayPage(frame).pages == pages);
      navigation.presented(frame);
    }
    return pages;
  };
  for (const bool closed : {false, true}) {
    for (int sources = 0; sources < 4; ++sources) {
      const bool radar = sources & 1, ogn = sources & 2;
      Snapshot frame;
      frame.now = 1800000000;
      configureOgn(frame);
      frame.config.widgets.forecast = false;
      frame.config.widgets.hiddenPages = HIDE_CLOUDS;
      frame.config.widgets.clock = true;
      PageNavigation navigation;
      navigation.setClosedGroups(closed ? GROUP_RECEPTION : 0);
      receive(frame, radar, ogn);
      frame.elapsedMs = 30000;  // the clock, unless reception shows a pilot page
      navigation.apply(frame);
      assert(!displayGroup(displayPage(frame).kind));
      navigation.presented(frame);
      navigation.apply(frame, PageButtonAction::AllPages);  // every page reachable
      navigation.presented(frame);
      // Expected order: receiving sources, group image, clock.
      DisplayPageKind expected[4];
      int count = 0;
      if (radar && !closed) expected[count++] = DisplayPageKind::Radar;
      if (ogn && !closed) expected[count++] = DisplayPageKind::Ogn;
      expected[count++] = DisplayPageKind::ReceptionIntro;
      expected[count++] = DisplayPageKind::Clock;
      assert(displayPage(frame).pages == count);
      DisplayPageKind forwards[4], backwards[4];
      // Start both rounds from the clock, the last page.
      while (displayPage(frame).kind != DisplayPageKind::Clock) {
        navigation.apply(frame, PageButtonAction::Next);
        navigation.presented(frame);
      }
      assert(round(frame, navigation, PageButtonAction::Next, forwards) == count);
      for (int i = 0; i < count; ++i) assert(forwards[i] == expected[i]);
      assert(round(frame, navigation, PageButtonAction::Previous, backwards) == count);
      for (int i = 0; i < count; ++i) assert(backwards[i] == expected[(2*count-2-i)%count]);
      assert(receptionImageActive(frame) == (radar || ogn));
      assert(navigation.closedGroups() == (closed ? GROUP_RECEPTION : 0));
    }
  }

  Snapshot frame;
  frame.now = 1800000000;
  configureOgn(frame);
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages = HIDE_CLOUDS;
  frame.config.widgets.clock = true;
  PageNavigation navigation;
  const auto show = [&](DisplayPageKind kind) {
    for (int i = 0; i < 12 && displayPage(frame).kind != kind; ++i) {
      navigation.apply(frame, PageButtonAction::Next);
      navigation.presented(frame);
    }
    assert(displayPage(frame).kind == kind && frame.manualPage >= 0);
  };
  receive(frame, true, true);
  navigation.apply(frame);
  navigation.presented(frame);
  // Fixed on a reception page: when its source ends, the other source's
  // page takes over; the fixed page of a source that continues stays.
  show(DisplayPageKind::Ogn);
  receive(frame, false, true);  // radar ends
  navigation.apply(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Ogn && frame.manualPage == 0);
  receive(frame, true, true);  // and returns
  navigation.apply(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Ogn && frame.manualPage == 1);
  receive(frame, true, false);  // OGN ends
  navigation.apply(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Radar && frame.manualPage == 0);
  navigation.presented(frame);
  // All reception ends: the reception-only selection returns to the
  // automatic rotation, as before.
  receive(frame, false, false);
  navigation.apply(frame);
  assert(frame.manualPage < 0 && displayPage(frame).kind != DisplayPageKind::Radar);
  navigation.presented(frame);
  // With all pages released the group image takes the vanished page's place.
  receive(frame, true, false);
  navigation.apply(frame);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::AllPages);  // to the group image, all pages released
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && frame.manualPage == 1);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Previous);  // fix the radar page
  assert(displayPage(frame).kind == DisplayPageKind::Radar && frame.manualPage == 0);
  navigation.presented(frame);
  receive(frame, false, false);
  navigation.apply(frame);
  assert(frame.manualPage == 0 && displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  assert(!receptionImageActive(frame) && !navigation.closedGroups());
  navigation.presented(frame);
  // A fixed page outside the group, and the fixed image, never move when
  // reception pages appear or disappear.
  for (const auto fixed : {DisplayPageKind::Clock, DisplayPageKind::ReceptionIntro}) {
    receive(frame, false, false);
    navigation.apply(frame);
    show(fixed);
    const bool steps[][2] = {{true, false}, {true, true}, {false, true}, {false, false},
                             {false, true}, {true, true}, {true, false}, {false, false}};
    for (const auto& step : steps) {
      receive(frame, step[0], step[1]);
      navigation.apply(frame);
      assert(displayPage(frame).kind == fixed && frame.manualPage >= 0);
      assert(displayPage(frame).pages == 2+int(step[0])+int(step[1]));
      navigation.presented(frame);
    }
  }
  // ntfy keeps priority while paging: clicks are swallowed, the long press
  // confirms, and paging then continues without empty pages.
  receive(frame, false, false);
  navigation.apply(frame);
  show(DisplayPageKind::Clock);
  frame.notice.visible = true;
  frame.notice.revision = 5;
  assert(navigation.apply(frame, PageButtonAction::Next));
  assert(frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Clock);
  assert(navigation.apply(frame, PageButtonAction::AllPages));
  assert(!frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Clock);
  frame.notice.visible = false;
  navigation.apply(frame, PageButtonAction::Next);
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  navigation.apply(frame, PageButtonAction::Next);
  assert(displayPage(frame).kind == DisplayPageKind::Clock);

  // Nothing configured at all: the reception group is the only page.
  Snapshot bare;
  bare.config.widgets.forecast = false;
  bare.config.widgets.hiddenPages = HIDE_CLOUDS;
  PageNavigation alone;
  alone.apply(bare);
  alone.presented(bare);
  for (const auto action : {PageButtonAction::Next, PageButtonAction::Previous,
                            PageButtonAction::Next}) {
    alone.apply(bare, action);
    assert(displayPage(bare).kind == DisplayPageKind::ReceptionIntro && displayPage(bare).pages == 1);
    alone.presented(bare);
  }
  // Closing and opening that lone group works, and reception then adds radar.
  assert(alone.apply(bare, PageButtonAction::AllPages) && alone.closedGroups() == GROUP_RECEPTION);
  alone.presented(bare);
  bare.targetCount = 1;
  strcpy(bare.targets[0].id, "ABCDEF");
  alone.apply(bare);
  assert(displayPage(bare).kind == DisplayPageKind::ReceptionIntro && displayPage(bare).pages == 1);
  assert(alone.apply(bare, PageButtonAction::AllPages) && !alone.closedGroups());
  assert(displayPage(bare).kind == DisplayPageKind::ReceptionIntro && displayPage(bare).pages == 2);
  alone.presented(bare);
  alone.apply(bare, PageButtonAction::Previous);
  assert(displayPage(bare).kind == DisplayPageKind::Radar);
}

// Long press (3 s up to 10 s) on a radar or OGN page that reception brought
// up leads to the reception group image; there the next long press closes
// the group and short presses page on.
static void checkReceptionLongPress() {
  for (const bool ogn : {false, true}) {
    Snapshot frame;
    frame.now = 1800000000;
    configureOgn(frame);
    frame.config.widgets.forecast = false;
    frame.config.widgets.hiddenPages = HIDE_CLOUDS;
    frame.config.widgets.clock = true;
    PageNavigation navigation;
    const auto receive = [&]() {
      if (ogn) receiveOgn(frame);
      else {
        frame.targetCount = 1;
        strcpy(frame.targets[0].id, "ABCDEF");
      }
    };
    const DisplayPageKind pilots = ogn ? DisplayPageKind::Ogn : DisplayPageKind::Radar;
    navigation.apply(frame);
    navigation.presented(frame);
    receive();
    navigation.apply(frame);
    assert(displayPage(frame).kind == pilots && frame.manualPage < 0);
    navigation.presented(frame);
    // ntfy first: the long press confirms the message and nothing else.
    frame.notice.visible = true;
    frame.notice.revision = 4;
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(!frame.notice.visible && frame.manualPage < 0 && displayPage(frame).kind == pilots);
    navigation.presented(frame);
    frame.notice.visible = false;
    // The long press: group image, fixed, group still open, no splash (consumed).
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && frame.manualPage >= 0);
    assert(!navigation.closedGroups() && receptionImageActive(frame));
    // A second press before the panel shows the image changes nothing.
    navigation.apply(frame, PageButtonAction::AllPages);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && !navigation.closedGroups());
    navigation.presented(frame);
    // Paging on from the image: forwards to the next page, back to the pilots.
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == pilots);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.presented(frame);
    // The following long press on the image closes the group.
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(navigation.closedGroups() == GROUP_RECEPTION);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && displayPage(frame).pages == 2);
    navigation.presented(frame);
    assert(navigation.apply(frame, PageButtonAction::AllPages));  // and opens it again
    assert(!navigation.closedGroups());
    navigation.presented(frame);
    // Back in the automatic reception round the rule applies again; ten
    // seconds still show the station overview instead.
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(displayPage(frame).kind == pilots && frame.manualPage < 0);
    navigation.presented(frame);
    assert(!navigation.apply(frame, PageButtonAction::Status));
    assert(displayPage(frame).kind == DisplayPageKind::Status && !navigation.closedGroups());
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Automatic);
    navigation.presented(frame);
    // The splash covering the page: the press is not for the page beneath.
    assert(!navigation.apply(frame, PageButtonAction::AllPages, false));
    assert(displayPage(frame).kind == pilots);
    navigation.apply(frame, PageButtonAction::Automatic);
    navigation.presented(frame);
    // A pilot page the user paged to is a page of the reception group like
    // any other: the long press closes the group and shows its closed image.
    navigation.apply(frame, PageButtonAction::Next);       // group image
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);       // pilots again, fixed
    assert(displayPage(frame).kind == pilots && frame.manualPage >= 0);
    navigation.presented(frame);
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro &&
           navigation.closedGroups() == GROUP_RECEPTION && frame.manualPage >= 0);
    // Closed, the reception shows no pilot page, by hand or automatically.
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind != pilots);
    navigation.apply(frame, PageButtonAction::Automatic);
    navigation.presented(frame);
    assert(displayPage(frame).kind != pilots && receptionImageActive(frame));
  }
  // Pages outside reception keep the old long press, also the group image
  // of the automatic reception round (it toggles the group as before).
  Snapshot frame;
  frame.now = 1800000000;
  configureOgn(frame);
  frame.config.widgets.slots[0].station = 47800;
  PageNavigation navigation;
  frame.elapsedMs = 2*30000;
  navigation.apply(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Widgets);
  navigation.presented(frame);
  // In the automatic rotation the long press fixes the view as before.
  assert(!navigation.apply(frame, PageButtonAction::AllPages));
  assert(displayPage(frame).kind == DisplayPageKind::Widgets && !navigation.closedGroups());
  assert(frame.manualPage >= 0);
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);
  // Both sources: from the radar page and from the OGN page alike.
  frame.targetCount = 1;
  strcpy(frame.targets[0].id, "ABCDEF");
  receiveOgn(frame);
  frame.elapsedMs = 0;
  navigation.apply(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Radar);
  navigation.presented(frame);
  frame.elapsedMs += 30000;
  navigation.apply(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Ogn && frame.manualPage < 0);
  navigation.presented(frame);
  assert(navigation.apply(frame, PageButtonAction::AllPages));
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::Ogn);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::Radar);
}

// Paging by hand within a group: a long press on any of its pages closes it.
static void checkCloseWhilePaging() {
  Snapshot frame;
  frame.now = 1800000000;
  configureOgn(frame);
  receiveOgn(frame);
  frame.targetCount = 1;
  strcpy(frame.targets[0].id, "ABCDEF");
  frame.config.widgets.slots[0].station = 47800;
  frame.config.widgets.clock = true;
  frame.sites.enabled = true;
  frame.sites.today.count = 1;
  frame.sites.listCount = 1;
  frame.dhv.pages[0] = 1;
  const struct {
    DisplayPageKind page;
    uint8_t group;
    DisplayPageKind image;
  } pages[] = {{DisplayPageKind::Radar, GROUP_RECEPTION, DisplayPageKind::ReceptionIntro},
               {DisplayPageKind::Ogn, GROUP_RECEPTION, DisplayPageKind::ReceptionIntro},
               {DisplayPageKind::Widgets, GROUP_STATIONS, DisplayPageKind::StationsIntro},
               {DisplayPageKind::Forecast, GROUP_WEATHER, DisplayPageKind::WeatherIntro},
               {DisplayPageKind::Clouds, GROUP_WEATHER, DisplayPageKind::WeatherIntro},
               {DisplayPageKind::Sites, GROUP_SITES, DisplayPageKind::SitesIntro},
               {DisplayPageKind::Rose, GROUP_COMPASS, DisplayPageKind::CompassIntro},
               {DisplayPageKind::SiteList, GROUP_COMPASS, DisplayPageKind::CompassIntro},
               {DisplayPageKind::Dhv, GROUP_DHV, DisplayPageKind::DhvIntro}};
  for (const auto& entry : pages) {
    assert(displayContentGroup(entry.page) == entry.group && !displayGroup(entry.page));
    assert(displayGroupImage(entry.group) == entry.image && !displayContentGroup(entry.image));
    PageNavigation navigation;
    Snapshot view = frame;
    navigation.apply(view);
    navigation.presented(view);
    // All pages are released from the automatic reception view; then page
    // by hand to the page in question.
    navigation.apply(view, PageButtonAction::AllPages);
    navigation.presented(view);
    assert(!navigation.closedGroups() && view.manualPage >= 0);
    for (int i = 0; i < 40 && displayPage(view).kind != entry.page; ++i) {
      navigation.apply(view, PageButtonAction::Next);
      navigation.presented(view);
    }
    assert(displayPage(view).kind == entry.page);
    const int total = displayPage(view).pages;
    // A message on the display: the press confirms it and nothing else.
    view.notice.visible = true;
    view.notice.revision = 7;
    assert(navigation.apply(view, PageButtonAction::AllPages));
    assert(!navigation.closedGroups() && displayPage(view).kind == entry.page);
    view.notice.visible = false;
    navigation.apply(view);
    navigation.presented(view);
    // Something else covering the page: nothing closes.
    navigation.apply(view, PageButtonAction::AllPages, false);
    assert(!navigation.closedGroups() && displayPage(view).kind == entry.page);
    // Ten seconds show the station overview; a long press there closes nothing.
    navigation.apply(view, PageButtonAction::Status);
    navigation.presented(view);
    assert(displayPage(view).kind == DisplayPageKind::Status);
    navigation.apply(view, PageButtonAction::AllPages);
    assert(!navigation.closedGroups());
    navigation.apply(view, PageButtonAction::Next);
    navigation.apply(view, PageButtonAction::Previous);
    assert(displayPage(view).kind == entry.page);
    // The panel still shows the overview: the press is not for this page yet.
    navigation.apply(view, PageButtonAction::AllPages);
    assert(!navigation.closedGroups() && displayPage(view).kind == entry.page);
    navigation.presented(view);
    // The long press on the page itself: that group closes, no other one,
    // and the display goes to its group image.
    assert(navigation.apply(view, PageButtonAction::AllPages));
    assert(navigation.closedGroups() == entry.group && view.closedGroups == entry.group);
    assert(displayPage(view).kind == entry.image && view.manualPage >= 0);
    assert(displayPage(view).pages < total);
    navigation.presented(view);
    // The closed group has no page left; the rest is reached as before.
    for (int i = 0, count = displayPage(view).pages; i < count; ++i) {
      navigation.apply(view, PageButtonAction::Next);
      assert(displayContentGroup(displayPage(view).kind) != entry.group);
      navigation.presented(view);
    }
    assert(displayPage(view).kind == entry.image);
    // The same press on the image opens it again, as before.
    assert(navigation.apply(view, PageButtonAction::AllPages));
    assert(!navigation.closedGroups() && displayPage(view).kind == entry.image);
    assert(displayPage(view).pages == total);
  }

  // Pages outside every group keep the plain long press.
  for (const auto kind : {DisplayPageKind::Clock, DisplayPageKind::Status, DisplayPageKind::Empty})
    assert(!displayContentGroup(kind) && !displayGroup(kind));
  PageNavigation navigation;
  Snapshot view = frame;
  view.targetCount = view.ognCount = 0;
  navigation.apply(view);
  navigation.presented(view);
  for (int i = 0; i < 40 && displayPage(view).kind != DisplayPageKind::Clock; ++i) {
    navigation.apply(view, PageButtonAction::Next);
    navigation.presented(view);
  }
  assert(displayPage(view).kind == DisplayPageKind::Clock);
  assert(!navigation.apply(view, PageButtonAction::AllPages));
  assert(!navigation.closedGroups() && displayPage(view).kind == DisplayPageKind::Clock);

  // In the automatic rotation the first long press only fixes the page;
  // paging by hand has begun with it, so the next one closes the group.
  navigation.apply(view, PageButtonAction::Automatic);
  view.elapsedMs = 2*30000;
  navigation.apply(view);
  navigation.presented(view);
  assert(displayPage(view).kind == DisplayPageKind::Widgets && view.manualPage < 0);
  assert(!navigation.apply(view, PageButtonAction::AllPages));
  assert(!navigation.closedGroups() && displayPage(view).kind == DisplayPageKind::Widgets &&
         view.manualPage >= 0);
  navigation.presented(view);
  assert(navigation.apply(view, PageButtonAction::AllPages));
  assert(navigation.closedGroups() == GROUP_STATIONS &&
         displayPage(view).kind == DisplayPageKind::StationsIntro);
}

// "Jetzt aktualisieren": the double click on the station overview, and only
// there.
static void checkStatusRefresh() {
  Snapshot frame;
  frame.now = 1800000000;
  configureOgn(frame);
  frame.config.widgets.slots[0].station = 47800;
  frame.config.widgets.clock = true;
  frame.sites.enabled = true;
  frame.sites.today.count = 1;
  frame.sites.listCount = 1;
  frame.dhv.pages[0] = 1;
  PageNavigation navigation;
  navigation.apply(frame);
  navigation.presented(frame);
  // On no page of the rotation and on no group image does a double click
  // ask for anything: it pages back as before. Nor do the other gestures.
  for (int i = 0, pages = (navigation.apply(frame, PageButtonAction::Next), displayPage(frame).pages);
       i < 2*pages; ++i) {
    navigation.presented(frame);
    const int before = frame.manualPage;
    navigation.apply(frame, PageButtonAction::Previous);
    assert(!navigation.takeRefreshRequest() && frame.manualPage != before && !frame.statusPage);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    navigation.apply(frame, PageButtonAction::Next);
    assert(!navigation.takeRefreshRequest());
  }
  for (const auto action : {PageButtonAction::AllPages, PageButtonAction::Automatic,
                            PageButtonAction::Next, PageButtonAction::None}) {
    navigation.apply(frame, action);
    navigation.presented(frame);
    assert(!navigation.takeRefreshRequest());
  }
  // Ten seconds: the overview. The press itself asks for nothing.
  navigation.apply(frame, PageButtonAction::Status);
  assert(frame.statusPage && !navigation.takeRefreshRequest());
  // A double click before the panel shows the overview is still meant for
  // the page it shows: it pages back, as before, and asks for nothing.
  navigation.apply(frame, PageButtonAction::Previous);
  assert(!frame.statusPage && !navigation.takeRefreshRequest());
  navigation.apply(frame, PageButtonAction::Status);
  navigation.presented(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Status);
  // The double click on the shown overview: one request, the page stays.
  assert(navigation.apply(frame, PageButtonAction::Previous));
  assert(frame.statusPage && displayPage(frame).kind == DisplayPageKind::Status);
  assert(navigation.takeRefreshRequest() && !navigation.takeRefreshRequest());
  // Nothing else of the navigation moved.
  assert(!navigation.closedGroups());
  navigation.presented(frame);
  // Long presses on the overview keep their meaning and ask for nothing.
  navigation.apply(frame, PageButtonAction::Status);
  assert(frame.statusPage && !navigation.takeRefreshRequest());
  navigation.apply(frame, PageButtonAction::AllPages);
  assert(!navigation.takeRefreshRequest() && !navigation.closedGroups());
  navigation.apply(frame, PageButtonAction::Status);
  navigation.presented(frame);
  // A message has priority: the double click does nothing while it shows,
  // and the long press confirms it without asking for a refresh.
  frame.notice.visible = true;
  frame.notice.revision = 9;
  assert(navigation.apply(frame, PageButtonAction::Previous));
  assert(!navigation.takeRefreshRequest() && frame.notice.visible);
  assert(navigation.apply(frame, PageButtonAction::AllPages));
  assert(!frame.notice.visible && !navigation.takeRefreshRequest());
  frame.notice.visible = false;
  navigation.apply(frame);
  navigation.presented(frame);
  // Something else covering the page: no request.
  navigation.apply(frame, PageButtonAction::Previous, false);
  assert(!navigation.takeRefreshRequest());
  navigation.apply(frame, PageButtonAction::Status);
  navigation.presented(frame);
  // The single click leaves the overview and asks for nothing; the triple
  // click leaves it for the automatic rotation.
  navigation.apply(frame, PageButtonAction::Next);
  assert(!frame.statusPage && !navigation.takeRefreshRequest());
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Status);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Automatic);
  assert(!frame.statusPage && frame.manualPage < 0 && !navigation.takeRefreshRequest());

  // The button itself: two clicks give exactly one double click, a single
  // click and a triple click none.
  {
    PageButton button;
    int doubles = 0, others = 0;
    const auto run = [&](std::initializer_list<int> presses) {
      uint32_t at = 1000;
      for (const int length : presses) {
        for (uint32_t t = at; t <= at+uint32_t(length); t += 10)
          others += button.poll(true, t) != PageButtonAction::None;
        at += uint32_t(length);
        for (uint32_t t = at; t <= at+150; t += 10) {
          const auto action = button.poll(false, t);
          doubles += action == PageButtonAction::Previous;
          others += action != PageButtonAction::None && action != PageButtonAction::Previous;
        }
        at += 150;
      }
      for (uint32_t t = at; t <= at+1200; t += 10) {
        const auto action = button.poll(false, t);
        doubles += action == PageButtonAction::Previous;
        others += action != PageButtonAction::None && action != PageButtonAction::Previous;
      }
    };
    run({80, 80});
    assert(doubles == 1 && others == 0);
    run({80});
    assert(doubles == 1 && others == 1);   // Next
    run({80, 80, 80});
    assert(doubles == 1 && others == 2);   // Automatic
  }

  // One request at a time, refused without WLAN, never claimed as done
  // while a source has not fetched.
  RefreshRequest refresh;
  char text[72];
  assert(refresh.status(0).note == RefreshNote::None);
  refreshStatusText(refresh.status(0), text, sizeof(text));
  assert(!text[0]);
  assert(!refresh.request(false, 0));
  assert(refresh.status(0).note == RefreshNote::NoWifi);
  refreshStatusText(refresh.status(0), text, sizeof(text));
  assert(strstr(text, "kein WLAN"));
  assert(refresh.request(true, 0));
  refresh.triggered(0);
  const uint8_t all = REFRESH_WEATHER | REFRESH_SITES | REFRESH_WIDGETS | REFRESH_DHV;
  assert(refresh.status(all).note == RefreshNote::Running && refresh.status(all).pending == all);
  refreshStatusText(refresh.status(all), text, sizeof(text));
  assert(!strcmp(text, "angefordert, laeuft: Wetter Gelaende Widgets DHV-XC"));
  // Further double clicks while it runs: nothing new, also without WLAN.
  assert(!refresh.request(true, all) && !refresh.request(true, REFRESH_SITES));
  assert(!refresh.request(false, REFRESH_SITES));
  assert(refresh.status(REFRESH_SITES).note == RefreshNote::Running);
  refreshStatusText(refresh.status(REFRESH_SITES), text, sizeof(text));
  assert(!strcmp(text, "angefordert, laeuft: Gelaende"));
  // All attempts made: finished - which says nothing about their success.
  assert(refresh.status(0).note == RefreshNote::Finished);
  refreshStatusText(refresh.status(0), text, sizeof(text));
  assert(!strcmp(text, "Abrufe ausgefuehrt"));
  // Then the next request is taken; rate-limited sources are named.
  assert(refresh.request(true, 0));
  refresh.triggered(REFRESH_WEATHER | REFRESH_SITES | REFRESH_DHV);
  refreshStatusText(refresh.status(REFRESH_WIDGETS), text, sizeof(text));
  assert(!strcmp(text, "angefordert, laeuft: Widgets | gesperrt: Wetter Gelaende DHV-XC"));
  refreshStatusText(refresh.status(0), text, sizeof(text));
  assert(!strcmp(text, "Abrufe ausgefuehrt | gesperrt: Wetter Gelaende DHV-XC"));
  // With the permanent hint in front the longest line still fits 128 characters.
  assert(strlen("Doppelklick: Jetzt aktualisieren | Einfachklick: verlassen | ") +
         strlen("angefordert, laeuft: Wetter Gelaende Widgets DHV-XC | gesperrt: Wetter Gelaende DHV-XC") <= 148);
}

static void checkSitesPages() {
  // The launch-sites page follows the weather pages (forecast, then clouds).
  Snapshot frame;
  frame.config.widgets.slots[0].station = 47800;
  frame.sites.enabled = true;
  frame.sites.today.count = 1;  // one list page
  frame.dhv.pages[0] = 1;
  frame.config.widgets.clock = true;
  const DisplayPageKind order[] = {DisplayPageKind::ReceptionIntro,
                                   DisplayPageKind::StationsIntro, DisplayPageKind::Widgets,
                                   DisplayPageKind::WeatherIntro, DisplayPageKind::Forecast,
                                   DisplayPageKind::Clouds, DisplayPageKind::SitesIntro,
                                   DisplayPageKind::Sites,
                                   // The wind rose has its own group after the launch sites.
                                   DisplayPageKind::CompassIntro, DisplayPageKind::Rose,
                                   DisplayPageKind::DhvIntro, DisplayPageKind::Dhv, DisplayPageKind::Clock};
  for (int step = 0; step < 26; ++step) {
    frame.elapsedMs = step*30000;
    const auto page = displayPage(frame);
    assert(page.pages == 13 && page.kind == order[step%13]);
  }
  // Nothing flyable and no diagram: no empty list page, automatic or manual.
  // The group image stays; it alone says that nothing is listed.
  frame.sites.today.count = 0;
  for (int manual = 0; manual < 2; ++manual) {
    int images = 0;
    frame.manualPage = manual ? 0 : -1;
    frame.elapsedMs = 0;
    const int pages = displayPage(frame).pages;
    for (int i = 0; i < pages; ++i) {
      if (manual) frame.manualPage = i;
      else frame.elapsedMs = i*30000;
      assert(displayPage(frame).kind != DisplayPageKind::Sites);
      images += displayPage(frame).kind == DisplayPageKind::SitesIntro;
    }
    assert(images == 1);
  }
  // Only the two-day list has rows: its pages are the group's only pages.
  frame.sites.ahead.count = 7;
  frame.manualPage = 0;
  int ahead = 0;
  for (int i = 0, pages = displayPage(frame).pages; i < pages; ++i) {
    frame.manualPage = i;
    ahead += displayPage(frame).kind == DisplayPageKind::Sites;
  }
  assert(ahead == 2);
  frame.sites.ahead.count = 0;
  frame.manualPage = -1;
  frame.elapsedMs = 0;
  frame.sites.today.count = 1;
  // The compass group: its image, the wind rose, then the list of the
  // watched sites on as many pages as it needs; without a watched site the
  // list has no page, automatic or manual.
  for (const int listed : {0, 1, 18, 19, 40}) {
    frame.sites.listCount = uint16_t(listed);
    const int listPages = (listed+17)/18;
    for (const bool manual : {false, true}) {
      frame.manualPage = manual ? 0 : -1;
      frame.elapsedMs = 0;
      const int pages = displayPage(frame).pages;
      int seen = 0;
      DisplayPageKind before = DisplayPageKind::Empty;
      for (int i = 0; i < pages; ++i) {
        if (manual) frame.manualPage = i;
        else frame.elapsedMs = i*30000;
        const auto page = displayPage(frame);
        if (page.kind == DisplayPageKind::Rose) assert(before == DisplayPageKind::CompassIntro);
        if (page.kind == DisplayPageKind::SiteList) {
          assert(page.sites == seen++);
          assert(before == (page.sites ? DisplayPageKind::SiteList : DisplayPageKind::Rose));
        }
        // Paging manually the image returns right after the last list page.
        if (manual && before == DisplayPageKind::SiteList && page.kind != DisplayPageKind::SiteList)
          assert(page.kind == DisplayPageKind::CompassIntro);
        before = page.kind;
      }
      assert(seen == listPages);
    }
  }
  // Closed: only the image. Switched off: nothing of the group.
  frame.closedGroups = GROUP_COMPASS;
  frame.manualPage = -1;
  int images = 0;
  for (int i = 0, pages = displayPage(frame).pages; i < pages; ++i) {
    frame.elapsedMs = i*30000;
    const auto kind = displayPage(frame).kind;
    assert(kind != DisplayPageKind::Rose && kind != DisplayPageKind::SiteList);
    images += kind == DisplayPageKind::CompassIntro;
  }
  assert(images == 1);
  frame.enabledGroups = GROUP_ALL & ~GROUP_COMPASS;
  for (int i = 0, pages = displayPage(frame).pages; i < pages; ++i) {
    frame.elapsedMs = i*30000;
    const auto kind = displayPage(frame).kind;
    assert(kind != DisplayPageKind::Rose && kind != DisplayPageKind::SiteList &&
           kind != DisplayPageKind::CompassIntro);
  }
  frame.enabledGroups = GROUP_ALL;
  frame.closedGroups = 0;
  frame.sites.listCount = 0;
  frame.elapsedMs = 0;
  // Disabled feature: no sites page and no wind rose anywhere in the rotation.
  frame.sites.enabled = false;
  for (int step = 0; step < 9; ++step) {
    frame.elapsedMs = step*30000;
    const auto kind = displayPage(frame).kind;
    assert(displayPage(frame).pages == 9 && kind != DisplayPageKind::Sites &&
           kind != DisplayPageKind::SitesIntro && kind != DisplayPageKind::Rose &&
           kind != DisplayPageKind::CompassIntro);
  }
  // Without the forecast there are no weather pages and no weather image;
  // sites moves up like every optional page, directly after the widgets.
  frame.sites.enabled = true;
  frame.sites.today.count = 1;  // one list page
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  frame.elapsedMs = 2*30000;
  assert(displayPage(frame).kind == DisplayPageKind::Widgets);
  frame.elapsedMs = 3*30000;
  assert(displayPage(frame).kind == DisplayPageKind::SitesIntro);
}

static void checkIndependentPages() {
  Snapshot frame;
  frame.sites.enabled = true;
  frame.sites.today.count = 1;  // one list page
  frame.sites.stationValid = true;
  frame.config.widgets.intervalSeconds = 10;
  for (int forecast = 0; forecast < 2; ++forecast) {
    for (int clouds = 0; clouds < 2; ++clouds) {
      for (int rose = 0; rose < 2; ++rose) {
        frame.config.widgets.forecast = forecast;
        frame.config.widgets.hiddenPages = clouds ? 0 : HIDE_CLOUDS;
        // The wind rose is switched with its group "Kompass Fluggebiete".
        frame.enabledGroups = rose ? GROUP_ALL : GROUP_ALL & ~GROUP_COMPASS;
        int forecasts = 0, cloudPages = 0, roses = 0, sitePages = 0;
        frame.manualPage = 0;
        const int pages = displayPage(frame).pages;
        for (int i = 0; i < pages; ++i) {
          frame.manualPage = i;
          auto page = displayPage(frame);
          if (page.kind == DisplayPageKind::Forecast) ++forecasts;
          if (page.kind == DisplayPageKind::Clouds) ++cloudPages;
          if (page.kind == DisplayPageKind::Sites) ++sitePages;
          if (page.kind == DisplayPageKind::Rose) ++roses;
          // The compass group exists exactly while its wind rose is switched on.
          if (page.kind == DisplayPageKind::CompassIntro) assert(rose);
        }
        assert(forecasts == forecast && cloudPages == clouds && roses == rose);
        assert(sitePages == sitesPageCount(frame.sites));
        frame.manualPage = -1;
        int autoForecast = 0, autoCloud = 0, autoRose = 0;
        frame.elapsedMs = 0;
        const int automaticPages = displayPage(frame).pages;
        // Reception, weather (if it has pages), launch-site and compass images.
        assert(automaticPages == 2 + (forecast || clouds) + forecast + clouds + 2*rose + sitePages);
        for (int i = 0; i < automaticPages; ++i) {
          frame.elapsedMs = i * 10000;
          const auto page = displayPage(frame);
          autoForecast += page.kind == DisplayPageKind::Forecast;
          autoCloud += page.kind == DisplayPageKind::Clouds;
          autoRose += page.kind == DisplayPageKind::Rose;
        }
        assert(autoForecast == forecast && autoCloud == clouds && autoRose == rose);
      }
    }
  }
}

static void checkGroupSwitches() {
  Snapshot frame;
  frame.now = 1800000000;
  configureOgn(frame);
  frame.config.widgets.intervalSeconds = 30;  // the step of countPages
  frame.config.widgets.slots[0].station = 47800;
  frame.sites.enabled = true;
  frame.sites.today.count = 1;
  frame.dhv.pages[0] = 1;
  const struct {
    uint8_t group;
    DisplayPageKind image, page;
  } groups[] = {{GROUP_STATIONS, DisplayPageKind::StationsIntro, DisplayPageKind::Widgets},
                {GROUP_WEATHER, DisplayPageKind::WeatherIntro, DisplayPageKind::Forecast},
                {GROUP_SITES, DisplayPageKind::SitesIntro, DisplayPageKind::Sites},
                {GROUP_COMPASS, DisplayPageKind::CompassIntro, DisplayPageKind::Rose},
                {GROUP_DHV, DisplayPageKind::DhvIntro, DisplayPageKind::Dhv}};
  for (const auto& off : groups) {
    for (const bool manual : {false, true}) {
      // Switched off: neither the image nor a page, open or closed.
      for (const uint8_t closed : {uint8_t(0), off.group}) {
        frame.enabledGroups = GROUP_ALL & ~off.group;
        frame.closedGroups = closed;
        assert(countPages(frame, off.image, manual) == 0);
        assert(countPages(frame, off.page, manual) == 0);
        // Every other group keeps its image and its pages.
        for (const auto& other : groups) {
          if (other.group == off.group) continue;
          assert(countPages(frame, other.image, manual) == (manual ? 2 : 1));
          assert(countPages(frame, other.page, manual) >= 1);
        }
        assert(countPages(frame, DisplayPageKind::ReceptionIntro, manual) == 1);
      }
      frame.closedGroups = 0;
      // Switched on again: both are back.
      frame.enabledGroups = GROUP_ALL;
      assert(countPages(frame, off.image, manual) == (manual ? 2 : 1));
      assert(countPages(frame, off.page, manual) >= 1);
    }
  }

  // Reception switched off: hidden completely, even while something is
  // received, for both sources; nothing jumps to radar or OGN.
  for (const bool ogn : {false, true}) {
    Snapshot receiving = frame;
    receiving.enabledGroups = GROUP_ALL & ~GROUP_RECEPTION;
    PageNavigation navigation;
    navigation.apply(receiving);
    navigation.presented(receiving);
    const DisplayPageKind before = displayPage(receiving).kind;
    if (ogn) receiveOgn(receiving);
    else {
      receiving.targetCount = 1;
      strcpy(receiving.targets[0].id, "ABCDEF");
    }
    navigation.apply(receiving);
    assert(receiving.manualPage < 0 && displayPage(receiving).kind == before);
    for (const bool manual : {false, true}) {
      assert(countPages(receiving, DisplayPageKind::Radar, manual) == 0);
      assert(countPages(receiving, DisplayPageKind::Ogn, manual) == 0);
      assert(countPages(receiving, DisplayPageKind::ReceptionIntro, manual) == 0);
    }
    // A long press on the automatically shown page releases all pages as
    // usual; it never leads to a reception page.
    navigation.presented(receiving);
    navigation.apply(receiving, PageButtonAction::AllPages);
    assert(displayPage(receiving).kind != DisplayPageKind::ReceptionIntro &&
           displayPage(receiving).kind != DisplayPageKind::Radar &&
           displayPage(receiving).kind != DisplayPageKind::Ogn);
    navigation.apply(receiving, PageButtonAction::Automatic);
    // Switched on again while the reception lasts: the pilots are shown.
    receiving.enabledGroups = GROUP_ALL;
    navigation.apply(receiving);
    assert(displayPage(receiving).kind == (ogn ? DisplayPageKind::Ogn : DisplayPageKind::Radar));
    assert(countPages(receiving, DisplayPageKind::ReceptionIntro, true) == 1);
  }

  // Everything switched off: one empty page in both orders, whatever is
  // received or closed. Only this state shows the plain cloud.
  frame.enabledGroups = 0;
  frame.targetCount = 1;
  for (const uint8_t closed : {uint8_t(0), uint8_t(GROUP_ALL)}) {
    frame.closedGroups = closed;
    frame.manualPage = -1;
    assert(displayPage(frame).kind == DisplayPageKind::Empty && displayPage(frame).pages == 1);
    frame.manualPage = 3;
    assert(displayPage(frame).kind == DisplayPageKind::Empty && displayPage(frame).pages == 1);
  }
  frame.closedGroups = 0;
  frame.manualPage = -1;
  PageNavigation idle;
  idle.apply(frame);
  idle.presented(frame);
  for (const PageButtonAction action : {PageButtonAction::Next, PageButtonAction::Previous,
                                        PageButtonAction::AllPages, PageButtonAction::Automatic}) {
    idle.apply(frame, action);
    assert(displayPage(frame).kind == DisplayPageKind::Empty && !idle.closedGroups());
    idle.presented(frame);
  }
  // The station overview and a message keep their priority.
  idle.apply(frame, PageButtonAction::Status);
  assert(displayPage(frame).kind == DisplayPageKind::Status);
  idle.apply(frame, PageButtonAction::Next);
  assert(displayPage(frame).kind == DisplayPageKind::Empty);
  // The clock is no group: switched on, it is the only page.
  frame.config.widgets.clock = true;
  frame.manualPage = -1;
  assert(displayPage(frame).kind == DisplayPageKind::Clock && displayPage(frame).pages == 1);
  // Closing every group is not switching off: all six images remain.
  frame.enabledGroups = GROUP_ALL;
  frame.closedGroups = GROUP_ALL;
  frame.config.widgets.clock = false;
  frame.targetCount = 0;
  assert(displayPage(frame).pages == 6 && displayPage(frame).kind != DisplayPageKind::Empty);
}

static void checkSitesPageTimer() {
  Snapshot frame;
  frame.config.enabled = true;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  frame.config.widgets.clock = true;
  frame.config.widgets.intervalSeconds = 10;
  frame.sites.enabled = true;
  frame.sites.today.count = 1;  // one list page
  // Rotation: reception image, sites image, sites page, compass image, wind
  // rose, clock. Every image, sites page and the wind rose get a full
  // interval after the panel has shown them.
  SitesPageTimer timer;
  timer.update(frame, 3500);
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  timer.presented(frame, 5000);
  timer.update(frame, 14999);
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  timer.update(frame, 15000);
  assert(displayPage(frame).kind == DisplayPageKind::SitesIntro);
  timer.update(frame, 20000);
  assert(displayPage(frame).kind == DisplayPageKind::SitesIntro);
  timer.update(frame, 30000);  // slow e-paper refresh must not skip the page
  assert(displayPage(frame).kind == DisplayPageKind::SitesIntro);
  timer.presented(frame, 32000);
  timer.update(frame, 41999);
  assert(displayPage(frame).kind == DisplayPageKind::SitesIntro);
  timer.update(frame, 42000);
  assert(displayPage(frame).kind == DisplayPageKind::Sites &&
         displayPage(frame).sites == 0);
  timer.presented(frame, 43000);
  timer.update(frame, 52999);
  assert(displayPage(frame).kind == DisplayPageKind::Sites);
  timer.update(frame, 53000);
  assert(displayPage(frame).kind == DisplayPageKind::CompassIntro);
  timer.update(frame, 70000);  // held until shown
  assert(displayPage(frame).kind == DisplayPageKind::CompassIntro);
  timer.presented(frame, 71000);
  timer.update(frame, 80999);
  assert(displayPage(frame).kind == DisplayPageKind::CompassIntro);
  timer.update(frame, 81000);
  assert(displayPage(frame).kind == DisplayPageKind::Rose);
  timer.update(frame, 95000);  // the wind rose is held like a sites page
  assert(displayPage(frame).kind == DisplayPageKind::Rose);
  timer.presented(frame, 96000);
  timer.update(frame, 106000);
  assert(displayPage(frame).kind == DisplayPageKind::Clock);

  // An incoming reception or a manual page always interrupts the hold.
  timer.update(frame, 116000);
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  frame.targetCount = 1;
  frame.receptionClock = true;  // as PageNavigation sets it for a starting reception
  frame.receptionElapsedMs = 10000;
  timer.update(frame, 117000);
  assert(displayPage(frame).kind == DisplayPageKind::Radar);
  frame.targetCount = 0;
  frame.manualPage = 2;
  timer.update(frame, 118000);
  assert(displayPage(frame).kind == DisplayPageKind::Sites);
  timer.update(frame, 218000);
  assert(displayPage(frame).kind == DisplayPageKind::Sites);
  // The station overview is no part of the rotation and stops the hold too.
  frame.manualPage = -1;
  frame.statusPage = true;
  timer.update(frame, 219000);
  assert(displayPage(frame).kind == DisplayPageKind::Status);
  timer.update(frame, 400000);
  assert(displayPage(frame).kind == DisplayPageKind::Status);

  Snapshot dhv;
  dhv.config.enabled = true;
  dhv.config.widgets.forecast = false;
  dhv.config.widgets.hiddenPages |= HIDE_CLOUDS;
  dhv.config.widgets.intervalSeconds = 10;
  dhv.dhv.pages[0] = 1;
  SitesPageTimer dhvTimer;
  dhvTimer.update(dhv, 0);
  assert(displayPage(dhv).kind == DisplayPageKind::ReceptionIntro);
  dhvTimer.presented(dhv, 1000);
  dhvTimer.update(dhv, 11000);
  assert(displayPage(dhv).kind == DisplayPageKind::DhvIntro);
  dhvTimer.update(dhv, 30000);
  assert(displayPage(dhv).kind == DisplayPageKind::DhvIntro);
  dhvTimer.presented(dhv, 31000);
  dhvTimer.update(dhv, 40999);
  assert(displayPage(dhv).kind == DisplayPageKind::DhvIntro);
  dhvTimer.update(dhv, 41000);
  assert(displayPage(dhv).kind == DisplayPageKind::Dhv);

  // The station and weather images are held like the others.
  Snapshot images;
  images.config.enabled = true;
  images.config.widgets.intervalSeconds = 10;
  images.config.widgets.slots[0].station = 47800;
  SitesPageTimer imageTimer;
  imageTimer.update(images, 0);
  imageTimer.presented(images, 0);
  const DisplayPageKind held[] = {DisplayPageKind::StationsIntro, DisplayPageKind::WeatherIntro};
  uint32_t at = 10000;
  for (const DisplayPageKind kind : held) {
    imageTimer.update(images, at);
    assert(displayPage(images).kind == kind);
    imageTimer.update(images, at+25000);  // not shown yet
    assert(displayPage(images).kind == kind);
    imageTimer.presented(images, at+26000);
    imageTimer.update(images, at+35999);
    assert(displayPage(images).kind == kind);
    imageTimer.update(images, at+36000);
    assert(displayPage(images).kind != kind);  // widget or forecast page, not held
    imageTimer.update(images, at+46000);
    at += 46000;
  }

  Snapshot multi;
  multi.config.enabled = true;
  multi.config.widgets.forecast = false;
  multi.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  multi.config.widgets.clock = true;
  multi.config.widgets.intervalSeconds = 10;
  multi.sites.enabled = true;
  multi.sites.today.count = 7;  // two today pages
  SitesPageTimer multiTimer;
  multiTimer.update(multi, 0);
  assert(displayPage(multi).kind == DisplayPageKind::ReceptionIntro);
  multiTimer.presented(multi, 1000);
  multiTimer.update(multi, 11000);
  assert(displayPage(multi).kind == DisplayPageKind::SitesIntro);
  multiTimer.presented(multi, 12000);
  multiTimer.update(multi, 22000);
  assert(displayPage(multi).kind == DisplayPageKind::Sites && displayPage(multi).sites == 0);
  multiTimer.update(multi, 40000);  // second page is held until presented too
  assert(displayPage(multi).kind == DisplayPageKind::Sites && displayPage(multi).sites == 0);
  multiTimer.presented(multi, 41000);
  multiTimer.update(multi, 50999);
  assert(displayPage(multi).sites == 0);
  multiTimer.update(multi, 51000);
  assert(displayPage(multi).sites == 1);

  // Changing the page plan during the intro must not freeze rotation.
  for (int scenario = 0; scenario < 3; ++scenario) {
    Snapshot changed;
    changed.config.enabled = true;
    changed.config.widgets.intervalSeconds = 10;
    changed.config.widgets.forecast = false;
    changed.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    changed.config.widgets.clock = true;
    changed.sites.enabled = true;
    changed.sites.today.count = 1;  // one list page
    SitesPageTimer clock;
    clock.update(changed, 1000);
    clock.presented(changed, 1000);
    clock.update(changed, 11000);
    assert(displayPage(changed).kind == DisplayPageKind::SitesIntro);
    if (scenario == 0) {
      changed.sites.enabled = false;
      changed.config.widgets.slots[0].station = 123;
    }
    if (scenario == 1) changed.config.widgets.slots[0].station = 123;
    if (scenario == 2) {
      // Move the held position away from Sites with a new interval and plan.
      changed.config.widgets.forecast = true;
      changed.config.widgets.hiddenPages &= ~flat::HIDE_CLOUDS;
      changed.config.widgets.intervalSeconds = 15;
    }
    clock.update(changed, 13000);
    assert(displayPage(changed).kind != DisplayPageKind::SitesIntro);
    const auto first = displayPage(changed);
    clock.presented(changed, 13500);
    clock.update(changed, 29000);
    assert(displayPage(changed).kind != first.kind ||
           displayPage(changed).index != first.index);
  }
}

int main() {
  checkReceptionNavigation();
  checkDhvPages();
  checkOrderedPages();
  checkGroups();
  checkStatusPage();
  checkReceptionImage();
  checkReceptionRotation();
  checkManualReceptionPages();
  checkReceptionLongPress();
  checkSitesPages();
  checkIndependentPages();
  checkGroupSwitches();
  checkCloseWhilePaging();
  checkStatusRefresh();
  checkSitesPageTimer();
  {
    Snapshot frame;
    configureOgn(frame);
    frame.config.widgets.forecast = false;
    frame.config.widgets.hiddenPages |= HIDE_CLOUDS;
    PageNavigation navigation;
    navigation.presented(frame);
    // Without reception the image is the only page; paging fixes it.
    for (int i = 0; i < 3; ++i) navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).pages == 1);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && frame.manualPage >= 0);
    assert(!receptionImageActive(frame));
    frame.targetCount = 1;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    assert(receptionImageActive(frame));
    frame.targetCount = 0;
    frame.ognCount = 1;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    assert(receptionImageActive(frame));
    frame.targetCount = 1;
    assert(receptionImageActive(frame));
    frame.targetCount = 0;
    frame.ognCount = 0;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    assert(!receptionImageActive(frame));
  }
  {
    Snapshot frame;
    frame.config.widgets.forecast = false;
    frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    frame.config.widgets.clock = true;
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    frame.elapsedMs = 30000;
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    frame.elapsedMs = 0;
    frame.manualPage = 0;  // no reception: no empty radar page
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    frame.manualPage = 1;
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    frame.manualPage = 2;  // wraps: the station overview is no manual page
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && displayPage(frame).pages == 2);
    frame.targetCount = 1;  // with radar reception its page leads
    frame.manualPage = 0;
    assert(displayPage(frame).kind == DisplayPageKind::Radar && displayPage(frame).pages == 3);
    frame.targetCount = 0;
    frame.manualPage = -1;
    frame.targetCount = 1;  // reception round: group image, then the radar
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && displayPage(frame).pages == 2);
    frame.elapsedMs = 30000;
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    frame.elapsedMs = 0;
    frame.targetCount = 0;
    frame.config.widgets.slots[0].station = 47800;
    frame.config.widgets.forecast = true;
    frame.config.widgets.hiddenPages &= ~flat::HIDE_CLOUDS;
    frame.ognCount = 1;
    assert(widgetPage(frame.config.widgets, 0, 7*30000, 1).kind == DisplayPageKind::Clock);
    frame.config.widgets.clock = false;
    for (uint32_t time = 0; time < 300000; time += 30000)
      assert(widgetPage(frame.config.widgets, 0, time, 1).kind != DisplayPageKind::Clock);
    int hour, minute;
    char date[16];
    assert(!clockTime(frame, hour, minute, date, sizeof(date)));
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
    std::tm utc = {};
    utc.tm_year = 126;
    utc.tm_mon = 11;
    utc.tm_mday = 6;
    utc.tm_hour = 15;
    utc.tm_min = 25;
    frame.now = timegm(&utc);
    assert(clockTime(frame, hour, minute, date, sizeof(date)));
    assert(hour == 16 && minute == 25 && !strcmp(date, "06.12.2026"));
    utc.tm_mon = 5;
    utc.tm_mday = 30;
    utc.tm_hour = 22;
    utc.tm_min = 0;
    frame.now = timegm(&utc);
    assert(clockTime(frame, hour, minute, date, sizeof(date)));
    assert(hour == 0 && minute == 0 && !strcmp(date, "01.07.2026"));
    setenv("TZ", "UTC0", 1);
    tzset();
  }
  {
    PageButton button;
    assert(button.poll(true, 100) == PageButtonAction::None);
    assert(button.poll(false, 110) == PageButtonAction::None);
    assert(button.poll(false, 140) == PageButtonAction::None);
    assert(!button.active());
    assert(button.poll(true, 200) == PageButtonAction::None);
    assert(button.poll(true, 230) == PageButtonAction::None);
    assert(button.poll(false, 300) == PageButtonAction::None);
    assert(button.poll(true, 310) == PageButtonAction::None);
    assert(button.poll(false, 320) == PageButtonAction::None);
    assert(button.poll(false, 350) == PageButtonAction::None);
    assert(button.active());
    assert(button.poll(false, 400) == PageButtonAction::None);
    assert(button.poll(false, 844) == PageButtonAction::None);
    assert(button.poll(false, 845) == PageButtonAction::Next);
    assert(!button.active());
    assert(button.poll(true, 1000) == PageButtonAction::None);
    assert(button.poll(true, 1030) == PageButtonAction::None);
    // Held past three seconds: nothing yet, the command follows the release.
    assert(button.poll(true, 4000) == PageButtonAction::None);
    assert(button.poll(true, 4001) == PageButtonAction::None);
    assert(button.poll(true, 5000) == PageButtonAction::None);
    assert(button.active());
    assert(button.poll(false, 5100) == PageButtonAction::None);
    assert(button.poll(false, 5130) == PageButtonAction::AllPages);
    assert(button.poll(false, 5700) == PageButtonAction::None);
    assert(!button.active());
    // A release just before the threshold remains a short press after debounce.
    assert(button.poll(true, 6000) == PageButtonAction::None);
    assert(button.poll(true, 6030) == PageButtonAction::None);
    assert(button.poll(false, 8999) == PageButtonAction::None);
    assert(button.poll(false, 9029) == PageButtonAction::None);
    assert(button.poll(false, 9523) == PageButtonAction::None);
    assert(button.poll(false, 9524) == PageButtonAction::Next);
    assert(tap(button, 10000) == PageButtonAction::None);
    assert(tap(button, 10200) == PageButtonAction::None);
    assert(button.poll(false, 10804) == PageButtonAction::None);
    assert(button.poll(false, 10805) == PageButtonAction::Previous);
    assert(tap(button, 11000) == PageButtonAction::None);
    assert(tap(button, 11200) == PageButtonAction::None);
    assert(tap(button, 11400) == PageButtonAction::Automatic);
    assert(button.poll(false, 12000) == PageButtonAction::None);
    assert(!button.active());
    // A slower triple with gaps close to 525 ms is accepted too, and the
    // third click still fires immediately without waiting out the window.
    assert(tap(button, 40000) == PageButtonAction::None);
    assert(tap(button, 40600) == PageButtonAction::None);
    assert(tap(button, 41200) == PageButtonAction::Automatic);
    assert(button.poll(false, 41450) == PageButtonAction::None);
    assert(!button.active());
    // Holding the second click cancels the pending click sequence.
    assert(tap(button, 13000) == PageButtonAction::None);
    assert(button.poll(true, 13200) == PageButtonAction::None);
    assert(button.poll(true, 13230) == PageButtonAction::None);
    assert(button.poll(true, 16200) == PageButtonAction::None);
    assert(button.poll(true, 16201) == PageButtonAction::None);
    assert(button.poll(false, 16300) == PageButtonAction::None);
    assert(button.poll(false, 16330) == PageButtonAction::AllPages);
    assert(button.poll(false, 16900) == PageButtonAction::None);  // no click left over
    assert(!button.active());
    // Exactly three seconds is a long press, including release debouncing.
    assert(button.poll(true, 17000) == PageButtonAction::None);
    assert(button.poll(true, 17030) == PageButtonAction::None);
    assert(button.poll(false, 20000) == PageButtonAction::None);
    assert(button.poll(false, 20030) == PageButtonAction::AllPages);
    assert(button.poll(false, 20350) == PageButtonAction::None);
    PageButton release;
    assert(release.poll(true, 100) == PageButtonAction::None);
    assert(release.poll(true, 130) == PageButtonAction::None);
    assert(release.poll(false, 3101) == PageButtonAction::None);
    assert(release.poll(false, 3131) == PageButtonAction::AllPages);
    assert(release.poll(false, 3500) == PageButtonAction::None);
    PageButton wrapped;
    assert(wrapped.poll(true, UINT32_MAX-99) == PageButtonAction::None);
    assert(wrapped.poll(true, UINT32_MAX-69) == PageButtonAction::None);
    assert(wrapped.poll(true, 2899) == PageButtonAction::None);
    assert(wrapped.poll(false, 2900) == PageButtonAction::None);
    assert(wrapped.poll(false, 2930) == PageButtonAction::AllPages);
    // Ten seconds held: the station overview, once, while still held, and
    // no three-second command before it or on the release.
    PageButton overview;
    assert(overview.poll(true, 100) == PageButtonAction::None);
    assert(overview.poll(true, 130) == PageButtonAction::None);
    for (uint32_t now = 200; now < 10100; now += 50)
      assert(overview.poll(true, now) == PageButtonAction::None);
    assert(overview.poll(true, 10099) == PageButtonAction::None);
    assert(overview.poll(true, 10100) == PageButtonAction::Status);
    assert(overview.poll(true, 10101) == PageButtonAction::None);
    assert(overview.poll(true, 30000) == PageButtonAction::None);
    assert(overview.poll(false, 30100) == PageButtonAction::None);
    assert(overview.poll(false, 30130) == PageButtonAction::None);
    assert(overview.poll(false, 31000) == PageButtonAction::None);
    assert(!overview.active());
    // One millisecond short of ten seconds is still the three-second command.
    assert(overview.poll(true, 40000) == PageButtonAction::None);
    assert(overview.poll(true, 40030) == PageButtonAction::None);
    assert(overview.poll(false, 49999) == PageButtonAction::None);
    assert(overview.poll(false, 50029) == PageButtonAction::AllPages);
    assert(overview.poll(false, 51000) == PageButtonAction::None);
    // Exactly ten seconds, noticed only at the release: the overview alone.
    assert(overview.poll(true, 60000) == PageButtonAction::None);
    assert(overview.poll(true, 60030) == PageButtonAction::None);
    assert(overview.poll(false, 70000) == PageButtonAction::None);
    assert(overview.poll(false, 70030) == PageButtonAction::Status);
    assert(overview.poll(false, 71000) == PageButtonAction::None);
    assert(!overview.active());
    PageButton wrappedOverview;
    assert(wrappedOverview.poll(true, UINT32_MAX-99) == PageButtonAction::None);
    assert(wrappedOverview.poll(true, UINT32_MAX-69) == PageButtonAction::None);
    assert(wrappedOverview.poll(true, 9899) == PageButtonAction::None);
    assert(wrappedOverview.poll(true, 9900) == PageButtonAction::Status);
    PageButton wrappedClicks;
    assert(tap(wrappedClicks, UINT32_MAX-199) == PageButtonAction::None);
    assert(wrappedClicks.poll(false, 404) == PageButtonAction::None);
    assert(wrappedClicks.poll(false, 405) == PageButtonAction::Next);
  }
  {
    // The following press starts at the deadline, before it is debounced.
    PageButton button;
    assert(tap(button, 100) == PageButtonAction::None);          // release edge 180
    assert(button.poll(true, 705) == PageButtonAction::None);    // exactly at the deadline
    assert(button.poll(true, 735) == PageButtonAction::None);
    assert(button.poll(false, 785) == PageButtonAction::None);
    assert(button.poll(false, 815) == PageButtonAction::None);
    assert(tap(button, 1310) == PageButtonAction::Automatic);
    assert(button.poll(false, 2000) == PageButtonAction::None);
    assert(!button.active());
    // Holding that second press must not emit the earlier single click.
    assert(tap(button, 3000) == PageButtonAction::None);         // release edge 3080
    assert(button.poll(true, 3605) == PageButtonAction::None);
    assert(button.poll(true, 3635) == PageButtonAction::None);
    assert(button.poll(true, 6604) == PageButtonAction::None);
    assert(button.poll(true, 6605) == PageButtonAction::None);
    assert(button.poll(false, 6700) == PageButtonAction::None);
    assert(button.poll(false, 6730) == PageButtonAction::AllPages);
    assert(button.poll(false, 7300) == PageButtonAction::None);
    // A genuinely late press begins a separate gesture, not a double click.
    assert(tap(button, 8000) == PageButtonAction::None);         // release edge 8080
    assert(button.poll(true, 8606) == PageButtonAction::Next);   // 526 ms: a new gesture
    assert(button.poll(true, 8636) == PageButtonAction::None);
    assert(button.poll(false, 8700) == PageButtonAction::None);
    assert(button.poll(false, 8730) == PageButtonAction::None);
    assert(button.poll(false, 9225) == PageButtonAction::Next);
    // Contact bounce across the deadline must not split a double click.
    assert(tap(button, 10000) == PageButtonAction::None);        // release edge 10080
    assert(button.poll(true, 10595) == PageButtonAction::None);
    assert(button.poll(false, 10600) == PageButtonAction::None);
    assert(button.poll(false, 10605) == PageButtonAction::None);
    assert(button.poll(true, 10615) == PageButtonAction::None);
    assert(button.poll(true, 10645) == PageButtonAction::None);
    assert(button.poll(false, 10695) == PageButtonAction::None);
    assert(button.poll(false, 10725) == PageButtonAction::None);
    assert(button.poll(false, 11220) == PageButtonAction::Previous);
    assert(!button.active());
  }
  {
    Snapshot frame;
    frame.config.widgets.slots[0].station = 47800;
    frame.sequence = 7;
    frame.elapsedMs = 4*30000;
    PageNavigation navigation;
    assert(displayPage(frame).kind == DisplayPageKind::Forecast);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Clouds);
    navigation.presented(frame);
    frame.elapsedMs = 600000;
    frame.sequence = 60;
    frame.now = 1800000000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clouds);
    assert(frame.sequence == 7 && frame.now == 1800000000 && frame.elapsedMs == 600000);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::WeatherIntro);  // again after the last page
    navigation.presented(frame);
    // No reception: the empty radar page is skipped, the image follows.
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && frame.targetCount == 0);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::StationsIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Widgets);
    assert(displayPage(frame).slots[0] == 0 && displayPage(frame).pages == 8);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::StationsIntro);  // after the last widget
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::WeatherIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Forecast);
    frame.elapsedMs = 900000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Forecast);
    navigation.apply(frame, PageButtonAction::Previous);
    navigation.apply(frame, PageButtonAction::Previous);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Widgets);
    frame.elapsedMs = 4*30000;
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(displayPage(frame).kind == DisplayPageKind::Forecast);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Clouds);
    frame.config.widgets.forecast = false;
    frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    frame.config.widgets.slots[0].station = 0;
    // Only the reception group is left, without reception: its image alone.
    for (const auto action : {PageButtonAction::Next, PageButtonAction::Next,
                              PageButtonAction::Previous}) {
      navigation.apply(frame, action);
      assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
      assert(displayPage(frame).pages == 1 && frame.manualPage >= 0);
    }
    // The automatic rotation then shows the reception image alone.
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && displayPage(frame).pages == 1);
  }
  {
    Snapshot frame;
    frame.config.widgets.slots[0].station = 47800;
    frame.elapsedMs = 2*30000;  // the widget page of the automatic rotation
    PageNavigation navigation;
    navigation.presented(frame);
    frame.notice.visible = true;
    frame.notice.revision = 7;
    navigation.apply(frame);
    assert(frame.notice.visible);
    navigation.presented(frame);
    assert(navigation.apply(frame, PageButtonAction::Next));
    assert(frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Widgets);
    assert(navigation.apply(frame, PageButtonAction::Automatic));
    assert(frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Widgets);
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(!frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Widgets);
    frame.notice.visible = true;
    navigation.apply(frame);
    assert(!frame.notice.visible);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::StationsIntro);
    frame.notice.visible = true;
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(!frame.notice.visible);
    // Alternating notifications must not reappear on their next visible interval.
    frame.notice.alternate = true;
    frame.notice.visible = false;
    navigation.apply(frame);
    frame.notice.visible = true;
    navigation.apply(frame);
    assert(!frame.notice.visible);
    frame.notice.revision = 8;
    frame.notice.visible = true;
    navigation.apply(frame);
    assert(frame.notice.visible);
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(!frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Widgets);
    // The ten-second press confirms a message as well and shows no overview.
    frame.notice.revision = 9;
    frame.notice.visible = true;
    navigation.apply(frame);
    assert(frame.notice.visible);
    assert(navigation.apply(frame, PageButtonAction::Status));
    assert(!frame.notice.visible && !frame.statusPage);
    assert(displayPage(frame).kind == DisplayPageKind::Widgets);
    // Without a message it shows the overview; a message then covers it and
    // its confirmation returns to the overview.
    assert(!navigation.apply(frame, PageButtonAction::Status));
    assert(displayPage(frame).kind == DisplayPageKind::Status);
    navigation.presented(frame);
    frame.notice.revision = 10;
    frame.notice.visible = true;
    assert(navigation.apply(frame, PageButtonAction::Next));
    assert(frame.notice.visible && frame.statusPage);
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(!frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Status);
  }
  {
    Snapshot frame;
    frame.config.widgets.forecast = false;
    frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    frame.notice.visible = true;
    PageNavigation navigation;
    assert(navigation.apply(frame, PageButtonAction::Next));
    assert(frame.notice.visible && displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(!frame.notice.visible && displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    assert(frame.manualPage < 0 && !navigation.closedGroups());
    frame.notice.visible = true;
    navigation.apply(frame);
    assert(!frame.notice.visible);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && frame.manualPage >= 0);
    navigation.apply(frame, PageButtonAction::Next);  // no empty radar page to go to
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && displayPage(frame).pages == 1);
  }
  {
    for (bool forecast : {false, true}) {
      Snapshot frame;
      frame.config.widgets.forecast = forecast;
      frame.ognCount = 1;
      frame.config.widgets.slots[0].station = 47800;
      for (int targets : {0, 1}) {
        frame.targetCount = targets;
        frame.manualPage = -1;
        for (int tick = 0; tick < 20; ++tick) {
          frame.elapsedMs = tick*30000;
          assert(displayPage(frame).kind != DisplayPageKind::Status);
        }
        frame.manualPage = 0;
        const int manualPages = displayPage(frame).pages;
        for (int i = 0; i < manualPages; ++i) {
          frame.manualPage = i;
          assert(displayPage(frame).kind != DisplayPageKind::Status);
        }
        frame.statusPage = true;
        assert(displayPage(frame).kind == DisplayPageKind::Status);
        const uint64_t key = displayPageKey(frame, Layout());
        frame.statusPage = false;
        frame.manualPage = 0;
        const auto firstPage = targets ? DisplayPageKind::Radar : DisplayPageKind::Ogn;
        assert(displayPage(frame).kind == firstPage);
        assert(key != displayPageKey(frame, Layout()));
        PageNavigation navigation;
        navigation.apply(frame, PageButtonAction::AllPages);
        navigation.apply(frame, PageButtonAction::Previous);
        assert(frame.manualPage == manualPages-1 && displayPage(frame).kind != DisplayPageKind::Status);
        navigation.presented(frame);
        navigation.apply(frame, PageButtonAction::Next);
        assert(displayPage(frame).kind == firstPage);
        navigation.apply(frame, PageButtonAction::Status);
        assert(displayPage(frame).kind == DisplayPageKind::Status);
        navigation.apply(frame, PageButtonAction::Automatic);
        assert(frame.manualPage == -1 && displayPage(frame).kind != DisplayPageKind::Status);
      }
    }
  }
  {
    Snapshot frame;
    configureOgn(frame);
    frame.config.widgets.slots[0].station = 47800;
    frame.config.widgets.clock = true;
    PageNavigation navigation;
    navigation.apply(frame);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::StationsIntro);
    navigation.presented(frame);
    frame.targetCount = 1;
    frame.elapsedMs = 10000;
    navigation.apply(frame);
    assert(frame.manualPage < 0 && displayPage(frame).kind == DisplayPageKind::Radar);
    navigation.presented(frame);
    // With only radio reception, neither widgets nor an empty OGN page is reachable.
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Radar && frame.manualPage == 0);
    receiveOgn(frame);
    navigation.apply(frame);
    assert(frame.manualPage == 0);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    navigation.apply(frame, PageButtonAction::AllPages);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::StationsIntro);
    navigation.presented(frame);
    frame.targetCount = 0;
    frame.ogn[0].available = false;
    collectOgnFavorites(frame);
    navigation.apply(frame);
    frame.targetCount = 2;
    receiveOgn(frame);
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::StationsIntro);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    navigation.presented(frame);
    // Adding or expiring OGN reception must not shift a fixed clock to another page.
    frame.ogn[0].available = false;
    collectOgnFavorites(frame);
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    receiveOgn(frame);
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(frame.manualPage < 0 && displayPage(frame).kind == DisplayPageKind::Radar);
    frame.elapsedMs += 30000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    frame.elapsedMs += 30000;  // the next round opens with the group image
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && frame.manualPage < 0);
    assert(receptionImageActive(frame));
    frame.elapsedMs += 30000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    frame.targetCount = 0;
    frame.ogn[0].available = false;
    collectOgnFavorites(frame);
    frame.elapsedMs = 0;
    navigation.apply(frame);
    assert(frame.manualPage < 0 && displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    assert(!receptionImageActive(frame));
    frame.elapsedMs = 2*30000;
    navigation.apply(frame);
    assert(frame.manualPage < 0 && displayPage(frame).kind == DisplayPageKind::Widgets);
  }
  {
    Snapshot frame;
    configureOgn(frame);
    frame.config.widgets.forecast = false;
    frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    frame.config.widgets.clock = true;
    frame.elapsedMs = 30000;  // the clock follows the reception image
    PageNavigation navigation;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    // Backwards as well: no empty OGN or radar page before the image.
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Clock && displayPage(frame).pages == 2);
    navigation.presented(frame);
    receiveOgn(frame);
    navigation.apply(frame);
    assert(frame.manualPage < 0 && displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    // All pages are released from the automatic reception view.
    navigation.apply(frame, PageButtonAction::Automatic);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::AllPages);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    navigation.presented(frame);
    frame.targetCount = 1;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    frame.elapsedMs += 30000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    frame.now += OGN_TTL_SECONDS;
    collectOgnFavorites(frame);
    navigation.apply(frame);
    // The shorter round continues with its image, then the remaining radar.
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && receptionImageActive(frame));
    frame.elapsedMs += 30000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    frame.elapsedMs -= 30000;
    frame.targetCount = 0;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    assert(!receptionImageActive(frame));
    frame.elapsedMs += 30000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    // Long-hold protection also survives a reception-free period.
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::AllPages);
    navigation.presented(frame);
    frame.targetCount = 1;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
  }
  {
    Snapshot frame;
    configureOgn(frame);
    frame.config.widgets.slots[0].station = 47800;
    frame.targetCount = 1;
    PageNavigation navigation;
    navigation.apply(frame);
    navigation.presented(frame);
    receiveOgn(frame);
    navigation.apply(frame);
    assert(frame.manualPage < 0 && displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.presented(frame);
    frame.targetCount = 0;
    navigation.apply(frame);
    frame.targetCount = 1;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    // Commands queued during a refresh retain their order.
    navigation.apply(frame, PageButtonAction::AllPages);
    navigation.apply(frame, PageButtonAction::Next);
    navigation.apply(frame, PageButtonAction::Previous);
    navigation.apply(frame, PageButtonAction::Automatic);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
  }
  {
    Snapshot frame;
    configureOgn(frame);
    receiveOgn(frame);
    frame.config.widgets.slots[0].station = 47800;
    frame.config.widgets.clock = true;
    frame.targetCount = 3;
    frame.manualPage = 4;
    auto header = receptionHeader(frame);
    assert(header.radarCount == 3 && !strcmp(header.ognNames, "Alex"));
    frame.manualPage = 0;
    header = receptionHeader(frame);
    assert(!header.radarCount && !header.ognNames[0]);
    frame.manualPage = 1;
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    header = receptionHeader(frame);
    assert(header.radarCount == 3 && !header.ognNames[0]);
    frame.manualPage = 10;
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    header = receptionHeader(frame);
    assert(header.radarCount == 3 && !strcmp(header.ognNames, "Alex"));
    frame.manualPage = 0;
    frame.notice.visible = true;
    header = receptionHeader(frame);
    assert(header.radarCount == 3 && !strcmp(header.ognNames, "Alex"));
    frame.notice.visible = false;
    frame.manualPage = 4;
    frame.config.favorites[0].label[0] = '\0';
    header = receptionHeader(frame);
    assert(!strcmp(header.ognNames, "FLARM:ABC123"));
    strcpy(frame.config.favorites[2].label, "Ben");
    frame.ognOrder[1] = 2;
    frame.ognCount = 2;
    header = receptionHeader(frame);
    assert(!strcmp(header.ognNames, "FLARM:ABC123, Ben"));
    frame.config.favorites[0].match[0] = '\0';
    header = receptionHeader(frame);
    assert(!strcmp(header.ognNames, "FLRABC123, Ben"));
    frame.ognCount = 0;
    frame.targetCount = 0;
    header = receptionHeader(frame);
    assert(!header.radarCount && !header.ognNames[0]);
  }
  for (uint16_t seconds : {10, 30, 120}) {
    WidgetSettings config;
    config.intervalSeconds = seconds;
    config.forecastView = ForecastView::Alternating;
    const uint32_t interval = uint32_t(seconds)*1000;
    // Reception image, weather image, daily, periods, clouds.
    assert(widgetPage(config, 0, interval-1).kind == DisplayPageKind::ReceptionIntro);
    assert(widgetPage(config, 0, interval).kind == DisplayPageKind::WeatherIntro);
    assert(widgetPage(config, 0, 2*interval).kind == DisplayPageKind::Forecast);
    assert(widgetPage(config, 0, 3*interval-1).forecastView == ForecastView::Daily);
    assert(widgetPage(config, 0, 3*interval).forecastView == ForecastView::Periods);
    assert(widgetPage(config, 0, 4*interval).kind == DisplayPageKind::Clouds);
    assert(widgetPage(config, 0, 5*interval).kind == DisplayPageKind::ReceptionIntro);
    assert(widgetPage(config, 0, 7*interval).forecastView == ForecastView::Daily);
  }
  {
    WidgetSettings settings;
    assert(widgetPage(settings, 0, 0).kind == DisplayPageKind::ReceptionIntro);
    assert(widgetPage(settings, 0, 30000).kind == DisplayPageKind::WeatherIntro);
    assert(widgetPage(settings, 0, 60000).kind == DisplayPageKind::Forecast);
    for (int i = 0; i < MAX_WIDGETS; ++i) settings.slots[i].station = 47800+i;
    assert(widgetPage(settings, 0, 30000).kind == DisplayPageKind::StationsIntro);
    for (int i = 0; i < MAX_WIDGETS; ++i) {
      const auto page = widgetPage(settings, 0, (i+2)*30000);
      assert(page.kind == DisplayPageKind::Widgets && page.count == 1 && page.slots[0] == i);
    }
    assert(widgetPage(settings, 0, 14*30000).kind == DisplayPageKind::WeatherIntro);
    assert(widgetPage(settings, 0, 15*30000).kind == DisplayPageKind::Forecast);
    assert(widgetPage(settings, 0, 16*30000).kind == DisplayPageKind::Clouds);
    assert(widgetPage(settings, 0, 17*30000).kind == DisplayPageKind::ReceptionIntro);
    assert(widgetPage(settings, 0, 19*30000).kind == DisplayPageKind::Widgets);
    assert(widgetPage(settings, 1, 360000).kind == DisplayPageKind::Radar);
    settings.grid = true;
    for (int i = 0; i < 3; ++i) {
      const auto page = widgetPage(settings, 0, (i+2)*30000);
      assert(page.count == 4 && page.slots[0] == 4*i && page.slots[3] == 4*i+3);
    }
    settings.forecast = false;
    settings.hiddenPages |= HIDE_CLOUDS;
    for (auto& slot : settings.slots) slot.page = false;
    assert(widgetPage(settings, 0, 60000).kind == DisplayPageKind::Widgets);
    assert(widgetPage(settings, 0, 60000).count == 4);
    for (auto& slot : settings.slots) slot.station = 0;
    // Nothing configured: the automatic rotation is the reception image
    // alone; manual paging has no page beyond the reception group.
    assert(widgetPage(settings, 0, 0).kind == DisplayPageKind::ReceptionIntro);
    assert(widgetPage(settings, 0, 0).pages == 1);
    assert(widgetPage(settings, 0, 0, 0, 0, 0, 0, true).kind == DisplayPageKind::Empty);
    settings.forecast = true;
    settings.hiddenPages &= ~HIDE_CLOUDS;
    settings.forecastView = ForecastView::Daily;
    assert(widgetPage(settings, 0, 60000).forecastView == ForecastView::Daily);
    assert(widgetPage(settings, 0, 90000).kind == DisplayPageKind::Clouds);
    assert(widgetPage(settings, 0, 180000).kind == DisplayPageKind::Forecast);
    settings.forecastView = ForecastView::Alternating;
    assert(widgetPage(settings, 0, 89999).forecastView == ForecastView::Daily);
    assert(widgetPage(settings, 0, 90000).forecastView == ForecastView::Periods);
    assert(widgetPage(settings, 0, 120000).kind == DisplayPageKind::Clouds);
    assert(widgetPage(settings, 0, 210000).forecastView == ForecastView::Daily);
    settings.slots[0].station = 47800;
    const auto daily = widgetPage(settings, 0, 4*30000);
    const auto periods = widgetPage(settings, 0, 5*30000);
    assert(widgetPage(settings, 0, 2*30000).kind == DisplayPageKind::Widgets);
    assert(daily.kind == DisplayPageKind::Forecast && daily.forecastView == ForecastView::Daily);
    assert(periods.kind == DisplayPageKind::Forecast && periods.forecastView == ForecastView::Periods);
    assert(daily.pages == 7 && periods.pages == 7);
    assert(widgetPage(settings, 1, 60000).kind == DisplayPageKind::Radar);
    settings.forecast = false;
    settings.hiddenPages |= HIDE_CLOUDS;
    assert(widgetPage(settings, 0, 60000).kind == DisplayPageKind::Widgets);
    uint32_t station;
    assert(widgetStationId("w47800", station) && station == 47800);
    assert(widgetStationId("4294967295", station) && station == UINT32_MAX);
    assert(!widgetStationId("4294967296", station));
    assert(!widgetStationId("0", station));
    assert(!widgetStationId("47800.svg", station));
    WidgetConfig config;
    config.station = 47800;
    config.style = 1;
    strcpy(config.timezone, "Etc/GMT+1");
    char url[300];
    assert(widgetUrl(config, url, sizeof(url)));
    config.style = 2;
    assert(widgetUrl(config, url, sizeof(url)) && strstr(url, "style=timeline"));
    config.style = 3;
    assert(widgetUrl(config, url, sizeof(url)) && strstr(url, "style=rose"));
    config.style = 4;
    assert(!widgetUrl(config, url, sizeof(url)));
    config.style = 1;
    assert(widgetUrl(config, url, sizeof(url)));
    assert(strstr(url, "/47800.svg?style=rose") && strstr(url, "tz=Etc/GMT%2B1"));
    config.minutes = 31;
    assert(!widgetUrl(config, url, sizeof(url)));
    config.provider = 1;
    assert(widgetUrl(config, url, sizeof(url)) && strstr(url, "api.holfuy.com/?s=47800&info"));
    config.provider = 2;
    assert(widgetUrl(config, url, sizeof(url)) && strstr(url, "api.pioupiou.fr/v1/live/47800"));
    config.provider = 3;
    assert(!widgetUrl(config, url, sizeof(url)));
  }
  {
    char normalized[49], error[112];
    assert(normalizeFavorite(" fanet:abc123, flarm:def456,adsl:123456 ",
                             normalized, sizeof(normalized), error, sizeof(error)));
    assert(!strcmp(normalized, "FANET:ABC123,FLARM:DEF456,ADSL:123456"));
    assert(!normalizeFavorite("FANET:ZZZZZZ", normalized, sizeof(normalized), error, sizeof(error)));
    assert(!normalizeFavorite("FANET:ABC123,", normalized, sizeof(normalized), error, sizeof(error)));
    assert(!normalizeFavorite("FANET:ABC123,FANET:123456",
                              normalized, sizeof(normalized), error, sizeof(error)));
    Snapshot raw;
    raw.targetCount = 3;
    for (int i = 0; i < 3; ++i) {
      Target& target = raw.targets[i];
      strcpy(target.id, "ABCDEF");
      target.protocol = i;
      target.aircraft = i == 0 ? 1 : 0;
      target.ageMs = (3-i)*1000;
      target.altitude = 1200+i*100;
    }
    strcpy(raw.targets[0].name, "Anna");
    raw.config.protocols = 0;
    collectReceptionTargets(raw);
    assert(raw.status.aircraftCount == 1);
    for (int count : raw.status.aircraftByProtocol) assert(count == 1);
    raw.targets[1].airborne = false;
    raw.targets[2].ageMs = TARGET_TTL_MS;
    collectReceptionTargets(raw);
    assert(raw.status.aircraftCount == 1);
    assert(raw.status.aircraftByProtocol[0] == 1 &&
           raw.status.aircraftByProtocol[1] == 0 && raw.status.aircraftByProtocol[2] == 0);
    raw.targets[1].airborne = true;
    raw.targets[2].ageMs = 1000;
    raw.config.protocols = 7;
    Snapshot merged = raw;
    mergeDisplayTargets(merged);
    assert(merged.targetCount == 1 && merged.targets[0].sourceMask == 7);
    assert(merged.targets[0].protocol == 2 && merged.targets[0].altitude == 1400);
    assert(merged.targets[0].aircraft == 1 && !strcmp(merged.targets[0].name, "Anna"));
    for (int mask = 0; mask < 8; ++mask) {
      merged = raw;
      merged.config.protocols = mask;
      mergeDisplayTargets(merged);
      assert(merged.targetCount == (mask ? 1 : 0));
      if (mask) assert(merged.targets[0].sourceMask == mask);
    }
    merged = raw;
    merged.config.protocols = 1;
    mergeDisplayTargets(merged);
    assert(merged.targetCount == 1 && merged.targets[0].protocol == 0 &&
           merged.targets[0].sourceMask == 1 && merged.targets[0].altitude == 1200);
    merged = raw;
    merged.config.protocols = 0;
    mergeDisplayTargets(merged);
    assert(merged.targetCount == 0);
    strcpy(raw.targets[0].id, "ABC123");
    strcpy(raw.targets[1].id, "DEF456");
    strcpy(raw.targets[2].id, "123456");
    strcpy(raw.targets[1].name, "Anna");
    merged = raw;
    mergeDisplayTargets(merged);
    assert(merged.targetCount == 3);  // Names or proximity are not identity proof.
    strcpy(raw.config.favorites[0].match, "FANET:ABC123,FLARM:DEF456,ADSL:123456");
    strcpy(raw.config.favorites[0].label, "Anna Berg");
    collectReceptionTargets(raw);
    assert(raw.status.aircraftCount == 1);
    merged = raw;
    mergeDisplayTargets(merged);
    assert(merged.targetCount == 1 && favoriteRank(merged.config, merged.targets[0]) == 0);
    assert(!strcmp(targetName(merged, 0), "Anna Berg"));
    merged.config.favoritesOnly = true;
    filterDisplayTargets(merged);
    assert(merged.targetCount == 1);
    merged = raw;
    merged.config.favorites[0] = Favorite();
    merged.config.favoritesOnly = true;
    mergeDisplayTargets(merged);
    filterDisplayTargets(merged);
    assert(merged.targetCount == 0);
    merged = raw;
    mergeDisplayTargets(merged);
    merged.config.targetTypes = 1;
    filterDisplayTargets(merged);
    assert(merged.targetCount == 1);
    merged.config.targetTypes = 4;
    merged.targets[0].airborne = false;
    filterDisplayTargets(merged);
    assert(merged.targetCount == 1 && isPedestrian(merged.targets[0]));
    merged.config.targetTypes = 2;
    filterDisplayTargets(merged);
    assert(merged.targetCount == 0);
    raw.targets[0].ageMs = raw.targets[1].ageMs = 180000;
    raw.targets[2].ageMs = 179999;
    merged = raw;
    mergeDisplayTargets(merged);
    assert(merged.targetCount == 1 && merged.targets[0].sourceMask == 4);
    raw.targets[2].ageMs = 180000;
    mergeDisplayTargets(raw);
    assert(raw.targetCount == 0);
    Snapshot linked;
    linked.targetCount = 3;
    strcpy(linked.targets[0].id, "000001");
    strcpy(linked.targets[1].id, "000002");
    strcpy(linked.targets[2].id, "FFFFFF");
    strcpy(linked.config.favorites[0].match, "FANET:000001,FLARM:FFFFFF");
    strcpy(linked.config.favorites[1].match, "FANET:000002,ADSL:FFFFFF");
    mergeDisplayTargets(linked);
    assert(linked.targetCount == 1);
    assert(!strcmp(linked.targets[0].identityId, "000001"));
    for (int mask = 0; mask < 16; ++mask) {
      Snapshot types;
      types.config.targetTypes = mask;
      types.targetCount = 4;
      types.targets[0].aircraft = 1;
      types.targets[1].aircraft = 5;
      types.targets[1].airborne = false;
      types.targets[2].airborne = false;
      types.targets[2].groundState = 1;
      types.targets[3].airborne = false;
      filterDisplayTargets(types);
      int expected = 0;
      for (int bit = 0; bit < 4; ++bit) expected += bool(mask & (1 << bit));
      assert(types.targetCount == expected);
    }
  }
  assert(!targetFresh(false, 0, 0));
  assert(targetFresh(true, 0, 179999));
  assert(!targetFresh(true, 0, 180000));
  assert(!targetFresh(true, 0, 180001));
  assert(targetFresh(true, 180001, 180001));
  const uint32_t lastBeforeWrap = UINT32_MAX-90000;
  assert(targetFresh(true, lastBeforeWrap, lastBeforeWrap+179999u));
  assert(!targetFresh(true, lastBeforeWrap, lastBeforeWrap+180000u));
  {
    TrailHistory history;
    Target target;
    strcpy(target.id, "ABCDEF");
    target.lat = 48;
    target.lon = 11;
    history.update(target, 0, 0);
    assert(target.trailCount == 1);
    history.update(target, 0, 5000);
    assert(target.trailCount == 1 && target.trail[0].ageMs == 5000);
    target.lat = 48.01;
    history.update(target, 180000, 180000);
    assert(target.trailCount == 2 && target.trail[0].ageMs == 180000);
    history.update(target, 180000, 180001);
    assert(target.trailCount == 1 && target.trail[0].ageMs == 1);
    strcpy(target.identityId, target.id);
    strcpy(target.id, "999999");
    target.protocol = 1;
    history.update(target, 180002, 180002);
    assert(target.trailCount == 2);
    target.airborne = false;
    history.update(target, 180003, 180003);
    assert(target.trailCount == 0);
    target.airborne = true;
    history.update(target, 180004, 180004);
    assert(target.trailCount == 1);
    history.clear();
    history.update(target, 180005, 180005);
    assert(target.trailCount == 1);
    for (uint32_t t = 190004; t < 600000; t += 1000) {
      target.lat += 0.00001;
      history.update(target, t, t);
      assert(target.trailCount <= TRAIL_POINTS);
      assert(target.trail[0].ageMs <= TRAIL_TTL_MS);
    }
    TrailHistory wrap;
    const uint32_t beforeWrap = UINT32_MAX-90000;
    wrap.update(target, beforeWrap, beforeWrap);
    const uint32_t afterWrap = beforeWrap+180000u;
    wrap.update(target, afterWrap, afterWrap);
    assert(target.trailCount == 2 && target.trail[0].ageMs == 180000);
    wrap.update(target, afterWrap, afterWrap+1);
    assert(target.trailCount == 1);
    TrailHistory longGap;
    longGap.update(target, 0, 0);
    longGap.update(target, 180001, 180001);
    assert(target.trailCount == 1);
    Point start(-10000, 282), end(10000, 282);
    assert(clipRadarSegment(start, end));
    assert(start.x == 85 && end.x == 365 && start.y == 282 && end.y == 282);
    start = Point(0, 0); end = Point(799, 0);
    assert(!clipRadarSegment(start, end));
  }
  Target walker;
  walker.aircraft = 1;
  assert(!isPedestrian(walker));
  walker.airborne = false;
  assert(isPedestrian(walker));
  walker.protocol = 1;
  assert(isPedestrian(walker));
  walker.aircraft = 4;
  assert(!isPedestrian(walker));
  walker.protocol = 0;
  walker.aircraft = 0;
  walker.groundState = 1;
  assert(isPedestrian(walker));
  walker.groundState = 2;
  assert(!isPedestrian(walker));
  walker.airborne = true;
  assert(!isPedestrian(walker));
  Snapshot s;
  s.stationValid = true;
  s.lat = 47;
  s.lon = 12;
  s.targetCount = 20;
  for (int i = 0; i < s.targetCount; ++i) {
    Target& t = s.targets[i];
    snprintf(t.id, sizeof(t.id), "%06X", static_cast<unsigned int>(i+1) & 0xFFFFFFu);
    snprintf(t.name, sizeof(t.name), "Pilot %d", i+1);
    t.lat = s.lat + (i-10) * 0.002;
    t.lon = s.lon + (i%5-2) * 0.003;
    t.protocol = i%3;
  }
  for (int i = 0; i < FAVORITES; ++i) {
    snprintf(s.config.favorites[i].match, sizeof(s.config.favorites[i].match),
             "%06X", 20-i);
  }
  strcpy(s.config.favorites[0].label, "Anna");
  assert(strcmp(targetName(s, 19), "Anna") == 0);
  assert(favoriteRank(s.config, s.targets[19]) == 0);
  assert(favoriteRank(s.config, s.targets[0]) == FAVORITES);
  std::set<int> seen;
  for (int page = 0; page < 2; ++page) {
    Layout l = makeLayout(s, page);
    assert(l.pinnedCount == 0 && l.pages == 2 && l.page == page);
    assert(l.visibleCount <= 10);
    for (int i = 0; i < l.visibleCount; ++i) seen.insert(l.visible[i]);
  }
  assert(seen.size() == 20);
  assert(makeLayout(s, 2).page == 0);

  strcpy(s.config.favorites[0].match, "FLARM:000014");
  assert(favoriteRank(s.config, s.targets[19]) == 0);
  s.targets[19].protocol = 0;
  assert(favoriteRank(s.config, s.targets[19]) == 0);
  strcpy(s.config.favorites[0].match, "pIlOt 20");
  assert(favoriteRank(s.config, s.targets[19]) == 0);
  strcpy(s.config.favorites[0].match, "does not exist");
  assert(favoriteRank(s.config, s.targets[19]) == FAVORITES);

  char text[40];
  asciiText(text, sizeof(text), "M\xc3\xbcller \xc3\x84nne");
  assert(strcmp(text, "Mueller Aenne") == 0);
  strcpy(s.targets[0].name, "Mueller");
  strcpy(s.config.favorites[0].match, "M\xc3\xbcller");
  assert(favoriteRank(s.config, s.targets[0]) == 0);
  asciiText(text, 4, "abcdef");
  assert(strcmp(text, "abc") == 0);
  assert(!validPosition(NAN, 1) && !validPosition(91, 0));
  assert(validPosition(0, 0));
  assert(std::fabs(distanceKm(0, 0, 1, 0) - 111.195f) < 0.1);
  assert(distanceKm(0, 179.99, 0, -179.99) < 3);

  s.targetCount = 1;
  s.targets[0].lat = s.lat + 0.01;
  s.targets[0].lon = s.lon;
  Layout near = makeLayout(s, 0);
  assert(near.points[0].y < 282 && near.points[0].x == 225);
  s.targets[0].lat = s.lat + 1;
  Layout far = makeLayout(s, 0, near.rangeKm);
  assert(far.rangeKm > near.rangeKm);
  s.targets[0].lat = s.lat + 0.01;
  assert(makeLayout(s, 0, far.rangeKm).rangeKm < far.rangeKm);
  assert(niceRange(2.1) == 5 && niceRange(5) == 5);

  s.targetCount = 20;
  Layout l = makeLayout(s, 0);
  int labels = 0;
  for (int i = 0; i < s.targetCount; ++i) {
    const RadarLabel& a = l.labels[i];
    if (!a.visible) continue;
    ++labels;
    assert(a.rect.x >= 10 && a.rect.y >= 144);
    assert(a.rect.x+a.rect.w <= 447 && a.rect.y+a.rect.h <= 440);
    for (int j = 0; j < s.targetCount; ++j) {
      if (j != i && l.labels[j].visible) assert(!overlaps(a.rect, l.labels[j].rect));
      Rect icon(l.points[j].x-13, l.points[j].y-15, 26, 31);
      assert(!overlaps(a.rect, icon));
    }
    for (const RangeLabel& range : l.ranges) assert(!overlaps(a.rect, range.rect));
  }
  assert(labels > 0);
  for (int i = 0; i < 20; ++i) {
    s.targets[i].lat = s.lat;
    s.targets[i].lon = s.lon;
  }
  l = makeLayout(s, 0);
  for (int i = 0; i < 20; ++i) {
    for (int j = i+1; j < 20; ++j) {
      if (l.labels[i].visible && l.labels[j].visible) {
        assert(!overlaps(l.labels[i].rect, l.labels[j].rect));
      }
    }
  }
  s.stationValid = false;
  l = makeLayout(s, 0);
  assert(l.visibleCount > 0);
  for (int i = 0; i < 20; ++i) assert(!l.labels[i].visible);
  s.targetCount = 0;
  l = makeLayout(s, 0);
  assert(l.visibleCount == 0 && l.pages == 1);
}
