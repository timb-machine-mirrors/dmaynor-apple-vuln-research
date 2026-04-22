# threadradiod Full Enumeration

**Date:** 2026-04-22
**Binary:** `/System/Library/PrivateFrameworks/CoreThreadRadio.framework/threadradiod`
**Process name in ps:** `threadrad` (truncated from `threadradiod`)

## Identity

threadradiod is Apple's **Thread radio daemon** -- the 802.15.4 mesh networking stack used for HomeKit/Matter smart home devices. It is built on **OpenThread** (Google's open-source Thread implementation) and the **OpenThread Border Router (OTBR)**, with Apple-proprietary extensions for hardware integration.

The "Thread" in the name refers to the Thread networking protocol (IEEE 802.15.4), NOT CPU threads.

## Binary Info

- **Type:** Mach-O universal binary (x86_64 + arm64e)
- **Size:** ~18.5 MB (large -- contains embedded OpenThread + mbedTLS)
- **Owner:** root:wheel
- **Permissions:** rwxr-xr-x
- **Hardened:** Yes (`com.apple.developer.hardened-process`)

## LaunchDaemon

**Plist:** `/System/Library/LaunchDaemons/com.apple.threadradiod.plist`

- **Label:** `com.apple.threadradiod`
- **MachServices:** `com.apple.wpantund.xpc` (the XPC service name -- wpantund = Wireless Personal Area Network daemon)
- **EnableTransactions:** true (on-demand activation via XPC)
- **EnablePressuredExit:** true (can be killed under memory pressure)
- **ExitTimeOut:** 3 seconds
- **PosixSpawnType:** Interactive

## Entitlements (Attack-Relevant)

| Entitlement | Value | Significance |
|---|---|---|
| `com.apple.bluetooth.system` | true | System-level Bluetooth access |
| `com.apple.developer.driverkit.userclient-access` | AppleCentauriBeta, AppleCentauriControl, AppleCentauriAlpha | **Direct access to Centauri (Thread radio chip) via DriverKit** |
| `com.apple.private.ckks` | true | CloudKit Keychain Sync access |
| `com.apple.private.corewifi` | true | Private WiFi stack access |
| `com.apple.private.corewifi-xpc` | true | WiFi XPC interface |
| `com.apple.private.followup` | true | Can create follow-up notifications |
| `com.apple.private.nehelper.privileged` | true | Network Extension helper privileged |
| `com.apple.private.keychain.performance_impacting_api` | true | Keychain performance APIs |
| `com.apple.security.network.client` | true | Network client |
| `com.apple.security.network.server` | true | **Network server** |
| `com.apple.srp-mdns-proxy.proxy` | true | SRP/mDNS proxy (Thread Border Router service) |
| `com.apple.wifi.manager-access` | true | WiFi manager |
| `com.apple.security.iokit-user-client-class` | AppleFillmoreUserClient | IOKit user client |
| `platform-application` | true | Platform application status |

### Keychain Access Groups

- `com.apple.thread.network`
- `com.apple.thread.dataset`
- `com.apple.preferred.network`
- `com.apple.frozen.network`
- `apple`

### Sandbox Profile Name

Uses embedded profile named `wpantund` (not threadradiod).

### Mach Service Lookups Allowed

- `com.apple.securityd.general`
- `com.apple.awdd`
- `com.apple.corefollowup.agent`
- `com.apple.securityd.ckks`
- `com.apple.SBUserNotification`
- `com.apple.WirelessCoexManager`

## Sandbox Profile

**File:** `/System/Library/Sandbox/Profiles/threadradiod.sb` (259 lines)

Key sandbox rules:
- `(deny default)` -- strict deny-all baseline
- `(deny dynamic-code-generation)` -- no JIT
- `(deny mach-priv-host-port)` -- no host-priv port
- `(allow system-socket)` -- full socket access
- `(allow socket-option-get)` / `(allow socket-option-set)`
- File write to `/private/var/db/com.apple.threadradiod/`
- File read from `/private/var/root/Library/Caches/GeoServices/`, keychain DBs, mds
- IOKit access: `IOPMrootDomain`, `IOUserService`, `IOUserUserClient`, `RootDomainUserClient`
- Crash logs: read/write to `/Library/Logs/CrashReporter/CoreCapture/BT`
- Mach lookups: configd, nehelper, WirelessCoexManager, bluetooth.xpc, securityd, PowerManagement, srp-mdns-proxy, corewifi, geod, airportd, awdd

**Notable:** Has full `(allow system-socket)` which is broad. Also has `socket-ioctl` for SIOCGIFMTU, SIOCGIFFLAGS, SIOCSIFFLAGS (can toggle interface flags).

## Linked Frameworks (Key)

- **CoreThreadRadio.framework** -- self
- **CoreThread.framework** -- Thread protocol abstractions
- **CoreBluetooth.framework** -- BLE for Thread commissioning
- **CoreWiFi.framework** -- WiFi coexistence
- **AppleConvergedTransport.dylib** -- shared radio transport (weak link)
- **AirshipCentauriHelper.framework** -- Centauri chip helper (weak link)
- **NetworkExtension.framework** -- network extension APIs
- **Network.framework** -- networking
- **GeoServices.framework** -- location/geofencing
- **CoreFollowUp.framework** -- user follow-up prompts
- **Security.framework** -- keychain/crypto
- **libdns_services.dylib** -- DNS-SD/mDNS
- **libMobileGestalt.dylib** -- device capability queries
- **libTelephonyUtilDynamic.dylib** -- telephony
- **WirelessDiagnostics.framework** -- diagnostics
- **SymptomDiagnosticReporter.framework** -- symptom reporting
- **ProtocolBuffer.framework** -- protobuf serialization

## What It Does (from strings)

1. **Thread Border Router:** Runs an OpenThread Border Router, bridging Thread mesh network to IP. Source paths confirm: `openthread_border_router/src/ncp/rcp_host.cpp`, `openthread_border_router/src/common/task_runner.cpp`
2. **RCP (Radio Co-Processor) Mode:** Communicates with the Centauri chip via Spinel protocol over HDLC. The chip handles the 802.15.4 radio, the daemon handles the Thread network stack.
3. **Skywalk Interface:** Uses Apple's Skywalk networking stack for data plane (`hdlc_skywalk_interface.cpp`, "created skywalk rx thread")
4. **Airship Transport:** Alternative PCI-based transport to the radio chip ("Airship Read Bytes", "airship_ch_interface_open")
5. **Coexistence Management:** Manages WiFi/BT/Thread coexistence (coex counters, WirelessCoexManager)
6. **Credential Management:** Stores Thread network credentials in keychain (thread.network, thread.dataset, preferred.network, frozen.network)
7. **Matter/HAP Support:** Explicit Matter and HomeKit Accessory Protocol route cost tracking
8. **Power Management:** IOPMAssertion for preventing sleep during Thread operations
9. **mDNS/SRP Proxy:** Acts as SRP (Service Registration Protocol) proxy for Thread devices to be discoverable via mDNS

## Hardware: Centauri Chip

The daemon has DriverKit entitlements for three Centauri driver variants:
- `com.apple.driver.AppleCentauriBeta`
- `com.apple.driver.AppleCentauriControl`
- `com.apple.driver.AppleCentauriAlpha`

Also references `AppleFillmoreUserClient` (Fillmore = another chip codename, likely the radio controller).

## Why So Many Apps Trigger It

The daemon uses **XPC on-demand activation** (`EnableTransactions: true`). Any app that touches HomeKit, Matter, Thread networking, or even Bonjour service discovery for local devices can cause launchd to activate it via the `com.apple.wpantund.xpc` Mach service. The common thread across Photos, Messages, FaceTime, Notes, Journal, Magnifier, Weather, Console, Screen Sharing is that they all use frameworks that can trigger Thread network checks -- likely via Bonjour/mDNS or HomeKit framework linkage.

## Air (M5) Comparison

SSH to 10.10.10.11 showed threadradiod is present with **identical entitlements**. The first 30 lines of entitlements match exactly. Both M4 and M5 Air have the Centauri Thread radio chip.

No difference detected in entitlements between the two platforms.

## Attack Surface Assessment

### High-Value Targets
1. **Root daemon with direct hardware access** to the Centauri radio chip via DriverKit -- compromise gives radio control
2. **Spinel protocol parser** -- binary protocol from RCP chip to daemon. Malicious Spinel frames from a compromised radio could trigger parsing bugs
3. **OpenThread stack** -- large C/C++ codebase (with embedded mbedTLS) running as root. Known to have had vulnerabilities in upstream
4. **XPC service (`com.apple.wpantund.xpc`)** -- accepts connections from client processes. Input validation on XPC messages is an attack vector
5. **Network server entitlement** -- can bind to network ports. Thread Border Router exposes IPv6 routing
6. **Keychain credential store** -- stores Thread network keys. Compromise = access to all Thread network credentials
7. **Full socket access** in sandbox -- broader than typical for a sandboxed daemon

### Weaknesses in Defenses
- Sandbox is reasonably tight (deny default, no dynamic-code-generation) but has `(allow system-socket)` which is very broad
- The sandbox profile has TODO comments suggesting it was templated and may not be fully hardened
- Embeds mbedTLS for crypto -- any mbedTLS CVEs apply here
- Large binary (18.5MB) = large attack surface
- `(allow iokit-get-properties)` without restriction -- can read any IOKit property

### Prior Art
- OpenThread has had CVEs (buffer overflows in mesh networking parsers)
- wpantund (the original Linux Thread daemon Apple forked from) has had vulnerabilities
- Thread/802.15.4 protocol-level attacks are well-documented in academic literature

## Data Locations

- `/private/var/db/com.apple.threadradiod/` -- persistent data store
- Keychain groups: thread.network, thread.dataset, preferred.network, frozen.network
- Crash logs: `/Library/Logs/CrashReporter/CoreCapture/BT`
- Preferences: `com.apple.threadradiodData`, `com.apple.threadradiodeMACDB`
- CC mapping plists: `com.apple.ccmapping_macos_cc4`, `cc5_v0_19`, `cc5_v0_39`
