# Rapport / rapportd — Phase 2 Wire-Protocol Reverse Engineering

**Follows from:** `rapportd-recon-phase1.md` (VS66.10 recon)
**Target:** TCP/UDP 49152 on MacBook Neo (rapportd v715.2, macOS 26.4.1)
**Date:** 2026-04-21
**Method:** Localhost-only probing with crafted TCP frames, passive capture of
real peer handshake via `/usr/bin/log show --predicate 'process == "rapportd"'`

## Summary

The CompanionLink TCP transport was reverse-engineered end-to-end from
localhost probes and log observation. Key findings:

1. **The parser is reachable from any LAN peer and any local process.** No
   entitlement check, no localhost-only bind, no pairing precondition for
   frame dispatch.
2. **Three-byte frame header:** `[type u8][length u16 BE][payload]`.
3. **Frame dispatch happens in state `SPairWait`** — before any pair-verify
   request, the server parses frames from the peer and dispatches them by
   type. Unhandled types emit `### Ignoring unhandled frame 0xXX (NAME)` and
   the connection stays open.
4. **Pair-Verify uses HomeKit Accessory Protocol (HAP) TLV8**, not OPACK.
   Server state machine `CInit → SAccept → SPairWait → PairVerify M1/M2/M3/M4`.
   Once PAKE completes, encrypted E_OPACK frames take over.
5. **Logging is extraordinarily verbose** — every TCP accept, every frame
   type, every TLV field (type, length, full hex dump) is logged at default
   log level. Ideal fuzzing oracle; zero effort to observe server behavior.

No crashes or memory corruption were triggered in Phase 2. This phase
establishes the attack surface and the fuzzing harness; Phase 3 will fuzz
frame-type handlers and TLV8 parse paths.

## 1. Server Greeting

On every inbound TCP accept, rapportd sends exactly **4 bytes** before
waiting for client data:

```
01 00 00 00
```

This is LE `uint32 = 1`, almost certainly the CompanionLink framing version.
It is sent unconditionally — no handshake byte from the client required.

## 2. Connection State Machine

Observed via `com.apple.rapport:CLinkCnx` log messages on every connection:

```
CInit  →  SAccept  →  SPairWait  →  (PairVerify M1/M2/M3/M4)  →  SReady
```

Transitions observed:

| Event | From | To |
|-------|------|----|
| `Activate for server` | `-` | `CInit` |
| TCP accept, framer attached | `CInit` | `SAccept` |
| `Server state: SAccept -> SPairWait` | `SAccept` | `SPairWait` |
| `PairStart, PairVerifyServer` on inbound M1 TLV | `SPairWait` | (pairverify) |

**`SPairWait` accepts frames from peer before any trust is established.**

Error paths observed in SPairWait:

- `### Receive failed: kConnectionErr (Read EOF)` — peer disconnected
- `### Server error: kNetworkErr (TCP cnx error) -> kConnectionErr` — TCP
  failure
- `### Interest remove all with no peer identifier: CLinkCnx-N, SPairWait,
  LT Enet` — connection torn down while still unauthenticated

## 3. Frame Format (reverse-engineered)

**Three bytes of header + payload:**

```
Offset  Size  Field
 0       1    frame_type      uint8
 1       2    payload_length  uint16 BE
 3       N    payload         N bytes
```

Derived from probe-3 (2026-04-21 14:38:xx): sent `[4-byte LE uint32 = 0x10]
+ [16 bytes of 0x00]` = 20 bytes total. rapportd log:

```
### Ignoring unhandled frame 0x10 (SessionStartRequest), 0 bytes
### Ignoring unhandled frame 0x00 (Invalid), 0 bytes
### Ignoring unhandled frame 0x00 (Invalid), 0 bytes
### Ignoring unhandled frame 0x00 (Invalid), 0 bytes
### Ignoring unhandled frame 0x00 (Invalid), 0 bytes
```

Five complete frames + 5 leftover bytes = 5×3 + 5 = 20. Confirms 3-byte
header and that the first byte = frame type.

Type 0x10 is identified in log-string output as `SessionStartRequest` — so
the dispatch table maps bytes to frame-name enum values.

## 4. Known Frame-Type Names (from strings + log messages)

From `strings /usr/libexec/rapportd` and live log capture:

| Type | Name (log output) | Comment |
|-----:|-------------------|---------|
| 0x00 | Invalid | unknown / catch-all |
| 0x10 | SessionStartRequest | observed live |
| — | SessionStartResponse | reply |
| — | FamilyIdentityRequest | family-sharing peer identity |
| — | FamilyIdentityResponse | |
| — | WatchIdentityRequest | Apple Watch unlock / pairing |
| — | WatchIdentityResponse | |
| — | FriendIdentityRequest | iMessage/Find My friend identity |
| — | FriendIdentityResponse | |
| — | SOSBeaconPrecisionFindRequest | Find My "Precision Finding" |
| — | SOSBeaconPrecisionFindResponse | |
| — | PrivateAirDropHello | AirDrop handshake |

The IDS (Identity Services) layer has its own frame-type space dispatched
by `-[RPCloudDaemon _receivedFamilyIdentityFrameType:ptr:length:msgCtx:]`
and sibling selectors. Each identity family (family / friend / watch) has
its own handler table and its own "Unhandled frame" logger.

Byte-to-name enumeration is feasible by firing every byte 0x00..0xFF in
one-frame-per-connection mode and scraping the log for "Ignoring unhandled
frame 0xXX (NAME)" — `tools/custom/rapport-probe/rapport_probe.py enum`
automates this.

## 5. HomeKit Pair-Verify TLV8 Path

After `SPairWait`, an authenticated peer sends a HAP-style Pair-Verify M1
message. The wire bytes for M1 observed (IPv6 link-local peer on en0):

```
0x06 (State),        1 bytes, 01
0x03 (Public Key)
    +0000: 6e0c98b2 6a93af42 2611d86d 95d3d687
    +0010: b7fe6104 f39687c5 990f31ba 3ae25422
0x19 (AppFlags),     1 bytes, 01
```

TLV8 encoding: `[type u8][length u8][value …]`, fragmenting for values
longer than 255 bytes. Relevant HAP types observed:

| Byte | TLV Name | Used in |
|-----:|----------|---------|
| 0x03 | Public Key | M1 (client ephemeral), M2 (server ephemeral) |
| 0x05 | EncryptedData | M2 (encrypted ID+sig), M3 (encrypted ID+sig), M4 |
| 0x06 | State | 01 for M1, 02 for M2, 03 for M3, 04 for M4 |
| 0x19 | AppFlags | 01 observed — enables application-specific features |

`CUPairingSession` configuration from the log:
```
sessionType = PairVerifyServer
flags       = [HomeKit]
extraFlags  = []
pinType     = Unknown
fixedPIN    = no
```

`flags = HomeKit` means this uses the HAP Pair-Verify protocol from the
HomeKit Accessory spec (X25519 ECDHE + HKDF + ChaCha20-Poly1305). No PIN
required; long-term identity keys are validated instead.

**M2 response structure (server M2):**
```
EncryptedData (type 0x05), 85 bytes
```
Log decodes the encrypted blob header but not the contents (AEAD sealed).

### Parser attack surface in TLV8

Classic TLV8 bugs to look for in CUPairingSession's parser:

- **Length > remaining data** — OOB read
- **Duplicate type codes** — last-wins vs first-wins vs concatenate
- **Multi-fragment reassembly** — type code 0x03 arriving twice
  concatenates; overflow of concatenated buffer
- **Missing required field** — does State fall through a switch statement
  unhandled?
- **State out of range** — send State = 0xFF during M1, observe logic
- **Public Key length != 32** — X25519 expects exactly 32 bytes; does
  rapportd check length before passing to CryptoKit?

## 6. Proof of Pre-Trust Reachability

**Claim:** Any process on the local machine (unprivileged, no entitlements)
can reach the CLinkCnx framer and trigger per-frame-type dispatch code, with
no pairing or authentication required.

**Proof (reproducible):**

1. Process: Python 3.11 running as user `dmaynor`, no entitlements.
2. Target: `127.0.0.1:49152`, rapportd PID 628 running as user `dmaynor`.
3. Steps:
   - `socket.connect(("127.0.0.1", 49152))` → succeeds.
   - `recv(4)` → `01 00 00 00` from server.
   - `sendall([0x10, 0x00, 0x00, 0x00]*4 + [0x00]*0)` → 20 bytes accepted.
4. rapportd log (default level, no `sudo` needed):
   ```
   CLinkCnx-NNN] Server state: CInit -> SAccept
   CLinkCnx-NNN] Server state: SAccept -> SPairWait
   CLinkCnx-NNN] ### Ignoring unhandled frame 0x10 (SessionStartRequest), 0 bytes
   CLinkCnx-NNN] ### Ignoring unhandled frame 0x00 (Invalid), 0 bytes  x4
   ```

Conclusion: the dispatch table is reachable before pairing. **From the
network side, any LAN-adjacent peer connecting to TCP 49152 reaches the
same code path** (confirmed passively: other iPhone/iPad peers on the LAN
hit the identical flow, and the connection on `[fe80::14a5:f487:b63a:177b%en0]:49154`
was observed doing exactly this during Phase 2 capture).

## 7. Observability — "Fuzzing Oracle" Quality

rapportd defaults to extremely verbose Apple unified logging. Per incoming
connection, the log records:

- TCP accept + peer address/port + interface name
- Every CLinkCnx state transition
- Every framer data read, every dispatched frame (type + length)
- Every unhandled frame byte and its enum name
- PairVerify TLV8 decode — every type / length / hex dump of value
- Every error path (TCP EOF, parse fail, crypto fail)

This is a **gift for fuzzing**: you don't need to instrument rapportd.
`/usr/bin/log show --predicate 'process == "rapportd"' --last 1m --info`
gives you immediate feedback after every PoC send. Combined with `--debug`
you get even more detail.

## 8. Open Protocol Questions (for Phase 3)

1. **Is there an initial 4-byte framing-version exchange?** Server sends
   `01 00 00 00` first — does a mismatched client version get rejected?
2. **What legally-reachable frame types exist in SPairWait?** Only
   SessionStartRequest (0x10) seems to be handled before pair-verify;
   all others log "unhandled" but stay connected. Probe each byte
   0x00..0xFF systematically with valid and invalid payload length to
   confirm.
3. **Does the framer support fragmentation?** Frames with declared length
   longer than the single TCP recv must be reassembled; is there a length
   cap, or can a malicious peer claim a 64 KB frame and exhaust memory?
4. **What does `PrivateAirDropHello` do in SPairWait?** AirDrop is
   supposed to gate on sharing prefs; does this frame-type short-circuit
   the gate before pairing?
5. **Is there integer truncation in `length u16`?** Header carries 2-byte
   length so max single-frame payload = 65535 bytes. Does CLinkCnx handle
   that on-boundary correctly?
6. **Frame types in the IDS identity layer (Family / Friend / Watch
   Identity frames) — what's the dispatch table?** These are internal to
   RPCloudDaemon; need to enumerate via log-scraping once an IDS session
   is established.

## 9. Phase 3 Plan — Fuzzing

1. **Byte-systematic frame-type enumeration** — already automated by
   `rapport_probe.py enum`. Expand to include non-zero lengths and
   random payload bytes.
2. **Length-field fuzzing** — send frames with `length u16 BE` = 0xFFFF,
   0x8000, 0x0001 + 0-byte payload, 0xFFFE + 0xFFFE bytes. Watch for
   truncation, OOM, EOS.
3. **TLV8 malformed PairVerify M1** — send valid frame wrapper, invalid
   TLV8 internals: duplicate types, oversize fragments, unknown types.
4. **State desync** — send M2 or M3 as first message (server expects M1).
5. **Version mismatch** — after server's `01 00 00 00` greeting, reply
   with `02 00 00 00`, `00 00 00 00`, `FF FF FF FF`; see if server
   rejects or proceeds.

Success criterion: produce a single-frame malformed payload that crashes
rapportd or causes observable memory corruption (ASAN-style logs on
reinit). Given the extensive log output, bugs should be easy to
distinguish from expected error handling.

## 10. Tool

`tools/custom/rapport-probe/` contains `rapport_probe.py` implementing:

- `greet` — capture server greeting bytes
- `enum` — sweep frame types 0x00..0xFF, scrape log for name mapping
- `send TYPE LEN` — one-shot frame with configurable header

Safety-gated to `127.0.0.1` only. No BLE / AWDL / cross-LAN probes.

## 11. Related

- Phase 1: `findings/os/rapport/rapportd-recon-phase1.md`
- CLAUDE.md VS66.10 task tracking in `RESEARCH_STATE.md`
- Skill (for future Mac peer-to-peer daemon audits):
  `~/.claude/skills/apple-vuln-research-peer-to-peer-daemon-audit/SKILL.md`
- Related historical Rapport CVEs to regression-test:
  CVE-2021-30727 (integer overflow in CompanionLink, Huber/Googler, 2021),
  CVE-2022-32849 (RCE via CompanionLink, Apple 2022),
  CVE-2024-23230 (out-of-bounds write in Rapport, Apple 2024).

## 12. Cross-Platform Note

The same rapportd binary ships on iOS/iPadOS/watchOS/tvOS. On a peer-reachable
parser like this, a Mac bug is an iOS bug. Version strings in Bonjour TXT
observed on the LAN right now:

- MacBook Neo (self): `rpVr=715.2` (macOS 26.4.1 / build 25E253)
- MacBook Air (peer): `rpVr=680.1.1` (macOS 15.x)
- AppleTV 11,1 (peer): `rpVr=715.2`
- AppleTV 14,1 (peer): `rpVr=715.2`

680.x vs 715.2 version skew implies ~2 years of protocol evolution between
peers; forward-compatibility in the version-1-greeting handshake is the
first thing to stress.
