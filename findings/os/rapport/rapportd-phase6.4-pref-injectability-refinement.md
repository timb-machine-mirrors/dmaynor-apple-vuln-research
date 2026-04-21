# rapportd Phase 6.4 — Preference-Injection Attack Surface Refinement

- **Date:** 2026-04-21
- **Target:** macOS 26.4.1 (25D2140), rapportd v715.2, PID 628
- **Idea:** IDEA-002 iteration 4 (final).
- **Scope:** Static-analysis refinement of the Phase 6.3 preference-injection
  primitive. Categorize every `_pref*` ivar as **pref-injectable** (exposed via
  a plain-string NSUserDefaults key in the `com.apple.rapport` domain) or
  **internal-only** (set by code / XPC / runtime logic, not by pref reads).
  Enumerate rapportd's XPC connection classes and their entitlement gates.
  Identify the highest-value injectable keys for Neo #2 destructive
  verification.
- **Safety:** Read-only static analysis. Zero pref writes this iteration
  (marker-key round-trip from iteration 3 was the only write to date).

## TL;DR

- **65 `_pref*` ivars** total on rapportd classes (full list in
  `artifacts/rapport/pref-ivar-injectability-map-2026-04-21.txt`).
- **19 ivars are pref-injectable** — a plain-string NSUserDefaults key
  matches the ivar name (across 3 casing variants).
- **46 ivars are internal-only** — no matching key string in the binary, so
  the pref-inject primitive on `com.apple.rapport` does **not** reach them.
- **Critical tighten:** the iteration 3 "high-value unconfirmed candidates"
  (`_prefAllowPairingServer`, `_prefDisableSelfIdentityRolling`,
  `_prefMeDeviceIsMeOverride`, `_prefServerEnabled`, `_prefEnableDiscovery`,
  `_prefNearbyActionV2`, `_prefTrackWhileAsleepState`, `_prefHomeKitEnabled`,
  `_prefBLEClient/Server`) are **all internal-only**. They cannot be flipped
  via NSUserDefaults write on `com.apple.rapport`.
- **But 19 other keys remain injectable**, including the
  auth-bypass-shaped `ignoreCompanionLinkChecks`, `ignoreRemoteDisplayChecks`,
  `xpcMatchingTestMode`, the device-class spoof family
  `has{AppleTV,Mac,HomePod,iPad,RealityDevice}Force` + `isSignedInForce`,
  and the suggestively-named `applicationServicePairingEnabled` +
  `airdropPINPairingEnabled`.
- **Bonjour-service / pref-name collisions:** `applicationServicePairingEnabled`
  shares a stem with the `_applicationServicePairing._tcp` / `_appSvcPrePair._tcp`
  Bonjour service — the pre-pair listener IDEA-002 was originally hunting.
  If the pref gates advertisement of that service, we have a two-step
  unprivileged chain to the distributed-actor wire surface.
  Verification deferred to Neo #2.
- **6 XPC connection classes** handle entitlement gating for rapportd's
  public mach endpoints; one endpoint (`com.apple.rapport.RPPairing`) is
  handled by `CUPairingDaemon.listener:shouldAcceptNewConnection:` in
  CoreUtils, not by an `RP*XPCConnection` class.

## How the map was built

1. `otool -arch arm64e -ov /usr/libexec/rapportd` → extract all ivar
   `name` rows. Filter to `^_pref[A-Z]`. 65 hits.
2. `strings -a /usr/libexec/rapportd` → flat string pool.
3. For each ivar, try three casing variants of the `_pref`-stripped stem:
   - **v1** first-char-lower (`_prefAllowPairingServer` → `allowPairingServer`)
   - **v2** as-is cap-first (`AllowPairingServer`)
   - **v3** all-caps-prefix lowered (`_prefXPCMatchingTestMode` →
     `xpcMatchingTestMode`; `_prefBTPipeEnabled` → `btPipeEnabled`;
     `_prefIDSEnabled` → `idsEnabled`; etc.)
4. If any variant appears as a whole-line match in the string pool, the
   ivar is **INJECTABLE** (key = that variant). Otherwise **INTERNAL-ONLY**.

The map is saved at
`artifacts/rapport/pref-ivar-injectability-map-2026-04-21.txt`.

### Why "plain-string match" is sound

NSUserDefaults `objectForKey:` / `boolForKey:` / `stringForKey:` all embed
the key as a UTF-8 string constant at the call site — compiler cannot elide
it. If the ivar's logical key is NOT present as a plain string in
rapportd's `__cstring`, there is no `NSUserDefaults` read of a key with
that name inside rapportd. (Caveat: the key could be composed at runtime,
but rapportd does not appear to do so — every confirmed pref read observed
in iteration 3's 10-key sample uses a literal key.)

## The 19 injectable `_pref*` ivars

| ivar | NSUserDefaults key | Short summary |
|---|---|---|
| `_prefAppSignIn` | `appSignIn` | Toggles App Sign-In pairing flow |
| `_prefApplyNoiWiFiToUSB` | `applyNoiWiFiToUSB` | NOI (needs-WiFi) over USB |
| `_prefBTPipeEnabled` | `btPipeEnabled` | BluetoothPipe transport |
| `_prefCompanionAuthentication` | `CompanionAuthentication` | CompanionAuth enabled toggle (note cap-first) |
| `_prefHasAppleTVForce` | `hasAppleTVForce` | Force-claim Apple TV class |
| `_prefHasHomePodForce` | `hasHomePodForce` | Force-claim HomePod class |
| `_prefHasiPadForce` | `hasiPadForce` | Force-claim iPad class |
| `_prefHasMacForce` | `hasMacForce` | Force-claim Mac class |
| `_prefHasRealityDeviceForce` | `hasRealityDeviceForce` | Force-claim Vision Pro / reality device class |
| `_prefHIDEnabled` | `hidEnabled` | HID transport toggle |
| `_prefIDSEnabled` | `idsEnabled` | IDS (iMessage push) transport toggle |
| `_prefIgnoreCompanionLinkChecks` | `ignoreCompanionLinkChecks` | **BYPASS SHAPE** — CompanionLink policy checks |
| `_prefIgnoreRemoteDisplayChecks` | `ignoreRemoteDisplayChecks` | **BYPASS SHAPE** — RemoteDisplay policy checks |
| `_prefIPEnabled` | `ipEnabled` | IP transport toggle |
| `_prefIsSignedInForce` | `isSignedInForce` | Force-claim Apple ID signed-in |
| `_prefOneTimeDateRequestedResetCompleted` | `oneTimeDateRequestedResetCompleted` | (audit bookkeeping) |
| `_prefSiriEnabled` | `siriEnabled` | Siri pairing surface toggle |
| `_prefTouchEnabled` | `touchEnabled` | Touch remote input toggle |
| `_prefXPCMatchingTestMode` | `xpcMatchingTestMode` | **TEST MODE** — XPC-matching test path |

## The 46 internal-only `_pref*` ivars (not pref-injectable)

These are written by internal code or XPC — pref injection does NOT
reach them:

```
_prefAllowPairingServer              _prefOwnerResolve
_prefBLEClient                       _prefPairedResolve
_prefBLEServer                       _prefPeopleDiscoveryFamily
_prefBTPipeTimeoutSeconds            _prefPeopleDiscoveryFriends
_prefCameraCapabilitiesRetrySeconds  _prefPeopleStrangers
_prefClientEnabled                   _prefPrivacyCoalesceMaxSecs
_prefCommunal                        _prefPrivacyCoalesceMinSecs
_prefCoreDeviceEnabled               _prefPrivateDiscoveryEnabled
_prefCoreDevicePaired                _prefSendActLvlInfra
_prefDisableSelfIdentityRolling      _prefServerBonjourAlways
_prefDiscoverySessionExpirationSec   _prefServerBonjourInfra
_prefEnableDiscovery                 _prefServerBonjourOpportunitistic
_prefFamilyIdentityPruneSeconds      _prefServerEnabled
_prefFamilyResolve                   _prefServerShouldRun
_prefFriendAccountPruneSeconds       _prefSharedHomeResolve
_prefFriendRefreshMaxSeconds         _prefTrackWhileAsleepState
_prefFriendRefreshMinSeconds         _prefHomeKitConfigured
_prefFriendRefreshSeconds            _prefHomeKitEnabled
_prefFriendResolve                   _prefInSessionDeviceLostSeconds
_prefFriendSuggestMax                _prefMeDeviceIsMeOverride
_prefFriendSuggestPollSeconds        _prefNearbyActionV2
_prefFriendSyncDelaySeconds          _prefNetworkAgentEnabled
_prefNoInfra                         _prefNoUSB
```

**Important:** this is a *mitigation* claim. Many high-impact-sounding
ivars are NOT exposed to the unprivileged pref-inject primitive. That
tightens Phase 6.3's attack surface considerably.

## Non-ivar injectable keys

Iteration 3's `pref_audit.sh keys-only` pass found these strings in
`__cstring` that match the lowerCamel NSUserDefaults-key shape. None of
them map to a `_pref*` ivar (verified by exhaustion above), so they are
either read at-site via `CFPreferencesCopyAppValue` or bound to ivars
with a different name prefix:

```
airdropPINPairingEnabled            metricsEnabled
applicationServicePairingEnabled    nearFieldSeverDiscoveryEnabled  [sic]
browseMode                          privateLoggingEnabled
clClientEnabled                     rdClientEnabled
clientMode                          rdServerEnabled
clServerEnabled                     selfAccessorySiriEnabled
discoveryMode                       shouldForceSingleBandAWDLMode
identitySyncServiceEnabled          testMode
liveAudioEnabled                    textInputEnabled
                                    wakeOnWirelessEnabled
```

**Note:** `clServerEnabled` / `rdServerEnabled` / `clClientEnabled` /
`rdClientEnabled` share naming with the internal-only ivars
`_prefServerEnabled` / `_prefClientEnabled`. These prefs likely *become*
those ivars via `-[RPCompanionLinkDaemon _updatePrefs]` or similar
initializer logic — i.e., the pref IS how the ivar is set, just under
a different prefix. Needs disassembly to confirm. For safety-first
static analysis, treat these as **likely-injectable** but not
name-matched.

## Highest-value injectable keys (for Neo #2 destructive verification)

Ranked by potential impact. All reachable via `defaults write com.apple.rapport
<key> <value>` from an unprivileged uid-501 shell. Each triggers
`com.apple.rapport.prefsChanged` Darwin notification, waking rapportd
(per its launchd `LaunchEvents.com.apple.notifyd.matching`).

| Rank | Key | Hypothesized behavior | Verify on Neo #2 |
|------|-----|------|--------|
| S | `applicationServicePairingEnabled` | Enables advertisement of `_applicationServicePairing._tcp` / `_appSvcPrePair._tcp` Bonjour listener — the IDEA-002 target. | Flip, watch `dns-sd -B _appSvcPrePair._tcp local.` |
| S | `airdropPINPairingEnabled` | Enables AirDrop PIN-Pairing flow; strings also reference `_airdropPINPairing` bonjour. | Flip, probe bonjour browse. |
| A | `ignoreCompanionLinkChecks` | Bypass of CompanionLink entitlement / policy checks (log: `Ignore CompanionLink Checks: %s -> %s`). Could loosen `RPCompanionLinkXPCConnection._entitledAndReturnError:` and/or `_deliverEventID:event:options:unauth:cnx:outError:`. | Flip, re-run iteration 2 XPC probe from uid 501. |
| A | `ignoreRemoteDisplayChecks` | Bypass of RemoteDisplay entitlement / policy checks (log: `Ignore RemoteDisplay Checks: %s -> %s`). Could loosen `RPRemoteDisplayXPCConnection._entitledAndReturnError:`. | Flip, then NSXPCConnection to `com.apple.RemoteDisplay` from uid 501. |
| A | `xpcMatchingTestMode` | Test-mode path for XPC matching (log: `Ignoring TestMode XPC matching when not enabled`). Test-mode acceptance paths often skip entitlement checks. | Flip, observe `XPC Matching Server: %d`. |
| B | `hasAppleTVForce` / `hasMacForce` / `hasHomePodForce` / `hasiPadForce` / `hasRealityDeviceForce` / `isSignedInForce` | Force the rapportd-self-identity to claim a specific device class, possibly bypassing identity-origin consistency checks in downstream peers. | Flip, snapshot `_sharePairingIdentity` values. |
| B | `CompanionAuthentication` | Toggles `CompanionAuthentication` framework mode (log: `CompanionAuthentication enabled: %s -> %s`). Downgrade could enable weaker auth. | Flip to `NO`, re-run IDEA-001 PairVerify probe. |
| B | `privateLoggingEnabled` | When `YES`, rapportd may emit sensitive fields to unified log (previous Apple bugs followed this pattern). | Flip, collect log for sensitive data. |
| C | `clServerEnabled` / `clClientEnabled` / `rdServerEnabled` / `rdClientEnabled` | Likely gates per-transport server-advertise and client-connect behaviors. | Flip, snapshot bonjour advertisements. |
| C | `siriEnabled` / `touchEnabled` / `hidEnabled` / `idsEnabled` / `ipEnabled` / `btPipeEnabled` | Feature-switch toggles. Forcing `NO` may stop transports; forcing `YES` may prematurely advertise. | Flip, snapshot bonjour. |

## Six XPC connection classes handle rapportd's public endpoints

| XPC connection class | Gate method | Likely mach endpoint |
|---|---|---|
| `RPCompanionLinkXPCConnection` | `_entitledAndReturnError:` | `com.apple.CompanionLink` |
| `RPDaemonXPCConnection` | `_entitledForLabel:error:` | `com.apple.rapport` |
| `RPPeopleXPCConnection` | `_entitledAndReturnError:error:` | `com.apple.rapport.people` |
| `RPPrivateXPCConnection` | `_entitledAndReturnError:` | `com.apple.rapport.private-discovery` |
| `RPRemoteDisplayXPCConnection` | `_entitledAndReturnError:` | `com.apple.RemoteDisplay` |
| `RPStatusUpdatableXPCConnection` | `_entitledAndReturnError:` | `com.apple.rapport.StatusUpdates` |

**Not gated by an RP*XPCConnection:**

- `com.apple.rapport.RPPairing` → handled by
  `CUPairingDaemon.listener:shouldAcceptNewConnection:` in CoreUtils
  (iteration 2 — invalidates from uid 501 in ~5ms).
- `com.apple.PairingManager` → also CUPairingDaemon class.
- `com.apple.rapport.remote-text-input`, `com.apple.AutoUnlock.System.AuthenticationHintsProvider`,
  `com.apple.rapport.StatusUpdates` (system variant), and
  `com.apple.private.alloy.*-idswake` variants — gate path not yet traced.

## The `_appSvcPrePair._tcp` chain — Phase 6.4 refinement of IDEA-002

Iteration 1 identified the bonjour service `_appSvcPrePair._tcp` as the
distributed-actor wire-format surface. Iteration 2 confirmed the
`CUPairingSession.setFixedPIN` + `RPPairingReceiverController.start` +
`prePairingActorPublishTask` chain needs `com.apple.rapport.Client` or
`PairingManager.*` entitlement.

**Phase 6.4 adds:** `applicationServicePairingEnabled` plain-string key
is co-located in the binary with the service type `_applicationServicePairing._tcp`
(the long form of `_appSvcPrePair._tcp`). Iteration 3 confirmed any uid-501
user can write `com.apple.rapport` prefs. **If the pref is read inside
`-[RPDaemon _updatePrefs]` or `prePairingActor.publishTask()` as an
advertise-gate, pref-inject alone may activate the listener** without
needing the `com.apple.rapport.Client` entitlement.

Unverified on production Neo (current machine). Verification plan:

1. Baseline: `dns-sd -B _applicationServicePairing._tcp local.` → empty.
2. On Neo #2: `defaults write com.apple.rapport applicationServicePairingEnabled -bool YES`.
3. Wake rapportd: `notifyutil -p com.apple.rapport.prefsChanged`.
4. Observe: `dns-sd -B _applicationServicePairing._tcp local.` — if a
   rapportd-owned advertiser appears, the chain is confirmed.
5. If advertised, connect from 127.0.0.1 and dump the distributed-actor
   handshake.
6. Cleanup: `defaults delete com.apple.rapport applicationServicePairingEnabled`.

This is the #1 destructive-test target for Neo #2.

## Limitations

- Static pref-name matching can miss keys composed at runtime (e.g.,
  `[@"pref" stringByAppendingString:@"Foo"]`). Spot-checks of the 10
  confirmed plain-string keys in iteration 3 showed no such
  composition, but full coverage needs a disassembler.
- No IMP-level disassembly in this iteration. The 6-class XPC gate
  table is based on selector-name correlation with class names; the
  actual bytes of each `_entitledAndReturnError:` implementation
  were not inspected for `ignoreCompanionLinkChecks` / `ignoreRemoteDisplayChecks`
  branches. **Treat the bypass hypothesis as unverified until IDA/Hopper
  disassembly or runtime flip confirms.**
- rapportd is a fat binary (x86_64 + arm64e); this audit used arm64e.
  The x86_64 slice is cosmetically identical in string pool and class
  layout (both built from same sources) but pointer sizes differ.
- No interaction with peer devices. All analysis is binary static +
  sandbox profile static.

## Next-iteration continuation (none this loop)

IDEA-002 is closing DONE after iteration 4. The two logical follow-ups:

- **"IDEA-007"** (not yet queued): Flip the S-rank / A-rank injectable
  keys on Neo #2 one at a time; observe bonjour / XPC / log state
  changes; write up confirmed chains.
- **"IDEA-008"** (not yet queued): Disassemble
  `_entitledAndReturnError:` on all 6 RP*XPCConnection classes to
  confirm whether `ignore*Checks` truly flip the gates, or are only
  logging / observability toggles.

## Tools used

- `otool -arch arm64e -ov /usr/libexec/rapportd` — Obj-C metadata.
- `strings -a /usr/libexec/rapportd` — full string pool.
- Ad-hoc shell + `python3` for key-casing variants (BSD sed lacks `\L`/`\E`).
- Runtime reflection (`dlopen` + `objc_getClass`) for `CUPairingDaemon`
  confirmation.

## Artifacts

- `artifacts/rapport/pref-ivar-injectability-map-2026-04-21.txt`
- `/tmp/rapport_prefs.txt` (not committed — ephemeral).

## rapportd state

- PID 628 stable through the entire iteration (static analysis only,
  no probes sent, no pref writes).
