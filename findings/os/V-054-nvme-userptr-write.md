# V-054: IOEmbeddedNVMeBlockDevice User Pointer Write from Unprivileged

**Severity:** MEDIUM (kernel writes to user-supplied pointer, no entitlement check)
**Category:** User Pointer Dereference / Information Disclosure
**Attack Vector:** Local, unprivileged
**Status:** CONFIRMED
**Date:** 2026-04-15

## Summary

IOEmbeddedNVMeBlockDevice selector 0 takes a userspace pointer as scalar
input and writes 512 bytes of NVMe controller data to it. No entitlements
required. 14 additional selectors attempt similar pointer operations.

## Proof

```c
uint8_t buffer[4096] = {0};
uint64_t in[] = {(uint64_t)buffer};
IOConnectCallScalarMethod(conn, 0, in, 1, NULL, NULL);
// buffer now contains 512 bytes of NVMe controller statistics
```

## Data Returned

512 bytes of NVMe device statistics including:
- Controller identification data
- Performance counters
- Device-internal state

## Selector Map

| Sel | Input | Result |
|-----|-------|--------|
| 0 | userptr | **SUCCESS — writes 512 bytes** |
| 2,6-10,13-17,21-23 | userptr | KERN_INVALID_ADDRESS (copyin fails) |
| 4,11,12,18 | none | SUCCESS (returns data via scalars) |

## Implications

The driver trusts user-supplied pointers without entitlement verification.
On iOS, this is sandbox-gated. On macOS, any process can call it.
This is another instance of the mobile-to-mac trust model gap (V-class).

The sel 0 write path works. The other 14 selectors that return
KERN_INVALID_ADDRESS with both NULL and valid pointers may need
specific struct layouts or multi-scalar inputs to function.
