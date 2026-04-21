# USB XDCI Device Mode Research — MacBook Neo (A18 Pro)

**Date:** 2026-04-21
**Target:** MacBook Neo (Mac17,5, A18 Pro/T8140, build 25E253)
**Goal:** Enable USB device mode for kernel debugging over USB-C between two MacBook Neos

## Summary

The MacBook Neo's A18 Pro has a USB Device Controller Interface (XDCI) — `AppleUSBXDCIARM` — that is physically present and loaded as a kext, but disabled at boot via a device tree property. We successfully identified the gate, partially switched USB port roles, and mapped the full IOAccessoryManager user client dispatch table. Full XDCI activation requires patching the device tree property `usb-device-disable` at runtime.

## Background

Kernel debugging on MacBook Neo is limited because:
- No Thunderbolt/USB4 controller — A18 Pro lacks TB hardware entirely
- Ethernet KDP fails on NMI — USB Ethernet dongle freezes when USB stack halts
- Serial debug over USB-C requires DFU or Apple debug cables (KONG/KobaSWD)
- CPFM:03 (production fused) blocks SWD/JTAG

## Key Findings

### F-001: XDCI Hardware Present but Disabled

The A18 Pro has a Synopsys DWC3-based USB device controller:

```
com.apple.driver.AppleUSBXDCI (1.0) — base UDC driver
com.apple.driver.AppleUSBXDCIARM (1.0) — ARM platform layer
```

Both kexts are **loaded** in the running kernel (`kextstat` confirms), but at boot:

```
AppleT8140USBXDCI@(null): AppleUSBXDCIARM::start: usb-device matching has been disabled
```

### F-002: Device Tree Gate — `usb-device-disable`

The XDCI checks a device tree property on the `usb-drd` node:

```
IODeviceTree:/arm-io/usb-drd
  "usb-device-disable" = <01000000>    ← set by iBoot, blocks XDCI
```

The XDCI start() code:
1. Reads `%s-disable` property (where `%s` = matching name, likely "usb-device")
2. If value is non-zero, logs "matching has been disabled" and aborts device controller init
3. This property is set by iBoot based on hardware config — production Neos always get `1`

**String evidence from kernel cache:**
```
%s-disable
%s@%s: %s::%s: %s matching has been disabled
force-usb-device
%s@%s: %s::%s: force-usb-device set in boot-args, forcing device mode
```

### F-003: `force-usb-device` Boot-Arg

Boot-arg `force-usb-device` is recognized by `AppleUSBXHCIPort::start()`:

```
usb-drd-port-hs@(null): AppleUSBXHCIPort::start: force-usb-device set in boot-args, forcing device mode
usb-drd-port-ss@(null): AppleUSBXHCIPort::start: force-usb-device set in boot-args, forcing device mode
```

This forces the XHCI **port** into device role but does **not** override the XDCI's device tree check. The XDCI still reads `usb-device-disable=1` and refuses to activate.

### F-004: IOAccessoryManager USB Role Switching

The USB-C port role can be switched at runtime via `IOAccessoryManagerUserClient`:

- **Selector 1** = `extConfigureUSBMode` (1 scalar input)
- Successfully changed `IOAccessoryUSBModeType` from 2 (host) to 1, then to 5 after replug
- `IOAccessoryUSBConnectString` changed from "Device" (seeing other as device) to "Host" (seeing other as host = we're device)

Full dispatch table (38 selectors) mapped — see `tools/custom/xdci_switch/` for the probe tool.

### F-005: KIS Debug Channels in DFU/Revive

During a Finder revive of the other Neo in DFU mode, 8 KIS (Kernel Interface Serial) channels appeared:

```
/dev/cu.kis-120000-ch-0 through /dev/cu.kis-120000-ch-7
```

USB tree during revive:
```
AppleT8140USBXHCI
  USB2.0 Hub
    Debug USB@00120000
  Mac@00200000
AppleUSBVHCIRSM@00120000
  Mac@00121000
```

These channels are the debug serial transport that survives NMI. They only appeared during the recovery firmware boot, not from normal macOS.

### F-006: MacBook Neo USB-C Port Architecture

**Port 1 (left rear):**
- USB 3.2 Gen 2 (10 Gbps) + DisplayPort 1.4
- DFU port
- `IOAccessoryUSBModeType` = 2 (host, default)
- Full USB data: tx1=1, rx1=2

**Port 2 (left front):**
- USB 2.0 only (480 Mbps) — A18 Pro hardware limitation (single USB 3 controller)
- `IOAccessoryUSBModeType` = 4
- No DisplayPort

**Controller:** `AppleT8140USBXHCI` — single XHCI host controller
**Device controller:** `AppleT8140USBXDCI` — DWC3-based, loaded but disabled

### F-007: IOAccessoryManager User Client Dispatch Table

Full external method table extracted from kernel cache at `0xfffffe00082c8600`:

| Sel | Method | ScalarIn | StructIn | ScalarOut | StructOut |
|-----|--------|----------|----------|-----------|-----------|
| 0 | extConfigurePower | 1 | 0 | 0 | 0 |
| 1 | **extConfigureUSBMode** | **1** | 0 | 0 | 0 |
| 2 | extConfigureUSBConnectActive | 0 | 0 | 0 | 0 |
| 3 | extConfigureUSBCurrentLimitSetBase | 1 | 0 | 0 | 0 |
| 4 | extConfigureUSBCurrentLimitRestoreBase | 0 | 0 | 0 | 0 |
| 5 | extConfigureUSBCurrentLimitSetOffset | 1 | 0 | 0 | 0 |
| 6 | extConfigureUSBCurrentLimitSetMaximum | 1 | 0 | 0 | 0 |
| 7 | extConfigureUSBCurrentLimitClearMaximum | 0 | 0 | 0 | 0 |
| 8 | extConfigurePowerDuringSleep | 1 | 0 | 0 | 0 |
| 9 | extConfigureBatteryPack | 1 | 0 | 0 | 0 |
| 10 | extConfigureDetectOverride | 3 | 0 | 0 | 0 |
| 11 | extConfigureDigitalIDOverride | 0 | 6 | 0 | 0 |
| 12 | extConfigureAttachStyle | 1 | 0 | 0 | 0 |
| 13 | extConfigureAllowedFeatures | 2 | 0 | 0 | 0 |
| 14 | extConfigureDPDNConfigOverride | 4 | 0 | 0 | 0 |
| 15 | extConfigureUSBPowerIgnore | 1 | 0 | 0 | 0 |
| 16 | extCheckPinVoltage | 2 | 0 | 1 | 0 |
| 17 | extConfigurePowerLowVoltageSelect | 1 | 0 | 0 | 0 |
| 18 | extRequestAccessoryPowerOff | 0 | 0 | 0 | 0 |
| 19 | extSetGoldbond | 1 | 0 | 0 | 0 |
| 20 | extConfigureGoldbondMode | 2 | 0 | 0 | 0 |
| 21 | extRequestLdcmMeasurement | 1 | 0 | 0 | 0 |
| 22 | extGetLdcmParams | 0 | 0 | 0 | 126 |
| 23 | extSetVoltageDetected | 1 | 0 | 0 | 0 |
| 24 | extChallengeCryptoDock9Pin | 1 | 8 | 0 | 16 |
| 25 | extChallengeCryptoDock | 3 | 15 | 1 | 16 |
| 26 | extConfigureUSBPreventSourceDetection | 1 | 0 | 0 | 0 |
| 27 | extSelectEisPin | 2 | 0 | 1 | 0 |
| 28 | extGetFreePinMask | 0 | 0 | 1 | 0 |
| 29 | extLDCMGetAvailablePins | 0 | 0 | 2 | 0 |
| 30 | extSetLDCM | 2 | 0 | 2 | 0 |
| 31 | extLDCMSetLiquidDetected | 1 | 0 | 0 | 0 |
| 32 | extLDCMEnableMitigations | 1 | 0 | 0 | 0 |
| 33 | extLDCMEnableUserOverride | 1 | 0 | 0 | 0 |
| 34 | extLDCMGetMeasurementStatus | 0 | 0 | 1 | 0 |
| 35 | extLDCMSetState | 1 | 0 | 0 | 0 |
| 36 | extApplyMGIDWorkaround | 0 | 0 | 0 | 0 |
| 37 | extForcePowerGateEnable | 1 | 0 | 0 | 0 |

User client types 0-4 all open successfully. All selectors return `kIOReturnBadArgument` (need correct input args).

## Tools Created

All tools in `~/Projects/KernelProbe/`:

| Tool | Purpose |
|------|---------|
| `xdci_switch.c` | Probe IOAccessoryManager, XDCI, UVDM user clients; enumerate selectors |
| `xdci_mode.c` | Set USB-C port mode via IOAccessoryManagerUserClient selector 1 |
| `XDCIEnable.c` | Kext to patch `usb-device-disable` in device tree and trigger XDCI re-probe |
| `KernelProbe.c` | Ring buffer logging kext with kauth listeners, char device at /dev/kprobe |
| `kprobe_reader.c` | Userspace reader for KernelProbe ring buffer |

### F-008: Runtime Device Tree Patching — Partial Success

XDCIEnable kext v1 successfully patched `usb-device-disable` from `<01000000>` to `<00000000>` in IODeviceTree at runtime. Confirmed via `ioreg`. However, the XDCI re-probed and **still** reported matching disabled — it reads a **cached copy** of the flag at object offset `0x1dc`, not the live device tree.

### F-009: XDCI Disable Check — Exact Binary Location

Disassembled `AppleUSBXDCIARM::start()` in the decompressed kernel cache:

```
+0x15c (foff 0x3b2e20c): CBZ x0, ...     — null check (property exists?)
+0x160 (foff 0x3b2e210): LDR w8, [x19, #0x1dc]  — load cached disable flag from this->0x1dc
+0x164 (foff 0x3b2e214): TBZ x8, #0, 0xab32cd4   — if bit 0 clear, continue; if set, jump to error
```

**The gate instruction:** `TBZ x8, #0` at kernel cache file offset `0x3b2e214`, raw bytes `0x36005608`.

To NOP: replace `0x36005608` with `0xd503201f` (ARM64 NOP).

### F-010: `force-usb-device` Boot-Arg Side Effects

The `force-usb-device` boot-arg forces XHCI DRD ports into device mode at the port level, but:
- Does NOT override the XDCI device tree check
- Puts both USB-C ports into `IOAccessoryUSBModeType=4` / `ConnectString=N/A` state
- Prevents normal USB host enumeration — other Neo can't be seen as a device
- Must be REMOVED from boot-args for normal USB to work

**Current boot-args (working):** `-v debug=0x44 serial=3 usb=0xFFFF wdt=-1 _panicd_ip=10.10.10.22`

### F-011: Kext Loading and Approval

- Kexts with `com.research.*` bundle IDs require approval in System Settings > Privacy & Security
- Each new binary hash requires re-approval + reboot
- `spctl kext-consent disable` (from Recovery only) would bypass this
- `printf()` in kexts produces no visible output on modern macOS — must use `IOLog()` or `os_log()`
- Kext `start()` IS called with `KMOD_EXPLICIT_DECL` even without IOKitPersonalities

### F-012: XDCIEnable2 — Direct Memory Patch Approach

Built `XDCIEnable2.cpp` which finds the running `AppleUSBXDCIARM` instance via `IOService::getMatchingServices()` and directly patches the cached disable flag at object offset `0x1dc`. KASLR doesn't affect this approach — the offset is relative to the object `this` pointer, not a fixed kernel address. Kext loaded but could not confirm execution due to `printf` being silent. Device tree remained `<01000000>` suggesting `start()` may not have executed the IOKit API calls (needs investigation with `IOLog`).

## Tools Created

All tools in `~/Projects/KernelProbe/` and copied to `~/code/apple-vuln-research/tools/custom/xdci-usb-device-mode/`:

| Tool | Purpose |
|------|---------|
| `xdci_switch.c` | Probe IOAccessoryManager, XDCI, UVDM user clients; enumerate selectors |
| `xdci_mode.c` | Set USB-C port mode via IOAccessoryManagerUserClient selector 1 |
| `XDCIEnable.c` | Kext v1: patch device tree `usb-device-disable` and trigger XDCI re-probe |
| `XDCIEnable2.cpp` | Kext v2: direct memory patch of XDCI instance cached flag at offset 0x1dc |
| `KernelProbe.c` | Ring buffer logging kext with kauth listeners, char device at /dev/kprobe |
| `kprobe_reader.c` | Userspace reader for KernelProbe ring buffer |

## Next Steps (Pick Up Here)

### Priority 1: Binary patch the kernel cache (most direct)
1. Boot into Recovery OS
2. Decompress the kernel cache: `ipsw kernel dec <kernelcache> -o /tmp/kc`
3. Patch file offset `0x3b2e214`: change `0x36005608` (TBZ x8,#0) to `0xd503201f` (NOP)
4. Re-compress and install: `kmutil configure-boot --custom-boot-object <patched> --volume /`
5. Reboot — XDCI should activate, connect USB-C cable, check for KIS channels

### Priority 2: Fix the kext approach (if kernel cache patch fails)
1. Replace all `printf()` with `IOLog()` in XDCIEnable2.cpp
2. Add a sysctl node to confirm `start()` executed
3. Verify `IOService::getMatchingServices("AppleUSBXDCIARM")` returns the instance
4. If the XDCI instance isn't findable via matching (because matching was disabled), walk `gIOServicePlane` directly

### Priority 3: Alternative — gadget function kext
- Write a kext that implements `IOUSBDeviceController` directly
- Register a USB serial gadget function
- Bypass the XDCI matching entirely by talking to the DWC3 hardware registers

## Related Findings

- ThinkPad xDCI enablement reference: https://xairy.io/articles/thinkpad-xdci
- Similar approach (BIOS/firmware property gating device mode), but Intel uses PMC registers while Apple uses device tree properties set by iBoot
- Apple's `IOUSBDeviceFamily` kext framework supports device mode — the API exists, just gated by the device tree flag

## DFU Device Details

```
SDOM:01 CPID:0022 BDID:0000000064814000
ECID:684D46F92EE61A6D CPFM:03 SCEP:00
CPRV:1A3 PREV:0A SYSI:8000000000010000 BFLG:0002
```

- CPFM:03 = production fused
- CPID:0022 = A18 Pro
- idVendor:1452 (Apple), idProduct:61460
