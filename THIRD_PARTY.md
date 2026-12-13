# Abhängigkeiten

- **ESP-IDF 5.4.1**, Espressif Systems. SDK wird separat installiert; dessen
  Lizenzdateien und die Lizenzbedingungen seiner Komponenten gelten weiterhin.
- **TinyUSB**, Commit `86ad6e56c1700e85f1c5678607a762cfe3aa2f47`,
  https://github.com/hathach/tinyusb . Der Checkout wird beim Setup beschafft,
  nicht als eigene Arbeit ausgegeben. LICENSE und komponentenspezifische Hinweise
  im Checkout erhalten; das gilt auch für die verwendete `led_strip`-Komponente.
- Python-Diagnose: **hidapi** und **pyserial**, separat installiert.
- Windows-Konfigurator: Windows-Systembibliotheken und .NET Framework.

Eine Lizenz für die eigenen Projektquellen ersetzt keine Drittanbieter-Lizenzen.
Bei späteren Binär-Releases die mitgelieferten Komponenten und erforderlichen
Lizenzhinweise gesondert erfassen. Händlerbilder und heruntergeladene Produktseiten
sind nicht Teil dieses Repositorys.

## Externes Gehäusezubehör (nicht enthalten)

Die lokale Gehäusekonstruktion verwendet die
[INMP441 Mic Panel Mount von Jon.Planting](https://makerworld.com/de/models/2258406-inmp441-mic-panel-mount).
MakerWorld zeigt hierfür eine Standard-Digitaldateilizenz an (geprüft am
13.12.2026), die unter anderem Weiterverbreitung, Hosting und Weitergabe
abgeleiteter Werke untersagt. Das Modell und die CAD-Datei mit seiner eingebetteten
Geometrie werden deshalb nicht mitgeliefert. Die MIT-Lizenz dieses Projekts gilt
nicht für dieses externe Modell. Der Link dient ausschließlich als Quellenangabe;
für dessen Nutzung gelten die Bedingungen des Urhebers.
