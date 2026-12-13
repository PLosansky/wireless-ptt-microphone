# Bauen und Flashen

## Voraussetzungen

- ESP-IDF **5.4.1**, einschließlich Toolchains für ESP32-S3 und ESP32-C3.
- Git und Python in der aktivierten ESP-IDF-Umgebung.
- Für den Windows-Konfigurator: Windows und der .NET-Framework-C#-Compiler.

Die bisherige lokale Entwicklung nutzte eine als `v5.4.1-dirty` gemeldete
ESP-IDF-Installation. Eine unabhängige Prüfung gegen eine unveränderte Installation
steht noch aus. Die folgenden Befehle enthalten keine persönlichen Installationspfade.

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
