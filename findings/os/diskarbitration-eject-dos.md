# DiskArbitration Eject DoS — Impact Characterization

## Date: 2026-03-15
## Phase: 36.2
## Component: DiskArbitration.framework, diskutil
## Severity: MEDIUM (DoS on removable/virtual media only)
## Builds on: Phase 33.4

---

## Summary

Unprivileged processes (UID 501) can eject DMG disk images and removable media via `diskutil eject` or DiskArbitration API without any authorization. System volumes (APFS internal) are properly protected against eject/unmount.

## E2E Validation Results

### What CAN be ejected from unprivileged

| Target | Method | Result |
|--------|--------|--------|
| Mounted DMG (own process) | `diskutil eject /Volumes/X` | **SUCCESS** — volume immediately gone |
| Mounted DMG (cross-process) | child process `diskutil eject` | **SUCCESS** — can eject DMGs mounted by any process |
| DMG with open file handles | `diskutil eject` while cat in progress | **SUCCESS** — cat completes, disk ejected |
| DMG with pending writes | Write file then immediately eject | **SUCCESS** — file written, then ejected |

### What CANNOT be ejected

| Target | Method | Result |
|--------|--------|--------|
| System root `/` | `diskutil unmount /` | **FAILED** — "failed to unmount" |
| Data volume | `diskutil eject /Volumes/Data` | **FAILED** — "Failed to find disk" |
| Internal APFS partitions | DADiskEject API | All internal disks: `ejectable=NO` |

### Disk Classification

All 20 internal disk entries show `ejectable=NO` with `protocol=Apple Fabric`:
- disk0 (physical SSD), disk0s1-3 (GUID partitions)
- disk1 (ISC container), disk1s1-4 (iSCPreboot, xART, Hardware, Recovery)
- disk2 (Recovery container), disk2s1-2
- disk3 (Main APFS container), disk3s1-6 (Macintosh HD, Preboot, Recovery, Update, VM, Data)

Only `protocol=Virtual Interface` (DMG) disks show `ejectable=YES`.

### DADiskEject vs diskutil

- **DADiskEject API**: Returns `0xc010` (kDAReturnBusy) when calling process holds handles to the disk. Works for external callers.
- **diskutil eject**: Always succeeds from UID 501, even from child processes and with open file handles.
- **diskutil** is the more reliable attack vector (shell command, not API).

## Attack Scenarios

### 1. Developer Tool Disruption
```bash
# Xcode downloads Xcode.dmg → mounts → eject before install completes
diskutil eject /Volumes/Xcode_15.4
# User has to re-download
```

### 2. Application Disruption
```bash
# Any app running from a DMG can be killed by ejecting its volume
diskutil eject /Volumes/AppName
# App crashes with SIGBUS (unmapped memory)
```

### 3. Data Loss on Writable DMGs
```bash
# User is editing files in a writable DMG
# Attacker ejects mid-write
diskutil eject /Volumes/WorkDisk
# Pending writes may be lost (OS usually flushes first)
```

### 4. Continuous Eject DoS Loop
```bash
# Monitor for new mounts and immediately eject
while true; do
    mount | grep "/Volumes/" | grep -v "Macintosh" | awk '{print $3}' | \
    while read vol; do diskutil eject "$vol" 2>/dev/null; done
    sleep 1
done
```

## Limitations

- Internal APFS volumes protected: `ejectable=NO` enforced at hardware level
- System root unmount blocked even from UID 501
- No external USB/Thunderbolt drives connected for testing (characterization incomplete)
- Network mounts (NFS/SMB/AFP) not tested (none currently mounted)

## Cross-Platform Applicability

- **macOS**: YES, all versions. diskutil and DiskArbitration are macOS-only.
- **iOS/iPadOS**: NO, no external disk support via this API.

## Artifacts

- Characterization tool: `tools/custom/da-probe/da_eject_characterize.m`
- Disk inventory: `artifacts/da-eject/disk-inventory.txt`
- Results: `artifacts/da-eject/eject-characterization.txt`
