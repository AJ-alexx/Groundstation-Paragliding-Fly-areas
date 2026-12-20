# Groundstation Paragliding Fly areas

> Diese Groundstation basiert auf **BreezedudeGS von Breezedude**. Dieses
> Repository veröffentlicht den daraus abgeleiteten Stand `testneobeta3`
> für die unten genannte Hardware.

## Beispielseiten auf dem E-Paper-Display

Die Beispielbilder zeigen verschiedene Seiten auf dem 800 × 480 Pixel grossen
E-Paper-Display. Die dargestellten Werte und Piloten sind Beispieldaten, keine
Livewerte oder Flugwetterberatung.

<table>
<tr>
<td><strong>Heute Fluggelände</strong><br><img src="docs/images/empfang-heute.png" alt="Heute-Fluggelände-Seite auf dem E-Paper-Display" width="400"></td>
<td><strong>Vorausschau Fluggelände</strong><br><img src="docs/images/fluggelaende-vorausschau.png" alt="Fluggelände-Vorausschau auf dem E-Paper-Display" width="400"></td>
</tr>
<tr>
<td><strong>Winddiagramm am Gelände</strong><br><img src="docs/images/fluggelaende-stunden.png" alt="Winddiagramm für ein Fluggelände auf dem E-Paper-Display" width="400"></td>
<td><strong>Kompass: Gelände nach Entfernung</strong><br><img src="docs/images/kompass-gelaendeliste.png" alt="Kompass-Fluggebiete mit Gelände nach Entfernung auf dem E-Paper-Display" width="400"></td>
</tr>
<tr>
<td><strong>Radar und Piloten</strong><br><img src="docs/images/bedienung-radar.png" alt="Radar-Seite mit Piloten und Wetter-Widget auf dem E-Paper-Display" width="400"></td>
<td><strong>Wetterbericht</strong><br><img src="docs/images/bedienung-wetterbericht.png" alt="Wetterbericht auf dem E-Paper-Display" width="400"></td>
</tr>
<tr>
<td><strong>DHV-XC-Flüge</strong><br><img src="docs/images/bedienung-dhv-xc.png" alt="DHV-XC-Flugübersicht auf dem E-Paper-Display" width="400"></td>
<td><strong>Wetter-Widget</strong><br><img src="docs/images/bedienung-widget.png" alt="Wetter-Widget auf dem E-Paper-Display" width="400"></td>
</tr>
<tr>
<td><strong>Uhr</strong><br><img src="docs/images/bedienung-uhr.png" alt="Uhrseite auf dem E-Paper-Display" width="400"></td>
<td><strong>ntfy-Nachricht</strong><br><img src="docs/images/bedienung-ntfy.png" alt="ntfy-Nachricht auf dem E-Paper-Display" width="400"></td>
</tr>
<tr>
<td><strong>Stationsübersicht</strong><br><img src="docs/images/stationsuebersicht.png" alt="Technische Stationsübersicht auf dem E-Paper-Display" width="400"></td>
<td></td>
</tr>
</table>

**Bedienung und Einstellungen:** [Benutzeranleitung mit Beispielbildern](docs/benutzeranleitung.md).
Auch als [PDF zum Herunterladen](docs/benutzeranleitung.pdf) verfuegbar.
Die PDF zeigt noch neobeta; die neue OGN-Karte ist in der Markdown-Anleitung beschrieben.
Sie erklaert ausschliesslich das WLAN-Menue und die Displayanzeigen,
ohne Anschlussplaene oder Programmierhinweise.

Die folgenden Abschnitte dokumentieren Aufbau, Installation und Entwicklung.

FANET-/FLARM-/ADS-L-Bodenstation fuer **Seeed XIAO ESP32S3 mit Wio-SX1262-Kit**
und **Waveshare 7.5inch e-Paper HAT V2**, schwarz/weiss, 800 x 480 Pixel
(RPI-EINK75, EAN 5904422338558).

Der hier eigenständig veröffentlichte Quellstand ist die native
ESP-IDF-Firmware **0.7.5-flat.42-testneobeta3** aus dem Testzweig
`testneobeta3`. Er setzt auf
**testneobeta** `1b60387` (flat.19-testneobeta) auf, zuvor
**neobeta** `ef0e7af` (flat.18-neobeta).
Diese basiert direkt auf dem
gesicherten Stand **flat.12** (`ffa757d55b51ba0d9981e29f88d1a6f51cdd8c87`)
und **BreezedudeGS V0.7.5**
(`f77df242e3c498f6623de4eb54af2fa484f45d65`). Dessen Weboberflaeche,
Passwortschutz, Netzwerkfunktionen, Funkprotokolle, Statistiken, Repeater und
Sensor-OTA-Gateway bleiben erhalten. Hinzu kommen Displayeinstellungen und
Wettervorhersage und Wolkenverteilung.
**Die urspruenglichen Bodenstations-Firmwareupdates sind
gesperrt**, damit keine Heltec-Firmware das XIAO ueberschreibt.

**Status: Beta, nur teilweise am Board bestaetigt.** Der Nutzer hat den
Vorgaenger testneobeta auf seiner Hardware als funktionierend bestaetigt und
mit flat.22 gemeldet, dass der DHV-XC-Abruf mit der richtigen Vereins-ID
Fluege anzeigt. Das Seitenlayout von flat.23, das Werbebild von flat.24,
die schnellere OGN-Karte, die OGN-Dashboardkarte und der verschobene
Werbeschalter von flat.25, das Karten-Vorladen und das 525-ms-Klickfenster
von flat.26 sowie die Fluggelaende-Datenbank, die Seite
**Windprognose & Fluggelände** und das Startbild von flat.27 und der
Gelaende-Editor samt neuem Seitenlayout und vollstaendiger
Konfigurationssicherung von flat.28 sowie die einzige feste
Dreitagesseite, die neuen Startbilder und das direkt erreichbare
Gelaende-Loeschen von flat.29
sind am Board noch nicht gesehen; Heap und Dauerbetrieb sind nicht gemessen.
Die Hardware ist nicht mit dieser Buildumgebung verbunden.
Dieses eigenständige Repository enthält den Code des Teststands
`testneobeta3`.
Software-Build und Tests ersetzen keinen Versuch am eigenen Board.
Verdrahtung, Displayrevision, Funkempfang und Stromversorgung muessen am
angeschlossenen Geraet kontrolliert werden. Kein Kollisionswarner und keine
Flugwetterberatung.

## flat.42, Nachtrag 6: Wind in Startplatzhöhe, Zeichen `*` / `**`, blasse letzte Werte

Einzelheiten in der [Benutzeranleitung](docs/benutzeranleitung.md), Abschnitt
„Wind in Startplatzhoehe – so wird er bestimmt“.

- **Starthöhenwind aus einer Modellzelle.** Je Gelände mit Startplatzhöhe
  zwei Zusatzabfragen (ICON-D2, ICON-EU, je eine, `elevation=nan`): Die
  Antwort nennt die Modell-Geländehöhe der gewählten Gitterzelle und liefert
  deren 10-m-Wind, Böe, Bodendruck und Druckflächen 1000–600 hPa gemeinsam.
  Bezugshöhe des Bodenwinds = Modellhöhe + 10 m. Liegt der Startplatz
  höchstens **±50 m** davon, gilt der Bodenwind direkt; sonst wird nur
  zwischen dem nächsten bekannten Wind darunter und darüber interpoliert
  (Windvektoren). Keine Extrapolation, keine Lücke wird überbrückt, Modelle
  und Zellen werden nie gemischt. Die Böe ist immer die gemeldete Böe
  derselben Quelle.
- **Ersatz mit Zeichen:** `*` = Bodenwind der Ortsprognose des Geländes,
  `**` = Wind, Richtung und Böe des Wetterberichts am Stationsort für dieselbe
  Stunde (nur bei höchstens drei Stunden altem Wetterbericht). Beide werden
  nach den Grenzwerten bewertet und tragen ihr Zeichen in Tabelle, Diagramm
  und ntfy. Kein Wert und kein passender Ersatz = `?` „nicht verfügbar“,
  getrennt von `-` „außerhalb der Grenzwerte“.
- **Letzte Werte bleiben stehen:** Älter als drei Stunden werden sie auf dem
  Display blass gezeichnet (feines Punktmuster im Wert, nicht im
  Hintergrund), in ntfy mit `?` gekennzeichnet. Der frühere Stern hinter dem
  Geländenamen für „ältere Prognose“ entfällt.
- **Abrufe:** drei statt einem je Gelände, jeder einzeln mit dem bestehenden
  20-Sekunden-Abstand bei Funkempfang, derselben Pause nach HTTP 429 und
  demselben Vorrang von Update und RAM-Schutz. Erst alle Ortsprognosen, dann
  die Zusatzabfragen.
- **Nicht auf Hardware geprüft.** Modellschätzung, keine Flugfreigabe.

## flat.42 (Teststand): Gruppen, neue Fluggelände-Seiten, Kompass Fluggebiete

Nicht auf Hardware getestet. Einzelheiten zur Bedienung stehen in der
[Benutzeranleitung](docs/benutzeranleitung.md).

- **Sechs Seitengruppen** mit beschriftetem Gruppenbild: Empfang,
  Wetterstationen, Wetterbericht, Fluggelände, Kompass Fluggebiete, DHV-XC.
  Öffnen und Schließen am Taster (drei bis unter zehn Sekunden auf dem
  Gruppenbild); Ein- und Ausschalten je Gruppe im WLAN-Menü unter
  **Display / Gruppenbilder**. Ausgeschaltet = weder Bild noch Seiten; eine
  ausgeschaltete Gruppe Empfang bleibt auch bei Empfang verborgen.
- **Nach einem Update per OTA sind auf einem eingerichteten Gerät zunächst
  alle Gruppen ausgeschaltet** (NVS-Schlüssel `enabled` in `flat_display`
  fehlt). Das Display zeigt dann nur eine gezeichnete Wolke, bis Gruppen
  eingeschaltet werden. Nach einem USB-Komplettflash (NVS gelöscht) sind
  alle Gruppen eingeschaltet.
- **Heute Fluggelände** (09–19 Uhr) und **Vorausschau Fluggelände Teil x/y**
  (morgen/übermorgen 09/12/15/18 Uhr) ersetzen die Dreitagesübersicht: je
  Gelände und Stunde das Wettersymbol der Ortsprognose dieses Geländes, der
  16-Sektoren-Startkreis mit Windpfeil und Wind in Startplatzhöhe/Bodenböe.
  Höchstens sechs Gelände je Seite; leere Seiten entfallen. Der
  Stationsersatz (`**`) wird auf diesen Seiten nicht mehr verwendet.
- **Höhenwind-Diagramm je Gelände** nur mit eigenem Haken (anfangs aus,
  NVS-Blob `diagrams` in `flat_sites`, Teil der Sicherung) und mindestens
  zwei fliegbaren Stunden heute.
- **Kompass Fluggebiete**: Hangstart-Windrose und Liste aller beobachteten
  Gelände nach Entfernung mit Starthöhe, Startsektoren und Entfernung;
  fehlende Angaben stehen als `?`.
- Gruppenbild Fluggelände mit Hinweis **Keine Prognosedaten**, wenn heute
  nichts geprüft werden konnte; Gruppenbild DHV-XC als Landschaft ohne
  Piloten an einem nachweislich flugfreien Tag.
- **Das Werbebild ist entfernt** (Bild, Schalter und Einblendung). Sind alle
  Gruppen und die Uhr ausgeschaltet, zeichnet das Display eine einfache
  Wolke.
- **Programmgröße:** Die neun 800×480-Bilder werden gzip-komprimiert
  eingebunden (`components/bdgs/display/packed_images.inc`, erzeugt mit
  `tools/pack_group_images.py` aus den `*_image.inc`-Dateien) und mit dem
  vorhandenen Karten-Entpacker ins Bild kopiert. Ohne das überschritt der
  Build die 2,5-MB-App-Partition um 16 KB. Partitionstabelle und OTA-Layout
  sind unverändert. Nach dem Ändern eines Bildes `tools/pack_group_images.py`
  ausführen; `tests/test_packed_images.py` prüft die Übereinstimmung.

## flat.42, Nachtrag 5: ntfy – je Gelände eine Nachricht, keine abgeschnittenen Antworten

Nicht auf Hardware und nicht gegen einen echten ntfy-Server getestet.

- **Befund am Gerät (Test-BIN fb4d5fe):** Bei mehreren Geländen endete die
  Antwort auf `Fluggelände heute` mitten in einer Zeile mit zwei
  Ersatzzeichen; spätere Gelände und Hinweise fehlten.
- **Ursache laut ntfy-Quelltext** (github.com/binwiederhier/ntfy, Stand
  0e0540b; nicht am Server gemessen): Der Server nimmt 4096 Bytes je
  Nachricht an, baut für den Push über Firebase aber eine Nachricht, die
  den Text zweimal enthält (Android-Daten und iOS-Kopie) und insgesamt
  höchstens 4000 Bytes haben darf. Ist sie größer, kürzt
  `firebase/message.go TruncateMessage` den Text **byteweise** – auch
  mitten in einem UTF-8-Zeichen. Die Station packte bisher mehrere
  Gelände in Nachrichten bis 3600 Bytes; die Station selbst sendete sie
  vollständig (HTTP 200), gekürzt wurde danach. Die bisherigen Tests
  prüften nur bis zum Request-Body und konnten das nicht zeigen.
  `tests/test_ntfy_wire.py` bildet die Kürzung jetzt nach und zeigt den
  Fehler an der alten Packung.
- **Änderung:** `NTFY_MESSAGE_BYTES` 1100 statt 3600, gezählt als
  `ntfyWireBytes` (Kosten im JSON des Servers: Zeilenumbruch und
  Anführungszeichen 2, `<`, `>`, `&` 6 Bytes). `ntfyMessages()`: jeder
  Berichtsabschnitt ist eine eigene Nachricht „Mitteilung n/m“ –
  Übersicht, je Gelände eine, je Hinweisgrund eine. Ein Abschnitt, der
  allein zu lang ist, wird an Zeilen- bzw. Zeichengrenzen fortgesetzt
  („Teil k/m von: <erste Zeile>“). Jede Geländenachricht nennt Tag,
  Einheiten, Zeitzone und „Modellprognose, keine Flugfreigabe“. `Hilfe`
  und die Favoritenmeldungen nutzen dieselbe Grenze (`ntfyTextParts`,
  `ntfyParts`).
- **Hinweise:** je Grund eine Nachricht mit den Namen (vergangene Stunden,
  ohne Ortsprognose, Tag fehlt, ohne Startrichtungen); ohne Anlass kein
  Hinweis. Gelände einer in den Einstellungen ausgeschalteten Geländeart
  werden weder bewertet noch gezählt noch erwähnt (Nutzerwunsch).
- **Fehleranzeige:** Abbruchnachricht und Statuszeile nennen den
  HTTP-Code bzw. „nicht erreichbar“; 429 wird als Nachrichtenlimit
  benannt. Wiederholungen und Pausen unverändert.
- `sites_report.cpp`: Textbildung ohne feste 320-Byte-Grenze (ein langer
  Name hätte dort abgeschnitten werden können).
- **Grenzen:** Die Schwelle stammt aus dem Quelltext des Servers, nicht
  aus einer Messung; andere Server oder App-Versionen können abweichen.
  Mehr Nachrichten je Befehl stoßen früher an das Nachrichtenlimit
  öffentlicher Server (ntfy.sh-Voreinstellung: 60 auf einmal, dann eine
  je 5 s, Tageslimit).

## flat.42, Nachtrag 4: ntfy-Befehle für Fluggelände und Favoriten

Nicht auf Hardware getestet. Bedienung in der
[Benutzeranleitung](docs/benutzeranleitung.md), Abschnitte „Fluggelände per
ntfy abfragen“ und „Favoriten per ntfy beobachten“.

- **`Fluggelände heute` / `Fluggelände morgen`:** Antwort aus den
  gespeicherten Ortsprognosen der ausgewählten Gelände (`sites_report.cpp`),
  mit derselben Prüfung wie die Display-Seiten (`siteHourCheck`: Wind in
  Startplatzhöhe, Bodenböe, Startsektor, optional Regen/Schnee). Nur
  passende Stunden 09–20 Uhr, je Stunde Wettersymbol und -text,
  16-teilige Windrichtung, Wind und Böe. Kopf mit Datum, Grenzen,
  Zeitzone und dem Hinweis „Modellwerte, keine Flugfreigabe“; je Gelände
  Abrufzeit der Ortsprognose mit Warnung ab 3 h. Fehlender Wettercode
  = „❓ Wetter unbekannt“, nur nach Wind bewertet. Nicht bewertete
  Gelände und Stunden werden benannt (ausgeschaltete Geländearten
  ausgenommen, siehe Nachtrag 5). Die Stationsvorhersage wird nicht
  als Ersatz verwendet. Kein zusätzlicher Wetterabruf.
- **`Informiere Favoriten` / `Favoriten stopp`:** aktueller Stand der
  jetzt per Funk oder OGN sichtbaren Favoriten (Name, gemeldeter Zustand,
  Höhe, Quelle, Stand, Position, OpenStreetMap-Link als Text) und
  Beobachtung (`favorite_watch.cpp`): Meldung beim Auftauchen, nach
  ≥ 30 min ohne Empfang erneut und bei jedem gemeldeten Zustandswechsel
  sofort, ohne Bestätigungs- oder Sperrzeit. Eine nicht zugestellte
  Meldung wird beim nächsten Abruf neu erzeugt. Ein Favorit = ein Favoritenfeld: verknüpft wird nur über dessen
  Adressliste und OGN-Rufzeichen, nie über Namen oder Nähe.
- **Öffentliche Themen (Nutzerentscheidung):** Die frühere Schutzprüfung
  (`probeTopicProtection`, anonyme `/auth`- und `/json`-Abfragen) ist
  entfernt. Alle Befehle arbeiten mit dem Thema, wie es eingestellt ist –
  mit Token oder ohne, auch wenn es anonym lesbar und beschreibbar ist.
  Die Station prüft nicht, wer lesen oder schreiben darf, und bezeichnet
  kein Thema als geschützt: Wer das Thema lesen kann, sieht Namen und
  Standorte der Favoriten; wer schreiben kann, kann die Befehle senden.
  Hilfe, Antwort auf `Informiere Favoriten`, Weboberfläche und Anleitung
  sagen das. Die Beobachtung ist nach Neustart, nach dem Speichern der
  ntfy-Einstellungen und ohne Befehl immer aus; nur `Informiere Favoriten`
  schaltet sie ein, `Favoriten stopp` aus. Lehnt der Server das Senden ab
  (4xx außer 429), wird nicht wiederholt und der Status zeigt den
  HTTP-Code; eine so abgelehnte Befehlsantwort startet keine Beobachtung.
  Ein nicht beantwortbarer Befehl verfällt nach 15 Minuten. HTTPS mit
  Zertifikatsprüfung und ohne Umleitungen bleibt unverändert.
- **Transport:** (Größe und Aufteilung siehe Nachtrag 5.) Antworten
  vollständig in mehreren Nachrichten, ohne Obergrenze der Zahl.
  Gegendruck: 1 s zwischen Teilen, bei HTTP 429
  bis zu zehnmal 30 s warten, bei Netz-/Serverfehlern drei Wiederholungen
  (3/10/30 s), andere Ablehnungen sofort Abbruch mit Hinweis. Jede Anfrage
  einzeln über den Netz-Task, damit Pilotenweiterleitung dazwischen an die
  Reihe kommt. Die Antwort wird vor dem Senden vollständig im PSRAM
  aufgebaut (schlimmster Fall 144 Gelände, rund 150 KB); unter 768 KB
  freiem PSRAM wird stattdessen „nicht verfügbar“ gemeldet.
  Eigene Antworten tragen weiter das Tag `breezegs-reply` und werden nie
  als Befehl gelesen. Befehle, die älter als 15 Minuten ankommen, werden
  nicht mehr ausgeführt. Die Beobachtung liegt nur im RAM.
- `Hilfe` erklärt alle Befehle; `Stopp` beendet weiterhin nur die
  Display-Nachricht.
- Tests: `tests/sites_report_test.cpp`, `tests/favorite_watch_test.cpp`,
  `tests/ntfy_service_test.cpp` (simulierter ntfy-Server: Versand mit
  Gegendruck, vollständige lange Antwort, Befehlsabläufe mit und ohne
  Token, Beobachtung ohne Befehl aus, Ablehnung durch den Server), `tests/ntfy_model_test.cpp`, `tests/test_ntfy_model.py`.
  Nicht per Host-Test abgedeckt, nur mitgebaut: die dünne ESP-Schicht in
  `bd_ntfy.cpp` (echter HTTPS-Aufruf) und die Übergabe der Empfangsdaten
  aus `display_gs.cpp`. Gegen einen echten ntfy-Server wurde nichts
  gesendet.

## flat.42, Nachtrag 3: Jetzt aktualisieren per Doppelklick auf der Stationsübersicht

Nicht auf Hardware getestet. Bedienung in der
[Benutzeranleitung](docs/benutzeranleitung.md), Abschnitt Stationsübersicht.

- Auf der Stationsübersicht (nur per Zehn-Sekunden-Druck erreichbar) – und
  nur dort – fordert ein **Doppelklick** das sofortige Neuladen der
  Online-Daten an; der Einfachklick verlässt die Seite. Die Seite trägt
  dauerhaft die Zeile „Doppelklick: Jetzt aktualisieren | Einfachklick:
  verlassen“, dahinter den Stand der Anforderung.
- Die Anforderung markiert die Quellen nur als fällig
  (`refresh_model.h`, `PageNavigation::takeRefreshRequest`): Stationsprognose
  und Ortsprognosen (`forecastRequestRefresh`, `sitesRequestRefresh`),
  Widgets (`widgetsRequestRefresh`), DHV-XC (`dhvRequestRefresh`). Abgerufen
  wird weiter in den bestehenden Tasks, nacheinander im Netz-Task, mit allen
  Schutzregeln; es gibt keinen zusätzlichen Task und keine parallelen Abrufe.
  Als Auslöser dient der vorhandene Zustand „noch nicht versucht“; die
  bisherigen Daten bleiben bis zum neuen Ergebnis in Gebrauch.
- **Rate-Limits bleiben:** In der Stunde nach HTTP 429 des Wetterdienstes
  wird nichts angefordert und bereits Markiertes zurückgenommen. Eine
  DHV-XC-Liste, deren letzte Antwort 429 war, wartet ihre fünf Minuten ab.
  Solche Quellen stehen als „gesperrt“ in der Zeile.
- **OGN:** Die Dauerverbindung wird nicht unterbrochen; nur ein gerade
  abgerissener Verbindungsaufbau wird sofort statt nach 60 s wiederholt
  (`ognRequestReconnect`).
- Eine Anforderung zur Zeit; ohne WLAN oder Uhrzeit wird nichts angefordert.
- Nicht host-getestet: die Markierung der Widgets (`runWidgets` hat keinen
  Host-Test) und der sofortige OGN-Neuaufbau; beide sind nur über den
  Firmware-Build geprüft.

## flat.42, Nachtrag 2: Bedienung, Empfangshinweise, Diagramm, Regen

Nicht auf Hardware getestet. Einzelheiten in der
[Benutzeranleitung](docs/benutzeranleitung.md).

- **Gruppe beim Blättern schließen:** Beim manuellen Blättern schließt der
  Druck von drei bis unter zehn Sekunden auf jeder Inhaltsseite deren Gruppe
  (`displayContentGroup`), auch auf einer angeblätterten Radar- oder
  OGN-Seite. In der Automatik fixiert er wie bisher nur die Ansicht; eine
  automatisch gezeigte Radar-/OGN-Seite führt weiter zum Empfangsbild.
  ntfy-Bestätigung, Zehn-Sekunden-Übersicht und Seiten ohne Gruppe (Uhr)
  sind unverändert.
- **Radar-/OGN-Hinweise** stehen auf allen Seiten und jetzt auch auf den
  Gruppenbildern in einer Zeile oben links (`receptionRow`). Ändern sich nur
  die Hinweise auf einem Gruppenbild, wird es per Teil-Refresh neu gezeichnet.
  `receptionHeader()` ist unverändert.
- **Höhenwind-Diagramm:** alle Kurven 3 px stark; 500 m aus quadratischen
  Punkten, 1000 m kurze, 1500 m lange Striche, 2000 m Strichpunkt.
- **Startsektor-Kreise:** doppelter Ring, Wind als gefüllter Keil. Heute-Seite
  19 px Durchmesser (vorher 13) bei etwas kleineren Wettersymbolen (28 statt
  33 px breit), Vorausschau 23 px (vorher 15). 16-Sektoren-Geometrie
  unverändert.
- **Regen berücksichtigen** (`sitesConsiderRain`, NVS-Schlüssel `rain` in
  `flat_sites`, anfangs aus): Mit Haken ist eine Stunde nur fliegbar, wenn
  der Wind passt und der Wettercode des Geländes keinen Regen oder Schnee
  meldet (WMO 51–67, 71–77, 80–86, 95–99). Fehlt der Wettercode, zählt nur
  der Wind, und das Symbol zeigt `?`. Wirkt auf beide Listen, ihre
  Sortierung, das Gruppenbild und die Diagrammseiten.

## flat.42, Nachtrag: Internetabrufe bei laufendem Empfang

Rückmeldung vom Gerät: Die Seiten und Gruppen arbeiten wie gewünscht, die
Wetterstations-Widgets laden schnell, aber Wetterbericht, Ortsprognosen und
DHV-XC luden nicht. Im Code belegte Ursachen (nicht am Gerät nachgemessen):

- **Empfang hielt die Abrufe dauerhaft zurück.** Stationsprognose,
  Ortsprognosen und die allgemeine DHV-XC-Liste warteten, solange ein Pilot
  oder OGN-Favorit empfangen wurde (`displayTrackingActive()`, drei Minuten
  nach jedem Paket), und wurden abgebrochen, wenn während des Abrufs Empfang
  begann. Die Widgets hatten diese Sperre nie. Jetzt (`fetch_policy.h`):
  Empfang hat weiter Vorrang, verteilt diese Abrufe aber nur noch (20 s
  Abstand nach dem Ende des vorherigen, gemeinsam für alle drei) und bricht
  einen begonnenen Abruf nicht mehr ab. Zwischen den Abrufen gehört der
  Netz-Task der Weiterleitung; OGN/APRS werden wie bisher auch während eines
  Abrufs bedient. Update und weniger als 64 KiB internes RAM stoppen die
  Abrufe unverändert.
- **DHV-XC wartete nur 250 ms auf den Netz-Task.** Lief dort gerade ein
  Upload empfangener Daten, schlug die Anfrage als „Netzwerk beschäftigt“
  fehl und die ganze Liste begann 15 s später von vorn. Jetzt 4 s wie bei
  Widgets und Wetter.
- **Wetterabruf brach bei langsamer Antwort ab.** Kam der Antwortkopf nicht
  innerhalb eines 5-s-Schritts, galt der Abruf als fehlgeschlagen (fünf
  Minuten Pause). Jetzt wird wie bei DHV-XC bis zum 30-s-Limit gewartet.
- Die Statuszeile des Wetterberichts im WLAN-Menü nennt zusätzlich den Grund
  des zuletzt fehlgeschlagenen Geländeabrufs.

Es gibt keine zusätzlichen Tasks und keine parallelen Abrufe. Ob DNS, TLS
oder der Dienst selbst am Gerät zusätzlich bremsen, lässt sich ohne
Gerätedaten nicht sagen; die Statuszeilen zeigen es an.

## flat.41: Neues DHV-XC-Bild

Die DHV-XC-Bildseite zeigt das freigegebene helle Motiv mit Streckenfliegern.
Fuer das schwarzweisse E-Paper wurde es auf 800 x 480 Pixel umgewandelt.
Im WLAN-Menue unter **Display / Werbung und Bildseiten** lassen sich die
Bildseiten vor Gelaendewetter und DHV-XC getrennt ein- und ausschalten.

## flat.40: Eigene Bildseiten

Vor der Gelaende-Wettervorhersage und vor DHV-XC steht jeweils eine eigene
Bildseite. Sie laeuft im eingestellten Seitenintervall und ist per Taste
erreichbar. Die Gelaende-Bildwahl anhand der heutigen Treffer bleibt erhalten;
das Bild ist keine Flugfreigabe. Die Bilddaten liegen im Flash und werden in
den vorhandenen Displaypuffer kopiert.

## flat.39: Ortsprognosen bleiben erhalten, Programmdurchsicht

**Neuladen der Gelaendeprognosen.** Jedes beobachtete Gelaende wird drei
Stunden nach seinem letzten Abruf erneut geladen; Fehler werden je Gelaende
einzeln nach fuenf Minuten wiederholt. Die zuletzt erfolgreich geladene
Ortsprognose eines Gelaendes bleibt erhalten, wird weiter angezeigt und
weiter mit Windgrenzen und Startrichtung ausgewertet, bis eine neuere
Ortsprognose erfolgreich geladen ist. Fehlgeschlagene, leere oder ungueltige
Abrufe und das blosse Aelterwerden loeschen sie nicht und ersetzen sie nicht
durch die Stationsprognose (bis flat.38 fielen Gelaende nach drei Stunden auf
den Stationsersatz zurueck oder aus der Anzeige).

- **`*` direkt hinter dem Gelaendenamen: Der Wetterbericht dieses Gelaendes
  ist nicht aktuell** (aelter als drei Stunden). Hinweis, kein Ausschluss.
  Aeltere Prognosen koennen von den tatsaechlichen Bedingungen abweichen.
- **Zwei kleine hochgestellte Sternchen `**` hinter dem Namen:** Fuer dieses Gelaende
  wurde noch nie eine nutzbare eigene Prognose geladen; es gilt der hoechstens
  drei Stunden alte Wetterbericht der Bodenstation. Eigene aeltere Daten haben
  immer Vorrang vor diesem Ersatz.
- Der Seitenkopf nennt die Zahl nicht aktueller Gelaende; die Legende steht
  unauffaellig in der Unterzeile. Auf der Windrose heissen Favoriten jetzt
  **Fav** statt `*`, damit der Stern eindeutig bleibt. (Auf der DHV-XC-Seite
  bleibt die Fussnote `XC-Schnitt*` unveraendert; sie steht nicht bei Namen.)
- Die Statuszeile unter **Fluggelände** im WLAN-Menue zaehlt geladene, nicht
  aktuelle und zuletzt ergebnislose Ortsprognosen.

**Tatsaechliche Grenzen:** Ortsprognosen liegen nur im PSRAM. Sie ueberdauern
**keinen** Neustart, Stromausfall, Tiefschlaf oder Firmwarewechsel und werden
danach neu geladen; bis dahin gilt der Stationsersatz. Sie werden verworfen,
wenn ein Gelaende abgewaehlt wird, aus dem Umkreis faellt oder seine
Koordinaten geaendert werden. Tage, die eine sehr alte Prognose nicht mehr
enthaelt, bleiben leer. Bei OTA, HTTP 429 oder weniger als 64 KiB
freiem internem RAM ruhen die Abrufe wie bisher; dann altern die Daten.
(Bei Tracking ruhen sie seit dem flat.42-Nachtrag nicht mehr, siehe oben.)
Rund um die Drei-Stunden-Grenze kann ein Gelaende fuer die Dauer seines
Abrufs kurz den Stern tragen. Keine Flugfreigabe, keine Gewaehr.

**RAM-Anzeige unter Settings.** Messung, Status-JSON und Webanzeige wurden
durchgehend verfolgt: `Internal RAM` und `PSRAM` stammen aus getrennten
Heap-Abfragen (`MALLOC_CAP_INTERNAL` bzw. `MALLOC_CAP_SPIRAM`), werden in Bytes
uebertragen, alle zwei Sekunden mit dem Status erneuert und in Einheiten von
1024 Bytes als `kB` angezeigt. Behoben: Wurde kein PSRAM gefunden, stand dort
`0 kB free`, was wie ein erschoepfter Speicher aussah; jetzt uebertraegt die
Firmware zusaetzlich die Heap-Groesse und die Seite zeigt `not available`.
Die Zeilen `Free memory` und `Largest free block` heissen jetzt
`... (all heaps)`, weil sie auf diesem Board das PSRAM mitzaehlen und deshalb
nichts ueber den knappen internen RAM aussagen. Belegt ist das nur durch
Code und Hosttest mit Platzhalterwerten; echte Messwerte eines Boards liegen
nicht vor.

**Durchsicht.** Geprueft wurden Displaytask und Snapshot-Weitergabe, alle
Seitenarten und die Seitenwahl (automatisch und per Taster; 1536
Schalterkombinationen ohne Empfang rechnerisch durchgespielt, ohne Befund),
Wetter-, Gelaende-, Widget-, Karten- und DHV-Abrufe samt Sperren und
Pufferlebensdauer sowie die Uebergabe an die Netzwerk-Task. Mit aktivem
AddressSanitizer/UBSan liefen nur die Hosttests fuer Displaymodell und
Rendering, und zwar am Stand flat.38 vor den Aenderungen dieser Version, ohne
Befund. Die Tests fuer Gelaende, Wetter, Karten, DHV und ntfy wurden dabei
ohne Sanitizer ausgefuehrt; der geaenderte flat.39-Code ist nicht mit
Sanitizer geprueft. (Korrektur: Eine fruehere Fassung dieses Absatzes und die
Commit-Nachricht von `b107a7f` nannten faelschlich alle sieben Testgruppen.)
Behoben wurden ausserdem
zwei seit flat.37 fehlschlagende, veraltete Tests (OGN-Seitenwahl,
Display-Webformular) und eine Neuberechnung der Gelaendeansicht bei jedem
Snapshot, die mit angezeigten aelteren Prognosen entstanden waere.
Nicht tief geprueft: Funkprotokolle, Sensor-OTA, APRS, Web-Authentifizierung,
Energieverwaltung und der E-Paper-Treiber. Unveraendert und nur benannt: Jede
Ortsprognose ist ein vollstaendiger Dreitagesabruf (bei 144 Gelaenden viele
HTTPS-Abrufe je Zyklus), und waehrend Tracking ruhen alle Wetterabrufe
(geaendert im flat.42-Nachtrag: nur noch mit Abstand).
Kein Hardwaretest; die Heap-Pruefung ist fuer dieses PSRAM-Board weiterhin
nicht kalibriert, Heap-Sicherheit und Dauerbetrieb sind nicht verifiziert.

## flat.38: Eine Windrose fuer alle Startbereiche

Eine Seite zeigt alle Richtungsboegen und bis zu 36 lesbare Gelaendenamen mit
Startbereich direkt dahinter, ohne schwarzen Richtungskasten. Die naechsten
Namen haben Vorrang; nicht untergebrachte Namen werden gezaehlt. Linien
beginnen mittig am laengsten zusammenhaengenden Startbereich. Die wirklichen
Entfernungen und der feste Aussenring fuer ferne Favoriten bleiben erhalten.
Fehlt die lokale Gelaendeprognose, dient eine aktuelle Stationsprognose als
Ersatz; betroffene Namen tragen `S` und der Seitenkopf erklaert den Ersatz
(Kennzeichnung und Vorrang seit flat.39 geaendert, siehe oben).
Stationswind kann erheblich von den Bedingungen am Gelaende abweichen.

## flat.37: Vereinfachte Windrose

Die Hangstart-Windrose zeigt keine Richtungspfeile bei den Gelaendenamen und
keine Bodenstationsbeschriftung in der Mitte. Richtung und Abstand bleiben
durch Boegen und Entfernung angegeben. Im WLAN-Bereich **Display** stehen die
Schalter fuer Wetterbericht, Wolkenschichten, Windrose und Uhr uebersichtlich
beisammen. Wolken und Wetterbericht lassen sich getrennt schalten; die
Windrose benoetigt zusaetzlich die aktivierte Fluggelände-Seite.

## flat.36: Hangstart-Windrose und vollstaendige Gelaendesicherung

Die zusaetzliche Displayseite folgt der Tagesprognose: Stationsposition als
Mittelpunkt, ausgewaehlte Hangstartgelaende als Boegen ihrer Startrichtungen, radialer
Abstand nach Entfernung. Schleppgelaende fehlen bewusst; leere Richtungen
bekommen keine Textmeldung. Namen stehen aussen an ihren Startbereichen.
Alle Boegen bleiben sichtbar, auch wenn nicht alle Namen auf die Seite passen.
Keine neuen Netzwerkabrufe oder Tasks; die zusaetzlichen Snapshot-Daten liegen
wie bisher im PSRAM.
Zusaetzliche Hangstart-Favoriten ausserhalb des Umkreises liegen am aeusseren
Ring, mit ihrer wirklichen Entfernung beim Namen; die Skala bleibt fest.

Die Tagesprognose besitzt getrennte Haken fuer Hangstart- und Schleppgelaende,
standardmaessig beide aktiv. Die Windrose bleibt von diesem Filter unabhaengig.
Die lokalen Wetterprognosen und der Umkreis bis 300 km bleiben erhalten.
Gespeicherte Gelaendeeinstellungen im bisherigen NVS-Format werden beim Start
mit beiden Gelaendearten aktiv uebernommen, ohne IDs oder Radius zu veraendern.
Die Systemsicherung exportiert bearbeitete, eigene und geloeschte Gelaende mit
stabilen IDs. Lange unveraenderte Basisnamen werden beim Import akzeptiert;
eine veraenderte Datenbank waehrend des Exports bricht die Sicherung ab.
Nach dem Import werden alle Gelaende einschliesslich Loeschmarken zurueckgelesen.
Die neue Seite und die Speicherreserven sind noch nicht am Board bestaetigt.
Das aktuell eingecheckte USB-Image ist unter [USB flashen](#usb-flashen)
beschrieben.

## flat.35: DHV-XC allgemein

Die Gelaendeseite ruft eine eigene Prognose pro beobachtetem Ort ab,
zeigt lokale Wind-/Boeenwerte und wechselt bei Ueberlauf zu Tages- und
Fortsetzungsseiten. Wetterabrufe werden bei OTA oder weniger als
64 KiB freiem internem RAM zurueckgestellt, bei Tracking seit dem
flat.42-Nachtrag nur noch mit Abstand ausgefuehrt; grosse Wetterpuffer liegen im
PSRAM. Diese Schwelle reserviert keinen RAM und ersetzt keine Messung am Board.
Wetterdaten werden regulaer alle drei Stunden erneuert.
Seit flat.39 bleiben aeltere Ortsprognosen markiert in Gebrauch (siehe oben).

Eine zusätzliche DHV-XC-Seite zeigt höchstens sechs Flüge des letzten
Flugtages, nach XC-Punkten sortiert und ohne Vereinsfilter. Freie Zeilen werden
nicht mit älteren Tagen aufgefüllt. Der Flugtag und Abruffehler werden angezeigt.
Der Abruf wartet bei weniger als 64 KiB freiem internem RAM und wird dann
auch an Prüfpunkten abgebrochen. Bei aktiven Trackingzielen wird er seit dem
flat.42-Nachtrag nur noch mit Abstand ausgeführt und nicht mehr abgebrochen.
Ein älterer Stand bleibt mit Warnung sichtbar. Die bestehenden Vereinsabrufe
bleiben unverändert. Eine vollständige RAM-Garantie ist das nicht.
Der allgemeine Abruf muss am Gerät gegen den echten Dienst geprüft werden.

## flat.34: DHV-Testkompilierung

Feste DHV-Einstellungsschlüssel vermeiden die GCC-Warnung beim Kompilieren
der Hosttests. Das OGN-Prüfskript bindet die benötigten Geländemodelle ein.
Das damalige USB-Image enthielt flat.34.

## flat.33: vollständigere Sicherung und Wiederherstellung

Die Konfigurationssicherung umfasst gespeicherte Pilotenfavoriten,
Fluggeländeauswahl und den eigenen Gelände-Datenbestand sowie den Prüfwert
des Web-Zugriffspassworts. Offene Änderungen müssen vorher gespeichert
werden; beim Import werden auch Geländeauswahl und Datenbestand zurückgelesen.
Alte Sicherungen können fehlende Einträge nicht nachträglich wiederherstellen.
Die Sicherung enthält Zugangsdaten und muss geschützt aufbewahrt werden.

## flat.32: vollständige Umkreisliste

Im WLAN-Menü lädt die Geländeauswahl alle Datenbankeinträge im eingegebenen
Umkreis von 5 bis 300 km automatisch in kleinen Seiten. Der eingegebene Radius wird schon
vor dem Speichern als Vorschau verwendet; die Beobachtung übernimmt ihn erst
mit **Fluggelände speichern**. Bei Ladefehlern kann erneut geladen werden.
Bis zu 120 Gelände können gleichzeitig angehakt werden; ein Überschreiten
wird sofort angezeigt. Favoriten bleiben unverändert.

Das eingecheckte USB-Image unter `firmware/usb/` meldet sich als
`0.7.5-flat.42-testneobeta3`. Der
8-MiB-Komplettflash überschreibt alle Einstellungen im NVS; vorher über
**Export configuration** sichern und danach wieder importieren.

## flat.31: grosse Geländeauswahl und Seitenwechsel

Gespeicherte Auswahlen bleiben auch bei 120 Umkreisgelaenden und 24 Favoriten
unter dem WebSocket-Limit: Die Konfiguration enthaelt die IDs, die zugehoerigen
Namen und Details werden in kleinen Seiten nachgeladen. Auch die Umkreisliste
wird in kleineren Seiten uebertragen. Aendert sich waehrend des Startbilds der
Seitenplan, wird die angehaltene Rotation wieder freigegeben.

Diese Korrekturen wurden mit dem USB-Image flat.31 veroeffentlicht und sind
im aktuellen Image weiterhin enthalten.

## flat.30: Startbild und Verweildauer der Fluggeländeseite

Das Startbild folgt ausschliesslich den tatsaechlich fuer heute angezeigten
Treffern: ohne Treffer sitzt der Pilot, sonst startet er. Auch fehlende
Prognosedaten ergeben keine angezeigten Treffer; das Bild ist keine
Flugwetterbewertung. Die Seite bleibt eine Dreitagesansicht mit bis zu vier
Eintraegen pro Zeitband und `+N` fuer weitere Treffer. Das eingestellte
Automatikintervall beginnt erst nach dem fuenfsekundigen Startbild und dem
erfolgreichen Zeichnen der Seite. Das Layout folgt der Bildvorlage.

Die Auswahl wird im NVS gespeichert und nach Neustart wieder eingelesen;
nur angehakte Gelaende im Umkreis und ausgewaehlte Favoriten werden geprueft.
Der grosse Gelaendezustand und die drei Display-Snapshots liegen im PSRAM;
das Bild selbst liegt im Flash. Ob das konkrete Geraet an Speichermangel
leidet, ist ohne Messung nicht belegbar. Beim Intro und nach dem Zeichnen
protokolliert `sites` jetzt freien/minimalen/groessten internen Heap und
PSRAM sowie die Stack-Watermark des E-Paper-Tasks. Die Minima gelten seit
dem Start, nicht nur fuer diese Seite.

Beim Flashen des USB-Komplettimages werden gespeicherte Einstellungen
geloescht. Vorher eine Sicherung exportieren.

## testneobeta2: ruhige OGN-Karte direkt auf dem E-Paper

Auf der bestehenden **OGN-Favoritenseite** erscheint links eine geografische
Schwarz-Weiss-Karte, rechts bleiben alle frischen OGN-Favoriten als Liste.
Es ist keine Browserkarte: Das XIAO zeichnet die Karte auf das 800x480-Panel.
Die Tasten bleiben gleich; Vor-/Rueckwaertswechsel und Automatik umfassen
jetzt jeden frischen OGN-Piloten und die vorhandenen Radar-Listenunterseiten.
Die kleine OGN-Liste im Radar bleibt ebenfalls.

- Ausschnitt **ca. 10 x 10 km**, quadratisch mit 352x352 Pixeln, Nord oben,
  1-km-Massstab. Web-Mercator wird mit dem Breitengrad skaliert, nicht auf das
  Display-Seitenverhaeltnis gestreckt. Ab ca. 85 Grad Breite keine Karte.
- Die bisherigen OSM-Standardraster lassen sich nicht gezielt auf Strassen
  und wenige Orte reduzieren. Jetzt werden **OpenFreeMap-/OpenMapTiles-
  Vektorkacheln aus OpenStreetMap-Daten** lokal vereinfacht: nur Strassen
  (Autobahn bis Wohn-/Neben-/Servicestrasse) als duenne schwarze Linien,
  keine Gebaeude, POI, Flaechennutzung, Bahnlinien, Fusswege oder Strassennamen.
  Pro Ansicht hoechstens vier kollisionsarm angeordnete Ortsnamen in lesbarer
  Festschrift; bevorzugt Staedte, dann groessere Orte, dann Doerfer nach
  Quellenrang. Lange Namen werden mit `...` gekuerzt, nicht winzig skaliert.
  Kein Anspruch auf vollstaendige Strassen-/Ortsabdeckung.
- Schwarze nummerierte Pilotenabzeichen mit weisser Schrift und breitem
  weissem Freiraum entsprechen den Zeilen rechts. Ortsnamen, Strassen,
  Massstab und Fehlermeldungen werden **vor** den Piloten gezeichnet und
  koennen deren Nummer nicht ueberdecken. Der Kartenmittelpunkt
  folgt dem gewaehlten Favoriten. Dieser wird samt Nummer **zuletzt und damit
  ueber allen anderen Piloten** gezeichnet, auch bei identischen Positionen.
  Automatisch folgen alle Radar-Listenunterseiten und alle frischen
  OGN-Piloten im konfigurierten Seitenintervall aufeinander.
  Kurzer/Doppelklick waehlt vorwaerts/rueckwaerts und fixiert den Piloten;
  weitere Positionspakete lassen die Auswahl bestehen.
  Weitere frische Favoriten im Ausschnitt werden ebenfalls markiert.
  Ein Rahmen rechts kennzeichnet den gewaehlten Favoriten.
- Pilotbewegung wird aus den **bereits empfangenen** OGN-Positionen lokal
  gezeichnet. Neu zentriert wird erst ausserhalb der mittleren ca. 6 km.
  Keine neue APRS-Abfrage, kein Download pro Positionspaket.
- Gesperrte/geschuetzte und nach drei Minuten abgelaufene Positionen werden
  nicht weiter eingezeichnet. Kein erfundener Mittelpunkt bei fehlendem Empfang.
  Die bestehende Bevorzugung lokalen Funkempfangs bleibt bestehen.

Der Abruf verwendet
`https://tiles.openfreemap.org/planet/latest/{z}/{x}/{y}.pbf`,
mit Zertifikatspruefung und identifizierbarem User-Agent. Der Endpunkt entspricht
dem [veroeffentlichten Servercode](https://github.com/hyperknot/openfreemap/blob/main/linux_host/linux_host_lib/nginx_config_gen.py)
und der [dokumentierten Latest-Weiterleitung](https://github.com/hyperknot/openfreemap/issues/76).
OpenFreeMap wird bereits von der vorhandenen Browser-Standortkarte verwendet.
Der Dienst erhaelt IP-Adresse und angeforderte Kartenregion, **keine Rufzeichen**.
Die [oeffentliche Instanz](https://openfreemap.org/) benoetigt keinen API-Key
oder Account. Attribution: [OpenFreeMap](https://openfreemap.org/),
[(c) OpenMapTiles](https://openmaptiles.org/) und
[OpenStreetMap-Mitwirkende, ODbL](https://www.openstreetmap.org/copyright);
sie steht auch auf dem Panel. Keine Verfuegbarkeitsgarantie.
Keine Massenabrufe: nur die aktuell benoetigte Ansicht (maximal neun Kacheln)
und seit flat.26 zusaetzlich hoechstens der direkte Nachbarkachelring dieser
einen Ansicht (maximal 16 weitere Kacheln), ausschliesslich solange ein
frischer OGN-Favorit vorliegt.

Der vorhandene Widget-Worker laedt seit flat.25 **alle fehlenden Kacheln einer
Ansicht in einem Durchlauf ueber eine gehaltene HTTPS-Verbindung** (zuvor eine
Kachel samt eigenem TLS-Handshake pro Durchlauf mit je einer Sekunde Pause),
ohne neue Task oder neuen Task-Stack. HTTPS laeuft wie Widgets/Vorhersage ueber
den serialisierten Netzwerkdienst. Zwischen den Karten-Datenbloecken werden
OGN/APRS und der Netzwerk-Watchdog bedient. Neue Abrufe warten bei OTA; ein
belegter Netzwerkdienst oder laufendes OTA zaehlt nicht mehr als Dienstfehler
und loest keine 5-Minuten-Pause aus, sondern nur der naechste Durchlauf.
Ein Abruf hat 3 s Socket-Zeitlimit, 12 s Gesamtpruefung und 256 KiB Antwortlimit;
DNS/TLS koennen trotzdem voruebergehend den Netzwerkdienst belegen.
Nach Fehlern mindestens fuenf Minuten Pause; bereits geladene Karten bleiben
gegebenenfalls mit Statushinweis sichtbar, niemals mit abgelaufenem Pilotmarker.
Beim ersten Laden oder fehlendem PSRAM/Internet/NTP wird ein Hinweis statt
einer leeren Radar-Ersatzgrafik angezeigt. Der erste Aufbau kann mehrere
Seitenwechsel brauchen, besonders neben Wetter-Widgets.

**RAM-Konzept:** bis zu 64 gerasterte 1-Bit-Strassenkacheln (512 KiB), je acht
begrenzte Ortskandidaten und die Verwaltung liegen explizit im PSRAM.
Ebenso Kartenbild mit Ortsauswahl (15.922 Bytes), dessen kurzzeitiger Ersatz,
Download (maximal 256 KiB), Gzip-Ausgabe (maximal 512 KiB), Gzip-Zustand
(4.076 Bytes) und MVT-Wertetabelle (65.536 Bytes). Kein interner Fallback.
Keine Bibliothek fuer Vollkarten, Schriftkachel-Downloads oder neue Task:
Der kleine Leser verarbeitet nur die OpenMapTiles-Layer `transportation`
und `place`, begrenzt Werte/Geometrie und prueft Gzip-Laenge/CRC.
HTTP-Caching (`Cache-Control`, `Expires`, `Age`, `ETag`, `Last-Modified`,
bedingte Abrufe) wird ausgewertet, ohne Cachevorgabe gelten sieben Tage.
`no-store` wird nicht gespeichert und als Fehler angezeigt. Der begrenzte
LRU-Cache bleibt beim Seitenwechsel erhalten; nach Neustart ist er leer.
Es gibt keinen Flash-Kachelcache und keine zusaetzlichen Flash-Schreibzyklen.

Bereits im Vorgaenger testneobeta wanderten beide grossen Display-Snapshots,
der Eintrag der FreeRTOS-Anzeigequeue und die Flugspurverwaltung ins PSRAM. Mit dem
ESP32-S3-Compiler gemessen: bisher **2 x 14.176 + 14.176 + 5.120 =
47.648 Bytes (46,5 KiB)** interner Nutzspeicher fuer diese Bereiche.
Der neue PSRAM-Block ist wegen der Kartendatenzeiger 48.080 Bytes gross.
Kleine Queue-/Mutex-Kontrollbloecke und Zeiger bleiben intern; ein nichtblockierender
Publikationsmutex verhindert gleichzeitiges Befuellen aus House-/Display-Task.
Auch der bestehende 48.000-Byte-Panelpuffer hat nun keinen internen Fallback.
Bei fehlendem PSRAM bleibt der Funk aktiv und der Fehler wird protokolliert.
Task-Stacks, SPI-DMA, Funk- und WLAN-Puffer wurden **nicht** verschoben/verkleinert;
die neobeta-Websocket-Auslagerung und Watchdogs bleiben erhalten.

Die unabhaengige RAM-Pruefung hat einen Fehler bei Speichermangel im
PNG-Dekoder nachgewiesen und behoben: Dessen optionale Kanal-/Bittiefenkonvertierung
konnte ihren Eingabepuffer verlieren (im synthetischen 16-Bit-RGB-Test
524.288 Bytes). Karten werden nun in nativer Kanalzahl und Bittiefe dekodiert
und direkt monochrom ausgewertet, ohne diese Konvertierungsallokationen.
Regressionstests erzwingen jeden Allokationsfehler fuer RGBA, Graustufen und
16-Bit-RGB; zusaetzliche ASan-/UBSan-Pruefungen decken Cachewechsel und
PNG-Fehlerpfade ab. Das ist **keine ESP32-Laufzeitmessung**.

Die **47.648 Bytes sind ausgelagerte Brutto-Nutzbereiche**, keine Nettoersparnis.
Ein isolierter Vergleich der mit denselben ESP32-S3-/IDF-Einstellungen
kompilierten neobeta-Objekte und ihrer Verlinkung ergibt:
`.dram0.data` 57.036 -> 28.700 Bytes und `.dram0.bss` 89.416 -> 85.080 Bytes,
also **32.672 Bytes weniger statisches internes DRAM**. Dieser Vergleich
verwendet unveraenderte gemeinsame Buildbibliotheken, keinen separaten
vollstaendigen neobeta-Build. Unter anderem kommen 600 Bytes Typnamenverwaltung,
zwei statische 84-Byte-RTOS-Kontrollbloecke und kleine Zeiger hinzu.
Aus dem dynamischen internen Heap entfaellt die bisherige Anzeigequeue
(14.176 Bytes Nutzdaten + 84 Bytes Kontrolle); der neue Kartenmutex fordert
84 Bytes intern an. Allokatoraufwand, Startreihenfolge und Netzlast sind
dabei nicht als freier Heap am Geraet gemessen.

Der volle Kartenbestand benoetigt nun im PSRAM **583.434 Bytes Nutzspeicher**
(43.224 Bytes Verwaltung/Ortskandidaten + 64 x 8.192 Bytes Kacheln +
15.922 Bytes Ansicht), **28.594 Bytes mehr** als testneobeta,
zusaetzlich zum 48.080-Byte-Displayblock und bestehenden Diensten.
Beim Zusammensetzen existieren voruebergehend zwei Ansichten.
Beim Vektordekodieren koennen Download (262.144), neue Strassenkachel (8.192),
Gzip-Ausgabe (524.288) und Wertetabelle (65.536) gleichzeitig bestehen:
bis **860.160 Bytes zusaetzlicher Nutzspeicher**, nicht ein gemessener globaler
Spitzenwert. Der Gzip-Zustand wird vor der Wertetabelle freigegeben.
Der weiterhin getestete PNG-Fehlerpfadfix bleibt erhalten; Karten verwenden
jetzt den begrenzten Gzip-/MVT-Pfad statt PNG.
Freie PSRAM-Summe allein genuegt
deshalb nicht: passende zusammenhaengende Bloecke und Fragmentierung zaehlen.
TLS und HTTP-Verwaltung sind in diesen Nutzspeicherzahlen nicht enthalten.
TLS-Puffer liegen gemaess XIAO-Konfiguration zwingend im PSRAM; Socket-/WLAN-
und RTOS-Bedarf bleibt teilweise intern. Karten-HTTPS ist serialisiert,
die anschliessende Vektordekodierung kann aber mit dem naechsten Wetter-/ntfy-
HTTPS-Auftrag ueberlappen. SVG und Kartendekodierung laufen im selben Widget-Worker.

Direkter ELF-Vergleich mit dem vorhandenen testneobeta-Build:
`.dram0.data` **28.700 -> 28.684**, `.dram0.bss` **85.080 -> 85.080 Bytes**.
Also kein zusaetzliches statisches internes DRAM (16 Bytes weniger,
keine bedeutsame Heap-Zusage). Snapshot und Displayblock bleiben laut
Xtensa-Debuginformation **14.320 bzw. 48.080 Bytes** gross.
Es gibt keine neue Task und keine geaenderte Stackgroesse.
Die aktive OGN-Auswahl nutzt vorhandenes Snapshot-Padding (ein Byte);
der Navigationszustand waechst von 36 auf 40 Bytes auf dem bestehenden Display-Taskstack.
Die statische Stackpruefung berechnet dort 7.280 von 12.288 Bytes Bedarf,
einschliesslich 512 Bytes Interrupt-/Kontextreserve; keine Laufzeit-Watermark.

Das ist eine statische/Compiler-Messung, **keine gemessene zusaetzliche freie
Heapmenge am Board**. HTTPS, kleine Verwaltungsobjekte und Synchronisation
brauchen weiterhin internen Speicher. Weder null zusaetzlicher interner Bedarf
noch absolute Stabilitaet oder stoerungsfreier Empfang werden zugesichert.
Vor einem Dauereinsatz freien/minimalen/groessten internen Heap und PSRAM,
Stack-Watermarks, APRS-Verluste und Funkempfang mit/ohne Karte unter gleicher
Last vergleichen (sechs Favoriten, Bewegung, Offline/Reconnect, Widgets, OTA).
Die Geraeteinfo liefert dafuer `free`, `min_free` und `largest` getrennt
fuer `internal` und `psram`; das serielle Speicherprotokoll nach der Startphase
und stuendlich enthaelt ausserdem Stack-Watermarks. Vor, waehrend und nach
dem ersten Kartenaufbau sowie bei vollem Cache beobachten. Die Minima gelten
seit Start, `largest` ist nur eine Momentaufnahme; das Stundenprotokoll allein
misst keine kurzzeitige Fragmentierung waehrend eines Kacheldownloads.

## testneobeta2: Tools und vollstaendige Sicherung

**Tools / Senders** uebernimmt alle echten FANET-Adressen aus dem Dashboard,
auch Piloten der Hersteller `11`/`66` und zusammengefasste FANET-/FLARM-/ADS-L-
Datensaetze. Ursache der Luecken waren ein nur 16 Eintraege grosser
Repeater-Statistikcache und ein faelschlich wiederverwendeter Wetter-Herstellerfilter.
Die Browserliste vereinigt Statistikcache, Wetter/HW-Daten und Tracking mit
belegtem FANET-Empfang; Hersteller-/Geraetetyp schraenken sie nicht mehr ein.
ID-Normalisierung und Deduplizierung bleiben gemeinsam.
Ein FLARM-/ADS-L-/OGN-only-Eintrag wird niemals zur FANET-Adresse erklaert.
Fehlende Repeaterstatistik wird gekennzeichnet, keine Zaehler erfunden.

**Export configuration** liest entsperrt die aktuelle Konfiguration direkt
vom Geraet: System/Funk/Netzwerk, Displayhintergrund/-filter, alle sechs
Favoriten samt OGN/Labels, alle zwoelf Wetter-Widgets mit Stil/Einheit/
Zeitraum/Zeitzone, Radar-/Seitenoptionen, Uhrseite, die beiden
DHV-XC-Vereine (seit flat.21), ntfy samt Token, Fluggelaende-Auswahl,
-Favoriten und Windgrenzen, den eigenen Gelaende-Datenbestand (geaenderte,
eigene und geloeschte Gelaende) sowie den gesalzenen Pruefwert des
Web-Zugriffspassworts (`webAccess`).
Nur gespeicherte Einstellungen, keine empfangenen Daten: Bei ungespeicherten
Formularen oder offenem Gelaende-Editor starten Export und Import nicht.
Die Datei enthaelt WLAN-Passwoerter, ggf. ntfy-Token und den
Passwort-Pruefwert (offline erratbar): sicher verwahren. Sitzungen,
automatische Geraeteidentitaeten und Caches werden absichtlich nicht exportiert.
Beim Import ersetzt `webAccess` das Passwort (oder entfernt es, wenn die
Quelle keines hatte), beendet die anderen Sitzungen und gibt dem
importierenden Browser eine neue; ein unveraendertes Passwort laesst alles,
wie es ist. Sicherungen ohne `webAccess` aendern das Passwort nicht.
`import_sites_user` behaelt jeden Eintrag aus `sitesUserDb`, auch einen, der
dem aktuellen Basisdatensatz gleicht (der Editor entfernt solche weiterhin);
das Ruecklesen verlangt dadurch jeden Eintrag vollstaendig und unabhaengig
vom optionalen Feld `custom`. Doppelte IDs lehnen Browser und Station ab.

Importe bleiben mit den bisherigen flachen JSON-Sicherungen kompatibel.
Fehlende Felder werden aus der frisch gelesenen Geraetekonfiguration ergaenzt,
nicht mit weissen Hintergruenden/abgeschalteter Uhr/OGN oder leeren Tokens
ueberschrieben. Unbekannte Felder und ungueltige Werte brechen vor dem ersten
Schreiben ab; das wirkungslose alte `widgetPage1..12` bleibt akzeptiert.
Gruppen werden einzeln mit zugeordneter NVS-Speicherbestaetigung geschrieben,
WLAN zuletzt. Erfolg erst nach Ruecklesevergleich, nicht bereits nach
Websocket-Versand. Nach Verbindungsabbruch kann der Import teilweise
angewendet sein: neu verbinden/pruefen und ggf. erneut importieren.
Keine atomare Transaktion ueber die fuenf NVS-Gruppen.

## flat.29: eine Darstellungsseite, Schrift nach Eintraegen, neue Startbilder, Loeschen sichtbar

- **Genau eine Seite "Windprognose & Fluggelände".** Die vom Nutzer
  freigegebene Dreitagesdarstellung (drei Tagesspalten HEUTE/MORGEN/
  UEBERMORGEN mit Wochentag und Datum, je drei Zeitbaender FRUEH 09:00,
  MITTAG 12:00, ABEND 18:00) ist jetzt die einzige Darstellung - die
  Tages- und Teilseiten von flat.28 entfallen ersatzlos, manuell wie
  automatisch. Die Seite hat einen eigenen weissen Kopf (Titel, Station,
  Prognosestand, Einheit `Wind/Böe km/h`) und **keinerlei erklaernden
  Fusstext** mehr.
- **Schriftgroesse richtet sich nach den Eintraegen.** Bis zwei Treffer im
  vollsten Band: grosse Zeilen (50 px) mit grossem Kompass; drei Treffer:
  34-px-Zeilen; vier Treffer: 25-px-Zeilen mit kleiner Schrift - so passen
  **bis zu vier Gelaende pro Zeitband**. Einzelne Namen steigen bei
  Platzmangel erst auf die mittlere, dann auf die kleine Schrift um, bevor
  glyphengenau mit `..` gekuerzt wird; die Entfernung in km bleibt immer
  vollstaendig. Passen mehr Gelaende als physisch moeglich, zeigt das Band
  die **naechstgelegenen bis zur maximalen Fuellung** (deterministisch nach
  ungerundeter Entfernung, Favoriten und Umkreisgelaende gemeinsam
  sortiert) und nennt die uebrigen als `+N` im Bandkopf. Jede Stunde
  filtert weiterhin mit ihren eigenen Richtungs-/Wind-/Boeenwerten.
- **Neue Startbilder, Wahl nur nach HEUTE.** Das Fuenf-Sekunden-Intro beim
  Betreten des Bereichs zeigt bei einem Treffer heute das Startfoto; ohne
  angezeigten Treffer heute stattdessen das Bild eines sitzenden
  Piloten mit Gleitschirmrucksack (`launch_sites_nomatch_image.inc`).
  Morgen/uebermorgen beeinflussen die Wahl nicht. Seit dieser Korrektur
  zeigt auch ein leerer heutiger Tag wegen fehlender oder veralteter Daten
  das Sitz-Bild; es ist keine Aussage ueber die Flugbedingungen. Ablauf (einmal pro
  Betreten, kein Neuzeigen bei Datenupdates, ntfy/Werbung behalten Vorrang)
  unveraendert.
- **Loeschen eingebauter Gelaende jetzt auffindbar.** Jede Zeile der
  Umkreisliste **"Gelände im Umkreis"** traegt nun wie Suche und Favoriten
  einen **Bearbeiten**-Knopf, der das Gelaende - angehakt oder nicht -
  direkt im Editor oeffnet; dort steht der jetzt rot markierte Knopf
  **Gelände löschen** mit namentlicher Rueckfrage. Backend (Tombstones,
  stabile IDs, atomares NVS, Export/Import) unveraendert aus flat.28.
- Keine Aenderung an Funkprotokollen, Radar, Widgets, OGN, DHV-XC, ntfy,
  Werbebild-Schalter, Backup-Format oder Partitionslayout.

## flat.28: Gelaende-Editor mit Loeschen, neues Seitenlayout, komplette Sicherung

- **Gelaende-Editor in der Karte "Fluggelände".** Jedes der 982 eingebauten
  Gelaende laesst sich vollstaendig bearbeiten (UTF-8-Name, Breite/Laenge,
  Hangstart/Schleppgelaende, Startrichtungs-Sektoren); eigene Gelaende
  lassen sich neu anlegen und sind sofort echte Datenbankzeilen fuer Suche,
  Umkreisliste, Beobachtung und Prognoseabgleich. Die Gelaende-ID ist die
  Identitaet und bleibt bei jeder Aenderung erhalten; neue Gelaende bekommen
  dauerhafte, kollisionsfreie IDs, die nie wiederverwendet werden. Die
  Basisdatenbank im Flash bleibt schreibgeschuetzt; gespeichert wird ein
  Overlay (bis zu 200 geaenderte, eigene oder geloeschte Gelaende) **atomar
  im NVS-Namespace `flat_sites`**: erst der bestaetigte Schreibvorgang
  aendert den wirksamen Datenbestand, Fehler (auch "Speicher voll") lassen
  den alten Stand mit klarer Meldung unangetastet. Grosse Arbeitspuffer
  liegen im PSRAM, nicht im internen RAM.
- **Gelaende loeschen.** Der Editor loescht einzelne Gelaende nach einer
  Rueckfrage mit Gelaendenamen dauerhaft aus dem wirksamen Datenbestand:
  eingebaute Gelaende ueber eine persistente Loeschmarke (die
  Flash-Datenbank bleibt unveraendert), eigene Gelaende behalten ihre ID als
  Loeschmarke, damit alte Verweise nie an ein anderes Gelaende binden.
  Geloeschte Gelaende verschwinden sofort aus Suche, Umkreisliste,
  Beobachtung, Favoriten und von der Displayseite; die gespeicherte Auswahl
  wird mit bereinigt. Wiederherstellen nur ueber den Import einer aelteren
  Sicherung.
- **Seite "Windprognose & Fluggelände" im Wetterbericht-Stil.** Drei
  Tagesspalten (heute/morgen/uebermorgen) mit je drei Zeitbaendern
  (FRUEH 9, MITTAG 12, ABEND 18 Uhr), pro Band Windrichtung und
  `Mittel/Boee` km/h der exakten Stunde. Treffer stehen mit fettem Namen und
  echter Entfernung (naechstes zuerst, sortiert nach ungerundeter Distanz)
  samt Kompassring des zugelassenen Startsektors (Norden fest oben, keine
  Buchstaben am Ring). Ein duenner Pfeil ganz ausserhalb des Rings auf der
  **Wind-kommt-aus**-Seite endet mit der Spitze am Ring und zeigt nach
  innen; er folgt dem **exakten Gradwert der Prognose** und rastet nicht auf
  Himmelsrichtungen ein. Passt nicht alles in die Uebersicht, bekommt jeder
  Tag eine eigene Seite mit denselben Baendern, bei Bedarf nummerierte
  Teilseiten ("Teil 1/2") - jedes passende Gelaende erscheint, nichts wird
  stillschweigend gekappt. Das Startbild erscheint nur beim Betreten des
  Bereichs. Leere Stunden nennen weiterhin den Grund; die Fusszeile
  (regionaler Vergleich, keine Flugfreigabe) bleibt.
- **Konfigurationssicherung jetzt wirklich komplett.** Export/Import
  umfassen zusaetzlich den ganzen eigenen Gelaende-Datenbestand
  (bearbeitete eingebaute, selbst angelegte und geloeschte Gelaende samt
  Loeschmarken), seitenweise uebertragen und beim Import erst nach dem
  letzten Teil in einem Schritt uebernommen - vor der
  Beobachtungsauswahl, damit eigene IDs beim Wiederherstellen existieren.
  Ein Import kann geloeschte Gelaende nicht versehentlich wiederbeleben.
  Alte Sicherungen ohne den neuen Abschnitt bleiben gueltig und lassen den
  Gelaende-Datenbestand unangetastet; fehlerhafte Abschnitte werden vor dem
  ersten Schreiben abgelehnt.
- Keine Aenderung an Funkprotokollen, Radar, Widgets, OGN-Karte samt
  Vorladen, DHV-XC, ntfy, Werbebild, Klickfenster oder Partitionslayout.

## flat.27: Fluggelaende-Datenbank, Windprognose & Fluggelände, Startbild

- **Eigene Fluggelaende-Datenbank aus der DHV-CSV.** Der unveraenderte
  Original-Upload `dhvgelaende_garmincsv_de.csv` (87.857 Bytes, 1616
  Datenzeilen) wird von `tools/generate_sites_db.py` deterministisch in eine
  schreibgeschuetzte Flash-Tabelle uebersetzt
  (`components/bdgs/display/sites_db.inc`, 982 Gelaende, 38.763 Bytes
  Nutzdaten). Regeln laut Nutzerentscheidung: nur GS-Gelaende (auch
  "GS und HG"), reine HG-Zeilen und Landeplaetze (LP) entfallen; SP mit GS
  wird **Hangstart** (551), GS ohne SP/LP wird **Schleppgelaende** (431).
  Namen bleiben unveraendertes UTF-8 (z. B. "Weingartshälde"), die
  Originalklassifikation steht als Kommentar neben jedem Datensatz. 4
  Gelaende ohne Richtungsangabe werden nie als passend gewertet, nur als
  "ohne Richtungsangabe" gezaehlt; 21 Gelaende sind Rundumstarter
  (Vollkreis-Angaben wie "NNO-N" an Flugplaetzen/Windenstarts). Die 16
  deutschen Kompasspunkte (N bis NNW, O statt E) werden als Sektoren von
  22,5 Grad verglichen; Bereiche laufen im Uhrzeigersinn und duerfen ueber
  Nord wickeln.
- **Startplatzhoehen und Ortsprognosen.** `dhvgelaende_elevation.csv` enthaelt
  971 Hoehen aus dem hochgeladenen DHV-KML-PDF (Export vom 13.12.2026,
  Git-Blob `5ac7e1cc50ad0d308f117f1d20e6b4badb9488e7`). Die Zuordnung erfolgte
  anhand identischer GPS-Koordinaten, bei abweichenden Hoehen zusaetzlich
  anhand identischer Namen. Fuer elf der 982 Gelaende fehlt eine eindeutige
  Hoehe. `tools/import_dhv_elevations.py` kann UTF-8-Text aus diesem PDF
  erneut zuordnen; `tools/generate_sites_db.py` uebernimmt die CSV anhand
  stabiler Gelaende-IDs in die Flash-Tabelle. Das alternative Werkzeug
  `tools/fetch_site_elevations.py` ersetzt die CSV durch Modellhoehen von
  Open-Meteo; Modellhoehen sind keine Vermessungswerte. Im WLAN-Editor
  koennen Hoehen abgefragt, geprueft und angepasst werden. Eine gespeicherte
  Hoehe wird bei der jeweiligen Ortsprognose mit Koordinaten an Open-Meteo
  uebergeben. Wind, Windrichtung und Boee eines Gelaendes sind unveraendert
  die 10-m-Werte dieser Antwort, je Stunde alle drei aus demselben Modell
  (ICON-D2, sonst ICON-EU); es wird nichts interpoliert und keine Boee
  ersetzt, ein unvollstaendiger Satz bleibt fehlend. Anzeige, Stundenwerte,
  Tagesgrenzen, Diagramm-Grundwind und ntfy verwenden dieselben Werte. Die
  Hoehe ist die Zielhoehe der Anfrage; der Wert bleibt der Wind einer
  Modell-Gitterzelle und ist keine punktgenaue Bestimmung fuer den
  Startplatz. Fehlt die Startplatzhoehe, wird kein Gelaendewind
  ausgewertet. Druckniveaus speisen nur die Hoehenwind-Diagramme. Ohne eigene Prognose ist ein gesondert mit `S` markierter
  Stationsersatz moeglich. Weder Modellwerte noch Stationsersatz sind eine
  Flugfreigabe.
- **Neue E-Paper-Seite "Windprognose & Fluggelände".** Direkt nach der
  Wolkenverteilung (vor OGN/DHV/Uhr) zeigt eine Seite alle drei Prognosetage
  untereinander: pro Tag die gemeldete Windrichtung, -staerke und Boee der
  Stunden 9/12/18 Uhr und darunter die passenden beobachteten Gelaende mit
  Entfernung (aufsteigend, naechstes zuerst), Art (Hangstart/Schlepp), Name,
  Startrichtungen und passenden Stunden. Grundlage ist ausschliesslich die
  **vorhandene Stationsprognose** (DWD/Open-Meteo) - es gibt keine neuen
  Wetterabrufe und keinen eigenen Zeitplan; neu gerechnet wird nur, wenn sich
  die relevanten Prognosefelder (Richtung/Staerke/Boee/Gueltigkeit/Datum),
  die Auswahl, die Grenzen oder die Stationsposition aendern
  (Fingerprint-Pruefung). Die Fusszeile stellt klar: regionaler
  Richtungs-/Staerkevergleich, **keine Flugfreigabe**. Ohne auswertbare
  Stunde nennt die Seite den Grund ("Wind/Böen zu stark", "Windgrenzen
  einstellen", "Prognose veraltet", ...) statt leer zu wirken.
- **Einstellungsbereich "Fluggelände"** als eigene Karte direkt unter
  **Display**: Seitenschalter, Umkreis (5-100 km, Standard 30 km),
  Checkboxliste aller Gelaende im Umkreis (naechstes zuerst, anfangs **keins**
  angehakt), Favoritensuche nach Namen (umlauttolerant, nur echte
  Datenbanktreffer lassen sich uebernehmen - Freitext legt nie ein
  Phantomgelaende an) sowie getrennte Grenzen **minimale/maximale
  Windstaerke und maximale Boee** in km/h. Ohne gesetzte Grenzen gibt es
  bewusst keine Vorschlaege ("Windgrenzen einstellen"); es gibt keine
  eingebauten "sicheren" Vorgabewerte. Stunden ohne Boeenwert gelten nicht
  als passend. Die Auswahl liegt im NVS (Namespace `flat_sites`) und wandert
  mit Export/Import der Konfigurationssicherung.
- **Fuenfsekuendiges Startbild.** Beim Wechsel auf die Fluggelaende-Seite
  (automatisch wie manuell) erscheint einmalig fuer fuenf Sekunden ein
  Vollbildfoto (Pilot beim Hangstart, `launch_sites_intro_image.inc`,
  erzeugt aus `docs/images/fluggelaende-startbild.png` ueber
  `tools/generate_advertising_image.py --symbol`), danach die eigentliche
  Seite. ntfy-Hinweise und das Werbebild behalten Vorrang; beim
  Weiterblaettern waehrend des Startbilds geht kein Tastendruck verloren.
  Das bestehende Werbebild und sein Schalter bleiben unveraendert.
- Keine Aenderung an Funkprotokollen, Radar, Widgets, OGN, DHV-XC, ntfy,
  Backup-Format oder Partitionslayout. Regen-/Schneegrenzen sind bewusst
  noch nicht enthalten (spaeter vom Nutzer zu definieren).

## flat.26: Karten-Vorladen, schnelleres Nachzentrieren, 525-ms-Klickfenster

- **Die OGN-Favoritenkarte laedt jetzt im Hintergrund vor.** Sobald ein
  frischer, darstellbarer OGN-Favorit vorliegt, beginnt der Kachelaufbau
  seiner Karte auch dann, wenn gerade eine andere Seite (Widget, Radar, Uhr,
  Station, Werbebild) oder eine ntfy-Nachricht angezeigt wird. Beim
  Umblaettern auf die OGN-Seite steht die fertige Karte damit in der Regel
  sofort bereit. Vorgeladen wird genau die Karte, die als naechste
  OGN-Anzeige an der Reihe waere (gepinnter Favorit bzw. erster/rotierender
  frischer Favorit); ohne frischen Favoriten, bei abgeschaltetem Display oder
  abgelaufener Position (180 s) gibt es weiterhin keinerlei Kartenabrufe.
  Eine falsche Karte kann nicht erscheinen: angezeigt wird nur ein fertiges
  Bild, dessen Ansicht exakt der aktuell angeforderten entspricht.
- **Nachzentrieren und Pilotwechsel in Kartennaehe kommen meist ohne neuen
  Download aus.** Nach fertigem Kartenaufbau laedt der sonst unbeschaeftigte
  Durchlauf den **direkten Nachbarkachelring** der Ansicht (maximal 16
  Kacheln) ueber eine gehaltene HTTPS-Verbindung vor. Verlaesst der Pilot den
  zentralen Bereich, setzt sich die verschobene Ansicht vollstaendig aus dem
  Cache zusammen; ein Host-Test weist dafuer **null neue HTTP-Anfragen** nach
  (zuvor mindestens eine neue Kachel samt TLS-Verbindungsaufbau).
- **Begrenzt und nachrangig:** Es gibt weiterhin **nur eine**
  Karten-HTTPS-Verbindung und keinen neuen Task. Der Ring einer Ansicht wird
  hoechstens einmal pro Kartengeneration geladen, Kachel fuer Kachel als
  einzelne Auftraege des serialisierten Netzwerkdienstes, zwischen denen
  OGN/APRS, ntfy, Wetter und Reconnects bedient werden. Ein belegter
  Netzwerkdienst oder OTA unterbricht das Vorladen sofort (Fortsetzung im
  naechsten Durchlauf), ein Dienstfehler beendet es fuer diese Generation
  still - ohne die 5-Minuten-Pause der sichtbaren Karte auszuloesen. Eine neue
  Ansichts-Anforderung bricht das Vorladen ueber den Generationszaehler ab;
  der sichtbare Kartenaufbau hat immer Vorrang und laeuft unveraendert zuerst.
- **Speicher:** Es wird derselbe PSRAM-Kachelcache mit unveraendert **64
  Kacheln** (je 8 KiB Pixel, maximal 512 KiB plus Ortslisten) genutzt;
  Nachbarkacheln belegen nur freie oder andere spekulative Plaetze und
  verdraengen **nie** die zuletzt aufgebauten Ansichten - auch nicht bei
  mehreren Favoriten. Kein zusaetzlicher interner RAM, kein zweiter Puffer,
  kein zusaetzlicher E-Paper-Refresh durch das Vorladen; waehrend einer
  anderen Seite wird nichts neu gezeichnet. Heap-/Laufzeitwerte am Geraet
  sind nicht gemessen; ein ungecachter Erstaufbau braucht weiterhin Internet.
- **Der Seiten-Taster akzeptiert langsamere Mehrfachklicks.** Die Klicks
  eines Doppel-/Dreifachklicks duerfen jetzt **jeweils bis zu 525 ms** (statt
  350 ms) auseinanderliegen; schneller bleibt natuerlich erlaubt. Ein
  erkannter Dreifachklick wirkt **sofort** mit dem dritten Klick, ohne die
  restliche Wartezeit. Einfach- und Doppelklick warten weiterhin das Fenster
  ab, damit kein weiterer Klick mehr dazukommt; Entprellung (30 ms),
  3-Sekunden-Langdruck und alle Navigationsbedeutungen sind unveraendert.

## flat.25: Schnellere OGN-Karte, OGN-Dashboardkarte, Werbeschalter beim Display

- **Die OGN-Favoritenkarte laedt deutlich schneller.** Alle fehlenden Kacheln
  einer Ansicht (maximal neun) laden jetzt in **einem Durchlauf** ueber **eine
  gehaltene HTTPS-Verbindung** (TLS-Handshake einmal pro Aufbau statt pro
  Kachel). Zuvor holte jeder Durchlauf genau eine Kachel mit eigenem
  TLS-Handshake und mindestens einer Sekunde Pause dazwischen; ein Aufbau mit
  neun Kacheln brauchte so grob 20-40 s, jetzt typischerweise wenige Sekunden.
  Faellt die gehaltene Verbindung zwischen zwei Kacheln weg, wird einmal still
  neu verbunden. Ein kurzzeitig belegter Netzwerkdienst oder laufendes OTA
  zaehlt nicht mehr als Dienstfehler mit 5-Minuten-Pause, sondern versucht es
  im naechsten Durchlauf erneut; echte HTTP-/Dienstfehler behalten die
  5-Minuten-Pause. Aufloesung, Kartendaten, Cache-/304-Verhalten, Zeitlimits
  und das 256-KiB-Antwortlimit sind unveraendert; alle Puffer bleiben im
  PSRAM, es kommt kein interner Puffer hinzu.
- **Neue Dashboard-Kaestchenkarte "OGN Favoriten"** neben Live traffic /
  Weather stations / Uptime: zaehlt die OGN-Favoriten, die das externe Display
  gerade aus OGN-Daten anzeigt (Position hoechstens 3 Minuten alt, nicht
  gleichzeitig selbst per Funk empfangen, keine doppelten Rufzeichen -
  dieselbe Zaehlung wie die OGN-Displayseiten). Sichtbar nur, wenn mindestens
  ein OGN-Favorit eingeschaltet ist; keine zusaetzliche Netzwerkabfrage, der
  Wert stammt aus dem vorhandenen Anzeige-Snapshot (zwei zusaetzliche Bytes
  interner statischer RAM, zwei kleine Felder im vorhandenen Status-JSON).
- **"Werbung anzeigen" ist in die Displayeinstellungen umgezogen**, als
  Haken direkt unter **Uhrseite anzeigen** (vorher Ja/Nein-Auswahl im
  WLAN-Bereich). Gespeichert wird mit **Display speichern**; ein
  WLAN-Speichern ist dafuer nicht mehr noetig und beruehrt die
  WLAN-Verbindung nicht. Die gespeicherte Wahl bleibt beim Update erhalten
  (weiter `disableAdvertising` in den Stationseinstellungen, Standard Ja);
  alte Sicherungen mit `showAdvertising` 0/1 aus dem WLAN-Bereich werden beim
  Import weiterhin uebernommen, fehlende Angaben behalten die gespeicherte
  Wahl. Ausloeser, Dauer und Bild des Werbebilds sind unveraendert.

## flat.24: Werbebild nach Seitenfreigabe und Automatik-Wechsel

- Nach der **Seitenfreigabe** (Langdruck ab drei Sekunden) und dem
  **Dreifachklick zur Automatik** zeigt das Display fuer ein Seitenintervall
  das eingebettete Werbebild (Gleitschirm-Wingover mit *Breezedude*- und
  *AJ976*-Schriftzug), gemessen ab fertig gezeichnetem Bild, und kehrt danach
  zur normalen Ansicht zurueck. Einzelheiten unten im Abschnitt zum Taster.
- Neuer Ja/Nein-Schalter **Werbung anzeigen** in den WLAN-Einstellungen
  (Standard **Ja**; bestehende Installationen bleiben aktiviert). Abschalten
  beendet auch ein gerade sichtbares Werbebild.
- Die Bildressource (48.000 Bytes, 800 x 480, 1 Bit) liegt im Flash der
  Programmdatei und wird reproduzierbar mit
  `tools/generate_advertising_image.py` aus `docs/images/werbung.png` erzeugt.
  Kein neuer Puffer, keine neue Schrift, kein neuer Task.

## flat.23: DHV-XC-Fluege nach Tagen klarer erkennen

- Die Anzeige verwendet echte Umlaute, unter anderem **„ältere“** statt
  `aeltere`; die vorhandenen Schriftzeichen genuegen.
- Eine **drei Pixel dicke Linie** trennt verschiedene Flugtage. Zwischen
  Fluegen desselben Tages bleibt die Linie einen Pixel duenn. Die dicke Linie
  waechst nach oben in den freien Raum, damit das schwarze Punktefeld darunter
  denselben Abstand behaelt und nicht mit ihr verschmilzt.
- Die Nummerierung beginnt **an jedem Flugtag bei 1**. Auf der zweiten Seite
  desselben Tages zaehlt sie dagegen weiter.
- **XC-Punkte stehen weiss auf schwarzem Grund**; fehlende Werte bleiben
  unbetont als `n.v.`. Alle sechs Fluege samt uebrigen Daten passen weiterhin
  auf eine Seite. Keine neuen Schriften, Datenpuffer oder Tasks.
- Speicher gegenueber flat.22 aus der Programmdatei: `.dram0.data` 28.684 und
  `.dram0.bss` 85.088 Bytes unveraendert, Display-Stack in der statischen
  Pruefung unveraendert 7.312 von 12.288. Keine Messung am Geraet.
- **Noch ohne Umlaute:** Fehlermeldungen des Abrufs (z. B. `Netzwerk
  beschaeftigt`) erscheinen auf der Seite weiter mit `ae/oe/ue`, weil
  dieselben Texte auch Status der Web-API sind.

Der Nutzer hat den DHV-XC-Abruf mit der richtigen Vereins-ID am Geraet
inzwischen als funktionierend bestaetigt. Die tatsaechlich verwendete ID
wurde nicht mitgeteilt; `12852` ist dadurch nicht bestaetigt. Das ist keine
neue Laufzeit-Heapmessung oder Stabilitaetsgarantie.

## flat.22: DHV-XC wartet auf langsame Antworten und benennt Verbindungsfehler

**Anlass:** Am Geraet zeigte flat.21 `DHV-XC HTTP -1: HTTP-Fehler`.
Der Abruf wurde inzwischen mit der richtigen Vereins-ID am Geraet bestaetigt
(siehe flat.23).

- `-1` war kein Status des Servers: Die Verbindung stand (Name, TLS,
  Zertifikat, Anfrage gesendet), aber es kam keine Antwort - entweder
  innerhalb von 5 s nichts, oder die Verbindung endete. flat.21 unterschied
  das nicht.
- **Behobener Fehler:** flat.21 gab nach einem einzigen 5-s-Schritt ohne Daten
  auf. flat.22 wartet in 5-s-Schritten weiter, bis die Anfrage 30 s gedauert
  hat (wie der Widget-Abruf); dazwischen wird der Funkempfang wie bisher
  bedient. Ein Test-Server, der erst nach 8 s antwortet, ergab mit flat.21
  genau die gemeldete Zeile und liefert mit flat.22 die Flugliste.
- **Nicht belegt** ist, dass der DHV-Dienst tatsaechlich so langsam war.
  Beendet stattdessen der Server die Verbindung, kann die Firmware das nicht
  beheben; sie meldet dann `DHV-XC: Verbindung endet ohne Antwort` mit den
  Codes der Uebertragungsschicht statt `HTTP -1`.
- Neue Meldungen ohne HTTP-Status: `Server per DNS nicht gefunden`,
  `Server nicht erreichbar`, `TLS-Handshake abgelehnt`,
  `keine Antwort des Servers nach 30 s`, `Verbindung endet ohne Antwort`;
  mit Status z. B. `DHV-XC HTTP 403: Zugriff verweigert`. Erklaerung:
  [DHV-XC, Fehlermeldung vom Geraet](docs/dhv-xc.md#fehlermeldung-vom-geraet-http--1).
- Die Anfrage stimmt Zeichen fuer Zeichen mit der offiziellen Komponente
  ueberein (neuer Test); der doppelte Schraegstrich bleibt, weil ihn auch der
  Browser sendet. Neu gesendet wird `Accept: application/json`.
- Die Vereins-ID ist davon unberuehrt: Der Fehler sagt nichts ueber `12852`.
- Speicher unveraendert gegenueber flat.21: `.dram0.data` 28.684,
  `.dram0.bss` 85.088 Bytes, keine neue Task, gleiche Stackwerte.

## flat.21: DHV-XC-Vereinsfluege und zwei Kartenkorrekturen

**DHV-XC ist eingebaut, aber nicht gegen den echten Dienst getestet; am
Geraet meldete flat.21 einen Fehler (siehe flat.22).** Aus der Buildumgebung ist kein DHV-Server erreichbar. Grundlage
ist die offizielle DHV-Web-Komponente `@dhvde/widgets` 1.1.4 (MIT): Die
Station stellt dieselbe oeffentliche Anfrage ohne Anmeldung
(`https://api.dhv.de/xc//fli/flights` mit `navpars` und `clubid`).

- WLAN-Menue, **Settings / DHV-XC**: **Mein Verein 1** und **Mein Verein 2**,
  je eine **Vereins-ID** (ganze Zahl, das `club`-Attribut des DHV-Widgets) und
  ein optionaler Anzeigename. Ein Verein allein genuegt. **Keine Namenssuche,
  keine fest eingebaute ID.**
- Je Verein eigene E-Paper-Seiten mit sechs Fluegen: der letzte Tag mit
  Fluegen, **hoechstens zwoelf** (zwei Seiten). Gab es mehr, erscheinen die
  zwoelf mit den meisten XC-Punkten und die Seite sagt `beste 12 von mehr`.
  Bei weniger als sechs wird mit aelteren Fluegen auf sechs aufgefuellt.
  Jeder Flug traegt sein Datum; Tage absteigend, darin Punkte absteigend.
- Je Flug: Pilot, Startplatz, XC-Punkte, XC-km, XC-Schnitt, Start-/Landezeit,
  Flugdauer; fehlende Werte als `n.v.`. Der **XC-Schnitt** ist von der Station
  berechnet (XC-km geteilt durch Flugdauer), keine Fluggeschwindigkeit; das
  Geschwindigkeitsfeld des Dienstes wird mangels belegter Einheit nicht benutzt.
- Der vom Dienst gelieferte Vereinsname steht im Status und auf der Seite,
  damit sich die ID pruefen laesst. Eine Antwort, die mehrere Vereine nennt,
  wird verworfen. Nach einem Fehler bleibt die letzte Liste mit Fehlertext.
- Die Seiten laufen ohne Empfang im Seitenwechsel mit und nach dem Freigeben
  aller Seiten; **bei Empfang wechseln weiterhin nur Radar und OGN**.
- Die vier Felder gehoeren zur Sicherung, mit eigener Speichergruppe und
  Bestaetigung erst nach dem NVS-Schreiben.

Die fuer den 1. Bamberger Gleitschirm Club e.V. genannte Nummer `12852`
stammt aus einer KI-Auskunft und ist **unbestaetigt**; sie ist nirgends im
Programm hinterlegt. Der ebenfalls genannte Parameter `numidaddress` kommt in
der offiziellen Komponente nicht vor und wird nicht gesendet.
Quelle, Feldbedeutungen, Grenzen und offene Punkte: [DHV-XC](docs/dhv-xc.md).

**Speicher** (aus der Programmdatei gegenueber dem neu gebauten Vorgaenger
`17c59f5`, keine Messung am Geraet): `.dram0.data` **28.684 -> 28.684**,
`.dram0.bss` **85.080 -> 85.088 Bytes** (zwei Zeiger). Keine neue Task, keine
geaenderte Stackgroesse. Dauerhaft im PSRAM kommt **ein Block von 3.864 Bytes**
fuer Einstellungen und beide Fluglisten hinzu; der Display-Datenblock waechst
von 48.080 auf 48.296 Bytes, der Snapshot von 14.320 auf 14.392.
Waehrend eines Abrufs liegen voruebergehend eine zweite Liste (1.740 Bytes),
die Antwort (hoechstens 131.072 Bytes) und die JSON-Auswertung im PSRAM, ohne
Ausweichen in den internen Speicher. Im Test gegen einen lokalen Server waren
das auf dem Pruefrechner rund 40 kB zugleich; TLS, WLAN und die
Zerstueckelung des Speichers am Geraet sind darin nicht enthalten.
Statische Stackpruefung der ausgelieferten Programmdatei (Bedarf von Groesse,
in Klammern das Buildprotokoll von flat.20): Display 7.312 von 12.288 (7.280),
Webserver 5.472 von 7.168 (5.440), Netzwerk 7.104 von 9.216 (7.104),
Widget-Dienst 16.160 von 24.576 (16.144); alle mit 20 % Reserve bestanden.
Das Pruefwerkzeug liefert fuer dieselbe Datei von Lauf zu Lauf leicht
schwankende Werte; genannt ist jeweils der hoechste aus zehn Laeufen. Nur der
Displaywert war in allen Laeufen gleich (+32 Bytes gegenueber flat.20), die
uebrigen kleinen Unterschiede sind kein gesicherter Mehrbedarf. Nach jedem Abruf
schreibt die Station Anfragen, Antwortgroesse und den internen Heap
vorher/nachher samt Tiefststand ins serielle Protokoll.

**Zwei Kartenfehler aus der Nachpruefung sind behoben:** Ein fehlgeschlagenes
Aktualisieren einer Kachel loeschte deren Ortsnamen, waehrend die Strassen im
Cache blieben; bestaetigte der Server die Kachel danach als unveraendert,
blieb sie ohne Namen. Ausserdem lief die Auswahl der Ortsnamen versehentlich
fuer jede der 352 Bildzeilen statt einmal.

## neobeta: Websocket-Puffer im PSRAM

Die beiden Websocket-Ringpuffer mit je 16 KiB und der Ausgabepuffer mit
8193 Bytes liegen jetzt gemeinsam in einem einmalig reservierten PSRAM-Block.
Damit entfallen 40.961 Bytes statischer interner RAM-Belegung; fuer die
Verwaltung bleiben wenige Zeiger intern. Ringkapazitaeten, maximale
Nachrichtengroesse, Clientzahl und die Schutzgrenze von 16 KiB bleiben gleich.
Task-Stacks, WLAN-Puffer und Funkverarbeitung werden nicht veraendert.

Der Start meldet `Websocket buffers: 40961 bytes in PSRAM`. Fehlt der
PSRAM-Block oder der Mutex, wird der Fehler protokolliert und der Webserver
nicht als gestartet gemeldet. Es gibt keinen Rueckfall auf internen RAM.
Ein Webserver-Neustart verwendet die bestehenden Puffer weiter.
Der tatsaechliche Gewinn beim freien internen Heap und dessen groesstem Block
muss am XIAO unter derselben Last verglichen werden; eine feste freie
RAM-Menge oder Absturzfreiheit ist damit nicht zugesichert.

## neobeta: RAM-sparende Watchdogs

`radio`, `net` und `house` melden sich beim ESP32-Task-Watchdog an und
bestaetigen ihren eigenen Fortschritt. Nach 120 Sekunden ohne Fortschritt
folgt ein Watchdog-Neustart mit Task-/Resetursache im seriellen Log.
Das laengere Zeitlimit beruecksichtigt die bestehenden HTTP-/TLS-Zeitlimits.
Sensor-Updates bestaetigen abgeschlossene Funk-Warteabschnitte und geschriebene
Downloadbloecke. Ein Aufrufer wartet weiter auf die separat ueberwachte
Netzwerk-Task; ein gehaltenes BOOT-Tastenereignis gilt nicht als Stillstand.
Normales Light Sleep, Funk-Nachtfenster und geplantes Deep Sleep bleiben erhalten.

Die bestehende Funk-Task liest hoechstens alle 30 Sekunden den RX-Zustand des
Moduls, ohne den Empfang neu zu starten. **Keine FANET-, FLARM- oder ADS-L-Pakete
zu empfangen ist kein Fehler**; auch CRC-/Dekodierfehler allein loesen keinen
Reset aus. Ausgewertet werden fehlgeschlagene Treiberbefehle/SPI-Zugriffe und
ein zweimal bestaetigter unerwarteter Nicht-RX-Zustand. Zuerst wird RX
wiederhergestellt, bei erneutem oder unvollstaendigem Fehler das Funkmodul
neu initialisiert, erst danach neu gestartet. Wiederherstellungen haben
mindestens 30 Sekunden Abstand; nach fuenf Minuten gesundem RX-Zustand beginnt
die Eskalation wieder bei der ersten Stufe. Deaktivierter Empfang, Funk-Schlaf
und Updates werden ausgenommen. Ursache und Stufen erscheinen im seriellen Log
und im Webkonsolenprotokoll.

Die Internetpruefung verwendet bei fehlender Breezedude-Antwort einen
unabhaengigen HTTP-Endpunkt. Ein einzelner Serverausfall fuehrt damit nicht zum
Internet-Neustart. Erst mehr als fuenf Minuten durchgehender Fehler beider
Pruefungen bei bestehendem WLAN und zuvor funktionierendem Internet zaehlen.
WLAN-Unterbrechungen, Updates und aktive SoftAP-Konfiguration unterbrechen
dieses Fehlerfenster; die bestehende WLAN-Wiederverbindung bleibt erhalten.

Es gibt keine neue Task, keinen neuen Stack und keinen Empfangs-Verlaufspuffer.
Die Funkueberwachung benoetigt zwoelf Bytes Zustandswerte; dazu kommen die
kleinen ESP-IDF-Watchdog-Eintraege fuer die drei bestehenden Tasks.
Die Wolkenschichtenseite zeigt nur **tief**, **mittel**, **hoch**, ohne
Hoehenangaben oder zusaetzlich gespeicherte Hoehenwerte.
Hardwarefehler und tatsaechlicher RAM-Verbrauch muessen weiterhin am XIAO
kontrolliert werden; Softwarepruefungen beweisen keine Absturzfreiheit.

## Von newbeta uebernommen: Empfang, Arbeitsteilung und Speicher

- Die Funk-Task kopiert APRS-Telemetrie in einen festen Ring mit zwoelf
  Eintraegen ohne String-Allokationen. Nur der Netzwerkdienst formatiert und
  sendet sie. Bei Ueberlast entfaellt der aelteste Eintrag; nach 30 Sekunden,
  bei Verbindungsverlust oder OTA werden wartende Meldungen verworfen.
  Verluste werden im Log und als **APRS telemetry lost** im Webmenue sichtbar.
  TCP-Schreibversuche enden nach insgesamt 250 ms, auch bei wiederholtem EAGAIN.
- HTTP-Weiterleitung verarbeitet hoechstens eine Meldung pro Durchlauf,
  mit mindestens 250 ms Abstand nach Erfolg und 30 Sekunden Pause nach Fehlern.
  OGN/APRS werden zwischen laengeren Netzwerkaufgaben bedient. Benachrichtigungen
  durch Funkpakete starten die periodischen Wartungsjobs nicht mehr vorzeitig.
  Einzelne synchrone HTTP-/DNS-/Verbindungsversuche koennen den Netzwerkdienst
  weiterhin bis zu ihrem Zeitlimit belegen, aber nicht mehr den APRS-Funkpfad.
- Die Geraeteinfo zeigt freien Speicher, Minimum seit Start und groessten
  freien Block fuer **internen RAM und PSRAM getrennt**. Der Websocket-Schutz
  achtet auf internen RAM statt auf die durch PSRAM verdeckte Gesamtsumme.
  Die Stackreserven von Display, Vorhersage, Widgets und ntfy erscheinen
  zusaetzlich zu den Kerndiensten im seriellen Speicherprotokoll nach der
  Startphase und stuendlich. Die Werte muessen unter Last am XIAO beobachtet
  werden; eine garantierte RAM-Reserve ist damit nicht nachgewiesen.
- Unveraenderte Displayinhalte werden nicht erneut uebertragen, nur weil sich
  die Kopfzeilen-Uhrzeit geaendert hat. **Stand** bezeichnet den letzten
  tatsaechlichen Bildaufbau. Sichtbare Datenalter, Ablaufen von Piloten,
  Seitenwechsel, neue Nachrichten und periodische Reinigungsrefreshs bleiben
  wirksam. Ein 64-Bit-Bildfingerabdruck benoetigt keinen zweiten Framebuffer.
  Widget-Downloads und SVG-Berechnungen werden einzeln im Rundlauf mit Pausen
  statt als zwoelffacher Aktualisierungsschub bearbeitet.

Funk-Zeitfenster, Modemparameter und Schriftgroessen bleiben unveraendert.
Die Empfangsautomatik umfasst jetzt alle Radar-Listen- und OGN-Pilotenunterseiten.
Diese Aenderungen sollen
Blockierungen und Lastspitzen verringern; sie sind keine Zusage fuer mehr
Funkreichweite oder ein Beleg fuer die Ursache eines konkreten Empfangsausfalls.

## Update auf 0.7.5

Uebernommen sind die Speicher- und Task-Optimierungen, der neue NTP-Client,
gemeinsamer FLARM-/ADS-L-Empfang nach EU-Zeitplan, Hoehen ueber Meeresspiegel,
strengere FLARM-Zeitpruefung und die schnelleren Sensor-Updates ueber LoRa.
Das Upstream-Release ist als **Beta** gekennzeichnet.

Radar, Dreiminuten-Flugspuren, Protokoll-/Zielfilter, Favoriten mit
Identitaetsverknuepfung, zwoelf SVG-Widgets, ICON-Vorhersage, ntfy,
Passwortschutz und Konfigurationsexport bleiben erhalten. Die bestehenden
NVS-Formate und die XIAO-Partitionstabelle sind unveraendert. Die feste
Pinbelegung mit LED GPIO21, BOOT GPIO0 und Display-BUSY GPIO44 wird nicht
durch die neue Upstream-Board-Erkennung ersetzt. Originale
Bodenstations-Updates bleiben gesperrt; Sensor-Updates bleiben verfuegbar.

**Achtung beim Installieren:** Das USB-Komplettimage enthaelt weiterhin leere
Datenpartitionen und loescht die gespeicherten Einstellungen. Vor dem Flashen
eine entsperrte Konfigurationssicherung exportieren und danach wiederherstellen.
Der Codeabgleich selbst loescht keine Einstellungen auf einem Geraet.

## USB flashen

Das fertig gebaute [USB-Testimage](firmware/usb/xiao-flat-all-in-one.bin)
liegt direkt im Repository unter `firmware/usb/`. Es wurde aus dem
Quellstand `ccc0b36` gebaut und meldet sich mit der Versionskennung
`0.7.5-flat.42-testneobeta3`. Dieser Teststand ergaenzt die optionale
Sonnenuntergangsschraffur und die zugehoerige Flugzeitbegrenzung. Die ntfy-
Uebersicht nennt die aktivierte Sonnenuntergangsoption ohne UTC-Zusatz; das
Gruppenbild zeigt die heute passenden Fluggebiete.
Gegenueber flat.41 kommen hinzu (siehe Abschnitt flat.42 oben): die sechs
Seitengruppen mit beschrifteten Gruppenbildern und Gruppenschaltern, die
Seiten **Heute Fluggelände** und **Vorausschau Fluggelände** mit
Wettersymbolen je Gelaende und Stunde, der Diagramm-Haken je Gelaende, die
Gruppe **Kompass Fluggebiete** mit Windrose und Gelaendeliste, das Oeffnen
und Schliessen einer Gruppe per Tastendruck von drei bis unter zehn Sekunden
und die Stationsuebersicht nur noch per Zehn-Sekunden-Druck. Das Werbebild
ist entfernt. Nach diesem Komplettflash sind alle Gruppen eingeschaltet.
Der Startplatzwind wird aus Modellwinden interpoliert, wo das moeglich ist;
die Boee bleibt der gemeldete Bodenwert. Es enthaelt auch die
**einseitige Hangstart-Windrose** mit Startbereichen an den Gelaendenamen,
zusaetzlichen Favoriten ausserhalb des Umkreises am aeussersten Ring und
deren echter Entfernung am Namen. Neu in flat.39: Die zuletzt geladene
Ortsprognose jedes Gelaendes bleibt bis zum naechsten erfolgreichen Abruf in
Gebrauch (`*` hinter dem Namen = nicht aktuell); nur Gelaende ohne eigene
nutzbare Prognose uebernehmen den aktuellen Bericht der Bodenstation (`**`).
Ortsprognosen ueberdauern keinen Neustart. Die Speicheranzeige unter
Settings unterscheidet fehlendes PSRAM von belegtem.
**Achtung: Der Komplettflash ab `0x0` loescht das NVS und damit alle
Einstellungen. Vorher im WLAN-Menue die Konfiguration exportieren und nach
dem Flashen wieder importieren.**
Enthalten sind auch
getrennte Hangstart-/Schleppfilter fuer die Tagesprognose sowie der
vollstaendige, revisionsgepruefte Gelaendeexport mit Ruecklesepruefung
nach dem Import. Ausserdem bleiben enthalten: die
**vollstaendige Umkreisliste mit Suchradius von 5 bis 300 km** und bis zu
120 gleichzeitig angehakten Gelaenden, die Korrekturen von flat.31,
**Windprognose & Fluggelände** mit einer lokalen Prognose pro Gelaende,
Dreitagesuebersicht und bei Ueberlauf Tages- und Fortsetzungsseiten,
Kompassring und exakt-gradgenauem Windpfeil, die **neuen Startbilder**
(Startfoto bzw. sitzender Pilot, Wahl nur nach HEUTE), das direkt aus der
Umkreisliste erreichbare **Gelaende-Loeschen**, weiterhin den
**Gelaende-Editor** (bearbeiten, anlegen, loeschen - persistent im NVS),
die um den Gelaende-Datenbestand erweiterte
Konfigurationssicherung, dazu die
Fluggelaende-Datenbank aus der DHV-CSV samt eigener Bildseite, den
Einstellungsbereich **Fluggelände** (Umkreis, Gelaendeauswahl, Namenssuche,
Windgrenzen), weiterhin das
Karten-Vorladen im Hintergrund samt Nachbarkachelring fuer schnelles
Nachzentrieren, das 525-ms-Mehrfachklickfenster des Seiten-Tasters, die
schnellere Kartenladung (alle fehlenden Kacheln einer Ansicht ueber eine
gehaltene HTTPS-Verbindung), die Dashboard-Karte **OGN Favoriten**, den in die
Display-Einstellungen verschobenen Haken **Werbung anzeigen** sowie
weiterhin neobeta samt
Websocket-PSRAM-Puffern und Watchdogs sowie die neue OGN-E-Paper-Karte und
die oben beschriebene Auslagerung der Displaydaten ins PSRAM.
Die unabhaengig gefundene PNG-Konvertierungsleckage bei Speichermangel ist
in diesem Image ebenfalls behoben.
Die Wolkenschichtenseite zeigt nur tief/mittel/hoch ohne Hoehenangaben.
Schriftgroessen, Ringkapazitaeten, Modemparameter und Empfangszeitfenster
bleiben unveraendert. Kartenabrufe benutzen bestehende Tasks; es gibt keine neue
Task und keinen zusaetzlichen Task-Stack.
Dieses Repository veröffentlicht den Code und das USB-Image des Teststands
`testneobeta3`.
`backup/ausgangsversion-2026-12-08` behaelt die Ausgangsversion flat.12.
Die kompakten Widget-/Favoriten-Editoren
des Ausgangsstands bleiben erhalten.
Im GitHub-Dateifenster **Download raw file** verwenden; die passende
[SHA256-Pruefsumme](firmware/usb/SHA256SUMS) liegt daneben. Das Image wurde
mit ESP-IDF 5.5.6 in GitHub Actions fuer ESP32-S3 gebaut (Lauf 50631534358,
Quellstand `ccc0b36eb4ac60103e83e1d941a36bf884d4908b`); es ist 8.388.608
Bytes gross und hat SHA256
`9b08fdf4bfc2367932705f400371b587b7904a6d241b60cbf176577f370f0f94`.
Die Anwendung darin belegt 2.522.304 Bytes der 2.621.440 Bytes grossen
App-Partition (99.136 Bytes frei).
Der Firmware-Build war erfolgreich. Nach einer Korrektur nur im Testcode liefen
die Hosttests sowie OGN- und Wetter-API-Livetests in Lauf 50632199832
erfolgreich. **Auf echter Hardware ist dieser Stand nicht geprueft:**
Tasterzeiten, Gruppenbilder und Bildwechsel auf dem E-Paper,
Live-Wetterabruf, Heap-Sicherheit und Dauerbetrieb sind nicht verifiziert.

Beim vorherigen Image flat.29 wurden **65 Host-Tests** einschliesslich der erweiterten Fluggelaende-Tests
(deterministische CSV-Konvertierung gegen die eingecheckte Datenbank samt
Byte-Pruefung des Original-Uploads, Sektor-/Richtungs-/Grenzwertmodell,
NVS-Persistenz/Suche/Cache gegen die echte Datenbank, Editor-Speichern/
Anlegen/Loeschen mit Neustart-Persistenz, Loeschmarken, ID-Vergabe,
Kapazitaets- und NVS-Fehlerpfaden, atomarem Overlay-Import sowie
Seitenrendering des neuen Layouts mit Kompass-Sektoren, exakt-gradgenauem
Windpfeil (60- vs. 75-Grad-Beispiel statt Einrasten), Ueberlauf-Teilseiten und
Startbild-Ablauf) und der sieben DHV-XC-Tests (Anfrage
zeichengenau wie die offizielle Komponente, langsame und ausbleibende
Antworten, Verbindungsfehler,
Feldbedeutung, Vereinsschutz, Auffuellen, Zwoelfergrenze, Cache/Fehler/NVS,
Webformular sowie der unveraenderte Abrufteil ueber echte HTTP-Verbindungen
gegen einen lokalen Test-Server), Karten-Geometrie, Datumsgrenze, TTL/
Privatsphaere, aller sechs Kartenfavoriten bei 30/60/120-s-Radarintervallen,
Cache/304, begrenzten/fehlerhaften HTTP-Antworten, PSRAM-
Fehlerpfaden, PNG-Dekodierung, Gzip/MVT-Strassen-/Ortsfilter, Pilotenkontrast
und aktiver Zeichenreihenfolge bei Ueberlappung (beide Arrayreihenfolgen),
Tools-Quellenvergleich, bestaetigtem Backup-Roundtrip und der bisherigen
Empfangs-/Displaylogik wurden ausgefuehrt. Navigation prueft den vollstaendigen
Radar-/Mehrpiloten-Autoumlauf, Vor-/Rueckwaertsfixierung, Lang-/Dreifachklick,
Wegfall der Auswahl sowie den weiter erreichbaren Radar-Wettereinschub.
Vektor-/Gzip-Fehlerpfade, die DHV-XC-Tests und die Displaytests zusaetzlich
mit Address-/UndefinedBehavior-Sanitizer geprueft; Web-JavaScript-Syntax geprueft. Tools im echten Browser mit
synthetischem FANET/FLARM-Mischpiloten und FLARM-only-Eintrag kontrolliert.
Stack-Budgets, Partitionsgroessen, 8-MiB-Komplettimage, eingebettete
Versionsnummer und Pruefsumme wurden ebenfalls geprueft.
Der OpenFreeMap-Endpunkt, OMT-Schema und Nutzung wurden anhand der
oeffentlichen Originalquellen abgeglichen; ein echter Kachelabruf war wegen
fehlender DNS-Aufloesung fuer `tiles.openfreemap.org` nicht moeglich.
HTTP-/Gzip-/MVT-Verarbeitung wurde mit Host-Fixtures getestet, nicht als
erfolgreicher Liveabruf ausgegeben.
Fuer DHV-XC gilt dasselbe: `api.dhv.de` war nicht erreichbar, geprueft wurde
gegen einen lokalen Test-Server mit erfundenen Fluegen, nicht gegen den Dienst.
**Am Board bestaetigt hat der Nutzer bisher nur, dass der DHV-XC-Abruf mit
flat.22 und der richtigen Vereins-ID Fluege anzeigt (flat.21 schlug dort
fehl). Das Seitenlayout von flat.23, das Werbebild von flat.24 und alles
Uebrige von testneobeta2 ist dort nicht geprueft; Heap und Dauerbetrieb sind
nicht gemessen.**
TLS verwendet PSRAM; CPU-Power-Down im Light Sleep ist
deaktiviert, normales automatisches Light Sleep bleibt aktiviert.
Fuer diesen PSRAM-Build fehlt weiterhin eine kalibrierte Messung
des internen Heaps am XIAO; das ist kein Nachweis fuer RAM-Sicherheit am Geraet.

Vor dem Komplettflash die Einstellungen exportieren und anschliessend
wieder importieren: Das Image ersetzt auch die Datenpartitionen.
Danach Standort und aktivierten FANET-Empfang einschliesslich Displayfilter
kontrollieren. Ein erfolgreicher Softwarebuild ersetzt keinen Empfangstest am Board.

Die GitHub Action **XIAO ESP-IDF firmware** erzeugt das ZIP-Artefakt
**xiao-flat-USB-firmware**. Daraus nur die Datei
**`xiao-flat-all-in-one.bin`** als Komplettimage verwenden:

1. Board ueber ein USB-Datenkabel anschliessen. Falls noetig BOOT halten,
   RESET kurz druecken und BOOT wieder loslassen.
2. Einen ESP-Web-Flasher in Chrome oder Edge oeffnen, zum Beispiel
   https://espressif.github.io/esptool-js/ .
3. Verbinden, **`xiao-flat-all-in-one.bin` bei Adresse `0x0`** auswaehlen und
   flashen; anschliessend neu starten.

Die Datei ist 8 MiB gross und enthaelt Bootloader, Partitionstabelle,
Boot-Auswahl, Anwendung und Web-Dateisystem. **`0x0` gilt ausschliesslich fuer
dieses Komplettimage, nicht fuer eine einzelne Anwendungsdatei.**
`SHA256SUMS` dient zur Pruefung der heruntergeladenen Datei.

Die Umstellung von Arduino auf ESP-IDF aendert die Flash-Aufteilung.
**Vorher Einstellungen exportieren; beim ersten Umstieg den gesamten Flash
loeschen und danach neu einrichten.** Jedes Flashen des Komplettimages loescht
WLAN-Zugang, Passwortschutz, Displayfavoriten und Sensor-Firmwarecache.
Ein vorhandener Arduino-Sketch ist keine aktuelle Firmware mehr; der alte
Stand bleibt in der Git-Historie erhalten.

Nach einer Neueinrichtung: WLAN **`BD-Groundstation`**, Standardpasswort
**`configureme`**, Weboberflaeche normalerweise **http://192.168.4.1/**.
WLAN-Zugang, Stationsname, Hoehe sowie exakte Laengen-/Breitenkoordinaten
eintragen. Danach AP- und Zugriffs-Passwoerter aendern.
BOOT beim Start setzt die Stations- und Displayeinstellungen zurueck.

**WLAN sichtbar, Browser meldet "Verbindung verweigert":** Im seriellen
USB-Monitor mit 115200 Baud nach RESET die Startausgabe pruefen.
`httpd_start failed: ESP_ERR_HTTPD_TASK` zusammen mit
`SPI transfer failed: ESP_ERR_NO_MEM` weist auf fehlenden internen RAM hin,
auch wenn mehrere MiB PSRAM frei sind. Die XIAO-Konfiguration legt normale
Heap-Allokationen bevorzugt in PSRAM ab und reserviert 64 KiB internen RAM
fuer Task-Stacks und DMA. Nach einem Firmware-Build mit diesen Einstellungen
das neue Komplettimage flashen; dabei werden gespeicherte Einstellungen
geloescht. Ein erfolgreicher Webserver-Start meldet `web server up`.
Die Displaymeldung zu WLAN, Uhrzeit und Stationskoordinaten verhindert
den Zugriff auf das WLAN-Menue nicht.

## Anschliessen

Nur **3,3 V**, gemeinsame Masse und kurze Leitungen verwenden.
Der Raspberry-Pi-HAT wird ueber Leitungen verbunden, nicht auf den XIAO gesteckt.

| E-Paper Driver HAT | XIAO-Anschluss | GPIO |
|---|---|---|
| VCC | 3V3 | - |
| GND | GND | - |
| CLK | D0 | 1 |
| DIN / MOSI | D1 | 2 |
| CS | D3 | 4 |
| DC | D4 | 5 |
| RST | D5 | 6 |
| BUSY | D7 / RX | 44 |

Der Funk bleibt auf SPI2: SCK 7, MISO 8, MOSI 9, CS 41, RESET 42, DIO1 39,
BUSY 40, RXEN 38; TCXO ueber DIO3 mit **1,8 V**, RF-Schalter ueber DIO2.
Das Display besitzt einen eigenen SPI3-Bus. USB ist die serielle Schnittstelle:
UART0 darf GPIO44 nicht als RX beanspruchen. GPIO43 ist wegen des ROM-UART-TX
**kein geeigneter Ersatz fuer BUSY**.

Die LED auf GPIO21 ist aktiv LOW. Eine Heltec-Batteriespannungsmessung gibt
es auf diesem Board nicht; deren Bedienelemente sind deaktiviert.

### Optionaler Seiten-Taster

Einen Schliesser-Taster zwischen **D2 / GPIO3 und GND** anschliessen.
Der Eingang verwendet den internen Pull-up und wird entprellt; keine
externe Spannung anlegen. GPIO3 ist ein ESP32-S3-Strapping-Pin: den Taster
beim Einschalten oder Reset nicht gedrueckt halten. BOOT auf GPIO0 behaelt
seine bisherigen Funktionen.

**Einmal kurz** blaettert eine Seite vorwaerts, **zweimal schnell** genau
eine Seite rueckwaerts. Die ausgewaehlte Ansicht bleibt fixiert und wird
weiter mit aktuellen Daten versorgt; automatische Listen-/Teilseitenwechsel
pausieren. Fuer Mehrfachklicks muessen die kurzen Druecke innerhalb von
jeweils 525 ms folgen. Einfach- und Doppelklick warten dieses
Erkennungsfenster ab; ein erkannter Dreifachklick wirkt sofort.

Neuer passender Radar- oder OGN-Favoritenempfang fuehrt automatisch zur
Empfangsanzeige, auch von einer vorher fixierten Widget- oder Wetterseite.
Bei Empfang umfasst der normale manuelle Umlauf nur die aktuell verfuegbaren
Empfangsseiten: alle Radar-Listenunterseiten und je eine Karte pro frischem
OGN-Favoriten, auch rueckwaerts direkt aus der Automatik. Manuelles Blaettern
fixiert die Auswahl, ohne die anderen Seiten freizugeben. Aktualisierte
Positionspakete oder eine geaenderte Favoritenreihenfolge loesen diese
Fixierung nicht; entfaellt der Pilot, folgt eine noch verfuegbare Empfangsseite.

**Drei bis unter zehn Sekunden halten und loslassen** gibt alle Seiten
frei und fixiert zunaechst die aktuelle Ansicht. Danach sind auch Widgets,
Wetter und die optionale Uhr erreichbar. Der Befehl wirkt beim Loslassen
(`PageButtonAction::AllPages`); **ab zehn Sekunden** erscheint stattdessen,
noch waehrend des Haltens, die Stationsuebersicht
(`PageButtonAction::Status`), und das Loslassen loest nichts weiter aus.
Auf einer Radar- oder OGN-Seite, die der Empfang selbst eingeblendet hat,
fuehrt der Drei-Sekunden-Druck auf das Gruppenbild Empfang (alle Seiten
freigegeben, kein Werbebild); dort schliesst der naechste lange Druck die
Gruppe. Die bewusste manuelle Auswahl waehrend Empfang
bzw. die Freigabe bleibt vor weiterem Pilotenempfang geschuetzt, bis die
Automatik wieder eingeschaltet wird.

**Gruppen:** Die Seiten sind zu den Gruppen Empfang, Wetterstationen,
Wetterbericht, Fluggelände und DHV-XC gebündelt. Jede Gruppe hat ein
Gruppenbild mit Name und Zustand in einem Balken am unteren Rand
(`renderGroupLabel`). Zeigt das Display ein Gruppenbild, öffnet oder
schließt der Druck ab drei Sekunden diese Gruppe, statt alle Seiten
freizugeben; es erscheint kein Werbebild. Seiten geschlossener Gruppen
entfallen manuell und in der Automatik, ihr Gruppenbild bleibt in beiden
Fällen. Die Hangstart-Windrose steht in der eigenen sechsten Gruppe
„Kompass Fluggebiete“ (`GROUP_COMPASS`, `compass_intro_image.inc`, Quelle
`tools/assets/compass-sites.png`) direkt nach der Gruppe Fluggelände und
nicht mehr in dieser. Alle Gruppenbilder (neu: Wetterstationen
`weather_stations_intro_image.inc`, Wetterbericht
`weather_intro_image.inc`) erscheinen in der Automatik einmal je Umlauf vor
den Seiten ihrer Gruppe; beim manuellen Blättern kommt das Bild einer
geöffneten Gruppe nach deren letzter Seite noch einmal. Eine geschlossene
Gruppe Empfang öffnet sich bei Empfang nicht von selbst; nur ihr Bild
wechselt zwischen Antenne allein und Antenne mit Pilot. Der Zustand liegt als ein Byte im NVS (`flat_display`/`groups`)
und übersteht Neustarts; er ist nicht Teil der Weboberfläche oder der
Einstellungssicherung. Eine sichtbare ntfy-Nachricht behält Vorrang.
Einzelheiten: `docs/benutzeranleitung.md`, Abschnitt „Gruppen öffnen und
schließen“.

**Dreimal schnell** aktiviert die Automatik. Bei Empfang wechselt sie nur
durch das Empfangsbild, alle Radar-Listenunterseiten und OGN-Piloten im
eingestellten Seitenintervall (das Bild einmal je Umlauf am Anfang der
Gruppe; ein beginnender Empfang zeigt sofort die Pilotenseite), sonst
zwischen den Gruppenbildern und den konfigurierten Widget-, Wetter- und
Uhrseiten. Nach einem Neustart startet die Automatik.
Eine sichtbare ntfy-Nachricht hat Vorrang. Halte den Taster mindestens
drei Sekunden, um sie zu bestaetigen und zur vorherigen Ansicht
zurueckzukehren; kurze Tastendruecke blaettern dabei nicht. Die bestaetigte
Nachricht bleibt ausgeblendet, eine neue Nachricht erscheint wieder.
Nach Neustart startet die
Automatik; geaenderte Seitenkonfigurationen koennen die manuelle Auswahl
aendern. Ohne angeschlossenen Taster bleibt die Automatik aktiv.
Das E-Paper braucht mehrere Sekunden pro Aktualisierung; Tastendruecke
waehrend eines Refreshs werden fuer die naechste Ansicht gesammelt.
Ein Folgedruck, der spaetestens nach 525 ms beginnt, bleibt Teil desselben
Mehrfachklicks, auch wenn seine Entprellung erst danach endet. Ein gehaltener
zweiter oder dritter Druck loest keinen vorzeitigen Einfach-/Doppelklick aus;
ein Druck von 3000 bis unter 10000 ms gilt beim Loslassen genau einmal als
Drei-Sekunden-Befehl, ab 10000 ms genau einmal als Zehn-Sekunden-Befehl.

Das fruehere Werbebild nach Seitenfreigabe und Dreifachklick ist entfernt
(siehe flat.42).

Die **Stationsuebersicht** gehoert zu keinem Umlauf: sie erscheint nur
nach einem Tastendruck von mindestens zehn Sekunden, **nie im automatischen
Seitenwechsel** und nicht durch Blaettern. Weiterblaettern verlaesst sie.
Sie zeigt WLAN-Name, Verbindung, RSSI und IP, Stations-AP, Firmware,
Standort, Versorgung und Schlafplan sowie die eingeschalteten Funkprotokolle,
deren letzte Paket-Signalwerte, Flugziele und empfangene Wetterstationen.
Displayfilter, Zeitprofil, Widgets, Vorhersage, Hintergrund und
Weiterleitungseinstellungen werden ebenfalls angezeigt; keine Passwoerter
oder Zugriffstoken. Flugziele zaehlen vor den Displayfiltern fuer drei Minuten,
verknuepfte Identitaeten einmal; Protokollzahlen koennen dasselbe Ziel enthalten.
Wetterstationen gelten fuer 15 Minuten als empfangen. Signalwerte beziehen
sich auf das letzte gueltige Paket je Protokoll, nicht auf die Funkreichweite;
ohne Paket in den letzten drei Minuten erscheint `--`. Die Seite wird auch
als manuelle Daueransicht weiter aktualisiert.

## Display

Unter **Settings / Display / Uhrseite anzeigen** laesst sich eine
Uhrseite ein- oder ausblenden; danach **Display speichern** waehlen.
Sie zeigt eine grosse analoge Uhr links sowie digitale Ortszeit (`HH:MM`)
und Datum (`TT.MM.JJJJ`) rechts. Ohne Empfang bleibt die Ansicht unbeschriftet;
bei Empfang erscheinen oben rechts die nachfolgend beschriebenen Hinweise.
Aktiviert erscheint sie automatisch im Seitenumlauf und ist auch manuell
erreichbar. In der Automatik haben Empfangsseiten und ntfy Vorrang.
Die Uhr verwendet die Stationszeitzone mit Sommer-/Winterzeit und wird
minutenweise aktualisiert; ohne gueltige Uhrzeit erscheinen Platzhalter
und keine Zeiger. Bei bestehenden Einstellungen und nach einem frischen
Flash ist die Uhrseite zunaechst aus, damit der bisherige Umlauf gleich bleibt.

Auf anderen Seiten zeigen kontrastreiche Abzeichen in der Kopfzeile
**OGN** mit den empfangenen Favoritennamen und **RADAR** mit der Zahl der
angezeigten Funkziele. Der OGN-Hinweis entfaellt auf Radar und OGN-Liste,
der RADAR-Hinweis auf dem Radar. Uhr und ntfy zeigen die Hinweise ebenfalls,
ohne ihre Inhalte zu ueberdecken. Lange Namenslisten werden mit `...`
gekuerzt; die OGN-Ansicht zeigt alle empfangenen Favoriten.
Abgelaufene OGN-Positionen verschwinden unveraendert nach drei Minuten.

Die OGN-Karte verwendet den oben beschriebenen serialisierten Kachelabruf;
es gibt keine neuen Tasks. Funkempfang, FANET-Dekoder, Funk-/Board-Pins,
Funkzeitprofile, NVS-Formate und Partitionsaufteilung bleiben auf dem
gesicherten Ausgangsstand. Beim manuellen Blaettern entfallen die
Radarseite ohne Funkziele und die OGN-Seite ohne frische Favoritenposition
(`manualRadarPage`, `manualOgnPage`); eine fixierte Seite bleibt dabei
stehen, weil `PageNavigation` die Auswahl mit den Empfangsseiten verschiebt.

- Nordorientiertes Radar mit automatischem Reichweitenwechsel, benannten
  Gleitschirmen und Flugzeugsymbolen; rechts adaptive Pilotenliste mit Seitenwechsel.
- Der zweite und vierte Entfernungskreis zeigen ihren Radius ab Bodenstation
  lesbar in Metern oder Kilometern; die Beschriftung folgt dem Autozoom.
- Gleiche Funkadressen werden ueber FANET, FLARM und ADS-L hinweg als **ein Pilot**
  dargestellt, mit der neuesten Position und gemeinsamer Flugspur.
  Unterschiedliche Adressen lassen sich ueber einen gemeinsamen Favoriten verknuepfen:
  `FANET:ABC123,FLARM:DEF456,ADSL:123456`.
  Name oder raeumliche Naehe allein fuehren nicht zur Zusammenfassung.
- **Gleitschirme am Boden werden bei FANET und FLARM als Fussgaenger dargestellt.**
  Explizites FANET-Walking funktioniert auch ohne zuvor empfangenen Flugzeugtyp.
  FANET-Bodenpakete enthalten keinen Flugzeugtyp; ein zuvor erkannter Typ bleibt
  deshalb erhalten. Ein unbekanntes Bodenobjekt wird nicht als Flugzeug erfunden.
- Flugspuren zeigen ausschliesslich die **letzten drei Minuten** gemessener
  Positionen, mit ungefaehr zehn Sekunden Abstand zwischen gespeicherten Punkten.
  Empfangsluecken innerhalb dieses Fensters werden geradlinig verbunden;
  diese Verbindung ist keine Messung des tatsaechlichen Flugwegs.
  Aeltere Punkte und Luecken ueber drei Minuten werden nie verbunden.
  Beim Landen endet die Flugspur.
- **Drei Minuten ohne neue Positionsmeldung:** Ziel verschwindet aus Radar
  und Pilotenliste, auch als Favorit. Ein neuer Empfang bringt es zurueck.
  Die sichtbare Umsetzung erfolgt beim naechsten Display-Refresh.
- Auf dem E-Paper ersetzen Internet-Widgets von Breezedude die empfangenen
  FANET-Wetterstationen. Deren Empfang, Weiterleitung und originale WLAN-Ansicht
  einschliesslich Luftfeuchte bleiben unveraendert.
- Ohne zum Displayfilter passende Ziele wechseln die konfigurierten Widgetseiten
  und optional Wetterbericht und
  Wolkenverteilung; standardmaessig alle 30 Sekunden.
- Aktualisierung etwa alle zehn Sekunden; regelmaessiger Vollrefresh gegen
  Geisterbilder. Eine Bildschirmaktualisierung dauert mehrere Sekunden.
  Fehlendes BUSY-Signal fuehrt zu einem begrenzten Fehler statt einer Endlosschleife.

Unter **Settings / Display** kann das Display abgeschaltet werden
(das letzte E-Paper-Bild bleibt physikalisch sichtbar). Der manuell eingebbare
Displaytitel gilt fuer Radar und Widgetseiten; leer bedeutet Stationsname.
Die Wetterseiten haben feste Ueberschriften: **Wetterbericht**
und **Wolkenverteilung**.
Umlaute, scharfes S und Gradzeichen werden als echte Glyphen dargestellt.
**Display-Hintergrund** waehlt **Weiss**, **Schwarz** oder **Im Wechsel** mit
kontrastierender Schrift fuer alle E-Paper-Seiten. Weiss und Schwarz bleiben
fest; Im Wechsel startet weiss und merkt Seitenwechsel fuer den naechsten
regulaeren Vollrefresh vor. Der automatische Vollrefresh erfolgt fruehestens
nach 180 Sekunden, nicht bei jeder Datenaktualisierung oder jedem Seitenwechsel.
Dazwischen verwendet die unterstuetzte V2-Revision Teilrefreshs; der Panel-Treiber
schaltet nach jedem Refresh die Hochspannung ab, ohne den RAM per Tiefschlaf zu
loeschen. Eine unveraenderte Nachricht wird spaetestens nach 24 Stunden erneuert.
Manuelles Aendern des Hintergrundmodus und Neustart koennen sofort einen Vollrefresh
ausloesen. Dies folgt den [Waveshare-Hinweisen](https://www.waveshare.com/wiki/7.5inch_e-Paper_HAT_Manual)
zu Teilrefresh, regelmaessigem Vollrefresh und abgeschalteter Panel-Spannung.
Eine Lebensdauer- oder Hardwaregarantie ist damit nicht verbunden.
Vorhandene feste Einstellungen
bleiben beim Laden erhalten. Ab **0.7.5-flat.5** bleibt die gewaehlte
Farbe auch beim Wechsel zwischen Voll- und Teilrefresh erhalten; eine
zusaetzliche Invertierung beim Teilrefresh ist entfernt. Das kurze Blinken
waehrend des Vollrefresh bleibt normal und ist kein Ansichtswechsel.
**Wetterbericht Zuhause: Ansicht** (so heisst der Wetterbericht der
Bodenstation in den Einstellungen; auf dem Display bleibt es bei
„Wetterbericht“) waehlt ein Symbol pro Tag mit Winddaten, drei Symbole
fuer morgens/mittags/abends oder beide Ansichten im Wechsel. Beide zeigen
Windrichtung, Grundwind und Boeen um 09:00, 12:00 und 18:00 Ortszeit.
Der Wechsel nutzt die konfigurierte Seitenwechselzeit; Radar hat weiter Vorrang.

FANET, FLARM und ADS-L sind einzeln oder beliebig kombiniert waehlbar.
Bei Mehrprotokoll-Piloten werden nur die ausgewaehlten Funkquellen zur Anzeige
herangezogen. Gleitschirme, Flieger/andere Luftfahrzeuge, Fussgaenger und sonstige
Bodenziele lassen sich ebenfalls unabhaengig auswaehlen. Gelandete Gleitschirme
zaehlen als Fussgaenger, andere bekannte Luftfahrzeuge bleiben Flieger.
**Nur Favoriten anzeigen** schliesst alle nicht favorisierten Ziele aus;
ohne eingetragene Favoriten erscheinen in diesem Modus keine Ziele.
Das ausgewaehlte Internet-Widget in der **Radaransicht** besitzt einen eigenen
Schalter; die eigenstaendigen Widgetseiten bleiben davon unabhaengig.
Alle Filter gelten gleichzeitig fuer Radar und Displayliste und aendern weder
Funkempfang noch Weiterleitung oder die originalen WLAN-Tabellen.
Keine ausgewaehlte Funkquelle oder Zielart bedeutet keine angezeigten Funkziele.

Unter **Display / Favoriten** sind sechs
geordnete Favoriten moeglich: `FANET:ABC123`, `FLARM:ABC123`, `ADSL:ABC123`,
sechsstellige Hex-Adresse oder exakter empfangener Name, plus optionaler Alias.
Die aufklappbare Uebersicht zeigt je Eintrag Namen, Adresse und OGN-Status
sowie die Anzahl eingerichteter Favoriten. Jeweils ein Eintrag ist zum Bearbeiten offen.
Mehrere Adressen desselben Piloten koennen in einem Feld kommagetrennt stehen,
hoechstens eine Adresse pro Protokoll.
Nur empfangene, aktuelle Favoriten werden oben festgehalten. Danach folgen
die uebrigen Ziele. Mit Radar-Widget stehen vier Listenplaetze zur Verfuegung;
bei vier oder mehr Favoriten blaettert die gesamte priorisierte Liste,
damit kein Ziel dauerhaft unsichtbar bleibt. Die Einstellungen werden getrennt in NVS gespeichert,
sind im Konfigurationsexport enthalten und benutzen den originalen Passwortschutz.

Pro Favorit ist optional **OGN fuer diesen Piloten abfragen** einstellbar.
Der Schalter steht direkt im jeweiligen Favoritenbereich.
Dazu das exakte OGN-Rufzeichen (`FNTABC123`, `FLRABC123`,
`ICAABC123` oder `OGNABC123`) angeben, nicht nur den Pilotennamen.
Die reine Empfangsverbindung zu `aprs.glidernet.org:14580` filtert diese Geraete
und funktioniert unabhaengig vom OGN-Uplink. Frische eigene Funkdaten haben
Vorrang, auch wenn Displayfilter sie ausblenden. OGN-Ziele werden nicht in das
Radar oder die Funk-/Weiterleitungstabellen eingespeist.

Die separate OGN-Liste zeigt Name, Online-Symbol, **letzte gemeldete Hoehe in
Metern MSL**, Meldungsalter und einen ausdruecklich gemeldeten Bodenstatus.
Fehlende Hoehe bleibt `--`; ohne eindeutige Flugstatusmeldung erscheint
**Flugstatus unbekannt**. Geschwindigkeit oder Steigen werden nicht zu einem
Flug-/Bodenstatus umgedeutet. Ohne neue Positionsmeldung bleibt der Eintrag
bis zu **drei Minuten ab Messzeit** sichtbar; dann verschwindet er. Nicht
empfangene Favoriten und geschuetzte OGN-Identitaeten werden nicht angezeigt.
Bei lokalen Piloten steht die Liste rechts unten, bei mehreren OGN-Favoriten
in Dreiergruppen. Ein eingerichtetes Radar-Widget wechselt dort mit der Liste
im eingestellten Seitenintervall. In der Automatik erscheint die OGN-Liste
als eigene Empfangsseite, gegebenenfalls im Wechsel mit dem Radar.
Ohne sichtbare OGN-Favoriten entfaellt sie im automatischen Umlauf und
beim manuellen Blaettern.

Format und Hoehenbezug folgen der
[offiziellen OGN-Protokollbeschreibung](https://github.com/glidernet/ogn-aprs-protocol/blob/main/Publishing_to_OGN.md).
Der Online-Status bedeutet eine frische Positionsmeldung, keine garantierte
Dauerverbindung und keine exakte Position in diesem Moment.

## Wetterstation widgets

Unter **Display / Wetterstation widgets** sind **zwoelf unabhaengige Eintraege**
moeglich. Die aufklappbare Uebersicht zeigt Stations-ID, Darstellung, Zeitraum
und die Anzahl eingerichteter Widgets; jeweils ein Eintrag ist zum Bearbeiten offen.
Jeder hat seine eigene Stations-ID, Ansicht mit/ohne Verlauf und
mit/ohne Windrose, Rueckschau
(30-360 Minuten in 30er-Schritten). Einheit und IANA-Zeitzone sind im vereinfachten
Editor ausgeblendet; gespeicherte Werte bleiben erhalten, neue Eintraege verwenden
km/h und `Europe/Berlin`. Schliessen klappt nur den Editor zu; **Display speichern**
uebernimmt weiterhin alle Displayeinstellungen gemeinsam.
Alle Widgets mit eingetragener ID erscheinen automatisch im Seitenwechsel;
ein zusaetzlicher Seiten-Haken entfaellt. Alle IDs sind anfangs leer; Beispielstationen
sind nicht fest in der Firmware hinterlegt. `47800` und `w47800` sind gleichwertig.

Ein bestimmter Eintrag kann rechts unten im Radar stehen. Die Pilotenliste
darueber blaettert; in der Automatik wechselt das Radar gegebenenfalls mit
der OGN-Favoritenansicht.
Ohne angezeigte Piloten erscheinen alle eingetragenen Widgets einzeln nacheinander
oder als Kacheln mit **bis zu vier Widgets je Seite**. Zwoelf Stationen ergeben
damit zwoelf Einzel- oder drei Kachelseiten. Der Wetterseiten-Schalter aktiviert
zusaetzlich den Wetterbericht und die Wolkenseite. Bei beiden
Wetterbericht-Ansichten sind es insgesamt drei statt zwei Wetterseiten.
**Display-Seitenwechsel** steht direkt in den Display-Einstellungen zur Auswahl:
10 bis 120 Sekunden in 10er-Schritten, standardmaessig 30 Sekunden. Die Auswahl
gilt fuer Widget-, Wetter- und Wolkenseiten ohne angezeigte Piloten; die
schonende Vollrefresh-Taktung ist davon unabhaengig.
Sind keine Widget-IDs eingetragen und ist der Wetterbericht ausgeschaltet, erscheint ein expliziter
Konfigurationshinweis statt einer unerwuenschten Ersatzseite.

Die Firmware laedt die originalen SVGs von `https://breezedude.de/widget/ID.svg`
ueber zertifikatsgeprueftes HTTPS und rendert sie mit eingebetteter Schrift.
Verlauf, Mittelwind, staerkste Boee und Windpfeile bleiben erhalten; Farben
werden nur in Flaechen fuer das Schwarz-Weiss-Panel gerastert. Schrift und
Zahlen bleiben durchgehend schwarz, Rahmen und Balkenkonturen sind schwarze
Linien. Die Ansicht ohne Verlauf blendet Zeitbalken lokal aus; Zeitraumwerte
und eine gegebenenfalls ausgewaehlte Windrose bleiben erhalten. Mausinfos/Links sind dort nicht
bedienbar. Internet, NTP-Uhrzeit und ausreichend freier **PSRAM** sind erforderlich.
Ein konfiguriertes, verwendetes Widget wird hoechstens einmal pro Minute geladen;
bei Fehlern folgt der naechste Versuch nach fuenf Minuten. Datenverbrauch
steigt mit der Widgetanzahl. Fehler und Cache-Alter werden sichtbar angezeigt,
ein mehr als 15 Minuten alter Abruf wird als **VERALTET** markiert.
Bei ausgeschaltetem Display erfolgen keine neuen Abrufe.

Die SVGs sind auf 256 KiB und begrenzte Elementanzahl/Verschachtelung beschraenkt.
Es werden ausschliesslich die fest eingestellten Breezedude-URLs abgerufen;
fremde eingebettete Bilder, Skripte und externe SVG-Ressourcen sind nicht erlaubt.
Der Widgetabruf folgt bis zu drei HTTPS-Weiterleitungen (301/302/303/307/308).
Zertifikatspruefung, SVG-Groessenlimit und das gemeinsame 30-Sekunden-Zeitlimit
bleiben aktiv; Weiterleitungen auf unverschluesseltes HTTP werden abgelehnt.
Die urspruenglichen Displayfavoriten und Filter aus NVS-Version 1/2 bleiben
beim Laden erhalten; die Widgets starten dabei unkonfiguriert.
NVS-Version 4 erhaelt auch die Widgeteinstellungen aus Version 3.
Bestehende Einstellungen und aeltere Web-Sicherungen verwenden als Standard
weiterhin Weiss und drei Wettersymbole pro Tag.

## Dreitagesvorhersage

Standort sind die gespeicherten GPS-Koordinaten der Bodenstation, nicht der
Browserstandort. Die Station benoetigt Internet und eine gueltige NTP-Uhrzeit.
HTTPS prueft das Serverzertifikat ueber das ESP-IDF-Zertifikatsbuendel.

Geländebezogene Abrufe behalten zusätzlich zwölf Stundenwerte von 09–20 Uhr
und die jeweiligen Höhenwinde in PSRAM. Die Profilhöhen 500/1.000/1.500/2.000 m
beziehen sich auf den Meeresspiegel, nicht auf die Startplatzhöhe. Unterhalb
des Geländes oder ohne umschliessende gültige Modellniveaus bleibt das Profil
leer; fehlende ICON-D2-Profilwerte dürfen aus ICON-EU kommen.
Nach den Geländeübersichten rotieren die Stundenseiten der angezeigten
Gelände mit eigener Ortsprognose **nur für den heutigen Tag**; morgen und
übermorgen bleiben auf die Übersicht beschränkt. Oben: Grundwind dünn durchgezogen,
Böen als sehr helles (1/16) umrandetes Rasterband, Höhenwind bei 500 m
gepunktet, 1.000 m kurz gestrichelt, 1.500 m lang gestrichelt und 2.000 m
Strichpunkt. Über jeder Stundenspalte steht das Wettersymbol des für dieses
Gelände und diese Stunde gemeldeten WMO-Wettercodes (Symbole des
3-Tage-Wetterberichts, nachts laut `is_day` Mond statt Sonne, `?` bei
fehlendem Code). Darunter:
Strömungspfeile je Stunde auf einer festen 0–2.000-m-Höhenachse, mit
schraffierter Fläche von 0 bis zur Startplatzhöhe und Bodenwind an der
Gelände-Oberkante. Sehr nahe Pfeilreihen werden innerhalb der Stundenspalte
leicht seitlich versetzt. Die Schraffur gehört nur ins untere Höhendiagramm.
Das freigegebene Fable-Layout nutzt gemeinsame Stundenspalten, die Legende im
oberen Rahmen und ein vergrössertes Höhendiagramm; die Windskala passt sich
an die vorhandenen Werte an. Ein direkt gerendertes 550-m-Beispiel steht in
der Benutzeranleitung neben dem grafischen Entwurf.
Das Band nutzt den gelieferten 10-m-Wind und die gelieferten Böen, dieselben
Werte wie die Auswertung des Geländes. Abgelaufene Stunden sind im
Wetterbericht (09/12/18-Uhr-Felder), in der Wolkenverteilung (nur die
Uhrzeit-Überschrift), auf **Heute Fluggelände** und in beiden Teilen des
Höhenwind-Diagramms schräg schraffiert (1/10 schwarz, hinter dem Inhalt),
nach Datum und Ortszeit der jeweiligen Prognose; ohne gültige Uhrzeit oder
Zeitzone wird nichts markiert. Stationsersatzdaten erzeugen keine geländebezogene
Stundenseite; fehlende Stunden unterbrechen die Kurven.
Der begrenzte Gelände-PSRAM-Zustand inklusive 144 Ortsprognosen und aller
Stundenseiten belegt im Hosttest 1.132.920 Bytes (vorher unter 200 KiB);
die drei Display-Snapshots werden ebenfalls grösser und bleiben in PSRAM.
Die Speichermessung am realen Board wird dadurch nicht ersetzt.

Alle Tageskennwerte der Stations- und Geländeprognosen werden ausschliesslich
aus 09–20 Uhr Ortszeit berechnet: zwölf erwartete Stunden, einschliesslich
beider Randstunden. Nächtliche Extremwerte gehen nicht in Tages-Maxima,
Temperaturspanne oder Niederschlagssumme ein. Die Übersichtstermine sind
09/12/18 Uhr; die Wolkenseite nutzt 09/11/13/15/17/20 Uhr.

**ICON-D2 reicht nur bis 48 Stunden.** Pro Stunde wird ein vollstaendiger
ICON-D2-Datensatz bevorzugt, fehlende Stunden kommen aus **ICON-EU**.
Jeder Tag zeigt eindeutig `ICON-D2`, `ICON-EU` oder `ICON-D2 + ICON-EU`.
Die drei lokalen Kalendertage zeigen Minimum/Maximum der Temperatur,
Niederschlagssumme und Wind-/Boeen-Maxima. Darunter stehen pro Tag drei
getrennte Abschnitte fuer morgens (09:00), mittags (12:00) und abends (18:00)
in Ortszeit, jeweils mit **eigenem Wettersymbol und Wettertext**
(zum Beispiel Nebel / Sonnig / Bedeckt). Dazu kommen Herkunftsrichtung als
Himmelsrichtung und Gradzahl, ein Pfeil in Stroemungsrichtung und **Grundwind/Boeen** in km/h
(zum Beispiel `3/10`), jeweils **10 m ueber Grund**.
Fehlende Windrichtungen werden nicht als Nordwind dargestellt; wenn noetig
stammen Richtung und Geschwindigkeit gemeinsam aus ICON-EU.
Unvollstaendige Tagesabdeckung, fehlende Daten, Abruffehler und veraltete
Vorhersagen werden nicht durch erfundene Nullwerte ersetzt.

Abruf normalerweise alle drei Stunden, bei Fehlern fruehestens nach fuenf Minuten;
nach Ortswechsel oder erneuter WLAN-Verbindung frueher. Bei abgeschaltetem
Display erfolgen keine neuen Abrufe. Nach drei Stunden gilt der Cache als
veraltet; Daten fuer einen vorherigen Stationsstandort werden nicht angezeigt.

### Wolkenverteilung

Die bisherigen Thermik- und Sichtseiten entfallen. Es werden keine eigene
Thermikhöhe und keine Modellsichtweite mehr berechnet oder abgerufen.

Das Wolkendiagramm zeigt die Modellbedeckung in tiefen, mittleren und hohen
Schichten für 09/11/13/15/17/20 Uhr Ortszeit. Mehr Rasterpunkte in Schriftfarbe
bedeuten mehr Bedeckung, **nicht optische Dichte oder physische Schichtdicke**. Die drei
Schichten sind keine punktgenauen Höhenbereiche. Als grobe Orientierung nach
der [Open-Meteo-Definition](https://open-meteo.com/en/docs) stehen **tief: bis ca.
3 km**, **mittel: ca. 3-8 km**, **hoch: ab ca. 8 km** an den Schichten.
Das sind Modellbereiche, keine gemessenen Höhen am Standort. Es wird keine genaue
Wolkenuntergrenze erfunden; fehlende Schichten sind schraffiert und mit `?`
markiert; bekannte 0 % haben die Hintergrundfarbe, 100 % die Schriftfarbe.
Die Wolkenseite zeigt vor **12 Uhr Ortszeit heute**, ab **12 Uhr den Folgetag**.
Sie wechselt nicht durch drei Kalendertage. Die Wetterbericht-Ansichten bleiben
unverändert. Der vorhandene Wetterseiten-Schalter schaltet alle gemeinsam;
NVS-Format und bestehende Sicherungen bleiben unverändert. Radar und ntfy
behalten Vorrang. Kein Nachweis für fehlende Vereisung, Turbulenz oder Gewitter.

Daten: **DWD / Open-Meteo**, CC BY 4.0,
https://open-meteo.com/en/docs/dwd-api .
Die kostenlose API ist fuer nichtkommerzielle Nutzung vorgesehen.
Die Produktion und der Live-API-Test benutzen denselben URL-Builder und
denselben Antwortgrenzwert von 192 KiB. Antwortpuffer und JSON-Allokationen
bevorzugen PSRAM; Speicherfehler bleiben sichtbar.

## ntfy-Nachrichten

Unter **Settings / ntfy-Nachrichten** werden HTTPS-Server, Thema und ein
optionaler Zugriffstoken mit Lese-/Schreibberechtigung konfiguriert.
**ntfy speichern** speichert unabhaengig von WLAN und Display.

- `2.wechsel.Alles Gute Zum Geburtstag`: zwei Stunden, jeweils 15 Sekunden
  Nachricht und aktuelle normale Ansicht im Wechsel.
- `1,5.dauer.Dein Text`: ausschliesslich den Text fuer anderthalb Stunden.
- `Stopp`: normale Anzeige fortsetzen. `Hilfe`: Befehlsanleitung anfordern.
- `Fluggelände heute`, `Fluggelände morgen`, `Informiere Favoriten`,
  `Favoriten stopp`: siehe flat.42, Nachtrag 4.

Die Station bestaetigt Befehle im selben Thema; markierte Rueckmeldungen
werden nicht erneut verarbeitet. Neue Texte ersetzen die vorherige Nachricht.
Neustart und erneutes Speichern der ntfy-Konfiguration beenden den Text;
alte Cache-Nachrichten werden nach dem Start nicht wiederholt.
Text maximal 1000 UTF-8-Bytes, schwarze Schrift auf weissem Grund.
Funkempfang und normale Ansichtsplanung laufen weiter.

Der Abruf verwendet kurze HTTPS-Polls mit Nachrichten-ID-Cursor und geprueftem
Serverzertifikat, normalerweise alle fuenf Sekunden. Fehler erscheinen in
der Statuszeile. Zugangsdaten sind in NVS gespeichert; der Token wird nur
entsperrten Websitzungen fuer die Sicherung ausgegeben.
Ein oeffentliches Thema ist kein Zugriffsschutz: Schreibberechtigte koennen
die Anzeige steuern. Geschuetztes Thema und WLAN-Zugriffsschutz verwenden.
Die [Benutzeranleitung](docs/benutzeranleitung.md#nachrichten-mit-ntfy-anzeigen)
enthaelt Einrichtung, Beispiele und Hinweise zu Schrift und Laufzeit.

## Selbst bauen

ESP-IDF **v5.5.6**, Ziel `esp32s3`, 8-MB-Flash. Das Projekt waehlt die
XIAO-Defaults und `partitions_xiao.csv` automatisch.

```sh
idf.py build
python tools/merge_firmware.py
git clone --depth 1 --branch v7.4.3 https://github.com/bblanchon/ArduinoJson.git host-deps/ArduinoJson
git clone --depth 1 --branch v3.5.0 --recurse-submodules https://github.com/sammycage/lunasvg.git host-deps/LunaSVG
python -m unittest discover -s tests
node --check www/app.js
```

Der Bildspeicher benoetigt 48.000 Bytes im octalen PSRAM, ohne internen Fallback.
Display-Snapshots, Queue-Nutzdaten und Flugspuren liegen ebenfalls im PSRAM.
Funk, Display und
Vorhersageplanung, Widget-Rendering und ntfy besitzen getrennte Tasks; alle
ausgehenden HTTP-/HTTPS-Abrufe laufen nacheinander im gemeinsamen Netzwerk-Task.
Ein laufendes Sensor-Update verschiebt neue Abrufe dieser Zusatzdienste.
Die Widgets benoetigen
zusaetzlich bis zu etwa 2,7 MB PSRAM fuer zwoelf Bildcaches. Beim ersten Build
laedt CMake den festgelegten SVG-Renderer samt Untermodul aus GitHub.
Der Build prueft ausserdem die Stackbudgets einschliesslich der Zusatz-Tasks.
Die neue Heapbudget-Pruefung besitzt nur einen auf Heltec ohne PSRAM gemessenen
Startverbrauch. Bei diesem XIAO mit PSRAM meldet sie deshalb ausdruecklich ein
fehlendes kalibriertes Budget statt eine nicht zutreffende Speicherfreigabe.
Interner Heap und Stackreserven muessen am Geraet unter Last gemessen werden.

### TLS-Speicherfehler auf dem XIAO

TLS verwendet explizit **PSRAM** (`CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`).
Der ESP-IDF-Standard verwendet dagegen ausschliesslich internes RAM: Dadurch
kann `Dynamic Impl: alloc(16749 bytes) failed` trotz mehrerer MB freiem PSRAM
auftreten. Die Diagnose-Abrufe pruefen deshalb freien PSRAM und dessen groessten
zusammenhaengenden Block, nicht den freien Gesamtheap. Zertifikatspruefung
und die normale TLS-Empfangsgroesse bleiben unveraendert.

`CONFIG_PM_POWER_DOWN_CPU_IN_LIGHT_SLEEP=n` vermeidet die zusaetzliche
DMA-faehige Retention-Allokation, die beim Start mit
`Failed to enable CPU power down during light sleep` scheitern kann.
DFS und automatisches Light Sleep bleiben aktiviert; lediglich das
zusaetzliche Abschalten der CPU-Stromdomaene entfaellt.
Eine bestehende `sdkconfig` uebernimmt geaenderte Defaults nicht automatisch.
Der Build bricht bei den alten Einstellungen frueh ab. Mit
`idf.py -DSDKCONFIG=sdkconfig.xiao-psram build` eine neue Konfiguration aus
den korrigierten Defaults erstellen; die bisherige `sdkconfig` bleibt erhalten.

Nach dem Flashen mindestens zwei Widget-Wiederholungen (mehr als zehn Minuten)
mit aktivem ntfy und Web-UI beobachten: keine TLS-Allokationsfehler,
Widget erfolgreich geladen und Funkempfang weiterhin aktiv.
Ein HTTP **401** der Breezedude-Diagnose ist dagegen eine separate
serverseitige Ablehnung des Geraeteschluessels; mehr RAM behebt sie nicht.
Die wiederkehrenden Zertifikatsmeldungen passen zu den kurzen ntfy-Polls.

## Herkunft und Lizenzen

Basis: Breezedude/BreezedudeGS, Tag V0.7.5. Die urspruengliche Lizenz
`LICENSE.txt` bleibt gueltig. Adafruit GFX 1.12.4 liegt unter BSD-Lizenz
(`components/gfx/license.txt`); der Header ist an die vorhandene native
Print-Kompatibilitaet angepasst, ohne BusIO-Abhaengigkeit. Der Waveshare-V2-Treiber stammt aus
waveshareteam/e-Paper, Stand `d28b3c4cfc78eef1c6cd6e6e3013654e449d2864`,
MIT-Lizenztext im Quellkopf; angepasst fuer ESP-IDF und begrenztes BUSY-Warten.
LunaSVG ist auf `83c58df8103dc7dca423dfd824992af94d49bed6` (v3.5.0)
einschliesslich PlutoVG festgelegt; beide MIT-Lizenzen liegen im Build-Download.
Die eingebettete Schrift **FlatWidgetSans** ist eine umbenannte, nicht gehintete
Teilmenge von Lato Regular/Bold aus google/fonts
`15e8fc68b03a0214ace8b52ca0153e1b597345ec` (Latin/Griechisch/Kyrillisch,
Interpunktion und Pfeile). Die SIL-OFL-Lizenz liegt unter
`components/widget_svg/fonts/OFL.txt`.
