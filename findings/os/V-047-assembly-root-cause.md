# V-047 Assembly-Level Root Cause — Zone Boundary Mismatch

**Date:** 2026-04-19
**Source:** objdump of extracted AppleJPEGDriver 7.7.9 arm64e

## The Exact Bug (ARM64 Assembly)

At `startDecoderExt + 0x144` (address `fffffe00095c5d40`):

```asm
; w9 = *(uint32*)(input + 0x7C)    — attacker-controlled size
; x8 = *(long*)(input + 0x30)      — IOSurface mode flag

ldr   w9, [x19, #0x7c]          ; read size from user input
str   w9, [x21, #0x3a0]         ; store in request object

cbz   x8, safe_path             ; if +0x30 == 0, skip (safe path)

lsr   x1, x9, #2               ; num_elements = size >> 2
add   x0, x21, #0x3d8           ; &request->vector
bl    vector::resize             ; alloc = num_elements * 4 bytes
                                 ; BUT: kalloc may give LESS

ldr   w8, [x21, #0x3a0]         ; RELOAD original size (not alloc size!)
ldr   x23, [x21, #0x3d8]        ; vector begin
ldr   x25, [x21, #0x3e8]        ; vector capacity

and   x24, x8, #0xfffffffc      ; copy_size = original_size & ~3
cmp   w8, #4
b.lo  skip_copy
; SOURCE: input + 0x84 (attacker data)
; DEST:   vector begin (kernel heap)
; SIZE:   copy_size (from original input, NOT allocation size)
bl    _memmove                  ; >>> OVERFLOW HERE <<<

; BOUNDS CHECK — AFTER THE COPY
sub   x8, x25, x23              ; capacity - begin
cmp   x8, x24                   ; >= copy_size?
b.ge  ok
brk   #0x800                    ; trap (but heap already corrupted)
```

## Why It Overflows

The kernel zone allocator (`kalloc`) allocates in fixed-size buckets:
- kalloc.64, kalloc.128, kalloc.256, ..., kalloc.4096, kalloc.6144, kalloc.8192, ...

When `vector::resize(N)` requests N×4 bytes, the allocator gives the
**smallest bucket that fits**. If N×4 exceeds the bucket size by even
1 byte, the allocation comes from the NEXT bucket — but the copy uses
the ORIGINAL size, not the bucket size.

### Example Overflow

```
input+0x7C = 0x1804  (6148)
resize(0x1804 >> 2) = resize(0x601) → requests 0x1804 bytes (6148)
kalloc.6144 bucket gives 6144 bytes (bucket max)
memmove copies 6148 bytes into 6144-byte buffer
>>> 4 bytes overflow into adjacent object <<<
```

### Controlling the Overflow Size

| input+0x7C | resize(val>>2) | Requested | kalloc Zone | Given | Overflow |
|------------|---------------|-----------|-------------|-------|----------|
| 0x0100 | resize(64) | 256 | kalloc.256 | 256 | 0 |
| 0x0104 | resize(65) | 260 | kalloc.288? | varies | 0-4 |
| 0x1800 | resize(1536) | 6144 | kalloc.6144 | 6144 | 0 |
| 0x1804 | resize(1537) | 6148 | kalloc.6144 | 6144 | **4** |
| 0x1808 | resize(1538) | 6152 | kalloc.6144 | 6144 | **8** |
| 0x2000 | resize(2048) | 8192 | kalloc.8192 | 8192 | 0 |
| 0x2004 | resize(2049) | 8196 | kalloc.8192 | 8192 | **4** |

The overflow size = `(input+0x7C & ~3) - kalloc_zone_capacity`.

## UPDATE: Crash Path Analysis

The crash PC at kext+0xb364 is actually in the **cleanup path** (IOFreeTypeImpl)
after `queue_io_gated` returns. The OOB does not happen in the vector::resize +
memmove code shown above — that path requires specific +0x7C values to overflow.

The actual OOB happens deeper in the call chain:
```
startEncoderExt → queue_io_gated → setupBuffersForCoding_gated
  → doRestOfBufferSetupForEncode_gated
```

When `+0x30` is a non-zero invalid value (not a real IOSurface ID), the driver's
internal state becomes inconsistent between the IOSurface dimensions and the
DMA buffer setup. The OOB occurs during buffer preparation, not during the
scan data vector copy.

This means the OOB is triggered by:
1. Setting +0x30 to any non-zero value (enters IOSurface mode)
2. No valid IOSurface exists with that ID
3. Driver proceeds with inconsistent buffer state
4. Buffer operation overflows during encode/decode setup

The vector::resize + memmove path (controlled by +0x7C) is a SEPARATE overflow
that requires +0x7C values crossing kalloc zone boundaries. Both are valid OOB
vectors, but the +0x30=1 deterministic trigger uses the IOSurface mismatch path.

## Deterministic OOB Values

To trigger a controlled 4-byte overflow in kalloc.6144:
```
input+0x7C = 0x1804
```

To trigger a controlled 4-byte overflow in kalloc.4096:
```
input+0x7C = 0x1004
```

The attacker controls:
1. **Which zone** the allocation lands in (via +0x7C value range)
2. **How many bytes overflow** (via +0x7C exceeding zone boundary)
3. **What data overflows** (via +0x84 content — "CORRUPT!" confirmed in registers)

## CRITICAL UPDATE: Hardware DMA Overflow (from deep Ghidra RE)

The OOB triggered by `+0x30=1` (IOSurface mode with invalid ID) is NOT a software
memmove overflow. It is a **hardware DMA overflow** from the JPEG accelerator.

### The Actual Overflow Mechanism

```
startEncoderExt (sel 5)
  → queue_io_gated
    → setupBuffersForCoding_gated
      → IOSurface lookup by ID (input+0x30)
      → Map IOSurface memory descriptor into DART (IOMMU)
      → doRestOfBufferSetupForEncode_gated
        → AppleJPEGDart::mapMemoryDescriptor (dest surface)
        → AppleJPEGDart::mapMemoryDescriptor (source surface)
        → Store DMA physical addresses in request
    → RequestHandling::requestSetup
    → begin_io_gated
      → Program JPEG hardware with dimensions from input struct
      → JPEG hardware DMA writes encoded data to mapped buffer
      → Buffer size from IOSurface, dimensions from attacker input
      → >>> HARDWARE DMA WRITES PAST BUFFER BOUNDARY <<<
```

When `+0x30` contains an invalid IOSurface ID, the driver's lookup returns
a surface that doesn't match the dimensions specified in `+0x14` (width) and
`+0x18` (height). The JPEG hardware is programmed to encode at the attacker's
dimensions but writes to a buffer sized for the (smaller) actual surface.

### Why PGZ Catches It

PGZ places guard pages at kalloc zone boundaries. The JPEG hardware DMA write
hits the guard page and faults. But PGZ is:
1. **Probabilistic** — doesn't guard every allocation
2. **macOS 26+ only** — not present on older macOS, iOS, watchOS, tvOS
3. **Zone-specific** — doesn't cover all allocation paths

### Impact

A hardware DMA overflow is MORE dangerous than a software memmove because:
1. DMA bypasses CPU-side memory protections (KASAN, stack cookies, etc.)
2. DMA writes directly to physical memory via DART mappings
3. The JPEG hardware writes compressed image data — partially attacker-controlled
4. DART bypass SIDs could extend the write range (see V-047 chain analysis)
5. Combined with NECP heap grooming, adjacent physical pages can be targeted
