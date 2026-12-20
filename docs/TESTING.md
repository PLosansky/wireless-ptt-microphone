# Prüfungen und manuelle Hardwaretests

## Automatisiert

`python tools/run-tests.py` benötigt einen Host-C-Compiler (`cc` oder `cl` in
einer Visual-Studio-Developer-Shell). Die Tests kompilieren die echte
Tasterlogik und `main/receiver.c`. Die SDK-, Transport- und NVS-Schnittstellen
werden im Hosttest ersetzt; dies prüft Zustandslogik, keine realen Funk-, USB-,
Timing- oder kryptografischen Implementierungseigenschaften.

Geprüft werden unabhängige Entprellung, PTT2 zuerst, beide gleichzeitig,
Loslassen des Gewinners bei gehaltener zweiter Taste, Rücksetzen nach beiden
Loslassereignissen, alle Flagkombinationen, Legacy-Sitzungen, Dual-Sitzungen,
Timeout, USB-Reset, Pairing, Bootloader, Wiederaufnahme nach Empfängerneustart,
getrennte NVS-Einstellungen, Migration, ungültige/beschäftigte Schreibzugriffe.
Fünf Python-Tests prüfen die alten/neuen HID-Berichte, Audio-only,
Fehlerbehandlung und unabhängiges Schreiben von PTT2.

```powershell
./tools/build-configurator.ps1
./tools/test-configurator.ps1
# Optional am angeschlossenen Empfänger, mit identischem Rückschreiben:
./tools/test-configurator.ps1 -Hardware
```

Der C#-Test prüft Ctrl+Q, F13/F14, Audio-only, beide Report-IDs und ungültige
Kombinationen. Hardwaremodus prüft zusätzlich Rücklesen/Schreiben und den Erhalt
von PTT1 beim Schreiben von PTT2. Keine Tastenkonfiguration während PTT ändern.
GitHub Actions baut alle vier Firmwarevarianten und die Windows-EXE und führt die
Hosttests aus. Ein CI-Lauf ersetzt keine physische Prüfung.

## Manuell an den verdrahteten Geräten

Diese Fälle benötigen Bedienung der Taster, Beobachtung bzw. Messgeräte.
Sie sind ohne dokumentierten Durchlauf **offen**, auch bei erfolgreichem Build.
Für jeden Durchlauf Boardrevision, Firmwarecommit, Versorgung, Ergebnis und
Abweichungen notieren. Bei HID-Tests eine geeignete Testanwendung verwenden.

| Fall | Vorgehen und erwartetes Ergebnis |
|---|---|
| PTT1-Wakeup | schlafen lassen, nur GPIO4-Taster drücken: startet Audio und Kürzel 1 |
| PTT2-Wakeup | schlafen lassen, nur GPIO5-Taster drücken: startet Audio und Kürzel 2 |
| Ohne externe Pull-ups | GPIO4/5 offen lassen: nach einmaligem Einschlafen kein selbständiges Aufwachen; anschließend jeden Taster direkt gegen GND testen |
| Beide beim Wakeup | beide halten: einmalige Sitzung, PTT1 gewinnt, kein Reset |
| PTT1 dann PTT2 | PTT1 halten, PTT2 drücken: Kürzel 1 bleibt allein aktiv |
| PTT2 dann PTT1 | umgekehrt: Kürzel 2 bleibt allein aktiv |
| Gewinner loslassen | zweite Taste weiter halten: Audio und erste Funktion bleiben aktiv |
| Andere loslassen | Gewinner weiter halten: keine Unterbrechung |
| Beide loslassen | Audio endet, alle HID-Tasten frei, nach STOP/Sleep-Timeout schläft Sender |
| Schneller Wechsel | wiederholtes abwechselndes Drücken mit vollständigem Loslassen: richtiges Kürzel, keine klemmenden Tasten |
| Kontaktprellen | sehr kurze Flanken unter 15 ms lösen keine zweite Sitzung aus |
| BOOT-Pairing | normal starten, erst danach BOOT 3 s halten; beide blinken blau und koppeln |
| BOOT bei RESET | ROM-Download statt Pairing; RESET ohne BOOT stellt Normalbetrieb her |
| Funkverlust | aktive PTT, Empfängerreichweite verlassen: spätestens nach 400 ms Funkstille HID frei, rot |
| Sender stromlos | während PTT: Empfänger gibt nach Timeout sämtliche Tasten frei |
| Empfängerneustart | während gehaltener PTT: zunächst USB-Abmeldung/Freigabe, nach Start Wiederaufnahme über Heartbeat |
| Wiederverbindung | Funk wiederherstellen, PTT lösen und erneut drücken: Audio/Kürzel normal |
| Audio-only | jede Funktion einzeln deaktivieren: Audio bleibt, kein HID-Ereignis |
| USB-Ab-/Anmelden | keine dauerhaft gedrückten Tasten, aktuelle Sitzung höchstens durch neue Heartbeats wieder aktiv |
| Update | vor/nach normalem Komponentenflash Partner und beide Kürzel vergleichen; erneutes Pairing unnötig |
| C3 alt → RX neu | Original-C3 koppeln/verwenden: Audio, Kürzel1, GPIO0-Wakeup und LED wie bisher |
| C3 neu → RX alt | C3-Update mit altem Empfänger: bisherige Funktion bleibt |
| Configurator alt/neu | alten Bericht4 und neuen Bericht5 getrennt lesen/schreiben, alte Presets erhalten |
| RGB | alle Farben/Muster inklusive echter LED-Ausgabe aus vor Sleep prüfen |
| LED optional | Build mit LED_PIN=-1 auf passendem Board: alle anderen Funktionen identisch |
| Ruhestrom | Akkuversorgung ohne USB messen, Mikrofon-/Board-Ruhestrom erfassen |
| Latenz/Audio | erste und spätere PTT, Sprache, Pegel, Lücken und Startimpulse messen |

Nach Tests den vorherigen Partner und die vorherigen HID-Einstellungen
wiederherstellen, falls sie absichtlich verändert wurden. Geräte-Flashbackups
bleiben privat und werden nicht als Firmware veröffentlicht.
