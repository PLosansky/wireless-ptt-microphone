# Hardware und Verdrahtung

Diese Liste dokumentiert den bisher erprobten Aufbau. Sie ist keine Bestätigung
für beliebige gleichnamige Nachbauten. Hersteller, Revision und Beschriftung prüfen.
Neue Hardware wird erst nach genauer Zuordnung und Prüfung ergänzt.

## Nachgereichte Bestellreferenzen (13.12.2026)

Der Projektinhaber hat folgende Links zur letzten Hardwarebestellung genannt:

| Amazon-ASIN | Bestellreferenz | Verifikationsstand |
|---|---|---|
| B0CHJTWNTX | https://www.amazon.de/dp/B0CHJTWNTX | Produktseite noch nicht direkt verifiziert; keine Freigabe als Ersatz für den bisherigen Sender oder Empfänger |
| B0BJKK1JHQ | https://www.amazon.de/dp/B0BJKK1JHQ | Produktseite noch nicht direkt verifiziert; genaue Ausführung und Zuordnung offen |
| B0BK36L7PH | https://www.amazon.de/dp/B0BK36L7PH | Produktbezeichnung und Zuordnung noch offen |

Diese Links sind Bestellreferenzen, keine geprüfte Kompatibilitätsliste. Die
Produktseiten konnten bei der Vorbereitung nicht direkt abgerufen werden.
Produktnamen, gewählte Varianten und Boardrevisionen müssen deshalb noch ergänzt
werden. Der bisherige DFRobot Beetle soll ersetzt werden; ein Ersatzboard ist
noch nicht in Firmware, Pinbelegung oder Akku-/Ladeschaltung freigegeben.

Die Gehäusedatei `FunkPTTv2.sc` liegt zur Prüfung vor: ein SolidCraft-Projekt
(`solidcraft-container/1`) mit editierbarer Modellhistorie und eingebetteten
Geometrien. Sie ist kein unmittelbar im Slicer verwendbarer STL-Export.
Enthalten ist ein importiertes Modell `INMP441 Mic Mount.STL` aus
`INMP441+Mic+Mount.3mf`. Quelle ist die
[INMP441 Mikrofon-Panelhalterung von Jon.Planting auf MakerWorld](https://makerworld.com/de/models/2258406-inmp441-mic-panel-mount).
Die dort am 13.12.2026 angezeigte Standard-Digitaldateilizenz untersagt die
Weiterverbreitung einschließlich abgeleiteter Werke und Hosting auf anderen
Plattformen. Deshalb ist die CAD-Datei mit dieser eingebetteten Geometrie nicht
Bestandteil des öffentlichen Repositorys und nicht von dessen MIT-Lizenz erfasst.
Für eine Veröffentlichung ist eine entsprechende Erlaubnis des Urhebers oder
eine Fassung ohne diese fremde Geometrie erforderlich. Bloßes Ausblenden der
Halterung in der CAD-Datei entfernt die eingebetteten Daten nicht.
Druckorientierung, Material und Zuordnung der zu druckenden Körper sind noch
nicht geprüft.

## Stückliste je Gerätepaar

| Anzahl | Bauteil | Bekannter Stand / noch zu ergänzen |
|---|---|---|
| 1 | ESP32-S3-Zero-kompatibles Board | ESP32-S3FH4R2, 4 MB Flash; genaue Händler-/Revisionsangabe offen |
| 1 | DFRobot Beetle ESP32-C3 V2 | Genaue Bestellnummer/Revision vom Projektinhaber zu bestätigen |
| 1 | INMP441-I²S-Mikrofonmodul | Sechspoliges DollaTek-Modul im bisherigen Aufbau |
| 1 | Momenttaster, Schließer | Typ, Bauform und Befestigung offen |
| 1 | Akku passend zum Beetle | Modell, Kapazität, Schutz und Anschluss noch anzugeben |
| nach Bedarf | Leitungen, Isolierung, Gehäuse | Abmessungen, Material und ggf. CAD-Dateien offen |
| 1 | USB-Datenkabel für den Empfänger | Zusätzlich eines zum Flashen des Senders |

Vor Löten oder Umverdrahten USB und Akku trennen. Akku- und Ladeanforderungen
des tatsächlich verwendeten Boards beachten; keine universelle Ladeempfehlung.

## Sender: Beetle ESP32-C3 V2

| Anschluss | GPIO / Verbindung |
|---|---|
| PTT-Taster | GPIO0 ↔ Taster ↔ GND, aktives Low, interner Pull-up |
| BOOT-Taster auf Board | GPIO9 |
| Blaue Benutzer-LED | GPIO10 |
| Akku | BAT und GND, entsprechend Boarddokumentation |

GPIO1 ist bei diesem Aufbau nicht für den PTT-Taster belegt. Die Ladeanzeige ist
keine frei steuerbare Benutzer-LED. GPIO9 weckt den C3 nicht aus Deep Sleep.

| INMP441 | Beetle |
|---|---|
| VDD | 3V3; nicht BAT oder VIN |
| GND | GND |
| L/R | GND, Auswahl des linken Kanals |
| SCK | GPIO4 |
| WS | GPIO6 |
| SD | GPIO5 |

GND und L/R können am Mikrofon verbunden werden. Es wird kein MCLK benötigt.
Schalleinlass frei lassen. Leitungen kurz, isoliert und ohne Zug oder Druck auf
die Lötstellen verlegen. In einem Vergleich verursachte ein eng gepackter Aufbau
deutlich mehr Störsignal; das Öffnen des Gehäuses beseitigte das Geräusch nach
Nutzerbeobachtung. Die genaue elektrische Ursache wurde nicht abschließend bewiesen.

Das Mikrofon bleibt in dieser Grundschaltung auch während Deep Sleep versorgt.
Für eine abschaltbare Mikrofonversorgung sind zusätzliche Hardware und angepasste
Firmware nötig. Ein gemessener Ruhestrom eines einzelnen Aufbaus ist keine Zusage
für andere Boards oder Akkulaufzeiten.

## Empfänger: ESP32-S3-Zero

- Native USB-Verbindung zum PC; USB-Datenleitungen nicht anderweitig verwenden.
- BOOT: GPIO0. RGB-LED/WS2812: GPIO21 im bisherigen Aufbau.
- Blau blinkend: Kopplungsfenster. Grün: aktive PTT-Sitzung.
- Schwach blau: gekoppelt/inaktiv. Gelb: ungepaart.
- Rot während des Betriebs: Fehleranzeige, insbesondere Empfangs-Timeout.

## Angaben für die endgültige Geräteliste

Bitte pro Board/Mikrofon Modellname, Revision und Produktlink ergänzen; außerdem
Akkumodell, Taster, Gehäuse sowie Unterschiede zwischen den gebauten Varianten.
Eigene Fotos sind willkommen. Händlerbilder erst nach Klärung ihrer Nutzungsrechte
übernehmen. Seriennummern und persönliche Bestellinformationen nicht veröffentlichen.
