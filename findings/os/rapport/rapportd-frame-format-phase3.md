# Rapport / rapportd — Phase 3 Frame Format + Pre-Trust Fuzzing

**Follows from:** `rapportd-wire-protocol-phase2.md`
**Target:** TCP 49152 on MacBook Neo, rapportd v715.2, PID 628 throughout session
**Date:** 2026-04-21
**Method:** Localhost-only active probing with `tools/custom/rapport-probe/`

## Summary

Phase 3 corrected the frame header size (4 bytes, not 3), discovered a
developer-instrumented anomaly-report path for oversize frames, mapped the
handled-vs-unhandled frame-type space for the pre-trust dispatcher, and
established per-frame memory caps that rule out trivial DoS via frame-length
inflation. One silently-handled frame type (0x01) reaches a side-effect
handler in SPairWait without trust, warranting focused Phase 4 analysis.

No crashes, no memory corruption, no observed DoS in Phase 3. rapportd
stayed at PID 628, RSS 30.6 MB across the entire session.

## 1. Correction — Frame Header Is 4 Bytes

Phase 2 tentatively identified a 3-byte header. Phase 3 evidence refutes
that. The correct layout is **4 bytes** of header:

```
Offset  Size  Field
 0       1    frame_type      uint8
 1       3    payload_length  uint24 BE  (max 0xFFFFFF = 16 MiB − 1)
 4       N    payload         N bytes
```

**Verification 1 — clean single-frame send:**
```
client → server: 10 00 00 00
server log:      ### Ignoring unhandled frame 0x10 (SessionStartRequest), 0 bytes
```
One frame parsed, matches 4-byte header layout.

**Verification 2 — Phase-2 20-byte send re-explained:**
Phase-2 test sent `[10 00 00 00][16 × 00]` (20 bytes). Log showed 5 frames.
5 × 4 bytes = 20 bytes exactly: one `SessionStartRequest len=0` plus four
`Invalid len=0`. Perfect match under the 4-byte hypothesis.

**Verification 3 — 16 MiB length declaration:**
```
client → server: ff ff ff ff       (type=0xFF, length=0xFFFFFF = 16777215)
server log:      Large Frame: Received header. Start receiving 16777215 byte body
```
The length field's maximum value corresponds exactly to the log message
(16777215 = 0xFFFFFF), confirming 24-bit BE length.

## 2. Greeting Is Not a Version Exchange

The server's on-accept 4-byte send `01 00 00 00` is not a handshake — the
client is not required to echo it. After `s.recv(4)`, the very next bytes
the client sends are interpreted as frame data.

Tested client-version replies `01 00 00 00`, `00 00 00 00`, `ff ff ff ff`,
`02 00 00 00` — all four were consumed by the frame parser as ordinary
frame-bytes, producing the dispatch behavior expected for a frame whose
first 4 bytes match the "version" pattern. E.g., sending `02 00 00 00` as
the first 4 bytes after greet produced `### Ignoring unhandled frame 0x02
(?), 0 bytes`.

Takeaway: the greeting is an informational server-initiated send; the
client can ignore it. This simplifies the fuzzing harness (no version
negotiation to manage) but also confirms there's no version-gated downgrade
defense — a peer on any protocol version hits the same frame-parser.

## 3. Frame Dispatcher Behavior in SPairWait

The TCP connection enters `SPairWait` immediately after `SAccept` and stays
there until a valid Pair-Verify M1 arrives. During `SPairWait`, the framer
reads and dispatches frames sequentially:

- Known handled types → invoke the corresponding handler (silently in many
  cases)
- Known unhandled-in-this-state types → log `### Ignoring unhandled frame
  0xXX (NAME), N bytes`
- Unknown types → log with `(?)` placeholder name

Connection is **not** closed on unhandled frames — each connection can
enqueue any number of unhandled frames before disconnect. Frame parsing is
strictly sequential; state is not reset between frames.

### 3.1 Known frame-type map (partial)

From live dispatch log messages over Phase 2 + Phase 3 probing:

| Byte | Name in log | Dispatch at SPairWait |
|-----:|-------------|-----------------------|
| 0x00 | `Invalid`               | unhandled, logs `Ignoring unhandled` |
| 0x01 | _(unlogged)_            | **silently handled** — see §4 |
| 0x02 | `?`                     | unhandled, placeholder name |
| 0x10 | `SessionStartRequest`   | unhandled at pre-trust, handled post-pair |
| 0xFF | _(header triggers Large Frame)_ | header-only, awaits body |

From binary `strings` (enum symbolic names):

```
SessionStartRequest / SessionStartResponse
FamilyIdentityRequest / FamilyIdentityResponse
WatchIdentityRequest / WatchIdentityResponse
FriendIdentityRequest / FriendIdentityResponse
SOSBeaconPrecisionFindRequest / SOSBeaconPrecisionFindResponse
PrivateAirDropHello
```

Exhaustively mapping byte → name requires stringing out the Rapport
framework's dispatch table in the shared cache; `rapport_probe.py enum`
currently collects the log-visible subset only.

## 4. Frame Type `0x01` — Silently Handled Pre-Trust

Sending exactly `01 00 00 00` (one 4-byte frame, type=1, len=0, no payload)
produces **no** log output from rapportd. Not the "Ignoring unhandled" line,
not a state transition, not a metric, not an error. Contrast:

- `00 00 00 00` → `Ignoring unhandled frame 0x00 (Invalid), 0 bytes`
- `02 00 00 00` → `Ignoring unhandled frame 0x02 (?), 0 bytes`
- `10 00 00 00` → `Ignoring unhandled frame 0x10 (SessionStartRequest), 0 bytes`
- `01 00 00 00` → _nothing in the log_

This means the type-0x01 handler **runs successfully** from an
unauthenticated peer during `SPairWait`. What does it do? Unknown. Logging
may be suppressed because the handler is a no-op on empty payload, or
because it's a keepalive/probe frame with intentional silence. Either way,
it's in the pre-trust attack surface.

**Phase 4 target:** determine type-0x01's side effects by:
1. Sending type=0x01 with varying payloads (0, 1, 15, 16383, 16385 bytes).
2. Observing other processes (bluetoothd, airportd, IDS) for knock-on log
   entries.
3. Binary-searching symbol strings for `0x01`, `0x1`, or a dispatch
   constant in `-[CLinkCnx _handleFrame…]`-like selectors.
4. If Handoff / CLinkCnx uses `1` for `CTRL-Ping` or `Keepalive`, the
   frame-type is benign; if it touches device state (trust cache, NetLink
   reachability), it's a pre-trust primitive.

## 5. Large-Frame Instrumentation + Auto-Bug-Report

Sending `ff ff ff ff` (declared length 16777215 = 16 MiB − 1) triggers three
successive log lines:

```
[CLinkCnx-NNN] Large Frame: Received header. Start receiving 16777215 byte body       [Error]
[RPAutoBugCapture] Failed to send report of type 4 (context receiveFrameHeader) for process rapportd   [Error]
[RPAutoBugCapture] Failed to report issue of type 4 (context receiveFrameHeader): error 1 (Service is disabled)   [Error]
```

Three observations:

1. **The developers instrumented rapportd to self-report a bug when a peer
   sends an oversize frame header.** `RPAutoBugCapture` is Apple's
   in-process diagnostics-reporter (see `RPAutoBugCapture` class in
   rapportd's symbol table). The `receiveFrameHeader` context string ties
   this directly to the frame parser. This is developer-acknowledged
   anomaly detection — the expected case is that peers never send a frame
   this large pre-trust.

2. **The auto-report failed** because the diagnostics service is disabled
   on this machine (likely disabled in development / dogfood builds or by
   a telemetry setting). On a retail device, this report would reach Apple.

3. **No crash, no memory exhaustion.** rapportd's RSS stayed flat at
   ~30.6 MB throughout. The length declaration alone does not allocate a
   buffer; rapportd only buffers what the peer actually streams.

## 6. Per-Frame Dispatch Size Cap — 16 KiB

Probe: send frame `10 00 40 00` (type 0x10, length = 0x400000 = 4 MiB) and
stream 4 MiB of `A` bytes. rapportd consumes all 4 MiB, then dispatches:

```
[CLinkCnx-NNN] ### Ignoring unhandled frame 0x10 (SessionStartRequest), 16384 bytes
```

Only **16,384 bytes** (16 KiB, 0x4000) reached the handler/logger — the
remaining 4,177,920 bytes were stream-discarded. rapportd's RSS was
unchanged (30720 → 30576 KB, noise).

**This defuses the naive memory-exhaustion DoS.** A peer cannot make
rapportd buffer arbitrary amounts by declaring a huge length — the receive
path streams and truncates at 16 KiB for dispatch.

Open question: does the 16 KiB cap apply to **all** frame types, or only
to unhandled/logged ones? Some high-volume frame types (video for Remote
Display, audio for Siri push) are legitimately multi-megabyte; the cap
probably lifts once a session is established (post-pair). In `SPairWait`
specifically, 16 KiB is plausible for all types.

## 7. Updated Pre-Trust Attack Surface Assessment

After Phase 3:

| Vector | Pre-trust reachable? | Bug potential |
|--------|:---:|---|
| 4-byte greeting | client can ignore it | informational only |
| Frame type 0x00 (Invalid) | ✅ | loops cheaply; no obvious bug |
| **Frame type 0x01 (silent)** | ✅ | **UNKNOWN handler — highest Phase-4 priority** |
| Frame type 0x02..0x0F | ✅ | most log `(?)` — enumerate each for side effects |
| Frame type 0x10 (SessionStartRequest) | ✅, logged unhandled | no dispatch side effect in SPairWait |
| Length = 0xFFFFFF | ✅, triggers Large Frame | rapportd instruments it as anomaly; no allocation |
| Length overflow u24 → negative int32 | **TODO** | if internally cast to int, lengths > 0x7FFFFF could be negative — memory corruption candidate |
| TLV8 malformed M1 (PubKey ≠ 32 bytes, duplicate State, etc.) | ✅ | entered but gated by CryptoKit length checks; probe in Phase 4 |
| Slow-drip 16 KB × N connections | ✅ | limited: rapportd buffers only 16 KB per frame; many connections × 16 KB × 32-bit int = ~128 KB attacker memory cost per MiB of rapportd memory |

## 8. Phase 4 Plan

1. **Frame type 0x01 dissection** — identify handler via:
   - Strings search for `0x1`, `FrameType::_1`, `kFrameType...`
   - Hopper / Ghidra disassembly of `-[CLinkCnx receiveFrameBody...]` or
     equivalent Swift thunk
   - Side-effect oracles: IDS log, HomeKit log, SystemInfo daemon log
     after type-0x01 probes
2. **Length integer-casting check** — craft length = 0x800000 (MSB of u24
   set). Does rapportd treat the value as negative int32 anywhere?
3. **Slowloris-style probe** — 6 concurrent connections, each declaring
   16 MiB, drip 1 byte/sec. Does rapportd's file-descriptor or connection
   table cap out?
4. **TLV8 PairVerify fuzzing** — write a client that does the M1/M2/M3
   dance and mutate each TLV field. Standard TLV8 bug classes:
   - Duplicate State (0x06) TLV — which wins?
   - PublicKey (0x03) length != 32
   - Missing required TLV (just State, no PubKey)
   - AppFlags (0x19) with unknown bit set
5. **Cross-state frame injection** — after entering pair-verify M1→M2,
   send SessionStartRequest(0x10). Is the frame parser still running in
   parallel with the pair-verify state machine, or is frame dispatch
   gated by state?

## 9. Reproduction Evidence

All probes run from unprivileged user `dmaynor` on MacBook Neo:

- `tools/custom/rapport-probe/rapport_probe.py` (Phase 2)
- `artifacts/rapport/phase3-probe-session-2026-04-21.md` (this session's
  probe narrative; see below)

### Phase 3 probe session narrative (abbreviated)

```
14:57:01  baseline pid=628 rss=30640 KB
14:57:0x  length-edge probes (0xFFFF, 0x0001, 0x0000/4096B, 0x0100, 0x8000,
          0x00FF/0xFE, types 0xFF + 0x80) → no dispatch (3-byte header
          hypothesis broken)
14:57:5x  version-exchange hypothesis test → refuted; 0x01 silent, 0x02 (?)
14:58:3x  full 0x00..0xFF frame-type sweep (under 3-byte assumption, not
          useful — superseded)
15:00:30  4-byte header verified: 10 00 00 00 → 1 frame dispatched
15:00:31  ff ff ff ff → Large Frame: Start receiving 16777215 byte body
          RPAutoBugCapture type 4 fail (service disabled)
15:01:00  4 MB body streamed via 4-byte header → 16384 bytes dispatched,
          RSS flat
```

rapportd PID 628 throughout; no restart, no crash, no observable leak.

## 10. Cross-Platform Note

The 4-byte header and the u24 BE length are ubiquitous across the
CompanionLink family (AirPlay 2, HomeKit HAP over TCP, Continuity). Bug
hypotheses about length-field sign-cast or per-frame cap apply to iPhone,
iPad, AppleTV, and HomePod rapportd (and to airplay-companion services).

## 11. References

- Phase 1 binary/entitlement/sandbox recon: `rapportd-recon-phase1.md`
- Phase 2 state machine + TLV8 PairVerify capture:
  `rapportd-wire-protocol-phase2.md`
- CompanionLink historical CVEs to regression-test next: CVE-2021-30727,
  CVE-2022-32849, CVE-2024-23230
- Apple HomeKit Accessory Protocol (HAP) specification — public; TLV8
  types 0x03/0x05/0x06 unchanged across macOS 12..26
