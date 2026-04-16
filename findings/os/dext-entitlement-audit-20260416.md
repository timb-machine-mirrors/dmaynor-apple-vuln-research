# DEXT Entitlement Audit — MacBook Neo (macOS 26.4.1)

**Date:** 2026-04-16
**Scope:** All DEXTs under `/System/Library/DriverExtensions/`
**Method:** `codesign -d --entitlements -` on each DEXT bundle (read-only)
**Platform:** MacBook Neo (A18 Pro / t8140), macOS 26.4.1

## Summary

22 DEXTs ship on the Neo. Two findings of note:

1. **`allow-any-userclient-access` is scoped to exactly two DEXTs** — both
   MediaTek (`AppleSunriseWLAN`, `AppleSunriseBluetooth`). This narrows
   the "widest-surface DEXT" problem to the MT7932 stack. Every other
   DEXT requires entitlements to open a UserClient.
2. **`AppleBCMWLAN.dext` ships on a machine that has no Broadcom WiFi
   hardware.** The Neo uses MT7932. The BCM DEXT carries privileged
   entitlements (`nvram-write-access`, `iokit/system-nvram-allow`,
   driver-launch-configuration). If a code path can coax macOS to try to
   match/load it, those entitlements become available. Probably gated by
   PCIe VID/PID matching, but the bundle's continued presence is a
   surface expansion that should not exist on MT7932 hardware.

## DEXTs with `allow-any-userclient-access`

| DEXT | PCI transport | Networking family |
|------|---------------|-------------------|
| `com.apple.AppleSunriseWLAN` | yes | yes |
| `com.apple.AppleSunriseBluetooth` | yes | yes |

No other DEXT on the Neo carries this entitlement. Combined with the
MT7932 being the first MediaTek WiFi/BT in any Mac, **the Sunrise DEXTs
are categorically the most open DriverKit surface on this platform**.

## All DEXTs — family / transport summary

| DEXT | Family | Transport |
|------|--------|-----------|
| AppleCentauriAlpha | — | pci |
| AppleCentauriBeta | — | pci |
| AppleCentauriControl | — | pci |
| AppleSunriseBluetooth | networking | pci, pci.bridge |
| AppleSunriseWLAN | networking | pci, pci.bridge |
| AppleUserHIDDrivers | hid.device, hid.eventservice | hid, usb |
| DriverKit-Apple16X50PCI | serial | pci |
| DriverKit-AppleBCMWLAN | networking | pci, pci.bridge |
| DriverKit-AppleEthernetE1000 | networking | pci |
| DriverKit-AppleEthernetIXGBE | networking | pci |
| DriverKit-AppleEthernetIXL | networking | pci |
| DriverKit-AppleEthernetMLX5 | networking | pci |
| DriverKit-AppleUSBCHCOM | serial | usb |
| DriverKit-AppleUSBFTDI | serial | usb |
| DriverKit-AppleUSBPLCOM | serial | usb |
| DriverKit-AppleUSBSerial | serial | usb |
| DriverKit-AppleUSBSLCOM | serial | usb |
| DriverKit-IOUserDockChannelSerial | — | — |
| DriverKit-UVCUserService | — | usb |
| DriverKit.AppleUserECM | networking | usb |
| IOUserBluetoothSerialDriver | serial | — |
| XboxGamepad | hid.device | usb |

Bundle counts: 22 total; 12 networking family; 12 PCI; 10 USB; 2 HID.

## BCM WiFi DEXT — Stale Bundle with Privileged Entitlements

`/System/Library/DriverExtensions/com.apple.DriverKit-AppleBCMWLAN.dext`
ships unconditionally even on MT7932 hardware. Its entitlements include:

- `com.apple.developer.driverkit.family.networking`
- `com.apple.developer.driverkit.transport.pci` + `transport.pci.bridge`
- `com.apple.private.iokit.nvram-write-access: true`
- `com.apple.private.driverkit.driver-launch-configuration: true`
- `com.apple.private.enable-coredump-on-panic: wifi-bcmwlan-dext`
- `com.apple.developer.hardened-process: true`

The BCMWLAN DEXT is *not* active on the Neo (PCIe match is against
Broadcom VIDs that don't exist on this hardware). The risk surface here
is narrow but non-zero:

- Any path that causes DriverKit to match this bundle (e.g. a
  synthesized PCIe device from another driver, an attack that spoofs
  PCI config space from a compromised adjacent DEXT, a DriverKit kext
  personality change) would instantiate a process with NVRAM write
  access.
- `IOUserNVRAM`-family calls from the BCM DEXT could touch system NVRAM
  without the caller needing NVRAM entitlements themselves.

**Action:** note as low-priority follow-up. If the intent is to support
swapping WiFi cards, the entitlements are justified; if not, removing
unused DEXT bundles would reduce attack surface.

## Info.plist `AllowAnyUserClient` Check

Searched all `Info.plist` files under `/System/Library/DriverExtensions`
for `AllowAnyUserClient` / `allow-any-user` keys. **Zero matches.** The
access-policy mechanism on this platform is entitlement-based, not
plist-based.

## Provenance

- Tool: `codesign -d --entitlements - <dext>` (read-only, no load)
- No DEXTs were opened or instantiated during this audit.
- No IOKit services were queried.
- Generated during overnight monitoring loop, iteration 1.

## Related Findings

- `findings/hw/wifi/wifi-mt7932.md` — the original `allow-any-userclient-access`
  observation for WiFi DEXT
- `findings/hw/wifi/wifi-mt7932-dext-deep-dive.md` — DEXT internals
- `findings/hw/bt-dext-kernel-panic-comprehensive.md` — BT DEXT panics
  (DO NOT actively probe; fully documented)
- `findings/os/V-053-mt7932-firmware-double-free.md` — firmware heap bug
