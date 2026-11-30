#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 SOPTIM AG
# SPDX-License-Identifier: LicenseRef-Proprietary
# Author: Udo Schmitz (SOPTIM AG)
# All rights reserved by SOPTIM AG.
# testumgebung.sh – startet die Test-GUI (Prüfstand, Teststation, Selbsttest) aus diesem Repo.
#
# Aufruf: bash testumgebung.sh [port] [adresse] [lib60870]
#   port      Default 8080
#   adresse   Default 127.0.0.1 (nur dieser Rechner); unter WSL, wenn der
#             Windows-Browser nicht durchkommt: 0.0.0.0
#   lib60870  Ordner lib60870-C; Default: testgegenstelle/lib60870-C dieses Repos
#
# Nimmt das neueste fertig gebaute Paket unter dist/: einen entpackten Ordner
# iec104-<version>-linux-x86_64 oder das gleichnamige Zip, das dann nach
# build/testumgebung/ entpackt wird. Danach im Browser http://localhost:<port>
# öffnen; beenden mit Strg-C.

set -u
ROOT="$(cd "$(dirname "$0")" && pwd)"
PORT="${1:-8080}"
ADDR="${2:-127.0.0.1}"
LIB60870="${3:-${IEC104_LIB60870:-}}"
WORK="$ROOT/build/testumgebung"

# Neueste Version unter dist/, als Ordner oder als Zip.
VERSION="$(
    for p in "$ROOT"/dist/iec104-*-linux-x86_64 "$ROOT"/dist/iec104-*-linux-x86_64.zip; do
        [ -e "$p" ] || continue
        n="$(basename "$p" .zip)"
        n="${n#iec104-}"
        echo "${n%-linux-x86_64}"
    done | sort -V | tail -n 1
)"
if [ -z "$VERSION" ]; then
    echo "Kein fertig gebautes Paket unter $ROOT/dist/ (iec104-<version>-linux-x86_64)." >&2
    exit 1
fi
NAME="iec104-$VERSION-linux-x86_64"

if [ -f "$ROOT/dist/$NAME/gui.sh" ]; then
    PKG="$ROOT/dist/$NAME"
elif [ -f "$WORK/$NAME/gui.sh" ]; then
    PKG="$WORK/$NAME"
else
    command -v unzip > /dev/null 2>&1 || { echo "unzip fehlt (sudo apt install unzip)" >&2; exit 1; }
    echo "Entpacke $NAME.zip nach build/testumgebung/ …"
    mkdir -p "$WORK"
    unzip -q -o "$ROOT/dist/$NAME.zip" -d "$WORK" || { echo "Entpacken fehlgeschlagen" >&2; exit 1; }
    PKG="$WORK/$NAME"
fi

# Fremde Leitstelle für die Test-GUI: die gebaute aus testgegenstelle/ (GPLv3, siehe dort).
if [ -z "$LIB60870" ] && [ -d "$ROOT/testgegenstelle/lib60870-C/build/examples" ]; then
    LIB60870="$ROOT/testgegenstelle/lib60870-C"
fi

echo "Testumgebung: Library $VERSION aus ${PKG#"$ROOT"/}"
exec bash "$PKG/gui.sh" "$PORT" "$ADDR" ${LIB60870:+"$LIB60870"}
