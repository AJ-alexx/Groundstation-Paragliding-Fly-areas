import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class WidgetSvgTest(unittest.TestCase):
    def test_widget_text_palette_and_resource_limits(self):
        source = Path(os.environ.get("LUNASVG_SOURCE_DIR", ROOT / "host-deps/LunaSVG"))
        with tempfile.TemporaryDirectory() as directory:
            build = Path(directory) / "build"
            subprocess.run(
                ["cmake", "-S", str(ROOT / "tests/widget_svg_build"), "-B", str(build),
                 "-DCMAKE_BUILD_TYPE=Release",
                 "-DFETCHCONTENT_SOURCE_DIR_LUNASVG=" + str(source.resolve())],
                check=True, stdout=subprocess.DEVNULL,
            )
            subprocess.run(["cmake", "--build", str(build), "-j2"],
                           check=True, stdout=subprocess.DEVNULL)
            executable = build / "widget_svg_test"
            arguments = [str(executable), str(ROOT / "components/widget_svg/fonts")]
            widget = Path(directory) / "station.svg"
            generator = Path(directory) / "station_generator"
            headers = Path(os.environ.get(
                "ARDUINOJSON_INCLUDE_DIR", ROOT / "host-deps/ArduinoJson/src"))
            display = ROOT / "components/bdgs/display"
            subprocess.run([
                "g++", "-std=c++17", "-I", str(display), "-I", str(headers),
                str(ROOT / "tests/station_widget_test.cpp"),
                str(display / "station_widget.cpp"), "-o", str(generator),
            ], check=True)
            subprocess.run([str(generator), str(widget)], check=True)
            arguments.append(str(widget))
            if os.environ.get("WIDGET_SVG_SAMPLE_DIR"):
                samples = Path(os.environ["WIDGET_SVG_SAMPLE_DIR"])
                arguments += [str(samples / name) for name in ("timeline.svg", "rose.svg")]
            subprocess.run(arguments, check=True)


if __name__ == "__main__":
    unittest.main()
