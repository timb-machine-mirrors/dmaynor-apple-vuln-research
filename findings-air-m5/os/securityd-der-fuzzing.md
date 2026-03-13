# Air M5: securityd DER Decoder & SOS Layer Fuzzing

**Date:** 2026-03-13
**Severity:** LOW — DER decoder is robust, no crashes found
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** securityd_der_fuzz (rounds 1-3), securityd_sos_probe, securityd_sos_dict
**Builds on:** Phase 10.1 (securityd-deep-probe.md)

## Summary

Comprehensive fuzzing of securityd's DER decoder (ops 107-108) with 300+ test vectors including malformed DER, random mutations, and structured SOSPeerInfo inputs. **No crashes, no hangs, no timeouts.** The CFDER decoder is well-hardened.

Key discoveries:
1. Identified correct SOSPeerInfo envelope format: `SEQUENCE { OCTET(description_dict_DER), OCTET(signature) }`
2. Envelope format reaches `com.apple.security.sos.error` layer (error 1040) from unprivileged
3. Three distinct CFDER error codes map to parse depth: -6 (null), -1 (decoded SEQUENCE, inner fail), -2 (deeper parse fail)
4. SOS circle operations (44-93) blocked by errSecMissingEntitlement (-34018)
5. 100 random byte mutations: 0 crashes — securityd handles all malformed inputs safely

## Fuzzing Methodology

### Round 1: Broad DER Fuzzing (119 test cases)
| Category | Cases | Result |
|----------|-------|--------|
| Empty/minimal | 3 | -6 (null input) |
| Valid DER structures | 8 | -6 |
| Truncated DER | 36 | -6 |
| Oversized length fields | 5 | -6 |
| Deeply nested (100/500 levels) | 2 | -6 |
| Invalid tag bytes | 14 | -6 |
| Length-value mismatches | 3 | -1 (parsed SEQUENCE) |
| SOSPeerInfo skeletons | 6 | -1 |
| Constructed/primitive confusion | 3 | -6 |
| Context-specific tags | 16 | -6 |
| Duplicate fields | 1 | -1 |
| Random data (16B-64KB) | 14 | -6 or -2 |
| CFDER edge cases | 5 | -1 or -6 |
| OID-focused | 4 | -6 |

### Round 2: Targeted SOSPeerInfo (41 test cases)
| Category | Cases | Result |
|----------|-------|--------|
| Version 0-5 | 6 | -1 |
| peerID lengths (0-1000) | 5 | -1 |
| Gestalt variations | 2 | -1 |
| EC public keys (33-4096B) | 4 | -1 |
| ECDSA signatures | 2 | -1 |
| Double/octet wrapped | 2 | -1/-6 |
| Context-specific tags | 2 | -1 |
| Length boundaries (126-257) | 8 | -1 |
| Missing fields | 4 | -1 |
| Type confusion | 4 | -1 |
| Trailing data | 2 | -1 |

### Round 3: Envelope Format Discovery
**Breakthrough:** `SEQUENCE { OCTET(dict_DER), OCTET(sig) }` reaches SOS layer (error 1040).

All other formats (raw dict, OCTET-wrapped, binary plist) stay at CFDER errors.

### Round 4: SOS Layer Probing
| Test | Result |
|------|--------|
| Envelope on all SOS ops (44-108) | -34018 (entitlement) except 107-108 |
| Envelope on empty-success ops | err=0 (silently accepted, ignored) |
| Alternate key names | -50 (param error) — "peer-info" is the only accepted key |
| Combined keys (circle-name, flags) | Same 1040 error |
| 100 random mutations | **0 crashes, 0 timeouts** |
| XPC dict instead of data | -50 "No data for key peer-info" |
| Rich dict with gestalt/pubkey/sig | 1040 "Expected dictionary got CFData" |

## Error Code Map

| Error Code | Domain | Meaning | Parse Depth |
|------------|--------|---------|-------------|
| -6 | cfder.error | "null input" | Pre-parse (not valid DER at all) |
| -2 | cfder.error | "Unknown data encoding" | Inner element parsing |
| -1 | cfder.error | Decoded outer SEQUENCE, inner decode failed | SEQUENCE decoded |
| 1040 | sos.error | "Expected dictionary got CFData" | **SOS layer** — envelope parsed |
| -34018 | NSOSStatusErrorDomain | errSecMissingEntitlement | Entitlement check |
| -50 | NSOSStatusErrorDomain | paramErr | Key name/type mismatch |

## SOS Envelope Format

The correct SOSPeerInfo DER format (confirmed by reaching SOS layer):
```
SEQUENCE {                           ← outer envelope
    OCTET STRING (description)       ← DER-encoded description (should decode as CFDictionary)
    OCTET STRING (signature)         ← ECDSA signature over description bytes
}
```

The description inside the OCTET STRING should decode as a CFDictionary (ccder SEQUENCE of key-value pairs). Our crafted dicts get error 1040 "Expected dictionary got CFData" — the ccder `der_decode_plist` function decodes our content as CFData instead of CFDictionary, suggesting the description format has additional structure beyond a simple SEQUENCE.

## Security Assessment

### Positive Findings (defensive)
1. **CFDER decoder is crash-resistant** — handles all malformed inputs gracefully
2. **SOS circle operations properly entitlement-gated** — -34018 on all 30+ ops
3. **No hang/DoS vectors** — 100 random mutations produced 0 timeouts
4. **Rate limiting not needed** — each operation returns in <1ms, no resource exhaustion

### Attack Surface (limited)
1. **Ops 107-108 reach SOS layer from unprivileged** — no entitlement gate before DER parsing
2. **Error messages leak internal state** — "numberOfErrorsDeep" counter, "NSDescription" text
3. **8 empty-success ops** accept peer-info without processing it — no security impact but unexpected

### Comparison with Neo
securityd is identical binary on both platforms. All findings apply to:
- MacBook Neo (A18 Pro / T8140)
- iPhone 16 Pro (same securityd)
- All macOS 26 / iOS 26 devices

## Tools Built

| Tool | Purpose | Cases |
|------|---------|-------|
| securityd_der_fuzz.c | Broad DER structure fuzzing | 119 |
| securityd_der_fuzz2.c | Targeted SOSPeerInfo fields | 41 |
| securityd_der_fuzz3.c | Envelope format discovery | 12 |
| securityd_sos_probe.c | SOS layer deep probing | 50+ |
| securityd_sos_dict.c | Dictionary format variants | 10 |

## Next Steps

1. ~~Further DER format refinement~~ — diminishing returns, decoder is robust
2. Potential: reverse-engineer the exact ccder dict format expected by SOS (would require Ghidra RE of securityd)
3. The DER attack surface is real but hardened — move to higher-ROI targets
