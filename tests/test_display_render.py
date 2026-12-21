import subprocess
import os
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"


class DisplayRenderTest(unittest.TestCase):
    def test_weather_symbols_wind_and_fixed_background(self):
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            (directory / "Arduino.h").write_text("""
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdint.h>
#include "Print.h"
#define PROGMEM
inline void yield() {}
inline uint32_t millis() { return 0; }
inline void delay(uint32_t) {}
""")
            source = (DISPLAY / "display_gs.cpp").read_text()
            legacy = source[source.index("struct LegacyDisplayConfig {"):source.index("class PanelCanvas")]
            migration = source[source.index("if (size == sizeof(panelConfig))"):
                               source.index("if (!loaded)")]
            canvas = source[source.index("class PanelCanvas"):source.index("static flat::DisplayConfig")]
            render = source[source.index("const bool locked = widgetsLock(frame);"):
                            source.index("signature = flat::displayFrameSignature")]
            render += source[source.index("if (nextDarkBackground)"):
                             source.index("faulted = !flat_epaper_present")]
            background = source[source.index("const uint64_t currentPage ="):
                                source.index("if (initialized) {", source.index("const uint64_t currentPage ="))]
            (directory / "panel_render.inc").write_text(legacy + """
#define ESP_LOGI(...) ((void)0)
static flat::DisplayConfig loadConfig(const void* bytes, size_t size) {
  struct {
    const void* bytes;
    size_t getBytes(const char*, void* output, size_t count) {
      memcpy(output, bytes, count);
      return count;
    }
  } storage = {bytes};
  flat::DisplayConfig panelConfig;
  bool loaded = false;
  bool oldWidgets = true;
""" + migration + """
  assert(loaded);
  if (oldWidgets)
    for (auto& widget : panelConfig.widgets.slots) widget.provider = 0;
  panelConfig.version = 10;
  return panelConfig;
}
""" + canvas + """
static bool widgetsLock(const flat::Snapshot&) { return false; }
static void widgetsUnlock() {}
static bool mapsLock(const flat::Snapshot&) { return false; }
static void mapsUnlock() {}
static bool dhvLock(const flat::Snapshot&) { return false; }
static void dhvUnlock() {}
static void present(uint8_t* pixels, const flat::Snapshot& frame,
                    flat::DisplayBackgroundState* state = nullptr) {
  PanelCanvas panel(pixels);
  const flat::Layout layout = flat::makeLayout(frame, frame.sequence);
  flat::DisplayBackgroundState temporary;
  auto& background = state ? *state : temporary;
  const uint32_t now = frame.elapsedMs;
""" + background + render + """
  background.presented(frame.config.background, currentPage, nextDarkBackground,
                       fullRefresh, frame.elapsedMs);
}
""")
            executable = directory / "display_render"
            subprocess.run([
                "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                "-Wno-unused-function", "-Wno-sign-compare",
                *os.environ.get("DISPLAY_TEST_CXXFLAGS", "").split(),
                "-I", str(directory), "-I", str(DISPLAY),
                "-I", str(ROOT / "components/gfx"),
                "-I", str(ROOT / "components/compat/include"),
                str(ROOT / "tests/display_render_test.cpp"),
                str(DISPLAY / "display_render.cpp"),
                str(DISPLAY / "panel_text.cpp"),
                str(DISPLAY / "display_model.cpp"),
                str(DISPLAY / "forecast_model.cpp"),
                str(DISPLAY / "widget_model.cpp"),
                str(DISPLAY / "ogn_model.cpp"),
                str(DISPLAY / "ntfy_model.cpp"),
                str(DISPLAY / "dhv_model.cpp"),
                str(DISPLAY / "sites_model.cpp"),
                str(DISPLAY / "sites_db.cpp"),
                str(ROOT / "components/gfx/Adafruit_GFX.cpp"),
                str(ROOT / "components/compat/Print.cpp"),
                str(ROOT / "components/compat/WString.cpp"),
                "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable)], check=True)
            if os.environ.get("DISPLAY_EXAMPLE_DIR"):
                output = Path(os.environ["DISPLAY_EXAMPLE_DIR"])
                output.mkdir(parents=True, exist_ok=True)
                subprocess.run([str(executable), str(output)], check=True)


if __name__ == "__main__":
    unittest.main()
