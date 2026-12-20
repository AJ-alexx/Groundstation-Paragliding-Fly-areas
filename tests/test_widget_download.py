import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"


class WidgetDownloadTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        directory = Path(cls.temp.name)
        source = (DISPLAY / "widgets.cpp").read_text()
        download = source[source.index("bool download("):source.index("void runWidgets(")]
        (directory / "widget_download.inc").write_text(download)
        cls.binary = directory / "widget_download"
        subprocess.run([
            "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
            "-I", str(DISPLAY), "-I", str(directory),
            str(ROOT / "tests/widget_download_test.cpp"), str(DISPLAY / "widget_model.cpp"),
            "-o", str(cls.binary),
        ], check=True)

    def check(self, mode):
        subprocess.run([str(self.binary), mode], check=True)

    def test_redirects_and_direct_response_return_only_the_svg(self):
        for mode in ["direct", "301", "302", "303", "307", "308", "chain"]:
            with self.subTest(mode=mode):
                self.check(mode)

    def test_redirect_loops_downgrades_and_missing_locations_fail_explicitly(self):
        for mode in ["loop", "downgrade", "missing_location"]:
            with self.subTest(mode=mode):
                self.check(mode)

    def test_redirects_preserve_total_time_body_limit_and_final_http_errors(self):
        for mode in ["deadline", "oversize", "not_found"]:
            with self.subTest(mode=mode):
                self.check(mode)
