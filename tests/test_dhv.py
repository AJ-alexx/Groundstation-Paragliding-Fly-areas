import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"
JSON = Path(os.environ.get("ARDUINOJSON_INCLUDE_DIR", ROOT / "host-deps/ArduinoJson/src"))
FLAGS = ["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
         *os.environ.get("DHV_TEST_CXXFLAGS", "").split()]
PSRAM_ONLY = """
#pragma once
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <map>
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2, MALLOC_CAP_INTERNAL = 4;
extern int allocationLimit, allocationCount;
extern std::map<void*, size_t> psramAllocations;
// Bytes alive now, the most alive at once and the largest single block.
extern size_t psramLive, psramPeak, psramLargest;
inline void psramKeep(void* memory, size_t size) {
    psramAllocations[memory] = size;
    psramLive += size;
    if (psramLive > psramPeak) psramPeak = psramLive;
    if (size > psramLargest) psramLargest = size;
}
inline void psramDrop(void* memory) {
    const auto entry = psramAllocations.find(memory);
    assert(entry != psramAllocations.end());
    psramLive -= entry->second;
    psramAllocations.erase(entry);
}
inline void* heap_caps_malloc(size_t size, int caps) {
    assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));  // never internal RAM
    if (allocationCount++ == allocationLimit) return nullptr;
    void* memory = malloc(size);
    if (memory) psramKeep(memory, size);
    return memory;
}
inline void heap_caps_free(void* memory) {
    if (memory) psramDrop(memory);
    free(memory);
}
inline size_t heap_caps_get_allocated_size(void* memory) { return psramAllocations.at(memory); }
inline void* heap_caps_realloc(void* memory, size_t size, int caps) {
    assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    assert(size);
    if (allocationCount++ == allocationLimit) return nullptr;
    if (memory) psramDrop(memory);
    void* result = realloc(memory, size);
    if (result) psramKeep(result, size);
    return result;
}
inline size_t heap_caps_get_free_size(uint32_t) { return 100000; }
inline size_t heap_caps_get_minimum_free_size(uint32_t) { return 90000; }
inline size_t heap_caps_get_largest_free_block(uint32_t) { return 80000; }
"""


class DhvTest(unittest.TestCase):
    def run_model(self, psram):
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            (directory / "esp_heap_caps.h").write_text(PSRAM_ONLY)
            binary = directory / "dhv"
            subprocess.run([
                *FLAGS, *(["-DESP_PLATFORM"] if psram else []),
                "-I", str(directory), "-I", str(DISPLAY), "-I", str(JSON),
                str(ROOT / "tests/dhv_model_test.cpp"),
                str(DISPLAY / "dhv_model.cpp"), str(DISPLAY / "dhv_json.cpp"),
                "-o", str(binary),
            ], check=True)
            subprocess.run([str(binary)], check=True, timeout=120)

    def test_request_fields_club_guard_paging_and_top_up(self):
        self.run_model(False)

    def test_parser_uses_psram_only_and_survives_every_failed_allocation(self):
        self.run_model(True)

    def test_request_url_is_byte_for_byte_what_the_official_component_requests(self):
        """The statements of widgets.js 1.1.4 that build the request, run by Node.

        Node's URL and URLSearchParams follow the same standard as a browser, so
        this is the address a browser asks for, including the double slash
        (no slash is merged) and the form encoding of the JSON.
        """
        widget = r"""
const b = {start: 0, sort: [{field: "FlightDate", dir: -1}, {field: "BestTaskPoints", dir: -1}]};
const _apiDomain = "https://api.dhv.de/xc", _apiPath = "/fli/flights";
const club = process.argv[1], limit = Number(process.argv[2]);
// attributeChangedCallback("club"): this._clubId = parseInt(r, 10).toString()
const _clubId = parseInt(club, 10).toString();
// get params(): navpars unless given, then clubid
const e = new URLSearchParams(undefined);
e.has("navpars") || e.set("navpars", JSON.stringify(Object.assign({}, b, {limit})));
_clubId && e.set("clubid", _clubId);
// v(): new URL(path), every parameter appended, fetch(o.toString())
const o = new URL(_apiDomain + "/" + _apiPath);
for (const [key, value] of e.entries()) o.searchParams.append(key, value);
process.stdout.write(o.toString());
"""
        program = r"""
#include "dhv_model.h"
#include <cstdio>
int main(int, char** argv) {
  char url[flat::DHV_URL_CAPACITY];
  if (!flat::dhvUrl(argv[1], 0, url, sizeof(url))) return 1;
  printf("%s %d", url, flat::DHV_FETCH_LIMIT);
}
"""
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            (directory / "url.cpp").write_text(program)
            binary = directory / "url"
            subprocess.run([*FLAGS, "-I", str(DISPLAY), str(directory / "url.cpp"),
                            str(DISPLAY / "dhv_model.cpp"), "-o", str(binary)], check=True)
            for club in ("54321", "7", "-45"):
                firmware, limit = subprocess.run(
                    [str(binary), club], check=True, capture_output=True, text=True).stdout.split()
                official = subprocess.run(["node", "-e", widget, "--", club, limit], check=True,
                                          capture_output=True, text=True).stdout
                self.assertEqual(firmware, official)
                self.assertIn("https://api.dhv.de/xc//fli/flights?navpars=%7B%22start%22%3A0%2C",
                              official)

    def test_refresh_cache_settings_and_network_limits(self):
        source = (DISPLAY / "dhv.cpp").read_text()
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            (directory / "dhv_runtime.inc").write_text(source[source.index("namespace {"):])
            binary = directory / "dhv_runtime"
            subprocess.run([
                *FLAGS, "-I", str(directory), "-I", str(DISPLAY), "-I", str(JSON),
                str(ROOT / "tests/dhv_runtime_test.cpp"),
                *[str(DISPLAY / name) for name in [
                    "dhv_model.cpp", "dhv_json.cpp", "display_model.cpp", "forecast_model.cpp",
                    "widget_model.cpp", "ogn_model.cpp", "sites_model.cpp", "sites_db.cpp"]],
                "-o", str(binary),
            ], check=True)
            subprocess.run([str(binary)], check=True, timeout=120)

    def test_client_against_a_local_api_following_the_widget_contract(self):
        """The unchanged client code fetches from a local HTTP endpoint.

        Shows what the client does with answers in the documented form. It is no
        evidence that the real service is reachable or answers like this today.
        """
        sys.path.insert(0, str(ROOT / "tests"))
        from dhv_mock_api import MockApi, SORT
        source = (DISPLAY / "dhv.cpp").read_text()
        with tempfile.TemporaryDirectory() as directory, MockApi() as api:
            directory = Path(directory)
            (directory / "esp_heap_caps.h").write_text(PSRAM_ONLY)
            (directory / "dhv_runtime.inc").write_text(source[source.index("namespace {"):])
            binary = directory / "dhv_http"
            subprocess.run([
                *FLAGS, "-DESP_PLATFORM", "-I", str(directory), "-I", str(DISPLAY), "-I", str(JSON),
                str(ROOT / "tests/dhv_http_test.cpp"),
                str(DISPLAY / "dhv_model.cpp"), str(DISPLAY / "dhv_json.cpp"),
                "-o", str(binary),
            ], check=True)
            result = subprocess.run([str(binary), str(api.port)], check=True, timeout=120,
                                    stdout=subprocess.PIPE, text=True)
            print(result.stdout, end="")
            requests = api.requests
        self.assertTrue(requests)
        for request in requests:
            # Exactly what the official component sends, and nothing that logs in.
            self.assertIn(request["path"], ("/xc//fli/flights", "/xc/fli/flights"))
            self.assertEqual(request["host"], "api.dhv.de")
            self.assertTrue(request["agent"].startswith("xiaoBreezeGSflat/"))
            self.assertEqual(request["secrets"], [])
            self.assertEqual(request["accept"], "application/json")
            self.assertEqual(set(request["query"]), {"navpars", "clubid"})
            paging = json.loads(request["query"]["navpars"][0])
            self.assertEqual(paging["sort"], SORT)
            self.assertEqual(paging["limit"], 13)  # twelve shown and one to learn of more
        starts = {}
        for request in requests:
            if request["path"] == "/xc//fli/flights":
                starts.setdefault(request["club"], []).append(request["start"])
        self.assertGreaterEqual(len(starts), 20)
        # Every configured club is asked for by its own ID; one small request is
        # enough unless the service returns less than asked for.
        for club in ("102", "103", "106", "107", "112", "113", "150", "169"):
            self.assertEqual(starts[club], [0], club)
        self.assertEqual(starts["151"], [0, 10])
        self.assertEqual(starts["160"], [0, 0])
        self.assertEqual([r["path"] for r in requests if r["query"].get("clubid") == ["167"]],
                         ["/xc//fli/flights", "/xc/fli/flights"])

    def test_web_form_saves_only_with_a_session_and_reports_after_the_commit(self):
        source = (ROOT / "www/app.js").read_text()
        functions = source[source.index("const DHV_CLUBS"):source.index("function onConfig(c)")]
        send = source[source.index("function send(obj)"):source.index("function setConnected")]
        script = r"""
const assert = require('node:assert/strict');
let save;
const fields = { dhvClubs: {}, saveDhvBtn: { addEventListener: (_, fn) => { save = fn; } } };
for (let i = 1; i <= 5; ++i) {
  for (const name of ['dhvClub', 'dhvLabel']) fields[name+i] = { value: '' };
  fields['dhvStatus'+i] = { textContent: '' };
}
const $ = id => fields[id];
const readField = id => fields[id].value;
const writeField = (id, value) => { if (value !== undefined) fields[id].value = value; };
const setText = (id, text) => { fields[id].textContent = text; };
const toasts = [], messages = [];
let connected = true, locked = true, prompts = 0;
const unlocked = () => !locked, openAuth = () => { ++prompts; };
const toast = (message, kind) => toasts.push([message, kind]);
const state = { config: null }, auth = { token: 'session-token' }, WebSocket = { OPEN: 1 };
const ws = { readyState: 1, send: text => messages.push(JSON.parse(text)) };
SOURCE
assert(fields.dhvClubs.innerHTML.includes('Mein Verein 2'));
assert(fields.dhvClubs.innerHTML.includes('Mein Verein 5'));
assert(!fields.dhvClubs.innerHTML.includes('Mein Verein 6'));
fields.dhvClub1.value = ' 54321 ';
fields.dhvLabel1.value = ' Mein Verein ';
save();
assert.equal(prompts, 1);  // locked: ask for the password, send nothing
assert.equal(messages.length, 0);
locked = false;
save();
assert.deepEqual(messages[0], { cmd: 'save_dhv', dhvClub1: '54321', dhvLabel1: 'Mein Verein',
  dhvClub2: '', dhvLabel2: '', dhvClub3: '', dhvLabel3: '', dhvClub4: '', dhvLabel4: '',
  dhvClub5: '', dhvLabel5: '', auth: 'session-token' });
assert.equal(toasts.length, 0);  // nothing is called saved before the station says so
// The user keeps typing while the save is on its way.
fields.dhvLabel1.value = 'Noch nicht gespeichert';
onDhvConfig({ dhvClub1: '54321', dhvLabel1: 'Mein Verein', dhvClub2: '', dhvLabel2: '',
  dhvStatus1: 'Flugliste wird geladen',
  msg: 'DHV-XC-Einstellungen gespeichert' });
assert.deepEqual(toasts, [['DHV-XC-Einstellungen gespeichert', undefined]]);
assert.equal(fields.dhvClub1.value, '54321');
assert.equal(fields.dhvLabel1.value, 'Noch nicht gespeichert');
assert.equal(fields.dhvStatus1.textContent, 'Flugliste wird geladen');
assert.equal(dhvDirty(), true);
fields.dhvLabel1.value = 'Mein Verein';
assert.equal(dhvDirty(), false);
// The name the service returned arrives as status, never as a setting.
onDhvStatus({ dhvStatus1: 'Verein laut DHV-XC: Testverein e.V. | 7 Fluege am 12.07.2026' });
assert(fields.dhvStatus1.textContent.startsWith('Verein laut DHV-XC: Testverein'));
assert.equal(fields.dhvLabel1.value, 'Mein Verein');
for (const [field, value] of [['dhvClub1', 'Testverein'], ['dhvClub1', '12 852'], ['dhvClub1', '0'],
    ['dhvClub2', '54321'], ['dhvLabel2', 'Name ohne ID'], ['dhvLabel1', 'x'.repeat(49)]]) {
  const before = fields[field].value;
  fields[field].value = value;
  save();
  assert.equal(messages.length, 1, value);
  assert.equal(toasts.at(-1)[1], 'error');
  fields[field].value = before;
}
connected = false;
save();
assert.equal(messages.length, 1);
"""
        subprocess.run(["node", "-e", script.replace("SOURCE", functions+"\n"+send)], check=True)

    def test_settings_ask_for_a_club_id_need_a_session_and_ship_no_club(self):
        html = (ROOT / "www/index.html").read_text()
        script = (ROOT / "www/app.js").read_text()
        api = (ROOT / "components/bdgs/web/bd_ws_api.cpp").read_text()
        self.assertIn("<h2>DHV-XC</h2>", html)
        self.assertIn("Mein Verein ${i + 1}", script)
        self.assertIn('<label for="dhvClub${i + 1}">Vereins-ID</label>', script)
        # A name is a caption only; nothing pretends to look a club up by it.
        self.assertIn("Es gibt keine Vereinssuche nach Namen", html)
        self.assertIn("Waehlt keinen Verein aus", script)
        writers = api[api.index("static const char* const kCommands[]"):]
        self.assertIn('"save_dhv"', writers[:writers.index("};")])
        self.assertNotIn('"dhv_status"', writers[:writers.index("};")])
        # Saved is reported only after the NVS commit, with the request's ID.
        handler = api[api.index('strcmp(cmd, "save_dhv") == 0'):api.index('strcmp(cmd, "dhv_status") == 0')]
        self.assertLess(handler.index("dhvSaveSettings("), handler.index("DHV-XC-Einstellungen gespeichert"))
        self.assertIn("save_result(fd, doc, saved", handler)
        shipped = html + script + "".join(
            path.read_text() for path in sorted(DISPLAY.glob("dhv*")))
        for club in ("54321", "Musterstadt", "dummyidparam"):
            self.assertNotIn(club, shipped)


if __name__ == "__main__":
    unittest.main()
