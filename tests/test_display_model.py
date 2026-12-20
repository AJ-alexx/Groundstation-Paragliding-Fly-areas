import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class DisplayModelTest(unittest.TestCase):
    def test_radar_favorites_paging_and_collision_avoidance(self):
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "display_model_test"
            subprocess.run(
                ["g++", "-std=c++11", "-Wall", "-Wextra", "-Werror",
                 *os.environ.get("DISPLAY_TEST_CXXFLAGS", "").split(),
                 "-I", str(ROOT / "components/bdgs/display"),
                 str(ROOT / "tests/display_model_test.cpp"),
                 str(ROOT / "components/bdgs/display/display_model.cpp"),
                 str(ROOT / "components/bdgs/display/forecast_model.cpp"),
                 str(ROOT / "components/bdgs/display/widget_model.cpp"),
                 str(ROOT / "components/bdgs/display/ogn_model.cpp"),
                 str(ROOT / "components/bdgs/display/sites_model.cpp"),
                 str(ROOT / "components/bdgs/display/sites_db.cpp"),
                 "-o", str(executable)],
                check=True,
            )
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()
