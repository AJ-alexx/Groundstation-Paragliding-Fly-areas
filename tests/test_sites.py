import hashlib
import importlib.util
import os
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"
JSON = Path(os.environ.get("ARDUINOJSON_INCLUDE_DIR", ROOT / "host-deps/ArduinoJson/src"))
FLAGS = ["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
         *os.environ.get("SITES_TEST_CXXFLAGS", "").split()]

# The byte-identical upload of the user; the converter and this test never
# modify it.
SOURCE_BLOB = "e0a46f55bd4d7211f7df1e8f32810ac6d0f30257"

FREERTOS = """
#pragma once
#include <cstdint>
using SemaphoreHandle_t = int*;
constexpr int pdTRUE = 1, pdFALSE = 0;
constexpr int portMAX_DELAY = -1;
inline int pdMS_TO_TICKS(int ms) { return ms; }
"""

SEMPHR = """
#pragma once
#include <cassert>
#include "freertos/FreeRTOS.h"
inline int sitesSemaphore = 0, sitesLockDepth = 0;
inline SemaphoreHandle_t xSemaphoreCreateMutex() { return &sitesSemaphore; }
inline int xSemaphoreTake(SemaphoreHandle_t handle, int) {
    assert(handle);
    assert(sitesLockDepth++ == 0);
    return pdTRUE;
}
inline void xSemaphoreGive(SemaphoreHandle_t handle) { assert(handle && --sitesLockDepth == 0); }
"""

ESP_LOG = """
#pragma once
#define ESP_LOGE(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGI(...) ((void)0)
"""

PREFERENCES = """
#pragma once
#include <cstring>
#include <map>
#include <string>
extern std::map<std::string, std::string> nvsStore;
extern bool nvsOpenable;
struct Preferences {
    bool begin(const char*, bool) { return nvsOpenable; }
    void end() {}
    bool clear() { nvsStore.clear(); return true; }
    bool isKey(const char* key) { return nvsStore.count(key) != 0; }
    size_t getBytesLength(const char* key) { return nvsStore[key].size(); }
    size_t getBytes(const char* key, void* output, size_t size) {
        memcpy(output, nvsStore[key].data(), size);
        return size;
    }
    size_t putBytes(const char* key, const void* data, size_t size) {
        nvsStore[key] = std::string(static_cast<const char*>(data), size);
        return size;
    }
    uint8_t getUChar(const char* key, uint8_t fallback) {
        return nvsStore.count(key) && nvsStore[key].size() == 1 ? uint8_t(nvsStore[key][0]) : fallback;
    }
    size_t putUChar(const char* key, uint8_t value) {
        nvsStore[key] = std::string(1, char(value));
        return 1;
    }
};
"""

PSRAM = """
#pragma once
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <map>
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2, MALLOC_CAP_INTERNAL = 4;
extern int allocationLimit, allocationCount;
extern std::map<void*, size_t> psramAllocations;
extern size_t psramLive, psramPeak, psramLargest;
inline void* heap_caps_malloc(size_t size, int caps) {
    assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));  // never internal RAM
    if (allocationCount++ == allocationLimit) return nullptr;
    void* memory = malloc(size);
    if (!memory) return nullptr;
    psramAllocations[memory] = size;
    psramLive += size;
    if (psramLive > psramPeak) psramPeak = psramLive;
    if (size > psramLargest) psramLargest = size;
    return memory;
}
inline void heap_caps_free(void* memory) {
    if (!memory) return;
    const auto entry = psramAllocations.find(memory);
    assert(entry != psramAllocations.end());
    psramLive -= entry->second;
    psramAllocations.erase(entry);
    free(memory);
}
"""


def load_converter():
    spec = importlib.util.spec_from_file_location(
        "generate_sites_db", ROOT / "tools/generate_sites_db.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class SitesTest(unittest.TestCase):
    def test_source_csv_is_the_untouched_upload(self):
        data = (ROOT / "dhvgelaende_garmincsv_de.csv").read_bytes()
        self.assertEqual(len(data), 87857)
        blob = hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()
        self.assertEqual(blob, SOURCE_BLOB)

    def test_converter_is_deterministic_and_the_committed_database_is_current(self):
        converter = load_converter()
        committed = (DISPLAY / "sites_db.inc").read_bytes()
        with tempfile.TemporaryDirectory() as directory:
            first = Path(directory) / "first.inc"
            second = Path(directory) / "second.inc"
            counts = converter.convert(output=first)
            converter.convert(output=second)
            self.assertEqual(first.read_bytes(), second.read_bytes())
            self.assertEqual(first.read_bytes(), committed)
        self.assertEqual(counts["rows"], 1616)
        self.assertEqual(counts["kept"], 982)
        # 552 Hangstart rows minus one byte-identical duplicate = 551 stored.
        self.assertEqual(counts["hangstart"], 552)
        self.assertEqual(counts["duplicates"], 1)
        self.assertEqual(counts["schlepp"], 431)
        self.assertEqual(counts["lp"], 559)
        self.assertEqual(counts["hg_only"], 74)
        self.assertEqual(counts["no_direction"], 4)
        self.assertEqual(counts["full_circle"], 21)
        # Names stay UTF-8 exactly as uploaded: no transliteration, no mojibake.
        text = committed.decode("utf-8")
        self.assertIn('"Aasrücken SP"', text)
        self.assertIn("Weingartshälden", text)
        self.assertNotIn("Ã¼", text)  # the double-encoding artefact

    def test_converter_uses_only_valid_site_id_elevation_overrides(self):
        converter = load_converter()
        line = next(line for line in (DISPLAY / "sites_db.inc").read_text().splitlines()
                    if re.match(r"\s*\{0x[0-9A-F]{8}u,", line))
        identity = int(re.search(r"0x([0-9A-F]{8})u", line).group(1), 16)
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            elevation_source = directory / "elevations.csv"
            elevation_source.write_text(
                f"id,elevation_m\n0x{identity:08X},1340\n", encoding="utf-8")
            output = directory / "sites.inc"
            counts = converter.convert(output=output, elevations=elevation_source)
            site_line = next(line for line in output.read_text().splitlines()
                             if f"0x{identity:08X}u" in line)
            self.assertIn(", 1340},", site_line)
            self.assertEqual(counts["elevated"], 1)

            elevation_source.write_text("id,elevation_m\n0xDEADBEEF,1340\n", encoding="utf-8")
            with self.assertRaises(SystemExit):
                converter.convert(output=output, elevations=elevation_source)

    def test_dhv_elevations_match_coordinates_and_resolve_conflicting_names(self):
        sys.path.insert(0, str(ROOT / "tools"))
        try:
            spec = importlib.util.spec_from_file_location(
                "import_dhv_elevations", ROOT / "tools/import_dhv_elevations.py")
            importer = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(importer)
        finally:
            sys.path.pop(0)

        def placemark(name, lat, lon, height, kind="startplatz"):
            return (f"<Placemark><name>{name}</name><description>"
                    f"{'Höhe NN ' + str(height) + 'm' if height is not None else ''}"
                    f"</description><styleUrl>#dhv_{kind}</styleUrl><Point>"
                    f"<coordinates>{lon},{lat}</coordinates></Point></Placemark>")

        text = (placemark("Launch", "49.000000", "9.000000", 288)
                + placemark("Landing", "49.000000", "9.000000", 249, "landeplatz")
                + placemark("No height", "50.000000", "9.000000", None))
        database = ('{0x00000001u, 49000000, 9000000, 0x0001u, 1, "Launch"},\n'
                    '{0x00000002u, 49000000, 9000000, 0x0001u, 1, "Unknown"},\n'
                    '{0x00000003u, 50000000, 9000000, 0x0001u, 0, "No height"},\n'
                    '{0x00000004u, 51000000, 9000000, 0x0001u, 1, "No point"},')
        elevations, unresolved = importer.match_sites(
            database, importer.parse_placemarks(text))
        self.assertEqual(elevations, {1: 288})
        self.assertEqual(unresolved, ["Unknown", "No height", "No point"])
        with self.assertRaises(ValueError):
            importer.parse_placemarks("not a KML export")

    def test_elevation_fetcher_batches_points_and_writes_csv(self):
        spec = importlib.util.spec_from_file_location(
            "fetch_site_elevations", ROOT / "tools/fetch_site_elevations.py")
        fetcher = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(fetcher)

        class Response:
            def __init__(self, values):
                self.values = values

            def __enter__(self):
                return self

            def __exit__(self, *_):
                return False

            def read(self):
                import json
                return json.dumps({"elevation": self.values}).encode()

        calls = []

        def opener(url, timeout):
            from urllib.parse import parse_qs, urlparse
            query = parse_qs(urlparse(url).query)
            values = [500 + i for i, _ in enumerate(query["latitude"][0].split(","))]
            calls.append((timeout, len(values)))
            return Response(values)

        fetcher.BATCH_SIZE = 2
        sites = [(1, 48000000, 11000000), (2, 49000000, 12000000),
                 (3, 50000000, 13000000)]
        result = fetcher.fetch_all(sites, opener)
        self.assertEqual(result, {1: 500, 2: 501, 3: 500})
        self.assertEqual(calls, [(30, 2), (30, 1)])
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "elevations.csv"
            fetcher.write_csv(result, output)
            self.assertEqual(output.read_text(), "id,elevation_m\n0x00000001,500\n"
                                                  "0x00000002,501\n0x00000003,500\n")

    def test_model_sectors_matching_and_fingerprint(self):
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "sites_model"
            subprocess.run([
                *FLAGS, "-I", str(DISPLAY),
                str(ROOT / "tests/sites_model_test.cpp"),
                str(DISPLAY / "sites_model.cpp"),
                str(DISPLAY / "forecast_model.cpp"),
                "-o", str(binary),
            ], check=True)
            subprocess.run([str(binary)], check=True, timeout=120)

    def test_runtime_persistence_search_and_cached_view(self):
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            (directory / "freertos").mkdir()
            (directory / "freertos/FreeRTOS.h").write_text(FREERTOS)
            (directory / "freertos/semphr.h").write_text(SEMPHR)
            (directory / "esp_log.h").write_text(ESP_LOG)
            (directory / "Preferences.h").write_text(PREFERENCES)
            (directory / "esp_heap_caps.h").write_text(PSRAM)
            binary = directory / "sites_runtime"
            subprocess.run([
                *FLAGS, "-I", str(directory), "-I", str(DISPLAY), "-I", str(JSON),
                str(ROOT / "tests/sites_runtime_test.cpp"),
                str(DISPLAY / "sites.cpp"),
                str(DISPLAY / "sites_model.cpp"),
                str(DISPLAY / "sites_report.cpp"),
                str(DISPLAY / "forecast_model.cpp"),
                str(DISPLAY / "sites_db.cpp"),
                "-o", str(binary),
            ], check=True)
            subprocess.run([str(binary)], check=True, timeout=120)


if __name__ == "__main__":
    unittest.main()
