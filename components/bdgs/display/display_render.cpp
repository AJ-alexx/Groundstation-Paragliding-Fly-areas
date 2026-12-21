#include "display_render.h"

#include <Fonts/FlatSansBold12pt.h>
#include <Fonts/FlatSansBold18pt.h>
#include <Fonts/FlatSansBold24pt.h>
#include "panel_text.h"
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace flat {

uint64_t displayFrameSignature(const uint8_t* pixels, const Snapshot& snapshot) {
  const bool timestamp = !snapshot.notice.visible &&
      displayPage(snapshot).kind != DisplayPageKind::Clock &&
      !receptionHeader(snapshot).radarCount;
  uint64_t hash = 14695981039346656037ULL;
  for (size_t i = 0; i < 48000; ++i) {
    // "Stand" remains the time of the last real refresh, not its sole trigger.
    const bool stamp = timestamp && i/100 >= 33 && i/100 < 41 &&
        i%100 >= 70 && i%100 < 77;
    hash ^= stamp ? 0 : pixels[i];
    hash *= 1099511628211ULL;
  }
  return hash;
}

static constexpr uint16_t BLACK = 0x0000, WHITE = 0xFFFF;

// A last value older than three hours is drawn pale: what is drawn through
// this goes to the panel with every fourth black pixel left out, in a fine
// pattern in which no two gaps touch, so every stroke of a symbol or a large
// digit stays recognisable. Only the value itself is thinned, never its
// background, so it differs from the diagonal hatch behind hours that are
// over and stands on that hatch as well. Text in the small font is too fine
// to be thinned and stays black next to its pale value.
bool renderFadeGap(int x, int y) {
  return (((x + 2*y) % 4) + 4) % 4 == 0;
}
namespace {
class FadedGfx : public Adafruit_GFX {
 public:
  explicit FadedGfx(Adafruit_GFX& target)
      : Adafruit_GFX(target.width(), target.height()), target_(target) { setTextWrap(false); }
  void drawPixel(int16_t x, int16_t y, uint16_t color) override {
    if (color == BLACK && renderFadeGap(x, y)) return;
    target_.drawPixel(x, y, color);
  }
 private:
  Adafruit_GFX& target_;
};
}  // namespace
static const uint8_t BAYER[4][4] = {
    {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static void encodedSmallText(Adafruit_GFX& g, int x, int y, const char* text,
                      int scale = 1, uint16_t color = BLACK) {
  g.setFont(nullptr);
  g.cp437(true);
  g.setTextSize(scale);
  g.setTextColor(color);
  g.setCursor(x, y);
  g.print(text);
}

static void smallText(Adafruit_GFX& g, int x, int y, const char* text,
                      int scale = 1, uint16_t color = BLACK) {
  char encoded[256];
  panelText(encoded, sizeof(encoded), text, PanelEncoding::Fixed);
  encodedSmallText(g, x, y, encoded, scale, color);
}

static void titleText(Adafruit_GFX& g, int x, int baseline, const char* text,
                      int size = 12, uint16_t color = BLACK) {
  char encoded[256];
  panelText(encoded, sizeof(encoded), text, PanelEncoding::Latin1);
  g.setFont(size == 24 ? &FlatSansBold24pt :
            size == 18 ? &FlatSansBold18pt : &FlatSansBold12pt);
  g.setTextSize(1);
  g.setTextColor(color);
  g.setCursor(x, baseline);
  g.print(encoded);
}

static void fitText(Adafruit_GFX& g, int x, int y, const char* raw, int width, int scale = 1,
                    uint16_t color = BLACK) {
  char text[129];
  panelText(text, sizeof(text), raw, PanelEncoding::Fixed);
  const int limit = std::min(static_cast<int>(sizeof(text)-1), width / (6 * scale));
  if (limit < 1) return;
  if (static_cast<int>(strlen(text)) > limit) {
    text[limit] = '\0';
    if (limit >= 3) memcpy(text + limit - 3, "...", 3);
  }
  encodedSmallText(g, x, y, text, scale, color);
}

static void receptionBadge(Adafruit_GFX& g, int x, int y, int width,
                            const char* source, const char* value, bool dark) {
  const uint16_t ink = dark ? WHITE : BLACK, paper = dark ? BLACK : WHITE;
  const int badgeWidth = int(strlen(source))*12+10;
  g.fillRoundRect(x, y, badgeWidth, 20, 3, ink);
  smallText(g, x+5, y+2, source, 2, paper);
  fitText(g, x+badgeWidth+8, y+6, value, width-badgeWidth-8, 1, ink);
}

static bool receiving(const ReceptionHeader& header) {
  return header.radarCount || header.ognNames[0];
}

// The reception notes of every page that is not itself a radar or OGN page:
// RADAR with the number of pilots, then OGN with the favourites heard, side
// by side in one row of 20 px from (x, y). Returns the width used. What is
// reported is decided by receptionHeader(); this only places it.
constexpr int RECEPTION_ROW_HEIGHT = 20;
static int receptionRow(Adafruit_GFX& g, const ReceptionHeader& header, int x, int y, int width,
                        bool dark) {
  int used = 0;
  if (header.radarCount) {
    char count[24];
    snprintf(count, sizeof(count), "%d Piloten", header.radarCount);
    const int needed = 5*12+10+8+int(strlen(count))*6;
    receptionBadge(g, x, y, std::min(width, needed), "RADAR", count, dark);
    used = std::min(width, needed);
  }
  if (header.ognNames[0]) {
    const int gap = used ? 14 : 0;
    const int room = width-used-gap;
    // The badge and at least three letters of a name, or nothing.
    if (room >= 3*12+10+8+18) {
      const int needed = 3*12+10+8+int(strlen(header.ognNames))*6;
      receptionBadge(g, x+used+gap, y, std::min(room, needed), "OGN", header.ognNames, dark);
      used += gap+std::min(room, needed);
    }
  }
  return used;
}

// Top left of the white pages, which have no banner.
constexpr int RECEPTION_X = 12, RECEPTION_Y = 3;

static void ageText(char* out, size_t size, uint32_t ageMs) {
  if (ageMs < 60000) snprintf(out, size, "vor %lus", static_cast<unsigned long>(ageMs / 1000));
  else snprintf(out, size, "vor %lumin", static_cast<unsigned long>(ageMs / 60000));
}

static void drawAircraft(Adafruit_GFX& g, int x, int y, uint8_t aircraft, float heading) {
  if (aircraft == 1) {
    g.fillCircle(x, y-3, 12, BLACK);
    g.fillRect(x-13, y-2, 27, 16, WHITE);
    g.fillCircle(x, y, 8, WHITE);
    g.drawLine(x-11, y-2, x, y+10, BLACK);
    g.drawLine(x+11, y-2, x, y+10, BLACK);
    g.fillCircle(x, y+8, 2, BLACK);
    g.drawLine(x, y+10, x, y+14, BLACK);
  } else if (aircraft == 2) {
    g.drawTriangle(x, y-12, x-12, y+2, x+12, y+2, BLACK);
    g.drawLine(x, y-10, x, y+13, BLACK);
    g.drawLine(x-5, y+6, x+5, y+6, BLACK);
  } else {
    const double a = (isfinite(heading) ? heading : 0) * 3.14159265358979323846 / 180;
    auto wingPoint = [&](int px, int py) -> Point {
      return Point(x + static_cast<int>(lround(px*cos(a)-py*sin(a))),
                   y + static_cast<int>(lround(px*sin(a)+py*cos(a))));
    };
    const Point nose = wingPoint(0, -13), tail = wingPoint(0, 12);
    const Point left = wingPoint(-12, 2), right = wingPoint(12, 2);
    const Point tl = wingPoint(-5, 10), tr = wingPoint(5, 10);
    g.drawLine(nose.x, nose.y, tail.x, tail.y, BLACK);
    g.drawLine(nose.x+1, nose.y, tail.x+1, tail.y, BLACK);
    g.drawLine(left.x, left.y, right.x, right.y, BLACK);
    g.drawLine(tl.x, tl.y, tr.x, tr.y, BLACK);
    if (aircraft == 6) {
      g.drawCircle(x, y, 9, BLACK);
    } else if (aircraft == 3) {
      g.fillCircle(x, y-4, 9, WHITE);
      g.drawCircle(x, y-4, 9, BLACK);
      g.drawRect(x-3, y+7, 7, 5, BLACK);
    }
  }
}

static void drawPedestrian(Adafruit_GFX& g, int x, int y) {
  g.fillCircle(x+2, y-11, 3, BLACK);
  g.drawLine(x+1, y-6, x-2, y+2, BLACK);
  g.drawLine(x+2, y-6, x-1, y+2, BLACK);
  g.drawLine(x, y-3, x-7, y, BLACK);
  g.drawLine(x-7, y, x-10, y-4, BLACK);
  g.drawLine(x+1, y-3, x+7, y+1, BLACK);
  g.drawLine(x+7, y+1, x+10, y-1, BLACK);
  g.drawLine(x-2, y+2, x-7, y+12, BLACK);
  g.drawLine(x-2, y+2, x+5, y+7, BLACK);
  g.drawLine(x+5, y+7, x+8, y+13, BLACK);
}

static void weatherSummary(char* out, size_t size, const Weather& weather) {
  char wind[45] = "Wind --", temp[24] = "T --";
  if (weather.hasWind) {
    snprintf(wind, sizeof(wind), "Wind %.0f / Boe %.0f km/h", weather.wind, weather.gust);
  }
  if (weather.hasTemp) snprintf(temp, sizeof(temp), "%.1f C", weather.temp);
  snprintf(out, size, "%s  |  %s", wind, temp);
}

static void weatherStrip(Adafruit_GFX& g, const Snapshot& snapshot) {
  smallText(g, 14, 63, "WETTERSTATIONEN", 1);
  if (!snapshot.weatherCount) {
    smallText(g, 14, 84, "Noch keine Wetterdaten empfangen");
    g.drawFastHLine(14, 124, 430, BLACK);
    return;
  }
  const int pages = (snapshot.weatherCount + 1) / 2;
  const int start = static_cast<int>(snapshot.sequence % pages) * 2;
  char line[96], prefix[38];
  for (int i = start; i < std::min(start + 2, snapshot.weatherCount); ++i) {
    const Weather& w = snapshot.weather[i];
    snprintf(prefix, sizeof(prefix), "%.18s", w.name[0] ? w.name : w.id);
    weatherSummary(line, sizeof(line), w);
    fitText(g, 14, 80 + (i-start)*21, prefix, 132);
    fitText(g, 149, 80 + (i-start)*21, line, 294);
  }
  g.drawFastHLine(14, 124, 430, BLACK);
}

static void drawTrails(Adafruit_GFX& g, const Snapshot& snapshot, const Layout& layout) {
  for (int i = 0; i < snapshot.targetCount; ++i) {
    const Target& target = snapshot.targets[i];
    if (!target.airborne) continue;
    for (int j = 1; j < target.trailCount; ++j) {
      const TrailPoint& a = target.trail[j-1];
      const TrailPoint& b = target.trail[j];
      if (a.ageMs > TRAIL_TTL_MS || b.ageMs > a.ageMs) continue;
      Point start = projectPosition(snapshot, a.lat, a.lon, layout.rangeKm);
      Point end = projectPosition(snapshot, b.lat, b.lon, layout.rangeKm);
      if (!clipRadarSegment(start, end)) continue;
      const int dx = abs(end.x-start.x), sx = start.x < end.x ? 1 : -1;
      const int dy = -abs(end.y-start.y), sy = start.y < end.y ? 1 : -1;
      int error = dx+dy, step = 0;
      for (;;) {
        const int xx = start.x-225, yy = start.y-282;
        if (xx*xx+yy*yy <= 140*140 && step % 4 < (a.ageMs > 90000 ? 1 : 3))
          g.drawPixel(start.x, start.y, BLACK);
        if (start.x == end.x && start.y == end.y) break;
        const int twice = 2*error;
        if (twice >= dy) { error += dy; start.x += sx; }
        if (twice <= dx) { error += dx; start.y += sy; }
        ++step;
      }
    }
  }
}

static void radar(Adafruit_GFX& g, const Snapshot& snapshot, const Layout& layout) {
  if (!snapshot.stationValid) {
    titleText(g, 35, 241, "Stationsposition fehlt");
    smallText(g, 35, 266, "Bitte im WLAN Stationsdaten speichern.");
    smallText(g, 35, 285, "Die Pilotenliste funktioniert trotzdem.");
    return;
  }
  constexpr int cx = 225, cy = 282, radius = 140;
  for (int ring = 1; ring <= 4; ++ring) g.drawCircle(cx, cy, radius*ring/4, BLACK);
  for (int offset = -radius; offset <= radius; offset += 10) {
    g.drawPixel(cx+offset, cy, BLACK);
    g.drawPixel(cx, cy+offset, BLACK);
  }
  smallText(g, cx-3, cy-radius-15, "N");
  smallText(g, cx-3, cy+radius+7, "S");
  smallText(g, cx-radius-18, cy-3, "W");
  smallText(g, cx+radius+12, cy-3, "O");
  char scale[40];
  snprintf(scale, sizeof(scale), "AUTOZOOM  RADIUS %.0f km", layout.rangeKm);
  smallText(g, 14, 134, scale);
  drawTrails(g, snapshot, layout);
  for (const RangeLabel& label : layout.ranges) {
    g.fillRect(label.rect.x, label.rect.y, label.rect.w, label.rect.h, WHITE);
    smallText(g, label.rect.x+4, label.rect.y+4, label.text, label.scale);
  }
  g.fillTriangle(cx, cy-7, cx-6, cy+5, cx+6, cy+5, BLACK);
  smallText(g, cx-21, cy+12, "Station");

  for (int i = 0; i < snapshot.targetCount; ++i) {
    const Point p = layout.points[i];
    if (isPedestrian(snapshot.targets[i])) {
      drawPedestrian(g, p.x, p.y);
    } else if (snapshot.targets[i].airborne || snapshot.targets[i].aircraft != 0) {
      drawAircraft(g, p.x, p.y, snapshot.targets[i].aircraft, snapshot.targets[i].heading);
    } else {
      g.drawRect(p.x-5, p.y-5, 11, 11, BLACK);
    }
  }
  int hiddenLabels = 0;
  for (int i = 0; i < snapshot.targetCount; ++i) {
    const RadarLabel& label = layout.labels[i];
    if (!label.visible) {
      ++hiddenLabels;
      continue;
    }
  }
  for (int i = 0; i < snapshot.targetCount; ++i) {
    const RadarLabel& label = layout.labels[i];
    if (!label.visible) continue;
    const Rect& r = label.rect;
    g.fillRect(r.x, r.y, r.w, r.h, WHITE);
    smallText(g, r.x+4, r.y+4, label.text, label.scale);
  }
  if (hiddenLabels) {
    char hint[65];
    snprintf(hint, sizeof(hint), "%d Namen bei engem Abstand nur rechts", hiddenLabels);
    smallText(g, 14, 450, hint);
  }
}

static void pilotList(Adafruit_GFX& g, const Snapshot& snapshot, const Layout& layout) {
  g.drawFastVLine(463, 62, 398, BLACK);
  char line[96];
  snprintf(line, sizeof(line), "PILOTEN %d", snapshot.targetCount);
  titleText(g, 479, 82, line);
  snprintf(line, sizeof(line), "%d/%d", layout.page+1, layout.pages);
  smallText(g, 758, 73, line);
  for (int row = 0; row < layout.visibleCount; ++row) {
    const int index = layout.visible[row];
    const Target& t = snapshot.targets[index];
    const int y = 96 + row * layout.rowHeight;
    const int rank = layout.favoriteRank[index];
    const int scale = layout.rowHeight >= 80 ? 3 : 2;
    const int indent = rank < FAVORITES ? 30 : 0;
    g.drawFastHLine(479, y-3, 304, BLACK);
    if (rank < FAVORITES) {
      g.fillRoundRect(479, y+1, 23, 18, 3, BLACK);
      char badge[] = {static_cast<char>('1' + rank), '\0'};
      smallText(g, 487, y+6, badge, 1, WHITE);
    }
    fitText(g, 479+indent, y+3, targetName(snapshot, index), 304-indent, scale);
    char altitude[20] = "--", range[24] = "--";
    if (t.airborne) snprintf(altitude, sizeof(altitude), "%.0fm", t.altitude);
    if (snapshot.stationValid) {
      snprintf(range, sizeof(range), "%.1fkm",
               distanceKm(snapshot.lat, snapshot.lon, t.lat, t.lon));
    }
    if (layout.rowHeight < 48) {
      if (t.airborne) snprintf(line, sizeof(line), "%s %+.1fm/s %s", altitude, t.climb, range);
      else snprintf(line, sizeof(line), "%s  %s", isPedestrian(t) ? "Zu Fuss" : "Boden", range);
      smallText(g, 479, y+23, line);
      char age[20];
      ageText(age, sizeof(age), t.ageMs);
      smallText(g, 722, y+23, age);
    } else {
      if (t.airborne) snprintf(line, sizeof(line), "%s %+.1fm/s %s", altitude, t.climb, range);
      else snprintf(line, sizeof(line), "%s  %s", isPedestrian(t) ? "Zu Fuss" : "Boden", range);
      smallText(g, 479, y+scale*8+9, line);
      if (layout.rowHeight >= 80) {
        const char* sources[] = {"?", "FANET", "FLARM", "FANET+FLARM",
                                "ADS-L", "FANET+ADS-L", "FLARM+ADS-L", "FANET+FLARM+ADS-L"};
        const unsigned mask = t.sourceMask ? t.sourceMask : (1u << t.protocol);
        const char* protocol = sources[mask & 7];
        char age[20];
        ageText(age, sizeof(age), t.ageMs);
        snprintf(line, sizeof(line), "%s %s  %s", protocol, t.id, age);
        smallText(g, 479, y+scale*8+27, line);
        if (t.airborne) {
          snprintf(line, sizeof(line), "%.0f km/h  Kurs %.0f Grad", t.speed, t.heading);
          smallText(g, 479, y+scale*8+43, line);
        }
      }
    }
  }
}

static void singleWeather(Adafruit_GFX& g, const Weather& w) {
  g.drawRoundRect(12, 68, 776, 382, 8, BLACK);
  fitText(g, 30, 86, w.name[0] ? w.name : w.id, 730, 3);
  char line[80], age[20];
  ageText(age, sizeof(age), w.ageMs);
  snprintf(line, sizeof(line), "FANET %s  |  %s", w.id, age);
  smallText(g, 30, 119, line);
  smallText(g, 35, 162, "WIND", 2);
  if (w.hasWind) snprintf(line, sizeof(line), "%.1f km/h", w.wind);
  else snprintf(line, sizeof(line), "-- km/h");
  titleText(g, 30, 223, line, 24);
  if (w.hasWind) snprintf(line, sizeof(line), "Boeen  %.1f km/h", w.gust);
  else snprintf(line, sizeof(line), "Boeen  --");
  smallText(g, 35, 253, line, 2);
  if (w.hasWind) snprintf(line, sizeof(line), "Wind aus %.0f Grad", w.direction);
  else snprintf(line, sizeof(line), "Windrichtung --");
  smallText(g, 35, 285, line, 2);
  constexpr int cx = 625, cy = 227, r = 68;
  g.drawCircle(cx, cy, r, BLACK);
  g.drawCircle(cx, cy, r-2, BLACK);
  smallText(g, cx-6, cy-r-24, "N", 2);
  smallText(g, cx-6, cy+r+9, "S", 2);
  smallText(g, cx-r-26, cy-7, "W", 2);
  smallText(g, cx+r+13, cy-7, "O", 2);
  if (w.hasWind) {
    const double a = w.direction * 3.14159265358979323846 / 180;
    const int sx = static_cast<int>(lround(48*sin(a)));
    const int sy = static_cast<int>(lround(-48*cos(a)));
    g.drawLine(cx+sx, cy+sy, cx-sx, cy-sy, BLACK);
    g.drawLine(cx+sx+1, cy+sy, cx-sx+1, cy-sy, BLACK);
    g.fillTriangle(cx-sx, cy-sy,
        cx-static_cast<int>(sx*0.55)-static_cast<int>(sy*0.2),
        cy-static_cast<int>(sy*0.55)+static_cast<int>(sx*0.2),
        cx-static_cast<int>(sx*0.55)+static_cast<int>(sy*0.2),
        cy-static_cast<int>(sy*0.55)-static_cast<int>(sx*0.2), BLACK);
  }
  g.drawFastHLine(30, 334, 740, BLACK);
  const char* labels[] = {"TEMPERATUR", "LUFTDRUCK"};
  for (int i = 0; i < 2; ++i) {
    const int x = 35 + i*390;
    smallText(g, x, 350, labels[i], 2);
    if (i == 0) {
      if (w.hasTemp) snprintf(line, sizeof(line), "%.1f C", w.temp);
      else snprintf(line, sizeof(line), "-- C");
    } else {
      if (w.hasPressure) snprintf(line, sizeof(line), "%.1f", w.pressure);
      else snprintf(line, sizeof(line), "--");
    }
    titleText(g, x-3, 414, line, 24);
    if (i == 1) smallText(g, x, 436, "hPa");
  }
}

static void weatherDashboard(Adafruit_GFX& g, const Snapshot& snapshot) {
  if (!snapshot.weatherCount) {
    titleText(g, 70, 224, "Bereit fuer den naechsten Flug", 18);
    smallText(g, 166, 257, "Warte auf Piloten oder Wetterstationen...", 2);
    smallText(g, 170, 303, "FANET / FLARM / ADS-L gemaess WLAN-Einstellungen");
    return;
  }
  if (snapshot.weatherCount == 1) {
    singleWeather(g, snapshot.weather[0]);
    return;
  }
  const int perPage = std::min(6, snapshot.weatherCount);
  const int pages = (snapshot.weatherCount + perPage - 1) / perPage;
  const int page = static_cast<int>(snapshot.sequence % pages);
  const int start = page * perPage;
  const int shown = std::min(perPage, snapshot.weatherCount-start);
  const int columns = shown == 1 ? 1 : 2;
  const int rows = (shown + columns - 1) / columns;
  const int width = 776 / columns, height = 383 / rows;
  for (int n = 0; n < shown; ++n) {
    const Weather& w = snapshot.weather[start+n];
    const int x = 12 + n%columns * width, y = 68 + n/columns * height;
    g.drawRoundRect(x, y, width-8, height-8, 8, BLACK);
    fitText(g, x+16, y+14, w.name[0] ? w.name : w.id, width-40, shown <= 2 ? 3 : 2);
    char line[100], age[20];
    ageText(age, sizeof(age), w.ageMs);
    snprintf(line, sizeof(line), "FANET %s  |  %s", w.id, age);
    smallText(g, x+16, y+(shown <= 2 ? 44 : 36), line);
    const int top = y + (shown == 1 ? 100 : shown == 2 ? 85 : 58);
    const int big = shown == 1 ? 24 : shown == 2 ? 18 : 12;
    if (w.hasWind) snprintf(line, sizeof(line), "Wind %.1f km/h", w.wind);
    else snprintf(line, sizeof(line), "Wind --");
    if (shown >= 3) fitText(g, x+16, top-12, line, width-40, 2);
    else titleText(g, x+16, top, line, big);
    const int step = shown == 1 ? 52 : shown == 2 ? 42 : rows == 2 ? 26 : 18;
    if (w.hasWind) snprintf(line, sizeof(line), "Boeen %.1f km/h   aus %.0f Grad", w.gust, w.direction);
    else snprintf(line, sizeof(line), "Boeen / Richtung --");
    fitText(g, x+16, top+step-8, line, width-40, shown == 1 ? 2 : 1);
    if (w.hasTemp) snprintf(line, sizeof(line), "Temperatur %.1f C", w.temp);
    else snprintf(line, sizeof(line), "Temperatur --");
    fitText(g, x+16, top+2*step-8, line, width-40, shown <= 2 ? 2 : 1);
    if (w.hasPressure) snprintf(line, sizeof(line), "Luftdruck %.1f hPa", w.pressure);
    else snprintf(line, sizeof(line), "Luftdruck --");
    fitText(g, x+16, top+3*step-8, line, width-40, shown == 1 ? 2 : 1);
  }
  char pageLabel[48];
  snprintf(pageLabel, sizeof(pageLabel), "Wetter %d/%d", page+1, pages);
  smallText(g, 680, 450, pageLabel);
}

static void forecastIcon(Adafruit_GFX& g, int x, int y, int code, double divisor = 1,
                         bool night = false) {
  const auto p = [divisor](int value) { return static_cast<int>(lround(double(value)/divisor)); };
  const auto line = [&](int x1, int y1, int x2, int y2) {
    g.drawLine(x+p(x1), y+p(y1), x+p(x2), y+p(y2), BLACK);
  };
  const auto circle = [&](int dx, int dy, int radius) {
    g.drawCircle(x+p(dx), y+p(dy), p(radius), BLACK);
  };
  const auto fillCircle = [&](int dx, int dy, int radius, uint16_t color) {
    g.fillCircle(x+p(dx), y+p(dy), p(radius), color);
  };
  const auto fillRoundRect = [&](int dx, int dy, int w, int h, int radius, uint16_t color) {
    g.fillRoundRect(x+p(dx), y+p(dy), p(w), p(h), p(radius), color);
  };
  if (code < 0) {
    if (divisor == 1) titleText(g, x-12, y+15, "?", 24);
    else smallText(g, x-5, y-6, "?", 2);
    return;
  }
  if (code <= 2 && night) {
    // Crescent moon in place of the sun; the cloud symbols stay unchanged.
    fillCircle(-18, -15, 26, BLACK);
    fillCircle(-6, -24, 23, WHITE);
    if (code == 0) return;
  } else if (code <= 2) {
    circle(-18, -15, 23);
    circle(-18, -15, 22);
    for (int i = 0; i < 8; ++i) {
      const double angle = i * 3.14159265358979323846 / 4;
      line(-18+int(30*cos(angle)), -15+int(30*sin(angle)),
           -18+int(39*cos(angle)), -15+int(39*sin(angle)));
    }
    if (code == 0) return;
  }
  fillCircle(-23, 3, 21, BLACK);
  fillCircle(2, -13, 30, BLACK);
  fillCircle(31, 5, 23, BLACK);
  fillRoundRect(-40, 0, 91, 29, 13, BLACK);
  fillCircle(-23, 3, 18, WHITE);
  fillCircle(2, -13, 27, WHITE);
  fillCircle(31, 5, 20, WHITE);
  fillRoundRect(-37, 0, 85, 26, 10, WHITE);
  if (code == 45 || code == 48) {
    for (int row = 0; row < 3; ++row)
      g.drawFastHLine(x+p(-45), y+p(36+row*8), p(92), BLACK);
  } else if (code >= 51 && code < 95) {
    const bool snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
    for (int i = -1; i <= 1; ++i) {
      const int xx = i*28;
      if (snow) {
        line(xx-5, 39, xx+5, 49);
        line(xx+5, 39, xx-5, 49);
        g.drawFastVLine(x+p(xx), y+p(37), p(15), BLACK);
      } else {
        line(xx+4, 36, xx-3, 51);
        line(xx+5, 36, xx-2, 51);
      }
    }
  } else if (code >= 95) {
    g.fillTriangle(x+p(4), y+p(30), x+p(-13), y+p(52), x+p(5), y+p(48), BLACK);
    g.fillTriangle(x+p(5), y+p(46), x+p(-5), y+p(70), x+p(18), y+p(43), BLACK);
  }
}

// Marks an hour that is over: thin diagonal lines, 1/10 black, drawn before
// the content of the area so that symbols and text stay on top and readable.
// The lines run the other way than the ground hatch of the height diagram.
static void pastHatch(Adafruit_GFX& g, int x, int y, int width, int height) {
  for (int row = y; row < y+height; ++row)
    for (int column = x; column < x+width; ++column)
      if (!((column-row+800)%10)) g.drawPixel(column, row, BLACK);
}

static void sunsetHatch(Adafruit_GFX& g, int x, int y, int width, int height,
                        int firstMinute, int spanMinutes, int sunset) {
  if (sunset < 0 || width <= 0) return;
  for (int column = 0; column < width; ++column) {
    const int elapsed = firstMinute + column*spanMinutes/width - sunset;
    if (elapsed < 0) continue;
    for (int row = y; row < y+height; ++row) {
      const int phase = (x+column+row)%30;
      if (phase%6 == 0 && elapsed >= (phase/6)*15)
        g.drawPixel(x+column, row, BLACK);
    }
  }
}

static void forecastStamp(Adafruit_GFX& g, const Forecast& forecast) {
  char line[128];
  if (forecast.error[0]) snprintf(line, sizeof(line), "Abruf fehlgeschlagen: %.90s", forecast.error);
  else if (forecast.stale) snprintf(line, sizeof(line), "ACHTUNG: gespeicherte Vorhersage ist aelter als 3 Stunden");
  else {
    time_t local = static_cast<time_t>(forecast.fetchedAt + forecast.utcOffset);
    struct tm stamp;
    gmtime_r(&local, &stamp);
    strftime(line, sizeof(line), "3 Tage am Stationsstandort | Abruf %d.%m. %H:%M Ortszeit", &stamp);
  }
  fitText(g, 16, 68, line, 770);
}

static void forecastDashboard(Adafruit_GFX& g, const Snapshot& snapshot, ForecastView view) {
  const Forecast& forecast = snapshot.forecast;
  if (!forecast.available) {
    titleText(g, 26, 115, "Wettervorhersage", 24);
    forecastIcon(g, 108, 225, -1);
    fitText(g, 200, 190, forecast.fetching ? "Modelldaten werden geladen ..." :
        forecast.error, 565, 2);
    fitText(g, 200, 236, "Stationsposition, WLAN und Internet erforderlich", 565);
    fitText(g, 200, 262, "Wetter und Wolken: ICON-D2 / ICON-EU", 565);
    return;
  }
  char line[128];
  forecastStamp(g, forecast);
  for (int i = 0; i < 3; ++i) {
    const ForecastDay& day = forecast.days[i];
    const int x = 14+i*263;
    g.drawRoundRect(x, 92, 248, 338, 10, BLACK);
    snprintf(line, sizeof(line), "%.2s.%.2s.", day.date+8, day.date+5);
    titleText(g, x+16, 124, line, 18);
    fitText(g, x+16, 139, forecastModel(day), 218);
    const int hours = day.d2Hours+day.euHours;
    if (hours) {
      snprintf(line, sizeof(line), "%.0f / %.0f \xc2\xb0" "C", day.low, day.high);
      titleText(g, x+16, 174, line, 18);
      snprintf(line, sizeof(line), "Regen %.1f mm", day.rain);
      smallText(g, x+16, 183, line);
      snprintf(line, sizeof(line), "Wind 10m: Max %.0f / B\xc3\xb6" "e %.0f km/h", day.wind, day.gust);
      fitText(g, x+16, 195, line, 218);
      static const char* const labels[] = {"09:00 morgens", "12:00 mittags", "18:00 abends"};
      const bool daily = view == ForecastView::Daily;
      if (daily) {
        forecastIcon(g, x+124, 243, day.code, 2);
        fitText(g, x+16, 281, weatherText(day.code), 218, 2);
      }
      for (int slot = 0; slot < 3; ++slot) {
        const ForecastWind& wind = day.winds[slot];
        const int y = daily ? 306+slot*34 : 208+slot*68;
        const int sunset = snapshot.sites.considerSunset
            ? sunsetMinute(forecast.sunsets, day.date, forecast.utcOffset, forecast.utcOffset) : -1;
        sunsetHatch(g, x+16, y-2, 216, daily ? 33 : 67,
                    FORECAST_PERIOD_HOURS[slot]*60, 60, sunset);
        if (forecastHourPassed(day.date, FORECAST_PERIOD_HOURS[slot], snapshot.now,
                               forecast.utcOffset))
          pastHatch(g, x+16, y-2, 216, daily ? 33 : 67);
        g.drawFastHLine(x+16, y-3, 216, BLACK);
        if (daily) {
          snprintf(line, sizeof(line), "%02d:00", FORECAST_PERIOD_HOURS[slot]);
          smallText(g, x+16, y, line);
        } else {
          smallText(g, x+16, y, labels[slot]);
          forecastIcon(g, x+42, y+30, day.weatherCodes[slot], 3);
          fitText(g, x+77, y+18, weatherText(day.weatherCodes[slot]), 158, 2);
        }
        if (wind.valid && wind.speed > 0) {
          // Meteorological direction is where wind comes from; the arrow shows flow.
          const double angle = (wind.direction+180) * 3.14159265358979323846 / 180;
          const int dx = static_cast<int>(lround(8*sin(angle)));
          const int dy = static_cast<int>(lround(-8*cos(angle)));
          const int cx = x+27, cy = y+(daily ? 20 : 56);
          g.drawLine(cx-dx, cy-dy, cx+dx, cy+dy, BLACK);
          g.drawLine(cx+dx, cy+dy, cx+dx/3-dy/2, cy+dy/3+dx/2, BLACK);
          g.drawLine(cx+dx, cy+dy, cx+dx/3+dy/2, cy+dy/3-dx/2, BLACK);
        }
        if (wind.valid) {
          if (wind.speed > 0)
            snprintf(line, sizeof(line), "aus %s %d Grad", forecastWindDirection(wind.direction),
                     static_cast<int>(lroundf(wind.direction)) % 360);
          else snprintf(line, sizeof(line), "windstill");
          fitText(g, x+77, y+(daily ? 16 : 38), line, 158);
          snprintf(line, sizeof(line), daily ? "%.0f/%.0f km/h" : "%.0f/%.0f", wind.speed, wind.gust);
          smallText(g, x+(daily ? 77 : 48), y+(daily ? 0 : 48), line, daily ? 1 : 2);
          if (!daily) smallText(g, x+150, y+55, "km/h");
        } else {
          smallText(g, x+77, y+(daily ? 16 : 48), "Winddaten fehlen");
        }
      }
      snprintf(line, sizeof(line), "%d/%d Stunden%s", hours, day.expectedHours,
               hours < day.expectedHours ? " - unvollstaendig" : "");
      fitText(g, x+16, 414, line, 218);
    } else fitText(g, x+16, 336, "Noch keine Modelldaten", 218);
  }
  smallText(g, 16, 445, "10m-Wind/B\xc3\xb6" "en km/h | 09/12/18 Uhr Ortszeit | Pfeil: Str\xc3\xb6mungsrichtung");
}

static void cloudShade(Adafruit_GFX& g, int x, int y, int width, int height,
                       bool valid, uint8_t cover) {
  for (int row = 0; row < height; ++row)
    for (int column = 0; column < width; ++column)
      if (valid ? BAYER[row%4][column%4]*100 < int(cover)*16 : (row+column)%12 == 0)
        g.drawPixel(x+column, y+row, BLACK);
}

static void cloudDashboard(Adafruit_GFX& g, const ForecastDay& day, int64_t now,
                           int32_t utcOffset, const SunsetForecast& sunsets, bool showSunset) {
  char line[128];
  g.drawRoundRect(16, 116, 766, 44, 7, BLACK);
  titleText(g, 30, 146, "Modellbedeckung nach Wolkenschichten");
  const char* layers[] = {"hoch", "mittel", "tief"};
  for (int column = 0; column < 6; ++column) {
    const int x = 174+column*100;
    const int sunset = showSunset ? sunsetMinute(sunsets, day.date, utcOffset, utcOffset) : -1;
    sunsetHatch(g, x, 170, 100, 30, FORECAST_CLOUD_HOURS[column]*60, 60, sunset);
    // The cells below are a raster of the cover itself, so only the hour
    // heading of a column that is over is hatched.
    if (forecastHourPassed(day.date, FORECAST_CLOUD_HOURS[column], now, utcOffset))
      pastHatch(g, x, 170, 100, 30);
    snprintf(line, sizeof(line), "%02d Uhr", FORECAST_CLOUD_HOURS[column]);
    smallText(g, x+13, 177, line, 2);
    const ForecastCloud& clouds = day.clouds[column];
    for (int row = 0; row < 3; ++row) {
      const int y = 203+row*60, layer = 2-row;
      cloudShade(g, x, y, 99, 55, clouds.valid[layer], clouds.cover[layer]);
      g.drawRect(x, y, 100, 56, BLACK);
      g.fillRoundRect(x+19, y+15, 61, 26, 4, WHITE);
      g.drawRoundRect(x+19, y+15, 61, 26, 4, BLACK);
      if (clouds.valid[layer]) snprintf(line, sizeof(line), "%u%%", unsigned(clouds.cover[layer]));
      else snprintf(line, sizeof(line), "?");
      smallText(g, x+25, y+20, line, 2);
    }
    if (clouds.valid[0] || clouds.valid[1] || clouds.valid[2])
      smallText(g, x+28, 389, clouds.source == ForecastSource::IconD2 ? "D2" : "EU");
  }
  for (int row = 0; row < 3; ++row) {
    titleText(g, 18, 230+row*60, layers[row]);
  }
  titleText(g, 16, 422, "Bedeckung");
  for (int i = 0; i < 5; ++i) {
    const int x = 174+i*120;
    cloudShade(g, x, 405, 37, 20, true, i*25);
    g.drawRect(x, 405, 38, 21, BLACK);
    snprintf(line, sizeof(line), "%d%%", i*25);
    smallText(g, x+44, 408, line, 2);
  }
  smallText(g, 16, 443, "Raster = Bedeckung, keine genaue Wolkenbasis");
}

static void extraForecastDashboard(Adafruit_GFX& g, const Snapshot& snapshot) {
  if (!snapshot.forecast.available) {
    forecastDashboard(g, snapshot, ForecastView::Periods);
    return;
  }
  forecastStamp(g, snapshot.forecast);
  const int index = cloudForecastDay(snapshot.forecast, snapshot.now);
  const ForecastDay& day = snapshot.forecast.days[index];
  char label[96];
  snprintf(label, sizeof(label), "%.2s.%.2s.%.4s | %s | Ortszeit",
           day.date+8, day.date+5, day.date, index ? "Morgen" : "Heute");
  titleText(g, 16, 103, label);
  cloudDashboard(g, day, snapshot.now, snapshot.forecast.utcOffset,
                 snapshot.forecast.sunsets, snapshot.sites.considerSunset);
}

static void noticePage(Adafruit_GFX& g, const Notice& notice, const ReceptionHeader& reception) {
  // With reception notes in the top row the title sits just above the rule.
  if (receiving(reception)) {
    receptionRow(g, reception, RECEPTION_X, RECEPTION_Y, 776, false);
    titleText(g, 24, 55, "Nachricht", 18);
  } else titleText(g, 24, 42, "Nachricht", 18);
  g.drawFastHLine(16, 60, 768, BLACK);
  char converted[NTFY_TEXT_BYTES+1];
  panelText(converted, sizeof(converted), notice.text, PanelEncoding::Fixed);
  std::vector<std::string> lines;
  int scale = 6;
  for (; scale > 1; --scale) {
    lines = noticeLines(converted, 720/(6*scale));
    if (lines.size()*static_cast<unsigned>(8*scale+4) <= 344) break;
  }
  if (scale == 1) lines = noticeLines(converted, 120);
  const int height = 8*scale+(scale == 1 ? 2 : 4);
  int y = 80+(344-static_cast<int>(lines.size())*height)/2;
  for (const auto& line : lines) {
    encodedSmallText(g, (800-static_cast<int>(line.size())*6*scale)/2, y, line.c_str(), scale);
    y += height;
  }
  g.drawFastHLine(16, 451, 768, BLACK);
  smallText(g, 24, 465, notice.alternate ?
      "ntfy | 15 Sekunden im Wechsel | Stopp beendet die Nachricht" :
      "ntfy | Daueranzeige | Stopp beendet die Nachricht");
}

static void clockPage(Adafruit_GFX& g, const Snapshot& snapshot) {
  constexpr int cx = 224, cy = 240, radius = 205;
  const auto point = [](double degrees, int length) {
    const double angle = (degrees-90)*3.14159265358979323846/180;
    return Point(cx+int(lround(cos(angle)*length)), cy+int(lround(sin(angle)*length)));
  };
  for (int r = radius-3; r <= radius; ++r) g.drawCircle(cx, cy, r, BLACK);
  for (int tick = 0; tick < 60; ++tick) {
    const bool major = tick%5 == 0;
    const Point start = point(tick*6, radius-8);
    const Point end = point(tick*6, radius-(major ? 25 : 15));
    g.drawLine(start.x, start.y, end.x, end.y, BLACK);
    if (major) {
      g.drawLine(start.x+1, start.y, end.x+1, end.y, BLACK);
      g.drawLine(start.x, start.y+1, end.x, end.y+1, BLACK);
    }
  }
  for (int hour = 1; hour <= 12; ++hour) {
    const Point label = point(hour*30, radius-53);
    char text[3];
    snprintf(text, sizeof(text), "%d", hour);
    g.setFont(&FlatSansBold12pt);
    g.setTextSize(1);
    g.setTextColor(BLACK);
    int16_t left, top;
    uint16_t width, height;
    g.getTextBounds(text, 0, 0, &left, &top, &width, &height);
    g.setCursor(label.x-int(width)/2-left, label.y-int(height)/2-top);
    g.print(text);
  }
  int hour = 0, minute = 0;
  char date[16] = "--.--.----", digital[8] = "--:--";
  if (clockTime(snapshot, hour, minute, date, sizeof(date))) {
    snprintf(digital, sizeof(digital), "%02d:%02d", hour, minute);
    const auto hand = [&](double angle, int length, int width) {
      const Point tip = point(angle, length);
      const Point left = point(angle-90, width);
      const Point right = point(angle+90, width);
      const Point tipLeft(tip.x+left.x-cx, tip.y+left.y-cy);
      const Point tipRight(tip.x+right.x-cx, tip.y+right.y-cy);
      g.fillTriangle(left.x, left.y, right.x, right.y, tipLeft.x, tipLeft.y, BLACK);
      g.fillTriangle(tipLeft.x, tipLeft.y, tipRight.x, tipRight.y, right.x, right.y, BLACK);
    };
    hand((hour%12+minute/60.0)*30, 112, 6);
    hand(minute*6, 159, 4);
    g.fillCircle(cx, cy, 9, BLACK);
  }
  g.setFont(&FlatSansBold24pt);
  g.setTextSize(2);
  g.setTextColor(BLACK);
  int16_t left, top;
  uint16_t width, height;
  g.getTextBounds(digital, 0, 0, &left, &top, &width, &height);
  g.setCursor(613-int(width)/2-left, 213-int(height)/2-top);
  g.print(digital);
  g.setFont(&FlatSansBold18pt);
  g.setTextSize(1);
  g.getTextBounds(date, 0, 0, &left, &top, &width, &height);
  g.setCursor(613-int(width)/2-left, 293-int(height)/2-top);
  g.print(date);
}

static void protocolText(char* out, size_t capacity, uint8_t mask) {
  snprintf(out, capacity, "%s%s%s", mask & 1 ? "FANET " : "",
           mask & 2 ? "FLARM " : "", mask & 4 ? "ADS-L" : "");
  if (!(mask & 7)) snprintf(out, capacity, "keine");
}

static void statusDashboard(Adafruit_GFX& g, const Snapshot& snapshot) {
  const StationStatus& status = snapshot.status;
  char line[160], protocols[32];
  const auto row = [&](int x, int y) { fitText(g, x, y, line, 368); };
  const auto onOff = [](bool enabled) { return enabled ? "ein" : "aus"; };
  g.drawFastVLine(400, 70, 370, BLACK);
  // What the button does on this page, always visible, and behind it what
  // became of the last "Jetzt aktualisieren". One inverted line between the
  // values and the footer.
  char refresh[96];
  refreshStatusText(status.refresh, refresh, sizeof(refresh));
  snprintf(line, sizeof(line), "Doppelklick: Jetzt aktualisieren | Einfachklick: verlassen%s%s",
           refresh[0] ? " | " : "", refresh);
  g.fillRect(8, 444, 784, 17, BLACK);
  fitText(g, 16, 449, line, 768, 1, WHITE);
  titleText(g, 16, 91, "WLAN / Verbindung");
  if (status.wifiConnected && status.wifiRssi < 0)
    snprintf(line, sizeof(line), "Verbunden | %d dBm | %s", status.wifiRssi,
             status.wifiRssi >= -60 ? "stark" : status.wifiRssi >= -80 ? "mittel" : "schwach");
  else snprintf(line, sizeof(line), "%s", status.wifiConnected ?
                "Verbunden | Signal unbekannt" : "Nicht verbunden");
  fitText(g, 16, 104, line, 368, 2);
  snprintf(line, sizeof(line), "WLAN: %s", status.wifiSsid[0] ? status.wifiSsid : "nicht eingerichtet");
  row(16, 128);
  snprintf(line, sizeof(line), "IP: %s", status.wifiConnected ? status.wifiIp : "--");
  row(16, 146);
  snprintf(line, sizeof(line), "Stations-AP: %s | %s", status.apActive ? "aktiv" : "aus",
           status.apActive ? status.apIp : "--");
  row(16, 164);
  snprintf(line, sizeof(line), "AP-Name: %s", status.apSsid);
  row(16, 182);
  snprintf(line, sizeof(line), "AP behalten: %s | Auto-Aus: %s", onOff(status.keepAp), onOff(status.apAutoOff));
  row(16, 200);

  titleText(g, 16, 239, "Station / Betrieb");
  snprintf(line, sizeof(line), "Standort: %.5f / %.5f", snapshot.lat, snapshot.lon);
  row(16, 251);
  snprintf(line, sizeof(line), "Hoehe: %d m | Einrichtung: %s", status.elevation,
           snapshot.stationValid ? "vollstaendig" : "unvollstaendig");
  row(16, 269);
  snprintf(line, sizeof(line), "Firmware: %s | Kanal: %s", status.firmware, status.updateBranch);
  row(16, 287);
  snprintf(line, sizeof(line), "Laufzeit: %luh %lumin | Auto-Update: %s",
           static_cast<unsigned long>(snapshot.elapsedMs/3600000),
           static_cast<unsigned long>(snapshot.elapsedMs/60000%60), onOff(status.autoUpdate));
  row(16, 305);
  if (status.batteryPowered && isfinite(status.batteryVoltage) && status.batteryVoltage > 0.5f)
    snprintf(line, sizeof(line), "Versorgung: Akku %.2f V | Solar: %s", status.batteryVoltage,
             onOff(status.solarPowered));
  else snprintf(line, sizeof(line), "Versorgung: %s | Solar: %s",
                status.batteryPowered ? "Akku / Spannung unbekannt" : "USB / Netz", onOff(status.solarPowered));
  row(16, 323);
  snprintf(line, sizeof(line), "Nachtsparen: %s | Nachtbetrieb: %s",
           onOff(status.nightSaving), status.nightActive ? "aktiv" : "nein");
  row(16, 341);
  snprintf(line, sizeof(line), "Schlafplan: %s | %02u:%02u bis %02u:%02u",
           onOff(status.sleepScheduled), unsigned(status.sleepOffMinutes/60),
           unsigned(status.sleepOffMinutes%60), unsigned(status.sleepOnMinutes/60),
           unsigned(status.sleepOnMinutes%60));
  row(16, 359);
  snprintf(line, sizeof(line), "APRS: %s | Verbindung: %s", onOff(status.sendAprs),
           status.aprsConnected ? "online" : "offline");
  row(16, 377);
  snprintf(line, sizeof(line), "Breezedude senden: %s | Diagnostik: %s",
           onOff(status.sendBreezedude), onOff(status.diagnostics));
  row(16, 395);
  snprintf(line, sizeof(line), "Fernkonfiguration: %s", onOff(status.remoteConfig));
  row(16, 413);
  snprintf(line, sizeof(line), "ntfy: %s", status.ntfy[0] ? status.ntfy : "unbekannt");
  row(16, 431);

  titleText(g, 416, 91, "Funkempfang");
  protocolText(protocols, sizeof(protocols), status.receiveProtocols);
  snprintf(line, sizeof(line), "Eingeschaltet: %s", protocols);
  row(416, 104);
  snprintf(line, sizeof(line), "Funkmodul: %s%s", status.radioAvailable ? "bereit" : "nicht erkannt",
           status.nightActive ? " | FLARM / ADS-L nachts pausiert" : "");
  row(416, 122);
  snprintf(line, sizeof(line), "Flugziele: %d | Radar: %d", status.aircraftCount, snapshot.targetCount);
  fitText(g, 416, 140, line, 368, 2);
  snprintf(line, sizeof(line), "FANET: %d | FLARM: %d | ADS-L: %d",
           status.aircraftByProtocol[0], status.aircraftByProtocol[1], status.aircraftByProtocol[2]);
  row(416, 164);
  snprintf(line, sizeof(line), "Wetterstationen: %d | %s", status.weatherStations,
           status.weatherStations ? "empfangen (15min)" : "kein Empfang (15min)");
  row(416, 182);
  const char* names[] = {"FANET", "FLARM", "ADS-L"};
  for (int i = 0; i < 3; ++i) {
    const ReceptionSignal& signal = status.signal[i];
    if (!signal.received || signal.ageMs >= TARGET_TTL_MS) {
      snprintf(line, sizeof(line), "%s: -- | kein aktuelles Paket (3min)", names[i]);
    } else {
      const int bars = i == 0 ? signal.snr > 5 ? 4 : signal.snr > 0 ? 3 : signal.snr > -7 ? 2 : 1 :
          signal.rssi > -80 ? 4 : signal.rssi > -95 ? 3 : signal.rssi > -105 ? 2 : 1;
      const char* quality = bars == 4 ? "sehr gut" : bars == 3 ? "gut" : bars == 2 ? "maessig" : "schwach";
      if (i == 0)
        snprintf(line, sizeof(line), "%s: %.0f dBm / SNR %.1f dB | %s | %lus", names[i],
                 signal.rssi, signal.snr, quality, static_cast<unsigned long>(signal.ageMs/1000));
      else snprintf(line, sizeof(line), "%s: %.0f dBm | %s | vor %lus", names[i],
                    signal.rssi, quality, static_cast<unsigned long>(signal.ageMs/1000));
    }
    row(416, 200+i*18);
  }
  if (status.noiseAvailable)
    snprintf(line, sizeof(line), "FANET Rauschpegel: %.0f dBm", status.noiseFloor);
  else snprintf(line, sizeof(line), "FANET Rauschpegel: --");
  row(416, 254);

  titleText(g, 416, 293, "Display / Einstellungen");
  const char* duty = status.dutyProfile == 2 ? "Prioritaet (~90%)" :
      status.dutyProfile == 1 ? "Ausgewogen (~23%)" : "Sparsam (~10%)";
  snprintf(line, sizeof(line), "FLARM / ADS-L Zeitprofil: %s", duty);
  row(416, 305);
  protocolText(protocols, sizeof(protocols), snapshot.config.protocols);
  snprintf(line, sizeof(line), "Display-Protokolle: %s", protocols);
  row(416, 323);
  const unsigned types = snapshot.config.targetTypes;
  snprintf(line, sizeof(line), "Zielarten: %s%s%s%s", types & 1 ? "Schirme " : "",
           types & 2 ? "Flugzeuge " : "", types & 4 ? "Fuss " : "", types & 8 ? "Boden" : "");
  if (!(types & 15)) snprintf(line, sizeof(line), "Zielarten: keine");
  row(416, 341);
  snprintf(line, sizeof(line), "Nur Favoriten: %s | Radar-Widget: %s",
           onOff(snapshot.config.favoritesOnly), onOff(snapshot.config.radarWeather));
  row(416, 359);
  int widgets = 0;
  for (const WidgetConfig& widget : snapshot.config.widgets.slots)
    if (widget.station) ++widgets;
  snprintf(line, sizeof(line), "Widgets: %d | Raster: %s | Wechsel: %us",
           widgets, onOff(snapshot.config.widgets.grid), unsigned(snapshot.config.widgets.intervalSeconds));
  row(416, 377);
  snprintf(line, sizeof(line), "Vorhersage: %s | Ansicht: %s", onOff(snapshot.config.widgets.forecast),
           snapshot.config.widgets.forecastView == ForecastView::Daily ? "Tage" :
           snapshot.config.widgets.forecastView == ForecastView::Alternating ? "im Wechsel" : "Perioden");
  row(416, 395);
  snprintf(line, sizeof(line), "Hintergrund: %s | OGN online: %d",
           snapshot.config.background == DisplayBackground::White ? "weiss" :
           snapshot.config.background == DisplayBackground::Black ? "schwarz" : "abwechselnd", snapshot.ognCount);
  row(416, 413);
  snprintf(line, sizeof(line), "Uhrseite: %s | Flugziele vor Filtern (3min)",
           onOff(snapshot.config.widgets.clock));
  row(416, 431);
}

static void widgetTile(Adafruit_GFX& g, const Snapshot& snapshot, int slot,
                       int x, int y, int width, int height) {
  const WidgetImage& image = snapshot.widgets[slot];
  if (!image.pixels) {
    g.drawRoundRect(x, y, width, height-12, 8, BLACK);
    char title[48];
    snprintf(title, sizeof(title), "Widget %d / Station %lu", slot+1,
             static_cast<unsigned long>(snapshot.config.widgets.slots[slot].station));
    fitText(g, x+12, y+18, title, width-24, 2);
    fitText(g, x+12, y+50, image.error[0] ? image.error : "Widget wird geladen",
            width-24);
    return;
  }
  const int h = std::min(height-12, width*WIDGET_HEIGHT/WIDGET_WIDTH);
  const int w = h*WIDGET_WIDTH/WIDGET_HEIGHT;
  const int left = x+(width-w)/2;
  for (int yy = 0; yy < h; ++yy) {
    for (int xx = 0; xx < w; ++xx) {
      unsigned gray = 0;
      bool lettering = false;
      for (int dy = 0; dy < 2; ++dy)
        for (int dx = 0; dx < 2; ++dx) {
          const int sx = std::min(WIDGET_WIDTH-1, (4*xx+1+2*dx)*WIDGET_WIDTH/(4*w));
          const int sy = std::min(WIDGET_HEIGHT-1, (4*yy+1+2*dy)*WIDGET_HEIGHT/(4*h));
          const uint8_t pixel = image.pixels[sy*WIDGET_WIDTH+sx];
          lettering = lettering || (pixel & 1);
          gray += pixel & 254;
        }
      if (lettering || gray/4 < BAYER[yy%4][xx%4]*16+8)
        g.drawPixel(left+xx, y+yy, BLACK);
    }
    g.drawRoundRect(left, y, w, h, 8, BLACK);
  }
  char status[120], age[20];
  ageText(age, sizeof(age), image.ageMs);
  snprintf(status, sizeof(status), "%sAbruf %s%s%.70s",
           (image.ageMs > WIDGET_STALE_MS ||
            (image.measurementAgeMs != UINT32_MAX && image.measurementAgeMs > WIDGET_STALE_MS))
               ? "VERALTET | " : "", age,
           image.error[0] ? " | " : "", image.error);
  fitText(g, x+4, y+h+3, status, width-8);
}

static void widgetDashboard(Adafruit_GFX& g, const Snapshot& snapshot, const WidgetPage& page) {
  const int columns = page.count == 1 ? 1 : 2;
  const int rows = (page.count+columns-1)/columns;
  const int width = (772-(columns-1)*12)/columns;
  const int height = (386-(rows-1)*12)/rows;
  for (int i = 0; i < page.count; ++i)
    widgetTile(g, snapshot, page.slots[i], 14+(i%columns)*(width+12),
               70+(i/columns)*(height+12), width, height);
}

static void ognList(Adafruit_GFX& g, const Snapshot& snapshot, bool compact) {
  const int x = compact ? 479 : 388, top = compact ? 300 : 72;
  const int width = compact ? 304 : 398;
  smallText(g, x, top, "OGN FAVORITEN | nur Internetempfang", 1);
  if (!snapshot.ognCount) {
    smallText(g, x, top+24, "Keine frischen OGN-Positionen");
    return;
  }
  const int first = compact ? int(radarAuxPage(snapshot))*3 : 0;
  const int end = std::min(snapshot.ognCount, first+(compact ? 3 : FAVORITES));
  for (int row = first; row < end; ++row) {
    const int index = snapshot.ognOrder[row], y = top+22+(row-first)*(compact ? 46 : 56);
    const auto& position = snapshot.ogn[index];
    const auto& favorite = snapshot.config.favorites[index];
    g.drawFastHLine(x, y-5, width, BLACK);
    if (position.state == OgnFlightState::Ground) {
      g.drawRect(x+2, y+2, 10, 8, BLACK);
      g.drawFastHLine(x, y+13, 15, BLACK);
    } else {
      g.drawCircle(x+7, y+7, 6, BLACK);
      if (position.state == OgnFlightState::Flying) g.drawLine(x+2, y+7, x+12, y+7, BLACK);
      else smallText(g, x+5, y+3, "?", 1);
    }
    if (!compact) {
      char number[16];
      snprintf(number, sizeof(number), "%d", row+1);
      smallText(g, x+18, y+3, number, 1);
      if (index == ognMapFavorite(snapshot)) g.drawRect(x, y-3, width, 54, BLACK);
    }
    fitText(g, x+(compact ? 22 : 34), y, favorite.label[0] ? favorite.label : favorite.match,
            compact ? 160 : 356, 2);
    char altitude[32], age[20], line[96];
    if (position.hasAltitude) snprintf(altitude, sizeof(altitude), "%.0f m", position.altitude);
    else snprintf(altitude, sizeof(altitude), "Hoehe --");
    const uint32_t ageMs = uint32_t(std::max(int64_t(0), snapshot.now-position.timestamp))*1000;
    ageText(age, sizeof(age), ageMs);
    if (compact) {
      smallText(g, x+190, y+2, altitude, 1);
      snprintf(line, sizeof(line), "%s | %s alt", snapshot.config.ogn[index].callsign, age);
      smallText(g, x+22, y+18, line, 1);
    } else {
      snprintf(line, sizeof(line), "%s | %s | %s alt",
               snapshot.config.ogn[index].callsign, altitude, age);
      smallText(g, x+22, y+20, line, 1);
    }
    const char* flight = position.state == OgnFlightState::Ground ? "Online | Boden gemeldet" :
        position.state == OgnFlightState::Flying ? "Online | Flug gemeldet" :
        "Online | Flugstatus unbekannt";
    smallText(g, x+22, y+(compact ? 30 : 34), flight, 1);
  }
}

static void ognMap(Adafruit_GFX& g, const Snapshot& snapshot) {
  const int x = 14, y = 94;
  const int focus = ognMapFavorite(snapshot);
  if (focus < 0) {
    smallText(g, x, 150, "Keine frische OGN-Position");
    smallText(g, x, 174, "Keine gespeicherte Pilotposition anzeigen.");
    return;
  }
  const auto& position = snapshot.ogn[focus];
  const auto& favorite = snapshot.config.favorites[focus];
  char line[96];
  snprintf(line, sizeof(line), "Karte: %s", favorite.label[0] ? favorite.label : favorite.match);
  fitText(g, x, 72, line, MAP_WIDTH, 2);
  const auto& image = snapshot.map;
  const bool ready = image.pixels && mapContains(image.view, position.lat, position.lon);
  if (ready) {
    g.drawBitmap(x, y, image.pixels, MAP_WIDTH, MAP_HEIGHT, BLACK);
    if (image.places) {
      for (int i = 0; i < image.places->count; ++i) {
        const auto& p = image.places->items[i];
        char name[96];
        panelText(name, sizeof(name), p.name, PanelEncoding::Fixed);
        const int width = std::min(int(strlen(name))*6, 144);
        g.fillRect(x+p.x-width/2-3, y+p.y-6, width+6, 13, WHITE);
        fitText(g, x+p.x-width/2, y+p.y-4, p.name, 144, 1);
      }
    }
    g.fillRect(x+4, y+4, 132, 15, WHITE);
    smallText(g, x+9, y+8, "N | ca. 10 x 10 km", 1);
    g.fillRect(x+4, y+MAP_HEIGHT-22, 52, 18, WHITE);
    g.drawFastHLine(x+9, y+MAP_HEIGHT-9, MAP_WIDTH/10, BLACK);
    smallText(g, x+9, y+MAP_HEIGHT-19, "1 km", 1);
    if (image.error[0]) {
      g.fillRect(x+3, y+MAP_HEIGHT-48, MAP_WIDTH-6, 18, WHITE);
      fitText(g, x+7, y+MAP_HEIGHT-44, image.error, MAP_WIDTH-14, 1);
    }
    // All map furniture goes below the pilots, including place labels and errors.
    for (int pass = 0; pass < 2; ++pass) {
      for (int row = 0; row < snapshot.ognCount; ++row) {
        const int i = snapshot.ognOrder[row];
        const auto& p = snapshot.ogn[i];
        if ((i == focus) != (pass == 1)) continue;
        if (!snapshot.config.ogn[i].enabled || !ognFresh(p, snapshot.now) ||
            !mapContains(image.view, p.lat, p.lon, 16)) continue;
        const auto pixel = mapPixel(image.view, p.lat, p.lon);
        const int px = x+int(std::lround(pixel.x)), py = y+int(std::lround(pixel.y));
        g.fillCircle(px, py, i == focus ? 14 : 12, WHITE);
        g.fillCircle(px, py, i == focus ? 10 : 8, BLACK);
        if (i == focus) {
          g.drawFastHLine(px-14, py, 5, BLACK);
          g.drawFastHLine(px+10, py, 5, BLACK);
          g.drawFastVLine(px, py-14, 5, BLACK);
          g.drawFastVLine(px, py+10, 5, BLACK);
        }
        snprintf(line, sizeof(line), "%d", row+1);
        smallText(g, px-3, py-4, line, 1, WHITE);
      }
    }
  } else {
    smallText(g, x+12, y+100, "Geografische Karte noch nicht verfuegbar");
    snprintf(line, sizeof(line), "%.5f / %.5f", position.lat, position.lon);
    smallText(g, x+12, y+124, line);
    smallText(g, x+12, y+150, "Internet / NTP / PSRAM erforderlich");
  }
  g.drawRect(x-1, y-1, MAP_WIDTH+2, MAP_HEIGHT+2, BLACK);
  smallText(g, x, 452, "OpenFreeMap (c) OpenMapTiles / OpenStreetMap contributors", 1);
  if (!ready && image.error[0]) {
    g.fillRect(x+3, y+MAP_HEIGHT-48, MAP_WIDTH-6, 18, WHITE);
    fitText(g, x+7, y+MAP_HEIGHT-44, image.error, MAP_WIDTH-14, 1);
  }
}

// Up to 64 columns of double-size text per line; breaks at a space where possible.
static void wrappedText(Adafruit_GFX& g, int x, int y, const char* raw) {
  char text[200];
  panelText(text, sizeof(text), raw, PanelEncoding::Fixed);
  const char* at = text;
  for (int row = 0; row < 3 && *at; ++row) {
    size_t count = strlen(at);
    if (count > 64) {
      count = 64;
      while (count > 32 && at[count] != ' ') --count;
    }
    char line[65];
    memcpy(line, at, count);
    line[count] = '\0';
    encodedSmallText(g, x, y+row*24, line, 2);
    at += count;
    while (*at == ' ') ++at;
  }
}

static void dhvPage(Adafruit_GFX& g, const Snapshot& snapshot, const WidgetPage& page) {
  int index = 0, sub = 0;
  if (!dhvLocate(snapshot.dhv, page.dhv, index, sub)) {
    smallText(g, 14, 150, "Kein DHV-XC-Verein eingerichtet", 2);
    return;
  }
  const DhvClubView& club = snapshot.dhv.clubs[index];
  const DhvClub* list = club.data;
  const bool general = index == DHV_GENERAL;
  int clubs = 0, ordinal = 0;
  for (int i = 0; i < DHV_CLUBS; ++i) {
    if (!snapshot.dhv.pages[i]) continue;
    ++clubs;
    if (i <= index) ordinal = clubs;
  }
  // The name the service delivered identifies the club; the own name is a stand-in.
  const bool named = list && list->name[0];
  char line[160], encoded[96];
  if (general) snprintf(line, sizeof(line), "Beste Fl\u00fcge allgemein");
  else if (named) snprintf(line, sizeof(line), "%s", list->name);
  else if (club.label[0]) snprintf(line, sizeof(line), "%s", club.label);
  else snprintf(line, sizeof(line), "Vereins-ID %s", club.id);
  panelText(encoded, sizeof(encoded), line, PanelEncoding::Latin1);
  g.setFont(&FlatSansBold12pt);
  g.setTextSize(1);
  int16_t left, top;
  uint16_t width, height;
  g.getTextBounds(encoded, 0, 0, &left, &top, &width, &height);
  if (width <= 776) titleText(g, 12, 79, line);
  else fitText(g, 12, 62, line, 776, 2);

  const int pages = dhvPages(list ? list->shown : 0);
  sub = std::min(sub, pages-1);
  if (general) snprintf(line, sizeof(line), "Allgemein");
  else if (clubs > 1) snprintf(line, sizeof(line), "Verein %d/%d | Flugseite %d/%d", ordinal, clubs, sub+1, pages);
  else snprintf(line, sizeof(line), "Flugseite %d/%d", sub+1, pages);
  smallText(g, 788-int(strlen(line))*12, 86, line, 2);

  char stand[24] = "";
  struct tm local;
  const time_t fetched = club.fetched;
  if (list && localtime_r(&fetched, &local)) strftime(stand, sizeof(stand), "%d.%m. %H:%M", &local);
  const char* warning = club.error[0] ? club.error :
      !general && list && list->count && !named ? "Vereinsname von DHV-XC nicht geliefert - Zuordnung nur \u00fcber die ID" : "";
  if (!list) {
    smallText(g, 12, 86, club.loading ? "Flugliste wird geladen" : "Noch keine Flugliste", 2);
    if (general) snprintf(line, sizeof(line), "Alle Vereine");
    else snprintf(line, sizeof(line), "Vereins-ID %s", club.id);
    smallText(g, 12, 150, line, 2);
    wrappedText(g, 12, 186, club.error[0] ? club.error :
                "Internet, NTP-Uhrzeit und aktives Display erforderlich.");
    return;
  }
  char date[12];
  if (!list->count) snprintf(line, sizeof(line), "Keine Fl\u00fcge gefunden");
  else {
    dhvDate(list->flights[0].date, date, sizeof(date));
    // The day had more than twelve flights: said here, where the count stands.
    if (general) snprintf(line, sizeof(line), "Flugtag %s: beste %u", date, unsigned(list->shown));
    else if (list->truncated) snprintf(line, sizeof(line), "Flugtag %s: beste 12 von mehr", date);
    else snprintf(line, sizeof(line), "%s%s: %u %s%s", list->shown > list->latest ? "" : "Flugtag ",
                  date, unsigned(list->latest), list->latest == 1 ? "Flug" : "Fl\u00fcge",
                  list->shown > list->latest ? " + \u00e4ltere" : "");
  }
  smallText(g, 12, 86, line, 2);
  if (warning[0]) {
    g.fillRect(0, 104, 800, 12, BLACK);
    snprintf(line, sizeof(line), "Stand %s | %s", stand, warning);
    fitText(g, 12, 106, line, 776, 1, WHITE);
  } else {
    if (general) snprintf(line, sizeof(line), "Alle Vereine | Stand %s | Abruf alle 30 min", stand);
    else snprintf(line, sizeof(line), "Vereins-ID %s | Stand %s | Abruf alle 30 min | h\u00f6chstens 12 Fl\u00fcge des Tages",
                  club.id, stand);
    smallText(g, 12, 106, line, 1);
  }
  if (!list->count) {
    wrappedText(g, 12, 186, general ? "DHV-XC liefert keine \u00f6ffentlichen Fl\u00fcge." :
                "F\u00fcr diese Vereins-ID liefert DHV-XC keine \u00f6ffentlichen Fl\u00fcge. "
                "Vereins-ID in den WLAN-Einstellungen pr\u00fcfen.");
    return;
  }
  smallText(g, 56, 119, "Pilot / Startplatz", 1);
  smallText(g, 396, 119, "XC-Punkte / Datum", 1);
  smallText(g, 530, 119, "XC-km / Start-Landung", 1);
  smallText(g, 682, 119, "XC-Schnitt* / Dauer", 1);
  // Names beyond the double-size column shrink instead of being cut off.
  const auto name = [&](int y, const char* text) {
    panelText(encoded, sizeof(encoded), text[0] ? text : "n.v.", PanelEncoding::Fixed);
    const bool large = strlen(encoded) <= 27;
    encodedSmallText(g, 56, y+(large ? 0 : 4), encoded, large ? 2 : 1);
  };
  const int first = sub*DHV_PAGE_FLIGHTS;
  for (int row = 0; row < DHV_PAGE_FLIGHTS && first+row < list->shown; ++row) {
    const DhvFlight& flight = list->flights[first+row];
    const int y = 130+row*55;
    int rank = 1;
    for (int previous = first+row-1; previous >= 0 &&
         !strcmp(list->flights[previous].date, flight.date); --previous) ++rank;
    // A new day gets a heavier rule. It grows upwards into the free space above,
    // so that the points badge keeps its distance from it.
    const bool newDay = rank == 1 && first+row > 0;
    g.fillRect(0, newDay ? y-2 : y, 800, newDay ? 3 : 1, BLACK);
    snprintf(line, sizeof(line), "%d", rank);
    smallText(g, 12, y+6, line, 2);
    name(y+6, flight.pilot);
    name(y+28, flight.place);
    if (flight.hasPoints) {
      snprintf(line, sizeof(line), "%.2f", flight.points);
      g.fillRoundRect(396, y+3, 124, 22, 3, BLACK);
      smallText(g, 400, y+6, line, 2, WHITE);
    } else smallText(g, 396, y+6, "n.v.", 2);
    dhvDate(flight.date, date, sizeof(date));
    smallText(g, 396, y+28, date, 2);
    if (flight.hasKm) snprintf(line, sizeof(line), "%.1f km", flight.km);
    else snprintf(line, sizeof(line), "n.v.");
    smallText(g, 530, y+6, line, 2);
    snprintf(line, sizeof(line), "%s-%s", flight.start[0] ? flight.start : "n.v.",
             flight.landing[0] ? flight.landing : "n.v.");
    smallText(g, 530, y+28, line, 2);
    float speed = 0;
    if (dhvAverageSpeed(flight, speed))
      snprintf(line, sizeof(line), speed < 99.95f ? "%.1f km/h" : "%.0f km/h", speed);
    else snprintf(line, sizeof(line), "n.v.");
    smallText(g, 682, y+6, line, 2);
    if (flight.hasDuration) dhvDuration(flight.duration, line, sizeof(line));
    else snprintf(line, sizeof(line), "n.v.");
    smallText(g, 682, y+28, line, 2);
  }
}

// Proportional bold text, truncated with ".." at the actual rendered width so
// long UTF-8 names keep every pixel of available room before the ellipsis.
static void fitTitle(Adafruit_GFX& g, int x, int baseline, const char* raw, int width,
                     uint16_t color = BLACK, const GFXfont* font = &FlatSansBold12pt) {
  char encoded[160];
  panelText(encoded, sizeof(encoded), raw, PanelEncoding::Latin1);  // one byte per glyph
  g.setFont(font);
  g.setTextSize(1);
  int16_t left, top;
  uint16_t w, h;
  g.getTextBounds(encoded, 0, 0, &left, &top, &w, &h);
  if (int(w) > width) {
    size_t length = strlen(encoded);
    char cut[164];
    do {
      --length;
      memcpy(cut, encoded, length);
      memcpy(cut + length, "..", 3);
      g.getTextBounds(cut, 0, 0, &left, &top, &w, &h);
    } while (int(w) > width && length > 1);
    memcpy(encoded, cut, length + 3);
  }
  g.setTextColor(color);
  g.setCursor(x, baseline);
  g.print(encoded);
}

// North-up compass of the allowed launch sectors with the forecast wind as a
// solid wedge outside the ring: it sits on the side the wind comes FROM and
// its tip ends at the rim pointing towards the centre - the airflow
// direction. The bold filled sectors are the launch directions themselves,
// each of the 16 sectors 22.5 degrees wide. The wedge scales with the ring.
static int siteCompassArrow(int r) { return r >= 13 ? 9 : r >= 11 ? 7 : 5; }

static void siteCompass(Adafruit_GFX& g, int cx, int cy, int r, uint16_t directions,
                        const SitesSlot& slot) {
  constexpr double RAD = 3.14159265358979323846 / 180.0;
  if (directions == 0xFFFF) {
    // Allround: a full bold ring instead of a misleading full disc.
    const int rings = r >= 10 ? 4 : 3;
    for (int ring = 0; ring < rings; ++ring) g.drawCircle(cx, cy, r - ring, BLACK);
  } else {
    for (int sector = 0; sector < 16; ++sector) {
      if (!(directions & (1u << sector))) continue;
      const double from = sector * 22.5 - 11.25, to = sector * 22.5 + 11.25;
      for (double degrees = from; degrees <= to + 0.1; degrees += 1.5) {
        const double a = degrees * RAD;
        g.drawLine(cx, cy, cx + int(lround(r * sin(a))), cy - int(lround(r * cos(a))), BLACK);
      }
    }
    g.drawCircle(cx, cy, r, BLACK);
    // A second ring so the circle itself reads clearly beside the sectors.
    if (r >= 7) g.drawCircle(cx, cy, r-1, BLACK);
  }
  // Fixed geographic orientation, no marker: north is always up, south down.
  if (!slot.valid || slot.state == SlotState::Missing) return;
  // Wind wedge outside the ring at the exact meteorological FROM bearing.
  const int arrow = siteCompassArrow(r);
  const double a = double(slot.direction) * RAD;
  const double ux = sin(a), uy = -cos(a);
  const auto at = [&](double radius, double side) {
    return Point(cx + int(lround(radius * ux - side * uy)),
                 cy + int(lround(radius * uy + side * ux)));
  };
  const double half = arrow * 0.6;
  const Point tip = at(r + 1, 0), left = at(r + 1 + arrow, -half), right = at(r + 1 + arrow, half);
  g.fillTriangle(tip.x, tip.y, left.x, left.y, right.x, right.y, BLACK);
}

// German weekday and month of a forecast date "YYYY-MM-DD" for the day header,
// e.g. "Freitag \u00b7 11. Dezember"; empty when the date is not delivered.
static void sitesDayDate(const char* date, char* out, size_t size) {
  int year = 0, month = 0, dayOfMonth = 0;
  out[0] = '\0';
  if (sscanf(date, "%d-%d-%d", &year, &month, &dayOfMonth) != 3 ||
      month < 1 || month > 12 || dayOfMonth < 1 || dayOfMonth > 31) return;
  static const char* const kWeekdays[] = {"Sonntag", "Montag", "Dienstag", "Mittwoch",
                                          "Donnerstag", "Freitag", "Samstag"};
  static const char* const kMonths[] = {"Januar", "Februar", "M\u00e4rz", "April", "Mai",
                                        "Juni", "Juli", "August", "September", "Oktober",
                                        "November", "Dezember"};
  static const int kOffsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};  // Sakamoto
  const int y = month < 3 ? year - 1 : year;
  const int weekday = (y + y / 4 - y / 100 + y / 400 + kOffsets[month - 1] + dayOfMonth) % 7;
  snprintf(out, size, "%s \u00b7 %d. %s", kWeekdays[weekday], dayOfMonth, kMonths[month - 1]);
}

// Centred bold text, for the inverted day headers.
static void centredTitle(Adafruit_GFX& g, int cx, int baseline, const char* raw,
                         uint16_t color) {
  char encoded[64];
  panelText(encoded, sizeof(encoded), raw, PanelEncoding::Latin1);
  g.setFont(&FlatSansBold12pt);
  g.setTextSize(1);
  int16_t left, top;
  uint16_t w, h;
  g.getTextBounds(encoded, 0, 0, &left, &top, &w, &h);
  g.setTextColor(color);
  g.setCursor(cx - int(w) / 2 - left, baseline);
  g.print(encoded);
}

// Curve styles of the wind diagram. 0 is the thin solid line of the gust
// band; the others are drawn 3 px wide so they stand out on the panel and
// stay apart from each other by their rhythm alone:
//   5 ground wind  solid
//   1 500 m        dots: 3 x 3 px, 4 px apart
//   2 1000 m       short dashes: 9 on, 6 off
//   4 1500 m       long dashes: 20 on, 7 off
//   3 2000 m       dash-dot: 13 on, 5 off, 3 on, 5 off
static bool forecastLineInk(int style, int phase) {
  switch (style) {
    case 1: return phase % 7 == 0;
    case 2: return phase % 15 < 9;
    case 4: return phase % 27 < 20;
    case 3: { const int at = phase % 26; return at < 13 || (at >= 18 && at < 21); }
    default: return true;
  }
}

static void forecastLine(Adafruit_GFX& g, Point from, Point to, int style, int& phase) {
  const int dx = abs(to.x-from.x), sx = from.x < to.x ? 1 : -1;
  const int dy = -abs(to.y-from.y), sy = from.y < to.y ? 1 : -1;
  int error = dx+dy;
  for (;;) {
    if (forecastLineInk(style, phase++)) {
      if (style) g.fillRect(from.x-1, from.y-1, 3, 3, BLACK);
      else g.drawPixel(from.x, from.y, BLACK);
    }
    if (from.x == to.x && from.y == to.y) break;
    const int twice = 2*error;
    if (twice >= dy) { error += dy; from.x += sx; }
    if (twice <= dx) { error += dx; from.y += sy; }
  }
}

static void forecastDirection(Adafruit_GFX& g, int x, int y, float direction, int length) {
  constexpr float radians = 0.017453292519943295f;
  const float ux = -sinf(direction*radians), uy = cosf(direction*radians);
  const float half = length/2.0f, head = length*0.43f;
  const float headWidth = length*0.23f, shaftHalf = 1.5f;
  const float nx = -uy, ny = ux;
  const Point tip(x+int(lroundf(half*ux)), y+int(lroundf(half*uy)));
  const Point neck(x+int(lroundf((half-head)*ux)), y+int(lroundf((half-head)*uy)));
  const Point tail(x-int(lroundf(half*ux)), y-int(lroundf(half*uy)));
  const auto offset = [](Point p, float nx, float ny, float amount) {
    return Point(p.x+int(lroundf(nx*amount)), p.y+int(lroundf(ny*amount)));
  };
  const Point tailLeft=offset(tail,nx,ny,shaftHalf), tailRight=offset(tail,nx,ny,-shaftHalf);
  const Point neckLeft=offset(neck,nx,ny,shaftHalf), neckRight=offset(neck,nx,ny,-shaftHalf);
  g.fillTriangle(tailLeft.x,tailLeft.y,neckLeft.x,neckLeft.y,neckRight.x,neckRight.y,BLACK);
  g.fillTriangle(tailLeft.x,tailLeft.y,neckRight.x,neckRight.y,tailRight.x,tailRight.y,BLACK);
  const Point headLeft=offset(neck,nx,ny,headWidth), headRight=offset(neck,nx,ny,-headWidth);
  g.fillTriangle(tip.x,tip.y,headLeft.x,headLeft.y,headRight.x,headRight.y,BLACK);
}

static void sitesHourlyPage(Adafruit_GFX& g, const Snapshot& snapshot,
                            const WidgetPage& page, const SitePlanRow& row,
                            const ReceptionHeader& reception) {
  const SiteHourly& detail = snapshot.sites.hourly[row.hourly];
  const SiteForecastDay& data = detail.forecast;
  char line[160], date[64], elevation[24] = "Hoehe unbekannt";
  sitesDayDate(data.date, date, sizeof(date));
  snprintf(line, sizeof(line), "%.2s %.2s.%.2s. \u00b7 Wind 09-20 Uhr",
           date, data.date+8, data.date+5);
  if (receiving(reception)) {
    // The reception notes take the top row; name and date move below them.
    receptionRow(g, reception, RECEPTION_X, RECEPTION_Y, 515-RECEPTION_X, false);
    char heading[sizeof(row.name)+sizeof(line)+4];
    snprintf(heading, sizeof(heading), "%s | %s", row.name, line);
    fitText(g, 13, 25, heading, 512, 2);
  } else {
    fitTitle(g, 13, 34, row.name, 260, BLACK, &FlatSansBold18pt);
    const int subtitleX = g.getCursorX()+10;
    fitTitle(g, subtitleX, 34, line, 525-subtitleX);
  }
  {
    snprintf(line, sizeof(line), "%s | Seite %d/%d", snapshot.station, page.index+1, page.pages);
    fitText(g, 535, 5, line, 251);
    if (detail.elevationM != SITE_ELEVATION_UNKNOWN)
      snprintf(elevation, sizeof(elevation), "%d m \u00fc. M.", detail.elevationM);
    snprintf(line, sizeof(line), "%s | %.4f, %.4f", elevation,
             double(detail.latE6)/1e6, double(detail.lonE6)/1e6);
    fitText(g, 535, 19, line, 251);
    const time_t stamp = static_cast<time_t>(detail.fetchedAt+detail.utcOffset);
    struct tm local;
    char stand[24] = "unbekannt";
    if (gmtime_r(&stamp, &local)) strftime(stand, sizeof(stand), "%d.%m. %H:%M", &local);
    if (!detail.fetchedAt) snprintf(line, sizeof(line), "Keine Ortsprognose geladen");
    else snprintf(line, sizeof(line), "Stand %s%s", stand,
                  row.localOld ? " | \u00e4lter als 3 h: blass" : "");
    fitText(g, 535, 33, line, 251);
  }
  g.fillRect(0, 44, 800, 2, BLACK);
  float maximum = 20;
  bool eu = false;
  // What is older than three hours is drawn pale: the site's own weather
  // and height winds with its forecast, each hour's wind with its source.
  FadedGfx pale(g);
  Adafruit_GFX& own = row.localOld ? static_cast<Adafruit_GFX&>(pale) : g;
  const auto windCanvas = [&](const SiteForecastHour& hour) -> Adafruit_GFX& {
    return hour.launchOld ? static_cast<Adafruit_GFX&>(pale) : g;
  };
  for (const SiteForecastHour& hour : data.hours) {
    if (hour.launch.valid)
      maximum = std::max(maximum, std::max(hour.launch.speed, hour.launch.gust));
    if (hour.launch.valid) eu |= hour.launchSource == ForecastSource::IconEU;
    for (int level = 0; level < FORECAST_PROFILE_LEVELS; ++level) {
      if (detail.elevationM == SITE_ELEVATION_UNKNOWN ||
          FORECAST_PROFILE_HEIGHTS[level] <= detail.elevationM) continue;
      if (!hour.profile[level].valid) continue;
      maximum = std::max(maximum, hour.profile[level].speed);
      eu |= hour.profileSource[level] == ForecastSource::IconEU;
    }
  }
  const float tickStep = std::max(10.0f, ceilf(maximum/50)*10);
  maximum = ceilf(maximum/tickStep)*tickStep;
  constexpr int left = 92, right = 788, top = 127, bottom = 241, iconY = 100;
  const auto xAt = [](int hour) { return left+29+hour*58; };
  const auto yAt = [maximum](float speed) {
    return bottom-int(lroundf((bottom-top)*speed/maximum));
  };
  g.drawRoundRect(6, 49, 788, 226, 6, BLACK);
  const int sunset = snapshot.sites.considerSunset
      ? sunsetMinute(snapshot.forecast.sunsets, data.date, detail.utcOffset,
                     snapshot.forecast.available ? snapshot.forecast.utcOffset : INT32_MIN) : -1;
  sunsetHatch(g, left+1, 82, right-left-1, 190, 8*60+31, 12*60-2, sunset);
  // Hours that are over, in both panels: hatched before anything is drawn.
  bool past[SITE_FORECAST_HOURS];
  for (int hour = 0; hour < SITE_FORECAST_HOURS; ++hour) {
    past[hour] = forecastHourPassed(data.date, hour+SITE_FORECAST_FIRST_HOUR, snapshot.now,
                                    detail.utcOffset);
    if (past[hour]) pastHatch(g, left+1+hour*58, 82, 58, 190);
  }
  smallText(g, 84-4*6, top-3, "km/h");
  // The weather reported for this site and hour, with the symbols of the
  // 3-day weather report; hours without a delivered code show its "?".
  for (int hour = 0; hour < SITE_FORECAST_HOURS; ++hour) {
    const SiteForecastHour& sample = data.hours[hour];
    // A lone sun or moon sits left of the symbol origin; centre it on the hour.
    forecastIcon(sample.weatherCode < 0 ? g : own, xAt(hour)+(sample.weatherCode == 0 ? 6 : 0),
                 iconY, sample.weatherCode, 3, sample.night);
  }
  // 1/16 black pixels is a light grey on the monochrome panel. Curves are
  // drawn afterwards so even crossing height winds remain clearly visible.
  for (int hour = 1; hour < SITE_FORECAST_HOURS; ++hour) {
    const ForecastWind& a = data.hours[hour-1].launch;
    const ForecastWind& b = data.hours[hour].launch;
    if (!a.valid || !b.valid) continue;
    const int x0 = xAt(hour-1), x1 = xAt(hour);
    for (int x = x0; x <= x1; ++x) {
      const float fraction = float(x-x0)/(x1-x0);
      const int mean = yAt(a.speed+(b.speed-a.speed)*fraction);
      const int gust = yAt(a.gust+(b.gust-a.gust)*fraction);
      for (int y = std::min(mean, gust); y <= std::max(mean, gust); ++y)
        if (!(x%4) && !(y%4)) g.drawPixel(x, y, BLACK);
    }
  }
  for (int tick = 0; tick <= int(lroundf(maximum/tickStep)); ++tick) {
    const int y = yAt(tick*tickStep);
    for (int x = left; x <= right; x += 6) g.drawPixel(x, y, BLACK);
    if (y == top) continue;
    snprintf(line, sizeof(line), "%.0f", double(tick*tickStep));
    g.setFont(&FlatSansBold12pt);
    g.setTextSize(1);
    int16_t labelLeft, labelTop;
    uint16_t labelWidth, labelHeight;
    g.getTextBounds(line, 0, 0, &labelLeft, &labelTop, &labelWidth, &labelHeight);
    fitTitle(g, 84-labelWidth-labelLeft, y+9, line, 70);
  }
  g.drawLine(left, top, left, bottom, BLACK);
  g.drawLine(left, bottom, right, bottom, BLACK);
  for (int hour = 0; hour < SITE_FORECAST_HOURS; ++hour) {
    snprintf(line, sizeof(line), "%02d", hour+SITE_FORECAST_FIRST_HOUR);
    g.drawFastVLine(xAt(hour), bottom, 5, BLACK);
    centredTitle(g, xAt(hour), 267, line, BLACK);
    // The source of this hour's wind when it is not the wind at launch height.
    const SiteForecastHour& sample = data.hours[hour];
    if (sample.launch.valid)
      encodedSmallText(g, xAt(hour)+13, 258, launchBasisMark(sample.launchBasis), 1);
  }
  int windHours = 0;
  // Launch wind, gust band edge, then 500 / 1000 / 1500 / 2000 m.
  const int lineStyles[] = {5, 0, 1, 2, 4, 3};
  for (int series = 0; series < FORECAST_PROFILE_LEVELS+2; ++series) {
    if (series >= 2 && (detail.elevationM == SITE_ELEVATION_UNKNOWN ||
        FORECAST_PROFILE_HEIGHTS[series-2] <= detail.elevationM)) continue;
    bool previous = false;
    Point last;
    int phase = 0;
    for (int hour = 0; hour < SITE_FORECAST_HOURS; ++hour) {
      const SiteForecastHour& sample = data.hours[hour];
      const ForecastWind& wind = series < 2 ? sample.launch : sample.profile[series-2];
      if (!wind.valid) { previous = false; phase = 0; continue; }
      const float value = series == 1 ? wind.gust : wind.speed;
      const Point point(xAt(hour), yAt(value));
      // A line to or from a pale hour is pale.
      Adafruit_GFX& here = series < 2 ? windCanvas(sample) : own;
      Adafruit_GFX& lineCanvas = series < 2 && previous && data.hours[hour-1].launchOld ? pale : here;
      if (previous) forecastLine(lineCanvas, last, point, lineStyles[series], phase);
      else here.drawPixel(point.x, point.y, BLACK);
      if (!series) { ++windHours; here.fillCircle(point.x, point.y, 4, BLACK); }
      last = point;
      previous = true;
    }
  }
  for (int hour = 0; hour < SITE_FORECAST_HOURS; ++hour) {
    const ForecastWind& wind = data.hours[hour].launch;
    if (wind.valid && (!hour || !data.hours[hour-1].launch.valid ||
        hour == SITE_FORECAST_HOURS-1 || !data.hours[hour+1].launch.valid))
      windCanvas(data.hours[hour]).drawLine(xAt(hour), yAt(wind.speed), xAt(hour),
                                            yAt(wind.gust), BLACK);
  }
  if (!windHours) smallText(g, 230, 166, "? Winddaten fehlen", 2);
  const char* legends[] = {"Start", "B\u00f6en", "500 m", "1000 m", "1500 m", "2000 m"};
  int legendCount = 2, legend = 0;
  for (int height : FORECAST_PROFILE_HEIGHTS)
    if (detail.elevationM != SITE_ELEVATION_UNKNOWN && height > detail.elevationM) ++legendCount;
  for (int series = 0; series < FORECAST_PROFILE_LEVELS+2; ++series) {
    if (series >= 2 && (detail.elevationM == SITE_ELEVATION_UNKNOWN ||
        FORECAST_PROFILE_HEIGHTS[series-2] <= detail.elevationM)) continue;
    const int x = 20+(legend++)*768/legendCount;
    int phase = 0;
    // Samples long enough to show the rhythm of each line once or more.
    constexpr int SAMPLE = 34;
    if (series == 1) {
      g.drawRect(x, 61, SAMPLE, 16, BLACK);
      for (int y = 62; y < 77; ++y)
        for (int px = x+1; px < x+SAMPLE-1; ++px)
          if (!(px%4) && !(y%4)) g.drawPixel(px, y, BLACK);
    } else {
      forecastLine(g, Point(x+1, 69), Point(x+SAMPLE-1, 69), lineStyles[series], phase);
      if (!series) g.fillCircle(x+SAMPLE/2, 69, 4, BLACK);
    }
    fitTitle(g, x+SAMPLE+4, 76, legends[series], 768/legendCount-SAMPLE-5);
  }
  g.drawRoundRect(6, 280, 788, 180, 6, BLACK);
  sunsetHatch(g, left+1, 283, right-left-1, 174, 8*60+31, 12*60-2, sunset);
  for (int hour = 0; hour < SITE_FORECAST_HOURS; ++hour)
    if (past[hour]) pastHatch(g, left+1+hour*58, 283, 58, 174);
  constexpr int directionTop = 299, zeroY = 453;
  const auto heightY = [](int height) { return zeroY-height*(zeroY-directionTop)/2000; };
  const bool heightKnown = detail.elevationM != SITE_ELEVATION_UNKNOWN;
  const bool groundInRange = heightKnown && detail.elevationM >= 0 && detail.elevationM <= 2000;
  const int surfaceY = heightY(std::max(0, std::min(2000, int(detail.elevationM))));
  if (heightKnown && detail.elevationM > 0) {
    for (int y = surfaceY; y <= zeroY; ++y)
      for (int x = left; x <= right; ++x)
        if (!((x+y)%10)) g.drawPixel(x, y, BLACK);
    g.drawFastHLine(left, surfaceY, right-left+1, BLACK);
  }
  const int ticks[] = {0, 500, 1000, 1500, 2000};
  for (int height : ticks) {
    const int y = heightY(height);
    if (!groundInRange || abs(y-surfaceY) >= 22) {
      snprintf(line, sizeof(line), "%d", height);
      if (heightKnown && height <= detail.elevationM)
        smallText(g, 84-int(strlen(line))*6, y-4, line);
      else fitTitle(g, 18, y+7, line, 66);
    }
    g.drawFastHLine(left-4, y, 4, BLACK);
    for (int x = left; x <= right; x += 6) g.drawPixel(x, y, BLACK);
  }
  g.drawLine(left, directionTop, left, zeroY, BLACK);
  int gap = zeroY-directionTop, previousY = groundInRange ? surfaceY : zeroY;
  for (int height : FORECAST_PROFILE_HEIGHTS) {
    if (!heightKnown || height <= detail.elevationM) continue;
    const int y = heightY(height);
    gap = std::min(gap, previousY-y);
    previousY = y;
  }
  const int arrowLength = std::max(18, std::min(32, gap-2)), halfArrow = arrowLength/2+1;
  bool closeToGround = false;
  for (int height : FORECAST_PROFILE_HEIGHTS)
    closeToGround |= groundInRange && height > detail.elevationM &&
        abs(heightY(height)-surfaceY) < arrowLength+2;
  for (int level = -1; level < FORECAST_PROFILE_LEVELS; ++level) {
    const int height = level < 0 ? detail.elevationM : FORECAST_PROFILE_HEIGHTS[level];
    if (level < 0 ? !groundInRange : !heightKnown || height <= detail.elevationM) continue;
    const int y = heightY(height);
    const int offset = level < 0 ? (closeToGround ? -12 : 0) :
        groundInRange && abs(y-surfaceY) < arrowLength+2 ? 12 : 0;
    const int arrowY = std::max(282+halfArrow, std::min(458-halfArrow, y));
    for (int hour = 0; hour < SITE_FORECAST_HOURS; ++hour) {
      const ForecastWind& wind = level < 0 ? data.hours[hour].launch : data.hours[hour].profile[level];
      Adafruit_GFX& arrow = level < 0 ? windCanvas(data.hours[hour]) : own;
      const int x = xAt(hour)+offset;
      const int haloLeft = x-halfArrow, haloRight = x+halfArrow;
      const int haloTop = arrowY-halfArrow, haloBottom = arrowY+halfArrow;
      g.fillRect(haloLeft, haloTop, haloRight-haloLeft+1, haloBottom-haloTop+1, WHITE);
      if (wind.valid) {
        if (arrowY != y) arrow.drawLine(x, y, x, arrowY, BLACK);
        forecastDirection(arrow, x, arrowY, wind.direction, arrowLength);
      } else smallText(g, x-3, arrowY-4, "-");
    }
  }
  if (groundInRange) {
    fitTitle(g, 12, std::min(452, surfaceY+7), "Boden", 72);
    snprintf(line, sizeof(line), "%d m", detail.elevationM);
    smallText(g, 84-int(strlen(line))*6, surfaceY+23 <= 458 ? surfaceY+15 : surfaceY-29, line);
  } else smallText(g, 100, 441, heightKnown ? "Boden ausserhalb 0-2000 m" : "Startplatzhoehe fehlt");
  snprintf(line, sizeof(line), "%s | m \u00fc. M. | Pfeile: Stroemung | L\u00fccken: keine Daten | "
           "* Bodenwind ** Stationsort | blass: > 3 h alt | keine Flugfreigabe",
           eu ? "ICON-D2/EU" : "ICON-D2");
  smallText(g, 14, 465, line);
}

static int titleWidth(Adafruit_GFX& g, const char* raw, const GFXfont* font) {
  char encoded[160];
  panelText(encoded, sizeof(encoded), raw, PanelEncoding::Latin1);
  g.setFont(font);
  g.setTextSize(1);
  int16_t left, top;
  uint16_t w, h;
  g.getTextBounds(encoded, 0, 0, &left, &top, &w, &h);
  return int(w) + left;
}

static void smallTextRight(Adafruit_GFX& g, int right, int y, const char* raw) {
  char encoded[160];
  panelText(encoded, sizeof(encoded), raw, PanelEncoding::Fixed);
  encodedSmallText(g, right - int(strlen(encoded))*6, y, encoded, 1);
}

// One hour of one site: that site's own weather symbol, its launch sectors
// with the wind arrow, and wind at launch height / ground gust. Out of the
// limits shows a dash, a value that was not delivered a question mark.
constexpr int SITE_CELL_HEIGHT = 54;
// "*" the site's ground wind stands in, "**" the station's wind.
static const char* siteCellMarks(const SitePlanCell& cell) {
  return cell.flags & SITE_CELL_STATION ? "**" : cell.flags & SITE_CELL_GROUND ? "*" : "";
}
static void sitePlanCell(Adafruit_GFX& panel, int x0, int y0, int cw, int rowHeight,
                         uint16_t directions, const SitePlanCell& cell, bool weatherOld) {
  // In the hourly columns the weather symbol is drawn a little smaller
  // (28 instead of 33 px wide) so that the sector circle with its wind wedge
  // gets a box of 25 px beside it (ring 19 px across); the wider columns of
  // the two-day page keep the symbol size and have a box of 31 px (ring 23 px).
  const bool wide = cw >= 70;
  const int r = wide ? 11 : 9;
  const double symbol = wide ? 3 : 3.5;
  const int top = y0 + (rowHeight - SITE_CELL_HEIGHT)/2;
  const int line = top + 15, base = top + SITE_CELL_HEIGHT - 3, cx = x0 + cw/2;
  const int iconX = x0 + (wide ? 21 : 14);
  const double boxX = x0 + (wide ? 56 : 44), boxY = top + (wide ? 16.5 : 15);
  // Last values older than three hours are drawn pale; a value that was
  // never delivered is a full "?", not a pale one.
  FadedGfx pale(panel);
  Adafruit_GFX& weather = weatherOld ? static_cast<Adafruit_GFX&>(pale) : panel;
  if (cell.weatherCode < 0) smallText(panel, iconX-5, line-7, "?", 2);
  else forecastIcon(weather, iconX + (cell.weatherCode == 0 ? 5 : 0), line, cell.weatherCode,
                    symbol, cell.flags & SITE_CELL_NIGHT);
  const bool wind = cell.flags & SITE_CELL_WIND, gust = cell.flags & SITE_CELL_GUST;
  if (!wind || !gust) {
    // Never a dash for a missing value: it was not checked against the limits.
    smallText(panel, cx-5, base-13, "?", 2);
    return;
  }
  Adafruit_GFX& g = cell.flags & SITE_CELL_OLD ? static_cast<Adafruit_GFX&>(pale) : panel;
  const char* marks = siteCellMarks(cell);
  if (!cell.flyable()) {
    // Judged with a substitute wind: the dash carries the source's mark.
    g.drawFastHLine(cx-4, base-6, 9, BLACK);
    if (marks[0]) encodedSmallText(panel, cx+7, base-11, marks, 1);
    return;
  }
  SitesSlot slot;
  slot.valid = true;
  slot.state = SlotState::Eligible;
  slot.direction = cell.direction;
  panel.fillRect(x0+3, base-15, cw-5, 17, WHITE);  // clear of a thunderbolt
  // Ring and wedge together are centred in the box: the ring gives way by
  // half the wedge, away from the wind, so nothing reaches the weather
  // symbol on the left or the column border on the right.
  const double bearing = double(cell.direction) * 3.14159265358979323846 / 180.0;
  const double give = (siteCompassArrow(r) + 1) / 2.0;
  siteCompass(g, int(lround(boxX - give * sin(bearing))), int(lround(boxY + give * cos(bearing))),
              r, directions, slot);
  char speed[8], gustText[8], both[20];
  snprintf(speed, sizeof(speed), "%u", unsigned(cell.speed));
  snprintf(gustText, sizeof(gustText), "/%u", unsigned(cell.gust));
  if (wide) {
    snprintf(both, sizeof(both), "%s%s", speed, gustText);
    if (!marks[0]) { centredTitle(g, cx, base, both, BLACK); return; }
    const int width = titleWidth(g, both, &FlatSansBold12pt) + 1 + 6*int(strlen(marks));
    titleText(g, cx - width/2, base, both);
    encodedSmallText(panel, g.getCursorX()+1, base-12, marks, 1);
    return;
  }
  // Hourly column: the marks stand above the small gust value and take no
  // width of their own.
  const int width = titleWidth(g, speed, &FlatSansBold12pt) + 6*int(strlen(gustText));
  if (width > cw-3) {
    // Three-digit values do not fit the column in the large font.
    snprintf(both, sizeof(both), "%s%s%s", speed, gustText, marks);
    encodedSmallText(panel, cx - 3*int(strlen(both)), base-8, both, 1);
    return;
  }
  titleText(g, cx - width/2, base, speed);
  const int gustX = g.getCursorX();
  encodedSmallText(panel, gustX, base-7, gustText, 1);
  if (marks[0]) encodedSmallText(panel, gustX, base-15, marks, 1);
}

static void sitesPlanHeader(Adafruit_GFX& g, const Snapshot& snapshot, const WidgetPage& page,
                            const ReceptionHeader& reception, const char* heading,
                            const char* status) {
  const SitesView& view = snapshot.sites;
  char line[120];
  snprintf(line, sizeof(line), "Grenzwerte: Wind %.0f-%.0f, B\u00f6e bis %.0f km/h%s",
           double(view.minWind), double(view.maxWind), double(view.maxGust),
           view.considerRain ? ", ohne Regen/Schnee" : "");
  // The heading keeps clear of the block on the right.
  const int room = 788 - 6*int(std::max(strlen(line), strlen(status))) - 14;
  if (receiving(reception)) {
    // The reception notes take the top row; the heading moves below them.
    receptionRow(g, reception, RECEPTION_X, RECEPTION_Y, room-RECEPTION_X, false);
    fitText(g, 12, 25, heading, room-12, 2);
  } else if (12 + titleWidth(g, heading, &FlatSansBold18pt) <= room) {
    titleText(g, 12, 34, heading, 18);
  } else fitTitle(g, 12, 32, heading, room - 12);
  smallTextRight(g, 788, 18, line);
  smallTextRight(g, 788, 30, status);
  snprintf(line, sizeof(line), "%s | Seite %d/%d", snapshot.station, page.index+1, page.pages);
  smallTextRight(g, 788, 5, line);
  g.fillRect(0, 42, 800, 2, BLACK);
}

constexpr int SITES_PLAN_BOTTOM = 425;  // bottom of the table frame
static void sitesPlanFooter(Adafruit_GFX& g, bool considerRain) {
  // Five lines below the table, 10 px apart.
  smallText(g, 10, SITES_PLAN_BOTTOM+3,
      "Wettersymbol = Ortsprognose des jeweiligen Gel\u00e4ndes | Kreis, Nord oben: schwarz = "
      "Startrichtungen, Ring = Rundumstart");
  smallText(g, 10, SITES_PLAN_BOTTOM+13,
      "Pfeil au\u00dfen = Wind: steht dort, woher er kommt, Spitze zeigt wohin er weht | "
      "23/30 = Wind in Startplatzh\u00f6he / Bodenb\u00f6e, km/h");
  smallText(g, 10, SITES_PLAN_BOTTOM+23, considerRain ?
      "- au\u00dferhalb der Grenzwerte oder Regen/Schnee | ? keine Daten: Wetter unbekannt, nur nach "
      "Wind bewertet" :
      "- au\u00dferhalb der Grenzwerte | ? keine Daten (Wetter bzw. Wind)");
  smallText(g, 10, SITES_PLAN_BOTTOM+33,
      "* Bodenwind des Gel\u00e4ndes statt Starth\u00f6henwind | ** Wind vom Wetterbericht des "
      "Stationsorts | blass = letzter Wert, \u00e4lter als 3 h");
  g.drawFastHLine(0, 468, 800, BLACK);
  smallText(g, 10, 471, "Modellprognose (Open-Meteo), Sch\u00e4tzung mit Grenzwertpr\u00fcfung | "
                        "keine Flugfreigabe, keine Flugwetterberatung");
}

// Rows of one list page with their cells; returns nothing, draws the grid.
static void sitesPlanRows(Adafruit_GFX& g, const Snapshot& snapshot, const SitePlan& plan,
                          int part, int top, int nameRight, int x0, int cw, int columns,
                          bool hours, int daySplit) {
  const int first = part*SITES_PLAN_PAGE_ROWS;
  const int count = std::max(0, std::min<int>(SITES_PLAN_PAGE_ROWS,
      std::min<int>(plan.count, SITES_MAX_ACTIVE) - first));
  if (!count) return;
  const int rowHeight = std::min(64, (SITES_PLAN_BOTTOM - 2 - top)/count);
  for (int i = 0; i < count; ++i) {
    const SitePlanRow& row = plan.rows[first+i];
    const int y0 = top + i*rowHeight, cy = y0 + rowHeight/2;
    if (i) for (int x = 10; x <= x0 + columns*cw; x += 3) g.drawPixel(x, y0, BLACK);
    char name[SITE_ROW_NAME_BYTES+4], directions[40], sub[96], span[16];
    snprintf(name, sizeof(name), "%s", row.name);
    fitTitle(g, 12, cy-1, name, nameRight-14);
    siteDirectionsText(row.directions, directions, sizeof(directions));
    if (hours) snprintf(span, sizeof(span), "%u h", unsigned(row.flyable));
    else snprintf(span, sizeof(span), "%u von %d", unsigned(row.flyable), columns);
    snprintf(sub, sizeof(sub), "Start %s | %s | %.1f km", directions, span, double(row.km));
    for (char* c = sub; *c; ++c) if (*c == '.') *c = ',';
    // Too long: the distance goes first.
    if (6*int(strlen(sub)) > nameRight-14)
      snprintf(sub, sizeof(sub), "Start %s | %s", directions, span);
    fitText(g, 12, cy+5, sub, nameRight-14);
    for (int column = 0; column < columns; ++column) {
      // The cell's own day and hour in the local time of that site's forecast.
      const char* date = hours ? snapshot.sites.days[0].date :
          snapshot.sites.days[1+column/SITES_AHEAD_TIMES].date;
      const int hour = hours ? SITES_TODAY_FIRST_HOUR + column :
          SITES_AHEAD_FIRST_HOUR + (column%SITES_AHEAD_TIMES)*SITES_AHEAD_STEP;
      const int sunset = snapshot.sites.considerSunset
          ? sunsetMinute(snapshot.forecast.sunsets, date, row.utcOffset,
                         snapshot.forecast.available ? snapshot.forecast.utcOffset : INT32_MIN) : -1;
      sunsetHatch(g, x0 + column*cw + 1, y0 + 1, cw - 1, rowHeight - 1,
                  hour*60, 60, sunset);
      if (forecastHourPassed(date, hour, snapshot.now, row.utcOffset))
        pastHatch(g, x0 + column*cw + 1, y0 + 1, cw - 1, rowHeight - 1);
      sitePlanCell(g, x0 + column*cw, y0, cw, rowHeight, row.directions, row.cells[column],
                   row.localOld);
    }
  }
  const int end = top + count*rowHeight;
  for (int column = 0; column <= columns; ++column) {
    const int x = x0 + column*cw;
    if (daySplit && column == daySplit) g.fillRect(x, top-44, 2, end-top+44, BLACK);
    else for (int y = top; y <= end; y += 3) g.drawPixel(x, y, BLACK);
  }
}

// "So 12.07." of a forecast date; empty when the date is not delivered.
static void sitesShortDate(const char* date, char* out, size_t size) {
  char full[64];
  sitesDayDate(date, full, sizeof(full));
  if (!full[0]) { out[0] = '\0'; return; }
  snprintf(out, size, "%.2s %.2s.%.2s.", full, date+8, date+5);
}

static void sitesStand(const SitesView& view, char* out, size_t size) {
  struct tm local;
  const time_t fetched = view.forecastFetchedAt;
  snprintf(out, size, "unbekannt");
  if (view.forecastAvailable && localtime_r(&fetched, &local))
    strftime(out, size, "%d.%m. %H:%M", &local);
}

static void sitesPartHeading(char* out, size_t size, const char* name, int part, int parts,
                             bool always) {
  if (always || parts > 1) snprintf(out, size, "%s Teil %d/%d", name, part+1, parts);
  else snprintf(out, size, "%s", name);
}

static void sitesTodayPage(Adafruit_GFX& g, const Snapshot& snapshot, const WidgetPage& page,
                           const ReceptionHeader& reception, int part, int parts) {
  const SitesView& view = snapshot.sites;
  char heading[48], status[96], date[16], stand[24];
  sitesPartHeading(heading, sizeof(heading), "Heute Fluggel\u00e4nde", part, parts, false);
  sitesShortDate(view.days[0].date, date, sizeof(date));
  sitesStand(view, stand, sizeof(stand));
  snprintf(status, sizeof(status), "%s | Stand %s | %u fliegbar", date, stand,
           unsigned(view.today.count));
  sitesPlanHeader(g, snapshot, page, reception, heading, status);
  constexpr int NAME_RIGHT = 150, X0 = 154, CW = 58;
  g.drawRoundRect(6, 48, 788, SITES_PLAN_BOTTOM-47, 8, BLACK);
  smallText(g, 12, 58, "Uhr, Ortszeit");
  for (int column = 0; column < SITES_TODAY_HOURS; ++column) {
    char hour[4];
    snprintf(hour, sizeof(hour), "%02d", SITES_TODAY_FIRST_HOUR + column);
    centredTitle(g, X0 + column*CW + CW/2, 68, hour, BLACK);
  }
  g.drawFastHLine(7, 73, 786, BLACK);
  sitesPlanRows(g, snapshot, view.today, part, 75, NAME_RIGHT, X0, CW, SITES_TODAY_HOURS,
                true, 0);
  sitesPlanFooter(g, view.considerRain);
}

static void sitesAheadPage(Adafruit_GFX& g, const Snapshot& snapshot, const WidgetPage& page,
                           const ReceptionHeader& reception, int part, int parts) {
  const SitesView& view = snapshot.sites;
  char heading[56], status[96], stand[24];
  sitesPartHeading(heading, sizeof(heading), "Vorausschau Fluggel\u00e4nde", part, parts, true);
  sitesStand(view, stand, sizeof(stand));
  snprintf(status, sizeof(status), "Stand %s | %u m\u00f6glich", stand, unsigned(view.ahead.count));
  sitesPlanHeader(g, snapshot, page, reception, heading, status);
  constexpr int NAME_RIGHT = 174, X0 = 178, CW = 76;
  static const char* const kDays[2] = {"MORGEN", "\u00dcBERMORGEN"};
  g.drawRoundRect(6, 48, 788, SITES_PLAN_BOTTOM-47, 8, BLACK);
  for (int day = 0; day < 2; ++day) {
    const int left = X0 + day*SITES_AHEAD_TIMES*CW;
    char date[16], label[48];
    sitesShortDate(view.days[day+1].date, date, sizeof(date));
    snprintf(label, sizeof(label), "%s %s", kDays[day], date);
    g.fillRect(left+2, 49, SITES_AHEAD_TIMES*CW-3, 23, BLACK);
    centredTitle(g, left + 2*CW, 68, label, WHITE);
    for (int i = 0; i < SITES_AHEAD_TIMES; ++i) {
      char hour[4];
      snprintf(hour, sizeof(hour), "%02d", SITES_AHEAD_FIRST_HOUR + i*SITES_AHEAD_STEP);
      centredTitle(g, left + i*CW + CW/2, 90, hour, BLACK);
    }
  }
  smallText(g, 12, 80, "Uhr, Ortszeit");
  g.drawFastHLine(7, 95, 786, BLACK);
  sitesPlanRows(g, snapshot, view.ahead, part, 97, NAME_RIGHT, X0, CW, SITES_AHEAD_CELLS,
                false, SITES_AHEAD_TIMES);
  sitesPlanFooter(g, view.considerRain);
}

static void sitesPage(Adafruit_GFX& g, const Snapshot& snapshot, const WidgetPage& page,
                      const ReceptionHeader& reception) {
  const SitesView& view = snapshot.sites;
  const SitesPagePosition position = sitesPagePosition(view, page.sites);
  if (position.kind == SitesPageKind::Diagram)
    sitesHourlyPage(g, snapshot, page, view.today.rows[position.row], reception);
  else if (position.kind == SitesPageKind::Today)
    sitesTodayPage(g, snapshot, page, reception, position.part, position.parts);
  else if (position.kind == SitesPageKind::Ahead)
    sitesAheadPage(g, snapshot, page, reception, position.part, position.parts);
}

static void roseBand(Adafruit_GFX& g, const SiteRow& row, float scale, int thickness) {
  constexpr double rad = 3.14159265358979323846 / 180.0;
  const int radius = std::max(1, int(lround(130 * std::min(row.km, scale) / scale)));
  for (int sector = 0; sector < 16; ++sector) {
    if (!(row.directions & (1u << sector))) continue;
    for (int step = 0; step <= 45; ++step) {
      const double a = (sector * 22.5 - 11.25 + step * 0.5) * rad;
      const int inner = std::max(0, radius - thickness), outer = std::min(130, radius + thickness);
      g.drawLine(400 + int(lround(inner * sin(a))), 261 - int(lround(inner * cos(a))),
                 400 + int(lround(outer * sin(a))), 261 - int(lround(outer * cos(a))), BLACK);
    }
  }
}

static void sitesRosePage(Adafruit_GFX& g, const SitesView& view) {
  if (!view.stationValid) {
    titleText(g, 35, 241, "Stationsposition fehlt");
    return;
  }
  char line[160];
  SitesRoseLabels labels;
  sitesRoseLabels(view, labels);
  if (labels.omitted)
    snprintf(line, sizeof(line), "%u Hangstartgel\u00e4nde | %d Namen ohne Platz",
             unsigned(view.roseCount), labels.omitted);
  else snprintf(line, sizeof(line), "%u Hangstartgel\u00e4nde", unsigned(view.roseCount));
  smallText(g, 12, 60, line);
  constexpr double rad = 3.14159265358979323846 / 180.0;
  static const int labelX[] = {397, 493, 535, 493, 397, 294, 254, 294};
  static const int labelY[] = {120, 159, 258, 357, 397, 357, 258, 159};
  const float scale = std::max(1.0f, float(view.radiusKm));
  for (int ring = 1; ring <= 3; ++ring) g.drawCircle(400, 261, 130 * ring / 3, BLACK);
  for (int sector = 0; sector < 16; ++sector) {
    const double a = sector * 22.5 * rad;
    g.drawLine(400 + int(lround(127 * sin(a))), 261 - int(lround(127 * cos(a))),
               400 + int(lround(133 * sin(a))), 261 - int(lround(133 * cos(a))), BLACK);
  }
  for (int slot = 0; slot < 8; ++slot) {
    const double a = slot * 45 * rad;
    g.drawLine(400, 261, 400 + int(lround(130 * sin(a))), 261 - int(lround(130 * cos(a))), BLACK);
    g.fillRect(labelX[slot] - 1, labelY[slot] - 1, 20, 10, WHITE);
    smallText(g, labelX[slot], labelY[slot], siteSectorName(slot * 2));
  }
  // All coverage remains visible even when the labels cannot all fit.
  for (int i = 0; i < std::min<int>(view.roseCount, SITES_MAX_ACTIVE); ++i)
    roseBand(g, view.rose[i], scale, 0);
  for (int side = 0; side < 2; ++side) {
    for (int i = 0; i < labels.counts[side]; ++i) {
      const SiteRow& row = view.rose[labels.indices[side][i]];
      const int midpoint = sitesRoseMidpoint(row.directions);
      if (midpoint < 0) continue;
      const int slot = labels.counts[side] == 1 ? 8 :
          (i * (SITES_ROSE_LABELS_PER_SIDE - 1) + (labels.counts[side] - 1) / 2) /
              (labels.counts[side] - 1);
      const double a = midpoint * 11.25 * rad;
      const int r = std::max(1, int(lround(130 * std::min(row.km, scale) / scale)));
      g.drawLine(side ? 565 : 235, 82 + slot * 20 + 9,
                 400 + int(lround(r * sin(a))), 261 - int(lround(r * cos(a))), BLACK);
      roseBand(g, row, scale, 2);
    }
  }
  for (int side = 0; side < 2; ++side) {
    for (int i = 0; i < labels.counts[side]; ++i) {
      const SiteRow& row = view.rose[labels.indices[side][i]];
      const int slot = labels.counts[side] == 1 ? 8 :
          (i * (SITES_ROSE_LABELS_PER_SIDE - 1) + (labels.counts[side] - 1) / 2) /
              (labels.counts[side] - 1);
      const int x = side ? 568 : 4, y = 82 + slot * 20;
      char name[128], directions[64], encodedDirections[64];
      panelText(name, sizeof(name), row.name, PanelEncoding::Fixed);
      siteDirectionsText(row.directions, directions, sizeof(directions));
      panelText(encodedDirections, sizeof(encodedDirections), directions, PanelEncoding::Fixed);
      if (strlen(encodedDirections) > 33) {
        memcpy(encodedDirections + 30, "...", 3);
        encodedDirections[33] = '\0';
      }
      const size_t available = 37 - std::min<size_t>(strlen(encodedDirections), 33) - 1;
      if (strlen(name) > available) {
        name[available] = '\0';
        if (available >= 3) memcpy(name + available - 3, "...", 3);
      }
      const bool large = labels.counts[side] <= 9 &&
          strlen(name) + 1 + strlen(encodedDirections) <= 18;
      const int fontSize = large ? 2 : 1;
      g.fillRect(x, y, 228, large ? 26 : 18, WHITE);
      const int textWidth = 6 * fontSize * (strlen(name) + 1 + strlen(encodedDirections));
      const int textX = side ? x + 2 : x + 226 - textWidth;
      encodedSmallText(g, textX, y + 1, name, fontSize);
      encodedSmallText(g, textX + 6 * fontSize * (strlen(name) + 1),
                       y + 1, encodedDirections, fontSize);
      snprintf(line, sizeof(line), "%s%.1f km", row.favorite ? "Fav " : "", double(row.km));
      smallText(g, side ? x + 2 : x + 226 - 6 * strlen(line),
                y + (large ? 17 : 10), line);
    }
  }
}

// The watched sites, nearest first: launch sectors, name, launch height and
// distance to the ground station as the database has them. A value the
// database lacks is marked with "?", never estimated.
static void sitesListPage(Adafruit_GFX& g, const SitesView& view, int part) {
  const int total = std::min<int>(view.listCount, SITES_MAX_ACTIVE);
  const int parts = sitesListPageCount(view);
  char line[160];
  snprintf(line, sizeof(line), "%d beobachtete Gel\u00e4nde, n\u00e4chstes zuerst | Teil %d/%d",
           total, part+1, std::max(1, parts));
  smallText(g, 12, 60, line);
  constexpr int ROWS = SITES_LIST_PAGE_ROWS/2, TOP = 74, ROW_H = 43, COLUMN = 394;
  g.drawFastVLine(400, TOP, ROWS*ROW_H, BLACK);
  const SitesSlot none;
  for (int i = 0; i < SITES_LIST_PAGE_ROWS; ++i) {
    const int index = part*SITES_LIST_PAGE_ROWS + i;
    if (index >= total) break;
    const SiteListRow& row = view.list[index];
    const int x = 6 + (i/ROWS)*COLUMN, y = TOP + (i%ROWS)*ROW_H, cy = y + ROW_H/2;
    if (i%ROWS) for (int dot = x+2; dot < x+COLUMN-8; dot += 3) g.drawPixel(dot, y, BLACK);
    if (row.directions) siteCompass(g, x+22, cy, 14, row.directions, none);
    else {
      // No launch sectors in the database: an empty ring with a question mark.
      g.drawCircle(x+22, cy, 14, BLACK);
      smallText(g, x+17, cy-7, "?", 2);
    }
    fitTitle(g, x+46, cy+1, row.name, COLUMN-58);
    char height[32], directions[40], start[48];
    if (row.elevationM == SITE_ELEVATION_UNKNOWN) snprintf(height, sizeof(height), "Starth\u00f6he ?");
    else snprintf(height, sizeof(height), "Starth\u00f6he %d m", int(row.elevationM));
    if (row.directions) {
      siteDirectionsText(row.directions, directions, sizeof(directions));
      snprintf(start, sizeof(start), "Start %s", directions);
    } else snprintf(start, sizeof(start), "Start ?");
    snprintf(line, sizeof(line), "%.1f km | %s | %s%s", double(row.km), height, start,
             row.favorite ? " | Fav" : "");
    for (char* c = line; *c && *c != '|'; ++c) if (*c == '.') *c = ',';
    fitText(g, x+46, cy+8, line, COLUMN-58);
  }
}

void renderSitesIntroList(Adafruit_GFX& g, const SitesView& sites, int64_t now) {
  int count = 0;
  for (int i = 0; i < std::min<int>(sites.today.count, SITES_MAX_ACTIVE); ++i)
    count += siteTodayStillFlyable(sites, sites.today.rows[i], now);
  if (!count) return;
  const bool twoColumns = count > 14;
  const int x = twoColumns ? 430 : 512;
  const int width = 788-x, top = 43;
  const int rows = twoColumns ? std::min(26, (count+1)/2) : 14;
  const int columns = twoColumns ? 2 : 1;
  const int capacity = rows*columns;
  const bool overflow = count > capacity;
  const int shown = overflow ? capacity-1 : count;
  const int scale = twoColumns ? 1 : 2;
  const int step = twoColumns ? 12 : 23;
  const int columnWidth = (width-20)/columns;
  const int usedRows = std::min(rows, shown);
  const int height = 36 + (usedRows-1)*step + 8*scale + 22;
  g.fillRoundRect(x, top, width, height, 6, WHITE);
  g.drawRoundRect(x, top, width, height, 6, BLACK);
  smallText(g, x+10, top+10, "Heute passend", 2);
  int displayed = 0;
  for (int i = 0; i < std::min<int>(sites.today.count, SITES_MAX_ACTIVE) && displayed < shown; ++i) {
    if (!siteTodayStillFlyable(sites, sites.today.rows[i], now)) continue;
    const int column = displayed/rows, row = displayed%rows;
    fitText(g, x+10+column*columnWidth, top+36+row*step,
            sites.today.rows[i].name, columnWidth-6, scale);
    ++displayed;
  }
  if (overflow) {
    char remaining[32];
    snprintf(remaining, sizeof(remaining), "+ %d weitere", count-shown);
    fitText(g, x+10+(shown/rows)*columnWidth, top+36+(shown%rows)*step,
            remaining, columnWidth-6, scale);
  }
  smallText(g, x+10, top+height-14, "Modellwerte, keine Flugfreigabe");
}

void renderGroupLabel(Adafruit_GFX& g, uint8_t group, bool closed, const char* note,
                      const ReceptionHeader* reception) {
  if (reception && receiving(*reception)) {
    // The same row as on every page, top left, on a white plate so it reads
    // on any photo. Measured first, then drawn on the plate.
    struct Measure : Adafruit_GFX {
      Measure() : Adafruit_GFX(800, 480) {}
      void drawPixel(int16_t, int16_t, uint16_t) override {}
    } measure;
    const int used = receptionRow(measure, *reception, RECEPTION_X, RECEPTION_Y+3, 760, false);
    g.fillRect(0, 0, RECEPTION_X+used+10, RECEPTION_Y+RECEPTION_ROW_HEIGHT+8, WHITE);
    g.drawFastHLine(0, RECEPTION_Y+RECEPTION_ROW_HEIGHT+8, RECEPTION_X+used+10, BLACK);
    g.drawFastVLine(RECEPTION_X+used+10, 0, RECEPTION_Y+RECEPTION_ROW_HEIGHT+9, BLACK);
    receptionRow(g, *reception, RECEPTION_X, RECEPTION_Y+3, 760, false);
  }
  // A closed group is unmistakable: its bar is inverted.
  const uint16_t ink = closed ? WHITE : BLACK, paper = closed ? BLACK : WHITE;
  g.setTextWrap(false);
  g.fillRect(0, GROUP_LABEL_TOP, 800, 480-GROUP_LABEL_TOP, paper);
  g.fillRect(0, GROUP_LABEL_TOP, 800, 3, BLACK);
  g.fillRect(0, GROUP_LABEL_TOP-2, 800, 2, WHITE);
  fitTitle(g, 18, 466, displayGroupName(group), 500, ink, &FlatSansBold24pt);
  const auto right = [&](int baseline, const char* text) {
    char encoded[64];
    panelText(encoded, sizeof(encoded), text, PanelEncoding::Latin1);
    g.setFont(&FlatSansBold12pt);
    g.setTextSize(1);
    int16_t left, top;
    uint16_t w, h;
    g.getTextBounds(encoded, 0, 0, &left, &top, &w, &h);
    g.setTextColor(ink);
    g.setCursor(782-int(w)-left, baseline);
    g.print(encoded);
  };
  right(447, closed ? "Gruppe geschlossen" : "Gruppe offen");
  right(471, closed ? "Lang dr\u00fccken: \u00f6ffnen" : "Lang dr\u00fccken: schlie\u00dfen");
  if (note && note[0]) {
    // A framed white plate directly above the bar, readable on any image.
    const int width = titleWidth(g, note, &FlatSansBold18pt) + 28;
    const int top = GROUP_LABEL_TOP - 50;
    g.fillRect(12, top, width, 42, WHITE);
    g.drawRect(12, top, width, 42, BLACK);
    g.drawRect(13, top+1, width-2, 40, BLACK);
    titleText(g, 26, top+31, note, 18);
  }
}

// Everything is switched off in the settings: one plain cloud, nothing else.
static void idleCloud(Adafruit_GFX& g) {
  const auto shape = [&](int inset, uint16_t color) {
    g.fillCircle(318, 262, 58-inset, color);
    g.fillCircle(388, 212, 82-inset, color);
    g.fillCircle(474, 240, 64-inset, color);
    g.fillRoundRect(260+inset, 262, 280-2*inset, 58-inset, 29-inset/2, color);
    g.fillRect(318, 262, 156, 40, color);
  };
  shape(0, BLACK);
  shape(7, WHITE);
}

void renderDisplay(Adafruit_GFX& g, const Snapshot& snapshot, const Layout& layout) {
  const WidgetPage page = displayPage(snapshot);
  const bool radarPage = page.kind == DisplayPageKind::Radar;
  const bool forecast = page.kind == DisplayPageKind::Forecast;
  const bool extra = page.kind == DisplayPageKind::Clouds;
  const bool rose = page.kind == DisplayPageKind::Rose;
  const auto reception = receptionHeader(snapshot);
  g.setTextWrap(false);
  g.fillScreen(WHITE);
  if (snapshot.notice.visible) {
    noticePage(g, snapshot.notice, reception);
    return;
  }
  if (page.kind == DisplayPageKind::Empty && !(snapshot.enabledGroups & GROUP_ALL)) {
    idleCloud(g);
    return;
  }
  if (page.kind == DisplayPageKind::Clock) {
    clockPage(g, snapshot);
    // Above the dial, which begins at y = 35.
    receptionRow(g, reception, RECEPTION_X, RECEPTION_Y, 776, false);
    return;
  }
  if (page.kind == DisplayPageKind::Sites) {
    // Mock-approved white page with its own header; no framework banner and
    // no explanatory footer - the page itself holds everything it needs.
    sitesPage(g, snapshot, page, reception);
    return;
  }
  g.fillRect(0, 0, 800, 54, BLACK);
  const char* rawHeading = forecast ? "Wetterbericht" :
      page.kind == DisplayPageKind::Clouds ? "Wolkenverteilung" :
      page.kind == DisplayPageKind::Ogn ? "OGN Favoriten" :
      page.kind == DisplayPageKind::Dhv ? "DHV-XC" :
      rose ? "Hangstart | Windrose" :
      page.kind == DisplayPageKind::SiteList ? "Fluggel\u00e4nde nach Entfernung" :
      page.kind == DisplayPageKind::Status ? "Stationsuebersicht" :
      snapshot.config.title[0] ? snapshot.config.title : snapshot.station;
  char heading[65];
  panelText(heading, sizeof(heading), rawHeading, PanelEncoding::Latin1);
  g.setFont(&FlatSansBold12pt);
  g.setTextSize(1);
  int16_t left, top;
  uint16_t width, height;
  g.getTextBounds(heading, 0, 0, &left, &top, &width, &height);
  if (receiving(reception)) {
    // Reception notes in the top row, left; the heading below them.
    receptionRow(g, reception, 16, 5, 494, true);
    fitText(g, 16, 32, rawHeading, 488, 2, WHITE);
  } else if (width <= 480) titleText(g, 16, 34, rawHeading, 12, WHITE);
  else smallText(g, 16, 18, rawHeading, 2, WHITE);
  char line[80];
  char station[16];
  panelText(station, sizeof(station), snapshot.station, PanelEncoding::Fixed);
  if (radarPage)
    snprintf(line, sizeof(line), "%s  |  %d Ziele", station, snapshot.targetCount);
  else snprintf(line, sizeof(line), "%s  |  Seite %d/%d", station,
                page.index+1, page.pages);
  encodedSmallText(g, 526, 13, line, 1, WHITE);
  snprintf(line, sizeof(line), "Stand %s  |  %s", snapshot.updated,
           page.kind == DisplayPageKind::Status ? "MANUELL" :
           page.kind == DisplayPageKind::Dhv ? "DHV-XC" :
           rose ? "Startrichtungen" :
           page.kind == DisplayPageKind::SiteList ? "Kompass Fluggebiete" :
           forecast || extra ? "Ortszeit" : "NORD OBEN");
  smallText(g, 526, 33, line, 1, WHITE);
  if (radarPage) {
    radar(g, snapshot, layout);
    pilotList(g, snapshot, layout);
    const unsigned slot = snapshot.config.widgets.radarSlot;
    if (radarAuxIsOgn(snapshot)) ognList(g, snapshot, true);
    else if (snapshot.config.radarWeather && slot && slot <= MAX_WIDGETS &&
        snapshot.config.widgets.slots[slot-1].station)
      widgetTile(g, snapshot, slot-1, 479, 300, 304, 163);
  } else if (forecast) {
    forecastDashboard(g, snapshot, page.forecastView);
  } else if (extra) {
    extraForecastDashboard(g, snapshot);
  } else if (page.kind == DisplayPageKind::Widgets) {
    widgetDashboard(g, snapshot, page);
  } else if (page.kind == DisplayPageKind::Ogn) {
    ognMap(g, snapshot);
    ognList(g, snapshot, false);
  } else if (page.kind == DisplayPageKind::Dhv) {
    dhvPage(g, snapshot, page);
  } else if (rose) {
    sitesRosePage(g, snapshot.sites);
  } else if (page.kind == DisplayPageKind::SiteList) {
    sitesListPage(g, snapshot.sites, page.sites);
  } else if (page.kind == DisplayPageKind::Status) {
    statusDashboard(g, snapshot);
  } else {
    titleText(g, 35, 241, "Keine Widgetseiten aktiviert");
    smallText(g, 35, 270, "WLAN: Display / Wetterstation widgets konfigurieren.");
  }
  g.drawFastHLine(0, 464, 800, BLACK);
  smallText(g, 14, 470, page.kind == DisplayPageKind::Status ?
      "1x verlassen | 2x aktualisieren | 3x Automatik | 3s alle Seiten | 10s diese Seite | Signal = letztes Paket, kein Reichweitentest" :
      page.kind == DisplayPageKind::Ogn ||
      (radarPage && radarAuxIsOgn(snapshot)) ?
      "OGN: letzte gemeldete Hoehe MSL, kein AGL | Ablauf 3min | Kein Kollisionswarner" :
      forecast || extra ?
      "DWD / Open-Meteo (CC BY 4.0) | Modelldaten, keine Flugwetterberatung" :
      page.kind == DisplayPageKind::Dhv ?
      "Quelle: DHV-XC (api.dhv.de) | * XC-Schnitt = XC-km / Flugdauer, berechnet; keine Fluggeschwindigkeit | Zeiten wie geliefert" :
      rose ? "Boegen: Wind kommt von dort | Abstand: Entfernung | Fav = Favorit | keine Flugfreigabe" :
      page.kind == DisplayPageKind::SiteList ?
      "Kreis, Nord oben: schwarz = Startrichtungen, Ring = Rundumstart | ? = Angabe fehlt | Fav = Favorit | keine Flugfreigabe" :
      "Hoehe MSL | Ziele/Flugspur 3min | Widgets: breezedude.de | Kein Kollisionswarner");
}

}  // namespace flat
