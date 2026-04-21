# rapportd Phase 6.3 — `com.apple.rapport` preference-injection primitive

**Status:** PRIMITIVE CONFIRMED · impact surface enumerated · code-path
xrefs in progress.
**Date:** 2026-04-21
**Iteration:** IDEA-002 #3
**rapportd:** PID 628, v715.2 on macOS 26 (Tahoe 25D2140), A18 Pro (t8140).
**User session:** uid 501 (dmaynor) — rapportd is gui/501 context
(not a system-domain daemon on this host).

## TL;DR

Any unprivileged **non-sandboxed** local process running as the logged-in
user can write arbitrary key/value pairs into `com.apple.rapport`
(`~/Library/Preferences/com.apple.rapport.plist`). rapportd's sandbox
profile `/System/Library/Sandbox/Profiles/com.apple.rapportd.sb`
explicitly grants `user-preference-read user-preference-write` on that
exact domain, and 66 distinct `_pref*` ivars back user-tunable behavior —
including several that look like **security-critical trust-check toggles
and peer-spoofing force flags**.

The write primitive is cross-process, **persists across rapportd
restarts** (on-disk plist), and is **accepted by cfprefsd without any
entitlement check** for non-sandboxed writers.

This iteration **confirms the write primitive** and enumerates the full
attack surface. Code-path impact for individual keys
(`ignoreCompanionLinkChecks`, `hasMacForce`, etc.) is pending — those
cannot be tested without actually flipping a production knob on the live
trust graph, so we're keeping them observational for this iteration.

## What was confirmed this iteration

### 1. Sandbox grant

```scheme
;; /System/Library/Sandbox/Profiles/com.apple.rapportd.sb:111-118
(allow user-preference-read
    (preference-domain "com.apple.homed"))
(allow user-preference-read user-preference-write
    (preference-domain "com.apple.facetime.bag")
    (preference-domain "com.apple.imessage.bag")
    (preference-domain "com.apple.rapport"))
```

rapportd reads **and writes** its own prefs on `com.apple.rapport`.
Under the macOS preference model, any *other* process running as the
same user can also write that domain — the sandbox grant doesn't gate
foreign writers out. This is the same pattern that turned IDEA `05-v043`
(`intelligenceflowd` tool-filter bypass via `disableToolBoxAllowList`)
into a reportable bug.

### 2. Cross-process write primitive

Unprivileged uid-501 process → `com.apple.rapport` plist:

```
=== snapshot BEFORE ===
{
    familySyncedName = MacBookNeoDayOneTestRig;
    frPruneLastSecs = "798465377.2283911";
    oneTimeDateRequestedResetCompleted = 1;
    pdFriendSyncStart = "798009125.1401941";
}
=== writing marker: com.apple.rapport __iter_idea002_3_marker=iter3-1776805252 ===
write exit=0
=== read back ===
readback=iter3-1776805252
=== on-disk plist ===
-rw-------@ 1 dmaynor  staff  246 Apr 21 17:00 /Users/dmaynor/Library/Preferences/com.apple.rapport.plist
```

cfprefsd accepted the write. Plist mtime advanced. Readback round-tripped.
Marker cleaned up before exit. Probe:
`tools/custom/rapport-probe/pref_inject_probe.sh`.

### 3. Full injectable ivar surface (66 keys)

Extracted from rapportd's Obj-C ivar metadata:

```bash
otool -oV /usr/libexec/rapportd | grep -E "name +0x[0-9a-f]+ _pref" | awk '{print $NF}'
```

Artifact: `artifacts/rapport/iter-idea002-3-pref-audit/all_pref_ivars.txt`.

Of those, **10 keys were directly confirmed as NSString constants in the
binary** — i.e. the exact preference-domain key name is recoverable
without disassembly:

| Key (confirmed in binary strings) | Ivar | Category |
|---|---|---|
| `ignoreCompanionLinkChecks` | `_prefIgnoreCompanionLinkChecks` | **trust-check bypass** |
| `ignoreRemoteDisplayChecks` | `_prefIgnoreRemoteDisplayChecks` | **trust-check bypass** (iPhone Mirroring / RPRemoteDisplay) |
| `hasAppleTVForce` | `_prefHasAppleTVForce` | **peer-type spoof** |
| `hasMacForce` | `_prefHasMacForce` | **peer-type spoof** |
| `hasHomePodForce` | `_prefHasHomePodForce` | **peer-type spoof** |
| `hasiPadForce` | `_prefHasiPadForce` | **peer-type spoof** |
| `hasRealityDeviceForce` | `_prefHasRealityDeviceForce` | **peer-type spoof** (VisionPro) |
| `isSignedInForce` | `_prefIsSignedInForce` | **AppleID state spoof** |
| `xpcMatchingTestMode` | `_prefXPCMatchingTestMode` | **test-mode activation** |
| `applyNoiWiFiToUSB` | `_prefApplyNoiWiFiToUSB` | transport policy |

The log format string `"Ignoring TestMode XPC matching when not enabled:
token %llu, event %##@"` — present in rapportd — confirms
`xpcMatchingTestMode` is a live gate inside `RPXPCMatchingEntry`.
Enabling it reactivates an otherwise-dormant dispatch path. Not yet
exercised; see "What we did NOT do" below.

### 4. Remaining 56 ivars (name inference from ivar spelling)

All 66 ivars with the `_pref` prefix are listed in `all_pref_ivars.txt`;
the ones that look most relevant to pre-trust security posture, by
name-pattern inference (exact key string not yet confirmed in strings
table):

- `_prefAllowPairingServer` — **candidate to unblock IDEA-002 core hypothesis**
  (enable the `_appSvcPrePair._tcp` distributed-actor listener from an
  unprivileged write, bypassing the `com.apple.rapport.Client` entitlement
  gate documented in iteration 2).
- `_prefDisableSelfIdentityRolling` — disables the periodic
  CUPairingIdentity rotation (aids long-term tracking; compounds the
  pre-trust UUID leak from iteration 1 Phase 5.3).
- `_prefMeDeviceIsMeOverride` — override for local device identity.
  If an attacker can override this to point at a victim's known peer
  UUID, upstream Handoff / Continuity / iPhone Mirroring clients may
  mistake the local machine for the peer.
- `_prefIgnoreCompanionLinkChecks` / `_prefIgnoreRemoteDisplayChecks` —
  (confirmed keys) **disable the validation layer for the two biggest
  Rapport code paths** (CompanionLink = IDEA-001 daemon,
  RemoteDisplay = iPhone Mirroring + AppleTV).
- `_prefCompanionAuthentication`, `_prefAppSignIn` — auth flags.
- `_prefServerBonjourAlways` — force the Bonjour advertiser on
  continuously (normally gated by state).

### 5. Sandboxed-app caveat

The following is preserved as a hardening claim:

- **Mac-App-Store (sandboxed) apps** cannot write `com.apple.rapport`
  without the entitlement
  `com.apple.security.temporary-exception.shared-preference.read-write
  "com.apple.rapport"`, which Apple review would likely reject.
- **Non-sandboxed developer-signed apps** (i.e., every `.pkg` installer,
  Homebrew binary, Developer-ID-signed app, or Mach-O run from Terminal)
  **are not gated by any entitlement or TCC prompt**.
- **SSH shell sessions** / SIP-enabled admin shells already cleared this
  bar (this is how the probe was run).

Result: the injection is reachable from the normal "a user runs
untrusted code" model — the same threat model that in-the-wild macOS
malware routinely operates under.

## What we did NOT do this iteration (intentionally)

We confirmed the **write primitive** with a benign marker key only.
We did **not** flip:
- any `has*Force` peer-type-spoof key
- `isSignedInForce`
- `ignoreCompanionLinkChecks` or `ignoreRemoteDisplayChecks`
- `xpcMatchingTestMode`
- `meDeviceIsMeOverride`
- `allowPairingServer`

These would (a) modify rapportd's security posture on a production
machine; (b) potentially pollute the trust graph or identity-rolling
state; (c) bleed into iPhone/iPad peer flows if any accidentally
re-paired. A separate iteration (IDEA-007 when filed) should exercise
them on the **second Neo** (dedicated destructive-testing unit per
`memory/project_second_neo.md`) with rapportd under `log stream` capture
and process-restart gating.

## Artifacts

- `tools/custom/rapport-probe/pref_audit.sh` — read-only sandbox-grant + ivar audit.
- `tools/custom/rapport-probe/pref_inject_probe.sh` — marker-key write probe (self-cleaning).
- `artifacts/rapport/iter-idea002-3-pref-audit/pref_audit.txt` — raw audit output.
- `artifacts/rapport/iter-idea002-3-pref-audit/inject_probe.txt` — raw probe output.
- `artifacts/rapport/iter-idea002-3-pref-audit/all_pref_ivars.txt` — 66-ivar list.

## Relationship to prior iterations

- **Iteration 2 blocker:** `prePairingActorSystem` ⇒ `_appSvcPrePair._tcp`
  only bootstraps after an entitled caller registers a PAKE credential on
  `CUPairingSession`. If `allowPairingServer` (or a similar pref) relaxes
  that gate, the injection primitive confirmed here may directly unblock
  iteration 2 — an unprivileged preference write would make the pre-pair
  distributed-actor listener advertise, which exposes the
  `resolveBonjour`, `startPairVerify`, and `exchangePAKEIdentities`
  methods to unauthenticated 127.0.0.1 callers.
- **Iteration 1 (Phase 5.3) compounding:** that iteration exfiltrated
  the stable `CUPairingIdentity` UUID via the network. If
  `disableSelfIdentityRolling` stops rotation, the UUID becomes a
  **stable long-term fingerprint** instead of a rotating one — much
  higher blast radius for tracking.

## Next iteration options (deferred to iteration 4 or a new IDEA)

A. **Unknown-ivar name resolution.** For each of the 56 remaining
   `_pref*` ivars whose exact preference-domain string is not yet
   confirmed in the strings table, locate the `CFPreferencesCopyAppValue`
   (or `[NSUserDefaults objectForKey:]`) call site via disassembly and
   read the NSString literal. This turns the inferred names above into
   confirmed keys and unlocks the full bounty-report surface.

B. **Per-key semantic impact test on Neo #2 (dedicated destructive-test
   unit).** Start with `xpcMatchingTestMode=YES` (least-dangerous —
   should only flip the `"Ignoring TestMode XPC matching when not
   enabled"` log path), then escalate. Capture process-restart log
   stream, verify readback from rapportd's perspective via a tool that
   queries CUPairingDaemon over its XPC endpoint.

C. **Audit `com.apple.facetime.bag` / `com.apple.imessage.bag`** — both
   are also read-write-grant domains in the same sandbox profile.
   Different daemon, but same sandbox-granted cross-process pattern.

## Reportable status

Not yet a standalone bounty submission. Per
`CLAUDE.md#apple-bounty-submission-rule`, Apple wants a demonstrated
code-execution chain, not primitive + surface enumeration. Two
realistic paths to a reportable outcome:

1. **Chain with iteration-2 blocker:** show that
   `allowPairingServer=YES` (or equivalent) makes `_appSvcPrePair._tcp`
   advertise, then exploit the unauthenticated distributed-actor surface
   for identity leak / actor-method abuse. This becomes a
   **configuration-injection → unauthenticated pre-pair RPC** chain.
2. **Chain with iteration-1 identity leak:** show that
   `disableSelfIdentityRolling=YES` freezes the UUID exfiltrated in
   Phase 5.3, turning the existing network primitive into a
   **persistent long-term device fingerprint**. Lower severity, but
   cleaner demonstration.

Either chain requires the "what does the key actually do" confirmation
step (option A above) — not dangerous on its own, just a disassembly
grind.

## Confused-deputy scan (iteration 2 option b — fast pass)

17 live, running process paths hold `com.apple.rapport.Client` and/or
`PairingManager.{Read,Write,RemovePeer,HomeKit}`. Full list in
`artifacts/rapport/iter-idea002-3-pref-audit/rapport_client_holders.txt`.
The interesting ones for confused-deputy / preference-injection chaining:

| Process | Entitlements of note | Chain candidate? |
|---|---|---|
| **Safari** (`Safari.app`) | `PairingManager.Read/Write/RemovePeer` + `shared-preference.read-write` | Yes — web-reachable renderer process with PairingManager write. Worth a separate IDEA. |
| **ControlCenter** | `rapport.Client` + `PairingManager.{Read,Write,HomeKit}` + `shared-preference.read-only` | Yes — accepts user click events that may translate to PairingManager writes. |
| `mediaremoted` | `PairingManager.{Read,Write,RemovePeer}` + `rapport.SessionPaired` + `shared-preference.read-write` | Indirect — handles media remote discovery. |
| `AirPlayXPCHelper` | `PairingManager.{Read,Write,HomeKit}` + `rapport.Client` | Direct pairing broker. |
| `akd` (AuthKit) | `PairingManager.{Read,Write}` + `shared-preference.read-write` | AppleID-integrated — mainline pair. |
| `AMPDeviceDiscoveryAgent` | `PairingManager.{Read,Write,RemovePeer}` | iTunes/iOS device pairing broker. |
| `homed` | `PairingManager.{Read,HomeKit}` + `rapport.Client` | HomeKit-centric reader — read-only on PairingManager, less direct write. |
| `locationd` / `milod` / `accountsd` / `itunescloudd` / `diagnosticextensionsd` / `sharingd` / `WiFiAgent` | various subsets | Minor. |

**Observation.** Not one of these processes is sandboxed in a way that
would block them from writing `com.apple.rapport` — they're all running
in the user session. But that's not the main lever. The chaining lever
is: if any of them have an XPC protocol that forwards attacker-influenced
data through a `PairingManager.savePairedPeer:` or
`CUPairingDaemon.savePairedPeer:options:` call (the XPC method we
enumerated in iteration 2), it's an unauthorized-pairing insertion
chain. A focused audit of any one of these daemons' client-facing XPC
interfaces would be a new IDEA worth queuing.

## Cross-platform note

Same daemon (rapportd, CoreUtils framework, same sandbox profile text)
is shipped on iOS/iPadOS/watchOS/tvOS/visionOS. The iOS sandbox
normally denies `user-preference-write` to unrelated apps, but the
third-party-app model on iOS still allows writes within the app's own
sandboxed defaults — which do not reach `com.apple.rapport`. On iOS,
this primitive would require a sandbox-escape precursor. On macOS, no
precursor is required beyond "user runs a signed non-App-Store app."
