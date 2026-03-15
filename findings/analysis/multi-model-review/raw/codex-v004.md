OpenAI Codex v0.114.0 (research preview)
--------
workdir: /Users/dmaynor/code/apple-vuln-research
model: gpt-5.4
provider: openai
approval: never
sandbox: read-only
reasoning effort: none
reasoning summaries: none
session id: 019cf2a3-0615-7192-9eb1-680815463df3
--------
user
You are reviewing an Apple Silicon vulnerability finding for a security research campaign. For this finding, answer:
1. Is the severity rating correct? If not, what should it be and why?
2. Is the PoC sufficient for a vendor (Apple) report? What's missing?
3. What is missing from the analysis?
4. Would you report this to Apple? Why or why not?
Be specific and actionable. Keep response under 500 words.

FINDING:
# BT SendImage Firmware Upload State Machine — Static RE Analysis

**Date:** 2026-03-13
**Target:** AppleSunriseBluetooth.arm64e (MediaTek MT7932 Bluetooth DEXT)
**Method:** Static RE via otool disassembly (active probing BLOCKED — kernel panic risk)
**Binary:** `artifacts/bt-dext-re/AppleSunriseBluetooth.arm64e` (556KB)

## Summary

Complete firmware upload state machine mapped from SendImage selector through to hardware DMA. The path has **3 gating checks** (all bypassable from userspace) and **zero firmware signature validation**. The assertion crash that causes kernel panics occurs deep in the firmware loading protocol, not at the entry point.

## State Machine: SendImage → Hardware DMA

```
SendImage (selector 7, 0x100009774)
    │
    ├─ Check 1: _gDriver == NULL?
    │   └─ YES → early return (cold path, assertion on NULL — crash vector #1)
    │
    ├─ Check 2: Power state == OFF?
    │   └─ YES → return 0xe00002e3 (kIOReturnNotReady)
    │
    ├─ Check 3: HAL in SoC Reset?
    │   └─ YES → return 0xe00002e9 (kIOReturnTimeout)
    │
    ├─ IOMemoryDescriptor::CreateMapping(structureInput)
    │   └─ Maps user data into kernel VA (no size limit, structInputSize=0xFFFFFFFF)
    │
    ├─ Store address + length in driver ivars:
    │   *(ivars + 0x8) = mapped_address
    │   *(ivars + 0x10) = mapped_length
    │
    ├─ _fw_img_download()  [trampoline at 0x1000228d4]
    │   └─ b _btmtk_initiate_fw_download  [0x100028a7c]
    │       │
    │       ├─ Check 4: g_sbdev == NULL?
    │       │   └─ YES → log "g_sbdev NULL, bail out", return -22
    │       │
    │       ├─ Check 5: chip_state == 0x9 (RESET)?
    │       │   └─ NO → log "Not in RESET state, bailout FW download", return -22
    │       │   └─ YES → proceed to _btmtk_reset_waker_main
    │       │
    │       └─ _btmtk_reset_waker_main(g_sbdev)  [0x10001ec9c]
    │           │
    │           ├─ btmtk_get_chip_state() — must NOT be 0x5 (SUSPEND)
    │           │
    │           ├─ Chip reset logic:
    │           │   ├─ Check chip_reset + subsys_reset flags (atomic load/acquire)
    │           │   ├─ If flags set → early return (reset already in progress)
    │           │   └─ If both clear → proceed to download
    │           │
    │           ├─ btmtk_cap_init(bdev) — init chip capabilities
    │           │
    │           ├─ CHIP ID DISPATCH:
    │           │   ├─ 0x7932 (MT7932) → btmtk_ipc_patch_download()
    │           │   ├─ 0x7923 → btmtk_ipc_patch_download()
    │           │   └─ other → btmtk_load_rom_patch()
    │           │       │
    │           │       ├─ Dispatch via function pointer at (global + 0xeb8)
    │           │       │   └─ Resolves to btmtk_load_rom_patch_connac3 or similar
    │           │       │
    │           │       └─ btmtk_load_rom_patch_connac3(bdev, patch_flag)  [0x10002636c]
    │           │           │
    │           │           ├─ Build firmware filename based on patch_flag:
    │           │           │   flag=1: "BT_RAM_CODE_MT%04x_%xa_%x_hdr.bin"
    │           │           │   flag=2: "WIFI_MT%04x_patch_mcu_1a_%x_hdr.bin"
    │           │           │   flag=3: "ZB_RAM_CODE_MT%04x_1a_%x_hdr.bin"
    │           │           │
    │           │           ├─ btmtk_load_code_from_bin(&fwbuf, filename, NULL, &fwlen, 10)
    │           │           │   └─ Loads firmware from disk into fwbuf (up to 10 retries)
    │           │           │
    │           │           ├─ btmtk_load_code_from_bin_check(fwbuf, fwlen, patch_flag)
    │           │           │   └─ *** THE ONLY VALIDATION ***
    │           │           │   └─ Checks: section_num < 0xB (max 10 sections)
    │           │           │   └─ Checks: sum of section sizes + headers == total file size
    │           │           │   └─ NO signature check, NO magic validation, NO hash
    │           │           │
    │           │           ├─ Parse firmware header (for logging only):
    │           │           │   offset 0x00-0x0F: Built Time (string, 16 bytes)
    │           │           │   offset 0x10-0x13: Platform (4 chars)
    │           │           │   offset 0x14-0x15: Hw Ver (uint16, big-endian for WiFi)
    │           │           │   offset 0x16-0x17: Sw Ver (uint16, big-endian for WiFi)
    │           │           │   offset 0x18-0x1B: Magic Number (uint32, big-endian for WiFi)
    │           │           │   offset 0x20-0x23: Patch Ver (uint32, big-endian for WiFi)
    │           │           │   offset 0x2C-0x2F: Section Num (uint32, endian-dependent)
    │           │           │   offset 0x60+:     Section entries (64 bytes each)
    │           │           │
    │           │           ├─ For each section (up to 10):
    │           │           │   btmtk_send_fw_rom_patch_79xx(bdev, fwbuf, patch_flag)
    │           │           │   └─ btmtk_send_wmt_download_cmd() — WMT protocol DMA
    │           │           │       └─ Actual PCIe DMA firmware transfer to MT7932
    │           │           │
    │           │           └─ On failure → "btmtk load rom patch failed!"
    │           │
    │           └─ On success: post-download hooks (function pointers from global table)
    │
    ├─ If fw_img_download succeeds:
    │   ├─ _hci_ipc_wait_for_ready() — wait for firmware to boot
    │   │   └─ returns -0x3c on timeout → kIOReturnTimeout
    │   │   └─ returns -0x53 → kIOReturnTimeout
    │   ├─ setFunctionCrashAction(1) — enable crash recovery
    │   └─ reportCurrentDextStage(5) — firmware loaded
    │
    └─ Return result to userspace
```

## Firmware Header Format (Connac3 Protocol)

Reconstructed from `_btmtk_load_rom_patch_connac3` and `_btmtk_send_fw_rom_patch_79xx`:

```c
struct mtk_bt_fw_header {
    char    built_time[16];     // 0x00: Build timestamp string
    char    platform[4];        // 0x10: Platform identifier (4 chars)
    uint16  hw_ver;             // 0x14: Hardware version (BE for WiFi patches)
    uint16  sw_ver;             // 0x16: Software version (BE for WiFi patches)
    uint32  magic;              // 0x18: Magic number (BE for WiFi patches)
    uint8   reserved[4];        // 0x1C: padding
    uint32  patch_ver;          // 0x20: Patch version (BE for WiFi patches)
    uint8   reserved2[8];       // 0x24: padding
    uint32  section_num;        // 0x2C: Number of sections (max 0x0A)
    uint8   reserved3[48];      // 0x30-0x5F: padding to section table
    // Section entries start at offset 0x60, each 64 bytes
};

struct mtk_fw_section_entry {
    uint32  unknown1;           // 0x00
    uint32  section_offset;     // 0x04: offset into firmware data
    uint8   reserved[8];        // 0x08
    uint32  patch_len;          // 0x10: length of this section's data
    uint8   reserved2[12];      // 0x14
    uint32  dl_mode;            // 0x20: download mode (LE for BT)
    uint8   dl_mode_wifi;       // 0x23: download mode (byte index for WiFi)
    // total: 64 bytes per entry
};
```

## Validation Analysis

### What IS Validated (in `_btmtk_load_code_from_bin_check`)

1. **Section count**: `section_num` must be < 0x0B (max 10 sections)
2. **Total size consistency**: Sum of all section `patch_len` values + `section_num * 64` + `0x60` (header) must equal total file length

### What IS NOT Validated

1. **No magic number check** — the magic is logged but never compared to an expected value
2. **No firmware signature** — no RSA/ECDSA/hash verification of any kind
3. **No platform check** — platform string is logged but not validated against hardware
4. **No version check** — hw_ver, sw_ver, patch_ver all logged but not validated
5. **No content validation** — section data is passed directly to DMA without inspection
6. **No rollback protection** — no version anti-rollback mechanism

## Critical State Gate: chip_state == 0x9 (RESET)

The `_btmtk_initiate_fw_download` function checks `bdev->chip_state` at offset `0x1D2`. The chip_state must be `0x9` (RESET state) to proceed. Other states:
- `0x3` = PROBE (just do chip reset)
- `0x5` = SUSPEND (bail out, don't do chip reset)
- Other = proceed with download

**This is the key gate preventing SendImage from reaching the DMA path.** When SendImage is called from userspace, the chip is typically in state `0x4` (ON) or `0x8` (READY), causing `_btmtk_initiate_fw_download` to log "Not in RESET state, bailout FW download" and return -22 (EINVAL).

**The assertion crash happens BEFORE this check**, in the SendImage function itself, when `_gDriver` is not NULL but the internal state is inconsistent (e.g., after a power cycle or function reset).

## Assertion Crash Root Cause — Refined

The 4 cold paths in SendImage (0x10002f194, 0x10002f1e0, 0x10002f22c, 0x10002f290) are `__assert_rtn` calls. They fire when:

1. **Cold.1**: Assertion after `_gDriver` NULL check path — unlikely from userspace
2. **Cold.2**: Assertion in logging path — fires when CCLogStream state is inconsistent
3. **Cold.3**: Assertion in the IOMemoryDescriptor mapping path
4. **Cold.4**: General assertion failure

The most likely userspace trigger sequence:
1. Call powerCycle (sel 2) or functionReset (sel 4) → resets chip state
2. Call SendImage (sel 6) immediately → chip in transitional state
3. `_gDriver` is valid, power is not off, HAL is not in SoC reset...
4. But IOMemoryDescriptor mapping or subsequent operations hit assertion on invalid/unexpected state
5. `__assert_rtn` → `abort()` → DEXT crash → IOUserServer threshold → kernel panic

## Can the Assertion Be Bypassed?

**Theoretically YES, but practically constrained:**

To reach the actual firmware DMA path, an attacker would need:
1. Chip must be in RESET state (0x9) — requires triggering a chip reset first
2. `chip_reset` and `subsys_reset` atomic flags must both be 0
3. Valid firmware data that passes `_btmtk_load_code_from_bin_check`:
   - `section_num < 0x0B` (trivial to satisfy)
   - `sum(section_sizes) + headers == file_size` (requires consistent header, trivial to craft)

A crafted firmware image meeting these constraints:
```c
struct crafted_fw {
    char built_time[16];          // "2026-01-01 00:00" (arbitrary)
    char platform[4];             // "MT79" (arbitrary)
    uint16 hw_ver;                // 0x0001 (arbitrary)
    uint16 sw_ver;                // 0x0001 (arbitrary)
    uint32 magic;                 // 0xDEADBEEF (arbitrary — not checked!)
    uint8  pad[4];
    uint32 patch_ver;             // 0x00000001 (arbitrary)
    uint8  pad2[8];
    uint32 section_num;           // 0x00000001 (1 section)
    uint8  pad3[48];              // zeros
    // Section entry at offset 0x60:
    uint32 unknown1;              // 0
    uint32 section_offset;        // 0x000000A0 (offset to data = 0x60 + 0x40)
    uint8  pad4[8];               // zeros
    uint32 patch_len;             // N (size of firmware data)
    uint8  pad5[44];              // zeros
    // Firmware data at offset 0xA0:
    uint8  data[N];               // arbitrary firmware payload
};
// Total size must equal: 0x60 + (section_num * 64) + sum(patch_len)
```

**The real barrier is chip_state = 0x9.** This requires either:
- A WDT (watchdog timer) interrupt — happens on firmware crash
- A subsystem reset sequence
- Calling functionReset (sel 4) to trigger PCIe FLR, which sets chip to INIT state

**Potential bypass sequence (static analysis — NOT tested):**
1. Open AppleSunriseBluetoothClient (unprivileged)
2. Call functionReset (sel 4 / mapped to 5 in dispatch table) — triggers PCIe FLR → chip enters reset sequence
3. Rapidly call SendImage with crafted firmware blob before DEXT re-initializes

This is speculative — the timing window between FLR and DEXT re-initialization may be too narrow, and the DEXT may crash on the race itself.

## Security Implications

### CRITICAL: No Firmware Signature Validation
The entire firmware loading pipeline — from `_btmtk_load_code_from_bin_check` through `_btmtk_send_wmt_download_cmd` — performs ZERO cryptographic validation. If the chip_state gate can be bypassed, arbitrary code can be DMA'd to the MT7932 Bluetooth controller.

### HIGH: State Machine Race After FLR
The functionReset (PCIe Function-Level Reset) and SendImage selectors can be called in rapid succession without rate limiting. The chip state transition from FLR → RESET → ON creates a window where SendImage might reach the DMA path.

### MEDIUM: Firmware File Name Construction
The firmware filename is constructed from chip ID, version fields, and patch_flag. These are read from `bdev` structure fields set during initialization. From userspace, we cannot control the filename — it's derived from hardware enumeration.

### NOTE: btmtk_ipc_patch_download (MT7932 path)
For chip IDs 0x7932 and 0x7923, the code takes a different path via `_btmtk_ipc_patch_download` instead of `_btmtk_load_rom_patch_connac3`. This function was not fully analyzed in this session. It likely uses IPC-based DMA rather than WMT commands.

## Remaining Work

1. **RE `_btmtk_ipc_patch_download`** — the actual MT7932-specific firmware loading path (used instead of connac3 for chip ID 0x7932)
2. **Analyze assertion trigger sequence** — confirm exact reproducible sequence from userspace (BLOCKED — would require active probing)
3. **Map `_btmtk_send_wmt_download_cmd`** — the WMT protocol DMA function that actually transfers firmware to the chip

## Tools Used
- otool -tV: ARM64 disassembly of 6 functions
- nm: Symbol address resolution
- strings: Firmware format string extraction
- Static analysis only — no active probing per safety rules
mcp startup: no servers
codex
1. The severity is overstated. I would not rate this `Critical` on the current evidence; `Low` or at most `Medium` is more defensible.

The report claims “arbitrary firmware upload” and “zero signature validation,” but it does not show a reachable attacker-controlled path on the actual MT7932 path. Your own writeup says:
- the real 0x7932 path is `_btmtk_ipc_patch_download`, not the fully analyzed `connac3` path;
- the key `chip_state == RESET` gate is not shown reachable from unprivileged userspace;
- the proposed FLR/SendImage race is speculative and untested;
- active probing is blocked, so there is no demonstrated impact beyond a crash hypothesis.

Without a proven, reachable firmware-load primitive, this is not a critical secure-boot bypass. At present it is a static concern about missing validation in dead/uncertain code paths. `Medium` would only be justified if you can show unprivileged reachability to a real firmware transfer attempt or a deterministic panic.

2. The PoC is not sufficient for an Apple report.

What is missing:
- Exact selector mapping and userclient call sequence, with argument structure and sizes.
- A minimal reproducer showing one concrete outcome: deterministic error, assertion, DEXT termination, or successful progression deeper into the state machine.
- Evidence from the real MT7932 path (`_btmtk_ipc_patch_download`), not an inferred alternative path.
- Logs/crash artifacts: panic log, DEXT crash report, unified logs, return codes, timestamps.
- Privilege model: whether sandboxed/unprivileged code can open the client and invoke these selectors.
- Device/OS/build matrix: exact macOS version, chip/host model, whether reproduced on multiple systems.

3. Missing analysis:
- Reachability: can an attacker actually call `SendImage` and `functionReset` without entitlement or admin?
- Exploitability: is there a stable race window, or is the path only a DoS?
- Trust boundary: is firmware authenticity enforced by hardware/boot ROM/chip ROM after transfer?
- Path completeness: MT7932-specific `_btmtk_ipc_patch_download` must be reversed before making signature-validation claims.
- Root cause of the assertion: current explanation is still speculative.
- Impact scoping: compromise of Bluetooth controller firmware is not automatically host compromise; you need to describe realistic post-exploitation effects.

4. I would not report this to Apple yet as a high-severity vulnerability. I would either:
- hold it and finish the MT7932-path analysis plus a real reproducer, then report if you can show reachable DoS or unsigned firmware acceptance; or
- report now only as a low-confidence hardening issue / potential attack surface concern, clearly labeled as static-analysis-only and unverified.

As written, the report mixes solid RE with conclusions that are stronger than the evidence supports.
tokens used
5,627
1. The severity is overstated. I would not rate this `Critical` on the current evidence; `Low` or at most `Medium` is more defensible.

The report claims “arbitrary firmware upload” and “zero signature validation,” but it does not show a reachable attacker-controlled path on the actual MT7932 path. Your own writeup says:
- the real 0x7932 path is `_btmtk_ipc_patch_download`, not the fully analyzed `connac3` path;
- the key `chip_state == RESET` gate is not shown reachable from unprivileged userspace;
- the proposed FLR/SendImage race is speculative and untested;
- active probing is blocked, so there is no demonstrated impact beyond a crash hypothesis.

Without a proven, reachable firmware-load primitive, this is not a critical secure-boot bypass. At present it is a static concern about missing validation in dead/uncertain code paths. `Medium` would only be justified if you can show unprivileged reachability to a real firmware transfer attempt or a deterministic panic.

2. The PoC is not sufficient for an Apple report.

What is missing:
- Exact selector mapping and userclient call sequence, with argument structure and sizes.
- A minimal reproducer showing one concrete outcome: deterministic error, assertion, DEXT termination, or successful progression deeper into the state machine.
- Evidence from the real MT7932 path (`_btmtk_ipc_patch_download`), not an inferred alternative path.
- Logs/crash artifacts: panic log, DEXT crash report, unified logs, return codes, timestamps.
- Privilege model: whether sandboxed/unprivileged code can open the client and invoke these selectors.
- Device/OS/build matrix: exact macOS version, chip/host model, whether reproduced on multiple systems.

3. Missing analysis:
- Reachability: can an attacker actually call `SendImage` and `functionReset` without entitlement or admin?
- Exploitability: is there a stable race window, or is the path only a DoS?
- Trust boundary: is firmware authenticity enforced by hardware/boot ROM/chip ROM after transfer?
- Path completeness: MT7932-specific `_btmtk_ipc_patch_download` must be reversed before making signature-validation claims.
- Root cause of the assertion: current explanation is still speculative.
- Impact scoping: compromise of Bluetooth controller firmware is not automatically host compromise; you need to describe realistic post-exploitation effects.

4. I would not report this to Apple yet as a high-severity vulnerability. I would either:
- hold it and finish the MT7932-path analysis plus a real reproducer, then report if you can show reachable DoS or unsigned firmware acceptance; or
- report now only as a low-confidence hardening issue / potential attack surface concern, clearly labeled as static-analysis-only and unverified.

As written, the report mixes solid RE with conclusions that are stronger than the evidence supports.
