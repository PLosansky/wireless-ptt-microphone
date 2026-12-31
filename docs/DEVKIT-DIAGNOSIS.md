# C3-Sender und N16R8-Empfänger: durchgeführte Diagnose

Getestet wurden ein bestehender DFRobot-Beetle-C3-Sender, ein großer
S3-N16R8-Empfänger und ein zusätzlicher kleiner S3-Empfänger. Die kleinen und
großen Empfänger nutzen dieselbe Funk-/Audioquelle, mit RGB auf GPIO21 bzw. 48.
Der Projektinhaber bestätigte am großen Board eine RGB-Freigabebrücke; nach
deren Schließen funktionieren schwaches Blau und das Pairing-Blinkmuster.
Die separate OTG-Brücke wurde nicht verändert; ihre genaue Schaltung ist nicht
verifiziert. USB-Daten laufen über die native USB/OTG-Buchse.

## Beobachtungen

- Anfangs kamen am großen Board PTT-Kontrollpakete, aber kein nutzbares Audio
  an. Ein interner Empfänger-Testton war in Windows messbar: USB Audio war
  grundsätzlich funktionsfähig. C3-Mikrofonsamples waren ebenfalls nicht leer.
- Der C3 erhielt kaum Antworten; die neuen Funkzähler zeigten viele
  fehlgeschlagene Sendecallbacks am Empfänger. Ein Abstand von 0,5–1 m löste
  dies im Vergleichstest nicht.
- Nach Update und frischem Pairing des Mini-Empfängers: **591 Audiopakete in
  drei Sekunden**, USB-Testton vorhanden, **32 erfolgreiche, 0 fehlgeschlagene**
  Empfänger-Sendecallbacks. Die C3-/Empfänger-Kompatibilität ist damit auch
  praktisch geprüft.
- Nach anschließender vollständig frischer Kopplung mit dem großen Board kam
  ebenfalls Audio an. Im ersten Sprechtest startete der C3 jedoch mehrfach mit
  `TX callback timeout; rebooting` neu.
- Die Callback-Grenze wurde von 100 auf 1000 ms erhöht. Späte Fertigmeldungen
  bis 109 ms wurden ohne Neustart verarbeitet. Ein Paket bleibt bis zu seiner
  Fertigmeldung ausstehend; der Empfänger-Failsafe bleibt unabhängig davon.
- Mit Kabel und PC-Port des erfolgreichen Mini-Vergleichs: **538 Audiopakete
  in drei Sekunden**, USB-Testton vorhanden, **30 erfolgreiche, 0 fehlgeschlagene**
  Empfänger-Sendecallbacks. Da dabei auch der große Empfänger neu gestartet
  wurde, sind Kabel/Port, Versorgung und Neustarteffekt nicht getrennt bewiesen.
- Abschließend wurde der C3 gezielt schlafen gelegt und vom Projektinhaber
  mit PTT aufgeweckt. Im Sprechtest kamen **1080 weitere Audiopakete** und ein
  nichtleeres Mikrofonsignal in Windows an (Spitzenwert ca. 0,234 des
  Vollpegels). Im abschließenden Lauf kein weiterer Callback-Neustart.

## Verbleibende Grenzen

Beim letzten Sprechtest stieg der Unterlaufzähler von 40 auf 89. Die Audio-
Übertragung ist damit funktional bestätigt, aber nicht als aussetzerfrei oder
qualitativ vollständig abgenommen einzustufen. Die genaue Ursache der zuvor
stark schwankenden Funkqualität ist nicht abschließend festgestellt. Ein Defekt
des großen Boards wurde weder nachgewiesen noch durch die Tests behauptet.

Es wurden Pegel und Zähler gemessen, keine Sprachdateien gespeichert. HID-
Einstellungen wurden bei Testtonmessungen vorübergehend deaktiviert und danach
identisch wiederhergestellt. Der Mini behielt F13; der C3 ist am Ende mit dem
großen Empfänger gekoppelt. Ein Wechsel zum Mini erfordert erneutes Pairing.

## Softwarestand und Prüfung

Das DevKit-Profil, die rein lesbaren Funkzähler und die Wiederkopplungs-
Korrektur sind in Commit `b423494` dokumentiert und bestanden den unabhängigen
[GitHub-Build mit vier Firmwarevarianten](https://github.com/PLosansky/wireless-ptt-microphone/actions/runs/50695390372).
Die anschließenden Senderdiagnosen, Peer-Wiederherstellung und Callback-Frist
wurden für C3 und S3 lokal gebaut. C3 wurde damit geflasht und praktisch geprüft;
der zusätzliche S3-Sender wurde in dieser Diagnoserunde nicht aktualisiert.

Die Hosttests umfassen insbesondere C3-/Dual-PTT-Audio bis zum PCM-Ausgang,
Sendezähler, Wiederkopplung, Timeout und HID-Freigabe. Firmwarepakete enthalten
keine Geräte-NVS. Komponentenupdates erhalten Pairing und Tasteneinstellungen;
Factory-Images sind ausschließlich für leere Boards bestimmt.
