import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"


class StationWidgetTest(unittest.TestCase):
    def test_measurements_history_and_rendering(self):
        headers = Path(os.environ.get(
            "ARDUINOJSON_INCLUDE_DIR", ROOT / "host-deps/ArduinoJson/src"))
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "station_widget"
            subprocess.run([
                "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                "-I", str(DISPLAY), "-I", str(headers),
                str(ROOT / "tests/station_widget_test.cpp"),
                str(DISPLAY / "station_widget.cpp"), "-o", str(binary),
            ], check=True)
            subprocess.run([str(binary)], check=True)
