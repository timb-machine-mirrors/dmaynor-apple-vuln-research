# MT7932 Connac3 Boot Protocol — Deep Static Analysis

**Date:** 2026-03-15
**Target:** MacBook Neo (A18 Pro), MT7932 B1 silicon, macOS 26.3.2
**Binary:** AppleSunriseBluetooth.arm64e (DEXT)
**Method:** Static analysis only (otool disassembly, string extraction, hex parsing)

## Executive Summary

Complete reverse engineering of the connac3 IPC firmware boot protocol reveals:

1. **MT7932 firmware found** at `/usr/share/firmware/bluetooth/MT7932B1_OS_TypeB_*.bin` — NOT in the DEXT bundle
2. **IPC format ≠ ALPS format** — MT7932 uses a bitmask + vector table header, not the MT7922 section-table format
3. **No host-side cryptographic verification** — only length consistency and section_num <= 10
4. **IPC status register is writable from chip context** — firmware can signal RUNNING to unblock the driver
5. **Previous craft_firmware.py output was wrong format** — it used ALPS headers; MT7932 expects IPC headers

## 1. Firmware Discovery — MT7932 Has Its Own Firmware

### The Wrong Firmware

We previously used `BT_RAM_CODE_MT7922_1_1_hdr.bin` (576KB, ALPS format) from the DEXT bundle.
This is **not compatible** with the MT7932. The MT7922 uses ALPS section-table format (connac2),
while MT7932 uses IPC vector-table format (connac3).

### The Right Firmware

Three MT7932-specific files exist at `/usr/share/firmware/bluetooth/`:

| File | Size | Format | Silicon Rev |
|------|------|--------|-------------|
| `MT7932B1_OS_TypeB_0.1.129.0_260112233855.bin` | 611,616 B | IPC connac3 | **B1 (our chip)** |
| `MT7932B0_OS_TypeB_0.1.44.0_241001003711.bin` | 603,360 B | IPC connac3 | B0 (older) |
| `MT7932_PTB_IzubaA_0.1.0.0_20251021141303.ptx` | 198 B | BLOB container | TX power table |

The DEXT also contains `BT_RAM_CODE_MT7923_1_1_hdr_ipc.bin` (437KB) which uses the same IPC format —
likely the fallback/base firmware for connac3 chips.

### Why Both Timeouts Were Identical

Both the MT7922 ALPS firmware and our crafted ALPS firmware returned kIOReturnTimeout because
`btmtk_load_rom_patch_connac3` has **two code paths**:
- ALPS path: parses section table, does WMT command download
- IPC path: uses `btmtk_ipc_patch_download` with DMA descriptors

For chip_id 0x7932, the function selects the IPC path. The ALPS-format MT7922 firmware
likely fails early in IPC parsing (wrong header), and the chip never boots → timeout.

## 2. IPC Firmware Header Format

### Vector Table Structure (0x108 bytes)

```
Offset  Size    Field
0x000   4       Feature bitmask (popcount = number of entry points)
0x004   4       Reserved (always 0x00000000)
0x008   4*N     SRAM entry point addresses (0x008xxxxx range)
...     ...     Zero padding to offset 0x108
0x108   varies  Raw firmware code body
```

### Parsed Headers

**MT7932 B1 (our target):**
- Bitmask: `0x000001FF` → 9 entry points
- Entry points: `0x008021DC, 0x00801D38, 0x00801D9A, 0x00801CCE, 0x00801E14, 0x008208FE, 0x00836DAA, 0x00820FDE, 0x00820F7A`
- Body starts at: `0x0108`
- Total size: 611,616 bytes (body = 611,352 bytes)

**MT7932 B0:**
- Bitmask: `0x0007FFFF` → 19 entry points
- First 4 match MT7923 exactly: `0x00801F9E, 0x008276EE, 0x00863838, 0x00822F32`
- Total size: 603,360 bytes

**MT7923 (IPC reference):**
- Bitmask: `0x0000000F` → 4 entry points
- Entry points: `0x00801F9E, 0x008276EE, 0x00863838, 0x00822F32`
- Total size: 437,344 bytes

### Key Observations

- B0 shares first 4 entry points with MT7923 (same BT core silicon)
- B1 has completely different entry points (revised addressing)
- Bitmask encodes which interrupt/exception vectors are populated
- All entry points target SRAM at `0x008xxxxx` range

## 3. btmtk_load_rom_patch_connac3 — Full RE

### Function at 0x10002636c

Dispatches on `patch_flag` (w21):

| patch_flag | Purpose | Filename Pattern |
|------------|---------|-----------------|
| 1 | BT RAM code | `BT_RAM_CODE_MT%04x_%x_%x_hdr.bin` or IPC path |
| 2 | WiFi MCU patch | `WIFI_MT%04x_patch_mcu_1a_%x_hdr.bin` |
| 3 | Zigbee RAM code | `ZB_RAM_CODE_MT%04x_1a_%x_hdr.bin` |

Key device struct fields for filename construction:
- `bdev+0x1B8` = chip_id (uint16, 0x7932)
- `bdev+0x1BC` = variant flag
- `bdev+0x1C8` = firmware version counter

### Host-Side Validation (btmtk_load_code_from_bin_check at 0x1000258F4)

Only two checks performed:

1. **Section count**: `section_num` at `fw_header+0x2C` must be ≤ 10 (0x0A)
2. **Length consistency**: `header_size(0x60) + section_num*0x40 + sum(section_lengths) == file_length`

**NOT checked:** Magic number (logged but not validated), platform string, firmware signature.

### IPC DMA Path (btmtk_ipc_patch_download at 0x100017D90)

```
1. Enable LTR: write 0x1 to MMIO 0x7C053C28
2. Load binary from filesystem
3. Subtract 0x20 header bytes (image offset)
4. Store image length at bdev+0x2C88
5. Align length to 4 bytes
6. pci_alloc_consistent(pci_dev, aligned_len, &dma_addr)
7. Store DMA virt at bdev+0x2898, phys at bdev+0x28A0
8. Set host memory window via btmtk_ipc_set_host_mem_window:
   - bdev+0x28E0 = host_mem_base
   - bdev+0x28E8 = host_mem_tail
   - bdev+0x28F0 = host_mem_limit
9. memcpy(image_addr, firmware_data, image_len)
10. Write DMA descriptor to MMIO:
    - BAR0+0x33810: DMA phys addr low
    - BAR0+0x33814: DMA phys addr high
    - BAR0+0x33818: image length
11. Release firmware file handle
```

### FWDL Semaphore

Located at MMIO address `0x18071060`, bit 0 = ownership.
Polled with 1ms delay, 5000 iterations (5s timeout).
Failure triggers coredump.

### Image Doorbell

After DMA setup, writes **BIT(11) = 0x800** to `BAR0 + 0x19484`:
```
"%s: Write image doorbell BIT(11)"
```
This signals the chip that firmware data is ready for DMA read.

For MT7932/MT7923: doorbell base = `BAR0 + 0x19484` (no offset).
For MT7922: doorbell base = `BAR0 + 0x19484 + 0x50000`.

## 4. IPC Status Register — Complete Mapping

### Two-Tier Architecture

**Hardware register (chip-side):** ConnInfra MCU at **BAR0 + 0x00033804**
- Written by chip firmware to signal boot progress
- Read by host interrupt handler

**Software cache (host-side):** `bdev + 0x2888` (byte)
- Updated by `btmtk_pci_ipc_state_machine` from hardware register reads
- Polled by `bt_wait_for_ipc_ready` at 0x100029874

### IPC State Machine

| Value | State | Transitions To |
|-------|-------|---------------|
| 0 | IDLE | → 1 (INIT) |
| 1 | INIT | → 2 (RUNNING) |
| 2 | RUNNING | → 4 (ERROR) |
| 3 | RECOVERY | → 1 (INIT) |
| 4 | ERROR | → 1 or 3 |

INIT→RUNNING transition triggers:
1. `complete()` on wait queue — wakes `bt_wait_for_ipc_ready`
2. `btmtk_ipc_running_work` — prepares TX/RX DMA rings
3. Sets `bdev+0x1D0 = 1` ("Power on and prepare td")

### Can Firmware Write IPC Status?

**Yes.** The IPC status register at BAR0+0x00033804 is in ConnInfra register space.
When the MT7932 MCU executes firmware at 0x008xxxxx, it has full access to its own
ConnInfra registers. The normal boot sequence is:

1. Chip boots from DMA'd firmware
2. Firmware initializes, writes 0x01 to IPC status → host sees INIT
3. Host programs context info and memory windows
4. Firmware completes init, writes 0x02 → host sees RUNNING
5. `bt_wait_for_ipc_ready` returns SUCCESS

A crafted firmware that immediately writes 0x02 to ConnInfra 0x00033804 would
trick the driver into believing the chip has booted, even if the firmware does
nothing else useful.

## 5. BAR and MMIO Register Map

### BAR Layout

| BAR | Stored At | Maps |
|-----|-----------|------|
| BAR0 | bdev+0x2410 | ConnInfra/MCU registers |
| BAR2 | bdev+0x2418 | PCIe IPC doorbell regs (base 0x74030000) |

### Critical BAR0 Offsets

| Offset | Purpose |
|--------|---------|
| +0x00017010 | DMA mask/FWDL control |
| +0x00017018 | DMA interrupt status |
| +0x00019484 | Doorbell register |
| +0x00033804 | **IPC status register** |
| +0x00033810 | Firmware DMA addr low |
| +0x00033814 | Firmware DMA addr high |
| +0x00033818 | Firmware image length |
| +0x0003381C | Boot stage register |
| +0x00033830 | Context info address |
| +0x0003383C | Host memory base |
| +0x00033840 | Host memory high |
| +0x00033844 | Host memory limit |
| +0x000E01A8 | ConnInfra force disable |

### BAR2 Offsets (from 0x74030000)

| Offset | Purpose |
|--------|---------|
| +0x002C | Status |
| +0x0150 | Doorbell |
| +0x0154 | Doorbell status |
| +0x0184 | Doorbell control |

## 6. Firmware Signature Verification

### Host Side: NONE

No cryptographic symbols (SHA, RSA, HMAC) in the DEXT binary. The host performs only:
- Section count bounds check
- Length consistency check
- Magic number is LOGGED but NOT VALIDATED

### Chip Side: Likely Present

Evidence for on-chip verification:
- `btmtk_send_wmt_download_cmd` checks `patch_status` from chip response (byte at response+0x7)
- Status values: 0=success, 1=held, 2=already loaded, -1/other=error
- String: `"DL TD data check fail, trigger doorbell trap bit"` — chip has data integrity checks
- MediaTek connac3 chips have on-chip secure boot ROMs (industry knowledge)

**However:** The IPC path (used for MT7932) may bypass WMT command validation.
The DMA path writes firmware directly to chip SRAM and triggers via doorbell —
no per-section handshake like the WMT path. The chip's boot ROM may or may not
validate firmware loaded via IPC DMA.

## 7. Device Struct Layout (IPC-Relevant)

```
bdev+0x0198  wait_event queue (bt_wait_for_ipc_ready)
bdev+0x01B0  firmware filename pointer
bdev+0x01B8  chip_id (uint16, 0x7932)
bdev+0x01D0  chip power state
bdev+0x01D2  chip_state (0x9=RESET)
bdev+0x2400  IOPCIDevice*
bdev+0x2410  bar0_virtual
bdev+0x2418  bar2_virtual
bdev+0x2868  bar0_virtual (copy)
bdev+0x2870  bar2_virtual (copy)
bdev+0x2888  ipc_status BYTE (software state machine)
bdev+0x2889  ipc_status_prev BYTE
bdev+0x288C  cached_mmio_ipc_status WORD (from BAR0+0x33804)
bdev+0x2890  cached_boot_stage BYTE
bdev+0x2898  image_addr (DMA virt)
bdev+0x28A0  image_addr_phys (DMA phys)
bdev+0x28A8  context info pointer
bdev+0x28E0  host_mem_base (DMA window low)
bdev+0x28E8  host_mem_tail (DMA window high)
bdev+0x28F0  host_mem_limit
bdev+0x2C88  firmware image length
bdev+0x2C8D  FWDL fail flag
```

## 8. Security Implications

### Why Our Crafted ALPS Firmware Failed

Our `craft_firmware.py` generates ALPS-format headers (magic, platform="ALPS", section table).
The MT7932 IPC path expects a completely different format: bitmask + vector table at offset 0.
The ALPS firmware was likely rejected at the first IPC header parse, and the chip never
attempted to boot it.

### Path to Code Execution

To achieve firmware execution on MT7932:

1. **Use IPC format** — bitmask + entry points + raw code body at 0x108
2. **Use correct entry points** — must target valid SRAM addresses (0x008xxxxx)
3. **Minimum payload**: bitmask=0x00000001, 1 entry point, code body at 0x108
4. **Size**: must be >4096 bytes to pass IOKit descriptor threshold
5. **If chip has secure boot**: the payload will be rejected regardless of format
6. **If no secure boot on IPC path**: code executes at the entry point address

### Crafting a Valid IPC Firmware

```python
import struct

# IPC header
bitmask = 0x00000001  # 1 entry point (bit 0)
reserved = 0x00000000
entry_point = 0x008021DC  # Match B1 first entry

header = struct.pack('<II', bitmask, reserved)
header += struct.pack('<I', entry_point)
header += b'\x00' * (0x108 - len(header))  # pad to 0x108

# Code body at 0x108 — this executes at entry_point
# ARM64 code to write 0x02 to IPC status register
code = b'\x00' * 8192  # placeholder — real payload TBD

firmware = header + code
# Pad to >4096 total (already >4096 with 0x108 header + code)
```

### Next Steps

1. **Update craft_firmware.py** to generate IPC-format headers instead of ALPS
2. **Use MT7932B1 entry points** from the real firmware
3. **Test with real MT7932B1 firmware** via SendImage to confirm the IPC path works
4. **If real firmware succeeds**: format is confirmed, craft minimal IPC payload
5. **If real firmware also times out**: chip-side secure boot is blocking execution

## 9. Calibration Callback (PAC-Protected)

At `0x100026794`, after section loading iteration 2 (index 8), if conditions are met,
an indirect call via `blraa x8, x17` is made with PAC key `0x307A`. A fallback at
`0x1000267C4` uses PAC key `0x2ABE`. These are function pointers resolved from writable
global memory — theoretically a PAC bypass target if the keys can be predicted.

## 10. Open Questions

1. Does `btmtk_ipc_patch_download` use the IPC vector table header or the ALPS header?
   The code subtracts 0x20 from the image — is that from the IPC header or ALPS?
2. Does the chip have secure boot on the IPC DMA path?
3. Can we send the real MT7932B1 firmware via SendImage to confirm format compatibility?
4. What is the B1 boot stage sequence visible at BAR0+0x0003381C?
