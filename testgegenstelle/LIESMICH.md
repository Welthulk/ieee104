# Testgegenstelle lib60870 (fremde Software, GPLv3)

Dieser Ordner enthält fünf gebaute Beispielprogramme der Bibliothek lib60870 (Version 2.4.1):

- Die drei Leitstellen startet die Test-GUI als **fremde Leitstelle** gegen ihre eigene Teststation (Reiter „Station und lib60870“, Selbsttest Schritt 27).
- Die zwei Stationen nutzt der Interop-Test `tools/interop/run_lib60870.sh` als **fremde Station** für die eigene Leitstelle.

| Datei | Inhalt |
| --- | --- |
| `lib60870-C/build/examples/cs104_client/simple_client` | verbindet, STARTDT, Generalabfrage, Testbefehl, endet nach etwa 9 s |
| `lib60870-C/build/examples/cs104_client_async/cs104_client_async` | bleibt verbunden, Generalabfrage alle 10 s |
| `lib60870-C/build/examples/cs104_client_no_threads/cs104_client_no_threads` | bleibt verbunden, nur STARTDT |
| `lib60870-C/build/examples/cs104_server/cs104_server` | Station auf 127.0.0.1:2404, **geändert** (s. u.) |
| `lib60870-C/build/examples/cs104_redundancy_server/cs104_redundancy_server` | Station mit Redundanzgruppen auf 127.0.0.1:2404, **geändert** (s. u.) |
| `lib60870-nur-127.0.0.1.patch` | die Änderung |
| `COPYING` | Lizenz: GNU General Public License, Version 3 |
| `lib60870-2.4.1-quellen.tar.gz` | vollständige, unveränderte Quellen genau dieses Stands (Tag v2.4.1) |
| `SHA256SUMS` | Prüfsummen aller Dateien: `sha256sum -c SHA256SUMS` in diesem Ordner |

## Änderung

Am 30.11.2026 geändert: Die Stations-Beispiele lauschen nur auf `127.0.0.1` statt auf `0.0.0.0` (alle Netzwerkschnittstellen). Sie melden das beim Start mit „listening on 127.0.0.1 only (changed for local tests)“. Der Patch ändert nur diese eine Zeile in den sechs Stations-Beispielen (`cs104_server`, `cs104_redundancy_server`, `cs104_server_no_threads`, `cs104_server_files`, `multi_client_server`, `tls_server`) und setzt dort einen Änderungshinweis. Die Leitstellen sind unverändert.

## Abgrenzung

- lib60870 ist **nicht Teil der IEC-104-Library**. Die Library linkt nichts davon und enthält keinen Code daraus; das Binärpaket `iec104-…-linux-x86_64.zip` enthält diesen Ordner nicht.
- Die Programme laufen nur als eigene Prozesse, ausschließlich zum Testen.
- Für sie gilt die GPLv3 (`COPYING`). Wer sie weitergibt, gibt `COPYING`, das Quellarchiv und den Patch mit.

## Verwendung

`gui.sh` findet den Ordner selbst, wenn das Binärpaket unter `dist/` dieses Repos liegt; beim Start steht dann „Gegenstelle lib60870: …/testgegenstelle/lib60870-C“. Sonst den Ordner angeben:

```bash
bash gui.sh 8080 127.0.0.1 <repo>/testgegenstelle/lib60870-C
```

Interop-Test (eigene Leitstelle gegen die Stationen und umgekehrt, ohne TLS); `ctest` startet ihn als `Interop.Lib60870`:

```bash
tools/interop/run_lib60870.sh testgegenstelle/lib60870-C build/debug
```

## So gebaut

Linux x86-64, Release, ohne TLS, Programme gestrippt; sie brauchen nur die C-Laufzeit (glibc ab 2.34).

```bash
tar xzf lib60870-2.4.1-quellen.tar.gz
git -C lib60870-2.4.1 init -q        # eigenes Repo: sonst wendet git apply in einem umgebenden Repo nichts an
git -C lib60870-2.4.1 apply "$PWD/lib60870-nur-127.0.0.1.patch"
grep -rl "listening on 127.0.0.1 only" lib60870-2.4.1/lib60870-C/examples | wc -l   # muss 6 sein
cmake -S lib60870-2.4.1/lib60870-C -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target simple_client cs104_client_async cs104_client_no_threads \
    cs104_server cs104_redundancy_server
strip build/examples/cs104_client/simple_client build/examples/cs104_*/cs104_*
```
