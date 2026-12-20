#!/usr/bin/env python3
"""Import elevations from text extracted from the DHV KML export PDF."""

import argparse
import html
import json
import re
import sys
from collections import defaultdict
from decimal import Decimal
from pathlib import Path

from fetch_site_elevations import DATABASE, OUTPUT, write_csv

SITE = re.compile(
    r'^\s*\{0x([0-9A-Fa-f]{8})u,\s*(-?\d+),\s*(-?\d+),'
    r'\s*0x[0-9A-Fa-f]+u,\s*[01],\s*("(?:\\.|[^"\\])*")')
PLACEMARK = re.compile(r"<Placemark>(.*?)</Placemark>", re.S)


def parse_placemarks(text):
    locations = defaultdict(list)
    for block in PLACEMARK.findall(text):
        coord = re.search(
            r"<coordinates>\s*(-?\d+(?:\.\d+)?)\s*,\s*"
            r"(-?\d+(?:\.\d+)?)\s*</coordinates>", block)
        name = re.search(r"<name>(.*?)</name>", block, re.S)
        kind = re.search(r"<styleUrl>#dhv_(startplatz|schlepp|landeplatz)</styleUrl>", block)
        height = re.search(r"Höhe NN\s*(-?\d+)\s*m", block)
        if not (coord and name and kind):
            continue
        scaled = [Decimal(value) * 1_000_000 for value in coord.groups()]
        if any(value != value.to_integral_value() for value in scaled):
            continue
        lon, lat = (int(value) for value in scaled)
        locations[(lat, lon)].append(
            (html.unescape(name.group(1).strip()), int(height.group(1)) if height else None))
    if not locations:
        raise ValueError("No DHV placemarks with coordinates found in the extracted text")
    return locations


def match_sites(database, locations):
    elevations, unresolved = {}, []
    for line in database.splitlines():
        match = SITE.match(line)
        if not match:
            continue
        identity, lat, lon, name = match.groups()
        name = json.loads(name)
        candidates = locations.get((int(lat), int(lon)), [])
        heights = {height for _, height in candidates}
        if len(heights) != 1 or None in heights:
            heights = {height for candidate, height in candidates if candidate == name}
        if len(heights) == 1 and None not in heights:
            height = heights.pop()
            if not -500 <= height <= 9000:
                raise ValueError(f"{name}: height out of range: {height}")
            elevations[int(identity, 16)] = height
        else:
            unresolved.append(name)
    if not elevations and not unresolved:
        raise ValueError("No site records found in the generated database")
    return elevations, unresolved


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("text", type=Path, help="UTF-8 text extracted from the DHV PDF")
    parser.add_argument("--output", type=Path, default=OUTPUT)
    args = parser.parse_args()
    locations = parse_placemarks(args.text.read_text(encoding="utf-8"))
    elevations, unresolved = match_sites(DATABASE.read_text(encoding="utf-8"), locations)
    if not elevations:
        raise ValueError("No site elevations could be matched")
    write_csv(elevations, args.output)
    print(f"Wrote {len(elevations)} elevations to {args.output}")
    print(f"{len(unresolved)} sites unresolved:", file=sys.stderr)
    for name in unresolved:
        print(f"  {name}", file=sys.stderr)


if __name__ == "__main__":
    main()
