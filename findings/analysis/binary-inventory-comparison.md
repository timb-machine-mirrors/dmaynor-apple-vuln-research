# Binary Inventory Comparison: Neo (A18 Pro) vs Air (M5)

**Date:** 2026-04-22
**macOS Version:** macOS 26 (both devices, build Apr 6 04:10)

## Summary

Both devices have **identical binary inventories** in `/usr/libexec/`, `/usr/bin/`, and `/usr/sbin/`. All binaries match by name, size, timestamp, and SHA256 hash. The differences are entirely **runtime** -- which daemons the OS activates based on hardware IOKit matching.

## Counts

| Path | Neo (A18 Pro) | Air (M5) |
|------|--------------|----------|
| /usr/libexec/ | 430 entries | 430 entries |
| /usr/bin/ + /usr/sbin/ | ~1161 entries | ~1161 entries |
| Diff (name) | 0 | 0 |
| Diff (size) | 0 | 0 |

## Key Finding: Runtime Activation Differences

Despite identical on-disk binaries, the following daemons run on only one platform:

### Air-only (M5) Running Daemons

| Binary | Purpose |
|--------|---------|
| **centaurid** | Connectivity coprocessor daemon (Bluetooth/WiFi). Activated by IOKit match on `AppleCentauriManager` DriverKit driver. Links AirshipCentauriHelper, CentauriBooter, CentauriController, CoreBluetooth, RTBuddyCrashlogDecoder. Manages coprocessor firmware boot, crash analytics, power table updates for BT/WiFi. Firmware path: `/usr/local/standalone/firmware/Centauri/ftab.bin` (not present on disk -- likely in sealed volume or personalized). |

### Neo-only (A18 Pro) Running Daemons

| Binary | Purpose |
|--------|---------|
| **ciphermld** | Private Information Retrieval (PIR) and Private Encrypted Compute (PEC) daemon. FairPlay-entitled. Part of Apple Intelligence privacy infrastructure. |
| **mlruntimed** | ML runtime scheduler. Biome integration, photo analysis, speech model training, Siri inference. Lighthouse ledger events. |
| **corecaptured** | Core capture/diagnostics |
| **wifivelocityd** | WiFi performance diagnostics |
| **MTLAssetUpgraderD** | Metal asset/shader upgrader |
| **griddatad** | Grid data service |
| **spindump_agent** | Hang/spin diagnostics |

*Note: Some Neo-only processes may be transient (user activity dependent) rather than hardware-gated.*

## Keyword Binary Analysis

### Exclave-Related (2 binaries)

**alwaysonexclavesd** (102KB, universal x86_64+arm64e)
- Entitlement: `com.apple.private.exclaves.conclave-host` -- can host conclaves
- Links: AlwaysOnExclavesDaemon.framework (private)
- Strings: minimal -- project AlwaysOnExclaves-40.100.10
- Runtime: NOT running on either device at time of check
- Note: "Always-on" suggests display/sensor processing in secure exclave even during sleep

**init_exclavekit** (69KB, arm64e only)
- Entitlement: `com.apple.private.exclaves.boot` -- can boot exclave subsystem
- Strings: only `exclaves_boot failed:` -- this is the bootstrap binary
- Runtime: Runs at boot only, not persistent

### Centauri (1 binary)

**centaurid** (632KB, arm64e only)
- Rich entitlement set: bluetooth.system, driverkit.userclient-access (AppleCentauriControl), keystore.sik.access, kernel.global-proc-info
- IOKit user-client classes: IOUserUserClient, AppleKeyStoreUserClient, **AppleCentauriManagerUserClient**
- Links: AirshipCentauriHelper, CentauriBooter, CentauriController, CoreBluetooth, RTBuddyCrashlogDecoder, SoftwareUpdateCoreSupport
- Strings reveal: firmware boot/retry logic, crash log extraction, power management, connectivity power table updates for BT and WiFi
- **Runs on Air (M5) only** -- M5 has Centauri connectivity coprocessor, A18 Pro does not
- Attack surface: DriverKit user client, firmware update path, crash log parsing (RTBuddyCrashlogDecoder)

### ANE (Apple Neural Engine) (2 binaries)

**aned** (594KB, universal)
- Entitlements: ANE IOKit access, ANECompilerService, GenerativeModels storage, model cache management
- Running on both platforms
- `com.apple.private.security.storage.MobileAssetGenerativeModels` -- serves Apple Intelligence model execution

**aneuserd** (577KB)
- User-space ANE client daemon

### Intelligence/ML (2 binaries)

**intelligentroutingd** (140KB, universal)
- Routes media/interaction to optimal device. Reads Biome streams: Bluetooth, WiFi, NowPlaying, Location, Motion, HomeKit.
- Entitlements: NearbyInteraction, microlocation, CompanionLink, HomeKit, AirPlay
- MobileAsset type: `com.apple.MobileAsset.IntelligentRouting`
- Talks to `com.apple.modelmanager`

**ciphermld** (180KB, universal)
- "daemon that enables support for PrivateInformationRetrieval (PIR) and PrivateEncryptedCompute (PEC)"
- FairPlay entitled (client 511712240)
- Pegasus context access
- Running on Neo only at time of check

### Other Notable Binaries

**kernelmanagerd** (3.9MB, universal)
- Massive entitlement set: kext management, boot policy, NVRAM, FileVault keystore, IOCatalog, system extensions
- Links: image4, libbootpolicy, KernelManagement, APFS, DiskManagement, SystemPolicy
- Central to Secure Boot chain and kernel extension management

## Architecture Notes

All key binaries are arm64e. Several are universal (x86_64+arm64e) for Rosetta compatibility:
- Universal: alwaysonexclavesd, aned, kernelmanagerd, intelligentroutingd
- arm64e only: centaurid, init_exclavekit (hardware-specific, no Intel support needed)

## Attack Surface Observations

1. **centaurid** is the most interesting platform-differentiator. It manages a connectivity coprocessor via DriverKit with firmware boot, crash log parsing, and power management. The RTBuddyCrashlogDecoder link suggests it parses binary crash data from the coprocessor -- a classic parsing attack surface.

2. **ciphermld** with PIR/PEC support is new Apple Intelligence privacy infrastructure. FairPlay entitlement + network client = remote attestation surface.

3. **init_exclavekit** with `com.apple.private.exclaves.boot` is the exclave bootstrap. Single entitlement, tiny binary -- but errors in boot flow could leave exclave in degraded state.

4. **aned** with `MobileAssetGenerativeModels` storage access is the ANE daemon that runs Apple Intelligence models. Model cache path traversal checks visible in strings suggest prior hardening.

## Raw Data

- `/artifacts/binary-comparison/neo-libexec.txt`
- `/artifacts/binary-comparison/air-libexec.txt`
- `/artifacts/binary-comparison/neo-usr-bin.txt`
- `/artifacts/binary-comparison/air-usr-bin.txt`
