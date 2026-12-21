# Bekannte Einschränkungen

## Neues ESP32-S3-/Dual-PTT-Profil

Siehe [Kompatibilitätsmatrix](DUAL-PTT.md) und [offene Hardwaretests](TESTING.md).
S3-Betrieb benötigt den aktualisierten Empfänger. Die konkrete Super-Mini-
Boardrevision, die WS2812-Ausführung und die Ladeschaltung müssen vor Ort geprüft
werden. Ein erfolgreicher Build belegt keine Wake-up-Latenz oder Stromaufnahme.
Der Tastenvorrang kann die Reihenfolge zweier bereits beim Wakeup gehaltener
Tasten nicht rekonstruieren; in diesem Fall gewinnt PTT1.

## Sender startet bei ausbleibendem Sendecallback neu

Die bisherige 100-ms-Grenze in `sender/main/sender.c` führte im Sprechtest zu
mehreren Neustarts. Der Sender wartet jetzt bis zu **1000 ms** auf denselben
ausstehenden Sendevorgang. Ein tatsächlich gemessener Callback nach 109 ms
wurde damit ohne Neustart verarbeitet. Es wird weiterhin nur ein Paket zurzeit
gesendet, sodass ein verspäteter Callback nicht dem nächsten Paket zugeordnet
wird. Der unabhängige 400-ms-Empfänger-Failsafe zur HID-Freigabe bleibt erhalten.

Falls auch nach einer Sekunde kein Callback ankommt, bleibt der kontrollierte
Neustart mit `TX callback timeout; rebooting` als Rückfall bestehen. Die Ursache
verzögerter/fehlender Callbacks ist damit nicht abschließend behoben; lange
Wartezeiten können Audio unterbrechen. `TX_TIMING` zeigt Anzahl und Maximum
von Callbacks über 100 ms an. Nicht mit PTT-ACK oder Sleep-Wakeup verwechseln.

## Audio-Pufferung und Störgeräusche

Pufferunterläufe und zeitweilige Audioaussetzer sind beobachtet. Der Empfänger
gleicht Taktdrift bisher nur grob durch Wiederholen/Verwerfen einzelner Samples
aus; eine hochwertige Resampling-Lösung fehlt. Der Sampleverlustzähler ist kein
vollständiger Nachweis für verlustfreie Übertragung. Störungen an Versorgung,
Verdrahtung oder Mikrofon können unabhängig davon auftreten.

## Kopplung

Nur ein Partner je Gerät. Beide 30-s-Kopplungsfenster müssen sich überschneiden.
Das Ersetzen alter Kopplungen und abgebrochene Handshakes sind noch nicht umfassend
getestet. Neue Hardware/weitere Firmwarestände können zusätzliche Abweichungen haben.
Schlüsselaustausch siehe [SECURITY.md](../SECURITY.md).

## USB und Konfiguration

Der experimentelle HID-Befehl zum ROM-Bootloader kann bei wiederholter Verwendung
die USB-Verbindung blockieren. Physisches Abziehen/Wiederanstecken beziehungsweise
BOOT+RESET verwenden. Die normale Konfigurationsoberfläche benötigt diesen Befehl nicht.

VID/PID `CAFE:4019` sind Prototypwerte aus dem TinyUSB-Umfeld, keine eigene
Produkt-ID-Zuteilung. Nicht unverändert als reguläre Produktidentität vermarkten.
Die native Windows-Anwendung wurde nicht auf jedem Windows-PC geprüft.

## Einschaltverhalten und Strom

Beim ersten Mikrofonstart sind 270 ms, bei einem späteren Start aus Standby 20 ms
Anlaufreserve vorgesehen. Hinzu kommen Aufwachen und Funkabstimmung. Ein-/Ausschalt-
impulse sind beobachtet; Timing und Einschwingverhalten benötigen weitere Prüfung.
Das dauerhaft versorgte Mikrofon erhöht den Ruhestrom.
