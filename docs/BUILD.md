# Bauen und Flashen

## Voraussetzungen

- ESP-IDF **5.4.1**, einschließlich Toolchains für ESP32-S3 und ESP32-C3.
- Git und Python in der aktivierten ESP-IDF-Umgebung.
- Für den Windows-Konfigurator: Windows und der .NET-Framework-C#-Compiler.

Die lokale Entwicklung nutzt eine als `v5.4.1-dirty` gemeldete
ESP-IDF-Installation. Alle drei Targets wurden zusätzlich am 20.12.2026 in
GitHub Actions mit dem sauberen Image `espressif/idf:v5.4.1` erfolgreich gebaut;
siehe [Validierungsbericht](VALIDATION-2026-12-20.md). Die folgenden Befehle
enthalten keine persönlichen Installationspfade.

## TinyUSB vorbereiten

Im Repository-Stamm ausführen:

```powershell
python tools/prepare_dependencies.py
```

Das Skript klont TinyUSB in `components/tinyusb`, verwendet exakt Commit
`86ad6e56c1700e85f1c5678607a762cfe3aa2f47` und ergänzt unsere ESP-IDF-Komponentendatei.
Die ebenfalls verwendete `led_strip`-Komponente stammt aus demselben Checkout.
Internet wird nur beim erstmaligen Klonen benötigt. Vorhandene abweichende Checkouts
werden nicht überschrieben.

## Empfänger

### Alle Varianten mit getrennten Build-Verzeichnissen

Nach `python tools/prepare_dependencies.py` in einer aktivierten IDF-5.4.1-Shell:

```powershell
python tools/build-firmware.py all
```

Alternativ jeweils `sender-esp32c3`, `sender-esp32s3`, `receiver-esp32s3` oder
`receiver-esp32s3-devkit` (N16R8-Development-Board, RGB GPIO48)
als Argument. Getrennte sdkconfig-/Build-Verzeichnisse verhindern, dass ein
Targetwechsel das andere überschreibt. `FP_BUILD_ROOT` kann unter Windows auf
einen kurzen absoluten Pfad gesetzt werden, falls die Pfadlängengrenze greift.
Die Senderdefaults enthalten keinen festen Targetnamen; direkter Senderbuild
weiterhin mit `idf.py set-target esp32c3` bzw. `idf.py set-target esp32s3`.

Die Pakete entstehen unter `dist/<target>/`: Anwendungsbinary, Bootloader,
Partitionstabelle, `flash_args`, `flasher_args.json`, SHA256-Prüfsummen sowie
`factory.bin`. Das sind saubere Build-Ausgaben ohne kopierte Geräte-NVS.
Die Partitionierung bleibt die bisherige 4-MB-Single-App-Large-Partitionierung.

### Update mit Erhalt der Einstellungen

Im passenden `dist/<target>`-Ordner, mit dem tatsächlich erkannten Port:

```powershell
python -m esptool --port COM4 '@flash_args'
```

Die einzelnen Komponenten lassen die NVS-Lücke unverändert. **Kein
`erase_flash` verwenden. `factory.bin` nur auf leeren Boards einsetzen:** Das
zusammengeführte Image füllt auch die Lücken mit 0xFF und löscht beim Schreiben
bestehende Kopplungen und HID-Einstellungen. Firmwaretyp vor jedem Flash prüfen.

Der USB-Audio/HID-Empfänger hat normalerweise keinen COM-Port. BOOT+RESET
bringt ihn in den ROM-Download-Modus; danach den neu erkannten Port verwenden.
Der bisherige HID-Diagnosebefehl 5 kann ebenfalls den Download-Modus aktivieren,
ist aber experimentell. Bei USB-Hängern physisch BOOT+RESET verwenden.
Falls ein native-USB-Board nach dem Flash im ROM bleibt, RESET ohne BOOT drücken
oder mit esptool `--after watchdog_reset chip_id` neu starten.

### Bisheriger direkter Empfängerbuild

In einer aktivierten ESP-IDF-Shell, im Repository-Stamm:

```powershell
idf.py set-target esp32s3
idf.py build
idf.py -p COM4 flash
```

## Sender

```powershell
cd sender
idf.py set-target esp32c3
idf.py build
idf.py -p COM8 flash
```

COM4/COM8 sind Beispiele, keine festen Gerätekennungen. Unter anderen Systemen
den jeweiligen seriellen Gerätenamen verwenden. Für den Download-Modus BOOT
halten, RESET kurz drücken, BOOT loslassen. Falls das Board nach dem Flashen
im Download-Modus bleibt: RESET ohne BOOT. Nicht unnötig den Flash löschen:
Kopplung und Einstellungen liegen in NVS.

Firmwaredateien entstehen in den jeweiligen `build`-Ordnern. Vollständige
Flash-Abbilder können Kopplungsschlüssel enthalten und gehören nicht in Releases.

## Windows-Konfigurator

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-configurator.ps1
```

Ergebnis: `FunkPTT-Konfiguration.exe`. Die Einzeldatei nutzt Windows HID/SetupAPI
und .NET Framework, keine Python-Laufzeit. Der Build ist AnyCPU; getestet wurde
bisher auf dem Entwicklungs-PC unter Windows, nicht auf allen Architekturen.

## Optionale Python-Werkzeuge

```powershell
python -m venv .venv
.venv\Scripts\python -m pip install -r requirements-tools.txt
.venv\Scripts\python tools/configure_device.py status
.venv\Scripts\python tools/collect_debug.py --port COM8
```

Die Werkzeuge sind für Diagnose und Entwicklung gedacht. Für normale Konfiguration
genügt die EXE. Keine parallelen Programme auf demselben seriellen Sender-Port öffnen.
