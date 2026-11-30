# TASK-013: Befunde des externen Reviews (Robustheit, Protokoll, Wartbarkeit)

Status: erledigt 30.11.2026 (Lieferung 1.1.0) · Quellen: `intern/06_Review_2026-11-30.md` (gegen 0.2.0), `intern/07_Review_1.0.3.md` (gegen 1.0.3) · Module: `src/session`, `src/apci`, `src/transport`, `src/api`, `include`, `fuzz`, Build · Zielversion 1.1.0 (nur Ergänzungen der API, SONAME bleibt `.so.1`)

## 1. Ziel

Die bestätigten Befunde des Reviews beheben, jeweils mit Test, der den Fehler vorher zeigt. Eine Station (Server) soll einem fehlerhaften oder feindlichen Gegenüber standhalten, ohne Speicher oder CPU unbegrenzt zu verbrauchen. Die Leitstelle (Client) darf eine Verbindung nicht wegen eines Telegramm-Schwalls verlieren.

## 2. Bewertung gegen 1.0.3

| # | Befund | Stand 1.0.3 | Fundstelle |
| --- | --- | --- | --- |
| R1 | Antwort-Warteschlange ohne Grenze | trifft zu | `server_session.cpp` `push_job()`, `push_ready()`; Grenze nur in `enqueue()` |
| R2 | Speichermangel beendet den Prozess | trifft zu | `-fno-exceptions` + STL; `iec104_server_send()` legt `vector(count)` an |
| R3 | kein Verbindungslimit; Dauerschleife bei EMFILE | Limit und EMFILE offen; Adressfilter vorhanden (Redundanzgruppen) | `server.cpp` `accept_pending()` |
| R4 | Befehl mit mehreren Objekten: nur das erste ausgeführt, alle bestätigt | trifft zu | `server_session.cpp:180` `objects[0]` |
| R5 | ungültiger Punkt verschluckt gültige in der Generalabfrage | trifft zu | `values.cpp` (Folgenummer 0..31 ungeprüft), `pump_job()` überspringt den ersten Punkt |
| R6 | Schwall schließt Verbindung als „socket error“ | trifft zu, auch beim Client | `link.cpp` `read_input()`, `link_common.cpp` `OutputOverflow` → `SOCKET_ERROR` |
| R7 | `server_send()` teilweise gesendet, Wiederholung doppelt | trifft zu | `server.cpp` `iec104_server_send()` |
| R8 | `server_update()` ändert Abbild vor dem Kodieren | trifft zu | `server.cpp` `iec104_server_update()` |
| R9 | Zeiten und Float-Bereich ungeprüft | trifft zu | `values.cpp` `iec104_time_to_unix_ms()`, Typ 13 |
| R10 | Höchstverzögerung lässt Zukunft durch | trifft zu, als N6 markiert | `server_session.cpp` `is_late()` |
| R11 | STARTDT act in StopPending bestätigt ohne Zustandswechsel | trifft zu | `connection.cpp` StartDtAct |
| R12 | `poll()` aus Callback | trifft zu, kein Schutz | `server.cpp`, `client.cpp` |
| R13 | `client_connect()` blockiert auf DNS | teils (Wege lösen einmal auf) | `tcp.cpp` |
| R14 | kein TLS | erledigt seit 0.4 | – |
| W1 | Typnummern an fünf Stellen | trifft zu | `values.cpp`, `command_table.cpp`, `server_session.cpp`, `command_tracker.cpp`, `process_image.cpp` |
| W2 | `strtod` folgt der Locale | trifft zu | `config.cpp` |
| W3 | Session-Fuzzer ohne Zustand | trifft zu | `fuzz/fuzz_session.cpp` |
| W4 | keine Härtungs-Flags | trifft zu | `CMakeLists.txt` |
| W5 | `iec104_client_destroy` hinter dem Konfig-Abschnitt | trifft zu | `iec104.h` |
| W6 | `noexcept` auf allozierenden Funktionen | trifft zu | `poll_links`, `accept_pending`, `Connection::init` |

## 2b. Zweites Review (gegen 1.0.3): offene Punkte

| # | Befund | Plan |
| --- | --- | --- |
| C3 | `iec104_config_load()` vertraut `group_count`/`path_count` des Aufrufers | Zähler vor Gebrauch auf das Maximum begrenzen |
| M1 | Fingerabdruck mit falschem Format + `verify_peer = 0`: kein Pin | Format vor dem `verify_peer`-Zweig prüfen; Server: Fingerabdruck ohne Prüfung ablehnen |
| M2 | Client prüft den Namen der Station nur mit `peer_name` | Default: Host aus connect als Name (Adresse als IP); Warnung, wenn weder Name noch Pin |
| M5 | `delivered_` der Wegewahl unbegrenzt | Obergrenze (wie `replay_max_objects`), Zähler, Alterung schrittweise |
| H3b | Verbindung ohne STARTDT puffert Ereignisse | **bewusst nicht geändert**: E10 sagt zu, dass jede Verbindung ohne Gruppe puffert, solange sie gestoppt ist (Test `Redundancy.OwnGroupBuffersWhileStopped`). Die Kosten sind durch das Verbindungslimit (Default 16) begrenzt; das Review maß 5000 Verbindungen |
| M6 | Gruppe für jede Adresse ohne TLS | Warnung bei `add_group`, Doku |
| L6b | Hören ohne Adresse nur IPv4 | Dual-Stack (`::` mit IPV6_V6ONLY = 0), sonst IPv4 |
| L7 | Pin nach Renegotiation nicht erneut geprüft; Passwort im Speicher | Pin nach jedem Handshake; Passwort nach dem Laden löschen |
| L9 | Select je Verbindung | Doku |
| C2 | empfangene ungültige Zeiten ohne `invalid` | `invalid = 1` setzen, wenn ein Feld außerhalb liegt |
| C5 | 31. Februar | `iec104_time_check()` prüft den Kalender |
| C7 | `#`/`;` mitten im Wert | Kommentar nur am Zeilenanfang oder nach Leerraum |
| G1 | GUI-Reihenprüfung mit großen Werten | nur bei laufender Reihe, nur Nummern bis gesendet + Rand |
| G2 | GUI ohne Anmeldung auf 0.0.0.0 | Zugangsschlüssel in der URL, sobald nicht 127.0.0.1 |
| G3/G7 | keine Prüfsummen | `SHA256SUMS` im Binärpaket und in `testgegenstelle/` |
| G4 | pcapng-Zeitstempel | Bereich prüfen |
| G6 | Julia `server_listen` ohne Adresse lauscht überall | Default 127.0.0.1 |
| G9 | `make_test_certs.sh` ohne umask | `umask 077` |
| CI | keine CI-Datei | `.gitlab-ci.yml` (Tests, ASan, clang-tidy, Fuzz kurz) |

## 3. Festlegungen (Vorschlag, in `docs/05` als E13 ff.)

| Nr | Frage | Festlegung |
| --- | --- | --- |
| F1 | Befehls-ASDU mit mehr als einem Objekt oder SQ = 1 | negative Bestätigung (Spiegel mit P/N = 1, Ursache 7), `on_command` wird nicht gerufen (E13) |
| F2 | Ausgabepuffer der Zustandsmaschine voll | Leseschleife mit Budget und Leeren der Ausgabe je Runde; tritt es doch auf, eigener Grund `IEC104_CLOSE_OVERFLOW` (neuer Enum-Wert, ergänzend) |
| F3 | zweite Generalabfrage derselben Station, während die erste noch läuft | negative Bestätigung; je Verbindung und Station läuft höchstens eine (E14). Ebenso Zählerabfrage |
| F4 | Grenze der Antwort-Warteschlange | Anfragen, die nicht mehr passen, werden negativ beantwortet statt gepuffert; Antworten werden aus dem Abbild erzeugt, ohne Kopie je Anfrage, wo möglich |
| F5 | Verbindungslimit | neue Funktion `iec104_server_set_max_connections()` (Struktur `iec104_server_options` bleibt unverändert, ABI); Default 16; darüber wird angenommen und sofort geschlossen, mit Log |
| F6 | EMFILE/ENFILE beim Annehmen | Listener 1 s aus dem Poll nehmen, Warnung im Log |
| F7 | Speichermangel | Größen der Aufrufer prüfen (`count` ≤ Grenze, sonst `IEC104_ERR_OUT_OF_RANGE`), alle Puffer begrenzt; verbleibender Speichermangel beendet den Prozess wie bisher, im Header dokumentiert; `noexcept` nur, wo nichts alloziert |
| F8 | Zeitmarke in der Zukunft | liegt die Zeitmarke mehr als `max_command_delay` in der Zukunft, wird der Befehl verworfen wie ein zu alter (Uhren beider Seiten weichen ab; symmetrische Toleranz). N6 bleibt für die Normlage offen |

## 4. Umsetzung (Reihenfolge)

| Schritt | Inhalt | Test |
| --- | --- | --- |
| 1 | R4, R5, R6 | Befehl mit 2 Objekten negativ; GA mit ungültigem Punkt liefert alle gültigen; `add_point` lehnt Folgenummer > 31 ab; 3000 TESTFR in einem Schreibvorgang halten die Verbindung |
| 2 | R1, R3 (F3–F6) | 10 000 Generalabfragen ohne Quittung: Speicher bleibt begrenzt; 20 Verbindungen bei Limit 16; EMFILE simuliert (RLIMIT_NOFILE im Testprozess) ohne Dauerschleife |
| 3 | R2, W6 (F7) | `server_send()` mit `count` zu groß: Status statt Abbruch |
| 4 | R7–R13, W2, W4, W5 | je ein Test; Locale-Test mit `de_DE.UTF-8`, falls vorhanden |
| 5 | W3: Fuzzer mit Zustand über die C-API (Server, mehrere ASDUs, Quittungen) | 10 min ohne Befund; findet R1/R4/R5 auf dem alten Stand |
| 6 | W1: Typnummern aus der Typtabelle | bestehende Tests |
| 7 | Doku (docs/05 E13 ff., docs/06 Grenzen), CHANGELOG, Lieferung 1.1.0 | debug, asan, clang, Fuzz 10 min je Fuzzer |

## 5. Stand

| Schritt | Ergebnis |
| --- | --- |
| 1 (R4, R5, R6, R8) | erledigt 30.11.2026: E13 (negative Bestätigung bei mehreren Objekten/SQ); `add_point`/`update` prüfen Kodierbarkeit vor dem Abbild; Generalabfrage überspringt nur den fehlerhaften Punkt (Log); Gegendruck im Link (`input_room()`, kein POLLIN bei vollem Ausgabepuffer, Leeren je Block, 64 KiB je Runde bei TCP); neuer Schließgrund `IEC104_CLOSE_OVERFLOW`. Tests schlagen auf altem Code fehl |
| 2 (R1, R3) | erledigt 30.11.2026: E14 (eine General-/Zählerabfrage je Verbindung und Station, sonst negativ); Warteschlange hart begrenzt, Anfragen darüber verworfen, Warnung einmal je Überlast; `iec104_server_set_max_connections()` (Default 16, darüber annehmen und schließen); EMFILE/ENFILE: Annehmen 1 s ausgesetzt. Offen: Schlüssel in der Konfigurationsdatei (bräuchte Feld in `iec104_config`, ABI) |
| 3 (R2, W6) | erledigt 30.11.2026: `IEC104_MAX_SEND_OBJECTS` (65535) vor dem Anlegen geprüft; alle 65 C-Funktionen `IEC104_NOEXCEPT` (in C++ `noexcept`): Speichermangel endet definiert mit `std::terminate`, keine Ausnahme ohne Aufräumen in die Anwendung; Header, docs/02, docs/06 dokumentieren das; interne `noexcept` bleiben mit dieser Bedeutung |
| 4 (R7, R9–R13, W2, W4, W5) | erledigt 30.11.2026: `server_send` alles oder nichts (Platz vorher geprüft); `iec104_time_check()`, `time_to_unix_ms` 0 bei ungültigen Feldern; Float außerhalb des float-Bereichs abgelehnt; Zukunfts-Zeitmarke verworfen (E16); STARTDT in StopPending strikt Fehler, tolerant Abbruch des Stopps (E15); `*_poll()` aus Callback → `WRONG_STATE`; DNS-Verhalten dokumentiert; `from_chars` statt `strtod`; Härtung (stack-protector, FORTIFY, RELRO/NOW, GLIBCXX_ASSERTIONS in Debug); `client_destroy` verschoben |
| 5 (W3, zweites Review) | erledigt 30.11.2026: `fuzz/fuzz_station.cpp` (Sitzung mit Zustand: Anfragen bei vollem Fenster, Abbild-Änderungen, nicht kodierbare Punkte); fand Spiegel mit falscher Ursache (E13), behoben mit Test. Zweites Review: C2, C3, C5, C7, M1, M2, M5, M6, L6b, L7, G1, G2, G3/G7 (SHA256SUMS), G4, G6, G8, G9, G10, CI-Vorlage |
| 6 (W1) | erledigt 30.11.2026: `codec/type_ids.hpp` (Namen, `is_command_type`, `without_time_tag`, `is_bitstring_command`); alle Schichten darauf umgestellt; Tests `TypeIds.*` prüfen jeden Namen gegen die Typtabelle |
| 7 (Doku, Lieferung) | TLS-Station in der GUI, `docs/13_TLS_ausprobieren.md` mit Test `Julia.GuiTls`; Featureliste, Bilder, CHANGELOG, Version 1.1.0 |
| 8 (Prüfungen der Änderungen) | Unabhängige Prüfung (1 Agent) und Gegenprüfung (Workflow: 4 Prüfer, Kritiker). Behoben: Anwendungsdaten blockierten Antworten (nur Antworten zählen); Spiegel unbekannter Typen vor der Überlastprüfung (unbegrenzt, 1 Mio. nachgewiesen); Station-Fuzzer konnte die Grenze nie erreichen (Op 4 wiederholt); TLS-Daten nach Gegendruck in der Sitzung liegen geblieben; TLS 1.2 Renegotiation des Clients brach bei Daten der Station ab und sendete einen Schreibvorgang vor der Pin-Prüfung (jetzt: während Renegotiation nur lesen); Resumption bei anderem Host; TLS-Fehler beim Schreiben ohne Text; Doku (Header, docs/04/05/06/13, CHANGELOG). Kein ABI-Bruch (gdb ptype aller 28 Typen identisch bis auf `IEC104_CLOSE_OVERFLOW`) |

### Bewusst nicht geändert

| # | Befund | Begründung |
| --- | --- | --- |
| H2 (Teil) | `noexcept` entfernen | ohne Ausnahmen im Build liefe eine Ausnahme ohne Aufräumen in die Anwendung; definierter Abbruch bei Speichermangel ist besser, dokumentiert in Header, docs/02, docs/06 |
| H3b | Verbindung ohne STARTDT puffert Ereignisse | Zusage E10; Kosten durch das Verbindungslimit begrenzt |
| L6 (Teil) | DNS blockiert | dokumentiert; asynchrone Auflösung wäre ein eigener Thread, gegen „kein interner Thread“ |
| L7 (Teil) | Renegotiation beim Client standardmäßig an | IEC 62351-3 verlangt sie; Pin wird jetzt danach erneut geprüft |
| L8 | Gruppenpuffer linear durchsucht | Puffer ist begrenzt (`replay_max_objects`); Lesbarkeit vor Performance |
| L9 | Select je Verbindung | die Auswahl ist Zustand der Verbindung; zwei Leitstellen können denselben Punkt zugleich auswählen, `on_command` darf den zweiten ablehnen; dokumentiert in docs/06 (Regeln) |
| C6 (Teil) | NaN/Unendlich bei Gleitkomma | im Format darstellbar und erlaubt; Werte außerhalb des float-Bereichs werden abgelehnt |
| G5 | GUI ohne Größen- und Zeitgrenzen | Testwerkzeug, lauscht nur auf 127.0.0.1 oder mit Schlüssel |
| Wartbarkeit | `client.cpp` groß, Hilfsfunktionen doppelt, Testhilfe `disturb_path` in der API | kein Fehler; Umbau nach 1.1.0, API-Funktion bleibt (ABI) |


## 6. Definition of Done

- [x] Jeder Befund R1–R13, W1–W6 behoben oder mit Begründung bewusst offen (Tabelle hier ergänzen).
- [x] Jeder Fix hat einen Test, der auf 1.0.3 fehlschlägt (Gegenproben für die Fixes der Prüfungen gemacht).
- [x] `debug`, `asan` grün, `clang` ohne Befund, Fuzzer je 10 min ohne Befund.
- [x] Unabhängige Prüfung der Änderungen.
- [ ] Lieferung 1.1.0.
