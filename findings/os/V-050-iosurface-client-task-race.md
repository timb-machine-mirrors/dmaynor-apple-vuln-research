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
