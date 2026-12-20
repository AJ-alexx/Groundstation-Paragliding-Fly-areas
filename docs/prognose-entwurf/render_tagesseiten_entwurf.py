#!/usr/bin/env python3
"""ENTWURF / design draft, not firmware: two launch-site pages for the 800x480 1-bit e-paper.

  1. "Fluggelände heute": 09-19 h hourly, flyable sites sorted by flyable hours.
  2. "Fluggelände 2 Tage": tomorrow and the day after at 09/12/15/18 h.

Everything drawn here is invented EXAMPLE DATA (site names, winds, weather);
nothing is fetched and nothing here is a forecast. The firmware does not show
these pages yet. The script only draws; it shares no code with the firmware
except the bitmap fonts, which it reads so that glyph sizes match the panel.

Usage (needs Pillow, like render_prognose_mockup.py):
  python3 docs/prognose-entwurf/render_tagesseiten_entwurf.py
Writes fluggelaende-heute-entwurf[-viele][@2x].png,
fluggelaende-2tage-entwurf[-viele][@2x].png and the explanation sheet
fluggelaende-symbole-entwurf[@2x].png next to this file.
"""
import math
import os
import re
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
REPO = Path(os.environ.get("BDGS_REPO", HERE.parents[1]))
W, H = 800, 480
BLACK, WHITE = 0, 255

# ------------------------------------------------------------ example limits
MIN_WIND, MAX_WIND, MAX_GUST = 8, 25, 35      # km/h, as set under "Fluggelände"


# ------------------------------------------------------------ fonts (firmware)
def load_gfx(name):
    src = (REPO / "components/gfx/Fonts" / f"{name}.h").read_text()
    bm = re.search(r"Bitmaps\[\] PROGMEM = \{(.*?)\};", src, re.S).group(1)
    bitmap = bytes(int(b, 16) for b in re.findall(r"0x[0-9A-Fa-f]{2}", bm))
    gl = re.search(r"Glyphs\[\] PROGMEM = \{(.*?)\};", src, re.S).group(1)
    glyphs = [tuple(int(n) for n in g.split(",")) for g in re.findall(r"\{([^{}]+)\}", gl)]
    first = int(re.search(r"Glyphs, (0x[0-9A-Fa-f]+),", src).group(1), 16)
    return bitmap, glyphs, first


def load_glcd():
    src = (REPO / "components/gfx/glcdfont.c").read_text()
    body = re.search(r"font\[\] PROGMEM = \{(.*?)\};", src, re.S).group(1)
    return bytes(int(b, 16) for b in re.findall(r"0x[0-9A-Fa-f]{2}", body))


FONTS = {s: load_gfx(f"FlatSansBold{s}pt") for s in (12, 18, 24)}
GLCD = load_glcd()

img = px = d = None


def new_page():
    global img, px, d
    img = Image.new("L", (W, H), WHITE)
    px = img.load()
    d = ImageDraw.Draw(img)
    d.fontmode = "1"


def dot(x, y, c=BLACK):
    if 0 <= x < W and 0 <= y < H:
        px[x, y] = c


def title_width(text, size=12):
    _, glyphs, first = FONTS[size]
    return sum(glyphs[b - first][3] for b in text.encode("latin-1"))


def title(x, baseline, text, size=12, color=BLACK, align="l"):
    """Adafruit_GFX custom-font text; x/baseline like g.setCursor()."""
    bitmap, glyphs, first = FONTS[size]
    if align == "r":
        x -= title_width(text, size)
    elif align == "c":
        x -= title_width(text, size) // 2
    for b in text.encode("latin-1"):
        off, gw, gh, adv, xo, yo = glyphs[b - first]
        for i in range(gw * gh):
            if bitmap[off + i // 8] & (0x80 >> (i % 8)):
                dot(x + xo + i % gw, baseline + yo + i // gw, color)
        x += adv
    return x


def fit_title(x, baseline, text, width, size=12):
    """Like the firmware's fitTitle(): shorten with '..' instead of overflowing."""
    shown = text
    while title_width(shown, size) > width and len(shown) > 3:
        shown = shown[:-3].rstrip() + ".." if shown.endswith("..") else shown[:-1].rstrip() + ".."
    return title(x, baseline, shown, size)


def small(x, y, text, scale=1, color=BLACK, align="l"):
    """Classic 6x8 GFX font (cp437); x/y = top-left like the firmware."""
    data = text.encode("cp437")
    if align == "r":
        x -= 6 * scale * len(data)
    elif align == "c":
        x -= 3 * scale * len(data)
    for b in data:
        for col in range(5):
            bits = GLCD[b * 5 + col]
            for row in range(8):
                if bits & (1 << row):
                    for sx in range(scale):
                        for sy in range(scale):
                            dot(x + col * scale + sx, y + row * scale + sy, color)
        x += 6 * scale
    return x


# ------------------------------------------------------------ weather symbols
def weather_icon(x, y, code, div=3, night=False):
    """Port of the firmware's forecastIcon() (3-day weather report symbols)."""
    def p(v):
        q = v / div
        return int(math.copysign(math.floor(abs(q) + 0.5), q))

    def line(x1, y1, x2, y2):
        d.line((x + p(x1), y + p(y1), x + p(x2), y + p(y2)), fill=BLACK)

    def disc(dx, dy, r, color):
        r = p(r)
        d.ellipse((x + p(dx) - r, y + p(dy) - r, x + p(dx) + r, y + p(dy) + r), fill=color)

    def ring(dx, dy, r):
        r = p(r)
        d.ellipse((x + p(dx) - r, y + p(dy) - r, x + p(dx) + r, y + p(dy) + r), outline=BLACK)

    def round_rect(dx, dy, w, h, r, color):
        d.rounded_rectangle((x + p(dx), y + p(dy), x + p(dx) + p(w) - 1, y + p(dy) + p(h) - 1),
                            radius=p(r), fill=color)

    if code < 0:
        small(x - 5, y - 6, "?", 2)
        return
    if code <= 2 and night:
        disc(-18, -15, 26, BLACK)
        disc(-6, -24, 23, WHITE)
        if code == 0:
            return
    elif code <= 2:
        ring(-18, -15, 23)
        ring(-18, -15, 22)
        for i in range(8):
            a = i * math.pi / 4
            line(-18 + int(30 * math.cos(a)), -15 + int(30 * math.sin(a)),
                 -18 + int(39 * math.cos(a)), -15 + int(39 * math.sin(a)))
        if code == 0:
            return
    disc(-23, 3, 21, BLACK)
    disc(2, -13, 30, BLACK)
    disc(31, 5, 23, BLACK)
    round_rect(-40, 0, 91, 29, 13, BLACK)
    disc(-23, 3, 18, WHITE)
    disc(2, -13, 27, WHITE)
    disc(31, 5, 20, WHITE)
    round_rect(-37, 0, 85, 26, 10, WHITE)
    if code in (45, 48):
        for row in range(3):
            d.line((x + p(-45), y + p(36 + row * 8), x + p(-45) + p(92) - 1, y + p(36 + row * 8)),
                   fill=BLACK)
    elif 51 <= code < 95:
        snow = 71 <= code <= 77 or code in (85, 86)
        for i in (-1, 0, 1):
            xx = i * 28
            if snow:
                line(xx - 5, 39, xx + 5, 49)
                line(xx + 5, 39, xx - 5, 49)
                d.line((x + p(xx), y + p(37), x + p(xx), y + p(37) + p(15) - 1), fill=BLACK)
            else:
                line(xx + 4, 36, xx - 3, 51)
                line(xx + 5, 36, xx - 2, 51)
    elif code >= 95:
        d.polygon([(x + p(4), y + p(30)), (x + p(-13), y + p(52)), (x + p(5), y + p(48))], fill=BLACK)
        d.polygon([(x + p(5), y + p(46)), (x + p(-5), y + p(70)), (x + p(18), y + p(43))], fill=BLACK)


# ------------------------------------------------------------ launch sectors
# Same model as the firmware (components/bdgs/display/sites_model.*): a site's
# launch directions are a 16-bit mask, bit 0 = N ... bit 15 = NNW, one bit per
# 22.5 degree sector centred on its compass point. 0 = no data, 0xFFFF = all.
SECTORS = ["N", "NNO", "NO", "ONO", "O", "OSO", "SO", "SSO", "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"]


def mask(*parts):
    """mask("S"), mask("S-SW"), mask("O", "W"), mask("alle")"""
    bits = 0
    for part in parts:
        if part == "alle":
            return 0xFFFF
        first, _, last = part.partition("-")
        sector, end = SECTORS.index(first), SECTORS.index(last or first)
        while True:
            bits |= 1 << sector
            if sector == end:
                break
            sector = (sector + 1) % 16
    return bits


def wind_sector(degrees):
    """siteWindSector(): the sector a wind bearing falls into."""
    return int((degrees % 360 + 11.25) / 22.5) % 16


def matches_wind(directions, degrees):
    """siteMatchesWind(): the wind comes from one of the site's launch sectors."""
    return bool(directions & (1 << wind_sector(degrees)))


def directions_text(directions):
    """siteDirectionsText(): clockwise runs in compass order, e.g. 'S-SW' or 'O W'."""
    if not directions:
        return "keine Angabe"
    if directions == 0xFFFF:
        return "alle"
    start = 0
    while directions & (1 << start):
        start += 1
    runs, step = [], 0
    while step < 16:
        sector = (start + step) % 16
        if directions & (1 << sector):
            length = 1
            while directions & (1 << ((sector + length) % 16)):
                length += 1
            runs.append((sector, length))
            step += length
        else:
            step += 1
    runs.sort()
    return " ".join(SECTORS[s] if n == 1 else f"{SECTORS[s]}-{SECTORS[(s + n - 1) % 16]}" for s, n in runs)


def compass_arrow(r):
    return 9 if r >= 13 else 7 if r >= 9 else 5        # siteCompassArrow()


def compass_extent(r):
    return r + compass_arrow(r)                         # siteCompassExtent()


def site_compass(cx, cy, r, directions, wind_from=None):
    """Port of the firmware's siteCompass(): north-up ring, every launch sector
    of the site filled black (22.5 degrees each), all-round sites as a bold
    ring. The wind arrow sits outside the ring on the side the wind comes
    FROM; its head ends at the rim and points to the centre (airflow)."""
    def ring(radius):
        d.ellipse((cx - radius, cy - radius, cx + radius, cy + radius), outline=BLACK)

    if directions == 0xFFFF:
        for i in range(4 if r >= 10 else 3):
            ring(r - i)
    else:
        for sector in range(16):
            if not directions & (1 << sector):
                continue
            if r >= 20:                                        # explanation sheet only
                d.pieslice((cx - r, cy - r, cx + r, cy + r), sector * 22.5 - 101.25,
                           sector * 22.5 - 78.75, fill=BLACK)
                continue
            degrees = sector * 22.5 - 11.25
            while degrees <= sector * 22.5 + 11.25 + 0.1:
                a = math.radians(degrees)
                d.line((cx, cy, cx + round(r * math.sin(a)), cy - round(r * math.cos(a))), fill=BLACK)
                degrees += 1.5
        ring(r)
    if wind_from is None:
        return
    arrow = compass_arrow(r) if r < 20 else r // 2
    a = math.radians(wind_from)
    ux, uy = math.sin(a), -math.cos(a)

    def at(radius, side):
        return (cx + round(radius * ux - side * uy), cy + round(radius * uy + side * ux))

    d.line((at(r + arrow, 0), at(r + 1, 0)), fill=BLACK, width=1 if r < 20 else 3)
    barb = max(2, arrow // 3)
    back = r + 1 + max(3, arrow - 4)
    d.polygon([at(r + 1, 0), at(back, -barb), at(back, barb)], fill=BLACK, outline=BLACK)


def rain_mark(x, y):
    for i in range(3):
        d.line((x + 2 + i * 4, y, x + i * 4, y + 4), fill=BLACK)


def thunder_mark(x, y):
    d.polygon([(x + 5, y), (x + 1, y + 4), (x + 4, y + 4), (x + 2, y + 8), (x + 8, y + 3), (x + 5, y + 3)],
              fill=BLACK)


# ------------------------------------------------------------ example data
# name, launch sector mask, distance km, speed factor, direction offset, old forecast
SITES = [
    ("Kammweg", mask("S-SW"), 14.2, 0.95, 0, False),            # three neighbouring sectors
    ("Hangwiese Süd", mask("SSW"), 6.1, 0.90, 2, False),        # one sector: SSW only
    ("Almwiese West", mask("S", "WSW-W"), 21.5, 0.80, 0, False),  # two separate ranges
    ("Südrampe", mask("SW"), 8.7, 1.05, -2, False),             # one sector: SW only
    ("Sonnenhang", mask("S"), 3.4, 0.85, -3, False),            # one sector: S only
    ("Nordkante", mask("N"), 4.8, 0.90, 0, False),              # never fits these winds: not listed
    ("Ohne Angabe", 0, 2.0, 0.90, 0, False),                    # no direction data: never listed
]
MORE_SITES = [
    ("Winde Nord", mask("alle"), 5.2, 0.70, 0, False),          # all-round
    ("Breithang", mask("SO-SW"), 17.9, 0.85, 4, False),         # five sectors
    ("Westgrat", mask("WSW-WNW"), 12.0, 1.00, 6, True),
    ("Talblick", mask("O", "W"), 9.3, 0.90, 14, False),         # opposite sectors
    ("Jochwiese", mask("SSW-SW"), 26.4, 1.00, -4, False),
    ("Steinbruch Süd", mask("SSO-S"), 11.1, 0.80, -6, False),
    ("Lerchenhang", mask("S-SSW"), 31.0, 1.02, 5, True),
    ("Birkenkopf", mask("SW-W"), 19.6, 0.92, -8, False),
    ("Mühlberg", mask("SSW"), 23.3, 0.78, 10, False),
    ("Rehwiese", mask("WSW"), 28.8, 0.88, 4, False),
    ("Hirschsprung", mask("SW"), 34.5, 0.97, -10, False),
    ("Eulenstein", mask("N", "S"), 15.7, 0.83, 0, False),
]


def cell(site, base_dir, base_speed, wx_code, missing=False):
    """Limit check of one site and hour: mean wind, gust and launch sectors."""
    name, directions, km, factor, offset, old = site
    if missing:
        return {"state": "missing", "wx": wx_code}
    direction = (base_dir + offset) % 360
    speed = round(base_speed * factor)
    gust = round(base_speed * factor * 1.4 + 4)
    ok = MIN_WIND <= speed <= MAX_WIND and gust <= MAX_GUST and matches_wind(directions, direction)
    return {"state": "ok" if ok else "out", "from": direction, "speed": speed, "gust": gust, "wx": wx_code}


def site_weather(site, step):
    """Invented WMO code of this site and hour; each site has its own course."""
    seed = sum(site[0].encode("latin-1")) + 3 * step
    far = site[2] > 10
    if far and step in (6, 7):
        return 80 if seed % 3 else 95                        # afternoon showers, a thunderstorm
    return (0, 1, 2, 2, 3, 1, 2, 3, 45)[seed % 9] if step < 2 else (1, 2, 2, 3, 2, 1, 3)[seed % 7]


def today_cells(site):
    cells = []
    for hour in range(9, 20):
        base_dir = 178 + 7 * (hour - 9)                       # S in the morning, WSW in the evening
        base_speed = 10 + 11 * math.sin(math.pi * (hour - 8) / 12)
        wx = site_weather(site, hour - 9)
        if site[0] == "Sonnenhang" and hour == 13:
            wx = -1                                           # weather code not delivered
        cells.append(cell(site, base_dir, base_speed, wx, missing=site[0] == "Kammweg" and hour == 16))
    return cells


TWO_DAYS = [  # per time: base direction, base speed, station weather code
    [(185, 12, 2), (200, 18, 1), (222, 20, 2), (243, 14, 3)],          # tomorrow
    [(205, 15, 3), (226, 21, 61), (250, 24, 80), (272, 18, 3)],        # day after
]


def two_day_cells(site):
    cells = []
    for day, times in enumerate(TWO_DAYS):
        for i, (base_dir, base_speed, code) in enumerate(times):
            wx = 61 if day == 1 and i in (1, 2) and site[2] > 6 else site_weather(site, 2 + i + 3 * day)
            if site[0] == "Sonnenhang" and day == 0 and i == 2:
                wx = -1                                       # weather code not delivered
            cells.append(cell(site, base_dir, base_speed, wx,
                              missing=site[0] == "Kammweg" and day == 1 and i == 3))
    return cells


def flyable_rows(sites, cells_of):
    rows = []
    for site in sites:
        cells = cells_of(site)
        count = sum(c["state"] == "ok" for c in cells)
        if count:
            rows.append((site, cells, count))
    rows.sort(key=lambda row: (-row[2], row[0][2]))            # longest flyable first, then nearest
    return rows


# ------------------------------------------------------------ shared drawing
LEGEND = [
    "Wettersymbol = Ortsprognose des jeweiligen Geländes | Kreis, Nord oben: schwarz = Startrichtungen, "
    "Ring = Rundumstart",
    "Pfeil außen = Wind: steht dort, woher er kommt, Spitze zeigt wohin er weht | "
    "23/30 = Wind in Startplatzhöhe / Bodenböe, km/h",
    "- außerhalb der Grenzwerte | ? keine Daten (Wetter bzw. Wind) | * ältere Prognose",
]
TABLE_B = 425                                          # bottom of the table frame


def header(heading, sub, page_label, line3):
    limits = f"Grenzwerte: Wind {MIN_WIND}-{MAX_WIND}, Böe bis {MAX_GUST} km/h"
    room = 788 - 6 * max(len(limits), len(line3)) - 14        # left of the right-hand block
    size = 18 if 12 + title_width(heading, 18) <= room else 12
    end = title(12, 34, heading, size)
    if sub and end + 12 + title_width(sub) <= room:
        title(end + 12, 34, sub, 12)
    badge = "ENTWURF - BEISPIELDATEN"
    bw = 6 * len(badge) + 8
    d.rectangle((W - 10 - bw, 3, W - 10, 14), fill=BLACK)
    small(W - 10 - bw + 4, 5, badge, color=WHITE)
    small(W - 10 - bw - 6, 5, page_label, align="r")
    small(788, 18, limits, align="r")
    small(788, 30, line3, align="r")
    d.rectangle((0, 42, W - 1, 43), fill=BLACK)


def footer():
    for i, text in enumerate(LEGEND):
        assert len(text) <= 130, (len(text), text)             # 6 px per character, 780 px
        small(10, TABLE_B + 5 + 11 * i, text)
    d.line((0, 463, W - 1, 463), fill=BLACK, width=1)
    small(10, 469, "BEISPIELDATEN | Modellprognose ICON-D2/EU (Open-Meteo) mit Grenzwertprüfung | "
          "keine Flugfreigabe, keine Flugwetterberatung")


def dotted_h(x0, x1, y, step=4):
    for x in range(x0, x1 + 1, step):
        dot(x, y)


def dotted_v(x, y0, y1, step=4):
    for y in range(y0, y1 + 1, step):
        dot(x, y)


def value(cx, baseline, c, gust_scale):
    """'23/30': wind at launch height bold, ground gust after the slash."""
    speed, gust = str(c["speed"]), f"/{c['gust']}"
    if gust_scale == 2:                                        # wide column: all in the title font
        title(cx, baseline, speed + gust, 12, align="c")
        return
    width = title_width(speed) + 6 * len(gust)
    end = title(cx - width // 2, baseline, speed, 12)
    small(end, baseline - 7, gust)


CELL_H = 54                                            # row height one cell needs


def draw_cell(x0, y0, cw, row_h, site, c):
    wide = cw >= 70
    div, r = 3, 7 if wide else 6                               # symbols as on the diagram page
    top = y0 + (row_h - CELL_H) // 2
    line = top + 15                                            # centre line of symbol and compass
    base = top + CELL_H - 3                                    # baseline of the value
    cx = x0 + cw // 2
    icon_x = x0 + (21 if wide else 17)
    code = c["wx"]
    if code < 0:
        small(icon_x - 5, line - 7, "?", 2)
    else:
        weather_icon(icon_x + ((18 // div) if code == 0 else 0), line, code, div)
    if c["state"] == "missing":
        small(cx, base - 13, "?", 2, align="c")
    elif c["state"] == "out":
        d.line((cx - 4, base - 6, cx + 4, base - 6), fill=BLACK, width=1)
    else:
        site_compass(x0 + cw - 2 - compass_extent(r), line, r, site[1], c["from"])
        d.rectangle((x0 + 3, base - 15, x0 + cw - 3, base + 1), fill=WHITE)   # clear of a thunderbolt
        value(cx, base, c, 2 if wide else 1)


def draw_rows(rows, top, bottom, name_r, x0, cw, columns, unit_text, day_split=None):
    row_h = min(64, (bottom - top) // len(rows))
    for i, (site, cells, count) in enumerate(rows):
        y0 = top + i * row_h
        cy = y0 + row_h // 2
        if i:
            dotted_h(10, x0 + columns * cw, y0, 3)
        name = site[0] + (" *" if site[5] else "")
        span = f"{count} h" if unit_text == "h" else f"{count} von {len(cells)}"
        if row_h >= 40:
            fit_title(12, cy - 1, name, name_r - 14)
            sub = f"Start {directions_text(site[1])} | {span} | {site[2]:.1f} km".replace(".", ",")
            if 6 * len(sub) > name_r - 14:                     # too long: the distance goes first
                sub = f"Start {directions_text(site[1])} | {span}"
            small(12, cy + 5, sub)
        else:                                                  # dense: hours only where they fit
            tag = f"{count}h" if unit_text == "h" else f"{count}/{len(cells)}"
            if title_width(name) <= name_r - 20 - 6 * len(tag):
                small(name_r - 2, cy - 4, tag, align="r")
            fit_title(12, cy + 8, name, name_r - 14)
        for col, c in enumerate(cells):
            draw_cell(x0 + col * cw, y0, cw, row_h, site, c)
    end = top + len(rows) * row_h
    for col in range(columns + 1):
        x = x0 + col * cw
        if day_split and col == day_split:
            d.line((x, top - 44, x, end), fill=BLACK, width=2)
        else:
            dotted_v(x, top, end, 3)
    return end


def save(stem):
    out = img.point(lambda v: 255 if v > 127 else 0).convert("1")
    out.save(HERE / f"{stem}.png")
    out.resize((W * 2, H * 2), Image.NEAREST).save(HERE / f"{stem}@2x.png")
    print("wrote", HERE / f"{stem}.png")


# ------------------------------------------------------------ page 1: today
def page_today(sites, stem, page_label, max_rows=6):
    new_page()
    rows = flyable_rows(sites, today_cells)
    shown, rest = rows[:max_rows], len(rows) - min(len(rows), max_rows)
    parts = max(1, -(-len(rows) // max_rows))
    header("Heute Fluggelände" + (f" Teil 1/{parts}" if parts > 1 else ""), "", page_label,
           f"So 12.07. | Stand 06:00 | {len(shown)} von {len(rows)} fliegbar")
    name_r, x0, cw = 150, 154, 58
    d.rounded_rectangle((6, 48, 793, TABLE_B), radius=8, outline=BLACK, width=1)
    small(12, 58, "Uhr, Ortszeit")
    for col in range(11):
        title(x0 + col * cw + cw // 2, 68, f"{9 + col:02d}", 12, align="c")
    d.line((7, 73, 792, 73), fill=BLACK, width=1)
    draw_rows(shown, 75, TABLE_B - 2, name_r, x0, cw, 11, "h")
    footer()
    save(stem)


# ------------------------------------------------------------ page 2: two days
def page_two_days(sites, stem, page_label, max_rows=6):
    new_page()
    rows = flyable_rows(sites, two_day_cells)
    shown, rest = rows[:max_rows], len(rows) - min(len(rows), max_rows)
    parts = max(1, -(-len(rows) // max_rows))
    header(f"Vorausschau Fluggelände Teil 1/{parts}", "", page_label,
           f"Stand 12.07. 06:00 | {len(shown)} von {len(rows)} möglich")
    name_r, x0, cw = 174, 178, 76
    d.rounded_rectangle((6, 48, 793, TABLE_B), radius=8, outline=BLACK, width=1)
    for day, label in enumerate(("MORGEN · Mo 13.07.", "ÜBERMORGEN Di 14.07.")):
        left = x0 + day * 4 * cw
        d.rectangle((left + 2, 50, left + 4 * cw - 2, 70), fill=BLACK)
        title(left + 2 * cw, 67, label, 12, WHITE, align="c")
        for i in range(4):
            title(left + i * cw + cw // 2, 90, f"{9 + 3 * i:02d}", 12, align="c")
    small(12, 80, "Uhr, Ortszeit")
    d.line((7, 95, 792, 95), fill=BLACK, width=1)
    draw_rows(shown, 97, TABLE_B - 2, name_r, x0, cw, 8, "x", day_split=4)
    footer()
    save(stem)


# ------------------------------------------------------------ symbol sheet
def page_symbols(stem):
    """Explanation sheet, not a device page: the launch symbol for typical masks."""
    new_page()
    header("Startrichtungs-Symbol", "", "Erläuterung", "kein Displayinhalt, nur zur Abstimmung")
    examples = [mask("S"), mask("SSW"), mask("SW"), mask("S-SW"), mask("SO-SW"),
                mask("WSW-WNW"), mask("S", "W"), mask("O", "W"), mask("alle"), 0]
    wind = 200
    small(12, 52, f"Alle Beispiele mit demselben Wind aus {wind}° (Sektor {SECTORS[wind_sector(wind)]}). "
          "Schwarz = Startsektoren des Geländes, je 22,5° um die Himmelsrichtung.")
    small(12, 64, "Der Pfeil steht außen auf der Seite, aus der der Wind kommt; seine Spitze zeigt zur Mitte "
          "(Strömungsrichtung). Nord ist oben.")
    for i, directions in enumerate(examples):
        cx, cy = 80 + (i % 5) * 160, 146 + (i // 5) * 186
        site_compass(cx, cy, 44, directions, wind)
        for letter, (dx, dy) in {"N": (-3, -56), "W": (-56, -4), "O": (50, -4)}.items():
            small(cx + dx, cy + dy, letter)
        title(cx, cy + 92, directions_text(directions), 12, align="c")
        fits = matches_wind(directions, wind)
        small(cx, cy + 98, "Richtung passt" if fits else
              "keine Richtungsangabe" if not directions else "Richtung passt nicht", align="c")
    d.line((0, 463, W - 1, 463), fill=BLACK, width=1)
    small(10, 469, "BEISPIELDATEN | Sektoren und Pfeil wie in der bestehenden Geländeübersicht der Firmware "
          "(siteCompass) | keine Flugfreigabe")
    save(stem)


if __name__ == "__main__":
    page_today(SITES, "fluggelaende-heute-entwurf", "Seite 2/6")
    page_today(SITES + MORE_SITES, "fluggelaende-heute-entwurf-viele", "Seite 2/8")
    page_two_days(SITES, "fluggelaende-2tage-entwurf", "Seite 3/6")
    page_two_days(SITES + MORE_SITES, "fluggelaende-2tage-entwurf-viele", "Seite 4/8")
    page_symbols("fluggelaende-symbole-entwurf")
