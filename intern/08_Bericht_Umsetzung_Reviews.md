# Bericht: Umsetzung der Reviews in Version 1.1.0

Stand 30.11.2026 · Grundlage: `intern/06_Review_2026-11-30.md` (gegen 0.2.0), `intern/07_Review_1.0.3.md` (gegen 1.0.3), dazu eine unabhängige Prüfung und eine Gegenprüfung der eigenen Änderungen · Aufgabe: `tasks/TASK-013_review_robustheit.md`

## Ergebnis in Kürze

| Punkt | Stand |
| --- | --- |
| Befunde des Reviews 1.0.3 | 36 nummerierte Befunde: 28 behoben, 5 teilweise (Rest begründet), 3 bewusst nicht geändert; von den Hinweisen zur Wartbarkeit sind Typnummern, CI-Vorlage und Härtung umgesetzt |
| Zusätzlich gefunden | 1 Fehler durch den neuen Fuzzer, 8 Fehler und 12 Doku-Abweichungen durch die beiden Prüfungen der Änderungen – alle behoben |
| API | nur ergänzt (2 Funktionen, 1 Enum-Wert); SONAME bleibt `libiec104.so.1`, Struktur-Layouts unverändert (geprüft) |
| Tests | debug 243, asan 241, shared mit Julia/GUI 249 grün; clang-tidy ohne Befund |
| Fuzzing | 5 Fuzzer je 10 min ohne Befund (rund 217 Mio. Läufe), Sitzung und Station nach jeder Änderung erneut |

## 1. Umgesetzt

| Befund | Inhalt | Umsetzung | Test |
| --- | --- | --- | --- |
| H1 / R1 | Antwort-Warteschlange unbegrenzt | höchstens 10 000 Antworten je Verbindung; eine General-/Zählerabfrage je Station zugleich (E14); eigene Daten und Gruppenereignisse zählen nicht mit | `AnswerQueueIsBounded`, `OneInterrogationAtATime`, `OwnDataDoesNotBlockAnswers`, `UnknownTypeFloodIsBounded` |
| H2 / R2 | übergroße Argumente brechen ab | Größen der Anwendung geprüft (`IEC104_MAX_SEND_OBJECTS`); alle C-Funktionen `noexcept` | `SendCountIsChecked` |
| H3 / R3 | kein Verbindungslimit, Dauerlast bei EMFILE | `iec104_server_set_max_connections()` (Default 16); Annehmen 1 s ausgesetzt | `MaximumConnections`, `NoBusyLoopWithoutFileDescriptors` |
| M1 | Fingerabdruck mit Tippfehler ohne Wirkung | Format immer geprüft; Server mit Pin ohne Prüfung abgelehnt | `PeerFingerprint`, Einstellungsfehler |
| M2 | Leitstelle prüft Stationsnamen nicht | prüft per Default die angewählte Adresse; `peer_name = "*"` schaltet ab | `ConnectNameIsCheckedByDefault` |
| M3 / R4 | Befehl mit mehreren Objekten: nur erstes ausgeführt | ganze ASDU negativ (E13) | `CommandWithSeveralObjectsRejected` |
| M4 / R5, C1 | ungültiger Punkt verdrängt gültige | beim Anlegen/Ändern geprüft; Generalabfrage überspringt nur ihn | `UnencodablePointDoesNotHideOthers`, `PointsMustBeEncodable` |
| M5 | Speicher der Wegewahl unbegrenzt | höchstens 100 000 Punkte, älteste fallen heraus | `RememberedPointsAreBounded` |
| M6 | Gruppe für jede Adresse ohne TLS | Warnung beim Lauschen, Doku | `AnyAddressGroupWithoutTlsIsWarned` |
| M7 / R7 | `server_send` teilweise | alles oder nichts | `SendIsAllOrNothing` |
| L1 / R6 | Telegramm-Schwall trennt als „socket error“ | Gegendruck: kein Lesen, solange Antworten warten; eigener Schließgrund `IEC104_CLOSE_OVERFLOW` | `BurstOfFramesKeepsConnection`, `OverflowHasItsOwnCloseReason` |
| L2 / R8 | Update ändert Abbild vor der Prüfung | erst prüfen, dann ändern | `PointsMustBeEncodable` |
| L3 / R10 | Zeitmarken in der Zukunft | wie zu alte verworfen (E16) | `MaximumCommandDelay` |
| L4 / R11 | STARTDT während STOPDT | strikt Fehler, tolerant Abbruch des Stopps (E15) | `StartDtDuringStopPending` |
| L5 / R12 | Poll aus Callback | liefert `WRONG_STATE` | `PollFromCallbackIsRefused` |
| L6b | Lauschen ohne Adresse nur IPv4 | IPv4 und IPv6 | `CanonicalAddress` (Wildcard nicht live getestet, nur 127.0.0.1 erlaubt) |
| L7 | Pin nach Renegotiation, Passwort im Speicher | Pin nach jedem Handshake; während Renegotiation wird nicht gesendet; Passwort nach dem Laden gelöscht | `KeyRenewal`, `RenegotiationWhileThePeerSends` |
| C2 | empfangene ungültige Zeiten | `invalid = 1` | `ReceivedBadTimeIsMarkedInvalid` |
| C3 | Konfiguration vertraut Zählern des Aufrufers | Zähler begrenzt | `CountsOfCallerAreBounded` |
| C4 | Zeitumrechnung ohne Prüfung | 0 bei ungültigen Feldern | `TimeFieldsAreChecked` |
| C5 | 31. Februar | `iec104_time_check()` mit Kalender | `TimeCalendarIsChecked` |
| C6 | Gleitkomma außerhalb des float-Bereichs | abgelehnt | `FloatOutOfRangeRejected` |
| C7 / W2 | Kommentarzeichen im Wert, `strtod` | Kommentar nur am Zeilenanfang/nach Leerraum; `from_chars` | `CommentOnlyAfterWhiteSpace`, `SecondsIndependentOfLocale` |
| G1 | GUI-Reihenprüfung angreifbar | nur eigene Nummern | `test_gui.sh` |
| G2 | GUI ohne Anmeldung | Zugangsschlüssel, sobald nicht 127.0.0.1 | `Julia.GuiKey` |
| G3 / G7 | keine Prüfsummen, keine Härtung | `SHA256SUMS` im Paket und in `testgegenstelle/`; Stack-Schutz, FORTIFY, RELRO/NOW | Paketprüfung |
| G4 | pcapng-Zeitstempel | begrenzt | `test_capture.jl` |
| G6 | Julia lauscht überall | Default 127.0.0.1 | – |
| G8 | ungepinnte Klone, `safe.directory='*'` | lib60870 v2.4.1, AFL++ v4.40c; nur Quellordner freigegeben | Klon-Probe |
| G9 | Testzertifikate ohne umask | `umask 077` | – |
| G10 | Beispiele ignorieren Rückgaben | geprüft; nur angemeldeter Befehlspunkt | Beispiele gegeneinander |
| W1 | Typnummern an fünf Stellen | `codec/type_ids.hpp`, gegen die Typtabelle getestet | `TypeIds.*` |
| W3 | Fuzzer ohne Zustand | `fuzz_station` (Sitzung über viele Anfragen) | fand selbst einen Fehler (s. 3.) |
| W4, W5, W6 | Härtung, Header-Ordnung, `noexcept` | umgesetzt | Build |
| CI | keine CI-Datei | Vorlage `tools/ci/gitlab-ci.yml` (inaktiv bis kopiert) | – |

## 2. So richtig, bewusst nicht geändert

| Befund | Vorschlag des Reviews | Warum nicht |
| --- | --- | --- |
| H2 (Teil) | `noexcept` entfernen, Speichermangel melden | Die Library baut ohne Ausnahmen. Eine Ausnahme liefe ohne Aufräumen in die Anwendung; ein definierter Abbruch ist sicherer. Alle Puffer sind begrenzt, Speichermangel ist damit kein Angriffsweg mehr. Dokumentiert in Header, docs/02, docs/06 |
| H3b | Verbindung ohne STARTDT soll nicht puffern | Zusage E10 (Ereignisse gehen nicht verloren). Kosten sind durch das Verbindungslimit begrenzt |
| L6 (Teil) | DNS ohne Blockieren | bräuchte einen eigenen Thread; die Library hat bewusst keinen. Dokumentiert: Adressen statt Namen verwenden |
| L7 (Teil) | Renegotiation beim Client per Default aus | IEC 62351-3 verlangt sie; jetzt sicher (Pin danach, kein Senden währenddessen) |
| L8 | Gruppenpuffer linear durchsucht | Puffer ist begrenzt; Lesbarkeit vor Performance |
| L9 | Select je Punkt statt je Verbindung | Auswahl ist Zustand der Verbindung; `on_command` darf eine zweite ablehnen; dokumentiert |
| C6 (Teil) | NaN/Unendlich ablehnen | im Format darstellbar und von Geräten genutzt; nur Werte außerhalb des float-Bereichs werden abgelehnt |
| G5 | Grenzen in der GUI | Testwerkzeug, nur 127.0.0.1 oder mit Schlüssel |
| Wartbarkeit | `client.cpp` aufteilen, doppelte Hilfsfunktionen, Testhilfe `disturb_path` aus der API | kein Fehler; Umbau später, die API-Funktion bleibt wegen ABI |

## 3. Zusätzlich gefunden und behoben

| Quelle | Fehler |
| --- | --- |
| neuer Fuzzer `fuzz_station` | Befehl mit mehreren Objekten und fremder Ursache wurde mit dieser Ursache gespiegelt |
| unabhängige Prüfung | eigene Daten der Anwendung blockierten Befehle und Abfragen (ohne jede Antwort) |
| unabhängige Prüfung | TLS: Daten konnten nach Gegendruck in der TLS-Sitzung liegen bleiben |
| unabhängige Prüfung | TLS: Session-Wiederaufnahme bei einem anderen Host umging die Namensprüfung |
| unabhängige Prüfung | Pin nach Renegotiation nur beim Lesen geprüft |
| Gegenprüfung | Spiegel unbekannter Typen vor der Überlastprüfung – Warteschlange weiter unbegrenzt (mit 1 Mio. Anfragen nachgewiesen) |
| Gegenprüfung | Station-Fuzzer konnte die Grenze mit kurzen Eingaben nie erreichen |
| Gegenprüfung | TLS 1.2: Renegotiation der Leitstelle brach ab, wenn die Station vorher Daten schickte (schon in 1.0); ein Schreibvorgang ging vor der Pin-Prüfung hinaus |
| Gegenprüfung | TLS-Fehler beim Schreiben ohne Text gemeldet |
| beide Prüfungen | 12 Stellen in Header, docs/04, 05, 06, 13 und CHANGELOG passten nicht zum Code |

Zu jedem dieser Fixes gibt es einen Test, der ohne den Fix fehlschlägt (Gegenprobe gemacht).

## 4. Anders als in 1.0 (steht im CHANGELOG)

| Was | Wirkung |
| --- | --- |
| TLS-Namensprüfung der Leitstelle per Default | Station per IP anwählen, deren Zertifikat keine IP enthält, scheitert; `peer_name` setzen |
| höchstens 16 Verbindungen | 17. wird sofort geschlossen; `iec104_server_set_max_connections()` |
| Höchstverzögerung prüft auch die Zukunft | Leitstelle mit Ortszeit: Prüfung aus lassen |
| Lauschen ohne Adresse | IPv4-Gegenstellen im Log als `[::ffff:a.b.c.d]` |
| Kommentare in der Konfigurationsdatei | `key = wert;x` behält `;x` |
| `noexcept` | nur für eigene C++-Deklarationen der API-Funktionen relevant |

## 5. Neu für Anwender

- `docs/13_TLS_ausprobieren.md`: TLS Schritt für Schritt mit Test-Zertifikaten in der GUI, Gegenprobe, Fehlertabelle; automatisch geprüft (`Julia.GuiTls`).
- Teststation der GUI mit TLS; Zugangsschlüssel der GUI außerhalb von 127.0.0.1.
