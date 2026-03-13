# NECP Same-Zone Type Confusion Search — MacBook Neo (A18 Pro)

**Date:** 2026-03-13
**Target:** MacBook Neo (Mac17,5), A18 Pro (t8140), macOS 26.3.2 (25D2140)
**Method:** Zone enumeration via `mach_zone_info()`, cross-reference with NECP site tags
**Depends on:** Phase 9.3 (necp-heap-grooming-primitives.md)

## Summary

`kalloc_type()` type segregation in macOS 26 effectively prevents NECP-based cross-type confusion. NECP structures are isolated into their own type-specific sub-zones within `kalloc.2048`. No viable same-zone type confusion target was identified. The `kalloc.2048` bucket exists as 5 separate zones (not one shared pool), and type tagging further isolates allocations within those zones.

## Zone Architecture for 2048-Byte Allocations

macOS 26 splits `kalloc.2048` into multiple distinct zones:

| Zone | Element Size | Current Count | Purpose |
|------|-------------|---------------|---------|
| `kalloc.2048` | 2048 | 515 | Default typed kalloc zone |
| `data.kalloc.2048` | 2048 | 6 | Pure data (no pointers) |
| `data_shared.kalloc.2048` | 2048 | 358 | Shared data zone |
| `early.kalloc.2048` | 2048 | 20 | Boot-time allocations |
| `data.mbuf.cluster.2k` | 2048 | 88 | Network mbuf clusters |

Additionally, adjacent zones that could interact in edge cases:
- `threads` (elem=2168, count=2242) — thread structures, separate zone
- `Per-task ledger` (elem=2200, count=628) — task accounting, separate zone
- `Coalition task ledgers` (elem=2200, count=579) — coalition accounting, separate zone
- `kalloc.1664` (elem=1664, count=251) — smaller bucket, separate zone

## kalloc_type Isolation Analysis

### What kalloc_type Does (macOS 26 / XNU)

`kalloc_type()` adds a `site.struct` annotation to each allocation site. The kernel uses these to:

1. **Type-tag each allocation** with the struct type name
2. **Segregate allocations** so different struct types don't share the same memory pages
3. **Enforce at free** via `zone_require()` — freeing to wrong type zone = panic

This means NECP's `struct necp_client` (the main ~1.2KB structure) lands in a sub-zone ONLY shared with other `necp_client` allocations, NOT with arbitrary `kalloc.2048` objects.

### NECP Type Tags (18 identified in Phase 9.3)

| Structure | Site Tag | Approx Size | Zone Bucket |
|-----------|----------|-------------|-------------|
| `necp_client` | `site.struct necp_client` | ~1200B | kalloc.2048 (type-segregated) |
| `necp_client_flow` | `site.struct necp_client_flow` | ~200B | kalloc.256 or similar |
| `necp_client_flow_registration` | `site.struct necp_client_flow_registration` | ~150B | kalloc.192 or similar |
| `necp_fd_data` | `site.struct necp_fd_data` | ~300B | kalloc.384 or similar |
| `necp_client_update` | `site.struct necp_client_update` | Variable | Various |
| `necp_arena_info` | `site.struct necp_arena_info` | ~100B | kalloc.128 or similar |
| `necp_client_assertion` | `site.struct necp_client_assertion` | ~50B | kalloc.64 or similar |
| `necp_client_parsed_parameters` | `site.struct necp_client_parsed_parameters` | ~600B | kalloc.768 or similar |

The main `necp_client` struct is the only one that lands in `kalloc.2048`, and it's type-segregated.

## Objects in kalloc.2048 (Potential Confusion Targets)

From zone enumeration, `kalloc.2048` has 515 active objects. Without kernel debugging (SIP prevents dtrace on kernel), we cannot enumerate individual type tags. However, we can reason about what allocates in this range:

### Likely Inhabitants of kalloc.2048 (by size analysis)

Objects that would land in `kalloc.2048` (structs sized 1537-2048 bytes):

1. **`necp_client`** — ~1200B padded to 2048 (our grooming primitive)
2. **Generic kalloc allocations** — any `kalloc(1537..2048)` in kernel code
3. **IOKit/DriverKit internal buffers** — various subsystem allocations
4. **Filesystem metadata** — APFS/VFS temporary buffers
5. **Network stack buffers** — non-mbuf allocations

### Objects with Function Pointers in 1024-4096 Range

| Zone | Element Size | Count | Contains Function Pointers? |
|------|-------------|-------|---------------------------|
| `proc_task` | 3672 | 696 | YES — extensive vtable/callbacks |
| `threads` | 2168 | 2242 | YES — continuation pointers |
| `socket` | 960 | 431 | YES — protocol switch |
| `iokit.IOSurface` | 992 | 183 | YES — vtable |
| `iokit.IOBufferMemoryDescriptor` | 232 | 1252 | YES — vtable |
| `kqueue workloop zone` | 264 | 13514 | YES — function pointers |

**CRITICAL: None of these share a zone with NECP clients.** Each is in its own dedicated zone (not kalloc), so type confusion is impossible.

## Type Confusion Feasibility Assessment

### Blocked by kalloc_type
- `necp_client` ↔ any other struct: **BLOCKED** — different type tags = different sub-zones
- NECP parameters (stored as data blob) could be in `data.kalloc.2048` or `data_shared.kalloc.2048` — but these are data-only zones (no function pointers)

### Blocked by Dedicated Zones
- `threads`, `proc_task`, `socket`, `ipc ports`, etc. — all have their own zones, never in kalloc

### Remaining Theoretical Vectors

1. **Same-type confusion (necp_client ↔ necp_client)**: Could one NECP client's data corrupt another NECP client? Only via UAF/double-free, and `zone_require` would enforce type correctness. Not useful for escalation.

2. **Non-typed kalloc in 2048 bucket**: If any kernel path uses raw `kalloc()` without `kalloc_type()`, it would land in the generic `kalloc.2048` zone (515 objects). But NECP uses typed allocation, so it's in a different sub-zone.

3. **data_shared.kalloc.2048 (358 objects)**: This zone holds data blobs shared between subsystems. If NECP parameter data lands here AND another subsystem reads from the same zone, there could be data confusion. But this requires:
   - Finding where NECP params are allocated (need kernel source or debugging)
   - Finding another subsystem that reads from same data zone
   - The data zone by definition has no function pointers to hijack

## Verdict

**NECP same-zone type confusion is NOT viable on macOS 26 Tahoe.** Three independent mitigations prevent it:

1. **`kalloc_type()` segregation**: NECP client structs are in their own type-specific sub-zone
2. **Dedicated zones**: High-value targets (threads, proc_task, sockets, IOKit objects) are in their own zones, not in any kalloc bucket
3. **`zone_require()` enforcement**: Freeing to wrong zone = kernel panic, preventing confused free paths

The NECP heap grooming primitive remains valuable for:
- DoS (memory exhaustion at 225 MB/sec)
- Timing oracle (precise allocation timing measurements)
- Future use IF a kernel vulnerability is found that allows breaking zone isolation

## Related Work

The `kalloc_type()` system was introduced to specifically prevent the class of attacks where heap spray in one type corrupts another type. Prior to this, all `kalloc(2048)` calls shared a single zone, enabling type confusion. The mitigation is effective as implemented on macOS 26.

## Tools Used
- `/tmp/zone_enum.c` — custom zone enumerator via `mach_zone_info()`
- Zone analysis from Phase 9.3 NECP grooming research
