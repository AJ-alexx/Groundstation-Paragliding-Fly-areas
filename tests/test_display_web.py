import json
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class DisplayWebTest(unittest.TestCase):
    def test_display_payload_authentication_and_utf8_limits(self):
        source = (ROOT / "www/app.js").read_text()
        functions = source[source.index("const DISPLAY_FIELDS"):
                           source.index("function nameValid")]
        send = source[source.index("function send(obj)"):
                      source.index("function setConnected")]
        script = r'''
const assert = require("node:assert/strict");
const vm = require("node:vm");
const inputHandlers = {};
let closeSettings;
const fields = {
  displayEnabled: { type: 'checkbox', checked: false },
  displayBackground: { value: 'white' },
  forecastView: { value: '2' },
  displayClock: { type: 'checkbox', checked: false },
  displayClouds: { type: 'checkbox', checked: true },
  displayGroupReception: { type: 'checkbox', checked: true },
  displayGroupStations: { type: 'checkbox', checked: false },
  displayGroupWeather: { type: 'checkbox', checked: true },
  displayGroupSites: { type: 'checkbox', checked: true },
  displayGroupCompass: { type: 'checkbox', checked: false },
  displayGroupDhv: { type: 'checkbox', checked: true },
  displayTitle: { value: 'Alpenblick' },
  displayFavorites: { addEventListener: (_, callback) => { inputHandlers.favorites = callback; } },
  displayWidgets: { addEventListener: (_, callback) => { inputHandlers.widgets = callback; } },
  widgetRadar: { value: '0' },
  widgetInterval: { value: '30' },
  widgetGrid: { type: 'checkbox', checked: false },
  widgetForecast: { type: 'checkbox', checked: true },
  saveDisplayBtn: { addEventListener: (_, callback) => { save = callback; } },
};
for (let i = 1; i <= 15; i++) {
  fields[`displayFavorite${i}`] = { value: `FANET:${String(i).padStart(6, '0')}` };
  fields[`displayLabel${i}`] = { value: `Pilot ${i}` };
  fields[`displayOgn${i}`] = { type: 'checkbox', checked: false };
  fields[`displayOgnId${i}`] = { value: '' };
}
let save;
for (let i = 1; i <= 12; i++) {
  fields[`widgetId${i}`] = { value: '' };
  fields[`widgetProvider${i}`] = { value: '0' };
  fields[`widgetStyle${i}`] = { value: '0' };
  fields[`widgetUnit${i}`] = { value: '0' };
  fields[`widgetMinutes${i}`] = { value: '120' };
  fields[`widgetTimezone${i}`] = { value: 'Europe/Berlin' };
}
for (const name of ['displayFanet', 'displayFlarm', 'displayAdsl', 'displayParagliders',
  'displayAircraft', 'displayPedestrians', 'displayOtherTargets', 'displayRadarWeather',
  'displayFavoritesOnly']) {
  fields[name] = { type: 'checkbox', checked: name !== 'displayFavoritesOnly' };
}
const messages = [], errors = [];
const summaries = {};
const context = {
  document: { querySelectorAll: () => [
    { addEventListener: (_, callback) => { closeSettings = callback; } },
  ] },
  setText: (key, text) => { summaries[key] = text; },
  TextEncoder, $: key => fields[key], connected: true,
  unlocked: () => true, openAuth: () => { throw Error('unexpected auth prompt'); },
  toast: message => errors.push(message),
  state: { config: null }, auth: { token: 'test-session-token' },
  WebSocket: { OPEN: 1 },
  ws: { readyState: 1, send: text => messages.push(JSON.parse(text)) },
};
vm.createContext(context);
vm.runInContext(SOURCE, context);
const favoriteGroups = fields.displayFavorites.innerHTML.match(/<details\b[\s\S]*?<\/details>/g);
assert.equal(favoriteGroups.length, 15);
for (let i = 1; i <= 15; ++i) {
  assert(favoriteGroups[i - 1].includes(`id="displayFavorite${i}"`));
  assert(favoriteGroups[i - 1].includes(`id="displayOgn${i}" type="checkbox"`));
  assert(favoriteGroups[i - 1].includes(`id="displayOgnId${i}"`));
  assert(favoriteGroups[i - 1].includes('name="display-favorite"'));
}
assert(!fields.displayWidgets.innerHTML.includes('<label for="widgetUnit'));
assert(!fields.displayWidgets.innerHTML.includes('<label for="widgetTimezone'));
assert(fields.displayWidgets.innerHTML.includes('id="widgetUnit1" type="hidden" value="0"'));
assert(fields.displayWidgets.innerHTML.includes('id="widgetProvider1"'));
assert(fields.displayWidgets.innerHTML.includes('name="display-widget"'));
inputHandlers.favorites();
assert.equal(summaries.favoriteTitle1, 'Pilot 1');
assert.equal(summaries.displayFavoriteCount, '15 / 15 eingerichtet');
assert.equal(summaries.displayWidgetCount, '0 / 12 eingerichtet');
let focused = false;
const entry = { open: true, querySelector: () => ({ focus: () => { focused = true; } }) };
closeSettings({ target: { closest: () => ({ closest: () => entry }) } });
assert.equal(entry.open, false);
assert.equal(focused, true);
assert.equal(fields.displayFavorite1.value, 'FANET:000001');
assert.equal(messages.length, 0);
assert(!fields.displayWidgets.innerHTML.includes('widgetPage'));
save();
assert.equal(messages.length, 1);
assert.equal(messages[0].cmd, 'save_display');
assert.equal(messages[0].displayEnabled, false);
assert.equal(messages[0].displayTitle, 'Alpenblick');
assert.equal(messages[0].auth, 'test-session-token');
assert.equal(messages[0].displayBackground, 'white');
assert.equal(messages[0].forecastView, 2);
assert.equal(messages[0].displayClock, false);
assert.equal(messages[0].displayClouds, true);
// One switch per group; the former wind-rose, image and advertising
// switches are no longer sent.
assert.equal(messages[0].displayGroupReception, true);
assert.equal(messages[0].displayGroupStations, false);
assert.equal(messages[0].displayGroupWeather, true);
assert.equal(messages[0].displayGroupSites, true);
assert.equal(messages[0].displayGroupCompass, false);
assert.equal(messages[0].displayGroupDhv, true);
for (const gone of ['displaySitesRose', 'displaySitesIntro', 'displayDhvIntro', 'showAdvertising'])
  assert(!(gone in messages[0]), gone);
assert.equal(messages[0].displayFavoritesOnly, false);
assert.equal(messages[0].displayFanet, true);
assert.equal(messages[0].widgetUnit1, 0);
assert.equal(messages[0].widgetTimezone1, 'Europe/Berlin');
assert(!('widgetPage1' in messages[0]));
for (let i = 1; i <= 15; i++) {
  assert.equal(messages[0][`displayFavorite${i}`], `FANET:${String(i).padStart(6, '0')}`);
  assert.equal(messages[0][`displayLabel${i}`], `Pilot ${i}`);
}
fields.displayFavorite1.value = 'ä'.repeat(25);
save();
assert.equal(messages.length, 1);
assert.equal(errors.length, 1);
fields.displayFavorite1.value = 'a'.repeat(48);
fields.displayLabel1.value = 'ü'.repeat(17);
save();
assert.equal(messages.length, 1);
assert.equal(errors.length, 2);
fields.displayLabel1.value = 'ü'.repeat(16);
fields.displayEnabled.checked = true;
fields.displayClock.checked = true;
save();
assert.equal(messages.length, 2);
assert.equal(messages[1].displayEnabled, true);
assert.equal(messages[1].displayClock, true);
context.connected = false;
save();
assert.equal(messages.length, 2);
assert.equal(errors.length, 3);
context.connected = true;
fields.displayTitle.value = 'ü'.repeat(17);
save();
assert.equal(messages.length, 2);
assert.equal(errors.length, 4);
fields.displayTitle.value = 'ü'.repeat(16);
fields.displayFavorite1.value = ' FANET:ABC123,FLARM:DEF456,ADSL:123456 ';
fields.displayFavoritesOnly.checked = true;
fields.displayRadarWeather.checked = false;
fields.displayFlarm.checked = false;
fields.displayAircraft.checked = false;
save();
assert.equal(messages.length, 3);
assert.equal(messages[2].displayFavoritesOnly, true);
assert.equal(messages[2].displayRadarWeather, false);
assert.equal(messages[2].displayFlarm, false);
assert.equal(messages[2].displayAircraft, false);
assert.equal(messages[2].displayFavorite1, 'FANET:ABC123,FLARM:DEF456,ADSL:123456');
fields.widgetId12.value = 'w47800';
fields.widgetRadar.value = '12';
fields.widgetStyle12.value = '3';
save();
assert.equal(messages.length, 4);
assert.equal(messages[3].widgetId12, 'w47800');
assert.equal(messages[3].widgetRadar, 12);
assert.equal(messages[3].widgetStyle12, 3);
inputHandlers.widgets();
assert.equal(summaries.widgetTitle12, 'Station w47800');
assert.equal(summaries.widgetSummary12, 'Breezedude · Windrose · 120 Minuten');
fields.widgetProvider12.value = '1';
inputHandlers.widgets();
assert.equal(summaries.widgetSummary12, 'Holfuy · 30 Minuten Verlauf · Abruf alle 5 Minuten');
fields.widgetProvider12.value = '0';
assert.equal(summaries.widgetRadarOption12, 'Widget 12 · Station w47800');
assert.equal(summaries.displayWidgetCount, '1 / 12 eingerichtet');
assert(Buffer.byteLength(JSON.stringify(messages[3])) < 8192);
fields.widgetId12.value = 'https://other.invalid/widget/47800';
save();
assert.equal(messages.length, 4);
fields.widgetId12.value = '';
save();
assert.equal(messages.length, 4);
fields.widgetId12.value = '47800';
fields.widgetMinutes12.value = '31';
save();
assert.equal(messages.length, 4);
fields.widgetMinutes12.value = '360';
fields.widgetUnit12.value = '2';
fields.widgetTimezone12.value = 'Etc/GMT+1';
save();
assert.equal(messages.length, 5);
assert.equal(messages.at(-1).widgetUnit12, 2);
assert.equal(messages.at(-1).widgetTimezone12, 'Etc/GMT+1');
fields.displayBackground.value = 'black';
for (const view of ['0', '1', '2']) {
  fields.forecastView.value = view;
  save();
  assert.equal(messages.at(-1).displayBackground, 'black');
  assert.equal(messages.at(-1).forecastView, Number(view));
}
assert.equal(messages.length, 8);
fields.forecastView.value = '3';
save();
assert.equal(messages.length, 8);
fields.forecastView.value = '0';
fields.displayBackground.value = 'auto';
save();
assert.equal(messages.length, 8);
fields.displayBackground.value = 'black';
fields.forecastView.value = '1';
save();
const backup = { ...messages.at(-1) };
fields.displayOgn1.checked = true;
fields.displayOgnId1.value = ' flrabc123 ';
save();
assert.equal(messages.at(-1).displayOgn1, true);
assert.equal(messages.at(-1).displayOgnId1, 'FLRABC123');
vm.runInContext('onDisplayConfig('+JSON.stringify(messages.at(-1))+')', context);
assert.equal(fields.displayOgn1.checked, true);
assert.equal(summaries.favoriteSummary1, 'FANET:ABC123,FLARM:DEF456,ADSL:123456 · OGN aktiv');
let count = messages.length;
fields.displayOgnId1.value = 'FLRABC123/FLR000001';
save();
assert.equal(messages.length, count);
fields.displayOgnId1.value = '';
save();
assert.equal(messages.length, count);
fields.displayOgnId1.value = 'FNTABC123';
fields.displayFavorite1.value = '';
save();
assert.equal(messages.length, count);
fields.displayFavorite1.value = 'FANET:ABC123';
fields.displayOgn1.checked = false;
'''
        subprocess.run(["node", "-e",
                        "const SOURCE = " + json.dumps(send + functions) + ";\n" + script],
                       check=True)


if __name__ == "__main__":
    unittest.main()
