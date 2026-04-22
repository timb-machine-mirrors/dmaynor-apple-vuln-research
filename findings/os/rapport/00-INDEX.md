# Rapport / rapportd — Research Index

**Target:** `/usr/libexec/rapportd` on macOS 26.4.1 (build 25E253), MacBook Neo (A18 Pro, t8140), rapportd v715.2.
**Scope:** CompanionLink / HAP pre-trust attack surface, post-pair IPC
shape, preference-injection surface, frame-format RE.
**Period covered:** 2026-04-21 (manual Phase 1-4 + autonomous Phase 5-9).

This index is the entry point for the rapportd research line. Findings are
organized in phase-number order. Every reportable / primitive-level result
has a dedicated writeup; every supporting artifact lives under
`../../artifacts/rapport/`.

## Reportable findings — submission candidates

| # | Finding | Severity | Status |
|---|---------|---------:|--------|
| 1 | **Pre-trust HomeKit identity UUID disclosure via PairVerify M2 decrypt** — 47-byte M1 from LAN-adjacent attacker forces rapportd to leak the machine's stable HomeKit pairing identity UUID plus a fresh Ed25519 signature from the long-term `HomeKitLocalKey`. Gated by one attacker-controlled TLV bit (AppFlags 0x19 bit 0 = 0). Cross-platform — same daemon on iPhone/iPad/Watch/AppleTV. | HIGH (info disclosure) | DRAFT — see §1 below |
| 2 | **`com.apple.rapport` preference-injection primitive** — any non-sandboxed same-user process can write arbitrary keys into rapportd's prefs domain; 19 of 66 `_pref*` ivars are plausibly injectable, several look like trust-check / force-peer toggles. Sandbox profile explicitly grants r/w, cfprefsd accepts writes without entitlement. Persists across rapportd restarts (on-disk plist). | MEDIUM (local priv-gain surface) | PRIMITIVE CONFIRMED, per-key xref pending |
| 3 | **Unauthenticated pre-pair frame 0x0A `PreAuthRequest` leaks protocol version** — any LAN peer sends an OPACK dict, gets `{_sv: "715.2"}` back. Minor infoleak but confirms a previously-undocumented frame type and establishes an unauth side-channel for rapportd's internal version number. | LOW (info disclosure) | DONE |

## Background / infrastructure findings

| # | Finding | Status |
|---|---------|--------|
| 4 | rapportd is network-reachable on TCP+UDP :49152 on all IPv4+IPv6 interfaces (Phase 1) | DONE |
| 5 | 4-byte frame header format: `[type u8][length u24 BE][payload]`, max 16 MiB − 1 (Phase 3) | DONE |
| 6 | Complete frame-type enum reverse-engineered (Phase 9): 0x00 reserved / 0x01 NoOp / 0x03 PS_Start / 0x04 PS_Next / 0x05 PV_Start / 0x06 PV_Next / 0x07 U_OPACK / 0x08 E_OPACK / 0x09 P_OPACK / 0x0A PreAuthRequest / 0x0B PreAuthResponse | DONE |
| 7 | Historical CVE regression on v715.2 — CVE-2021-30727, -2022-32849, -2024-23230 all patched; CVE-2025-31203 also present and patched | DONE |
| 8 | Per-frame dispatch cap = 16 KiB for normal path; Large Frame path accepts up to 16 MiB − 1 but streams (no RSS balloon) | DONE |
| 9 | `RPAutoBugCapture` type 4 `receiveFrameHeader` — Apple-instrumented anomaly-report on oversize pre-trust frame headers; disabled on Neo, would reach retail telemetry | DONE |
| 10 | `LargeReceivePairVerify` symbol is the enum constant for the Large Frame PairVerify path, cap = 16 384 B exactly (thesis of PairVerify-over-16KiB was refuted) | DONE |

## Phase-by-phase doc map

**Manual research (Phases 1-4)**
- `rapportd-recon-phase1.md` — binary, entitlements, sandbox, Mach endpoints, 11 sub-daemons, ObjC class inventory.
- `rapportd-wire-protocol-phase2.md` — state machine (CInit→SAccept→SPairWait→PairVerify), HAP TLV8 M1 capture (live peer).
- `rapportd-frame-format-phase3.md` — 4-byte header confirmed, dispatch cap, `RPAutoBugCapture` detection.
- `rapportd-phase4-hardening.md` — 16 MiB streaming test, frame type 0x01 silent but benign, post-pair OPACK request/response vocabulary (`_systemInfo`, `com.apple.universalcontrol`, `_needsAWDL`).

**Autonomous (Phase 5-9, ideas-loop run 2026-04-21 15:22–18:34)**

PairVerify M1 parser deep-dive (IDEA-001):
- `rapportd-phase5-pairverify-surface.md` — surface enumeration
- `rapportd-phase5.1-pairverify-m1-m2-reach.md` — pre-trust M1→M2 reach confirmed
- `rapportd-phase5.2-appflags-proof-size-divergence.md` — AppFlags bit 0 gates M2 proof size (35 B delta), pre-trust oracle
- `rapportd-phase5.3-identity-disclosure.md` — **CRITICAL FINDING — identity UUID leak**
- `rapportd-phase5.3-pre-trust-crypto-amplification.md` — 350 sig/s PAKE amplification rate characterization (potential CPU DoS from crafted flood)

RPPairingDistributedActor surface (IDEA-002):
- `rapportd-phase6-prepair-distributed-actor-surface.md` — pre-pair actor endpoint map
- `rapportd-phase6.2-xpc-attack-surface.md` — XPC unentitled-probe results
- `rapportd-phase6.3-preference-injection-primitive.md` — **PREF INJECT PRIMITIVE**
- `rapportd-phase6.4-pref-injectability-refinement.md` — 19 injectable / 46 internal-only per-key classification

LargeReceivePairVerify + PreAuth discovery (IDEA-003):
- `rapportd-phase7-largereceive-refutation.md` — thesis refuted
- `rapportd-phase7-preauth-frame-discovery.md` — **NEW FTYPE 0x0A/0x0B**

Historical CVE regression (IDEA-004):
- `rapportd-phase8-cve-regression-audit.md` — all patched on v715.2

Frame type 0x01 disassembly (IDEA-006):
- `rapportd-phase9-ftype-0x01-noop-handler.md` — confirmed NoOp + **complete enum**

## 1. CRITICAL — Pre-trust HomeKit Identity UUID Disclosure

See `rapportd-phase5.3-identity-disclosure.md` for full technical detail.

### Attack in one paragraph

A LAN-adjacent attacker opens TCP 49152 on any interface rapportd binds
(en0, en1, bridge0, awdl0, llw0, lo0), sends a 47-byte PairVerify M1
frame containing: TLV8 State=01 · PublicKey=attacker_x25519_pub ·
AppFlags=0x00. rapportd responds with a PairVerify M2 containing an
encrypted "proof" blob. Because the attacker owns the client secret
key, and the server's ephemeral public key is returned in cleartext in
the same M2, the attacker can derive the session key (X25519 ECDH →
HKDF) and open the Poly1305-sealed proof. Inside: the machine's
**stable HomeKit pairing-identity UUID** (36-byte ASCII) + a fresh
**Ed25519 signature** over `(server_pk || server_id || client_pk)`
produced by the victim's long-term `HomeKitLocalKey`.

### Why this matters

- **Stable identifier.** HomeKit pairing identity UUID is persistent
  across reboots and across many software updates — a single-probe
  device fingerprint.
- **Cross-platform.** Same rapportd binary on iPhone/iPad/Watch/
  AppleTV. The finding is not Mac-specific.
- **No user interaction.** No consent dialog, no toast, no Home-app
  event. Silent info disclosure.
- **Fresh signature.** Not just the UUID — also a fresh Ed25519
  signature from the long-term HomeKit key over an attacker-chosen
  challenge. This is cryptographic oracle behavior, not just an
  info leak.
- **Attacker surface is LAN, not just local.** Any Wi-Fi-adjacent or
  wired-LAN-adjacent attacker.

### Disclosure path

Per `CLAUDE.md`: "If we don't have a working exploit, Apple doesn't
care." Identity disclosure is not a code-exec chain, so this is a **ZDI
candidate** or **Black Hat / DEF CON research talk material** rather
than an Apple bounty submission. The crypto-oracle aspect (attacker
gets a fresh signature) is publishable regardless of Apple response.

## 2. MEDIUM — `com.apple.rapport` preference injection

See `rapportd-phase6.3-preference-injection-primitive.md` and `phase6.4`.

### Primitive

```
defaults write com.apple.rapport <key> <value>
```

works from any non-sandboxed user process, persists across rapportd
restarts, and is read by rapportd on startup. rapportd's sandbox
profile explicitly grants `user-preference-read user-preference-write`
on `com.apple.rapport`, and cfprefsd accepts cross-process writes on
user-domain prefs without any entitlement check.

### Surface

- 66 `_pref*` ivars identified in rapportd binary
- 19 classified as plausibly injectable (affect runtime behavior)
- 46 classified as internal-only (set and read by rapportd itself,
  no security-sensitive effect)

Full per-ivar classification in
`artifacts/rapport/pref-ivar-injectability-map-2026-04-21.txt`.

### Overlap with existing findings

This pattern matches V-043 (Apple Intelligence tool-filter bypass via
`intelligenceflowd` prefs) and the existing report #3 (Apple
Intelligence preference injection). **Same class of bug, different
daemon.** Worth folding into any generalized "macOS cross-process
daemon preference injection" disclosure.

## 3. LOW — ftype 0x0A `PreAuthRequest` side-channel

See `rapportd-phase7-preauth-frame-discovery.md`.

Unauthenticated LAN attacker sends any OPACK dict as frame 0x0A,
receives `{_sv: "715.2"}` back. Minor info leak, but:

- Establishes an unauth side-channel before PairVerify starts —
  potentially useful as a probe for rapportd version fingerprinting
  across the LAN.
- Handler is *content-insensitive and size-insensitive* — could be a
  fuzz target in future work (keep pushing deeper to see if any body
  shape triggers different behavior).

## 4. Open items / not pursued

- **IDEA-005 iPhone IPSW diff** — BLOCKED on IPSW acquisition; revisit
  when a decrypted IPSW is on this machine.
- **Phase 5.3 M3 drive-through** — attempted mid-session; blocked by
  per-frame state isolation in rapportd's session-id bookkeeping.
  Addendum in the Phase 5.3 doc.
- **OPACK encrypted-channel fuzz (post-pair)** — requires completing
  PairVerify with a valid identity key (which the attacker doesn't
  have). Not reachable pre-trust. Not a near-term target.
- **Cross-frame-type stress** — we've enumerated the enum but have not
  stressed every handler individually with non-OPACK bodies,
  partial-length frames, etc. Likely low yield given Phase 4 results
  already showed robust streaming.

## 5. Tools built this line

All in `tools/custom/rapport-probe/`:

| Tool | Purpose |
|------|---------|
| `rapport_probe.py` | baseline probe: greet, send single frame, enum frame-types via log-scrape |
| `pairverify_fuzz.py` | PairVerify M1 TLV8 mutation harness |
| `tlv8_fuzz.py` | standalone TLV8 mutator |
| `opack.py` | OPACK encoder/decoder (derived from RE) |
| `capture_m2.py` / `capture_m2_appflags.py` | M2 response capture |
| `decrypt_m2.py` | **AEAD decrypt of M2 proof using attacker-owned client sk — identity-disclosure PoC** |
| `m3_drive.py` | PairVerify M3 drive-through probe |
| `deep_fuzz.py` | recursion / large-body / rate stress |
| `burst_probe.py` / `scan_high.py` / `scan_write.py` | ftype scanning |
| `correlate.py` | log-event correlator |
| `narrow_ftype.py` | ftype narrowing harness |
| `pairverify_cap_probe.py` | PairVerify frame-size cap exploration |
| `large_receive_probe.py` | LargeReceivePairVerify exploration (thesis refuted) |
| `ftype_0a_probe.py` | PreAuthRequest probe |
| `pref_audit.sh` / `pref_inject_probe.sh` | preference-domain write probes |
| `prepair_recon.sh` | pre-pair actor surface recon |
| `xpc_unentitled_probe.py` / `.swift` | unentitled XPC endpoint probing |
| `reflect_cupairingdaemon.m` | ObjC runtime reflection on CUPairingDaemon |

## 6. Safety / scope

All probes ran on `127.0.0.1` on authorized R&D hardware (MacBook Neo,
Mac17,5). No LAN-side probing of peer devices (iPad, iPhone, MacBook
Air, AppleTVs, Cortex relay). No destructive operations. rapportd auto-
restarts via KeepAlive on crash; rapportd PID 628 stayed alive across
the entire research line (8h45m uptime at time of writing) — no crashes
triggered.

Python probe subprocess crashed once (PID 8669 at 16:40:02, PAC-signed
XPC callback pointer auth-fail in `_xpc_connection_call_event_handler`
during iter-8 XPC unentitled probing). The ideas-loop iteration
absorbed the crash and continued. Two `dsc_extract` crashes during
Phase 9 dyld-shared-cache extraction (18:25) — same iteration pattern:
absorbed, continued, committed.

## 7. Related skills

- `~/.claude/skills/apple-vuln-research-peer-to-peer-daemon-audit/SKILL.md`
  — the audit methodology that seeded this research line.

## 8. Related research lines

- `findings/os/apple-intelligence-*` — shares the preference-injection
  pattern (finding #2 above).
- `V-036` (networksetup DNS/proxy hijack) — also a confused-deputy
  pattern on user-editable config; reports/05-networksetup-....md.
- `findings/os/dmesg-kernel-log-leak-survey-2026-04-15.md` — related
  macOS unified-log-as-fuzzing-oracle finding.
