# AppleKeyStore Deep Selector Analysis -- MacBook Air M5

**Device:** MacBook Air M5 (T8142, Mac17,3), macOS 26.3.1
**Date:** 2026-03-12
**Phase:** 5.7 (Deep Selector Analysis)
**Tool:** `tools/custom/air-m5-fuzzing/keystore_deep.c`
**Raw output:** `tools/custom/air-m5-fuzzing/artifacts/air-m5/keystore-deep-output.txt`

---

## Summary

All 51 selectors (0-50) are active (none return Unsupported/MIG_BAD_ID). Three selectors return SUCCESS with zero-arg input, three return NotPermitted, thirteen return NotPrivileged or 0xe00002f0, and thirty-two return BadArg. Many BadArg selectors reveal their expected argument count through transition probing.

| Category | Count | Selectors |
|----------|-------|-----------|
| SUCCESS (no-args) | 3 | 0, 1, 16 |
| NotPermitted | 3 | 8, 19, 32 |
| NotPrivileged | 11 | 5, 20, 21, 22, 33, 34, 36, 37, 38, 39, 41 |
| 0xe00002f0 (NotReadable) | 2 | 17, 35 |
| BadArg | 32 | 2-4, 6-7, 9-15, 18, 23-31, 40, 42-50 |

---

## Phase 1: Active Selector Map

All 51 selectors respond (none are unimplemented). This is notable -- the dispatch table covers the full 0-50 range.

### Timing Classes (no-args baseline)

| Class | Selectors | Avg Time |
|-------|-----------|----------|
| Fast (0-10 us) | Most BadArg, NotPermitted, NotPrivileged | 1-3 us |
| Medium (50-70 us) | 17, 35 (0xe00002f0) | ~52-57 us |
| Slow (100+ us) | 0, 1 (SUCCESS) | 100-155 us |
| Very Slow (>5ms, first call only) | 1 (first invocation) | 5293 us |

---

## Phase 2: Argument Count Mapping via Transitions

By sweeping scalar input counts 0-16, selectors that change their error code at a specific count reveal their expected argument count. When a selector returns BadArg with 0 scalars but transitions to NotPrivileged or NotPermitted at count N, it means the selector expects N scalar arguments, and at that count the code gets past argument validation into permission checking.

| Selector | Expected Scalars | Transition Pattern |
|----------|------------------|--------------------|
| 3 | 1 | BadArg -> NotPrivileged at count=1, back to BadArg at count=2 |
| 4 | 1 | BadArg -> NotPrivileged at count=1, back to BadArg at count=2 |
| 9 | 3-4 | BadArg -> NotPermitted at count=3-4, back to BadArg at count=5 |
| 10 | 2 | BadArg -> NotPermitted at count=2, back to BadArg at count=3 |
| 11 | 2 | BadArg -> NotPermitted at count=2, back to BadArg at count=3 |
| 12 | 3-4 | BadArg -> NotPermitted at count=3-4, back to BadArg at count=5 |
| 13 | 1 | BadArg -> NotPermitted at count=1, back to BadArg at count=2 |
| 18 | 3-4 | BadArg -> NotPermitted at count=3-4, back to BadArg at count=5 |
| 42 | 1 or 4-5 | Two transitions: count=1 and count=4-5 -> NotPrivileged |
| 43 | 1 | BadArg -> NotPrivileged at count=1, back at count=2 |
| 45 | 3 | BadArg -> NotPrivileged at count=3, back at count=4 |
| 46 | 3 | BadArg -> NotPrivileged at count=3, back at count=4 |
| 48 | 3 | BadArg -> NotPrivileged at count=3, back at count=4 |
| 49 | 2 | BadArg -> NotPrivileged at count=2, back at count=3 |
| 50 | 3 | BadArg -> NotPrivileged at count=3, back at count=4 |

**No-transition selectors** (BadArg for all scalar counts and struct sizes): 6, 7, 14, 15, 23-31, 40, 44, 47. These likely require a specific struct input format or combined scalar+struct input.

### Struct Input Probing

All selectors probed with struct sizes 0-4096 showed no transitions -- they returned the same error regardless of struct size. This means:
- SUCCESS selectors (0, 1, 16) accept any input shape (completely input-agnostic)
- BadArg selectors expect scalar-only input with correct count
- NotPermitted/NotPrivileged selectors check permissions before examining struct input

---

## Phase 3: Output Analysis (SUCCESS Selectors)

All three SUCCESS selectors (0, 1, 16) return:
- **Scalar output:** 16 values, all zero
- **Struct output:** 4096 bytes, all zero
- **Combined output:** scalar_out=16 (all zero), struct_out=4096 (all zero)

The kernel accepts any input count/size and returns zeroed buffers. These are likely:
- **Selector 0:** Initialization or status query (100 us, real work being done)
- **Selector 1:** Initialization with lazy setup (5ms on first call, 155 us thereafter -- init overhead confirmed)
- **Selector 16:** No-op or trivial query (<1 us, immediate return)

The zero output suggests these selectors succeed but the caller hasn't provided the right input to trigger meaningful output. The kernel-side function likely checks for specific command codes or key identifiers embedded in the input.

---

## Phase 4: Permission Gate Analysis

### Hard-gated (NotPermitted -- entitlement check)

**Selector 8:** Partially permeable. With 0-1 scalars returns NotPermitted, but with 2+ scalars returns BadArg. With 1 non-zero scalar returns 0xe00002f0 (NotReadable) with ~50us latency. This means sel 8 expects 1 scalar argument, and when it receives a valid count with non-zero value, it gets past the permission check to actually try to read a keystore entry and fails with NotReadable (key not found/not accessible).

**Selector 32:** Same pattern as sel 8. NotPermitted with 0-1 scalars, BadArg with 2+, 0xe00002f0 with 1 non-zero scalar. These are likely paired operations (perhaps get/set or different key types).

**Selector 19:** Completely impermeable. Returns NotPermitted for every input shape (scalar 0-8, struct 8-1024, non-zero scalar values). This is gated by an entitlement check that happens before any argument validation. Matches Neo findings exactly.

### Hard-gated (NotPrivileged -- root/privilege check)

Selectors 5, 20, 21, 22, 33, 34, 36, 37, 38, 39, 41: All return NotPrivileged for every input shape and value. These are gated by a privilege check (likely requires root or specific audit session). None show any input-dependent behavior.

### 0xe00002f0 Selectors (17, 35)

These are interesting -- they consistently take ~50us (indicating real kernel work) and return the same 0xe00002f0 regardless of input. The latency matches sel 8 and 32 when they reach the NotReadable path. These likely expect specific struct-format input to specify a key operation.

---

## Phase 5: Timing Fingerprint

| Timing Tier | Selectors | Interpretation |
|------------|-----------|----------------|
| <1 us | 16 | Trivial no-op, immediate return |
| 1-3 us | All BadArg/NotPermitted/NotPrivileged | Rejected at dispatch validation |
| 50-57 us | 17, 35 | Real work: crosses into SEP/keystore subsystem |
| 76-101 us | 0 | Substantial kernel processing |
| 155 us (steady) | 1 | Major initialization path |
| 5293 us (first call) | 1 | Lazy init, one-time setup cost |

Timing outliers (>3x global average of 8 us):
- Selector 0: 9.5x (76 us avg)
- Selector 1: 19.4x (155 us avg)
- Selector 17: 6.5x (52 us avg)
- Selector 35: 6.4x (51 us avg)

---

## Phase 6: Neo (A18 Pro / T8140) Comparison

| Property | Neo (T8140) | M5 (T8142) | Match? |
|----------|-------------|------------|--------|
| Sel 19 NotPermitted | Yes | Yes | MATCH |
| Sel 1 timing anomaly | Yes (init overhead) | Yes (5293 us first call) | MATCH |
| Active selectors (0-50) | 51 in range | 51 | MATCH |
| Neo reachable total | 424 (higher range) | Not probed beyond 50 | -- |

The M5 AppleKeyStore selector table in the 0-50 range is structurally identical to Neo. The same selectors return the same error categories. The timing characteristics also match (sel 1 lazy init, sel 0 processing overhead).

---

## Selector Function Table (Inferred)

| Sel | Category | Args | Timing | Likely Function |
|-----|----------|------|--------|-----------------|
| 0 | SUCCESS | any | 100us | Status/heartbeat query |
| 1 | SUCCESS | any | 155us/5ms init | Session initialization |
| 2 | BadArg | unknown | 2us | Key operation (format unknown) |
| 3 | BadArg->NotPriv | 1 scalar | 2us | Privileged key operation |
| 4 | BadArg->NotPriv | 1 scalar | 2us | Privileged key operation |
| 5 | NotPrivileged | any | 2us | Root-only operation |
| 6-7 | BadArg | unknown | 2us | Key operation (format unknown) |
| 8 | NotPermitted* | 1 scalar | 2-50us | Entitlement-gated read (0xe00002f0 with value) |
| 9 | BadArg->NotPerm | 3-4 scalars | 2us | Permission-gated key op |
| 10-11 | BadArg->NotPerm | 2 scalars | 1us | Permission-gated key op |
| 12 | BadArg->NotPerm | 3-4 scalars | 2us | Permission-gated key op |
| 13 | BadArg->NotPerm | 1 scalar | 2us | Permission-gated key op |
| 14-15 | BadArg | unknown | 1-2us | Key operation (format unknown) |
| 16 | SUCCESS | any | <1us | No-op / version query |
| 17 | 0xe00002f0 | any | 52us | Keystore read (key not found) |
| 18 | BadArg->NotPerm | 3-4 scalars | 2us | Permission-gated key op |
| 19 | NotPermitted | any | 2us | Hard-gated (entitlement) |
| 20-22 | NotPrivileged | any | 2us | Root-only operations |
| 23-31 | BadArg | unknown | 2us | Key operations (format unknown) |
| 32 | NotPermitted* | 1 scalar | 2-55us | Entitlement-gated read (paired with 8) |
| 33-34 | NotPrivileged | any | 2us | Root-only operations |
| 35 | 0xe00002f0 | any | 57us | Keystore read (paired with 17) |
| 36-39 | NotPrivileged | any | 2us | Root-only operations |
| 40 | BadArg | unknown | 2us | Key operation (format unknown) |
| 41 | NotPrivileged | any | 2us | Root-only operation |
| 42 | BadArg->NotPriv | 1,4-5 scalars | 2us | Multi-mode privileged op |
| 43 | BadArg->NotPriv | 1 scalar | 2us | Privileged key operation |
| 44-47 | BadArg | unknown | 1-2us | Key operations |
| 48 | BadArg->NotPriv | 3 scalars | 2us | Privileged key operation |
| 49 | BadArg->NotPriv | 2 scalars | 2us | Privileged key operation |
| 50 | BadArg->NotPriv | 3 scalars | 2us | Privileged key operation |

---

## Key Findings for Further Research

1. **Selectors 8 and 32 are the most interesting unprivileged targets.** They are entitlement-gated (NotPermitted) but when given 1 non-zero scalar, they proceed past the permission check and attempt a keystore read operation (returning 0xe00002f0 / NotReadable). The ~50us latency confirms real SEP interaction. This suggests the permission model may be partially bypassable with the right entitlement or through a confused-deputy attack via an entitled process.

2. **Selector 42 has a dual-mode dispatch.** It transitions to NotPrivileged at both scalar count=1 and count=4-5, suggesting it handles two different sub-commands based on argument count. Worth deeper investigation.

3. **Selectors 17 and 35 do real work (~50us) even unprivileged.** They reach into the keystore subsystem before failing. The latency is consistent with SEP communication. These may be useful for timing side-channels.

4. **Selector 1's lazy initialization (5ms first call)** is consistent across M5 and Neo. This creates a one-shot timing oracle -- a process can detect whether another process has already called sel 1 in the same session.

5. **14 selectors reveal expected argument counts** through transition probing. This provides a roadmap for targeted fuzzing with correctly-shaped inputs.

6. **All SUCCESS selectors return zero output.** To extract meaningful data, inputs need to carry valid key identifiers or command structures. The next phase should try known AppleKeyStore command formats (e.g., keybag operations).
