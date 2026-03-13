# IOKit UserClient Fuzzing Results — MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Device:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** tools/custom/air-m5-fuzzing/uc_scanner.c, uc_fuzz.c
**Phase:** 5.4/5.6 equivalent

---

## Scanner Results (21 services, selectors 0-49, 6 input variations)

### Services Successfully Opened

| Service | Active Sel | Non-Standard | Notes |
|---------|-----------|-------------|-------|
| AppleKeyStore | 50/50 | 11 | All selectors active, NotPermitted on sel 8,9,12,13,18,19,24 |
| AppleFDEKeyStore | 50/50 | 4 | NotOpen on sel 21,25,26,28 |
| AppleMobileFileIntegrity | 15/50 | 1 | Sparse method table |
| IOAESAccelerator | ? | ? | Opened |
| AppleAPFSContainer | ? | 0 | Well-hardened |
| AppleSMC | 31 | 31 | All return Exclusive (0xe00002c7) except sel 0-2 (BadArg) |
| IOSurfaceRoot | 31 | 0 | All BadArg — well-hardened |
| IOReportHub | ? | ? | Opened |
| AppleAuthCP | ? | ? | Opened |
| AppleMobileApNonce | ? | ? | Opened |

### Services NOT FOUND or BLOCKED

| Service | Status |
|---------|--------|
| AppleSunriseBluetooth | NOT FOUND (Centauri on M5) |
| AppleBluetoothModule | NOT FOUND |
| RTBuddyService | NOT FOUND (no matching by this name) |
| DCPAVDevice | NOT FOUND |
| AppleHIDTransportDevice | NOT FOUND |

## Fuzzing Results (8 mutation strategies)

Mutation strategies: zero, max, random, boundary, bit-flip, byte-set, truncate, extend

### AppleKeyStore (5000 iterations, sel 0-50, seed 42)

| Metric | Value |
|--------|-------|
| Total iterations | 5000 |
| Interesting findings | 394 (7.9%) |
| Timing anomalies | 0 |
| Unique return codes | SUCCESS, BadArg, NotPrivileged, NotPermitted, Other |

**Key observations:**
- Selectors 0, 1, 16: Return SUCCESS with various fuzz inputs — these are read-only query methods
- Selector 1: Consistently higher latency (~5ms vs ~3μs) — initialization overhead (same as Neo)
- Selector 17: Returns "Other" (0xe00002f0 = NotReadable) with struct input — interesting error path
- Selectors 8, 9, 12, 13, 18, 19, 24: NotPermitted — ACL-gated operations
- Selector 19: ALL variations return NotPermitted (same unique behavior as Neo)
- **Matches Neo Phase 5.7/5.8 findings exactly** — identical selector behavior

### IOSurfaceRoot (5000 iterations, sel 0-30, seed 43)

| Metric | Value |
|--------|-------|
| Total iterations | 5000 |
| Interesting findings | **0** |
| Timing anomalies | 0 |

**IOSurfaceRoot is extremely well-hardened.** 5000 fuzz iterations across 8 mutation strategies
produced zero interesting results. Every selector returns BadArg for invalid input.
Same result as Neo Phase 5.6.

### AppleAPFSContainer (3000 iterations, sel 0-30, seed 44)

| Metric | Value |
|--------|-------|
| Total iterations | 3000 |
| Interesting findings | **0** |
| Timing anomalies | 0 |

**APFS well-hardened.** Same as Neo — 0 interesting across 3000 iterations.

### AppleSMC (3000 iterations, sel 0-30, seed 45)

| Metric | Value |
|--------|-------|
| Total iterations | 3000 |
| Interesting findings | **3000 (100%)** |
| Timing anomalies | 1 (sel 28) |
| Return codes | All "Other" (0xe00002c7 = Exclusive) |

**Every SMC call returns ExclusiveAccess.** The SMC UserClient appears to be locked to a single
client (likely powerd or similar system daemon). The timing anomaly on sel 28 (61μs vs 8μs avg)
may indicate it performs some processing before returning the exclusive error.

## Comparison with Neo (A18 Pro)

| Service | Neo Result | M5 Result | Diff |
|---------|-----------|-----------|------|
| AppleKeyStore | 424 reachable sel | 50 active sel (tested 0-49) | Same patterns |
| IOSurfaceRoot | 0 interesting | 0 interesting | Identical (hardened) |
| APFS | 0 interesting | 0 interesting | Identical (hardened) |
| AppleSMC | Not tested | 100% Exclusive | M5-specific finding |
| AppleSunriseBluetooth | 3 bugs (crash+control) | **NOT PRESENT** | Centauri replaces |
| IOThunderboltController | **N/A (no TB)** | OPEN (100 sel) | M5-only surface |

## M5-Specific Findings

1. **No BT attack surface**: AppleSunriseBluetooth not loaded, CentauriBeta properly gated
2. **IOThunderboltController NEW**: Opens unprivileged with all 16 UC types, 100 active selectors
3. **SMC Exclusive lock**: Different behavior than expected — may need to investigate which daemon holds the lock
4. **AppleKeyStore identical**: Same selector behavior as Neo, same NotPermitted patterns

## Recommendations

1. **IOThunderboltController** is the highest-priority target on M5 — large method surface, opens unprivileged
2. **AppleKeyStore sel 17** (NotReadable) deserves struct-aware probing to find expected format
3. **SMC Exclusive** — investigate with sudo if the lock can be broken or if root gets different behavior
4. Run extended fuzzing (50K+ iterations) on AppleKeyStore selectors that return SUCCESS
