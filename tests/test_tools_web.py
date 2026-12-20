import json
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class ToolsWebTest(unittest.TestCase):
    def test_dashboard_fanet_pilots_survive_protocol_merge_and_analysis_eviction(self):
        source = (ROOT / "www/app.js").read_text()
        functions = source[source.index("function fanetId("):source.index("function num(")]
        functions += source[source.index("const TRACK_SOURCE_WINDOW_MS"):source.index("function sourcePills(")]
        functions += source[source.index("function repeatVisible("):source.index("function senderCell(")]
        functions += source[source.index("function renderRepeatSources("):source.index("function renderRepeatEvents(")]
        script = r'''
const assert = require('node:assert/strict');
const state = { weather: new Map(), tracking: new Map(), repeatSources: new Map() };
const body = {};
const $ = () => body;
const renderTracking = () => {};
const setRows = (target, html) => { target.html = html; };
const senderCell = id => `<td>${id}</td>`;
const signalText = (rssi, snr) => `${rssi}/${snr}`;
const repeatShareCell = () => '<td>actual statistics</td>';
const repeaterCandidates = () => [];
const consoleTime = value => String(value);
const esc = value => value;
const delayText = value => String(value);
SOURCE
const packet = (vid, address, src, name) => ({ vid, fanet_id: address, src, name,
  rssi: -65, snr: 7, tLastMsg: Date.now() / 1000 });
onTracking(packet(0x11, 0x1234, 'FANET', 'Missing pilot'));
onTracking({ ...packet(0x11, 0x1234, 'FLARM', ''), rssi: -95 });
onTracking(packet(0x66, 0x1234, 'FANET', 'Other vendor'));
onTracking(packet(0x22, 0x1111, 'ADS-L', 'ADS-L only'));
onTracking(packet(0x23, 0x1111, 'FLARM', 'FLARM only'));
onTracking(packet(0x24, 0x1111, 'OGN', 'OGN only'));
state.weather.set('332222', { lastSeen: Date.now(), rssi: -70, snr: 6 });
state.weather.set('111234', { lastSeen: Date.now(), rssi: -80, snr: 5 });
storeRepeatSource({ vid: 0x11, addr: 0x1234, both: 1, direct: 2, repeated: 0, plain: 0, ts: 12 });
storeRepeatSource({ vid: 0x66, addr: 0x1234, both: 0, direct: 1, repeated: 0, plain: 0, ts: 13 });
renderRepeatSources();
assert.deepEqual(toolFanetSources().map(([id]) => id), ['111234', '332222', '661234']);
assert.equal(toolFanetSources().filter(([id]) => id === '111234').length, 1);
assert(body.html.includes('actual statistics'));
assert.equal(state.tracking.get('111234').name, 'Missing pilot');
state.repeatSources.clear(); // the firmware evicted all analysis entries (16 slots)
state.weather.delete('111234');
renderRepeatSources();
assert.deepEqual(toolFanetSources().map(([id]) => id), ['111234', '332222', '661234']);
assert.equal(toolFanetSources()[0][1].rd, -65); // never display FLARM signal as FANET
assert(body.html.includes('No repeater statistics'));
assert(!body.html.includes('actual statistics'));
assert(!body.html.includes('221111') && !body.html.includes('231111') && !body.html.includes('241111'));
// A snapshot can deliver ADS-L first, FANET second, FLARM last.
state.tracking.clear();
onTracking(packet(0x11, 0x1234, 'ADS-L', 'Pilot'));
assert(!toolFanetSources().some(([id]) => id === '111234'));
onTracking(packet(0x11, 0x1234, 'FANET', 'Pilot'));
onTracking(packet(0x11, 0x1234, 'FLARM', 'Pilot'));
assert(toolFanetSources().some(([id]) => id === '111234'));
'''
        subprocess.run(["node", "-e", script.replace("SOURCE", functions)], check=True)
