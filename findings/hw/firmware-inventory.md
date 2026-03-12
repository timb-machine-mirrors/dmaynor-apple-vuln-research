# Phase 1.3: Firmware Inventory — A18 Pro (MacBook Neo)

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26.3.2 (25D2140)

---

## Summary

Comprehensive firmware inventory across all major subsystems. Key surprise: the WiFi/Bluetooth chipset is **MediaTek MT7932** (not Broadcom as the device tree compatible string suggests). The NVMe uses a Sandisk TLC controller. All coprocessors run Apple's RTKit RTOS via ASCWrap-v6 mailbox interface, but individual RTKit version strings are not exposed to userspace.

---

## 1. System Firmware (iBoot)

| Property | Value |
|----------|-------|
| **iBoot Version** | **13822.81.10** |
| Boot Mode | Normal |
| Single-Stage Boot | Yes (`single-stage-boot` = 1) |
| Boot Type | local |
| Kernel | xnu-12377.91.3~2/RELEASE_ARM64_T8140 |
| OS Build | 25D2140 |
| macOS Version | 26.3.2 (Tahoe) |

**Boot breadcrumbs decode** (from NVRAM `boot-breadcrumbs`):
The boot chain loads firmware in sequence: `rsm3` → `ibtt` → `avef` → `ispf` → `gfxf` → `rtsc` → `rspt` → `pmpf` → `rdtr` → `rdsk` → `rkrn` → DONE

This reveals the **firmware load order**:
1. RSM3 (Reset Manager 3)
2. iBoot trampoline
3. AVE firmware (video encoder)
4. ISP firmware (camera)
5. GFX firmware (GPU) — sub-stage `b100`
6. RTSC (RTKit secure channel?)
7. RSPT (Reset path?)
8. PMP firmware (performance monitor)
9. RDTR (restore/recovery)
10. RDSK (RAM disk)
11. RKRN (restore kernel → main kernel)

**Security notes:** Single-stage boot means iBoot loads the kernel directly (no intermediate bootloader). iBoot version 13822.81.10 — the 13822 base is consistent with macOS 26.x builds.

---

## 2. Coprocessor Firmware (RTKit/ASCWrap)

All coprocessors use `iop,ascwrap-v6` mailbox interface (Apple Silicon Coprocessor wrap v6). Individual firmware versions are not directly exposed via IORegistry to unprivileged userspace.

| Coprocessor | Role | Interface | FW Loaded | Notes |
|-------------|------|-----------|-----------|-------|
| SEP | Secure Enclave | iop-sep,ascwrap-v6 | At boot | `sepfw-booted`=1, `sepfw-loaded`=1, SIKA support |
| AOP | Always-On | iop,ascwrap-v6 | At boot | Always-on power, mic access |
| AOP2 | Always-On #2 | iop,ascwrap-v6 | At boot | Second AOP instance |
| DCP | Display | iop,ascwrap-v6 | At boot | HDCP support via SEP |
| SMC | Sys Mgmt | iop,ascwrap-v6 | At boot | Power/thermal management |
| MTP | Multi-Touch | iop,ascwrap-v6 | At boot | Trackpad controller |
| ANE | Neural Engine | ane,t8132exclave | Pre-loaded | Exclave-native |
| ISP | Camera | isp,isp-generic-ex | Pre-loaded | Exclave-native, loaded in boot chain |
| GPU | Graphics | gpu,t8140 | In boot chain | Loaded as `gfxf` stage |

**Note:** SEP firmware version is not readable without deeper access. On previous research, SEP firmware versions track iBoot base versions but with separate build numbers.

---

## 3. WiFi — MediaTek MT7932

| Property | Value |
|----------|-------|
| **Chipset** | MediaTek MT7932 (PCI 14c3:7932) |
| **Firmware** | MTK_driverkit-290.14 |
| **Build Date** | Mar 6 2026 19:03:09 |
| **Driver** | com.apple.AppleSunriseWLAN (DriverKit) |
| **DT Compatible** | `wlan-pcie,bcm4387`, `wlan-pcie,bcm` |
| **PHY Modes** | 802.11 a/b/g/n/ac/ax |
| **6 GHz Support** | Yes (WiFi 6E, channels 1-233) |
| **AirDrop** | Supported |
| **Wake on Wireless** | Supported |
| **Locale** | FCC |

**CRITICAL FINDING:** The device tree lists `compatible = wlan-pcie,bcm4387` but the actual hardware is **MediaTek MT7932** (vendor ID 0x14C3). This is Apple's first use of MediaTek WiFi in a Mac laptop. The BCM-compatible string is used for driver matching backwards compatibility.

The driver is `AppleSunriseWLAN` — "Sunrise" being the Apple codename for the MediaTek WiFi driver. This is a DriverKit (userspace) driver, not a kernel extension.

**Security implications:**
- New WiFi chipset = new attack surface, potentially less hardened than Broadcom
- MediaTek WiFi has had notable vulnerabilities (CVE-2020-0069, MediaTek-SU, etc.)
- DriverKit execution provides some isolation vs kernel kext
- The `pcie-throttle-firmware-load` flag suggests firmware is loaded over PCIe
- Debug UART interface present: `wlan-debug` TTY

---

## 4. Bluetooth — MediaTek MT7932

| Property | Value |
|----------|-------|
| **Chipset** | MTK_7932 |
| **HCI Revision** | 0914 |
| **LMP Subversion** | 5101 |
| **Vendor ID** | 0x004C (Apple) |
| **BLE 2.0** | Supported (`bluetooth-lea2` = 1) |
| **Firmware File** | `MT7932_PTB_IzubaA_0.1.0.0_20251021141303.ptx` |

**Notes:**
- "IzubaA" in the firmware filename is likely the board/product codename for MacBook Neo's BT configuration
- Combined WiFi/BT chip (MT7932) — common MediaTek combo part
- BLE Audio (LEA2) support confirms Bluetooth 5.3+ capability
- Vendor ID is Apple (0x004C) despite MediaTek silicon — Apple rebrands

---

## 5. NVMe Storage

| Property | Value |
|----------|-------|
| **Model** | APPLE SSD AP0512Z |
| **Capacity** | 500.28 GB (512GB class) |
| **Firmware Version** | **2914.80.** |
| **Controller** | Apple SSD Controller |
| **NAND Vendor** | Sandisk |
| **NAND Chip ID** | S5E |
| **NAND Type** | TLC 3D Gen5 2-plane 512GB |
| **MSP Version** | 4.12.2.0.0.0 |
| **Page Size** | 16384 bytes |
| **Encryption** | AES-XTS |
| **TRIM** | Supported |
| **S.M.A.R.T.** | Verified |

**Storage layout:**
- `disk0s1` — iSCPreboot (576.7 MB, Apple_APFS_ISC)
- `disk0s2` — Macintosh HD (494.33 GB, Apple_APFS)
- `disk0s3` — Recovery (5.37 GB, Apple_APFS_Recovery)

**Security notes:** Apple NVMe controller (ANS) with hardware AES-XTS encryption. The SART (Secure ART) module provides additional DMA isolation for NVMe. MSP firmware manages the NAND flash translation layer.

---

## 6. Display — DP855 TCON

| Property | Value |
|----------|-------|
| **TCON Type** | DP855 |
| **Firmware Version** | 0x012C (300 decimal) |
| **Bundle Version** | 0x1309 (4873 decimal) |
| **Security Level** | 3 |
| **Production Status** | Yes |

The TCON (Timing Controller) firmware controls the display panel. Security level 3 is the highest production level.

---

## 7. USB-C / Thunderbolt

| Property | Value |
|----------|-------|
| **USB DRD** | usb-drd,t8140 |
| **ATC PHY** | atc-phy,t8130 |
| **Port 0 FW Version** | 0x0099, rev 0x0E |
| **Port 1 FW Version** | 0x0099, rev 0x0F |
| **Ports** | 2 (USB-C) |

USB-C controller firmware versions from NVRAM (`usbc,version,rid0/rid1`). Both ports running version 0x99.

---

## 8. WPAN (Thread/802.15.4)

WPAN firmware files present on disk (BCM4388-based), suggesting Thread networking support is available at the OS level even though MacBook Neo may not have dedicated WPAN hardware. These are likely for HomePod/Apple TV compatibility in the universal macOS build.

---

## 9. Multitouch Firmware

Config files found:
- `J132.mtprops` — likely MacBook Pro 13" (2020)
- `J213.mtprops` — likely MacBook Pro 16" (2019)
- `J680.mtprops` — likely MacBook Air M3 or similar
- `J780.mtprops` — possibly MacBook Neo related board

No J700-specific config file found — the MacBook Neo (J700AP) may use one of the generic configs or load MTP firmware from the boot chain.

---

## 10. Firmware Files on Disk

| Directory | Contents | Count |
|-----------|----------|-------|
| `/usr/share/firmware/bluetooth/` | BT firmware for BCM4378/4387/4388 + MT7932 | ~20 files |
| `/usr/share/firmware/wifi/` | WiFi firmware for BCM4378/4387/4388 + MTK | ~100+ files |
| `/usr/share/firmware/multitouch/` | MTP config props | 4 files |
| `/usr/share/firmware/isp/` | ISP firmware | Empty (loaded from boot chain) |
| `/usr/share/firmware/hidfw/` | HID firmware | Empty |
| `/usr/share/firmware/wpan/` | Thread/802.15.4 firmware | ~60 files |

**Note:** ISP and HID firmware directories are empty — these firmwares are loaded earlier in the boot chain (as confirmed by boot breadcrumbs showing `ispf` loaded before kernel).

---

## 11. Firmware Load Architecture

```
Boot Chain (from boot-breadcrumbs):
┌─────────────┐
│   iBoot      │  13822.81.10
│  (stage 1)   │
└──────┬───────┘
       │
       ├── RSM3 (Reset Manager)
       ├── AVE firmware (Video Encoder)
       ├── ISP firmware (Camera)
       ├── GFX firmware (GPU)
       ├── PMP firmware (Performance Monitor)
       │
       └── XNU Kernel (xnu-12377.91.3~2)
           │
           ├── SEP firmware (via sepfw-load-at-boot)
           ├── AOP firmware (via ascwrap-v6)
           ├── AOP2 firmware
           ├── DCP firmware
           ├── SMC firmware
           ├── MTP firmware
           ├── ANE firmware (Exclave, pre-loaded)
           │
           └── Userspace
               ├── WiFi firmware (MTK_driverkit-290.14, via DriverKit)
               └── Bluetooth firmware (MT7932, via DriverKit)
```

---

## 12. Security Attack Surface Notes

1. **MediaTek WiFi/BT is new territory for Mac** — less battle-tested than Broadcom. The DriverKit isolation helps but PCIe DMA is still a concern.
2. **WiFi debug UART** (`wlan-debug`) — potential debug interface if accessible
3. **Boot chain firmware order** reveals which coprocessors are trusted earliest
4. **ISP firmware loaded in boot chain** — not updatable from userspace, but also harder to attack
5. **NVMe AES-XTS** — hardware encryption, key management through SEP
6. **No RTKit version strings exposed** — makes fingerprinting coprocessor firmware harder (defense in depth)

---

## Artifacts

| File | Description |
|------|-------------|
| findings/hw/firmware-inventory.md | This document |
| artifacts/device-tree/chosen-node.txt | Boot security properties (from Phase 1.2) |
