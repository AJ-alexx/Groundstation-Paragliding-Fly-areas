# Web API (protocol 2)

UI and firmware may change this freely, they ship together. The station says
which protocol it speaks; a page with another one reloads itself.

## Rules for adding to it

- **State goes into the snapshot, changes go over the websocket.** A list that
  can grow does not belong into a websocket frame.
- **No frame over 8 KiB.** The XIAO display/widget configuration needs more
  than upstream's 3 KiB. Bigger frames are dropped and counted (`ws.oversize`).
- **No big allocations in the web path.** A failed `String` allocation aborts the
  station. Stream through `BdJsonOut`, entry by entry.

## GET /api/snapshot

One JSON document, streamed. Works with `curl`.

| Query | Meaning | Default |
|---|---|---|
| `parts` | comma separated: `weather,tracking,hwinfo,ota,console,repeat,stats` | all |
| `min` | how old `weather` and `tracking` entries may be, minutes | 120 |

```json
{"proto":2,"ts":1793475540,
 "weather":[{...}],"tracking":[{...}],"hwinfo":[{...}],
 "ota_history":[{"id":"BD793C","entries":[...]}],
 "console":[{"ts":1793475540,"msg":"..."}],
 "repeat":{"sources":[...],"events":[...]},
 "stats":{"slot":900,"end":0,"rx":[...],"bat":{...}},
 "complete":true}
```

Only a document that ends with `"complete":true` is whole. `503` means the
station is low on memory, try again after `Retry-After`.

`hwinfo` holds the last five packets per station, oldest first. `repeat.events`
holds the last 120 packets, oldest first; an event with a known `seq` and `ts`
updates that packet. Their fields are described in `radio/bd_repeat.cpp`.

## WebSocket /ws

Requests are `{"cmd":...}`:

| Command | Answer |
|---|---|
| `info` | `{"type":"info",...}` |
| `status` | `{"type":"status",...}`, built when it goes out |
| `config` | `{"type":"config",...}`, then `{"update_channels":[...]}` |
| `save_settings`, `save_wifi`, `wifi_scan`, `check_update`, `reboot` | `{"msg":...}` |
| `set_ota_verbose`, `set_flarm_verbose`, `set_adsl_verbose` | the new value |
| `repeat_reset` | `{"repeat_reset":true}` to every client |
| `save_ntfy` | `{"type":"ntfy_config","msg":...,"ntfyEnabled":...,"ntfyServer":...,"ntfyTopic":...,"ntfyTokenSet":...,"ntfyToken":...,"ntfyStatus":...}` or `{"error":...}` |

### Clock display page

`save_display` accepts `displayClock` (boolean) to enable the analog/digital
clock page in automatic and manual navigation. `config` and `display_config`
include the saved flag. Missing flags in older direct API requests mean `false`;
non-boolean values are rejected. The flag is saved in display NVS v7;
v1-v6 settings migrate with the clock disabled and all existing fields retained.

### Launch-site display filter

`config` and `sites_config` include `sitesShowSlope` and `sitesShowTowing`.
`save_sites` accepts these booleans independently; omitted fields retain their
stored values. Both default to true for existing and new installations. They
filter forecast suggestions on all display days without changing the saved
site selections or favorites. Both false shows no suggestions.

The additional wind-rose page uses selected slope sites independently of these
forecast filters. Towing sites never appear there.
Each watched site keeps its last successfully fetched local forecast until a
newer one was fetched successfully; a failed, empty or invalid fetch never
removes it. Rows from a local forecast older than three hours carry `*`
directly after the site name ("forecast not current") and are still assessed
with the normal wind and direction limits. Only a site without any usable
local forecast uses a fresh station forecast instead, marked with a tiny `S`
after the name; stale or future-dated station forecasts are never used as a
fallback. Site forecasts are held in RAM only and are fetched again after a
restart. `sitesStatus` reports how many local forecasts are loaded, how many
are not current and for how many the latest fetch returned nothing. On the
wind-rose page favorites are labelled `Fav` instead of `*`.

Paged `sites_user` replies include `sitesUserRevision`; backup export rejects
changes between pages instead of writing a mixed database. The exported
`sitesUserDb` includes edited base records, custom sites and deletion tombstones.
Live records also include `elevation` in whole metres above sea level, or `null`
when unknown; imports without this field remain compatible and use the database value.
Import stages the complete overlay before committing it to NVS. The browser
then reads all records back and compares IDs, names, coordinates, elevations,
directions, types and deletions before confirming success. The JSON import limit is 256 KiB;
WebSocket slices stay below 8 KiB.

Page groups (reception, weather stations, weather report, launch sites,
compass with the launch-site wind rose and the list of watched sites, DHV-XC)
have two independent states:

- **Switched on or off** in the display settings: `displayGroupReception`,
  `displayGroupStations`, `displayGroupWeather`, `displayGroupSites`,
  `displayGroupCompass` and `displayGroupDhv` (booleans in `save_display`,
  the `config` response and the settings backup). A group switched off has
  neither its image page nor its content pages; a switched-off reception
  group stays hidden while something is received. The mask is stored as one
  byte under the NVS key `enabled` in the `flat_display` namespace. A device
  whose display settings were stored before this key existed starts with all
  groups off; a new or reset device starts with all groups on. A
  `save_display` request or backup without these fields keeps the stored
  switches. With all groups and the clock switched off the panel shows one
  plain drawn cloud.
- **Opened or closed** with a button press of 3 s up to 10 s on the group's
  image page; of a closed group only the image remains. The closed groups
  are stored under the NVS key `groups`; they are not part of `save_display`,
  the status responses or the settings backup.

A press of 10 s shows the station overview, which is part of no rotation.

The former fields `displaySitesRose`, `displaySitesIntro`, `displayDhvIntro`
and `showAdvertising` no longer exist. The firmware ignores them in requests
and the web UI drops them from older backups. The advertising picture has
been removed.

`sitesConsiderRain` (boolean in `save_sites`, the `config` response and the
settings backup; NVS key `rain` in `flat_sites`, absent = off): with it an
hour is flyable only if the wind check passes and the site's own weather
code for that hour is none of the WMO precipitation codes 51-67, 71-77,
80-86 or 95-99. An hour without a delivered weather code is judged by the
wind alone. A request without the field keeps the stored choice.

`save_sites` and the settings backup carry `sitesDiagrams`: the IDs of the
watched sites whose height-wind diagram page is switched on (subset of
`sitesChecked` and `sitesFavorites`, stored as NVS blob `diagrams` in
`flat_sites`). Absent in a request, the stored switches are kept; absent in
NVS (every device before this switch), no diagram is switched on. A diagram
page additionally needs at least two flyable hours today.

### ntfy display messages

`save_ntfy` is protected like `save_display`. Required fields:
`ntfyEnabled` (boolean), `ntfyFavoritesEnabled` (boolean, defaults to true for
older clients and stored configurations), `ntfyServer` (HTTPS URL, at most 192 bytes, no
trailing slash), `ntfyTopic` (1-64 ASCII letters/digits/`_`/`-` when enabled),
`ntfyToken` (0-160 printable ASCII bytes without spaces), and
`ntfyClearToken` (boolean). Empty token preserves the stored secret unless
clear is true; a nonempty new token takes precedence over clear.

The regular `config` reply includes these settings, `ntfyTokenSet` and
`ntfyStatus`; `ntfyToken` is omitted unless the session is authorized.
The periodic `status` reply includes `ntfyStatus`, not credentials.
Successful saves persist configuration separately in NVS and cancel the
active display message. Configuration backup includes the token only while
the browser session is unlocked.

Incoming ntfy message bodies use `HOURS.wechsel.TEXT` or `HOURS.dauer.TEXT`,
with decimal comma for fractional hours. `Stopp` cancels, `Hilfe` replies
with help without changing the active message. Alternation is 15 seconds
per view. Text is limited to 1000 UTF-8 bytes and 32 wrapped lines.
Active messages are RAM-only. Reconnects use the last message-ID cursor;
initial activation ignores the historical cache. Delayed text commands retain
only their remaining lifetime. Replies are posted to the same topic with
tag `breezegs-reply`, and messages with that tag are never interpreted.

### Write protection

With a password set (`core/bd_auth.cpp`), every command that changes something
needs `"auth":"<token>"` of a session: `save_settings`, `save_wifi`,
`wifi_scan`, `check_update`, `reboot`, `repeat_reset`, `set_*_verbose`,
`set_password`, `save_display`, `save_ntfy`, `save_dhv`. Without it the answer is `{"error":...,"locked":true}`. `config`
leaves out `sta_password`, `ap_password` and `ntfyToken` and says `"authRequired":true`.
Reading stays open. Without a password everything is open as before.

| Command | Answer |
|---|---|
| `login` `{"password":...}` | `{"auth":{"token":...,"expiresIn":3600}}`; after 5 wrong ones logins pause for 60 s |
| `auth_check` | `{"auth":{"required":...,"valid":...,"expiresIn":...}}` |
| `auth_button` | `{"authButton":120}`; a press of the station's button within that time sends the session: `{"auth":{"token":...,"via":"button"}}` |
| `logout` | `{"auth":{"valid":false}}` |
| `set_password` `{"password":...}` | empty removes it; ends all other sessions |
| `backup_auth` `{"requestId":...}` | with a session (or no password): `{"type":"backup_auth","salt":<32 hex>,"hash":<64 hex>}`, all zero without a password; otherwise `{"error":...}` |
| `save_backup_auth` `{"salt":...,"hash":...,"requestId":...}` | protected like `set_password`; restores the verifier of a settings backup. `save_result` with `required`, `unchanged` and, for a different password, `token`/`expiresIn` of the only remaining session. All-zero removes the password. Malformed values or a failed NVS write answer `ok:false` and change nothing |

A session lasts one hour from its start and survives a software restart of the
station (RTC memory), not a power cycle. `POST /update` and `POST /reboot` take the
token as `X-Auth`, or the password as `X-Password` (URL-encoded), which is what
the recovery page sends. The password travels unencrypted; the station keeps a
salted, iterated SHA-256 of it.

Sent without being asked:

| Message | When |
|---|---|
| `{"hello":{"proto":2,"fw":"0.8.0"}}` | on connecting |
| `{"resync":true}` | frames for this client were lost: fetch the snapshot |
| `{"weather":[{...}]}`, `{"tracking":[{...}]}`, `{"hwinfo":[{...}]}` | a packet came in |
| `{"repeat":{"event":{...},"source":{...}}}` | a packet was classified |
| `{"ota_progress":{...}}`, `{"ota_history":[...]}` | sensor update running |
| `{"webconsole":...,"ts":...}`, `{"aprsconsole":...}` | a log line |
| `{"wifi_scan":[...]}`, `{"wifi_scan_error":...}`, `{"update_channels":[...]}`, `{"msg":...}`, `{"error":...}` | as they happen |

A client connects to `/ws` first and fetches the snapshot after that, so nothing
falls between the two. Live frames that arrive during the fetch are applied after
it.

## How frames travel

`web/bd_ws_out.cpp` keeps two fixed rings, 16 KiB for replies and 16 KiB for live
data, with one read position per client. When a ring is full the oldest frame
goes, and a client that had not received it gets `{"resync":true}`.

`status` reports `heap`, `heapMin`, `heapBlock` (free, lowest and largest free
block over all heaps, which includes PSRAM on this board), `memory.internal`
and `memory.psram` (each `free`, `min_free`, `largest`, `total` in bytes for
internal RAM and PSRAM separately; `memory.psram.total` is 0 when no PSRAM
was found and the web UI then shows "not available") and
`ws.clients`, `ws.dropped`, `ws.resyncs`, `ws.oversize`, `ws.jobsLost`. Below 16 KB free heap
live packets are dropped and counted.

`tools/stress_web.py` loads a real station with several clients, one of which
stops reading, and fails if anything goes missing or the station restarts.

## XIAO / e-paper extension

The original protocol and authentication remain unchanged. `config` additionally
returns `displayEnabled`, `displayTitle`, `displayFanet`, `displayFlarm`, `displayAdsl`,
`displayBackground` (`"white"`, `"black"` or `"alternating"`) and `forecastView` (integer 0-2),
`displayParagliders`, `displayAircraft`, `displayPedestrians`, `displayOtherTargets`,
`displayFavoritesOnly`, `displayRadarWeather`, `displayFavorite1` through `displayFavorite15` and
`displayLabel1` through `displayLabel15`, `displayOgn1` through `displayOgn15`
(boolean, default false) and `displayOgnId1` through `displayOgnId15` (exact
uppercase callsign matching `(FNT|FLR|ICA|OGN)[0-9A-F]{6}`, or empty when disabled).
`status` additionally returns `displayStatus`, `forecastStatus` and `ognStatus`;
status updates never overwrite form inputs.

`save_display` is a protected command and requires all display, widget and 15 favorite
fields for the current web client,
with the same `auth` session token as other writes. Favorites allow 48 UTF-8 bytes,
labels and title 32 bytes. All switches must be JSON booleans. A successful response has `type: "display_config"` and contains
the persisted display settings; failures have `error` and do not change NVS.
Display settings are included in configuration export/import.
An enabled OGN entry requires both a favorite match and its exact callsign.
For older API clients, omitting both OGN fields for an index defaults it to
disabled; supplying only one or invalid types/identities fails the entire save.
The web importer merges missing fields from the freshly read device
configuration; backups that omit OGN fields do not disable existing entries.

OGN uses a separate read-only filtered APRS connection, independently of uplink.
Only positions less than 180 seconds old by their UTC measurement timestamp
are visible. Local reception suppresses remote fallback before display filters.
Missing altitude stays missing; `/A=` feet above the geoid are converted to
metres MSL. No speed/climb-based airborne inference is made. Explicit FANET
ground status/static-object reports can show ground; otherwise status is unknown.
No-tracking/stealth clears cached positions; expired/offline favorites have no
placeholder row or page. OGN never writes into local radio stores or uplink.
Radar's lower-right OGN groups of three and any configured widget share the
selected page interval; without local targets OGN is an extra idle page only
when fresh fallback entries exist.

Source switches apply before cross-protocol identity merging; type and favorites-only
filters apply afterward. All switches can be combined, including selecting no sources
or no target types. Filters affect only the e-paper radar/list, not reception,
forwarding or the original web tables. `displayRadarWeather` only controls the radar's
selected Internet widget, not standalone widget/forecast pages.
Identical 24-bit addresses merge automatically across protocols. A favorite may map
different addresses with `FANET:ABC123,FLARM:DEF456,ADSL:123456` (one address per protocol).
The latest selected source supplies position/state; names, known aircraft type and
source labels are combined. No location/name heuristics are used for identity.

### Internet weather widgets

Display NVS version 9 adds nine favorite/OGN slots while preserving version 8.
Version 8 preserved version 1/2 favorites and filters, version 3
widget settings, and version 4/5 background/page preferences. OGN starts
disabled on migration. Versions 1-3 default to white background and three
weather symbols per day. This describes NVS migration, not web backup import.
Imports preserve current values for absent fields.
The protected save/config/export protocol adds:

| Field | Type / values |
|---|---|
| `widgetRadar` | Integer 0 (none) or 1-12, referring to a configured slot |
| `widgetInterval` | Integer 10-120 seconds, in steps of 10 |
| `widgetGrid` | Boolean: four widgets per page instead of one |
| `widgetForecast` | Boolean: include weather forecast in idle rotation |
| `displayClouds` | Boolean: include the cloud-layers page independently |
| `displayGroupReception`, `displayGroupStations`, `displayGroupWeather`, `displayGroupSites`, `displayGroupCompass`, `displayGroupDhv` | Boolean each: page group switched on; off hides its image and its pages |
| `displayBackground` | String: `white` (default), `black` or `alternating`; applies to all e-paper pages, including ntfy. Alternating starts white and defers page-triggered color changes until the next regular full refresh (at least 180 seconds apart). Intermediate updates use partial refresh. Manual fixed-color changes can force an immediate full refresh. |
| `forecastView` | Integer 0 (one daily symbol with wind), 1 (both views in rotation), 2 (morning/midday/evening symbols, default) |
| `widgetId1` ... `widgetId12` | String: empty, positive 32-bit numeric ID, or ID prefixed with `w` |
| `widgetStyle1` ... `widgetStyle12` | Integer 0 (timeline), 1 (timeline and rose), 2 (current wind only), 3 (rose without timeline) |
| `widgetMinutes1` ... `widgetMinutes12` | Integer 30-360, in steps of 30 |
| `widgetUnit1` ... `widgetUnit12` | Integer 0 (km/h), 1 (kt), 2 (m/s) |
| `widgetTimezone1` ... `widgetTimezone12` | IANA name, at most 40 ASCII bytes, default `Europe/Berlin` |
| `widgetPage1` ... `widgetPage12` | Deprecated, optional boolean: accepted but ignored; config returns true for old clients |

All slots with a station ID automatically participate in idle rotation and
download scheduling, independently of `widgetRadar` / `displayRadarWeather`.
Legacy NVS page flags and old backup values no longer suppress configured
stations. The per-widget page checkbox is removed from the web client.
The retained NVS byte preserves the existing settings layout.

Old stored display settings migrate the previous forecast switch to the cloud
switch so existing page visibility is preserved. Omitted new fields in a
`save_display` request retain the stored choices; backups include both fields.
Thermal and visibility pages have been removed. The cloud page displays today
before 12:00 local time and tomorrow from 12:00; it does not cycle forecast days.
Layer labels are low, middle and high, without displayed or stored heights.
The shading represents cloud cover, not measured cloud heights or cloud bases.
`forecastStatus` reports complete cloud periods (of 18), as well as fetch/stale errors.

Configuration responses normalize IDs to digits. Each slot is independent, including
different views of one station. Widget pages rotate only when no filtered pilots
are displayed. The chosen radar widget reduces the list to four visible rows;
when favorites fill those rows, the complete priority-ordered list pages.
Received FANET weather is no longer copied to the e-paper snapshot. Original
web weather tables, forwarding and sensor functions remain unchanged.

All SVG requests use the fixed HTTPS origin `breezedude.de`, German labels and a
light theme. Text is rendered as solid-black lettering independently of
halftoned fills, with black widget borders and bar outlines.
Styles 2/3 hide the timeline locally while retaining current values and,
for style 3, the original rose. Period statistics still use `widgetMinutes`.
The original HTTPS URL requests `timeline` for styles 0/2 and `rose` for 1/3;
no unsupported remote parameter is invented. No
browser-side script, foreign image or arbitrary URL can be configured.
Server responses are limited to 256 KiB, 4096 XML tags and nesting depth 64.
Refresh is at most once per minute per used slot; failures retry after five minutes.
Errors and cache age remain visible. WebSocket frames support up to 8192 bytes
for the enlarged authenticated configuration.

Ground-station self-update is disabled on this board. `POST /update` always
returns HTTP 403; the original update manifest is not fetched. Sensor OTA remains
available. `save_settings` rejects original auto-update and unsupported
battery-measurement/scheduled-battery-sleep options instead of applying them.
The firmware uses native USB serial, never UART0 RX on display BUSY GPIO44.

On the e-paper display, targets expire after three minutes without a new
position, including favorites. Their flight trails contain only received
positions from the last three minutes; gaps in that window are joined, while
older points are removed. Original web-table retention is unchanged.

## Zugeordnete Sicherungsbestaetigungen

`config` akzeptiert optional eine positive 32-Bit-`requestId` und gibt sie
unveraendert in seiner `type: "config"`-Antwort zurueck. Geheimnisse bleiben
weiterhin an die vorhandene Entsperrung gebunden.

`save_settings`, `save_display`, `save_dhv`, `save_ntfy` und `save_wifi` senden bei
mitgegebener `requestId` zusaetzlich zur bisherigen Antwort:

```json
{"type":"save_result","cmd":"save_display","requestId":42,"ok":true}
```

`ok: true` erst nach erfolgreichem NVS-Commit. Bei Fehlern `ok: false` und
`error`, einschliesslich gesperrtem Zugriff. System/WLAN melden fehlgeschlagene
NVS-Schreibvorgaenge jetzt auch an alte Clients als Fehler statt Erfolg.
Die WLAN-Bestaetigung wird vor dem angeforderten Netzwerkneustart verschickt;
ihre Zustellung und die anschliessende Ruecklesung koennen trotzdem durch
einen Verbindungswechsel scheitern.

Der Browser exportiert ein flaches JSON mit `_backupVersion: 1` und allen
konfigurierbaren Feldern der fuenf Gruppen und DHV-XC, inkl.
WLAN-Passwoertern und ntfy-Token. Nur entsperrt und aus einer frisch angeforderten vollstaendigen
Konfiguration, nicht aus alten UI-Daten. Keine Passworthashes, Sitzungen,
automatischen Portal-/Geraeteidentitaeten oder Laufzeitcaches.
Die bisherigen flachen Sicherungen ohne Versionsfeld bleiben importierbar.
Fehlende Felder bleiben erhalten, veraltete boolesche `widgetPage1..12` werden
akzeptiert/ignoriert, andere unbekannte oder ungueltige Felder abgelehnt.
Alle Gruppen vor dem ersten Schreiben pruefen, dann einzeln bestaetigt
speichern, WLAN zuletzt und anschliessend Konfiguration vergleichen.
Kein atomarer Gesamtimport und kein Erfolg ohne bestaetigte Ruecklesung.

## DHV-XC-Vereine

`config` enthaelt zusaetzlich `dhvClub1..5` (Vereins-ID als Text, leer = kein
Verein), `dhvLabel1..2` (eigener Anzeigename) und `dhvStatus1..2`. Kann der
DHV-XC-Dienst der Station nicht starten (kein PSRAM/NVS), fehlen `dhvClub*`
und `dhvLabel*`; der Export bricht dann ab, statt „keine Vereine“ zu sichern.

`save_dhv` ist geschuetzt wie `save_display` und verlangt alle vier Felder
als Zeichenketten; ein Verein allein ist vollstaendig, der zweite bleibt leer:

```json
{"cmd":"save_dhv","dhvClub1":"123","dhvLabel1":"Mein Verein",
 "dhvClub2":"","dhvLabel2":""}
```

- `dhvClub*`: leer oder eine ganze Zahl ohne fuehrende Null, hoechstens neun
  Ziffern, optional mit Minuszeichen. Sie wird unveraendert als `clubid`
  gesendet, wie das Attribut `club` der offiziellen DHV-Komponente. Keine
  Namen, keine weiteren URL-Parameter.
- `dhvLabel*`: hoechstens 48 UTF-8-Bytes, keine Steuerzeichen, keine
  Leerzeichen am Rand, nur zusammen mit einer ID. Reine Beschriftung.
- Dieselbe ID darf nicht zweimal vorkommen.

Antwort nach dem NVS-Commit: `{"type":"dhv_config","msg":...}` mit den vier
Feldern und `dhvStatus1..2`, sonst `{"error":...}`; mit `requestId` zusaetzlich
`save_result`. Bei einer geaenderten ID verwirft die Station sofort die
Flugliste des bisherigen Vereins.

`dhv_status` (lesend, ohne Sitzung) liefert
`{"type":"dhv_status","dhvStatus1":...,"dhvStatus2":...}`.
Der Status nennt den von DHV-XC gelieferten Vereinsnamen, Flugtag, Anzahl,
Stand und den letzten Fehler. Ein Fehler mit HTTP-Status lautet
`DHV-XC HTTP <Status>: <Bedeutung>`; ohne Status (keine Verbindung, keine
Antwort) nennt er den Schritt und die Codes der Uebertragungsschicht, z. B.
`DHV-XC: Verbindung endet ohne Antwort (esp 0x8008, tls -0x0000, cert 0x0,
errno 0)`. Der Status steht bewusst nicht im zyklischen
`status`-Frame, dessen Groesse begrenzt ist. Fluglisten werden ueber die
Web-API nicht ausgegeben. Quelle und weitere Funktionsdetails:
[dhv-xc.md](dhv-xc.md).
