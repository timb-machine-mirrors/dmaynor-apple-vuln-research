# V-050: IOSurface fClientTask Race Condition

**Severity:** MEDIUM-HIGH (race condition in kernel IOSurface lifecycle)
**Category:** Race Condition / Potential Use-After-Free
**Attack Vector:** Local, unprivileged
**Status:** OBSERVED via kernel logs, needs reproduction
**Source:** System log analysis (FINDING-SL-04)

## Summary

Kernel logs show repeated errors from `IOSurfaceRoot::lookupSurfaceFromClient`:
```
SID: 0x0 task: <ptr> buffer: 0  buffer->fClientTask = 0 not found
```

This fires when an IOSurface lookup finds a surface whose `fClientTask` has been
cleared (set to NULL), indicating the owning task died or disconnected while
another thread was looking up the surface. The error correlates with heavy
IOKit UserClient open/close cycling from our research tools.

## Code Analysis

`IOSurfaceRoot::lookupSurfaceFromClient` (at 0xfffffe000a80973c):
1. Takes IOLock at self+0x138
2. Calls `find_surface(surfaceID, task, userClient)`
3. If found, calls `tryRetain` on the surface
4. Unlocks

The lock prevents concurrent find+retain, but `find_surface` encounters
surfaces with `fClientTask == NULL` — meaning the task pointer was cleared
between the surface being indexed and the lookup occurring.

## Trigger Conditions

Observed during rapid IOKit connection open/close cycles (our fuzzer
opening 200+ AppleAVD/AppleJPEGDriver connections). The race window is:
1. Process A creates IOSurface (sets fClientTask = A's task)
2. Process A dies or closes connection
3. fClientTask is set to NULL
4. Process B looks up the same surface ID before cleanup completes
5. find_surface sees fClientTask == NULL → error

## Exploitation Potential

If the `tryRetain` check can be bypassed (e.g., via timing or if the surface
is not yet being freed), the returned surface pointer may reference stale data.
This would be a **use-after-free on IOSurface kernel objects** — directly
in the IOSurface zone we identified earlier (iokit.IOSurface, 992 bytes).

## Reproduction Strategy

1. Create many IOSurface objects
2. Rapidly close connections while another thread looks them up
3. Monitor kernel logs for the fClientTask error
4. If the error rate is high, attempt to use the returned surface

## Deep Analysis: find_surface Internals (from kext disassembly)

### Function Flow (IOSurfaceRoot::find_surface)

```
1. Validate surfaceID < self+0xD8 (surface count)
2. Load array base: self+0xD0 (PAC-signed base pointer)
3. Compute array[surfaceID]: PAC-checked bounds, then raw load
4. Load surface = array[surfaceID]  ← NO PAC on individual entries!
5. If surface == NULL → return NULL
6. Compare surface->surfaceID (+0x10) with requested → PANIC if mismatch!
7. Load surface->ownerTask (+0x170) → THIS is fClientTask
8. If task matches → return surface
9. If not → check userClient knows_surface
10. If not → log error "fClientTask = 0 not found"
```

### Critical Finding: Panic on ID Mismatch

At `0xfffffe000a809570`, if `array[surfaceID]->surfaceID != surfaceID`:
```asm
ldr w8, [x21, #0x10]     ; load surface->surfaceID  
bl  _panic                ; KERNEL PANIC!
```

If the surface array entry is corrupted to point to attacker-controlled
memory, the attacker controls what gets read at +0x10. If it doesn't match
the expected ID, the kernel panics with attacker-controlled register state.
If it DOES match, the code continues reading from the fake surface.

### Surface Array Properties

- Location: IOSurfaceRoot+0xD0 (PAC-signed pointer)
- Entry size: 8 bytes (raw IOSurface* pointers, NOT individually PAC-signed)
- Baseline: ~126 entries (1008 bytes) → kalloc.1024
- V-047 CAN target kalloc.1024 (set input[0x7C] = 1024)

### Chain Assessment

V-047 + V-050 chain is **theoretically viable** but requires:
1. V-047 stale data landing in the same kalloc.1024 zone as the surface array
2. The array allocation reusing the stale slot
3. Overcoming grow-copy semantics (new array copies from old before freeing old)

The surface array entries being un-PAC'd raw pointers is the key gap:
Apple PAC-protects the array BASE but not individual ENTRIES within it.
