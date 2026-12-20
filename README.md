# Groundstation Paragliding Fly Areas

Dieses Repository enthält die aktuelle ESP-IDF-Groundstation für die
FANET-/FLARM-/ADS-L-Erfassung auf einem Seeed XIAO ESP32S3 mit
Wio-SX1262-LoRa-Modul.

Die Bodenstation zeigt Wetterdaten, Fluggelände, OGN-Piloten, DHV-XC-Flüge
und ntfy-Nachrichten auf einem Waveshare 7.5-inch E-Paper HAT V2 mit
800 × 480 Pixeln an.

> Die Software benötigt PSRAM und ist für ESP32-S3 vorgesehen.

## Beispielansichten

<table>
<tr>
<td><strong>Heute Fluggelände</strong><br><img src="docs/images/empfang-heute.png" alt="Heute Fluggelände" width="400"></td>
<td><strong>Vorausschau Fluggelände</strong><br><img src="docs/images/fluggelaende-vorausschau.png" alt="Vorausschau Fluggelände" width="400"></td>
</tr>
<tr>
<td><strong>Winddiagramm am Gelände</strong><br><img src="docs/images/fluggelaende-stunden.png" alt="Winddiagramm" width="400"></td>
<td><strong>Kompass: Gelände nach Entfernung</strong><br><img src="docs/images/kompass-gelaendeliste.png" alt="Kompass Fluggebiete" width="400"></td>
</tr>
<tr>
<td><strong>Radar und Piloten</strong><br><img src="docs/images/bedienung-radar.png" alt="Radar und Piloten" width="400"></td>
<td><strong>Wetterbericht</strong><br><img src="docs/images/bedienung-wetterbericht.png" alt="Wetterbericht" width="400"></td>
</tr>
<tr>
<td><strong>DHV-XC-Flüge</strong><br><img src="docs/images/bedienung-dhv-xc.png" alt="DHV-XC-Flüge" width="400"></td>
<td><strong>Wetter-Widget</strong><br><img src="docs/images/bedienung-widget.png" alt="Wetter-Widget" width="400"></td>
</tr>
</table>

Die Beispielbilder enthalten keine Live-Flugdaten. Weitere Bedienhinweise
stehen in der [Benutzeranleitung](docs/benutzeranleitung.md).

## Unterstützte Hardware

- Seeed XIAO ESP32S3
- Wio-SX1262 LoRa-Modul
- Waveshare 7.5inch e-Paper HAT V2, 800 × 480 Pixel, schwarz/weiß
- USB-Datenkabel für Flashen und serielle Ausgabe
- Optional: Taster für die Seitennavigation

Der Raspberry-Pi-HAT wird über Leitungen mit dem XIAO verbunden und nicht
direkt aufgesteckt.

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

- Kurzer Druck: nächste Seite
- Mehrfachdruck: bestimmte Seitenfunktionen
- Langer Druck: Seitenmenü oder Stationsansicht je nach aktuellem Kontext

## Firmware flashen

Das fertige Image liegt unter
[firmware/usb/xiao-flat-all-in-one.bin](firmware/usb/xiao-flat-all-in-one.bin).

Die Prüfsumme befindet sich in
[firmware/usb/SHA256SUMS](firmware/usb/SHA256SUMS).

1. Das Board mit einem USB-Datenkabel anschließen.
2. Einen ESP-Web-Flasher in Chrome oder Edge öffnen, zum Beispiel
   https://espressif.github.io/esptool-js/
3. Mit dem seriellen Anschluss verbinden.
4. Die Datei `xiao-flat-all-in-one.bin` an Adresse `0x0` auswählen.
5. Flashen und das Board danach neu starten.

> Das Komplettimage löscht beim Flashen die Datenpartitionen und damit
> WLAN-Zugangsdaten, Passwörter, Favoriten und weitere Einstellungen.
> Exportiere die Konfiguration zuerst über die WLAN-Oberfläche und importiere
> sie nach dem Neustart wieder.

Die Datei enthält Bootloader, Partitionstabelle, Boot-Auswahl, Anwendung und
Web-Dateisystem. Die Adresse `0x0` gilt nur für das Komplettimage, nicht für
eine einzelne Anwendungsdatei.

## Projekt selbst bauen

Voraussetzungen:

- ESP-IDF 5.5.6
- Ziel `esp32s3`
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
```

Das fertige Komplettimage erzeugen:

```sh
python tools/merge_firmware.py
```

Tests und JavaScript-Prüfung:

```sh
python -m unittest discover -s tests
node --check www/app.js
```

Die Konfiguration verlangt PSRAM und externe TLS-Speicherzuordnung:

- `CONFIG_SPIRAM=y`
- `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`
- `CONFIG_PM_POWER_DOWN_CPU_IN_LIGHT_SLEEP=n`

Bestehende `sdkconfig`-Dateien übernehmen neue Defaults nicht automatisch.
Verwende deshalb für die XIAO-Konfiguration die angegebene separate
SDKCONFIG-Datei.

## Nach dem Flashen

1. Die Station über das WLAN einrichten.
2. Standort und aktivierten FANET-Empfang prüfen.
3. Displayfilter und gewünschte Seiten prüfen.
4. ntfy, Wetterabrufe und Weboberfläche testen.
5. Empfang und Stromversorgung mindestens zehn Minuten beobachten.

Ein erfolgreicher Firmware-Build ersetzt keinen Test am angeschlossenen Board.

## Weitere Dokumentation

- [Benutzeranleitung](docs/benutzeranleitung.md)
- [DHV-XC-Dokumentation](docs/dhv-xc.md)
- [Weboberfläche und API](docs/web-api.md)
- [ESP-IDF-Konfiguration](sdkconfig.defaults)
- [Partitionstabelle](partitions_xiao.csv)

## Lizenz und Herkunft

Die Firmware basiert auf BreezedudeGS. Die Projektlizenz liegt in
[LICENSE.txt](LICENSE.txt).

Enthaltene Bibliotheken und Ressourcen verwenden ihre eigenen Lizenzen:

- Adafruit GFX
- ArduinoJson
- LunaSVG und PlutoVG
- RadioLib
- Waveshare e-Paper-Treiber
- FlatWidgetSans / Lato
