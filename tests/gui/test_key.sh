#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 SOPTIM AG
# SPDX-License-Identifier: LicenseRef-Proprietary
# Author: Udo Schmitz (SOPTIM AG)
# All rights reserved by SOPTIM AG.
# test_key.sh – Zugangsschlüssel der Test-GUI: ohne Schlüssel weder Seite noch
# Schnittstelle, mit Schlüssel beides. Der Schlüssel wird über IEC104_GUI_KEY
# erzwungen, damit die GUI dafür nur auf 127.0.0.1 lauschen muss.
#
# Aufruf: tests/gui/test_key.sh LIBRARY      (JULIA, CURL aus dem Suchpfad)
# Rückgabe: 0 bestanden, 1 Fehler, 2 Voraussetzung fehlt.

stop_pid() {
    local p="$1"
    kill "$p" 2> /dev/null || return 0
    for _ in $(seq 1 100); do kill -0 "$p" 2> /dev/null || break; sleep 0.1; done
    kill -9 "$p" 2> /dev/null
    wait "$p" 2> /dev/null
}
set -u
LIB="${1:?Library fehlt (libiec104.so.1)}"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
JULIA="${JULIA:-julia}"
CURL="${CURL:-curl}"
for p in "$JULIA" "$CURL"; do
    command -v "$p" > /dev/null 2>&1 || { echo "$p fehlt" >&2; exit 2; }
done
WORK="$(mktemp -d)"
GPID=""
cleanup() {
    [ -n "$GPID" ] && stop_pid "$GPID"
    rm -rf "$WORK"
}
trap cleanup EXIT

KEY="$(od -An -tx1 -N8 /dev/urandom | tr -d " \n")"   # new for every run
: > "$WORK/gui.log"
IEC104_GUI_KEY="$KEY" IEC104_LIB="$LIB" IEC104_LIB60870="" IEC104_GUI_LISTE="$WORK/liste.tsv" \
    "$JULIA" --startup-file=no "$ROOT/examples/julia/gui/iec104_gui.jl" 0 127.0.0.1 \
    < /dev/null > "$WORK/gui.log" 2>&1 &
GPID=$!
PORT=""
for _ in $(seq 1 1200); do
    PORT="$(sed -n 's|^IEC 104 Test-GUI .*http://localhost:\([0-9]*\)$|\1|p' "$WORK/gui.log")"
    [ -n "$PORT" ] && break
    kill -0 "$GPID" 2> /dev/null || { cat "$WORK/gui.log" >&2; exit 1; }
    sleep 0.25
done
[ -n "$PORT" ] || { echo "GUI meldet keinen Port" >&2; exit 1; }

FAIL=0
code() { "$CURL" -s -o /dev/null -w '%{http_code}' --max-time 5 "$@"; }
check() { # Beschreibung, erwartet, erhalten
    if [ "$2" = "$3" ]; then echo "ok: $1"; else echo "FEHLER: $1: erwartet $2, erhalten $3"; FAIL=1; fi
}
U="http://127.0.0.1:$PORT"
grep -q "^Zugang nur mit Schlüssel: http://localhost:$PORT/?k=$KEY$" "$WORK/gui.log" && echo "ok: Adresse mit Schlüssel ausgegeben" ||
    { echo "FEHLER: Startzeile mit Schlüssel fehlt"; FAIL=1; }
check "Seite ohne Schlüssel" 403 "$(code "$U/")"
check "Seite mit falschem Schlüssel" 403 "$(code "$U/?k=falsch")"
check "Seite mit Schlüssel" 200 "$(code "$U/?k=$KEY")"
check "Schnittstelle ohne Schlüssel" 403 "$(code -H 'X-IEC104-GUI: 1' "$U/api/state")"
check "Schnittstelle mit Schlüssel" 200 "$(code -H 'X-IEC104-GUI: 1' -H "X-IEC104-Key: $KEY" "$U/api/state")"
# Tab mit dem Schlüssel eines früheren Starts: die Seite zeigt diesen Text als rote Meldung.
BODY="$("$CURL" -s --max-time 5 -H 'X-IEC104-GUI: 1' -H 'X-IEC104-Key: alt' "$U/api/state")"
case "$BODY" in *Zugangsschlüssel*Start*) echo "ok: alter Schlüssel mit Hinweis abgelehnt" ;;
    *) echo "FEHLER: alter Schlüssel: $BODY"; FAIL=1 ;; esac
grep -q "^  von anderen Rechnern" "$WORK/gui.log" && { echo "FEHLER: andere Rechner bei 127.0.0.1 angeboten"; FAIL=1; }
exit "$FAIL"
