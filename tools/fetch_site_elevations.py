#!/usr/bin/env python3
"""Fetch model elevations for the generated DHV sites into a sidecar CSV."""

import csv
import json
import os
import re
import tempfile
from pathlib import Path
from urllib.parse import urlencode
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parents[1]
DATABASE = ROOT / "components/bdgs/display/sites_db.inc"
OUTPUT = ROOT / "dhvgelaende_elevation.csv"
BATCH_SIZE = 100
SITE_LINE = re.compile(r"^\s*\{0x([0-9A-Fa-f]{8})u,\s*(-?\d+),\s*(-?\d+),")


def read_sites(path=DATABASE):
    sites = []
    for line in path.read_text(encoding="utf-8").splitlines():
        match = SITE_LINE.match(line)
        if match:
            identity, lat, lon = match.groups()
            sites.append((int(identity, 16), int(lat), int(lon)))
    if not sites:
        raise ValueError(f"No generated site records found in {path}")
    return sites


def fetch_batch(sites, opener=urlopen):
    query = urlencode({
        "latitude": ",".join(f"{lat / 1e6:.6f}" for _, lat, _ in sites),
        "longitude": ",".join(f"{lon / 1e6:.6f}" for _, _, lon in sites),
    })
    with opener(f"https://api.open-meteo.com/v1/elevation?{query}", timeout=30) as response:
        data = json.loads(response.read())
    heights = data.get("elevation")
    if not isinstance(heights, list) or len(heights) != len(sites):
        raise ValueError("Elevation service returned an unexpected number of values")
    result = []
    for height in heights:
        if not isinstance(height, (int, float)) or not -500 <= height <= 9000:
            raise ValueError(f"Elevation service returned an invalid value: {height!r}")
        result.append(round(height))
    return result


def fetch_all(sites, opener=urlopen):
    elevations = {}
    for start in range(0, len(sites), BATCH_SIZE):
        batch = sites[start:start + BATCH_SIZE]
        for (identity, _, _), height in zip(batch, fetch_batch(batch, opener)):
            elevations[identity] = height
    return elevations


def write_csv(elevations, path=OUTPUT):
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(
                "w", encoding="utf-8", newline="", dir=path.parent, delete=False) as file:
            temporary = Path(file.name)
            writer = csv.writer(file, lineterminator="\n")
            writer.writerow(("id", "elevation_m"))
            for identity, height in sorted(elevations.items()):
                writer.writerow((f"0x{identity:08X}", height))
        os.replace(temporary, path)
    finally:
        if temporary and temporary.exists():
            temporary.unlink()


def main():
    sites = read_sites()
    elevations = fetch_all(sites)
    write_csv(elevations)
    print(f"Wrote {len(elevations)} model elevations to {OUTPUT}")
    print("Values come from an elevation model; verify launch points against DHV data.")


if __name__ == "__main__":
    main()
