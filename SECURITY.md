# Sicherheitsmodell des Prototyps

Der Betriebsverkehr nutzt verschlüsselten ESP-NOW-Unicast mit einem zufällig
erzeugten LMK pro Kopplung. Zusätzlich werden Protokollnachrichten mit einem auf
16 Byte gekürzten HMAC-SHA256 authentifiziert. Der gemeinsame PMK im Quellcode
ist eine öffentliche Protokollkonstante und kein individuelles Geheimnis.

**Der LMK wird im OFFER während der Kopplung unverschlüsselt übertragen.**
Ein Angreifer in Funkreichweite, der den Kopplungsvorgang mitschneidet, kann den
Schlüssel erhalten. Eine gegen aktives oder passives Mithören abgesicherte
Erstkopplung ist nicht implementiert. Physische Tasten/Kopplungsfenster ersetzen
keinen authentifizierten Schlüsselaustausch.

Weitere Grenzen: keine externe Sicherheitsprüfung, keine Zusicherung vollständigen
Replay-Schutzes, kein hier eingerichtetes Secure Boot oder Flash Encryption.
Gespeicherte Kopplungsschlüssel liegen in NVS. Debuglogs und Flash-Backups nicht
ungeprüft veröffentlichen. USB-HID-Konfiguration benötigt keine Anmeldung und
setzt lokalen Zugriff auf das Gerät voraus.

Dieses Projekt ist nicht für Anwendungen vorgesehen, die nachgewiesene
Vertraulichkeit oder eine sicherheitskritische PTT-Funktion benötigen.
Bei Fehlerberichten keine Kopplungsschlüssel, privaten Aufnahmen oder vollständigen
Flash-Abbilder in öffentliche Issues aufnehmen.
