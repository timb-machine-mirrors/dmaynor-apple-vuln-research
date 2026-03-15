# system_profiler Sensitive Data Leak — No Permissions Required

## Date: 2026-03-15
## Phase: 34.1
## Component: system_profiler, SystemInformation.framework
## Severity: MEDIUM-HIGH (comprehensive device fingerprint + privacy leaks without any permission)

---

## Summary

`system_profiler` can be invoked by any unprivileged process to extract extensive device, network, and peripheral information **without any TCC permission, entitlement, or user consent**. Combined data provides a unique device fingerprint and leaks privacy-sensitive information including serial numbers, BT device inventory, firewall rules, battery data, and installed application inventory.

## Data Leaked by Category

### Identity & Hardware (SPHardwareDataType)
| Field | Value | Sensitivity |
|---|---|---|
| Serial Number | HYW7T4VR7Y | **HIGH** — unique device ID |
| Hardware UUID | C3F96F7D-068E-5278-8FC2-017FEEF14979 | **HIGH** — persistent identifier |
| Provisioning UDID | 00008140-001A350A220B001C | **HIGH** — device enrollment ID |
| Model Number | MHFG4LL/A | Medium — SKU identification |
| Chip | Apple A18 Pro | Low |
| Activation Lock | Enabled | Low |
| Firmware Version | 13822.81.10 | Low |

### Network & Bluetooth (SPBluetoothDataType, SPAirPortDataType, SPNetworkDataType)
| Field | Value | Sensitivity |
|---|---|---|
| WiFi MAC | 10:a1:da:29:ca:f0 | **HIGH** — bypasses MAC randomization |
| BT MAC | 10:A1:DA:21:B3:8C | **HIGH** — persistent identifier |
| 8 BT device MACs | DC:95:66:06:DF:16, CC:60:23:41:90:FE, etc | **HIGH** — tracks other devices |
| BT device names | "David's Apple Watch", "David's iPad", etc | **HIGH** — PII |
| AirPods serial | LN25N4G4CJ | **HIGH** — unique device ID |
| AirPods firmware | 5E135 | Low |
| IP address | 192.168.0.93 | Medium |
| WiFi channel/PHY | 149 (5GHz), 802.11ax | Low |
| Firewall mode | "Allow all incoming connections" | **HIGH** — security posture |
| Firewall apps | 7 allowed services listed | Medium |

### Storage & NVMe (SPNVMeDataType, SPStorageDataType)
| Field | Value | Sensitivity |
|---|---|---|
| SSD serial | 0ba02c42c495041e | Medium — device fingerprint |
| SSD model | APPLE SSD AP0512Z | Low |
| SSD firmware | 2914.80. | Low |
| All volume UUIDs | 14 unique UUIDs | Medium |
| Free space | 342.76 GB | Low |

### Battery & Power (SPPowerDataType)
| Field | Value | Sensitivity |
|---|---|---|
| Battery serial | FQ1HNS010MX0000XBG | Medium — device fingerprint |
| Battery model | SN7038 | Low |
| Manufacture date | Dec 2025 | Low |
| First use date | Mar 2026 | Medium — purchase timing |
| Cycle count | 3 | Low |
| Charge state | 1% | Low |

### Secure Element / Apple Pay (SPSecureElementDataType)
| Field | Value | Sensitivity |
|---|---|---|
| Platform ID | N5E00000015D0000 | Medium |
| SEID | 044954BBD929900... | Medium — NFC payment ID |
| JCOP OS | 21.05 | Low |
| SE hardware | 0x00000018 | Low |
| SE firmware | 0x82350500 | Low |

### Software & System (SPSoftwareDataType, SPApplicationsDataType)
| Field | Value | Sensitivity |
|---|---|---|
| OS version | macOS 26.3.2 (25D2140) | Low |
| Computer name | David's MacBook | **HIGH** — PII |
| User name | David Maynor (dmaynor) | **HIGH** — PII |
| Uptime | 1 day, 21 hours | Low |
| Installed apps | **324 applications** | **HIGH** — behavioral profile |
| Install history | Dates + sources | Medium |

### Camera (SPCameraDataType)
| Field | Value | Sensitivity |
|---|---|---|
| Camera UID | 6C707041-05AC-0011-0005-000000000001 | Low |

### Kext/Extensions (SPExtensionsDataType)
| Field | Value | Sensitivity |
|---|---|---|
| Load addresses | 18446741874810964000, etc | Medium — kASLR leak candidates |
| All loaded kexts | ~250 with versions | Low |

### Memory (SPMemoryDataType)
| Field | Value | Sensitivity |
|---|---|---|
| RAM size/type | 8 GB LPDDR5 | Low |
| Manufacturer | Hynix | Low |

## Combined Fingerprint

The combination of:
- Hardware UUID + Serial Number + UDID
- WiFi MAC + BT MAC + SSD serial + Battery serial
- 14 volume UUIDs
- 8 paired BT device MACs
- 324 installed applications

...provides a **globally unique, persistent device fingerprint** that survives app reinstalls, browser clearing, and MAC randomization. No single permission or TCC consent is required.

## Cross-Platform
- **macOS**: YES — system_profiler is macOS-only
- **iOS**: NO — no system_profiler, but similar data accessible via UIDevice

## Artifacts
- Full audit results: artifacts/system-profiler-probe/
