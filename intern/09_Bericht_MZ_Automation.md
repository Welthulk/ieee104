# Bericht: Angebote von MZ Automation rund um IEC 60870-5-101/104

Stand: 30.11.2026 · Aufgabe: Angebote prüfen, was geht und was nicht, ob wir Produkte nutzen können · Grundlage: Herstellerseiten, GitHub, Paketregister, Quellarchiv lib60870 2.4.1 und eigene Läufe auf 127.0.0.1. Was nicht nachprüfbar war, ist mit **(ungeprüft)** markiert.

## Ergebnis in Kürze

| Frage | Antwort |
| --- | --- |
| Was bietet MZ Automation zu 101/104? | C-Library lib60870 (GPLv3 oder kommerziell), C#-Library lib60870.NET (GPLv3 oder kommerziell), CS103-Library (nur kommerziell), Secure-Authentication-Zusatz (nur kommerziell), 101/104 Test Tool (kommerziell, nur Windows). Kein Gateway, kein DNP3- oder Modbus-Produkt. |
| Ist lib60870-C technisch brauchbar? | Ja. CS101 und CS104, Master und Slave, 81 Typkennungen, Redundanzgruppen auf Serverseite, TLS über mbedTLS. Wird aktiv gepflegt (2.4.1 vom 15.07.2026). |
| Was fehlt oder ist schwach? | Kein OpenSSL, keine Wegeredundanz auf Clientseite, EC-Zertifikate scheitern in der Standardeinstellung, offene Robustheitsfehler (#205, #207), keine ABI-Zusage, GitHub nur als Spiegel. |
| Als Abhängigkeit im Produkt? | **Nein.** Unter GPLv3 ausgeschlossen (Repo-Regel). Eine kommerzielle Lizenz wäre möglich, Preis aber nur auf Anfrage. Für CS104 bringt sie nichts, was die eigene Library nicht schon hat. |
| Als Testgegenstelle? | **Ja, weiter wie bisher.** Getrennter Prozess, nicht gelinkt, GPL-Text und Quellen liegen bei. Den Testumfang erweitern (Befehle, Server-Beispiele auf 127.0.0.1). |
| Test Tool kaufen? | **Optional**, nur für manuelle Tests der Stationsseite unter Windows (Professional 499 EUR zzgl. USt.). Es läuft nur als Master und braucht das nicht mehr gepflegte .NET 6. Eine Testversion wird nicht angeboten. |
| Empfehlung | Eigene Library beibehalten. lib60870-C 2.4.1 bleibt externe Testgegenstelle. Kommerzielle Lizenz nur prüfen, wenn CS101 seriell, CS103 oder IEC 62351-5 gebraucht wird. |

## 1. Überblick der Produkte

| Produkt | Art | Lizenz | Plattform | Aktueller Stand | Quelle |
| --- | --- | --- | --- | --- | --- |
| lib60870 (C, C99) | Library CS101/CS104 | GPLv3 oder kommerziell | Linux, Windows, macOS/BSD, FreeRTOS, VxWorks, lwIP, FNET | v2.4.1, 15.07.2026 | GitHub Releases; Herstellerseite C-Library |
| Secure Authentication (IEC 60870-5-7:2013 / IEC 62351-5:2013) | Zusatz zu lib60870 | nur kommerziell, nicht quelloffen | wie lib60870 | Ausgaben 2023/2025 laut Hersteller „in progress“ | Herstellerseite C-Library |
| lib60870.NET (C#) | Library CS101/CS104 | GPLv3 oder kommerziell; CS103 nur kommerziell | .NET Standard 2.0 | v2.3.0, 25.03.2025, seitdem keine Commits | GitHub; NuGet |
| CS103 Source Code | Library IEC 60870-5-103 | nur kommerziell, als Quellcode | Sprache nicht angegeben | keine Versionsangabe | Herstellerseite CS103; FAQ |
| IEC 60870-5-101/104 Test Tool | GUI-Werkzeug, nur Master | kommerziell (Lite, Professional, Advanced) | Windows 10/11, .NET 6 | Benutzerhandbuch 1.4.8, 12.02.2026 | Herstellerseite Test Tool; Handbuch |
| libiec61850 | Library IEC 61850 | GPLv3 oder kommerziell | C99, mbedTLS | v1.6.2.1, 24.09.2026 | GitHub Releases |
| IEC 61850 Server Simulator | Werkzeug | kommerziell, 2.500 EUR zzgl. USt. | Windows | angekündigt 08/2024 | Herstellerseite |
| IED Configurator Lite | Werkzeug | kommerziell, 499 EUR zzgl. USt. | Windows 10/11 | um 101/104 erweiterbar (Auftragsarbeit) | Herstellerseite |
| TASE.2/ICCP (IEC 60870-6) | Library | kommerziell | C99 mit C/C++-, .NET- und Java-API | Release 07.04.2025, ohne Versionsnummer | Herstellerseite; Produktseite |
| Dienstleistungen | Beratung, Entwicklung, jährlicher Wartungsvertrag (M&S), Workshops auf Deutsch oder Englisch | Preis auf Anfrage | – | keine SLA oder Reaktionszeiten veröffentlicht | Services; FAQ |

Firma: MZ Automation GmbH, Merzhauser Str. 76A, 79100 Freiburg. Gegründet 2014 von Michael Zillgith, der lib60870 entwickelt. Die Mitarbeiterzahl ist nicht veröffentlicht.

Die GitHub-Organisation `mz-automation` hat 5 öffentliche Repos: libiec61850, lib60870 (608 Sterne), lib60870.NET, openiec61850 (seit 2018 inaktiv) und fledge-mqtt-publisher-south. Die kommerziellen Produkte liegen nicht auf GitHub.

Die Herstellerseiten verlinken veraltete Versionen: C-Library v2.3.2, .NET 2.2.0, IEC 61850 v1.5.3. Maßgeblich für Versionen ist GitHub.

## 2. lib60870-C im Detail: was geht, was nicht

### 2.1 Pflege und Sicherheit

| Punkt | Befund | Quelle |
| --- | --- | --- |
| Releases | 2.4.1 (15.07.2026), 2.4.0 (20.02.2026), 2.3.6 (29.05.2025), 2.3.5, 2.3.4, 2.3.3 (31.12.2024), 2.3.2 (30.12.2022) | GitHub releases.atom |
| Entwicklung | Branch v2.4_develop mit Commits bis 27.08.2026 (FCB-Fix in der Sicherungsschicht, CI für Sec-Auth und IEC 62351-3, Valgrind, CS103). Die genauen Commit- und Issue-Zahlen sind **(ungeprüft)**. | GitHub v2_4_develop.atom |
| Entwicklungsmodell | GitHub ist ein Spiegel ohne Schreibzugriff. Pull Requests werden ignoriert, Beiträge brauchen eine CLA. Entwickelt wird laut Commit-Texten intern auf Bitbucket (Schlussfolgerung). | README 2.4.1 |
| Sicherheitsrichtlinie | Unterstützt wird nur 2.4.0 und neuer. | SECURITY.md 2.4.1 |
| GitHub-Advisories | 5 Stück, 2 davon High (siehe nächste Tabelle) | GitHub Security Advisories |
| Behördliche Meldung | CISA ICSA-26-211-11 (30.07.2026) zu 2.4.0, CVE-2026-61893 und CVE-2026-63033, CVSS 6.5, empfiehlt 2.4.1 | cisa.gov |

| Advisory | Inhalt | Schwere | Behoben in |
| --- | --- | --- | --- |
| GHSA-75pr-rr3v-j6px | NULL-Dereferenzierung bei ungültigem C_TS_TA_1 | High 7.5 | 2.3.6 |
| GHSA-7v97-jmwv-w5j7 (CVE-2026-63033 laut OSV/CISA) | Heap-Überlesen in InformationObject_ParseObjectAddress | Moderate 6.5 | 2.4.1 |
| GHSA-g3w7-x5rx-83xm (CVE-2026-61893 laut CISA) | Überlesen um 1 Byte in TestCommand_getFromBuffer. Betrifft 2.4.0, ohne Anmeldung über TCP 2404 erreichbar. | Moderate 6.5 | 2.4.1 |
| GHSA-fc2j-39h7-c7v9 (CVE-2026-63659) | Umgehung des Certificate Pinning, nur im mbedTLS-2.x-Backend, wenn allowOnlyKnownCertificates=true und chainValidation=false. Das mbedTLS-3-Backend ist nicht betroffen. | High 7.4 | 2.4.1 |
| GHSA-f5xp-w6f3-vvrv (CVE-2026-16002) | Überlesen im Decoder für S_IT_TC_1 | Moderate 5.3 | 2.4.1 |

Weitere CVEs:

| CVE | Inhalt | Status |
| --- | --- | --- |
| CVE-2026-51219 | Heap-Überlauf in HighPriorityASDUQueue_hasUnconfirmedIMessages, Versionen 2.3.3–2.3.6, CVSS 7.5 | In NVD „Deferred“. Laut Issue #196 behoben; der Fix-Commit ist (ungeprüft). |
| CVE-2026-67873 | Heap-Überlauf beim Kodieren von FileSegment auf Serverseite, CVSS 9.8 | OSV nennt den Fix-Commit 083dc8e. Ob 2.4.0 oder 2.4.1 die behobene Version ist, bleibt unklar. 2.4.1 weist mehr als ein IO in Einzelobjekt-ASDUs zurück. |
| CVE-2021-45773 | NULL-Dereferenzierung in CS104_IPAddress_setFromString | veröffentlicht 14.01.2022 |
| CVE-2021-21778 | DoS in lib60870.NET 2.2.0 | veröffentlicht 25.08.2021 |

### 2.2 Funktionsumfang

| Bereich | Was geht | Was nicht geht |
| --- | --- | --- |
| Protokolle | CS101 seriell (symmetrisch und unsymmetrisch, FT1.2), CS104 Client und Server, private ASDU-Typen | CS103 nur kommerziell; IEC 62351-5 nur kommerziell und nur Ausgabe 2013 |
| Typkennungen | 81 Einträge (1–21, 30–41, 45–51, 58–64, 70, 81–87, 90–95, 100–107, 110–113, 120–127) einschließlich S_* und F_*; der Decoder deckt alle ab | – |
| Redundanz | Server mit 3 Modi: eine Gruppe (Standard, puffert auch ohne Client), je Verbindung eine Gruppe, mehrere Gruppen nach Client-IP | Client: keine Wegeredundanz und keine Umschaltung, eine Verbindung pro Gegenstelle; Neuverbinden muss die Anwendung erledigen |
| Dateiübertragung | nur CS101-Slave und CS104-Server, über die als veraltet markierte Plugin-Schnittstelle | keine Hilfs-API auf Master- oder Clientseite |
| Threads | Standard: 1 Listen-Thread und 1 Thread je Verbindung (Server) bzw. 1 Thread (Client), Callbacks laufen in diesen Threads. Ohne Threads: `CS104_Slave_tick`, ab 2.4.0 auch `CS104_Connection_run`. | – |
| APCI-Standardwerte | k=12, w=8, t1=15 s, t2=10 s, t3=20 s | t0=10 s statt des Normwerts 30 s |
| Speicher und Grenzen | Ringpuffer fester Größe, Ereignisqueue 100 und Hochprioritätsqueue 50 Einträge zu je etwa 256 B; bis 100 Clients; malloc austauschbar | volle Queue überschreibt den ältesten Eintrag ohne Fehlermeldung; zu große ASDUs werden nur mit Debug-Ausgabe verworfen |
| Zeit | CP56/24/16/32Time2a mit IV, SU und Sommerzeitbit; Protokolltimer monoton (ab 2.3.3) | nur UTC, Jahre 2000–2099; keine Zeitzonen- oder Sommerzeit-Umrechnung, keine Plausibilitätsprüfung |
| API und ABI | C, opake Handles, Callbacks | SOVERSION = volle Version 2.4.1, also keine ABI-Zusage; HAL-Symbole (Socket_*, Thread_*) werden exportiert; veraltete Funktionen bleiben in der API |
| Build | CMake und Make; Optionen BUILD_HAL, BUILD_COMMON, BUILD_EXAMPLES, BUILD_TESTS | CMake sucht nur nach `mbedtls-2.28*` und `mbedtls-3.6*` |

### 2.3 TLS

| Punkt | Befund |
| --- | --- |
| Backend | Nur mbedTLS, als Quellcode in `dependencies/`. 2.28.x kann TLS bis 1.2 und braucht für Session Resumption nach IEC 62351-3:2023 einen Patch. 3.6.x kann TLS 1.2 und 1.3. |
| OpenSSL | Nicht unterstützt. Issue #183 ist offen und hat keine Antwort des Maintainers. |
| mbedTLS 4.x | Nicht unterstützt. Issue #206 vom 23.11.2026 ist offen und unbeantwortet. |
| Lebenszyklus mbedTLS | 2.28.10 vom 24.03.2025 war der letzte 2.28-Release, danach kommen keine Fixes mehr. 3.6 LTS wird bis März 2027 gepflegt, 4.1 LTS bis März 2029. |
| Funktionen | Ketten- und Zeitprüfung, Pinning, CRL zur Laufzeit, Session Resumption (Standard 6 h), zeitgesteuerte Renegotiation (TLS 1.2), Mindest- und Höchstversion, minimale Schlüssellänge, maximale Zertifikatsgröße, Callback für Sicherheitsereignisse (28 Codes, nach IEC 62351-3/-100-3) |
| Lücken | Keine Prüfung von Hostname/SAN (`mbedtls_ssl_set_hostname(NULL)`), kein OCSP, kein PKCS#11/HSM, kein KeyUpdate-Auslöser für TLS 1.3 |
| EC-Zertifikate | `minKeyLengthInBits` ist standardmäßig 1024 und gilt für alle Schlüsseltypen. P-256 wird deshalb mit „insufficient key length“ abgelehnt. Wer den Wert senkt, schwächt auch die RSA-Prüfung. |
| Renegotiation | Das mbedTLS-3.6-Backend setzt `MBEDTLS_SSL_LEGACY_ALLOW_RENEGOTIATION`, erlaubt also Gegenstellen ohne RFC 5746. Das 2.28-Backend setzt LEGACY_NO_RENEGOTIATION. |

### 2.4 Offene Fehler in 2.4.1 (Auswahl)

| Issue | Inhalt | Im Code bestätigt |
| --- | --- | --- |
| #207 (24.11.2026) | Der Client ignoriert bei EAGAIN oder einem Teil-Schreibvorgang das Ergebnis von `Socket_write`, erhöht N(S) trotzdem und meldet Erfolg. Folge: Telegrammverlust und Folgefehler. | ja (`cs104_connection.c` 233–240, `MSG_DONTWAIT`) |
| #205 (27.10.2026) | Der Server nimmt U- und S-Formate mit LENGTH < 4 an und liest N(R) aus alten Pufferbytes. | ja (nur `msgSize >= 3`) |
| #199 | `HighPriorityASDUQueue_enqueue` kann nach einem Umlauf Einträge überschreiben. | nein |
| #198 | Die Dateitransaktion ist im Redundanzgruppen-Modus nicht an die auswählende Verbindung gebunden. | nein |
| #197 | Deadlock bei `IMasterConnection_close` aus dem ACTIVATED/DEACTIVATED-Ereignis | nein |
| #204, #202, #187 | CS101-Master verwirft FT1.2-Telegramme über 300 ms; Kompilierfehler mit `CONFIG_ALLOW_C_TS_NA_1_FOR_CS104=1`; Absturzmeldung (SIGSEGV) | nein |

Geprüft wurde nur Seite 1 der offenen Issues (25 von 55).

### 2.5 Testpraxis des Projekts

| Punkt | Befund |
| --- | --- |
| Unit-Tests | Eine Unity-Datei `tests/all_tests.c` mit 10.592 Zeilen und 131 Tests. Viele nutzen echte Sockets und `Thread_sleep`, hängen also vom Timing ab. Die Testserver binden 0.0.0.0, deshalb wurden sie hier nicht ausgeführt. |
| CI im Release 2.4.1 | 6 Bitbucket-Jobs (cmake/make × mbedTLS 2.28/3.6/ohne) auf Ubuntu 24.04. Unit-Tests laufen nur in 2 Jobs. Kein Sanitizer-Job, kein `-Werror`. |
| CI im Branch develop | Valgrind und Testmatrix seit 08/2026, noch nicht veröffentlicht. ASan ist dort nicht zu sehen. |
| Fuzzing | Kein Harness im Repo, kein OSS-Fuzz-Projekt. Die Advisories von 2026 stammen von externen Forschern, die mit libFuzzer und ASan gearbeitet haben. |

## 3. Weitere Bibliotheken und Werkzeuge

| Angebot | Was geht | Was nicht geht |
| --- | --- | --- |
| lib60870.NET 2.3.0 | Reines C#; CS101/CS104 Master und Slave, Redundanzgruppen, Dateiübertragung, TLS 1.3. 18 Beispiele, darunter Server mit Redundanz, mehreren Clients, Dateien und TLS. TLS über .NET SslStream, unter Linux also OpenSSL, unter Windows SChannel. Server hat `SetLocalAddress()`. NuGet-Paket lib60870.NET mit etwa 79.400 Downloads. | Seit 25.03.2025 ruht die Entwicklung. Die Sicherheitsfixes der C-Library von 2026 fehlen. 23 offene Issues, darunter Queue- und Ereignisfehler im Server (#35, #36, #38, #39) und erzwungenes TLS 1.0 (#33). Die Beispiele zielen auf .NET 6 und 8, beide ohne Support (Ende 12.11.2024 bzw. 10.11.2026). APCI-Standardwerte wie in C (t0=10 s). Die Lizenzangaben widersprechen sich: Dateiköpfe „GPLv3 or later“, csproj und NuGet „GPL-3.0-only“. |
| 101/104 Test Tool | GUI-Master für CS101 und CS104. Professional (499 EUR zzgl. USt.) mit TLS, Rohtelegrammen, Logging und Mitschnitten. Advanced (1.295 EUR zzgl. USt.) zusätzlich mit Python-Skripten und Kommandozeile (`IEC104TestTool.exe script.py`, Optionen `-l`, `-s`, `-o`). Export nach Excel/CSV. Baut auf lib60870.NET auf. | Nur Windows 10/11 mit .NET 6 (ohne Support), kein Linux. Nur Master, kann keine Station simulieren. Lite hat kein TLS und nur Einzelbefehle. Online-Aktivierung (ein Offline-Weg ist im Aktivierungsfenster erwähnt). Laufzeit der Lizenz (dauerhaft oder Abo) nicht angegeben. Keine Testversion. Skripte laufen unter IronPython (Doku 1.4.3); dass pytest und numpy deshalb nicht gehen, ist eine Schlussfolgerung **(ungeprüft)**. |
| CS103-Library | Master und Slave, unsymmetrisch seriell, Lieferung als Quellcode, Testlizenz auf Anfrage | nur kommerziell; Sprache und Version nicht angegeben |
| Secure Authentication | Challenge/Reply und Aggressive Mode, CS101 und CS104 (Ausgabe 2013) | nicht quelloffen; neue Ausgaben 2023/2025 ohne Termin |
| Gateway / Abbildung auf IEC 61850 | – | kein Produkt. Laut FAQ nur „using gateways and protocol converters“. |
| Python-, Julia-, Java-Bindings | – | keine offiziellen von MZ |
| Fremdprojekte auf Basis lib60870 | c104 (Fraunhofer FIT, GPLv3, PyPI 2.2.1 vom 23.04.2025, Wheels für CPython 3.7–3.13 manylinux x86_64): skriptbarer 104-Client und -Server. Fledge-Plugins south/north-iec104 (Apache-2.0, von RTE/Dianomic; north nennt sich selbst „proof of concept“). | nicht von MZ. c104 wurde hier nicht installiert und nicht getestet. j60870 (OpenMUC) ist nicht von MZ, Lizenz und Version **(ungeprüft)**. |
| Dienstleistungen | Beratung zu IEC 60870-5, Entwicklung, Workshops auf Deutsch | keine Preise, keine SLA |

Hinweis zur Unabhängigkeit: Test Tool, c104 und die Fledge-Plugins bauen alle auf lib60870 (C oder .NET) auf. Mehrere davon zu testen ersetzt keine unabhängige zweite Implementierung.

## 4. Lizenz und Nutzungsmöglichkeiten

Grundlagen:
- lib60870-C: Dateiköpfe „GPL-3.0-or-later“, COPYING ist der unveränderte GPLv3-Text ohne Zusatzerlaubnis nach §7. Die README erlaubt dual: GPLv3 oder kommerzielle Lizenz.
- Preise, Lizenzeinheit (Entwickler, Produkt, Gerät), Royalties und Vertragstext sind nicht veröffentlicht, nur „Request for quote“.
- Updates gibt es bei kommerzieller Lizenz nur mit laufendem jährlichem M&S-Vertrag über das Kundenportal (FAQ).

| Nutzung | Unter GPLv3 zulässig? | Kommerzielle Lizenz nötig? | Risiken |
| --- | --- | --- | --- |
| Gebaute Beispiele als externe Testgegenstelle (eigener Prozess, TCP), wie in `testgegenstelle/` | Ja. Aggregat nach GPLv3 §5, nicht gelinkt. COPYING und vollständiges Quellarchiv (identisch mit Upstream-Tag v2.4.1) liegen bei, damit sind §4 und §6 erfüllt. | Nein | Der Hersteller schreibt mehr, als die GPL verlangt: „Open Source Version (Non Commercial Use)“, „freely available for learning, evaluation, and research purposes“, „A valid license must be purchased to use the libraries in your project“. Die GPLv3 kennt keine Beschränkung auf nichtkommerzielle Nutzung. Ob diese Aussagen für die Testnutzung in einer Firma Bedeutung haben, sollte die Rechtsabteilung klären oder man fragt den Hersteller. |
| Weitergabe des Quell-Zips mit `testgegenstelle/` | Ja, wenn COPYING und Quellarchiv dabeibleiben. Innerhalb derselben Organisation ist das laut FSF-FAQ keine „Verbreitung“, an Dritte oder Auftragnehmer schon. | Nein | Welche Konzerngesellschaften als „dieselbe Organisation“ gelten, muss die Rechtsabteilung beurteilen. Neutralitätswerkzeuge dürfen Copyright- und Lizenzhinweise nie entfernen (§4). |
| Geänderte Beispiele (z. B. auf 127.0.0.1 gepatcht, TLS aktiviert) als Testgegenstelle | Ja | Nein | Nach §5(a) ist ein deutlicher Änderungshinweis Pflicht; Quellarchiv und Build-Notizen sind anzupassen. Mit TLS muss mbedTLS samt eigener Lizenz mitgeliefert werden. |
| lib60870.NET oder c104 als Testwerkzeug | Ja, wie Zeile 1 | Nein | .NET-Laufzeiten ohne Support; c104 kommt von Dritten |
| lib60870 im Produkt linken (statisch oder dynamisch) | Nein. Das ergäbe ein Gesamtwerk unter GPLv3 und verstößt gegen die Repo-Regel „keine GPL-Abhängigkeit“. | Ja | Kosten und Bedingungen unbekannt. Abhängigkeit von mbedTLS statt OpenSSL; mbedTLS 3.6 läuft im März 2027 aus. Kleiner Anbieter, ein Hauptentwickler. |
| Secure Authentication, CS103 | entfällt, nicht quelloffen | Ja | nur Ausgabe 2013; Preis auf Anfrage |
| Quellcode lesen, Verhalten als Black-Box-Referenz beobachten | Ja, die GPL regelt Kopieren und Verbreiten, nicht das Lernen von Protokollverhalten | Nein | Code oder Tabellen nicht übernehmen oder nah paraphrasieren (abgeleitetes Werk). Die bestehende Regel „nie Code übernehmen“ beibehalten. |
| Test Tool kaufen und nutzen | entfällt | Ja (Kauf) | Windows, .NET 6, Online-Aktivierung; Lizenzlaufzeit unbekannt |

Hinweis: Das ist keine Rechtsberatung. Die Zeilen 1–3 stützen sich auf den GPLv3-Text in `testgegenstelle/COPYING` und auf die GPL-FAQ der FSF (deren Auslegung).

Kleine Lücke in `testgegenstelle/LIESMICH.md`: Rechteinhaber (Michael Zillgith, MZ Automation GmbH), Upstream-URL, der Hinweis „unverändert“ und der Gewährleistungsausschluss fehlen dort. Die Lizenz verlangt das in der LIESMICH nicht zwingend, weil die Hinweise im Tarball erhalten sind.

## 5. Praxisprobe gegen die eigene Library

Aufbau: eigene Library 1.1.0 als Debug-Build mit GCC 11.5 und OpenSSL 3.5.9. lib60870 2.4.1 aus dem vorhandenen Build unter `third_party/lib60870/lib60870-C` neben dem Repo (ohne TLS und mit mbedTLS 3.6.8). Alles lief auf 127.0.0.1.

| Fall | Richtung | Ergebnis | Datum |
| --- | --- | --- | --- |
| 2: Grundablauf | lib60870 `simple_client` → eigener Server | bestanden: STARTDT_CON, M_EI_NA_1, GI mit ACTCON/ACTTERM, C_TS_TA_1 | 30.11.2026 |
| 6: TLS 1.3, gegenseitige Authentisierung, RSA | `tls_client` → eigener TLS-Server | bestanden: TLS_AES_128_GCM_SHA256, 2 Verbindungen nacheinander, GI, C_CS_NA_1 angenommen. C_SC_NA_1 an IOA 5000 negativ (Ursache 7), weil IOA 5000 im Selbsttest-Server ein Sollwert ist. | 30.11.2026 |
| 7: TLS mit EC P-256 | `tls_client` → eigener TLS-Server | Abweichung der Gegenstelle: lib60870 meldet „insufficient key length“ | 30.11.2026 |
| 8: abgelaufenes Beispielzertifikat (seit 2022) | `tls_client` → eigener TLS-Server | eigener Server lehnt korrekt ab („certificate has expired“) | 30.11.2026 |
| Julia-GUI | `simple_client` und `cs104_client_async` → GUI-Station | bestanden; Selbsttest der GUI 27/27 | 30.11.2026 |
| 1: Grundablauf | eigener Client → `cs104_server` | bestanden: GI mit 14 Objekten, Uhrzeit bestätigt, Zählerabfrage mit Ursache 44, TESTFR im Leerlauf, STOPDT | 25.11.2026 (Lauf des Nutzers) |
| 3: Redundanz | eigener Client → `cs104_redundancy_server` | Umschaltung lückenlos (14/14). GI meldet „keine Beendigung“, weil das Beispiel ACTTERM mit Typkennung 0 sendet. | 25.11.2026 |
| 4/5: TLS 1.2 und 1.3 | eigener Client → `tls_server` | TLS 1.2 mit Renegotiation alle 2 s funktioniert; gleiche ACTTERM-Abweichung | 25.11.2026 |

Ergänzend: ein eigener libFuzzer-Lauf (ASan und UBSan, exakt bemessener Heap-Puffer) gegen den ASDU-Decoder von 2.4.1 verarbeitete 43,6 Mio. Eingaben in 180 s ohne Absturz und ohne ASan-Meldung. Das Muster aus Issue #200 führt in 2.4.1 zu keinem Überlesen. UBSan meldet einen Funktionszeiger-Aufruf mit falschem Typ in `InformationObject_destroy`: formal undefiniertes Verhalten, auf üblichen ABIs harmlos.

Die Läufe vom 30.11.2026 wurden nicht unabhängig wiederholt. Die Protokolle liegen vor.

| Nicht abgedeckt oder eingeschränkt | Ursache |
| --- | --- |
| ~~Stationsfälle 1, 3, 4, 5 nicht wiederholt~~ – erledigt in 1.1.3: Stationen per Patch nur auf 127.0.0.1, Fälle laufen automatisch; am 30.11.2026 gegen den aktuellen Stand bestanden (3–5 mit bekannter ACTTERM-Abweichung) | – |
| ACTTERM mit Typ 0 | Fehler in den Beispielen `tls_server.c` und `cs104_redundancy_server.c`, nicht in der Library und nicht in der eigenen Library (`simple_server.c` macht es richtig) |
| Positive Befehlsausführung (C_SC/C_DC/C_SE mit ACTCON+/ACTTERM), Select/Execute, Befehle mit Zeitmarke, C_RD_NA_1 | In `simple_client` ist der Befehlscode per `#if 0` abgeschaltet; `iec104_selftest_client --foreign` sendet keine Befehle |
| k/w-Fenster, t1/t2 gegen fremden Stack, mehrere Clients (`multi_client_server`), `cs104_server_no_threads`, `cs104_client_no_threads` | nicht in den Testskripten enthalten |
| TLS 1.0/1.1, Resumption-Patch mit mbedTLS 2.28 | vorhandener TLS-Build nutzt nur mbedTLS 3.6.8 |
| `testgegenstelle/` | enthält nur 3 Clients ohne TLS, also keine Server- oder TLS-Gegenstelle |
| Dateiübertragung, CS101 | gehören nicht zum Umfang der eigenen Library; höchstens ein Negativtest mit Ursache 44 gegen `cs104_server_files` |
| Beispielfehler `simple_client.c` Zeile 129–130 | argv[4] überschreibt den Remote-Port statt des lokalen Ports |
| Auffälligkeit im eigenen Repo (behoben) | `Interop.Lib60870` wurde beim ersten CMake-Lauf nicht registriert: die Option `IEC104_BUILD_EXAMPLES` wurde erst nach ihrer Abfrage definiert |

## 6. Vergleich mit der eigenen Library

| Merkmal | lib60870-C 2.4.1 | Eigene Library 1.1.0 |
| --- | --- | --- |
| Umfang | CS101 und CS104, Master/Client und Slave/Server | nur CS104, Client und Server |
| Typkennungen | 81 einschließlich S_* und F_* | 59 |
| Dateiübertragung | nur Serverseite | nein (F_* mit Ursache 44) |
| Redundanz Server | 3 Modi | Redundanzgruppen (Ed. 2) |
| Redundanz Client | keine | Wegeredundanz bis 4 Wege |
| TLS-Backend | mbedTLS 2.28 (ohne Support) oder 3.6 (bis 03/2027) | OpenSSL 3.x |
| TLS-Prüfungen | Kette, Pinning, CRL; kein Hostname/SAN, kein OCSP | Name/Fingerprint, KeyUpdate, Renegotiation, Resumption, Zertifikatswechsel zur Laufzeit |
| EC-Zertifikate | Standard lehnt P-256 ab | unterstützt |
| Threads | 1 Thread je Verbindung oder Tick-Modus ohne Threads | keine eigenen Threads, Poll im Thread der Anwendung |
| Grenzen und Überlauf | 100 Verbindungen; Queue 100/50 × 256 B, überschreibt still | Standard 16 Verbindungen, Gegendruck, wählbare Überlaufstrategie |
| t0 Standard | 10 s | 30 s (Norm) |
| Tests | Unity, 131 Tests; kein Fuzzing, kein Sanitizer in der Release-CI | GoogleTest, ASan/UBSan, clang-tidy, 5 libFuzzer-Ziele, Interop |
| API/ABI | C, SOVERSION = volle Version, HAL-Symbole exportiert | stabile C-API, SONAME `.so.1` |
| Bindings | keine offiziellen (c104 von Dritten) | Julia |
| Lizenz | GPLv3 oder kommerziell | proprietär, Header Apache-2.0 |
| Offene Robustheitsfehler | #205, #207, #199, #197 | – |

Fazit: lib60870-C hat den größeren Protokollumfang (CS101, Dateiübertragung, Secure Authentication als Zusatz). Bei CS104 deckt die eigene Library alles Nötige ab und ist bei Client-Redundanz, TLS-Backend, Grenzen und Testtiefe weiter.

## 7. Empfehlung und nächste Schritte

1. **Keine MZ-Library als Produktabhängigkeit.** Die eigene Library bleibt Basis für CS104.
2. **lib60870-C 2.4.1 als externe Testgegenstelle behalten.** Keine Version unter 2.4.0 einsetzen und Advisories auf GitHub und bei CISA beobachten.
3. **Stationsfälle wieder automatisierbar machen** (erledigt in 1.1.3 mit dem Patch auf 127.0.0.1): entweder ein privater lib60870-Build mit `CS104_Slave_setLocalAddress(slave, "127.0.0.1")` und Änderungshinweis nach GPLv3 §5(a), oder eine Ausführung in einem isolierten Netz-Namespace. Die Entscheidung liegt beim Nutzer. Danach die Fälle 1, 3, 4 und 5 gegen den aktuellen Stand wiederholen.
4. **Testlücken schließen:**
   - `iec104_selftest_client --foreign` optional C_SC_NA_1 an IOA 5000 senden lassen.
   - IOA 5000 im TLS-Selbsttest-Server als Einzelbefehl anlegen.
   - `multi_client_server`, `cs104_server_no_threads` und `cs104_client_no_threads` aufnehmen.
5. **CMake-Reihenfolge korrigieren:** erledigt am 30.11.2026 – `option(IEC104_BUILD_EXAMPLES …)` steht jetzt bei den übrigen Optionen; `Interop.Lib60870` wird schon beim ersten Konfigurieren registriert.
6. **`testgegenstelle/LIESMICH.md` nicht um Rechteinhaber und Hersteller ergänzen:** Der Ordner geht ins öffentliche Repo, dort gilt die Neutralitätsregel (keine Herstellernamen). Die Lizenz- und Urheberhinweise bleiben vollständig im Quellarchiv und in `COPYING` erhalten; das genügt nach Abschnitt 4. Ergänzen lässt sich neutral nur „unverändert, Stand Tag v2.4.1“.
7. **Rechtsabteilung oder Hersteller fragen**, ob die Herstelleraussagen „Non Commercial Use“ und „learning, evaluation, and research purposes“ die Testnutzung in der Firma berühren.
8. **Test Tool nur bei Bedarf** an manuellen Windows-Tests der Stationsseite: zuerst Laufzeit der Lizenz, Offline-Aktivierung, Unterstützung über .NET 6 hinaus und eine Testmöglichkeit anfragen. Für automatisierte Linux-Tests ist es ungeeignet.
9. **Kommerzielles Angebot nur einholen**, wenn CS101 seriell, CS103 oder IEC 62351-5 gefordert wird. Dann Lizenzeinheit, Quellrechte, M&S-Bedingungen, Weitergabe an Endkunden und Pläne zu mbedTLS 4.x bzw. OpenSSL schriftlich klären.
10. **Optional:** Beratung oder Workshop bei MZ als Zweitmeinung zu den offenen Normfragen N1–N13.

## Quellen

Webquellen (abgerufen 30.11.2026):
- https://www.mz-automation.de/ , /products/ , /services/ , /about-us/
- https://www.mz-automation.de/faq/ (dateModified 30.06.2026)
- https://www.mz-automation.de/iec60870-5-101-iec-104-c-code-library/ (dateModified 30.06.2026; /communication-protocols/iec-60870-5-101-104-c-source-code-library/ leitet hierher um)
- https://www.mz-automation.de/iec60870-5-101-iec-104-c-net-code-library/ (dateModified 30.06.2026)
- https://www.mz-automation.de/iec60870-5-101-104-iec-test-tool/
- https://support.mz-automation.de/doc/iec60870_test_client/latest/user_guide/user_guide.html (Version 1.4.8, 12.02.2026)
- https://support.mz-automation.de/doc/iec60870_test_client/latest/python_api/ (Version 1.4.3)
- https://www.mz-automation.de/iec-60870-5-cs-103-protocol-library/
- https://www.mz-automation.de/iccp-protocol-library-tase-2-iec60870-6/
- https://www.mz-automation.de/iec-61850-server-simulator/ ; https://www.mz-automation.de/custom-iec-61850-configurator/
- https://www.mz-automation.de/13217/lib60870-enhanced-security-iec-62351-3/ (27.02.2026)
- https://www.mz-automation.de/13427/iec-60870-5version2-4-1update/ (16.07.2026)
- https://www.mz-automation.de/13479/gplv3-vs-commercial-license/ (27.08.2026)
- https://github.com/orgs/mz-automation/repositories
- https://github.com/mz-automation/lib60870 (releases.atom, commits/master.atom, commits/v2.4_develop.atom, Issues #183, #196, #197–#207)
- https://github.com/mz-automation/lib60870/security/advisories (GHSA-75pr-rr3v-j6px, GHSA-7v97-jmwv-w5j7, GHSA-g3w7-x5rx-83xm, GHSA-fc2j-39h7-c7v9, GHSA-f5xp-w6f3-vvrv)
- https://www.cisa.gov/news-events/ics-advisories/icsa-26-211-11 (30.07.2026)
- https://services.nvd.nist.gov/rest/json/cves/2.0?cveId=CVE-2026-51219
- https://api.osv.dev/v1/vulns/CVE-2026-63033 , CVE-2026-67873 , CVE-2021-45773 , CVE-2021-21778
- https://github.com/mz-automation/lib60870.NET (README, CHANGELOG 2.3.0, lib60870.csproj, Issues)
- https://www.nuget.org/packages/lib60870.NET/ ; https://azuresearch-usnc.nuget.org/query?q=lib60870
- https://github.com/mz-automation/libiec61850/releases.atom (1.6.2.1, 24.09.2026)
- https://raw.githubusercontent.com/Mbed-TLS/mbedtls/development/BRANCHES.md ; https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-2.28.10
- https://dotnetcli.blob.core.windows.net/dotnet/release-metadata/releases-index.json
- https://pypi.org/pypi/c104/json (2.2.1, 23.04.2025)
- https://github.com/fledge-iot/fledge-south-iec104 ; https://github.com/fledge-iot/fledge-north-iec104 ; https://github.com/fledge-power/fledgepower-filter-iec104topivot
- https://www.gnu.org/licenses/gpl-faq.html

Lokale Dateien:
- `testgegenstelle/lib60870-2.4.1-quellen.tar.gz` (README.md, CHANGELOG, SECURITY.md, bitbucket-pipelines.yml, lib60870-C/CMakeLists.txt, src/, examples/, tests/all_tests.c; inhaltlich identisch mit Upstream-Tag v2.4.1)
- `testgegenstelle/LIESMICH.md` und `COPYING`
- `docs/08_Interop.md` (Stand 26.11.2026)
- `docs/09_Interoperabilitaetsliste.md`
- `README.md` (Version 1.1.0)
- `CMakeLists.txt` (Zeilen 272–278, 337, 396–408)
- `tools/make_package.sh` (Zeile 50)
- `build/debug/interop/` (Protokolle der Stationsfälle vom 25.11.2026)
- `third_party/lib60870/lib60870-C/` neben dem Repo (Build v2.4.1, `build/`, `build-tls/` mit mbedTLS 3.6.8)
- Arbeitsdateien vom 30.11.2026 (Protokolle der Fälle 2, 6, 7, 8; Fuzz-Harness für den ASDU-Decoder von 2.4.1): temporär, nicht aufbewahrt
