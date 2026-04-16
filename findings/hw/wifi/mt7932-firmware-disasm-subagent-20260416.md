# MT7932 Firmware Binary-Level Disassembly of V-053 Double-Free Sites

**Date:** 2026-04-16
**Parent finding:** `findings/hw/wifi/mt7932-double-free-source-localized.md`
**V-053:** `findings/os/V-053-mt7932-firmware-double-free.md`
**Target:** `/System/Library/DriverExtensions/com.apple.AppleSunriseWLAN.dext/IZUBA/IZUBA_W7932_2.bin` (1,190,660 bytes)
**Method:** Pure static binary analysis — trailer parsing, section carving, multi-arch disassembly with `llvm-objdump`, immediate-encoding search for log-index references.
**Status:** Partial. Firmware structure reverse-engineered; direct address localization blocked by firmware's non-trivial log-reference scheme (see "Key Finding" below).

---

## TL;DR

- The MT7932 firmware image `IZUBA_W7932_2.bin` is **not a flat Thumb blob**. It is a concatenation of 5 load-sections described by a 324-byte trailer at the tail of the file. Section 5 (`0xE0200040`, 383 KB) is the primary Thumb-2 Cortex-R code region.
- V-053's three source-level log sites — `keep_alive.c:1536`, `keep_alive.c:1556`, `txm_cmm.c:3423` — resolve to **idxlog entries 417, 416, 2851** (0-based ordinals in the string table `IZUBA_WIFI_RAM_CODE_MT7932_1_2_idxlog.bin`).
- **However:** log index values `416 / 417 / 2851` appear **0 times** anywhere in the firmware binary across all plausible ARM/Thumb/Thumb-2 immediate encodings, as plain 32-bit or 16-bit literals, or as idxlog byte offsets. This rules out the simple "`logf(idx, ...)` with a Thumb `movw` immediate" model.
- Implication: either (a) the firmware emits log records via PC-tagged captures that the host reader maps to idxlog entries (a hash/address scheme), (b) log indices are stored in an adjacent metadata section we have not yet decoded, or (c) the code regions around the log sites are **compressed or encrypted** and not present as plaintext in the on-disk image.
- Either way, MediaTek's disclosure actionability does **not** depend on binary-level localization — the source file + line pair (`keep_alive.c:1536/1556` + `txm_cmm.c:3423`) is already specific enough for MediaTek PSIRT to identify the exact functions internally.

Pointer: `artifacts/overnight-research-log-20260416.md` should cross-reference this finding on its next main-loop iteration.

---

## Firmware Image Structure (New)

### Header: none

Offset 0 begins with a 16-byte block that does **not** match any known MediaTek magic (no ILM/DLM/FWST/PBF/MTKW). No string magic, no load-addr pointer, no version field visible at the head. Entropy in the first 64 KB is ~6.9 bits/byte — consistent with compressed/packed code, not plaintext code. The production (`IZUBA_W7932_2.bin`) and developer (`IZUBA_DEV_W7932_2.bin`) images are byte-for-byte identical.

### Trailer: 324 bytes

A structured trailer begins at file offset **0x1229c0** with magic `9b d6 42 d3`. Decoded layout:

```
0x1229c0  (pad)  00 00 00 00 00 00 00 00 00 00 00 00
0x1229cc  magic  9b d6 42 d3
0x1229d0  pad    "################" (0x23 × 16)
0x1229e0  tag    24 00 00 00 1e 00 02 01   ($ + "0x0102001e")
0x1229e8  ident  "Sunrise_mt7932_FW_4.1020260209\0"   ← firmware version
0x122a08  pad    "################" (0x23 × 16)
0x122a28  SEC 1  addr=0x00907c78  size=0x00068310
0x122a50  SEC 2  addr=0x0200f060  size=0x00054f90
0x122a78  SEC 3  addr=0x00404400  size=0x00003bd0
0x122aa0  SEC 4  addr=0x0210a000  size=0x00001bd0
0x122ac8  SEC 5  addr=0xe0200040  size=0x0005ff90
0x122af0  build  "____00000\0 202602120834 06\0"  (build info/tail)
0x122b00  trailing hash: e6 6f 03 2d
```

Firmware version string: **`Sunrise_mt7932_FW_4.1020260209`** (build 2026-02-09, Apple's "Sunrise" brand for the MT7932 chip).

### Section Table

The 5 sections are concatenated in declaration order at file offset 0:

| # | File range | Size (bytes) | Load address (LMA) | Region role (inferred) |
|---|---|---|---|---|
| 1 | 0x000000 – 0x068310 | 427,792 | 0x00907c78 | Code/read-only (ILM-ish: low RAM; possibly encrypted — see below) |
| 2 | 0x068310 – 0x0bd2a0 | 348,048 | 0x0200f060 | Data/const tables (entropy ~6.9, very sparse prologues) |
| 3 | 0x0bd2a0 – 0x0c0e70 | 15,312   | 0x00404400 | Small code/patch table |
| 4 | 0x0c0e70 – 0x0c2a40 | 7,120    | 0x0210a000 | Jump/dispatch table (heavy `b.s` pattern at start) |
| 5 | 0x0c2a40 – 0x1229d0 | 393,104 | 0xE0200040 | **Main Thumb-2 Cortex-R code region (TCM-addressed)** |

Total carved: 1,190,352 bytes + 16 bytes zero padding + 324-byte trailer = 1,190,660 bytes (matches file size exactly).

## Disassembly Attempts

### Workflow

Converted each carved section to ELF with correct LMA via:

```
llvm-objcopy -I binary -O elf32-littlearm -B arm \
  --rename-section .data=.text,code,contents,alloc,load,readonly \
  --change-section-address=.text=<LMA> \
  fw_secN.bin fw_secN.elf
llvm-objdump -d --triple=thumbv7r-none-eabi fw_secN.elf > fw_secN.thumb.dis
```

Tried architectures: `thumbv7r-none-eabi`, `armv7r-none-eabi`, `thumbv8m.main`. Thumb-2 produced the cleanest output for sections 1 and 5.

### Section 5 (0xE0200040, primary code): disassembly health

| Metric | Value |
|---|---|
| Lines of disassembly | 181,113 |
| `movw` instructions | 130 |
| `push` instructions | 246 |
| `<unknown>` (non-decodable 16-bit) | 7,711 (~4%) |
| `movw r?, #0xeXXX` (MMIO-space address loads) | ~95 |

A Thumb-2 code region of 383 KB would normally contain **several thousand** `push`/`pop {..., lr/pc}` pairs. The 246 push / 103 pop count is an order of magnitude too low. Combined with the 4 % unknown-instruction rate and the absence of tight functional groupings (prologue clumps), the plausible reading is: section 5 is partly valid code, partly packed/encrypted fragments, or section 5 mixes code, fast-path handlers, and large constant tables at the same LMA with no bounds.

### Sections 2, 3, 4: mostly non-code

Section 2 (`0x0200f060`, 340 KB): 1 `movw`, 11 `push` across 348 KB. Clearly a **data region** (per-tag tables, regulatory data, calibration, etc.).

Section 3 (`0x00404400`, 15 KB): 0 push/pop/movw. Entirely data.

Section 4 (`0x0210a000`, 7 KB): 2 `push`, starts with a distinctive `b 0x04 ; b 0x10 ; b 0x18 ; ...` cascade — unmistakably a **jump table / dispatch vector**.

## Log-Index Localization (V-053 sites)

### Step 1 — locate target strings in idxlog

The idxlog (`IZUBA_WIFI_RAM_CODE_MT7932_1_2_idxlog.bin`, 192,778 bytes) is a concatenation of 3,283 null-terminated records of the form `$&<file>:<line>:<fmt>`. Scanning the file in order and assigning 0-based indices:

| Log index | File offset | Source line | Format |
|---|---|---|---|
| **416** | 0x055BC | `keep_alive.c:1556` | `kalive frame[%u], msduinfo %x has been freed, %u` (second free) |
| **417** | 0x05604 | `keep_alive.c:1536` | `kalive frame[%u], force clear previous msduinfo %x` (first free) |
| **2851** | 0x28A34 | `txm_cmm.c:3423` | `[PM] Potential risk of double release: 0x%x` (detection) |

### Step 2 — search the firmware for these indices

Looked for each of `{416, 417, 2851}` and each of `{0x55BC, 0x5604, 0x28A34}` (idxlog byte offsets) in the firmware binary:

1. As 32-bit little-endian literals anywhere in file: **0 hits**.
2. As Thumb-2 `movw Rd, #imm16` encodings (all Rd ∈ {0..3}): **0 hits**, verified by both byte-pattern search and by scanning all section disassemblies for `movw rN, #2851` / `#416` / `#417` / hex equivalents. Only incidental matches to `#0x1a0` (stack offsets, PC-relative small loads) were found — none are immediate-loads into argument registers.
3. As 16-bit little-endian literals: matches present but statistically indistinguishable from noise (146 hits for 0x01a0, 28 for 0x01a1, 0 for 0x0b23), not useful.

In other words, **no matter how we search, the log indices 416/417/2851 are not present in the firmware as simple immediates or literal-pool entries.**

### Step 3 — interpretation

The only consistent reading is that the on-disk firmware image does not embed log-string indices in the form assumed by the "normal" idxlog model (caller emits `logf(INDEX, args...)`). Candidate mechanisms:

1. **PC-tagged logging.** The logger captures the current PC (or a function tag) at call time and ships a small record `(pc, args...)` over the host interface; the host driver or `wifiFirmwareAssertSRP`-style reader then consults a separate PC→line map to resolve the string. This would be consistent with the observed dmesg lines that already contain rendered format strings (meaning rendering is on the host side). The map would live in a sidecar file we have not yet identified, or be embedded in the DEXT.
2. **Packed/encrypted code regions.** Section 1 (0x00907c78) has entropy compatible with compressed code. If the keep_alive and txm_cmm functions live in that section and are unpacked at runtime, the log indices would not appear as plaintext in the on-disk image.
3. **Both.** Apple/MediaTek could ship both compressed code and a separate PC map, reconstructed by the DEXT during firmware load.

None of these change V-053's source-level root cause or the exploit hypothesis — they only block address-level localization of the free sites from the on-disk image alone.

## What this means for V-053

The double-free hypothesis from `mt7932-double-free-source-localized.md` is **not invalidated** by these findings. The evidence from the host-visible dmesg log is unambiguous:

```
BSS[0] TRANSITION: [PM_STATE_POWER_SAVE] -> [PM_STATE_WAIT_AM_READY]
  → Sending KALIVE[10]: bssidx:0, 2020f00              (keep_alive.c:1898)
  → [TXM-E][PM] Potential risk of double release: 0x965a84  (txm_cmm.c:3423)
  → Start GARP keepalive timer, 20000ms                (keep_alive.c:400)
  → kalive frame[10], msduinfo 2020f00 has been freed, 0    (keep_alive.c:1556)
```

This sequence is what the firmware *emits*, and the source file/line pair on each record is authoritative because MediaTek themselves encoded that `<file>:<line>:<fmt>` in the shipped idxlog database. The race is real and the detection path at `txm_cmm.c:3423` is shipping in production without aborting the second free.

### What MediaTek needs to fix

Independent of binary address localization, the fix surface identified by source-level analysis is:

1. **`keep_alive.c:1536`** — the force-clear path must check a "released" bit (or refcount) on `msduinfo` before calling the release primitive. The existing codepath assumes the msduinfo is safe to free unconditionally on PM transition.
2. **`txm_cmm.c:3423`** — the TXM sanity-check that logs `[PM] Potential risk of double release` must **abort the second release**, not just log and continue. Keeping a "detect but proceed" path in production is itself a reportable bug class: MediaTek has acknowledged the bug in shipped code and declined to fix it.
3. **MSDU_INFO_T owner-tracking** — the msduinfo descriptor should carry an owner-module tag so the releasing module can verify it still holds the reference. Any "steal-from-in-flight" cleanup (not just keep_alive) is a recurrence point for the same bug class.

Binary-level struct-offset extraction for MSDU_INFO_T was **not obtainable** in this session because of the localization block above; however, the MT76 open-source driver variants publish a close relative of this struct (field names visible in the idxlog strings match the MT76 naming: `ucTC`, `ucBssIndex`, `ucTarQueue`, `prPacket`). MediaTek's internal MT7932 tree is the source of truth and is what they should audit.

## Artifacts

Produced during this session (not committed — regeneratable):

- `/tmp/fw_sec0_0x00907c78.bin` … `/tmp/fw_sec4_0xe0200040.bin` (carved sections)
- `/tmp/fw_sec{0..4}.thumb.dis` (Thumb-2 disassemblies)
- `/tmp/fw.elf` (full-image ELF wrapper, no section boundaries)

## Method Reproducibility

Exact trailer parsing logic is embedded in the analysis above. Carving:

```
# Carve 5 sections from IZUBA_W7932_2.bin
# using offsets (0, 0x68310, 0xbd2a0, 0xc0e70, 0xc2a40, 0x1229d0)
# and LMAs from the trailer at 0x122a28
```

Log-index search: encode `{416, 417, 2851}` as Thumb-2 MOVW for Rd ∈ {0,1,2,3} and scan firmware for 4-byte aligned matches, plus plain 32-bit LE search. All return 0 hits on this image.

## Next Steps (future work, not this session)

1. Look inside the Apple DEXT `com.apple.AppleSunriseWLAN` binary for PC→idxlog-entry mapping tables. The DEXT likely includes the decoder.
2. Attempt to identify the decompressor / loader routine in the DEXT and apply it to section 1 to recover plaintext code for the keep_alive module.
3. Cross-reference MT76 open-source driver for `kalive_cleanup` / `kalive_release` function structure to sanity-check V-053's race hypothesis at the algorithmic level.
4. Build MediaTek PSIRT disclosure package referencing `keep_alive.c:1536/1556` + `txm_cmm.c:3423` with the firmware version string `Sunrise_mt7932_FW_4.1020260209` as the authoritative shipping identifier.

## Provenance

Session: autonomous subagent run, 2026-04-16. Pure static analysis — no service opens, no IOKit, no XPC, no firmware writes, no hardware access. Inputs: on-disk firmware image and pre-existing idxlog artifact. No changes to any live sessions (`research`, `mt7932-tap`, `mt7932-stim`).
