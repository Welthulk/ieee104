#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 SOPTIM AG
# SPDX-License-Identifier: LicenseRef-Proprietary
# Author: Udo Schmitz (SOPTIM AG)
# All rights reserved by SOPTIM AG.
# gui.sh – startet die Test-GUI (Leitstelle und Station im Browser).
#
# Aufruf: bash gui.sh [port] [adresse] [lib60870]
#   port      Default 8080
#   adresse   Default 127.0.0.1 (nur dieser Rechner). Unter WSL kommt der
#             Windows-Browser manchmal nicht an 127.0.0.1 der WSL heran; dann
#             "bash gui.sh 8080 0.0.0.0" und die angezeigte Adresse öffnen.
#             Achtung: die GUI hat keine Anmeldung und kann Befehle senden.
#   lib60870  Ordner lib60870-C mit gebauten Beispielen (build/examples), sonst
#             Umgebungsvariable IEC104_LIB60870, sonst wird gesucht: der Ordner
#             testgegenstelle/lib60870-C des Repos, in dem das Paket unter dist/ liegt
#             (gebaut, GPLv3, siehe testgegenstelle/LIESMICH.md), dann lib60870/lib60870-C
#             neben dem Paketordner und neben diesem Repo.
#             Dann kann die GUI deren Leitstellen-Beispiele gegen ihre Station starten.
# Beenden mit Strg-C. Der erste Start nach einer Julia-Installation dauert
# länger (Julia übersetzt einmalig).

# Ordner von lib60870 absolut machen, bevor in den Paketordner gewechselt wird.
LIB60870="${3:-${IEC104_LIB60870:-}}"
if [ -n "$LIB60870" ]; then
    DIR="$(cd "$LIB60870" 2>/dev/null && pwd)" || { echo "lib60870-Ordner fehlt: $LIB60870"; exit 1; }
    LIB60870="$DIR"
fi
cd "$(dirname "$0")" || exit 1
if [ -z "$LIB60870" ]; then
    for c in ../../testgegenstelle/lib60870-C ../lib60870/lib60870-C ../../../lib60870/lib60870-C; do
        if [ -d "$c/build/examples" ]; then
            LIB60870="$(cd "$c" && pwd)"
            break
        fi
    done
fi
PORT="${1:-8080}"
ADDR="${2:-127.0.0.1}"
command -v julia > /dev/null 2>&1 || { echo "Julia fehlt (bash pruefen.sh)"; exit 1; }
if [ "$ADDR" = 127.0.0.1 ]; then
    echo "Test-GUI startet. Im Browser öffnen: http://localhost:$PORT"
else
    IP="$(hostname -I 2>/dev/null | awk '{print $1}')"
    echo "Test-GUI startet auf $ADDR, von anderen Rechnern erreichbar: nur mit Zugangsschlüssel."
    echo "Die vollständige Adresse (…/?k=…) erscheint gleich; Rechner: ${IP:-<adresse dieses Rechners>}"
fi
echo "Bereit ist sie, sobald die Zeile \"IEC 104 Test-GUI ...\" erscheint (Strg-C beendet)."
if [ -n "$LIB60870" ]; then
    # Nach dem Kopieren über Windows fehlt manchmal das Ausführungsrecht.
    for p in "$LIB60870"/build/examples/*/*; do
        [ -f "$p" ] && [ ! -x "$p" ] && [ -w "$p" ] && chmod u+x "$p" 2>/dev/null
    done
    echo "Gegenstelle lib60870: $LIB60870"
else
    echo "Ohne lib60870 (Ordner als dritten Parameter angeben, siehe Kopf von gui.sh)."
fi
exec julia --startup-file=no julia/gui/iec104_gui.jl "$PORT" "$ADDR" ${LIB60870:+"$LIB60870"}
