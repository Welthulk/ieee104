# SPDX-FileCopyrightText: 2026 SOPTIM AG
# SPDX-License-Identifier: LicenseRef-Proprietary
# Author: Udo Schmitz (SOPTIM AG)
# All rights reserved by SOPTIM AG.
#
# paths.jl - path redundancy in the test GUI, included by iec104_gui.jl.
#
# The controlling station of the test bench can hold two paths (docs/06,
# chapter "Zwei Wege"); the page shows both and disturbs them by hand or at
# random. A second test station ("Station B") carries the same points as the
# first ("Station A"), so that both paths can run inside the GUI. The series
# check proves that no value is lost: both stations send a running number,
# the controlling station counts what it delivers. Two independent series
# (own name, IOA and period) stand e.g. for the live counters of two plants.
# Like a live counter, the value wraps: after the highest value it starts
# again at 0. The check counts the sequence number behind each value.
#
# Like everything else of the GUI: callbacks only store, the poll task calls
# path_poll() between two polls of the library.

using Random

mutable struct PathTest
    count::Int                   # paths of the test bench: 1 = one connection
    switches::Int                # switch-overs since connecting
    ever_led::Bool               # some path has led since connecting
    # Station B: second test station with the same points (path 2 inside the GUI)
    server_b::Ptr{Cvoid}
    connections_b::Dict{UInt32,Cint}
    divert::String               # value changes go to "ab" (both), "a" or "b"
    # Random faults
    auto::Bool
    both::Bool                   # both paths may be disturbed at the same time
    min_s::Float64
    max_s::Float64
    seed::Int
    rng::Xoshiro
    next::Float64
    faults::Int
end

const PATHS = PathTest(1, 0, false, C_NULL, Dict(), "ab", false, false, 5.0, 15.0, 0, Xoshiro(0), 0.0, 0)

"Series check: a running number on one IOA of both stations, counted by the controlling station."
mutable struct Series
    nr::Int
    name::String                 # label on the page, chosen by the user
    on::Bool
    ioa::UInt32
    ms::Int
    wrap::Int                    # highest value; the next one is 0 (live counter)
    next::Float64
    sent::Int                    # sequence number of the last value sent (value = sent mod (wrap+1))
    seen::BitSet
    dup::Int
    max::Int
    base::Int                    # numbers up to here were sent before the last reset
    switches::Int                # switch-overs before the last reset
end
Series(nr, ioa) = Series(nr, "Reihe $nr", false, ioa, 200, SERIES_WRAP, 0.0, 0, BitSet(), 0, 0, 0, 0)

const SERIES_WRAP = 65535          # default highest value of a series (16 bit)
const SERIES_WRAP_MIN = 15         # smallest live counter (4 bit)
const SERIES_TURN_WARN_S = 60      # shorter turns: warn, a silent path holds values back for t3 + t1
const SERIES_WRAP_MAX = 16777215   # 2^24 - 1: every value exact in type 13 (float)
const SERIES = [Series(1, 9000), Series(2, 9001)]
const SERIES_NAME_MAX = 40
const PATH_RECONNECT_MS = 2000   # the GUI shows a lost path coming back soon
const FAULT_TEXT = Dict(:close => "getrennt", :silent => "stumm geschaltet", :restore => "freigegeben")

# --- Callbacks ------------------------------------------------------------------------

"Switch-over of the leading path (path callback of the library)."
function cb_path(::Ptr{Cvoid}, e::Ptr{PathSwitch})::Cvoid
    s = unsafe_load(e)
    reason = unsafe_string(s.reason)
    if s.leading == 0
        if occursin("stopped by the application", reason)
            note("Leitstelle: Datenübertragung auf allen Wegen angehalten (STOPDT); kein Weg führt")
        else
            note("Leitstelle: kein Weg mehr gestartet – $reason. Die Library verbindet weiter.";
                 kind = "warning")
        end
    elseif s.previous == 0
        note("Leitstelle: Weg $(s.leading) ist führend" *
             (PATHS.ever_led ? " (wieder ein Weg gestartet)" : " (erster gestarteter Weg)") *
             "; die anderen Wege laufen mit")
        PATHS.ever_led = true
    else
        PATHS.switches += s.previous != 0 ? 1 : 0
        note("Leitstelle: Umschaltung auf Weg $(s.leading)" *
             (s.previous != 0 ? " (bisher Weg $(s.previous))" : "") *
             " – nachgeliefert $(s.replayed), unterdrückt $(s.suppressed), verloren $(s.dropped)";
             kind = "warning",
             explain = "Grund: $reason. Nachgeliefert: was der neue Weg empfangen hat, während der " *
                       "Ausfall noch nicht erkannt war; unterdrückt: schon über den alten Weg " *
                       "zugestellt. Danach folgt eine Generalabfrage auf dem neuen Weg.")
    end
    return nothing
end

"Value of a series IOA delivered to the controlling station (called by cb_client_object)."
function series_seen(ioa, cause, value)
    for r in SERIES
        ioa == r.ioa && series_count(r, cause, value)
    end
end

function series_count(r::Series, cause, value)
    # Only values the own stations can have sent: a foreign station (or a huge
    # value) can neither break the callback (Int overflow) nor grow the BitSet.
    r.sent > 0 || return
    (cause == 3 && isinteger(value) && 0 <= value <= r.wrap) || return
    n = series_number(r, Int(value))
    n > r.base || return   # sent before the last reset (or before the start)
    if n in r.seen
        r.dup += 1
    else
        push!(r.seen, n)
        r.max = max(r.max, n)
    end
end

function cb_server_b_state(::Ptr{Cvoid}, conn::UInt32, state::Cint, reason::Cint)::Cvoid
    if state == IEC104.LINK_CLOSED
        delete!(PATHS.connections_b, conn)
        note("Station B: Verbindung $conn getrennt – " * close_hint(reason))
    else
        PATHS.connections_b[conn] = state
        note("Station B: Verbindung $conn " * state_text(state))
    end
    return nothing
end

function cb_server_b_command(::Ptr{Cvoid}, conn::UInt32, info::Ptr{AsduInfo}, cmd::Ptr{Object})::Cint
    i = unsafe_load(info)
    c = unsafe_load(cmd)
    what = i.type == 103 ? "Uhrzeit" : "Befehl Typ $(i.type) IOA $(c.ioa) $(value_text(c))"
    note("Station B: $what von Verbindung $conn: " * (GUI.accept_commands ? "angenommen" : "abgelehnt"))
    return Cint(GUI.accept_commands ? 1 : 0)
end

cb_log_server_b(::Ptr{Cvoid}, level::Cint, conn::UInt32, message::Cstring)::Cvoid =
    log_entry("B", level, conn, message)

# --- Station B ----------------------------------------------------------------------------

"Starts station B on @p port with the points of station A (called by gui_server_listen)."
function station_b_start(port::Integer)
    station_b_stop()
    cb = Callbacks(PATHS;
        on_state = @cfunction(cb_server_b_state, Cvoid, (Ptr{Cvoid}, UInt32, Cint, Cint)),
        on_command = @cfunction(cb_server_b_command, Cint, (Ptr{Cvoid}, UInt32, Ptr{AsduInfo}, Ptr{Object})),
        on_security = @cfunction(cb_security, Cvoid, (Ptr{Cvoid}, UInt32, Cint, Cstring)))
    s = server_create(LinkConfig(), cb)
    try
        server_set_log(s, 4, @cfunction(cb_log_server_b, Cvoid, (Ptr{Cvoid}, Cint, UInt32, Cstring)), C_NULL)
        for o in values(GUI.points)
            server_add_point(s, GUI.server_station, o)
        end
        IEC104.server_listen(s, port; address = GUI_ADDRESS[])
    catch
        server_destroy(s)
        rethrow()
    end
    PATHS.server_b = s
    note("Station B: lauscht auf $(GUI_ADDRESS[]):$(server_port(s)), dieselben Datenpunkte wie Station A")
end

function station_b_stop()
    PATHS.server_b == C_NULL && return
    s = PATHS.server_b
    PATHS.server_b = C_NULL
    server_destroy(s)
    empty!(PATHS.connections_b)
end

"Stations a value change goes to: (handle, name) pairs, after the setting of the page."
function stations_for_update(all::Bool = false)
    out = Tuple{Ptr{Cvoid},String}[]
    GUI.server != C_NULL && (all || PATHS.divert != "b") && push!(out, (GUI.server, "A"))
    PATHS.server_b != C_NULL && (all || PATHS.divert != "a") && push!(out, (PATHS.server_b, "B"))
    return out
end

# --- Actions --------------------------------------------------------------------------------

"Path @p nr of the test bench: close, silence or restore it (by hand)."
function gui_client_path(p)
    need_client()
    PATHS.count >= 2 || throw(ArgumentError("nur mit zwei Wegen (Weg 2 beim Verbinden angeben)"))
    nr = p_int(p, "nr", 1)
    1 <= nr <= PATHS.count || throw(ArgumentError("Weg 1…$(PATHS.count)"))
    fault = get(Dict("close" => :close, "silent" => :silent, "restore" => :restore), p_str(p, "fault"), nothing)
    fault === nothing && throw(ArgumentError("Störung: close, silent oder restore"))
    client_disturb_path(GUI.client, nr, fault)
    note("Leitstelle: Weg $nr von Hand $(FAULT_TEXT[fault])"; kind = fault == :restore ? "event" : "warning",
         explain = fault == :silent ?
             "Der Weg liest und schreibt nichts mehr, wie bei einer unterbrochenen Leitung. Die Library " *
             "merkt es erst über die Timer (t3, dann t1) und schaltet dann um." : "")
end

"Random faults on or off: interval min..max seconds, start value of the random numbers."
function gui_client_auto(p)
    on = get(p, "on", "1") == "1"
    if on
        need_client()
        PATHS.count >= 2 || throw(ArgumentError("nur mit zwei Wegen (Weg 2 beim Verbinden angeben)"))
        lo = p_num(p, "min", 5.0)
        hi = p_num(p, "max", 15.0)
        0.5 <= lo <= hi <= 3600 || throw(ArgumentError("Abstand: 0,5 ≤ von ≤ bis ≤ 3600 s"))
        seed = p_int(p, "seed", 0)
        seed == 0 && (seed = rand(1:999999))
        PATHS.min_s, PATHS.max_s, PATHS.seed = lo, hi, seed
        PATHS.both = get(p, "both", "0") == "1"
        PATHS.rng = Xoshiro(seed)
        PATHS.faults = 0
        PATHS.next = time() + next_gap()
        PATHS.auto = true
        note("Zufällige Störungen ein: alle $(lo)–$(hi) s, Startwert $seed" *
             (PATHS.both ? ", beide Wege zugleich erlaubt" : ", nie beide zugleich");
             explain = "Mit demselben Startwert wählt ein neuer Lauf dieselben Wege, Arten und Abstände.")
    elseif PATHS.auto
        PATHS.auto = false
        note("Zufällige Störungen aus nach $(PATHS.faults) Störungen (Startwert $(PATHS.seed))")
    end
end

next_gap() = PATHS.min_s + rand(PATHS.rng) * (PATHS.max_s - PATHS.min_s)

"Series check of series @p nr (1 or 2): start (running number from 1), stop or reset the counters."
function gui_series(p)
    nr = p_int(p, "nr", 1)
    1 <= nr <= length(SERIES) || throw(ArgumentError("Reihe 1 oder 2"))
    r = SERIES[nr]
    what = p_str(p, "do")
    if what == "start"
        ioa = p_int(p, "ioa", Int(r.ioa))
        ms = p_int(p, "ms", 200)
        wrap = p_int(p, "wrap", r.wrap)
        name = String(strip(p_str(p, "name")))
        1 <= ioa <= 16777215 || throw(ArgumentError("IOA 1…16777215"))
        20 <= ms <= 60000 || throw(ArgumentError("Takt 20…60000 ms"))
        SERIES_WRAP_MIN <= wrap <= SERIES_WRAP_MAX ||
            throw(ArgumentError("Höchstwert $SERIES_WRAP_MIN…$SERIES_WRAP_MAX"))
        length(name) <= SERIES_NAME_MAX || throw(ArgumentError("Name höchstens $SERIES_NAME_MAX Zeichen"))
        any(o -> o !== r && o.ioa == ioa && (o.on || o.sent > 0), SERIES) &&
            throw(ArgumentError("IOA $ioa gehört schon zur anderen Reihe; andere IOA wählen"))
        GUI.server != C_NULL || throw(ArgumentError("erst die Station starten (Reiter „Station“)"))
        old = get(GUI.points, UInt32(ioa), nothing)
        old !== nothing && old.type != 13 &&
            throw(ArgumentError("IOA $ioa ist schon als Typ $(old.type) angelegt; andere IOA wählen"))
        if old === nothing
            o = Object(13, ioa, 0.0)
            for (s, _) in stations_for_update(true)
                server_add_point(s, GUI.server_station, o)
            end
            GUI.points[UInt32(ioa)] = o
        end
        r.name = isempty(name) ? "Reihe $nr" : name
        r.sent = 0   # a new series starts at 1
        series_reset(r)
        r.ioa = UInt32(ioa)
        r.ms = ms
        r.wrap = wrap
        r.next = time()
        r.on = true
        note("$(r.name): Station(en) senden IOA $ioa = 1, 2, 3 … $wrap, 0, 1 … alle $ms ms" *
             (PATHS.server_b != C_NULL ? " (A und B)" : " (nur A)");
             explain = "Die Leitstelle zählt, welche Nummern sie zustellt: fehlend muss 0 bleiben, " *
                       "doppelt ist um eine Umschaltung herum erlaubt.")
        turn = (wrap + 1) * ms / 1000
        turn < SERIES_TURN_WARN_S &&
            note("$(r.name): ein Umlauf des Zählers dauert nur $(round(turn; digits = 1)) s"; kind = "warning",
                 explain = "Ein Wert, der länger unterwegs ist, wird der falschen Nummer zugeordnet " *
                           "(fehlend und doppelt steigen, obwohl nichts verloren ging). Ein stummer Weg " *
                           "hält Werte bis t3 + t1 zurück. Höchstwert oder Takt größer wählen.")
    elseif what == "stop"
        r.on = false
        note("$(r.name) angehalten: " * series_summary(r))
    elseif what == "reset"
        series_reset(r)
    else
        throw(ArgumentError("do: start, stop oder reset"))
    end
end

"""
Sequence number of a received series value: the latest number sent with
this value. Right as long as a value is on its way for less than one full
turn of the counter (wrap + 1 periods; 65535 at 200 ms: 3.6 h). A silent
path holds values back for up to t3 + t1 before the switch-over replays
them, so the turn must be clearly longer (warning in gui_series()).
"""
series_number(r::Series, value::Int) = r.sent - mod(r.sent - value, r.wrap + 1)

"Counters to 0; the numbers go on, so that numbers still on the way are not miscounted."
function series_reset(r::Series)
    r.base = r.sent
    empty!(r.seen)
    r.dup = 0
    r.max = r.sent
    r.switches = PATHS.switches
end

series_sent(r::Series) = r.sent - r.base
series_missing(r::Series) = r.max - r.base - length(r.seen)
series_summary(r::Series) = "gesendet $(series_sent(r)), zugestellt $(length(r.seen)), " *
                            "fehlend $(series_missing(r)), doppelt $(r.dup), " *
                            "Umschaltungen $(max(0, PATHS.switches - r.switches))"

"Stops every series (station gone, error in the poll task)."
series_stop_all() = foreach(r -> r.on = false, SERIES)

# --- Poll (called by the poll task of the GUI) ----------------------------------------------

function path_poll()
    PATHS.server_b != C_NULL && server_poll(PATHS.server_b, 0)
    now = time()
    # Series: the next number to both stations.
    for r in SERIES
        r.on && now >= r.next || continue
        if GUI.server == C_NULL
            r.on = false
            note("$(r.name) angehalten: Station beendet")
            continue
        end
        r.sent += 1
        o = Object(13, r.ioa, Float64(mod(r.sent, r.wrap + 1)))
        for (s, _) in stations_for_update(true)
            server_update(s, GUI.server_station, o)   # buffered while no connection is started
        end
        GUI.points[r.ioa] = o
        r.next = max(r.next + r.ms / 1000, now - 1)
    end
    # Random faults.
    if PATHS.auto && now >= PATHS.next
        PATHS.next = now + next_gap()
        if GUI.client == C_NULL || PATHS.count < 2
            PATHS.auto = false
            return
        end
        nr = rand(PATHS.rng, 1:PATHS.count)
        fault = rand(PATHS.rng, (:close, :silent))
        others_ok = all(k -> k == nr || (i = client_path_info(GUI.client, k);
                                         i.state == IEC104.LINK_STARTED && i.silent == 0), 1:PATHS.count)
        if PATHS.both || others_ok
            try
                client_disturb_path(GUI.client, nr, fault)
                PATHS.faults += 1
                note("Störung $(PATHS.faults) (zufällig, Startwert $(PATHS.seed)): Weg $nr $(FAULT_TEXT[fault])";
                     kind = "warning")
            catch e
                e isa Iec104Error || rethrow()   # path not connected right now: next time
            end
        end
    end
end

# --- State for the page ------------------------------------------------------------------------

function paths_json(io)
    infos = PathInfo[]
    if GUI.client != C_NULL && PATHS.count >= 2
        try
            infos = [client_path_info(GUI.client, nr) for nr in 1:PATHS.count]
        catch e
            e isa Iec104Error || rethrow()   # client without paths (closed): no table
        end
    end
    print(io, ",\"paths\":{\"count\":", isempty(infos) ? 1 : PATHS.count, ",\"leading\":",
          isempty(infos) ? 0 : client_leading_path(GUI.client),
          ",\"switches\":", PATHS.switches, ",\"list\":[")
    begin
        for (nr, i) in enumerate(infos)
            nr > 1 && print(io, ',')
            print(io, "{\"nr\":", nr)
            jfield(io, "addr", IEC104.text(i.host) * ":" * string(i.port))
            jfield(io, "state", i.silent != 0 ? "stumm (Testhilfe)" : state_text(i.state))
            jfield(io, "close", i.last_close == 0 ? "" : close_hint(i.last_close))
            print(io, ",\"lead\":", i.leading != 0, ",\"silent\":", i.silent != 0,
                  ",\"up\":", i.state == IEC104.LINK_STARTED, ",\"connects\":", i.connects,
                  ",\"led\":", i.became_leading, ",\"followed\":", i.followed, ",\"replayed\":",
                  i.replayed, ",\"suppressed\":", i.suppressed, ",\"dropped\":", i.dropped,
                  ",\"buffered\":", i.buffered, ",\"rx\":", i.stats.i_frames_received, '}')
        end
    end
    print(io, "],\"auto\":", PATHS.auto, ",\"seed\":", PATHS.seed, ",\"faults\":", PATHS.faults,
          "},\"series\":[")
    for (k, r) in enumerate(SERIES)
        k > 1 && print(io, ',')
        print(io, "{\"nr\":", r.nr)
        jfield(io, "name", r.name)
        print(io, ",\"on\":", r.on, ",\"ioa\":", r.ioa, ",\"ms\":", r.ms, ",\"wrap\":", r.wrap, ",\"sent\":",
              series_sent(r), ",\"delivered\":", length(r.seen), ",\"missing\":", series_missing(r),
              ",\"dup\":", r.dup, ",\"pending\":", r.sent - r.max, '}')
    end
    print(io, ']')
end

"Station B and the target of value changes, inside the server object of the state."
function station_b_json(io)
    print(io, ",\"port_b\":", PATHS.server_b == C_NULL ? 0 : server_port(PATHS.server_b))
    jfield(io, "divert", PATHS.divert)
    print(io, ",\"connections_b\":[")
    for (n, (id, st)) in enumerate(sort!(collect(PATHS.connections_b)))
        n > 1 && print(io, ',')
        print(io, "{\"id\":", id, ",\"state\":")
        jstr(io, state_text(st))
        print(io, '}')
    end
    print(io, ']')
end
