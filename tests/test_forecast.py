import copy
import datetime
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"


def build_parser(output):
    headers = Path(os.environ.get(
        "ARDUINOJSON_INCLUDE_DIR", ROOT / "host-deps/ArduinoJson/src"))
    subprocess.run([
        "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
        "-I", str(DISPLAY), "-I", str(headers),
        str(ROOT / "tests/forecast_json_test.cpp"),
        str(DISPLAY / "forecast_json.cpp"), str(DISPLAY / "forecast_model.cpp"),
        "-o", str(output),
    ], check=True)


class ForecastTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        cls.directory = Path(cls.temp.name)
        cls.binary = cls.directory / "forecast"
        build_parser(cls.binary)
        start = datetime.datetime(2023, 11, 14)
        times = [(start + datetime.timedelta(hours=i)).isoformat(timespec="minutes")
                 for i in range(72)]
        cls.fixture = {"utc_offset_seconds": 0, "hourly": {"time": times}, "hourly_units": {}}
        fields = ["temperature_2m", "precipitation", "weather_code",
                  "wind_speed_10m", "wind_gusts_10m", "wind_direction_10m"]
        units = ["\u00b0C", "mm", "wmo code", "km/h", "km/h", "\u00b0"]
        for model in ["d2", "eu"]:
            for field, unit in zip(fields, units):
                key = f"{field}_icon_{model}"
                cls.fixture["hourly_units"][key] = unit
                values = []
                for hour in range(72):
                    value = {"temperature_2m": (5 if model == "d2" else 20) + hour // 24,
                             "precipitation": 1 if model == "d2" else 2,
                             "weather_code": 2, "wind_speed_10m": 10,
                             "wind_gusts_10m": 20,
                             "wind_direction_10m": (hour % 24) * 15 if model == "d2" else 270}[field]
                    values.append(None if model == "d2" and hour >= 48 else value)
                cls.fixture["hourly"][key] = values

    def check_fixture(self, data, mode):
        path = self.directory / "response.json"
        path.write_text(json.dumps(data))
        subprocess.run([str(self.binary), str(path), mode], check=True)

    def test_d2_then_eu_and_midnight_rollover(self):
        self.check_fixture(self.fixture, "full")

    def test_every_summary_uses_only_09_through_20_including_both_endpoints(self):
        data = copy.deepcopy(self.fixture)
        for model in ["d2", "eu"]:
            for hour in range(72):
                if 9 <= hour % 24 <= 20:
                    continue
                for field, value in [("temperature_2m", 80), ("precipitation", 500),
                                     ("weather_code", 99), ("wind_speed_10m", 500),
                                     ("wind_gusts_10m", 600)]:
                    data["hourly"][f"{field}_icon_{model}"][hour] = value
        data["hourly"]["temperature_2m_icon_d2"][9] = -2
        for field, value in [("temperature_2m", 9), ("precipitation", 3),
                             ("wind_speed_10m", 17), ("wind_gusts_10m", 27)]:
            data["hourly"][f"{field}_icon_d2"][20] = value
        self.check_fixture(data, "daytime")
        for model in ["d2", "eu"]:
            for hour in range(72):
                if 9 <= hour % 24 <= 20:
                    data["hourly"][f"temperature_2m_icon_{model}"][hour] = None
        self.check_fixture(data, "invalid")

    def extended_fixture(self):
        data = copy.deepcopy(self.fixture)
        extra = {"cloud_cover_low": ("%", 25), "cloud_cover_mid": ("%", 50),
                 "cloud_cover_high": ("%", 75)}
        for model in ["d2", "eu"]:
            for field, (unit, value) in extra.items():
                key = f"{field}_icon_{model}"
                data["hourly_units"][key] = unit
                data["hourly"][key] = [value] * 72
        return data

    def test_url_validation(self):
        subprocess.run([str(self.binary), "--url"], check=True)

    def test_sunsets_parse_date_offset_fallback_and_invalid_response(self):
        subprocess.run([str(self.binary), "--sunsets"], check=True)

    def test_wind_column_request_is_one_model_without_a_given_height(self):
        subprocess.run([str(self.binary), "--column-url"], check=True)

    def test_launch_wind_tolerance_interpolation_gaps_and_no_extrapolation(self):
        subprocess.run([str(self.binary), "--launch"], check=True)

    def column_fixture(self):
        start = datetime.datetime(2023, 11, 14)
        times = [(start + datetime.timedelta(hours=i)).isoformat(timespec="minutes")
                 for i in range(72)]
        data = {"latitude": 47.01, "longitude": 11.02, "elevation": 1000.0,
                "utc_offset_seconds": 3600, "hourly": {"time": times}, "hourly_units": {}}
        series = {"wind_speed_10m": ("km/h", 10), "wind_gusts_10m": ("km/h", 33),
                  "wind_direction_10m": ("\u00b0", 350), "surface_pressure": ("hPa", 905)}
        heights = {1000: 110, 975: 320, 950: 540, 925: 760, 900: 1005, 850: 1510,
                   800: 2010, 700: 3010, 600: 4200}
        winds = {850: (30, 10), 800: (50, 90), 700: (60, 180), 600: (70, 200)}
        for level, height in heights.items():
            speed, direction = winds.get(level, (99, 90))
            series[f"wind_speed_{level}hPa"] = ("km/h", speed)
            series[f"wind_direction_{level}hPa"] = ("\u00b0", direction)
            series[f"geopotential_height_{level}hPa"] = ("m", height)
        for key, (unit, value) in series.items():
            data["hourly_units"][key] = unit
            data["hourly"][key] = [value] * 72
        return data

    def check_column(self, data, mode, launch):
        path = self.directory / "column.json"
        path.write_text(json.dumps(data))
        subprocess.run([str(self.binary), str(path), mode, str(launch)], check=True)

    def test_wind_column_of_one_cell_with_its_terrain_height(self):
        data = self.column_fixture()
        for launch in [960, 1010, 1060]:
            self.check_column(data, "column_direct", launch)
        # Levels are not needed inside the tolerance.
        bare = copy.deepcopy(data)
        for key in list(bare["hourly"]):
            if "hPa" in key or key == "surface_pressure":
                del bare["hourly"][key]
        self.check_column(bare, "column_direct", 1010)
        self.check_column(bare, "column_none", 1260)

        between = copy.deepcopy(data)
        between["hourly"]["wind_gusts_10m"][12] = None
        between["hourly"]["wind_speed_850hPa"][15] = None
        between["hourly"]["surface_pressure"][18] = None
        self.check_column(between, "column_between", 1260)

        for launch in [959, 4201, -32768]:
            self.check_column(data, "column_none", launch)

    def test_wind_column_rejects_what_does_not_prove_its_cell_units_or_time_axis(self):
        def changed(change):
            data = self.column_fixture()
            change(data)
            return data
        cases = {
            "no terrain height": lambda d: d.pop("elevation"),
            "terrain height nan": lambda d: d.update(elevation=None),
            "terrain height text": lambda d: d.update(elevation="nan"),
            "cell far north": lambda d: d.update(latitude=47.2),
            "cell far east": lambda d: d.update(longitude=11.3),
            "no cell": lambda d: d.pop("latitude"),
            "m/s": lambda d: d["hourly_units"].update(wind_speed_10m="m/s"),
            "gust unit": lambda d: d["hourly_units"].update(wind_gusts_10m="kn"),
            "radians": lambda d: d["hourly_units"].update(wind_direction_10m="rad"),
            "feet": lambda d: d["hourly_units"].update(geopotential_height_850hPa="ft"),
            "level m/s": lambda d: d["hourly_units"].update(wind_speed_800hPa="m/s"),
            "pressure unit": lambda d: d["hourly_units"].update(surface_pressure="Pa"),
            "no gusts": lambda d: d["hourly"].pop("wind_gusts_10m"),
            "two models": lambda d: d["hourly"].update(
                wind_speed_10m_icon_d2=d["hourly"].pop("wind_speed_10m")),
            "short series": lambda d: d["hourly"]["wind_direction_10m"].pop(),
            "short level": lambda d: d["hourly"]["wind_speed_850hPa"].pop(),
            "duplicate hour": lambda d: d["hourly"]["time"].__setitem__(
                12, d["hourly"]["time"][11]),
            "half hours": lambda d: d["hourly"]["time"].__setitem__(5, "2023-11-14T05:30"),
            "two days": lambda d: [series.__delitem__(slice(47, None))
                                   for series in d["hourly"].values()],
            "no offset": lambda d: d.pop("utc_offset_seconds"),
            "service error": lambda d: d.update(error=True, reason="Too many requests"),
        }
        for name, change in cases.items():
            with self.subTest(case=name):
                self.check_column(changed(change), "column_invalid", 1260)

    def test_hour_is_past_only_by_the_forecast_date_and_local_time(self):
        subprocess.run([str(self.binary), "--passed"], check=True)

    def test_site_ground_wind_is_the_delivered_10m_wind_direction_and_gust_of_one_model(self):
        data = copy.deepcopy(self.fixture)
        levels = [1000, 975, 950, 925, 900, 850, 800, 700, 600, 500, 400, 300, 250]
        for model in ["d2", "eu"]:
            key = f"surface_pressure_icon_{model}"
            data["hourly_units"][key] = "hPa"
            data["hourly"][key] = [1000] * 72
            for level in levels:
                for field, unit in [("wind_speed", "km/h"), ("wind_direction", "°"),
                                    ("geopotential_height", "m")]:
                    key = f"{field}_{level}hPa_icon_{model}"
                    data["hourly_units"][key] = unit
                    value = ({950: {"wind_speed": 50, "wind_direction": 350,
                                    "geopotential_height": 600},
                              925: {"wind_speed": 50, "wind_direction": 10,
                                    "geopotential_height": 800}}
                             .get(level, {}).get(field))
                    data["hourly"][key] = [value] * 72
        data["hourly"]["wind_speed_10m_icon_d2"] = [14] * 48 + [None] * 24
        self.check_fixture(data, "site_ground")
        self.check_fixture(data, "site_unknown")
        # The pressure levels only feed the height-wind diagram.
        no_levels = copy.deepcopy(data)
        for model in ["d2", "eu"]:
            for level in levels:
                no_levels["hourly"][f"wind_speed_{level}hPa_icon_{model}"] = [None] * 72
        self.check_fixture(no_levels, "site_ground")

        raw_gust = copy.deepcopy(data)
        raw_gust["hourly"]["wind_speed_10m_icon_d2"][9] = 30
        raw_gust["hourly"]["wind_gusts_10m_icon_d2"][9] = 12
        raw_gust["hourly"]["wind_speed_10m_icon_d2"][15] = 40
        self.check_fixture(raw_gust, "site_raw_gust")

        models = copy.deepcopy(data)
        models["hourly"]["wind_gusts_10m_icon_d2"][9] = None
        models["hourly"]["wind_speed_10m_icon_eu"][9] = 7
        models["hourly"]["wind_gusts_10m_icon_eu"][9] = 9
        models["hourly"]["wind_direction_10m_icon_d2"][12] = None
        models["hourly"]["wind_speed_10m_icon_eu"][12] = None
        models["hourly"]["weather_code_icon_d2"][18] = None
        self.check_fixture(models, "site_models")

        invalid = copy.deepcopy(data)
        invalid["hourly_units"]["geopotential_height_925hPa_icon_eu"] = "ft"
        self.check_fixture(invalid, "site_invalid")

    def test_tracking_heap_and_ota_interrupt_forecast_transport(self):
        source = (DISPLAY / "forecast.cpp").read_text()
        (self.directory / "forecast_runtime.inc").write_text(source[source.index("namespace {"):])
        executable = self.directory / "forecast_runtime"
        subprocess.run([
            "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
            "-I", str(self.directory), "-I", str(DISPLAY),
            str(ROOT / "tests/forecast_runtime_test.cpp"), str(DISPLAY / "forecast_model.cpp"),
            "-o", str(executable),
        ], check=True)
        subprocess.run([str(executable)], check=True)

    def test_site_hours_and_absolute_height_profile_with_missing_and_eu_data(self):
        data = copy.deepcopy(self.fixture)
        heights = {1000: 0, 975: 250, 950: 500, 925: 1000, 900: 1500,
                   850: 2000, 800: 2500, 700: 3000, 600: 4000, 500: 5000,
                   400: 6000, 300: 7000, 250: 8000}
        for model in ["d2", "eu"]:
            key = f"surface_pressure_icon_{model}"
            data["hourly_units"][key] = "hPa"
            data["hourly"][key] = [1000] * 72
            for level, height in heights.items():
                for field, unit, value in [("wind_speed", "km/h", height / 50),
                                           ("wind_direction", "°", 0),
                                           ("geopotential_height", "m", height)]:
                    key = f"{field}_{level}hPa_icon_{model}"
                    data["hourly_units"][key] = unit
                    data["hourly"][key] = [value] * 72
            data["hourly"][f"wind_speed_10m_icon_{model}"][12] = None
            data["hourly_units"][f"is_day_icon_{model}"] = ""
            data["hourly"][f"is_day_icon_{model}"] = [
                1 if 8 <= hour % 24 <= 16 else 0 for hour in range(72)]
        data["hourly"]["wind_speed_10m_icon_d2"][36] = None
        data["hourly"]["weather_code_icon_d2"][9] = 61
        data["hourly"]["weather_code_icon_d2"][10] = None
        data["hourly"]["weather_code_icon_eu"][10] = 3
        data["hourly"]["weather_code_icon_d2"][11] = 4  # not a WMO code of the service
        data["hourly"]["weather_code_icon_eu"][11] = None
        data["hourly"]["is_day_icon_d2"][41] = None
        self.check_fixture(data, "site_profile")
        self.check_fixture(data, "site_profile_high")
        self.check_fixture(data, "site_profile_ground500")
        self.check_fixture(data, "site_profile_ground550")
        for mode, models in [("site_profile_eu", ["d2"]),
                             ("site_profile_missing", ["d2", "eu"])]:
            changed = copy.deepcopy(data)
            for model in models:
                for level, height in heights.items():
                    if height >= 2000:
                        changed["hourly"][f"geopotential_height_{level}hPa_icon_{model}"] = [None] * 72
            self.check_fixture(changed, mode)

    def test_rejects_duplicate_hours_instead_of_overwriting_a_timeline_slot(self):
        data = copy.deepcopy(self.fixture)
        data["hourly"]["time"][12] = data["hourly"]["time"][11]
        self.check_fixture(data, "invalid")

    def test_parser_never_falls_back_to_internal_heap(self):
        (self.directory / "esp_heap_caps.h").write_text("""
#pragma once
#include <cassert>
#include <cstdlib>
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2;
inline void* heap_caps_malloc(size_t size, int caps) {
  assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  return std::getenv("FAIL_PSRAM") ? nullptr : std::malloc(size);
}
inline void* heap_caps_realloc(void* ptr, size_t size, int caps) {
  assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  return std::getenv("FAIL_PSRAM") ? nullptr : std::realloc(ptr, size);
}
""")
        executable = self.directory / "forecast_psram"
        headers = Path(os.environ.get(
            "ARDUINOJSON_INCLUDE_DIR", ROOT / "host-deps/ArduinoJson/src"))
        subprocess.run([
            "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-DESP_PLATFORM",
            "-I", str(self.directory), "-I", str(DISPLAY), "-I", str(headers),
            str(ROOT / "tests/forecast_json_test.cpp"),
            str(DISPLAY / "forecast_json.cpp"), str(DISPLAY / "forecast_model.cpp"),
            "-o", str(executable),
        ], check=True)
        path = self.directory / "psram-response.json"
        path.write_text(json.dumps(self.fixture))
        subprocess.run([str(executable), str(path), "full"], check=True)
        subprocess.run([str(executable), str(path), "invalid"], check=True,
                       env={**os.environ, "FAIL_PSRAM": "1"})

    def test_extended_forecast_clouds(self):
        self.check_fixture(self.extended_fixture(), "extras")

    def test_missing_cloud_layer_is_not_cloudlessness(self):
        data = self.extended_fixture()
        for model in ["d2", "eu"]:
            data["hourly"][f"cloud_cover_high_icon_{model}"] = [None] * 72
        self.check_fixture(data, "missing_cloud")

    def test_cloud_fallback_chooses_the_more_complete_model_without_mixing_layers(self):
        data = self.extended_fixture()
        data["hourly"]["cloud_cover_mid_icon_d2"] = [None] * 72
        for model in ["d2", "eu"]:
            data["hourly"][f"cloud_cover_high_icon_{model}"] = [None] * 72
        data["hourly"]["cloud_cover_low_icon_eu"] = [100] * 72
        data["hourly"]["cloud_cover_mid_icon_eu"] = [0] * 72
        self.check_fixture(data, "cloud_eu")

    def test_rejects_wrong_cloud_units(self):
        for key in ["cloud_cover_low_icon_d2", "cloud_cover_mid_icon_eu"]:
            data = self.extended_fixture()
            data["hourly_units"][key] = "m"
            self.check_fixture(data, "invalid")

    def test_missing_d2_hour_falls_back_to_complete_eu_hour(self):
        data = copy.deepcopy(self.fixture)
        data["hourly"]["temperature_2m_icon_d2"][12] = None
        data["hourly"]["weather_code_icon_eu"][12] = 95
        self.check_fixture(data, "mixed")

    def test_missing_both_models_does_not_invent_zero_values(self):
        data = copy.deepcopy(self.fixture)
        for model in ["d2", "eu"]:
            data["hourly"][f"temperature_2m_icon_{model}"][10] = None
        self.check_fixture(data, "partial")

    def test_wind_direction_uses_local_hours_and_same_model_speed(self):
        data = copy.deepcopy(self.fixture)
        data["utc_offset_seconds"] = 3600
        data["hourly"]["wind_direction_10m_icon_d2"][9] = 360
        data["hourly"]["wind_direction_10m_icon_d2"][12] = None
        data["hourly"]["wind_speed_10m_icon_eu"][12] = 35
        data["hourly"]["wind_gusts_10m_icon_eu"][12] = 50
        data["hourly"]["wind_direction_10m_icon_d2"][18] = 359
        self.check_fixture(data, "wind")

    def test_missing_or_invalid_directions_do_not_invent_north_or_drop_weather(self):
        for invalid in [None, -1, 361]:
            with self.subTest(direction=invalid):
                data = copy.deepcopy(self.fixture)
                for model in ["d2", "eu"]:
                    data["hourly"][f"wind_direction_10m_icon_{model}"][9] = invalid
                self.check_fixture(data, "missing_wind")

    def test_distinct_weather_at_morning_midday_and_evening(self):
        data = copy.deepcopy(self.fixture)
        for hour, code in [(9, 45), (12, 0), (18, 3)]:
            data["hourly"]["weather_code_icon_d2"][hour] = code
        self.check_fixture(data, "periods")

    def test_missing_period_does_not_copy_daily_weather_into_the_slot(self):
        data = copy.deepcopy(self.fixture)
        for model in ["d2", "eu"]:
            data["hourly"][f"temperature_2m_icon_{model}"][12] = None
        self.check_fixture(data, "missing_period")

    def test_rejects_bad_units_truncated_arrays_and_missing_models(self):
        for change in ["units", "truncated", "missing", "empty", "direction_units"]:
            with self.subTest(change=change):
                data = copy.deepcopy(self.fixture)
                if change == "units":
                    data["hourly_units"]["wind_speed_10m_icon_d2"] = "m/s"
                elif change == "truncated":
                    data["hourly"]["wind_gusts_10m_icon_eu"].pop()
                elif change == "missing":
                    del data["hourly"]["precipitation_icon_eu"]
                elif change == "direction_units":
                    data["hourly_units"]["wind_direction_10m_icon_d2"] = "rad"
                else:
                    for model in ["d2", "eu"]:
                        data["hourly"][f"temperature_2m_icon_{model}"] = [None] * 72
                self.check_fixture(data, "invalid")
