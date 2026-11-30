# Änderungen – ausführlich (nur intern, nicht im öffentlichen Repo)

## 1.1.3 (30.11.2026)

| Bereich | Änderung |
| --- | --- |
| Test-GUI | Entscheidung des Nutzers: Lebenszähler mit Überlauf (statt Typ 15). `wrap` je Reihe (Standard 65535, 15…2^24−1), Wert = Nummer mod (wrap+1), Zuordnung empfangener Werte über `series_number()` (letzte gesendete Nummer mit diesem Wert); Feld „Höchstwert“, Statuszeile „0…wrap“ |
| Interop | Entscheidung des Nutzers: lib60870-Stationen automatisch. Patch `testgegenstelle/lib60870-nur-127.0.0.1.patch` (6 Stations-Beispiele, Änderungshinweis nach GPLv3 §5a, Meldung „listening on 127.0.0.1 only“); `run_lib60870.sh` ohne `--mit-stationen`, startet nur Stationen mit dieser Meldung und prüft danach per `ss`, dass nur 127.0.0.1 lauscht; `setup_tools.sh` wendet den Patch an; third_party neu gebaut (build, build-tls/tls_server) |
| Testgegenstelle | `cs104_server`, `cs104_redundancy_server` (gepatcht, aus dem Quellarchiv, Release, gestrippt, `-ffile-prefix-map`, ohne Pfade, glibc 2.34); `Interop.Lib60870` fällt ohne `IEC104_LIB60870_DIR` auf `testgegenstelle/` zurück |
| Ergebnis | Fälle 1, 3, 4, 5 am 30.11.2026 gegen den Stand nach e4cb924/9f6ca10 wiederholt: 1 bestanden, 3–5 bestanden mit bekannter ACTTERM-Abweichung (Lücke aus intern/09 geschlossen) |
| Doku | docs/08 Abschnitt 2/3, README, docs/07 (Überlauf), docs/11 (veralteter Hinweis „ohne Anmeldung“ korrigiert), docs/12 K3 |

## 1.1.2 (30.11.2026)

| Bereich | Änderung |
| --- | --- |
| Test-GUI | `access_lines()`: localhost nur bei 127.0.0.1/0.0.0.0/::, sonst die gebundene Adresse; IPv6 in Klammern; Adressen anderer Rechner aus `getipaddrs(IPv4)` (Wunsch des Nutzers: Adresszeile zum Kopieren) |
| Test-GUI | Felder der Reihen folgen der GUI nur, solange der Nutzer sie nicht geändert hat (`syncField`); Statuszeile mit IOA und Takt; 403-Text bei veraltetem Schlüssel |
| Paket | gui.sh verweist bei Schlüssel (auch IEC104_GUI_KEY auf 127.0.0.1) auf die Startzeile |
| Prüfung | Workflow wf_ec7011be-4ee: 3 Linsen, 10 Befunde, 9 bestätigt (Namensfeld überschrieben, IOA/Takt nicht übernommen, localhost-Zeile bei fester Adresse tot, IPv6 ohne Klammern, gui.sh/README/docs) – alle behoben; Seitentest prüft Umbenennen |

## 1.1.1 (30.11.2026)

| Bereich | Änderung |
| --- | --- |
| Test-GUI | Zwei Reihen (Wunsch des Nutzers: Lebenszähler SpPS 1/2, öffentlich neutral „Reihe 1/2“, Name frei eintragbar): `SERIES`-Array in paths.jl, `/api/series?nr=`, State `series` als Liste, gleiche IOA für beide Reihen abgelehnt |
| Test | test_page.js reicht die Kopfzeilen der Seite durch, legt einen Datenpunkt über die Felder an und startet beide Reihen über die Knöpfe; `Julia.GuiPageKey` mit Schlüssel; test_gui.sh prüft Reihe 2 |
| Hinweis | „Nichts aktualisiert sich“ beim Nutzer (WSL, 0.0.0.0) hier nicht nachstellbar; Seite mit und ohne Schlüssel getestet. Verdacht: Tab mit altem Schlüssel nach Neustart |
| Build | `IEC104_BUILD_EXAMPLES` bei den Optionen (Interop-Test schon beim ersten Konfigurieren) |

## 1.1.0 (30.11.2026)

Aufgabe TASK-013, Befunde aus `intern/06_Review_2026-11-30.md` und `intern/07_Review_1.0.3.md`; Einzelbewertung und bewusst Offenes in der Aufgabe.

| Bereich | Änderung |
| --- | --- |
| Station | Antwortwarteschlange hart begrenzt (`kQueueLimit` 10000), Überlast einmal gemeldet; eine GA/CI je Verbindung und Station (E14); Befehl mit mehreren Objekten oder SQ = 1 negativ, Ursache 7/9/5 bzw. 45 (E13); Zukunfts-Zeitmarke verworfen (E16); nicht kodierbarer Punkt beim Anlegen abgelehnt, GA überspringt nur ihn |
| Server-API | `iec104_server_set_max_connections()` (Default 16); EMFILE/ENFILE: Annehmen 1 s ausgesetzt; `IEC104_MAX_SEND_OBJECTS`; `server_send` alles oder nichts; `server_update` prüft vor dem Abbild |
| Link | Gegendruck (`input_room()`, kein POLLIN bei vollem Ausgabepuffer, 64 KiB je Runde TCP); `IEC104_CLOSE_OVERFLOW` |
| APCI | STARTDT während StopPending: strikt Fehler, tolerant Abbruch des Stopps (E15) |
| API allgemein | `IEC104_NOEXCEPT` an allen 65 Funktionen; Poll aus Callback → `WRONG_STATE`; `iec104_time_check()` mit Kalender; empfangene ungültige Zeiten `invalid = 1`; float-Bereich geprüft |
| TLS | Fingerabdruck immer geprüft (auch ohne `verify_peer`), Server mit Pin ohne Prüfung abgelehnt; Client prüft Connect-Namen per Default (`peer_name = "*"` aus); Pin nach Renegotiation; Passwort nach Laden gelöscht |
| Konfiguration | `from_chars` statt `strtod`; Kommentar nur am Zeilenanfang oder nach Leerraum; `group_count`/`path_count` begrenzt |
| Wegewahl | `delivered_` höchstens 100 000 Punkte, Alterung in Reihenfolge |
| Transport | Lauschen ohne Adresse: Dual-Stack; Adressen der Gruppen in Normalform; Warnung bei Gruppe für jede Adresse ohne TLS |
| Codec/Wartbarkeit | `codec/type_ids.hpp`, Typ- und Ursachennummern an einer Stelle, Tests gegen die Typtabelle |
| Build | Härtung (stack-protector-strong, FORTIFY=2 außer Debug/Sanitizer, RELRO/NOW, `_GLIBCXX_ASSERTIONS` in Debug), Option `IEC104_HARDENING`; CI-Vorlage `tools/ci/gitlab-ci.yml` |
| Fuzz | `fuzz_station` (Sitzung mit Zustand) |
| Test-GUI | Zugangsschlüssel außerhalb 127.0.0.1 (`?k=`, `IEC104_GUI_KEY`); Reihenprüfung nur eigene Nummern; pcapng-Zeitstempel begrenzt; Teststation mit TLS; Pfade mit `~` |
| Julia | `server_listen` Default 127.0.0.1; `server_set_tls`; `GC.@preserve` bei TLS-Aufrufen |
| Paket/Werkzeug | SHA256SUMS im Binärpaket und in `testgegenstelle/`; `make_test_certs.sh` mit umask 077; feste Stände beim Klonen (lib60870 v2.4.1, AFL++ v4.40c); `safe.directory` nur für den Quellordner; C-Beispiele prüfen Rückgaben |
| Doku | docs/05 E13–E16; docs/06 Grenzen und Regeln; docs/13 TLS ausprobieren (Wunsch des Nutzers) mit Test `Julia.GuiTls`; docs/07 Zugangsschlüssel; Featureliste, Bilder |
| Prüfung | Unabhängige Prüfung und Gegenprüfung: nur Antworten zählen für E14 (auch Spiegel unbekannter Typen); TLS: gepufferte Daten nach Gegendruck lesen, während Renegotiation nicht schreiben (nur lesen, POLLIN), Resumption nur beim selben Host, Pin auch in write/renew, Fehlertext auch beim Schreiben; Tests `TlsSessions.*`, `ServerSession.OwnDataDoesNotBlockAnswers`, `UnknownTypeFloodIsBounded`; fuzz_station Op 4 |

## 1.0.3 (30.11.2026)

| Bereich | Änderung |
| --- | --- |
| Werkzeug | testumgebung.sh (Wunsch des Nutzers, auch fürs öffentliche Repo): neueste Version unter dist/ (Ordner oder Zip, sort -V), Zip nach build/testumgebung/ entpackt (gitignored), lib60870 aus testgegenstelle/, Parameter wie gui.sh; geprüft mit Ordner und nur Zip |

## 1.0.2 (27.11.2026)

| Bereich | Änderung |
| --- | --- |
| Test-GUI | Teststation: Feld „Text (optional)“; server/point mit text legt den Eintrag der Werteliste an (Station der Teststation, IOA, Typ), eine Rückmelde-IOA bleibt; Wert ohne Text lässt den Text stehen; Stationstabelle mit Spalte Text (aus der Werteliste); Wunsch des Nutzers |
| Test | test_gui.sh prüft Text in Tabelle und Werteliste |

## 1.0.1 (27.11.2026)

| Bereich | Änderung |
| --- | --- |
| Doku | Bild test_gui_wege.png (Sitzung 3 in tools/gui_screenshot.sh, nur Ereignisse per Seitenskript); README-Abschnitt „Zwei Wege“; docs/07 7.6 als Tabelle Tun/Sehen (Nutzer verstand „Reihe starten, dann trennen“ nicht) |
| Test-GUI | Ereignisse der ersten Station „Station A“, solange Station B läuft |
| Test-GUI | Teststation: IOA-Feld schlägt die nächste freie IOA nach der zuletzt angelegten vor (ab 100), bis man selbst tippt; Beschriftung „IOA (Adresse des Punkts)“ (Wunsch des Nutzers); Seitentest prüft den Vorschlag |
| Testgegenstelle | testgegenstelle/: simple_client, cs104_client_async, cs104_client_no_threads aus lib60870 v2.4.1 (Release, ohne TLS, -ffile-prefix-map, gestrippt, glibc ≤ 2.34, keine Pfade des Build-Rechners), COPYING (GPLv3), Quellarchiv (git archive v2.4.1), LIESMICH.md; Entscheidung des Nutzers: „gehört ins Repo in gebauter Form, auch ins öffentliche“; nicht im Binärpaket; ctest Julia.GuiTestgegenstelle |
| Paket | gui.sh sucht testgegenstelle/lib60870-C, dann lib60870/lib60870-C neben dem Paketordner und neben dem Quellordner (Aufbau von wsl_ausprobieren.sh), meldet „Gegenstelle lib60870: …“ oder „Ohne lib60870“; Hinweise in Seite, docs/12, README-binary |
| Hinweis | Meldung „Kein lib60870-Ordner angegeben“ beim Nutzer kam von meinem Startbefehl ohne dritten Parameter, nicht von 1.0.0; Paket mit Ordner: 27/27 |

## 1.0.0 (27.11.2026)

| Bereich | Änderung |
| --- | --- |
| session | `PathSelector` (ohne I/O): führender Weg, Puffer der mitlaufenden Wege (Fenster, Größe), Nachlauf je Punkt über das zuletzt Zugestellte (Wert ohne Zeitmarke, Toleranz 500 ms), Generalabfrage nach dem Umschalten, Rückschalten optional; „verloren“ zählt nur, was der führende Weg nicht zugestellt hat |
| transport | Testhilfe „stumm“ im Link: liest und schreibt nicht, Timer laufen (t1 beendet) |
| api | `iec104_client_connect_paths`, `_leading_path`, `_get_path_info`, `_set_path_callback`, `_disturb_path`, `iec104_path_options_init`; logischer Zustand mit Kennung 1; Neuaufbau in der Poll-Schleife; Befehle über den führenden Weg, Uhrzeit an alle; offene Befehle beim Umschalten `CONNECTION_LOST` (E12); GA an alle gesehenen Stationen (sonst Broadcast); TLS-Name/Fingerabdruck je Weg; Konfigurationsschlüssel `path…`; `iec104_config` um Wege erweitert (ABI-Änderung, daher SONAME .so.1) |
| Tests | 11 Unit-Tests Selector, 10 TCP-Tests (zwei und drei Server, stumm mit Nachlauf, alle weg, Befehl, Rückschalten, Schließen, Konfiguration), TLS je Weg; `SelfTest.PathRedundancy` (400 Werte, Störung alle 4 s, abwechselnd getrennt/stumm, lückenlos); Fuzzer `fuzz_paths` (10 min ohne Befund) |
| Test-GUI | `paths.jl`: Weg 2 im Prüfstand, Tabelle der Wege, trennen/stumm/freigeben, zufällige Störungen mit Startwert, Station B, Wertänderung an beide/nur A/nur B, Reihenprüfung (gesendet, zugestellt, fehlend, doppelt); Rahmen „Leitstelle Weg n“; Selbsttest 26 Schritte (vier neue); Seitentest mit zwei Wegen |
| Doku | docs/02 Wegeredundanz mit Ablaufbild, docs/05 E11/E12, docs/06 „Zwei Wege“, docs/07 7.6, docs/10 Begriffe, docs/12 Block K; Logo im README |
| Prüfung | unabhängige Prüfung in zwei Runden; behoben: Anhalten/Schließen lösten Umschaltung mit Nachlauf aus (auch bei laufendem STARTDT, STOPDT bei offenem TESTFR wird nachgeholt); Schließen im Verbindungsaufbau/TLS-Handshake wartete bis t0 und meldete TLS-Fehler (betraf auch eine einzelne Verbindung); DNS blockierend im Poll beim Neuaufbau (jetzt einmal auflösen, nicht auflösbarer Weg blockiert die anderen nicht); stummer Weg bei POLLERR/POLLHUP Dauerschleife; TLS-Sitzungsspeicher von Station A an B angeboten (jetzt Kontext je Weg); Zähler des führenden Wegs gingen bei stop/close verloren; Optionen ungeprüft; Gegenstück bei wiederkehrendem Wert; Ende der Initialisierung gepuffert; „verloren“ zählte Zugestelltes; delivered_ unbegrenzt; Schlüsseltabelle im Header durch clang-format zerstört; GUI: Rückkehr zu einem Weg machte /api/state kaputt, Zähler-Reset der Reihe, Texte bei STOPDT, Station B ganz oder gar nicht |
| Version | 1.0.0, SONAME libiec104.so.1; CMake-Paket kompatibel innerhalb 1.x |

## 0.9.3 (26.11.2026)

| Bereich | Änderung |
| --- | --- |
| Doku | docs/11_Test_gegen_Station.md: Anleitung für Kollegen (Voraussetzungen, Fragen an den Betreiber, Installation, Ablauf in der GUI, Ergebnisse sichern, Mithören, Fehlerbilder); geprüft durch wörtliches Befolgen und Faktencheck |
| Test-GUI | Selbsttest-Protokoll während des Laufs: „Zwischenstand … (noch nicht fertig)“ statt „Ergebnis“, kein „Alle Schritte bestanden“ (Nutzer hatte während Schritt 23 kopiert); Test in test_gui.sh |
| Doku | docs/12_Manueller_Test_GUI.md (Blöcke A–J mit Erklärung und Abhakliste); docs/11 nach Befolgen und Faktencheck überarbeitet (✎ + „In die Liste“, Wert selbst setzen, Ursachen unter Telegramme, Fehlerbilder Zulassung, t1, TLS-Einstellungen, Ursache 46 bei Befehlen, Sicherheitshinweis 0.0.0.0) |
| Test-GUI | Rückmeldung nur aus Ursache 3/11/12 und nicht nach abgelehntem Befehl (vorher zählte auch eine GA-Antwort); Hinweise beim Mithören, wenn die Datei fehlt (5 s) oder ohne Rahmen bleibt (10 s); Texte „1 empfangener Punkt“, Stationsereignis ohne doppeltes „(Auswahl)“ |
| Paket | pruefen.sh: ohne Julia „Library bereit; für Test-GUI und Prüfstand fehlt Julia“ statt „alles bereit“ |
| Werkzeug | wsl_ausprobieren.sh wechselt nach dem Ermitteln des eigenen Pfads nach $HOME (vorher scheiterte git clone, wenn das Terminal im gelöschten Zielordner stand) |

## 0.9.2 (26.11.2026)

| Bereich | Änderung |
| --- | --- |
| Test-GUI | Korrektur: „Senden“ beim Befehl tat in aktuellen Browsern nichts. Die Funktion hieß `command()`, und Buttons haben dort eine eigene Eigenschaft `command`, die im `onclick` vorgeht; jetzt `sendCommand()` |
| Test-GUI | „aus der Werteliste“ zeigt bei leerer Liste, wie sie sich füllt; gescheiterter Verbindungsaufbau nur noch als deutsche Meldung (ohne englische Zeile der Library); Lesebefehl ohne „(Element fehlt)“ |
| Test | `test_page.js` prüft jeden Namen in `onclick`/`onchange`/`oninput`: Funktion des Seitenskripts und keine Eigenschaft von Element oder Dokument |
| Test-GUI | Mithören (Reiter): IEC-104-Verkehr aus einem Mitschnitt, Datei auswerten oder live mitlesen, während tcpdump schreibt; pcap und pcapng, Ethernet/VLAN, `-i any`, Loopback, IPv4/IPv6; TCP je Richtung zusammengesetzt (Wiederholungen, Reihenfolge, Lücken, Start mitten in der Verbindung); Rahmen unter Telegramme, Werte auf Wunsch ins Prozessabbild; TLS-Verbindungen werden gemeldet. Die GUI braucht keine Mitschnittrechte |
| Test-GUI | Befunde einer unabhängigen Prüfung: Antworten gehören zum ältesten offenen Befehl (wie in der Library); neu verbinden beendet offene Befehle; „Leeren“ der Befehle wirkt dauerhaft; Station starten prüft Eingaben vorher; unlesbare Werteliste beendet die GUI nicht; Checkbox „Befehle annehmen“ zeigt den echten Zustand; Fehlerzeile verschwindet wieder; +1 zählt weiter; CSV mit BOM für Excel; Typen und Ursachen vollständig; Doppelbefehl 0/3 „nicht erlaubt“, Zähler CY/CA, Ende der Initialisierung nach Parameteränderung; Reiter per Adresse (`#mithoeren`) |
| Test-GUI | Zweite Prüfung, auch in echtem WebKit: Lücken im Mitschnitt (vorher Abbruch nach über 64 Segmenten) werden gemeldet und übersprungen, am Dateiende und live nach 2 s aufgelöst; teils überlappende Wiederholungen, Folgenummer-Überlauf, FIN/RST, durch snaplen gekürzte Pakete; gelöschte oder ersetzte Live-Datei; Ordner oder unlesbare Datei mit deutscher Meldung. Verbinden prüft Eingaben, bevor die laufende Verbindung getrennt wird; „Leeren“ behält offene Befehle; Ergebnis „Verbindung neu aufgebaut“ rot; tcpdump-Befehl mit Pfad in Anführungszeichen und `-Z root`; Bitmuster-Befehle im Ereignis mit Bits |
| Doku | Glossar `docs/10_Glossar.md` (Rollen, Adressen, Datenpunkt, Befehle, Abfragen, Verbindung, GUI); `docs/07_Julia.md` Abschnitt 7.5 Mithören; Bilder der Reiter Mithören und Station |
| Test | `tests/gui/test_capture.jl` (ctest `Julia.Capture`): pcap/pcapng, Verbindungsschichten, TCP, Lücken, Überlappung, Überlauf, FIN, snaplen; `test_gui.sh` prüft Mithören aus Datei und live sowie die Zuordnung zweier Befehle an dieselbe IOA unterscheidbar; `test_handlers_webkit.js` prüft die Handler-Namen der Seite in WebKitGTK (mit Display) |
| Werkzeug | `wsl_ausprobieren.sh` nimmt immer das neueste Paket und entpackt ein Zip, das neuer ist als die entpackten Ordner (vorher blieb ein älterer Ordner stehen) |

## 0.9.1 (26.11.2026)

| Bereich | Änderung |
| --- | --- |
| Test-GUI | Korrektur: Die Seite fand Prozessabbild, Werteliste und Befehle nicht (falsche Verschachtelung im JSON), schickte dann bei jeder Aktualisierung `undefined` und die GUI meldete im Terminal laufend „invalid base 10 digit 'u'“; dadurch blieben Station, Selbsttest und Ereignisse auf der Seite leer |
| Test-GUI | Befehle: Typ ist Pflicht; ein Listeneintrag mit einem Typ ohne Auswahlpunkt (z. B. 60) schickte stillschweigend einen Einzelbefehl (45). Alle Befehlstypen 45–51 und 58–64 wählbar; Rückmelde-IOA wird vor dem Senden geprüft (vorher: Befehl gesendet, aber Fehler gemeldet und nicht verfolgt) |
| Test-GUI | Fehlerhafte Zahlen in Anfragen: bei der Zustandsabfrage Standardwert, bei Aktionen deutsche Meldung; ein Fehler im GUI-Programm antwortet mit 500 und erscheint im Terminal nur einmal; Pfad der Werteliste mit `~` |
| Test | `tests/gui/test_page.js`: führt das Skript der Seite in gjs gegen eine laufende GUI aus (ctest `Julia.GuiPage`, wenn gjs vorhanden): unbekannte Element-IDs, Ausnahmen, Antworten ungleich 200, Fehlerzeile der Seite und Ausgaben der GUI im Terminal schlagen fehl |
| Doku | Bild der Test-GUI im README (`docs/bilder/test_gui.png`, erzeugt mit `tools/gui_screenshot.sh` über WebKitGTK) |

## 0.9.0 (26.11.2026)

| Bereich | Änderung |
| --- | --- |
| Test-GUI | Prüfstand: Reiter „Prüfstand (Leitstelle)“ gegen eine Station. Werteliste direkt in der GUI (Station, IOA, Typ, Text, Rückmelde-IOA), automatisch gespeichert (`~/.config/iec104/werteliste.tsv`), „Empfangene übernehmen“; Prozessabbild aus Liste und Empfangenem mit Zählern je Ursache (zyklisch, Hintergrund, spontan, GA, Zählerabfrage, Lesen, Rückmeldung, Befehl, sonst), Markierung fehlender, fremder und abweichender Punkte, als Tabelle speichern |
| Test-GUI | Befehle mit QU/QL, Ablauf direkt, Select+Execute, nur Select, nur Execute; Tabelle mit Ergebnis und Laufzeiten bis Select-Bestätigung, ACTCON, ACTTERM, Rückmeldung und Endergebnis; Zeitlimits und „ohne ACTTERM“ einstellbar; nach dem Verbinden auf Wunsch STARTDT und Generalabfrage; Lesebefehl, Zählerabfrage mit Gruppe und Einfrieren |
| Test-GUI | Telegramme: Filter nach Richtung, I/S/U, Typ, Ursache, IOA, Text; alle Objekte, Hex; anhalten; Angezeigtes kopieren und speichern; 20000 Einträge. Reiter für Prüfstand, Station und lib60870, Selbsttest. Trenngründe auf Deutsch |
| API | `iec104_decode_asdu()`: ASDU in Kopf und Objekte zerlegen (z. B. für Mitschnitte), `iec104_type_name()`; in Julia `decode_asdu`, `type_name`, `client_set_options` |
| Transport | Reihenfolge der Ereignisse: Eine angenommene Verbindung meldet „verbunden“ jetzt vor ihren ersten Rahmen. Bisher kam die Meldung erst danach, wenn die Gegenstelle STARTDT gleich nach dem Verbindungsaufbau schickte |
| Test | `Operation.ConnectedReportedBeforeFirstFrame` prüft diese Reihenfolge; `run_lib60870.sh` las den Port gelegentlich aus dem Log des vorigen Laufs (Fall „Server <- Client“ schlug selten fehl) |

## 0.8.0 (26.11.2026)

| Bereich | Änderung |
| --- | --- |
| Test-GUI | Selbsttest: 22 Schritte (mit lib60870-Ordner 23) mit eigener Station und Leitstelle auf 127.0.0.1, je Schritt Zweck, Erwartung, Beobachtung; „Protokoll kopieren“ (Kurzfassung) und „Protokoll speichern“ (alle Rahmen); Ersatz per markiertem Textfeld, wo der Browser die Zwischenablage sperrt |
| Test-GUI | Jeder gesendete und empfangene Rahmen unter Ereignisse dekodiert (I/S/U, Typ, Ursache, Station, erstes Objekt mit Wert, Qualität, Zeitmarke) und in einem Satz erklärt; ein- und ausblendbar, „Ereignisse kopieren“; Warnungen braun, Fehler rot |
| Test-GUI | Wert an der Station ohne Leitstelle mit STARTDT: Hinweis „gespeichert, nichts gesendet“ |
| Test-GUI | Korrekturen aus der Prüfung: Datenpunkt wird auch ohne laufende Station geprüft (blockierte sonst den Start, Meldung nennt jetzt die IOA); Klicks in der Punkttabelle gehen nicht mehr verloren; nach Neustart der GUI zeigt die offene Seite wieder Ereignisse; Zustand nach erneutem Verbinden stimmt; Tabelle der Leitstelle zeigt höchstens 1000 Punkte; Download des Protokolls bricht in Firefox nicht mehr ab |
| Test-GUI | Rahmen im Klartext: Quittung nach Überlauf der Folgenummer richtig, unvollständiges Element behält den Kopf |
| Werkzeug | `wsl_ausprobieren.sh`: kein „detached HEAD“-Hinweis mehr beim Holen von lib60870 |
| Test | `tests/gui/test_frames.jl` (ctest `Julia.Frames`, nur Julia) mit Rahmen aus dem lib60870-Mitschnitt; `test_gui.sh` startet den Selbsttest und prüft Ergebnis und Protokoll |

## 0.7.0 (26.11.2026)

| Bereich | Änderung |
| --- | --- |
| Test-GUI | Bereich „Gegenstelle lib60870“: startet ein unverändertes lib60870-Beispiel (`simple_client`, `cs104_client_async`, `cs104_client_no_threads`) als Leitstelle gegen die GUI-Station auf 127.0.0.1; Ausgabe unter Ereignisse. Ordner beim Start: `gui.sh 8080 127.0.0.1 <lib60870-C>` |
| Test-GUI | Schutz: Host-Kopfzeile nur `localhost` oder IP-Adresse, `/api/` nur mit Kopfzeile `X-IEC104-GUI`, nur GET; die Station lauscht auf der Adresse der GUI (Standard 127.0.0.1) statt auf allen |
| Test-GUI | Zustände und Fehler auf Deutsch mit Hinweis (z. B. „niemand lauscht – Station gestartet?“, „erst STARTDT“, erlaubter Wertebereich); Wertebereich neben den Eingabefeldern; Typ einer IOA lässt sich nicht mehr ändern; keine doppelten Zeilen unter Ereignisse |
| Beispiele | `server.jl` und `hello_server` lauschen ohne Adressangabe nur auf 127.0.0.1 |
| Interop | `run_lib60870.sh` startet lib60870-Stationen (lauschen fest auf 0.0.0.0) nur mit `--mit-stationen` |
| Werkzeug | `wsl_ausprobieren.sh --mit-lib60870`: lib60870 v2.4.1 neben den Arbeitsordner holen und bauen, GUI-Aufruf mit lib60870 ausgeben |
| Test | `tests/gui/test_gui.sh` (ctest `Julia.Gui`, `Julia.GuiLib60870` im shared-Build) |

## 0.6.2 (25.11.2026)

| Bereich | Änderung |
| --- | --- |
| Paket | `beispiel.sh` konnte „connection closed, reason 3“ melden: Julia puffert die Ausgabe in eine Datei, „listening“ kam erst beim Ende der Station an, die Leitstelle verband sich zu spät. `server.jl` leert die Ausgabe jetzt sofort |
| Julia | `server.jl [port] [sekunden] [adresse]`: optionale Adresse; `beispiel.sh` startet die Station nur auf `127.0.0.1` und zeigt bei Fehlern Log und Portzustand der Station |

## 0.6.1 (25.11.2026)

| Bereich | Änderung |
| --- | --- |
| Build | Ohne installiertes GoogleTest lädt CMake GoogleTest 1.14.0 von GitHub (feste Prüfsumme, nur für die Tests); abschaltbar mit `IEC104_FETCH_GTEST=OFF` |
| Werkzeug | `wsl_ausprobieren.sh`: GoogleTest nicht mehr Pflicht; geht der Download nicht, Bau ohne Unit-Tests und Selbsttests über TCP, TLS und Umschaltung |
| Paket | `gui.sh [port] [adresse]`: mit `0.0.0.0` aus dem Windows-Browser über die WSL-Adresse erreichbar; `beispiel.sh` wartet bis zu 5 Minuten auf den ersten Julia-Start |

## 0.6.0 (25.11.2026)

| Bereich | Änderung |
| --- | --- |
| Interop | `iec104_interop_list`: Interoperabilitätsliste nach Abschnitt 9 für Rolle und Konfiguration, Markdown oder CSV; `docs/09_Interoperabilitaetsliste.md` für die Standardwerte, Test hält sie aktuell |
| Doku | API-Doku mit Doxygen (Ziel `doc`), öffentlicher Header ohne Warnungen (Test `Doc.NoDoxygenWarnings`); Typentabelle bei `iec104_object` repariert |
| Client | `iec104_client_read()`; Lesebefehl (102) jetzt mit Ursache 5 statt 6 (vorher von jeder Station abgelehnt) |
| Server | Eine Station ist über ihre Daten- oder Befehlspunkte bekannt: Stationen nur mit Befehlspunkten werden nicht mehr mit Ursache 46 abgelehnt, bekommen das Ende der Initialisierung und antworten auf eine Broadcast-Abfrage. Mit Befehlspunkten und leerem Prozessabbild gilt die Prüfung jetzt ebenfalls (andere Adressen: Ursache 46); nur ein Server ganz ohne Punkte nimmt jede Adresse an |
| Server | Broadcast-Abfrage ohne bekannte Station wird einmal mit der Broadcast-Adresse bestätigt (vorher keine Antwort) |
| Server | `iec104_server_set_options` prüft `cause_of_init` (≤ 127) und übernimmt bei Fehler nichts |
| Werkzeug | `iec104_interop_list`: exakte Zeitwerte, fehlende Optionswerte als Fehler, CSV mit BOM und Parametern in der Rollenspalte |
| Paket | Binärpaket mit `pruefen.sh`, `gui.sh`, `beispiel.sh` für Linux und WSL |
| Werkzeug | `tools/wsl_ausprobieren.sh`: Repo nach `~/src/iec104` holen, Voraussetzungen prüfen, fertige Library testen, bauen, alle Tests |
| Julia | `client_read` in `IEC104.jl` |

## 0.5.0 (25.11.2026)

| Bereich | Änderung |
| --- | --- |
| Interop | `tools/interop/run_lib60870.sh`: 8 Fälle gegen lib60870 mit und ohne TLS; Ergebnisse und Befunde in `docs/08_Interop.md` |
| Interop | Vorbereitung Integrationstest: Checkliste, Ablauf, Fehlerbilder, Vorlage `tools/interop/gegenstelle.conf` |
| TLS | Renegotiation durch die Gegenstelle wird gemeldet (`key renewal: renegotiation complete`) |
| Selbsttest | Client `--series-ioa`; `--switchover` auch gegen fremde Server; klare Meldung bei fehlendem ACTCON/ACTTERM |
| Tests | Referenzmitschnitt über TLS (`Capture.ForeignTlsServer`); Test-PKI auch mit RSA-Schlüsseln |
| Doku | README mit Schnellstart ohne Bauen, Feature-Liste, Tests, Test gegen lib60870 |
| Test-GUI | `examples/julia/gui/`: Oberfläche im Browser für Leitstelle und Station (Abfragen, Befehle mit Select/Execute, Werte, TLS, Ereignisse); nur Julia-Standardbibliothek |
| Julia | `IEC104.jl` um Befehle, Uhrzeit, Zählerabfrage, TLS, Log und Texte der Zustände erweitert |

## 0.4.0 (25.11.2026)

| Bereich | Änderung |
| --- | --- |
| Redundanz | Redundanzgruppen (`iec104_server_add_group`): eine aktive Verbindung je Gruppe, Umschaltung per STOPDT/STARTDT, Übernahme durch STARTDT auf einer zweiten Verbindung |
| Pufferung | Ereignispuffer je Gruppe: Ereignis bleibt bis zur Quittung, nach Abbruch oder Umschaltung erneut gesendet; Überlauf: älteste verwerfen oder ablehnen |
| Pufferung | ohne Gruppen: jede Verbindung puffert während STOPDT (`event_buffer_size`, `overflow` in `iec104_server_options`) |
| Zuordnung | neue Verbindungen nach IP-Adresse der Leitstelle; unbekannte Adressen werden abgewiesen |
| Betrieb | `iec104_server_get_group_stats`, `iec104_server_connection_group`; Log bei Übernahme und Überlauf |
| Konfiguration | Schlüssel `group`, `event_buffer_size`, `overflow` |
| Selbsttest | Server `--group`, `--buffer`, `--overflow`, `--broadcast`; Client `--switchover`; ctest `SelfTest.SwitchOver` |
| Festlegung | E10: Redundanzgruppen |
| Paket | fertig gebaute Library auf das Nötigste reduziert: `lib/libiec104.so.0`, Header, Lizenzen, Julia-Anbindung, Kurzanleitung |
| Julia | `examples/julia/IEC104.jl` (Anbindung per `ccall`), Client- und Server-Beispiel; Anleitung `docs/07_Julia.md` |

## 0.3.0 (25.11.2026)

| Bereich | Änderung |
| --- | --- |
| TLS | TLS 1.2/1.3 nach IEC 62351-3 mit OpenSSL 3.x: `iec104_tls_config`, `iec104_server_set_tls`, `iec104_client_set_tls` |
| TLS | gegenseitige Authentifizierung, Sperrliste, Name oder SHA-256-Fingerprint der Gegenstelle, Schlüssel mit Passwort |
| TLS | Key Update (1.3) und Renegotiation (1.2) nach Zeit, Session Resumption, Zertifikatswechsel zur Laufzeit |
| TLS | Callback `on_security`, Schließgrund `IEC104_CLOSE_TLS`, `iec104_*_get_tls_info` |
| Konfiguration | Schlüssel `tls`, `tls_*`; relative Pfade ab dem Verzeichnis der Datei |
| Selbsttest | Optionen `--tls*`; ctest auch über TLS; Test-PKI `tools/make_test_certs.sh` |
| Build | Option `IEC104_TLS` (Default an); `find_package(iec104)` zieht OpenSSL nach |
| Paket | zusätzlich fertig gebaute Library `iec104-<version>-linux-x86_64.zip` |
| Festlegung | E9: TLS-Handshake fällt unter t0 |

## 0.2.0 (25.11.2026)

| Bereich | Änderung |
| --- | --- |
| Betrieb | Log-Callback je Handle (`iec104_*_set_log`), Stufen Fehler bis Trace; Trace zeigt jede APDU als Hexdump |
| Betrieb | Statistik je Verbindung (`iec104_*_get_stats`): Rahmen, Oktette, Anfragen, Befehle, negative Antworten |
| Betrieb | Konfigurationsdatei `key = value` (`iec104_config_load`) |
| Einbindung | `cmake --install`, `find_package(iec104)`, Ziel `iec104::iec104`; statisch oder geteilt (`BUILD_SHARED_LIBS`, Preset `shared`) |
| Beispiele | `examples/hello_server.c`, `examples/hello_client.c`; Test baut sie gegen die installierte Library |
| Selbsttest | Optionen `--config`, `--log`, `--stats` |
| Doku | neu `docs/06_Anleitung.md`; docs/02–05 gestrafft |
| Festlegung | E8: kein interner Thread, Poll im Thread der Anwendung |

## 0.1.0 (25.11.2026)

Erste Version: Codec aller Typen, Zustandsmaschine der Verbindung, TCP, C-API, Abläufe der gesteuerten Station (Generalabfrage, Zählerabfrage, Uhrzeit, Befehle), Befehlsmodelle mit Select/Execute, maximale Befehlsverzögerung, Befehlsverfolgung am Client, Selbsttest-Programme.
