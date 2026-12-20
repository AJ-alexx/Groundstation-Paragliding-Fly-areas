"""Settings UI: delete of ANY terrain record must be discoverable.

Runs the real www/app.js sites section under node:vm with a stubbed DOM and
proves the user-facing path: every entry of the radius list ("Gelände im
Umkreis") and of the search results carries a visible "Bearbeiten" action -
watched or not - that opens the editor with its red "Gelände löschen" button;
the delete asks for confirmation naming the exact terrain, sends the real
delete_site command only on OK, and the server reply removes the entry from
every list and cached selection. Cancellation and server errors leave state
untouched.
"""
import json
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class SitesWebTest(unittest.TestCase):
    def test_delete_discoverable_from_nearby_and_search(self):
        source = (ROOT / "www/app.js").read_text()
        esc = source[source.index("function esc(value)"):source.index("function fanetId")]
        sites = source[source.index("const SITES_BACKUP_FIELDS"):
                       source.index("// ---------------------------------------------------------------- DHV-XC --")]
        html = (ROOT / "www/index.html").read_text()
        # The delete button itself is clearly marked as the destructive action.
        assert '<button type="button" class="danger" id="siteDeleteBtn"' in html
        assert "Gelände löschen" in html
        script = r'''
const assert = require("node:assert/strict");
const vm = require("node:vm");

class Element {
  constructor(id) {
    this.id = id; this.innerHTML = ""; this.value = ""; this.textContent = "";
    this.hidden = false; this.open = false; this.listeners = {};
  }
  addEventListener(type, callback) { (this.listeners[type] ||= []).push(callback); }
  fire(type, event) { for (const cb of this.listeners[type] || []) cb(event); }
  focus() {}
}
const elements = new Map();
const $ = id => { if (!elements.has(id)) elements.set(id, new Element(id)); return elements.get(id); };
const dirBoxes = Array.from({ length: 16 }, (_, i) =>
  ({ checked: false, dataset: { siteDir: String(i) } }));
const messages = [], toasts = [], texts = {}, confirms = [];
let confirmAnswer = true;
const context = {
  $, setText: (id, text) => { texts[id] = text; },
  toast: (m) => toasts.push(String(m)),
  send: (obj) => messages.push(obj),
  connected: true, unlocked: () => true,
  openAuth: () => { throw Error("unexpected auth prompt"); },
  state: { config: {} },
  confirm: (text) => { confirms.push(text); return confirmAnswer; },
  document: { querySelectorAll: (sel) =>
    sel.includes("site-dir") ? dirBoxes : [] },
  SITES_SCALAR_FIELDS: ["sitesEnabled", "sitesRadius", "sitesMinWind", "sitesMaxWind", "sitesMaxGust"],
  readField: () => null, writeField: () => {},
  setTimeout: () => 1, clearTimeout: () => {},
  TextEncoder,
};
vm.createContext(context);
vm.runInContext(SOURCE, context);
// const/let bindings stay in the vm scope: fetch the needed references.
const ctx = vm.runInContext(
  "({ sitesUi, siteEditor, siteEditorOpen, onSitesNearby, onSitesSearch, onSiteDeleted, onSitesSelected, sitesDiagramIds })",
  context);

// Radius list delivered by the station: one unwatched base DHV record and
// one custom record. BOTH rows must offer the visible "Bearbeiten" action.
ctx.sitesUi.nearbyRadius = 30;
ctx.onSitesNearby({ generation: 0, sitesRadius: 30, sitesOffset: 0, sitesList: [
  { id: 42, name: "Adelberg", km: 3.2, kind: "Hangstart", kindId: 1,
    dir: "N NO", dirs: 0x5, lat: 48.76, lon: 9.59 },
  { id: 4203, name: "Eigene Wiese", km: 7.7, kind: "Schleppgelände", kindId: 0,
    dir: "alle", dirs: 0xFFFF, lat: 48.5, lon: 9.4, custom: true },
], sitesTotal: 2 });
const nearby = $("sitesNearbyList").innerHTML;
assert(nearby.includes('data-site-edit="42"'), "base record has no Bearbeiten button");
assert(nearby.includes('data-site-edit="4203"'), "custom record has no Bearbeiten button");
assert((nearby.match(/>Bearbeiten</g) || []).length === 2);

// Clicking Bearbeiten on the UNWATCHED base record opens the editor with the
// delete action visible - discoverability does not depend on any selection.
let prevented = 0;
$("sitesNearbyList").fire("click", {
  target: { dataset: { siteEdit: "42" } }, preventDefault: () => { prevented++; } });
assert.equal(prevented, 1);
assert.equal($("sitesEditorDetails").open, true);
assert.equal($("siteEditor").hidden, false);
assert.equal($("siteDeleteBtn").hidden, false);
assert($("siteEditorTitle").textContent.includes("Adelberg"));
assert($("siteEditorTitle").textContent.includes("ID 42"));

// Cancelled confirmation: nothing is sent, the terrain is named exactly.
confirmAnswer = false;
$("siteDeleteBtn").fire("click", {});
assert.equal(confirms.length, 1);
assert(confirms[0].includes("«Adelberg» (ID 42)"));
assert.equal(messages.filter(m => m.cmd === "delete_site").length, 0);

// Confirmed: the real delete_site command for exactly this ID goes out.
confirmAnswer = true;
$("siteDeleteBtn").fire("click", {});
assert.equal(confirms.length, 2);
const deletes = messages.filter(m => m.cmd === "delete_site");
// JSON comparison: vm-realm objects have a foreign Object prototype.
assert.equal(JSON.stringify(deletes), JSON.stringify([{ cmd: "delete_site", id: 42 }]));

// Server failure surfaces visibly and removes nothing locally.
ctx.onSitesNearby({ generation: 0, sitesList: [], sitesError: "Speicher voll" });
assert($("sitesNearbyList").innerHTML.includes("Speicher voll"));

// Successful server reply: entry vanishes from nearby rows, meta, selection
// and favorites; lists refresh from the station.
ctx.sitesUi.nearby = [];
ctx.onSitesNearby({ generation: 0, sitesRadius: 30, sitesOffset: 0, sitesList: [
  { id: 42, name: "Adelberg", km: 3.2, kind: "Hangstart", dir: "N", lat: 48.76, lon: 9.59 },
  { id: 4203, name: "Eigene Wiese", km: 7.7, kind: "Schleppgelände", dir: "alle",
    lat: 48.5, lon: 9.4, custom: true },
], sitesTotal: 2 });
ctx.sitesUi.checked.add(42);
ctx.sitesUi.favorites.add(42);
$("sitesRadius").value = "30";
const before = messages.length;
ctx.onSiteDeleted({ sitesDeletedId: 42, msg: "Gelände gelöscht." });
assert(!ctx.sitesUi.checked.has(42));
assert(!ctx.sitesUi.favorites.has(42));
assert(!ctx.sitesUi.meta.has(42));
assert(!$("sitesNearbyList").innerHTML.includes("Adelberg"));
ctx.onSitesNearby({ generation: ctx.sitesUi.nearbyGeneration, sitesRadius: 30,
  sitesOffset: 0, sitesTotal: 1, sitesList: [
    { id: 4203, name: "Eigene Wiese", kind: "Schleppgelände", dir: "alle", lat: 48.5, lon: 9.4 },
  ] });
assert($("sitesNearbyList").innerHTML.includes("Eigene Wiese"));
assert(toasts.includes("Gelände gelöscht."));
// Lists are re-requested so suggestions cannot resurrect the entry.
const refetch = messages.slice(before).map(m => m.cmd);
assert(refetch.includes("sites_user") && refetch.includes("sites_nearby") &&
       refetch.includes("sites_status"));

// Search results offer the same path for base records.
ctx.onSitesSearch({ sitesList: [
  { id: 77, name: "Bergkuppe", km: 55.0, kind: "Hangstart", kindId: 1,
    dir: "S", dirs: 0x100, lat: 47.9, lon: 10.1 },
], sitesTotal: 1 });
assert($("sitesSearchResults").innerHTML.includes('data-site-edit="77"'));
$("sitesSearchResults").fire("click", { target: { dataset: { siteEdit: "77" } } });
assert($("siteEditorTitle").textContent.includes("Bergkuppe"));
assert.equal($("siteDeleteBtn").hidden, false);
confirmAnswer = true;
$("siteDeleteBtn").fire("click", {});
assert(confirms[confirms.length - 1].includes("«Bergkuppe» (ID 77)"));
assert(messages.some(m => m.cmd === "delete_site" && m.id === 77));

// A brand-new (unsaved) site has nothing to delete: button stays hidden.
ctx.siteEditorOpen(null);
assert.equal($("siteDeleteBtn").hidden, true);

// Selected-site descriptions arrive in bounded pages. Ignore old requests,
// fetch every following page and fill the favorite/outside metadata.
ctx.sitesUi.selectedGeneration = 9;
ctx.sitesUi.checked.add(81);
ctx.sitesUi.favorites.add(82);
ctx.onSitesSelected({ generation: 8, sitesOffset: 0, sitesTotal: 1,
  sitesList: [{ id: 81, name: "Veraltet" }] });
assert(!ctx.sitesUi.meta.has(81));
const pagesBefore = messages.length;
ctx.onSitesSelected({ generation: 9, sitesOffset: 0, sitesTotal: 2,
  sitesList: [{ id: 81, name: "Hang", kind: "Hangstart", dir: "N", lat: 48, lon: 9 }] });
assert.equal(ctx.sitesUi.meta.get(81).name, "Hang");
assert.equal(JSON.stringify(messages[pagesBefore]),
  JSON.stringify({ cmd: "sites_selected", offset: 1, generation: 9 }));
ctx.onSitesSelected({ generation: 9, sitesOffset: 1, sitesTotal: 2,
  sitesList: [{ id: 82, name: "Favorit", kind: "Hangstart", dir: "S", lat: 47, lon: 10 }] });
assert($("sitesFavoritesList").innerHTML.includes("Favorit"));
// Every watched site offers its own diagram switch; it is off until ticked
// and only counts while the site stays watched.
assert($("sitesFavoritesList").innerHTML.includes('data-site-diagram="82"'));
assert(!$("sitesFavoritesList").innerHTML.includes('data-site-diagram="82" checked'));
assert.equal(ctx.sitesDiagramIds().length, 0);
$("sitesFavoritesList").fire("change", { target: { dataset: { siteDiagram: "82" }, checked: true } });
$("sitesFavoritesList").fire("change", { target: { dataset: { siteDiagram: "999" }, checked: true } });
assert.equal(JSON.stringify(ctx.sitesDiagramIds()), "[82]");
ctx.sitesUi.favorites.delete(82);
assert.equal(ctx.sitesDiagramIds().length, 0);
ctx.sitesUi.favorites.add(82);
$("sitesFavoritesList").fire("change", { target: { dataset: { siteDiagram: "82" }, checked: false } });
assert.equal(ctx.sitesDiagramIds().length, 0);
assert.equal(messages.length, pagesBefore + 1);
ctx.onSitesSelected({ generation: 9, sitesOffset: 0, sitesTotal: 1, sitesList: [] });
assert(toasts.some(t => t.includes("nicht vollständig geladen")));

// All pages are requested automatically, without mixing old radius responses.
$("sitesRadius").value = "300";
$("sitesNearbyDetails").open = true;
$("sitesRadius").fire("change", {});
const generation = ctx.sitesUi.nearbyGeneration;
assert.equal(messages.at(-1).radius, 300);
ctx.onSitesNearby({ generation: generation - 1, sitesOffset: 0, sitesTotal: 1,
  sitesRadius: 30, sitesList: [{ id: 99, name: "alt" }] });
assert(!ctx.sitesUi.meta.has(99));
ctx.onSitesNearby({ generation, sitesOffset: 0, sitesTotal: 2, sitesRadius: 300,
  sitesList: [{ id: 101, name: "Eins", kind: "Hangstart", dir: "N" }] });
assert.equal(messages.at(-1).offset, 1);
ctx.onSitesNearby({ generation, sitesOffset: 1, sitesTotal: 2, sitesRadius: 300,
  sitesList: [{ id: 102, name: "Zwei", kind: "Hangstart", dir: "S" }] });
assert.equal(ctx.sitesUi.nearby.length, 2);
assert($("sitesNearbyList").innerHTML.includes("Eins"));
assert($("sitesNearbyList").innerHTML.includes("Zwei"));
assert($("sitesNearbyMoreBtn").hidden);
ctx.sitesUi.checked = new Set(Array.from({ length: 120 }, (_, i) => i + 1000));
const checkbox = { dataset: { siteCheck: "101" }, checked: true };
$("sitesNearbyList").fire("change", { target: checkbox });
assert.equal(checkbox.checked, false);
assert.equal(ctx.sitesUi.checked.size, 120);
assert(toasts.some(t => t.includes("120 Gelände")));

console.log("sites web delete tests passed");
'''
        result = subprocess.run(
            ["node", "-e", "const SOURCE = " + json.dumps(esc + sites) + ";\n" + script],
            text=True, capture_output=True)
        if result.returncode != 0:
            self.fail(result.stderr or result.stdout)
        self.assertIn("sites web delete tests passed", result.stdout)


if __name__ == "__main__":
    unittest.main()
