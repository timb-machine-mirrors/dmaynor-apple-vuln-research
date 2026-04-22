# V-047 Targeted PoC Design Analysis

## RE-Derived Vulnerability Mechanics

### The Copy Path (startDecoderExt, offset +0x1a4)

When `param_2[0x30] != 0` (the "external buffer" path):

```
uVar4 = *(uint *)(param_2 + 0x7c);         // copy_length from user input
std::vector<uint32>::resize(uVar4 >> 2);    // allocate (copy_length / 4) uint32 elements
memcpy(buf, param_2 + 0x84, uVar4 & ~3);   // copy (copy_length & ~3) bytes
if (buf_end - buf_start < uVar11) brk;     // POST-copy bounds check
```

### Exact Relationship: input[0x7c] and Overflow Size

| Expression | Value | Meaning |
|---|---|---|
| `input[0x7c]` | N | Raw copy length from user |
| `N >> 2` | N/4 | Vector element count (uint32 elements) |
| `(N >> 2) * 4` | `N & ~3` | Bytes requested from allocator |
| `N & ~3` | same | Bytes actually memcpy'd |
| `kalloc_bucket(N & ~3)` | B | Actual allocation from zone allocator |
| `(N & ~3) - B` | delta | OOB write amount (positive = overflow) |

Key insight: `vector_bytes == memcpy_size` when N is 4-byte aligned. The overflow
comes from the gap between what the allocator's zone bucket provides (B) and what
memcpy writes (N & ~3). Since kalloc rounds UP, normally B >= request and there is
no overflow on the destination side.

### Where the Overflow Actually Occurs

The memcpy copies FROM `param_2 + 0x84` (user input) INTO the vector buffer.
The vector buffer lives in a kalloc zone. The source data (user input) has a
fixed size delivered by IOKit's struct method.

**Two overflow scenarios:**

1. **Source OOB (read past input):** If `copy_length > (input_size - 0x84)`, the
   memcpy reads past the end of the user-supplied struct into adjacent kernel
   heap memory. This is an information leak into the vector, which may be
   readable back.

2. **Destination OOB (write past vector):** If the vector's actual backing
   allocation is smaller than `copy_length & ~3`. This happens if:
   - The vector implementation under-allocates (e.g., capacity < size after resize)
   - Integer overflow in the size calculation (e.g., very large N >> 2 wraps)
   - The kalloc zone provides less than requested (doesn't happen in practice)

The post-copy check `if (buf_end - buf_start < copy_size)` uses the VECTOR's
logical bounds, not the kalloc bucket bounds. If the vector correctly tracks
its size, this check should catch scenario 2. But the check happens AFTER
the memcpy — the corruption has already occurred.

### Why the Check-After-Copy Matters

The `brk #0x800` is a **post-copy assertion** — it panics the kernel to prevent
further execution with corrupted state. But the memcpy has already written
out-of-bounds. On a system with PGZ (Probabilistic Guard Zones), the zone
guard page might catch the write during memcpy. On a system without PGZ
(or when PGZ doesn't activate), the corruption persists until the brk.

This is the classic "check after use" vulnerability pattern.

## Targetable kalloc Zones

By varying `input[0x7c]`, we control which kalloc zone the vector lands in:

| input[0x7c] | vector_bytes | Target Zone | Bucket Size |
|---|---|---|---|
| 0x10 | 0x10 | kalloc.16 | 16 |
| 0x40 | 0x40 | kalloc.64 | 64 |
| 0x80 | 0x80 | kalloc.128 | 128 |
| 0x100 | 0x100 | kalloc.256 | 256 |
| 0x200 | 0x200 | kalloc.512 | 512 |
| 0x400 | 0x400 | kalloc.1024 | 1024 |
| 0x1000 | 0x1000 | kalloc.4096 | 4096 |
| 0x2000 | 0x2000 | kalloc.8192 | 8192 |
| 0x4000 | 0x4000 | kalloc.16384 | 16384 |
| 0x8000 | 0x8000 | kalloc.32768 | 32768 |

Values that cross zone boundaries (e.g., 0x1004 requesting 4100 bytes from
kalloc.6144) have slack bytes. Values exactly at zone boundaries have zero slack.

The most interesting values for exploitation are those just ABOVE a zone boundary,
where the copy writes into the slack area between the vector data and the end of
the kalloc bucket. While this isn't a traditional OOB (it's within the bucket),
it corrupts memory that the vector doesn't own conceptually.

## Why Existing PoCs Used 4096-byte Input

The existing PoCs (`v047_lr_hunt`, `v047_mte_compare`, `v047_controlled_lr`) all:

1. Used `input_size = 4096` (one page)
2. Did NOT set `input[0x7c]` (left as 0 from memset)
3. Set `input[0x30] = 1` to take the vector code path
4. Filled offsets 0x5C+ with marker data

With `input[0x7c] = 0`:
- `resize(0)` creates an empty vector
- `memcpy(buf, input+0x84, 0)` copies zero bytes
- No vector overflow occurs

The panics observed were NOT from the vector copy path. They came from the
JPEG request object (`JpegRequest`) being initialized with invalid field values
(dimensions, subsampling mode, etc.) and then processed by the hardware JPEG
decoder, causing corrupted DMA state or invalid memory access during decode.

The 4096-byte size was chosen because it's the natural page size and what
IOConnectCallStructMethod commonly uses. Larger inputs work — IOKit supports
struct inputs up to the mach message size limit. For the targeted PoC, the
input size just needs to be >= `0x84 + copy_length` to have fully controlled
source data.

## Vector Capacity vs Requested Size Gap

In XNU's kernel C++ runtime (libkern), `std::vector::resize(N)`:
- If N > current capacity: allocates new buffer via `kalloc(N * sizeof(T))`
- Sets size = N, capacity = N (exact allocation, no growth factor)
- Unlike userspace libcxx which uses 2x growth, kernel vectors allocate exactly

So `resize(input[0x7c] >> 2)` allocates exactly `(input[0x7c] >> 2) * 4` bytes
= `input[0x7c] & ~3` bytes. The kalloc allocator then rounds this up to the
zone bucket size.

The gap between "what the vector thinks it has" (`input[0x7c] & ~3`) and
"what kalloc actually gave" (bucket size) is normally POSITIVE slack that's
harmless. The vector's internal `_end` pointer reflects the logical size,
not the bucket size. The post-copy check uses these pointers.

For the targeted PoC, the most reliable approach is to use values where
`copy_length & ~3` exceeds the vector's logical allocation, exploiting the
window between memcpy completion and the brk assertion.

## Recommended Test Values

For `--calc` mode validation:

| copy_length | Expected behavior |
|---|---|
| 0x100 | Safe — vector = 256B, bucket = kalloc.256, exact fit |
| 0x104 | Vector = 260B, bucket = kalloc.288, 28B slack, no OOB |
| 0x0 | Degenerate — empty vector, no copy |
| 0xF00C | Large — 61452B, exceeds max kalloc zone, goes to kmem_alloc |
| 0xFFFFFFFC | Near-overflow — resize gets 0x3FFFFFFF elements = 0xFFFFFFFC bytes |
| 0x04 | Minimal — 1 element, 4 bytes, kalloc.16 |

Run `--calc-table` to see the full zone boundary analysis.
