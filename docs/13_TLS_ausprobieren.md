# TLS ausprobieren

Stand: 30.11.2026 · für die Test-GUI ab Version 1.1.0 · Dauer etwa 15 Minuten · Begriffe: `docs/10_Glossar.md` · Technik: `docs/06_Anleitung.md`, Abschnitt 7

Ohne TLS gehen IEC-104-Telegramme im Klartext über das Netz: Jeder auf dem Weg kann mitlesen und Befehle einschleusen. Mit TLS (IEC 62351-3) laufen dieselben Telegramme verschlüsselt, und beide Seiten weisen sich mit einem Zertifikat aus. Diese Anleitung spielt das auf einem Rechner durch: Die Teststation der GUI und ihre Leitstelle sprechen TLS miteinander. Danach probiert man aus, was abgelehnt werden muss.

Alles läuft auf diesem Rechner (127.0.0.1). Es wird nichts am Netz oder an der Firewall geändert.

## Die Begriffe in fünf Zeilen

| Begriff | Was es ist | Im Test |
| --- | --- | --- |
| CA | die Stelle, die Zertifikate ausstellt; wer ihr vertraut, nimmt jedes von ihr unterschriebene Zertifikat an | `ca.pem` |
| Zertifikat | Ausweis einer Seite: Name, öffentlicher Schlüssel, Gültigkeit, Unterschrift der CA | `server.pem` (Station), `client.pem` (Leitstelle) |
| Schlüssel | geheimer Teil zum Zertifikat; verlässt nie den Rechner | `server.key`, `client.key` |
| Sperrliste (CRL) | Liste der Zertifikate, die die CA vor Ablauf zurückgezogen hat | `crl.pem` |
| Name | wer im Zertifikat steht; die Leitstelle prüft, ob es die Station ist, die sie anwählen wollte | `localhost`, `127.0.0.1` |

Beide Seiten prüfen sich gegenseitig: Die Station nimmt nur Leitstellen mit einem Zertifikat ihrer CA an, die Leitstelle nur die Station mit dem erwarteten Namen.

## 1. Test-Zertifikate erzeugen

Im Terminal (unter Windows im WSL-Fenster), im Ordner des Repos:

```bash
bash tools/make_test_certs.sh ~/iec104-tls
ls ~/iec104-tls
```

| Datei | Wofür |
| --- | --- |
| `ca.pem` | Test-CA: beide Seiten vertrauen ihr |
| `server.pem`, `server.key` | Station, Name `localhost` und `127.0.0.1` |
| `client.pem`, `client.key` | Leitstelle |
| `crl.pem` | Sperrliste, enthält `revoked.pem` |
| `foreign.pem`, `revoked.pem`, `expired.pem` (je mit `.key`) | für die Gegenprobe in Schritt 5 |

Nur für Tests: Die Schlüssel sind nicht mit einem Passwort geschützt. Nie für eine echte Anlage verwenden.

`openssl` muss installiert sein (`openssl version`), meist ist es das schon.

## 2. GUI starten

```bash
bash testumgebung.sh
```

Im Browser `http://localhost:8080` öffnen (Einzelheiten: `docs/12_Manueller_Test_GUI.md`, Vorbereitung).

In allen Feldern unten darf `~` für den eigenen Home-Ordner stehen. Bei einem Tippfehler meldet die GUI sofort „TLS: Datei … nicht gefunden“.

## 3. Station mit TLS starten

Reiter **„Station und lib60870“**:

| Nr | Feld | Eintrag |
| --- | --- | --- |
| 3.1 | Port | `19998` (Standardport mit TLS) |
| 3.2 | „TLS der Station“ aufklappen, Haken **TLS** | gesetzt |
| 3.3 | CA (PEM) | `~/iec104-tls/ca.pem` |
| 3.4 | Zertifikat | `~/iec104-tls/server.pem` |
| 3.5 | Schlüssel | `~/iec104-tls/server.key` |
| 3.6 | Sperrliste | `~/iec104-tls/crl.pem` |
| 3.7 | Datenpunkt | z. B. Typ 13, IOA 100, Wert 42.5, „Anlegen / senden“ |
| 3.8 | **Starten** | unter „Telegramme und Ereignisse“: `Station: lauscht auf 127.0.0.1:19998, gemeinsame Adresse 1 (TLS)` |

## 4. Leitstelle mit TLS verbinden

Reiter **„Prüfstand (Leitstelle)“**:

| Nr | Feld | Eintrag |
| --- | --- | --- |
| 4.1 | Adresse, Port | `127.0.0.1`, `19998` |
| 4.2 | „Timer, Fenster, Befehle, TLS“ aufklappen, Haken **TLS** | gesetzt |
| 4.3 | CA (PEM) | `~/iec104-tls/ca.pem` |
| 4.4 | Zertifikat | `~/iec104-tls/client.pem` |
| 4.5 | Schlüssel | `~/iec104-tls/client.key` |
| 4.6 | Name der Gegenstelle | leer lassen: geprüft wird dann die Adresse aus 4.1 |
| 4.7 | **Verbinden** (Haken „nach dem Verbinden STARTDT und Generalabfrage“) | siehe unten |

Erwartet unter „Telegramme und Ereignisse“:

```text
Leitstelle: verbinde mit 127.0.0.1:19998, Station 1 (TLS), danach STARTDT und Generalabfrage
TLS 1: TLS established: TLSv1.3, TLS_AES_128_GCM_SHA256, peer CN=localhost
```

Danach steht der Wert 42.5 im Prozessabbild, wie ohne TLS. Für die Bedienung ändert sich nichts.

## 5. Gegenprobe: das muss abgelehnt werden

Nach jedem Fall „Trennen“, dann die Felder aus Schritt 4 wieder zurücksetzen.

| Fall | Änderung in Schritt 4 | Meldung der Station | Meldung der Leitstelle |
| --- | --- | --- | --- |
| fremde CA | Zertifikat `foreign.pem`, Schlüssel `foreign.key` | `peer certificate rejected: unable to get local issuer certificate` | `TLS error: tlsv1 alert unknown ca` |
| gesperrt | `revoked.pem`, `revoked.key` | `peer certificate rejected: certificate revoked` | `TLS error: ssl/tls alert certificate revoked` |
| abgelaufen | `expired.pem`, `expired.key` | `peer certificate rejected: certificate has expired` | `TLS error: ssl/tls alert certificate expired` |
| falscher Name | Name der Gegenstelle `andere-station.example` | `TLS handshake failed: ssl/tls alert bad certificate` | `peer certificate rejected: hostname mismatch` |
| ohne TLS | Haken TLS weg | `TLS handshake failed: wrong version number` | – (Verbindung geht sofort zu) |

In keinem Fall kommt die Leitstelle in Betrieb, es gibt keine Werte.

Bei den ersten drei Fällen meldet die Leitstelle zuerst kurz `TLS established` und erst danach den Fehler. Das ist bei TLS 1.3 so: Die Station prüft das Zertifikat der Leitstelle erst, wenn die Leitstelle ihren Teil schon abgeschlossen hat. Telegramme gehen in dieser Zeit nicht durch.

Die Nummer hinter „TLS“ ist die Nummer der Verbindung. Leitstelle und Station zählen jeweils für sich ab 1; welche Seite gemeint ist, zeigt der Text der Meldung (siehe Tabelle).

## 6. Von außen nachsehen (optional)

`openssl` kann selbst eine TLS-Verbindung zur laufenden Station aufbauen und zeigt, was ausgehandelt wurde:

```bash
openssl s_client -connect 127.0.0.1:19998 -CAfile ~/iec104-tls/ca.pem \
    -cert ~/iec104-tls/client.pem -key ~/iec104-tls/client.key < /dev/null
```

| Zeile in der Ausgabe | Bedeutung |
| --- | --- |
| `subject=CN=localhost` | Zertifikat der Station |
| `New, TLSv1.3, Cipher is TLS_AES_128_GCM_SHA256` | ausgehandelte Version und Verschlüsselung |
| `Verify return code: 0 (ok)` | Zertifikat der Station passt zur CA |

## 7. Gegen eine echte Station

Statt der Test-Zertifikate kommen die Dateien vom Betreiber der Station. Erfragen (siehe auch `docs/11_Test_gegen_Station.md`, Abschnitt 2):

| Was | Feld im Prüfstand |
| --- | --- |
| CA, die die Station ausgestellt hat | CA (PEM) |
| Zertifikat und Schlüssel für die Leitstelle, von einer CA, der die Station vertraut | Zertifikat, Schlüssel |
| Name der Station im Zertifikat, wenn er nicht die angewählte Adresse ist | Name der Gegenstelle |
| Port (meist 19998) | Port |

Alle Dateien im PEM-Format (Text, beginnt mit `-----BEGIN`). Ein Schlüssel mit Passwort geht über die Library (`key_password`, `docs/06_Anleitung.md`, Abschnitt 7), nicht über die GUI.

## Fehler und Abhilfe

| Meldung | Ursache | Abhilfe |
| --- | --- | --- |
| `TLS: Datei „…“ nicht gefunden` | Tippfehler im Pfad | Pfad mit `ls` prüfen |
| `TLS error: tlsv1 alert unknown ca` | die Station kennt die CA der Leitstelle nicht | Zertifikat von der CA der Station verwenden |
| `peer certificate rejected: unable to get local issuer certificate` | falsche CA eingetragen | CA-Datei der Gegenseite eintragen |
| `peer certificate rejected: hostname mismatch` | Name im Zertifikat passt nicht zur Adresse | „Name der Gegenstelle“ auf den Namen im Zertifikat setzen |
| `TLS handshake failed: wrong version number` | eine Seite spricht ohne TLS | TLS auf beiden Seiten einschalten, Port prüfen |
| `certificate has expired` | Zertifikat abgelaufen oder Uhr des Rechners falsch | Datum prüfen (`date`), neues Zertifikat |
