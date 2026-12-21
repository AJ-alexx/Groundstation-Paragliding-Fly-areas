#include "display_render.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include <fstream>
#include <string>
#include <ctime>
#include "panel_text.h"

#include "panel_render.inc"
#include <Fonts/FlatSansBold12pt.h>

using Pixels = std::array<uint8_t, 48000>;

static Pixels image(const flat::Snapshot& snapshot, flat::DisplayBackgroundState* state = nullptr) {
  Pixels pixels;
  present(pixels.data(), snapshot, state);
  return pixels;
}

static void checkRefreshSignature() {
  flat::Snapshot frame;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  strcpy(frame.updated, "12:00:00");
  const Pixels first = image(frame);
  const uint64_t signature = flat::displayFrameSignature(first.data(), frame);
  strcpy(frame.updated, "12:01:10");
  const Pixels clockOnly = image(frame);
  assert(first != clockOnly);
  assert(signature == flat::displayFrameSignature(clockOnly.data(), frame));
  strcpy(frame.station, "Changed");
  const Pixels station = image(frame);
  assert(signature != flat::displayFrameSignature(station.data(), frame));
  frame.manualPage = 0;
  frame.targetCount = 1;
  strcpy(frame.targets[0].id, "ABCDEF");
  const Pixels fresh = image(frame);
  frame.targets[0].ageMs = 10000;
  const Pixels older = image(frame);
  assert(flat::displayFrameSignature(fresh.data(), frame) !=
         flat::displayFrameSignature(older.data(), frame));
  frame.manualPage = 1;
  const Pixels one = image(frame);
  frame.targetCount = 2;
  const Pixels two = image(frame);
  assert(flat::displayFrameSignature(one.data(), frame) !=
         flat::displayFrameSignature(two.data(), frame));
}

static bool sameArea(const Pixels& a, const Pixels& b, int x, int y, int width, int height) {
  for (int row = y; row < y+height; ++row)
    for (int column = x; column < x+width; ++column) {
      const auto mask = 0x80 >> (column%8);
      if ((a[row*100+column/8] & mask) != (b[row*100+column/8] & mask)) return false;
    }
  return true;
}

static void checkBackground(flat::Snapshot snapshot);

static bool shows(const Pixels& pixels, int x, int y, int scale, const char* cp437) {
  Pixels expected;
  PanelCanvas panel(expected.data());
  panel.fillScreen(0xFFFF);
  panel.cp437(true);
  panel.setTextColor(0x0000);
  panel.setTextSize(scale);
  panel.setCursor(x, y);
  panel.print(cp437);
  return sameArea(pixels, expected, x, y, int(strlen(cp437))*6*scale, 8*scale);
}

static bool showsCentredTitle(const Pixels& pixels, int cx, int baseline, const char* text) {
  Pixels expected;
  PanelCanvas panel(expected.data());
  panel.fillScreen(0xFFFF);
  panel.setFont(&FlatSansBold12pt);
  panel.setTextColor(0x0000);
  int16_t left, top;
  uint16_t width, height;
  panel.getTextBounds(text, 0, 0, &left, &top, &width, &height);
  panel.setCursor(cx-int(width)/2-left, baseline);
  panel.print(text);
  return sameArea(pixels, expected, cx-int(width)/2, baseline+top, width, height);
}

static void checkReceptionHeaders() {
  flat::Snapshot frame;
  frame.config.widgets.slots[0].station = 47800;
  frame.config.widgets.clock = true;
  frame.config.ogn[0].enabled = true;
  strcpy(frame.config.ogn[0].callsign, "FLRABC123");
  strcpy(frame.config.favorites[0].match, "FLARM:ABC123");
  strcpy(frame.config.favorites[0].label, "Alex");
  frame.now = 1800000000;
  frame.ogn[0].available = true;
  frame.ogn[0].timestamp = frame.now;
  // The radar and OGN pages lead the manual order only while their source
  // receives, so the same page is looked up again after each change.
  const auto select = [&frame](flat::DisplayPageKind kind) {
    frame.manualPage = 0;
    const int pages = flat::displayPage(frame).pages;
    for (int i = 0; i < pages; ++i) {
      frame.manualPage = i;
      if (flat::displayPage(frame).kind == kind) return;
    }
    assert(false);
  };
  for (const auto kind : {flat::DisplayPageKind::Widgets, flat::DisplayPageKind::Forecast,
                          flat::DisplayPageKind::Clouds, flat::DisplayPageKind::Clock}) {
    frame.ognCount = frame.targetCount = 0;
    select(kind);
    const Pixels empty = image(frame);
    frame.ognCount = 1;
    select(kind);
    const Pixels ogn = image(frame);
    assert(!sameArea(empty, ogn, 0, 0, 800, 54));
    strcpy(frame.config.favorites[0].label, "Ben");
    const Pixels renamed = image(frame);
    assert(!sameArea(ogn, renamed, 0, 0, 800, 54));
    strcpy(frame.config.favorites[0].label, "Alex");
    frame.targetCount = 2;
    select(kind);
    const Pixels both = image(frame);
    assert(!sameArea(ogn, both, 0, 0, 800, 54));
    frame.targetCount = 3;
    assert(!sameArea(both, image(frame), 0, 0, 800, 54));
    if (flat::displayPage(frame).kind != flat::DisplayPageKind::Status)
      checkBackground(frame);
    if (flat::displayPage(frame).kind == flat::DisplayPageKind::Widgets)
      assert(sameArea(empty, both, 0, 54, 800, 410));
    if (flat::displayPage(frame).kind == flat::DisplayPageKind::Clock) {
      // The notes stand above the dial; clock, digital time and date are untouched.
      assert(sameArea(empty, both, 0, 30, 800, 450));
    }
  }
  frame.manualPage = 0;
  frame.targetCount = 1;
  frame.ognCount = 0;
  const Pixels radar = image(frame);
  frame.ognCount = 1;
  assert(sameArea(radar, image(frame), 0, 0, 800, 54));
  frame.manualPage = 1;
  assert(flat::displayPage(frame).kind == flat::DisplayPageKind::Ogn);
  const Pixels ognPage = image(frame);
  strcpy(frame.config.favorites[0].label, "Ben");
  assert(sameArea(ognPage, image(frame), 0, 0, 800, 54));
  frame.targetCount = 2;
  assert(!sameArea(ognPage, image(frame), 0, 0, 800, 54));
  frame.notice.visible = true;
  strcpy(frame.notice.text, "Testnachricht");
  frame.targetCount = frame.ognCount = 0;
  const Pixels notice = image(frame);
  frame.targetCount = frame.ognCount = 1;
  const Pixels receivedNotice = image(frame);
  assert(!sameArea(notice, receivedNotice, 0, 0, 300, 30));
  assert(sameArea(notice, receivedNotice, 0, 61, 800, 419));
  checkBackground(frame);
}

static void checkBackground(flat::Snapshot snapshot) {
  snapshot.config.background = flat::DisplayBackground::White;
  const Pixels light = image(snapshot);
  snapshot.config.background = flat::DisplayBackground::Black;
  const Pixels dark = image(snapshot);
  for (size_t i = 0; i < light.size(); ++i)
    assert(light[i] == static_cast<uint8_t>(~dark[i]));
  assert(image(snapshot) == dark);
}

static void checkPageBackground() {
  flat::Snapshot snapshot;
  snapshot.config.background = flat::DisplayBackground::Alternating;
  flat::DisplayBackgroundState state;
  const uint32_t times[] = {0, 10000, 20000, 30000, 40000, 60000, 90000, 120000,
                           179999, 180000, 190000, 359999, 360000};
  const bool dark[] = {false, false, false, false, false, false, false, false,
                       false, true, true, true, false};
  for (size_t i = 0; i < sizeof(times)/sizeof(times[0]); ++i) {
    snapshot.elapsedMs = times[i];
    flat::Snapshot white = snapshot;
    white.config.background = flat::DisplayBackground::White;
    const Pixels light = image(white);
    const Pixels actual = image(snapshot, &state);
    for (size_t pixel = 0; pixel < actual.size(); ++pixel)
      assert(actual[pixel] == (dark[i] ? static_cast<uint8_t>(~light[pixel]) : light[pixel]));
  }
  snapshot.notice.visible = true;
  snapshot.notice.revision = 1;
  snapshot.elapsedMs = 370000;
  const auto notification = flat::displayPageKey(snapshot, flat::Layout());
  assert(!state.choose(snapshot.config.background, notification, snapshot.elapsedMs));
  state.presented(snapshot.config.background, notification, false, false, snapshot.elapsedMs);
  snapshot.elapsedMs += 10000;
  assert(!state.choose(snapshot.config.background, notification, snapshot.elapsedMs));
  snapshot.elapsedMs = 540000;
  assert(state.choose(snapshot.config.background, notification, snapshot.elapsedMs));
  assert(!state.dark && state.pendingPageChange);
  state.presented(snapshot.config.background, notification, true, true, snapshot.elapsedMs);
  snapshot.notice.revision = 2;
  assert(state.choose(snapshot.config.background, flat::displayPageKey(snapshot, flat::Layout()),
                      snapshot.elapsedMs));
  assert(!state.choose(flat::DisplayBackground::White, notification, snapshot.elapsedMs));
  assert(state.choose(flat::DisplayBackground::Black, notification, snapshot.elapsedMs));
  state.presented(flat::DisplayBackground::Black, notification, true, true, snapshot.elapsedMs);
  assert(!state.choose(flat::DisplayBackground::Alternating, notification, snapshot.elapsedMs));
  state.presented(flat::DisplayBackground::White, notification, false, true, 0);
  assert(!state.staticRefreshDue(180000));
  assert(!state.staticRefreshDue(86399999));
  assert(state.staticRefreshDue(86400000));
  state.presented(flat::DisplayBackground::White, notification, false, true, UINT32_MAX-1000);
  assert(!state.fullRefreshDue(178998));
  assert(state.fullRefreshDue(178999));
  flat::Snapshot radar;
  radar.targetCount = 1;
  radar.elapsedMs = 30000;  // the radar page follows the group image
  assert(flat::displayPage(radar).kind == flat::DisplayPageKind::Radar);
  flat::Layout layout;
  const auto first = flat::displayPageKey(radar, layout);
  radar.sequence = 1;
  assert(first == flat::displayPageKey(radar, layout));
  layout.page = 1;
  assert(first != flat::displayPageKey(radar, layout));
}

static void writeExamples(flat::Snapshot snapshot, const std::string& directory) {
  strcpy(snapshot.station, "BEISPIEL");
  strcpy(snapshot.updated, "BEISPIEL");
  std::tm stamp = {};
  stamp.tm_year = 126;
  stamp.tm_mon = 11;
  stamp.tm_mday = 5;
  stamp.tm_hour = 6;
  snapshot.forecast.fetchedAt = timegm(&stamp);
  snapshot.now = snapshot.forecast.fetchedAt;
  const char* names[] = {"bedienung-wetterbericht-tag", "bedienung-wetterbericht",
                        "bedienung-wolken"};
  for (int i = 0; i < 3; ++i) {
    snapshot.config.widgets.forecastView = i ? flat::ForecastView::Periods : flat::ForecastView::Daily;
    snapshot.elapsedMs = i < 2 ? 60000 : 90000;
    const Pixels pixels = image(snapshot);
    std::ofstream output(directory+"/"+names[i]+".pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : pixels) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
}

// Dark pixels in a rectangle of a white-background frame.
static int ink(const Pixels& pixels, int x, int y, int width, int height) {
  int count = 0;
  for (int row = y; row < y+height; ++row)
    for (int column = x; column < x+width; ++column)
      count += !(pixels[row*100+column/8] & (0x80 >> (column%8)));
  return count;
}

// Marking hours as past only adds ink: nothing that was drawn disappears.
static bool keepsInk(const Pixels& plain, const Pixels& marked) {
  for (size_t i = 0; i < plain.size(); ++i)
    if (marked[i] & ~plain[i]) return false;
  return true;
}
static bool hatched(const Pixels& plain, const Pixels& marked, int x, int y, int width,
                    int height) {
  return ink(marked, x, y, width, height) >= ink(plain, x, y, width, height) + height/2;
}

#include <Fonts/FlatSansBold18pt.h>
#include <Fonts/FlatSansBold24pt.h>
#include "reception_quiet_image.inc"
#include "reception_active_image.inc"
#include "weather_stations_intro_image.inc"
#include "weather_intro_image.inc"
#include "launch_sites_intro_image.inc"
#include "launch_sites_nomatch_image.inc"
#include "dhv_xc_intro_image.inc"
#include "compass_intro_image.inc"

// Every group image carries its group's name and state along the bottom.
static void checkSitesIntroList(const char* examples) {
  static flat::SitesView sites;
  strcpy(sites.days[0].date, "2024-05-01");
  for (auto& row : sites.today.rows) {
    row.utcOffset = 0;
    row.cells[0].flags = flat::SITE_CELL_FLYABLE;
  }
  Pixels photo;
  memcpy(photo.data(), kLaunchSitesIntroImage, photo.size());
  Pixels empty = photo;
  PanelCanvas emptyPanel(empty.data());
  flat::renderSitesIntroList(emptyPanel, sites, 1714550400);
  assert(empty == photo);

  sites.today.count = 3;
  strcpy(sites.today.rows[0].name, "Brauneck");
  strcpy(sites.today.rows[1].name, "Wallberg");
  strcpy(sites.today.rows[2].name, "Hochries");
  const uint64_t initial = flat::sitesIntroListSignature(sites, 1714550400);
  Pixels few = photo;
  PanelCanvas fewPanel(few.data());
  flat::renderSitesIntroList(fewPanel, sites, 1714550400);
  flat::renderGroupLabel(fewPanel, flat::GROUP_SITES, false);
  assert(shows(few, 522, 79, 2, "Brauneck"));
  assert(shows(few, 522, 102, 2, "Wallberg"));
  assert(shows(few, 522, 125, 2, "Hochries"));
  assert(sameArea(few, photo, 0, 0, 512, flat::GROUP_LABEL_TOP-2));
  sites.today.rows[1].cells[0].flags = 0;
  assert(flat::sitesIntroListSignature(sites, 1714550400) != initial);
  Pixels filtered = photo;
  PanelCanvas filteredPanel(filtered.data());
  flat::renderSitesIntroList(filteredPanel, sites, 1714550400);
  assert(shows(filtered, 522, 79, 2, "Brauneck"));
  assert(shows(filtered, 522, 102, 2, "Hochries"));
  sites.today.rows[1].cells[0].flags = flat::SITE_CELL_FLYABLE;
  strcpy(sites.today.rows[1].name, "Blomberg");
  assert(flat::sitesIntroListSignature(sites, 1714550400) != initial);
  strcpy(sites.today.rows[1].name, "Wallberg");
  assert(flat::sitesIntroListSignature(sites, 1714550400) == initial);

  sites.today.count = 15;
  for (int i = 0; i < sites.today.count; ++i)
    snprintf(sites.today.rows[i].name, sizeof(sites.today.rows[i].name), "Gelaende %02d", i+1);
  Pixels two = photo;
  PanelCanvas twoPanel(two.data());
  flat::renderSitesIntroList(twoPanel, sites, 1714550400);
  assert(shows(two, 440, 79, 1, "Gelaende 01"));
  assert(shows(two, 609, 79, 1, "Gelaende 09"));
  assert(shows(two, 609, 151, 1, "Gelaende 15"));

  sites.today.count = 53;
  for (int i = 0; i < sites.today.count; ++i)
    snprintf(sites.today.rows[i].name, sizeof(sites.today.rows[i].name), "Gelaende %02d", i+1);
  Pixels many = photo;
  PanelCanvas manyPanel(many.data());
  flat::renderSitesIntroList(manyPanel, sites, 1714550400);
  flat::renderGroupLabel(manyPanel, flat::GROUP_SITES, true);
  assert(shows(many, 440, 79, 1, "Gelaende 01"));
  assert(shows(many, 440, 379, 1, "Gelaende 26"));
  assert(shows(many, 609, 79, 1, "Gelaende 27"));
  assert(shows(many, 609, 379, 1, "+ 2 weitere"));
  assert(sameArea(many, photo, 0, 0, 430, flat::GROUP_LABEL_TOP-2));
  if (examples) {
    const struct Example { const char* name; const Pixels* pixels; } images[] = {
        {"gruppenbild-fluggebiete-wenig.pbm", &few},
        {"gruppenbild-fluggebiete-viele.pbm", &many}};
    for (const Example& entry : images) {
      std::ofstream output(std::string(examples)+"/"+entry.name, std::ios::binary);
      output << "P4\n800 480\n";
      for (uint8_t pixel : *entry.pixels) output.put(char(~pixel));
    }
  }
}

static void checkGroupLabels(const char* examples) {
  struct Group { uint8_t bit; const char* latin1; const uint8_t* photo; const char* file; };
  const Group groups[] = {
      {flat::GROUP_RECEPTION, "Empfang", kReceptionQuietImage, "empfang"},
      {flat::GROUP_STATIONS, "Wetterstationen", kWeatherStationsIntroImage, "wetterstationen"},
      {flat::GROUP_WEATHER, "Wetterbericht", kWeatherIntroImage, "wetterbericht"},
      {flat::GROUP_SITES, "Fluggel\xe4nde", kLaunchSitesIntroImage, "fluggelaende"},
      {flat::GROUP_COMPASS, "Kompass Fluggebiete", kCompassIntroImage, "kompass"},
      {flat::GROUP_DHV, "DHV-XC", kDhvXcIntroImage, "dhv-xc"}};
  const int top = flat::GROUP_LABEL_TOP, height = 480-top;
  Pixels firstOpen, firstClosed;
  for (const Group& group : groups) {
    Pixels photo;
    memcpy(photo.data(), group.photo, photo.size());
    Pixels open = photo, closed = photo;
    PanelCanvas openPanel(open.data()), closedPanel(closed.data());
    flat::renderGroupLabel(openPanel, group.bit, false);
    flat::renderGroupLabel(closedPanel, group.bit, true);
    // The photo above the bar is untouched.
    assert(sameArea(open, photo, 0, 0, 800, top-2) && sameArea(closed, photo, 0, 0, 800, top-2));
    // The name stands exactly as the large title font writes it, on clean paper.
    Pixels expected;
    PanelCanvas panel(expected.data());
    panel.fillScreen(0xFFFF);
    panel.setFont(&FlatSansBold24pt);
    panel.setTextColor(0x0000);
    panel.setCursor(18, 466);
    panel.print(group.latin1);
    assert(ink(expected, 0, top+3, 500, height-3) > 1500);  // large enough to read
    assert(sameArea(open, expected, 0, top+3, 500, height-3));
    // Closed: the same bar inverted, so the state is visible at a glance.
    const int area = 800*(height-3);
    assert(ink(open, 0, top+3, 800, height-3) < area/4);
    assert(ink(closed, 0, top+3, 800, height-3) > area*3/4);
    assert(ink(open, 0, top+3, 500, height-3)+ink(closed, 0, top+3, 500, height-3) ==
           500*(height-3));
    // State and hint on the right are the same for every group.
    assert(ink(open, 500, top+3, 300, height-3) > 600);
    if (group.bit == flat::GROUP_RECEPTION) { firstOpen = open; firstClosed = closed; }
    assert(sameArea(open, firstOpen, 500, top, 300, height));
    assert(sameArea(closed, firstClosed, 500, top, 300, height));
    assert(group.bit == flat::GROUP_RECEPTION || !sameArea(open, firstOpen, 0, top, 500, height));
    if (examples) {
      for (const bool shut : {false, true}) {
        std::ofstream output(std::string(examples)+"/gruppenbild-"+group.file+
                             (shut ? "-geschlossen.pbm" : ".pbm"), std::ios::binary);
        output << "P4\n800 480\n";
        for (uint8_t pixel : shut ? closed : open) output.put(char(~pixel));
      }
    }
  }
  // Reception image: the picture follows the reception (antenna alone or
  // antenna with pilot), the caption only the state the user chose.
  {
    const int top = flat::GROUP_LABEL_TOP;
    assert(memcmp(kReceptionQuietImage, kReceptionActiveImage, 48000));
    Pixels shown[2][2];  // [reception][closed]
    for (int reception = 0; reception < 2; ++reception) {
      for (int closed = 0; closed < 2; ++closed) {
        Pixels& pixels = shown[reception][closed];
        memcpy(pixels.data(), reception ? kReceptionActiveImage : kReceptionQuietImage, 48000);
        PanelCanvas panel(pixels.data());
        flat::renderGroupLabel(panel, flat::GROUP_RECEPTION, closed);
      }
    }
    for (int closed = 0; closed < 2; ++closed) {
      // Same caption with and without reception; different picture.
      assert(sameArea(shown[0][closed], shown[1][closed], 0, top-2, 800, 482-top));
      assert(!sameArea(shown[0][closed], shown[1][closed], 0, 0, 800, top-2));
    }
    for (int reception = 0; reception < 2; ++reception) {
      // Same picture open and closed; different caption.
      assert(sameArea(shown[reception][0], shown[reception][1], 0, 0, 800, top-2));
      assert(!sameArea(shown[reception][0], shown[reception][1], 0, top, 800, 480-top));
    }
    assert(shown[0][0] == firstOpen && shown[0][1] == firstClosed);
    // The open caption reads "Gruppe offen".
    Pixels expected;
    PanelCanvas panel(expected.data());
    panel.fillScreen(0xFFFF);
    panel.setFont(&FlatSansBold12pt);
    panel.setTextColor(0x0000);
    int16_t left, y;
    uint16_t width, height;
    panel.getTextBounds("Gruppe offen", 0, 0, &left, &y, &width, &height);
    panel.setCursor(782-int(width)-left, 447);
    panel.print("Gruppe offen");
    // Compared above the baseline; the hint line follows closely below.
    assert(ink(expected, 500, 447+y, 300, -y) > 300);
    assert(sameArea(shown[1][0], expected, 500, 447+y, 300, -y));
    if (examples) {
      std::ofstream output(std::string(examples)+"/gruppenbild-empfang-aktiv.pbm", std::ios::binary);
      output << "P4\n800 480\n";
      for (uint8_t pixel : shown[1][0]) output.put(char(~pixel));
      std::ofstream shut(std::string(examples)+"/gruppenbild-empfang-aktiv-geschlossen.pbm",
                         std::ios::binary);
      shut << "P4\n800 480\n";
      for (uint8_t pixel : shown[1][1]) shut.put(char(~pixel));
    }
  }
  // "offen" and "geschlossen" differ, also apart from the inversion.
  Pixels inverted = firstClosed;
  for (uint8_t& byte : inverted) byte = ~byte;
  assert(!sameArea(firstOpen, inverted, 500, top+3, 300, height-3));
}

// Invented fixture flights; nothing here is a DHV-XC value.
// The reception notes stand in one row at the top left of every page that
// is not itself a radar or OGN page, the group images included.
static void checkReceptionRowEverywhere(const char* examples) {
  flat::Snapshot frame;
  strcpy(frame.station, "BEISPIEL");
  strcpy(frame.updated, "BEISPIEL");
  frame.now = 1800000000;
  frame.config.widgets.slots[0].station = 47800;
  frame.config.widgets.clock = true;
  frame.config.ogn[0].enabled = frame.config.ogn[1].enabled = true;
  strcpy(frame.config.ogn[0].callsign, "FLRABC123");
  strcpy(frame.config.ogn[1].callsign, "FLRABC124");
  strcpy(frame.config.favorites[0].match, "FLARM:ABC123");
  strcpy(frame.config.favorites[0].label, "Alex");
  strcpy(frame.config.favorites[1].match, "FLARM:ABC124");
  strcpy(frame.config.favorites[1].label, "Ben");
  frame.sites.enabled = frame.sites.stationValid = frame.sites.limitsConfigured = true;
  frame.sites.minWind = 8; frame.sites.maxWind = 25; frame.sites.maxGust = 35;
  strcpy(frame.sites.days[0].date, "2026-12-13");
  strcpy(frame.sites.days[1].date, "2026-12-14");
  strcpy(frame.sites.days[2].date, "2026-12-15");
  for (flat::SitePlan* plan : {&frame.sites.today, &frame.sites.ahead}) {
    plan->count = 1;
    strcpy(plan->rows[0].name, "Kammweg");
    plan->rows[0].directions = 0x0700;
  }
  frame.sites.today.rows[0].hourly = 0;
  frame.sites.hourlyCount = 1;
  strcpy(frame.sites.hourly[0].forecast.date, "2026-12-13");
  frame.sites.hourly[0].elevationM = 400;
  frame.sites.listCount = 1;
  strcpy(frame.sites.list[0].name, "Kammweg");
  frame.sites.list[0].directions = 0x0700;
  frame.dhv.pages[0] = 1;
  const auto receive = [&](int radar, int ogn) {
    frame.targetCount = radar;
    for (int i = 0; i < radar; ++i) {
      strcpy(frame.targets[i].id, "ABCDE0");
      frame.targets[i].id[5] = char('0'+i);
    }
    frame.ognCount = ogn;
    for (int i = 0; i < ogn; ++i) {
      frame.ogn[i].available = true;
      frame.ogn[i].timestamp = frame.now;
      frame.ognOrder[i] = i;
    }
  };
  // What the row looks like on white paper, as every white page draws it.
  const auto expectedRow = [](int x, int y, int radar, const char* names) {
    Pixels expected;
    PanelCanvas panel(expected.data());
    panel.fillScreen(0xFFFF);
    panel.cp437(true);
    int at = x;
    const auto badge = [&](const char* source, const char* value) {
      const int width = int(strlen(source))*12+10;
      panel.fillRoundRect(at, y, width, 20, 3, 0x0000);
      panel.setTextSize(2); panel.setTextColor(0xFFFF); panel.setCursor(at+5, y+2); panel.print(source);
      panel.setTextSize(1); panel.setTextColor(0x0000); panel.setCursor(at+width+8, y+6); panel.print(value);
      at += width+8+int(strlen(value))*6+14;
    };
    char count[24];
    snprintf(count, sizeof(count), "%d Piloten", radar);
    if (radar) badge("RADAR", count);
    if (names[0]) badge("OGN", names);
    return std::make_pair(expected, at-14-x);
  };
  int seen = 0;
  bool kinds[32] = {};
  receive(0, 0);
  frame.manualPage = 0;
  const int pages = flat::displayPage(frame).pages;
  for (int index = 0; index < pages; ++index) {
    receive(0, 0);
    frame.manualPage = index;
    const auto page = flat::displayPage(frame);
    const flat::DisplayPageKind kind = page.kind;
    if (flat::displayGroup(kind)) continue;  // images are composed in the panel task, below
    kinds[int(kind)] = true;
    const flat::SitesPagePosition position = kind == flat::DisplayPageKind::Sites ?
        flat::sitesPagePosition(frame.sites, page.sites) : flat::SitesPagePosition();
    const Pixels quiet = image(frame);
    // The same page with reception: radar and OGN pages lead the manual
    // order then, so the page is looked up again.
    receive(3, 2);
    bool found = false;
    for (int i = 0, count = (frame.manualPage = 0, flat::displayPage(frame).pages); i < count; ++i) {
      frame.manualPage = i;
      const auto candidate = flat::displayPage(frame);
      if (candidate.kind == kind && candidate.sites == page.sites && candidate.dhv == page.dhv &&
          candidate.forecastView == page.forecastView) { found = true; break; }
    }
    assert(found);
    const Pixels both = image(frame);
    const bool banner = kind != flat::DisplayPageKind::Sites && kind != flat::DisplayPageKind::Clock;
    const int x = banner ? 16 : 12, y = banner ? 5 : 3;
    const auto expected = expectedRow(x, y, 3, "Alex, Ben");
    assert(expected.second > 200 && x+expected.second < 500);
    if (banner) {
      // White on the black banner: the row inverted, at the very top left.
      Pixels inverted = both;
      for (auto& byte : inverted) byte = uint8_t(~byte);
      assert(sameArea(inverted, expected.first, x, y, expected.second, 20));
      // The heading stands below the row, the station and state lines right
      // of it stay where they are without reception.
      assert(ink(inverted, 16, 32, 480, 16) > 150);
      // (the page number in the first line differs: reception adds pages)
      assert(sameArea(both, quiet, 520, 26, 280, 28) && ink(inverted, 520, 8, 280, 14) > 100);
    } else {
      assert(sameArea(both, expected.first, x, y, expected.second, 20));
      // Nothing else of the page is covered: the right-hand block and
      // everything below the header are unchanged.
      assert(sameArea(both, quiet, 0, 46, 800, 434));
      if (kind == flat::DisplayPageKind::Sites) {
        assert(sameArea(both, quiet, 520, 15, 280, 31) && ink(both, 600, 3, 190, 10) > 60);
        assert(ink(both, 12, 25, 480, 16) > 150);  // heading below the row
      }
    }
    // One source alone starts at the same place.
    receive(0, 2);
    for (int i = 0, count = (frame.manualPage = 0, flat::displayPage(frame).pages); i < count; ++i) {
      frame.manualPage = i;
      const auto candidate = flat::displayPage(frame);
      if (candidate.kind == kind && candidate.sites == page.sites && candidate.dhv == page.dhv &&
          candidate.forecastView == page.forecastView) break;
    }
    Pixels ognOnly = image(frame);
    if (banner) for (auto& byte : ognOnly) byte = uint8_t(~byte);
    const auto ognExpected = expectedRow(x, y, 0, "Alex, Ben");
    assert(sameArea(ognOnly, ognExpected.first, x, y, ognExpected.second, 20));
    ++seen;
    if (examples) {
      const char* name = kind == flat::DisplayPageKind::Widgets ? "wetterstation" :
          kind == flat::DisplayPageKind::Forecast ? "wetterbericht" :
          kind == flat::DisplayPageKind::Clouds ? "wolken" :
          kind == flat::DisplayPageKind::Rose ? "windrose" :
          kind == flat::DisplayPageKind::SiteList ? "gelaendeliste" :
          kind == flat::DisplayPageKind::Dhv ? "dhv-xc" :
          kind == flat::DisplayPageKind::Clock ? "uhr" :
          position.kind == flat::SitesPageKind::Today ? "heute" :
          position.kind == flat::SitesPageKind::Ahead ? "vorausschau" : "diagramm";
      std::ofstream output(std::string(examples)+"/empfang-"+name+".pbm", std::ios::binary);
      output << "P4\n800 480\n";
      for (uint8_t byte : both) output.put(static_cast<char>(~byte));
      assert(output.good());
    }
  }
  // Every page kind of the rotation was looked at.
  for (const auto kind : {flat::DisplayPageKind::Widgets, flat::DisplayPageKind::Forecast,
                          flat::DisplayPageKind::Clouds, flat::DisplayPageKind::Sites,
                          flat::DisplayPageKind::Rose, flat::DisplayPageKind::SiteList,
                          flat::DisplayPageKind::Dhv, flat::DisplayPageKind::Clock})
    assert(kinds[int(kind)]);
  assert(seen >= 10);  // three launch-site pages among them

  // The station overview and a message carry the row too.
  receive(3, 2);
  frame.manualPage = -1;
  frame.statusPage = true;
  Pixels overview = image(frame);
  for (auto& byte : overview) byte = uint8_t(~byte);
  const auto expected = expectedRow(16, 5, 3, "Alex, Ben");
  assert(sameArea(overview, expected.first, 16, 5, expected.second, 20));
  frame.statusPage = false;
  frame.notice.visible = true;
  strcpy(frame.notice.text, "Testnachricht");
  const Pixels notice = image(frame);
  const auto noticeRow = expectedRow(12, 3, 3, "Alex, Ben");
  assert(sameArea(notice, noticeRow.first, 12, 3, noticeRow.second, 20));
  receive(0, 0);
  const Pixels plain = image(frame);
  assert(sameArea(notice, plain, 0, 61, 800, 419));  // the message itself is untouched
  assert(ink(notice, 24, 28, 200, 30) > 400);        // its title below the row
  frame.notice.visible = false;

  // Group images: the same row on a white plate at the top left; the photo
  // around it, the caption bar and a hint keep their place.
  const struct { uint8_t group; const uint8_t* photo; const char* name; } images[] = {
      {flat::GROUP_RECEPTION, kReceptionActiveImage, "empfang"},
      {flat::GROUP_STATIONS, kWeatherStationsIntroImage, "wetterstationen"},
      {flat::GROUP_WEATHER, kWeatherIntroImage, "wetterbericht"},
      {flat::GROUP_SITES, kLaunchSitesNoMatchImage, "fluggelaende"},
      {flat::GROUP_COMPASS, kCompassIntroImage, "kompass"},
      {flat::GROUP_DHV, kDhvXcIntroImage, "dhv-xc"}};
  flat::ReceptionHeader header;
  header.radarCount = 3;
  strcpy(header.ognNames, "Alex, Ben");
  const auto plateRow = expectedRow(12, 6, 3, "Alex, Ben");
  for (const auto& entry : images) {
    for (const bool closed : {false, true}) {
      Pixels photo;
      memcpy(photo.data(), entry.photo, photo.size());
      Pixels without = photo, with = photo, quiet = photo;
      PanelCanvas a(without.data()), b(with.data()), c(quiet.data());
      const char* note = entry.group == flat::GROUP_SITES ? "Keine Prognosedaten" : nullptr;
      flat::renderGroupLabel(a, entry.group, closed, note);
      flat::renderGroupLabel(b, entry.group, closed, note, &header);
      const flat::ReceptionHeader none;
      flat::renderGroupLabel(c, entry.group, closed, note, &none);
      assert(quiet == without);  // no reception: the image as before
      assert(sameArea(with, plateRow.first, 12, 6, plateRow.second, 20));
      // Only the plate differs: everything right of and below it is the same.
      const int plate = 12+plateRow.second+11;
      assert(sameArea(with, without, plate, 0, 800-plate, 480));
      assert(sameArea(with, without, 0, 32, 800, 448));
      if (examples && !closed) {
        std::ofstream output(std::string(examples)+"/empfang-gruppenbild-"+entry.name+".pbm",
                             std::ios::binary);
        output << "P4\n800 480\n";
        for (uint8_t byte : with) output.put(static_cast<char>(~byte));
        assert(output.good());
      }
    }
  }
  // Many favourites: the names are cut, the row stays one line on the plate.
  strcpy(header.ognNames, "Alexander, Benjamin, Charlotte, Dominik, Elisabeth, Friedrich, Gabriele, "
                          "Heinrich, Isabella, Johannes, Katharina, Leonhard, Magdalena");
  Pixels photo, wide;
  memcpy(photo.data(), kWeatherIntroImage, photo.size());
  wide = photo;
  PanelCanvas panel(wide.data());
  flat::renderGroupLabel(panel, flat::GROUP_WEATHER, false, nullptr, &header);
  assert(sameArea(wide, photo, 0, 32, 800, 388) && !sameArea(wide, photo, 0, 0, 800, 32));
}

// The hint on the launch-sites image and the page shown when every group and
// the clock are switched off.
static void checkGroupNoteAndIdleCloud(const char* examples) {
  const int top = flat::GROUP_LABEL_TOP;
  for (const bool closed : {false, true}) {
    Pixels photo;
    memcpy(photo.data(), kLaunchSitesNoMatchImage, photo.size());
    Pixels plain = photo, noted = photo;
    PanelCanvas plainPanel(plain.data()), notedPanel(noted.data());
    flat::renderGroupLabel(plainPanel, flat::GROUP_SITES, closed);
    flat::renderGroupLabel(notedPanel, flat::GROUP_SITES, closed, "Keine Prognosedaten");
    // The bar with name and open/closed state is the same; the hint stands
    // on its own white plate above it and leaves the rest of the photo alone.
    assert(sameArea(plain, noted, 0, top-2, 800, 480-top+2));
    assert(!sameArea(plain, noted, 12, top-50, 330, 42));
    assert(sameArea(noted, photo, 0, 0, 800, top-52) && sameArea(noted, photo, 400, 0, 400, top-2));
    Pixels expected;
    PanelCanvas panel(expected.data());
    panel.fillScreen(0xFFFF);
    panel.setFont(&FlatSansBold18pt);
    panel.setTextColor(0x0000);
    panel.setCursor(26, top-19);
    panel.print("Keine Prognosedaten");
    assert(ink(expected, 20, top-46, 320, 34) > 1200);
    assert(sameArea(noted, expected, 20, top-46, 320, 34));
    if (examples && !closed) {
      std::ofstream output(std::string(examples)+"/gruppenbild-fluggelaende-keine-daten.pbm",
                           std::ios::binary);
      output << "P4\n800 480\n";
      for (uint8_t byte : noted) output.put(static_cast<char>(~byte));
      assert(output.good());
    }
  }

  flat::Snapshot frame;
  strcpy(frame.station, "BEISPIEL");
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages = flat::HIDE_CLOUDS;
  frame.enabledGroups = 0;
  frame.targetCount = 1;  // reception changes nothing
  const Pixels cloud = image(frame);
  // One plain outline in the middle of an otherwise empty page: no header,
  // no text, no footer.
  assert(ink(cloud, 250, 120, 300, 210) > 3000);
  assert(ink(cloud, 0, 0, 800, 120) == 0 && ink(cloud, 0, 330, 800, 150) == 0);
  assert(ink(cloud, 0, 120, 250, 210) == 0 && ink(cloud, 550, 120, 250, 210) == 0);
  assert(ink(cloud, 330, 230, 140, 60) == 0);  // hollow
  frame.manualPage = 2;
  assert(image(frame) == cloud);
  frame.manualPage = -1;
  if (examples) {
    std::ofstream output(std::string(examples)+"/alles-ausgeschaltet.pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : cloud) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
  // A message keeps its priority over the cloud.
  frame.notice.visible = true;
  strcpy(frame.notice.text, "Test");
  assert(image(frame) != cloud);
  frame.notice.visible = false;
  // One group switched on, or only closed groups: never the cloud.
  frame.enabledGroups = flat::GROUP_DHV;
  assert(image(frame) != cloud);
  frame.enabledGroups = flat::GROUP_ALL;
  frame.closedGroups = flat::GROUP_ALL;
  assert(image(frame) != cloud);
  // The clock alone is shown as the clock.
  frame.enabledGroups = 0;
  frame.closedGroups = 0;
  frame.config.widgets.clock = true;
  assert(image(frame) != cloud);
}

static void fixtureFlights(flat::DhvClub& club, const char* date, int count, int points) {
  for (int i = 0; i < count; ++i) {
    flat::DhvFlight& flight = club.flights[club.count];
    flight.id = 1000+club.count;
    strcpy(flight.date, date);
    strcpy(flight.start, "11:42");
    strcpy(flight.landing, "16:05");
    snprintf(flight.pilot, sizeof(flight.pilot), "Beispielpilot %d", club.count+1);
    strcpy(flight.place, "Beispielberg");
    flight.points = points-i*7.25f;
    flight.km = 102.3f-i*5;
    flight.duration = 15829-i*600;
    flight.hasPoints = flight.hasKm = flight.hasDuration = true;
    ++club.count;
  }
  club.latest = 0;
  while (club.latest < club.count && !strcmp(club.flights[club.latest].date, club.flights[0].date))
    ++club.latest;
  club.truncated = club.latest > flat::DHV_DAY_FLIGHTS;
  if (club.truncated) club.latest = flat::DHV_DAY_FLIGHTS;
  club.shown = club.latest >= 6 ? club.latest : std::min<int>(club.count, 6);
}

static void checkDhvPages(const char* examples) {
  flat::Snapshot frame;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  strcpy(frame.station, "BEISPIEL");
  strcpy(frame.updated, "BEISPIEL");
  std::tm stamp = {};
  stamp.tm_year = 126;
  stamp.tm_mon = 6;
  stamp.tm_mday = 12;
  stamp.tm_hour = 18;
  frame.now = timegm(&stamp);
  static flat::DhvClub list, older, none;
  list = flat::DhvClub();
  strcpy(list.name, "Beispielverein (Testdaten) e.V.");
  fixtureFlights(list, "2026-07-12", 12, 150);
  assert(list.shown == 12 && flat::dhvPages(list.shown) == 2 && !list.truncated);
  auto& view = frame.dhv.clubs[0];
  view.data = &list;
  view.id = "123";
  view.fetched = frame.now;
  frame.dhv.pages[0] = 2;
  const auto rows = [](const Pixels& pixels) {
    int count = 0;
    // Every flight row starts with a rule across the panel and holds two text lines.
    for (int row = 0; row < 6; ++row)
      count += ink(pixels, 0, 130+row*55, 800, 1) == 800 && ink(pixels, 50, 131+row*55, 740, 50) > 400;
    return count;
  };
  const auto numbered = [](const Pixels& pixels, int row, int number) {
    Pixels expected;
    PanelCanvas panel(expected.data());
    panel.fillScreen(0xFFFF);
    panel.setTextColor(0x0000);
    panel.setTextSize(2);
    panel.setCursor(12, 136+row*55);
    panel.print(number);
    return sameArea(pixels, expected, 12, 136+row*55, 32, 16);
  };
  // Text as the panel font draws it; umlauts are given as their CP437 codes, so
  // that "ae" in place of the real letter does not pass.
  // Twelve flights of one day: six on each of the two pages, each with all its columns.
  Pixels pages[2];
  for (int page = 0; page < 2; ++page) {
    frame.elapsedMs = (page+2)*30000;
    assert(flat::displayPage(frame).kind == flat::DisplayPageKind::Dhv);
    pages[page] = image(frame);
    assert(rows(pages[page]) == 6);
    for (int row = 0; row < 6; ++row) {
      // One day: numbered through across both pages, thin rules only.
      assert(numbered(pages[page], row, page*6+row+1));
      assert(ink(pages[page], 0, 128+row*55, 800, 5) == 800);
      assert(ink(pages[page], 396, 133+row*55, 124, 22) > 1800);
      assert(ink(pages[page], 400, 136+row*55, 108, 16) < 108*16);
      for (int column : {56, 396, 530, 682})
        for (int line : {6, 28}) assert(ink(pages[page], column, 130+row*55+line, 100, 16) > 40);
    }
    assert(shows(pages[page], 12, 86, 2, "Flugtag 12.07.2026: 12 Fl\201ge"));
    // No text reaches into the footer or the panel's right edge.
    assert(!ink(pages[page], 0, 461, 800, 3) && !ink(pages[page], 794, 60, 6, 44));
    for (int row = 0; row < 6; ++row) assert(!ink(pages[page], 794, 131+row*55, 6, 54));
    if (examples) {
      std::ofstream output(std::string(examples)+"/bedienung-dhv-xc-"+char('1'+page)+".pbm",
                           std::ios::binary);
      output << "P4\n800 480\n";
      for (uint8_t byte : pages[page]) output.put(static_cast<char>(~byte));
      assert(output.good());
    }
  }
  assert(pages[0] != pages[1]);
  assert(flat::displayFrameSignature(pages[0].data(), frame) !=
         flat::displayFrameSignature(pages[1].data(), frame));
  frame.elapsedMs = 60000;
  checkBackground(frame);
  // A day with more than twelve flights says that these are its best twelve.
  list.truncated = true;
  const Pixels selection = image(frame);
  assert(rows(selection) == 6 && !sameArea(selection, pages[0], 0, 84, 470, 18));
  assert(sameArea(selection, pages[0], 0, 130, 800, 330));
  list.truncated = false;
  // Seven flights: the second page holds the seventh alone, and no older flight.
  // A list that shrank after the snapshot was taken shows its last page, not garbage.
  frame.elapsedMs = 90000;
  list.shown = list.latest = 7;
  assert(rows(image(frame)) == 1);
  list.shown = list.latest = 3;
  assert(rows(image(frame)) == 3);
  list.shown = list.latest = 12;
  frame.elapsedMs = 60000;

  // Missing values and the longest names stay inside their columns.
  flat::DhvFlight& sparse = list.flights[0];
  const flat::DhvFlight complete = sparse;
  sparse.hasPoints = sparse.hasKm = sparse.hasDuration = false;
  sparse.landing[0] = '\0';
  const Pixels missing = image(frame);
  assert(missing != pages[0] && rows(missing) == 6);
  assert(ink(missing, 396, 133, 124, 22) < 1000);
  assert(shows(missing, 396, 136, 2, "n.v."));
  sparse = complete;
  // The largest value the parser lets through stays inside its badge and
  // leaves the gap to the next column free.
  sparse.points = 99999.99f;
  const Pixels most = image(frame);
  assert(ink(most, 396, 133, 124, 22) > 1800 && ink(most, 400, 136, 96, 16) < 96*16-200);
  assert(ink(most, 496, 135, 20, 18) == 20*18 && !ink(most, 520, 131, 10, 50));
  assert(sameArea(most, pages[0], 0, 185, 800, 275) && sameArea(most, pages[0], 396, 156, 124, 20));
  sparse = complete;
  strcpy(sparse.pilot, "Maximiliane-Alexandra von Beispielhausen");
  strcpy(sparse.place, "Startplatz mit einem sehr langen Namen 1");
  assert(strlen(sparse.pilot) == 40 && strlen(sparse.place) == 40);
  const Pixels longNames = image(frame);
  assert(ink(longNames, 56, 136, 330, 40) > 300 && !ink(longNames, 386, 131, 10, 50));
  sparse = complete;

  // Fewer than six flights on the newest day: older ones fill the single page.
  older = flat::DhvClub();
  strcpy(older.name, list.name);
  fixtureFlights(older, "2027-01-02", 1, 40);
  fixtureFlights(older, "2026-12-30", 3, 90);
  fixtureFlights(older, "2026-06-28", 5, 70);
  older.latest = 1;
  older.shown = 6;
  view.data = &older;
  frame.dhv.pages[0] = 1;
  const Pixels topped = image(frame);
  assert(rows(topped) == 6 && flat::displayPage(frame).pages == 3);
  const int ranks[] = {1, 1, 2, 3, 1, 2};
  for (int row = 0; row < 6; ++row) {
    assert(numbered(topped, row, ranks[row]));
    // A new day starts under a rule three pixels high, a further flight of the
    // same day under one pixel. Either way two free pixel rows follow, so the
    // black points badge never merges with the rule.
    const bool newDay = row == 1 || row == 4;
    assert(ink(topped, 0, 127+row*55, 800, 4) == (newDay ? 2400 : 800));
    assert(ink(topped, 0, 128+row*55, 800, 2) == (newDay ? 1600 : 0));
    assert(!ink(topped, 0, 131+row*55, 800, 2));
    assert(ink(topped, 396, 133+row*55, 124, 22) > 1800);
  }
  assert(shows(topped, 12, 86, 2, "02.01.2027: 1 Flug + \204ltere"));
  char note[120], fetchedAt[24];
  std::tm fetchedLocal;
  const time_t fetchedTime = view.fetched;
  assert(localtime_r(&fetchedTime, &fetchedLocal));
  strftime(fetchedAt, sizeof(fetchedAt), "%d.%m. %H:%M", &fetchedLocal);
  snprintf(note, sizeof(note), "Vereins-ID 123 | Stand %s | Abruf alle 30 min | "
           "h\224chstens 12 Fl\201ge des Tages", fetchedAt);
  assert(shows(topped, 12, 106, 1, note));
  older.shown = 4;  // only four flights exist at all: no invented rows
  assert(rows(image(frame)) == 4);
  older.shown = 6;

  // Two clubs: the second club's page names its position.
  frame.dhv.pages[1] = 1;
  frame.dhv.clubs[1].data = &older;
  frame.dhv.clubs[1].id = "456";
  const Pixels firstOfTwo = image(frame);
  if (examples) {
    std::ofstream output(std::string(examples)+"/bedienung-dhv-xc-aeltere.pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : firstOfTwo) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
  assert(!sameArea(firstOfTwo, topped, 480, 84, 316, 18));
  frame.elapsedMs = 90000;
  assert(flat::displayPage(frame).dhv == 1 && !sameArea(image(frame), firstOfTwo, 480, 84, 316, 18));
  frame.elapsedMs = 60000;
  frame.dhv.pages[1] = 0;

  // Stale data keeps its date and shows the failure in an inverted bar.
  assert(ink(topped, 0, 104, 800, 12) < 2000);
  view.error = "DHV-XC HTTP 503: HTTP-Fehler";
  const Pixels stale = image(frame);
  assert(ink(stale, 0, 104, 800, 12) > 7000 && rows(stale) == 6);
  view.error = "";
  older.name[0] = '\0';  // the service named no club: said so, own label shown
  view.label = "Mein Verein";
  const Pixels unnamed = image(frame);
  assert(ink(unnamed, 0, 104, 800, 12) > 7000 && !sameArea(unnamed, topped, 0, 58, 500, 26));
  strcpy(older.name, list.name);

  // No list yet, an error, or an ID without flights: a readable message, no rows.
  view.data = nullptr;
  view.loading = true;
  const Pixels loading = image(frame);
  assert(!rows(loading) && ink(loading, 0, 58, 800, 400) > 1500);
  view.loading = false;
  view.error = "DHV-XC: Liste nennt mehrere Vereine - Vereins-ID pruefen";
  const Pixels refused = image(frame);
  assert(refused != loading && !rows(refused) && ink(refused, 0, 180, 800, 60) > 1500);
  view.error = "";
  none = flat::DhvClub();
  view.data = &none;
  const Pixels empty = image(frame);
  assert(empty != refused && !rows(empty) && ink(empty, 0, 180, 800, 60) > 1500);
}

// "Heute Fluggelände" and "Vorausschau Fluggelände": fixture view only, no
// real forecast or site. One row per flyable site, one cell per shown hour
// with that site's own weather symbol, launch sectors, wind arrow and
// wind at launch height / ground gust.
static void checkSitesRender(const char* examples) {
  flat::Snapshot frame;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages = flat::HIDE_CLOUDS;
  frame.enabledGroups = flat::GROUP_SITES;
  strcpy(frame.station, "BEISPIEL");
  strcpy(frame.updated, "BEISPIEL");
  flat::SitesView& view = frame.sites;
  view.enabled = view.stationValid = view.limitsConfigured = view.forecastAvailable = true;
  view.minWind = 8;
  view.maxWind = 25;
  view.maxGust = 35;
  view.forecastFetchedAt = 1797163200;
  strcpy(view.days[0].date, "2026-12-13");
  strcpy(view.days[1].date, "2026-12-14");
  strcpy(view.days[2].date, "2026-12-15");
  const auto cell = [](int code, int speed, int gust, int from, bool flyable) {
    flat::SitePlanCell value;
    value.weatherCode = int8_t(code);
    value.speed = uint8_t(speed);
    value.gust = uint8_t(gust);
    value.direction = uint16_t(from);
    value.flags = flat::SITE_CELL_WIND | flat::SITE_CELL_GUST |
        (flyable ? flat::SITE_CELL_FLYABLE : 0);
    return value;
  };
  const auto row = [&](flat::SitePlan& plan, const char* name, uint16_t directions, float km,
                       int cells, int code) -> flat::SitePlanRow& {
    flat::SitePlanRow& target = plan.rows[plan.count++];
    strcpy(target.name, name);
    target.directions = directions;
    target.km = km;
    for (int i = 0; i < cells; ++i) target.cells[i] = cell(code, 30, 45, 200, false);
    return target;
  };
  // Launch S to SW (sectors S, SSW, SW), flyable 09-13 h.
  flat::SitePlanRow& first = row(view.today, "Kammweg", 0x0700, 3.4f, 11, 2);
  for (int i = 0; i < 5; ++i) first.cells[i] = cell(i == 2 ? 61 : 2, 12+i*2, 21+i*2, 200, true);
  first.flyable = 5;
  first.cells[6].flags = 0;          // 15 h: no wind delivered
  first.cells[7].weatherCode = -1;   // 16 h: no weather code delivered
  first.cells[8].flags = flat::SITE_CELL_WIND;  // 17 h: gust missing
  flat::SitePlanRow& second = row(view.today, "S\u00fcdrampe", 0xFFFF, 12.0f, 11, 3);
  second.cells[9] = cell(0, 15, 20, 90, true);
  second.cells[9].flags |= flat::SITE_CELL_NIGHT;
  second.cells[10] = cell(95, 16, 22, 90, true);
  second.flyable = 2;
  // Its forecast is older than three hours: every value of the row is a
  // last value.
  second.localOld = true;
  for (flat::SitePlanCell& value : second.cells) value.flags |= flat::SITE_CELL_OLD;

  const auto find = [&](flat::SitesPageKind kind, int part) {
    frame.manualPage = 0;
    const int pages = flat::displayPage(frame).pages;
    for (int i = 0; i < pages; ++i) {
      frame.manualPage = i;
      const auto page = flat::displayPage(frame);
      if (page.kind != flat::DisplayPageKind::Sites) continue;
      const auto at = flat::sitesPagePosition(view, page.sites);
      if (at.kind == kind && at.part == part) return;
    }
    assert(false);
  };
  const auto save = [&](const char* name, const Pixels& pixels) {
    if (!examples) return;
    std::ofstream output(std::string(examples)+"/"+name, std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : pixels) output.put(static_cast<char>(~byte));
    assert(output.good());
  };
  // Geometry of the today table: 11 columns of 58 px from x = 154, two rows.
  constexpr int X0 = 154, CW = 58, TOP = 75;
  const int rowHeight = std::min(64, (423-TOP)/2);
  const auto base = [&](int r) { return TOP + r*rowHeight + (rowHeight-54)/2 + 51; };
  const auto valueInk = [&](const Pixels& pixels, int r, int column) {
    return ink(pixels, X0+column*CW+3, base(r)-15, CW-5, 17);
  };
  const auto compassInk = [&](const Pixels& pixels, int r, int column) {
    return ink(pixels, X0+column*CW+CW-17, base(r)-51, 16, 34);
  };

  find(flat::SitesPageKind::Today, 0);
  const Pixels today = image(frame);
  save("bedienung-fluggelaende.pbm", today);
  {
    flat::Snapshot plain = frame;
    plain.sites.today.rows[0].utcOffset = 3600;
    const Pixels without = image(plain);
    plain.sites.considerSunset = true;
    plain.forecast.sunsets.times[0] = 1797120000 + 16*3600 + 30*60;  // 17:30 UTC+1
    const Pixels with = image(plain);
    assert(keepsInk(without, with));
    assert(sameArea(without, with, X0, TOP, 8*CW + CW/2, rowHeight));
    assert(!sameArea(without, with, X0 + 8*CW + CW/2, TOP, CW/2, rowHeight));
    assert(!sameArea(without, with, X0 + 9*CW, TOP, CW, rowHeight));
    // Unknown site time zone must not invent a sunset.
    assert(sameArea(without, with, X0, TOP+rowHeight, 11*CW, rowHeight));
    save("fluggelaende-sonnenuntergang.pbm", with);
  }
  {
    // Hours that are over are hatched per site, in the local time of that
    // site's forecast: 11:30 at UTC+1 leaves 09 and 10 h behind.
    flat::Snapshot marked = frame;
    const int64_t midnight = 1797120000;  // 2026-12-13 00:00 UTC
    marked.now = midnight + 10*3600 + 1800;
    marked.sites.today.rows[0].utcOffset = 3600;
    const auto area = [&](const Pixels& pixels, int r, int column) {
      return hatched(today, pixels, X0+column*CW+1, TOP+r*rowHeight+1, CW-1, rowHeight-1);
    };
    const auto untouched = [&](const Pixels& pixels, int r, int column) {
      return sameArea(today, pixels, X0+column*CW+1, TOP+r*rowHeight+1, CW-1, rowHeight-1);
    };
    Pixels past = image(marked);
    save("fluggelaende-heute-vergangen.pbm", past);
    assert(keepsInk(today, past));
    assert(area(past, 0, 0) && area(past, 0, 1));
    for (int column = 2; column < 11; ++column) assert(untouched(past, 0, column));
    // The second site's forecast has no known time: nothing is guessed.
    for (int column = 0; column < 11; ++column) assert(untouched(past, 1, column));
    // The running hour is not over until the next one starts.
    marked.now = midnight + 11*3600 - 1;
    assert(untouched(image(marked), 0, 2));
    marked.now = midnight + 11*3600;
    past = image(marked);
    assert(area(past, 0, 2) && untouched(past, 0, 3));
    // A site in another time zone has its own hours: 11:00 UTC is 06:00 there.
    marked.sites.today.rows[1].utcOffset = -5*3600;
    assert(untouched(image(marked), 1, 0));
    marked.sites.today.rows[1].utcOffset = 0;
    past = image(marked);
    assert(area(past, 1, 1) && untouched(past, 1, 2));  // 11:00 there: 09 and 10 h over
    // Before the day of the page nothing is over, after it everything is.
    marked.now = midnight - 3600 - 1;  // 23:59:59 of the day before at UTC+1
    assert(image(marked) == today);
    marked.now = midnight + 86400;
    past = image(marked);
    for (int column = 0; column < 11; ++column) assert(area(past, 0, column));
    // No set clock, no date or a broken offset: nothing is marked.
    marked.now = 0;
    assert(image(marked) == today);
    marked.now = midnight + 86400;
    marked.sites.today.rows[1].utcOffset = INT32_MIN;
    marked.sites.today.rows[0].utcOffset = 99999;
    assert(image(marked) == today);
    marked.sites.today.rows[0].utcOffset = 3600;
    marked.sites.days[0].date[0] = '\0';
    past = image(marked);
    for (int column = 0; column < 11; ++column) assert(untouched(past, 0, column));
  }
  for (int column = 0; column < 11; ++column) {
    char hour[4];
    snprintf(hour, sizeof(hour), "%02d", 9+column);
    assert(showsCentredTitle(today, X0+column*CW+CW/2, 68, hour));
  }
  // Flyable: compass with arrow and a value. Outside the limits: only a dash.
  assert(valueInk(today, 0, 0) > 60 && compassInk(today, 0, 0) > 25);
  assert(valueInk(today, 0, 5) == 9 && compassInk(today, 0, 5) + 20 < compassInk(today, 0, 0));
  // Missing wind or missing gust: a question mark, never a dash.
  assert(shows(today, X0+6*CW+CW/2-5, base(0)-13, 2, "?"));
  assert(shows(today, X0+8*CW+CW/2-5, base(0)-13, 2, "?"));
  assert(valueInk(today, 0, 6) != 9 && valueInk(today, 0, 8) != 9);
  // Missing weather code: a question mark in place of the symbol.
  assert(shows(today, X0+7*CW+14-5, base(0)-51+15-7, 2, "?"));
  // Each cell shows its own site's and hour's symbol: rain differs from clouds,
  // the clear night from the cloudy day.
  const auto symbol = [&](const Pixels& pixels, int r, int column) {
    Pixels only{};
    for (int y = base(r)-51; y < base(r)-21; ++y)
      for (int x = X0+column*CW+1; x < X0+column*CW+27; ++x) {
        const int at = y*100 + x/8;
        only[at] |= pixels[at] & (0x80 >> (x%8));
      }
    return only;
  };
  const auto shifted = [&](const Pixels& pixels, int r, int from, int to) {
    // The symbol of column `from` compared at column `to` of the same row.
    Pixels a = symbol(pixels, r, from), b = symbol(pixels, r, to);
    int same = 0, total = 0;
    for (int y = base(r)-51; y < base(r)-21; ++y)
      for (int dx = 1; dx < 27; ++dx) {
        const int xa = X0+from*CW+dx, xb = X0+to*CW+dx;
        const bool pa = a[y*100+xa/8] & (0x80 >> (xa%8)), pb = b[y*100+xb/8] & (0x80 >> (xb%8));
        ++total;
        same += pa == pb;
      }
    return same == total;
  };
  assert(shifted(today, 0, 0, 1) && !shifted(today, 0, 1, 2));   // 11 h rain
  assert(!shifted(today, 1, 8, 9));                               // clear night at 18 h
  {
    // The second site's forecast is older than three hours. Its last values
    // stay on the page and are drawn pale: symbol, compass, the large wind
    // value and the dash lose every fourth pixel in a fine pattern. The
    // small gust value is too fine for that and stays black. Nothing else
    // changes, and the name carries no mark.
    flat::Snapshot current = frame;
    flat::SitePlanRow& now = current.sites.today.rows[1];
    now.localOld = false;
    for (flat::SitePlanCell& value : now.cells) value.flags &= ~flat::SITE_CELL_OLD;
    const Pixels fresh = image(current);
    const auto dark = [](const Pixels& pixels, int x, int y) {
      return !(pixels[y*100+x/8] & (0x80 >> (x%8)));
    };
    const int y1 = TOP+rowHeight+1;
    assert(shifted(fresh, 1, 0, 1));  // the same symbol in both columns when not pale
    assert(sameArea(today, fresh, 0, 0, 800, y1));            // the first site
    assert(sameArea(today, fresh, 0, y1, X0, rowHeight-1));   // the name, without a mark
    assert(sameArea(today, fresh, 0, TOP+2*rowHeight, 800, 480-TOP-2*rowHeight));
    assert(keepsInk(today, fresh));                           // pale only takes ink away
    for (int column = 0; column < 11; ++column) {
      const int x0 = X0+column*CW+1;
      const int full = ink(fresh, x0, y1, CW-1, rowHeight-1);
      const int pale = ink(today, x0, y1, CW-1, rowHeight-1);
      assert(full >= 9 && pale < full && pale*100 >= full*60 && pale*100 <= full*90);
      const bool value = column == 9 || column == 10;  // flyable: wind / gust
      for (int y = y1; y < y1+rowHeight-1; ++y)
        for (int x = x0; x < x0+CW-1; ++x) {
          // Right of the large digits stands the small gust value.
          const bool small = value && y >= base(1)-15 && x >= X0+column*CW+CW/2+4;
          if (flat::renderFadeGap(x, y) && !small) assert(!dark(today, x, y));
          else assert(dark(today, x, y) == dark(fresh, x, y));
        }
      if (value) assert(ink(today, X0+column*CW+CW/2+4, base(1)-8, CW/2-5, 9) ==
                        ink(fresh, X0+column*CW+CW/2+4, base(1)-8, CW/2-5, 9));
    }
    // Readable, no coarse raster: no two left-out pixels touch, not even
    // diagonally, and along every row, column and diagonal exactly one of
    // four (a column: of two) is left out, so no stroke disappears.
    for (int y = -8; y < 20; ++y)
      for (int x = -8; x < 20; ++x) {
        if (flat::renderFadeGap(x, y))
          for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
              assert((!dx && !dy) || !flat::renderFadeGap(x+dx, y+dy));
        int row = 0, column = 0, rising = 0, falling = 0;
        for (int i = 0; i < 4; ++i) {
          row += flat::renderFadeGap(x+i, y);
          column += flat::renderFadeGap(x, y+i);
          rising += flat::renderFadeGap(x+i, y-i);
          falling += flat::renderFadeGap(x+i, y+i);
        }
        assert(row == 1 && rising == 1 && falling == 1 && (column == 0 || column == 2));
      }
    // A value that was never delivered is a full "?", not a pale one, also
    // in a row whose other values are old.
    flat::Snapshot gone = frame;
    gone.sites.today.rows[1].cells[3].flags = 0;
    gone.sites.today.rows[1].cells[4].weatherCode = -1;
    const Pixels unknown = image(gone);
    const int base1 = base(1);
    assert(shows(unknown, X0+3*CW+CW/2-5, base1-13, 2, "?"));
    assert(shows(unknown, X0+4*CW+14-5, base1-51+15-7, 2, "?"));
    // Hours that are over: the hatch runs behind the pale values at full
    // strength, so "over" and "old" stay apart and both can be seen.
    flat::Snapshot over = frame;
    over.now = 1797120000 + 86400;
    over.sites.today.rows[1].utcOffset = 0;
    const Pixels hatchedPale = image(over);
    assert(keepsInk(today, hatchedPale));
    for (int column = 0; column < 11; ++column) {
      const int x0 = X0+column*CW+1;
      assert(hatched(today, hatchedPale, x0, y1, CW-1, rowHeight-1));
      const bool cleared = column == 9 || column == 10;  // a value clears its own background
      // The hatch is not thinned: its pixels are there also where the pale
      // pattern leaves a value's pixels out. (A weather symbol covers the
      // few hatch pixels behind its own white parts.)
      int lines = 0, inked = 0, gaps = 0, gapsInked = 0;
      for (int y = y1; y < y1+rowHeight-1; ++y)
        for (int x = x0; x < x0+CW-1; ++x) {
          const bool valueBox = cleared && x >= X0+column*CW+3 && x < X0+column*CW+CW-2 &&
              y >= base1-15 && y < base1+2;
          if ((x-y+800)%10 || valueBox) continue;
          ++lines;
          inked += dark(hatchedPale, x, y);
          if (!flat::renderFadeGap(x, y)) continue;
          ++gaps;
          gapsInked += dark(hatchedPale, x, y);
        }
      assert(inked*100 >= lines*80 && gaps > 50 && gapsInked*100 >= gaps*80);
    }
  }
  {
    // Marks of the wind's source stay with the value and with the dash:
    // "*" the site's ground wind, "**" the station's wind.
    const auto withMarks = [&](int column, uint8_t flag) {
      flat::Snapshot marked = frame;
      marked.sites.today.rows[0].cells[column].flags |= flag;
      return image(marked);
    };
    for (int column : {0, 5}) {  // a flyable hour, an hour outside the limits
      const Pixels one = withMarks(column, flat::SITE_CELL_GROUND);
      const Pixels two = withMarks(column, flat::SITE_CELL_STATION);
      const int x0 = X0+column*CW+1, y0 = TOP+1;
      assert(ink(one, x0, y0, CW-1, rowHeight-1) > ink(today, x0, y0, CW-1, rowHeight-1) + 5);
      assert(ink(two, x0, y0, CW-1, rowHeight-1) > ink(one, x0, y0, CW-1, rowHeight-1) + 5);
      // Nothing outside this cell changes, and its symbol and compass stay.
      for (const Pixels* marked : {&one, &two}) {
        assert(sameArea(today, *marked, 0, 0, X0+column*CW+1, 480));
        assert(sameArea(today, *marked, X0+(column+1)*CW, 0, 800-X0-(column+1)*CW, 480));
        assert(sameArea(today, *marked, x0, y0, CW-1, base(0)-17-y0));
      }
      // Still judged: the flyable hour keeps its compass, the other its dash.
      assert(compassInk(two, 0, column) == compassInk(today, 0, column));
    }
    // A dash with its mark is not mistaken for a missing value's "?".
    const Pixels dash = withMarks(5, flat::SITE_CELL_STATION);
    assert(!shows(dash, X0+5*CW+CW/2-5, base(0)-13, 2, "?"));
    assert(shows(dash, X0+5*CW+CW/2+7, base(0)-11, 1, "**"));
    // Three-digit values with marks still fit their column.
    flat::Snapshot wideValue = frame;
    wideValue.sites.today.rows[0].cells[0] = cell(2, 105, 120, 200, true);
    wideValue.sites.today.rows[0].cells[0].flags |= flat::SITE_CELL_STATION;
    const Pixels fitted = image(wideValue);
    assert(shows(fitted, X0+CW/2-3*9, base(0)-8, 1, "105/120**"));
    assert(sameArea(today, fitted, X0+CW, 0, 800-X0-CW, 480));
    assert(sameArea(today, fitted, 0, 0, X0+1, 480));
    // Pale and marked together: an old substitute value keeps its marks.
    flat::Snapshot both = frame;
    both.sites.today.rows[1].cells[9].flags |= flat::SITE_CELL_GROUND;
    const Pixels paleMarked = image(both);
    const int x9 = X0+9*CW+1, yRow = TOP+rowHeight+1;
    assert(ink(paleMarked, x9, yRow, CW-1, rowHeight-1) > ink(today, x9, yRow, CW-1, rowHeight-1));
    for (int y = yRow; y < base(1)-15; ++y)  // symbol and compass stay pale
      for (int x = x9; x < x9+CW-1; ++x)
        if (flat::renderFadeGap(x, y))
          assert(paleMarked[y*100+x/8] & (0x80 >> (x%8)));
    save("fluggelaende-heute-zeichen.pbm", paleMarked);
  }
  assert(!shifted(today, 1, 9, 10));                              // thunderstorm at 19 h
  // The all-round site draws a ring, the S-SW site filled sectors.
  assert(compassInk(today, 1, 9) != compassInk(today, 0, 0));
  {
    // "Regen ber\u00fccksichtigen" is named on the page: in the limits line and
    // in the legend, which also says what a missing weather code means then.
    view.considerRain = true;
    const Pixels rain = image(frame);
    view.considerRain = false;
    assert(shows(rain, 788-6*57, 18, 1, "Grenzwerte: Wind 8-25, B\x94""e bis 35 km/h, ohne Regen/Schnee"));
    assert(shows(today, 788-6*38, 18, 1, "Grenzwerte: Wind 8-25, B\x94""e bis 35 km/h"));
    assert(shows(rain, 10, 448, 1, "- au\xe1""erhalb der Grenzwerte oder Regen/Schnee | ? keine Daten: Wetter "
                                   "unbekannt, nur nach Wind bewertet"));
    // The marks are explained on the page itself.
    assert(shows(today, 10, 458, 1, "* Bodenwind des Gel\x84""ndes statt Starth\x94""henwind | ** Wind vom "
                                    "Wetterbericht des Stationsorts | blass = letzter Wert, \x84""lter als 3 h"));
    // The table itself shows what the model decided; drawing does not change.
    assert(sameArea(rain, today, 0, 46, 800, 400));
  }
  if (examples) {
    // A full page for the manual: six sites with different launch sectors,
    // sun, clouds, rain, snow and a thunderstorm, winds from all around.
    flat::Snapshot sample = frame;
    flat::SitePlan& plan = sample.sites.today;
    plan = flat::SitePlan();
    const struct { const char* name; uint16_t directions; float km; int from; } sites[] = {
        {"Kammweg", 0x0700, 3.4f, 200},      // S, SSW, SW
        {"Almwiese", 0x7000, 7.9f, 280},     // W, WNW, NW
        {"Sonnenhang", 0x0003, 12.6f, 10},   // N, NNO
        {"Nordkante", 0xC001, 18.2f, 340},   // NW, NNW, N
        {"Ostrampe", 0x001C, 24.0f, 70},     // NO, ONO, O
        {"Rundkopf", 0xFFFF, 31.5f, 150}};   // all round
    const int codes[11] = {0, 1, 2, 3, 3, 61, 80, 3, 71, 95, 2};
    for (int r = 0; r < 6; ++r) {
      flat::SitePlanRow& target = plan.rows[plan.count++];
      strcpy(target.name, sites[r].name);
      target.directions = sites[r].directions;
      target.km = sites[r].km;
      for (int hour = 0; hour < 11; ++hour) {
        const bool fits = hour >= r && hour < r+6-(r%2);
        target.cells[hour] = cell(codes[(hour+r) % 11], 12+hour+r, 20+hour+r,
                                  (sites[r].from + (hour-r)*6 + 360) % 360, fits);
        target.flyable += fits;
      }
    }
    plan.rows[2].cells[9].weatherCode = -1;
    plan.rows[4].cells[2].flags = 0;
    plan.rows[5].cells[10].flags |= flat::SITE_CELL_NIGHT;
    sample.manualPage = frame.manualPage;
    save("heute-sechs-gelaende.pbm", image(sample));
  }
  // One page: the heading has no part count; with a seventh site it gets one.
  const Pixels heading = today;
  for (int i = 2; i < 7; ++i) {
    char name[24];
    snprintf(name, sizeof(name), "Gel\u00e4nde %d", i+1);
    row(view.today, name, 1u << i, 20.0f+i, 11, 3).flyable = 1;
    view.today.rows[i].cells[i] = cell(1, 14, 20, i*22, true);
  }
  find(flat::SitesPageKind::Today, 0);
  const Pixels firstPart = image(frame);
  assert(!sameArea(firstPart, heading, 0, 0, 440, 42));
  find(flat::SitesPageKind::Today, 1);
  const Pixels secondPart = image(frame);
  save("fluggelaende-heute-teil2.pbm", secondPart);
  // Six rows on the first part, the seventh alone on the second.
  assert(ink(firstPart, 8, 365, 140, 55) > 200 && ink(secondPart, 8, 140, 140, 280) == 0);
  assert(ink(secondPart, 8, 76, 140, 60) > 200);
  assert(!sameArea(firstPart, secondPart, 0, 0, 440, 42));
  // Legend and the notice that this is no flight clearance stay on every part.
  assert(sameArea(firstPart, secondPart, 0, 426, 800, 54) && ink(secondPart, 0, 465, 800, 14) > 800);

  // Two days ahead: always with its part count, 2 x 4 columns of 76 px.
  flat::SitePlanRow& ahead = row(view.ahead, "Kammweg", 0x0700, 3.4f, 8, 3);
  ahead.cells[1] = cell(80, 20, 25, 190, true);
  ahead.cells[7] = cell(1, 12, 15, 225, true);
  ahead.flyable = 2;
  find(flat::SitesPageKind::Ahead, 0);
  const Pixels aheadPage = image(frame);
  save("fluggelaende-vorausschau.pbm", aheadPage);
  for (int day = 0; day < 2; ++day)
    for (int i = 0; i < 4; ++i) {
      char hour[4];
      snprintf(hour, sizeof(hour), "%02d", 9+3*i);
      assert(showsCentredTitle(aheadPage, 178+(day*4+i)*76+38, 90, hour));
    }
  assert(ink(aheadPage, 180, 50, 300, 21) > 3500 && ink(aheadPage, 484, 50, 300, 21) > 3500);
  assert(ink(aheadPage, 178+76+3, 138, 71, 17) > 80);       // tomorrow 12 h: value
  assert(ink(aheadPage, 178+3, 138, 71, 17) == 9);          // tomorrow 09 h: dash
  assert(!sameArea(aheadPage, firstPart, 0, 0, 440, 42));     // told apart by the heading
  for (int i = 1; i < 7; ++i) row(view.ahead, "Weitere", 1, 30, 8, 3).flyable = 1;
  find(flat::SitesPageKind::Ahead, 1);
  assert(!sameArea(image(frame), aheadPage, 0, 0, 440, 42));  // "Teil 2/2"
}

static void checkRoseRender(const char* examples) {
  flat::Snapshot frame;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  frame.sites.enabled = true;
  frame.sites.stationValid = true;
  frame.sites.roseCount = 3;
  frame.sites.rose[0] = {"Nordkante", 24, 0xC001, flat::SITE_SLOPE, false, 0, false, {}};
  frame.sites.rose[1] = {"Sonnenhang", 21, 0x0004, flat::SITE_SLOPE, false, 0, false, {}};
  frame.sites.rose[2] = {"Ohne Richtung", 12, 0, flat::SITE_SLOPE, false, 0, false, {}};
  frame.manualPage = 0;
  const int pages = flat::displayPage(frame).pages;
  int rose = -1;
  for (int i = 0; i < pages; ++i) {
    frame.manualPage = i;
    const auto page = flat::displayPage(frame);
    if (page.kind == flat::DisplayPageKind::Rose) { rose = i; break; }
  }
  assert(rose >= 0);
  const Pixels first = image(frame);
  frame.sites.rose[0].directions = 0x0001;
  assert(image(frame) != first);
  frame.sites.rose[0].directions = 0xC001;
  frame.sites.rose[0].km = 12;
  assert(image(frame) != first);
  frame.sites.rose[0].km = 24;
  frame.sites.rose[0].favorite = true;
  frame.sites.rose[0].km = 45;
  const Pixels outside = image(frame);
  frame.sites.rose[0].km = 75;
  const Pixels farther = image(frame);
  assert(sameArea(outside, farther, 267, 129, 266, 268));  // fixed outer rim, no rescaling
  assert(!sameArea(outside, farther, 4, 82, 228, 358));  // actual distance in the label
  frame.sites.rose[0].favorite = false;
  frame.sites.rose[0].km = 24;
  frame.manualPage = rose + 1;  // the compass group image follows its only page
  assert(flat::displayPage(frame).kind == flat::DisplayPageKind::CompassIntro);
  frame.manualPage = rose;
  frame.sites.roseCount = flat::SITES_MAX_ACTIVE;
  for (int i = 3; i < flat::SITES_MAX_ACTIVE; ++i) {
    frame.sites.rose[i] = frame.sites.rose[0];
    frame.sites.rose[i].directions = 1u << (i % 16);
  }
  assert(image(frame) != first);
  if (examples) {
    std::ofstream output(std::string(examples) + "/windrose.pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : first) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
}

// The list of the watched sites in the group "Kompass Fluggebiete".
static void checkSiteListRender(const char* examples) {
  flat::Snapshot frame;
  strcpy(frame.station, "BEISPIEL");
  strcpy(frame.updated, "BEISPIEL");
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages = flat::HIDE_CLOUDS;
  frame.enabledGroups = flat::GROUP_COMPASS;
  frame.sites.enabled = frame.sites.stationValid = true;
  const auto add = [&](const char* name, float km, uint16_t directions, int elevation) {
    flat::SiteListRow& row = frame.sites.list[frame.sites.listCount++];
    strcpy(row.name, name);
    row.km = km;
    row.directions = directions;
    row.elevationM = int16_t(elevation);
  };
  add("Kammweg", 3.4f, 0x0700, 1340);                              // S, SSW, SW
  add("S\u00fcdrampe", 8.0f, 0xFFFF, flat::SITE_ELEVATION_UNKNOWN);  // all round, height missing
  add("Ohne Richtung", 12.5f, 0, 620);                             // launch sectors missing
  for (int i = 3; i < 20; ++i) {
    char name[24];
    snprintf(name, sizeof(name), "Gel\u00e4nde %d", i+1);
    add(name, 13.0f+i, uint16_t(1u << (i%16)), 500+i*10);
  }
  frame.sites.list[5].favorite = true;
  const auto find = [&](int part) {
    frame.manualPage = 0;
    for (int i = 0, pages = flat::displayPage(frame).pages; i < pages; ++i) {
      frame.manualPage = i;
      const auto page = flat::displayPage(frame);
      if (page.kind == flat::DisplayPageKind::SiteList && page.sites == part) return;
    }
    assert(false);
  };
  // Geometry: two columns of nine rows, 43 px each from y = 74.
  const auto rowY = [](int row) { return 74 + row*43; };
  find(0);
  const Pixels first = image(frame);
  // Sector circle, name and the line with distance, height and directions.
  assert(ink(first, 12, rowY(0)+5, 34, 34) > 60 && ink(first, 52, rowY(0)+4, 330, 36) > 300);
  assert(shows(first, 52, rowY(0)+29, 1, "3,4 km | Starth\x94he 1340 m | Start S-SW"));
  // A missing height or missing launch sectors is written as "?", not guessed.
  assert(shows(first, 52, rowY(1)+29, 1, "8,0 km | Starth\x94he ? | Start alle"));
  assert(shows(first, 52, rowY(2)+29, 1, "12,5 km | Starth\x94he 620 m | Start ?"));
  assert(shows(first, 23, rowY(2)+14, 2, "?"));
  assert(shows(first, 52, rowY(5)+29, 1, "18,0 km | Starth\x94he 550 m | Start OSO | Fav"));
  // Eighteen entries fill both columns; the nineteenth opens the second page.
  assert(ink(first, 406, rowY(8), 388, 43) > 300);
  find(1);
  const Pixels second = image(frame);
  assert(ink(second, 6, rowY(0), 388, 43) > 300 && ink(second, 6, rowY(2), 388, 300) == 0);
  assert(ink(second, 406, rowY(0)+2, 388, 380) == 0);
  assert(!sameArea(first, second, 0, 56, 800, 14));  // "Teil 1/2" and "Teil 2/2"
  if (examples) {
    std::ofstream output(std::string(examples)+"/kompass-gelaendeliste.pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : first) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
}

// Sector circles and wind wedges of the list pages: true 16-sector geometry,
// the wedge at the reported bearing, everything inside its own cell.
static void checkSiteCompassGeometry(const char* examples) {
  flat::Snapshot frame;
  strcpy(frame.station, "BEISPIEL");
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages = flat::HIDE_CLOUDS;
  frame.enabledGroups = flat::GROUP_SITES;
  flat::SitesView& view = frame.sites;
  view.enabled = view.stationValid = view.limitsConfigured = view.forecastAvailable = true;
  view.minWind = 8; view.maxWind = 25; view.maxGust = 35;
  strcpy(view.days[0].date, "2026-12-13");
  strcpy(view.days[1].date, "2026-12-14");
  strcpy(view.days[2].date, "2026-12-15");
  const auto dark = [](const Pixels& pixels, int x, int y) {
    return x >= 0 && x < 800 && y >= 0 && y < 480 && !(pixels[y*100+x/8] & (0x80 >> (x%8)));
  };
  const auto show = [&](flat::SitesPageKind kind) {
    frame.manualPage = 0;
    for (int i = 0, pages = flat::displayPage(frame).pages; i < pages; ++i) {
      frame.manualPage = i;
      const auto page = flat::displayPage(frame);
      if (page.kind == flat::DisplayPageKind::Sites &&
          flat::sitesPagePosition(view, page.sites).kind == kind) return image(frame);
    }
    assert(false);
    return Pixels();
  };
  const auto bearing = [](double dx, double dy) {  // degrees clockwise from north
    double degrees = atan2(dx, -dy)*180/3.14159265358979323846;
    return degrees < 0 ? degrees+360 : degrees;
  };
  const auto apart = [](double a, double b) {
    const double d = fabs(a-b);
    return d > 180 ? 360-d : d;
  };
  // Ring and wedge are centred together in a box beside the weather symbol.
  struct Layout { flat::SitesPageKind kind; int x0, cw, columns, top, r, wedge; double boxX, boxY; int symbolRight; };
  // Today: 11 columns of 58 px, ring radius 9 beside the smaller weather
  // symbol. Ahead: 8 columns of 76 px, radius 11.
  const Layout layouts[] = {{flat::SitesPageKind::Today, 154, 58, 11, 75, 9, 5, 44, 15, 30},
                            {flat::SitesPageKind::Ahead, 178, 76, 8, 97, 11, 7, 56, 16.5, 39}};
  for (const Layout& layout : layouts) {
    flat::SitePlan& plan = layout.kind == flat::SitesPageKind::Today ? view.today : view.ahead;
    // Row 1: one launch sector per column. Row 2: a wind bearing per column
    // on an all-round site, in steps that are no multiple of a sector.
    for (int pass = 0; pass < 2; ++pass) {
      plan = flat::SitePlan();
      plan.count = 2;
      strcpy(plan.rows[0].name, "Sektoren");
      strcpy(plan.rows[1].name, "Wind");
      const int offset = pass*layout.columns;
      for (int column = 0; column < layout.columns; ++column) {
        for (int r = 0; r < 2; ++r) {
          flat::SitePlanCell& cell = plan.rows[r].cells[column];
          cell.weatherCode = 3;
          cell.speed = 15; cell.gust = 20;
          cell.flags = flat::SITE_CELL_WIND | flat::SITE_CELL_GUST | flat::SITE_CELL_FLYABLE;
        }
        plan.rows[1].cells[column].direction = uint16_t(((column+offset)*37) % 360);
        plan.rows[0].cells[column].direction = 0;
      }
      plan.rows[1].directions = 0xFFFF;
      plan.rows[0].flyable = plan.rows[1].flyable = uint8_t(layout.columns);
      const int rowHeight = std::min(64, (423-layout.top)/2);
      for (int sector = 0; sector < (pass ? 1 : 16); ++sector) {
        plan.rows[0].directions = uint16_t(1u << sector);
        // The wind of the sector row comes from that sector's centre.
        for (int column = 0; column < layout.columns; ++column)
          plan.rows[0].cells[column].direction = uint16_t(lround(sector*22.5));
        const Pixels page = show(layout.kind);
        if (examples && !pass && sector == 9) {
          std::ofstream output(std::string(examples)+(layout.r == 9 ? "/kompass-zellen-heute.pbm" :
                               "/kompass-zellen-vorausschau.pbm"), std::ios::binary);
          output << "P4\n800 480\n";
          for (uint8_t byte : page) output.put(static_cast<char>(~byte));
          assert(output.good());
        }
        for (int r = 0; r < 2; ++r) {
          const int y0 = layout.top + r*rowHeight, top = y0 + (rowHeight-54)/2;
          for (int column = 0; column < layout.columns; ++column) {
            const int x0 = layout.x0 + column*layout.cw;
            const int extent = layout.r + 1 + layout.wedge;
            const flat::SitePlanCell& cell = plan.rows[r].cells[column];
            const double wind = cell.direction*3.14159265358979323846/180;
            const double give = (layout.wedge+1)/2.0;
            const int cx = int(lround(x0 + layout.boxX - give*sin(wind)));
            const int cy = int(lround(top + layout.boxY + give*cos(wind)));
            // The ring: its radius on all four axes, two pixels strong.
            for (const auto& axis : {std::make_pair(1, 0), std::make_pair(-1, 0),
                                     std::make_pair(0, 1), std::make_pair(0, -1)}) {
              assert(dark(page, cx+axis.first*layout.r, cy+axis.second*layout.r));
              assert(dark(page, cx+axis.first*(layout.r-1), cy+axis.second*(layout.r-1)));
            }
            // Everything of the compass stays in its cell, clear of the
            // separators, of the value below and of the weather symbol.
            double sumX = 0, sumY = 0, sectorX = 0, sectorY = 0;
            int wedgePixels = 0, sectorPixels = 0;
            for (int y = cy-extent-3; y <= cy+extent+3; ++y) {
              for (int x = cx-extent-3; x <= cx+extent+3; ++x) {
                if (!dark(page, x, y)) continue;
                const double distance = hypot(x-cx, y-cy);
                if (distance > layout.r+0.8 && distance <= extent+1.5 && x > x0+layout.symbolRight &&
                    x < x0+layout.cw) {
                  // Outside the ring only the wedge is drawn.
                  if (y > y0 && y < top+33) { sumX += x-cx; sumY += y-cy; ++wedgePixels; }
                } else if (distance >= 3 && distance <= layout.r-2.2) {
                  sectorX += x-cx; sectorY += y-cy; ++sectorPixels;
                }
              }
            }
            // The whole compass lies within half the box of its centre: right
            // of the weather symbol, left of the column border, above the value.
            const double half = (2*layout.r+2+layout.wedge)/2.0;
            assert(x0+layout.boxX-half > x0+layout.symbolRight && x0+layout.boxX+half < x0+layout.cw);
            assert(top+layout.boxY-half >= y0 && top+layout.boxY+half < top+33);
            for (int y = y0+1; y < top+33; ++y)
              for (int x = x0+layout.symbolRight+1; x < x0+layout.cw; ++x)
                assert(!dark(page, x, y) || (fabs(x-(x0+layout.boxX)) <= half+1 &&
                                             fabs(y-(top+layout.boxY)) <= half+1));  // one pixel of rounding
            if (r == 1) {
              // All-round site: a bold ring, and the wedge at the reported bearing.
              assert(wedgePixels >= 12);
              assert(apart(bearing(sumX, sumY), cell.direction) < 16);
              // Solid along its axis, from just outside the rim to its base.
              const double a = cell.direction*3.14159265358979323846/180;
              for (int reach = layout.r+3; reach < layout.r+layout.wedge; ++reach)
                assert(dark(page, cx+int(lround(reach*sin(a))), cy-int(lround(reach*cos(a)))));
            } else if (!pass) {
              // One sector of 22.5 degrees: filled around its centre bearing
              // and nowhere on the opposite side.
              assert(sectorPixels >= (layout.r == 9 ? 3 : 6));
              assert(apart(bearing(sectorX, sectorY), sector*22.5) < 9);
              const double a = (sector*22.5+180)*3.14159265358979323846/180;
              const int reach = layout.r-3;
              assert(!dark(page, cx+int(lround(reach*sin(a))), cy-int(lround(reach*cos(a)))));
            }
          }
        }
        // The dotted separators carry nothing but their dots: no compass,
        // symbol or value crosses a column border.
        for (int column = 1; column < layout.columns; ++column) {
          const int x = layout.x0 + column*layout.cw;
          if (layout.kind == flat::SitesPageKind::Ahead && column == 4) continue;  // solid day border
          for (int y = layout.top+1; y < layout.top + 2*rowHeight; ++y)
            if (y != layout.top+rowHeight)  // the dotted line between the rows
              assert(dark(page, x, y) == ((y-layout.top) % 3 == 0));
        }
      }
    }
    // Beside the largest weather symbols (thunderstorm, snow, fog) too: the
    // symbol alone, in a cell outside the limits, leaves the ring area free.
    for (const int code : {0, 2, 3, 45, 61, 71, 95}) {
      plan.rows[0].cells[0].weatherCode = int8_t(code);
      plan.rows[0].cells[0].flags = flat::SITE_CELL_WIND | flat::SITE_CELL_GUST;
      const Pixels page = show(layout.kind);
      const int rowHeight = std::min(64, (423-layout.top)/2);
      const int top = layout.top + (rowHeight-54)/2;
      // Nothing of the symbol right of its edge, where the compass box begins.
      for (int y = layout.top+1; y < top+33; ++y)
        for (int x = layout.x0+layout.symbolRight+1; x < layout.x0+layout.cw; ++x)
          assert(!dark(page, x, y));
    }
  }
}

static void checkSiteHourlyRender(const char* examples) {
  flat::Snapshot frame;
  strcpy(frame.station, "BEISPIEL");
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages = flat::HIDE_CLOUDS;
  frame.enabledGroups = flat::GROUP_SITES;
  frame.sites.enabled = frame.sites.stationValid = true;
  frame.sites.watched = 1;
  auto& row = frame.sites.today.rows[0];
  frame.sites.today.count = 1;
  strcpy(row.name, "Testgel\u00e4nde");
  row.hourly = 0;
  frame.sites.hourlyCount = 1;
  auto& detail = frame.sites.hourly[0];
  strcpy(detail.forecast.date, "2026-12-13");
  detail.latE6 = 47123456;
  detail.lonE6 = 11654321;
  detail.elevationM = 400;
  detail.fetchedAt = 1797163200;
  // Example WMO codes 09-20 h; the sun has set from 17 h in mid-December.
  const int8_t codes[flat::SITE_FORECAST_HOURS] = {0, 1, 2, 2, 3, 3, 61, 80, 3, 2, 1, 0};
  for (int i = 0; i < flat::SITE_FORECAST_HOURS; ++i) {
    auto& hour = detail.forecast.hours[i];
    hour.weatherCode = codes[i];
    hour.night = i >= 8;
    hour.launch.valid = true;
    hour.launch.speed = 12+5*sinf(i*0.4f);
    hour.launch.gust = hour.launch.speed+10+4*cosf(i*0.5f);
    hour.launch.direction = 240+i*5;
    hour.launchSource = i < 6 ? flat::ForecastSource::IconD2 : flat::ForecastSource::IconEU;
    for (int level = 0; level < flat::FORECAST_PROFILE_LEVELS; ++level) {
      auto& wind = hour.profile[level];
      wind.valid = true;
      wind.speed = 20+level*10+6*sinf(i*0.5f+level);
      wind.direction = 250+i*5+level*15;
      hour.profileSource[level] = flat::ForecastSource::IconD2;
    }
  }
  frame.manualPage = 0;
  const int pages = flat::displayPage(frame).pages;
  bool found = false;
  for (int page = 0; page < pages; ++page) {
    frame.manualPage = page;
    const auto selected = flat::displayPage(frame);
    if (selected.kind == flat::DisplayPageKind::Sites &&
        flat::sitesPagePosition(frame.sites, selected.sites).kind == flat::SitesPageKind::Diagram) {
      found = true;
      break;
    }
  }
  assert(found);
  const Pixels original = image(frame);
  assert(ink(original, 13, 5, 490, 30) > 500);
  assert(showsCentredTitle(original, 121, 267, "09"));
  assert(showsCentredTitle(original, 759, 267, "20"));
  assert(ink(original, 53, 57, 90, 22) > 100);
  assert(ink(original, 543, 57, 99, 22) > 100);
  assert(shows(original, 78, 449, 1, "0"));
  assert(shows(original, 54, 438, 1, "400 m"));
  {
    detail.utcOffset = 3600;
    const Pixels plain = image(frame);
    frame.sites.considerSunset = true;
    frame.forecast.sunsets.times[0] = 1797120000 + 16*3600 + 30*60;
    const Pixels sunset = image(frame);
    assert(keepsInk(plain, sunset));
    assert(sameArea(plain, sunset, 93, 82, 521, 190));
    assert(sameArea(plain, sunset, 93, 283, 521, 174));
    assert(!sameArea(plain, sunset, 614, 82, 58, 190));
    assert(!sameArea(plain, sunset, 672, 283, 115, 174));
    assert(sameArea(plain, sunset, 0, 0, 800, 82));
    if (examples) {
      std::ofstream output(std::string(examples)+"/stunden-sonnenuntergang.pbm", std::ios::binary);
      output << "P4\n800 480\n";
      for (uint8_t pixel : sunset) output.put(char(~pixel));
      assert(output.good());
    }
    frame.sites.considerSunset = false;
    detail.utcOffset = 0;
  }
  {
    // The legend samples show how each curve is drawn: all 3 px thick, the
    // ground wind solid, the four height winds told apart by their rhythm.
    // Runs of ink and gaps along the middle of the 34 px sample.
    const auto dark = [&](int x, int y) { return ink(original, x, y, 1, 1) == 1; };
    const auto rhythm = [&](int slot) {
      const int x = 20+slot*768/6;
      std::string runs;
      int length = 0;
      bool on = true;
      for (int px = x; px <= x+34; ++px) {
        const bool now = dark(px, 69);
        // Thickness: every inked column is 3 px high, no more.
        if (now) assert(dark(px, 68) && dark(px, 70) && !dark(px, 66) && !dark(px, 72));
        if (now == on) { ++length; continue; }
        runs += std::to_string(length) + (on ? "+" : "-");
        on = now;
        length = 1;
      }
      return runs;
    };
    // (the legend's ground sample carries the hour dot, checked on the curve below)
    const std::string dots = rhythm(2), shortDash = rhythm(3), longDash = rhythm(4), dashDot = rhythm(5);
    assert(dots.rfind("3+4-3+4-3+4-", 0) == 0);       // 500 m: square dots of 3 px, 4 px apart
    assert(shortDash.rfind("11+4-11+", 0) == 0);      // 1000 m: short dashes
    assert(longDash.rfind("22+5-", 0) == 0);          // 1500 m: long dashes
    assert(dashDot.rfind("15+3-5+3-", 0) == 0);       // 2000 m: dash, dot
    assert(dots != shortDash && shortDash != longDash && longDash != dashDot && dots != dashDot);
    // The curves themselves: the ground wind is a solid band 3 px high with
    // a dot of 9 px at every hour; the 500 m curve is clearly dotted.
    const auto xAt = [](int hour) { return 92+29+hour*58; };
    const auto column = [&](int x) {  // inked pixels of the diagram column
      int count = 0;
      for (int y = 128; y < 241; ++y) count += dark(x, y);
      return count;
    };
    for (int hour = 0; hour < flat::SITE_FORECAST_HOURS-1; ++hour)
      for (int x = xAt(hour)+6; x < xAt(hour+1)-5; ++x)
        assert(column(x) >= 3);  // never interrupted between two hours
    // Without the 500 m level the dotted curve and its legend entry are gone.
    detail.elevationM = 600;
    const Pixels higher = image(frame);
    detail.elevationM = 400;
    assert(ink(original, 92, 128, 696, 112) > ink(higher, 92, 128, 696, 112) + 250);
  }
  {
    // One weather symbol per hour column, between the legend and the curves.
    const auto cell = [](int hour) { return 92+hour*58; };
    for (int hour = 0; hour < flat::SITE_FORECAST_HOURS; ++hour)
      assert(ink(original, cell(hour), 80, 58, 44) > 40);
    auto& sample = detail.forecast.hours[5];
    sample.weatherCode = 95;
    const Pixels thunder = image(frame);
    assert(!sameArea(original, thunder, cell(5), 80, 58, 44));
    assert(sameArea(original, thunder, 0, 0, cell(5), 480));
    assert(sameArea(original, thunder, cell(6), 0, 800-cell(6), 480));
    assert(sameArea(original, thunder, 0, 127, 800, 353));  // wind curves and arrows kept
    sample.weatherCode = -1;  // not delivered: the report's "?" instead of a guessed symbol
    const Pixels unknown = image(frame);
    assert(shows(unknown, cell(5)+24, 94, 2, "?"));
    assert(ink(unknown, cell(5), 80, 58, 44) == ink(unknown, cell(5)+24, 94, 12, 16));
    sample.weatherCode = 3;
    sample.night = true;  // overcast looks the same by day and night
    assert(image(frame) == original);
    sample.night = false;
    auto& morning = detail.forecast.hours[0];
    morning.night = true;  // clear sky: moon instead of sun
    const Pixels moon = image(frame);
    assert(!sameArea(original, moon, cell(0), 80, 58, 44));
    assert(sameArea(original, moon, cell(1), 0, 800-cell(1), 480));
    morning.night = false;
    assert(image(frame) == original);
  }
  {
    // 13:10 at UTC+1: the columns 09-12 h are hatched in both panels, the
    // running 13 h column and the later ones are not.
    detail.utcOffset = 3600;
    const Pixels plain = image(frame);
    frame.now = 1797120000 + 12*3600 + 600;
    const Pixels past = image(frame);
    assert(keepsInk(plain, past));
    for (int hour = 0; hour < flat::SITE_FORECAST_HOURS; ++hour) {
      const int x = 93 + hour*58;
      if (hour < 4) {
        assert(hatched(plain, past, x, 82, 58, 190) && hatched(plain, past, x, 283, 58, 174));
      } else {
        assert(sameArea(plain, past, x, 82, 58, 190) && sameArea(plain, past, x, 283, 58, 174));
      }
    }
    assert(sameArea(plain, past, 0, 0, 800, 82));  // heading and legend
    if (examples) {
      std::ofstream output(std::string(examples)+"/fluggelaende-stunden-vergangen.pbm",
                           std::ios::binary);
      output << "P4\n800 480\n";
      for (uint8_t pixel : past) output.put(char(~pixel));
    }
    frame.now = 1797120000 + 86400 + 3600;  // the day after
    const Pixels over = image(frame);
    for (int hour = 0; hour < flat::SITE_FORECAST_HOURS; ++hour)
      assert(hatched(plain, over, 93 + hour*58, 82, 58, 190));
    frame.now = 1797120000 - 7200;  // the evening before
    assert(image(frame) == plain);
    frame.now = 0;
    detail.utcOffset = 0;
  }
  if (examples) {
    const auto save = [examples](const char* name, const Pixels& pixels) {
      std::ofstream output(std::string(examples)+"/"+name, std::ios::binary);
      output << "P4\n800 480\n";
      for (uint8_t pixel : pixels) output.put(char(~pixel));
    };
    save("fluggelaende-stunden.pbm", original);
    detail.elevationM = 550;
    save("fluggelaende-stunden-boden550.pbm", image(frame));
    detail.elevationM = 400;
  }
  {
    // Sources and age on the diagram. 11 h is the site's ground wind ("*"),
    // 12 h the station's wind ("**"): the mark stands beside the hour.
    const auto xAt = [](int hour) { return 92+29+hour*58; };
    detail.forecast.hours[2].launchBasis = flat::LaunchBasis::Ground;
    detail.forecast.hours[3].launchBasis = flat::LaunchBasis::Station;
    const Pixels marked = image(frame);
    assert(shows(marked, xAt(2)+13, 258, 1, "*") && shows(marked, xAt(3)+13, 258, 1, "**"));
    assert(keepsInk(original, marked));
    assert(sameArea(original, marked, 0, 0, 800, 250) && sameArea(original, marked, 0, 268, 800, 196));
    assert(sameArea(original, marked, 0, 250, xAt(2)+12, 18));
    // An hour without any wind has no mark: nothing stands in for it.
    detail.forecast.hours[3].launch.valid = false;
    const Pixels gap = image(frame);
    assert(ink(gap, xAt(3)+13, 258, 12, 8) == 0);
    detail.forecast.hours[3].launch.valid = true;
    // The site's forecast is older than three hours: its last values stay
    // and are drawn pale - symbols, curves, dots and arrows - while frame,
    // axes, labels and marks stay black. The 12 h wind is the station's
    // fresh one and stays black.
    row.localOld = true;
    for (int i = 0; i < flat::SITE_FORECAST_HOURS; ++i)
      detail.forecast.hours[i].launchOld = i != 3;
    const Pixels pale = image(frame);
    const auto dark = [](const Pixels& pixels, int x, int y) {
      return !(pixels[y*100+x/8] & (0x80 >> (x%8)));
    };
    for (int y = 47; y < 460; ++y)  // below the heading, pale only takes ink away
      for (int x = 0; x < 800; ++x) assert(!dark(pale, x, y) || dark(marked, x, y));
    // Weather symbols: every left-out pixel of the pattern is white.
    for (int y = 84; y < 122; ++y)
      for (int x = 93; x < 788; ++x)
        if (flat::renderFadeGap(x, y)) assert(!dark(pale, x, y));
    assert(ink(pale, 93, 84, 695, 38)*100 >= ink(marked, 93, 84, 695, 38)*60);
    assert(ink(pale, 93, 84, 695, 38) < ink(marked, 93, 84, 695, 38));
    // The hour dots of the launch wind: pale at 11 h, black at 12 h.
    const auto dot = [&](const Pixels& pixels, int hour) {
      int count = 0;
      for (int y = 128; y < 241; ++y)
        for (int x = xAt(hour)-4; x <= xAt(hour)+4; ++x)
          count += dark(pixels, x, y) && flat::renderFadeGap(x, y);
      return count;
    };
    assert(dot(marked, 2) > 10 && dot(marked, 3) > 10);
    assert(dot(pale, 3) >= 10 && dot(pale, 2) < dot(marked, 2));
    // Direction arrows of the height winds are pale, the labels are not.
    assert(ink(pale, 93, 283, 695, 174) < ink(marked, 93, 283, 695, 174));
    assert(sameArea(pale, marked, 0, 250, 800, 18));   // hour labels and marks
    assert(sameArea(pale, marked, 0, 283, 90, 174));   // height axis labels
    assert(sameArea(pale, marked, 0, 47, 800, 34));    // legend
    assert(!sameArea(pale, marked, 535, 33, 251, 8));  // "Stand ... aelter als 3 h: blass"
    // Over and old together: the hatch behind is full, the values pale.
    detail.utcOffset = 3600;
    frame.now = 1797120000 + 12*3600 + 600;
    const Pixels both = image(frame);
    for (int y = 47; y < 480; ++y)
      for (int x = 0; x < 800; ++x) assert(!dark(pale, x, y) || dark(both, x, y));
    assert(hatched(pale, both, 93, 82, 58, 190) && sameArea(pale, both, 93+4*58, 82, 58, 190));
    if (examples) {
      std::ofstream output(std::string(examples)+"/fluggelaende-stunden-zeichen.pbm",
                           std::ios::binary);
      output << "P4\n800 480\n";
      for (uint8_t pixel : both) output.put(char(~pixel));
    }
    frame.now = 0;
    detail.utcOffset = 0;
    // No forecast of the site's own (only station hours): said in the heading.
    const int64_t fetched = detail.fetchedAt;
    detail.fetchedAt = 0;
    assert(!sameArea(image(frame), pale, 535, 33, 251, 8));
    detail.fetchedAt = fetched;
    row.localOld = false;
    for (auto& hour : detail.forecast.hours) {
      hour.launchOld = false;
      hour.launchBasis = flat::LaunchBasis::Model;
    }
    assert(image(frame) == original);
  }
  auto& at1500 = detail.forecast.hours[5].profile[2];
  const float originalDirection = at1500.direction;
  at1500.direction = 0;
  const Pixels turned1500 = image(frame);
  assert(sameArea(original, turned1500, 92, 127, 697, 115));
  assert(!sameArea(original, turned1500, 401, 328, 21, 21));
  at1500.direction = originalDirection;
  const float originalSpeed = at1500.speed;
  at1500.speed += 3;
  assert(!sameArea(original, image(frame), 92, 127, 697, 115));
  at1500.speed = originalSpeed;
  detail.forecast.hours[5].launch.speed += 5;
  const Pixels changed = image(frame);
  assert(!sameArea(original, changed, 92, 127, 697, 115));
  assert(sameArea(original, changed, 92, 280, 697, 180));
  detail.forecast.hours[5].launch.direction = 90;
  assert(!sameArea(changed, image(frame), 389, 413, 21, 21));
  detail.forecast.hours[5].launch.valid = false;
  for (auto& hour : detail.forecast.hours)
    for (auto& level : hour.profile) level.valid = false;
  const Pixels missing = image(frame);
  assert(shows(missing, 396, 419, 1, "-"));
  checkBackground(frame);
  for (auto& hour : detail.forecast.hours) {
    hour.launch.valid = true;
    hour.launch.speed = 10;
    hour.launch.gust = 60;
  }
  const Pixels band = image(frame);
  assert(ink(band, 130, 172, 20, 8) == 10);  // exactly 1/16 grey, no dark fill
  for (auto& hour : detail.forecast.hours) {
    hour.profile[0].valid = true;
    hour.profile[0].speed = 25;
  }
  assert(ink(image(frame), 130, 193, 20, 1) > ink(band, 130, 193, 20, 1));
  detail.elevationM = 500;
  const Pixels at500 = image(frame);
  assert(shows(at500, 54, 430, 1, "500 m"));
  for (auto& hour : detail.forecast.hours) {
    hour.profile[0].speed = 500;
    hour.profile[0].direction = 180;
  }
  assert(image(frame) == at500);  // a 500 m layer at terrain level is not a separate wind
  detail.elevationM = 550;
  const Pixels at550 = image(frame);
  assert(shows(at550, 54, 426, 1, "550 m"));
  assert(ink(at550, 130, 434, 20, 10) >= 20);  // below the 550 m surface is hatched
  assert(ink(at550, 142, 400, 6, 8) == 0);  // above surface, between arrow columns
  for (auto& hour : detail.forecast.hours) hour.profile[0].speed = 1;
  assert(image(frame) == at550);  // 500 m lies below the terrain's ground
  detail.elevationM = 2000;
  const Pixels at2000 = image(frame);
  assert(shows(at2000, 48, 314, 1, "2000 m"));
  for (auto& hour : detail.forecast.hours)
    for (auto& level : hour.profile) level.speed = 500;
  assert(image(frame) == at2000);
  frame.notice.visible = true;
  strcpy(frame.notice.text, "Testnachricht");
  assert(image(frame) != missing);
}

int main(int argc, char** argv) {
  checkSiteHourlyRender(argc > 1 ? argv[1] : nullptr);
  checkGroupLabels(argc > 1 ? argv[1] : nullptr);
  checkSitesIntroList(argc > 1 ? argv[1] : nullptr);
  checkReceptionRowEverywhere(argc > 1 ? argv[1] : nullptr);
  checkGroupNoteAndIdleCloud(argc > 1 ? argv[1] : nullptr);
  checkRefreshSignature();
  checkDhvPages(argc > 1 ? argv[1] : nullptr);
  checkSitesRender(argc > 1 ? argv[1] : nullptr);
  checkRoseRender(argc > 1 ? argv[1] : nullptr);
  checkSiteListRender(argc > 1 ? argv[1] : nullptr);
  checkSiteCompassGeometry(argc > 1 ? argv[1] : nullptr);
  checkPageBackground();
  checkReceptionHeaders();
  {
    flat::Snapshot clock;
    clock.config.widgets.forecast = false;
    clock.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    clock.config.widgets.clock = true;
    clock.elapsedMs = 30000;  // the clock follows the reception image
    assert(flat::displayPage(clock).kind == flat::DisplayPageKind::Clock);
    std::tm utc = {};
    utc.tm_year = 126;
    utc.tm_mon = 11;
    utc.tm_mday = 6;
    utc.tm_hour = 16;
    utc.tm_min = 25;
    clock.now = timegm(&utc);
    const Pixels shown = image(clock);
    strcpy(clock.station, "MUST NOT BE SHOWN");
    strcpy(clock.config.title, "MUST NOT BE SHOWN");
    strcpy(clock.updated, "23:59:59");
    assert(image(clock) == shown);
    clock.now += 20;
    assert(image(clock) == shown);
    clock.now += 40;
    assert(image(clock) != shown);
    checkBackground(clock);
    clock.now = 0;
    assert(image(clock) != shown);
    if (argc > 1) {
      clock.now = timegm(&utc);
      std::ofstream output(std::string(argv[1])+"/bedienung-uhr.pbm", std::ios::binary);
      const Pixels pixels = image(clock);
      output << "P4\n800 480\n";
      for (uint8_t byte : pixels) output.put(static_cast<char>(~byte));
      assert(output.good());
    }
  }
  {
    flat::Snapshot snapshot;
    snapshot.config.widgets.forecast = false;
    snapshot.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    // The station overview is in no rotation; only the 10 s press shows it.
    snapshot.manualPage = 2;
    assert(flat::displayPage(snapshot).kind != flat::DisplayPageKind::Status);
    snapshot.statusPage = true;
    assert(flat::displayPage(snapshot).kind == flat::DisplayPageKind::Status);
    strcpy(snapshot.station, "Teststation");
    strcpy(snapshot.status.wifiSsid, "Test-WLAN");
    strcpy(snapshot.status.wifiIp, "192.168.1.50");
    snapshot.status.wifiConnected = true;
    snapshot.status.wifiRssi = -65;
    snapshot.status.receiveProtocols = 7;
    snapshot.status.radioAvailable = true;
    snapshot.status.signal[0].received = true;
    snapshot.status.signal[0].rssi = -95;
    snapshot.status.signal[0].snr = 6;
    snapshot.status.signal[0].ageMs = 10000;
    const Pixels connected = image(snapshot);
    snapshot.config.background = flat::DisplayBackground::Black;
    const Pixels dark = image(snapshot);
    for (size_t i = 0; i < connected.size(); ++i) {
      const size_t x = i%100*8, y = i/100;
      // The settings summary itself names the selected background.
      if (x >= 416 && y >= 413 && y < 421) continue;
      assert(connected[i] == static_cast<uint8_t>(~dark[i]));
    }
    snapshot.config.background = flat::DisplayBackground::White;
    {
      // What the button does on this page stands on it permanently: one
      // inverted line between the values and the footer.
      Pixels inverted = connected;
      for (auto& byte : inverted) byte = uint8_t(~byte);
      const char* hint = "Doppelklick: Jetzt aktualisieren | Einfachklick: verlassen";
      assert(shows(inverted, 16, 449, 1, hint));
      // The bar is its own: black between the last value row and the footer rule.
      assert(ink(connected, 8, 444, 784, 4) == 784*4 && ink(connected, 8, 458, 784, 3) == 784*3);
      assert(ink(connected, 0, 440, 800, 4) == 0 && ink(connected, 0, 461, 800, 3) == 0);
      // Without a request nothing follows the hint.
      assert(ink(inverted, 16+int(strlen(hint))*6, 449, 400, 8) == 0);
      // The footer names the same gestures.
      assert(shows(connected, 14, 470, 1, "1x verlassen | 2x aktualisieren | 3x Automatik"));
      // A request and what became of it follow the hint; the values above
      // and the footer stay as they are.
      const struct { flat::RefreshNote note; uint8_t pending, blocked; const char* text; } states[] = {
          {flat::RefreshNote::Running, flat::REFRESH_WEATHER | flat::REFRESH_SITES |
               flat::REFRESH_WIDGETS | flat::REFRESH_DHV, 0,
           " | angefordert, laeuft: Wetter Gelaende Widgets DHV-XC"},
          {flat::RefreshNote::Running, flat::REFRESH_WIDGETS, flat::REFRESH_WEATHER | flat::REFRESH_SITES,
           " | angefordert, laeuft: Widgets | gesperrt: Wetter Gelaende"},
          {flat::RefreshNote::Finished, 0, 0, " | Abrufe ausgefuehrt"},
          {flat::RefreshNote::Finished, 0, flat::REFRESH_DHV, " | Abrufe ausgefuehrt | gesperrt: DHV-XC"},
          {flat::RefreshNote::NoWifi, 0, 0, " | nicht moeglich: kein WLAN / keine Uhrzeit"}};
      for (const auto& state : states) {
        snapshot.status.refresh.note = state.note;
        snapshot.status.refresh.pending = state.pending;
        snapshot.status.refresh.blocked = state.blocked;
        Pixels page = image(snapshot);
        assert(sameArea(page, connected, 0, 0, 800, 444) && sameArea(page, connected, 0, 461, 800, 19));
        for (auto& byte : page) byte = uint8_t(~byte);
        assert(shows(page, 16, 449, 1, hint));
        assert(shows(page, 16+int(strlen(hint))*6, 449, 1, state.text));
        assert(16+int(strlen(hint)+strlen(state.text))*6 <= 784);
      }
      if (argc > 1) {
        // The overview as it looks while a request runs, for the manual.
        snapshot.status.refresh.note = flat::RefreshNote::Running;
        snapshot.status.refresh.pending = flat::REFRESH_SITES | flat::REFRESH_DHV;
        snapshot.status.refresh.blocked = 0;
        strcpy(snapshot.status.firmware, "0.7.5-flat.42");
        const Pixels sample = image(snapshot);
        snapshot.status.firmware[0] = '\0';
        std::ofstream output(std::string(argv[1])+"/stationsuebersicht.pbm", std::ios::binary);
        output << "P4\n800 480\n";
        for (uint8_t byte : sample) output.put(static_cast<char>(~byte));
        assert(output.good());
      }
      // The longest possible line is cut with "..." inside the bar, never drawn past it.
      snapshot.status.refresh.note = flat::RefreshNote::Running;
      snapshot.status.refresh.pending = snapshot.status.refresh.blocked = 15;
      Pixels longest = image(snapshot);
      assert(sameArea(longest, connected, 0, 0, 800, 444) && sameArea(longest, connected, 0, 461, 800, 19));
      assert(ink(longest, 0, 444, 8, 17) == 0 && ink(longest, 792, 444, 8, 17) == 0);
      for (auto& byte : longest) byte = uint8_t(~byte);
      assert(shows(longest, 16, 449, 1, hint));
      snapshot.status.refresh = flat::RefreshStatus();
      // With radar and OGN notes in the banner the hint keeps its place and
      // the notes theirs.
      flat::Snapshot receiving = snapshot;
      receiving.targetCount = 2;
      strcpy(receiving.targets[0].id, "ABCDE0");
      strcpy(receiving.targets[1].id, "ABCDE1");
      const Pixels noted = image(receiving);
      assert(!sameArea(noted, connected, 0, 0, 520, 54));
      assert(sameArea(noted, connected, 0, 444, 800, 36));
      // No other page carries the hint.
      flat::Snapshot other = snapshot;
      other.statusPage = false;
      other.config.widgets.clock = true;
      other.config.widgets.slots[0].station = 47800;
      other.manualPage = 0;
      for (int i = 0, pages = flat::displayPage(other).pages; i < pages; ++i) {
        other.manualPage = i;
        if (flat::displayGroup(flat::displayPage(other).kind)) continue;
        Pixels page = image(other);
        for (auto& byte : page) byte = uint8_t(~byte);
        assert(!shows(page, 16, 449, 1, hint));
      }
    }
    snapshot.status.wifiConnected = false;
    assert(image(snapshot) != connected);
    snapshot.status.wifiConnected = true;
    snapshot.status.wifiRssi = -85;
    assert(image(snapshot) != connected);
    snapshot.status.wifiRssi = -65;
    snapshot.status.receiveProtocols = 1;
    assert(image(snapshot) != connected);
    snapshot.status.receiveProtocols = 7;
    snapshot.status.signal[0].ageMs = flat::TARGET_TTL_MS;
    assert(image(snapshot) != connected);
    snapshot.status.signal[0].ageMs = 10000;
    snapshot.status.aircraftCount = 3;
    assert(image(snapshot) != connected);
    snapshot.status.aircraftCount = 0;
    snapshot.status.weatherStations = 1;
    assert(image(snapshot) != connected);
    snapshot.manualPage = -1;
    snapshot.statusPage = false;
    const Pixels automatic = image(snapshot);
    snapshot.status.weatherStations = 10;
    assert(image(snapshot) == automatic);
  }
  {
    flat::Snapshot ogn;
    ogn.config.widgets.forecast = false;
    ogn.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    ogn.now = 1728043230;
    ogn.elapsedMs = 30000;  // with reception: the OGN page after the group image
    const Pixels empty = image(ogn);
    ogn.config.ogn[0].enabled = true;
    strcpy(ogn.config.ogn[0].callsign, "FLRABC123");
    strcpy(ogn.config.favorites[0].match, "FLARM:ABC123");
    strcpy(ogn.config.favorites[0].label, "SYNTHETIC");
    flat::collectOgnFavorites(ogn);
    assert(image(ogn) == empty);
    ogn.ogn[0].available = ogn.ogn[0].hasAltitude = true;
    ogn.ogn[0].timestamp = ogn.now-30;
    ogn.ogn[0].altitude = 1524;
    flat::collectOgnFavorites(ogn);
    const Pixels online = image(ogn);
    assert(ogn.ognCount == 1 && online != empty);
    checkBackground(ogn);
    {
      std::array<uint8_t, flat::MAP_STRIDE*flat::MAP_HEIGHT> map = {};
      ogn.ogn[0].lat = 50;
      ogn.ogn[0].lon = 8;
      ogn.map.pixels = map.data();
      ogn.map.view = flat::favoriteMap(50, 8);
      const Pixels marker = image(ogn);
      const auto point = flat::mapPixel(ogn.map.view, 50, 8);
      const int mx = 14+int(std::lround(point.x)), my = 94+int(std::lround(point.y));
      flat::MapPlaces places;
      places.count = 1;
      places.items[0].x = int16_t(std::lround(point.x));
      places.items[0].y = int16_t(std::lround(point.y));
      strcpy(places.items[0].name, "Ort unter Pilot");
      ogn.map.places = &places;
      strcpy(ogn.map.error, "Letzter Kartenstand");
      map.fill(0xff); // dark, dense roads must never swallow the pilot or its number
      const Pixels dense = image(ogn);
      assert(sameArea(marker, dense, mx-10, my-10, 21, 21));
      const auto white = [&](int px, int py) {
        return (dense[py*100+px/8] & (0x80 >> (px & 7))) != 0;
      };
      assert(white(mx+11, my+3)); // white halo separates the solid black badge
      assert(!white(mx+7, my+3));
      int numberInk = 0;
      for (int dy = -4; dy < 4; ++dy)
        for (int dx = -3; dx < 3; ++dx) numberInk += white(mx+dx, my+dy);
      assert(numberInk >= 5 && numberInk < 30); // readable white number on black
      checkBackground(ogn);
      ogn.config.ogn[1] = ogn.config.ogn[0];
      strcpy(ogn.config.ogn[1].callsign, "FLRDEF456");
      ogn.ogn[1] = ogn.ogn[0];
      flat::collectOgnFavorites(ogn);
      for (bool reverse : {false, true}) {
        ogn.ognOrder[0] = reverse ? 1 : 0;
        ogn.ognOrder[1] = reverse ? 0 : 1;
        for (int selected : {0, 1}) {
          ogn.ognFavorite = selected;
          const Pixels overlap = image(ogn);
          ogn.ogn[1-selected].lon += 0.02;
          const Pixels alone = image(ogn);
          assert(sameArea(overlap, alone, mx-14, my-14, 29, 29));
          ogn.ogn[1-selected].lon -= 0.02;
        }
      }
      ogn.config.ogn[1].enabled = false;
      ogn.ognFavorite = -1;
      flat::collectOgnFavorites(ogn);
      ogn.map.places = nullptr;
      ogn.map.error[0] = '\0';
      map.fill(0);
      ogn.ogn[0].lon += 0.01;
      const Pixels moved = image(ogn);
      assert(!sameArea(marker, moved, 20, 120, 330, 290));
      ogn.ogn[0].available = false;
      const Pixels hidden = image(ogn);
      ogn.ogn[0].lon += 0.01;
      assert(sameArea(hidden, image(ogn), 20, 120, 330, 290));
      ogn.ogn[0].available = true;
      ogn.map = flat::MapImage();
    }
    ogn.ogn[0].altitude = 0;
    assert(image(ogn) != online);
    ogn.ogn[0].hasAltitude = false;
    assert(image(ogn) != online);
    ogn.targetCount = 1;
    const auto compact = flat::makeLayout(ogn, 0);
    assert(compact.rowHeight == 198);
    checkBackground(ogn);
    ogn.targetCount = 0;
    ogn.now += 150;
    flat::collectOgnFavorites(ogn);
    assert(ogn.ognCount == 0 && image(ogn) == empty);
  }
  char encoded[32];
  flat::panelText(encoded, sizeof(encoded), "\xc3\x84\xc3\x96\xc3\x9c\xc3\xa4\xc3\xb6\xc3\xbc\xc3\x9f\xc2\xb0",
                  flat::PanelEncoding::Latin1);
  assert(!memcmp(encoded, "\xc4\xd6\xdc\xe4\xf6\xfc\xdf\xb0", 9));
  flat::panelText(encoded, sizeof(encoded), "\xc3", flat::PanelEncoding::Fixed);
  assert(!strcmp(encoded, "?"));
  LegacyDisplayConfigV3 legacy = {};
  legacy.version = 3;
  legacy.enabled = true;
  strcpy(legacy.title, "Alpenblick");
  strcpy(legacy.favorites[0].match, "FANET:ABC123");
  strcpy(legacy.favorites[0].label, "Pilot");
  legacy.protocols = 5;
  legacy.targetTypes = 3;
  legacy.favoritesOnly = true;
  legacy.widgets.slots[11].station = 47800;
  legacy.widgets.slots[11].style = 3;
  legacy.widgets.intervalSeconds = 60;
  legacy.widgets.radarSlot = 12;
  legacy.widgets.grid = true;
  legacy.widgets.forecast = false;
  auto config = loadConfig(&legacy, sizeof(legacy));
  assert(config.version == 10 && config.enabled &&
         config.background == flat::DisplayBackground::White);
  assert(config.widgets.forecastView == flat::ForecastView::Periods);
  assert(!strcmp(config.title, legacy.title));
  assert(!memcmp(config.favorites, legacy.favorites, sizeof(legacy.favorites)));
  for (int i = 6; i < flat::FAVORITES; ++i) assert(!config.favorites[i].match[0]);
  assert(config.protocols == 5 && config.targetTypes == 3 && config.favoritesOnly);
  assert(!config.radarWeather);
  assert(!memcmp(config.widgets.slots, legacy.widgets.slots, sizeof(config.widgets.slots)));
  assert(config.widgets.intervalSeconds == 60 && config.widgets.radarSlot == 12);
  assert(config.widgets.grid && !config.widgets.forecast);
  assert(config.widgets.hiddenPages == flat::HIDE_CLOUDS);
  LegacyDisplayConfigV5 old = {};
  old.enabled = config.enabled;
  memcpy(old.favorites, config.favorites, sizeof(old.favorites));
  memcpy(old.title, config.title, sizeof(old.title));
  old.protocols = config.protocols;
  old.targetTypes = config.targetTypes;
  old.favoritesOnly = config.favoritesOnly;
  old.radarWeather = config.radarWeather;
  old.widgets = config.widgets;
  old.widgets.clock = true; // Simulate nonzero padding in pre-clock settings.
  for (auto mode : {flat::DisplayBackground::White, flat::DisplayBackground::Black,
                    flat::DisplayBackground::Alternating}) {
    old.version = mode == flat::DisplayBackground::Alternating ? 5 : 4;
    old.background = mode;
    const auto migrated = loadConfig(&old, sizeof(old));
    assert(migrated.version == 10 && migrated.background == mode);
    assert(!migrated.widgets.clock);
    assert(migrated.widgets.hiddenPages == flat::HIDE_CLOUDS);
    assert(migrated.widgets.slots[11].station == 47800);
    assert(!strcmp(migrated.favorites[0].label, "Pilot"));
    assert(!migrated.ogn[0].enabled && !migrated.ogn[0].callsign[0]);
  }
  config.ogn[0].enabled = true;
  strcpy(config.ogn[0].callsign, "FNTABC123");
  config.background = flat::DisplayBackground::Alternating;
  config.widgets.forecastView = flat::ForecastView::Alternating;
  config.widgets.clock = true;
  config.widgets.slots[11].provider = 2;
  const auto restored = loadConfig(&config, sizeof(config));
  assert(restored.background == flat::DisplayBackground::Alternating &&
         restored.widgets.forecastView == flat::ForecastView::Alternating);
  assert(restored.widgets.slots[11].station == 47800);
  assert(restored.widgets.slots[11].provider == 2);
  assert(restored.version == 10 && restored.widgets.clock && restored.ogn[0].enabled &&
         !strcmp(restored.ogn[0].callsign, "FNTABC123"));
  auto v9 = config;
  v9.version = 9;
  v9.widgets.slots[11].provider = 255;
  assert(loadConfig(&v9, sizeof(v9)).widgets.slots[11].provider == 0);
  // The bits of the former image switches survive a reload untouched.
  config.widgets.hiddenPages |= 4 | 8;
  assert(loadConfig(&config, sizeof(config)).widgets.hiddenPages == (flat::HIDE_CLOUDS | 4 | 8));
  LegacyDisplayConfigV8 oldV8 = {};
  oldV8.version = 6;
  oldV8.enabled = config.enabled;
  memcpy(oldV8.favorites, config.favorites, sizeof(oldV8.favorites));
  memcpy(oldV8.title, config.title, sizeof(oldV8.title));
  oldV8.protocols = config.protocols;
  oldV8.targetTypes = config.targetTypes;
  oldV8.favoritesOnly = config.favoritesOnly;
  oldV8.radarWeather = config.radarWeather;
  oldV8.widgets = config.widgets;
  oldV8.background = config.background;
  memcpy(oldV8.ogn, config.ogn, sizeof(oldV8.ogn));
  const auto migratedV6 = loadConfig(&oldV8, sizeof(oldV8));
  assert(migratedV6.version == 10 && !migratedV6.widgets.clock);
  assert(migratedV6.ogn[0].enabled && migratedV6.widgets.slots[11].station == 47800);
  oldV8.version = 7;
  oldV8.widgets.hiddenPages = 255;  // old tail padding may contain arbitrary data
  const auto migratedV7 = loadConfig(&oldV8, sizeof(oldV8));
  assert(migratedV7.version == 10 && migratedV7.widgets.hiddenPages == flat::HIDE_CLOUDS);
  oldV8.widgets.forecast = true;
  assert(loadConfig(&oldV8, sizeof(oldV8)).widgets.hiddenPages == 0);
  LegacyDisplayConfigV2 v2 = {};
  v2.version = 2;
  strcpy(v2.title, "Alt");
  assert(!strcmp(loadConfig(&v2, sizeof(v2)).title, "Alt"));
  LegacyDisplayConfig v1 = {};
  v1.version = 1;
  strcpy(v1.favorites[0].label, "Alt");
  assert(!strcmp(loadConfig(&v1, sizeof(v1)).favorites[0].label, "Alt"));
  flat::Snapshot snapshot;
  // Automatic rotation: reception image, weather image, forecast, clouds.
  snapshot.elapsedMs = 60000;
  assert(flat::displayPage(snapshot).kind == flat::DisplayPageKind::Forecast);
  snapshot.forecast.available = true;
  snapshot.forecast.error[0] = '\0';
  std::tm clock = {};
  clock.tm_year = 126;
  clock.tm_mon = 11;
  clock.tm_mday = 5;
  snapshot.now = timegm(&clock);
  for (auto& day : snapshot.forecast.days) {
    strcpy(day.date, "2026-12-05");
    day.d2Hours = day.expectedHours = 24;
    day.low = 12;
    day.high = 25;
    day.wind = 12;
    day.gust = 25;
    day.code = 3;
    for (int i = 0; i < 3; ++i) {
      day.weatherCodes[i] = i == 1 ? 2 : 3;
      day.winds[i].valid = true;
      day.winds[i].speed = 10;
      day.winds[i].gust = 20;
      day.winds[i].direction = 90;
    }
    const uint8_t cloudValues[3][6] = {{75, 100, 50, 25, 0, 0},
                                     {0, 0, 50, 75, 50, 0},
                                     {0, 25, 25, 50, 100, 75}};
    for (int i = 0; i < 6; ++i) {
      day.clouds[i].source = flat::ForecastSource::IconD2;
      for (int layer = 0; layer < 3; ++layer) {
        day.clouds[i].valid[layer] = true;
        day.clouds[i].cover[layer] = cloudValues[layer][i];
      }
    }
  }
  if (argc == 2) writeExamples(snapshot, argv[1]);
  {
    flat::Snapshot manual = snapshot;
    manual.manualPage = 0;
    // Without reception there is no radar page; the first page is the group image.
    assert(flat::displayPage(manual).kind == flat::DisplayPageKind::ReceptionIntro);
    const Pixels emptyRadar = image(manual);
    assert(emptyRadar != image(snapshot));
    manual.targetCount = 1;
    strcpy(manual.targets[0].id, "ABC123");
    manual.targets[0].lat = manual.lat;
    manual.targets[0].lon = manual.lon;
    assert(flat::displayPage(manual).kind == flat::DisplayPageKind::Radar);
    const Pixels occupiedRadar = image(manual);
    assert(occupiedRadar != emptyRadar);
    flat::Snapshot automatic = manual;
    automatic.manualPage = -1;
    automatic.elapsedMs = 30000;  // reception round: group image, then the radar
    assert(image(automatic) == occupiedRadar);
    manual.manualPage = 3;  // radar, reception image, weather image, forecast
    assert(flat::displayPage(manual).kind == flat::DisplayPageKind::Forecast);
    const Pixels forecastWithReception = image(manual);
    assert(forecastWithReception != occupiedRadar);
    manual.targetCount = 0;
    manual.manualPage = 2;  // the radar page has gone: reception image, weather image, forecast
    assert(flat::displayPage(manual).kind == flat::DisplayPageKind::Forecast);
    assert(sameArea(image(manual), forecastWithReception, 0, 54, 800, 410));
    manual.elapsedMs = 120000;
    assert(sameArea(image(manual), forecastWithReception, 0, 54, 800, 410));
    manual.forecast.days[0].winds[1].speed += 25;
    assert(image(manual) != forecastWithReception);
    manual.notice.visible = true;
    strcpy(manual.notice.text, "Nachricht");
    automatic = manual;
    automatic.manualPage = -1;
    assert(image(manual) == image(automatic));
  }
  for (auto view : {flat::ForecastView::Daily, flat::ForecastView::Periods}) {
    snapshot.config.widgets.forecastView = view;
    const Pixels original = image(snapshot);
    flat::Snapshot changed = snapshot;
    changed.forecast.days[0].code = 95;
    assert((image(changed) != original) == (view == flat::ForecastView::Daily));
    changed = snapshot;
    changed.forecast.days[0].weatherCodes[1] = 45;
    assert((image(changed) != original) == (view == flat::ForecastView::Periods));
    changed = snapshot;
    changed.forecast.days[0].winds[1].direction = 270;
    changed.forecast.days[0].winds[1].speed = 35;
    assert(image(changed) != original);
    changed.forecast.days[0].winds[1].valid = false;
    assert(image(changed) != image(snapshot));
    checkBackground(snapshot);
  }
  for (auto view : {flat::ForecastView::Daily, flat::ForecastView::Periods}) {
    // Weather report: a 09/12/18 h slot is hatched once its hour is over, on
    // the forecast's own date and local time only.
    snapshot.config.widgets.forecastView = view;
    const bool daily = view == flat::ForecastView::Daily;
    const Pixels original = image(snapshot);
    flat::Snapshot later = snapshot;
    strcpy(later.forecast.days[1].date, "2026-12-06");
    strcpy(later.forecast.days[2].date, "2026-12-07");
    const Pixels plain = image(later);
    const auto slot = [&](const Pixels& pixels, int day, int index, bool marked) {
      const int x = 14+day*263+16, y = (daily ? 306+index*34 : 208+index*68)-2;
      const int height = daily ? 33 : 67;
      return marked ? hatched(plain, pixels, x, y, 216, height) :
          sameArea(plain, pixels, x, y, 216, height);
    };
    later.now += 12*3600 + 1800;  // 12:30
    Pixels past = image(later);
    assert(keepsInk(plain, past));
    assert(slot(past, 0, 0, true) && slot(past, 0, 1, false) && slot(past, 0, 2, false));
    for (int day = 1; day < 3; ++day)
      for (int index = 0; index < 3; ++index) assert(slot(past, day, index, false));
    const auto unmarked = [&](const Pixels& pixels) {
      for (int day = 0; day < 3; ++day)
        for (int index = 0; index < 3; ++index)
          if (!slot(pixels, day, index, false)) return false;
      return true;
    };
    later.forecast.utcOffset = -3*3600;  // 09:30 at the forecast's place
    assert(unmarked(image(later)));
    later.forecast.utcOffset = 7200;     // 14:30 there
    past = image(later);
    assert(slot(past, 0, 1, true) && slot(past, 0, 2, false));
    later.forecast.utcOffset = 12*3600;  // 00:30 of the next day there
    past = image(later);
    assert(slot(past, 0, 2, true) && slot(past, 1, 0, false));
    later.now = 0;
    assert(unmarked(image(later)));
    assert(image(snapshot) == original);
  }
  snapshot.config.widgets.forecastView = flat::ForecastView::Periods;
  {
    // Cloud page: only the hour heading of a column that is over is hatched;
    // the cells stay the raster of the cover.
    flat::Snapshot clouds = snapshot;
    clouds.elapsedMs = 90000;
    assert(flat::displayPage(clouds).kind == flat::DisplayPageKind::Clouds);
    const Pixels plain = image(clouds);
    clouds.now += 11*3600 + 1800;  // 11:30: the 09 h column is over, 11 h is running
    assert(flat::cloudForecastDay(clouds.forecast, clouds.now) == 0);
    const Pixels past = image(clouds);
    assert(keepsInk(plain, past));
    assert(hatched(plain, past, 174, 170, 100, 30));
    assert(sameArea(plain, past, 274, 170, 526, 30));
    assert(sameArea(plain, past, 0, 200, 800, 280));
  }
  {
    snapshot.elapsedMs = 90000;
    assert(flat::displayPage(snapshot).kind == flat::DisplayPageKind::Clouds);
    const Pixels original = image(snapshot);
    for (int row = 0; row < 3; ++row)
      for (int y = 240+row*60; y < 260+row*60; ++y)
        for (int x = 18; x < 162; ++x)
          assert(original[y*100+x/8] & (0x80 >> (x%8)));
    flat::Snapshot changed = snapshot;
    {
      changed.forecast.days[0].clouds[0].cover[2] = 100;
      assert(image(changed) != original);
      changed.forecast.days[0].clouds[0].cover[2] = 0;
      changed.forecast.days[0].clouds[0].valid[2] = false;
      assert(image(changed) != original);
      changed.forecast.days[0].clouds[0].valid[2] = true;
      for (int percent : {0, 25, 50, 75, 100}) {
        changed.forecast.days[0].clouds[0].cover[2] = percent;
        const Pixels shaded = image(changed);
        int blackPixels = 0;
        for (int y = 205; y < 221; ++y)
          for (int x = 176; x < 192; ++x)
            blackPixels += !(shaded[y*100+x/8] & (0x80 >> (x%8)));
        assert(blackPixels == percent*256/100);
      }
    }
    checkBackground(snapshot);
    snapshot.forecast.days[1].clouds[0].cover[2] = 0;
    snapshot.now += 12*3600-1;
    const Pixels beforeNoon = image(snapshot);
    const auto morningKey = flat::displayPageKey(snapshot, flat::Layout());
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 0);
    ++snapshot.now;
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 1);
    assert(image(snapshot) != beforeNoon);
    assert(flat::displayPageKey(snapshot, flat::Layout()) != morningKey);
    snapshot.elapsedMs += 120000;
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 1);
    snapshot.forecast.utcOffset = -3600;
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 0);
    snapshot.forecast.utcOffset = 0;
    snapshot.now += 12*3600;
    flat::rollForecast(snapshot.forecast, snapshot.now);
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 0);
  }
  snapshot.elapsedMs = 60000;
  snapshot.forecast.available = false;
  checkBackground(snapshot);
  snapshot.notice.visible = true;
  strcpy(snapshot.notice.text, "Nachricht");
  checkBackground(snapshot);
  strcpy(snapshot.notice.text, "\xc3\x84\xc3\x96\xc3\x9c\xc3\xa4\xc3\xb6\xc3\xbc\xc3\x9f\xc2\xb0");
  const Pixels accented = image(snapshot);
  strcpy(snapshot.notice.text, "????????");
  assert(image(snapshot) != accented);
  const char* glyphs[] = {"\xc3\x84", "\xc3\x96", "\xc3\x9c", "\xc3\xa4",
                          "\xc3\xb6", "\xc3\xbc", "\xc3\x9f", "\xc2\xb0"};
  const uint8_t cp437[] = {142, 153, 154, 132, 148, 129, 225, 248};
  snapshot.notice.text[0] = '\0';
  const Pixels emptyNotice = image(snapshot);
  for (int i = 0; i < 8; ++i) {
    Pixels expected = emptyNotice;
    PanelCanvas canvas(expected.data());
    canvas.cp437(true);
    canvas.drawChar(382, 226, cp437[i], 0x0000, 0xFFFF, 6);
    strcpy(snapshot.notice.text, glyphs[i]);
    assert(image(snapshot) == expected);
  }
  snapshot.notice.visible = false;
  snapshot.config.widgets.slots[0].station = 47800;
  std::array<uint8_t, flat::WIDGET_WIDTH*flat::WIDGET_HEIGHT> widget;
  widget.fill(254);
  widget[100] = 1;
  snapshot.widgets[0].pixels = widget.data();
  checkBackground(snapshot);
  snapshot.targetCount = 1;
  strcpy(snapshot.targets[0].id, "ABC123");
  checkBackground(snapshot);
}
