#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 SOPTIM AG
# SPDX-License-Identifier: LicenseRef-Proprietary
# Author: Udo Schmitz (SOPTIM AG)
# All rights reserved by SOPTIM AG.
# test_tls.sh – TLS in der Test-GUI, genau wie in docs/13_TLS_ausprobieren.md:
# Test-Zertifikate erzeugen, Station mit TLS, Leitstelle mit TLS, dann die
# Fälle, die abgelehnt werden müssen (fremde CA, gesperrt, falscher Name,
# ohne TLS). Alles nur auf 127.0.0.1.
#
# Aufruf: tests/gui/test_tls.sh LIBRARY      (JULIA, CURL, openssl aus dem Suchpfad)
# Rückgabe: 0 bestanden, 1 Fehler, 2 Voraussetzung fehlt.

set -u
LIB="${1:?Library fehlt (libiec104.so.1)}"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
JULIA="${JULIA:-julia}"
CURL="${CURL:-curl}"
for p in "$JULIA" "$CURL" openssl; do
    command -v "$p" > /dev/null 2>&1 || { echo "$p fehlt" >&2; exit 2; }
done
WORK="$(mktemp -d)"
LOG="$WORK/gui.log"
GPID=""
RC=0
stop_pid() {
    local p="$1"
    kill -INT "$p" 2> /dev/null || return 0
    for _ in $(seq 1 100); do kill -0 "$p" 2> /dev/null || break; sleep 0.1; done
    kill -9 "$p" 2> /dev/null
    wait "$p" 2> /dev/null
}
cleanup() {
    [ -n "$GPID" ] && stop_pid "$GPID"
    if [ "$RC" -ne 0 ]; then
        echo "--- Ausgabe der GUI (Ende) ---" >&2
        tail -n 30 "$LOG" >&2
    fi
    rm -rf "$WORK"
    exit "$RC"
}
trap cleanup EXIT
fail() { echo "FEHLER: $*" >&2; RC=1; exit 1; }
ok() { echo "ok: $*"; }

# --- Schritt 1 der Anleitung: Test-Zertifikate ----------------------------------
PKI="$WORK/iec104-tls"
"$ROOT/tools/make_test_certs.sh" "$PKI" > "$WORK/certs.log" 2>&1 || fail "make_test_certs.sh"
for f in ca.pem server.pem server.key client.pem client.key foreign.pem foreign.key revoked.pem \
    revoked.key crl.pem; do
    [ -s "$PKI/$f" ] || fail "Zertifikatsdatei $f fehlt"
done
ok "Test-Zertifikate erzeugt"

# --- GUI ------------------------------------------------------------------------
: > "$LOG"
IEC104_LIB="$LIB" IEC104_LIB60870="" IEC104_GUI_LISTE="$WORK/liste.tsv" \
    "$JULIA" --startup-file=no "$ROOT/examples/julia/gui/iec104_gui.jl" 0 127.0.0.1 \
    < /dev/null > "$LOG" 2>&1 &
GPID=$!
PORT=""
for _ in $(seq 1 1200); do
    PORT="$(sed -n 's|^IEC 104 Test-GUI .*http://localhost:\([0-9]*\)$|\1|p' "$LOG")"
    [ -n "$PORT" ] && break
    kill -0 "$GPID" 2> /dev/null || fail "GUI läuft nicht"
    sleep 0.25
done
[ -n "$PORT" ] || fail "GUI meldet keinen Port"

# call AKTION name=wert ...  (Werte URL-kodiert, wie die Seite sie schickt)
call() {
    local what="$1"
    shift
    local args=()
    for kv in "$@"; do args+=(--data-urlencode "$kv"); done
    "$CURL" -sS --max-time 10 -G -H 'X-IEC104-GUI: 1' "${args[@]}" "http://127.0.0.1:$PORT/api/$what"
}
act() { local r; r="$(call "$@")"; case "$r" in *'"ok":true'*) ;; *) fail "$1: $r" ;; esac; }
state() { call state "since=$1"; }
last_seq() { state 0 | grep -o '"seq":[0-9]*' | tail -n 1 | grep -o '[0-9]*$'; }
wait_state() { # Sekunden, Beschreibung, since, Muster...
    local t="$1" what="$2" since="$3" end s p missing
    shift 3
    end=$((SECONDS + t))
    while :; do
        s="$(state "$since")"
        missing=""
        for p in "$@"; do
            printf '%s' "$s" | grep -q -E -- "$p" || { missing="$p"; break; }
        done
        [ -z "$missing" ] && { ok "$what"; return 0; }
        [ "$SECONDS" -lt "$end" ] || fail "$what: fehlt nach $t s: $missing"
        sleep 0.25
    done
}
# Die Leitstelle darf in dieser Zeit nicht in Betrieb gehen.
# Zeigt die TLS-Meldungen ab SINCE (so stehen sie im Protokoll der GUI).
show_tls() { state "$1" | grep -o '"text":"TLS [0-9]*: [^"]*"' | sed 's/^"text":/   Meldung: /' | sort -u; }
never_started() { # Sekunden, Beschreibung
    local end=$((SECONDS + $1))
    while [ "$SECONDS" -lt "$end" ]; do
        state 0 | grep -q '"client":{"state":"started"' && fail "$2: Verbindung trotzdem in Betrieb"
        sleep 0.25
    done
    ok "$2"
}

# --- Schritt 2: Station mit TLS ---------------------------------------------------
act server/listen port=0 station=1 tls=1 "ca=$PKI/ca.pem" "cert=$PKI/server.pem" \
    "key=$PKI/server.key" "crl=$PKI/crl.pem"
SPORT="$(state 0 | grep -o '"server":{"running":true,"port":[0-9]*' | grep -o '[0-9]*$')"
[ -n "$SPORT" ] || fail "Station meldet keinen Port"
wait_state 5 "Station lauscht mit TLS" 0 "Station: lauscht auf 127.0.0.1:$SPORT, gemeinsame Adresse 1 \\(TLS\\)"
act server/point type=13 ioa=100 value=42.5

# Prüfung von außen: openssl spricht TLS mit der Station (Schritt 4 der Anleitung).
OUT="$(openssl s_client -connect "127.0.0.1:$SPORT" -CAfile "$PKI/ca.pem" -cert "$PKI/client.pem" \
    -key "$PKI/client.key" -verify_return_error < /dev/null 2>&1)"
printf '%s' "$OUT" | grep -q 'Verify return code: 0 (ok)' || fail "openssl s_client: $OUT"
ok "openssl s_client: Zertifikat der Station gültig"
printf '%s\n' "$OUT" | grep -E '^subject=|Protocol *:|Cipher is' | sort -u | sed 's/^/   /'

# Tippfehler im Pfad: sofort abgelehnt, mit Dateiname.
R="$(call client/connect host=127.0.0.1 "port=$SPORT" station=1 tls=1 "ca=$PKI/gibtsnicht.pem")"
case "$R" in *'"ok":false'*'gibtsnicht.pem'*'nicht gefunden'*) ok "falscher Pfad gemeldet" ;; *) fail "falscher Pfad: $R" ;; esac

# --- Schritt 3: Leitstelle mit TLS -------------------------------------------------
connect() { # weitere name=wert für TLS
    act client/connect host=127.0.0.1 "port=$SPORT" station=1 auto=1 term=1 tls=1 \
        "ca=$PKI/ca.pem" "$@"
}
connect "cert=$PKI/client.pem" "key=$PKI/client.key"
wait_state 10 "Leitstelle mit TLS in Betrieb, Generalabfrage beantwortet" 0 \
    '"client":\{"state":"started"' '"ioa":100,"ty":13,"c":20,"neg":false,"v":"Wert 42.5"' \
    'Leitstelle: verbinde mit 127.0.0.1:[0-9]+, Station 1 \(TLS\)'
act client/close

# --- Schritt 5: was abgelehnt werden muss ------------------------------------------
S="$(last_seq)"
connect "cert=$PKI/foreign.pem" "key=$PKI/foreign.key"
wait_state 10 "fremde CA: Station lehnt ab" "$S" '"text":"TLS [0-9]+: [^"]*"'
show_tls "$S"
never_started 3 "fremde CA: keine Verbindung"
act client/close

S="$(last_seq)"
connect "cert=$PKI/revoked.pem" "key=$PKI/revoked.key"
wait_state 10 "gesperrtes Zertifikat: Station lehnt ab" "$S" '"text":"TLS [0-9]+: [^"]*revoked'
show_tls "$S"
never_started 3 "gesperrtes Zertifikat: keine Verbindung"
act client/close

S="$(last_seq)"
connect "cert=$PKI/expired.pem" "key=$PKI/expired.key"
wait_state 10 "abgelaufenes Zertifikat: Station lehnt ab" "$S" '"text":"TLS [0-9]+: [^"]*expired'
show_tls "$S"
never_started 3 "abgelaufenes Zertifikat: keine Verbindung"
act client/close

S="$(last_seq)"
connect "cert=$PKI/client.pem" "key=$PKI/client.key" peer=andere-station.example
wait_state 10 "falscher Name der Station: Leitstelle lehnt ab" "$S" '"text":"TLS [0-9]+: [^"]*"'
show_tls "$S"
never_started 3 "falscher Name: keine Verbindung"
act client/close

S="$(last_seq)"
act client/connect host=127.0.0.1 "port=$SPORT" station=1 auto=1
never_started 4 "ohne TLS gegen die TLS-Station: keine Verbindung"
show_tls "$S"
act client/close
exit "$RC"
