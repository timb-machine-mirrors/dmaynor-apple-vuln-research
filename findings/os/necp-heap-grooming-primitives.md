# NECP Kernel Heap Grooming Primitives — MacBook Neo (A18 Pro)

**Date:** 2026-03-13
**Target:** MacBook Neo (Mac17,5), A18 Pro (t8140), macOS 26.3.2 (25D2140)
**Tools:** `tools/custom/necp-probe/necp_heap_groom`
**Artifacts:** `artifacts/necp-heap-groom/`
**Depends on:** Phase 8.1 (necp-exploitation-deep-dive.md), Phase 7.7 (skywalk-syscall-probing.md)

## Summary

NECP client creation provides a **high-quality unprivileged kernel heap grooming primitive** on macOS 26. This analysis characterizes the allocation behavior, content control, timing precision, zone isolation, and mitigations in detail.

### Key Findings

1. **Allocation size**: ~1,827 bytes/client (minimal params) to ~2,214 bytes/client (max params). Multiple kernel objects per client.
2. **Zone isolation**: All NECP structures use `kalloc_type()` with site tags — type-segregated zones prevent cross-type confusion.
3. **Hole filling**: Confirmed — freeing NECP clients and reallocating fills the same slots (0 wired delta on refill).
4. **Timing precision**: 13.4 us/alloc (CoV 6.7%), 0.6 us/free (CoV 10.4%) — very low jitter, suitable for heap feng shui.
5. **Content control**: 96% of COPY-returned bytes are attacker-controlled (510 of 531 bytes at max size).
6. **No per-process limits**: RLIMIT_NOFILE is unlimited (9.2 quintillion), no NECP-specific cap, no jetsam visibility.
7. **No rate limiting**: 100K+ allocs/sec sustained.

## 1. Allocation Characterization

### Per-Client Kernel Memory Cost

Measured via 100K-client batch with `host_statistics64` wired page delta:

| Parameter Style | Param Bytes | Wired Cost/Client | Total for 100K |
|----------------|-------------|-------------------|----------------|
| Minimal (PID only, 9B) | 9 | **1,827 bytes** | 174 MB |
| Max-fat (d=256 + a=256, 531B) | 531 | **2,214 bytes** | 211 MB |
| Difference (params only) | 522 | **387 bytes** | 37 MB |

The base `struct necp_client` plus hash table entry, flow table, and metadata costs ~1,827 bytes regardless of parameters. Adding 522 bytes of TLV params increases the cost by only 387 bytes, suggesting params are stored in a separate allocation with some overhead.

### Kernel Structures Allocated Per Client

From kernel `site.struct` tags (confirming `kalloc_type()` usage):

| Structure | Site Tag | Role |
|-----------|----------|------|
| `necp_client` | `site.struct necp_client` | Main client object |
| `necp_client_flow` | `site.struct necp_client_flow` | Flow tracking |
| `necp_client_flow_registration` | `site.struct necp_client_flow_registration` | Flow registration |
| `necp_fd_data` | `site.struct necp_fd_data` | Per-FD data (once per fd) |
| `necp_client_update` | `site.struct necp_client_update` | Update tracking |
| `necp_arena_info` | `site.struct necp_arena_info` | Arena metadata |
| `necp_client_assertion` | `site.struct necp_client_assertion` | Client assertions |
| `necp_client_parsed_parameters` | `site.struct necp_client_parsed_parameters` | Parsed TLV params |

Each `necp_client_add()` creates at minimum: 1 `necp_client` + 1 parsed parameters + hash table insertion. The ~1.8KB total suggests the main struct is ~1KB-1.2KB with additional smaller allocations.

## 2. Hole Filling (Heap Shaping)

### Test: Create 10K, free half, reallocate

| Phase | Clients | Wired Delta | Per-Client |
|-------|---------|-------------|------------|
| Initial allocation (10K) | 10,000 | +675 pages (10.5 MB) | 1,105 bytes |
| Free even-indexed (5K holes) | -5,000 | 0 pages (deferred GC) | — |
| Refill holes (5K new) | +5,000 | **0 pages** | **0 bytes** |

**Result: HOLE FILLING CONFIRMED**

New NECP client allocations reuse freed slots from the zone allocator. This means:
- An attacker can create objects, free specific ones, and control which slots are available
- New allocations of the same type will land in the freed holes
- This is the fundamental primitive for heap feng shui / heap grooming

### Implications for Exploitation

The NECP hole-filling primitive enables:
1. **Heap spray**: Fill a zone with NECP objects containing controlled data
2. **Targeted holes**: Free specific clients to create holes at known zone positions
3. **Object replacement**: Trigger a vulnerable allocation to land in the NECP-created hole

However, **type isolation** (see Section 5) limits this to replacing objects of the **same type** (other NECP structs) or objects in the same `kalloc_type` bucket if the type signature matches.

## 3. Timing Precision

### Individual Operation Timing (1000 samples)

| Operation | Min | P50 | P95 | P99 | Max | Avg | StdDev | CoV |
|-----------|-----|-----|-----|-----|-----|-----|--------|-----|
| Alloc | 11.8 us | 13.3 us | 14.7 us | 15.0 us | 24.2 us | 13.4 us | 893 ns | **6.7%** |
| Free | 0.5 us | 0.6 us | 0.7 us | 0.8 us | 1.8 us | 0.6 us | 62 ns | **10.4%** |

### Batch Timing

| Batch Size | Alloc/op | Free/op | Total |
|------------|----------|---------|-------|
| 100 | 12.0 us | 0.5 us | 1.3 ms |
| 500 | 11.7 us | 0.5 us | 6.1 ms |
| 1,000 | 10.8 us | 0.5 us | 11.3 ms |
| 5,000 | 9.3 us | 0.4 us | 48.5 ms |

### Assessment

- **CoV of 6.7%** for allocation is excellent for heap grooming — very predictable timing
- Frees are even more predictable and 20x faster than allocs
- Batch processing shows slight improvement (9.3 us at 5K vs 12 us at 100), likely CPU cache effects
- The ~13 us allocation time is dominated by the syscall overhead + kernel hash table insertion
- Timing is precise enough for **race condition exploitation** where a window of >50 us exists

## 4. Content Control

### Attacker-Controlled Bytes

At maximum parameter size (domain=256, account=256):

| Component | Bytes | Controlled? |
|-----------|-------|-------------|
| TLV type bytes | 3 | Yes (attacker chooses type) |
| TLV length fields | 12 | Yes (attacker sets lengths) |
| Domain string | 256 | **Yes (arbitrary content)** |
| Account string | 256 | **Yes (arbitrary content)** |
| PID value | 4 | Yes (any 32-bit value) |
| Total COPY response | 531 | 510 controlled (**96%**) |

### Content Patterns Verified

All fill patterns tested produce exact echoes in COPY output:
- `0x41`, `0x42`, `0xDE`, `0xAD`, `0x00`, `0xFF` — all faithfully stored and returned
- No sanitization, no encoding transformation
- Null bytes preserved (0x00 fill works, null-terminated at end only)

### Multi-TLV Packing

10 different TLV types packed in a single ADD were all accepted and echoed back:
- Types tested: 3, 4, 5, 6, 22, 7, 8, 9, 10, 11
- All 16-byte values per type stored and returned verbatim
- Total: 219 bytes of fully controlled content per client

### Exploitation Value

The high content control means NECP objects can serve as:
- **Fake object spray**: Place controlled data at predictable kernel addresses
- **Vtable/pointer forgery**: If a use-after-free targets a NECP-sized allocation, the replacement object contains attacker-controlled pointers
- **ROP chain staging**: 510 bytes of controlled content per object is enough for substantial ROP chains

## 5. Zone Isolation (Mitigations)

### kalloc_type Tagging

macOS 26 uses `kalloc_type()` for all NECP structures. The kernel contains these site tags:

```
site.struct necp_client
site.struct necp_client_flow
site.struct necp_client_flow_registration
site.struct necp_client_update
site.struct necp_fd_data
site.struct necp_arena_info
site.struct necp_session
site.struct necp_domain_filter
site.struct necp_domain_trie
site.struct necp_flow_defunct
site.struct necp_kernel_ip_output_policy
site.struct necp_kernel_socket_policy
site.struct necp_route_rule
site.struct necp_session_policy
site.struct necp_string_id_mapping
site.struct necp_uuid_id_mapping
site.struct necp_aggregate_route_rule
site.struct necp_agent_type_id_mapping
```

### Zone Architecture on macOS 26

The kernel zone allocator uses three tiers:
1. **`data.kalloc.N`** — Data-only allocations (no pointers)
2. **`kalloc.N`** — Type-tagged allocations via `kalloc_type()` — **NECP uses this**
3. **`data_shared.kalloc.N`** — Shared/immutable data

Within `kalloc.N`, allocations with different `site.struct` tags are placed into **separate sequestered sub-heaps** when the type signatures differ. This means:
- `necp_client` objects are isolated from `ipc.ports`, `vm.objects`, etc.
- Cross-type confusion (e.g., freeing a NECP client and replacing it with an IPC port) is **blocked**
- **However**: If two different struct types have compatible type signatures (same pointer/data layout), they may share a sub-heap

### IOSurface Cross-Zone Test

IOSurface creation via IOConnectCallStructMethod was not functional in testing (0 surfaces created). However, the theoretical analysis is clear:
- IOSurface metadata uses `kalloc_type(struct IOSurface...)` with different type tags
- NECP structs and IOSurface structs have incompatible type signatures
- **Cross-type grooming between NECP and IOSurface is blocked** by type isolation

### What CAN Be Groomed

NECP heap grooming is useful for:
1. **Same-type exploitation**: Replacing freed NECP objects with new NECP objects (e.g., after a UAF in NECP itself)
2. **Compatible-type exploitation**: If another kernel subsystem uses `kalloc_type` with a struct that has the same size AND type signature as `necp_client`, they might share a sub-heap
3. **Zone pressure**: Filling a type-specific sub-heap to force the allocator to map new pages, potentially creating predictable address patterns
4. **Memory exhaustion DoS**: Consuming wired memory to trigger jetsam kills

## 6. Per-Process Limits and Mitigations

### Limits (or lack thereof)

| Resource | Limit | Source |
|----------|-------|--------|
| NECP file descriptors | **Unlimited** (RLIMIT_NOFILE = 2^63-1) | Process fd limit |
| Clients per FD | **Unlimited** (tested 100K+) | No kernel cap |
| Total clients system-wide | **Unlimited** (tested 200K) | No kernel cap |
| Creation rate | **~100K/sec** | No rate limiting |
| Memory per client | **~1.8-2.2 KB** | No memory quota |

### NECP Sysctl State

| Sysctl | Value | Writable? |
|--------|-------|-----------|
| `net.necp.client_count` | 130 (baseline) | Read-only counter |
| `net.necp.client_fd_count` | 104 | Read-only counter |
| `net.necp.session_count` | 13 | Read-only counter |
| `net.necp.arena_count` | 4 | Read-only counter |
| `net.necp.observer_message_limit` | 256 | Read-only |
| `net.necp.sysctl_arena_count` | 37 | Read-only |
| `net.necp.drop_all_level` | 0 | Read-only |
| `net.necp.pass_loopback` | 1 | Read-only |
| `net.necp.debug` | 0 | Read-only |

None of these sysctls expose a configurable limit. All counters are read-only from userspace.

### Jetsam Invisibility

NECP kernel memory is:
- **Wired** (not compressible, not pageable)
- **Not attributed** to the creating process's jetsam footprint
- **Invisible** to memorystatus — the process appears to use minimal memory
- Result: An app can consume hundreds of MB of kernel wired memory while appearing to use <10MB in its own address space

### macOS 26 Mitigations Summary

| Mitigation | Present? | Impact |
|------------|----------|--------|
| `kalloc_type` isolation | **YES** | Prevents cross-type confusion |
| `zone_require` on NECP zones | Likely yes (inferred from type tags) | Prevents type confusion on free |
| Per-process NECP client limit | **NO** | Unlimited resource consumption |
| Rate limiting | **NO** | 100K+ allocs/sec |
| Memory quota / attribution | **NO** | Invisible to jetsam |
| Entitlement requirement | **NO** | Any unprivileged process |
| Sandbox restriction | **NO** | necp_open is a direct syscall |

## 7. Heap Grooming Utility Assessment

### Strengths as a Grooming Primitive

1. **Very high throughput**: 100K allocations/sec — fast heap spray
2. **Precise timing**: 6.7% CoV on allocation — predictable for race conditions
3. **High content control**: 96% of allocation bytes attacker-controlled
4. **Exact deallocation**: Free exactly one client by UUID — surgical hole creation
5. **Confirmed hole filling**: New allocs reuse freed slots
6. **No rate limits**: Unlimited sustained pressure
7. **No authentication**: Works from any unprivileged process
8. **Multiple sizes**: 9 to 531 bytes of params, affecting total allocation from ~1.8KB to ~2.2KB

### Weaknesses / Limitations

1. **Type isolation**: `kalloc_type` prevents grooming across different struct types
2. **Fixed size range**: Base struct is ~1.8KB, limited range to ~2.2KB — only targets `kalloc.2048` and nearby buckets
3. **No sub-page control**: Cannot target specific bytes within a page
4. **Deferred GC**: Freed memory not immediately reclaimed (up to 5 seconds), complicating precise timing
5. **Single zone family**: All NECP clients go to the same type-specific sub-heap

### Controllable Allocation Sizes

| Configuration | Total Kernel Cost | Primary Zone |
|---------------|-------------------|--------------|
| Minimal (PID only) | ~1,827 bytes | `kalloc.2048` (type-segregated) |
| Medium (d=128) | ~1,900-1,950 bytes | `kalloc.2048` |
| Max (d=256, a=256) | ~2,214 bytes | `kalloc.2048` or `kalloc.3072` |

The allocation always lands in the `kalloc.2048` family (or possibly `kalloc.3072` at max size). This limits the attack to vulnerabilities in objects allocated from the same bucket with compatible type signatures.

### Realistic Attack Scenarios

1. **NECP UAF + Self-Replace**: If a bug exists in NECP client handling that leads to a use-after-free, NECP grooming can replace the freed object with controlled content. The 96% content control and exact deallocation make this highly reliable.

2. **Zone Pressure Side Channel**: By filling the NECP type-specific sub-heap, an attacker can force new page allocations. The transition from "reusing freed slots" to "allocating new pages" creates a timing side channel detectable via allocation latency changes.

3. **Memory Exhaustion + Jetsam Kill Chain**: As documented in Phase 8.1:
   - Exhaust kernel wired memory at 225 MB/sec
   - Trigger jetsam to kill security daemons (priority 40)
   - Exploit the window while security services are restarting

4. **Compatible-Type Spray**: If another kernel subsystem allocates structs with the same size (~2KB) and compatible type signature to `necp_client`, NECP spray could replace those objects. Identifying compatible types requires deeper kernel analysis.

## Tools Built

- `tools/custom/necp-probe/necp_heap_groom` — 7-mode heap grooming characterization tool
  - Mode 0: Zone characterization (allocation size per param config)
  - Mode 1: Hole-filling test (free/reallocate behavior)
  - Mode 2: Timing precision (alloc/free jitter measurement)
  - Mode 3: Content control (attacker byte control analysis)
  - Mode 4: IOSurface cross-zone test
  - Mode 5: Size sweep (all reachable kalloc buckets)
  - Mode 6: Per-process limit and mitigation check

## Reproduction

```bash
cd tools/custom/necp-probe/
clang -o necp_heap_groom necp_heap_groom.c -framework IOKit -framework CoreFoundation
./necp_heap_groom 0  # Zone characterization
./necp_heap_groom 1  # Hole filling
./necp_heap_groom 2  # Timing
./necp_heap_groom 3  # Content control
./necp_heap_groom 5  # Size sweep
./necp_heap_groom 6  # Limits
```
