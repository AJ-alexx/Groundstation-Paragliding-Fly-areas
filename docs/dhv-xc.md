# DHV-XC: Vereinsfluege auf dem E-Paper

Stand flat.23-testneobeta2, 11.12.2026.

**Ab flat.35:** Zusätzlich zu den Vereinsseiten gibt es eine allgemeine Seite
ohne Vereinsfilter. Sie zeigt maximal sechs Flüge des letzten vom Dienst
gemeldeten Flugtages nach XC-Punkten. Sind es weniger, bleiben Zeilen leer;
ältere Tage werden nicht beigemischt. Datum, Abrufstand und Fehler erscheinen
auf der Seite. Der Abruf erfolgt wie bei den Vereinen alle 30 Minuten.
Die allgemeine Anfrage ist am tatsächlichen DHV-Dienst noch nicht bestätigt.
Der allgemeine Abruf wartet bei aktiven Trackingzielen oder weniger als 64 KiB
freiem internem RAM und wird bei neuem Verkehr während des Abrufs an den Prüfpunkten
abgebrochen. Ein vorhandener älterer Stand bleibt mit Warnung sichtbar.
Das schützt nicht gegen jede Lastspitze; der Betrieb unter realer Funk- und
OGN-Last muss am Gerät geprüft werden. Die bestehenden Vereinsabrufe sind
von dieser zusätzlichen Aufschieberegel nicht betroffen.

**Der Nutzer hat den Abruf mit der richtigen Vereins-ID am Geraet als
funktionierend bestaetigt.** flat.21 meldete dort noch
`DHV-XC HTTP -1: HTTP-Fehler`; flat.22 behebt eine im Programm gefundene
Ursache dieser Meldung und nennt Fehler ohne HTTP-Status genau (siehe
[Fehlermeldung vom Geraet](#fehlermeldung-vom-geraet-http--1)). Die Firmware
spricht den Dienst so an, wie es die offizielle Web-Komponente des DHV tut.
Aus der Buildumgebung war kein DHV-Server erreichbar (der dortige Namensdienst
loest nur wenige Entwicklerdomains auf; das ist keine Stoerung des DHV).
Aus dieser Umgebung wurde deshalb **keine echte Antwort** geprueft.
Die automatischen Tests verwenden einen **lokalen Test-Server**, der Anfragen
in der Form des offiziellen Widgets mit erfundenen Beispielfluegen beantwortet
(siehe [Pruefung](#pruefung-mit-lokalem-test-server)).

## Was die Firmware macht

- **Ein oder zwei Vereine**, im WLAN-Menue unter **Settings / DHV-XC** als
  **Mein Verein 1** und **Mein Verein 2**. Nichts ist fest eingebaut, beide
  sind anfangs leer; ein Verein allein genuegt, der zweite bleibt einfach leer.
- Je Verein eigene Displayseiten mit **sechs Fluegen pro Seite**.
- Gezeigt wird der **letzte Tag, an dem der Verein Fluege hat** (nicht
  zwingend heute), mit **hoechstens zwoelf Fluegen**: 6 Fluege ergeben eine
  Seite, 7 bis 12 zwei. Zwei Vereine ergeben also hoechstens vier Flugseiten.
- Hatte der Tag **mehr als zwoelf Fluege**, erscheinen die **zwoelf mit den
  meisten XC-Punkten**. Die Seite sagt das (`beste 12 von mehr`), der Status
  im WLAN-Menue ebenfalls. Der Tag wird dann nicht als vollstaendig ausgegeben.
- Hat der Tag **weniger als sechs** Fluege, wird die eine Seite mit **aelteren
  Fluegen desselben Vereins** auf sechs aufgefuellt. Bei 7 bis 12 Fluegen
  kommen keine aelteren dazu. Gibt es insgesamt weniger als sechs, bleiben
  Zeilen leer; es wird nichts erfunden.
- Reihenfolge: Tage absteigend, innerhalb eines Tages XC-Punkte absteigend.
  **Jeder Flug traegt sein eigenes Datum.**
- Seit flat.23 trennt eine **drei Pixel dicke Linie** verschiedene Flugtage;
  innerhalb eines Tages ist die Linie einen Pixel duenn. Die **Nummerierung
  beginnt pro Tag bei 1**, nicht pro Seite. XC-Punkte stehen **weiss auf
  schwarzem Grund**, fehlende Werte dagegen unbetont als `n.v.`. Die dicke
  Linie waechst nach oben, das Punktefeld behaelt seinen Abstand zu ihr.
- Die Anzeige nutzt die vorhandenen Umlaute, etwa **„ältere“** beim
  Auffuellen mit Fluegen vorheriger Tage. Keine neue Schrift oder Bildpuffer.
  Fehlermeldungen des Abrufs stehen weiter mit `ae/oe/ue` da; sie sind
  zugleich Statustexte der Web-API.
- Je Flug: Pilot, Startplatz, XC-Punkte, XC-Strecke in km, XC-Schnitt in
  km/h, Start- und Landezeit, Flugdauer. Fehlt ein Wert in der Antwort,
  steht `n.v.` da.
- Kopf der Seite: Vereinsname, Flugtag mit Anzahl, bei zwei Vereinen
  `Verein 1/2`, dazu `Flugseite 1/2`, Vereins-ID und Stand des Abrufs.
- Die Seiten laufen im Seitenwechsel **ohne Empfang** mit und sind nach dem
  Freigeben aller Seiten (Taste laenger als 3 Sekunden) per Taster erreichbar.
  Der Umlauf bei Empfang bleibt unveraendert: nur Radar und OGN.
- Die Weboberflaeche zeigt keine Flugliste, nur Einstellung und Status.

## Einrichten: Vereins-ID statt Vereinsname

**Es gibt keine Vereinssuche nach Namen.** Die offizielle Schnittstelle
kennt nur einen Filter nach Nummer; ein Dienst, der einen Vereinsnamen sicher
in diese Nummer aufloest, ist nicht belegt. Deshalb heisst das Feld
**Vereins-ID** und nimmt nur eine ganze Zahl. Der optionale **Anzeigename**
ist reine Beschriftung und waehlt keinen Verein aus.

Die Vereins-ID ist der Wert des Attributs `club` der offiziellen
DHV-Komponente, z.B. `<dhv-flights club="123">` auf einer Vereinshomepage.
Wer sie nicht kennt, findet sie im Seitenquelltext einer Vereinsseite, die
das DHV-Widget einbindet, oder fragt den Verein bzw. den DHV.

**Die ID pruefen:** eintragen, **DHV-XC speichern**, abwarten. Der Status
unter dem Feld und die Displayseite nennen dann den Vereinsnamen, den
DHV-XC selbst geliefert hat (`Verein laut DHV-XC: ...`). Passt er nicht,
ist die ID falsch. Passt er, bitte zusaetzlich Flugtag und Fluege einmal mit
der DHV-XC-Seite des Vereins vergleichen: Der Name in der Antwort ist ein
starker Hinweis, aber fuer sich allein kein Beweis, dass die Nummer genau
diesen Verein filtert. Nennt die Antwort mehr als einen Verein, verwirft die
Station sie vollstaendig und meldet `Liste nennt mehrere Vereine`.

### Hinweis zur ID des 1. Bamberger Gleitschirm Club e.V.

Fuer diesen Verein wurden `12852` und der URL-Parameter
`numidaddress=-12852` genannt. Beides stammt aus der Auskunft eines
KI-Assistenten und ist **unbestaetigt**:

- `numidaddress` kommt weder in der offiziellen Komponente noch in einem der
  unten genannten oeffentlichen Clients vor. Die Firmware sendet ihn nicht.
- Ob `12852` die `club`-ID dieses Vereins ist, laesst sich nur wie oben
  beschrieben am Geraet feststellen. Bis dahin ist es eine Vermutung.
- In den hier erreichbaren oeffentlichen Quellen (GitHub-Codesuche, npm,
  Websuche, auch nach der Vereinsseite) war keine ID des Vereins zu finden.
  Eine in zwei GitHub-Projekten stehende `2` ist nur die Position in einer
  alphabetischen Vereinsliste und keine DHV-XC-ID.

## Belegte Grundlage

Paket [`@dhvde/widgets`](https://www.npmjs.com/package/@dhvde/widgets),
Version **1.1.4** vom 16.02.2026, Autor laut Paket „Deutscher Gleitschirm-
und Drachenflugverband e.V.“, Lizenz **MIT**. Beschreibung: „Widget
(WebComponent) to list DHV XC flights on club or pilot websites“.
Gelesen wurden README und Quelltext aus dem Archiv der npm-Registry
(SHA-1 `a3b758f126d9e01e59417ecd775326ca87d36550`, SHA-256
`71fec9dfa583f62adfa7bc1a1a8b208bcfe10baf599a351a21ade1eb29182cbe`).
Das Paket wurde nicht installiert, nicht ausgefuehrt und ist kein Teil der
Firmware; es wurde kein Code daraus uebernommen.

| Aus der Komponente | Wert |
|---|---|
| Adresse | `https://api.dhv.de/xc` + `/` + `/fli/flights`, einfacher GET |
| Anmeldung | keine: keine Kopfzeilen, Cookies oder Token |
| Vereinsfilter | Attribut `club` („Filter nach ID des Clubs“) wird zu `clubid=<Zahl>` |
| Sortierung/Blaettern | `navpars={"start":0,"sort":[FlightDate absteigend, BestTaskPoints absteigend],"limit":n}` |
| Antwort | `success`, `data[]` |
| Pilot | `FirstName` + `LastName` |
| Ort | `TakeoffWaypointName`, ersatzweise `TakeoffLocation` |
| XC-Strecke | `BestTaskDistance` in **Metern** (die Komponente teilt durch 1000) |
| XC-Punkte | `BestTaskPoints` |
| Flugdauer | `FlightDuration` in **Sekunden** (die Komponente rechnet in Stunden um) |
| Datum/Startzeit | `FlightStartTime`, von der Komponente ohne Zeitzonenangabe gelesen |
| Vereinsname | `ClubName` |

Bis Version 1.1.2 lautete die Adresse `https://dhv-xc.de/api/fli/flights`;
der Umzug kam mit 1.1.3 im Januar 2026.

Ergaenzend, weil die Komponente sie nicht auswertet, aus oeffentlichen
Programmen fuer denselben Dienst unter der frueheren Adresse:

- `meta.totalCount` als Gesamtzahl:
  [KaiWissel/DACHS](https://github.com/KaiWissel/DACHS) (`28e45eb`).
- `FlightEndTime` im selben Format wie `FlightStartTime`: DACHS und
  [nomeata/colibri-funcup-2024](https://github.com/nomeata/colibri-funcup-2024) (`7bc5765`).
- Gespeicherte echte Antworten in
  [rappakos/flugbetrieb-metzingen](https://github.com/rappakos/flugbetrieb-metzingen)
  (`4002940`): `FlightDate` als `JJJJ-MM-TT`, `FlightStartTime` als
  `JJJJ-MM-TT HH:MM:SS`, Dauern und Strecken als kleine ganze Zahlen passend
  zu Sekunden und Metern, Zahlen als JSON-Zeichenketten.

## Was nicht belegt ist und wie die Firmware damit umgeht

| Offen | Umgang |
|---|---|
| Echte heutige Antwort von `api.dhv.de` | nicht pruefbar; jede Abweichung fuehrt zu einer sichtbaren Fehlermeldung statt zu Fluegen |
| Welche ID zu welchem Verein gehoert | der gelieferte Vereinsname wird angezeigt; gemischte Listen werden verworfen |
| Ob ein Antwortfeld die Vereins-ID wiederholt | wird nicht verwendet und nicht verglichen |
| Einheit von `BestTaskSpeed` | **das Feld wird nicht benutzt** |
| Ob der Dienst wirklich nach Punkten sortiert | bei mehr als zwoelf Fluegen wird die Reihenfolge der Antwort geprueft; stimmt sie nicht, gibt es eine Fehlermeldung statt beliebiger zwoelf |
| Zeitzone von Start-/Landezeit | Uhrzeiten erscheinen unveraendert, keine Umrechnung |
| Ob `limit=13` angenommen wird | liefert der Dienst weniger, wird hinter der wirklich gelieferten Anzahl weitergelesen |
| Nutzungsbedingungen fuer automatische Abrufe | nicht gefunden; die Station fragt sparsam und gibt sich im User-Agent zu erkennen |

Die Spalte heisst deshalb **XC-Schnitt** und ist ein vom Geraet berechneter
Wert: **XC-Strecke geteilt durch die gesamte Flugdauer**, auf der Seite mit
`*` und Fusszeile gekennzeichnet. Das ist **keine tatsaechliche
Fluggeschwindigkeit** und auch nicht die Geschwindigkeit der DHV-XC-Wertung,
die sich auf die Aufgabe statt auf den ganzen Flug beziehen kann. Bei Fluegen
unter einer Minute oder fehlenden Werten steht `n.v.`.

Zu den **Uhrzeiten**: In den gespeicherten Antworten liegen Starts deutscher
Fluege zwischen 13 und 20 Uhr neben `UtcOffset` 1 oder 2. Das spricht fuer
Ortszeit am Startplatz, ist aber vom Betreiber nicht dokumentiert.

## Schutz vor falschen Fluegen

- Nennen die Fluege einer Antwort unterschiedliche Vereine oder ist die Liste
  nicht nach Datum sortiert, wird der ganze Abruf verworfen.
- Ein Abruf gilt nur vollstaendig. Scheitert ein Teil, bleibt die vorherige
  Liste mit ihrem Stand stehen und der Fehler erscheint in einem
  invertierten Balken; es gibt keinen halb geladenen Flugtag.
- Liefert der Dienst keinen Vereinsnamen, steht das auf der Seite, und es
  erscheint der eigene Anzeigename oder die ID.
- Wird eine Vereins-ID geaendert, verschwinden die Fluege des Vorgaengers
  sofort; eine noch laufende Antwort fuer die alte ID wird weggeworfen.

## Abruf, Grenzen und Speicher

- Alle 30 Minuten je Verein, nach einem Fehler nach 5 Minuten, bei
  belegtem Netzwerkdienst nach 15 Sekunden. Nur bei eingeschaltetem
  Display, Internet und NTP-Uhrzeit, nie waehrend eines Updates.
- **Eine kleine Anfrage je Abruf: 13 Fluege.** Weil der Dienst nach Tag und
  Punkten absteigend sortiert, sind das die besten des letzten Flugtags; der
  dreizehnte zeigt nur, ob es mehr als zwoelf gab, und wird nie angezeigt.
  Dieselbe Antwort enthaelt auch die aelteren Fluege zum Auffuellen.
- Liefert der Dienst weniger als verlangt, folgen weitere Anfragen hinter dem
  Erhaltenen, hoechstens 16 und hoechstens zwei Minuten je Abruf. Endet das
  nicht, gibt es eine Fehlermeldung und die vorherige Liste bleibt.
- Antwort hoechstens 128 KiB, hoechstens zwei Weiterleitungen (nur HTTPS),
  TLS mit dem vorhandenen Zertifikatsbuendel.
- Eine Anfrage darf insgesamt 30 s dauern, wie der Widget-Abruf. Gewartet
  wird in Schritten von 5 s, zwischen denen der Funkempfang bedient wird;
  ein Schritt ohne Daten beendet die Anfrage nicht (seit flat.22).
- Gesendet werden nur `User-Agent` mit Firmwareversion und
  `Accept: application/json`; keine Cookies, keine Zugangsdaten.
- Keine neue Task und kein neuer Stack: der vorhandene Widget-Dienst stoesst
  den Abruf an, HTTPS laeuft wie bei den Karten im Netzwerkdienst, der
  dazwischen weiter Funkdaten weiterreicht.
- Antwort, JSON-Auswertung und Fluglisten liegen **ausschliesslich im PSRAM**,
  ohne Ausweichen in den internen Speicher. Ohne PSRAM gibt es eine
  Fehlermeldung statt Fluegen.
- Kein Seitenbild wird zwischengespeichert; es bleibt bei einem Bildspeicher.

### Speicherbilanz

Aus dem gebauten ESP32-S3-Programm, verglichen mit dem Vorgaenger
flat.20 (`17c59f5`), der dafuer mit denselben Werkzeugen neu gebaut wurde.
Das sind Werte aus der Programmdatei, **keine Messung am Geraet**:

| Wo | flat.20 | flat.21 bis flat.23 |
|---|---|---|
| Interner RAM, `.dram0.data` | 28.684 | 28.684 |
| Interner RAM, `.dram0.bss` | 85.080 | **85.088** (+8: zwei Zeiger) |
| Neue Task / neuer Stack | | keine |
| PSRAM dauerhaft fuer DHV-XC | | **ein Block von 3.864 Bytes** (Einstellungen und beide Listen zu je 13 Fluegen) |
| Display-Datenblock im PSRAM | 48.080 | 48.296 (+216: Seitenzahlen in drei Datenkopien) |

Der DHV-XC-Block wird beim Start einmal belegt, gleich ob kein, ein oder
zwei Vereine eingetragen sind; danach haelt die Funktion nichts weiter fest.
Der Start meldet seine Groesse im seriellen Protokoll. Die Zahlen der
Stackpruefung stehen in der README.

Waehrend eines Abrufs kommen **voruebergehend, nur im PSRAM** hinzu:

- eine zweite Liste (1.740 Bytes), bis sie die alte ersetzt,
- die Antwort: so gross wie angekuendigt, hoechstens 131.072 Bytes; ohne
  Laengenangabe wird dieser Hoechstwert reserviert,
- der Arbeitsspeicher der JSON-Auswertung fuer die zwoelf benoetigten Felder.

Im Test mit dem lokalen Server (13 Fluege, Antwort rund 26 kB) lagen auf dem
Pruefrechner gleichzeitig hoechstens rund 40 kB ueber dem dauerhaften Block;
der groesste einzelne Block war die Antwort mit rund 26 kB. Das ist ein Wert
des Pruefrechners: Liste und Antwort sind auf dem ESP32 gleich gross, der
JSON-Arbeitsspeicher nicht. **Nicht enthalten** sind TLS, WLAN,
Netzwerkpuffer und die Zerstueckelung des Speichers am Geraet.

Am Geraet schreibt die Station deshalb nach jedem Abruf eine Zeile ins
serielle Protokoll: Zahl der Anfragen, groesste Antwort, freier interner
Speicher vorher/nachher, dessen Tiefststand seit dem Start vorher/nachher,
groesster freier interner Block und Tiefststand des PSRAM. Zusammen mit der
vorhandenen stuendlichen Speicher- und Stackmeldung laesst sich daran ablesen,
was ein Abruf wirklich kostet.

## Sicherung

Die beiden Vereins-IDs und Anzeigenamen gehoeren zur Konfigurationssicherung
(`dhvClub1-2`, `dhvLabel1-2`) und haben eine eigene Speichergruppe `save_dhv`
mit Bestaetigung erst nach dem Schreiben ins NVS. Aeltere Sicherungen ohne
diese Felder lassen die eingestellten Vereine unveraendert. Fluglisten und
Status sind keine Einstellungen und werden nicht gesichert.

## Anmeldung

Nach dem Quelltext der offiziellen Komponente ist fuer oeffentliche
Vereinsfluege **keine Anmeldung noetig**. Es gibt in der Firmware kein
Feld fuer XC-Zugangsdaten und keinen Anmeldeweg. Sollte der Dienst am Geraet
eine Anmeldung verlangen, erscheint `DHV-XC HTTP 401` oder `403: Zugriff
verweigert`; dann waere eine Freigabe durch den Betreiber der naechste
Schritt, nicht ein Passwort im Geraet.

## Fehlermeldung vom Geraet: HTTP -1

Mit flat.21 zeigte das Geraet `DHV-XC HTTP -1: HTTP-Fehler`. Was das im
Programm bedeutet, laesst sich am Quelltext von ESP-IDF 5.5.6 belegen:

- `-1` ist kein Status des Servers. `esp_http_client` setzt diesen Wert,
  solange noch keine Statuszeile gelesen wurde.
- Die Meldung entsteht nur, wenn die Verbindung **aufgebaut** war: Name
  aufgeloest, TLS mit gueltigem Zertifikat ausgehandelt, Anfrage vollstaendig
  gesendet. Scheitert einer dieser Schritte, lautete die Meldung `HTTP 0`.
- Danach kam **keine Antwort**: entweder innerhalb von 5 s gar nichts, oder
  die Verbindung endete vorher. flat.21 wertete das Ergebnis des
  Kopf-Lesens nicht aus, deshalb sah beides gleich aus.

**Der Fehler im Programm:** flat.21 gab nach einem einzigen 5-s-Schritt ohne
Daten auf, obwohl ESP-IDF dafuer ausdruecklich "noch einmal versuchen" meldet
und die Anfrage 20 s Zeit hatte. Die Wetter- und Widget-Abrufe derselben
Firmware warten 12 und 10 s, die offizielle DHV-Komponente setzt gar keine
Frist, ein oeffentliches Programm fuer denselben Dienst 30 s. Der Test-Server
stellt das nach: Antwortet er erst nach 8 s, lieferte flat.21 genau
`DHV-XC HTTP -1: HTTP-Fehler`; flat.22 erhaelt die Liste.

**Nicht belegt ist, dass der DHV-Dienst wirklich so langsam war.** Die zweite
moegliche Ursache - der Server beendet die Verbindung ohne Antwort - kann die
Firmware nicht beheben, aber jetzt benennen. Die Meldungen ohne HTTP-Status:

| Meldung | Bedeutung |
|---|---|
| `DHV-XC: Server per DNS nicht gefunden` | Name nicht aufloesbar (Router/Internet) |
| `DHV-XC: Server nicht erreichbar` | keine TCP-Verbindung |
| `DHV-XC: TLS-Handshake abgelehnt` | Verschluesselung oder Zertifikat; `cert` ungleich 0 = Zertifikat nicht anerkannt (auch bei falscher Uhrzeit) |
| `DHV-XC: keine Verbindung` | anderer Fehler beim Aufbau |
| `DHV-XC: keine Antwort des Servers nach 30 s` | Verbindung steht, der Dienst sendet nichts |
| `DHV-XC: Verbindung endet ohne Antwort` | der Server oder ein Geraet dazwischen beendet die Verbindung, bevor eine Antwort kommt |

In Klammern folgen, falls vorhanden, die Angaben der Uebertragungsschicht:
`esp` (Schritt in ESP-TLS, z. B. `0x8008` = Gegenstelle hat sauber
geschlossen, `0x801D` = TLS-Lesefehler), `tls` (mbedTLS-Code), `cert`
(Ergebnis der Zertifikatspruefung) und `errno` des Sockets. Mit HTTP-Status
heisst es `DHV-XC HTTP <Status>: <Bedeutung>` (400 Anfrage abgelehnt, 401/403
Zugriff verweigert, 404 Adresse nicht gefunden, 429 zu viele Anfragen, ab 500
Serverfehler). Dieselbe Angabe mit Dauer und Zahl der Weiterleitungen steht
als Warnung `dhv` im seriellen Protokoll.

Die Anfrage selbst wurde erneut mit der offiziellen Komponente verglichen:
Die Adresse stimmt **Zeichen fuer Zeichen** mit dem ueberein, was deren
Anweisungen (`new URL`, `URLSearchParams`) erzeugen, einschliesslich des
doppelten Schraegstrichs in `/xc//fli/flights`, den auch ein Browser
unveraendert sendet. Ein Test prueft das mit denselben Anweisungen in Node.
Der doppelte Schraegstrich wurde deshalb nicht "bereinigt"; dafuer gibt es
keinen Beleg, und ein falscher Pfad ergaebe einen HTTP-Status, nicht `-1`.

## Pruefung mit lokalem Test-Server

`tests/dhv_mock_api.py` ist ein kleiner HTTP-Server fuer den eigenen Rechner.
Er nimmt genau die Anfrage des offiziellen Widgets an (Pfad, `navpars`,
`clubid`), sortiert und blaettert wie verlangt und liefert erfundene Fluege
mit allen Feldern, die oeffentliche Programme fuer diesen Dienst kennen.
`tests/dhv_http_test.cpp` laesst den **unveraenderten Abruf-, Auswerte- und
Blaetterteil der Firmware** ueber echte HTTP-Verbindungen dagegen laufen.
Ersetzt ist nur die Uebertragung: statt per TLS zu `api.dhv.de` geht die
Anfrage unverschluesselt an `127.0.0.1`. Adresse und Zertifikatspruefung der
Firmware bleiben, wie sie sind; es gibt dafuer keine Einstellung.

Geprueft wird dort unter anderem:

- zwei Vereine mit eigener ID und getrennten Listen, ein Verein allein,
- 6 / 7 / 12 Fluege am letzten Tag ergeben 1 / 2 / 2 Seiten, ohne aeltere Fluege,
- 13 und 75 Fluege am letzten Tag: die besten zwoelf auf zwei Seiten, als
  Auswahl gekennzeichnet, mit einer einzigen Anfrage,
- ein Flug am letzten Tag wird mit fuenf aelteren ueber Monats- und
  Jahresgrenzen aufgefuellt, jeder mit eigenem Datum,
- ein Dienst, der nur 10 statt 13 Fluege je Anfrage liefert, wird
  weitergelesen,
- mehr als zwoelf Fluege in falscher Punktereihenfolge: Fehlermeldung statt
  beliebiger zwoelf,
- fehlende Werte bleiben `n.v.`, eine Antwort ohne Laengenangabe, eine
  Weiterleitung per HTTPS,
- HTTP-Fehler (403, 404, 500), kein JSON, zu grosse Antwort, ignorierter
  Vereinsfilter, Fehlermeldung des Dienstes, Weiterleitung auf HTTP,
  nicht erreichbarer Dienst: jeweils Fehlertext, alte Liste bleibt,
- ein Dienst, der erst nach 8 s antwortet oder mitten in der Antwort 8 s
  pausiert, liefert die Liste; einer, der gar nicht antwortet, endet nach
  30 s; einer, der die Verbindung ohne Antwort schliesst, wird so benannt.

Der Test-Server schreibt jede Anfrage mit; der Test vergleicht Pfad, Host,
Sortierung, Seitengroesse, Vereins-ID je Anfrage und dass keine Cookies oder
Zugangsdaten gesendet werden. Der Ersatz fuer `esp_http_client` verhaelt sich
bei Wartezeit und Verbindungsende wie ESP-IDF (Status `-1` ohne Kopf, "noch
einmal" nach einem Schritt ohne Daten), nicht guenstiger.

**Was das nicht belegt:** dass `api.dhv.de` erreichbar ist, heute so
antwortet, keine Anmeldung verlangt, die Felder dieselbe Bedeutung haben
und wie viel interner Speicher beim echten TLS-Abruf frei bleibt.

## Was am Geraet zu pruefen bleibt

1. Kommt mit der eigenen Vereins-ID eine Antwort, und stimmt der Vereinsname?
2. Stimmen Flugtag, Anzahl und Reihenfolge mit der DHV-XC-Seite ueberein?
3. Sind Start-/Landezeiten Ortszeit, und passen Strecke und Dauer?
4. Bleiben Funkempfang und freier interner Speicher waehrend eines Abrufs
   unveraendert? Dafuer gibt es keine Messung.
