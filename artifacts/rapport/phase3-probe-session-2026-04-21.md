# Phase 3 probe session — 2026-04-21 14:57..15:01 EDT

Target: TCP 49152 on 127.0.0.1, rapportd PID 628, RSS 30.6 MB baseline.
All probes from unprivileged Python. No peer-side probing.

## Length-edge probes (14:57:01 — 14:57:05)

Sent 8 frames with 3-byte header hypothesis. Nothing dispatched — hypothesis broken.
```
declared=0xFFFF payload=0     → no dispatch
declared=0x0001 payload=0     → no dispatch
declared=0x0000 payload=4096  → no dispatch
declared=0x0100 payload=0x100 → no dispatch
declared=0x8000 payload=0     → no dispatch
declared=0x00FF payload=0xFE  → no dispatch
type 0xFF                     → no dispatch
type 0x80                     → no dispatch
```
PID unchanged (628), RSS 30640 → 30800 KB (noise).

## Version-exchange probe (14:57:52 — 14:57:57)

Sent server-greet echo of 4 different versions followed by 3×`10 00 00`.
```
client_ver=01 00 00 00 → no dispatch   (version match absorbs bytes?)
client_ver=00 00 00 00 → "Ignoring unhandled frame 0x00 (Invalid), 0 bytes"
client_ver=ff ff ff ff → no dispatch; later [452] Large Frame: Start receiving 16777215 byte body
client_ver=02 00 00 00 → "Ignoring unhandled frame 0x02 (?), 0 bytes"
```
Refutes the version-exchange hypothesis. Confirms:
- Frame header is **4 bytes**: `[type u8][length u24 BE][payload]`
- Max declared length = 0xFFFFFF = 16 MiB − 1
- Frame type 0x01 produces no log output — **silently handled**
- Frame type 0x02 is unknown-to-parser (name = `?`)
- `ff ff ff ff` triggers Large Frame path and RPAutoBugCapture type 4
  (context `receiveFrameHeader`); the auto-bug-report itself fails
  because diagnostic service is disabled on this machine

## 4-byte header verification (15:00:30 — 15:00:32)

```
10 00 00 00     → [450] Ignoring unhandled frame 0x10 (SessionStartRequest), 0 bytes
01 00 00 00     → no log (silent handler)
10 ff ff ff     → [452] Large Frame: Start receiving 16777215 byte body
                  [RPAutoBugCapture] type 4 report failed (service disabled)
10 00 01 00     → no log (64 KB is below Large Frame threshold but also no
                  dispatch log, suggesting short-read timeout before dispatch)
```

## Large-body actual transmission (15:01:00 — 15:01:17)

```
header: 10 00 40 00      (type=0x10, length=0x400000 = 4 MiB)
body:   4194304 × "A"
server: [458] Ignoring unhandled frame 0x10 (SessionStartRequest), 16384 bytes
```
**Only 16 KiB (0x4000) of the 4 MiB payload reached dispatch.** Per-frame
dispatch cap = 16 KiB. rapportd RSS unchanged (30720 → 30576 KB = noise) —
the body is streamed and discarded without buffering.

## Post-session state

```
PID:  628  (unchanged)
RSS:  30720 KB  (vs 30640 KB baseline, within noise)
VSZ:  441988912 KB  (unchanged)
ETIME: 01:45:51  (rapportd continued running normally)
```

No crash, no restart, no ballooning memory, no observable DoS.
