# MacBook Neo #2 — Baseline State

**Date:** 2026-04-19
**Role:** Sacrificial unit — designated for destructive research, hardware disassembly, risky probing

## Hardware Identity

| Field | Value |
|-------|-------|
| Model Name | MacBook Neo |
| Model Identifier | Mac17,5 |
| Model Number | MHFD4LL/A |
| Chip | Apple A18 Pro (t8140) |
| Cores | 6 (2 Performance + 4 Efficiency) |
| Memory | 8 GB |
| Serial Number | G6LRQQHGX7 |
| Hardware UUID | 6A03FF7B-50D8-5166-912C-371974A440E9 |
| Provisioning UDID | 00008140-000159C61E08801C |
| Activation Lock | Enabled |
| System Firmware | 18000.101.7 |
| OS Loader | 18000.101.7 |

## Software State

| Field | Value |
|-------|-------|
| macOS Version | 26.4.1 (25E253) |
| Kernel | Darwin 25.4.0 (xnu-12377.101.15~1/RELEASE_ARM64_T8140) |
| SIP | Enabled |
| Boot Args | (none set) |
| Boot Mode | Normal |
| Boot Volume | Macintosh HD |
| Secure Virtual Memory | Enabled |
| Computer Name | David's MacBook |

## Storage

| Field | Value |
|-------|-------|
| Device | APPLE SSD AP0256Z |
| Protocol | Apple Fabric |
| Capacity | 245.05 GB (251.0 GB raw) |
| Free | 176.93 GB |
| File System | APFS |
| S.M.A.R.T. | Verified |

### Disk Layout

```
disk0 (internal, 251.0 GB):
  disk0s1  Apple_APFS_ISC    576.7 MB
  disk0s2  Apple_APFS        245.1 GB  → Container disk3
  disk0s3  Apple_APFS_Recovery 5.4 GB

disk3 (APFS container, 245.1 GB):
  disk3s1  Macintosh HD       12.5 GB
  disk3s2  Preboot             7.3 GB
  disk3s3  Recovery            1.6 GB
  disk3s5  Data               46.6 GB
  disk3s6  VM                 20.5 KB
```

## Network

| Interface | Type | Details |
|-----------|------|---------|
| en0 | Wi-Fi (AirPort) | 10.10.10.85 via DHCP (post-26.4.1 update) |
| en1 | Ethernet | DHCP (no link at baseline) |

## Comparison to Primary Neo

Both units are identical hardware (Mac17,5, A18 Pro t8140, 8 GB, 256 GB SSD).

| Property | Neo #1 (Primary) | Neo #2 (Sacrificial) |
|----------|-------------------|----------------------|
| Serial | (see primary baseline) | G6LRQQHGX7 |
| macOS | 26.4.1 (25E253) | 26.4.1 (25E253) |
| Kernel | xnu-12377.101.15~1 | xnu-12377.101.15~1 |
| Firmware | 18000.101.7 | 18000.101.7 |
| SIP | Enabled | Enabled |
| Role | Safe research only | Destructive/hardware OK |

## Research Authorization

This unit is expendable. Approved for:
- Hardware disassembly and board-level inspection
- JTAG probing (Tigard, Bus Pirate)
- SIP disable and boot-arg experiments
- Firmware writes (MT7932, other coprocessors)
- AMFI/TXM probing (sel 16 and beyond)
- Any experiment with brick risk
