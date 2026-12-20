"""Verify the production parser against public sample coordinates, not user data."""
import json
import argparse
import subprocess
import sys
import tempfile
import urllib.request
from urllib.parse import parse_qs, urlsplit
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
from test_forecast import build_parser

parser = argparse.ArgumentParser()
parser.add_argument("--save", type=Path, help="Save the public-coordinate sample for inspection")
arguments = parser.parse_args()

with tempfile.TemporaryDirectory() as directory:
    directory = Path(directory)
    binary = directory / "forecast"
    build_parser(binary)
    request = json.loads(subprocess.check_output([str(binary), "--request"]))
    with urllib.request.urlopen(request["url"], timeout=30) as response:
        body = response.read(request["max_body"]+1)
    assert len(body) <= request["max_body"], "Forecast exceeds the firmware's body limit"
    sample = json.loads(body)
    if arguments.save:
        arguments.save.parent.mkdir(parents=True, exist_ok=True)
        arguments.save.write_bytes(body)
    fields = parse_qs(urlsplit(request["url"]).query)["hourly"][0].split(",")
    hours = sample["hourly"]
    for field in fields:
        keys = [field + "_" + model for model in ("icon_d2", "icon_eu")]
        assert all(key in hours for key in keys), f"Requested field absent: {field}"
        assert any(value is not None for key in keys for value in hours[key]), (
            f"No model supplies the requested field: {field}")
    path = directory / "response.json"
    path.write_bytes(body)
    subprocess.run([str(binary), str(path), "live"], check=True)
    request = json.loads(subprocess.check_output([str(binary), "--sunset-request"]))
    with urllib.request.urlopen(request["url"], timeout=30) as response:
        body = response.read(request["max_body"]+1)
    assert len(body) <= request["max_body"], "Sunset response exceeds the firmware's body limit"
    path.write_bytes(body)
    subprocess.run([str(binary), str(path), "sunset_live"], check=True)
    # Launch-site request: the hourly weather symbols need the weather code
    # and the day/night flag of the same public sample coordinates.
    request = json.loads(subprocess.check_output([str(binary), "--site-request"]))
    with urllib.request.urlopen(request["url"], timeout=30) as response:
        body = response.read(request["max_body"]+1)
    assert len(body) <= request["max_body"], "Site forecast exceeds the firmware's body limit"
    hours = json.loads(body)["hourly"]
    for field in ("weather_code", "is_day"):
        keys = [field + "_" + model for model in ("icon_d2", "icon_eu")]
        assert all(key in hours for key in keys), f"Requested field absent: {field}"
        assert any(value is not None for key in keys for value in hours[key]), (
            f"No model supplies the requested field: {field}")
    assert all(value in (0, 1, None) for model in ("icon_d2", "icon_eu")
               for value in hours["is_day_" + model]), "Unexpected day/night value"
    path.write_bytes(body)
    subprocess.run([str(binary), str(path), "site_live"], check=True)
    # Launch-height wind: one request per model without a given height. The
    # firmware relies on the answer naming the terrain height of the single
    # model cell it took, on unsuffixed series in the requested units, and on
    # the time axis and UTC offset of the site's own forecast request.
    request = json.loads(subprocess.check_output([str(binary), "--column-request"]))
    with urllib.request.urlopen(request["site"], timeout=30) as response:
        site = json.loads(response.read(request["max_body"]+1))
    for model in ("d2", "eu"):
        with urllib.request.urlopen(request[model], timeout=30) as response:
            body = response.read(request["max_body"]+1)
        assert len(body) <= request["max_body"], "Wind column exceeds the firmware's body limit"
        column = json.loads(body)
        fields = parse_qs(urlsplit(request[model]).query)["hourly"][0].split(",")
        hours = column["hourly"]
        elevation = column.get("elevation")
        assert isinstance(elevation, (int, float)) and elevation == elevation, (
            f"icon_{model}: no terrain height of the model cell: {elevation!r}")
        assert abs(column["latitude"] - request["latitude"]) <= 0.1 and \
            abs(column["longitude"] - request["longitude"]) <= 0.2, "Cell is not around the site"
        assert not any(key.endswith(("_icon_d2", "_icon_eu")) for key in hours), (
            "Single-model answer carries model suffixes")
        for field in fields:
            assert field in hours and len(hours[field]) == len(hours["time"]), (
                f"icon_{model}: requested series absent or of another length: {field}")
        for field in ("wind_speed_10m", "wind_gusts_10m", "wind_direction_10m",
                      "surface_pressure", "geopotential_height_850hPa", "wind_speed_850hPa"):
            assert any(value is not None for value in hours[field]), (
                f"icon_{model} supplies nothing for {field}")
        assert hours["time"] == site["hourly"]["time"], (
            f"icon_{model}: time axis differs from the site's forecast request")
        assert column["utc_offset_seconds"] == site["utc_offset_seconds"], "UTC offsets differ"
        units = column["hourly_units"]
        print(f"icon_{model} column: {len(body)} bytes, cell {column['latitude']:.5f},"
              f"{column['longitude']:.5f}, model terrain {elevation} m, units "
              f"{units['wind_speed_10m']} / {units['wind_direction_10m']} / "
              f"{units['surface_pressure']} / {units['geopotential_height_850hPa']}, "
              f"{sum(v is not None for v in hours['wind_speed_10m'])} of "
              f"{len(hours['time'])} hours with ground wind", flush=True)
        path.write_bytes(body)
        subprocess.run([str(binary), str(path), "column_live", str(request["launch"])],
                       check=True)
