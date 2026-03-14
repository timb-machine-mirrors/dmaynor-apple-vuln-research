# ANE aned Content Extraction via Espresso Parser — Analysis

**Date:** 2026-03-14
**Target:** aned + ANECompilerService (root, sandboxed) on macOS 26 Tahoe (25D2140)
**Caller:** UID 501, no entitlements

## Summary

Comprehensive testing confirms that file content CANNOT be extracted via the aned symlink file read primitive. The Espresso JSON parser produces no observable content-dependent side channels: timing is uniform across all byte values, error codes are fully redacted, and no cache-based leakage exists. The aned root file read is confirmed as an **existence/access oracle only**.

## Test 1: Content-Dependent Timing (Direct Files)

11 different file contents tested (empty, single `{`, valid JSON, invalid JSON, binary, XML, plist header, Espresso-format JSON). All produce similar response times (3-7ms) with no content-dependent pattern. First-call overhead dominates (warm-up effects 2-3x normal).

## Test 2: Symlink Target Timing (Root-Only Files)

10 symlink targets tested (/etc/passwd, /etc/master.passwd, /etc/sudoers, /etc/hosts, etc.). All produce similar timing (~3-5ms) with no distinguishable pattern. Nonexistent files (/etc/this_does_not_exist_xyz) produce the same timing as existing files.

## Test 3: loadModel vs compileModel

Both APIs produce identical timing behavior. loadModel does not provide additional side channels.

## Test 4: Single-Byte Content Discrimination (Rigorous)

256 single-byte model files tested (0x00 through 0xFF) for content-dependent timing. Initial test showed apparent discrimination (NULL byte at 405% of average), but rigorous 20-sample interleaved testing showed:

| Byte | Median (us) | Mean (us) | StdDev | CoV |
|------|-------------|-----------|--------|-----|
| 0x00 | 2987 | 3026 | 529 | 17% |
| '{' (0x7B) | 3217 | 3193 | 662 | 21% |
| 'A' (0x41) | 3319 | 3134 | 728 | 23% |
| '#' (0x23) | 3219 | 3110 | 584 | 19% |
| 0xFF | 3409 | 3278 | 438 | 13% |
| LF (0x0A) | 3306 | 3264 | 346 | 11% |
| SPACE (0x20) | 3266 | 3371 | 509 | 15% |

**All pairwise effect sizes < 0.7** (max: NULL vs SPACE = 0.66). For reliable discrimination, effect sizes > 2.0 are needed with this variance. CoV of 11-23% means noise exceeds signal by at least 10x.

**VERDICT: No content-dependent timing oracle exists.**

## Error Code Analysis (from Phase 12.1)

- All compile failures return identical error: `success=NO, errorCode=0, errorDescription=nil`
- System logs show `<private>` for all content-dependent fields
- No content-dependent error codes or subtypes observed
- Espresso framework catches all parse exceptions internally

## What the aned Primitive CAN Do

| Capability | Status |
|-----------|--------|
| File existence oracle | WEAK — timing difference between existing and nonexistent files is within noise |
| Root file access confirmation | YES — aned reads /etc/master.passwd, /etc/sudoers as root |
| File content extraction | NO — no side channels available |
| File size discrimination | WEAK — only for very large uncached files (>10MB vs <1KB), not reliable |
| Cache-based leakage | NO — no cache files created |
| CPU time amplification | YES — 10MB file = 20s root CPU time |

## Artifacts
- `tools/custom/ane-probe/ane_content_extract.m` — Content timing and symlink tests
- `tools/custom/ane-probe/ane_byte_timing.m` — Rigorous single-byte timing analysis

## Conclusion

The aned symlink following is a confirmed root file read primitive, but content extraction is not achievable through the Espresso JSON parser path. The primitive's practical impact is limited to:
1. **CPU amplification DoS** (10MB file → 20s root CPU)
2. **Directory content disclosure** (error messages in logs reveal filenames, but logs require `<private>` override)
3. **Root file access proof** (useful for demonstrating the vulnerability exists, but content stays within aned's process)
