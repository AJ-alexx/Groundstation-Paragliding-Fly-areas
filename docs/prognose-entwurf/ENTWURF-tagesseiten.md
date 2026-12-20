# ENTWURF: Fluggelände heute und 2-Tage-Seite

**Stand: Der Entwurf ist in der Firmware umgesetzt (flat.42-Teststand, nicht
auf Hardware getestet).** Maßgeblich sind jetzt die
[Benutzeranleitung](../benutzeranleitung.md) und der README-Abschnitt
flat.42; dieses Dokument bleibt als Entscheidungsprotokoll erhalten. Gegenüber
dem Text unten gilt nach späteren Nutzerentscheidungen: Das Werbebild ist
entfernt; sind alle Gruppen und die Uhr ausgeschaltet, erscheint eine
gezeichnete Wolke. Die Gruppenschalter ersetzen die Schalter der Windrose und
der Bildseiten. Nach einem OTA-Update sind zunächst alle Gruppen aus. Die
Windrose steht in der neuen Gruppe „Kompass Fluggebiete“, zusammen mit der
Geländeliste nach Entfernung. Die Bilder
stammen aus `render_tagesseiten_entwurf.py` und zeigen ausschließlich
erfundene BEISPIELDATEN (Geländenamen, Wind, Wetter). Es wird nichts
abgerufen.

| Bild | Inhalt |
|---|---|
| `fluggelaende-heute-entwurf.png` | Heute 09–19 Uhr, 5 Gelände, große Darstellung |
| `fluggelaende-heute-entwurf-viele.png` | Heute, 6 von 17 Geländen mit Folgeseiten |
| `fluggelaende-2tage-entwurf.png` | Morgen/übermorgen 09/12/15/18 Uhr, 5 Gelände |
| `fluggelaende-2tage-entwurf-viele.png` | 2 Tage, 6 von 17 Geländen mit Folgeseiten |
| `fluggelaende-symbole-entwurf.png` | Erläuterung des Startrichtungs-Symbols, kein Displayinhalt |

Jedes Bild gibt es zusätzlich doppelt vergrößert als `…@2x.png`.

## Was die Seiten zeigen

- **Heute:** je Gelände eine Zeile, je Stunde 09–19 eine Spalte. Sortiert
  nach der Zahl fliegbarer Stunden, längste zuerst, bei Gleichstand das
  nähere Gelände.
- **2 Tage:** dieselbe Tabelle mit 4 Zeitpunkten je Tag.
- **Wert im Feld, auf beiden Seiten:** `23/30` = Wind in Startplatzhöhe /
  Bodenböe in km/h.
- **Fliegbar** heißt hier nur: Wind, Böe und Windrichtung liegen laut Modell
  innerhalb der eingestellten Grenzwerte und der Startsektoren des Geländes.
  Die Fußzeile sagt das auf jeder Seite, zusammen mit „keine Flugfreigabe“.
- `-` = geprüft und außerhalb der Grenzwerte, `?` = keine Daten. Es wird
  nichts geschätzt.

## Startrichtungs-Symbol

Das Symbol ist das der bestehenden Geländeübersicht (`siteCompass` in
`display_render.cpp`), nicht neu erfunden:

- Kreis mit Nord oben. Jede Startrichtung des Geländes ist ein schwarzer
  Sektor von 22,5° um ihre Himmelsrichtung. Das Datenmodell kennt 16
  Richtungen (N, NNO, NO … NNW) als Bitmaske; S, SSW und SW sind drei
  verschiedene Sektoren.
- Nur „S“ ist also ein schmaler Keil, „S-SW“ drei Keile nebeneinander,
  getrennte Richtungen („O W“) getrennte Keile.
- Rundumstarter (alle 16 Richtungen) haben einen fetten Ring statt einer
  vollen Scheibe.
- Gelände ohne Richtungsangabe passen nach der bestehenden Regel zu keinem
  Wind und erscheinen nicht.
- **Windpfeil:** Er steht außen am Kreis auf der Seite, aus der der Wind
  kommt (meteorologische Richtung), und seine Spitze zeigt zur Kreismitte,
  also in Strömungsrichtung. Der Wind passt, wenn der Pfeil auf einen
  schwarzen Sektor zeigt (`siteMatchesWind`).

In der Geländedatenbank haben von 982 Geländen 436 genau eine Richtung, 228
zwei getrennte Einzelrichtungen und 21 sind Rundumstarter.

## Wettersymbole: nur vom jeweiligen Gelände

**Vom Nutzer entschieden:** „nur icons von sonne woken, regen usw. von dem
jeweiligen Fluggelände.“

- Jedes Feld zeigt das Wettersymbol aus der eigenen Ortsprognose dieses
  Geländes für diese Stunde. Es gibt keine gemeinsame Symbolzeile und kein
  Stationswetter auf diesen Seiten.
- Das Symbol steht in jedem Feld, auch wenn die Stunde außerhalb der
  Grenzwerte liegt (darunter dann `-`).
- Fehlt der Wettercode, steht `?` an der Stelle des Symbols. Fehlt der
  Wind, steht `?` an der Stelle des Werts. Es wird nichts geschätzt.
- Die Symbole sind die des 3-Tage-Wetterberichts in der Größe der
  bestehenden Höhenwind-Diagrammseite.

Die Ortsprognose jedes Geländes liefert den stündlichen Wettercode bereits;
dafür ist kein neuer Abruf nötig.

## Seitentitel

**Vom Nutzer entschieden:**

- Die Seite MORGEN/ÜBERMORGEN heißt „Vorausschau Fluggelände Teil 1/1“. Die
  Teilzählung gilt nur für diese Ansicht und richtet sich nach ihrer
  tatsächlichen Seitenzahl, bei Überlauf „Teil 1/2“, „Teil 2/2“ usw.
- Die Heute-Seite heißt „Heute Fluggelände“. Braucht sie Folgeseiten,
  bekommt sie eine eigene Teilzählung („Heute Fluggelände Teil 1/2“); sie
  zählt nicht mit der Vorausschau zusammen.

Die Entwurfsbilder zeigen diese Titel. „Vorausschau Fluggelände Teil 1/2“
passt nur in der kleineren Titelschrift neben die Angaben rechts oben.

## Aufbau der Felder und Überlauf

- Jedes Feld: links das Wettersymbol, rechts der Startrichtungs-Kreis mit
  Windpfeil, darunter Wind/Böe. Das braucht 54 px Zeilenhöhe.
- **Vom Nutzer entschieden:** höchstens 6 Fluggelände je Seite, weitere auf
  Folgeseiten, damit die Wettersymbole lesbar bleiben.
- Dadurch passen **höchstens 6 Gelände auf eine Seite** (im ersten Entwurf
  ohne Symbol je Feld waren es 10). Weitere kommen auf Folgeseiten; die
  Kopfzeile nennt „6 von 17 fliegbar | 11 auf Folgeseite“. Es wird nichts
  stillschweigend weggelassen.
- Die Namensspalte ist schmaler geworden (150 px auf der Heute-Seite),
  damit elf Stundenspalten mit Symbol Platz haben. Längere Namen werden wie
  in der Firmware mit `..` gekürzt.
- Unter dem Namen stehen die Startrichtungen und die Zahl passender
  Stunden; die Entfernung nur, wenn sie noch in die Zeile passt.

## Festgehaltene Anforderungen für die spätere Umsetzung

Vom Nutzer genannt, noch nicht umgesetzt:

1. **Leere Seiten entfallen.** Hat die Heute-Seite oder die 2-Tage-Seite
   keinen Eintrag, wird sie weder in der Automatik noch beim manuellen
   Blättern aufgerufen. Das gilt auch für Folgeseiten: es gibt sie nur,
   wenn sie mindestens ein Gelände enthalten.
2. **Fehlende Daten sind etwas anderes als „passt nicht“.** Fehlen
   Prognosedaten, darf die Firmware nicht so tun, als sei geprüft worden.
   **Entschieden für das Gruppenbild:** Sind keine Prognosedaten verfügbar,
   zeigt das Gruppenbild „Fluggelände & Prognose“ den sitzenden Piloten mit
   dem Hinweis „Keine Prognosedaten“ und behält seinen tatsächlichen
   Zustand offen/geschlossen. Fehlende Daten werden weder als nachgewiesene
   Flugbedingungen noch als nachgewiesen fehlende Fliegbarkeit ausgegeben.
3. **Sortierung bei Gleichstand (entschieden):** Bei gleicher Zahl
   passender Stunden steht das nähere Gelände zuerst, auf der Heute-Seite
   und bei den Diagrammseiten.
4. **Gruppenbild „Fluggelände & Prognose“.** Sitzender und startender
   Pilot sind ausschließlich die zwei Bildvarianten dieser einen Gruppe:
   - startender Pilot, wenn heute mindestens ein Gelände anhand vorhandener
     gültiger Wetter- und Grenzwertdaten als passend ausgewertet ist;
   - sitzender Pilot, wenn kein Gelände passt.
   Fehlende Daten dürfen nie als Flugmöglichkeit erscheinen. Das Bild darf
   nicht wie eine Flugfreigabe wirken.
5. **Offen/geschlossen auf jedem Gruppenbild.** Alle Gruppenbilder zeigen
   ihren eigenen Zustand „Gruppe offen“ bzw. „Gruppe geschlossen“, auch
   beide Varianten von „Fluggelände & Prognose“. Offen: die nichtleeren
   Inhaltsseiten der Gruppe sind erreichbar. Geschlossen: sie bleiben
   verborgen.
6. **Andere Gruppen behalten ihre Bildlogik.** Insbesondere das Empfangsbild
   bleibt vom Empfang abhängig (Antenne allein bzw. Antenne mit
   Gleitschirmflieger). Kein anderes Gruppenbild wird durch die
   Pilotenbilder ersetzt.

Stand der Firmware dazu (unverändert, nur zur Einordnung):

- Die Gruppe heißt dort „Fluggelände“; das Gruppenbild hat bereits zwei
  Varianten (Startbild, sitzender Pilot), und alle fünf Gruppenbilder
  tragen „Gruppe offen“ bzw. „Gruppe geschlossen“.
- Die Variante richtet sich bisher nach der bestehenden Tagesprüfung mit
  drei Zeitpunkten (09/12/18 Uhr), nicht nach der stündlichen Heute-Seite.
- Die bestehende Prüfung zeigt den sitzenden Piloten auch dann, wenn heute
  kein Gelände angezeigt wird, weil Daten fehlen. Das unterscheidet
  „geprüft, passt nicht“ noch nicht von „keine Daten“.
- Die Umbenennung der Beschriftung in „Fluggelände & Prognose“ ist noch
  nicht erfolgt.

## Reihenfolge der Gruppe „Fluggelände & Prognose“

Vom Nutzer festgelegt, noch nicht umgesetzt:

1. Gruppenbild (startender bzw. sitzender Pilot, offen/geschlossen)
2. Heute-Seite, bei Überlauf mit Folgeseiten
3. Morgen-/Übermorgen-Seite, bei Überlauf mit Folgeseiten
4. Höhenwind-Diagrammseiten einzelner Gelände. **Entschieden:** Eine
   Diagrammseite erscheint nur, wenn das Gelände in den Einstellungen dafür
   angehakt ist **und** heute mindestens zwei Stunden nach gültigen Werten
   und den Grenzwerten als passend bewertet sind. Eine einzelne passende
   Stunde reicht nicht; fehlende Daten zählen nicht als passend.
   Reihenfolge: absteigend nach der Zahl passender Stunden, bei Gleichstand
   das nähere Gelände zuerst. **Migration (entschieden):** Auf bereits
   eingerichteten Geräten ist der neue Haken nach dem Update zunächst aus;
   das bisherige automatische Erscheinen wird nicht übernommen. Die
   bestehenden Einstellungen der Wetterüberwachung bleiben unverändert. Der
   Haken wird je Gelände dauerhaft gespeichert und in die
   Einstellungssicherung aufgenommen.
5. Windrose mit den Fluggeländen

Die Regel „leere Seiten nie zeigen, auch manuell nicht“ gilt für alle diese
Seiten. Alle Seiten bleiben Modellprognose mit Grenzwertprüfung, keine
Flugfreigabe.

**Neue Einstellung:** In der Geländedatenbank unter Einstellungen bekommt
jedes zur Wetterüberwachung markierte Gelände einen zusätzlichen Haken
„Höhenwind-Diagrammseite anzeigen“.

### Ist-Zustand in der Firmware (geprüft am Code, Stand `84e0cf1`)

- **Diagrammseite vorhanden:** Die Höhenwind-Stundenseite je Gelände gibt
  es bereits (Windkurven 09–20 Uhr, Strömungspfeile nach Höhe, Wettersymbol
  je Stunde).
- **Kein Haken je Gelände vorhanden:** Es gibt keine Einstellung dafür. Die
  Diagrammseite erscheint heute automatisch für jedes Gelände, das in der
  heutigen Übersicht steht und eine eigene Ortsprognose hat (nicht bei
  Ersatz durch die Stationsprognose).
- **Reihenfolge heute:** Übersicht (3 Tage, bei vielen Geländen
  Tagesseiten), dann die Diagrammseiten in der Reihenfolge der Übersicht
  (nächstes Gelände zuerst), dann die Windrose. Eine Sortierung nach
  Fliegbarkeitsdauer gibt es nicht.
- **Windrose vorhanden:** letzte Seite der Gruppe, in den
  Displayeinstellungen abschaltbar („displaySitesRose“).
- **Gespeicherte Auswahl:** Die überwachten Gelände stehen als ID-Listen in
  einem NVS-Block (bis 120 angehakte, bis 24 Favoriten). Ein Platz für einen
  Haken je Gelände ist darin nicht vorgesehen. Die eigenen Geländeeinträge
  haben ein Flag-Byte mit freien Bits, aber einen solchen Eintrag gibt es
  nur für bearbeitete oder selbst angelegte Gelände.

### Was für die Umsetzung fehlt

- Speicherung des Hakens je überwachtem Gelände (neues Feld oder neue
  ID-Liste, mit Übernahme bestehender Einstellungen ohne Datenverlust).
- Haken in der Weboberfläche bei den überwachten Geländen und in der
  Einstellungssicherung.
- Auswahl der Diagrammseiten nach dem Haken statt automatisch.
- Stündliche Auswertung je Gelände für heute (auch Grundlage der
  Heute-Seite) und daraus die Sortierung der Diagrammseiten.
- Heute-Seite und 2-Tage-Seite selbst; die bisherige 3-Tage-Übersicht
  entfällt dafür.

## Einstellungsbereich „Gruppenbilder“ (bisher „Werbung“)

Vom Nutzer festgelegt, noch nicht umgesetzt. Wortlaut des Nutzers:

> die abfrage im einstellungsbereich, Werbung wird zu Gruppenbilder, dort
> kann man ganze gruppen weg und zuschalten, mit Wegschalten wird auch das
> Gruppenbild nicht mehr angezeigt. unter den Gruppenbildern ist auch
> Werbung eine Seite, das ist die Seite wo Breezedude und AJ976 steht.
> werden alle seiten deaktiviert, erscheint trotz ausgeschaltet doch die
> Werbung seite. Uhr anzeigen wird ebenfalls dort zur Auswahl hinzugefügt,
> ob man diese anzeigen oder nicht anzeigen lassen möchte, sowie wetter der
> Bodenstation in den auswahlmöglichkeiten, aber dieser kann ebenfalls
> abgeschaltet werden.

So verstanden:

- Der Abschnitt „Werbung und Bildseiten“ der Displayeinstellungen heißt
  künftig „Gruppenbilder“.
- Dort lässt sich jede Gruppe als Ganzes ein- und ausschalten. Eine
  ausgeschaltete Gruppe erscheint gar nicht: weder ihr Gruppenbild noch
  ihre Inhaltsseiten, weder in der Automatik noch beim manuellen Blättern.
- Im selben Abschnitt stehen einzelne Schalter für die Werbeseite
  (Breezedude / AJ976), die Uhr und das Wetter der Bodenstation.
- **Werbeseite (vom Nutzer entschieden):** Ist Werbung eingeschaltet,
  erscheint die Werbeseite (Breezedude / AJ976) als eigene Seite
  regelmäßig im Seitenumlauf. Sie ist dann auch beim manuellen Blättern
  erreichbar und lässt sich dort wie jede andere Seite fixieren. Ist
  Werbung ausgeschaltet, erscheint sie nur noch als Rückfall, wenn alle
  Seiten abgeschaltet sind.
- **Bei Empfang keine Werbung (vom Nutzer klargestellt):** „wenn ogn
  empfang und radar empfang, wird hin und her geschaltet. dabei ist keine
  Werbung vorgesehen. es gibt bei empfang keinen größeren automatischen
  seitenwechsel, wenn dieser geöffnet startet“. Bei offener Gruppe Empfang
  und aktivem Empfang wechselt die Automatik nur zwischen den aktiven
  Radar- und OGN-Seiten. Die Werbeseite erscheint dabei nicht, und es gibt
  keinen Umlauf durch die übrigen Gruppen. Das entspricht dem bestehenden
  Empfangsumlauf der Firmware. Die früher bestätigte Regel bleibt: das
  Empfangsgruppenbild steht einmal am Anfang jedes Empfangsumlaufs, nicht
  am Ende.
- Ist alles ausgeschaltet, zeigt das Display trotzdem die Werbeseite, auch
  wenn Werbung ausgeschaltet ist.
- Davon getrennt bleibt das Öffnen und Schließen am Taster: Eine
  eingeschaltete Gruppe zeigt ihr Gruppenbild und lässt sich dort öffnen
  und schließen. Eine in den Einstellungen ausgeschaltete Gruppe wird
  überhaupt nicht angezeigt.
- ntfy-Vorrang, die Stationsübersicht per Zehn-Sekunden-Druck, gespeicherte
  Einstellungen und die Einstellungssicherung bleiben erhalten.

### Ist-Zustand in der Firmware (geprüft am Code, Stand `84e0cf1`)

Es gibt keinen einheitlichen Gruppenschalter. Was heute eine Gruppe ein-
oder ausschaltet, liegt an verschiedenen Stellen:

| Gruppe / Seite | Heutiger Schalter | Ort in der Weboberfläche |
|---|---|---|
| Empfang | keiner; die Gruppe ist immer vorhanden | – |
| Wetterstationen | Stations-ID eintragen bzw. leeren | Display, Widget-Liste |
| Wetterbericht | „Wetterbericht anzeigen“, „Wolkenschichten anzeigen“ | Display, Displayseiten |
| Fluggelände | „Fluggelände-Seite anzeigen“ | eigener Bereich Fluggelände |
| DHV-XC | Vereins-ID eintragen bzw. leeren | eigener Bereich DHV-XC |
| Uhr | „Uhrseite anzeigen“ | Display, Displayseiten |
| Werbeseite | „Werbung anzeigen“ | Display, „Werbung und Bildseiten“ |
| Bild vor Fluggelände / vor DHV-XC | je ein Schalter | Display, „Werbung und Bildseiten“ |
| Windrose | „Hangstart-Windrose anzeigen“ | Display, Displayseiten |

- **Werbeseite:** Sie ist heute keine Seite des Umlaufs. Sie erscheint nur
  für ein Seitenintervall nach der Seitenfreigabe (langer Tastendruck) und
  nach dem Dreifachklick zur Automatik. Ihr Schalter steht in der
  Weboberfläche bei Display, wird aber mit den allgemeinen
  Stationseinstellungen gespeichert, nicht mit den Displayeinstellungen.
- **Wetter der Bodenstation:** siehe eigener Abschnitt
  „Wetterbericht Zuhause“ unten.
- **Alles ausgeschaltet:** Heute zeigt die Automatik dann das Empfangsbild,
  weil die Gruppe Empfang nicht abschaltbar ist. Einen Rückfall auf die
  Werbeseite gibt es nicht.
- Die Bildschalter vor Fluggelände und DHV-XC schalten nur das Bild ab,
  nicht die Gruppe; eine Gruppe ohne Bild lässt sich am Taster nicht
  schließen.

### Was für die Umsetzung fehlt

- Ein gespeicherter Ein/Aus-Zustand je Gruppe, getrennt vom
  Offen/Geschlossen-Zustand des Tasters, mit Übernahme bestehender
  Einstellungen und Aufnahme in die Einstellungssicherung.
- Der neue Abschnitt „Gruppenbilder“ in der Weboberfläche und das
  Zusammenführen der verstreuten Schalter.
- Seitenlogik: ausgeschaltete Gruppe ohne Bild und ohne Seiten; Rückfall
  auf die Werbeseite, wenn nichts mehr übrig ist.
- Die Werbeseite als eigene Seite des Umlaufs. Bisher ist sie nur ein
  kurzes Zwischenbild nach Seitenfreigabe und Dreifachklick.

## Wetterbericht Zuhause (bisher „Wetterbericht“, Bodenstations-Wetterbericht)

**Bezeichnung (vom Nutzer entschieden): „Wetterbericht Zuhause“, nur in den
Einstellungen.** So heißt der Wetterbericht der Bodenstation künftig in der
Weboberfläche. Das Gruppenbild und die Wetterseiten auf dem Display behalten
ihre bisherigen Beschriftungen („Wetterbericht“, „Wolkenverteilung“, „3 Tage
am Stationsstandort“). Er behält seine beiden auswählbaren Ansichten und die
separat zuschaltbare Wolkenverteilung.

Klarstellung des Nutzers zum Inhalt, wörtlich:

> es gibt einen wetterbericht in zwei ausführungen die auch unter
> einstellung im Wechsel abgefragt werden können. sie beinhalten die
> koordinaten der Bodenstation sowie die Wokenverteilungsseite.
> Wolkenverteilungsseite kann mit haken auch zu und weggechaltet werden
> unter der Abrage von 'bodenstations' wetterbericht

Festgehalten:

- „Wetter der Bodenstation“ ist der bestehende Wetterbericht. Es ist keine
  neue Seite gemeint.
- Beide Ausführungen des Wetterberichts bleiben über die Einstellungen
  wählbar, einzeln oder im Wechsel.
- Der Wetterbericht und die Wolkenverteilung beziehen sich auf die
  Koordinaten der Bodenstation.
- Die Wolkenverteilungsseite hat einen eigenen Haken und steht unter der
  Abfrage des Bodenstations-Wetterberichts.

### Ist-Zustand in der Firmware (geprüft am Code, Stand `84e0cf1`)

Das stimmt mit dem Vorhandenen überein:

- **Zwei Ausführungen:** Auswahlfeld „Wetterbericht-Ansicht“ in den
  Displayeinstellungen mit drei Werten: „Ein Bild pro Tag mit Windrichtung
  und Windstaerke“, „Drei Bilder pro Tag: morgens / mittags / abends“ und
  „Beide Ansichten im Wechsel“. Im Wechsel sind es zwei Seiten
  hintereinander.
- **Ein/Aus:** Haken „Wetterbericht anzeigen“.
- **Wolkenverteilung:** eigener Haken „Wolkenschichten anzeigen“. Er steht
  direkt unter „Wetterbericht anzeigen“. Die Wolkenseite kann heute auch
  ohne Wetterbericht eingeschaltet sein.
- **Ort:** Beide Seiten nutzen dieselbe Prognose für die in den
  Stationseinstellungen eingetragene Position der Bodenstation; die
  Kopfzeile der Seiten lautet „3 Tage am Stationsstandort“.
- **Gruppe:** Wetterbericht und Wolkenverteilung bilden bereits die Gruppe
  „Wetterbericht“ mit eigenem Gruppenbild.

Für die Umsetzung fehlen hier die Einordnung in den neuen Abschnitt
„Gruppenbilder“ (offene Entscheidung 10) und die Umbenennung in der
Weboberfläche: Haken „Wetterbericht anzeigen“ und Auswahlfeld
„Wetterbericht-Ansicht“ samt der zugehörigen Stellen der Anleitung. Am
Display ändert sich dafür nichts.

## Was die Firmware für die Seiten schon hat und was fehlt

Vorhanden seit `f8ba70b`:

- Jede Ortsprognose hält für jede Stunde 09–20 Uhr Wind in Startplatzhöhe,
  Bodenböe und Wettercode, an allen drei Tagen.
- `siteHourCheck()` prüft eine Stunde gegen die Windgrenzen und die 16
  Startsektoren; fehlende Daten sind nie fliegbar.

Fehlt noch:

- Die Heute-Seite und die 2-Tage-Seite selbst (Zeichnen, Seitenzählung,
  Folgeseiten, Unterdrücken leerer Seiten) und der Wegfall der bisherigen
  3-Tage-Übersicht.
- Die Auswertung für das Gruppenbild samt Hinweis „Keine Prognosedaten“.

## Langer Druck auf einer Empfangsseite (umgesetzt)

Vom Nutzer festgelegt und in der Firmware umgesetzt: Auf einer Radar- oder
OGN-Seite, die der Empfang automatisch eingeblendet hat, führt der lange
Druck (3 bis unter 10 s) zurück auf das Gruppenbild Empfang. Dort kann man
die Gruppe mit einem weiteren langen Druck schließen oder weiterblättern.
Werbung wird dabei nicht eingeblendet. ntfy-Bestätigung und der
Zehn-Sekunden-Druck für die Stationsübersicht haben weiter Vorrang bzw.
bleiben unverändert.

So umgesetzt, dass die bisherige Wirkung des langen Drucks erhalten bleibt:
Mit dem Sprung auf das Gruppenbild sind alle Seiten freigegeben, sodass
Weiterblättern vom Gruppenbild zu den übrigen Gruppen führt. Auf einer
Radar- oder OGN-Seite, zu der man selbst geblättert hat, gibt der lange
Druck wie bisher nur alle Seiten frei.

## Gruppenbild DHV-XC ohne heutige Flüge (umgesetzt)

Vom Nutzer festgelegt und in der Firmware umgesetzt: Haben die gewählten
Vereine heute keine Einträge, zeigt das DHV-XC-Gruppenbild eine Landschaft
ohne fliegende Piloten (neues Bild `dhv_xc_empty_image.inc`, Quelle
`tools/assets/dhv-xc-empty.png`). Bei nachgewiesenen heutigen Einträgen
bleibt die bisherige Flugszene. Der Zustand offen/geschlossen steht
unverändert im Balken.

- „Keine Einträge“ gilt nur als nachgewiesen, wenn die Liste jedes
  eingetragenen Vereins erfolgreich und vor höchstens einer Stunde geladen
  wurde und keinen Flug mit heutigem Datum enthält.
- Fehlgeschlagener, veralteter oder laufender Abruf, fehlende Uhrzeit und
  „kein Verein eingetragen“ sind **unbekannt**. Dafür ist noch keine eigene
  Darstellung festgelegt; es bleibt beim bisherigen Bild (offene
  Entscheidung 13).

## Offene Entscheidungen

Entschieden und oben eingearbeitet sind: Wettersymbole nur je Gelände,
höchstens 6 Gelände je Seite, die Seitentitel „Heute Fluggelände“ und
„Vorausschau Fluggelände Teil x/y“, der lange Druck auf Empfangsseiten,
Gruppenbild bei fehlenden Prognosedaten, Bedingung und Sortierung der
Diagrammseiten samt Migration des Hakens, Gleichstand, Werbeseite im Umlauf, Name „Wetterbericht
Zuhause“ nur in den Einstellungen.

Noch offen:

1. **Titelschrift der Vorausschau:** Der Titel „Vorausschau Fluggelände
   Teil 1/2“ steht in der kleineren Titelschrift, weil rechts oben
   Grenzwerte und Stand stehen. Soll er groß bleiben und dafür rechts
   etwas entfallen?
2. **Seite ohne Daten:** Entfällt eine Heute- oder 2-Tage-Seite, die nur
   wegen fehlender Prognosedaten leer ist, ebenfalls? Das Gruppenbild zeigt
   dann „Keine Prognosedaten“.
3. Soll die Beschriftung des Gruppenbilds von „Fluggelände“ in „Fluggelände
   & Prognose“ geändert werden? Der längere Name passt in der großen Schrift
   nur gekürzt oder kleiner in den Balken.
4. **Windrose:** Bleibt der bestehende Schalter zum Abschalten erhalten?
5. **Wetterbericht Zuhause und Gruppenschalter:** Ist der Schalter im
   Abschnitt „Gruppenbilder“ derselbe wie der Ein/Aus-Schalter der Gruppe
   Wetterbericht (mit Gruppenbild), oder ein eigener Schalter daneben? Und
   stehen die Auswahl der Ansicht und der Wolken-Haken künftig dort oder
   bleiben sie an ihrer heutigen Stelle?
6. **Werbeseite im Umlauf, Einzelheiten:** Entschieden ist, dass sie
   automatisch und manuell erreichbar und fixierbar ist und bei Empfang
   nicht erscheint. Nicht festgelegt sind ihre Stelle im Umlauf und ob das
   bisherige kurze Einblenden nach Seitenfreigabe und Dreifachklick
   zusätzlich bleibt oder entfällt.
7. **Gruppe Empfang ausgeschaltet:** Erscheinen Radar und OGN dann auch
   bei Empfang nicht mehr?
8. **Doppelte Schalter:** Ersetzen die neuen Gruppenschalter die
   bestehenden („Fluggelände-Seite anzeigen“, „Wetterbericht Zuhause
   anzeigen“, „Wolkenschichten anzeigen“, „Uhrseite anzeigen“), oder
   bleiben diese daneben bestehen?
9. **Bildschalter vor Fluggelände und DHV-XC:** Entfallen sie, weil jede
    eingeschaltete Gruppe ihr Gruppenbild zeigt?
10. **„Alle Seiten deaktiviert“:** Zählt dazu auch, wenn Gruppen zwar
    eingeschaltet, aber leer sind (keine Station eingetragen, keine Daten)?
11. **Bestehende Geräte:** Sollen nach dem Update alle Gruppen
    eingeschaltet sein, die heute Seiten zeigen, damit sich ohne Zutun
    nichts ändert?
12. **Empfangsbild im Empfangsumlauf:** Der Nutzer beschreibt den
    Empfangsumlauf als Hin- und Herschalten zwischen Radar und OGN. Zuvor
    bestätigt und so in der Firmware: Jeder Umlauf beginnt mit dem
    Empfangsgruppenbild (Antenne mit Pilot), dann folgen Radar und OGN.
    Bleibt das Gruppenbild Teil dieses Umlaufs? Bis zur Antwort bleibt es
    beim bestätigten Verhalten.
13. **DHV-XC ohne verlässliche Daten:** Was zeigt das Gruppenbild, wenn
    nicht feststeht, ob es heute Flüge gibt (Abruf fehlgeschlagen oder
    veraltet, oder kein Verein eingetragen und nur die allgemeine Liste)?
    Bisher bleibt die Flugszene. Alternative: Landschaft mit dem Hinweis
    „Keine aktuellen DHV-XC-Daten“.
