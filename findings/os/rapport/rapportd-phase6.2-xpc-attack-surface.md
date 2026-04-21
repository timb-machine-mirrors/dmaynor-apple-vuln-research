# rapportd Phase 6.2 — XPC attack surface map (IDEA-002 iteration 2)

**Date:** 2026-04-21
**Target:** `rapportd` (macOS 26.4.1, A18 Pro MacBook Neo, PID 628)
**Scope:** all 11 mach endpoints rapportd publishes on the user LaunchAgent domain
**Access level tested:** unprivileged user process (uid 501, no entitlements)
**rapportd stability:** PID 628 survived the entire iteration (~30 probes)

## TL;DR

1. rapportd publishes **11 user-domain mach endpoints** via
   `com.apple.rapportd-user.plist`; launchd imposes **no `AccessList`
   gate** — any process can *look up* the service. The ACL is enforced
   **in rapportd's listener delegates**.
2. `com.apple.rapport.RPPairing` is served by
   **`CUPairingDaemon`** (CoreUtils framework), adopting
   `NSXPCListenerDelegate`. Its
   `-listener:shouldAcceptNewConnection:` **actively rejects**
   unprivileged callers — our NSXPCConnection invalidates at handshake
   time, 5 ms after `.resume()`.
3. If the entitlement gate were bypassed (confused deputy, bug,
   entitled private-framework load), the exposed interface
   **`CUPairingDaemonXPCInterface`** is enormous: 8 methods including
   `savePairedPeer:options:completion:`, `removePairedPeer:…`,
   `getPairingIdentityWithOptions:…`. That last method retrieves the
   **same stable HomeKit pairing UUID** we extracted via the
   pre-trust network path in Phase 5.3 — via a completely different
   reach.
4. `_appSvcPrePair._tcp` (Swift distributed-actor `prePairingActor`
   surface) is still not advertising on this host. Confirmed cause:
   pre-pair listener only activates on
   `Found matching prePairingEndpoint PAKE configuration for %s`,
   i.e. when a legitimate flow (HomeKit pair, AppleTV setup, Vision Pro
   pair, AppleWatch unlock bootstrap) registers a PAKE credential via
   `com.apple.rapport.RPPairing`. **No unprivileged PAKE-registration
   path was found.**

## 1 · The 11 mach endpoints

Source: `launchctl print gui/$UID/com.apple.rapportd` +
`/System/Library/LaunchAgents/com.apple.rapportd-user.plist`.

| # | Mach service                                          | Listener class (backing)       | Entitlement gate behavior (probe)          |
|---|-------------------------------------------------------|--------------------------------|---------------------------------------------|
| 1 | com.apple.rapport.RPPairing                           | CUPairingDaemon (CoreUtils)    | **Rejects** unentitled — connection invalidates at handshake |
| 2 | com.apple.PairingManager                              | CUPairingManager (CoreUtils)   | Method call returns NSXPC "cannot communicate" (interrupted)|
| 3 | com.apple.rapport.private-discovery                   | RPPrivateDaemon                | interrupted on unknown method               |
| 4 | com.apple.rapport.people                              | RPPeopleDaemon                 | silently drops unknown method                |
| 5 | com.apple.rapport                                     | RPDaemon (generic)             | silently drops                              |
| 6 | com.apple.rapport.remote-text-input                   | ?                              | timeout — appears inactive (launchd shows `active = 0`) |
| 7 | com.apple.rapport.StatusUpdates                       | RPStatusDaemon                 | silently drops                              |
| 8 | com.apple.RemoteDisplay                               | RPRemoteDisplayDaemon          | silently drops                              |
| 9 | com.apple.CompanionLink                               | RPCompanionLinkDaemon          | interrupted                                 |
|10 | com.apple.private.alloy.nearby-idswake                | (nearby-IDS event channel)     | silently drops                              |
|11 | com.apple.private.alloy.coreduet.sync-idswake         | (CoreDuet-IDS event channel)   | timeout                                     |

Probe tool: `tools/custom/rapport-probe/xpc_unentitled_probe.swift`.
Raw output: `artifacts/rapport/iter-idea002-2-xpc-surface-reflection.txt`
(contains full reflection of classes and protocols).

### Key observation — RPPairing is the only endpoint that invalidates on connect

When the Swift probe used the locally-handled `NSObjectProtocol
description` selector (no actual NSXPC message sent over the wire),
**only `com.apple.rapport.RPPairing` invalidated**. All other services
waited patiently. This confirms rapportd's
`CUPairingDaemon.listener:shouldAcceptNewConnection:` performs the
gating check **at connection time**, before any NSXPC method call, by
inspecting the caller's entitlements via `SecTaskCopyValueForEntitlement`
(the `+[RPNWUtils checkPid:hasEntitlement:]` pattern found in strings).

## 2 · CUPairingDaemon — the daemon behind `com.apple.rapport.RPPairing`

Extracted via `objc_getClass("CUPairingDaemon")` after
`dlopen("/System/Library/PrivateFrameworks/CoreUtils.framework/CoreUtils")`
(the bundle binary is shared-cache-only; dlopen via the canonical path
works).

- Super: `NSObject`
- Adopts: `NSXPCListenerDelegate`
- 44 instance methods, 1 class method (`+sharedPairingDaemon`)
- **XPC interface** the listener exposes to authorized clients:
  `CUPairingDaemonXPCInterface` (Obj-C protocol, 8 required methods):

  | Method                                                  | Impact if reachable unprivileged                       |
  |---------------------------------------------------------|--------------------------------------------------------|
  | `getPairingIdentityWithOptions:completion:`             | Reads device's stable HomeKit pairing UUID — same value leaked over the network in [Phase 5.3](rapportd-phase5.3-identity-disclosure.md) |
  | `getPairedPeersWithOptions:completion:`                 | Enumerates every paired Apple device (iCloud, HomeKit, AirDrop, Handoff trust relationships) |
  | `findPairedPeer:options:completion:`                    | Resolves a peer by identifier                          |
  | `savePairedPeer:options:completion:`                    | **Inserts an attacker-controlled peer into the trust graph** — unauthorized pairing primitive |
  | `removePairedPeer:options:completion:`                  | Evicts a legitimate paired peer — DoS, breaks iPhone Mirroring, Continuity Camera, AppleWatch unlock, etc. |
  | `deletePairingIdentityWithOptions:completion:`          | Destroys the device's long-term identity — repairs all trust, denial-of-service |
  | `showWithCompletion:`                                   | Diagnostic dump                                        |
  | `startMonitoringWithOptions:`                           | Subscribe to peer-change callbacks                     |

- Private ObjC surface on the class itself (not in the NSXPC protocol
  — used *inside* the daemon by the protocol handlers):
  - `_copyHomeKitWithOptions:error:`
  - `_copyHomeKitExWithOptions:error:`
  - `_copyHomeKitWithOptionsHAP:error:`
  - `_copyHomeKitWithOptionsKeychain:error:`
  - `_copyHomeKitLocalPairingIDWithOptions:error:`
  - `_savePairedPeer:options:removeAdminAllowed:`
  - `_removePairedPeer:options:removeAdminAllowed:`
  - `_deleteIdentityWithOptions:`
  - `_saveIdentity:options:`
  - `_findHomeKitPairedPeer:options:error:`
  - `_findHomeKitExPairedPeer:options:error:`

- Built-in test surface — **present in production binary**:
  - `-setTestMode:` (bool)
  - `-testMode`
  - `-testListenerEndpoint` (returns a second, separate listener)

  If test mode can be enabled in production (e.g. via preference write
  by a collaborating entitled process), `testListenerEndpoint` may
  expose the same protocol without the production entitlement check.
  **Not exercised this iteration** — open question for Phase 6.3.

## 3 · CUPairingSession — the 100-method state machine

Also exposed via dlopen of CoreUtils. Not directly reachable as XPC,
but every RPPairing session internally instantiates a
`CUPairingSession`. Key handler properties an authorized caller can
install (via XPC-side wrappers):

- `setFixedPIN:` — **installs the PAKE shared secret**, i.e. the
  primitive required to create a `prePairingEndpoint PAKE
  configuration` that would trigger `_appSvcPrePair._tcp` advertisement.
  Only an entitled process (rapportd, `com.apple.rapport.Client` holders)
  can reach this through CUPairingDaemon's listener. **This is what
  blocks IDEA-002's live probe.**
- `setAllowedMACAddresses:` — MAC-address ACL for pairing
- `setAcl:` — role-based ACL for the session
- `_tryPIN:`, `tryPIN:` — submits a PIN for PAKE verification
- `receivedData:`, `receivedMessageData:` — feeds protocol bytes into
  the state machine (the same layer we fuzzed in IDEA-001 Phase 5)
- `deriveKeyWithSaltPtr:saltLen:infoPtr:infoLen:keyLen:outputKeyPtr:`
  — HKDF-SHA512, same construction as Phase 5.3's M2 decrypt

## 4 · Distributed-actor invocation path

`RPPairingReceiverController` (Swift, `Rapport.framework`) adopts
`Rapport.RPPairingReceiverControllerXPCClientInterface`. The
**server-side** companion protocol is
`Rapport.RPPairingDaemonXPCInterface` with just 2 methods:

- `startPairingReceiverController:`
- `pairingValueUIVisibleUpdated:`

These are wrapped by `CUPairingManager` / `CUPairingXPCConnection`,
so the distributed-actor dispatch (`prePairingActorSystem`) sits
*inside* an authenticated CUPairing XPC connection. The Swift
`RPPairingDistributedActor` wire format I wanted to fuzz in iteration 1
only becomes network-reachable **after** a legitimate entitled client
calls `startPairingReceiverController:`, which bootstraps:

```
CUPairingManager.startPairingReceiverController
    → CUPairingDaemon.activate
    → CUPairingSession allocation
    → setFixedPIN / setAllowedMACAddresses
    → RPPairingReceiverController.start
    → prePairingActor.publishTask()
    → RPNWListener on _appSvcPrePair._tcp
```

**Without the first call, the _appSvcPrePair Bonjour advertisement
never happens.** This confirms iteration 1's reachability gap.

## 5 · Negative results

- `setTestMode:` and `testListenerEndpoint` exist in the production
  binary but were not exercised — an unprivileged preference-write may
  or may not flip it. *Deferred.*
- No RPPairing endpoint can be coerced into advertising by sending
  random RPPairing XPC messages — the listener rejects unentitled
  callers before any selector dispatches.
- No dlopen-reachable internal method lets an unprivileged Mach-O
  library bypass `listener:shouldAcceptNewConnection:` — the listener
  lives inside rapportd's process, not ours.
- Pre-existing RPPairing XPC connections from other entitled daemons
  (sharingd, homed, coreduetd, cameracapture, HomeKit framework in
  `controlcenter`, `accountsd`) *could* theoretically be hijacked via
  a confused-deputy or loading-order bug in those processes, but
  finding one is a separate attack surface (out of scope for IDEA-002).

## 6 · Reportability

**Nothing crashable yet.** The RPPairing entitlement gate is solid in
the observed behavior. The discovery is **architectural**:

- The same pre-trust HomeKit identity UUID that leaks over the network
  in Phase 5.3 is also the value returned by
  `CUPairingDaemonXPCInterface.getPairingIdentityWithOptions:…`. Any
  RPPairing-XPC confused deputy becomes a second identity-exfiltration
  path. Worth scanning the many processes that hold
  `com.apple.rapport.Client`, `com.apple.PairingManager.Read/.Write/.HomeKit`.
- `savePairedPeer:options:completion:` is a **pairing-write primitive**
  — pre-authorised insertion of an attacker-controlled peer. If any
  entitled process exposes a higher-level XPC that internally calls
  `savePairedPeer` with attacker-controlled `peer`, the attacker gains
  full trust (AirDrop, iMessage Device Sync, iPhone Mirroring,
  Continuity Camera) with zero user prompt. **High-value variant hunt.**

## 7 · Next iteration (3)

IDEA-002 still has budget for 2 more iterations. Productive angles:

1. **Trigger analysis** — find what unprivileged preference, URL, or
   event causes an entitled daemon to call
   `startPairingReceiverController:` on our behalf. Candidates:
   `purplebuddy` setup URL handlers, `homed` HomeKit paring URL,
   `AppleIDAuthAgent`, `sharingd` AirDrop-paring-upgrade path.
2. **Test-mode flip** — can an unprivileged process write the
   preference that flips `CUPairingDaemon.testMode`? If yes,
   `testListenerEndpoint` might expose an ungated listener.
   *(Use the `apple-vuln-research-macos-preference-injection-audit`
   skill here.)*
3. **Confused-deputy scan** — enumerate processes that hold
   `com.apple.rapport.Client` and look for higher-level XPC surfaces
   that forward to `savePairedPeer` or `getPairingIdentity` with
   attacker-influenced data.

## 8 · Tools produced this iteration

- `tools/custom/rapport-probe/xpc_unentitled_probe.swift` — NSXPCConnection
  probe with proper invalidation/interruption handlers, sends a real
  NSXPC method call per service, reports error classification.
- `tools/custom/rapport-probe/xpc_unentitled_probe.py` — ctypes-based
  companion (uses libSystem-reexport for libxpc). Kept for future
  low-level XPC message crafting.
- `tools/custom/rapport-probe/reflect_cupairingdaemon.m` — dlopen
  + Obj-C runtime reflection for CoreUtils / CoreUtilsSwift / Rapport
  framework classes and protocols. Dumps 44 CUPairingDaemon methods,
  100 CUPairingSession methods, 14 RPPairingReceiverController methods,
  and all CU/RP/Rapport pairing-flavoured protocols. Cheaper than
  extracting from dyld shared cache.

## 9 · Evidence

- Probe binary: `/tmp/xpc_unentitled_probe` (built from
  `xpc_unentitled_probe.swift`)
- Reflection binary: `/tmp/reflect_cupairingdaemon`
- Captured reflection output:
  `artifacts/rapport/iter-idea002-2-xpc-surface-reflection.txt`
