# Groundstation Paragliding Fly Areas

**Herkunft:** Diese Bodenstation basiert auf der Bodenstations-Firmware von
Breezedude und wurde darauf weiter aufgebaut.

Diese Firmware liest Funkverkehr, stellt empfangene Daten auf einer Weboberfläche
bereit und zeigt ausgewählte Informationen auf einem 800 × 480 Pixel großen
E-Paper-Display an.

Das Projekt läuft mit ESP-IDF auf einem **Seeed XIAO ESP32S3** und einem
**Wio-SX1262**-LoRa-Modul. Das E-Paper wird über einen
**Waveshare 7.5inch e-Paper HAT V2** verbunden.

**Status:** Der vollständige Funktionsumfang wurde erfolgreich getestet. Die
Station funktioniert wie beschrieben.

## So funktioniert die Station

Beim Start führt `main/main.cpp` die Anwendung über `bd_app_start()` aus.
Die Anwendung startet mehrere unabhängige FreeRTOS-Aufgaben:

| Aufgabe | Funktion |
|---|---|
| `radio` | Empfängt FANET, FLARM und ADS-L sowie Rauschen des LoRa-Moduls |
| `net` | Verwaltet WLAN, SNTP, HTTP-Abrufe und Datenweiterleitung |
| `http` | Stellt die Weboberfläche, die REST-Snapshot-API und WebSockets bereit |
| `house` | Prüft Taster, serielle Einrichtung, Strom- und Energiestatus |
| `forecast` | Lädt Wetterberichte, Wolkendaten und Fluggelände-Prognosen |
| `display` | Zeichnet die ausgewählten E-Paper-Seiten |

Funkdaten werden gemeinsam verwaltet und an die Weboberfläche sowie das
E-Paper weitergegeben. Die Station speichert Einstellungen im NVS-Speicher des
ESP32. Große Puffer für WebSockets, Displayrahmen und Bilddaten werden nach
Möglichkeit im PSRAM gehalten.

## Empfangene Daten

### FANET

FANET wird auf 868,2 MHz mit LoRa-Modulation empfangen. Die Station verarbeitet
FANET-Nachrichten, erweitert das Tracking um empfangene Positionsdaten und stellt
Empfang, RSSI, Sender und bekannte Ziele in der Weboberfläche dar.

### FLARM und ADS-L

Die 2-GFSK-Slots von FLARM und ADS-L werden zeitlich gemeinsam ausgewertet.
Dadurch nutzt die Station dieselben Kanalfenster ohne eine eigene
durchgängige FSK-Radioschleife für jedes Protokoll.

Die Station kann empfangene Flugzeuge in das gemeinsame Tracking aufnehmen,
entfernte alte Ziele ausblenden und identische 24-Bit-Adressen über mehrere
Protokolle zusammenführen.

### OGN

Optional verbindet sich die Station mit einem APRS-/OGN-Server. OGN wird als
separate gefilterte Quelle geführt und nicht mit den lokal empfangenen Radio-
daten vermischt.

## Weboberfläche

Die Oberfläche liegt in `www/` und wird beim Build in die LittleFS-Partition
kopiert. Sie wird über das Stations-WLAN oder das Heimnetz aufgerufen.

Standardmäßig startet die Station als Access Point:

- WLAN-Name: `BD-Groundstation`
- Standardpasswort: `configureme`
- Adresse: `http://192.168.4.1/`

Die Oberfläche enthält:

- Dashboard mit empfangenen Wetterstationen und Flugverkehr
- Empfangs- und Stationsstatus
- WLAN-, Standort- und Verbindungsdaten
- Funkempfang und Datenweiterleitung
- Displayseiten und Favoriten
- Wetter- und Fluggelände-Einstellungen
- ntfy-Nachrichten
- Konfigurationssicherung und Wiederherstellung
- System-, Speicher- und OTA-Status

Die laufenden Daten werden über:

- `GET /api/snapshot` als aktuelles Gesamtbild
- `/ws` als WebSocket für Status- und Empfangsupdates

bereitgestellt. Eine Passwortsperre kann für Änderungen aktiviert werden.

## E-Paper-Display

Das 800 × 480 Pixel große Display zeigt unterschiedliche Seitengruppen:

- Empfang und Radar
- Wetterstationen
- Wetterbericht und Wolken
- Fluggelände und lokale Prognosen
- Kompass und Fluggebietsliste
- DHV-XC
- Uhr und Stationsübersicht

Seiten können einzeln ein- oder ausgeschaltet werden. Ein kurzer Tastendruck
geht zur nächsten Seite, ein Mehrfachdruck zur vorherigen Seite. Ein langer
Druck öffnet die Gruppenauswahl oder die Stationsübersicht.

Das Display wird über einen eigenen SPI-Bus angesteuert. Große
Display-Snapshots liegen im PSRAM. Änderungen werden über eine Aktualisierungs-
warteschlange zum Zeichentask übertragen.

## Wetter und Fluggelände

Die Station lädt nach der WLAN-Verbindung und nach erfolgreicher
Standortbestimmung Wetterdaten für die eingestellte Position.

Unter anderem werden verwendet:

- dreitägige Wettervorhersagen
- Wind in verschiedenen Höhen
- Wettersymbole und Wolkenverteilung
- Sonnenuntergangsdaten
- lokale Prognosen für ausgewählte Fluggelände
- Startplatzhöhen und Startsektoren
- Wetterstations-Widgets von Breezedude, Holfuy und Windbird

Die eingebettete Fluggeländedatenbank wird aus der
DHV-Geländedatenbank erzeugt und durch eigene Änderungen oder gelöschte
Einträge ergänzt. Suchradius, Favoriten und ausgewählte Gelände werden lokal
gespeichert.

## ntfy

ntfy kann konfiguriert werden, um Meldungen und Befehle über HTTPS zu senden.
Unter anderem unterstützt die Station:

- Fluggelände-Berichte
- Favoriteninformationen
- Wetter- und Empfangshinweise
- Befehle über eingehende ntfy-Nachrichten
- begrenzte Wiederholungsversuche bei temporären Fehlern

Der Server, das Topic und das optionale Zugangstoken werden im NVS gespeichert.

## Anschlüsse

Nur 3,3 V und eine gemeinsame Masse verwenden. Kurze Leitungen und saubere
Verbindungen sind wichtig.

| E-Paper HAT | XIAO | GPIO |
|---|---|---|
| VCC | 3V3 | – |
| GND | GND | – |
| CLK | D0 | 1 |
| DIN / MOSI | D1 | 2 |
| CS | D3 | 4 |
| DC | D4 | 5 |
| RST | D5 | 6 |
| BUSY | D7 / RX | 44 |

Der Funkempfang verwendet:

| Funktion | GPIO |
|---|---|
| SCK | 7 |
| MISO | 8 |
| MOSI | 9 |
| CS | 41 |
| RESET | 42 |
| DIO1 | 39 |
| BUSY | 40 |
| RXEN | 38 |
| DIO2 / RF-Schalter | 2 |
| DIO3 / TCXO | 3 |

GPIO43 ist wegen der ROM-UART-Ausgabe nicht als Ersatz für BUSY geeignet.
Die LED auf GPIO21 ist aktiv LOW.

### Optionaler Seitentaster

Den Taster zwischen **D2 / GPIO3** und **GND** anschließen.

## Firmware flashen

Das fertig gebaute Image liegt unter
[firmware/usb/xiao-flat-all-in-one.bin](firmware/usb/xiao-flat-all-in-one.bin).

Die SHA-256-Prüfsumme befindet sich in
[firmware/usb/SHA256SUMS](firmware/usb/SHA256SUMS).

1. Das Board über ein USB-Datenkabel anschließen.
2. Einen ESP-Web-Flasher in Chrome oder Edge öffnen, zum Beispiel
   https://espressif.github.io/esptool-js/
3. Mit dem seriellen Anschluss verbinden.
4. `xiao-flat-all-in-one.bin` an Adresse `0x0` auswählen.
5. Das Image flashen und das Board danach neu starten.

> Das Komplettimage löscht die Datenpartitionen und damit WLAN-Zugangsdaten,
> Passwörter, Favoriten und weitere Einstellungen. Die Konfiguration sollte
> vorher über die Weboberfläche gesichert und danach wieder importiert werden.

Die Adresse `0x0` gilt ausschließlich für das Komplettimage.

## Selbst bauen

Voraussetzungen:

- ESP-IDF 5.5.6
- ESP32-S3 als Ziel
- 8-MB-Flash
- Python und Node.js

Abhängigkeiten auschecken:

```sh
git clone --depth 1 --branch v7.4.3 \
  https://github.com/bblanchon/ArduinoJson.git host-deps/ArduinoJson

git clone --depth 1 --branch v3.5.0 --recurse-submodules \
  https://github.com/sammycage/lunasvg.git host-deps/LunaSVG
```

Für einen sauberen XIAO-Build:

```sh
idf.py set-target esp32s3
idf.py -DSDKCONFIG=sdkconfig.xiao-psram build
python tools/merge_firmware.py
```

Tests und JavaScript-Prüfung:

```sh
python -m unittest discover -s tests
node --check www/app.js
```

Der Build verlangt PSRAM und verwendet externe Speicherzuordnung für TLS:

- `CONFIG_SPIRAM=y`
- `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`
- `CONFIG_PM_POWER_DOWN_CPU_IN_LIGHT_SLEEP=n`

## Einrichten

1. Die Station über das WLAN einrichten.
2. Standort und Funkempfang konfigurieren.
3. Displaygruppen und Favoriten auswählen.
4. Bei Bedarf ntfy und Datenweiterleitung einrichten.

Die Anzeige ist eine Orientierungshilfe. Sie ist kein Kollisionswarner und
keine Flugwetterberatung.

## Weitere Dokumentation

- [Benutzeranleitung](docs/benutzeranleitung.md)
- [DHV-XC-Dokumentation](docs/dhv-xc.md)
- [Weboberfläche und API](docs/web-api.md)
- [ESP-IDF-Konfiguration](sdkconfig.defaults)
- [XIAO-Konfiguration](sdkconfig.defaults.xiao)
- [Partitionstabelle](partitions_xiao.csv)
