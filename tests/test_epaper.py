import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EPAPER = ROOT / "components/epaper"


class EpaperTest(unittest.TestCase):
    def test_full_and_partial_refresh_keep_selected_background(self):
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            source = (EPAPER / "epaper_hal.c").read_text()
            present = source[source.index("bool flat_epaper_present("):
                             source.index("void flat_epaper_sleep(")]
            (directory / "epaper_present.inc").write_text(
                "static bool failed = false, started = true;\n" + present
            )
            executable = directory / "epaper_test"
            subprocess.run([
                "gcc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                "-I", str(directory), "-I", str(EPAPER),
                str(ROOT / "tests/epaper_test.c"),
                str(EPAPER / "EPD_7in5_V2.c"),
                "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()
