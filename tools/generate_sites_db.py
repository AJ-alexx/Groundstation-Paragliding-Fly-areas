#!/usr/bin/env python3
"""Generate the launch-site database from the uploaded DHV Garmin CSV.

Reads dhvgelaende_garmincsv_de.csv (longitude,latitude,"description"; UTF-8,
no header) and writes components/bdgs/display/sites_db.inc, a read-only table
compiled into flash. The original CSV is never modified.

Description structure (validated, never guessed):
  <name segments...>, <classification>, <direction tokens...>
- Exactly one classification token per row: "GS", "HG" or "GS und HG".
- Everything before it is the site name; its commas are part of the name.
- Everything after it is launch directions: 16 German compass points
  (N, NNO, NO, ONO, O, OSO, SO, SSO, S, SSW, SW, WSW, W, WNW, NW, NNW),
  single or as a range "A-B".

Direction ranges run CLOCKWISE from A to B, both inclusive, wrapping across
north: sectors = ((index(B) - index(A)) mod 16) + 1. Evidence from this data:
all 20 full-circle forms ("NNO-N", "S-SSO", span 16) belong to airfields,
plateaus and winch sites (Flugplatz Hartenstein, Flugplatz Neustadt-Glewe,
Geba Plateau, WS Blocksberg, ...), where an all-round winch launch is the
plain reading, while genuinely short north-crossing arcs are written in
clockwise order ("NNW-N", "NW-N", "N-NNO"). A full-circle range is therefore
kept as "all 16 sectors", never reinterpreted as a short reversed arc.

Filter rules (user decision, applied to marker TOKENS, not substrings):
- Rows without GS in the classification (pure "HG") are discarded.
- "LP" (Landeplatz) rows are discarded.
- "SP" (Startplatz) rows with GS become Hangstart.
- GS rows with neither SP nor LP become Schleppgelaende, including
  Uebungshang (UeH, Ue-Hang) and winch-site (WS) names.
Markers: a whitespace-separated token that is exactly "SP" or "LP", or a
compound "...-SP"/"...-LP" ("Top-LP", "Ausweich-LP", "Haupt-SP") at the START
of a comma segment, where it names the record's type. Mid-name compounds such
as "WS Hochries auf Drachen-LP" are location phrases, not type markers.
If a row carries both markers, SP wins (a launch record that doubles as a
landing spot stays a launch site); every such row is listed in the report.

Rows without any direction token are kept with directions = 0: they are never
matched against a wind direction, only counted as "not assessable".

Site IDs are FNV-1a 32-bit hashes of the raw source fields, so they are stable
across regenerations and independent of sort order. The output is byte-for-byte
deterministic for a given input.
"""

import csv
import re
import sys
import unicodedata
from decimal import Decimal
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "dhvgelaende_garmincsv_de.csv"
OUTPUT = ROOT / "components/bdgs/display/sites_db.inc"
ELEVATIONS = ROOT / "dhvgelaende_elevation.csv"

POINTS = ["N", "NNO", "NO", "ONO", "O", "OSO", "SO", "SSO",
          "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"]
INDEX = {p: i for i, p in enumerate(POINTS)}
CLASSES = {"GS", "HG", "GS und HG"}
KIND_TOWING, KIND_SLOPE = 0, 1


def fnv1a32(data: bytes) -> int:
    value = 0x811C9DC5
    for byte in data:
        value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    return value


def direction_mask(tokens, row):
    mask = 0
    for token in tokens:
        if "-" in token:
            first, last = token.split("-", 1)
            if first not in INDEX or last not in INDEX:
                raise SystemExit(f"row {row}: unknown direction token {token!r}")
            sectors = ((INDEX[last] - INDEX[first]) % 16) + 1
            for step in range(sectors):
                mask |= 1 << ((INDEX[first] + step) % 16)
        elif token in INDEX:
            mask |= 1 << INDEX[token]
        else:
            raise SystemExit(f"row {row}: unknown direction token {token!r}")
    return mask


def markers(name):
    """SP/LP marker tokens of a name; compounds only at segment starts."""
    has_sp = has_lp = False
    for segment in name.split(","):
        words = segment.strip().split()
        for position, word in enumerate(words):
            if word == "SP":
                has_sp = True
            elif word == "LP":
                has_lp = True
            elif position == 0 and re.fullmatch(r"\S+-SP", word):
                has_sp = True
            elif position == 0 and re.fullmatch(r"\S+-LP", word):
                has_lp = True
    return has_sp, has_lp


def coordinate(raw, row, what, limit):
    try:
        value = Decimal(raw.strip())
    except ArithmeticError:
        raise SystemExit(f"row {row}: {what} {raw!r} is not a number")
    if not value.is_finite() or abs(value) > limit:
        raise SystemExit(f"row {row}: {what} {raw!r} out of range")
    scaled = value.scaleb(6)
    if scaled != scaled.to_integral_value():
        raise SystemExit(f"row {row}: {what} {raw!r} has more than 6 decimals")
    return int(scaled)


def escape(text):
    return text.replace("\\", "\\\\").replace('"', '\\"')


def convert(source=SOURCE, output=OUTPUT, elevations=ELEVATIONS):
    with source.open(encoding="utf-8", newline="") as file:
        rows = list(csv.reader(file))
    sites, conflicts = [], []
    counts = {"rows": len(rows), "hg_only": 0, "lp": 0,
              "hangstart": 0, "schlepp": 0, "no_direction": 0, "full_circle": 0}
    for number, row in enumerate(rows, 1):
        if len(row) != 3:
            raise SystemExit(f"row {number}: expected 3 fields, got {len(row)}")
        lon = coordinate(row[0], number, "longitude", 180)
        lat = coordinate(row[1], number, "latitude", 90)
        parts = [part.strip() for part in row[2].split(",")]
        classes = [i for i, part in enumerate(parts) if part in CLASSES]
        if len(classes) != 1:
            raise SystemExit(f"row {number}: {len(classes)} classification tokens in {row[2]!r}")
        split = classes[0]
        if split == 0:
            raise SystemExit(f"row {number}: no name before classification in {row[2]!r}")
        name = ", ".join(parts[:split])
        if any(ord(c) < 32 or ord(c) == 127 for c in name) or \
                unicodedata.normalize("NFC", name) != name:
            raise SystemExit(f"row {number}: name {name!r} is not clean NFC UTF-8 text")
        if "GS" not in parts[split]:
            counts["hg_only"] += 1
            continue
        has_sp, has_lp = markers(name)
        if has_sp and has_lp:
            conflicts.append(name)
        if has_lp and not has_sp:
            counts["lp"] += 1
            continue
        kind = KIND_SLOPE if has_sp else KIND_TOWING
        counts["hangstart" if has_sp else "schlepp"] += 1
        mask = direction_mask(parts[split + 1:], number)
        if not mask:
            counts["no_direction"] += 1
        if mask == 0xFFFF:
            counts["full_circle"] += 1
        identity = fnv1a32("\n".join((name, row[0].strip(), row[1].strip())).encode())
        trace = ", ".join(parts[split:])
        sites.append((identity, lat, lon, mask, kind, name, trace))

    identities, unique, duplicates = {}, [], 0
    for site in sites:
        known = identities.get(site[0])
        if known is None:
            identities[site[0]] = site
            unique.append(site)
        elif known[:6] == site[:6]:
            duplicates += 1  # byte-identical source row repeated
        else:
            raise SystemExit(f"ID collision: {known[5]!r} and {site[5]!r}")
    sites = unique
    sites.sort(key=lambda s: (s[5].encode(), s[1], s[2]))
    counts["duplicates"] = duplicates

    elevation_by_id = {}
    if elevations.exists():
        with elevations.open(encoding="utf-8", newline="") as file:
            reader = csv.DictReader(file)
            if reader.fieldnames != ["id", "elevation_m"]:
                raise SystemExit(
                    f"{elevations}: expected CSV columns 'id,elevation_m'")
            for number, row in enumerate(reader, 2):
                try:
                    identity = int(row["id"], 0)
                    elevation = int(row["elevation_m"])
                except (TypeError, ValueError):
                    raise SystemExit(f"{elevations}: invalid ID or height on row {number}")
                if not -500 <= elevation <= 9000:
                    raise SystemExit(f"{elevations}: height out of range on row {number}")
                if identity in elevation_by_id:
                    raise SystemExit(f"{elevations}: duplicate site ID on row {number}")
                elevation_by_id[identity] = elevation
    known_ids = {site[0] for site in sites}
    unknown_ids = set(elevation_by_id) - known_ids
    if unknown_ids:
        raise SystemExit(
            f"{elevations}: {len(unknown_ids)} site IDs do not match the DHV database")
    counts["elevated"] = len(elevation_by_id)

    blob = __import__("subprocess").run(
        ["git", "hash-object", str(source)], capture_output=True, text=True, cwd=ROOT)
    provenance = blob.stdout.strip() if blob.returncode == 0 else "unversioned"
    lines = [
        "// Generated by tools/generate_sites_db.py. Do not edit.",
        f"// Source: {source.name} (git blob {provenance}), {counts['rows']} rows.",
        f"// Kept {len(sites)} GS sites: {counts['hangstart']} Hangstart (SP), "
        f"{counts['schlepp']} Schleppgelaende; discarded {counts['lp']} LP "
        f"and {counts['hg_only']} HG-only rows.",
        f"// {counts['no_direction']} sites without direction data (mask 0), "
        f"{counts['full_circle']} all-round (mask 0xFFFF).",
        "// Trailing comments keep the original classification and direction text.",
        f"const int kSiteDbCount = {len(sites)};",
        f'const char kSiteDbSource[] = "{source.name} {provenance}";',
        "const SiteRecord kSiteDb[] = {",
    ]
    for identity, lat, lon, mask, kind, name, trace in sites:
        elevation = elevation_by_id.get(identity)
        height_field = f", {elevation}" if elevation is not None else ""
        lines.append(f'  {{0x{identity:08X}u, {lat}, {lon}, 0x{mask:04X}u, {kind}, '
                     f'"{escape(name)}"{height_field}}},  // {trace}')
    lines.append("};")
    output.write_text("\n".join(lines) + "\n", encoding="utf-8")

    counts["kept"] = len(sites)
    counts["bytes"] = output.stat().st_size
    counts["conflicts"] = conflicts
    return counts


if __name__ == "__main__":
    result = convert()
    for key, value in result.items():
        print(f"{key}: {value}", file=sys.stderr)
    print(f"wrote {OUTPUT}", file=sys.stderr)
