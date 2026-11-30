<!-- Zweites externes Review (gegen 1.0.3), eingegangen am 30.11.2026, unverändert übernommen. Bewertung und Plan: tasks/TASK-013_review_robustheit.md, Abschnitt 2b -->

Vorschau von REVIEW_full 1.md
IEC 60870-5-104 library — code review of v1.0.3
Reviewed: commit 2509fb8 ("IEC-104-Library 1.0.3"), 30 Nov 2026. Focus: memory safety, security, maintainability. Reviewer: AI-assisted review (Claude). It is a second opinion, not a certification. Supersedes: REVIEW_full_v0.2.0.md (the earlier report on v0.2.0, kept for reference).

1. Verdict
No memory corruption was found. The parsing and state-machine code is careful, and the sanitizer build is clean on everything that was run.

The library is still not safe to expose to a peer that does not play by the rules. The weaknesses are missing limits and missing checks, not pointer errors:

One connection can drive a server to several gigabytes with 80 kB of requests (H1).
Any failed allocation or oversized argument aborts the host process instead of returning a status code (H2).
A server accepts any number of connections and spins at 100 % CPU when file descriptors run out (H3).
TLS was added since v0.2.0, but one configuration silently performs no peer check at all (M1), and the client does not check the station's name by default (M2).
The three High findings were already in the v0.2.0 review (HIGH_findings.md) and are unchanged in v1.0.3. The new features (redundancy groups, path redundancy) each added one more unbounded structure (H3, M5).

2. Scope and method
Part	How it was reviewed
src/transport, src/apci, src/session/server_session, redundancy_group, path_selector, src/api/server.cpp, client.cpp, link_common.cpp, public header	Read completely by the main reviewer
src/codec, src/api/values.cpp, config.cpp, iec104.cpp, process_image, command_table, command_tracker, fuzzers	Read and brute-force tested by a second reviewer pass (section 6)
Julia binding and test GUI, shell scripts, dist/, testgegenstelle/, examples	Read by a third reviewer pass (section 7); Julia was not available, so nothing there was executed
What was run:

The library was built by hand with g++ 15.2, with the project's own warning flags (-Wall -Wextra -Wpedantic -Wshadow -Wconversion ...), OpenSSL 3.5 and -fsanitize=address,undefined. It compiles without a single warning.
A proof-of-concept program (review/poc_review_findings.cpp) exercises nine cases against the public C API. Section 9 has the build command and the output.
What was not run: the project's own unit tests, self-tests, fuzzers and clang-tidy. The sandbox has no CMake, GoogleTest, Clang or Julia. Findings marked "reading" below were not executed.

3. Findings at a glance
#	Severity	Finding	Evidence
H1	High	Answer queue of a server connection has no limit	PoC, measured
H2	High	Allocation failure or oversized argument aborts the process	PoC
H3	High	No connection limit; CPU spin when descriptors run out; every idle connection buffers events	PoC, measured
M1	Medium	TLS: malformed fingerprint with verify_peer = 0 disables the pin silently	PoC
M2	Medium	TLS client does not check the station name unless peer_name is set	reading
M3	Medium	Command ASDU with several objects: all confirmed, only the first executed	PoC
M4	Medium	One point that cannot be encoded silently removes valid points from an interrogation	PoC
M5	Medium	Path redundancy: per-point memory of the client grows without limit	PoC, measured
M6	Medium	A redundancy group open to any address lets any host take over and consume the events	reading
M7	Medium	iec104_server_send() can queue part of a list and report failure; a retry duplicates	reading
L1	Low	Frame burst overflows the 4 kB output buffer; reported as "socket error"	PoC
L2	Low	iec104_server_update() changes the image before it knows the value can be sent	reading
L3	Low	Maximum command delay accepts time tags in the future	reading
L4	Low	STARTDT act during a pending stop is confirmed without a state change	reading
L5	Low	Calling *_poll() from a callback is a use-after-free and is neither blocked nor documented	reading
L6	Low	Name resolution blocks; only the first address and the first address family are used	reading
L7	Low	TLS details: pin not re-checked after renegotiation, client renegotiation on by default, key password kept in memory	reading
L8	Low	Redundancy group scans its whole buffer on every event and acknowledgement	reading
L9	Low	Select-before-operate is tracked per connection, not per point	reading
C1–C7	2 Medium, 5 Low	Codec and conversion layer: rejected update corrupts the image, unchecked time tags reach the application, and others	section 6
G1–G10	3 Medium, 7 Low	Julia GUI, scripts, checked-in binaries	section 7
4. Findings in detail
H1 — Answer queue of a server connection has no limit
Where: src/session/server_session.cpp:498-535 (answer(), push_ready(), push_encoded(), push_job()), fed from answer_interrogation() (line 232) and answer_counters() (line 278). The only limit, kQueueLimit, is checked in enqueue() (line 472), which is the application path.

What: Every general interrogation is a 16-byte frame. For each one the session copies the whole process image of the station into its queue (image.select() returns a std::vector<Point>). The window k limits what the server sends, not what it accepts and stores. A peer that never acknowledges keeps the queue from draining. A request to the broadcast address does this once per configured station (line 259).

Measured (plain -O2 build, one TCP connection, replies never acknowledged):

Points	Requests sent	Octets sent	Peak RSS of the server
2 000	5 000	80 kB	0.99 GB
10 000	5 000	80 kB	4.9 GB
Impact: Remote denial of service without authentication (with TLS and mutual authentication: by any authenticated peer). With H2 the result is a process abort.

Fix direction: Allow one running interrogation per station and connection and answer further ones negatively or drop them. Produce the answers from the image when the window opens instead of copying the image per request. Apply a limit to every push into the queue.

H2 — Allocation failure or oversized argument aborts the process
Where: CMakeLists.txt:116 (-fno-exceptions -fno-rtti), no try/catch anywhere in src/. Example: src/api/server.cpp:723 (std::vector<codec::InformationObject> list(count);).

What: The library allocates with std::vector, std::string, std::map, std::deque and make_unique in about 150 places, many inside functions marked noexcept (441 uses of noexcept in src/). Only four allocations use new (std::nothrow). When an allocation throws, nothing can catch it and the process ends in std::terminate(). The public header promises that "every error is reported as an iec104_status return code".

Reproduced: iec104_server_send(server, 0, 1, 3, &obj, SIZE_MAX / 2) ends with

Kopieren
terminate called after throwing an instance of 'std::length_error'
  what():  cannot create std::vector larger than max_size()
and exit code 134.

Impact: A caller error becomes a crash. Together with H1, H3 or M5 a remote peer can turn memory pressure into a crash of the host application.

Fix direction: Check count and every caller-supplied size against a hard upper bound before allocating. Then decide on one of two designs: build with exceptions and catch at every extern "C" entry point, or use fixed-capacity storage on the paths a peer can reach. Remove noexcept from functions that allocate, or the abort stays even with exceptions enabled.

H3 — No connection limit; CPU spin when descriptors run out; idle connections buffer events
Where: src/api/server.cpp:147-180 (accept_pending()), src/transport/tcp.cpp:100-109 (accept_tcp()), src/api/server.cpp:196-200 and 247-268 (assign_group(), publish()).

What:

accept_pending() accepts in a loop without an upper bound. There is no API to close a single connection, so the application cannot remove a peer either.
When accept4() fails with EMFILE, the function returns, the listening socket stays readable, and the next poll() returns at once.
Without configured redundancy groups, every connection gets a group of its own with an event buffer (default 1 000 events). publish() copies every spontaneous event into every group, also for connections that never sent STARTDT. Each update therefore costs time and memory in proportion to the number of open connections.
An address filter exists only as a side effect of redundancy groups with listed peers (assign_group()), and it compares addresses as text ("2001:db8::1" does not match another spelling of the same address). The error is on the safe side, but it is confusing.
A connection that answers TESTFR stays open for ever; only t3/t1 remove a silent one.
Measured:

Descriptor limit reached with 10 of 40 connections accepted: in 2.0 s the call iec104_server_poll(server, 100) returned 97 642 times (about 20 expected) and used 2.00 s of CPU time.
5 000 idle connections that never send STARTDT: 93 MB. After 2 000 calls of iec104_server_update(): 465 MB, and each update takes 4.7 ms (0.46 ms with 1 000 connections).
Fix direction: A configurable maximum number of connections (total and per address). An explicit allow-list independent of redundancy groups. On EMFILE/ENFILE, stop polling the listener for a short interval. Do not buffer events for a connection before its first STARTDT. Add iec104_server_close_connection().

M1 — TLS: a malformed fingerprint with verify_peer = 0 disables the pin silently
Where: src/transport/tls_openssl.cpp:572-575 (early return of set_verification() before the format check at 606-610), 459-461 (create_session() passes normalize_fingerprint(), which returns "" for anything that is not 32 hex octets), 387-390 (check_fingerprint() accepts every peer when the stored fingerprint is empty).

What: A common setup for self-signed station certificates is "no CA, pin the certificate": verify_peer = 0 plus peer_fingerprint. If the fingerprint has a typing error (one character missing, a SHA-1 value, a stray character), iec104_client_set_tls() returns IEC104_OK and every certificate is accepted. The only hint is the general warning "peer is not verified (verify_peer = 0)". With verify_peer = 1 the same typing error is rejected correctly.

Reproduced: client with verify_peer = 0:

peer_fingerprint	set_tls	Handshake
zz	ok	established
00:11	ok	established
64 hex zeros (well formed, wrong)	ok	rejected: "does not match the configured fingerprint"
correct value	ok	established
Related: on a server, verify_peer = 0 with a fingerprint rejects every client, because no client certificate is requested. That fails closed, but the combination cannot work and should be refused at set_tls.

Fix direction: Validate the fingerprint format before the verify_peer branch. If a fingerprint is configured, never treat the normalized empty string as "no pin".

M2 — TLS client does not check the station name unless peer_name is set
Where: src/transport/tls_openssl.cpp:595-605 (name check only if settings_.peer_name is not empty); src/api/client.cpp:739-753 (iec104_client_connect() does not pass host to the TLS settings).

What: With the defaults, a client verifies only that the certificate chains to the configured CA. The host given to iec104_client_connect() is not compared with the certificate. Any holder of a server certificate from the same CA, for example another station, can answer in place of the intended station. Nothing is logged about the missing name check.

Fix direction: Use the connect host as expected name by default, with an explicit switch to turn the check off. At least log a warning when neither peer_name nor peer_fingerprint is set.

M3 — Command ASDU with several objects: all confirmed, only the first executed
Where: src/session/server_session.cpp:180 (const codec::InformationObject& o = objects[0];), mirror() at 537-555.

What: The session decodes all objects of a command but handles only the first. The confirmation and the termination are mirrors of the complete request.

Reproduced: C_SC_NA_1 with two objects (IOA 100 and IOA 200):

Kopieren
on_command: type 45 ioa 100 value 1        <- called once
<- I type 45 vsq 0x02 cot 7  ca 1 | 64 00 00 01 c8 00 00 01   <- both objects confirmed
<- I type 45 vsq 0x02 cot 10 ca 1 | 64 00 00 01 c8 00 00 01   <- both objects terminated
Impact: The controlling station is told that the command for IOA 200 was executed. It was not. In a control system that is a wrong positive feedback.

Fix direction: Reject a command ASDU with more than one object (negative confirmation), which is what the standard expects for commands, or handle each object.

M4 — One point that cannot be encoded silently removes valid points from an interrogation
Where: src/session/server_session.cpp:594-597 (pump_job(): when encode_asdu_fitting() fails for a run of points, only the first point of the run is skipped), src/api/server.cpp:673-685 (iec104_server_add_point() accepts the value).

What: add_point accepts an integrated total with sequence number 40 (valid range 0..31). When a counter interrogation reaches the run that contains it, the encoder fails for the whole run, and the session drops one point after another from the front until the run encodes.

Reproduced: five counters, IOA 10..14, the third with sequence number 40. All five add_point calls return "ok". The answer contains IOA 13 and 14 only; IOA 10 and 11 are valid and missing. Nothing is logged and no statistic counts it.

Fix direction: Validate at add_point/update with the same rules the encoder applies (try-encode once). In pump_job(), skip the point the encoder reports, not the first of the run, and report it through the observer.

M5 — Path redundancy: per-point memory of the client grows without limit
Where: src/session/path_selector.cpp:136 (delivered_[e.key] = ... for every object of the leading path), 113-125 (tick() removes entries only by age: replay window plus tolerance, 50.5 s by default, and walks the whole map on every poll).

What: A client with several paths remembers the last value of every point the leading path delivers. The buffers of the following paths are limited (replay_max_objects), this map is not. In sequence form one single-point object costs about one octet on the wire and roughly 110 bytes in the map.

Measured (PathSelector driven directly):

Distinct points	Octets on the wire (at least)	RSS	One tick()
2 000 000	2.2 MB	225 MB	101 ms
10 000 000	10.9 MB	1.1 GB	577 ms
Impact: A faulty or compromised station, or without TLS anyone in the path, can exhaust the memory of the controlling station within the replay window, and slow every poll before that. With H2 this is an abort.

Fix direction: Limit the map (number of points) and count what falls out, as is done for the path buffers. Age the map incrementally instead of walking it per poll.

M6 — A redundancy group open to any address lets any host take over and consume the events
Where: src/session/redundancy_group.cpp start() ("the one started last" becomes active), src/api/server.cpp:345-355 and 364-376.

What: In a group, the connection that sent STARTDT last becomes the active one. The buffered events are sent to it, and its acknowledgements delete them from the buffer. For a group without listed peers ("*", any address) every host that can reach the port can do this. The real controlling station then receives nothing, and the events it missed are gone. The log has a warning ("takes over from connection …"), nothing else stops it.

Impact: Loss of events for the real controlling station, by an unauthenticated peer when TLS is off. This is how redundancy groups work in the standard; the point is that the feature turns "a stranger can connect" into "a stranger can remove data".

Fix direction: Document that groups need either listed peers or TLS with client certificates. Consider refusing an any-address group without TLS, or at least log it as a warning at add_group.

M7 — iec104_server_send() can queue part of a list and report failure
Where: src/api/server.cpp:741-756 (loop over the ASDUs of a long list), 531-545 (iec104_server_send_asdu() to all connections).

What: A long list is split into several ASDUs and queued one by one. If the second one meets a full queue, the function returns IEC104_ERR_WOULD_BLOCK, and the first is already queued. The caller cannot know how far it got; the documented reaction ("poll and retry") sends the first part twice. In the same way iec104_server_send_asdu(connection 0) returns WOULD_BLOCK when one connection is blocked although the others have sent.

Fix direction: Check the room for all ASDUs before queuing any, or return the number of objects accepted.

L1 — Frame burst overflows the 4 kB output buffer; reported as "socket error"
Where: src/transport/link.cpp:251-279 (read_input() reads until the socket is empty and never writes in between), src/apci/connection.cpp:530-536 (append_output() closes with OutputOverflow), src/api/link_common.cpp:88-89 (mapped to IEC104_CLOSE_SOCKET_ERROR).

Reproduced: 3 000 TESTFR act in one burst close the connection with "socket error"; 600 do not. About 5 400 I-frames in one burst do the same through the S-frames they trigger.

Impact: Only the misbehaving peer loses its connection, so this is a robustness and diagnosis issue. The same loop has no budget per link: one fast sender keeps *_poll() busy while the other connections wait.

Fix direction: Flush the output inside the read loop, limit the octets read per link and poll round, and give OutputOverflow its own close reason.

L2 — iec104_server_update() changes the image before it knows the value can be sent
Where: src/api/server.cpp:697-711. image.update() runs first; if encode_asdu() then fails, the function returns an error but the image keeps the new value. Encode first, then update. Section 6, C1, shows the consequence: after such a rejected update an interrogation loses half of its points.

L3 — Maximum command delay accepts time tags in the future
Where: src/session/server_session.cpp:120-121. age is negative for a time tag in the future and passes the check. A command recorded and replayed later is exactly what this check is for; a sender with a wrong or forged clock bypasses it. The code has a TODO(norm) for this. Reject tags further in the future than a small tolerance.

L4 — STARTDT act during a pending stop is confirmed without a state change
Where: src/apci/connection.cpp:275. In StopPending the controlled station sends STARTDT con and stays in StopPending, then goes to Stopped. The peer has been told that data transfer is started. Confirm only when the state changes, or close as unexpected frame in strict mode.

L5 — Calling *_poll() from a callback is a use-after-free
Where: src/api/link_common.cpp:323-330. The loop services links[i] and removes finished links afterwards. A nested *_poll() from a callback can finish and erase the link whose service() is still on the stack. The header only forbids destroying the handle in a callback. Add a re-entrancy flag that returns IEC104_ERR_WRONG_STATE, and document it.

L6 — Name resolution blocks; first address and first family only
Where: src/transport/tcp.cpp:47-55, 82-96, 111-132; src/api/client.cpp:454-458.

iec104_client_connect() and the reconnect of a path whose name did not resolve call getaddrinfo() inside the caller's thread. During a DNS time-out no timer of any path runs (documented in the header for paths).
connect_tcp() uses only the first address returned.
listen_tcp() with an empty address binds the first entry that works. With glibc that is normally 0.0.0.0, so "all addresses" means IPv4 only.
L7 — TLS details
Where: src/transport/tls_openssl.cpp.

check_fingerprint() runs only after the first handshake (line 202). After a TLS 1.2 renegotiation the certificate is verified against the CA again, but the pin is not compared again.
Renegotiation started by the client is allowed on a server by default (line 514). It is requested by IEC 62351-3, but it is also a known way to load a server's CPU.
The key password stays in memory in clear text for the lifetime of the context (settings_.key_password, and the copy in iec104_client::tls_config).
CRLs are loaded once; a new CRL needs a new *_set_tls() call. With X509_V_FLAG_CRL_CHECK_ALL an expired CRL rejects every peer. Both are reasonable, but should be in the manual.
L8 — Redundancy group scans its whole buffer on every event and acknowledgement
Where: src/session/redundancy_group.cpp (queue_on_active(), stats(), find()), src/api/server.cpp:308-318 (check_overflow_end() calls stats() twice per acknowledgement), src/session/server_session.cpp:492-496 (drop_event()). With the default of 1 000 events this is harmless. The API allows 1 000 000; then every update and every acknowledgement walks a million entries.

L9 — Select-before-operate is tracked per connection
Where: src/session/server_session.hpp (selections_ is a member of the session). Two connections can hold a selection for the same command point at the same time. The application sees both selects in on_command and can refuse the second, but nothing tells it that it has to.

Context — plain TCP is still the default
Without *_set_tls() there is no authentication and no integrity protection: every host that reaches the port can read the process image and send commands. That is the protocol, not a defect of the library, but H1, H3 and M6 are reachable by anyone in that configuration.

5. What is sound
Framing and state machine (src/apci/connection.cpp): fixed buffers, every memcpy is preceded by a length check, sequence numbers are handled modulo 32768 consistently, the event queue reserves room for the close event.
Ownership: RAII throughout (Socket, unique_ptr<Link>, OpenSSL handles with deleters). The TLS context is declared before the session so that it outlives it.
Sockets: non-blocking, SOCK_CLOEXEC, MSG_NOSIGNAL, TCP_NODELAY; a custom BIO keeps OpenSSL from raising SIGPIPE.
TLS defaults: TLS 1.2 and 1.3 only, ECDHE with AEAD only, compression off, mutual authentication on, CRL check on the whole chain, legacy renegotiation refused, one session cache per path so a session is never offered to another station.
C API boundary: NULL checks on every entry point, fixed-size string fields are read with memchr and written with explicit termination, handles are created with new (std::nothrow).
Handshake time-out: t0 also limits the TLS handshake of an accepted connection.
Build hygiene: warnings as errors with a strict set; the code compiles clean with g++ 15 under these flags. Hidden symbol visibility. GoogleTest download is pinned by SHA-256.
Documentation in code: each rule of the state machine names its source and marks open questions about the standard as TODO(norm).
6. Codec and conversion layer
A second reviewer pass read this layer and ran a brute-force harness under ASan/UBSan (without TLS). The main reviewer spot-checked the line references of C1 to C4.

Harness, one run, fixed seed: 2 000 000 random APCI inputs; 3 000 000 random ASDU inputs with random profiles on exact-size heap buffers (decode, re-encode and compare, split with encode_asdu_fitting, public iec104_decode_asdu); 3 000 000 random iec104_object structs through the conversion both ways; 3 000 000 time conversions of each kind; 20 000 random command-tracker scripts. Result: no sanitizer report from library code and no round-trip mismatch.

#	Severity	Finding	Where	Evidence
C1	Medium	A rejected iec104_server_update() leaves the bad value in the image; later interrogations lose points. Example: 100 single points, update of IOA 50 with IEC104_QUALITY_OVERFLOW (a documented quality bit that a single point does not have) returns "out of range", and the next station interrogation delivers 50 of 100 points and ends with a normal termination. Same root as M4 and L2: the conversion copies quality and qualifier unchecked, only the encoder rejects them. Also accepted and not encodable: double-point quality bits 0–1, command QU > 31, set-point QL > 127, cause of initialization > 127, an IOA wider than the profile.	src/api/values.cpp:172-260, src/api/server.cpp:697-708, src/session/server_session.cpp:596	reproduced
C2	Medium	Time tags from the wire reach the application unchecked and without the invalid flag. The frame 3a 01 06 00 01 00 01 00 00 01 ff ff 3f 1f 00 0f 7f arrives in on_command as year 2127, month 15, day 0, hour 31, minute 63, second 65. The header documents month 1..12 and so on; an application that indexes a table with the month reads out of bounds.	src/api/values.cpp:334-347, src/codec/cp56time2a.cpp:116	reproduced
C3	Low	iec104_config_load() trusts config->group_count of the caller's struct and writes groups[i] for every i below it. A struct that was not initialised with iec104_config_init() gives a stack out-of-bounds write (UBSan: "index 8 out of bounds for type 'iec104_group_config [8]'").	src/api/config.cpp:451-453	reproduced
C4	Low	iec104_time_to_unix_ms() checks only year < 2000. Day 0 wraps (2000-03-00 gives 371086126156800000), seconds and milliseconds are truncated to 16 bits, the year to 8 bits. No undefined behaviour, but C2 hands the application exactly such structs.	src/api/values.cpp:583-595	reproduced
C5	Low	validate() accepts dates that do not exist (31 February) and does not compare the day of week with the date.	src/codec/cp56time2a.cpp:72-74	reproduced
C6	Low	Short float: NaN and infinity are accepted, and a finite double outside the float range (1e300) is sent as infinity with status OK. The cast is formally undefined behaviour and contradicts the file's own rule "rejected, never truncated".	src/api/values.cpp:210, 270	behaviour reproduced
C7	Low	Configuration parser: # and ; start a comment anywhere, so tls_key_password = pa#ss;word loads as pa with status OK; strtod depends on the locale of the host application and accepts hex and exponents (t1 = 0x10 is 16 s); no limit on the line length.	src/api/config.cpp:56, 431-433	reproduced, locale by reading
Checked and found sound: every decoder checks the exact length before it reads and the capacity before it writes; the sequence (SQ) address overflow is rejected; element decoders mask every field, so enums from the wire stay in range; integer conversions reject NaN, infinity and range before the cast; objects handed to the C API are value-initialised (no information leak); fixed text fields in the configuration are length-checked including the terminator.

Test and fuzz coverage gaps:

fuzz_codec never reaches the conversion layer, encode_asdu_fitting, the time conversions or a profile other than three of the 24 field-length combinations.
fuzz_session feeds one ASDU into a fresh session with an always-open window. Queue growth (H1), select-then-execute sequences and unencodable points (M4, C1) cannot be reached by it.
No fuzzer for iec104_config_load() or the command tracker.
No unit test for: a failed update leaving the image intact, an interrogation over an unencodable point, NaN/infinity, invalid received time tags, impossible dates.
7. Julia GUI, scripts and checked-in binaries
Reviewed by reading only (no Julia in the sandbox). The line references of G1, G2 and G7 were spot-checked by the main reviewer.

#	Severity	Finding	Where
G1	Medium	A station can stop the GUI's poll loop or exhaust its memory through the series check. The check runs even when no series is active, Int(value) throws for values ≥ 2^63 inside a C callback, and a BitSet allocates the span up to its largest element (value 1e11 ≈ 12 GB).	examples/julia/gui/paths.jl:87-97, called from iec104_gui.jl:302
G2	Medium	The GUI has no authentication. The Host and X-IEC104-GUI checks stop browsers (CSRF, DNS rebinding) but not any other client. The scripts recommend binding to 0.0.0.0 under WSL; then anyone who reaches the port can send IEC 104 commands to the connected station, connect the client elsewhere, and probe files readable by the GUI user.	iec104_gui.jl:1297-1311, 1336, 1364-1370; testumgebung.sh:10-11
G3	Medium	dist/ is a checked-in binary package without a recipe. No script or CMake target produces it and nothing checks that it matches the sources; the Julia files in it are manual byte-identical copies of examples/julia/. testumgebung.sh runs the GUI from that copy. The shipped libiec104.so.1 has no BIND_NOW, no fortified calls and no stack protector; CMakeLists.txt sets no hardening flags.	dist/iec104-1.0.3-linux-x86_64/, CMakeLists.txt
G4	Low	A crafted pcapng file makes /api/state fail with HTTP 500 until restart (timestamps are not range-checked).	capture.jl:154-157, 175
G5	Low	The GUI's process image and the HTTP handler have no size or time limits.	iec104_gui.jl:279-285, 1318-1325
G6	Low	The Julia binding listens on all interfaces when no address is given.	examples/julia/IEC104.jl:275
G7	Low	testgegenstelle/ contains three prebuilt GPLv3 executables that the GUI runs. The licence form is respected (COPYING and source tarball present, separate processes), but there are no checksums. The source tarball contains upstream test keys, which will trip secret scanners.	testgegenstelle/
G8	Low	Setup scripts clone unpinned branches and build them; safe.directory='*' switches git's ownership check off.	tools/setup_tools.sh:136, 159; tools/wsl_ausprobieren.sh:53-57, 173
G9	Low	make_test_certs.sh sets no umask, leaves the CA keys with 10-year certificates in the output folder, and runs rm -rf "$OUT/work". The script is installed.	tools/make_test_certs.sh:38-45
G10	Low	The C examples ignore most return values and accept every command in on_command. Users copy examples.	examples/hello_server.c, hello_client.c
Checked and found sound: no XSS path in index.html (every server string goes through esc()), no shell in process start, no path traversal, bounded pcap/pcapng parsing, Julia struct layouts match the C header, shell variables are quoted, no private keys or secrets in tracked files.

8. Maintainability
Error model. -fno-exceptions together with allocating standard containers is the root of H2 and makes every unbounded structure (H1, H3, M5) a crash risk. This is the one architectural decision to revisit.
noexcept on functions that allocate (Connection::init, poll_links, accept_pending, the Link functions that build strings). It documents a guarantee the code does not have.
No CI definition in the repository. Unit tests, sanitizer preset, fuzzers and clang-tidy exist, but nothing in the repository runs them. .clang-tidy has WarningsAsErrors: ''.
No hardening flags in CMakeLists.txt (-fstack-protector-strong, -D_FORTIFY_SOURCE, -Wl,-z,relro,-z,now); see G3.
Binaries in git. dist/ and testgegenstelle/ are rewritten per release (the history has "dist: fertig gebaute Library 0.4.0"). Publish artifacts with checksums outside the source tree.
Type identifications as bare numbers (45, 58, 100, 103 …) in server_session.cpp, command_tracker.cpp, client.cpp, server.cpp and values.cpp, each with its own local constants. One shared enum removes five places to keep in sync.
iec104_server and iec104_client are structs with public members and, for the server, triple inheritance. client.cpp is 1 180 lines with single-path and multi-path logic interleaved by if (multi()). current_connection is a member used to pass an argument through a callback.
Duplicated helpers: put() and field()/text_of() exist in both link_common.cpp and client.cpp.
Test aid in production code: iec104_client_disturb_path() and Link::set_silent() are part of the shipped API and of the hot path (poll_events(), service()).
Pace. The changelog shows v0.1.0 to v1.0.3 in six days (25–30 Nov 2026), including TLS, two redundancy schemes and a GUI. The three High findings were written down for v0.2.0 (HIGH_findings.md, 25 Nov) and are unchanged in the code. A "1.0" with a stable SONAME should come after those.
9. Recommended order of work
H1, H3, M5: put a limit on every structure a peer can grow.
H2: decide the error model; bound all caller-supplied sizes now.
M1, M2: TLS checks that fail closed; they are small changes.
M3, M4 with C1 and L2, and C2: wrong or incomplete data towards the controlling station and unchecked data towards the application.
G1, G2: the GUI, before anyone runs it on 0.0.0.0 against a real station.
M6, M7 and the Low findings.
Add CI (tests, ASan/UBSan, fuzz smoke run, clang-tidy as errors) and a stateful fuzzer for server session and link, so that H1-type problems are found by a machine.
10. Reproduction
PoC source: review/poc_review_findings.cpp. It needs g++, OpenSSL 3 headers and the library sources, nothing else.

bash
Kopieren
R=<repo root>
g++ -std=c++17 -O2 -fno-exceptions -fno-rtti \
    -DIEC104_VERSION_STRING='"1.0.3"' -DOPENSSL_API_COMPAT=30000 -DOPENSSL_NO_DEPRECATED \
    -I"$R/include" -I"$R/src" review/poc_review_findings.cpp \
    $(find "$R/src" -name '*.cpp' ! -name tls_none.cpp) -lssl -lcrypto -o poc
# sanitizer variant: add  -g -O1 -fsanitize=address,undefined  and run with ASAN_OPTIONS=detect_leaks=0
# (the PoC does not destroy its handles)

# certificate for the "pin" case
mkdir certs && openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes \
    -keyout certs/server.key -out certs/server.pem -days 2 -subj "/CN=station"
Output of the review run:

Kopieren
$ ./poc flood 2000 5000        # H1
flood: 2000 points, 5000 requests (80000 bytes sent): RSS before 6996 kB, peak 988904 kB, now 988904 kB; connections 1, send_queue 14999
$ ./poc flood 10000 5000
  connection 1 closed: t1 timeout (no acknowledgement)
flood: 10000 points, 5000 requests (80000 bytes sent): RSS before 8148 kB, peak 4911204 kB, now 10352 kB; connections 0, send_queue 0

$ ./poc count                  # H2
terminate called after throwing an instance of 'std::length_error'
  what():  cannot create std::vector larger than max_size()
(exit 134)

$ ./poc emfile                 # H3
emfile: 10 connections accepted of 40; in 2.0 s: 97642 poll(100 ms) rounds (idle: ~20), CPU time 2.00 s
$ ./poc idle 1000 2000
idle: 1000 idle connections (never STARTDT): RSS 6552 -> 23908 kB; after 2000 updates: 98380 kB, 455.2 us per update
$ ./poc idle 5000 2000
idle: 5000 idle connections (never STARTDT): RSS 6628 -> 93116 kB; after 2000 updates: 465304 kB, 4698.7 us per update

$ ./poc pin certs zz           # M1
pin: client set_tls(verify_peer=0, peer_fingerprint="zz") -> ok
  security: TLS established: TLSv1.3, TLS_AES_128_GCM_SHA256, peer CN=station
pin: client state stopped, tls_info ok, peer fingerprint 8B:F2:11:19:01:47:1D:A5...
$ ./poc pin certs 0000000000000000000000000000000000000000000000000000000000000000
  security: peer certificate rejected: peer certificate does not match the configured fingerprint
  connection 1 closed: TLS failure

$ ./poc multi                  # M3
  on_command: type 45 ioa 100 value 1
multi: on_command called 1 time(s) for a command ASDU with 2 objects; answers:
  <- I type 45 vsq 0x02 cot 7 ca 1 | 64 00 00 01 c8 00 00 01
  <- I type 45 vsq 0x02 cot 10 ca 1 | 64 00 00 01 c8 00 00 01

$ ./poc counter                # M4
counter: add_point ioa 12 sequence 40 -> ok
counter: answers to the counter interrogation (5 counters configured):
  <- I type 101 vsq 0x01 cot 7 ca 1 | 00 00 00 05
  <- I type 15 vsq 0x02 cot 37 ca 1 | 0d 00 00 67 00 00 00 01 0e 00 00 68 00 00 00 01
  <- I type 101 vsq 0x01 cot 10 ca 1 | 00 00 00 05

$ ./poc delivered 2000000      # M5
delivered: 2000000 distinct points on the leading path (>= 2188976 octets on the wire as sequences): RSS 6076 -> 225020 kB, 0.93 s to process, one tick() 101 ms
$ ./poc delivered 10000000
delivered: 10000000 distinct points on the leading path (>= 10944880 octets on the wire as sequences): RSS 6404 -> 1100348 kB, 5.04 s to process, one tick() 577 ms

$ ./poc testfr 3000            # L1
  connection 1 closed: socket error
$ ./poc testfr 600
testfr: 600 TESTFR act in one burst -> connections 1, close reason -1 (still open)
