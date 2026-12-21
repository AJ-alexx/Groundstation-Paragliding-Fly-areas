import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
JSON = Path(os.environ.get("ARDUINOJSON_INCLUDE_DIR", ROOT / "host-deps/ArduinoJson/src"))

# Host stand-ins for what core/bd_auth.cpp includes.
AUTH_STUBS = {
    "bd_state.h": """
#pragma once
#include <cstdint>
struct Settings { uint8_t passSalt[16]; uint8_t passHash[32]; };
extern Settings settings;
void settings_lock();
void settings_unlock();
bool save_preferences();
""",
    "bd_web.h": """
#pragma once
#include <string>
using String = std::string;
void bd_ws_send(int fd, const String& text);
""",
    "esp_attr.h": "#pragma once\n#define RTC_NOINIT_ATTR\n",
    "esp_log.h": "#pragma once\n#define ESP_LOGW(tag, ...) ((void)(tag))\n",
    "esp_random.h": "#pragma once\n#include <cstddef>\nvoid esp_fill_random(void* output, size_t size);\n",
    "esp_rtc_time.h": "#pragma once\n#include <cstdint>\nuint64_t esp_rtc_get_time_us();\n",
    "freertos/FreeRTOS.h": """
#pragma once
#include <cassert>
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
inline void portENTER_CRITICAL(portMUX_TYPE* mux) { assert((*mux)++ == 0); }
inline void portEXIT_CRITICAL(portMUX_TYPE* mux) { assert(--(*mux) == 0); }
""",
    # Not SHA-256: the test only needs a deterministic salted digest.
    "mbedtls/sha256.h": """
#pragma once
#include <cstddef>
#include <cstdint>
struct mbedtls_sha256_context { uint64_t state; };
inline void mbedtls_sha256_init(mbedtls_sha256_context*) {}
inline void mbedtls_sha256_free(mbedtls_sha256_context*) {}
inline void mbedtls_sha256_starts(mbedtls_sha256_context* ctx, int) { ctx->state = 1469598103934665603ull; }
inline void mbedtls_sha256_update(mbedtls_sha256_context* ctx, const uint8_t* data, size_t size) {
  for (size_t i = 0; i < size; ++i) ctx->state = (ctx->state ^ data[i]) * 1099511628211ull;
}
inline void mbedtls_sha256_finish(mbedtls_sha256_context* ctx, uint8_t out[32]) {
  uint64_t value = ctx->state;
  for (int i = 0; i < 32; ++i) { value = value * 6364136223846793005ull + 1442695040888963407ull; out[i] = uint8_t(value >> 56); }
}
""",
}

AUTH_TEST = r"""
#include <cassert>
#include <cstring>
#include <string>
#include "bd_auth.h"
#include "bd_state.h"
#include "bd_web.h"

Settings settings, disk;
bool saveFails = false;
int saves = 0;
uint64_t nowUs = 1000000;
uint8_t randomByte = 1;
void settings_lock() {}
void settings_unlock() {}
bool save_preferences() {
  if (saveFails) return false;
  disk = settings;
  ++saves;
  return true;
}
void bd_ws_send(int, const String&) {}
void esp_fill_random(void* output, size_t size) {
  for (size_t i = 0; i < size; ++i) static_cast<uint8_t*>(output)[i] = randomByte++;
}
uint64_t esp_rtc_get_time_us() { return nowUs; }

static bool login(const char* password, char* token) {
  uint32_t retry = 0;
  return bd_auth_login(password, token, &retry);
}

int main() {
  char first[BD_AUTH_TOKEN_LEN + 1], other[BD_AUTH_TOKEN_LEN + 1], restored[BD_AUTH_TOKEN_LEN + 1];
  char salt[33], hash[65], zeroSalt[33], zeroHash[65], readSalt[33], readHash[65];
  bool unchanged = true;

  // Without a password the backup carries the all-zero "no password" value.
  bd_auth_backup(zeroSalt, zeroHash);
  assert(std::string(zeroSalt) == std::string(32, '0') && std::string(zeroHash) == std::string(64, '0'));

  bd_auth_set_password("geheim", nullptr);
  assert(login("geheim", first));
  bd_auth_backup(salt, hash);
  assert(strlen(salt) == 32 && strlen(hash) == 64 && strcmp(hash, zeroHash) != 0);

  // The same password again writes nothing and logs nobody out.
  const int before = saves;
  assert(bd_auth_restore(salt, hash, restored, &unchanged));
  assert(unchanged && !restored[0] && saves == before && bd_auth_allowed(first));

  // Another password in between; the backup brings the old one back, ends
  // every session and opens one for the client that restored it.
  bd_auth_set_password("anders", first);
  assert(login("anders", other) && bd_auth_allowed(first) && bd_auth_allowed(other));
  for (char* c = hash; *c; ++c) if (*c >= 'a' && *c <= 'f') *c = char(*c - 'a' + 'A');  // case-insensitive
  assert(bd_auth_restore(salt, hash, restored, &unchanged));
  assert(!unchanged && strlen(restored) == BD_AUTH_TOKEN_LEN && saves == before + 2);
  assert(!bd_auth_allowed(first) && !bd_auth_allowed(other) && bd_auth_allowed(restored));
  assert(memcmp(&disk, &settings, sizeof(settings)) == 0);  // persisted, survives a restart
  assert(!login("anders", other) && login("geheim", other));
  bd_auth_backup(readSalt, readHash);
  assert(strcmp(readSalt, salt) == 0 && strcasecmp(readHash, hash) == 0);

  // Malformed verifiers and a failed NVS write keep password and sessions.
  const Settings kept = settings;
  const std::string shortHash(hash, 63), badHash = shortHash + "g", longHash = std::string(hash) + "0";
  const char* otherSalt = "00112233445566778899aabbccddeeff";
  const char* invalid[][2] = {{"", ""}, {salt, shortHash.c_str()}, {salt, badHash.c_str()},
                              {salt, longHash.c_str()}, {"zz112233445566778899aabbccddeeff", hash},
                              {otherSalt, zeroHash}, {nullptr, nullptr}};
  for (const auto& pair : invalid) {
    restored[0] = 'x';
    assert(!bd_auth_restore(pair[0], pair[1], restored, &unchanged) && !restored[0] && !unchanged);
  }
  saveFails = true;
  assert(!bd_auth_restore(otherSalt, hash, restored, &unchanged) && !restored[0]);
  saveFails = false;
  assert(memcmp(&kept, &settings, sizeof(settings)) == 0 && memcmp(&kept, &disk, sizeof(disk)) == 0);
  assert(bd_auth_allowed(other) && bd_auth_required());

  // A session must not outlive its hour just because it came from a restore.
  assert(bd_auth_restore(otherSalt, hash, restored, &unchanged) && !unchanged);
  assert(!bd_auth_allowed(other) && bd_auth_allowed(restored));
  nowUs += uint64_t(BD_AUTH_SESSION_S) * 1000000;
  assert(!bd_auth_allowed(restored));

  // The backup of an unprotected station removes the password: no session
  // is needed or issued, and stale tokens mean nothing.
  assert(bd_auth_restore(zeroSalt, zeroHash, restored, &unchanged));
  assert(!unchanged && !restored[0] && !bd_auth_required() && bd_auth_allowed(""));
  assert(!login("geheim", other) && !login("", other));
  assert(bd_auth_restore(salt, hash, restored, &unchanged) && restored[0] && !bd_auth_allowed(""));
}
"""


class BackupTest(unittest.TestCase):
    def test_complete_roundtrip_legacy_merge_acknowledgements_and_failures(self):
        source = (ROOT / "www/app.js").read_text()

        def part(start, end):
            return source[source.index(start):source.index(end, source.index(start))]

        functions = part("const SETTINGS_FIELDS", "let ntfyPending")
        functions += part("const DISPLAY_FIELDS", "let displayPending")
        functions += part("function displayPayload(", "function onDisplayConfig")
        functions += part("function ntfyPayload(", "function writeNtfyConfig")
        functions += part("function nameValid(", "function onConfig")
        functions += part("function settingsPayload(", "// One save for")
        functions += part("function scheduleAuthLock(", "function onAuthButton")
        functions += part("const BACKUP_FIELDS", "// --------------------------------------------------------------- consoles --")
        script = r'''
const assert = require('node:assert/strict');
const handlers = {}, fields = {};
const $ = id => fields[id] ||= { value:'', textContent:'', disabled:false,
  addEventListener: (event, fn) => { handlers[id+':'+event] = fn; } };
const state = { config:{} };
let downloadedBlob = null;
const document = {
  createElement: () => ({click:()=>{},remove:()=>{}}),
  body: {appendChild:()=>{}},
};
URL.createObjectURL = blob => { downloadedBlob = blob; return 'blob:test'; };
URL.revokeObjectURL = () => {};
let connected = true, locked = false, prompts = 0, rejectCommand = '', corruptReadback = false;
let wifiDisconnect = false, corruptList = false, corruptDb = false, dirtyGroup = '';
let changeSitesDuringExport = false, corruptSitesReadback = false;
const unlocked = () => !locked, openAuth = () => { ++prompts; };
const toast = () => {};
let confirmText = '';
const confirm = text => { confirmText = text; return true; };
const settingsDirty = () => dirtyGroup === 'settings';
const wifiDirty = () => dirtyGroup === 'wifi';
const displayDirty = () => dirtyGroup === 'display';
const ntfyDirty = () => dirtyGroup === 'ntfy';
const auth = {required:true,token:'old-session',expiresAt:Date.now()+60000,buttonUntil:0};
let authTimer = null, storedSessions = 0, lockRenders = 0;
const storeAuth = () => { ++storedSessions; }, applyLock = () => { ++lockRenders; };
$('siteEditor').hidden = true;
const setText = (id, value) => { $(id).textContent = value; };
const readField = id => $(id).type === 'checkbox' ? $(id).checked :
  ($(id).value === '' ? null : Number($(id).value));
const writeField = (id, value) => {
  if (value === undefined) return;
  if ($(id).type === 'checkbox') $(id).checked = value;
  else $(id).value = value;
};
const sent = [], savedGroups = [];
let disk = {}, server = {}, activeSaves = 0;
let serverUserDb = [], stagedUserDb = null, issuedSessions = 0;
let serverAccess = {salt:'a'.repeat(32),hash:'b'.repeat(64)};
const lostRecords = new Set(); // records a faulty station drops silently
let strayRecord = false;
const send = request => {
  sent.push(structuredClone(request));
  assert.equal(activeSaves, 0, 'next command must wait for the previous acknowledgement');
  if (!['config','sites_user','backup_auth'].includes(request.cmd)) ++activeSaves;
  queueMicrotask(() => {
    if (request.cmd === 'config') {
      const response = { ...server, type:'config', requestId:request.requestId };
      if (corruptReadback && savedGroups.length) response.displayClock = !response.displayClock;
      if (corruptList && savedGroups.length) response.sitesChecked = [];
      handleBackupResponse(response);
      return;
    }
    if (request.cmd === 'sites_user') {
      const offset = request.offset || 0;
      const records = structuredClone(serverUserDb.slice(offset, offset+2));
      if (corruptDb && records.length && !records[0].del) records[0].name += '!';
      if (corruptSitesReadback && records.length) records[0].dirs = 65535;
      handleBackupResponse({ type:'sites_user', requestId:request.requestId,
        sitesUserTotal: serverUserDb.length, sitesUserOffset: offset, sitesUserMax: 200,
        sitesUserRevision: changeSitesDuringExport && offset ? 2 : 1,
        sitesUserDb: records }); // small pages exercise paging
      return;
    }
    if (request.cmd === 'backup_auth') {
      handleBackupResponse({type:'backup_auth',requestId:request.requestId,...serverAccess});
      return;
    }
    if (rejectCommand === request.cmd) {
      --activeSaves;
      handleBackupResponse({type:'save_result',cmd:request.cmd,requestId:request.requestId,
        ok:false,error:'NVS write failed'});
      return;
    }
    if (request.cmd === 'import_sites_user') {
      // Chunked staging like the station: committed only when complete.
      if (request.sitesUserOffset === 0) stagedUserDb = [];
      assert(stagedUserDb !== null, 'slices must start at offset 0');
      assert.equal(request.sitesUserOffset, stagedUserDb.length, 'slices in order');
      stagedUserDb.push(...request.sitesUserDb);
      assert(stagedUserDb.length <= request.sitesUserTotal);
      if (stagedUserDb.length >= request.sitesUserTotal) {
        serverUserDb = structuredClone(stagedUserDb).filter(r => !lostRecords.has(r.id))
          .map(r => r.del ? r : {...r, name:r.name.trim(), lat:Math.round(r.lat*1e6)/1e6});
        if (strayRecord) serverUserDb.push({id:999,del:true});
        stagedUserDb = null;
      }
      savedGroups.push(request.cmd);
      --activeSaves;
      handleBackupResponse({type:'save_result',cmd:request.cmd,requestId:request.requestId,ok:true});
      return;
    }
    if (request.cmd === 'save_backup_auth') {
      // Like the station: an unchanged verifier keeps the sessions, another
      // one ends them and opens a new one unless the password is removed.
      const unchanged = request.salt === serverAccess.salt && request.hash === serverAccess.hash;
      const required = !/^0+$/.test(request.hash);
      serverAccess = {salt:request.salt,hash:request.hash};
      savedGroups.push(request.cmd);
      --activeSaves;
      handleBackupResponse({type:'save_result',cmd:request.cmd,requestId:request.requestId,
        ok:true,required,unchanged,
        ...(required && !unchanged ? {token:'session-'+ ++issuedSessions,expiresIn:3600} : {})});
      return;
    }
    for (const [key,value] of Object.entries(request)) {
      if (BACKUP_FIELDS.includes(key)) server[key] = value;
    }
    disk = structuredClone(server); // simulated persistent NVS, not an optimistic UI update
    savedGroups.push(request.cmd);
    --activeSaves;
    const intermediate = {save_display:'display_config',save_sites:'sites_config',
      save_dhv:'dhv_config',save_ntfy:'ntfy_config'}[request.cmd];
    if (intermediate) assert.equal(handleBackupResponse({type:intermediate}), true,
      'intermediate save response must not make the old form look dirty');
    // An unrelated/stale acknowledgement must not complete the current step.
    assert.equal(handleBackupResponse({type:'save_result',cmd:request.cmd,
      requestId:request.requestId+100,ok:true}), false);
    handleBackupResponse({type:'save_result',cmd:request.cmd,requestId:request.requestId,ok:true});
    if (request.cmd === 'save_wifi' && wifiDisconnect) connected = false;
  });
};
SOURCE
dhvDirty = () => dirtyGroup === 'dhv';
async function main() {
  // Loading, editing and saving the kind checkboxes uses the same state as
  // the backup path; a status refresh must not overwrite unsaved changes.
  connected = false;  // UI-only exercise without triggering selected-site downloads
  for (const id of ['sitesEnabled','sitesShowSlope','sitesShowTowing','sitesConsiderRain','sitesConsiderSunset']) $(id).type = 'checkbox';
  const siteConfig = {sitesEnabled:true,sitesShowSlope:true,sitesShowTowing:false,sitesConsiderRain:false,sitesConsiderSunset:false,
    sitesRadius:30,sitesLimitsConfigured:false,sitesChecked:[],sitesFavorites:[]};
  onSitesConfig(siteConfig, false);
  assert.equal($('sitesShowSlope').checked, true);
  assert.equal($('sitesShowTowing').checked, false);
  assert.equal(sitesDirty(), false);
  $('sitesShowTowing').checked = true;
  assert.equal(sitesDirty(), true);
  onSitesConfig(siteConfig, true);
  assert.equal($('sitesShowTowing').checked, true);
  assert.equal(sitesPayload().sitesShowTowing, true);
  sitesDirty = () => dirtyGroup === 'sites';
  connected = true;

  const c = Object.fromEntries([...SETTINGS_FIELDS,...UPDATE_FIELDS].map(f => [f,false]));
  Object.assign(c, {deviceName:'AlpenGS',lat:49.123456,lon:11.456789,elevation:534,
    aprsServer:'aprs.glidernet.org',aprsPort:14580,flarmDutyProfile:2,updateBranch:'stable',
    sleepOffTime:'21:30',sleepOnTime:'06:15',sendAPRS:true,sendBreezedude:true,
    receiveFanet:true,receiveFlarm:true,receiveAdsl:true,sendDiagnostics:true,remoteConfig:true,
    sta_ssid:'Testnetz',sta_password:'test-only-password',ap_ssid:'XIAO-Test',ap_password:'example-only',
    keepAP:false,apAutoOff:true,
    ntfyEnabled:true,ntfyFavoritesEnabled:true,ntfyServer:'https://ntfy.sh',ntfyTopic:'test-only',
    ntfyToken:'test-only-token'});
  DISPLAY_FIELDS.forEach(f => { c[f] = true; });
  Object.assign(c, {displayBackground:'alternating',forecastView:1,displayClock:true,
    displayClouds:true,displayGroupCompass:false,displayGroupSites:false,displayGroupDhv:true,
    displayTitle:'Mein Display',widgetRadar:12,widgetInterval:120,widgetGrid:true,widgetForecast:false});
  for (let i=1;i<=15;++i) Object.assign(c, {
    [`displayFavorite${i}`]:`FANET:${String(110000+i)}`, [`displayLabel${i}`]:`Pilot ${i}`,
    [`displayOgn${i}`]:true,[`displayOgnId${i}`]:`FNT${String(110000+i)}`});
  for (let i=1;i<=12;++i) Object.assign(c, {
    [`widgetId${i}`]:String(47000+i),[`widgetProvider${i}`]:i%3,[`widgetStyle${i}`]:i%4,[`widgetUnit${i}`]:i%3,
    [`widgetMinutes${i}`]:360,[`widgetTimezone${i}`]:'Europe/Berlin'});
  // Example club IDs only; no club is built into the firmware.
  Object.assign(c, {dhvClub1:'54321',dhvLabel1:'Mein Verein',dhvClub2:'-77',dhvLabel2:'',
    dhvClub3:'101',dhvLabel3:'Dritter',dhvClub4:'102',dhvLabel4:'Vierter',
    dhvClub5:'103',dhvLabel5:'Fuenfter'});
  // Example site IDs only; no selection is built into the firmware.
  Object.assign(c, {sitesEnabled:true,sitesShowSlope:true,sitesShowTowing:false,sitesConsiderRain:true,sitesConsiderSunset:true,
    sitesRadius:300,sitesLimitsConfigured:true,
    sitesMinWind:5,sitesMaxWind:25,sitesMaxGust:40,
    sitesChecked:[305419896],sitesFavorites:[19088743,2309737967],sitesDiagrams:[19088743]});
  server = structuredClone(c);
  state.config = structuredClone(c);
  const backup = backupData(c);
  assert(!('auth' in backup) && !('tracking' in backup) && !('passHash' in backup));
  assert.equal(backup.widgetId12, '47012');
  assert.equal(backup.sitesRadius, 300);
  assert.equal(backup.displayLabel6, 'Pilot 6');
  assert.equal(backup.dhvClub1, '54321');
  assert.equal(backup.dhvClub2, '-77');
  assert.deepEqual(backup.sitesChecked, [305419896]);
  assert.deepEqual(backup.sitesFavorites, [19088743,2309737967]);
  assert.deepEqual(backup.sitesDiagrams, [19088743]);  // diagram switches travel in the backup
  assert.equal(backup.sitesConsiderRain, true);         // and "Regen berücksichtigen"
  assert.equal(backup.sitesConsiderSunset, true);
  assert.equal(backup.sitesShowSlope, true);
  assert.equal(backup.sitesShowTowing, false);
  assert.equal(backup.dhvClub5, '103');
  assert(!('dhvClub6' in backup));
  // The user site database is a separate paged section: edited base records,
  // user-created sites and tombstones of deleted sites all roundtrip.
  serverUserDb = [
    {id:305419896,name:'Brauneck Ost (angepasst)',lat:47.123456,lon:11.654321,kind:1,dirs:7,custom:false},
    {id:4000000001,name:'Hauswiese M\u00fcller',lat:48.5,lon:10.25,kind:0,dirs:65535,custom:true},
    {id:4000000002,name:'Nordkante',lat:50.1,lon:8.9,kind:1,dirs:32769,custom:true},
    {id:99887766,del:true,custom:false},   // deleted base site stays deleted
    {id:4000000003,del:true,custom:true},  // deleted custom site keeps its ID
    {id:123456789,name:'L'.repeat(85),lat:48.2,lon:9.2,kind:1,dirs:1,custom:false},
  ];
  backup.sitesUserDb = await fetchSitesUserDb();  // pages of 2 exercise paging
  backup.webAccess = structuredClone(serverAccess);
  assert.equal(backup.sitesUserDb.length, 6);
  changeSitesDuringExport = true;
  await assert.rejects(fetchSitesUserDb(), /Gelände-Datenbank/);
  changeSitesDuringExport = false;
  assert.equal(backup.sitesUserDb[1].name, 'Hauswiese M\u00fcller');
  assert.equal(backup.sitesUserDb[3].del, true);
  await handlers['exportBtn:click']();
  const downloaded = JSON.parse(await downloadedBlob.text());
  assert.deepEqual(downloaded.sitesUserDb, backup.sitesUserDb);
  const originalSites = serverUserDb;
  serverUserDb = Array.from({length:200}, (_,i) => ({
    id:100000+i,name:'W'.repeat(63),lat:47.123456,lon:11.654321,
    kind:1,dirs:65535,custom:true}));
  await handlers['exportBtn:click']();
  assert.equal(JSON.parse(await downloadedBlob.text()).sitesUserDb.length,200);
  assert(downloadedBlob.size <= 262144);
  assert(sitesUserImportSteps(serverUserDb).every(step => JSON.stringify(step).length < 8192));
  serverUserDb = originalSites;
  // A station that cannot report its club settings must not export "no clubs".
  const unavailable = structuredClone(c);
  delete unavailable.dhvClub1;
  assert.throws(() => backupData(unavailable), /dhvClub1/);
  // Full roundtrip includes every persistent public configuration field and
  // restores the user site database (with custom IDs) before the selection
  // that references them.
  serverUserDb = [];
  serverAccess = {salt:'0'.repeat(32),hash:'0'.repeat(64)};
  await restoreBackup(JSON.parse(JSON.stringify(backup)));
  assert.deepEqual(savedGroups,['save_settings','save_display','save_dhv',
    'import_sites_user','save_sites','save_ntfy','save_backup_auth','save_wifi']);
  assert.deepEqual(serverAccess,backup.webAccess);
  // The restored password ended the old session; the new one is adopted and
  // already authorizes the following WLAN step and the readback.
  assert.deepEqual([auth.required,auth.token,storedSessions],[true,'session-1',1]);
  assert(auth.expiresAt > Date.now()+3500000 && lockRenders > 0);
  assert.equal(serverUserDb.length, 6);
  assert.equal(serverUserDb[0].name, 'Brauneck Ost (angepasst)');
  assert.equal(serverUserDb[1].name, 'Hauswiese M\u00fcller');
  assert.equal(serverUserDb[2].name, 'Nordkante');
  assert.equal(serverUserDb[3].del, true);
  assert.equal(serverUserDb[5].name.length, 85);
  assert($('importStatus').textContent.includes('NVS gespeichert und zurueckgelesen'));
  server = structuredClone(disk); // reboot, then read the configuration again
  for (const key of BACKUP_FIELDS) assert.deepEqual(server[key],c[key],key);
  assert(sent.every(p => JSON.stringify(p).length < 8192));
  // Old/partial backups preserve all absent newer fields and tokens.
  const legacy = {displayEnabled:false,widgetId1:'w47800',displayFavorite1:'fanet:abc123',
    displayLabel1:'Anderer Pilot',widgetPage1:false};
  savedGroups.length=0;
  await restoreBackup(legacy);
  assert.deepEqual(savedGroups,['save_display']);
  assert.equal(serverUserDb.length, 6);  // absent section keeps the stored overlay
  assert.equal(server.displayClock,true);
  assert.equal(server.displayClouds,true);
  // A backup from before the group switches keeps the stored switches.
  assert.equal(server.displayGroupCompass,false);
  assert.equal(server.displayGroupSites,false);
  assert.equal(server.displayGroupDhv,true);
  assert.equal(server.displayGroupReception,true);
  assert.equal(server.displayBackground,'alternating');
  assert.equal(server.displayOgn6,true);
  assert.equal(server.widgetId12,'47012');
  assert.equal(server.widgetId1,'47800');
  assert.equal(server.displayFavorite1,'FANET:ABC123');
  assert.equal(server.dhvClub1,'54321'); // backups from before DHV-XC keep the clubs
  // ... and neither the web password nor the session.
  assert.deepEqual(serverAccess,backup.webAccess);
  assert.equal(auth.token,'session-1');
  // The same password again: no new session, nobody is logged out.
  savedGroups.length=0;
  await restoreBackup({webAccess:{salt:'A'.repeat(32),hash:'B'.repeat(64)}});
  assert.deepEqual(savedGroups,['save_backup_auth']);
  assert.deepEqual([auth.token,issuedSessions,storedSessions],['session-1',1,1]);
  // A failed write keeps password and session.
  rejectCommand='save_backup_auth';
  await assert.rejects(restoreBackup({webAccess:{salt:'c'.repeat(32),hash:'d'.repeat(64)}}),/NVS write failed/);
  rejectCommand='';
  assert.deepEqual([serverAccess.salt,auth.token],['a'.repeat(32),'session-1']);
  // A backup of an unprotected station removes the password.
  await restoreBackup({webAccess:{salt:'0'.repeat(32),hash:'0'.repeat(64)}});
  assert.deepEqual([auth.required,auth.token,auth.expiresAt],[false,'',0]);
  await restoreBackup({webAccess:{salt:'c'.repeat(32),hash:'d'.repeat(64)}});
  assert.deepEqual([auth.required,auth.token],[true,'session-2']);
  // The former switches of the advertising picture, the wind rose and the
  // image pages are dropped: they restore nothing and block nothing.
  savedGroups.length=0;
  await assert.rejects(restoreBackup({showAdvertising:0}),/Keine bekannten Einstellungen/);
  await assert.rejects(restoreBackup({displaySitesRose:true,displaySitesIntro:false,displayDhvIntro:true}),
    /Keine bekannten Einstellungen/);
  assert.deepEqual(savedGroups,[]);
  await restoreBackup({showAdvertising:1,displaySitesRose:true,displayGroupCompass:true,displayGroupSites:true});
  assert.deepEqual(savedGroups,['save_display']);
  assert.deepEqual([server.displayGroupCompass,server.displayGroupSites,server.displayGroupDhv],[true,true,true]);
  assert(!('showAdvertising' in server) && !('displaySitesRose' in server));
  savedGroups.length=0;
  await restoreBackup({dhvClub2:' 5 ',dhvLabel2:'Zweiter'});
  assert.deepEqual(savedGroups,['save_dhv']);
  assert.deepEqual([server.dhvClub1,server.dhvLabel1,server.dhvClub2,server.dhvLabel2],
    ['54321','Mein Verein','5','Zweiter']);
  // One club alone is a complete configuration; the second can be switched off again.
  await restoreBackup({dhvClub2:'',dhvLabel2:''});
  assert.deepEqual([server.dhvClub1,server.dhvClub2,server.dhvLabel2],['54321','','']);
  // Partial site backups restore through save_sites and keep absent lists.
  savedGroups.length=0;
  await restoreBackup({sitesChecked:[7],sitesRadius:50});
  assert.deepEqual(savedGroups,['save_sites']);
  assert.equal(server.sitesRadius,50);
  assert.deepEqual(server.sitesChecked,[7]);
  assert.deepEqual(server.sitesFavorites,[19088743,2309737967]);
  // A backup from before "Regen berücksichtigen" keeps the stored choice ...
  assert.equal(server.sitesConsiderRain,true);
  // ... one that carries it sets it, and nothing but on/off is accepted.
  await restoreBackup({sitesConsiderRain:false});
  assert.equal(server.sitesConsiderRain,false);
  assert.deepEqual(server.sitesChecked,[7]);
  await assert.rejects(restoreBackup({sitesConsiderRain:'ja'}),/sitesConsiderRain/);
  await restoreBackup({sitesConsiderRain:true});
  assert.equal(server.sitesConsiderRain,true);
  // A backup without the diagram switches keeps the stored ones.
  assert.deepEqual(server.sitesDiagrams,[19088743]);
  await restoreBackup({sitesDiagrams:[]});
  assert.deepEqual(server.sitesDiagrams,[]);
  assert.deepEqual(server.sitesChecked,[7]);
  savedGroups.length=0;
  await restoreBackup({sitesLimitsConfigured:false});
  assert.equal(server.sitesLimitsConfigured,false);
  // The station trims names and rounds coordinates, which the readback
  // allows. It keeps every imported record, also an edit that equals its own
  // database record, so any missing one is a lost change - with or without
  // the "custom" metadata that older or hand-made backups lack.
  const edit = {id:11,name:' Wie Datenbank ',lat:47.12345649,lon:11,kind:1,dirs:3};
  const own = {id:4000000009,name:' Eigene Wiese ',lat:48,lon:10,kind:0,dirs:1};
  for (const meta of [{}, {custom:false}, {custom:true}]) {
    const records = [{...edit,...meta},{...own,...meta},{id:12,del:true,...meta}];
    await restoreBackup({sitesUserDb:records});
    assert.deepEqual(serverUserDb.map(r => r.id),[11,4000000009,12]);
    assert.deepEqual(serverUserDb.map(r => r.name),['Wie Datenbank','Eigene Wiese',undefined]);
    assert(!('custom' in serverUserDb[0]));
    for (const lost of [11,4000000009,12]) {
      lostRecords.add(lost);
      await assert.rejects(restoreBackup({sitesUserDb:records}),/Gelände-Datenbank/);
      lostRecords.delete(lost);
    }
  }
  strayRecord=true;  // the station must not hold more than the backup either
  await assert.rejects(restoreBackup({sitesUserDb:[own]}),/Gelände-Datenbank/);
  strayRecord=false;
  assert.equal(server.sitesShowSlope,true);
  assert.equal(server.sitesShowTowing,false);
  corruptSitesReadback = true;
  await assert.rejects(restoreBackup({sitesUserDb:[
    {id:123,name:'Testwiese',lat:47,lon:11,kind:1,dirs:1}]}), /Ruecklesen/);
  corruptSitesReadback = false;
  // A backup with an empty site database explicitly clears the overlay;
  // a sitesUserDb-only file is a valid backup.
  savedGroups.length=0;
  await restoreBackup({sitesUserDb:[]});
  assert.deepEqual(savedGroups,['import_sites_user']);
  assert.equal(serverUserDb.length,0);
  await restoreBackup({ntfyTopic:'other-test'});
  assert.equal(server.ntfyToken,'test-only-token');
  await restoreBackup({ntfyToken:''});
  assert.equal(server.ntfyToken,'');
  const before = savedGroups.length;
  for (const invalid of [{displayClock:'true'},{displayClouds:null},{displayGroupCompass:'yes'},
      {displayGroupSites:1},{displayGroupDhv:null},
      {displayClock:true,widgetMinutes12:31},
      {unknown:1},{_backupVersion:999,displayClock:true},[],null,{widgetId1:null},
      {flarmDutyProfile:4},{sta_password:'x'.repeat(64)},{dhvClub1:'Gleitschirmclub'},
      {dhvClub1:54321},{dhvClub1:'54321&x=1'},{dhvClub2:'',dhvLabel2:'Name ohne ID'},
      {dhvClub2:'54321'},{dhvClub6:'7'},{dhvLabel1:'x'.repeat(49)},
      {webAccess:{salt:'bad',hash:'b'.repeat(64)}},
      {webAccess:{salt:'a'.repeat(32),hash:'0'.repeat(64)}},
      {webAccess:{salt:'a'.repeat(32),hash:'b'.repeat(63)+'g'}},
      {webAccess:{salt:'a'.repeat(32),hash:'b'.repeat(64),password:'x'}},
      {webAccess:null},{webAccess:'a'.repeat(96)},
      {sitesUserDb:{}},{sitesUserDb:[null]},
      {sitesUserDb:[{id:0,name:'x',lat:0,lon:0,kind:1,dirs:1}]},
      {sitesUserDb:[{id:7,name:'',lat:0,lon:0,kind:1,dirs:1}]},
      {sitesUserDb:[{id:7,name:'\u00fc'.repeat(32),lat:0,lon:0,kind:1,dirs:1}]},
      {sitesUserDb:[{id:7,name:'x',lat:95,lon:0,kind:1,dirs:1}]},
      {sitesUserDb:[{id:7,name:'x',lat:0,lon:200,kind:1,dirs:1}]},
      {sitesUserDb:[{id:7,name:'x',lat:0,lon:0,kind:2,dirs:1}]},
      {sitesUserDb:[{id:7,name:'x',lat:0,lon:0,kind:1,dirs:70000}]},
      {sitesUserDb:[{id:7,name:'x',lat:0,lon:0,kind:1,dirs:1},
                    {id:7,name:'y',lat:0,lon:0,kind:1,dirs:1}]},
      {sitesUserDb:[{del:true}]},
      {sitesUserDb:[{id:0,del:true}]},
      {sitesUserDb:Array.from({length:201},(_,i)=>({id:i+1,name:'x',lat:0,lon:0,kind:1,dirs:1}))}]) {
    await assert.rejects(restoreBackup(invalid));
    assert.equal(savedGroups.length,before,'validate all groups before any write');
  }
  rejectCommand='save_display';
  await assert.rejects(restoreBackup(backup),/NVS write failed/);
  assert.equal(savedGroups.at(-1),'save_settings'); // no ntfy/WLAN after a failure
  rejectCommand='';
  corruptReadback=true;
  await assert.rejects(restoreBackup({displayClock:true}),/Ruecklesen/);
  corruptReadback=false;
  corruptList=true;
  await assert.rejects(restoreBackup({sitesChecked:[7]}),/sitesChecked/);
  corruptList=false;
  corruptDb=true;
  await assert.rejects(restoreBackup({sitesUserDb:backup.sitesUserDb}),/Gelände-Datenbank/);
  corruptDb=false;
  for (const group of ['settings','wifi','display','sites','ntfy','dhv']) {
    dirtyGroup=group;
    let ran=false;
    await runBackup(async () => { ran=true; });
    assert.equal(ran,false,group);
    assert($('importStatus').textContent.includes('Änderungen'));
  }
  dirtyGroup='';
  // The file dialog: the prompt names the password change, and after a
  // failure the forms are reloaded from the station instead of staying stale.
  const pick = data => handlers['importFile:change'](
    {target:{files:[{size:100,text:async () => JSON.stringify(data)}]}});
  await pick({displayClock:true,webAccess:{salt:'0'.repeat(32),hash:'0'.repeat(64)}});
  assert(confirmText.includes('ENTFERNT'));
  assert($('importStatus').textContent.includes('zurueckgelesen'));
  assert.equal(auth.required,false);
  rejectCommand='save_display';
  const beforeFailure=sent.length;
  await pick({displayClock:false});
  rejectCommand='';
  assert(!confirmText.includes('Zugriffspasswort'));
  assert($('importStatus').textContent.includes('NVS write failed'));
  assert(sent.slice(beforeFailure).some(r => r.cmd === 'config' && r.requestId === undefined));
  assert.equal($('exportBtn').disabled,false);
  $('siteEditor').hidden=false;
  let ran=false;
  await runBackup(async () => { ran=true; });
  assert.equal(ran,false);
  $('siteEditor').hidden=true;
  locked=true;
  const requests=sent.length;
  await handlers['exportBtn:click']();
  assert.equal(prompts,1);
  await assert.rejects(restoreBackup(backup),/entsperren/);
  assert.equal(sent.length,requests);
  locked=false;
  connected=false;
  await assert.rejects(restoreBackup(backup),/Verbinden/);
  connected=true;
  wifiDisconnect=true;
  await assert.rejects(restoreBackup({sta_ssid:'Other-test'}),/bestaetigt/);
  assert(!$('importStatus').textContent.includes('Alle enthaltenen Einstellungen'));
}
// The adopted session arms its one-hour expiry timer, which must not keep
// the process alive.
main().catch(error => { console.error(error); process.exitCode=1; })
  .finally(() => clearTimeout(authTimer));
'''
        subprocess.run(["node", "-e", script.replace("SOURCE", functions)], check=True, timeout=120)

    def test_nvs_commit_result_and_reload(self):
        source = (ROOT / "components/bdgs/core/bd_state.cpp").read_text()
        save = source[source.index("bool save_preferences()"):source.index("// Any channel")]
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            test = directory / "persist.cpp"
            test.write_text(r'''
#include <cassert>
#include <cstring>
#include <cstddef>
struct Settings {
  bool autoUpdate=false,batteryPowered=false,solarPowered=false,sleepScheduleEnabled=false;
  int userSetting=0;
} settings;
bool failOpen=false,failWrite=false;
int writes=0,removals=0;
struct Preferences {
  Settings disk;
  bool begin(const char*,bool) { return !failOpen; }
  size_t putBytes(const char*,const void* input,size_t size) {
    ++writes;
    if(failWrite) return 0;
    memcpy(&disk,input,size); return size;
  }
  bool isKey(const char*) { return true; }
  void remove(const char*) { ++removals; }
  void end() {}
} preferences;
void settings_lock() {}
void settings_unlock() {}
#define ESP_LOGE(...) ((void)0)
''' + save + r'''
int main() {
  settings.userSetting=123;
  assert(save_preferences());
  settings=Settings();
  memcpy(&settings,&preferences.disk,sizeof(settings)); // reboot reload
  assert(settings.userSetting==123);
  const int count=writes,removed=removals;
  failOpen=true;
  assert(!save_preferences() && writes==count && removals==removed);
  failOpen=false;failWrite=true;
  assert(!save_preferences() && removals==removed);
}''')
            binary = directory / "persist"
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(test), "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)

    def test_password_verifier_backup_and_restore(self):
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            for name, text in AUTH_STUBS.items():
                (directory / name).parent.mkdir(parents=True, exist_ok=True)
                (directory / name).write_text(text)
            (directory / "auth_test.cpp").write_text(AUTH_TEST)
            binary = directory / "auth_test"
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-UNDEBUG",
                            "-I", str(directory), "-I", str(ROOT / "components/bdgs/include"),
                            "-I", str(JSON), str(directory / "auth_test.cpp"),
                            str(ROOT / "components/bdgs/core/bd_auth.cpp"), "-o", str(binary)],
                           check=True)
            subprocess.run([str(binary)], check=True, timeout=60)
