# Rapport / rapportd — Phase 1 Attack Surface Recon

**Target:** `/usr/libexec/rapportd` (macOS 26.4.1, build 25E253, rapportd v715.2)
**Date:** 2026-04-21
**Host:** MacBook Neo (A18 Pro, t8140), Mac17,5
**Running instance:** PID 628, user `dmaynor` (gui/501 domain), 12 active Mach endpoints
**Related task:** `RESEARCH_STATE.md` VS66.10
**Related framework:** `/System/Library/PrivateFrameworks/Rapport.framework` (shared-cache resident)

Rapport is the trust + discovery substrate beneath Handoff, Universal Clipboard,
Continuity Camera/Sketch/Markup, Apple Watch unlock, AirDrop (modern),
HomeKit pairing, Find My, Personal Hotspot auto-prompt, and (macOS 15+/26)
**iPhone Mirroring** + cross-device Apple Intelligence relays. Same daemon
on iPhone/iPad/Mac/Watch/HomePod/AppleTV.

## 1. Binary / Deployment

- **Path:** `/usr/libexec/rapportd` — 4.5 MB Mach-O universal (x86_64 + arm64e), Platform ID 26
- **Signed:** Software Signing / Apple Code Signing Authority / Apple Root CA, `Mar 5, 2026 00:44:23`
- **Identifier:** `com.apple.rapportd`, CDHash `caf3d1f278e9c589dc49f8ebc6b6a6297e91a3ca`
- **Launch:**
  - `/System/Library/LaunchAgents/com.apple.rapportd-user.plist` — active, gui/501, 12 endpoints
  - `/System/Library/LaunchDaemons/com.apple.rapportd.plist` — system scope, 1 endpoint (`com.apple.AutoUnlock.System.AuthenticationHintsProvider`), currently inactive
  - `--system` argument flag toggles system-vs-user mode
- **Hardened-process:** `com.apple.developer.hardened-process = YES`
- **Sandbox:** `/System/Library/Sandbox/Profiles/com.apple.rapportd.sb` (124 lines, `deny default`)
- **Companion UI:** `/System/Library/CoreServices/RapportUIAgent.app` + `RapportUI.framework`

## 2. Network Reachability — CRITICAL

rapportd binds **all interfaces (IPv4 + IPv6) on TCP + UDP port 49152**, with active
TCP connections to multiple LAN peers discovered via Bonjour:

```
TCP *:49152 (LISTEN) IPv4 + IPv6
UDP *:49152 (LISTEN)  IPv4 + IPv6
```

**Active peer connections observed:**
- 10.10.10.20 (peer Mac), 10.10.10.48 (peer Mac)
- `ipad.local` → port 52456, `iphone.local` → port 59410
- `cortexrelay01.local` → port 52942
- `main.local` (AppleTV 11,1) → port 49153
- `entertainment-room.local` (AppleTV 14,1) → port 49153

**This is a network-reachable daemon, not just local IPC.** A LAN-adjacent
attacker can reach every handler that executes before pairing-trust is
confirmed.

### Bonjour TXT record format (`_companion-link._tcp`)

```
rpMac=0           # 0=Mac, 1=AppleTV
rpHN=d0aaad04fcd6 # host nonce (16 hex)
rpFl=0x20040      # flags (0x20040=Mac, 0x367A2=AppleTV-with-mediaroute)
rpHA=3bee15a69f2a # host auth (ID)
rpVr=715.2        # rapport protocol version
rpAD=ac2d07e4b7bb # advertised data
rpHI=b81f6d8426a1 # host identity
rpBA=60:AE:8C:...# BT address (MAC)
rpMRtID=UUID     # optional: media route ID (AppleTV only)
rpMd=AppleTV11,1  # optional: model
```

Also advertised/browsed: `_remotepairing._tcp`, `_asquic._udp`, `_appSvcPrePair._tcp`
(**pre-pairing service** — see §6).

## 3. Registered Mach Endpoints (gui/501)

12 active `com.apple.rapportd` endpoints:

| Endpoint | Active | Purpose |
|----------|--------|---------|
| `com.apple.rapport.RPPairing` | ✅ | pairing-establishment XPC |
| `com.apple.private.alloy.nearby-idswake` | ✅ | IDS nearby wake channel |
| `com.apple.private.alloy.coreduet.sync-idswake` | — | coreduet sync wake channel |
| `com.apple.RemoteDisplay` | ✅ | **iPhone Mirroring transport (new macOS 26)** |
| `com.apple.CompanionLink` | ✅ | generic CompanionLink transport |
| `com.apple.rapport.private-discovery` | ✅ | private discovery |
| `com.apple.rapport.people` | ✅ | people/identity |
| `com.apple.rapport` | ✅ | main Mach service |
| `com.apple.rapport.remote-text-input` | — | remote text input (Apple TV keyboard via iPhone) |
| `com.apple.rapport.StatusUpdates` | ✅ | status broadcast |
| `com.apple.PairingManager` | ✅ | shared PairingManager XPC |
| `com.apple.AutoUnlock.System.AuthenticationHintsProvider` | (system) | Watch-unlock hints |

## 4. Entitlement Set — Exceptionally Broad

Runs hardened-process but as user `_rapport`/user-GUI. Relevant privileged
entitlements (non-exhaustive — see `artifacts/rapport/rapportd-entitlements.plist`):

**Local system control / UI (post-compromise pivots):**
- `com.apple.frontboard.launchapplications` — launch arbitrary apps
- `com.apple.frontboard.debugapplications` — debug launched apps
- `com.apple.springboard.opensensitiveurl` — open sensitive URLs
- `com.apple.private.SkyLight.displaycontrol` — display control
- `com.apple.hid.manager.user-access-device`, `com.apple.private.hid.client.event-dispatch` — HID injection
- `com.apple.security.exception.iokit-user-client-class = IOHIDLibUserClient`
- `com.apple.security.temporary-exception.iokit-user-client-class = [IOUserUserClient, IO80211APIUserClient]`

**Identity / Trust / Auth:**
- `com.apple.authkit.client.private`, `com.apple.accounts.appleaccount.fullaccess`
- `com.apple.private.octagon`, `com.apple.private.ckks`, `com.apple.private.cloudkit.spi`
- `com.apple.private.homekit`, `com.apple.private.homekit.pairing-identity(.private)`
- `com.apple.PairingManager.HomeKit/Read/Write`

**Data / Sensors:**
- `com.apple.private.tcc.allow = [kTCCServiceLiverpool, kTCCServiceAddressBook, kTCCServiceBluetoothPeripheral, kTCCServiceWillow]`
- `com.apple.private.contacts`, `com.apple.private.familycircle`
- `com.apple.private.MobileGestalt.AllowedProtectedKeys = [EthernetMacAddress, SerialNumber, UniqueDeviceID, WifiAddressData, WifiAddress]` — **full device fingerprint read**
- `com.apple.avfoundation.allows-access-to-device-list`, `com.apple.private.avfoundation.capture.desk-view-camera.allow`

**Radios:**
- `com.apple.bluetooth.internal`, `com.apple.bluetooth.system`
- `com.apple.wifi.awdl`, `com.apple.wifi.events(.private)`, `com.apple.wifi.manager-access`, `com.apple.wifi.wow`, `com.apple.wifip2pd`, `com.apple.wlan.authentication`
- `com.apple.nfcd.hce`, `com.apple.nfcd.hwmanager`, `com.apple.nfcd.session.reader.internal`, `com.apple.nfcd.session.fieldOperations`
- `com.apple.private.nearbyinteraction.privileged`, `com.apple.nearbyinteraction.background`

**Network stack:**
- `com.apple.private.skywalk.observe-all`, `com.apple.private.skywalk.observe-stats`
- `com.apple.private.skywalk.register-kernel-pipe`, `com.apple.private.skywalk.register-user-pipe`
- `com.apple.private.necp.policies`, `com.apple.private.network.interface-control`
- `com.apple.private.nehelper.privileged`, `com.apple.networkd_privileged`
- `com.apple.private.corewifi`
- `com.apple.security.network.client/server`

**IDS (messaging):**
- `com.apple.private.ids.messaging[.high-priority, .urgent-priority]` on
  `com.apple.private.alloy.coreduet.sync` and `com.apple.private.alloy.nearby`

**Keychain groups (sees shared keys):**
- `apple`, `com.apple.airplay.pairing`, `com.apple.hap.pairing`, `com.apple.pairing`,
  `com.apple.sharing.appleidauthentication`, `com.apple.rapport`, `InternetAccounts`,
  `com.apple.ProtectedCloudStorage`

## 5. Linked Frameworks (implementation lives in CoreUtils, IDS, Sharing, CryptoKit, Network)

`otool -L` shows the implementation surface is split across:
- `CoreUtils.framework` (CU* classes — `CUPairingManager`, `CUBonjourBrowser`,
  `CUBLEServer`, `CUBluetoothScalablePipe`, `CUTCPServer`, `CUKeychainManager`,
  `CUHomeKitManager`, `CUVoiceSession` …) — **the pairing/crypto/transport layer**
- `IDS.framework`, `IDSFoundation.framework`, `IMFoundation.framework`
- `Rapport.framework` (RP* classes) — high-level daemon logic
- `Sharing.framework`, `MediaRemote.framework`, `NetworkExtension.framework`
- `CryptoKit.framework`, `Network.framework`, `CFNetwork.framework`
- Swift runtime (Dispatch, Distributed, IOKit, Metal …) — **Swift distributed actors**

The `CU*` classes (CoreUtils) implement the actual TCP server and BLE GATT
server behind the RP daemons. Most pre-trust wire-format parsing happens there.

## 6. Sub-Daemon Inventory (11 in-process daemons)

Inside the rapportd process, 11 Objective-C "Daemon" classes split the
responsibilities. Method counts (from symbol strings) indicate surface size:

| Daemon | Methods (symbol-strings count) | Role |
|--------|-------------------------------:|------|
| **RPCompanionLinkDaemon** | 192 | core transport (TCP + BLE + AWDL fan-out) |
| **RPRemoteDisplayDaemon** | 103 | **iPhone Mirroring transport (new, macOS 26)** |
| RPPeopleDaemon | 67 | contact/identity sync |
| RPIdentityDaemon | 53 | pairing identity management |
| RPNWNetworkAgent | 42 | Network.framework agent (uses NE private entitlements) |
| RPCompanionLinkXPCConnection | 28 | XPC bridge to CompanionLink |
| RPCloudDaemon | 26 | CloudKit bridge |
| RPRemoteDisplayXPCConnection | 25 | XPC bridge for RemoteDisplay |
| RPDaemon | 19 | base class / root coordinator |
| RPNWPeer | 19 | Network peer abstraction |
| **RPHIDDaemon** | 15 | **remote HID injection** (see §7) |
| RPMediaControlDaemon | 14 | media transport / captions / movement |
| RPNFCTransactionController | 14 | NFC transaction relay |
| RPPrivateDaemon | 11 | private-only endpoint |
| RPSiriDaemon | — | Siri audio start/stop, audio injection |
| RPStatusDaemon | 5 | status broadcast |
| RPNearFieldDaemon (+Controller) | 17 | nearby/near-field detection |

Plus 3 Swift classes (`RPPairingDaemon`, `RPPairingSession`, `RPPairingClient`,
`RPPairingEndpoint`, `RPPairingDistributedActor`, `RPPairingDaemonXPCConnection`,
`RPPairingPINInfo`, `RPPairingBonjourResolveResponse`) forming the pairing-trust layer.

## 7. RPHIDDaemon — Remote Input Injection Surface

Every method in RPHIDDaemon is handler-style; the ones driven by remote peers
(found as `-[RPHIDDaemon _handle...]` symbols) are:

```
-[RPHIDDaemon _handleCommand:responseHandler:]              # command dispatcher
-[RPHIDDaemon _handleGameControllerAuxEvent:pressed:]       # gamepad aux button
-[RPHIDDaemon _handleGameControllerEvent:]                  # gamepad stick/button
-[RPHIDDaemon _handleGameControllerStart:responseHandler:]  # start gamepad session
-[RPHIDDaemon _handleTouchEvent:]                           # inject touch event
-[RPHIDDaemon _handleTouchStart:responseHandler:]           # start touch session
-[RPHIDDaemon _handleTouchStop:responseHandler:]            # stop touch session

Private-dispatch / post-trust:
-[RPHIDDaemon _injectKeyboardEventUsagePage:usageCode:buttonState:]  # inject keyboard!
-[RPHIDDaemon _sleepSystemWithResponseHandler:]                       # sleep system
-[RPHIDDaemon _wakeSystemWithResponseHandler:]                        # wake system
-[RPHIDDaemon _activateScreenSaverWithResponseHandler:]               # screen saver
```

**Impact:** A paired peer (or a pre-trust path that reaches these handlers
without full pairing) can inject **keyboard, touch, and game-controller
events**; put the system to sleep, wake it, and activate the screen saver.
This is effectively a remote input channel with HID privilege.

## 8. RPSiriDaemon — Remote Siri Activation

```
-[RPSiriDaemon _handleSiriAudio:]                             # stream audio bytes
-[RPSiriDaemon _handleSiriStartWhileRecording:options:responseHandler:]
-[RPSiriDaemon _handleSiriStop:options:responseHandler:]
```

A paired peer (typically iPhone/Watch) can push audio to Siri on this Mac —
meaning remote voice commands execute on the Mac as if spoken locally. The
Siri audio bytes are fed in, so any Siri intent a peer can reach is reachable
here: this is the peer-initiated side of "Hey Siri from my iPhone runs on my
Mac". Pre-trust bypass here = local Siri executes attacker-chosen intents.

Entitlement: `com.apple.rapport.siri-audio`, `com.apple.SiriVOXService.client`.

## 9. RPMediaControlDaemon — Media + Movement

```
-[RPMediaControlDaemon _handleMediaCaptionGet:responseHandler:]
-[RPMediaControlDaemon _handleMediaCaptionSet:responseHandler:]   # set captions
-[RPMediaControlDaemon _handleMovementCommand:endCommand:]        # movement commands
-[RPMediaControlDaemon _mediaControlFlagsUpdate:mask:]
-[RPMediaControlDaemon _mediaRemoteSupportedCommandsGet]
-[RPMediaControlDaemon _mediaRemoteVolumeControlChanged:]
```

`_handleMovementCommand:endCommand:` is the keyboard-movement relay that
iPhones use to drive Apple TV; on Mac it maps to remote navigation.

## 10. RPRemoteDisplayDaemon — iPhone Mirroring (NEW macOS 26)

103 methods (largest class after CompanionLinkDaemon). Handles the
`com.apple.RemoteDisplay` endpoint that powers iPhone-Mirroring-on-Mac and
Mac-mini Handoff-icon-in-Dock. **Not previously audited.** Peer provides
video frames + HID upstream; local rapportd must decode, composite, and
forward HID events. Highest unknown-complexity target in the daemon.

## 11. RPNFCTransactionController — NFC over CompanionLink

14 methods, entitlements:
- `com.apple.nfcd.hce` (host card emulation — emulate an NFC tag)
- `com.apple.nfcd.hwmanager` (hardware manager — direct NFC HW access)
- `com.apple.nfcd.session.fieldOperations`
- `com.apple.nfcd.session.reader.internal`

**NFC reader sessions are being relayed via Rapport.** A peer can plausibly
initiate / respond to NFC transactions on this Mac. Cross-checks needed:
how are NFC transactions gated? Does pairing-trust suffice or is per-
transaction user consent required?

## 12. Protocol — OPACK + Swift Distributed Actors

Strings reveal the wire format is **OPACK** (`OPACKNoCopy`, `E_OPACK`,
`U_OPACK`, `P_OPACK`, "OPACK encode failed", "Failed to parse encrypted
response", "Failed to serialize response"). OPACK is Apple's Optimized
PACKage format — a binary, typed, length-prefixed serialization used on
top of BLE pairing and CompanionLink.

The newer pre-pairing path uses **Swift distributed actors**
(`RPPairingDistributedActor`, `prePairingActorSystem`, `prePairingActor`,
`prePairingActorPublishTask`, `prePairingBrowser`). Distributed-actor RPC
is OPACK- or Foundation-serialized; parser bugs here are reachable before
full pairing.

Raw wire-decode selectors in the binary:
```
_processPacketPtr:end:
_processProbePtr:end:
_processQueryPtr:end:
_processAnnouncementPtr:end:
_processAnswerPtr:end:
```

These `Ptr:end:` shapes process raw byte ranges — classic pre-trust attack
surface (integer overflows, length-check mistakes, use-after-free on
truncated packets).

## 13. Pre-Trust / Unpaired Path — Strong Evidence It Exists

Grepping the binary for pre-trust plumbing:

```
-[RPCompanionLinkDaemon _serverShouldAdvertiseIdentifiableInfoWhenUnpairedForAirPlayWithLinkType:]
-[RPCompanionLinkDaemon _disconnectUnpairedDevices]_block_invoke
prePairingActorSystem
prePairingActor
prePairingActorPublishTask
prePairingBrowser
_appSvcPrePair._tcp                       # pre-pair Bonjour service
"No pre-pairing endpoint found for identifier "
"No prePairingEndpoint for temporary pairing"
"Scheduling pre-pairing browser restart"
0AuthAWDLPairingMode                      # zero-auth AWDL pairing mode
#AWDLGuestDiscovery                       # AWDL guest discovery mode
```

Presence of `_disconnectUnpairedDevices` implies **unpaired devices can and
do connect**, then get disconnected. Any handler that runs before the
disconnect decision — including raw packet parsers — is pre-trust reachable.

`0AuthAWDLPairingMode` (zero-auth AWDL) is especially interesting: some
AirPlay/HomeKit onboarding paths allow a transient zero-auth mode so a
device can be adopted without prior trust. This is the path to look at
first.

## 14. Sandbox Profile Summary

`/System/Library/Sandbox/Profiles/com.apple.rapportd.sb` (124 lines, `deny default`):

- `file-read* (subpath "/")` — can read anything on the filesystem
- `file-write*` on: `/Library/Application Support/Rapport`, user Caches, user
  **Keychains** (incl. `/Library/Keychains/System.keychain`), temp folders
- `iokit-open` on: `AppleKeyStoreUserClient`, `RootDomainUserClient`,
  `IOHIDResourceDeviceUserClient`
- `allow network*` + `allow system-socket` — no network restrictions
- `allow mach-lookup` to ~60 global names (wifi, BT, IDS, cloudd, homed,
  securityd, coreduetd, octagon, tccd, windowserver.active, PairingManager,
  sharing.airdrop, nehelper, networkd_privileged, etc.)
- `allow mach-task-name` — can get task-name port of any task
- `user-preference-read` on homed, `read-write` on facetime.bag, imessage.bag,
  com.apple.rapport
- `contacts-client` — contacts DB read access

Notably **missing** hardening: no path restrictions on file-read, no network
scoping, and the `AppleKeyStoreUserClient` + keychain write combination is a
wide post-compromise privilege set.

## 15. Key Attack Questions — Prioritized for Phase 2

**P0 — pre-trust wire parser bugs (network-reachable, no auth):**
1. `_processPacketPtr:end:`, `_processProbePtr:end:`, `_processQueryPtr:end:`,
   `_processAnnouncementPtr:end:`, `_processAnswerPtr:end:` — fuzz these via
   crafted TCP/UDP 49152 packets from a LAN peer. Look for OOB reads,
   length-field integer overflows, truncated-packet UAF.
2. **OPACK deserializer** (in CoreUtils or Rapport) — fuzz malformed OPACK
   with nested types, oversize length prefixes, type confusion.
3. **Swift distributed-actor RPC on `_appSvcPrePair._tcp`** — what methods
   does `prePairingActor` expose? Any invoke before PAKE confirmation?
4. `0AuthAWDLPairingMode` + `#AWDLGuestDiscovery` — 0-auth path exists.
   Under what conditions? What handlers are reachable in that mode?

**P1 — post-pair abuse:**
5. RPHIDDaemon keyboard-injection — any rate limit? any focus check?
   Can a paired AppleTV inject keystrokes into the Mac's active app?
6. RPSiriDaemon audio injection — can a paired iPhone push audio that
   triggers Siri intents without user confirmation?
7. RPRemoteDisplayDaemon (iPhone Mirroring) — 103 methods, largest
   unaudited surface.
8. RPNFCTransactionController — HCE (host card emulation) over LAN?

**P2 — framework-level:**
9. Enumerate CoreUtils `CUPairingSession` / `CUBLEServer` / `CUTCPServer` /
   `CUBluetoothScalablePipe` methods — the actual wire-format layer.
10. Diff rapportd 715.2 against earlier (e.g. 680.1.1 on nearby MacBook
    Air) — surfaces added between releases.
11. Check known-CVE history: CVE-2021-30727, CVE-2022-32849, CVE-2024-23230
    — regression test on 715.2.

## 16. Cross-Platform Leverage

Same `rapportd` binary runs on iPhone/iPad/Mac/Watch/AppleTV/HomePod. A
macOS finding in the pre-trust parser is almost certainly exploitable on
iOS too (identical OPACK parser, identical Swift distributed-actor
framework, identical Bonjour/AWDL advertiser). **Any pre-trust bug here is
cross-platform by default.**

Empirically observed on LAN right now from this Mac: 2 AppleTVs
(`rpMd=AppleTV11,1`, `AppleTV14,1`, rapportd `rpVr=715.2`) and a MacBook
Air (`rpVr=680.1.1`) — different firmware, same protocol, same daemon.

## 17. Tooling / Artifacts To Build Next

1. **`tools/custom/rapport-probe/`** — LAN scanner that enumerates
   `_companion-link._tcp` / `_remotepairing._tcp` / `_appSvcPrePair._tcp`
   peers and reports rpVr, rpFl, rpMd across the LAN.
2. **OPACK packet crafter** — simple Python that builds valid and
   malformed OPACK packets for fuzzing.
3. **TCP 49152 fuzzer** — connect to `self:49152` and feed crafted OPACK
   packets, watch for crashes in rapportd (use Instruments or crash
   reports on restart).
4. **BLE GATT survey** — list GATT services rapportd advertises
   (`CUBLEServer`) and their characteristics. Needs `bleutil` / `LightBlue`.
5. **Class-dump of CoreUtils** — pull CU* class method signatures from
   the shared cache (requires shared-cache extraction since the dylib on
   disk is a stub in macOS 26).

## 18. Safety Notes

- Do **not** run a LAN-side fuzzer that hits the user's *other* devices
  (AppleTVs, peer Macs, iPhone). Only target `127.0.0.1:49152` or a
  dedicated test VLAN.
- Never target `rpMac=0` peers that aren't ours (testMule, cortexrelay,
  MacBook Neo, MacBook Air, the two AppleTVs are all dmaynor-owned and
  in scope).
- rapportd restarts cleanly on crash (LaunchAgent, KeepAlive), so fuzz
  crashes are recoverable; but repeated HID injection / sleep/wake
  handlers can lock the console. Test with the VM console or SSH in.

## 19. References

- VS66.10 in `RESEARCH_STATE.md` (2026-04-16 task creation notes)
- Historical Rapport CVEs: CVE-2021-30727, CVE-2022-32849, CVE-2024-23230
- `_companion-link._tcp` / `_remotepairing._tcp` Bonjour specs (undocumented)
- AWDL / `0Auth` pairing mode: used for AirPlay onboarding & HomeKit setup
- OPACK format: used across Apple BLE pairing, CompanionLink, HAP
