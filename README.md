# Wireless PTT Microphone

ESP-NOW wireless push-to-talk microphone with an ESP32-C3 or ESP32-S3 transmitter,
an ESP32-S3 USB audio/HID receiver and a standalone Windows configurator.
Previously developed as **FunkPTT**; device names and existing firmware/tool
filenames retain that name for compatibility. Documentation below is in German.

**Standard-Firmware:** Ein ESP32-S3 Mini kann als Sender mit einer oder zwei
PTT-Tasten verwendet werden. Bei Single-PTT bleibt GPIO5 unbeschaltet. Die zuerst gedrückte Taste bestimmt das HID-Kürzel,
bis beide losgelassen sind; Audio läuft, solange mindestens eine gehalten wird.
ESP32-C3 bleibt unterstützt. [Hardware, LEDs und Kompatibilität](docs/DUAL-PTT.md),
[Build/Flash](docs/BUILD.md) und [Tests](docs/TESTING.md).

Ein drahtloses Push-to-Talk-Mikrofon auf Basis von ESP32-C3 und ESP32-S3.
Der Empfänger erscheint am PC als USB-Mikrofon und USB-Tastatur. Ein Tastendruck
am batteriebetriebenen Sender startet die Audioübertragung über ESP-NOW und hält
auf Wunsch eine konfigurierbare Tastenkombination gedrückt.

**Entwicklungsprototyp:** Mit Windows und der unten genannten Hardware praktisch
erprobt, aber noch mit bekannten Fehlern. Insbesondere können Sender-Neustarts
und Audioaussetzer auftreten. Siehe [bekannte Einschränkungen](docs/KNOWN-ISSUES.md).
Die genaue Stückliste wird vom Projektinhaber noch vervollständigt. Neue
Hardwarevarianten müssen anhand des jeweiligen Profils und der Testliste geprüft werden.

```mermaid
flowchart LR
    M[INMP441-Mikrofon] -->|I²S| C[Beetle ESP32-C3 V2]
    T[PTT-Taster] --> C
    B[Akku] --> C
    C <-->|ESP-NOW / Kanal 6| S[ESP32-S3-Zero]
    S -->|USB Audio: 16 kHz, Mono, 16 Bit| PC[Windows-PC]
    S -->|USB HID: Tastenkombination| PC
    K[Windows-Konfigurator] <-->|USB HID Feature Reports| S
```

## Funktionen

- Direkte Funkverbindung ohne WLAN-Router oder Access Point.
- Mono-Audio mit 16 kHz und 16 Bit; 80 Samples je 5-ms-Paket.
- PTT weckt den Sender aus Deep Sleep. Nach Loslassen geht er wieder schlafen.
- Konfigurierbare Tastenkombination, z. B. F9, F13, Leertaste oder Strg+Q.
  Alternativ nur Audio ohne Tastaturereignis. Die Auswahl bleibt im Empfänger gespeichert.
- Windows-Konfigurator als einzelne EXE, ohne Python-Abhängigkeit.
- Kopplung über die BOOT-Tasten; Statusanzeige über LEDs.
- Verschlüsselter Betriebsverkehr mit individuellem Kopplungsschlüssel und
  zusätzlichem HMAC. **Der Schlüssel wird beim Koppeln noch unverschlüsselt
  übertragen.** Details: [Sicherheit](SECURITY.md).

## Unterstützte Firmwareprofile

| Hardware | Funktion | Build-Target |
|---|---|---|
| DFRobot Beetle ESP32-C3 V2 | Sender, 1 Taste | `sender-esp32c3` |
| ESP32-S3 Mini | Sender, 1 oder 2 Tasten | `sender-esp32s3` |
| ESP32-S3 Zero | Empfänger, RGB GPIO21 | `receiver-esp32s3` |
| ESP32-S3 Mini / DevKit N16R8 | Empfänger, RGB GPIO48 | `receiver-esp32s3-devkit` |

Der S3 Mini wird vom Projektinhaber als Sender praktisch genutzt; auch der Empfängerbetrieb mit `receiver-esp32s3-devkit` (RGB GPIO48) wurde erfolgreich ausprobiert. Weitere Hardwaretests und bekannte Einschränkungen bleiben dokumentiert. Siehe [Validierung](docs/VALIDATION-2026-12-20.md).

## Hardware des bisherigen Aufbaus

| Funktion | Verwendeter Baustein |
|---|---|
| Empfänger | ESP32-S3-Zero-kompatibles Board, ESP32-S3FH4R2, USB-C, RGB-LED |
| Sender | DFRobot Beetle ESP32-C3 V2 |
| Mikrofon | INMP441-I²S-Modul, sechs Anschlüsse; bisher DollaTek-Modul |
| Bedienung | Schließender Taster zwischen GPIO0 und GND |
| Versorgung | Geeigneter Akku am BAT/GND-Anschluss des Beetle; genaue Ausführung offen |
| Mechanik | Eigenes Gehäuse und isolierte, zugentlastete Verdrahtung |

**Vor dem Nachbau [Verdrahtung und Stückliste](docs/HARDWARE.md) lesen.**
Boardvarianten können andere Pinbelegungen und Versorgungseigenschaften haben.

## Schnellstart

1. Passenden Sender und Empfänger anhand der [Hardwareliste, Stückliste und Pinbelegung](docs/HARDWARE.md) auswählen und aufbauen.
2. Den **[Webflasher (Firmware direkt im Browser installieren)](https://plosansky.github.io/wireless-ptt-microphone/)** in Chrome oder Edge öffnen.
   - Sender und Empfänger nacheinander per USB anschließen und jeweils das passende Hardwareprofil auswählen.
   - Für neue, leere Boards das Factory-Image wählen. Bei vorhandenen Geräten das Komponentenupdate verwenden, damit Kopplung und Einstellungen erhalten bleiben.
   - Alternativ stehen die fertigen Firmwaredateien unter [GitHub Releases](https://github.com/PLosansky/wireless-ptt-microphone/releases) bereit. Wer selbst kompilieren möchte, findet die Anleitung unter [Build und Flash mit ESP-IDF 5.4.1](docs/BUILD.md).
3. S3 am PC normal starten. Seine BOOT-Taste etwa drei Sekunden halten:
   die RGB-LED blinkt blau.
4. Sender (C3 oder S3) mit RESET **ohne BOOT** aufwecken. Danach seine BOOT-Taste etwa drei
   Sekunden halten. Beide Kopplungsfenster müssen gleichzeitig offen sein.
   Bei mehreren Paaren die anderen Geräte für diesen Vorgang ausschalten.
5. In der Diktatsoftware das Mikrofon **FunkPTT Audio** wählen. Standardtasten sind F9 (PTT 1) und F14 (PTT 2).
6. PTT halten, den Mikrofonstart abwarten, sprechen und anschließend loslassen.
7. Optional: Den [Windows-Konfigurator aus den Releases](https://github.com/PLosansky/wireless-ptt-microphone/releases) herunterladen, um die PTT-Tastenkombinationen anzupassen.

Die BOOT-Taste des Senders kann ihn nicht aus Deep Sleep wecken. BOOT während
RESET startet den Download-Modus, nicht den Kopplungsmodus.

## Windows-Konfiguration

`tools/build-configurator.ps1` erzeugt `FunkPTT-Konfiguration.exe`. Diese eine
Datei kann auf andere Windows-PCs kopiert werden. Voraussetzung ist .NET Framework
4.x, wie es bei üblichen Windows-10/11-Installationen vorhanden ist. Kein COM-Port
oder eigener HID-Treiber erforderlich. Andere Betriebssysteme sind für diese
Oberfläche nicht unterstützt; der USB-Teil wurde bisher unter Windows geprüft.

Die Anwendung liest den Status, erfasst eine Kombination und schreibt sie
dauerhaft auf den S3. Eigene Presets werden unter
`%LOCALAPPDATA%\FunkPTT\user-presets.json` gespeichert. Bis zu sechs normale Tasten
plus Modifikatoren sind möglich; Fn, Medien- und Maustasten sind nicht abgedeckt.
Windows kann reservierte Kürzel abfangen. Gehaltene Tasten können sich wie bei
einer normalen Tastatur wiederholen.

## Diagnose

Nach Installation von `requirements-tools.txt`:

```powershell
python tools/collect_debug.py --port COM8
```

Den Port an den eigenen PC anpassen. Ohne `--port` wird nur bei genau einem
passenden ESP-USB-Gerät automatisch verbunden. Der Logger speichert Status und
Debugtext unter `debug-logs/`; er nimmt keine Sprache auf. Das Abmelden des
Senders bei Deep Sleep ist normal. Logs vor öffentlichem Teilen auf persönliche
Informationen prüfen. USB-Anschluss und Logging können das Fehlerbild verändern.

## Projektstruktur

| Verzeichnis | Inhalt |
|---|---|
| `main/` | S3-Firmware, USB-Deskriptoren und gemeinsames Funkprotokoll |
| `sender/main/` | gemeinsame C3-/S3-Senderfirmware, Hardwareprofile, I²S und PTT |
| `tools/` | Windows-Konfigurator, HID-Werkzeug und Diagnose-Logger |
| `cmake/` | ESP-IDF-Komponentendefinition für den festgelegten TinyUSB-Stand |
| `docs/` | Aufbau, Buildanleitung, Protokoll und bekannte Einschränkungen |
| `3D-File/` | Solid Craft File zum Ausdrucken des Gehäuses | 

## Mitarbeit und Lizenz

Fehlerberichte und Verbesserungen sind willkommen: [CONTRIBUTING.md](CONTRIBUTING.md).
Die eigenen Projektquellen stehen unter der [MIT-Lizenz](LICENSE). Nutzung,
Änderung und Weitergabe sind auch kommerziell erlaubt, unter Beibehaltung der
Lizenz- und Copyright-Hinweise. Abhängigkeiten behalten ihre eigenen
Lizenzbedingungen: [THIRD_PARTY.md](THIRD_PARTY.md).

![Screenshot](3D-File/Screenshot%202026-12-13%20220803.png)
![realpicture](3D-File/realpicture.png)
