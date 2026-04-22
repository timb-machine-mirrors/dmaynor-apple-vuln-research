# MTLCompilerService Deep Enumeration

**Date:** 2026-04-22
**Target:** MTLCompilerService — Metal shader compiler XPC service
**Platform:** macOS 26.4 (M4 Pro / Neo2), verified on M5 Air

## Binary Location & Properties

```
Path: /System/Library/Frameworks/Metal.framework/Versions/A/XPCServices/
      MTLCompilerService.xpc/Contents/MacOS/MTLCompilerService
Size: 237,344 bytes
Arch: Universal (x86_64 + arm64e)
Type: XPC Service (CFBundlePackageType: XPC!)
Version: 372.16
```

**Linked libraries:** Minimal — only libSystem, Foundation, libobjc, libc++, CoreFoundation.
The binary is a thin XPC harness. Heavy lifting is dlopen'd at runtime.

## Exported Symbols (only 3 meaningful)

```
_compileRequestMain          — entry point
__MTLIsInternalBuild         — debug check
_MTLCodeGenServiceBuildRequest  (via MTLCompiler.framework)
_MTLCodeGenServiceCreate
_MTLCodeGenServiceDestroy
_MTLCodeGenServiceSetPluginPath
```

## Runtime Architecture

```
MTLCompilerService (XPC harness, 237KB)
  └─ dlopen: /System/Library/PrivateFrameworks/MTLCompiler.framework/Versions/32023/MTLCompiler
       └─ (in dyld shared cache, exports MTLCodeGenService* API)
            └─ Links: GPUCompiler.framework
                 └─ libGPUCompilerImplLazy.dylib (49.4 MB — the real compiler, LLVM-based)
                      └─ Exports: __clang_metalfe_GPUCompiler_compileFromSourceToBufferWrapper
                      └─ Exports: __clang_metalfe_GPUCompiler_linkToBufferWrapper
```

**Key insight:** The 237KB service binary is just an XPC listener. The actual parser/compiler
is a 49MB LLVM-based compiler (`libGPUCompilerImplLazy.dylib`) — a full clang metalfe fork.
Compiler version: `Apple metal version 32023.883 (metalfe-32023.883.1)`.

## Process Instances (Neo2, snapshot)

```
root:    4 instances (PIDs 476, 1638, 1639, 1666)
dmaynor: 10 instances (PIDs 625, 626, 704, 705, 742, 743, 1707, 1708, 3761, 3762)
```

**_MultipleInstances: true** — new instance per client connection.
**ServiceType: Application** — runs in per-app context but ALSO as root.
**DisableFreezing: true** — RunningBoard cannot suspend it.
**MallocNanoZone: 1** — nano malloc enabled via environment variable.

## Entitlements

```xml
com.apple.developer.hardened-process: true
```

That's it. Single entitlement. No additional hardening beyond hardened runtime.

## Sandbox Profile: com.apple.mtlcompilerservice.sb

### CRITICAL FINDINGS in sandbox:

1. **`(allow mach-priv-host-port)`** — Has privileged host port access. This is a powerful
   capability that enables kernel-level mach operations.

2. **`(allow sysctl-write "debug.toggle_address_reuse")`** — Can toggle ASLR-related
   address reuse behavior. Potential ASLR weakening vector.

3. **`(allow file-read* file-write* (extension "com.apple.app-sandbox.read-write"))`** —
   Accepts sandbox extension tokens from clients. Any app can pass file access tokens
   to this root service.

4. **Sandbox token passing via XPC:**
   ```
   "sandboxTokens" — XPC array of string tokens
   "machOFD" — file descriptor for compiled Mach-O output
   ```
   The service receives sandbox extension tokens from the connecting app and consumes
   them via `Failed to consume extension: %s`. This means the client app controls what
   filesystem paths the root service can access.

5. **Write access:**
   - `/Library/Logs/DiagnosticReports/MTLCompiler/`
   - `/Library/Logs/Metal/`
   - Client's `_TMPDIR`

6. **No network access** (only syslog socket). Good.

7. **IPC semaphore access with prefix `/MDB`** — shared memory coordination pattern.

### Allowed mach-lookup services:
```
com.apple.logd
com.apple.system.notification_center
com.apple.analyticsd
com.apple.cfprefsd.agent
com.apple.cfprefsd.daemon
com.apple.diagnosticd
com.apple.system.opendirectoryd.libinfo
com.apple.system.opendirectoryd.membership
com.apple.system.logger
```

## AIR Bytecode Format

AIR = Apple Intermediate Representation. It is **LLVM bitcode** with Apple-specific
metadata extensions.

Evidence from strings:
- Target triple: `air64_v26-apple-macosx14.0.0`
- `llvm-link` referenced — standard LLVM linker
- Extensive `air.*` metadata namespace (100+ entries): `air.buffer`, `air.texture`,
  `air.compile_options`, `air.command_buffer`, etc.
- `<undeserialized declarations>` — LLVM lazy deserialization pattern
- `-dump-deserialized-decls`, `-error-on-deserialized-decl` — debug flags for tracking
  deserialization

**Parser complexity:** This is a full LLVM bitcode parser + LLVM IR optimizer + GPU
backend code generator. The 49MB `libGPUCompilerImplLazy.dylib` contains the full
LLVM compilation pipeline. The bitcode parsing uses LLVM's `BitcodeReader` which
has historically had parsing vulnerabilities.

## Attack Surface Analysis

### How attacker data reaches root:

1. App calls `MTLDevice.makeLibrary(source:)` or `MTLDevice.makeLibrary(data:)` with
   Metal shader source or precompiled AIR bytecode
2. Metal.framework creates XPC connection to MTLCompilerService
3. `_MTLCreateCompilerConnectionManager` manages the pool
4. Service spawns as per-client instance (could be user OR root context)
5. Client sends shader data + sandboxTokens + machOFD over XPC
6. Service dlopen's MTLCompiler.framework -> GPUCompiler -> libGPUCompilerImplLazy
7. `MTLCodeGenServiceBuildRequest` processes the compilation
8. Compiled Mach-O written back via file descriptor (`machOFD`)

### Root instances:
The root instances (PIDs 476, 1638, 1639, 1666) serve system-level GPU clients
(WindowServer, etc.). Any system service using Metal can trigger root-context compilation.
An unprivileged app's Metal shader reaches user-context instances, but confused deputy
through a system service could route to root instances.

### Input validation concerns:

- **No evidence of pre-parsing validation** in the 237KB service binary. The binary's
  strings show XPC message handling and hang detection, but no input sanitization.
- The actual validation (if any) happens deep inside the 49MB LLVM compiler library.
- `libmetal_boundscheck.a` exists but is LLVM bitcode for **runtime** bounds checking
  of GPU buffer access — not input validation of the compiler itself. Contains:
  `mtl.bad_access`, `mtl.bad_texture`, `mtl.stack_overflow`, `mtl.bad_acceleration_structure`
- The compiler has `ProbGuardMalloc` / `ProbGuardMallocZone` — probabilistic guard malloc
  for crash detection, not prevention.

### Memory allocation patterns:
- MallocNanoZone=1 explicitly enabled
- LLVM compiler will do extensive heap allocation during IR parsing and optimization
- `mach_vm_allocate`, `mach_vm_map`, `mach_vm_deallocate` all allowed in sandbox
- Deferred reclamation buffer syscalls allowed (memory pressure handling)

## M5 Air Comparison

```
Air (M5) root instances:  2 (PIDs 763, 1051)
Air (M5) user instances:  5
Neo (M4 Pro) root instances: 4
Neo (M4 Pro) user instances: 10
```

Same binary path, same architecture. Both run as root. The Air has fewer instances
likely due to fewer GPU clients, not different security posture. **Same attack surface
on both platforms.**

## Priority Assessment

### Why this matters:

1. **LLVM bitcode parser running as root** — LLVM bitcode parsing has a long CVE history.
   An attacker who can craft malicious AIR bitcode and get it to a root-context compiler
   instance has a code execution primitive as root.

2. **49MB attack surface** — This is not a small parser. It's a full LLVM compiler
   pipeline (metalfe-32023.883.1). Every LLVM optimization pass is potential attack surface.

3. **Minimal entitlements** — Only hardened-process. No library validation. No additional
   code signing restrictions beyond standard.

4. **Sandbox has `mach-priv-host-port`** — Even sandboxed, this grants significant
   kernel interaction capability. A sandbox escape from here would be powerful.

5. **Client-controlled sandbox extensions** — The sandboxTokens mechanism means the
   service's filesystem access is partially client-controlled.

6. **No LaunchDaemon plist** — It's an XPC service embedded in Metal.framework, not a
   standalone daemon. This means it's spawned on-demand by launchd when any process
   connects to it. No additional launchd-level restrictions.

### Suggested next steps:

- **Fuzz the AIR bitcode parser**: Craft malformed LLVM bitcode with AIR metadata and
  feed via `MTLDevice.makeLibrary(data:)`. Monitor for crashes in root instances.
- **Map the XPC protocol**: Intercept the XPC messages between Metal.framework and
  MTLCompilerService to understand exact message format and fields.
- **Trace sandbox extension flow**: Determine if a user-context app can influence which
  sandbox extensions reach a root-context instance.
- **Check LLVM bitcode CVE applicability**: Cross-reference known LLVM BitcodeReader
  CVEs against metalfe-32023.883 version to identify unpatched vectors.
- **Investigate root instance triggering**: Determine exactly what triggers root vs user
  instances — can an unprivileged app cause root instance creation?
