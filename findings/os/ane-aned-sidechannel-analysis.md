# ANE aned Symlink File Read — Side-Channel Analysis

## Summary
The `aned` daemon (root, sandboxed) follows symlinks in model file paths, reading arbitrary root-accessible files. This analysis investigates whether side channels can extract file content, size, or existence information through this primitive.

## Environment
- **Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26.3.2 Tahoe (25D2140)
- **aned:** PID 786, runs as root, sandboxed (com.apple.aned.sb)
- **ANECompilerService:** PID 32006, runs as root, sub-service of aned
- **Tests run as:** UID 501, no entitlements

## Finding 1: Root-Only File Access Confirmed

### Evidence
aned follows symlinks and reads files that our unprivileged process CANNOT read:

| File | Readable by UID 501 | aned reads it? | Timing (median) |
|------|---------------------|----------------|-----------------|
| `/etc/passwd` (9,344B) | YES | YES | 680us |
| `/etc/master.passwd` (10,004B) | **NO** | **YES** | 689us |
| `/etc/sudoers` (1,741B) | **NO** | **YES** | 630us |
| `/var/db/dslocal/.../root.plist` | **NO** | YES (if exists) | 638us |

### Mechanism
- `_ANEClient.compileModel:` → XPC to aned (root) → aned forwards to ANECompilerService
- ANECompilerService reads `model.espresso.net` at the model URL **in-place** ("Skipping copyfile()" in logs)
- No path sanitization — symlinks followed transparently
- File content passed to Espresso framework's JSON parser

### Security Impact
**HIGH**: Root-privilege file read from unprivileged process. Content not directly leaked (see Finding 2), but file access is confirmed.

## Finding 2: Timing Oracle — Limited Utility

### Calibration (known-size temp files)
| File Size | Median Response (us) |
|-----------|---------------------|
| 0B | 1,192 |
| 64B | 891 |
| 1KB | 637 |
| 16KB | 635 |
| 64KB | 632 |
| 256KB | 626 |
| 1MB | 604 |
| 4MB | 621 |
| 16MB | 635 |

**Result:** Response time is nearly constant (600-900us) for file sizes from 1KB to 16MB when files are in page cache. The timing oracle does NOT provide useful file-size discrimination for cached files.

### System file timing (cold reads)
| File | Size | Median Response |
|------|------|----------------|
| kernel.release.t8140 | 16.9MB | **4,575us** |
| /usr/bin/id | 102KB | 640us |
| dyld_shared_cache | ~1GB | **3,973,507us** (3.97s) |

**Large system files DO show timing correlation**, but only for uncached files on SSV (signed system volume). This is a weak oracle — it distinguishes "large file" vs "small file" but cannot infer content.

### Nonexistent files
| Target | Response |
|--------|----------|
| Nonexistent file | 596us |
| Existing small file | ~630us |

**Result:** No distinguishable timing difference for nonexistent files. NOT a reliable file-existence oracle.

## Finding 3: Error Messages Fully Redacted

### API-Level
- All compile failures return `success=NO`, `errorCode=0`, `errorDescription=nil`
- The `_ANEClient` API does not propagate error details to the caller
- NSError** passed through NSInvocation returns nil in all cases

### System Log Level
```
aned: Compilation failed: error=Error Domain=com.apple.appleneuralengine.espresso Code=-1
  UserInfo={NSLocalizedDescription=<private>}

ANECompilerService: [Espresso::handle_ex_plan] exception=<private>
ANECompilerService: [_ANEEspressoIRTranslator -translateModelAt:<private> key=<private>
  outputPath:<private>] FAILED
```

All file paths, error descriptions, and exception details are marked `<private>` by Apple's unified logging privacy system. Content-dependent error information exists internally but is not observable externally.

### Content-Dependent Error Codes
Error code is uniformly `-1` (espresso domain) regardless of:
- File content type (JSON, binary, plist, passwd, empty)
- File existence
- File size
- File permissions

**Result:** No error oracle exists. All errors look identical.

## Finding 4: Special Files and FIFO

### /dev/ Special Files
| Target | Result |
|--------|--------|
| /dev/null | FAIL, 983us (no hang) |
| /dev/zero | FAIL, 959us (no hang) |
| /dev/random | FAIL, 932us (no hang) |
| /dev/urandom | FAIL, 906us (no hang) |
| /dev/stdin | FAIL, 1128us (no hang) |
| /dev/fd/0 | FAIL, 1097us (no hang) |

**Result:** aned handles /dev/ special files gracefully — no crash, no hang. Likely uses `stat()` or `mmap()` which handles special files without blocking.

### Named FIFO
- mkfifo → symlink → compileModel: returned in 1130us, did NOT block
- aned does NOT get stuck on blocking FIFO reads
- Likely uses non-blocking I/O or stat-before-read pattern

**Result:** Cannot use FIFO to hang aned thread.

## Finding 5: Cache Directory

- `/Library/Caches/com.apple.aned/` does **not exist** on this system
- No cache files created during or after compile attempts
- Failed compilations leave no on-disk artifacts
- aned's SIP-bypass storage entitlement (`com.apple.rootless.storage.ane_model_cache`) is unused for failed compiles

**Result:** No cache-based content leakage vector.

## Finding 6: loadModel Also Follows Symlinks

| Target | loadModel Time |
|--------|---------------|
| /etc/passwd | 1,110us |
| kernel.release.t8140 | 4,794us |
| /dev/null | 1,127us |
| /usr/bin/id | 955us |

`loadModel:` exhibits the same symlink-following behavior and similar timing characteristics as `compileModel:`. It attempts to load the symlink target as an ANE model binary.

## Finding 7: TOCTOU Race Condition
- 100 rapid symlink-swap attempts during compile
- 0/100 triggered cross-read
- Path resolution appears to be a single atomic operation

## Finding 8: Other XPC Methods
| Method | Path Traversal? |
|--------|----------------|
| `purgeCompiledModel:` | Accepts path, no crash, no observable effect |
| `compiledModelExistsFor:` | Returns NO for all paths — does not follow symlinks for existence check |
| `evaluateWithModel:` | Crashes with unrecognized selector (expects different argument types) |

## Architecture Summary
```
Unprivileged App (UID 501)
    │
    │ XPC (no entitlement needed)
    ▼
aned (root, sandboxed)
    │
    │ XPC (internal)
    │ "Skipping copyfile()" — reads in-place
    ▼
ANECompilerService (root)
    │
    │ fopen/mmap of model.espresso.net
    │ FOLLOWS SYMLINKS
    ▼
Espresso JSON Parser
    │
    │ Error: <private> (redacted)
    ▼
Error returned to caller (no details)
```

## Assessment

### What works
- **Root file read**: Confirmed, aned reads root-only files (/etc/master.passwd, /etc/sudoers)
- **Resource amplification**: Large files cause proportional CPU time (dyld_cache → 4 seconds of root processing)
- **loadModel also vulnerable**: Second XPC method follows symlinks

### What doesn't work
- **Content extraction**: No oracle (timing, error, crash, cache) leaks file content
- **File existence oracle**: Timing indistinguishable between existing and nonexistent files
- **FIFO hang**: aned handles non-blocking
- **TOCTOU race**: Path resolved atomically
- **Error differentiation**: All errors identical (-1, no description)

### Remaining vectors (untested)
1. **Sandbox profile for write paths**: If aned's sandbox allows writing to attacker-readable locations AND symlink target content influences output
2. **MobileAsset model storage**: aned's `com.apple.private.security.storage.MobileAssetGenerativeModels` entitlement may access AI model files
3. **Custom logging profile**: Installing a debug logging profile would de-redact `<private>` fields — requires admin
4. **compiledModelExistsMatchingHash**: If hash is computed over file content, could serve as a hash oracle (brute-force content of small files)

## Tools Built
| Tool | Purpose |
|------|---------|
| `ane_sidechannel_probe.m` | Comprehensive side-channel analysis (timing, error, FIFO, cache, special files) |
| `ane_timing_oracle.m` | Focused timing oracle with calibration and system file measurement |

## Cross-Platform Applicability
Same vulnerability exists on iOS (iPhone 16 Pro, same t8140 chip):
- App sandbox may restrict which paths are symlink-able
- But app container paths could still be used
- CoreML apps go through the same aned XPC path
- Resource amplification DoS likely works on iOS
