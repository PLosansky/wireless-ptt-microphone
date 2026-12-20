# ESP32-S3-Sender und Dual-PTT

Die gemeinsame Senderquelle unterstützt Beetle ESP32-C3 V2 und generische
ESP32-S3-Boards. ESP-IDF 5.4.1, 4 MB Flash, kein PSRAM erforderlich.
Der Empfänger bleibt ein ESP32-S3 mit USB Audio/HID.

## Bedienung

Die erste entprellt erkannte Taste bestimmt die Funktion für die gesamte
PTT-Sitzung, **bis beide Tasten losgelassen sind**. Eine später gedrückte Taste
ändert das HID-Kürzel nicht. Auch nach Loslassen der ersten Taste laufen deren
Funktion und Audio weiter, solange die zweite gehalten wird. Bei im selben
Abtastschritt erkannten Tastendrücken gewinnt PTT 1. Beim Aufwachen mit beiden
gedrückten Tasten lässt sich die frühere Reihenfolge nicht rekonstruieren.
Entprellung: unabhängig je Taste, 15 ms. Keine Kombination beider HID-Kürzel.

Die Mikrofon-Anlaufreserve bleibt 270 ms beim ersten Start und 20 ms nach
bereits warmem Mikrofon. Audioformat, Pufferung und Funkkanal bleiben erhalten.

## GPIOs und Sleep

Alle Definitionen stehen in `sender/main/hardware.h`. Pins, LED-GPIO und
Helligkeit können dort oder über Compilerdefinitionen angepasst werden.
`LED_PIN=-1` schaltet die LED ab; `LED_BRIGHTNESS` ist auf 0..24/255 begrenzt.
Eine Fernsteuerung der Senderhelligkeit wird nicht eingeführt: die vorhandene
Konfiguration erreicht nur den USB-Empfänger und hat keinen Sender-Schreibkanal.

S3: GPIO4 und GPIO5 sind RTC-Eingänge; IDF 5.4.1 unterstützt
`esp_sleep_enable_ext1_wakeup_io(mask, ESP_EXT1_WAKEUP_ANY_LOW)`.
Jede Taste weckt einzeln. Externe Pull-ups sind optional: im Wachbetrieb werden
die internen GPIO-Pull-ups aktiviert; vor Deep Sleep richtet die Firmware beide
Pins ausdrücklich als RTC-Eingänge mit Pull-up und ohne Pull-down ein. IDF hält
diese Konfiguration mit RTC-HOLD auch bei abgeschalteter RTC_PERIPH-Domäne.
Die Taster können daher direkt zwischen GPIO4/GPIO5 und GND angeschlossen
werden. Auch unbeschaltete Eingänge erhalten einen definierten Ruhepegel.
Optional können bei störanfälliger Verdrahtung je 10 kΩ gegen 3V3 ergänzt werden.
GPIO7/8/9 sind normale S3-I²S-Pins;
GPIO19/20 bleiben für USB frei. GPIO0 ist ein Strapping-Pin.

Der C3 nutzt unverändert seinen GPIO0-Low-Wakeup. Die bestehenden Wartezeiten
bleiben: 15 s nach Kaltstart/Pairing, 1,5 s nach GPIO-Wakeup, 0,5 s nach
abgeschlossener Übertragung; Diagnosebefehle können den Wachbetrieb verlängern.
Sleep beginnt nur bei losgelassenen Tastern, ohne Pairing und ohne ausstehendes
STOP. RGB wird mit einem echten Null-Farbtelegramm gelöscht, I²S wird gestoppt,
BCLK/WS werden Low gehalten, WLAN wird abgeschaltet. Nach EXT1-Wakeup werden
die PTT-Pins wieder als normale GPIOs eingerichtet. Das Mikrofon bleibt versorgt.
Boardregler, Laderegler und WS2812-Ruhestrom sind hardwareabhängig.

## Pairing und LEDs

Beide Geräte normal starten, danach BOOT ca. 3 s halten; das bestehende
30-s-Pairing bleibt erhalten. Der S3-BOOT liegt auf GPIO0. BOOT bei RESET oder
beim Einschalten startet den ROM-Downloader. BOOT allein weckt keinen schlafenden
Sender: PTT oder RESET verwenden, BOOT erst danach halten.

| S3-Senderzustand | RGB |
|---|---|
| Initialisierung | aus bis Initialisierung beendet |
| Verbindung wird geprüft | gelb, kurz blinkend |
| Ungepaart | gelb |
| Pairing | blau blinkend, 250 ms Halbperiode wie Empfänger |
| Pairing erfolgreich | 600 ms grün |
| Empfänger antwortet, inaktiv | schwach blau |
| Aktive bestätigte Audioübertragung | grün |
| Kein ACK / Empfänger unerreichbar | rot |
| Pairing-Timeout | rot |
| Deep Sleep | aus |

Im Wach-Standby prüft nur der S3 alle 1 s per authentifiziertem PING/ACK die
Erreichbarkeit, ohne Audio/HID auszulösen. Blau bedeutet hier einen frischen
ACK (max. 1,5 s alt), beim Empfänger dagegen weiterhin gespeicherte Kopplung.
Ein fataler SDK-Fehler kann den Chip neu starten, ohne vorher eine LED setzen zu
können. Die blaue C3-LED behält ihre bisherige Blink-/Aktiv-Anzeige.

## HID und Konfiguration

Im Configurator oben PTT 1 oder PTT 2 wählen, Kombination auswählen/erfassen
und auf das Gerät schreiben. Je Taste bis zu sechs Tastencodes plus Modifier
oder „Keine Taste senden“. Audio bleibt bei deaktiviertem HID aktiv.
PTT 1 behält bestehende Einstellungen; bei leerem NVS bleibt der bisherige
Standard F9. PTT 2 startet mit F14. F13/F14 sind als Presets verfügbar.
Änderungen während aktiver PTT einschließlich Audionachlauf werden abgewiesen.

Der neue Configurator erkennt alte Empfänger ohne zweiten Konfigurationsbericht
und deaktiviert dort die zweite Auswahl. Ein-Tasten-Sender funktionieren weiter;
die zweite Konfiguration kann für einen späteren Dual-Sender vorbereitet werden.
Senderfähigkeiten sind bis zum ersten empfangenen Betriebs-/PING-Paket unbekannt
und werden nur für den zuletzt gehörten Partner angezeigt, nicht als exakte
Board-Modellerkennung. Nach einem Neustart werden sie erneut ermittelt.

NVS bleibt unverändert: `funkptt_tx/peer`, `funkptt/peer` und
`funkptt/shortcut`. Der zusätzliche Blob `funkptt/shortcut2` wird erst beim
Speichern angelegt; vorhandene PTT-1-Daten werden nicht umgeschrieben.
Updates mit einzelnen Flash-Komponenten erhalten diese Partitionen.

## Kompatibilität

| Sender | Empfänger | Verhalten |
|---|---|---|
| alter oder neuer C3 (v1) | neuer Empfänger | Audio und PTT 1 |
| neuer C3 (v1) | alter Empfänger | bisheriger Funktionsumfang |
| neuer S3 (v2) | neuer Empfänger | Audio und erste von zwei Tasten |
| neuer S3 (v2) | alter Empfänger | kein Betriebsverkehr; Empfänger zuerst aktualisieren |
| neuer Configurator | alter Empfänger/NVS | PTT 1, alte Werte bleiben erhalten |
| alter Configurator | neuer Empfänger | weiterhin nur PTT 1 |

Kopplung läuft weiterhin mit Protokollversion 1 und denselben Schritten.
S3-Betrieb nutzt Version 2 bei unveränderter Headergröße: Bit0 gehalten,
Bit1 Gewinner PTT2, Bit2 Dual-Fähigkeit. Andere Bits bleiben für Erweiterungen
frei. Die rohe Tastenmaske wird nur im Sender ausgewertet. Alte Empfänger
verwerfen Version 2 ausdrücklich; daher ist ein Empfängerupdate erforderlich.
HID-Bericht 4 bleibt binär identisch; Bericht 5 hat denselben 9-Byte-Konfigurations-
Präfix und Ergebnisbyte 9, dazu Lesefelder 10 (0 unbekannt/1 einfach/2 dual)
und 11 (aktive Funktion). Beim Schreiben müssen Bytes 9..31 null sein.

Bei Funkstille gibt der Empfänger nach 400 ms alle HID-Tasten frei. Reguläres
STOP kann bis zu 80 ms Audionachlauf enthalten. USB-Abmeldung, Pairing und
Bootloaderwechsel leeren die aktive Sitzung. Ein Empfängerneustart kann die
laufende Sitzung mit dem nächsten 100-ms-Kontrollpaket wieder aufnehmen.

Build-/Flash-Befehle: [BUILD.md](BUILD.md).
Prüfungen und manuelle Hardwaretests: [TESTING.md](TESTING.md).
