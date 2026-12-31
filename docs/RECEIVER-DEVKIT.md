# Empfänger: ESP32-S3 Mini / DevKit N16R8 (GPIO48)

Der Projektinhaber hat `receiver-esp32s3-devkit` erfolgreich auf dem S3 Mini mit RGB-LED an GPIO48 ausprobiert. Beide Boards verwenden dasselbe Firmwareprofil; die folgenden Angaben zu zwei USB-Buchsen und 16 MB Flash beziehen sich auf das große DevKit.

Für die vom Projektinhaber gezeigte Boardausführung gilt laut ihrer Belegung:
RGB/WS2812 auf GPIO48, BOOT auf GPIO0, integrierte Leiterplattenantenne am
Modulende. Das Profil heißt `receiver-esp32s3-devkit`. Das bisherige Profil
`receiver-esp32s3` bleibt für den S3-Zero mit RGB auf GPIO21 erhalten.

```powershell
python tools/build-firmware.py receiver-esp32s3-devkit
```

Falls die konkrete Revision einen anderen LED-Pin verwendet, kann er gezielt
überschrieben werden, etwa mit `--receiver-led-gpio 38`. Der Standard dieses
Profils bleibt GPIO48. Bei Boards mit einer RGB-Freigabebrücke muss diese laut
Boardbeschreibung geschlossen sein; Änderungen an der Brücke stromlos vornehmen.

USB muss für den Betrieb an der **nativen USB/OTG-Buchse** angeschlossen sein
(Nr. 7 im bereitgestellten Boardbild). Die zweite Buchse mit CH343P ist eine
USB-UART-Brücke; darüber erscheint kein FunkPTT-USB-Audio/HID-Gerät.
BOOT/RESET dienen wie bisher zum ROM-Download-Modus. Pairing erfolgt durch
BOOT-Halten nach normalem Start, nicht durch BOOT beim Einschalten.

Das N16R8-Board wurde als 16 MB Flash und 8 MB PSRAM erkannt. Die Firmware
nutzt weiterhin die bisherige 4-MB-Partitionierung und benötigt kein PSRAM.
Kopplung und HID-Einstellungen liegen unverändert in NVS und werden bei
Komponentenupdates erhalten. Eine externe Antenne ist für die gezeigte
Ausführung mit integrierter Leiterplattenantenne nicht erforderlich.

Andere Revisionen können einen anderen LED-Pin verwenden. Für direkte
IDF-Builds ist `FP_RECEIVER_LED_GPIO` ein CMake-Parameter; Standard bleibt 21.

## Audio-/Funkdiagnose

```powershell
python tools/radio_status.py --watch-seconds 10
```

Der zusätzliche **nur lesbare** HID-Bericht 6 enthält acht little-endian
32-Bit-Werte: Sendeversuche, sofortige API-Sendefehler, letzter API-Fehlercode,
erfolgreiche Sendecallbacks, fehlgeschlagene Sendecallbacks, authentifiziert
empfangene Audiopakete, akzeptierte Audiopakete und letzter Audioheader
(`version | flags<<8 | samples<<16`). Die Zähler gelten seit dem Start.
Es werden keine Schlüssel und keine Audiodaten ausgegeben.

Die Senderkonsole gibt zusätzlich `RADIO`-Empfangszähler aus: empfangene
Callbacks, Queue-Verluste, Größen-/Header-/Partner-/Authentifizierungsabweichungen
und die letzten Headerfelder. `TX_TIMING` nennt langsame Sendecallbacks und die
längste Wartezeit. Damit lassen sich ausbleibende Rücksendungen von durch die
Anwendung verworfenen Antworten unterscheiden. Pairing-Start und -Timeout
stellen den gespeicherten SDK-Peer wieder her, falls ihn ein Retry entfernt hat.

## Wiederholtes Pairing

Bei einem HELLO im geöffneten Pairingfenster erhält auch ein bereits bekannter
Sender wieder ein OFFER. Nach seinem Retry entfernt der C3 seinen alten
Funkpartner und kann die bisherige verschlüsselte PAIRED-Kurzantwort nicht mehr
empfangen. Die reguläre OFFER/CONFIRM-Folge behebt diese Sackgasse, ohne das
Paketformat zu ändern. Bei Abbruch wird der bisher gespeicherte Funkpartner
wiederhergestellt. Neue Schlüssel werden erst nach CONFIRM im Empfänger gespeichert.

PTT ohne Audio und ohne Sender-ACK kann so vom eigentlichen USB-Audioweg
unterschieden werden. Ein erfolgreicher interner USB-Testton beweist noch keine
funktionierende Funkstrecke. Die Hosttests prüfen C3-/Dual-PTT-PCM bis zum
Audio-Ausgang; reale Funk- und Mikrofontests bleiben zusätzlich erforderlich.
