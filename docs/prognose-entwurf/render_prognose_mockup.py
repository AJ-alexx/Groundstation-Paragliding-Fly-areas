#!/usr/bin/env python3
"""Design mockup: hourly wind forecast page (09-20 h) for the 800x480 1-bit e-paper.

Not firmware. Draws with the firmware's own bitmap fonts (FlatSansBold GFX
headers + classic 5x7 glcdfont) so glyph metrics match the real panel 1:1.

Usage:
  Install Pillow, then run: python3 docs/prognose-entwurf/render_prognose_mockup.py [TERRAIN_M]
TERRAIN_M (argument or env, default 200) is the site's ground elevation in m ASL.
Height winds are absolute ASL levels: every level <= TERRAIN_M is omitted from
curves, legend and arrow rows (never reinterpreted as "above ground").
Non-default terrain writes fluggelaende-prognose-mockup-boden<TERRAIN_M>[@2x].png.
Optional: BDGS_REPO=/path/to/xiaoBreezeGSflat (read-only, fonts only).
"""
import math
import os
import re
import sys
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
REPO = Path(os.environ.get("BDGS_REPO", HERE.parents[1]))
W, H = 800, 480
BLACK, WHITE = 0, 255

# ----------------------------------------------------------------- example data
HOURS = list(range(9, 21))                      # 09..20, 12 hourly points
GROUND = [7, 8, 10, 12, 14, 15, 16, 15, 13, 11, 9, 8]          # 10 m mean, km/h
GUST = [13, 15, 19, 24, 28, 31, 33, 30, 25, 19, 15, 13]        # 10 m gusts
W500 = [15, 16, 17, 19, 21, 22, 24, 23, 22, 20, 19, 18]        # 500 m MSL
W1000 = [24, 25, 25, 26, 27, 29, 30, 31, 31, 30, 29, 28]       # 1000 m MSL
W1500 = [30, 31, 32, 33, 35, 36, 38, 38, 37, 36, 35, 34]       # 1500 m MSL
W2000 = [36, 37, 39, 41, 43, 44, 45, 44, 42, 41, 40, 40]       # 2000 m MSL
# Meteorological bearings (wind comes FROM); arrows are drawn FROM+180 = flow.
FROM_GROUND = [195, 200, 210, 220, 230, 240, 245, 250, 255, 265, 275, 285]
FROM_500 = [225, 230, 235, 240, 245, 250, 255, 260, 265, 270, 280, 290]
FROM_1000 = [250, 250, 255, 260, 260, 265, 270, 275, 280, 285, 290, 300]
FROM_1500 = [260, 260, 265, 268, 270, 275, 280, 285, 290, 295, 300, 308]
FROM_2000 = [270, 270, 275, 275, 280, 285, 290, 295, 300, 305, 310, 315]
TERRAIN_M = int(sys.argv[1] if len(sys.argv) > 1 else os.environ.get("TERRAIN_M", 200))
LEVEL_DATA = {500: (W500, FROM_500), 1000: (W1000, FROM_1000),
              1500: (W1500, FROM_1500), 2000: (W2000, FROM_2000)}
LEVELS = [h for h in sorted(LEVEL_DATA) if h > TERRAIN_M]      # skip <= ground

# ----------------------------------------------------------------- geometry
COL_X0, COL_W = 92, 58                          # 12 shared time columns
COL_X1 = COL_X0 + 12 * COL_W                    # 788
LABEL_R = 84                                    # right edge of left label column
FRAME_L, FRAME_R = 6, 793
CHART_T, CHART_B = 49, 274
PLOT_T, PLOT_B, V_MAX = 91, 241, 50             # 3 px per km/h
ARROW_T, ARROW_B = 280, 460
# Lower diagram: fixed, proportional height axis 0..2000 m ASL on every site.
ALT_MAX, ALT_Y_TOP, ALT_Y0 = 2000, 299, 453


def alt_y(m):
    return ALT_Y0 - m * (ALT_Y0 - ALT_Y_TOP) / ALT_MAX


GROUND_Y = round(alt_y(TERRAIN_M))              # terrain surface
ROW_Y = {h: round(alt_y(h)) for h in LEVELS}
ROW_Y[0] = GROUND_Y                             # ground wind sits on the surface
_ys = sorted(ROW_Y.values())
_gap = min((b - a for a, b in zip(_ys, _ys[1:])), default=99)
ARROW_LEN = max(18, min(32, _gap - 2))          # never let two rows touch


def cx(i):
    return COL_X0 + COL_W // 2 + i * COL_W


def vy(v):
    return PLOT_B - v * (PLOT_B - PLOT_T) / V_MAX


# ----------------------------------------------------------------- fonts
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


# ----------------------------------------------------------------- primitives
def gust_dither(x, y):
    """~1/16 black, staggered: light enough that every line stays readable."""
    return y % 4 == 1 and (x + (2 if (y // 4) % 2 else 0)) % 4 == 1


def frame(l, t, r, b):
    d.rounded_rectangle((l, t, r, b), radius=8, outline=BLACK, width=1)


def styled_line(points, pattern, thick=2):
    """Polyline stamped along arc length. pattern = [(on, off), ...] in px."""
    period = sum(a + b for a, b in pattern)
    s = 0.0
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        seg = math.hypot(x1 - x0, y1 - y0)
        n = max(1, int(seg * 2))
        for k in range(n):
            t = k / n
            pos, on = (s + t * seg) % period, False
            for a, b in pattern:
                if pos < a:
                    on = True
                    break
                pos -= a + b
                if pos < 0:
                    break
            if on:
                x, y = round(x0 + t * (x1 - x0)), round(y0 + t * (y1 - y0))
                d.rectangle((x, y, x + thick - 1, y + thick - 1), fill=BLACK)
        s += seg


SOLID = [(1, 0)]
DOTTED = [(1, 7)]                        # 500 m
DASHED = [(7, 5)]                        # 1000 m, short dash
LONGDASH = [(18, 6)]                     # 1500 m, long dash
DASHDOT = [(12, 5), (1.5, 5.5)]          # 2000 m
PATTERN = {500: DOTTED, 1000: DASHED, 1500: LONGDASH, 2000: DASHDOT}   # fixed per level on every site


def flow_arrow(x, y, from_deg, length=ARROW_LEN):
    """North-up arrow pointing where the air moves TO (FROM bearing + 180)."""
    a = math.radians(from_deg + 180)
    ux, uy = math.sin(a), -math.cos(a)
    nx, ny = -uy, ux
    half, head_l, head_w, shaft = length / 2, round(length * 0.43), round(length * 0.23), 1.5
    tip = (x + ux * half, y + uy * half)
    tail = (x - ux * half, y - uy * half)
    neck = (tip[0] - ux * head_l, tip[1] - uy * head_l)
    body = [(tail[0] + nx * shaft, tail[1] + ny * shaft),
            (neck[0] + nx * shaft, neck[1] + ny * shaft),
            (neck[0] - nx * shaft, neck[1] - ny * shaft),
            (tail[0] - nx * shaft, tail[1] - ny * shaft)]
    head = [tip, (neck[0] + nx * head_w, neck[1] + ny * head_w),
            (neck[0] - nx * head_w, neck[1] - ny * head_w)]
    for ox in range(-3, 4):                     # white halo over hatch / level lines
        for oy in range(-3, 4):
            for poly in (body, head):
                d.polygon([(px_ + ox, py_ + oy) for px_, py_ in poly], fill=WHITE, outline=WHITE)
    d.polygon([(tail[0] + nx * shaft, tail[1] + ny * shaft),
               (neck[0] + nx * shaft, neck[1] + ny * shaft),
               (neck[0] - nx * shaft, neck[1] - ny * shaft),
               (tail[0] - nx * shaft, tail[1] - ny * shaft)], fill=BLACK, outline=BLACK)
    d.polygon([tip, (neck[0] + nx * head_w, neck[1] + ny * head_w),
               (neck[0] - nx * head_w, neck[1] - ny * head_w)], fill=BLACK, outline=BLACK)


# ----------------------------------------------------------------- header
end = title(12, 34, "Testgelände", 18)
title(end + 14, 34, "So 13.12. · Wind 09-20 Uhr", 12)
small(788, 6, "BEISPIELDATEN | Seite 4/5", align="r")
small(788, 18, f"{TERRAIN_M} m ü. M. | 47.12346, 11.65432", align="r")
small(788, 30, "Stand 13.12. 06:00 | Abruf vor 2 h", align="r")
d.rectangle((0, 42, W - 1, 43), fill=BLACK)

# ----------------------------------------------------------------- wind chart
frame(FRAME_L, CHART_T, FRAME_R, CHART_B)

# gust band first, so every curve is drawn over it
ground_pts = [(cx(i), vy(v)) for i, v in enumerate(GROUND)]
gust_pts = [(cx(i), vy(v)) for i, v in enumerate(GUST)]
mask = Image.new("1", (W, H), 0)
ImageDraw.Draw(mask).polygon(gust_pts + ground_pts[::-1], fill=1)
mpx = mask.load()
for y in range(PLOT_T, PLOT_B + 1):
    for x in range(COL_X0, COL_X1):
        if mpx[x, y] and gust_dither(x, y):
            px[x, y] = BLACK
d.line(gust_pts, fill=BLACK, width=1)
d.line((gust_pts[0], ground_pts[0]), fill=BLACK, width=1)
d.line((gust_pts[-1], ground_pts[-1]), fill=BLACK, width=1)

# sparse grid + axis labels
for v in range(0, V_MAX + 1, 10):
    y = round(vy(v))
    if v == 0:
        d.line((COL_X0, y, COL_X1, y), fill=BLACK, width=1)
    else:
        for x in range(COL_X0, COL_X1 + 1, 6):
            dot(x, y)
    if v < V_MAX:
        title(LABEL_R, y + 9, str(v), 12, align="r")
small(LABEL_R, PLOT_T - 3, "km/h", align="r")
for i, h in enumerate(HOURS):
    d.line((cx(i), PLOT_B, cx(i), PLOT_B + 4), fill=BLACK, width=1)
    title(cx(i), 267, f"{h:02d}", 12, align="c")

# curves over the band
for h in LEVELS:
    styled_line([(cx(i), vy(v)) for i, v in enumerate(LEVEL_DATA[h][0])],
                PATTERN[h], 3 if h == 500 else 2)
styled_line(ground_pts, SOLID)
for x, y in ground_pts:
    d.ellipse((x - 3, y - 3, x + 4, y + 4), fill=BLACK)

# legend, one evenly spread row
LEGEND = [("Boden", "ground"), ("Böen", "gust")] + [(f"{h} m", PATTERN[h]) for h in LEVELS]
SAMPLE, GAP = (38, 7) if len(LEGEND) <= 5 else (30, 5)
widths = [SAMPLE + GAP + title_width(t) for t, _ in LEGEND]
space = (COL_X1 - 4 - 20 - sum(widths)) // (len(LEGEND) - 1)
lx, base = 20, 77
for (text, kind), wd in zip(LEGEND, widths):
    my = base - 9
    if kind == "ground":
        styled_line([(lx, my), (lx + SAMPLE, my)], SOLID)
        d.ellipse((lx + SAMPLE // 2 - 3, my - 3, lx + SAMPLE // 2 + 4, my + 4), fill=BLACK)
    elif kind == "gust":
        for yy in range(my - 7, my + 8):
            for xx in range(lx, lx + SAMPLE):
                if gust_dither(xx, yy):
                    px[xx, yy] = BLACK
        d.rectangle((lx, my - 8, lx + SAMPLE, my + 8), outline=BLACK, width=1)
    else:
        styled_line([(lx, my), (lx + SAMPLE, my)], kind, 3 if kind is DOTTED else 2)
    title(lx + SAMPLE + GAP, base, text, 12)
    lx += wd + space

# ----------------------------------------------------------------- flow arrows
frame(FRAME_L, ARROW_T, FRAME_R, ARROW_B)
small(LABEL_R, ALT_Y_TOP + 13, "m ü. M.", align="r")

# underground: hatched from 0 m up to the terrain surface, thin boundary on top
for y in range(GROUND_Y + 1, ALT_Y0):
    for x in range(COL_X0 + 1, COL_X1):
        if (x - y) % 7 == 0:                    # "\\" hatch, against the usual flow
            dot(x, y)
d.line((COL_X0, GROUND_Y, COL_X1, GROUND_Y), fill=BLACK, width=1)
d.line((COL_X0, ALT_Y0, COL_X1, ALT_Y0), fill=BLACK, width=1)
d.line((COL_X0, ALT_Y_TOP, COL_X0, ALT_Y0), fill=BLACK, width=1)

# ground label block: bold "Boden" centred on the surface, exact elevation below
blocked = [(GROUND_Y - 10, GROUND_Y + 21)]
title(LABEL_R, GROUND_Y + 9, "Boden", 12, align="r")
small(LABEL_R, GROUND_Y + 13, f"{TERRAIN_M} m", align="r")

# fixed scale 0/500/1000/1500/2000: bold where a wind row exists, small marker otherwise
for m in (0, 500, 1000, 1500, 2000):
    y = round(alt_y(m))
    d.line((COL_X0 - 4, y, COL_X0, y), fill=BLACK, width=1)
    if m in LEVELS:
        for x in range(COL_X0 + 3, COL_X1 + 1, 6):
            dot(x, y)
        title(LABEL_R, y + 9, str(m), 12, align="r")
    else:
        top = min(y - 3, ALT_Y0 - 7)
        if all(top + 8 <= a or top >= b for a, b in blocked):
            small(LABEL_R, top, str(m), align="r")

# arrows: only levels above terrain, plus the ground wind on the surface itself
for key in LEVELS[::-1] + [0]:
    bearings = FROM_GROUND if key == 0 else LEVEL_DATA[key][1]
    for i, b in enumerate(bearings):
        flow_arrow(cx(i), ROW_Y[key], b)

# ----------------------------------------------------------------- footer
d.line((0, 463, W - 1, 463), fill=BLACK, width=1)
small(12, 469, "Modellprognose - keine Flugfreigabe | DWD ICON-D2 / Open-Meteo (CC BY 4.0) | "
      "Höhen m ü. M. | Pfeil = Strömungsrichtung, Nord oben")

out = img.point(lambda v: 255 if v > 127 else 0).convert("1")
stem = "fluggelaende-prognose-mockup" + ("" if TERRAIN_M == 200 else f"-boden{TERRAIN_M}")
out.save(HERE / f"{stem}.png")
out.resize((W * 2, H * 2), Image.NEAREST).save(HERE / f"{stem}@2x.png")
print("wrote", HERE / f"{stem}.png")
