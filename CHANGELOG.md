# Änderungen

## 1.1.3 (30.11.2026)

- Test-GUI: Die Reihen laufen wie ein Lebenszähler über; nach dem Höchstwert (Standard 65535, je Reihe einstellbar) kommt 0.
- Interop-Test: lib60870 jetzt auch als fremde Station, in `ctest` ohne weitere Einstellung gegen `testgegenstelle/` (ohne TLS). Die Stations-Beispiele sind dafür so geändert, dass sie nur auf 127.0.0.1 lauschen (`testgegenstelle/lib60870-nur-127.0.0.1.patch`); ein eigener lib60870-Build braucht diesen Patch, sonst bleiben die Stationsfälle übersprungen.

## 1.1.2 (30.11.2026)

- Test-GUI: Mit Zugangsschlüssel nennt die Startzeile die fertige Adresse zum Kopieren (`http://localhost:8080/?k=…`) und die Adressen für andere Rechner.
- Ein veralteter Schlüssel nach einem Neustart der GUI wird als solcher gemeldet.
- Reihen: Name, IOA und Takt folgen nach dem Neuladen der Seite der GUI; eine laufende Reihe lässt sich umbenennen; die Statuszeile nennt IOA und Takt.

## 1.1.1 (30.11.2026)

- Test-GUI: zwei unabhängige Reihen im Prüfstand, je mit eigenem Namen, eigener IOA und eigenem Takt (z. B. die Lebenszähler zweier Anlagen).
- Seitentest auch mit Zugangsschlüssel, wie unter WSL mit `0.0.0.0`.

## 1.1.0 (30.11.2026)

Robuster gegen fehlerhafte oder feindliche Gegenstellen; die API ist nur ergänzt, Programme für 1.0 laufen weiter.

- Station: Speicher und Rechenzeit bleiben begrenzt, auch wenn die Gegenstelle mit Anfragen flutet, keine Quittungen schickt oder sehr viele Verbindungen öffnet (höchstens 16, einstellbar mit `iec104_server_set_max_connections()`).
- Befehl mit mehreren Objekten wird abgelehnt statt nur teilweise ausgeführt; eine zweite Generalabfrage während der ersten ebenso (`docs/05`, E13–E16).
- Ein Datenpunkt mit ungültigem Wert wird beim Anlegen abgelehnt und verdrängt keine anderen aus der Generalabfrage.
- `iec104_server_send()` sendet alles oder nichts; Zeiten und Gleitkommawerte werden auf gültige Bereiche geprüft (`iec104_time_check()`).
- Telegramm-Schwall trennt die Verbindung nicht mehr; volle Puffer haben einen eigenen Schließgrund.
- TLS: Die Leitstelle prüft den Namen der Station jetzt standardmäßig; Fingerabdrücke werden immer geprüft, auch nach einer Renegotiation.
- Test-GUI: Teststation mit TLS, Zugangsschlüssel, sobald die GUI nicht nur auf 127.0.0.1 lauscht.
- Neue Anleitung `docs/13_TLS_ausprobieren.md`.
- Prüfsummen (`SHA256SUMS`) im Binärpaket und in `testgegenstelle/`; Library mit Härtungs-Optionen gebaut.

Anders als in 1.0, bitte beim Umstieg beachten:

- TLS-Leitstelle ohne `peer_name` und ohne `peer_fingerprint`: Das Zertifikat der Station muss die angewählte Adresse bzw. den Namen enthalten; `peer_name = "*"` schaltet das ab.
- Höchstens 16 Verbindungen je Station, weitere werden sofort geschlossen.
- Mit `max_command_delay_ms` werden auch Befehle verworfen, deren Zeitmarke zu weit in der Zukunft liegt; die Leitstelle muss UTC senden.
- Lauschen ohne Adresse nimmt IPv4 und IPv6 an; IPv4-Gegenstellen erscheinen im Log als `[::ffff:a.b.c.d]`.
- Konfigurationsdatei: `#` und `;` beginnen einen Kommentar nur am Zeilenanfang oder nach Leerraum.
- C++: Alle Funktionen der C-API sind jetzt `noexcept`. Eigene C++-Deklarationen dieser Funktionen (z. B. Attrappen für Tests) brauchen das ebenfalls; fertig gebaute Programme laufen unverändert.

## 1.0.3 (30.11.2026)

- `testumgebung.sh` im Hauptordner startet die Test-GUI mit dem neuesten Paket und der Testgegenstelle.

## 1.0.2 (27.11.2026)

- Teststation: Datenpunkte bekommen auf Wunsch einen Text; er erscheint in der Tabelle der Station und in der Werteliste des Prüfstands.

## 1.0.1 (27.11.2026)

- Bild und Schritt-für-Schritt-Anleitung „Zwei Wege“ in README und `docs/07_Julia.md`.
- Test-GUI: Meldungen der ersten Station heißen „Station A“, sobald Station B läuft.
- Teststation: die IOA eines neuen Datenpunkts wird vorgeschlagen (nächste freie), eigene Eingabe gilt.
- lib60870 v2.4.1 liegt gebaut unter `testgegenstelle/` (fremde Leitstelle für die Test-GUI, GPLv3, mit Quellen); `gui.sh` findet sie ohne Angabe.

## 1.0.0 (27.11.2026)

- Wegeredundanz: Eine Leitstelle hält bis zu vier Wege zu Stationen mit demselben Prozess. Fällt der führende Weg aus, übernimmt ein anderer ohne Verlust von Meldungen (`iec104_client_connect_paths()`, `docs/06_Anleitung.md`).
- Test-GUI: zweiter Weg im Prüfstand, Station B, Wege von Hand oder zufällig stören, Reihenprüfung.
- Die Library heißt jetzt `libiec104.so.1`; neue Felder in `iec104_config`.

## 0.9.3 (26.11.2026)

- Anleitung `docs/11_Test_gegen_Station.md`: eine Station mit dem Prüfstand testen.
- Anleitung `docs/12_Manueller_Test_GUI.md`: alle Teile der GUI Schritt für Schritt ausprobieren.
- Rückmeldung eines Befehls zählt nur, was die Station von sich aus meldet.
- Mithören meldet, wenn die Mitschnittdatei fehlt oder nicht wächst.
- `tools/wsl_ausprobieren.sh` läuft auch, wenn das Terminal noch im alten Ordner steht.
- Selbsttest-Protokoll zeigt während des Laufs einen Zwischenstand.

## 0.9.2 (26.11.2026)

- Test-GUI: neuer Reiter „Mithören“ – IEC-104-Verkehr aus einem Mitschnitt (tcpdump, Wireshark) lesen, auch live.
- Glossar `docs/10_Glossar.md`, Bilder der GUI im README.
- „Senden“ beim Befehl funktioniert wieder in aktuellen Browsern.
- Kleinere Verbesserungen an Prüfstand und Teststation.

## 0.9.1 (26.11.2026)

- Test-GUI: Anzeige von Prozessabbild, Werteliste und Befehlen korrigiert.
- Befehlstyp muss gewählt werden, alle Befehlstypen 45–64 wählbar.

## 0.9.0 (26.11.2026)

- Test-GUI mit Prüfstand: Leitstelle gegen eine Station, Werteliste, Prozessabbild mit Zählern je Ursache, Befehle mit Laufzeiten.
- Telegramme mit Filtern, Kopieren und Speichern.
- API: `iec104_decode_asdu()` und `iec104_type_name()`.

## 0.8.0 (26.11.2026)

- Test-GUI: Selbsttest mit kommentiertem Protokoll, jeder Rahmen im Klartext erklärt.

## 0.7.0 (26.11.2026)

- Test-GUI: lib60870 als fremde Leitstelle gegen die eigene Station; Zugriff nur noch von der eigenen Seite.

## 0.6.2 (25.11.2026)

- Beispielskript wartet zuverlässig auf die Julia-Station.

## 0.6.1 (25.11.2026)

- Kleinere Korrekturen an Binärpaket und Skripten für WSL.

## 0.6.0 (25.11.2026)

- Interoperabilitätsliste (`iec104_interop_list`, `docs/09_Interoperabilitaetsliste.md`).
- API-Doku mit Doxygen, Lesebefehl `iec104_client_read()`.
- Binärpaket mit Prüf- und Startskripten, `tools/wsl_ausprobieren.sh`.

## 0.5.0 (25.11.2026)

- Interop-Tests gegen lib60870, mit und ohne TLS (`docs/08_Interop.md`).
- Erste Test-GUI im Browser.

## 0.4.0 (25.11.2026)

- Redundanzgruppen mit Ereignispuffer.
- Anbindung für Julia (`docs/07_Julia.md`).

## 0.3.0 (25.11.2026)

- TLS nach IEC 62351-3 mit OpenSSL 3.

## 0.2.0 (25.11.2026)

- Log, Statistik, Konfigurationsdatei; Einbindung per `find_package(iec104)`.

## 0.1.0 (25.11.2026)

- Erste Version: Codec, Verbindungssteuerung, TCP, C-API, Abläufe der Station, Selbsttest-Programme.
