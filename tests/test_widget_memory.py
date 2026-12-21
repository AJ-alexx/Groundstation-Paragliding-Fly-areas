import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"


class WidgetMemoryTest(unittest.TestCase):
    def test_widget_storage_and_worker(self):
        with tempfile.TemporaryDirectory() as directory:
            build = Path(directory)
            source = (DISPLAY / "widgets.cpp").read_text()
            (build / "widget_runtime.inc").write_text(source[source.index("namespace {"):])
            binary = build / "widget_memory"
            subprocess.run([
                "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                "-I", str(build), "-I", str(DISPLAY),
                "-I", str(ROOT / "components/widget_svg"),
                str(ROOT / "tests/widget_memory_test.cpp"),
                str(DISPLAY / "widget_model.cpp"), "-o", str(binary),
            ], check=True)
            for mode in ("success", "no-psram", "mutex-failure", "task-failure", "font-failure"):
                with self.subTest(mode=mode):
                    subprocess.run([str(binary), mode], check=True)


if __name__ == "__main__":
    unittest.main()
