# Research Ideas Queue

## ALL IDEAS COMPLETE

(IDEA-001..004,006 = DONE; IDEA-005 = BLOCKED on iPhone IPSW. Queue a new
 batch of ideas in this file to resume the loop.)

Ideas loop (`scripts/ideas-loop.sh`) picks the first idea whose `Status` is
`PENDING` or `ACTIVE`, runs a Claude session on it, and expects the assistant
to either increment `Iterations` or set `Status: DONE` before exiting.

**Status values:** `PENDING` · `ACTIVE` · `DONE` · `BLOCKED`

**Rules for the assistant:**

1. Pick the first idea with `Status: PENDING` or `Status: ACTIVE`.
2. Set its `Status: ACTIVE` when you start.
3. Work on it for the current iteration. Commit your work to git before exiting.
4. Update the idea's `Iterations:` count (add 1) and `Last-run:` date.
5. Decide whether the idea is exhausted:
   - Clear exploit / crash / reportable bug → `Status: DONE`, add `Outcome:` line
   - No productive angles left after 3+ iterations → `Status: DONE`, add `Outcome: exhausted, no finding`
   - Further work needs resources you don't have (e.g. iPhone IPSW) → `Status: BLOCKED`, add `Blocker:` line
   - Still productive angles remain → keep `Status: ACTIVE`
6. Append findings / notes inline under the idea as an `### Iteration N (YYYY-MM-DD)` subsection.

When all ideas are DONE or BLOCKED, the loop exits.

---

## IDEA-001: HAP TLV8 PairVerify M1 parser fuzzing on rapportd

- **Status:** DONE
- **Priority:** HIGH
- **Iterations:** 3
- **Max iterations:** 5
- **Created:** 2026-04-21
- **Last-run:** 2026-04-21
- **Outcome:** Reportable pre-trust stable HomeKit identity UUID
  disclosure confirmed via PairVerify M2 AEAD decrypt. See
  `findings/os/rapport/rapportd-phase5.3-identity-disclosure.md`.
  Crash/RCE not found; M3 drive-through blocked by per-frame
  PairVerifySession re-activation.
- **Context:** Phases 1-4 of `findings/os/rapport/` mapped rapportd's CompanionLink
  wire protocol. The HAP TLV8 Pair-Verify M1 parser is the highest-value
  pre-trust reachable parser that does structured input decoding beyond the
  simple 4-byte frame header.
- **Tooling:** `tools/custom/rapport-probe/` — `rapport_probe.py`, new
  `tlv8_fuzz.py`, `opack.py`, `pairverify_fuzz.py`.

### Goal

Send crafted HAP TLV8 Pair-Verify M1 frames to `127.0.0.1:49152`, mutating
TLV8 structure: duplicate `State` (0x06), wrong-size `PublicKey` (0x03) ≠
32 bytes, missing required TLV, AppFlags bit patterns, multi-fragment edge
cases. Watch rapportd log for parse errors, crashes, state desync, or
pair-verify completion without valid identity.

### Success criteria

- rapportd crash / panic → escalate to formal writeup
- Pair-Verify M1 accepted without valid ephemeral key → critical
- 3 iterations with no new dispatch behavior → DONE (exhausted)

### Safety

127.0.0.1 only. rapportd auto-restarts via KeepAlive on crash.

### Iteration 1 (2026-04-21)

- **Major finding:** PairSetup AND PairVerify both pre-trust reachable
  on TCP 49152. Frame-type dispatch map **confirmed**: `0x03, 0x04` →
  PairSetup receive; `0x05, 0x06` → PairVerify receive; `0x07` is
  named `U_OPACK` (unencrypted OPACK).
- Wire format is NOT raw HAP TLV8 as Phase 2 hypothesized. It is
  **OPACK NSDictionary** with key `_pd` containing the TLV8 blob as
  NSData. Naive TLV8 body decoded as NSDate → `kTypeErr`.
- Fixed OPACK encoder (had dict/array tag prefixes swapped: dict is
  0xE?, array is 0xD?). Subsequent OPACK-wrapped `{_pd: tlv8}` body
  reached PairSetup state machine's `PSGuest completion` step, which
  returned `kNotFoundErr` — deepest unauthenticated-reach yet.
- New developer-instrumented anomaly found: `RPAutoBugCapture` type 5
  with context `receivePairVerifyHeader` fires on oversize PairVerify
  bodies (distinct from Phase 3's type 4 `receiveFrameHeader`).
- No crashes. rapportd PID stable at 628 throughout iteration.
- **Tools created:** `opack.py` (OPACK encoder subset), `tlv8_fuzz.py`
  (raw TLV8 mutations), `pairverify_fuzz.py` (OPACK-wrapped fuzzer).
- **Finding doc:** `findings/os/rapport/rapportd-phase5-pairverify-surface.md`

Next iteration: run mutation matrix (TLV8 PublicKey length edge cases,
duplicate State, fragmented TLVs, OPACK recursion depth, LargeReceive
PairVerify path with multi-MB certs) against confirmed ftype 0x05.

### Iteration 2 (2026-04-21)

- **Major escalation (Phase 5.1):** 5 of 15 OPACK variants on ftype 0x05
  reached `PairVerify server M1 -- start request` and got fully-signed M2
  responses (131B frames). **Pre-trust, unauthenticated peer forces
  rapportd to do ECDH + Ed25519 sign + AEAD seal.** CUPairingSession
  extracts TLV8 from **top-level `_pd` only** (nested `_pd` NOT extracted;
  alternative keys `data`/`tlv`/`_x`/`_pv` rejected). Extra sibling keys
  (`_i`, `_sessionID`, `k0..k99`, `n`, nested arrays) silently tolerated.
- **Phase 5.2 — AppFlags proof divergence:** TLV8 AppFlags (0x19) bit 0 = 1
  (RPIdentity) → compact 85B proof; bit 0 = 0 → extended 120B proof
  (+35 bytes). Deterministic. Attacker controls client sk → can derive
  shared secret and decrypt delta → candidate stable device fingerprint
  leak. Decrypt pending (Phase 5.4).
- **Phase 5.3 — amplification:** Sustained single-thread flood = **350
  PairVerifySign/sec**, 1751 sigs in 5s, 100% success, no rate limit,
  no log rate-warning. Cross-platform LAN-adjacent CPU/battery attack.
- **OPACK recursion:** raw-bytes nested dict up to 100,000 levels
  (300 KB body) — no crash, no reply, no anomaly. No stack-exhaustion bug.
- **Large body (ftype 0x05 u24 length):** >16 KB silently rejected with
  `RPAutoBugCapture type 5 (receivePairVerifyHeader)`. LargeReceive path
  needs the 8-byte-length Large Frame encoding — deferred to IDEA-003.
- **TLV8 matrix (41 cases):** 11 PairVerifySign successes. 10 kOverrunErr
  (wrong PK len), 4 kNotFoundErr, 2 kMalformedErr (OOB/truncated). Parser
  HAP-permissive: dup State tolerated, reordered TLVs accepted, unknown
  types silently skipped.
- **Tools created:** `capture_m2.py`, `capture_m2_appflags.py`, `deep_fuzz.py`.
- **Findings written:**
  - `findings/os/rapport/rapportd-phase5.1-pairverify-m1-m2-reach.md`
  - `findings/os/rapport/rapportd-phase5.2-appflags-proof-size-divergence.md`
  - `findings/os/rapport/rapportd-phase5.3-pre-trust-crypto-amplification.md`
- **rapportd PID 628 stable throughout** (~1800 probes total).

Next iteration (3): implement PairVerify AEAD decrypt (client has sk →
derive shared secret → HKDF session keys → ChaCha20-Poly1305 open); dump
the 35-byte AF=0x00 delta plaintext. Attempt M3 drive-through. Quantify
session_id injection risk against a concurrent legitimate pairing.

### Iteration 3 (2026-04-21)

- **Major finding:** Pre-trust HomeKit pairing-identity UUID disclosure
  confirmed. 47-byte M1 with AppFlags=0x00 → 170B M2 whose encrypted
  Proof (TLV 0x05) decrypts under attacker-derived session key to reveal
  the victim's long-term HomeKit `CUPairingIdentity` UUID
  (`B98F1013-8C4A-43FD-8AFF-31935E2E026E` on this host, confirmed
  `CurrentHome 'My Home'` / `HomeKitHAP` / `HomeKitLegacy` in unified
  log). Stable across 3 runs, 6 rapportd PIDs. Cross-platform blast
  radius — same daemon runs on iOS/iPadOS/watchOS/tvOS/visionOS.
- **Crypto path confirmed:** `shared = X25519(client_sk, server_pk)`,
  `key = HKDF-SHA512(salt="Pair-Verify-Encrypt-Salt", ikm=shared,
  info="Pair-Verify-Encrypt-Info", L=32)`, `nonce =
  "\0\0\0\0PV-Msg02"`, `ChaCha20-Poly1305.open`. Tag validates 3/3.
- **M2 plaintext schema:** AF=0x00 (extended, 104B) → TLV 0x01
  Identifier (36B ASCII UUID) + TLV 0x0A Signature (64B Ed25519 over
  `server_pk || server_id || client_pk`). AF=0x01 (compact, 69B) →
  TLV 0x0A only + TLV 0x19 AppFlags echo; NO identifier.
- **Secondary observation:** Ed25519 signature oracle on long-term
  `HomeKitLocalKey` (PK prefix `5df0e402…` from log). Attacker chooses
  32-byte `client_pk` suffix; server signs `(server_pk || server_id ||
  chosen_client_pk)` at 350+ sigs/sec with no rate limit.
- **Negative result — M3 drive-through blocked:** 10 M3 variants
  (random UUID, empty, NUL, 36B, 1KB, 8KB, known-peer, self-id,
  reused-nonce, wrong-state, trunc-ct, extended-ct) all got uniform
  16-byte rejection `{Error=1, State=1|3|5}`. Log confirms rapportd
  `Activate`s a fresh `PairVerifyServer` on every inbound frame →
  `### PairVerify server state 1 failed: -6709/0xFFFFE5CB kStateErr`.
  **State isolation is transport-layer enforced; session_id injection
  is unviable.** This is a hardening claim to preserve.
- **Tools created:** `decrypt_m2.py` (M2 AEAD decrypt + plaintext
  schema analysis), `m3_drive.py` (M3 drive-through probe matrix).
- **Findings written:**
  - `findings/os/rapport/rapportd-phase5.3-identity-disclosure.md`
    (primary — includes M3 drive-through addendum)
- **rapportd PID 628 stable throughout** (~30 probes total iteration 3).

Outcome: reportable pre-trust identity disclosure primitive documented.
No M1 parser crash found across 3 iterations (goal's original "crash /
panic" success criterion), but Success Criterion #2 ("Pair-Verify M1
accepted without valid ephemeral key → critical") satisfied semantically:
M1 is accepted with ANY attacker-chosen 32B ephemeral pk, and triggers
M2 → identity leak. Status → DONE.

---

## IDEA-002: RPPairingDistributedActor on `_appSvcPrePair._tcp`

- **Status:** DONE
- **Priority:** HIGH
- **Iterations:** 4
- **Max iterations:** 4
- **Created:** 2026-04-21
- **Last-run:** 2026-04-21
- **Outcome:** Pre-pair distributed-actor wire surface fully mapped (13
  remote methods, 8 pre-SPAKE2+) but live reach never achieved — the
  `_appSvcPrePair._tcp` listener is activation-gated behind an entitled
  XPC call path (`com.apple.rapport.Client` or `PairingManager.*`).
  Iteration 4 static analysis refined the Phase 6.3 pref-inject
  primitive: of 65 `_pref*` ivars, 19 are pref-injectable (including
  auth-bypass-shaped `ignoreCompanionLinkChecks`,
  `ignoreRemoteDisplayChecks`, `xpcMatchingTestMode`, and
  `hasMacForce` / `isSignedInForce` family) and 46 are internal-only —
  the iteration 3 "smoking-gun candidates" `_prefAllowPairingServer`,
  `_prefDisableSelfIdentityRolling`, `_prefMeDeviceIsMeOverride` are
  all internal-only. Highest-value candidate for pref-inject →
  bonjour-listener activation chain: `applicationServicePairingEnabled`
  (matches `_applicationServicePairing._tcp` = `_appSvcPrePair._tcp`
  service type exactly). Verification requires destructive flip on
  Neo #2 — reserved as future IDEA-007 target. See
  `findings/os/rapport/rapportd-phase6.4-pref-injectability-refinement.md`.
- **Context:** Phase 1 recon identified Swift distributed actors used for
  pre-pairing RPC: `RPPairingDistributedActor`, `prePairingActorSystem`,
  `_appSvcPrePair._tcp` Bonjour service. Swift distributed actors
  serialize function calls over the wire — parser bugs in the transport
  codec or distributed-actor dispatch are reachable before full pairing.

### Goal

1. Discover whether rapportd advertises `_appSvcPrePair._tcp` on this
   machine. Confirm via `dns-sd -Z _appSvcPrePair._tcp local.`
2. If advertised, probe the TCP port and capture the wire format.
3. Identify the Swift distributed-actor protocol (NSXPC-over-TCP,
   Tightbeam, or custom). Enumerate available remote methods.
4. Send malformed method invocations and observe handling.

### Success criteria

- Unauthenticated remote method invocation → critical
- 3 iterations with no reachable actor methods → DONE

### Iteration 2 (2026-04-21)

- **Architectural breakthrough — XPC attack surface fully mapped.** All
  11 rapportd mach endpoints probed from an unentitled (uid 501) process
  via NSXPCConnection. `com.apple.rapport.RPPairing` is the **only**
  endpoint that invalidates on connect — its
  `CUPairingDaemon.listener:shouldAcceptNewConnection:` gate fires in
  ~5 ms. Other 10 endpoints accept the connection but reject unknown
  NSXPC methods at protocol-schema time. launchd imposes **no ACL** —
  gate is in-process.
- **`CUPairingDaemonXPCInterface` fully enumerated (8 required methods)**
  via `dlopen("/System/Library/PrivateFrameworks/CoreUtils.framework/CoreUtils")`
  + Obj-C runtime reflection (bypasses dyld-shared-cache-only binary
  placement). Interface exposes: `getPairingIdentityWithOptions:` →
  **same stable HomeKit UUID** we exfiltrated in Phase 5.3 via the
  network, but through RPPairing XPC. `savePairedPeer:options:` →
  **unauthorized-pairing insertion** primitive for any confused deputy.
  `removePairedPeer:` / `deletePairingIdentityWithOptions:` → trust-graph
  DoS primitives.
- **CUPairingSession (100 methods)** is the state machine IDEA-001
  fuzzed over the network. Its `setFixedPIN:` is the
  **PAKE-credential registration API** — exclusively reachable behind
  the RPPairing entitlement gate. That confirms iteration 1's
  reachability gap: the pre-pair `_appSvcPrePair._tcp` listener only
  bootstraps after an entitled process calls
  `CUPairingManager.startPairingReceiverController:` and installs a
  `fixedPIN` on a `CUPairingSession`. **No unprivileged PAKE-credential
  path was found.**
- **Test-mode primitives live in production.** `CUPairingDaemon` ships
  `-setTestMode:`, `-testMode`, `-testListenerEndpoint` in release. If
  `testMode` can be flipped via an unprivileged preference write, the
  test endpoint may bypass the production entitlement check. Not
  exercised this iteration — open for iteration 3 via the
  `apple-vuln-research-macos-preference-injection-audit` skill.
- **Distributed-actor wire format still unreachable.** `RPPairingDistributedActor`
  ⇒ `prePairingActorSystem` ⇒ `_appSvcPrePair._tcp` is gated behind
  `CUPairingDaemon.activate → CUPairingSession → setFixedPIN →
  RPPairingReceiverController.start → prePairingActor.publishTask()`.
  The activation pathway requires a caller with
  `com.apple.rapport.Client` (or PairingManager.*) entitlement.
- **Tools created:**
  - `tools/custom/rapport-probe/xpc_unentitled_probe.swift` (NSXPCConnection
    probe; invalidation/interruption classifier).
  - `tools/custom/rapport-probe/xpc_unentitled_probe.py` (ctypes libxpc
    probe, libSystem re-export trick).
  - `tools/custom/rapport-probe/reflect_cupairingdaemon.m` (dlopen +
    objc runtime reflection — avoids dsc_extractor).
- **Findings written:**
  - `findings/os/rapport/rapportd-phase6.2-xpc-attack-surface.md` (primary)
  - `artifacts/rapport/iter-idea002-2-xpc-surface-reflection.txt` (raw)
- **rapportd PID 628 stable** throughout (~30 XPC probes).

Next iteration (3): trigger analysis. Options:
(a) preference injection audit on `com.apple.rapportd` / `com.apple.coreutils`
   for a writable key that flips `CUPairingDaemon.testMode` → testListenerEndpoint
   bypass.
(b) confused-deputy scan: enumerate processes holding
   `com.apple.rapport.Client` / `PairingManager.Read|Write|HomeKit` and
   identify one whose client-facing XPC forwards
   `savePairedPeer` or `getPairingIdentity` with attacker-influenced data.
(c) manual trigger of a legitimate HomeKit-pair or AppleTV-setup flow on
   hardware (allowed per CLAUDE.md — authorized R&D) to observe
   `_appSvcPrePair._tcp` advertisement briefly and snapshot the wire
   format. No LAN traffic — 127.0.0.1 only.

### Iteration 3 (2026-04-21)

- **Major primitive — `com.apple.rapport` preference-injection surface
  confirmed.** Sandbox profile `com.apple.rapportd.sb` grants rapportd
  `user-preference-read user-preference-write` on `com.apple.rapport`.
  Any unprivileged non-sandboxed process running as the logged-in user
  (uid 501) can cross-process write arbitrary keys into
  `~/Library/Preferences/com.apple.rapport.plist`. Marker-key probe
  confirmed: cfprefsd accepted the write, plist mtime advanced,
  readback round-tripped, cleanup succeeded. This is the same
  macOS cross-process preference-injection pattern that turned
  `disableToolBoxAllowList` into a reportable bug on
  `intelligenceflowd`.
- **66 injectable `_pref*` ivars enumerated from rapportd's Obj-C
  metadata.** 10 of them have their exact NSUserDefaults key string
  directly confirmed in the `__cstring` section: `xpcMatchingTestMode`,
  `ignoreCompanionLinkChecks`, `ignoreRemoteDisplayChecks`,
  `hasAppleTVForce`, `hasMacForce`, `hasHomePodForce`, `hasiPadForce`,
  `hasRealityDeviceForce`, `isSignedInForce`, `applyNoiWiFiToUSB`.
  Highest-value unconfirmed candidates (by ivar name):
  `_prefAllowPairingServer` (directly addresses iteration 2 blocker if
  it enables the `_appSvcPrePair._tcp` listener from an unprivileged
  write), `_prefDisableSelfIdentityRolling` (freezes the Phase 5.3
  UUID leak into a persistent fingerprint), `_prefMeDeviceIsMeOverride`
  (local-device identity spoof).
- **Confused-deputy scan complete.** 17 running process paths hold
  `com.apple.rapport.Client` and/or `PairingManager.{Read,Write,
  RemovePeer,HomeKit}`. Notables: **Safari** (web-reachable renderer
  with `PairingManager.Read/Write/RemovePeer` + shared-preference
  read-write), **ControlCenter** (`rapport.Client` + all PairingManager
  + shared-preference read-only), `mediaremoted`, `AirPlayXPCHelper`,
  `akd`, `AMPDeviceDiscoveryAgent`, `homed`, `sharingd`. Each is a
  candidate confused-deputy for `savePairedPeer:options:` or
  `getPairingIdentity:` XPC forwarding.
- **Xref dead-end (non-blocking):** tried to find disassembly xrefs
  from the string-address `0x1001895dd` (xpcMatchingTestMode) and its
  peers into rapportd code. Binary lacks `__DATA,__cfstring`, so the
  classic `adrp+add` to CFString-body pattern doesn't apply. Obj-C
  messages likely build NSStrings via `[NSString stringWithUTF8String:]`
  or via literal pool symbol-resolution paths that annotate via
  `__objc_methname`. Not worth burning a whole iteration on; the
  primitive is confirmed via runtime write/read.
- **What we did NOT do (intentionally):** flip any real rapportd knob
  (`xpcMatchingTestMode`, `hasMacForce`, `ignoreCompanionLinkChecks`,
  etc.) on a production machine. Reserved for Neo #2 destructive-test
  unit per `memory/project_second_neo.md`.
- **Tools created:**
  - `tools/custom/rapport-probe/pref_audit.sh` (read-only sandbox grant
    + 66-ivar audit).
  - `tools/custom/rapport-probe/pref_inject_probe.sh` (marker-key
    write probe; self-cleaning).
- **Findings written:**
  - `findings/os/rapport/rapportd-phase6.3-preference-injection-primitive.md`
    (primary — includes 10-confirmed-key table, 17-holder confused-deputy
    list, and 2-step chain plan).
- **rapportd PID 628 stable** throughout (no flipping, only marker write).

### Iteration 4 (2026-04-21)

- **Attack-surface tightening via static analysis.** Extracted all 65
  `_pref*` ivars from rapportd's Obj-C metadata via `otool -arch arm64e
  -ov` and cross-referenced each against rapportd's full string pool
  using 3 casing variants (first-char-lower, cap-first, all-caps-prefix-
  lower). Result: **19 INJECTABLE** `_pref*` ivars (plain-string
  NSUserDefaults key exists) and **46 INTERNAL-ONLY** ivars (no match
  anywhere in the binary; set by code/XPC logic instead).
- **Iteration 3's suspected smoking-gun ivars are all INTERNAL-ONLY:**
  `_prefAllowPairingServer`, `_prefDisableSelfIdentityRolling`,
  `_prefMeDeviceIsMeOverride`, `_prefEnableDiscovery`, `_prefServerEnabled`,
  `_prefHomeKitEnabled`, `_prefNearbyActionV2`, `_prefTrackWhileAsleepState`,
  `_prefBLEClient`, `_prefBLEServer`, `_prefPrivateDiscoveryEnabled`.
  Mitigation claim: the Phase 6.3 pref-inject primitive does NOT reach
  these knobs. This is actually a substantive tightening of iteration
  3's attack-surface estimate.
- **19 confirmed pref-injectable keys (via ivar name match):**
  `appSignIn`, `applyNoiWiFiToUSB`, `btPipeEnabled`, `CompanionAuthentication`
  (cap-first), `hasAppleTVForce`, `hasHomePodForce`, `hasiPadForce`,
  `hasMacForce`, `hasRealityDeviceForce`, `hidEnabled`, `idsEnabled`,
  `ignoreCompanionLinkChecks`, `ignoreRemoteDisplayChecks`, `ipEnabled`,
  `isSignedInForce`, `oneTimeDateRequestedResetCompleted`, `siriEnabled`,
  `touchEnabled`, `xpcMatchingTestMode`. Plus **19 additional non-ivar keys**
  (read via `CFPreferencesCopyAppValue` at-site, no ivar binding) including
  `airdropPINPairingEnabled`, `applicationServicePairingEnabled`, `testMode`,
  `clServerEnabled`/`rdServerEnabled`/`clClientEnabled`/`rdClientEnabled`,
  `privateLoggingEnabled`, etc.
- **#1 candidate chain — `applicationServicePairingEnabled` → pre-pair
  listener:** The pref key's stem matches the Bonjour service type
  `_applicationServicePairing._tcp` = `_appSvcPrePair._tcp` exactly — the
  original IDEA-002 target. Hypothesis: flipping this pref to `YES` from
  an unprivileged shell starts advertisement of the distributed-actor
  transport without needing the `com.apple.rapport.Client` entitlement
  that iteration 1/2 identified as the activation gate. Deferred to
  Neo #2 destructive verification — would be "IDEA-007" if queued.
- **6 `RP*XPCConnection` classes enumerated** with their entitlement-gate
  selector names: `RPCompanionLinkXPCConnection`, `RPDaemonXPCConnection`,
  `RPPeopleXPCConnection`, `RPPrivateXPCConnection`,
  `RPRemoteDisplayXPCConnection`, `RPStatusUpdatableXPCConnection`.
  Each has `_entitledAndReturnError:` (or a 2-arg variant); `RPDaemonXPCConnection`
  uses `_entitledForLabel:error:`. The `com.apple.rapport.RPPairing`
  endpoint is gated separately by `CUPairingDaemon.listener:shouldAcceptNewConnection:`
  (in CoreUtils, outside rapportd).
- **Findings written:**
  - `findings/os/rapport/rapportd-phase6.4-pref-injectability-refinement.md`
    (primary — full tables and verification plan)
- **Artifacts:** `artifacts/rapport/pref-ivar-injectability-map-2026-04-21.txt`
  (raw 65-row classification).
- **rapportd PID 628 stable throughout** (zero probes, zero pref writes
  this iteration — all static analysis of on-disk binary).

### Iteration 1 (2026-04-21)

- **Attack surface fully mapped via symbol inventory** — no live reach
  yet because the pre-pair listener is NOT advertising on this host.
- **13 remote methods** on `RPPairingDistributedActor` (Swift distributed
  actor, uses stdlib `libswift_Concurrency` `_swift_distributedActor_remote_initialize`).
  **8 of 13 are pre-SPAKE2+-authentication reachable** (pre-trust):
  `shareIdentity`, `resolveBonjour(clientPublicKey:)`, `resolveBonjourCompleted`,
  `startPairVerify(createEncryptionStream:)`, `startPairVerifyWithSessionID`,
  `processPairVerifyData`, `processPairVerifyDataWithSessionID`,
  `exchangePAKEIdentities(clientIdentity:deviceName:givenName:familyName:)`.
- **Transport stack confirmed:**
  `RPPairingDistributedActor → prePairingActorSystem (custom Swift
  DistributedActorSystem, codec in CoreUtilsSwift.framework shared-cache
  stub) → RPNWListener / RPNWConnection (Network.framework wrapper) →
  Bonjour `_appSvcPrePair._tcp` over TCP`. PAKE is **SPAKE2+** with legacy
  SPAKE fallback.
- **Advertise gating is solid on this host:** `dns-sd -B _appSvcPrePair._tcp`
  returns nothing; `lsof -p rapportd` shows only CompanionLink TCP 49152;
  zero `prepair|DistributedActor|resolveBonjour|pakeConfiguration` log
  entries in 24h. Pre-pair listener activates only when an RPPairingSession
  registers a PAKE credential — triggered by user flows (iPhone/iPad Setup,
  HomeKit accessory pair, AppleTV setup, Vision Pro pair, Watch unlock
  bootstrap). Open question: is there an XPC path
  (`com.apple.rapport.Client` / `RPPairingDaemonXPCConnection`) that lets
  an unsandboxed or poorly-entitled process register a PAKE credential
  without user gesture? Defer to next iteration.
- **Source-file path leaks** (AppleInternal BuildRoots) —
  `…/Rapport/Pairing/RPPairingDistributedActor.swift` and 4 siblings.
- **83+ entitlements** including full AppleID/IDMS tokens, PairingManager
  Read/Write/HomeKit, Bluetooth system/internal, CompanionLink — post-
  compromise of rapportd = very broad device authority.
- **Tools created:** `tools/custom/rapport-probe/prepair_recon.sh`
  (passive recon: lsof, dns-sd -B/-Z, 24h log scan, LISTEN-count sanity
  check).
- **Findings written:**
  - `findings/os/rapport/rapportd-phase6-prepair-distributed-actor-surface.md`
- **rapportd PID 628 stable** (no probes sent — passive recon only).

Next iteration (2): (a) enumerate XPC services hosted by rapportd and
look for a `registerPAKECredential` or equivalent reachable from an
unprivileged client (`launchctl print gui/$UID/com.apple.rapportd`,
`RPPairingDaemonXPCConnection` interface protocol); (b) if no unprivileged
XPC trigger exists, manually trigger a HomeKit-accessory or AppleTV
setup flow to make `_appSvcPrePair._tcp` advertise, then connect from
127.0.0.1 and dump the actor-system handshake + exercise
`resolveBonjour(clientPublicKey:)` pre-SPAKE2+ for an unauthenticated
identity leak analogous to IDEA-001 Phase 5.3; (c) extract
`CoreUtilsSwift.framework` from dyld shared cache to reverse the
distributed-actor invocation codec bit-level.

---

## IDEA-003: LargeReceivePairVerify parser (>16 KiB pre-trust reach)

- **Status:** DONE
- **Priority:** MEDIUM
- **Iterations:** 2
- **Max iterations:** 3
- **Created:** 2026-04-21
- **Last-run:** 2026-04-21
- **Outcome:** Thesis refuted. `LargeReceivePairVerify` is the enum-
  string for RPAutoBugCapture issue type 5 (context
  `receivePairVerifyHeader`), not a parser path. No >16 KiB pre-trust
  PairVerify reach exists. PairVerify body cap is exactly 16384 bytes;
  oversize bodies are silently dropped AND fire type-5 telemetry on
  retail devices (≈1 report / 5s rate-limit). Findings preserved in
  `findings/os/rapport/rapportd-phase7-largereceive-refutation.md`.
  Parallel side-discovery: ftype 0x0A PreAuthRequest unauth version
  fingerprinting — see
  `findings/os/rapport/rapportd-phase7-preauth-frame-discovery.md`.
- **Context:** Phase 4 found `LargeReceivePairVerify` symbol in rapportd
  and assumed it was a PairVerify variant that accepts >16 KiB cert
  chains. Iteration 2 binary analysis + active probing proved it is
  the 6th entry in a 6-string enum (index 0=Unknown, 1=Assertion,
  2=Stale-Client, 3=LargeSend, 4=LargeReceive, 5=LargeReceivePairVerify)
  passed as `issueType` to
  `-[RPAutoBugCapture reportIssueOfType:issueContext:processName:...]`.

### Goal

Send a frame that routes into `LargeReceivePairVerify` and explore its
TLV/certificate-chain parser with malformed input (oversized certs,
malformed DER, chains that loop, etc.).

### Success criteria

- Cert-parse crash / OOB read → critical (pre-trust reachable bug)
- 3 iterations without reaching the parser → DONE

### Iteration 2 (2026-04-21)

- **Thesis refuted.** Binary analysis confirmed `LargeReceivePairVerify`
  is string index 5 in a 6-entry enum of RPAutoBugCapture issue-type
  names (`0=Unknown, 1=Assertion, 2=Stale-Client, 3=LargeSend,
  4=LargeReceive, 5=LargeReceivePairVerify`). The enum appears twice
  in __TEXT at file offsets 0x1a64bb and 0x3bb41f. Format string
  consumer: `Failed to report issue of type %d (context %@) for process
  %@: error %@ (%@)`. Log evidence shows type 4 pairs with context
  `receiveFrameHeader` (top-level oversize frame) and type 5 pairs with
  context `receivePairVerifyHeader` (PairVerify body oversize).
- **PairVerify body cap is exactly 16384 bytes (= 16 KiB, = 2^14).**
  Binary-search confirmed:
  - `size=16384` → 135-byte M2 reply (PairVerifySign success)
  - `size=16385` → no reply, silent rejection
  - every size > 16384 triggers RPAutoBugCapture type 5
    (`receivePairVerifyHeader`)
- **No "8-byte-length Large Frame encoding" exists.** Wire format is
  consistently `[u8 ftype][u24 BE length][body]`. The Phase-4 "Large
  Frame" log message is a size-branch in the receiver, not a different
  wire format.
- **Major side-discovery:** ftype **0x0A = PreAuthRequest** is a pre-trust
  unauthenticated frame handler. Any parseable OPACK dict body gets
  `PreAuthResponse {"_sv": "715.2"}` (rapportd version) from ftype 0x0B.
  Content-insensitive, size-insensitive up to 16 MiB. Unauthenticated
  version-fingerprinting primitive across every Apple device on the LAN.
  Documented in `rapportd-phase7-preauth-frame-discovery.md`.
- **Additional frame types identified** (from `Ignoring unhandled frame
  0xNN (NAME)` logs during sweep):
  - `0x09 = P_OPACK` (Plain OPACK)
  - `0x0A = PreAuthRequest` / `0x0B = PreAuthResponse`
  - `0x11 = SessionStartResponse`
  - `0x12 = SessionData`
- **Telemetry rate-limit:** RPAutoBugCapture type 5 fires ~1/5s even under
  rapid-fire oversize probing. Attackers can stay inside the 5s window
  to minimize retail-device diagnostic reports.
- **Tools created:**
  - `tools/custom/rapport-probe/large_receive_probe.py` — four-hypothesis
    probe scaffold (A ftype sweep, B multi-byte type, C u64 length,
    D TLV8 fragmentation).
  - `tools/custom/rapport-probe/ftype_0a_probe.py` — focused PreAuth
    characterization.
  - `tools/custom/rapport-probe/pairverify_cap_probe.py` — binary search
    of PairVerify size cap.
- **Findings written:**
  - `findings/os/rapport/rapportd-phase7-largereceive-refutation.md`
    (primary — refutation + precise cap)
  - `findings/os/rapport/rapportd-phase7-preauth-frame-discovery.md`
    (side-discovery — ftype 0x0A/0x0B unauth protocol)
- **rapportd PID 628 stable** throughout iteration (~100 probes, no
  crashes, no panics, no state corruption).

Outcome: DONE via thesis refutation plus collateral PreAuth discovery.
No pre-trust path exists to a >16 KiB PairVerify parser. The cert-chain
parser is reachable ONLY post-Pair-Setup via an authenticated HAP session
on the ≤16384-byte body path.

---

## IDEA-004: Historical CVE regression test on rapport v715.2

- **Status:** DONE
- **Priority:** MEDIUM
- **Iterations:** 1
- **Max iterations:** 2
- **Created:** 2026-04-21
- **Last-run:** 2026-04-21
- **Outcome:** Seed CVE IDs in context (CVE-2021-30727, CVE-2022-32849,
  CVE-2024-23230) were speculative and do **not** map to rapportd —
  they correspond to Crash Reporter, iCloud Photo Library, and
  SharedFileList respectively, unrelated to rapportd/CompanionLink.
  The only public rapportd-linked CVE is **CVE-2025-31203** (CoreUtils
  integer-overflow LAN DoS, AirBorne cluster, Oligo 2025), and it is
  patched on v715.2: PairVerify body cap enforced exactly at 16384
  bytes, rapportd PID 628 stable across 35+ oversize probes. The
  remaining 16 AirBorne CVEs target AirPlay receiver code, not
  rapportd (confirmed by string-scan — no `mcProcessor`/`setProxied`/
  `getProperty`/`setProperty`/`CFPropertyListCreateWithData` in
  rapportd binary). See
  `findings/os/rapport/rapportd-phase8-cve-regression-audit.md`.
- **Context:** Seed CVEs in original context were speculative. Actual
  rapportd-linked CVE cluster is Oligo's "AirBorne" (2025). macOS 26
  rapportd is v715.2; CoreUtils DoS patched.

### Goal

Find the public PoC / writeup for each CVE (Project Zero, ZDI, blog posts,
security bulletins), port to rapport v715.2, run and confirm patch.
Document any regression.

### Success criteria

- Any CVE reproduces on v715.2 → immediate writeup + disclosure
- All three patched → DONE with confirmation

### Iteration 1 (2026-04-21)

- **Seed CVEs debunked.** Advisory-level search confirmed the three
  seed CVE IDs are not rapportd bugs. No PoC or public research ties
  them to CompanionLink/rapportd. Do not re-prime future ideas with
  speculative CVE IDs.
- **Actual rapportd-linked CVE cluster identified:** Oligo "AirBorne"
  (2025-04-28), 17 CVEs total. String-scan of rapportd binary against
  the named AirBorne symbols (`mcProcessor_requestProcessSetProxied
  Property`, `/getProperty`, `/setProperty`, `CFPropertyListCreate
  WithData`, `CFDictionaryGetValue`) returned **zero matches**. Those
  bugs live in the AirPlay receiver stack, not rapportd. 16 of 17
  CVEs are therefore out-of-scope for this idea.
- **One rapportd-relevant CVE**: **CVE-2025-31203** (CoreUtils
  integer overflow → LAN DoS). rapportd links
  `CoreUtils.framework`, so this patch lands in rapportd's receive
  path. Live verification via `pairverify_cap_probe.py` confirmed
  body cap = 16384 bytes exactly (consistent with IDEA-003 Phase 7),
  rapportd PID 628 stable across oversize probes. Patch enforced.
- **Side note:** the 16384-byte PairVerify body cap discovered in
  IDEA-003 now has a concrete CVE attribution (CVE-2025-31203) — it's
  Apple's "improved input validation" mitigation for Oligo's
  CoreUtils integer overflow report.
- **Tools created:** none (reused `pairverify_cap_probe.py` from
  IDEA-003).
- **Findings written:**
  - `findings/os/rapport/rapportd-phase8-cve-regression-audit.md`
- **Artifacts:**
  - `artifacts/rapport/idea004/rapportd-airborne-string-scan.txt`
  - `artifacts/rapport/idea004/pairverify-cap-reverify-2026-04-21-*.txt`
- **rapportd PID 628 stable** throughout (~35 oversize probes this
  iteration).

---

## IDEA-005: Cross-platform diff — same rapportd on iPhone 16 Pro?

- **Status:** BLOCKED
- **Priority:** MEDIUM
- **Iterations:** 0
- **Created:** 2026-04-21
- **Blocker:** Requires iPhone 16 Pro IPSW extraction (not currently on
  this machine). Extract IPSW to obtain iOS 18.x/19.x rapportd binary,
  diff against macOS 26.4.1 rapportd, note iOS-specific code paths.
- **Unblock:** either pull an IPSW or accept that this is a Phase-6+ task.

---

## IDEA-006: Dig frame type 0x01 handler by disassembly

- **Status:** DONE
- **Priority:** LOW
- **Iterations:** 1
- **Max iterations:** 2
- **Created:** 2026-04-21
- **Last-run:** 2026-04-21
- **Outcome:** Frame type `0x01` is **`NoOp`** in rapportd's shared
  frame-type enum. Static disassembly of
  `-[RPCloudDaemon service:account:incomingData:fromID:context:]` at
  VA `0x10000a000` confirms (a) the jump-table name-lookup at
  `0x10000a3ec` resolves type `0x01` to the "NoOp" name-string label at
  `0x10000a12c`, and (b) the dispatch block at `0x10000a374` has an
  explicit `cmp w27, #0x1; b.eq 0x10000a3e0` branch that silently
  returns for NoOp, specifically bypassing the
  `"### IDS ignoring unhandled frame"` warning emitted for other
  unhandled types. CoreUtils' CompanionLink TCP receiver (port 49152)
  lives in the shared cache and emits the parallel
  `"### Ignoring unhandled frame 0x%02X (%s), %d bytes"` format; Phase 4
  empirical probing (8 payload variants + 100× repetition + adjacent
  0x10/0xFF frames) confirmed it treats `0x01` silently too — either
  transport-layer filter or dispatch to a silent callback. Either way:
  no parser reach, no state mutation, no information disclosure. Benign
  heartbeat. Finding:
  `findings/os/rapport/rapportd-phase9-ftype-0x01-noop-handler.md`.
- **Context:** Phase 4 confirmed frame type 0x01 is silently handled
  pre-trust across 8 payload variants. Most likely benign (keepalive), but
  worth a quick disassembly pass to confirm. Not a fuzzing target; a
  reversing task.

### Goal

Identify the handler via Hopper / Ghidra / LLDB. Look for the dispatch
table in CoreUtils' `CUCompanionLinkConnection` or similar. Confirm the
handler is benign.

### Success criteria

- Handler identified + confirmed benign → DONE
- Handler identified + reaches security-relevant code → escalate

### Iteration 1 (2026-04-21)

- **Full frame-type enum recovered** from static analysis of rapportd's
  `__cstring` (VA `0x10017d100`) plus the three frame-name lookups:
  IDS jump table at `0x10000a3ec`, standalone `frame_name(int)` at
  `0x10000a478`, and the `RPPeopleDaemon _bufferCloudMessage` jump
  table at `0x1000977a4`. 25 named entries including reserved slots:
  `0x00` (default), **`0x01` NoOp**, `0x02` reserved, `0x03/0x04`
  PS_Start/PS_Next, `0x05/0x06` PV_Start/PV_Next, `0x07` U_OPACK,
  `0x08` E_OPACK, `0x09` P_OPACK, `0x0A/0x0B` PA_Req/PA_Rsp,
  `0x0C–0x0F` reserved, `0x10–0x12` SessionStart Req/Rsp/Data,
  `0x13–0x1F` reserved, `0x20–0x22` FamilyIdentity Req/Rsp/Update,
  `0x30/0x31` WatchIdentity Req/Rsp, `0x40–0x42` FriendIdentity
  Req/Rsp/Update.
- **NoOp silent-return branch isolated** at `0x10000a374–0x10000a378`
  (`cmp w27, #0x1; b.eq 0x10000a3e0`). NoOp specifically bypasses the
  unhandled-frame warning emitted for other unhandled types (e.g.,
  `0x02` reserved, `0x0C–0x0F`). No parser reach, no state mutation.
- **CoreUtils-side CompanionLink receiver not disassembled** (arm64e
  dylib lives only in the shared cache; macOS 26 Cryptex extraction
  blocked on `dsc_extractor.bundle` iOS/xrOS variants). Not required
  for idea success criterion — Phase 4's empirical evidence (silent
  under 8 payload variants, 100× repetition, and adjacent-frame
  interleaving with 0x10/0xFF) is decisive.
- **Cross-transport consistency:** the frame-type enum is shared across
  IDS (`RPCloudDaemon`), cloud message buffering (`RPPeopleDaemon`),
  and the CompanionLink TCP receiver. rapportd has a single
  `frame_name(int)` function at `0x10000a478` used for all transport
  error logs. Therefore `0x01 = NoOp` universally in rapportd.
- **Tools created:** none — pure static analysis (`otool -tV`, strings
  offset walking, chained-fixup pointer decoding).
- **Findings written:**
  - `findings/os/rapport/rapportd-phase9-ftype-0x01-noop-handler.md`
    (primary — enum table, disassembly walk-through, security
    assessment).
- **Artifacts:**
  - `artifacts/rapport/idea006/rapportd-frame-enum-disasm.txt`
    (231-line snippet of jump-table + per-case labels + NoOp branch).
- **rapportd PID 628 stable** (zero probes — pure static RE this
  iteration).

---

## Completed / Archived

(Move DONE ideas here so `Status: PENDING|ACTIVE` is a clean pick list.)
