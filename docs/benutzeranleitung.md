# Benutzeranleitung

Diese Anleitung erklaert die Bedienung, die Einstellungen im WLAN-Menue und die
Anzeigen auf dem Bildschirm. Die englischen Menuebezeichnungen stehen jeweils
dabei, damit du sie in der Oberflaeche wiederfindest.

Die beschriebenen Funktionen wurden erfolgreich getestet und funktionieren.

**Wichtig:** Die Anzeige ist eine Orientierungshilfe, kein Kollisionswarner
und keine Flugwetterberatung. Fehlende Ziele bedeuten nicht, dass die Umgebung
frei von Flugverkehr ist.

## Inhalt

- [WLAN-Menue oeffnen und Einstellungen speichern](#wlan-menue-oeffnen-und-einstellungen-speichern)
- [Die vier Hauptbereiche](#die-vier-hauptbereiche)
- [Station und WLAN einrichten](#station-und-wlan-einrichten)
- [Nachrichten mit ntfy anzeigen](#nachrichten-mit-ntfy-anzeigen)
- [Funkempfang und Datenfreigabe](#funkempfang-und-datenfreigabe)
- [Display, Filter und Favoriten](#display-filter-und-favoriten)
- [Das Radar verstehen](#das-radar-verstehen)
- [Bis zu zwoelf Wetterstation-Widgets einrichten](#bis-zu-zwoelf-wetterstation-widgets-einrichten)
- [Seitenwechsel ohne angezeigte Piloten](#seitenwechsel-ohne-angezeigte-piloten)
- [Wetterbericht lesen](#wetterbericht-lesen)
- [Windprognose & Fluggelände](#windprognose--fluggelände)
- [DHV-XC: Fluege des eigenen Vereins](#dhv-xc-fluege-des-eigenen-vereins)
- [Weitere WLAN-Funktionen](#weitere-wlan-funktionen)
- [Haeufige Fragen](#haeufige-fragen)

## WLAN-Menue oeffnen und Einstellungen speichern

1. Verbinde dein Handy, Tablet oder deinen Computer mit dem WLAN der Station.
   Nach einer Neueinrichtung heisst es **BD-Groundstation**, das anfaengliche
   WLAN-Passwort lautet **configureme**.
2. Oeffne im Browser **http://192.168.4.1/**. Ist die Station bereits in deinem
   Heimnetz, kannst du auch ihre dort zugewiesene Adresse verwenden. Die Adresse
   findest du bei Bedarf in der Geraeteliste deines Routers.
3. Waehle **Settings** fuer die Einstellungen. Bei gesetztem Zugriffspasswort
   zuerst **Unlock** waehlen und das Passwort eingeben.
4. Aendere die gewuenschten Werte und speichere sie. Warte auf die Bestaetigung
   oder eine Fehlermeldung.

**Getrennt speichern:** Station, WLAN, Datenfreigabe und
Funkempfang werden mit **Save** unten gespeichert. Displayeinstellungen,
Favoriten und saemtliche Widgets werden gemeinsam mit **Display speichern**
im Bereich **Display** gespeichert. Nachrichten-Einstellungen haben den
eigenen Knopf **ntfy speichern**. Nur das Aufklappen oder Wechseln einer
Seite speichert noch nichts.

**Discard** verwirft nicht gespeicherte allgemeine Einstellungen. Es ist kein
Rueckgaengig-Knopf fuer bereits gespeicherte Werte oder fuer den Displaybereich.
Nach geaenderten WLAN-Einstellungen kann die Verbindung abbrechen; verbinde
dich dann mit dem neu eingestellten WLAN erneut.

## Die vier Hauptbereiche

| Bereich | Was du dort findest |
|---|---|
| **Dashboard** | Empfangene Wetterstationen, Flugverkehr, Empfangsaktivitaet und Verbindungsuebersicht |
| **Tools** | Anzeige laufender Sensoraktualisierungen, Repeater-Auswertung und OGN-Meldungen |
| **Settings** | Station, WLAN, Datenfreigabe, Funkempfang, Nachtmodus, Display und Zugriffsschutz |
| **System** | Stationsstatus, Portalverknuepfung, Neustart sowie Sichern und Wiederherstellen der Einstellungen |

Die Kopfzeile und Hinweise zeigen unter anderem den Verbindungszustand.
**Read only** bedeutet, dass du ansehen, aber ohne Freigabe nichts aendern
kannst. Eine Freigabe gilt nur fuer begrenzte Zeit in diesem Browser.

## Station und WLAN einrichten

### Station

Unter **Settings / Station** traegst du Folgendes ein:

| Einstellung | Bedeutung |
|---|---|
| **Name** | Stationsname, 3-9 Buchstaben oder Ziffern; keine Leerzeichen |
| **Latitude / Longitude** | Genauer Standort der Station, nicht der Standort deines Handys |
| **Elevation (m MSL)** | Hoehe des Stationsstandorts ueber dem Meer |
| **Choose on map** | Standort auf der Karte auswaehlen und uebernehmen; die Kartenfunktion benoetigt Internet |

Der Standort bestimmt die Entfernungen im Radar und den Ort der
Wettervorhersage. Solange Name und Standort nicht vollstaendig eingerichtet
sind, bleiben bestimmte Empfangs- und Freigabeoptionen gesperrt. Beachte den
Hinweis im Menue.

### WiFi

**Network** und **Password** sind die Zugangsdaten des WLANs, ueber das die
Station ins Internet gelangen soll. Mit **Scan** suchst du verfuegbare Netze.
**Show** blendet ein Passwort voruebergehend ein.

Unter **Access point** legst du Name und Passwort des eigenen Stations-WLANs
fest. Dieses Passwort ist nicht dasselbe wie der Zugriffsschutz fuer
Einstellungen.

| Auswahl | Verhalten |
|---|---|
| **Access Point (AP) always on** | Das Stations-WLAN bleibt dauerhaft erreichbar |
| **Turn on the AP for 3 minutes ...** | Nach Neustart oder Tastenbetaetigung zeitweise einschalten; bei verbundenem Geraet bleibt es an |
| Keine dieser Optionen | Das Stations-WLAN oeffnet, solange keine Verbindung zum eingestellten WLAN besteht |

Die beiden Einschaltoptionen schliessen sich gegenseitig aus. Ein dauerhaftes
Stations-WLAN erhoeht den Stromverbrauch.

## Nachrichten mit ntfy anzeigen

Mit ntfy kannst du aus der ntfy-App oder ueber deinen ntfy-Server einen
Text auf den Bildschirm senden. Die Station bestaetigt den Empfang im
selben abonnierten Thema. Internet, eine gueltige Uhrzeit und ein
eingeschaltetes Display sind fuer die normale Nutzung erforderlich.

### Einrichten

Oeffne **Settings / ntfy-Nachrichten**, direkt unter **WiFi**.

| Einstellung | Was du eintraegst |
|---|---|
| **ntfy aktivieren** | Nachrichtenempfang ein- oder ausschalten |
| **Favoriten über ntfy informieren** | Favoriten beim ersten Auftauchen sowie bei Zustandswechseln automatisch im ntfy-Thema melden; standardmäßig aktiviert |
| **ntfy-Server** | Standardmaessig `https://ntfy.sh`, alternativ dein eigener HTTPS-Server; kein abschliessender Schraegstrich |
| **Abonniertes Thema** | Dein Themenname, maximal 64 Buchstaben, Ziffern, Bindestriche oder Unterstriche |
| **Zugriffstoken (optional)** | Bei einem geschuetzten Thema einen Token mit Lese- und Schreibberechtigung fuer dieses Thema |
| **Gespeicherten Token entfernen** | Den bisherigen Token loeschen; ohne diese Auswahl behaelt ein leeres Tokenfeld den gespeicherten Wert |

1. Abonniere in deiner ntfy-App denselben Server und exakt dasselbe Thema.
2. Trage die Angaben an der Station ein und waehle **ntfy speichern**.
3. Pruefe die Statuszeile. **ntfy verbunden** bestaetigt den erfolgreichen
   Abruf; Fehler bei Verbindung oder Rueckantwort werden dort angezeigt.
4. Sende **Hilfe** als Nachricht in das Thema. Die Station antwortet mit
   den verfuegbaren Befehlen.

**Zugriff schuetzen:** Jeder, der in das Thema schreiben darf, kann die
Anzeige steuern. Ein schwer zu erratender oeffentlicher Themenname ersetzt
keinen Zugriffsschutz. Verwende moeglichst ein geschuetztes Thema und
schuetze auch die WLAN-Einstellungen mit **Limit access**. Server, Thema
und Token muessen in der App und an der Station zusammenpassen.

### Befehle

| Nachricht an das Thema | Wirkung auf dem Display |
|---|---|
| `2.wechsel.Alles Gute Zum Geburtstag` | Zwei Stunden lang jeweils 15 Sekunden den Text, dann 15 Sekunden die aktuelle normale Ansicht zeigen |
| `1,5.dauer.Dein Text` | Anderthalb Stunden ausschliesslich den Text zeigen |
| `Stopp` | Die laufende Nachricht beenden und zur normalen Ansicht zurueckkehren |
| `Hilfe` | Eine Anleitung zu **allen** Befehlen (Text, Fluggelände, Favoriten) ins Thema zuruecksenden; die laufende Anzeige bleibt unveraendert |

Die Zahl vor dem ersten Punkt ist die Dauer in Stunden. Dezimalstunden
werden mit **Komma** geschrieben: `0,5` bedeutet 30 Minuten. Nach dem
ersten Punkt folgt **wechsel** oder **dauer**, nach dem zweiten der Text.
Weitere Punkte im Text sind erlaubt. Gross- und Kleinschreibung sind bei
den Befehlen und beim Modus egal.

![Beispiel: Geburtstagsnachricht im Wechsel mit der normalen Ansicht](images/bedienung-ntfy.png)

*Beispiel einer ntfy-Nachricht. Der Text erscheint schwarz auf weissem
Grund und wird je nach Laenge automatisch groesser oder kleiner gesetzt.*

Die Empfangsbestaetigung lautet **Nachricht erhalten, wird ausgefuehrt**.
Bei **Stopp** bestaetigt die Station die Rueckkehr zur normalen Ansicht.
Ungueltige Befehle werden mit einem Hinweis beantwortet. Eigene Antworten
loesen keine weiteren Befehle aus.

### Fluggelände per ntfy abfragen

| Nachricht an das Thema | Antwort im Thema |
|---|---|
| `Fluggelände heute` | Die ausgewählten Gelände mit passenden Stunden von heute |
| `Fluggelände morgen` | Dasselbe für morgen |

Auch `Fluggelaende heute` wird verstanden. Die Anzeige auf dem Display
bleibt unverändert. Beispiel einer Antwort (erfundene Werte):

```
Fluggelände heute, 15.11.2023
2 von 6 ausgewählten Geländen mit passenden Stunden.
Passend = Wind 10–30 km/h in Startplatzhöhe, Bodenböen bis 40 km/h, Wind aus einer Startrichtung.
Zeiten in Ortszeit des jeweiligen Geländes.
Bewertet wird 09 bis 20 Uhr; andere Stunden sind nicht verfügbar.
Die Werte sind stündliche Modellwerte ... keine Flugfreigabe.

Alpha (6 km, Start S-SSW)
3 passende Stunden · Ortsprognose von 07:50 Uhr
09–10 Uhr ⛅ Wolkig · SSW Wind 15 · Böen 23 km/h
10–11 Uhr 🌧️ Regen · S Wind 15 · Böen 23 km/h
14–15 Uhr ❓ Wetter unbekannt · S Wind 12 · Böen 19 km/h
15–16 Uhr ⛅ Wolkig · S Wind 14* · Böen 21* km/h
16–17 Uhr ❓ Wetter unbekannt · S Wind 16** · Böen 24** km/h
```

- **Zeichen an Wind und Böe:** ohne Zeichen = Wind in Startplatzhöhe;
  **`*`** = Bodenwind der Ortsprognose des Geländes statt Starthöhenwind;
  **`**`** = Wind, Richtung und Böe vom Wetterbericht des Stationsorts für
  dieselbe Stunde (nur wenn dieser nicht älter als drei Stunden ist);
  **`?`** = letzter geladener Wert, älter als drei Stunden (auch kombiniert,
  z. B. `14*?`). Die Nachricht des Geländes und die Übersicht erklären die
  vorkommenden Zeichen. Auch solche Stunden sind nach deinen Grenzwerten
  bewertet, aber unsicherer.

- **Passend** bedeutet dasselbe wie auf den Fluggelände-Seiten: Wind in
  Startplatzhöhe und Bodenböe liegen in deinen Grenzen und der Wind kommt
  aus einer Startrichtung des Geländes. Ist **Sonnenuntergang anzeigen**
  eingeschaltet, steht dies in der Übersicht vor dem Hinweis auf Regen oder
  Schnee. Ohne geladenen Sonnenuntergangswert wirkt die Einstellung noch nicht.
  Mit **Regen berücksichtigen** fallen Stunden mit gemeldetem Regen oder Schnee
  heraus. Das ist eine technische Auswahl, **keine Flugfreigabe**.
- Es werden nur passende Stunden aufgeführt, je Stunde mit Wettersymbol
  und -beschreibung, Windrichtung als 16-teilige Himmelsrichtung, Wind in
  Startplatzhöhe und Bodenböe. Die Werte sind stündliche Modellwerte der
  **Ortsprognose des jeweiligen Geländes**; sie gelten nicht zugesichert
  für die ganze Stunde. Der Wind vom Stationsort steht nur dort, wo das
  Gelände für die Stunde keinen eigenen Wind hat, und ist dann mit `**`
  gekennzeichnet.
- Reihenfolge wie auf dem Display: die meisten passenden Stunden zuerst,
  bei Gleichstand das nähere Gelände.
- Ausgewertet werden die Stunden **09 bis 20 Uhr**, andere Stunden liegen
  der Station nicht vor. Heute bereits vergangene Stunden entfallen; das
  steht dann in der Antwort.
- Jedes Gelände nennt die Uhrzeit seiner Ortsprognose; ist sie älter als
  drei Stunden, steht eine Warnung dabei. Die Zeiten gelten in der
  Ortszeit des jeweiligen Geländes.
- **❓ Wetter unbekannt:** Für diese Stunde wurde kein Wetterwert
  geliefert. Die Stunde ist dann nur nach Wind bewertet und wird nie als
  trocken bezeichnet.
- Stunden ohne Wind- oder Böenwert werden beim Gelände als nicht bewertet
  genannt.
- **Je Gelände eine eigene Mitteilung.** Die Antwort beginnt mit einer
  Übersicht (Datum, Zahl der passenden Gelände, Regeln, Ortszeit,
  Modellhinweis). Danach folgt für jedes Gelände mit passenden Stunden
  eine eigene Nachricht mit Name, Entfernung, Startrichtungen, Tag,
  allen passenden Stunden und der Zeile „Wind für Startplatzhöhe geschätzt,
  Böen wie gemeldet (Boden), Ortszeit. Modellprognose, keine
  Flugfreigabe.“ Alle
  Nachrichten einer Antwort sind durchnummeriert: **Mitteilung 1/7,
  2/7 …**
- **Hinweise** kommen am Ende als eigene Nachrichten, je Grund eine, mit
  den Namen der betroffenen Gelände: nur in bereits vergangenen Stunden
  passend, ohne eigene Ortsprognose, Ortsprognose ohne den gefragten
  Tag, ohne Startrichtungen in der Datenbank. Gibt es nichts davon, kommt
  kein Hinweis. Die Abfrage lädt selbst nichts nach; nach einem Neustart
  müssen die Ortsprognosen erst geladen sein.
- Gelände einer **Geländeart, die du in den Fluggelände-Einstellungen
  ausgeschaltet hast** (Hangstart oder Schlepp), werden nicht bewertet,
  nicht mitgezählt und nicht erwähnt.
- Passt ein einzelnes Gelände ausnahmsweise nicht in eine Nachricht, wird
  es an einem Zeilenende fortgesetzt; die Stücke heißen **Teil 1/2 dieses
  Abschnitts** und **Teil 2/2 von: <Name des Geländes>**. Es wird nichts
  weggelassen.
- Zwischen den Nachrichten wartet die Station eine Sekunde; meldet der
  ntfy-Server sein Sendelimit (HTTP 429), wartet sie je 30 Sekunden und
  setzt dann fort. Kann eine Nachricht trotz Wiederholungen nicht
  zugestellt werden, endet die Antwort dort mit **Antwort abgebrochen:
  Nachricht n von m konnte nicht gesendet werden (HTTP …)** (sofern der
  Server noch antwortet), und die Statuszeile der ntfy-Einstellungen
  nennt den Grund. Es folgt nie eine spätere Nachricht mit einer Lücke
  davor.
- **Viele Gelände = viele Nachrichten.** 20 Gelände ergeben über 20
  Nachrichten je Befehl. Öffentliche ntfy-Server begrenzen Nachrichten
  je Absender (ntfy.sh laut Voreinstellung des Servers: 60 auf einmal,
  danach eine alle 5 Sekunden, dazu ein Tageslimit); bei sehr vielen
  Geländen dauert die Antwort dann entsprechend länger.
- **Warum so kleine Nachrichten:** Der ntfy-Server nimmt zwar bis 4096
  Bytes an, kürzt aber den Text, den er als Push an die Apps weitergibt,
  schon ab etwa 1,5 kB – byteweise, auch mitten in einem Umlaut oder
  Symbol. Deshalb bleibt jede Nachricht der Station unter 1100 Bytes.
  Das gilt auch für `Hilfe` (kommt in zwei Teilen) und die
  Favoritenmeldungen.
  Während eine lange Antwort läuft, werden neue ntfy-Befehle und
  Favoritenmeldungen erst danach bearbeitet.

### Favoriten per ntfy beobachten

| Nachricht an das Thema | Wirkung |
|---|---|
| `Informiere Favoriten` | Nennt die jetzt empfangenen Favoriten und schaltet die Beobachtung ein; erneut gesendet, nennt sie den aktuellen Stand erneut |
| `Favoriten stopp` | Schaltet nur die Beobachtung aus. Die Nachricht auf dem Display beendet weiterhin `Stopp` allein |

Zu jedem jetzt sichtbaren Favoriten nennt die Station Name, Zustand,
Höhe, Quelle, Uhrzeit und Alter der Meldung, die Position und einen
OpenStreetMap-Link:

```
Anna: fliegend
Höhe 1834 m · Quelle Funk (FANET, FLARM)
Stand 14:03:12 Uhr, vor 8 s
Position 47.12345, 11.54321
https://www.openstreetmap.org/?mlat=47.12345&mlon=11.54321#map=15/47.12345/11.54321
```

- **Sichtbar** heißt: in den letzten drei Minuten per Funk (FANET, FLARM,
  ADS-L) oder über OGN empfangen, wie auf dem Display. Ist keiner
  sichtbar, sagt die Antwort genau das. Unsichtbare Favoriten werden nie
  mit alten Daten genannt.
- **Zustand** nur, wenn er gemeldet wurde: *fliegend*, *zu Fuß*, *am
  Boden* (mit FANET-Zusatz wie *gut gelandet* oder *braucht eine
  Mitfahrgelegenheit*). OGN meldet höchstens *am Boden*, sonst steht dort
  **Zustand nicht gemeldet**. Ohne gemeldete Höhe steht **Höhe nicht
  gemeldet**.
- **Danach** kommt eine Nachricht, wenn ein Favorit auftaucht oder sein
  gemeldeter Zustand wechselt – jeder Wechsel, ohne Wartezeit (die Station
  wertet etwa alle 5 bis 15 Sekunden aus). Wechselt ein Gerät seinen
  Zustand mehrfach kurz hintereinander, kommen entsprechend mehrere
  Nachrichten. „Zustand nicht gemeldet“ gilt nicht als Wechsel.
  Positionsänderungen allein lösen nichts aus.
- Erreicht eine Favoritenmeldung den Server nicht, wird sie beim nächsten
  Abruf mit den dann aktuellen Daten erneut erzeugt.
- Wer **weniger als 30 Minuten** nicht empfangen wurde und mit demselben
  Zustand wieder auftaucht, wird nicht erneut gemeldet. Ab 30 Minuten ohne
  Empfang wird er wieder gemeldet; ein anderer Zustand auch nach kürzerer
  Pause.
- **Eine Person, ein Favorit:** Zusammengeführt wird nur, was du im
  selben Favoritenfeld verknüpft hast – die Adressliste (z. B.
  `FANET:…,FLARM:…`) und das OGN-Rufzeichen dieses Feldes. Namen oder
  Nähe führen nie zwei Geräte zusammen. Passen mehrere empfangene Geräte
  auf einen Namens-Favoriten, wird das zuletzt empfangene genannt und
  darauf hingewiesen. Empfängt die Station einen Favoriten selbst per
  Funk, hat das Vorrang vor OGN.
- Der Kartenlink ist nur Text. Die Station ruft keinen Karten- oder
  Adressdienst auf.
- Die Beobachtung endet mit `Favoriten stopp`, einem Neustart, dem
  Ausschalten von ntfy oder dem Speichern der ntfy-Einstellungen. Sie
  braucht ein eingeschaltetes Display.

**Wer die Standorte sieht.** Die Station sendet die Antwort und die
Beobachtungsmeldungen in das eingestellte Thema, so wie es ist – mit dem
gespeicherten Token oder, wenn keiner eingetragen ist, ohne Anmeldung.
Sie prüft **nicht**, wer das Thema lesen oder beschreiben darf. Das gilt
auch für öffentliche Themen, die jeder ohne Anmeldung lesen und
beschreiben kann:

- **Jeder, der den Themennamen kennt und das Thema lesen darf, sieht die
  Standorte und Namen deiner Favoriten.**
- **Jeder, der in das Thema schreiben darf, kann `Informiere Favoriten`
  senden** und damit die Standortmeldungen einschalten (ebenso
  `Favoriten stopp`, `Fluggelände heute/morgen` und die Textbefehle).

Wenn du das nicht willst, schütze das Thema am ntfy-Server (bei ntfy.sh
das Thema reservieren und Lesen wie Schreiben auf angemeldete Nutzer
beschränken; auf einem eigenen Server den Zugriff für *everyone*
verweigern) und trage an der Station einen Token mit Lese- und
Schreibrecht ein. Ob das Thema geschützt ist, entscheidet allein der
Server; die Station zeigt dazu nichts an und stuft kein Thema als
„sicher“ ein.

| Lage | Verhalten |
|---|---|
| Einstellung **Favoriten über ntfy informieren** aktiv (standardmäßig) | Beobachtung nach Neustart oder Speichern der ntfy-Einstellungen wieder **ein** |
| Einstellung **Favoriten über ntfy informieren** inaktiv | Keine automatische Beobachtung; `Informiere Favoriten` kann sie weiterhin einmalig starten |
| `Informiere Favoriten` empfangen | Antwort mit Standorten, Beobachtung **ein** |
| `Favoriten stopp` empfangen | Beobachtung **aus** |
| Der Server lehnt das Senden ab (HTTP 4xx außer 429, z. B. 401/403 ohne Schreibrecht) | Kein weiterer Versuch für diese Nachricht; Statuszeile „Favoriten: ntfy-Server lehnt das Senden ab (HTTP …)“. Wurde so schon die Antwort auf den Befehl abgelehnt, bleibt die Beobachtung aus |
| Server nicht erreichbar, Serverfehler oder Nachrichtenlimit (429) | Wiederholung mit Wartezeiten; die Antwort auf den Befehl wird höchstens 15 Minuten lang nachgeholt, danach verfällt der Befehl |

Die Verbindung zum Server bleibt HTTPS mit Zertifikatsprüfung;
Umleitungen werden nicht verfolgt. Zugriffsregeln des Servers werden
nicht umgangen.

### Dauer, Schrift und Unterbrechungen

Ein neuer Textbefehl ersetzt die vorherige Nachricht. Nach Ablauf der
Stunden oder mit **Stopp** erscheint automatisch wieder die aktuelle
Radar-, Widget- oder Wetteransicht. Deren Einstellungen bleiben erhalten;
der Empfang laeuft im Hintergrund weiter.

Kurze Texte sind besser lesbar. Maximal **1000 UTF-8-Bytes** Text und
32 umgebrochene Zeilen sind moeglich; Umlaute zaehlen dabei mehr als ein
Byte. Zeilenumbrueche sind erlaubt. Umlaute werden als **ae, oe, ue**
beziehungsweise **Ae, Oe, Ue**, und scharfes S als **ss** dargestellt.
Andere Sonderzeichen und Emojis koennen als **?** erscheinen.

Die Station fragt neue Nachrichten normalerweise etwa alle fuenf Sekunden
ab; die Bildschirmaktualisierung benoetigt zusaetzlich Zeit. Bei
Verbindungsfehlern dauert der naechste Versuch mindestens 15 Sekunden.
Eine bereits empfangene Nachricht laeuft auch ohne Internet weiter;
neue Befehle und Bestaetigungen benoetigen die Verbindung.
Verspaetet zugestellte Texte werden nur fuer ihre verbleibende Zeit
angezeigt, bereits abgelaufene nicht mehr.

Ein Neustart, das Ausschalten von ntfy oder das erneute Speichern der
ntfy-Einstellungen beendet den laufenden Text. Alte Nachrichten von vor
dem Neustart oder der erneuten Aktivierung werden nicht nachtraeglich
ausgefuehrt. Bei ausgeschaltetem Display laeuft die Zeit trotzdem weiter;
das letzte sichtbare Bild kann wie ueblich stehen bleiben.

## Funkempfang und Datenfreigabe

### Radio protocols: was die Station empfaengt

Unter **Settings / Radio protocols** schaltest du **FANET**, **FLARM** und
**ADS-L** ein oder aus. FANET umfasst auch empfangene Wetterstationen.

Sind mehrere Verfahren eingeschaltet, verteilt sich die Empfangszeit.
Mehr Zeit fuer FLARM/ADS-L kann den Empfang von FANET-Wetterstationen und
FANET-Piloten verschlechtern. Unter **Radio time for FLARM / ADS-L** waehlt
**Sparing** einen sparsamen Anteil, **Balanced** einen mittleren und
**Priority** einen hohen Anteil.

**Nicht verwechseln:** Diese Schalter beeinflussen den tatsaechlichen Empfang.
Die spaeter beschriebenen Filter unter **Display** blenden dagegen nur
Anzeigen aus.

### Data sharing: welche Daten weitergegeben werden

| Einstellung | Wirkung |
|---|---|
| **Send data to an APRS server (OGN)** | Empfangene Wetter- und Trackingdaten an den eingestellten Dienst weiterleiten |
| **Server / Port** | Ziel der OGN-Weiterleitung; nur aendern, wenn du einen anderen Dienst verwenden moechtest |
| **Send FANET data to Breezedude** | FANET-Daten fuer Breezedude bereitstellen, unter anderem fuer Sensordetails und Sensoraktualisierungen |
| **Send GS diagnostics to Breezedude** | Regelmaessige Zustandsmeldungen fuer die Stationsuebersicht im Portal senden |
| **Send packet history** | Zusaetzliche Empfangshistorie fuer das Portal senden; erhoeht den Datenverbrauch |
| **Allow changes from the device portal** | Bestimmte Betriebsoptionen auch vom Portal aus aendern lassen |

Die Portal-Fernbedienung gibt keine Aenderung von WLAN-Zugangsdaten,
Zugriffspasswort, Stationsname oder Standort frei. Weiterleitungsschalter
bestimmen nicht, welche Wetterstationen als Internet-Widgets erscheinen.

### Power: Nachtmodus

**Night power saving** reduziert den Empfang zwischen Sonnenuntergang und
Sonnenaufgang. Nachts werden dann gezielt Wetterstationen beruecksichtigt;
FLARM, ADS-L und die Pilotenverfolgung stehen dabei nicht normal zur Verfuegung.
Den angezeigten Nachtzeitraum beachten. Fuer durchgehende Pilotenanzeige
diesen Modus ausgeschaltet lassen.

Ausgegraute Optionen, beispielsweise Batterieanzeige, Solarmodus oder
zeitgesteuertes Ausschalten, stehen in dieser Ausgabe nicht zur Verfuegung.

## Display, Filter und Favoriten

Oeffne **Settings / Display**.

**Display-Seitenwechsel** waehlt 10 bis 120 Sekunden in 10er-Schritten;
standardmaessig 30 Sekunden. Die Auswahl steht direkt bei den Displayoptionen
und gilt fuer Widget-, Wetter- und Wolkenseiten ohne passende Piloten.
Die Refresh-Schonung ist davon unabhaengig: Ein Seitenwechsel erzwingt keinen
zusaetzlichen Vollrefresh.

**Display-Hintergrund** bietet **Weiss**, **Schwarz** und **Im Wechsel** fuer
alle E-Paper-Seiten, auch Nachrichten und Widgets. Die Schrift nutzt die Gegenfarbe.
Weiss und Schwarz bleiben fest. Im Wechsel startet weiss und merkt einen
Seitenwechsel fuer den naechsten regulaeren Vollrefresh vor, fruehestens nach
**3 Minuten**. Nicht jeder Seitenwechsel erzwingt also einen Vollrefresh.
Dazwischen erfolgen Teilrefreshs; nach jedem Refresh wird die Panel-Hochspannung
abgeschaltet. Unveraenderte Nachrichten werden spaetestens nach 24 Stunden
erneuert. Eine manuelle Hintergrundwahl oder ein Neustart kann sofort einen
Vollrefresh ausloesen. Das kurze Schwarz-Weiss-Blinken
beim Vollrefresh ist weiterhin normal.

**Display aktiv** schaltet die laufende Bildschirmaktualisierung ein oder aus.
Nach dem Ausschalten kann das letzte Bild stehen bleiben. Das ist keine
aktuelle Anzeige mehr.

Unter **Gruppenbilder** hat jede der sechs Seitengruppen (Empfang,
Wetterstationen, Wetterbericht, Fluggelände, Kompass Fluggebiete, DHV-XC)
einen eigenen Schalter. **Ausgeschaltet erscheint die Gruppe gar nicht:
weder ihr Gruppenbild noch ihre Seiten.** Das ist etwas anderes als das
Schließen am Taster, bei dem das Gruppenbild stehen bleibt. Darunter stehen
unter **Inhalte und Uhr** die Schalter für den Wetterbericht Zuhause, die
Wolkenschichten und die Uhrseite. Mit **Display speichern** übernehmen.

- **Nach dem Update sind auf einem bereits eingerichteten Gerät zunächst
  alle Gruppen ausgeschaltet.** Das Display zeigt dann nur die Wolke (oder
  die Uhr, falls sie eingeschaltet ist), bis du die gewünschten Gruppen hier
  einschaltest und speicherst. Alle übrigen Einstellungen, die beobachteten
  Gelände und die Wetterstationen bleiben unverändert erhalten. Ein neues
  oder zurückgesetztes Gerät startet mit allen Gruppen eingeschaltet.
- **Gruppe Empfang ausgeschaltet:** Radar und OGN-Favoriten bleiben
  vollständig verborgen, auch während etwas empfangen wird; das Display
  springt dann nicht auf eine Empfangsseite. Die Empfangshinweise in der
  Kopfzeile der übrigen Seiten bleiben.
- **Kompass Fluggebiete** ersetzt den früheren Schalter „Hangstart-Windrose
  anzeigen“. Die früheren Schalter für das Bild vor den Fluggeländen und vor
  DHV-XC gibt es nicht mehr: Zu einer eingeschalteten Gruppe gehört immer
  ihr Gruppenbild.
- **Alles ausgeschaltet** (alle sechs Gruppen und die Uhr): Das Display
  zeigt nur eine einfache gezeichnete Wolke, ohne Text. Sie erscheint
  ausschließlich in diesem Fall, nicht bei nur geschlossenen Gruppen. Eine
  ntfy-Nachricht und die Stationsübersicht (Zehn-Sekunden-Druck) haben
  weiterhin Vorrang.

![Anzeige, wenn alle Gruppen und die Uhr ausgeschaltet sind](images/alles-ausgeschaltet.png)

Das frühere Werbebild gibt es nicht mehr, weder nach einem langen
Tastendruck noch im Seitenwechsel.

Der **Displaytitel fuer Radar und Widgetseiten** ist frei waehlbar. Leer
bedeutet: Stationsname verwenden. Die Vorhersageseite heisst unabhaengig davon
immer **Wetterbericht**.

### Funkquellen und Zielarten kombinieren

Unter **Funkquellen auf dem Display** kannst du FANET, FLARM und ADS-L einzeln,
zu zweit oder zusammen auswaehlen.

Unter **Zielarten auf dem Display** waehlst du unabhaengig davon:

- **Gleitschirme**
- **Flieger / andere Luftfahrzeuge**
- **Fussgaenger**
- **Sonstige Bodenziele**

Jede Kombination ist moeglich. Ein gelandeter, entsprechend erkannter
Gleitschirm erscheint als Fussgaenger. Andere Luftfahrzeuge werden durch die
Landung nicht automatisch zu Fussgaengern.

Es muessen immer alle ausgewaehlten Bedingungen passen. Sind keine
Funkquellen oder keine Zielarten angehakt, erscheinen keine Piloten auf dem
Display. Empfang, Weiterleitung und Dashboard werden durch diese Displayfilter
nicht abgeschaltet.

### Favoriten

Oeffne unter **Display / Favoriten** den gewuenschten Eintrag. Die Uebersicht
zeigt Namen, Adressen und den OGN-Schalterstatus; der Zaehler nennt die
eingerichteten Favoriten. Es ist jeweils ein Eintrag zum Bearbeiten geoeffnet.
**Eintrag schliessen** klappt ihn zu, ohne Aenderungen zu verwerfen.

Es gibt **sechs geordnete Favoriten**. Trage in **Adresse / Name** einen
empfangenen Namen oder eine Adresse ein, zum Beispiel `FANET:ABC123`.
Ein optionaler **Anzeigename** wie `Anna` ersetzt den angezeigten Namen.
Leere Favoritenfelder werden nicht verwendet.

Moegliche Adressformen sind `FANET:ABC123`, `FLARM:ABC123`, `ADSL:ABC123`
oder eine sechsstellige Hex-Adresse. Namen muessen genau mit dem empfangenen
Namen uebereinstimmen.

Sendet derselbe Pilot unter unterschiedlichen Adressen, kannst du sie in
einem Favoriten zusammen eintragen, beispielsweise
`FANET:ABC123,FLARM:DEF456,ADSL:123456`.
Pro Funkverfahren ist dabei eine Adresse moeglich. Gleiche Adressen werden
automatisch gemeinsam angezeigt; gleiche Namen allein reichen dafuer nicht.

**Nur Favoriten anzeigen** blendet alle anderen Ziele aus. Auch Favoriten
muessen empfangen werden und zu den ausgewaehlten Funkquellen und Zielarten
passen. Ohne passende Favoriten bleibt die Pilotenanzeige leer.

### OGN-Favoriten ohne eigenen Funkempfang

Auf der OGN-Favoritenseite steht links eine geografische
OpenStreetMap-Karte **direkt auf dem E-Paper**, rechts die Favoritenliste.
Die Karte zeigt ca. 10 x 10 km, Nord oben: **nur duenne Strassenlinien und
bis zu vier Ortsnamen**, bevorzugt groessere Orte. Keine Gebaeude,
Sehenswuerdigkeiten, Flaechenmuster oder Strassennamen. Lange Ortsnamen
werden gekuerzt, nicht unlesbar klein dargestellt. Schwarze Abzeichen mit
weisser Nummer und weissem Freiraum heben Piloten von den Strassen ab.
Ihre Nummer entspricht dem Namen rechts; Ortsnamen und Kartenhinweise
koennen das Abzeichen nicht ueberdecken. Der eingerahmte Favorit ist der
Mittelpunkt und liegt auch bei ueberlappenden Piloten **immer ganz oben**.
Im eingestellten Seitenintervall folgen automatisch alle Radar-Listenunterseiten
und jede frische OGN-Pilotenkarte; jeder weitere Umlauf beginnt mit dem
Empfangsbild. Weitere Piloten im Ausschnitt werden ebenfalls
markiert. Mit kurzem/Doppelklick direkt aus der Automatik vor-/rueckwaerts
blaettern und den gewaehlten Piloten fixieren; Dreifachklick startet wieder
die Automatik.

Internet, gueltige NTP-Uhrzeit und freier PSRAM sind erforderlich. Kacheln werden
sparsam nachgeladen und im RAM zwischengespeichert, nicht pro Positionsmeldung.
Alle fehlenden Kacheln einer Ansicht laden in einem Durchlauf ueber eine
gehaltene Verbindung; der erste Aufbau dauert damit meist nur wenige Sekunden
statt mehrerer Seitenwechsel. Sobald ein frischer Favorit empfangen wird,
laedt seine Karte bereits im Hintergrund, auch wenn gerade eine andere Seite
oder eine Nachricht angezeigt wird: Beim Umblaettern auf die OGN-Seite steht
die Karte dann sofort bereit. Danach werden in Ruhephasen die unmittelbaren
Nachbarkacheln der Ansicht vorgeladen, damit das Nachzentrieren auf einen
weiterfliegenden Piloten in der Regel ohne neuen Download auskommt. Dieses
Vorladen bleibt eng begrenzt (nur die aktuelle Ansicht plus ein Kachelring),
nutzt denselben Kachelspeicher im PSRAM und tritt hinter laufende Abrufe,
OTA-Updates und den Kartenaufbau selbst zurueck. Bei Fehlern steht ein
Hinweis auf der Karte; die Favoritenliste funktioniert weiter. Ohne Kartenabruf
steht dort keine erfundene Ersatzposition. Nach drei Minuten ohne neue
OGN-Position bzw. bei geschuetzten Identitaeten verschwindet auch der Marker.
Keine Karte jenseits der Web-Mercator-Grenze von ca. 85 Grad Breite.

Kartenquelle: [OpenFreeMap](https://openfreemap.org/), aufbereitet nach
[(c) OpenMapTiles](https://openmaptiles.org/), Daten der
[OpenStreetMap-Mitwirkenden (ODbL)](https://www.openstreetmap.org/copyright).
Der Dienst erhaelt die angeforderte Kartenregion und IP-Adresse, keine
Rufzeichen. Nach einem Neustart muessen Kacheln neu geladen werden.
Die OGN-Karte wurde zusammen mit dem Empfang und der Anzeige erfolgreich am
Geraet getestet. Sie ist keine Navigations- oder Kollisionswarnfunktion.

Aktiviere direkt im Bereich des betreffenden Favoriten **OGN fuer diesen Piloten
abfragen** und trage dessen **exaktes OGN-Rufzeichen** ein:
`FNTABC123`, `FLRABC123`, `ICAABC123` oder `OGNABC123`. Die sechs Zeichen nach
dem Praefix sind die Hex-Adresse des Geraets. Ein Name allein ist nicht
eindeutig. Speichere mit **Display speichern**. WLAN und gueltige NTP-Uhrzeit
sind erforderlich; der OGN-Uplink muss dafuer nicht aktiviert sein.

Eine separate **OGN FAVORITEN**-Liste zeigt nur solche Favoriten, deren frische
Position im OGN empfangen wurde und die nicht bereits lokal empfangen werden.
Sie erscheinen nicht als eigene Funkziele im Radar. Der Vorrang eigener
Funkdaten wird vor den Displayfiltern geprueft.

Neben dem Namen stehen ein Online-Symbol, die **letzte gemeldete Hoehe in
Metern ueber dem Meer (MSL)** und das Alter der Meldung. Das ist keine Hoehe
ueber Grund. Fehlende Hoehendaten bleiben `--`; keine Hoehe wird berechnet.
Ein expliziter FANET-Bodenstatus bzw. eine Boden-/Static-Meldung erscheint
mit Bodensymbol. Ohne eindeutigen Status steht **Online | Flugstatus unbekannt**:
Stillstand beweist nicht, dass jemand gelandet ist.

**Drei Minuten ab Messzeit ohne neue Position** ueberbruecken kurze
Empfangsluecken. Danach wird der Favorit entfernt, auch bei WLAN-Ausfall.
Favoriten ohne frischen Funk- oder OGN-Empfang erscheinen nicht als leere
oder Offline-Zeilen. Verspaetete Meldungen und geschuetzte OGN-Identitaeten
(No-Tracking/Stealth) werden nicht angezeigt.

Bei lokalen Piloten steht die OGN-Liste rechts unten mit bis zu drei Zeilen
je Teilseite. Ein dort konfiguriertes Wetter-Widget wechselt mit diesen
Teilseiten im eingestellten Seitenintervall. Zusaetzlich ist OGN eine eigene
Empfangsseite, gegebenenfalls im Wechsel mit dem Radar. Ohne sichtbare
OGN-Favoriten entfaellt sie im automatischen Umlauf und auch beim
manuellen Blaettern.
**OGN verbunden** im Einstellbereich
bezeichnet nur die Empfangsverbindung, nicht die Sichtbarkeit jedes Favoriten.

Quelle: [offizielle OGN-Protokollbeschreibung](https://github.com/glidernet/ogn-aprs-protocol/blob/main/Publishing_to_OGN.md).
Die Verbindung ist ein ungepruefter, unverschluesselter APRS-Empfang;
die Daten sind keine sicherheitskritische Flug- oder Kollisionsinformation.

## Das Radar verstehen

![Beispiel: Radar mit Pilotenliste und ausgewaehltem Wetter-Widget](images/bedienung-radar.png)

*Beispielanzeige mit erfundenen Pilotennamen und einer ausgewaehlten
Wetterstation. Die Werte sind keine Live-Auskunft.*

Die Station liegt in der Mitte. **Norden ist oben.** Die Entfernungskreise
zeigen Abstaende zur Station; jeder zweite Kreis ist beschriftet. Der
angezeigte Radius passt sich den Zielen automatisch an.

Symbole unterscheiden Gleitschirme, Luftfahrzeuge und Fussgaenger. Die
Flugspur zeigt nur die letzten drei Minuten empfangener Positionen.
Verbindungen zwischen einzelnen Punkten sind keine lueckenlose Messung des
tatsaechlichen Flugwegs.

Rechts steht die Pilotenliste. Je nach verfuegbarem Platz erscheinen Name,
Hoehe ueber dem Meer, Steigen/Sinken und Entfernung. In groesseren Zeilen
kommen Quelle, Alter, Geschwindigkeit und Kurs hinzu. `Zu Fuss` bezeichnet
ein Fussgaengerziel. Die Seitenanzeige zeigt, wenn die Liste blaettert.

Empfangene Favoriten stehen bevorzugt vorn. Ist rechts unten ein Widget
eingeschaltet, bleiben darueber vier Listenplaetze. Fuellen Favoriten diese
Plaetze, blaettert die gesamte priorisierte Liste, damit weitere Ziele
trotzdem sichtbar werden.

**Nach drei Minuten ohne neue Positionsmeldung verschwindet ein Ziel** aus
Radar und Liste, auch ein Favorit. Es erscheint bei neuem Empfang wieder.
Erst wenn kein passendes Ziel mehr angezeigt wird, beginnt der eingestellte
Wechsel zu Widgets oder Wetterbericht.

## Bis zu zwoelf Wetterstation-Widgets einrichten

Oeffne unter **Display** das Untermenue **Wetterstation widgets**.
Es gibt **Widget 1 bis Widget 12**. Alle Eintraege sind voneinander unabhaengig;
keine Beispielstation ist fest vorgegeben.
Die Uebersicht zeigt Stations-ID, Darstellung und Zeitraum; der Zaehler nennt
die eingerichteten Widgets. Zum Bearbeiten wird jeweils ein Eintrag aufgeklappt.

### Ein Widget ausfuellen

1. Waehle den Anbieter **Breezedude**, **Holfuy** oder **Windbird**.
2. Trage die numerische Stations-ID ein. Bei Breezedude ist auch ein
   fuehrendes `w` moeglich.
3. Stelle bei Breezedude Darstellung und Zeitraum ein.
4. Klicke **Display speichern** und pruefe die Bestaetigung.

Jeder Eintrag mit ausgefuellter Stations-ID erscheint automatisch im
Seitenwechsel, wenn keine lokalen Piloten angezeigt werden.
Ein zusaetzlicher Seiten-Schalter ist nicht erforderlich. Eine leere ID
entfernt das Widget; die Auswahl des Radar-Widgets ist davon unabhaengig.

| Einstellung je Eintrag | Bedeutung |
|---|---|
| **Anbieter** | Breezedude, Holfuy oder Windbird |
| **Stations-ID** | Gewuenschte Station; leer bedeutet unbenutzter Eintrag |
| **Darstellung** | Bei Breezedude: Windverlauf, Windverlauf mit Windrose, aktueller Wind ohne Verlauf oder Windrose ohne Verlauf |
| **Zeitraum (Minuten)** | Bei Breezedude: Rueckblick von 30 bis 360 Minuten in 30-Minuten-Schritten |

Holfuy- und Windbird-Widgets zeigen die aktuelle Messung mit Wind, Boee,
Richtungspfeil und Messzeit, ohne Verlauf. Die Messdaten werden
normalerweise alle fuenf Minuten abgerufen; bis zu fuenf Holfuy-Stationen
werden dabei zusammen abgefragt. Der Pfeil zeigt, **wohin** der Wind weht;
bei fehlender Richtung bleibt er leer. Die Messzeit verwendet die Ortszeit der
Bodenstation, die aus deren Standort geschaetzt wird. Bei einer mehr als
15 Minuten alten Messung erscheint **VERALTET**, auch wenn der Internetabruf
erfolgreich war. Die Werte sind
Messungen der ausgewaehlten Station und keine Flugfreigabe.

Holfuy: Daten von [Holfuy](https://holfuy.com/), Stationsseite
`https://holfuy.com/en/data/` gefolgt von der Stations-ID.
Windbird: Daten von den Mitwirkenden des [OpenWindMap-Windnetzes](https://openwindmap.org/).
Die Nutzungsbedingungen des jeweiligen Datenanbieters beachten.

Einheit und IANA-Zeitzone werden im vereinfachten Editor nicht angezeigt.
Vorhandene Werte bleiben beim Speichern erhalten; neue Eintraege verwenden
km/h und `Europe/Berlin`. **Eintrag schliessen** und **Widgets schliessen**
klappen nur die Ansicht zu. Gespeichert wird weiterhin mit **Display speichern**.

Bei Breezedude kannst du Verlauf und Windrose fuer jeden Eintrag unabhaengig ein- oder
ausblenden. Ohne Verlauf bleiben die aktuellen Werte und gegebenenfalls die
Windrose sichtbar. Durchschnitt, Boeenspitze und Windrose beziehen sich
weiterhin auf den eingestellten Zeitraum.

Du kannst zwoelf verschiedene Stationen oder dieselbe Station mehrfach mit
unterschiedlichen Darstellungen einrichten. Ein Eintrag ohne ausgefuellte ID
wird nicht angezeigt. Zum Entfernen die ID leeren; ist der Eintrag als
Radar-Widget ausgewaehlt, gleichzeitig dort einen anderen Eintrag oder
**Kein Radar-Widget** waehlen.

### Was das Breezedude-Widget zeigt

![Beispiel: eine Wetterstation auf einer eigenen Seite](images/bedienung-widget.png)

*Original-Widget der Beispielstation 47800. Andere IDs sind frei waehlbar;
die abgebildeten Messwerte sind nicht aktuell.*

Die grosse Zahl zeigt den aktuellen Wind. Daneben stehen unter anderem
Durchschnitt und staerkste Boee fuer den gewaehlten Rueckblick.
Die Balken zeigen den mittleren Wind je Zeitraum, ihre helleren Aufsaetze
die Boeenspitzen. Pfeile zeigen, **wohin der Wind weht**. Ein blasser Pfeil
weist auf stark wechselnde Windrichtung hin.

Die zusaetzliche Windrose zeigt die Herkunftsrichtungen der Messungen;
aeltere Messungen erscheinen blasser. Farben der Internetdarstellung werden
auf dem Display durch Schwarz-Weiss-Abstufungen dargestellt. **Schrift und
Zahlen sind immer durchgehend schwarz**, ohne graue Rasterung. Grautoene
werden nur fuer Flaechen verwendet; Rahmen und Balkenkonturen sind duenne
schwarze Linien. Eine Anzeige
durch Beruehren oder mit der Maus gibt es auf dem Display nicht.

**Messalter und Abrufalter sind nicht dasselbe:** Die Zeitangabe im Widget
bezieht sich auf die Messung der Wetterstation. **Abruf vor ...** unter dem
Widget beschreibt, wann die Station das Widget zuletzt aus dem Internet
geladen hat. Ein frischer Abruf macht eine alte Messung nicht aktuell.

Fuer Widgets braucht die Station eine Internetverbindung und eine aktuelle
Uhrzeit. Breezedude wird hoechstens einmal pro Minute je verwendetem Eintrag
abgerufen, Holfuy und Windbird normalerweise alle fuenf Minuten; haeufigeres
Umschalten bringt keine schnelleren Messwerte.
Bei Fehlern bleibt ein vorhandenes Bild mit Hinweis stehen. Nach mehr als
15 Minuten ohne erfolgreichen Abruf erscheint **VERALTET**. Mehr aktivierte
Widgets bedeuten mehr Internet-Datenverbrauch.
HTTP 301 bedeutet eine Weiterleitung des Widgetdienstes. Die Firmware folgt
bis zu drei HTTPS-Weiterleitungen; Zertifikatspruefung und Groessenlimit
bleiben aktiv. Weiterleitungsschleifen und unverschluesselte Ziele werden
als Fehler angezeigt.

### Ein bestimmtes Widget im Radar

Aktiviere **Widget im Radar aktivieren** und waehle unter
**Bestimmtes Widget rechts unten im Radar** den gewuenschten Eintrag.
Dieser braucht eine ausgefuellte Stations-ID.

Die Auswahl bleibt fest: Das Radar wechselt nicht selbst zwischen allen
zwoelf Eintraegen. Alle Eintraege mit Stations-ID erscheinen unabhaengig
von dieser Radar-Auswahl automatisch auf den Widgetseiten ohne lokale Piloten.

**Empfangene Funk-Wetterstationen sind davon getrennt:** Sie bleiben unter
**Dashboard / Weather stations** sichtbar und werden wie eingestellt
weitergegeben. Auf dem Display erscheinen stattdessen die von dir
ausgewaehlten Internet-Widgets.

## Seitenwechsel ohne angezeigte Piloten

### Optionaler Taster fuer eine Daueransicht

Ein Taster zwischen **D2 / GPIO3 und GND** erlaubt die manuelle Bedienung.
GPIO3 verwendet einen internen Pull-up. Beim Einschalten oder Reset den
Taster nicht gedrueckt halten, da GPIO3 ein Strapping-Pin ist.
Der BOOT-Taster auf GPIO0 ist nicht der Seiten-Taster.

**Einmal kurz:** eine Seite vorwaerts und fixieren.
**Zweimal schnell:** genau eine Seite rueckwaerts und fixieren.
Die Daten werden weiterhin aktualisiert; automatische Listen- und
Teilseitenwechsel pausieren. Die Klicks muessen innerhalb von jeweils
525 ms folgen; ein erkannter Dreifachklick wirkt sofort, ohne die restliche
Wartezeit. Einfach- und Doppelklick warten kurz auf moegliche weitere
Klicks. Ein Display-Refresh dauert zusaetzlich mehrere Sekunden.

Nach Freigabe aller Seiten ist die Reihenfolge: Radar, OGN-Favoriten,
Empfangsbild, Wetterstationen, Wetterbericht, Wolken, Fluggelände, DHV-XC
und Uhr. **Leere Empfangsseiten werden uebersprungen:** die Radarseite
erscheint nur, solange Funkziele angezeigt werden, die OGN-Seite nur,
solange ein Favorit eine frische Position hat, vorwaerts wie rueckwaerts.
Ohne jeden Empfang besteht die Gruppe Empfang beim Blaettern nur aus ihrem
Gruppenbild. Vor den Wetterstationen, dem Wetterbericht, den Fluggeländen und
DHV-XC steht jeweils das Gruppenbild der Gruppe, und **nach der letzten
Seite einer geöffneten Gruppe kommt ihr Gruppenbild noch einmal** (siehe
[Gruppen öffnen und schließen](#gruppen-öffnen-und-schließen)). Nicht
konfigurierte oder deaktivierte Seiten entfallen; mehrere Seiten eines
Bereichs stehen direkt hintereinander. Die Stationsuebersicht gehört nicht
zum Umlauf; sie erscheint nur nach zehn Sekunden Tastendruck.

Beginnt passender Radar- oder OGN-Favoritenempfang, erscheint automatisch
die entsprechende Empfangsseite, auch wenn vorher etwa ein Widget fixiert war.
Bei Empfang kannst du zunaechst nur zwischen den verfuegbaren Pilotenseiten
**Radar** (einschliesslich Listenunterseiten) und **jeder einzelnen
OGN-Pilotenkarte** vor- und zurueckblaettern und dort fixieren, direkt aus
der Automatik, ohne vorher lange zu druecken. Laufende Positionsmeldungen
wechseln die Auswahl nicht. Entfaellt der Pilot, wird eine noch verfuegbare
Empfangsseite angezeigt; ohne Empfang beginnt wieder der normale Umlauf.
Die OGN-Favoritenseite zeigt links die vereinfachte geografische Karte und
rechts die Liste; die kleine OGN-Anzeige im Radar bleibt eine Liste.

**Drei bis unter zehn Sekunden halten, dann loslassen:** den Zugang zu
allen Seiten freigeben, nicht die Automatik einschalten. Ausnahme: Zeigt das
Display gerade ein Gruppenbild, öffnet oder schließt der lange Druck
stattdessen diese Gruppe. Zeigt das Display eine Radar- oder OGN-Seite, die
der Empfang von selbst eingeblendet hat, führt der lange Druck auf das
Gruppenbild Empfang: dort schließt ein weiterer langer Druck die Gruppe,
kurze Drücke blättern weiter (vorwärts zu den übrigen Seiten, rückwärts zu
den Pilotenseiten).

**Beim Blättern eine Gruppe schließen:** Blätterst du von Hand durch die
Seiten, schließt derselbe lange Druck auf **jeder Seite einer Gruppe** diese
Gruppe, nicht nur auf ihrem Gruppenbild. Das Display zeigt danach das
Gruppenbild mit **Gruppe geschlossen**; dort öffnet ein weiterer langer
Druck sie wieder. Das gilt für alle sechs Gruppen, auch für eine Radar- oder
OGN-Seite, zu der du selbst geblättert hast (sie schließt die Gruppe
Empfang). Es gilt nicht in der Automatik: Dort fixiert der erste lange Druck
wie bisher nur die Ansicht und gibt alle Seiten frei; erst ein weiterer
langer Druck auf der nun fixierten Seite schließt ihre Gruppe. Die Uhr und
die Stationsübersicht gehören zu keiner Gruppe; dort schließt der lange
Druck nichts. Der Befehl wirkt **beim Loslassen**, nicht mehr
schon nach drei Sekunden, damit er sich nicht mit dem Zehn-Sekunden-Druck
überschneidet. Zunaechst bleibt die aktuelle Ansicht fixiert; danach kannst
du auch Widgets, Wetter und Uhr auswaehlen. Es wird nicht zusaetzlich
geblaettert. Nach bewusstem Blaettern im Empfangsbereich bzw. der Freigabe
bleibt deine manuelle Auswahl vor weiterem Pilotenempfang geschuetzt.

**Ab zehn Sekunden halten:** die Stationsuebersicht mit Einstellungen und
Empfangswerten anzeigen. Sie erscheint nach zehn Sekunden, noch während du
drückst; das Loslassen löst nichts weiter aus, auch keinen
Drei-Sekunden-Befehl. Einzelheiten unter
[Stationsuebersicht nur per Zehn-Sekunden-Druck](#stationsuebersicht-nur-per-zehn-sekunden-druck).

**Dreimal schnell:** wieder Automatik einschalten. Dadurch endet der Schutz
der manuellen Auswahl. Bei Empfang wechseln das Empfangsbild, alle
Radar-Listenunterseiten und alle frischen OGN-Piloten zyklisch im
eingestellten Seitenintervall (bei geschlossener Gruppe Empfang siehe
[Gruppen öffnen und schließen](#gruppen-öffnen-und-schließen)); ohne
empfangene Piloten wieder die Gruppenbilder und die konfigurierten Widget-,
Wetter-, Gelände-, DHV-XC- und Uhrseiten.
Nach einem Neustart startet ebenfalls die Automatik.

Beim manuellen Blaettern folgt auf die Radar- und OGN-Seiten das Empfangsbild;
in der Automatik steht es am Anfang der Gruppe: ohne Empfang am Anfang des
Umlaufs, bei Empfang vor den Radar- und OGN-Seiten.
Ohne Ziele zeigt es nur die Antenne; bei Radar- oder OGN-Empfang erscheinen
Empfangsboegen und ein Gleitschirmpilot. Die Bildvariante aktualisiert sich
auch dann, wenn sich der Empfang waehrend der Bildanzeige aendert, und ist
unabhängig davon, ob die Gruppe Empfang geöffnet oder geschlossen ist.

### Gruppen öffnen und schließen

Die Seiten sind zu sechs Gruppen gebündelt. Jede Gruppe hat ein Gruppenbild;
unten auf dem Bild stehen groß der Name der Gruppe, ihr Zustand und was ein
langer Tastendruck bewirkt.

| Gruppe (Beschriftung) | Seiten der Gruppe | Gruppenbild |
|---|---|---|
| **Empfang** | Radar mit Listenunterseiten, OGN-Favoriten | Antenne; bei Radar- oder OGN-Empfang mit Empfangsbögen und Pilot. Manuell **nach** den Empfangsseiten, in der Automatik am Anfang der Gruppe. |
| **Wetterstationen** | alle Wetterstations-Widgets | Wetterstation |
| **Wetterbericht** | Wetterbericht und Wolkenverteilung | Wetter über den Bergen |
| **Fluggelände** | Heute Fluggelände, Höhenwind-Diagramme, Vorausschau Fluggelände | Startender Pilot und rechts die heute noch passenden Gelände, wenn mindestens ein Gelände in der aktuellen oder einer späteren Stunde passt; sonst sitzender Pilot. Ohne Prognosedaten sitzender Pilot mit dem Hinweis **Keine Prognosedaten**. |
| **Kompass Fluggebiete** | Hangstart-Windrose (steht nur noch hier), danach die Liste aller beobachteten Gelände nach Entfernung | Blick des Piloten ins Tal mit zeigender Hand und Kompass |
| **DHV-XC** | alle Vereinsseiten | Flugszene mit Gleitschirmen; Landschaft ohne Piloten, wenn die eingetragenen Vereine heute nachweislich keinen Flug haben |

Uhr und Stationsuebersicht gehören zu keiner Gruppe.

![Gruppenbild der geöffneten Gruppe Wetterstationen](images/gruppenbild-wetterstationen.png)

**Wo die Gruppenbilder stehen**

- **Automatik:** Jedes Gruppenbild erscheint einmal je Umlauf, direkt vor
  den Seiten seiner Gruppe. Das gilt für alle sechs Gruppen, auch für
  geschlossene; von einer geschlossenen Gruppe erscheint nur das Bild.
- **Manuelles Blättern:** Das Gruppenbild steht vor der ersten Seite der
  Gruppe und **noch einmal nach ihrer letzten Seite**. So kannst du eine
  Gruppe durchsehen und sie gleich danach schließen. Bei der Gruppe Empfang
  steht das Bild nur nach den Empfangsseiten. Eine geschlossene Gruppe hat
  nur ein Bild.
- **Automatik bei Empfang (Gruppe Empfang geöffnet):** Die Automatik
  wechselt nur innerhalb der Gruppe Empfang. Jeder Umlauf beginnt mit dem
  Empfangsbild (Antenne mit Empfangsbögen und Gleitschirmpilot), danach
  folgen alle Radar-Listenunterseiten und alle frischen OGN-Piloten. Das
  Bild erscheint je Umlauf **einmal, nur am Anfang der Gruppe**, nicht
  zusätzlich am Ende. Beginnt der Empfang gerade erst, erscheint sofort die
  Pilotenseite; das Bild kommt mit dem nächsten Umlauf.

**Gruppe schließen oder öffnen:** zum Gruppenbild blättern (oder in der
Automatik warten, bis es angezeigt wird), dann den Taster **länger als drei
und kürzer als zehn Sekunden** halten und loslassen. Die Anzeige bleibt auf
dem Gruppenbild stehen und zeigt den neuen Zustand. Eine geschlossene Gruppe
hat einen schwarzen Beschriftungsbalken mit **Gruppe geschlossen**, eine
geöffnete einen weißen mit **Gruppe offen**.

![Gruppenbild der geschlossenen Gruppe Wetterbericht](images/gruppenbild-wetterbericht-geschlossen.png)

- Die Seiten einer **geschlossenen Gruppe entfallen** beim manuellen
  Blättern und in der Automatik. Ihr Gruppenbild bleibt in beiden Fällen
  stehen und kommt bei jedem Umlauf wieder, damit du die Gruppe erneut
  öffnen kannst.
- **Offene Gruppe Empfang:** Die Beschriftung bleibt **Gruppe offen**, ob
  etwas empfangen wird oder nicht. Ohne Radar- und OGN-Empfang läuft in der
  Automatik nur das Gruppenbild mit der Antenne; die Empfangsseiten
  entfallen mangels Empfang, die Gruppe bleibt offen. Bei Empfang zeigt das
  Bild Antenne und Gleitschirmpilot, und es folgen nur die Seiten der
  Quellen, die gerade etwas empfangen: Radarseiten nur bei Funkzielen,
  OGN-Seiten nur für Favoriten mit frischer Position. Fällt eine Quelle
  aus, entfallen ihre Seiten; endet aller Empfang, bleibt wieder nur das
  Antennenbild.
- **Geschlossene Gruppe Empfang:** Die Beschriftung bleibt **Gruppe
  geschlossen**. Die Gruppe öffnet sich bei Empfang
  **nicht** von selbst. Radar und OGN-Favoriten erscheinen nicht, und der
  Empfang unterbricht die übrigen Seiten nicht. Nur das Gruppenbild
  wechselt: ohne Empfang die Antenne allein, bei Radar- oder OGN-Empfang die
  Antenne mit Empfangsbögen und Gleitschirmpilot. Die Empfangshinweise in
  der Kopfzeile bleiben. Im Auslieferungszustand sind alle Gruppen geöffnet.
- Der Zustand bleibt nach einem Neustart erhalten. Er wird nur am Taster
  geändert; er steht nicht in der Weboberfläche und nicht in der
  Einstellungssicherung. Das Zurücksetzen aller Einstellungen öffnet alle
  Gruppen.
- Eine Gruppe ohne Seiten (zum Beispiel keine Wetterstation eingetragen)
  hat kein Gruppenbild. Die Gruppe Fluggelände behält ihr Bild, solange die
  Fluggelände aktiviert sind, auch wenn gerade keine Listenseite existiert.
- Eine in den Displayeinstellungen **ausgeschaltete** Gruppe hat weder Bild
  noch Seiten und kann am Taster nicht geöffnet werden.
- Auf allen anderen Seiten gibt derselbe Druck wie bisher alle Seiten
  frei. Eine sichtbare ntfy-Nachricht hat Vorrang: der lange Druck
  bestätigt dann nur die Nachricht und ändert keine Gruppe.
- **Gruppenbild DHV-XC:** Die Landschaft ohne Piloten erscheint nur, wenn
  die Fluglisten aller eingetragenen Vereine erfolgreich und vor höchstens
  einer Stunde geladen wurden und keinen Flug mit heutigem Datum enthalten.
  Hat ein Verein einen Flug von heute, bleibt es bei der Flugszene. Ist ein
  Abruf fehlgeschlagen, veraltet oder noch unterwegs, oder ist kein Verein
  eingetragen, bleibt es ebenfalls beim bisherigen Bild; ein fehlgeschlagener
  Abruf gilt nicht als leerer Tag.
- Jedes Gruppenbild wird als vollständiger Bildaufbau gezeichnet. Mit den
  Gruppenbildern in der Automatik gibt es deshalb mehr Vollrefreshs als
  zuvor; ein längeres Seitenintervall verringert sie.

Eine sichtbare ntfy-Nachricht hat Vorrang. Halte den Taster mindestens drei
Sekunden, um sie zu bestaetigen und zur vorherigen Ansicht zurueckzukehren.
Kurze Tastendruecke blaettern dabei nicht. Die bestaetigte Nachricht bleibt
auch beim 15-Sekunden-Wechsel und beim Wechsel zur Automatik ausgeblendet;
eine neue Nachricht hat wieder Vorrang. Geaenderte Seitenkonfigurationen koennen die manuelle
Auswahl aendern. Kommen oder gehen Radar- oder OGN-Seiten mit dem Empfang,
bleibt eine fixierte Seite stehen. Endet der Empfang der gerade fixierten
Empfangsseite, erscheint die Seite der anderen, noch empfangenden Quelle;
ohne jeden Empfang beginnt wieder der normale Umlauf bzw. nach Freigabe
aller Seiten steht das Empfangsbild.

### Empfangshinweise in der Kopfzeile

Auf allen Seiten außer Radar und OGN-Favoriten, also auf Widget-, Wetter-,
Fluggelände-, Kompass-, DHV-XC-, Stations- und Uhrseiten, auf
ntfy-Nachrichten **und auf den Gruppenbildern**, stehen die
Empfangshinweise **in einer Zeile ganz oben links nebeneinander**: zuerst
das **RADAR**-Abzeichen mit der Anzahl der angezeigten Funkziele, daneben das
**OGN**-Abzeichen mit den aktuell empfangenen Favoritennamen, beispielsweise
**OGN** gefolgt von **Alex**. Der Seitentitel steht dann in kleinerer
Schrift direkt darunter; Stationsname, Seitenzahl und Stand rechts bleiben
sichtbar. Auf den Gruppenbildern steht die Zeile auf einem weißen Feld.
Lange Namenslisten werden mit `...` gekuerzt; alle Favoriten stehen in der
OGN-Ansicht. Die Hinweise werden auch auf fixierten Seiten aktualisiert.
Was gemeldet wird, ist unverändert; geändert ist nur der Platz.

![Empfangshinweise oben links auf der Seite Heute Fluggelände](images/empfang-heute.png)

![Empfangshinweise oben links auf einem Gruppenbild](images/empfang-gruppenbild-fluggelaende.png)

Auf dem **Radar** entfallen beide zusaetzlichen Hinweise. Auf der
**OGN-Favoritenseite** entfaellt der OGN-Hinweis, der RADAR-Zaehler bleibt
bei gleichzeitigem Funkempfang sichtbar. Nach Ablauf der bestehenden
Dreiminuten-Frist verschwinden nicht mehr empfangene Piloten und Hinweise.

### Stationsuebersicht nur per Zehn-Sekunden-Druck

Die **Stationsuebersicht** mit Einstellungen und Empfangswerten erreichst du
ausschliesslich, indem du den Taster **mindestens zehn Sekunden** haeltst.
Sie gehoert weder zum manuellen Umlauf noch zur Automatik und erscheint nie
von selbst.

- Sie bleibt stehen, bis du sie verlässt. Ein **Einfachklick verlässt** sie
  und zeigt die nächste Seite nach der Ansicht, die vor der Übersicht zu
  sehen war; der Dreifachklick schaltet auf die Automatik.
- Ein **Doppelklick** auf dieser Seite heißt **Jetzt aktualisieren** (siehe
  unten). Waehrenddessen erscheint das Ladebild; danach ist die Uebersicht
  wieder sichtbar. Auf allen anderen Seiten
  blättert der Doppelklick wie bisher zurück.
- Danach kommst du **nicht** durch Blaettern zu ihr zurueck, sondern nur
  durch einen weiteren Zehn-Sekunden-Druck.
- Sie ist auch bei laufendem Empfang und ohne konfigurierte Wetter-,
  Widget- oder OGN-Seiten erreichbar. Beginnt Empfang, waehrend sie
  angezeigt wird, uebernimmt bei geoeffneter Gruppe Empfang wie gewohnt die
  Empfangsseite.
- Eine sichtbare ntfy-Nachricht hat Vorrang: der lange Druck bestaetigt
  dann nur die Nachricht und zeigt die Uebersicht nicht.

![Stationsübersicht mit dem Bedienhinweis in der dunklen Zeile unten](images/stationsuebersicht.png)

**Jetzt aktualisieren (Doppelklick, nur auf dieser Seite).** In der dunklen
Zeile unter den Werten steht dauerhaft **Doppelklick: Jetzt aktualisieren |
Einfachklick: verlassen**. Der Doppelklick fordert an, dass die
eingeschalteten Online-Daten jetzt statt zu ihrem nächsten regulären
Zeitpunkt neu geladen werden:

- der Wetterbericht für den Stationsstandort,
- die Ortsprognosen aller beobachteten Fluggelände,
- die Wetterstations-Widgets,
- die DHV-XC-Listen (eingetragene Vereine und die allgemeine Liste).
- Für die OGN-Favoriten gibt es nichts neu zu laden: Die Positionen kommen
  laufend über eine Dauerverbindung. Sie bleibt unangetastet; nur wenn sie
  gerade abgerissen ist, wird der Neuaufbau sofort statt nach der
  60-Sekunden-Pause versucht.

Was dabei gilt:

- Beim Neustart zeigt das Display ein Ladebild, bis die Stationsvorhersage,
  die eingerichteten Widgets, DHV-XC-Listen und die Ortsprognosen der
  beobachteten Gelaende samt beiden Hoehenwindmodellen bei bekannter Starthoehe
  geladen sind. Auch beim manuellen Aktualisieren bleibt es bis zur erfolgreichen
  Aktualisierung dieser Daten sichtbar. Waehrend des Ladebilds sind die
  Displaytasten gesperrt. Spaetestens nach fuenf Minuten schaltet das Display
  weiter; fehlende Daten werden nach den bestehenden Abruf- und Wiederholungsregeln
  im Hintergrund nachgeladen. Funkempfang und Weiterleitung laufen waehrenddessen.
- Der Doppelklick **fordert nur an**. Geladen wird wie sonst auch:
  nacheinander, über dieselben Abläufe, mit denselben Schutzregeln (WLAN,
  gültige Uhrzeit, genug freier Speicher, kein laufendes Update, Abstand
  zwischen den Abrufen bei laufendem Funkempfang). Bei 20 Geländen und
  Funkempfang kann das mehrere Minuten dauern. Funkempfang und
  Weiterleitung behalten Vorrang.
- Hinter dem Bedienhinweis steht, was aus der Anforderung geworden ist:
  - **angefordert, laeuft: Wetter Gelaende Widgets DHV-XC** – diese Quellen
    haben ihren Abruf noch nicht begonnen bzw. beendet.
  - **Abrufe ausgefuehrt** – jede Quelle hat ihren Abruf versucht. Das heißt
    **nicht**, dass jeder Abruf erfolgreich war; Fehler stehen wie immer auf
    den jeweiligen Seiten und im WLAN-Menü.
  - **gesperrt: …** – diese Quelle wurde nicht angefragt, weil der Dienst
    zuvor „zu viele Anfragen“ gemeldet hat (HTTP 429). Die Wartezeit (eine
    Stunde beim Wetter, fünf Minuten bei DHV-XC) wird durch den Doppelklick
    nicht verkürzt.
  - **nicht moeglich: kein WLAN / keine Uhrzeit** – es wurde nichts
    angefordert.
- **Eine Anforderung zur Zeit:** Solange eine Quelle der letzten Anforderung
  noch aussteht, bewirkt ein weiterer Doppelklick nichts. Jede Quelle wird je
  Anforderung höchstens einmal zusätzlich abgerufen.
- Die Zeile wird mit der Seite alle paar Sekunden erneuert; nach dem
  Verlassen der Übersicht laufen die Abrufe weiter.
- Eine sichtbare ntfy-Nachricht hat Vorrang; solange sie angezeigt wird,
  bewirkt der Doppelklick nichts. Langes Drücken (3 und 10 Sekunden) hat auf
  der Übersicht seine bisherige Bedeutung.

Die Seite zeigt WLAN-Name, Verbindungszustand, Signalstaerke und IP-Adresse
sowie Name, Zustand und IP des Stations-AP. Dazu kommen Firmware und
Updatekanal, Standort und Hoehe, Versorgung und Akkuspannung, Solar- und
Nachtbetrieb, Schlafplan, APRS, Breezedude, Diagnostik, Fernkonfiguration
und ntfy-Status. Passwoerter und Zugriffstoken werden nicht angezeigt.

Unter **Funkempfang** stehen die eingestellten Empfaenger FANET, FLARM
und ADS-L getrennt von den **Display-Protokollfiltern**. Die Uebersicht
zeigt Flugziele vor der Displayfilterung, die Zielzahlen je Protokoll
und die Anzahl empfangener Wetterstationen. Flugziele laufen nach drei,
Wetterstationen nach 15 Minuten ab. Verknuepfte Identitaeten zaehlen in der
Gesamtzahl einmal; dasselbe Ziel kann in mehreren Protokollzahlen erscheinen.
OGN-Internetfavoriten werden separat gezaehlt.

RSSI und bei FANET auch SNR stammen vom letzten gueltigen Funkpaket je
Protokoll. Nach drei Minuten ohne Paket erscheint `--` statt einer
veralteten Signalbewertung. Die Bewertung ist kein Reichweitentest und
keine Aussage ueber alle Sender. Im Nachtbetrieb pausieren FLARM und ADS-L.
Zeitprofil, Zielarten, Favoritenfilter, Radar-Widget, Widgetanzahl und Raster,
Wechselintervall, Vorhersageansicht und Hintergrund vervollstaendigen die
Uebersicht. Die Daten werden auch auf der manuell festgehaltenen Seite
weiter aktualisiert.

### Analoge und digitale Uhr

Aktiviere **Settings / Display / Uhrseite anzeigen** und waehle
**Display speichern**. Zum Ausblenden den Haken entfernen und erneut
speichern. Standardmaessig bleibt die Uhrseite ausgeschaltet.

Die Seite zeigt ausschliesslich eine grosse analoge Uhr, digitale Uhrzeit
im Format `HH:MM` und Datum im Format `TT.MM.JJJJ`. Ohne Empfang bleibt
sie unbeschriftet; bei Empfang erscheinen die Quellenhinweise oben rechts.
Sie erscheint bei eingeschaltetem Haken im automatischen
Seitenwechsel und ist auch mit dem Seitentaster erreichbar. Die
Stationsuebersicht erscheint weiterhin nie von selbst, sondern nur nach
zehn Sekunden Tastendruck.
In der Automatik haben Radar und OGN-Favoriten bei Empfang Vorrang;
ntfy-Nachrichten behalten ihren Vorrang, lassen sich aber manuell verlassen.

Die Uhr nutzt die Ortszeit der Station einschliesslich Sommer-/Winterzeit,
nicht die Zeitzone eines einzelnen Widgets. Sie aktualisiert die Zeiger
und Digitalanzeige beim Minutenwechsel; ein Sekundenzeiger wird wegen
der E-Paper-Aktualisierungszeit nicht angezeigt. Ohne gueltige Uhrzeit
erscheinen `--:--` und `--.--.----`, die Zeiger bleiben verborgen.

![Uhrseite mit analoger Uhr, digitaler Uhrzeit und Datum](images/bedienung-uhr.png)

### Automatischer Seitenwechsel

Solange passende Piloten empfangen werden, wechseln nur das Radar und die
OGN-Favoritenansicht, soweit die jeweilige Empfangsquelle vorhanden ist.
Sind keine mehr vorhanden, gelten die Einstellungen im Untermenue
**Wetterstation widgets**:

| Gewuenschte Anzeige | So einstellen |
|---|---|
| Nur Wetterseiten | Widget-IDs leer lassen; **Wetterbericht und Wolken im Seitenwechsel anzeigen** einschalten |
| Nur ein Widget | Nur bei diesem Eintrag eine Stations-ID eintragen; Wetterbericht ausschalten |
| Mehrere Widgets einzeln nacheinander | Gewuenschte Stations-IDs eintragen; **Kachelansicht** und Wetterbericht ausschalten |
| Widgets einzeln und Wetterbericht im Wechsel | Gewuenschte Stations-IDs eintragen; Kachelansicht ausschalten; Wetterbericht einschalten |
| Mehrere Widgets zusammen | **Kachelansicht** einschalten; Wetterbericht nach Wunsch ein- oder ausschalten |

**Seitenwechsel ohne angezeigte Piloten (Sekunden)** bestimmt die
Anzeigedauer einer Seite: 10-120 Sekunden in 10er-Schritten.
Die Widgets erscheinen in der Reihenfolge ihrer Eintraege, danach folgen
gegebenenfalls Wetterbericht, Wolkenverteilung und - wenn eingeschaltet -
die Seite **Windprognose & Fluggelände**.
Alle Wetterseiten werden gemeinsam ein- und ausgeschaltet. Bei nur einer
eingetragenen Wetterstation ohne Wetterseiten bleibt deren Widget stehen.

![Beispiel: vier Widgets gemeinsam auf einer Seite](images/bedienung-widgetkacheln.png)

*Layoutbeispiel mit den vier Darstellungen derselben Beispielstation:
oben mit Verlauf, unten ohne Verlauf, jeweils ohne und mit Windrose.
Im Alltag kannst du dafuer vier unterschiedliche Stationen waehlen.*

Es stehen **bis zu vier Widgets auf einer Kachelseite**. Zwoelf eingetragene
Eintraege ergeben drei Kachelseiten oder zwoelf Einzelseiten; mit
eingeschalteten Wetterseiten kommen zwei weitere Seiten dazu, bei beiden
Wetterbericht-Ansichten im Wechsel insgesamt drei.

Sind keine Widget-IDs eingetragen und ist der Wetterbericht ausgeschaltet, erscheint
**Keine Widgetseiten aktiviert**. Sobald wieder ein passendes Pilotenziel
angezeigt wird, kehrt die Anzeige automatisch zum Radar zurueck.

## Wetterbericht lesen

![Beispiel: Wetterbericht fuer drei Tage](images/bedienung-wetterbericht.png)

*Beispielwerte zur Erlaeuterung; keine aktuelle Vorhersage.*

Der **Wetterbericht** zeigt drei Tage fuer den gespeicherten
**Stationsstandort**, nicht fuer die ausgewaehlte Widget-Wetterstation.
Unter **Settings / Display / Wetterbericht Zuhause: Ansicht** waehlst du ein
zusammengefasstes Wettersymbol pro Tag, drei Symbole fuer morgens/mittags/abends
oder beide Ansichten im Wechsel. Beide Ansichten enthalten Windrichtung,
Grundwind und Boeen fuer 09:00, 12:00 und 18:00 Ortszeit. Bei **Beide Ansichten**
kommen zwei Wetterbericht-Seiten in den Seitenwechsel; die drei Zusatzseiten
bleiben ebenfalls aktiviert. Die eingestellte Wechselzeit
gilt auch hier. Passende Piloten behalten wie bisher Vorrang mit dem Radar.
Standard bleibt die Ansicht mit drei Symbolen.

Die Seite enthaelt je Tag:

- Datum
- niedrigste und hoechste Temperatur
- Niederschlagssumme
- hoechsten Wind und staerkste Boee
- darunter drei getrennte Abschnitte um 09:00, 12:00 und 18:00 Ortszeit:
  in der Dreisymbolansicht jeweils ein eigenes Wettersymbol und Wettertext;
  Richtung, **aus der** der Wind kommt, in 10 m ueber Grund und
  **Grundwind/Boeen** in km/h (`3/10` bedeutet 3 km/h Wind und 10 km/h Boeen)
- Angabe der zugrunde liegenden Vorhersage und Datenabdeckung

**ICON-D2** und **ICON-EU** bezeichnen unterschiedliche Wettervorhersagen.
Da ICON-D2 nur bis 48 Stunden reicht, koennen spaetere Stunden aus ICON-EU
stammen. Bei gemischter Abdeckung steht **ICON-D2 + ICON-EU** dabei.
Hinweise auf fehlende Stunden, Abruffehler oder veraltete Daten beachten;
fehlende Werte sind keine Nullwerte.
Die Windrichtung steht als Himmelsrichtung und Gradzahl dabei
(0 Grad = Nord, 90 Grad = Ost). Fehlende Zeitwerte werden ausdruecklich
gemeldet; bei Windstille wird keine Richtung behauptet.
Der Pfeil neben den Werten zeigt die Stroemungsrichtung, also **wohin**
der Wind weht.
In der Dreisymbolansicht zeigen die Wettersymbole die Vorhersage fuer die
jeweilige Uhrzeit, nicht dreimal das zusammengefasste Tageswetter.
In der Tagesansicht steht stattdessen ein zusammengefasstes Wettersymbol
mit Wettertext ueber den drei Windzeilen.

Die Vorhersage benoetigt Internet, aktuelle Uhrzeit und den eingerichteten
Stationsstandort. Normalerweise wird sie alle drei Stunden erneuert, nach Fehlern
fruehestens nach fuenf Minuten erneut versucht. Nach drei Stunden ohne
erfolgreiche Aktualisierung gilt sie als veraltet.

**Abgelaufene Zeiten sind schraffiert.** Ist die Stunde eines Feldes
(09, 12 oder 18 Uhr) vorbei, liegt eine dünne Schrägschraffur hinter dem
Feld; Symbol und Werte bleiben lesbar. Die laufende Stunde gilt noch nicht
als abgelaufen: Das 12-Uhr-Feld wird ab 13:00 schraffiert. Maßgeblich sind
Datum und Ortszeit der Prognose. Ohne gültige Uhrzeit wird nichts
schraffiert. Dasselbe gilt für die Wolkenverteilung, die Seite **Heute
Fluggelände** und die Höhenwind-Diagramme.

Unter **Fluggelände / Sonnenuntergang anzeigen** kann zusätzlich der
Sonnenuntergang am Stationsort berücksichtigt werden. Ab diesem Zeitpunkt
wird die Schraffur über 60 Minuten dunkler, Werte und Symbole bleiben lesbar.
Bei der Wolkenverteilung bleibt das Bedeckungsraster unverändert; markiert
wird nur die Uhrzeit. Externe Wetterstations-Widgets bleiben unverändert.
Die Stunde mit Sonnenuntergang zählt noch als passende Stunde, aber nur bis
zur genauen Minute; spätere Zeiten werden nicht vorgeschlagen. Das gilt auch
für die ntfy-Antworten und alle beobachteten Gelände.

Die Sonnenuntergänge werden einmal täglich für den Stationsort abgerufen und
gespeichert. Scheitert die Aktualisierung, wird die zuletzt geladene Uhrzeit
weiterverwendet; sie kann vom tatsächlichen Sonnenuntergang abweichen. Gibt es
noch keinen Wert, erfolgt keine Markierung oder Einschränkung. Die Anzeige ist
eine Modellhilfe und keine Flugfreigabe.

Die bisherigen Thermik- und Sichtseiten entfallen. Wetterbericht und
Wolkenverteilung bleiben erhalten; eine eigene Thermikhöhe wird nicht berechnet.

## Wolkenverteilung lesen

![Beispiel: echte Firmwareansicht der Wolkenverteilung](images/bedienung-wolken.png)

*Beispielwerte zur Darstellung, nicht aktuelle Bewölkung.*

Das Diagramm zeigt **hohe, mittlere und tiefe Bewölkung** im Tagesverlauf
für 09:00, 11:00, 13:00, 15:00, 17:00 und 20:00 Ortszeit.
**Dunkler = mehr Bedeckung**; 0 % ist weiß, 100 % schwarz.
Bei schwarzem Hintergrund sind die Farben umgekehrt; die Prozent-Legende gilt
weiterhin unverändert.
Die Graustufen werden auf dem Schwarzweißdisplay durch Punktmuster erzeugt.
**?** mit Schraffur bedeutet fehlende Daten, nicht wolkenlos.
`D2`/`EU` unter den Spalten benennt das jeweilige ICON-Modell.
Ist die Stunde einer Spalte vorbei, ist nur ihre **Uhrzeit-Überschrift
schräg schraffiert**; die Felder darunter bleiben unverändert, weil ihr
Punktmuster die Bedeckung selbst darstellt.

Die Schichten sind nur mit **tief**, **mittel** und **hoch** beschriftet;
Hoehenangaben werden weder angezeigt noch gespeichert. Das Raster behauptet
weder optische Wolkendichte noch physische Schichtdicke; eine genaue
Wolkenuntergrenze wird nicht erfunden. Es wird keine Thermikhöhe mehr angezeigt.

Die Wolkenseite zeigt vor **12 Uhr Ortszeit heute**, ab **12 Uhr morgen**.
Nach Mitternacht ist dieser Tag wieder der heutige Tag. Die Anzeige wechselt
nicht zyklisch durch drei Tage. Datum und **Heute** bzw. **Morgen** stehen dabei.
Passende Piloten und
ntfy-Nachrichten behalten ihren bisherigen Vorrang.
Alle Werte stammen aus offenen Modelldaten, nicht aus DWD-Flugwetterberichten,
XC Therm oder Meteoblue. Die kostenlose API ist für nichtkommerzielle Nutzung.

## Windprognose & Fluggelände

![Beispiel: Seite Heute Fluggelände](images/bedienung-fluggelaende.png)

*Beispielwerte zur Darstellung, keine echten Gelaende-Empfehlungen.*

Die Station traegt
eine fest eingebaute Gelaendeliste aus der
DHV-Garmin-CSV in sich: 982 Gleitschirmgelaende
(551 Hangstartplaetze, 431 Schleppgelaende; Landeplaetze und reine
Drachengelaende sind aussortiert) mit Name, Koordinaten und zugelassenen
Startrichtungen. Alle Gelaende lassen sich **bearbeiten,
ergaenzen und loeschen** (siehe unten); angezeigt und durchsucht wird immer
der wirksame Datenbestand aus Basisdatenbank plus eigenen Aenderungen. Die
Gruppe erscheint im Seitenwechsel direkt **nach dem Wetterbericht** und
vergleicht fuer jedes beobachtete Gelaende eine eigene Ortsprognose
(ICON-D2/ICON-EU ueber Open-Meteo) fuer heute, morgen und uebermorgen
mit dessen Startrichtungen und den eingestellten Windgrenzen. Der
Wetterbericht selbst bleibt die Prognose fuer den Stationsstandort. Fuer die
Ortsprognosen gehen die Koordinaten und eine gespeicherte Startplatzhoehe in
die jeweilige Open-Meteo-Anfrage ein.

**Wind in Startplatzhoehe – so wird er bestimmt.** Das Wettermodell kennt
den Startplatz nicht, sondern nur Gitterzellen mit einer eigenen
Modell-Gelaendehoehe, die bei Bergstartplaetzen oft deutlich unter dem
Startplatz liegt. Der „Bodenwind“ des Modells ist der Wind **10 m ueber
dieser Modellhoehe**. Die Station holt deshalb fuer jedes Gelaende mit
gespeicherter Startplatzhoehe zusaetzlich je Modell (ICON-D2 und ICON-EU,
jedes fuer sich) **eine eigene Abfrage der naechstgelegenen Gitterzelle**.
Diese eine Antwort enthaelt zusammen die Modellhoehe der Zelle, ihren
Bodenwind mit Boee, den Bodendruck und die Hoehenwinde der Druckflaechen
1000 bis 600 hPa. Daraus gilt je Stunde:

1. Liegt die Startplatzhoehe **hoechstens 50 m** ueber oder unter der
   Bezugshoehe des Bodenwinds (Modellhoehe + 10 m), wird der **Bodenwind
   dieser Zelle direkt** verwendet.
2. Liegt der Startplatz hoeher, wird **zwischen dem naechsten bekannten Wind
   darunter und dem naechsten bekannten Wind darueber** nach der Hoehe
   interpoliert. Der untere Punkt ist der Bodenwind oder eine Druckflaeche,
   der obere eine Druckflaeche. Gerechnet wird mit den Windvektoren, damit
   z. B. 350° und 10° Nord ergeben und nicht Sued.
3. **Es wird nie extrapoliert und nichts gemischt.** Liegt der Startplatz
   mehr als 50 m unter der Bezugshoehe, ueber der hoechsten gelieferten
   Flaeche, fehlt eine Flaeche zwischen den beiden Punkten, fehlt der
   Bodendruck oder ein Wert der Zelle, gibt es fuer diese Stunde keinen
   berechneten Wind. Werte verschiedener Modelle oder Zellen werden nie
   miteinander verrechnet: ICON-D2 wird verwendet, wenn es die Stunde
   liefern kann, sonst ICON-EU, jeweils vollstaendig.
4. **Die Boee wird nie berechnet.** Sie ist immer die gemeldete 10-m-Boee
   derselben Quelle, aus der auch Wind und Richtung der Stunde stammen, und
   bleibt so, wie sie gemeldet ist – auch wenn sie kleiner als der Wind ist.

**Ersatzwerte und ihre Zeichen.** Kann der Wind in Startplatzhoehe fuer eine
Stunde nicht bestimmt werden, wird ein Ersatz verwendet und **immer
gekennzeichnet**:

| Zeichen | Bedeutung |
|---|---|
| kein Zeichen | Wind in Startplatzhoehe, wie oben bestimmt |
| `*` | **Bodenwind der Ortsprognose des Gelaendes** (Wind, Richtung und Boee des Modells 10 m ueber dessen Gelaende) statt Starthoehenwind. Auch bei Gelaenden ohne gespeicherte Startplatzhoehe und solange die Zusatzabfrage noch nicht geladen ist |
| `**` | Das Gelaende hat fuer diese Stunde keinen eigenen Wind: **Wind, Richtung und Boee aus dem Wetterbericht des Bodenstations-Standorts** fuer dieselbe Stunde desselben Tages. Nur solange dieser Wetterbericht nicht aelter als drei Stunden ist und dieselbe Zeitzone gilt |
| blass (Display) / `?` (ntfy) | **letzter geladener Wert, aelter als drei Stunden** – der Abruf ist seither nicht gelungen. Kann zusaetzlich zu `*` stehen |
| `?` (Display) | **nicht verfuegbar**: weder Wert noch passender Ersatz. Das ist keine Aussage „nicht fliegbar“ |

Auch Stunden mit `*` oder `**` werden nach deinen Grenzwerten und den
Startrichtungen bewertet; das Zeichen bleibt in der Tabelle, im Diagramm und
in den ntfy-Antworten am Wert stehen. Solche Stunden sind **unsicherer**:
Der Bodenwind einer tiefer liegenden Modellzelle oder der Wind am
Stationsort kann am Startplatz deutlich anders sein. Wettersymbol und
Hoehenwind-Kurven bleiben immer die des Gelaendes; vom Stationsort werden
nur Wind, Richtung und Boee uebernommen. Alles zusammen bleibt **eine
Modellschaetzung, keine Messung und keine Flugfreigabe.**

Die Druckflaechen der Ortsprognose selbst dienen weiterhin nur den
Hoehenwind-Diagrammen (500/1.000/1.500/2.000 m).
Fuer 971 der 982 eingebauten Gelaende
ist eine Hoehe aus der hochgeladenen DHV-Datenbank hinterlegt; bei elf
Gelaenden fehlt eine eindeutige Zuordnung oder Hoehenangabe.
Die Ortsprognosen werden nacheinander abgerufen; jedes Gelaende wird drei
Stunden nach seinem letzten Abruf erneut geladen. Zuerst kommen die
Ortsprognosen aller Gelaende, danach die Zusatzabfragen fuer den
Starthoehenwind (zwei je Gelaende mit Startplatzhoehe). Bis diese geladen
sind, steht der Bodenwind mit `*` da. **Jede Abfrage ist ein eigener Abruf**
und haelt bei laufendem Funkempfang den Abstand von 20 Sekunden ein; bei
vielen Gelaenden dauert es deshalb entsprechend laenger, bis alle
Starthoehenwinde berechnet sind (rund eine Minute je Gelaende). Die
Statuszeile unter **Fluggelände** im WLAN-Menue nennt, fuer wie viele
Gelaende der Starthoehenwind berechnet ist, wie viele nur den Bodenwind
haben und wie viele Zusatzabfragen zuletzt ohne Ergebnis blieben.

**Abrufe bei laufendem Funkempfang.** Der Funkempfang und die Weiterleitung
der empfangenen Daten behalten Vorrang. Solange Piloten oder OGN-Favoriten
empfangen werden, laden der Wetterbericht, die Ortsprognosen der Gelände und
die allgemeine DHV-XC-Liste deshalb **mit Abstand**: Der nächste dieser
Abrufe beginnt frühestens 20 Sekunden nach dem Ende des vorherigen; ein
begonnener Abruf wird zu Ende geführt. Bei 20 beobachteten Geländen dauert
das erste vollständige Laden unter Dauerempfang damit etwa sieben bis zehn
Minuten, ohne Empfang deutlich kürzer. Bei einem Firmware-Update oder weniger
als 64 KiB freiem internem RAM werden sie weiterhin zurückgestellt oder abgebrochen.
Schlägt der Abruf eines Geländes fehl, wird nur dieses Gelände frühestens
nach fünf Minuten erneut versucht; die anderen sind davon nicht betroffen.

**Warum lädt etwas nicht?** Im WLAN-Menü unter **Display** steht unter dem
Displaystatus die Zeile zum Wetterbericht. Sie nennt den Grund, wenn der
Wetterbericht fehlt (zum Beispiel „Wetterabruf wartet: interner RAM …“,
„Wetterdienst: HTTP …“, „keine Antwort nach 30 s“) und dahinter nach
**Gelände-Ortsprognose:** den Grund des zuletzt fehlgeschlagenen
Geländeabrufs. Die Statuszeile unter **Fluggelände** zählt geladene, nicht
aktuelle und fehlgeschlagene Ortsprognosen; die Statuszeilen unter
**DHV-XC** nennen den letzten Fehler je Verein.

Nach der Heute-Liste folgen **Höhenwind-Diagramme ausschließlich für
heute**, und nur für Gelände, bei denen im WLAN-Menü der Haken
**Höhenwind-Diagramm** gesetzt ist **und** die heute mindestens **zwei**
fliegbare Stunden haben. Eine einzelne passende Stunde reicht nicht, und
eine Stunde ohne Daten zählt nie als passend. Nach dem Update ist der Haken
bei jedem Gelände zunächst **aus**; es erscheint also kein Diagramm, bis du
ihn setzt. Die Diagramme stehen in derselben Reihenfolge wie die Liste
„Heute Fluggelände“: die meisten fliegbaren Stunden zuerst, bei Gleichstand
das nähere Gelände. Im Kopf stehen Geländename, Koordinaten, Startplatzhöhe,
lokales Datum und Abrufzeit; die Daten stammen nicht vom Stationsstandort.
Die Diagramme zeigen **09–20 Uhr Ortszeit**.

![Beispiel: Höhenwind-Diagramm eines Geländes mit den kräftigen Windkurven](images/fluggelaende-stunden.png)

*Beispielwerte zur Darstellung.*

Im oberen Diagramm stehen zwölf stündliche Werte von 09 bis 20 Uhr. Alle
Windkurven sind drei Pixel stark gezeichnet. Die Kurve **Start** ist der Wind,
mit dem das Gelände bewertet wird (Wind in Startplatzhöhe, ersatzweise mit
`*` oder `**` neben der Stundenzahl, siehe „Ersatzwerte und ihre Zeichen“):
durchgezogen mit einem dicken Punkt je Stunde. Die gemeldeten Böen derselben
Quelle bilden ein sehr helles, dünn umrandetes Band bis zu dieser Kurve.
Werte, die älter als drei Stunden sind, sind blass gezeichnet; im Kopf steht
dann „älter als 3 h: blass“. Die Höhenwindkurven
liegen darüber: **500 m aus dicken quadratischen Punkten, 1.000 m kurz
gestrichelt, 1.500 m lang gestrichelt, 2.000 m Strichpunkt**; die Legende
zeigt jedes Muster in derselben Stärke. Alle vier Höhen gelten über Meeresspiegel,
nicht über dem Startplatz; jede verfügbare Schicht hat auch Richtungspfeile.
Der Böenbereich wird mit 1/16 schwarzen Rasterpunkten dargestellt, damit
kreuzende Linien sichtbar bleiben. Grundwind und Böenband sind dieselben
Werte, mit denen das Gelände ausgewertet wird. Die Spalten abgelaufener
Stunden sind in beiden Diagrammteilen schräg schraffiert; diese Schraffur
läuft entgegengesetzt zur Schraffur unterhalb der Startplatzhöhe.

Zwischen Legende und Kurven steht **über jeder Stundenspalte ein
Wettersymbol**. Es zeigt das für genau dieses Gelände und diese Stunde
gemeldete Wetter (WMO-Wettercode der Ortsprognose des Geländes, ICON-D2,
ersatzweise ICON-EU) mit denselben Symbolen wie der 3-Tage-Wetterbericht:
Sonne, Sonne mit Wolke, Wolke, Nebel, Regen, Schnee, Gewitter. Meldet der
Wetterdienst die Stunde als Nacht, steht bei klarem oder leicht bewölktem
Himmel ein Mond statt der Sonne. Fehlt der Wettercode einer Stunde,
erscheint `?`; es wird kein Symbol geschätzt und nichts vom Stationsstandort
übernommen. Fehlt nur die Tag/Nacht-Angabe, bleibt es beim Tagsymbol.

Darunter zeigen Pfeile die Strömungsrichtung je Stunde und Höhe. Die
Bezeichnung **Boden meint den Boden des jeweiligen Geländes**, also dessen
gespeicherte Startplatzhöhe, nicht den Meeresspiegel oder die Bodenstation.
Die Pfeile an dieser Linie zeigen die Richtung des Winds der Kurve **Start**.
Das untere Diagramm nutzt immer die feste Höhenachse **0–2.000 m über
Meeresspiegel**. Die Fläche von 0 bis zur gespeicherten Startplatzhöhe ist
schraffiert und die Gelände-Oberkante markiert. Bodenwindpfeile stehen an
dieser Oberkante; unterhalb gibt es keine Windschichten. Nur das untere
Höhendiagramm wird so schraffiert, nicht das obere km/h-Diagramm.
Bei sehr nahen Schichten werden Pfeile innerhalb ihrer Stundenspalte leicht
seitlich versetzt, damit sie sich nicht überdecken. Niveaus unter dem
Startplatz und Werte ohne gültige umschliessende
Druckniveaus bleiben leer. Fehlende ICON-D2-Werte können aus ICON-EU stammen.
Liegt Gelände-Boden auf oder über 500 m, entfallen die separate 500-m-Kurve,
ihr Legendeneintrag und ihre Pfeilzeile. Auf oder über 1.000 m entfällt auch
die 1.000-m-Schicht; auf oder über 1.500 m entfällt auch diese Schicht.
**Boden bleibt die tatsächliche Geländehöhe**;
die untere Achsengrenze 0 ist nicht mit Gelände-Boden gleichzusetzen.
Bei Gelände über 2.000 m gibt es kein Höhenprofil in diesem Bereich.
Fehlende Daten sind Lücken bzw. `-`, niemals Windstille.
Ein Stationsprognose-Ersatz erzeugt keine geländebezogene Stundenseite.
Höhenwind bleibt eine Modellnäherung und keine Flugfreigabe.

**Fable-Grafikentwurf:** Die folgende Vorschau nutzt synthetische Beispieldaten
und die tatsächlichen Display-Schriften. Das freigegebene Layout ist im
Firmware-Renderer umgesetzt: gemeinsame Stundenspalten, Legende im oberen
Rahmen und ein vergrössertes Höhendiagramm. Die Windskala passt sich an die
vorhandenen Werte an. Das Böenband reicht nur von der gemeldeten Böenstärke
bis zum jeweiligen Grundwind.

![Fable-Entwurf für die Windprognose 09–20 Uhr](prognose-entwurf/fluggelaende-prognose-mockup.png)

![Fable-Entwurf bei Gelände-Boden auf 550 m: 1.000, 1.500 und 2.000 m darüber](prognose-entwurf/fluggelaende-prognose-mockup-boden550.png)

Die folgende Abbildung kommt direkt aus dem Firmware-Renderer, ebenfalls mit
synthetischen Beispieldaten und Gelände-Boden auf 550 m:

![Tatsächlicher Firmware-Renderer bei 550 m Gelände-Boden](prognose-entwurf/fluggelaende-firmware-boden550.png)


**Die zuletzt erfolgreich geladene Ortsprognose eines Gelaendes bleibt
erhalten und wird weiter angezeigt und ausgewertet**, bis eine neuere
Ortsprognose dieses Gelaendes erfolgreich geladen ist. Ein fehlgeschlagener,
leerer oder ungueltiger Abruf und das blosse Aelterwerden loeschen sie nicht
und ersetzen sie nicht durch die Stationsprognose. Dasselbe gilt fuer die
Zusatzabfragen des Starthoehenwinds. Sind die Werte aelter als drei
Stunden, werden sie auf dem Display **blass gezeichnet** (feines
Punktmuster in Symbol, Zahl und Pfeil; der Hintergrund bleibt frei, anders
als bei der Schraffur abgelaufener Stunden) und in ntfy mit **`?`**
gekennzeichnet: **Der letzte Wert wird weiter gezeigt, ist aber nicht
aktuell.** Das ist ein Hinweis, kein Ausschluss: Das Gelaende wird mit den
aelteren Werten weiter nach Windgrenzen und Startrichtung beurteilt und
angezeigt. Der Stern `*` bedeutet seit diesem Stand nicht mehr „aelter“,
sondern „Bodenwind statt Starthoehenwind“ (siehe oben). **Aeltere Prognosen koennen von
den tatsaechlichen Bedingungen deutlich abweichen.** Im Seitenkopf steht der
Stand der aeltesten verwendeten Prognose.

Grenzen dieser Speicherung: Die Ortsprognosen liegen **nur im Arbeitsspeicher
(PSRAM), nicht im Flash**. Nach Neustart, Stromausfall, Tiefschlaf oder einem
Firmwareupdate sind sie weg und werden neu geladen. Verworfen wird die
Prognose eines Gelaendes ausserdem, wenn es abgewaehlt wird, aus dem Umkreis
faellt oder seine Koordinaten geaendert werden. Deckt eine sehr alte
Ortsprognose keinen der drei angezeigten Tage mehr ab, ist sie nicht mehr
nutzbar; Tage, die sie nicht mehr enthaelt, bleiben fuer dieses Gelaende leer.
Unvollstaendige oder fehlende Ortsdaten werden nicht als Treffer gewertet.
Begrenzt der Dienst Anfragen (HTTP 429), pausieren alle Wetterabrufe eine Stunde.
Die Speicherschwelle ist keine Reservierung und garantiert keinen
ueberlastungsfreien Betrieb.

**Gruppenbild.** Vor den Seiten steht das Gruppenbild **Fluggelände**.
Welches Bild erscheint, entscheidet **ausschließlich der heutige Tag**: Hat
heute mindestens ein beobachtetes Gelände eine fliegbare Stunde zwischen 09
und 19 Uhr, die gerade läuft oder noch bevorsteht, kommt das Foto eines
startenden Piloten; sonst sitzt ein Pilot mit Gleitschirmrucksack am
Startplatz. Rechts auf dem Bild stehen die heute
noch passenden Gelände in derselben Reihenfolge wie auf der Heute-Seite, bei
vielen in zwei kleineren Spalten. Lange Namen werden gekürzt; passen selbst
dann nicht alle auf das Bild, nennt es die Anzahl der weiteren Gelände.
Die Heute-Seite selbst bleibt unverändert und zeigt auch Gelände, deren
passende Stunden bereits vergangen sind.
Konnte heute für **kein** Gelände
etwas geprüft werden (keine Ortsprognose geladen), erscheint der sitzende
Pilot mit dem Hinweis **Keine Prognosedaten**. Fehlende Daten gelten weder
als fliegbar noch als nicht fliegbar. Das Bild ist **keine
Flugwetterbewertung und keine Flugfreigabe**.

![Gruppenbild Fluggelände ohne Prognosedaten](images/gruppenbild-fluggelaende-keine-daten.png)

**Heute Fluggelände.** Die Seite zeigt für heute die Stunden **09 bis 19
Uhr** Ortszeit, eine Spalte je Stunde, und je Zeile ein Gelände mit
mindestens einer fliegbaren Stunde. „Fliegbar“ heißt hier nur: Wind in
Startplatzhöhe und Böe liegen innerhalb deiner Windgrenzen **und** der Wind
kommt aus einer zugelassenen Startrichtung des Geländes. Ist im WLAN-Menü
**Regen berücksichtigen** angehakt, darf die Ortsprognose des Geländes für
die Stunde außerdem **keinen Regen oder Schnee** melden (siehe unten). Das
ist eine technische Auswahl nach deinen Grenzwerten, keine Aussage zur
Flugsicherheit und keine Flugfreigabe. Sortiert ist nach
der Zahl fliegbarer Stunden, die meisten zuerst; bei Gleichstand steht das
nähere Gelände oben. Unter dem Namen stehen Startrichtungen, die Zahl
fliegbarer Stunden und, wenn Platz ist, die Entfernung.

In jeder Zelle steht:

- links das **Wettersymbol dieses Geländes für diese Stunde** (Ortsprognose
  des Geländes, dieselben Symbole wie im Wetterbericht; nachts bei klarem
  Himmel ein Mond). Es gibt keine gemeinsame Symbolzeile vom
  Stationsstandort. Fehlt der Wettercode, steht dort `?`.
- bei einer fliegbaren Stunde rechts der **Startsektor-Kreis** (Norden oben,
  echte 16 Sektoren; schwarz = zugelassene Startrichtungen, Ring =
  Rundumstart) mit dem **Windkeil außen**: ein gefülltes Dreieck auf der
  Seite, aus der der Wind kommt, dessen Spitze zum Kreis zeigt. Darunter
  steht `23/30`: **Wind in Startplatzhöhe / Bodenböe** in km/h. Damit der
  Kreis gut erkennbar ist (19 Pixel Durchmesser, doppelter Ring), ist das
  Wettersymbol auf dieser Seite etwas kleiner gezeichnet als im
  Wetterbericht. Kreis und Keil sitzen gemeinsam mittig in ihrem Feld; der
  Kreis rückt deshalb je nach Windrichtung um wenige Pixel.
- `-`, wenn die Stunde geprüft wurde und außerhalb der Grenzwerte oder der
  Startrichtungen liegt, oder wenn mit **Regen berücksichtigen** für diese
  Stunde Regen oder Schnee gemeldet ist. Das Wettersymbol zeigt den Grund.
- `?`, wenn Wind oder Böe für diese Stunde **nicht verfügbar** sind – auch
  kein passender Ersatz. Das ist keine Aussage über die Bedingungen und
  nicht dasselbe wie `-`.
- **`*` oder `**` am Wert** (über der kleinen Böenzahl bzw. neben dem
  Strich): Die Stunde ist mit einem Ersatzwind bewertet – `*` Bodenwind des
  Geländes statt Starthöhenwind, `**` Wind vom Wetterbericht des
  Stationsorts. Die Erklärung steht auch unten auf der Seite.
- **Blass gezeichnete Felder** zeigen den letzten geladenen Wert, der älter
  als drei Stunden ist. Die kleine Böenzahl und die Sternchen bleiben
  schwarz, damit sie lesbar sind.

![Beispiel: Zeichen und blasse letzte Werte](images/fluggelaende-heute-zeichen.png)

*Beispielwerte: in der zweiten Zeile ein Gelände mit über drei Stunden alten
Werten, 18 Uhr zusätzlich mit `*`.*

Wie der Wind in Startplatzhöhe bestimmt wird, steht oben unter „Wind in
Startplatzhöhe – so wird er bestimmt“. Wind, Richtung und Böe einer Stunde
stammen immer aus derselben Quelle; die Böe wird nie berechnet oder durch
einen anderen Wert ersetzt, auch wenn sie kleiner als der Wind gemeldet ist.
Alle Werte sind Modellschätzungen und können die tatsächlichen Verhältnisse
am Startplatz deutlich verfehlen.

Felder abgelaufener Stunden sind schräg schraffiert, je Gelände nach Datum
und Ortszeit seiner eigenen Prognose; die laufende Stunde noch nicht. Die
Bewertung des Feldes bleibt lesbar und unverändert.

**Höchstens sechs Gelände stehen auf einer Seite**, damit die Symbole lesbar
bleiben. Bei mehr Geländen folgen weitere Seiten, und der Titel lautet dann
**Heute Fluggelände Teil 1/2**, **Teil 2/2** usw. Hat heute kein Gelände eine
fliegbare Stunde, gibt es diese Seite nicht, weder in der Automatik noch
beim Blättern; es bleibt das Gruppenbild.

![Beispiel: Vorausschau Fluggelände für morgen und übermorgen](images/fluggelaende-vorausschau.png)

**Vorausschau Fluggelände.** Am Ende der Gruppe, nach den Höhenwind-Diagrammen,
zeigt die Vorausschau **morgen und
übermorgen**, jeweils **09, 12, 15 und 18 Uhr**, mit denselben Zellen und
derselben Sortierung. Ihr Titel trägt immer eine eigene Teilzählung:
**Vorausschau Fluggelände Teil 1/1**, bei mehr als sechs Geländen **Teil
1/2**, **Teil 2/2** usw. Die Zählungen von „Heute“ und „Vorausschau“ sind
getrennt. Ohne ein Gelände mit fliegbarem Termin entfällt auch diese Seite.

Ein Gelände ohne eigene Ortsprognose wird stundenweise mit dem Wind aus dem
Wetterbericht des Stationsorts bewertet (`**`), solange dieser nicht älter
als drei Stunden ist; sein Wettersymbol bleibt dann `?`. Gibt es auch den
nicht, erscheint das Gelände auf keiner der beiden Seiten – es ist dann
nicht bewertet, nicht „nicht fliegbar“. Lange Namen werden notfalls gekürzt.

Weder aktuelle noch aeltere Prognosen sind eine Flugfreigabe oder eine Aussage
zur Flugsicherheit; es gibt keine Gewaehr fuer die tatsaechlichen Bedingungen.
Im WLAN-Menue nennt die Statuszeile unter **Fluggelände**, wie viele
Ortsprognosen geladen sind, wie viele nicht aktuell sind und bei wie vielen
der letzte Abruf ohne Ergebnis blieb.

### Hangstart-Windrose

Nach der Tagesprognose folgt eine neue Windrosenseite. Sie zeigt alle
ausgewaehlten Hangstartgelaende im Umkreis sowie Hangstart-Favoriten,
unabhaengig von Prognose, Windgrenzen und Gelaendearten-Filtern der
Tagesprognose. Schleppgelaende werden nicht dargestellt.

Die Mitte entspricht der Bodenstation, bleibt aber ohne Beschriftung.
Schwarze Boegen zeigen die gespeicherten
Startrichtungen; der Abstand zur Mitte entspricht der Entfernung. Die Richtung
zeigt, **woher der Wind kommen muss**, nicht die geografische Lage des Gelaendes.
Leere Richtungen bleiben frei, ohne zusaetzliche Meldungen.

Die Windrose umfasst genau eine Seite. Neben jedem angezeigten Namen steht
der gespeicherte Startbereich, zum Beispiel `Fantasieberg NO-SW`, ohne schwarzen
Richtungskasten. Die Verbindungslinie beginnt in der Mitte des laengsten
zusammenhaengenden Startbereichs. Bei mehreren getrennten Bereichen zeigen die
Boegen weiterhin alle Bereiche; die Linie verweist auf den laengsten.
Bis zu 36 Namen passen auf die Seite, bevorzugt die naechsten Gelaende.
Weitere Namen werden als Anzahl gemeldet; ihre Boegen bleiben sichtbar.
Lange Namen und sehr lange Richtungsangaben werden bei Platzmangel gekuerzt.
Der eingestellte Umkreis bestimmt die feste Entfernungsskala.
Zusaetzlich ausgewaehlte Favoriten ausserhalb dieses Umkreises liegen am
aeussersten Ring; ihre tatsaechliche Entfernung bleibt beim Namen sichtbar.
Favoriten tragen vor der Entfernung das Kuerzel **Fav** (frueher ein Stern);
der Stern bedeutet bei Gelaenden nur noch "Wetterbericht nicht aktuell".
Gelaende ohne Richtungsangabe stehen ohne Verbindungslinie bei den Namen.
Der Schalter **Fluggelände-Seite
anzeigen** aktiviert die Geländeanzeigen. Die Windrose gehört zur Gruppe
**Kompass Fluggebiete** und wird mit deren Gruppenschalter unter
**Gruppenbilder** ein- und ausgeschaltet. Keine Flugfreigabe.

### Geländeliste nach Entfernung

![Beispiel: Liste der beobachteten Gelände in der Gruppe Kompass Fluggebiete](images/kompass-gelaendeliste.png)

Nach der Windrose folgt in der Gruppe **Kompass Fluggebiete** die Liste
**aller beobachteten Gelände**: die im Umkreis angehakten Gelände und alle
Favoriten, Hangstart- wie Schleppgelände, unabhängig von Prognose,
Windgrenzen und dem Geländearten-Filter. Sortiert ist nach der Entfernung
zur Bodenstation, **das nächste Gelände zuerst**. Je Gelände stehen:

- der **Startsektor-Kreis** mit den tatsächlichen Startrichtungen nach den
  16 Sektoren (Norden oben; zum Beispiel S, SSW und SW einzeln), bei
  Rundumstart ein Ring,
- der Name,
- die Entfernung zur Bodenstation, die **Starthöhe** aus der Datenbank und
  die Startrichtungen als Text; Favoriten tragen **Fav**.

Fehlt in der Datenbank die Starthöhe, steht **Starthöhe ?**; fehlen die
Startrichtungen, steht **Start ?** und im Kreis ein Fragezeichen. Es wird
nichts geschätzt. Achtzehn Gelände passen auf eine Seite; bei mehr folgen
weitere Seiten (**Teil 1/2**, **Teil 2/2** …). Ohne beobachtetes Gelände
gibt es keine Listenseite. Angehakte Gelände außerhalb des eingestellten
Umkreises werden nicht beobachtet und stehen deshalb nicht in der Liste.
Keine Flugfreigabe.

Einstellbar ist alles im WLAN-Bereich **Display** in der eigenen Karte
**Fluggelände** direkt unter den Displayeinstellungen:

- **Seite anzeigen** schaltet die Seite im Wechsel ein oder aus.
- **Gelaendearten auf der Displayseite**: Hangstart und Schlepp lassen sich
  getrennt an- oder abwaehlen. Beide sind standardmaessig aktiviert; ohne
  Haken werden keine Gelaende vorgeschlagen. Die Auswahl wirkt auf alle Tage
  und Favoriten, veraendert aber nicht die einzelnen Gelaendeauswahlen.
- **Umkreis** (5-300 km, Standard 30 km) bestimmt, welche Gelaende zur
  Auswahl stehen. Anfangs ist **kein Gelaende angehakt** - beobachtet wird
  nur, was ausdruecklich angekreuzt wurde. Die Umkreisliste wird automatisch
  vollstaendig geladen und zeigt den eingegebenen Radius bereits vor dem
  Speichern. Bis zu 120 Gelaende lassen sich gleichzeitig ankreuzen.
  Gespeicherte Auswahlen und Favoriten werden ebenfalls abschnittsweise
  nachgeladen.
- **Favoriten ausserhalb des Umkreises** findet man ueber die
  **Namenssuche**: Teil des Namens eintippen, echten Datenbanktreffer
  auswaehlen, uebernehmen. Freitext ohne Treffer legt nie ein neues Gelaende
  an; "Kein passendes GS-Gelände in der geladenen DHV-Datenbank gefunden"
  heisst nur, dass der Eintrag in diesem Datenstand fehlt.
- **Höhenwind-Diagramm**: Unter jedem angehakten Gelände und jedem
  Favoriten steht ein eigener Haken. Nur mit Haken bekommt das Gelände eine
  Diagrammseite, und nur an Tagen mit mindestens zwei fliegbaren Stunden.
  Der Haken ist anfangs aus, wird mit **Fluggelände speichern** dauerhaft
  gespeichert und ist Teil der Einstellungssicherung. Wird ein Gelände
  abgewählt, entfällt sein Haken.
- **Windgrenzen**: minimale und maximale Windstaerke sowie maximale Boee in
  km/h. Ohne diese Grenzen zeigt die Seite bewusst keine Vorschlaege,
  sondern "Windgrenzen einstellen" - es gibt keine eingebauten
  "sicheren" Werte. Stunden ohne Boeenwert oder mit Wind/Boeen ausserhalb
  der Grenzen werden nie als passend gewertet.
- **Regen berücksichtigen** (Haken bei den Windgrenzen, anfangs aus):
  - **Ohne Haken** gilt eine Stunde als fliegbar, wenn der Wind passt
    (Windgrenzen, Böe, Startrichtung) – wie bisher.
  - **Mit Haken** gilt sie nur als fliegbar, wenn der Wind passt **und** die
    Ortsprognose dieses Geländes für diese Stunde keinen Regen oder Schnee
    meldet. Als Regen oder Schnee zählen die Wettercodes für Niesel, Regen,
    gefrierenden Regen, Schneefall, Regen- und Schneeschauer sowie Gewitter
    (WMO-Codes 51–67, 71–77, 80–86, 95–99). Nebel und Bewölkung zählen
    nicht.
  - **Fehlt der Wettercode einer Stunde**, wird sie auch mit Haken **nur
    nach dem Wind bewertet**. Das Wettersymbol zeigt dann `?`: Das Wetter
    ist unbekannt, es wird nicht als trocken angenommen.
  - Der Haken wirkt überall gleich: auf „Heute Fluggelände“ und
    „Vorausschau Fluggelände“, auf deren Sortierung nach fliegbaren Stunden,
    auf das Gruppenbild Fluggelände (startender oder sitzender Pilot) und
    auf die Frage, ob ein Gelände seine Höhenwind-Diagrammseite bekommt
    (mindestens zwei fliegbare Stunden). Auf den Seiten steht dann hinter
    den Grenzwerten **ohne Regen/Schnee**.
  - Er wird mit **Fluggelände speichern** dauerhaft gespeichert und ist Teil
    der Einstellungssicherung. Nach dem Update ist er aus.
  - Die Auswahl beruht auf Modellprognosen. Sie ist keine Flugwetterberatung
    und keine Flugfreigabe.

### Gelaende bearbeiten, anlegen und loeschen

Die Karte **Fluggelände** enthaelt einen Editor fuer den wirksamen
Datenbestand:

- **Bearbeiten:** Jedes Gelaende (auch jedes der 982 eingebauten) laesst
  sich ueber den Knopf **Bearbeiten** direkt an jeder Zeile der
  Umkreisliste, der Namenssuche und der Favoritenliste oeffnen -
  unabhaengig davon, ob es angehakt ist - und vollstaendig
  aendern: Name (UTF-8 mit Umlauten), Breite/Laenge, Startplatzhoehe,
  Art (Hangstart oder Schleppgelaende) und die zugelassenen Startrichtungen.
  Die Hoehe kann im Editor manuell eingetragen oder anhand der Koordinaten
  beim Open-Meteo-Hoehenmodell abgefragt werden. Modellwerte sind keine
  Vermessung und sollten mit den DHV-Gelaendedaten abgeglichen werden. Die
  gespeicherte Hoehe beeinflusst die Ortsprognose; sie wird nicht zusaetzlich
  auf dem externen Display ausgegeben. Die Gelaende-ID
  bleibt dabei immer erhalten - Haken, Favoriten und Sicherungen zeigen
  weiter auf dasselbe Gelaende. Wird ein eingebautes Gelaende exakt auf
  seine Originalwerte zurueckgestellt, verschwindet der gespeicherte
  Aenderungseintrag von selbst.
- **Neu anlegen:** Eigene Gelaende bekommen eine dauerhafte, kollisionsfreie
  ID und sind sofort normale Datenbankzeilen: Namenssuche, Umkreisliste,
  Beobachtung und Prognoseabgleich behandeln sie wie eingebaute Gelaende.
  Beobachtet wird auch ein neues Gelaende erst nach ausdruecklichem
  Anhaken.
- **Loeschen:** Der rote Knopf **Gelaende loeschen** im Editor entfernt das
  Gelaende nach einer Rueckfrage, die das Gelaende beim Namen nennt,
  dauerhaft aus dem
  wirksamen Datenbestand - es verschwindet sofort aus Suche, Umkreisliste,
  Beobachtung, Favoriten und von der Displayseite. Bei eingebauten
  Gelaenden bleibt die Basisdatenbank im Flash unveraendert; gespeichert
  wird eine Loeschmarke, die auch Neustarts uebersteht. Die ID eines
  geloeschten eigenen Gelaendes wird **nie wiederverwendet**.
  Wiederherstellen laesst sich ein geloeschtes Gelaende nur ueber den
  Import einer Konfigurationssicherung von vor dem Loeschen.

Aenderungen, neue Gelaende und Loeschmarken werden **atomar in den
Einstellungsspeicher (NVS)** geschrieben: erst wenn der Schreibvorgang
bestaetigt ist, gilt der neue Datenbestand - schlaegt er fehl, bleibt mit
klarer Fehlermeldung alles beim Alten. Platz ist fuer bis zu
**200 geaenderte, eigene oder geloeschte Gelaende**; danach meldet der
Editor "Speicher voll". Alles ueberlebt Neustarts und normale
Einstellungs-Speichervorgaenge.

Die Auswahl, die Grenzen **und der komplette eigene Datenbestand
(geaenderte, neue und geloeschte Gelaende)** wandern mit der
Konfigurationssicherung; nach einem Import koennen geloeschte Gelaende also
nicht ungewollt wiederauferstehen. **Achtung:** Das vollstaendige
USB-Image ueberschreibt beim Flashen **alle** Einstellungen inklusive des
Gelaende-Editors - vorher eine Sicherung exportieren und danach wieder
importieren.
**Wichtig:** Auch die lokale Modellprognose bildet Gebirge, Taeler und
kleinraeumige Bedingungen nur begrenzt ab. Die Seite ist
**keine Flugfreigabe** und kein Ersatz fuer
Wetterbriefing, Gelaenderegeln und eigene Beurteilung vor Ort. Ob ein
Gelaende aktuell geoeffnet, genehmigt oder bespielbar ist, weiss die
Datenbank nicht.

## DHV-XC: Fluege des eigenen Vereins

Die Vereins- und allgemeinen DHV-XC-Abrufe wurden erfolgreich am Geraet
getestet. Die Station fragt die oeffentliche Flugliste des DHV-XC so ab wie
das offizielle DHV-Widget fuer Vereinshomepages. Eine Anmeldung ist dafuer
nicht vorgesehen.

Zusaetzlich zeigt **DHV-XC allgemein** die nach XC-Punkten besten sechs
oeffentlichen Fluege des letzten Flugtages, unabhaengig vom Verein. Gibt es
an diesem Tag weniger, bleiben Zeilen frei; das Flugdatum wird angezeigt.
Der allgemeine Abruf funktioniert ebenfalls erfolgreich mit dem echten Dienst.

### Einrichten

Im WLAN-Menue unter **Settings** die Karte **DHV-XC** oeffnen. Dort gibt es
**Mein Verein 1** und **Mein Verein 2**. Ein Verein genuegt; den zweiten
einfach leer lassen:

- **Vereins-ID:** die Nummer des Vereins im DHV-XC, eine ganze Zahl.
  Das ist der Wert `club` des offiziellen DHV-Widgets
  (`<dhv-flights club="...">`). Leer bedeutet: kein Verein.
- **Anzeigename (optional):** nur eine Beschriftung, bis DHV-XC den
  Vereinsnamen geliefert hat. Der Name waehlt keinen Verein aus.

**Es gibt keine Suche nach dem Vereinsnamen.** Kennst du die Nummer nicht,
schau im Seitenquelltext einer Vereinsseite mit DHV-Widget nach oder frage
den Verein bzw. den DHV.

Mit **DHV-XC speichern** uebernehmen. Unter jedem Verein steht danach der
Status, zum Beispiel
`Verein laut DHV-XC: ... | 7 Fluege am 12.07.2026 | Stand 12.07. 18:00`.
**Stimmt der dort genannte Vereinsname nicht, ist die ID falsch.** Stimmt
er, vergleiche Flugtag und Fluege einmal mit der DHV-XC-Seite deines Vereins;
erst dann ist die ID wirklich geprueft.
Der erste Abruf folgt kurz nach dem Speichern, danach alle 30 Minuten,
solange Display, Internet und Uhrzeit vorhanden sind.

### Die Seiten auf dem Display

![Beispiel mit erfundenen Testdaten: sechs Fluege eines Vereins](images/bedienung-dhv-xc.png)

*Layoutbeispiel mit erfundenen Testdaten, keine echten Fluege.*

- Oben stehen der Vereinsname, der letzte Flugtag mit Anzahl der Fluege und
  rechts `Flugseite 1/2`, bei mehreren Vereinen zusaetzlich `Verein 1/N`.
- Jede Seite zeigt **sechs Fluege**. Gezeigt wird der letzte Tag, an dem der
  Verein geflogen ist, mit **hoechstens zwoelf Fluegen** auf ein oder zwei
  Seiten. Gab es mehr, steht dort `beste 12 von mehr`: Es sind die zwoelf
  Fluege mit den meisten XC-Punkten.
- Hat dieser Tag weniger als sechs Fluege, fuellen **aeltere Fluege desselben
  Vereins** die Seite auf sechs auf. Darum steht bei jedem Flug sein eigenes
  Datum. Bei sieben bis zwoelf Fluegen kommen keine aelteren dazu.
- Reihenfolge: neuester Tag zuerst, innerhalb eines Tages die meisten
  XC-Punkte zuerst.
- **Beim Datumswechsel ist die Trennlinie dicker.** Die Nummerierung beginnt
  an jedem Tag wieder bei **1**, auf einer Folgeseite desselben Tages laeuft
  sie weiter. Darum koennen mehrere Fluege die Nummer 1 haben.
- Je Flug zwei Zeilen: links Pilot und Startplatz, daneben XC-Punkte und
  Datum, XC-Strecke und Start-/Landezeit, XC-Schnitt und Flugdauer.
- Die **XC-Punkte sind weiss auf schwarzem Grund hervorgehoben**. Die
  Anzeige schreibt beispielsweise **„ältere“** mit Umlaut statt `aeltere`.
- `n.v.` bedeutet: DHV-XC hat diesen Wert nicht geliefert.
- **XC-Schnitt\*** in km/h ist von der Station berechnet: XC-Strecke geteilt
  durch die gesamte Flugdauer. Das ist keine tatsaechliche Fluggeschwindigkeit
  und nicht die Geschwindigkeit der DHV-XC-Wertung.
- Die Uhrzeiten erscheinen so, wie DHV-XC sie liefert.

Ein schwarzer Balken unter der Kopfzeile nennt Probleme: Der letzte Abruf ist
fehlgeschlagen (die Seite zeigt dann den aelteren Stand) oder DHV-XC hat
keinen Vereinsnamen geliefert.

Die Vereinsseiten laufen im normalen Seitenwechsel mit, **solange keine
Piloten empfangen werden**. Bei Empfang wechseln weiterhin nur Radar und
OGN; die Vereinsseiten erreichst du dann, indem du die Taste laenger als
3 Sekunden haeltst und danach blaetterst.

### Wenn statt Fluegen eine Fehlermeldung erscheint

Die Meldung steht auf der Vereinsseite und im WLAN-Menue unter dem Verein.
Die Station versucht es nach fuenf Minuten von selbst erneut.

| Meldung | Was sie bedeutet |
|---|---|
| `DHV-XC: Server per DNS nicht gefunden` | Die Station hat Internet-Probleme oder der Router loest den Namen nicht auf. |
| `DHV-XC: Server nicht erreichbar` | Keine Verbindung zum DHV-Server. |
| `DHV-XC: TLS-Handshake abgelehnt` | Die gesicherte Verbindung kam nicht zustande, zum Beispiel bei falscher Uhrzeit. |
| `DHV-XC: keine Antwort des Servers nach 30 s` | Verbunden, aber der Dienst hat nichts gesendet. |
| `DHV-XC: Verbindung endet ohne Antwort` | Der Server oder ein Geraet dazwischen hat die Verbindung beendet. |
| `DHV-XC HTTP 403: Zugriff verweigert` (auch 401) | Der Dienst lehnt den Abruf ab. |
| `DHV-XC HTTP 404: Adresse nicht gefunden` | Der Dienst kennt die Adresse nicht (mehr). |
| `DHV-XC HTTP 429: zu viele Anfragen` | Der Dienst bremst; spaeter klappt es meist wieder. |
| `DHV-XC HTTP 5xx: Serverfehler` | Stoerung beim Dienst. |

Steht hinter der Meldung eine Klammer wie `(esp 0x8008, tls -0x0000, ...)`,
gib sie bei einer Rueckfrage bitte **vollstaendig** weiter. Keine dieser
Meldungen sagt etwas darueber, ob die Vereins-ID stimmt. Der DHV-XC-Abruf und
die zugehoerige Fehleranzeige wurden erfolgreich getestet.

Mehr zu Quelle, Abruf und Fehlerbehandlung: [DHV-XC](dhv-xc.md).

## Weitere WLAN-Funktionen

### Dashboard: empfangene Daten ansehen

**Weather stations** zeigt ueber Funk empfangene Stationen mit Wind, Boeen,
Temperatur und weiteren verfuegbaren Werten. Klicke eine Station fuer Details
an. Diese Liste ist nicht die Liste deiner Internet-Widgets. Hier kann auch
Luftfeuchte stehen; auf den Displayseiten wird sie nicht dargestellt.

**Live traffic** zeigt empfangene Luft- und Bodenziele samt Quelle, Zustand,
Entfernung und weiteren Daten. Die Webliste und das Display koennen wegen
der Displayfilter und unterschiedlicher Anzeigedauern voneinander abweichen.

Die Karte **OGN Favoriten** erscheint oben im Dashboard, sobald mindestens ein
OGN-Favorit in den Displayeinstellungen eingeschaltet ist. Sie zaehlt die
Favoriten, die das externe Display gerade aus OGN-Daten anzeigt: Position
hoechstens drei Minuten alt, nicht gleichzeitig selbst per Funk empfangen und
keine doppelten Rufzeichen - dieselbe Zaehlung wie auf den OGN-Displayseiten,
ohne zusaetzliche Abfrage.

Die Uebersicht und Verlaufskurven helfen einzuschaetzen, ob Daten empfangen
werden und die WLAN-Verbindung stabil ist. Empfangsaktivitaet und WLAN-Signal
lassen sich ueber die letzten 24 Stunden ansehen. Ein fehlender Wert
bedeutet nicht automatisch einen gemessenen Wert von null.

### Tools

**Sensor firmware update** zeigt den Fortschritt einer laufenden
Sensoraktualisierung. Das ist keine Aktualisierung dieser Bodenstation.

**Repeater analysis** zeigt, welche empfangenen Meldungen auch ueber
Weiterleitungsstationen ankamen. Du kannst Zeitfenster von 5, 15, 30 oder
60 Minuten waehlen und die Paketliste aufklappen. **Reset** setzt die
Auswertung zurueck, nicht deine Stationseinstellungen.

Unter **Senders** stehen auch alle im Dashboard sichtbaren Piloten mit
tatsaechlichem FANET-Empfang, nicht nur Wetter-/Firmwaregeraete.
Empfang ueber mehrere Protokolle ergibt dieselbe FANET-Adresse nur einmal;
reine FLARM-/ADS-L-/OGN-Adressen werden nicht als FANET ausgegeben.
**No repeater statistics** bedeutet, dass die begrenzte Repeaterauswertung
fuer diesen Sender keine Daten mehr hat; die FANET-Adresse bleibt sichtbar.
Reset loescht diese Statistik, nicht die Dashboard-Piloten.

**APRS / OGN console** zeigt Meldungen der entsprechenden Weiterleitung.
Bei ausgeschalteter OGN-Freigabe erscheint dort nichts. **Clear** leert die
Meldungsanzeige, schaltet aber keine Weiterleitung ab.

### Limit access: Einstellungen schuetzen

Unter **Settings / Limit access** kannst du ein Zugriffspasswort setzen,
aendern oder entfernen. Neues Passwort zweimal eingeben und mit
**Set password** beziehungsweise **Change password** bestaetigen.

Der Schutz verhindert unberechtigte Aenderungen, verbirgt aber nicht die
lesbaren Stationsdaten vor anderen Teilnehmern desselben Netzes.
WLAN-Passwoerter und Zugriffspasswort getrennt behandeln und nur in einem
vertrauenswuerdigen Netzwerk verwalten.

### System: Portal, Neustart und Sicherung

**Breezedude portal:** Mit **Link to my Breezedude account** kannst du die
Station deinem Konto zuordnen. Dafuer muessen Diagnosemeldungen freigegeben
und vom Dienst angenommen sein; fuer Aenderungen musst du entsperrt sein.
Den angezeigten einmaligen Verknuepfungslink innerhalb von 15 Minuten
verwenden. Fehlermeldungen des Portals beachten.

**Restart** startet die Station neu. Dabei wird die Verbindung
voruebergehend unterbrochen; die gespeicherten Einstellungen bleiben bestehen.

**Export configuration** liest die gespeicherten Einstellungen frisch vom
Geraet und sichert System/Funk, WLAN, Display, alle 15 Favoriten samt
OGN/Labels/Filtern, alle zwoelf Wetter-Widgets mit Ansicht/Einheit/
Zeitraum/Zeitzone, Radar-/Seitenwechseloptionen, Uhrseite, die beiden
DHV-XC-Vereine, ntfy sowie die kompletten **Fluggelände**-Daten:
Beobachtungsauswahl, Favoriten, Umkreis und Windgrenzen **und den ganzen
eigenen Gelaende-Datenbestand** (bearbeitete eingebaute Gelaende, selbst
angelegte Gelaende mit ihren festen IDs und die Loeschmarken geloeschter
Gelaende).
Zuerst entsperren; gesperrt wird keine unvollstaendige Sicherung ausgegeben.
Der Export wartet, bis alle Abschnitte vollstaendig gelesen sind - auch die
Gelaende-Datenbank wird seitenweise komplett abgeholt, bevor die Datei
entsteht.
Ungespeicherte Formulareingaben vorher mit dem jeweils passenden Knopf
speichern oder verwerfen und den Gelaende-Editor schliessen. Andernfalls
startet weder Export noch Import, damit keine Aenderungen unbemerkt fehlen.
**Achtung: Die Sicherung enthaelt auch
WLAN-Passwoerter, ggf. den ntfy-Zugriffstoken und den gesalzenen Pruefwert
des Web-Zugriffspassworts.** Bewahre sie geschuetzt auf und veroeffentliche
sie nicht: Anhand des Pruefwerts koennen Passwoerter offline erraten werden.
Das Web-Zugriffspasswort wird mit dem Pruefwert wiederhergestellt: Danach
gilt das Passwort der Sicherung, alle anderen Sitzungen enden und der
importierende Browser bleibt eine Stunde entsperrt. Die Sicherung einer
Station ohne Passwort **entfernt** ein gesetztes Passwort; die
Sicherheitsabfrage vor dem Import weist auf beides hin. Ist das Passwort
bereits dasselbe, bleibt alles unveraendert und niemand wird abgemeldet.
Ein unbekanntes Passwort aus einer fremden Sicherung laesst sich wie ein
vergessenes per Taste an der Station entsperren und neu setzen. Alte Sicherungen
ohne Pruefwert aendern das aktuelle Passwort nicht. Geraeteidentitaeten und
empfangene Piloten/Caches sind nicht Teil der Datei.
Mit **Import configuration** waehlst du eine vorherige Sicherung aus.
Fehlende Felder alter Sicherungen bleiben auf dem aktuellen Geraetestand
(auch Uhr, OGN, Token und der Gelaende-Datenbestand). Unbekannte oder
ungueltige Werte werden abgelehnt,
bevor etwas geschrieben wird. Die Einstellungsgruppen
werden nacheinander gespeichert, WLAN zuletzt; die Gelaende-Datenbank wird
**vor** der Beobachtungsauswahl eingespielt, damit eigene Gelaende-IDs beim
Wiederherstellen schon existieren, und erst nach dem letzten uebertragenen
Teil in einem Schritt uebernommen. Loeschmarken in der Sicherung sorgen
dafuer, dass einmal geloeschte Gelaende durch den Import nicht
wiederauferstehen. Erst nach bestaetigtem Speichern und Ruecklesen auch der
Gelaendeauswahl und des eigenen Gelaende-Datenbestands erscheint Erfolg.
Dabei wird jeder Gelaende-Eintrag der Sicherung einzeln verglichen; fehlt
einer oder weicht er ab, gilt der Import als fehlgeschlagen. Deshalb behaelt
der Import auch eine Aenderung, die inzwischen genau dem Datenbankeintrag der
Firmware entspricht, als eigenen Eintrag (zaehlt als "geaendert", aendert an
der Anzeige nichts). Im Gelaende-Editor verschwindet ein solcher Eintrag wie
bisher, sobald das Gelaende mit den Datenbankwerten gespeichert wird.
Sicherungen ohne die Angabe `custom` werden genauso geprueft; dieselbe
Gelaende-ID zweimal in einer Datei wird vor dem ersten Schreiben abgelehnt.
Bei Abbruch/Verbindungsverlust
kann ein Teil bereits uebernommen sein; es gibt kein automatisches
Zuruecksetzen. Die Formulare zeigen danach den tatsaechlichen Geraetestand. Ergebnis pruefen, ggf. neu mit dem wiederhergestellten WLAN
verbinden und erneut importieren.

Das Ruecklesen umfasst auch die komplette Gelaende-Datenbank: feste IDs,
Namen, Koordinaten, Art, Startrichtungen und Loeschmarken. Bei einer Aenderung
zwischen den Export-Teilseiten wird keine gemischte Datei ausgegeben.
Sicherungsdateien duerfen bis zu 256 KiB gross sein; die einzelnen
WebSocket-Abschnitte bleiben unter 8 KiB.

**Achtung beim USB-Flashen:** Das vollstaendige 8-MiB-USB-Image
ueberschreibt den gesamten Einstellungsspeicher (NVS) - alle hier
beschriebenen Einstellungen inklusive Gelaende-Editor gehen dabei verloren.
Vor dem Flashen **Export configuration** ausfuehren und die Sicherung
danach wieder importieren; ein Ueberleben der Einstellungen ueber das
Factory-Image hinweg gibt es nicht.

Die **System console** zeigt Betriebs- und Fehlermeldungen. Die zusaetzlichen
Detail-Schalter fuer den normalen Betrieb ausgeschaltet lassen; insbesondere
Empfangsdetails koennen den regulaeren Empfang beeinflussen.
Die automatische oder manuelle Aktualisierung der Bodenstation ueber diese
WLAN-Oberflaeche wird in dieser Ausgabe nicht angeboten.

## Haeufige Fragen

| Beobachtung | Was du pruefen kannst |
|---|---|
| Ich sehe Piloten im Dashboard, aber nicht auf dem Display. | Display aktiv? Funkquelle und Zielart angehakt? **Nur Favoriten anzeigen** eingeschaltet? Passt der Favorit genau? |
| Es erscheint Wetter, obwohl noch etwas empfangen wird. | Entscheidend sind die nach deinen Displayfiltern angezeigten Piloten, nicht saemtliche empfangenen Meldungen. |
| Nach dem letzten Empfang bleibt das Radar noch stehen. | Ein Ziel bleibt bis zu drei Minuten nach der letzten Positionsmeldung sichtbar. Danach beginnt der Seitenwechsel. |
| Ich habe etwas geaendert, aber das Display reagiert nicht. | **Display speichern** statt nur **Save** verwendet? Erfolgsmeldung abgewartet? Die Anzeige aktualisiert sich nicht sofort; einige Sekunden warten. |
| Das Bild bleibt trotz ausgeschaltetem Display sichtbar. | Das letzte Bild kann stehen bleiben. Zum Aktualisieren **Display aktiv** wieder einschalten und speichern. |
| Ein Widget fehlt. | Richtige Stations-ID? Bei lokalen Piloten: als Radar-Widget ausgewaehlt und dort aktiviert? Internet und angezeigten Fehler pruefen. |
| Das Widget zeigt alte Werte. | Messalter im Widget und **Abruf vor ...** darunter getrennt pruefen. Auch die Wetterstation selbst kann laenger keine neue Messung geliefert haben. |
| Es steht **Keine Widgetseiten aktiviert** da. | Mindestens eine Widget-Stations-ID eintragen oder den Wetterbericht einschalten. |
| Der Wetterbericht passt zum falschen Ort. | Gespeicherten Standort unter **Station** pruefen. Die Widget-ID bestimmt nicht den Vorhersageort. |
| ntfy zeigt keinen Text oder sendet keine Bestaetigung. | ntfy aktiviert und separat gespeichert? Server, Thema, Internet und Statuszeile pruefen. Der Token muss Lesen und Schreiben erlauben. Fuer Text **Display aktiv** einschalten. |
| Statt Radar oder Wetter sehe ich nur einen Text. | Eine ntfy-Daueranzeige ist aktiv. **Stopp** ins abonnierte Thema senden oder die angegebene Dauer abwarten. |
| Alle Eingabefelder sind gesperrt. | Mit **Unlock** entsperren; einige grundsaetzlich nicht verfuegbare Optionen bleiben trotzdem grau. |
| Empfangene Wetterstationen erscheinen nicht als Display-Widget. | Im Dashboard empfangene Stationen und Internet-Widgets sind getrennt. Gewuenschte Breezedude-ID unter **Display / Wetterstation widgets** eintragen. |
| Fuer eine Aenderung kommt eine Fehlermeldung. | Eingabe korrigieren, erneut mit dem passenden Knopf speichern und die Bestaetigung abwarten. Die Oberflaeche gegebenenfalls neu laden. |
