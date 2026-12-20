# Validierung vom 20.12.2026

Ausgangsstand: GitHub `main` bei `579b8a3`, Feature-Branch
`feature/esp32-s3-dual-ptt`. Bestehende Audio-/USB-Implementierung, Pairing und
NVS-Namen wurden übernommen. Der Tastenvorrang wurde als Sitzungsverriegelung
bis zum Loslassen beider Tasten umgesetzt.

## Tatsächlich ausgeführt

| Prüfung | Ergebnis |
|---|---|
| ESP32-C3-Sender, vollständiger Build/Link | bestanden, App 807728 Bytes |
| ESP32-S3-Sender, vollständiger Build/Link | bestanden, App 784352 Bytes |
| ESP32-S3-Empfänger, vollständiger Build/Link | bestanden, App 775888 Bytes |
| S3-Senderquelle mit `LED_PIN=-1` | gegen reale IDF-Konfiguration kompiliert |
| C-Hosttest Taster/Protokoll | bestanden |
| C-Hosttest der echten Empfängerquelle | bestanden |
| Python-Konfigurationstests | 5 bestanden |
| Windows-Configurator, .NET Framework AnyCPU | gebaut |
| Saubere GitHub-Umgebung, ESP-IDF 5.4.1 | alle drei Firmware-Targets, Hosttests und Windows-Configurator bestanden |
| C#-Codec-/Presettests | bestanden |
| Configurator an echtem Empfänger | beide Konfigurationen getrennt gelesen/identisch geschrieben; PTT1 erhalten |
| Neuer Sender an COM4 | ESP32-S3 Rev. 0.2, 4 MB Flash; Firmware geflasht und gestartet |
| Empfänger nach BOOT+RESET an COM13 | Firmware geflasht und als USB Audio/HID gestartet |
| Update bestehendes HID-Kürzel | F13 vor/nach Update identisch |
| Neuer PTT2-Wert | F14 gelesen |
| Reale S3-/Empfänger-Kopplung | bestanden; Dual-Fähigkeit per PING erkannt |
| Reale ESP-NOW-Übertragung | Testton, aktive PTT und steigender Paketzähler bestätigt |
| Künstliche Audio-/PTT-Funkstille | PTT nach ca. 0,485 s inklusive Abfrageintervall freigegeben |
| Erneute Übertragung und reguläres STOP | bestanden, STOP-ACK bestätigt |

Die Funkprüfungen nutzten den bestehenden seriellen Testton und HID-Diagnose-
befehle. PTT1-HID war während der Funkprüfung deaktiviert und wurde danach auf
F13 zurückgestellt. PTT2 blieb F14. Der Empfänger ist nun mit dem **neuen S3-
Sender** gekoppelt; für den früheren C3-Partner ist bei einem Wechsel erneutes
Pairing erforderlich, da weiterhin nur ein Partner gespeichert wird.
Partitionstabelle/NVS beider Geräte wurden vor dem Flash privat gesichert.
Kein `erase_flash`, kein Factory-Image und keine NVS-Komponente wurden geflasht.

## Grenzen der Prüfung

Verwendet wurde die vorhandene lokale ESP-IDF-Installation `v5.4.1-dirty`, mit
ESP-GCC 14.2.0 und esptool 4.13.0. Zusätzlich bestand der vollständige
[GitHub-Actions-Lauf für Codecommit 978711c](https://github.com/PLosansky/wireless-ptt-microphone/actions/runs/50645141144):
alle drei Firmwarebuilds im sauberen Image `espressif/idf:v5.4.1`, C-/Python-
Hosttests sowie Windows-Build und Configuratortests waren erfolgreich.
Der erste Versuch scheiterte an Windows-Pfadlängen; ein kürzeres separates
Build-Verzeichnis löste dies. Die veröffentlichten Pakete stammen aus den
erfolgreichen abschließenden Builds.

Physische PTT1-/PTT2-Flanken, Wakeup über beide Pins, BOOT-Pairing, RGB-Farben,
Sleep-Strom, reale INMP441-Sprache und End-to-End-Latenz wurden nicht am Aufbau
abgenommen. Es wurde keine Sprachaufnahme erstellt. Ein späterer Sleep-
Diagnoseversuch lieferte keinen verwertbaren seriellen Text und zählt nicht als
bestätigter Sleep-Test. Die vollständige manuelle Liste steht in [TESTING.md](TESTING.md).
Auch ein physischer alter C3-Sender wurde nicht getestet; dessen Build und
Legacy-Verarbeitung sind automatisiert geprüft.

## Dateien

Je Target enthält `dist/<target>/` Bootloader, Partitionstabelle, Anwendung,
Updateargumente, `factory.bin`, SHA256-Prüfsummen und einen kurzen Flashhinweis.
Die Windows-Anwendung heißt weiterhin `FunkPTT-Konfiguration.exe`.
**Factory-Images nur für leere Boards** verwenden; für Updates einzelne
Komponenten mit `@flash_args` flashen, damit NVS erhalten bleibt.
