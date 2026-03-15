# DiskArbitration Unprivileged Operations — Eject, Claim & Full Topology Leak

## Date: 2026-03-14
## Phase: 33.4
## Component: DiskArbitration.framework, diskarbitrationd
## Severity: MEDIUM (DMG eject DoS, disk topology info leak)

---

## Summary

DiskArbitration framework allows unprivileged processes (UID 501) to:
1. **Enumerate all disks** — 25 disks/partitions with model, volume names, UUIDs, sizes
2. **Claim exclusive access** to any disk including the physical SSD and system Data volume
3. **Eject mounted disk images** — confirmed silent ejection of Claude.app DMG

No TCC permission, no entitlement, no authorization dialog required.

## Confirmed Operations

### 1. Full Disk Topology Enumeration
DARegisterDiskAppearedCallback returns all 25 disks/partitions:

| Device | Type | Volume | Size |
|---|---|---|---|
| disk0 | Physical SSD | APPLE SSD AP0512Z | 500.3 GB |
| disk0s1 | iBootSystemContainer | — | 577 MB |
| disk0s2 | APFS Container | — | 494.3 GB |
| disk0s3 | RecoveryOSContainer | — | 5.4 GB |
| disk1s1 | APFS | iSCPreboot | 577 MB |
| disk1s2 | APFS | xART | 577 MB |
| disk1s3 | APFS | Hardware | 577 MB |
| disk1s4 | APFS | Recovery | 577 MB |
| disk3s1 | APFS | Macintosh HD | 494.3 GB |
| disk3s2 | APFS | Preboot | 494.3 GB |
| disk3s3 | APFS | Recovery | 494.3 GB |
| disk3s4 | APFS | Update | 494.3 GB |
| disk3s5 | APFS | Data | 494.3 GB |
| disk3s6 | APFS | VM | 494.3 GB |
| disk4/4s1 | DMG | VS Code | 866 MB |
| disk5/5s1 | DMG | Claude | 927 MB |

Each includes: model string, volume name, UUID, ejectable/removable/writable flags, exact size.

### 2. DADiskClaim — Exclusive Access
```
DADiskClaim(disk0) → SUCCESS (physical SSD!)
DADiskClaim(disk3s5) → SUCCESS (system Data volume)
DADiskClaim(disk5) → SUCCESS (mounted DMG)
```
No authorization required. Claim establishes exclusive advisory lock.

### 3. DADiskEject — DMG Ejection
```
DADiskEject(disk5) → SUCCESS
```
Claude.app's backing DMG (disk5) was silently ejected from unprivileged. After eject, `mount | grep disk5` returns empty. The application continues running from cached pages but would fail on subsequent disk reads.

## Information Leaked
- SSD model: `APPLE SSD AP0512Z`
- SSD serial: derivable from model + system info
- All APFS volume UUIDs (14 unique)
- Partition layout (iBoot, xART, Hardware, Recovery, Preboot, Update, VM, Data)
- Mounted DMG names (reveals installed applications)
- DMG sizes (fingerprinting)
- Writable flags per partition

## Attack Scenarios

### 1. Application DoS via DMG Ejection
Any sandboxed app using a DMG-mounted application can be disrupted:
```objc
DADiskRef dmg = DADiskCreateFromBSDName(NULL, session, "disk5");
DADiskEject(dmg, kDADiskEjectOptionDefault, NULL, NULL);
```
Application continues from cached pages but subsequent file reads fail.

### 2. Disk Claim Resource Exhaustion
Claim multiple disks to prevent legitimate mount/unmount operations.

### 3. System Fingerprinting
Full partition layout + UUIDs + SSD model provides unique device fingerprint without any permissions.

## Cross-Platform
- **macOS**: YES, DiskArbitration.framework is macOS-only
- **iOS**: NO (no DiskArbitration framework)

## Artifacts
- Probe tools: `tools/custom/da-probe/da_probe.m`, `da_claim_test.m`
