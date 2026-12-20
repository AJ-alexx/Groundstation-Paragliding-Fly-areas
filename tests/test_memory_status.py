import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
JSON = Path(os.environ.get("ARDUINOJSON_INCLUDE_DIR", ROOT / "host-deps/ArduinoJson/src"))

# Stand-in for esp_heap_caps.h: two heaps with made-up sizes, selected by the
# capability bits exactly as the firmware passes them. These are test values,
# not measurements of a board.
HARNESS = r'''
#include <ArduinoJson.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
constexpr uint32_t MALLOC_CAP_8BIT = 1u << 2, MALLOC_CAP_SPIRAM = 1u << 10,
    MALLOC_CAP_INTERNAL = 1u << 11;
struct Heap { size_t free, lowest, largest, total; };
static Heap internalHeap = {151 * 1024, 97 * 1024, 64 * 1024, 300 * 1024};
static Heap psramHeap = {7000 * 1024, 6500 * 1024, 6144 * 1024, 8192 * 1024};
static const Heap& pick(uint32_t caps) {
  // Each query must name exactly one of the two heaps.
  const bool internal = caps & MALLOC_CAP_INTERNAL, external = caps & MALLOC_CAP_SPIRAM;
  if (internal == external || !(caps & MALLOC_CAP_8BIT)) { fprintf(stderr, "bad caps\n"); abort(); }
  return internal ? internalHeap : psramHeap;
}
size_t heap_caps_get_free_size(uint32_t caps) { return pick(caps).free; }
size_t heap_caps_get_minimum_free_size(uint32_t caps) { return pick(caps).lowest; }
size_t heap_caps_get_largest_free_block(uint32_t caps) { return pick(caps).largest; }
size_t heap_caps_get_total_size(uint32_t caps) { return pick(caps).total; }
void bd_diag_read_memory(JsonObject out, bool totals = false);
FUNCTION
int main(int argc, char**) {
  if (argc > 1) psramHeap = Heap{0, 0, 0, 0};  // CONFIG_SPIRAM_IGNORE_NOTFOUND: no PSRAM found
  JsonDocument status, report;
  bd_diag_read_memory(status["memory"].to<JsonObject>(), true);
  bd_diag_read_memory(report["heap"].to<JsonObject>());
  JsonDocument both;
  both["status"] = status;
  both["report"] = report;
  serializeJson(both, std::cout);
  return 0;
}
'''

WEB = r'''
const assert = require('node:assert/strict');
const rows = {};
const element = { dataset: {}, set innerHTML(html) {
  for (const [, key, value] of html.matchAll(/<dt>(.*?)<\/dt><dd>(.*?)<\/dd>/g)) rows[key] = value;
} };
const $ = () => element;
const esc = value => String(value);
const durationText = value => String(value);
const ntpText = () => '-';
const state = { info: { version: 'test', compileTime: '', chip: 'esp32s3', chipRev: 2, cores: 2 },
                status: null };
SOURCE
const show = status => { state.status = status; renderDeviceInfo(); return rows; };
const present = JSON.parse(process.argv[1]).status, absent = JSON.parse(process.argv[2]).status;

// Bytes from the firmware, shown in units of 1024 bytes, per heap.
let shown = show({ heap: 7151 * 1024, heapMin: 6597 * 1024, heapBlock: 6144 * 1024, ...present });
assert.equal(shown['Internal RAM'], '151 kB free, lowest 97 kB, largest block 64 kB');
assert.equal(shown['PSRAM'], '7000 kB free, lowest 6500 kB, largest block 6144 kB');
// The combined figures say that they cover every heap, PSRAM included.
assert.equal(shown['Free memory (all heaps)'], '7151 kB (lowest 6597 kB)');
assert.equal(shown['Largest free block (all heaps)'], '6144 kB');

// No PSRAM found: not "0 kB free", which would read like an exhausted heap.
shown = show({ heap: 151 * 1024, heapMin: 97 * 1024, heapBlock: 64 * 1024, ...absent });
assert.equal(shown['PSRAM'], 'not available');
assert.equal(shown['Internal RAM'], '151 kB free, lowest 97 kB, largest block 64 kB');

// A present but completely used heap still shows its numbers.
shown = show({ memory: { internal: present.memory.internal,
                         psram: { free: 0, min_free: 0, largest: 0, total: 8388608 } } });
assert.equal(shown['PSRAM'], '0 kB free, lowest 0 kB, largest block 0 kB');

// Every status poll replaces the shown values.
shown = show({ memory: { internal: { free: 2048, min_free: 1024, largest: 1024, total: 4096 },
                         psram: present.memory.psram } });
assert.equal(shown['Internal RAM'], '2 kB free, lowest 1 kB, largest block 1 kB');

// Older firmware without the memory object or without totals.
shown = show({ heap: 1024, heapMin: 1024 });
assert.equal(shown['Internal RAM'], '-');
assert.equal(shown['PSRAM'], '-');
shown = show({ memory: { psram: { free: 1024, min_free: 1024, largest: 1024 } } });
assert.equal(shown['PSRAM'], '1 kB free, lowest 1 kB, largest block 1 kB');
'''


class MemoryStatusTest(unittest.TestCase):
    def test_internal_ram_and_psram_from_measurement_to_settings_page(self):
        firmware = (ROOT / "components/bdgs/net/bd_diag.cpp").read_text()
        start = firmware.index("void bd_diag_read_memory(JsonObject out, bool totals) {")
        function = firmware[start:firmware.index("\n}\n", start) + 3]
        # The status reply is the one that asks for the totals.
        api = (ROOT / "components/bdgs/web/bd_ws_api.cpp").read_text()
        self.assertIn('bd_diag_read_memory(resp["memory"].to<JsonObject>(), true);', api)
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "memory_status.cpp"
            source.write_text("#include <iostream>\n" + HARNESS.replace("FUNCTION", function))
            executable = Path(directory) / "memory_status"
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", str(JSON),
                            str(source), "-o", str(executable)], check=True)
            present = subprocess.run([str(executable)], check=True, capture_output=True,
                                     text=True).stdout
            absent = subprocess.run([str(executable), "no-psram"], check=True,
                                    capture_output=True, text=True).stdout
        data = json.loads(present)
        memory = data["status"]["memory"]
        self.assertEqual(memory["internal"], {"free": 151 * 1024, "min_free": 97 * 1024,
                                              "largest": 64 * 1024, "total": 300 * 1024})
        self.assertEqual(memory["psram"], {"free": 7000 * 1024, "min_free": 6500 * 1024,
                                           "largest": 6144 * 1024, "total": 8192 * 1024})
        # The diagnostic report keeps its three fields per heap.
        self.assertEqual(data["report"]["heap"]["psram"],
                         {"free": 7000 * 1024, "min_free": 6500 * 1024, "largest": 6144 * 1024})
        self.assertEqual(json.loads(absent)["status"]["memory"]["psram"],
                         {"free": 0, "min_free": 0, "largest": 0, "total": 0})

        web = (ROOT / "www/app.js").read_text()
        functions = web[web.index("function memoryText("):web.index("function renderFirmware(")]
        subprocess.run(["node", "-e", WEB.replace("SOURCE", functions), present, absent],
                       check=True)


if __name__ == "__main__":
    unittest.main()
