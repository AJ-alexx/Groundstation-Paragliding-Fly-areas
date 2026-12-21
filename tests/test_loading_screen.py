import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class LoadingScreenTest(unittest.TestCase):
    def test_completion_and_four_minute_limit(self):
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "loading_screen"
            subprocess.run([
                "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                "-I", str(ROOT / "components/bdgs/display"),
                str(ROOT / "tests/loading_screen_test.cpp"), "-o", str(binary),
            ], check=True)
            subprocess.run([str(binary)], check=True)
