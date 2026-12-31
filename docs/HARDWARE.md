# Hardware und Verdrahtung

## Standardsender: ESP32-S3 Mini / Super Mini (Single oder Dual PTT)

Gemeinsame Firmware für ESP32-S3-Boards mit mindestens 4 MB Flash; PSRAM wird
nicht benötigt. Bestellreferenz des neuen Boards: Amazon B0FKH3RLXV.
Chip/Flash können per esptool verifiziert werden; Händlername allein bestätigt
keine Boardrevision, LED-Bauart oder Ladeschaltung. Die folgende Belegung ist
das neue Firmwareprofil, zentral in `sender/main/hardware.h` anpassbar.

| Funktion | Anschluss |
|---|---|
| PTT 1 | GPIO4 ↔ Schließer ↔ GND |
| PTT 2 | GPIO5 ↔ Schließer ↔ GND |
| Pull-ups | intern, auch für Deep Sleep eingerichtet; externe 10 kΩ nach 3V3 optional |
| INMP441 VDD | 3V3 |
| INMP441 GND und L/R | GND (linker Kanal) |
| INMP441 SCK/BCLK | GPIO7 |
| INMP441 WS | GPIO8 |
| INMP441 SD/DATA | GPIO9 |
| BOOT / Pairing | GPIO0, integrierter BOOT-Taster |
| RGB | WS2812-kompatibel auf GPIO48, optional |

Für Single-PTT nur PTT 1 anschließen; GPIO5 bleibt unbeschaltet und wird intern hochgezogen. GPIO4/5 unterstützen unabhängig EXT1-Low-Wakeup. GPIO7/8/9 sind beim S3
keine Boot-Strapping-Pins. Die Belegung lässt USB GPIO19/20 frei. Bei anderen
Boards prüfen, ob diese Pins tatsächlich herausgeführt oder anderweitig belegt
sind. Es wird kein MCLK benötigt. LED-Typ und GPIO48 am konkreten Board prüfen;
es existieren unter ähnlichen Namen auch Varianten mit einfacher GPIO-LED.
Für solche Varianten RGB deaktivieren bzw. das Hardwareprofil anpassen.

Akku ausschließlich an den für das konkrete Board ausgewiesenen Akkuklemmen
anschließen; Spannung, Polarität, Zellschutz und Ladecontroller prüfen.
Weitere Einzelheiten: [Dual-PTT, Sleep und LEDs](DUAL-PTT.md).

Diese Liste dokumentiert den bisher erprobten Aufbau. Sie ist keine Bestätigung
für beliebige gleichnamige Nachbauten. Hersteller, Revision und Beschriftung prüfen.
Der bisher erprobte C3-Aufbau ist nachfolgend separat dokumentiert; das neue
S3-Profil benötigt die in [TESTING.md](TESTING.md) beschriebenen Hardwaretests.

## Nachgereichte Bestellreferenzen (31.12.2026)

Der Projektinhaber hat folgende Links zur letzten Hardwarebestellung genannt:

| Amazon-ASIN | Bestellreferenz | Verifikationsstand |
|---|---|---|
| B0FKH3RLXV | https://www.amazon.de/dp/B0FKH3RLXV | Dieses Board kann sowohl als Sender als auch Empfänger verwendet werden, daher die Empfehlung. Als Set zu kaufen. Einziger Nachteil: Die Batterie-LED blinkt beim Empfänger dauerhaft ohne angeschlossene Batterie.  |
| B0CHJTWNTX | https://www.amazon.de/dp/B0CHJTWNTX | Für den Test verwendeter Empfänger.  |
| B0BJKK1JHQ | https://www.amazon.de/dp/B0BJKK1JHQ | Akku, der exakt ins Gehäuse passt, darf auf keinen Fall grösser sein, ist schon sehr eng, Empfehlung für einen kleineren.  |
| B0BK36L7PH | https://www.amazon.de/dp/B0BK36L7PH | Verwendeter Taster auf jeden Fall Version ohne Dauer an benutzen.  |
| B0FXX3DNP5 | https://www.amazon.de/dp/B0FXX3DNP5 | Knopf für die Dual-Knopf-Variante im Vierer-Set. | 
| B0GLXLX2HS | https://www.amazon.de/dp/B0GLXLX2HS | Verwendetes Mikrofon. Beispielink: Gibt viele Faridschiene-Varianten, scheinen alle gleich zu sein.  |

Diese Links sind Bestellreferenzen, keine geprüfte Kompatibilitätsliste. Die
Produktseiten konnten bei der Vorbereitung nicht direkt abgerufen werden.
Produktnamen, gewählte Varianten und Boardrevisionen müssen deshalb noch ergänzt
werden. Der ESP32-S3 Mini ist das neue Senderprofil; der Beetle bleibt unterstützt. Die genaue Akku-/Ladeschaltung ist je Boardrevision zu prüfen.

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
| 1 | ESP32-S3 Zero, S3 Mini oder DevKit N16R8 | Zero: RGB GPIO21; Mini/DevKit: RGB GPIO48 |
| 1 | ESP32-S3 Mini oder DFRobot Beetle ESP32-C3 V2 | Genaue Bestellnummer/Revision vom Projektinhaber zu bestätigen |
| 1 | INMP441-I²S-Mikrofonmodul | Sechspoliges DollaTek-Modul im bisherigen Aufbau |
| 1–2 | Momenttaster, Schließer | Typ, Bauform und Befestigung offen |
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

Der ESP32-S3 Mini und das große N16R8-Development-Board verwenden gemeinsam das
[Empfängerprofil mit RGB auf GPIO48](RECEIVER-DEVKIT.md). Der Mini wurde damit vom Projektinhaber erfolgreich ausprobiert. Der Zero bleibt beim eigenen GPIO21-Profil.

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
