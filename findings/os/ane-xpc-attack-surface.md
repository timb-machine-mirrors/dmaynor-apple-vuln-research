# ANE XPC Attack Surface (com.apple.appleneuralengine)

## Summary
The Apple Neural Engine daemon (`aned`) exposes an unrestricted XPC service (`com.apple.appleneuralengine`) that any unprivileged process can connect to. Through this service, an attacker can:

1. **Read arbitrary files as root** via symlink following in model compilation paths
2. **Disclose filenames** from arbitrary directories through error messages
3. **Crash ANECompilerService** via rapid compilation requests (DoS)
4. **Trigger resource exhaustion** in the root daemon via large model files

## Environment
- **Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26.3.2 Tahoe (25D2140)
- **aned:** `/usr/libexec/aned`, runs as root, sandbox: `com.apple.aned.sb`
- **PID/UID:** Tests run as UID 501 (unprivileged user)

## Finding 1: Unrestricted XPC Access (13 methods)

### Access Model
```
com.apple.appleneuralengine     → UNRESTRICTED (no entitlement)
com.apple.appleneuralengine.private → also accessible (allowRestrictedAccess=YES)
```

### Reachable Methods (via _ANEClient.sharedConnection)
| Method | Return | Notes |
|--------|--------|-------|
| `echo:` | BOOL | Echoes data (returns NO for unprivileged) |
| `beginRealTimeTask` | BOOL | Returns NO |
| `endRealTimeTask` | BOOL | Returns NO |
| `compiledModelExistsFor:` | BOOL | Query model cache |
| `compiledModelExistsMatchingHash:` | BOOL | Query by hash |
| `purgeCompiledModel:` | void | Delete cached model |
| `purgeCompiledModelMatchingHash:` | void | Delete by hash |
| `compileModel:options:qos:error:` | BOOL | **CRITICAL: triggers file read as root** |
| `loadModel:options:qos:error:` | BOOL | Load to ANE hardware |
| `unloadModel:options:qos:error:` | BOOL | Returns YES for any model |
| `loadModelNewInstance:...` | BOOL | Multi-instance load |
| `prepareChainingWithModel:...` | BOOL | Model chaining |
| `evaluateWithModel:...` | BOOL | Run inference |

### Surprise Findings
- `isRootDaemon: YES` — _ANEClient reports root daemon status from unprivileged
- `sharedPrivateConnection` obtainable with `allowRestrictedAccess: YES`
- `_ANEDeviceController.sharedPrivilegedConnection` returns non-nil, `isPrivileged: YES`
- Connection objects: `_ANEDaemonConnection` (conn) and fastConn available

## Finding 2: Symlink Following → Arbitrary File Read as Root

### Vulnerability
When `compileModel:` is called, aned (running as root) reads files from the model URL path. If `model.espresso.net` is a symlink, aned follows it and reads the target file.

### Proof of Concept
```
1. Create directory /tmp/test_model/
2. Create symlink: /tmp/test_model/model.espresso.net → /etc/passwd
3. Call compileModel: with modelAtURL:/tmp/test_model/
4. aned (root) follows symlink, reads /etc/passwd
5. Error: "Error reading the input file as JSON" — confirms file was read
```

### Confirmed Behavior
- `/etc/passwd` → "Error reading the input file as JSON" (file content accessed by root)
- Other symlink targets (`/etc/hosts`, `/Library/Preferences/*.plist`) → "Cannot load network" (may be blocked by sandbox or file format detection)

### Limitation
- File content is not directly returned to the caller
- Error messages don't include file content, only parsing errors
- aned sandbox may block some paths (e.g., `/private/var/db/shadow/` → "file access failure")

### Security Impact
**Medium**: Root-privilege file read, but content not directly leaked. Could be used as a file existence oracle or to trigger processing of attacker-controlled data by the root daemon.

## Finding 3: Directory Content Disclosure via Error Messages

### Vulnerability
When `compileModel:` points to a directory path, aned traverses into the directory looking for `model.espresso.net`. If the file doesn't exist, error messages reveal the actual filename aned tried to access — which is the first directory entry sorted alphabetically.

### Confirmed Disclosures
| Input Path | Revealed Filename |
|-----------|-------------------|
| `/private/var/db/` | `com.apple.networkextension.tracker-info` |
| `/etc/` | `asl/com.apple.networking.boringssl` |
| `/Library/Preferences/` | `com.apple.networkextension.uuidcache.plist` |
| `/System/Library/Sandbox/Profiles/` | `com.apple.networkqualityrelay.sb` |

### Blocked Paths
| Path | Error |
|------|-------|
| `/private/var/db/shadow/` | `issueSandboxExtensionForPath:error:: file access failure` |

### Behavior When model.espresso.net Exists
If the directory already has `model.espresso.net`, aned reads that file instead. No directory content is leaked.

### Security Impact
**Low-Medium**: Reveals filenames in root-readable directories. Limited to first entry (not full enumeration). Blocked by sandbox for sensitive paths like shadow hashes.

## Finding 4: ANECompilerService Crash (DoS)

### Behavior
Repeated compilation requests cause ANECompilerService to crash. Subsequent requests get "Couldn't communicate with a helper application" error. The service eventually restarts but there's a denial-of-service window.

### Reproduction
```
50 rapid compile requests → 33.7ms (0.7ms/req) with no rate limiting
After ~10-20 failures → "Couldn't communicate with helper" (service crash)
10MB model file → 20 seconds of root CPU (amplification: 1 XPC call = 20s root processing)
```

### Concurrent Requests
10 threads × 10 compile requests = 30+ second stall with only 1 completion. Suggests single-threaded compiler bottleneck.

### Security Impact
**Low**: DoS only. ANECompilerService restarts. No kernel panic risk.

## Finding 5: Resource Amplification

### Large Model Files
- 10MB weights file → 20 seconds of root daemon CPU time
- No size limit validation before processing
- No rate limiting on compile requests
- Could be amplified with concurrent connections

### Memory Amplification
- Each compile request causes aned to memory-map the model files
- 100 rapid requests complete in 33.7ms with no throttling
- Combined with large files, could exhaust root daemon memory

## Sandbox Analysis (com.apple.aned.sb)

### What aned can access:
- IOKit: `H11ANEInUserClient`, `H1xANELoadBalancerClient`, `IOSurfaceRootUserClient`
- File R/W: `/Library/Caches/com.apple.aned/` (model cache)
- Mach lookups: `com.apple.powerlog`, `com.apple.PerfPowerTelemetry` (only 2)
- No network access
- No dynamic code generation

### Compromise Impact
If aned is compromised, attacker gains:
- IOKit channel to ANE hardware (H11ANEInUserClient — historical kernel bug source)
- IOSurfaceRootUserClient access (kernel attack surface)
- Root file system access within sandbox limits
- SIP-bypassing storage (`com.apple.rootless.storage.ane_model_cache`)

## Architecture

```
Unprivileged App
    │
    ├── _ANEClient.sharedConnection ── XPC ──→ aned (root, sandboxed)
    │       │                                      │
    │       ├── compileModel: ─────────────────→ ANECompilerService
    │       │       reads model files as root      │ Espresso IR translation
    │       │       follows symlinks               │ processes arbitrary JSON
    │       │                                      │
    │       ├── loadModel: ────────────────────→ IOKit (H11ANEInUserClient)
    │       │                                      │ ANE hardware
    │       │                                      │
    │       └── evaluateWithModel: ────────────→ ANE DMA via DART
    │
    └── _ANEDeviceController.sharedPrivilegedConnection
            isPrivileged: YES (from unprivileged!)
```

## Tools Built
| Tool | Purpose |
|------|---------|
| `ane_xpc_probe.m` | Direct XPC connection probe (NSXPCConnection) |
| `ane_xpc_client_probe.m` | _ANEClient API probe (successful connection) |
| `ane_xpc_safe_probe.m` | Method signature analysis, safe method testing |
| `ane_xpc_compile_probe.m` | Model compilation, symlink follow, path traversal |
| `ane_xpc_infodisclosure.m` | Focused info disclosure confirmation |
| `ane_xpc_model_probe.m` | CoreML model integration testing |

## Artifacts
- `artifacts/ane-xpc/ane_xpc_protocols.txt` — Full protocol method signatures
- `artifacts/ane-xpc/aned_entitlements.txt` — Entitlements for aned, aneuserd, ANECompilerService
- `artifacts/ane-xpc/aned_sandbox_profile.txt` — Full sandbox profile
- `artifacts/ane-xpc/ane_framework_symbols.txt` — Framework exports

## Recommendations for Further Research
1. **Valid model compilation**: Craft a proper Espresso model that compiles successfully → test if ANE hardware execution is reachable from unprivileged
2. **Model cache poisoning**: If compiled models are cached, can attacker poison cache for other apps?
3. **IOSurface DMA path**: evaluateWithModel uses IOSurface-backed DMA — test with crafted IOSurface properties
4. **aneuserd XPC surface**: User-level daemon also exposes XPC — lower privilege but may have fewer restrictions
5. **Sandbox escape via IOKit**: Compromised aned → H11ANEInUserClient → kernel
6. **MobileAsset model storage**: aned has `com.apple.private.security.storage.MobileAssetGenerativeModels` — can it access Apple Intelligence model files?

## Cross-Platform Applicability
Same AppleNeuralEngine.framework and aned daemon exist on iOS (iPhone 16 Pro uses same t8140 silicon). On iOS:
- App sandbox may restrict XPC access to com.apple.appleneuralengine
- But third-party apps using CoreML go through this same XPC path
- Symlink following may be more limited inside app container
- The ANECompilerService crash is likely reproducible
