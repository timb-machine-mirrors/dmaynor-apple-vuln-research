# AMFI flushAllValidations Race Condition Analysis

**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26.3.2 Tahoe (25D2140)
**Date:** 2026-03-13
**Type:** Static analysis only — NO active AMFI probing (TXM kernel panic risk)
**Phase:** 9.1

---

## Summary

AMFI UserClient selector 4 (`flushAllValidations`) succeeds from an unprivileged process and calls the XNU kernel function `cs_blob_reset_cache()`. This atomically increments a global generation counter (`cs_blob_generation_count`) by 2, invalidating the cached code signing validation state for all vnodes. On the next `exec()` of any binary, the kernel detects the stale generation and forces full revalidation through `mac_vnode_check_signature()` (AMFI/TXM).

**Verdict: The TOCTOU race is NOT practically exploitable.** Five independent defense layers prevent it: SSV (sealed system volume), TXM hardware-isolated validation, permanent blob invalidation on write, page-level hash verification, and CS_KILL enforcement.

**Residual value:** DoS primitive (performance degradation) and theoretical chain component (requires additional trust cache manipulation bug to be useful).

---

## Mechanism

### cs_blob_reset_cache() (XNU bsd/kern/ubc_subr.c)

```c
void cs_blob_reset_cache()
{
    /* incrementing odd no by 2 makes sure '0' is never reached. */
    OSAddAtomic(+2, &cs_blob_generation_count);
    printf("Reseting cs_blob cache from all vnodes. \n");
}
```

- Atomic increment of a 32-bit counter (initialized to 1, always odd)
- Does NOT iterate vnodes, free memory, or touch trust caches
- Single atomic operation — extremely fast

### Generation Count Check (exec path)

```c
int ubc_cs_generation_check(struct vnode *vp)
{
    int retval = ENEEDAUTH;
    vnode_lock_spin(vp);
    if (UBCINFOEXISTS(vp) && vp->v_ubcinfo->cs_add_gen == cs_blob_generation_count) {
        retval = 0;  // Current generation — cached validation trusted
    }
    vnode_unlock(vp);
    return retval;
}
```

If generation mismatch returns ENEEDAUTH, forces `ubc_cs_blob_revalidate()` which calls `mac_vnode_check_signature()` (AMFI MACF hook) for full re-check.

### Legitimate Callers

1. `kern_trustcache.c` — after unloading a trust cache (requires `com.apple.private.unload-trust-cache` entitlement)
2. AMFI UserClient selector 4 — callable unprivileged (the finding)

---

## Defense Layers (Why Race Fails)

### 1. SSV (Sealed System Volume)
- System volume: `/dev/disk3s1s1` mounted `(apfs, sealed, local, read-only, journaled)`
- Authenticated Root: enabled
- Every binary under `/System`, `/usr/bin`, `/usr/lib`, `/sbin`, `/bin` is cryptographically immutable
- dyld shared cache on sealed Cryptexes volume

### 2. TXM Hardware-Isolated Validation
- On A18 Pro, code signing validation runs in TXM at GL0 (hardware-isolated from XNU at EL1)
- Kernel string: `"reconstitution required when code signing monitor is enabled"`
- TXM requires full signature reconstitution from disk — does not trust XNU-cached state
- Cannot race against a separate hardware privilege domain

### 3. Permanent Blob Invalidation
- Kernel string: `"CODESIGNING: can not re-validate a previously invalidated blob, reboot or create a new file."`
- `csvnode_invalidate_flags()` is called when a file is opened for writing
- One-way operation — even restoring original bytes does not undo the invalidation
- Explicit anti-race design

### 4. Page-Level Hash Verification
- `cs_validate_page()` checks each page hash on every page fault
- Not just at exec time — every page is independently verified
- Modified pages fail immediately regardless of blob-level validation state

### 5. CS_KILL Enforcement
- `security.mac.amfi.forced_cs_kill=1` on this system
- Any process that becomes code-signing-invalid is killed immediately
- No grace period, no fallback

---

## Impact Assessment

### What Calling flushAllValidations Actually Does

| Effect | Severity | Notes |
|--------|----------|-------|
| Performance degradation | Low-Medium | Every binary must re-validate on next exec (system-wide) |
| Kernel printf noise | Informational | `"Reseting cs_blob cache from all vnodes."` logged |
| Force re-check of trust cache state | Theoretical | If trust cache changed since last validation, new state picked up |
| Code signing bypass | **None** | TXM, SSV, permanent invalidation, page hashing all prevent this |

### DoS Potential

Repeatedly calling selector 4 from an unprivileged process forces continuous revalidation of all binaries on every exec. This causes:
- System-wide performance degradation
- Every process launch takes the slow path through AMFI/TXM validation
- Potential kernel log spam

However, this is a low-impact DoS — the system still functions, just slower.

### Theoretical Chain Value

The flush primitive is only useful if combined with:
1. A trust cache manipulation bug (to change what AMFI considers valid during forced re-check)
2. A TXM bypass (to skip hardware-isolated validation)
3. A way to suppress `csvnode_invalidate_flags()` (to prevent permanent invalidation on write)

None of these exist in current findings. The primitive is archived for future chain analysis but has no standalone exploitation value.

---

## What Flush Does NOT Affect

- Already-mapped executable pages (remain valid until paged out and re-faulted)
- Already-running processes (continue executing with cached pages)
- Trust caches (CDHash lookup tables managed by TXM, separate from validation cache)
- CS_VALID flag on individual blobs (set/cleared independently by write tracking)
- dyld shared cache (sealed, already memory-mapped)

---

## Key Kernel Symbols

| Symbol | Address | Purpose |
|--------|---------|---------|
| `_cs_blob_reset_cache` | `0xfffffe000794bd64` | Bumps generation count |
| `_csblob_invalidate_flags` | `0xfffffe00078ac7f0` | Permanent blob invalidation |
| `_csvnode_invalidate_flags` | `0xfffffe00078ac89c` | Permanent vnode CS invalidation |
| `_cs_valid` | `0xfffffe00078ac698` | Check blob validity |
| `_cs_blob_create_validated` | `0xfffffe00079488e4` | Create new validated blob |
| `_vnode_writecount` | `0xfffffe0007589e28` | Track active file writers |
| `flushAllValidations` (AMFI UC) | `0xffffff8001b26e46` (BKC) | IOKit selector 4 handler |

---

## Conclusion

AMFI selector 4 (`flushAllValidations`) is callable from unprivileged and performs a global code signing validation cache flush. This is a design concern (intended for trust cache management which requires entitlements), but the direct security impact is limited to performance degradation. The TOCTOU race is infeasible due to five independent defense layers. The primitive has theoretical chain value only if combined with trust cache manipulation or TXM bypass bugs that do not currently exist in our findings.

**Recommendation:** Mark as low-severity design issue. Archive as exploitation primitive for future chain analysis. Focus deeper investigation on trust cache insertion (AMFI sel 3/5) and TXM boot state machine (sel 11/16) — but these require static analysis only due to TXM panic risk.
