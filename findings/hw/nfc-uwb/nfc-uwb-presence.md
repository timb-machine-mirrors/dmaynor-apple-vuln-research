# NFC/UWB Presence Check — MacBook Neo (A18 Pro)

## Date: 2026-03-12
## Phase: 3.1 External Interfaces

---

## Summary

**NFC: PRESENT and ACTIVE** — Stockholm NFC controller on SPMI bus, with Apple Pay support via SEP Secure Storage Element (SSE).

**UWB: NOT PRESENT (hardware absent, software stubs exist)** — AOP firmware contains `aop_rose_ctrl` wake reason and `rose` action-list entry, but with empty permitted operations. No dedicated UWB chip (U1/U2/U3) in device tree. `nearbyd` daemon runs with Rose entitlements but operates BT-only on this hardware.

---

## NFC Analysis

### Hardware
- **Controller:** Apple Stockholm NFC (codename "Stockholm")
- **Bus:** SPMI (not SPI) — `device_type = "stockholm-spmi"`, `compatible = "nfc,primary,spmi"`
- **SPMI address:** reg `0x09, 0x03` (follower 9, channel 3)
- **nfccModel:** `0x60` (96 decimal) — likely NXP PN5xx/SN2xx series NFC front-end
- **Interrupts:** 7 interrupt lines (indices 0xE0-0xE6)
- **GPIO control:** Separate `nfc,primary,gpio` node ("stockholm" device) with enable function and virtual GPIO
- **SPMI data socket:** `stockholm-spmi-data-socket = Yes` — data-over-SPMI enabled
- **SPMI follower reset:** Enabled (`spmiFollowerReset = 1`)
- **Self-test:** `MesaSelfTest = "OK"` (co-located with biometric sensor on same bus)
- **Required functions:** `support_host_wake_spmi`, `support_data_over_spmi`

### Software Stack
- **Kernel driver:** `AppleStockholmControl.kext` (v1.0.0, 0x4820 bytes loaded)
  - `AppleStockholmSPMI` — SPMI transport layer
  - `AppleStockholmControl` — GPIO control layer
  - `AppleStockholmControlUserClient` — userspace interface
- **Daemon:** `/usr/libexec/nfcd` (PID 540, runs as `_applepay`)
- **Mach services:** `com.apple.nfcd`, `com.apple.nfcd.hwmanager`
- **Frameworks:** `NearField.framework` (private), `NearFieldPrivateServices.framework` (private)
- **No CoreNFC.framework** on macOS (iOS-only public API)
- **Logging:** `nfc.log = Yes` in both SPMI and GPIO nodes — debug logging enabled in production

### NFC Entitlements (nfcd)
| Entitlement | Purpose |
|-------------|---------|
| `com.apple.stockholm.kext.entitlement` | Direct kernel NFC access |
| `com.apple.private.stockholm.allow` | Stockholm chip operations |
| `com.apple.private.stockholm.remoteservice` | Remote NFC service |
| `com.apple.private.applesse.allow` | SEP Secure Storage Element |
| `com.apple.keystore.access-keychain-keys` | Keychain crypto keys |
| `com.apple.keystore.sik.access` | System Integrity Key |
| `com.apple.security.attestation.access` | Hardware attestation |
| `com.apple.nfrestore` | NFC firmware restore |
| `com.apple.nfstorage` | NFC secure storage |
| `com.apple.mobileactivationd.spi` | Device activation |
| `com.apple.mobileactivationd.device-identifiers` | Device ID access |
| `com.apple.mobileactivationd.bridge` | Activation bridge |
| `com.apple.private.applecredentialmanager.allow` | Credential management |
| `com.apple.private.network.intcoproc.restricted` | Internal coprocessor network |
| `com.apple.sts.xpcservice.client` | Secure Token Service |

### NFC UserClients
| UserClient | Daemon | Purpose |
|------------|--------|---------|
| AppleSSEUserClient | nfcd | SEP Secure Storage Element for Apple Pay |
| AppleSSEUserClient | passd | Wallet/Pass operations |
| AppleSSEUserClient | seserviced | SE provisioning |
| RootDomainUserClient | nfcd | Power management |
| AppleKeyStoreUserClient | nfcd | Crypto key access |

### SEP Secure Storage Element (SSE)
- **IORegistry:** `AppleSSE` class, matched on `sep-endpoint,sse`
- **SEP endpoint:** Dedicated SSE endpoint on SEP for NFC secure element operations
- **Consumers:** nfcd, passd, seserviced (3 active UserClients)
- **Relation to JCOP:** The JCOP 21.05 Secure Element (NXP N5E, documented in Phase 1.4) is accessed through this SSE interface for Apple Pay applet execution

---

## UWB Analysis

### Hardware: NOT PRESENT
- **No device tree node** for Rose/UWB/U1/U2 chip
- **No dedicated UWB kext** loaded or on disk
- **No Rose framework** in /System/Library/PrivateFrameworks/
- **No IORegistry entries** for ranging, spatial awareness, or UWB
- **AOP Rose entry is a stub:** `"rose"={"perform-command"={},"set-property"={},"get-property"={}}` — all three dictionaries are empty, meaning no permitted operations exist
- The AOP firmware (shared with iPhone 16 Pro via t8140 SoC) contains Rose code paths, but they are non-functional without the discrete UWB chip

### Software: Present but BT-only
- **nearbyd daemon:** Running as `_nearbyd`, PID 1007
- **Mach services:** `com.apple.nearbyd.xpc.nearbyinteraction`, `com.apple.nearbyd.xpc.nearbyinteraction.observer`
- **NearbyInteraction.framework:** Present (public), provides NISession API
- **NearbySessions.framework:** Present (private), SharePlay NearbyInvitations
- **nearbyd has Rose entitlements:**
  - `com.apple.aop.rose.controller.admin` — UWB controller admin
  - `com.apple.aop.user-client` with `rose-supervisor` sub-dict
  - `com.apple.wirelessproxd-enable-ranging` — BT ranging fallback
- **nearbyd also has:** WiFi AWDL, Bluetooth, NFC HW manager, ANE access, CoreMotion, camera access
- **Without UWB hardware:** nearbyd falls back to BT-based proximity (slower, less precise)

### iPhone vs Mac Comparison
| Feature | iPhone 16 Pro | MacBook Neo |
|---------|--------------|-------------|
| UWB chip | Apple U2 (Rose) | **Not present** |
| NFC | Stockholm on SPMI | Stockholm on SPMI |
| NFC daemon | nfcd | nfcd |
| Nearby Interaction | UWB + BT | **BT only** |
| Apple Pay NFC | Yes | Yes |
| AirTag precision finding | Yes | **No** |

---

## Security Findings

### NFC Attack Surface
1. **`nfc.log = Yes` in production** — debug logging enabled on both SPMI and GPIO NFC nodes. Could leak NFC transaction data or protocol state to system logs.

2. **nfcd runs as `_applepay`** — not root, but has extensive entitlements including keychain, SSE, attestation, and credential manager access. Compromise of nfcd = Apple Pay credential theft.

3. **AppleStockholmControlUserClient** — kernel-level NFC UserClient. Access control relies on entitlement `com.apple.stockholm.kext.entitlement`.

4. **AppleSSE (SEP Secure Storage Element)** has 3 active UserClients from 3 different daemons (nfcd, passd, seserviced) — each is a trust boundary crossing into SEP.

5. **nfrestore + nfstorage entitlements** — nfcd can perform NFC firmware restore and storage operations. Firmware manipulation = NFC controller compromise.

6. **SPMI bus sharing** — Stockholm NFC controller shares SPMI bus with PMU and other always-on peripherals. SPMI bus attacks could reach multiple targets.

7. **No CoreNFC on macOS** — NFC is accessed only through private frameworks and nfcd. Third-party apps cannot directly interact with NFC (reduced attack surface vs iPhone).

### UWB Non-Finding
- **Positive security note:** Absence of UWB hardware eliminates an entire wireless attack surface that exists on iPhone 16 Pro. No over-the-air ranging attacks possible on MacBook Neo.
- **Software stubs present risk:** nearbyd's UWB entitlements are granted despite no hardware. If nearbyd is compromised, these entitlements are available even though the hardware isn't.

---

## Commands Used
```bash
# NFC discovery
ioreg -l -w0 | grep -i 'nfc|near.?field|nxp|pn5|st21'
ioreg -l -w0 | grep -A 20 "nfc,primary,spmi"
ioreg -r -c AppleStockholmControl
ioreg -r -c AppleSSE
codesign -d --entitlements - /usr/libexec/nfcd
plutil -p /System/Library/LaunchDaemons/com.apple.nfcd.plist
kextstat | grep -i stockholm
ps aux | grep nfcd

# UWB discovery
ioreg -l -w0 | grep -i 'uwb|ultra.?wide|rose|ranging'
ioreg -p IODeviceTree -l -w0 | grep -i rose
codesign -d --entitlements - /usr/libexec/nearbyd
plutil -p /System/Library/LaunchDaemons/com.apple.nearbyd.plist
find /System/Library/PrivateFrameworks -name "*Rose*" -o -name "*UWB*"
```
