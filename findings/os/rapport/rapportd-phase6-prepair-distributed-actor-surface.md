# Phase 6 — rapportd pre-pair distributed-actor surface (IDEA-002 iteration 1)

**Date:** 2026-04-21
**Target:** `/usr/libexec/rapportd` v715.2 on macOS 26.4.1 (25D2140), MacBook Neo
(A18 Pro, Mac17,5)
**Status:** recon complete; live reach blocked by pre-pair listener not
currently advertised.

## TL;DR

`RPPairingDistributedActor` is a Swift **distributed actor** (uses standard
`libswift_Concurrency` `_swift_distributedActor_remote_initialize`) that
exposes 13 remote methods on rapportd's `prePairingActorSystem` for peer-to-
peer pairing over Bonjour service `_appSvcPrePair._tcp`. The actor wire
invocation codec is in `CoreUtilsSwift.framework` (shared-cache stub —
needs dyld_shared_cache extract for bit-level detail). PAKE is SPAKE2+
(legacy SPAKE fallback). On this host the pre-pair listener is NOT currently
advertising any port on Bonjour and is not bound on any socket — it only
activates when a PAKE credential is registered by an application (e.g., when
a user initiates "Set up new iPhone/iPad near this Mac", certain HomeKit
accessory pairings, AppleTV setup, Apple Vision Pro pair-to-Mac, or other
setup flows that register an RPPairingSession). Absent an active session
the surface is zero-reach from a LAN peer. This iteration documents the
surface to de-risk future probing when the pre-pair listener is active.

## Attack-surface inventory

### Binary confirmation

```
file     : /usr/libexec/rapportd (Mach-O 64-bit executable arm64e)
process  : pid 628, scope gui/501/com.apple.rapportd, running
libraries: Network.framework, CryptoKit, libswift_Concurrency,
           CoreUtilsSwift.framework (actor system transport)
```

### Swift classes (32 total, pairing-family subset)

```
RPPairingClient                      RPPairingDaemon
RPPairingDaemonXPCConnection         RPPairingDistributedActor
RPPairingEndpoint                    RPPairingPINInfo
RPPairingSession                     RPPairingBonjourResolveResponse
RPPairingTemporaryIdentity           RPPairingTXTRecord
RPPairingPairVerifyStream            RPPairingBrowseMode
RPPairingIdentity                    RapportLocalIdentityActor
RapportActor                         RPNWBrowseAgent
RPNWConnection                       RPNWListener
```

Source file (AppleInternal build path leaks in symbols):
```
.../Rapport/Pairing/RPPairingDistributedActor.swift
.../Rapport/Pairing/RPPairingClient.swift
.../Rapport/Pairing/RPPairingDaemon.swift
.../Rapport/Pairing/RPPairingHelpers.swift
.../Rapport/Pairing/RPPairingSession.swift
```

### Distributed-actor remote methods (decoded from Swift-mangled TxE trampolines)

All methods are `async throws`. Signatures are derived from Swift mangled
names (`$s8rapportd25RPPairingDistributedActorC…YaKFTE`):

| # | Method | Encryption | Arguments | Return |
|---|--------|------------|-----------|--------|
| 1 | `shareIdentity` | **unencrypted** | `RPPairingIdentity` | `Void` |
| 2 | `resolveBonjour` | **unencrypted** | `clientPublicKey: Data` | `RPPairingBonjourResolveResponse` |
| 3 | `resolveBonjourEncrypted` | encrypted | `encryptedRequest: Data` | `Data` |
| 4 | `resolveBonjourEncryptedWithSessionID` | encrypted | `encryptedRequest: Data, sessionID: UUID` | `Data` |
| 5 | `resolveBonjourCompleted` | **unencrypted** | — | `Void` |
| 6 | `startPairVerify` | **unencrypted** | `createEncryptionStream: Bool` | `Void` |
| 7 | `startPairVerifyWithSessionID` | **unencrypted** | `sessionID: UUID, createEncryptionStream: Bool` | `Void` |
| 8 | `processPairVerifyData` | **unencrypted** | `Data?` | `Data?` |
| 9 | `processPairVerifyDataWithSessionID` | **unencrypted** | `Data?, sessionID: UUID` | `Data` |
| 10 | `exchangePAKEIdentities` | **unencrypted** | `clientIdentity: String, deviceName: String, givenName: String, familyName: String?` | `?` |
| 11 | `pairAndReceiveIdentity` | encrypted (post-PAKE) | `pairingData: Data` | `RPPairingIdentity?` |
| 12 | `pairAndReceiveTemporaryIdentities` | encrypted (post-PAKE) | `pairingData: Data` | `[RPPairingIdentity]?` |
| 13 | `shareTemporaryIdentities` | encrypted (post-PAKE) | `[RPPairingIdentity]` | `Void` |

**Pre-SPAKE2+-authentication reachable:** 1, 2, 5, 6, 7, 8, 9, 10 (8 of 13).
These are the **P0 fuzz targets** — any malformed input (wrong-length
`clientPublicKey`, malformed `Data` blobs in processPairVerifyData,
degenerate UUIDs for the sessionID-variants, giant / UTF-16-ill-formed
strings in exchangePAKEIdentities) reaches parser code before SPAKE2+
completes and establishes a session key.

### Transport stack

```
┌─────────────────────────────────────────────────┐
│ RPPairingDistributedActor  (distributed actor)  │
├─────────────────────────────────────────────────┤
│ prePairingActorSystem  (custom DistActorSystem) │
│ → invocation encoding: in CoreUtilsSwift.fw     │
│   (dyld shared cache stub — unextracted)        │
├─────────────────────────────────────────────────┤
│ RPNWListener / RPNWConnection                   │
│  (custom wrapper around Network.framework)      │
│  • RPNWListener.startConnection:agentClient:    │
│  • hasTriggeredConnection / markConnection...   │
│  • addDeviceToApplicationServiceMapping         │
├─────────────────────────────────────────────────┤
│ Network.framework (NWListener over TCP)         │
│ Bonjour service: _appSvcPrePair._tcp            │
├─────────────────────────────────────────────────┤
│ PAKE: SPAKE2+  (sec_protocol_metadata /         │
│       SecOfferedPAKEIdentity, legacy SPAKE      │
│       fallback "Falling back to legacy SPAKE    │
│       client identity")                         │
└─────────────────────────────────────────────────┘
```

Key class symbols:
- `sendPAKEClientIdentityFor:completionHandler:` — initiates SPAKE2+
- `SPAKE2PlusConfiguration` — CryptoKit-backed config struct
- `pakeConfiguration updated to: %s` — credential registration log
- `Looking for PAKE credential: client=%s, server=%s` — lookup on resolve
- `Missing client or server identity in offered PAKE` — error at decoder
- `Found matching prePairingEndpoint PAKE configuration for %s` — match on hit

### Advertise-trigger gating

Pre-pair listener activates only when an `RPPairingSession` registers a
PAKE credential via `pakeConfiguration updated to: %s`. Observed symbols:
`currentPrePairingEndpoints`, `prePairingBrowser`, `prePairingActorPublishTask`,
`prePairingBrowserRestartAttempts`, `prePairingBrowserRestartTask`.

Credential registration paths (not enumerated yet — Phase 2):
- User-initiated "Set up new iPhone/iPad" flow (Setup.framework)
- HomeKit accessory pairing (Home.app / bridge)
- AppleTV setup ("Use iPhone to Set Up New Apple TV")
- Apple Vision Pro pairing
- Apple Watch unlock / AutoUnlock bootstrapping
- Handoff / Continuity bootstrap (less certain)

None of these register a PAKE credential by default on a booted Mac — this
is the key defense-in-depth on the pre-pair path. **Absent a registered
PAKE credential, no `_appSvcPrePair._tcp` port is bound and the distributed
actor is unreachable from any LAN peer.**

### Current reachability (this host at this moment)

```
PID                : 628 (gui/501/com.apple.rapportd)
LISTEN sockets     : TCP *:49152 (IPv4+IPv6)          [CompanionLink only]
                     UDP *:xserveraid (IPv4+IPv6)     [alt-mDNS proxy]
_appSvcPrePair._tcp : NOT advertised on local./awdl
                      (confirmed with `dns-sd -B _appSvcPrePair._tcp local.`)
log 24h             : no prepair / DistributedActor / resolveBonjour entries
currentPrePairingEndpoints : (inferred empty — no bound listener)
```

No in-vivo probing possible this iteration. The surface is fully mapped
for later probing when a PAKE session is active.

## Entitlements worth noting

rapportd has a very wide entitlement set (83+ entitlements) including:

- `com.apple.PairingManager.{HomeKit, Read, Write}` — pairing authority
- `com.apple.accounts.{appleaccount, idms}.fullaccess` — AppleID tokens
- `com.apple.bluetooth.internal`, `com.apple.bluetooth.system`
- `com.apple.developer.driverkit.userclient-access` with `AppleBCMWLAN`
- `com.apple.developer.hardened-process` (hardened runtime)

Post-compromise of rapportd = very broad system access, particularly around
Apple account keys, Bluetooth, and HomeKit identities.

## Cross-platform blast radius

Same binary / same distributed actor methods on iPhone/iPad/Watch/AppleTV/
HomePod/Vision. Swift symbol mangling is identical — any bug found in the
invocation codec (CoreUtilsSwift.fw) or in the 8 unencrypted
pre-SPAKE2+ method handlers (1, 2, 5–10 above) is cross-platform. The
mitigation (advertise only when PAKE credential is registered) is also
uniform across platforms — but the set of **flows that register a
credential** differs (iOS has more: Nearby Share, AirPods setup, etc.) and
may be more attacker-influencable on iOS (e.g., mere user action triggers
via HomePod, AirPods reset).

## P0 / P1 next steps (for future iterations)

**P0** — Trigger a pre-pair credential registration and probe:
- Start a deliberate "Setup New Accessory" flow through the Settings UI or
  a HomeKit demo accessory. Observe `_appSvcPrePair._tcp` appearing in
  `dns-sd -Z _appSvcPrePair._tcp local.`
- Capture the TXT record (expected fields: serverIdentity, SPAKE2+
  context, advertised methods? — unknown).
- `lsof -p <pid>` to enumerate the new listener port.
- Connect from 127.0.0.1 and dump the first 256 bytes of the handshake.
- Exercise `resolveBonjour` with a 32B client pk — confirm it returns a
  `RPPairingBonjourResolveResponse` without SPAKE2+ completion.
- Fuzz `clientPublicKey` size (0, 31, 33, 64, 2**16 – 1 bytes).

**P1** — Extract `CoreUtilsSwift.framework` from dyld shared cache:
- `dyld_shared_cache_extractor` / `keith-ocean/DyldExtractor` / `blacktop/ipsw`
  to pull CoreUtilsSwift dylib and examine the distributed-actor system
  transport.
- Identify invocation encoding (likely OPACK over Network.framework; could
  be TBRC / Tightbeam — grep target dylib for OPACK vs TBRC markers).
- Reverse the on-wire representation of `GenericArgument`,
  `RemoteCallTarget`, and recorded arguments — this is where most
  invocation codec bugs would live.

**P1** — Test `resolveBonjour` for unauthenticated data leak:
- `clientPublicKey` is listed as the SOLE argument and
  `RPPairingBonjourResolveResponse` is a non-Data class (NSData wrapper).
  Pre-SPAKE2+ oracles of server identity or PAKE parameters would be
  analogous to IDEA-001's pre-trust HomeKit identity UUID leak and
  should be checked for — this is the highest-value quick win once
  the listener is reachable.

**P2** — Inspect `exchangePAKEIdentities` input handling:
- Four `String` inputs (clientIdentity, deviceName, givenName, familyName
  optional) with no length limit visible in symbols. UTF-16 encoding
  edge cases, oversize strings, NUL-embedded strings, non-UTF8 input.
- Pre-SPAKE2+ parsing = pre-trust crash surface.

## Open questions

- Is `_appSvcPrePair._tcp` also advertised over AWDL (peer-to-peer WiFi)
  — not just local mDNS / Ethernet? Phase 1 of rapport research established
  that rapportd uses AWDL heavily. Need to confirm on-air capture.
- Can a `pakeConfiguration` be force-set via the `com.apple.rapport.Client`
  XPC (`RPPairingClient` + `RPPairingDaemonXPCConnection` appear to be the
  client-side API)? If a sandboxed app can register a PAKE credential,
  that turns the pre-pair listener into an attacker-side amplifier.
- Does `shareTemporaryIdentities` / `pairAndReceiveTemporaryIdentities`
  cover Apple Vision Pro ("temporary") pairing or iPhone-mirroring "guest"
  pairing? If so, the temporary-identity path may be less hardened.

## Files & tools

- **Finding:** this file (`rapportd-phase6-prepair-distributed-actor-surface.md`)
- **Tool added:** `tools/custom/rapport-probe/prepair_recon.sh` (below)
- **Commits:** `ideas-loop IDEA-002 #1 …`

## Conclusion

Pre-pair distributed-actor surface is fully mapped from symbol inventory.
Eight of thirteen remote methods are pre-SPAKE2+ reachable. Zero live
reach today because no PAKE credential is currently registered on this
host, so the listener is not bound and Bonjour is not advertising
`_appSvcPrePair._tcp`. No bugs confirmed, no crashes. Surface is P0 /
cross-platform / worth continued investment; next iteration should
trigger a pairing flow (or find an API to register a PAKE credential
without a UI gesture) to hit the listener in-vivo.
