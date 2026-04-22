# MTLCompilerService XPC Protocol Analysis

**Date**: 2026-04-22
**Platform**: macOS 26.4.1 (25E253), Apple A18 Pro (Mac17,5)
**Service Version**: 372.16 (Metal SourceVersion 372016000000000)
**Binary**: `/System/Library/Frameworks/Metal.framework/Versions/A/XPCServices/MTLCompilerService.xpc/Contents/MacOS/MTLCompilerService`

## Service Configuration

From `Info.plist`:
- **ServiceType**: `Application` (per-user, NOT system-wide)
- **_MultipleInstances**: `true` (each XPC client gets a dedicated process)
- **Entitlements**: Only `com.apple.developer.hardened-process` (no sandbox profile)
- **No sandbox**. The service runs as the calling user with full user privileges.
- Environment: `MallocNanoZone=1`, `RunningBoard.DisableFreezing=true`

Observed running instances include processes owned by:
- `dmaynor` (uid 501) -- user apps
- `root` -- system services using Metal
- `_cmiodalassistants` -- camera/media services

## XPC Protocol (from RE + live testing)

### Message Keys (Client -> Service)

| Key | Type | Purpose |
|-----|------|---------|
| `requestType` | uint64 | Dispatch selector. 9 = handshake, 0 = compile, 0x10 = MachO FD |
| `connectionId` | uint64 | Client-chosen connection identifier |
| `llvmVersion` | uint64 | Controls which MTLCompiler framework version to dlopen |
| `data` | xpc_data | Shader source or IR blob |
| `sandboxTokens` | xpc_array | Array of sandbox extension token strings |
| `pluginPath` | string | Path to compiler plugin (triggers `SetPluginPath`) |
| `targetData` | xpc_data | Target descriptor data (used with pluginPath) |
| `machOFD` | xpc_fd | File descriptor for MachO input (requestType 0x10 only) |
| `setRelaxedMath` | uint64 | Boolean flag for relaxed math compilation |

### Response Keys (Service -> Client)

| Key | Type | Purpose |
|-----|------|---------|
| `ProbGuardMalloc` | bool | Whether ProbGuardMalloc is enabled (debug builds) |
| (reply data) | varies | Compiled shader output or error codes |

### Request Dispatch Logic

```
if (requestType == 9):
    # Handshake: check ProbGuardMalloc, send empty reply
    # Does NOT process sandboxTokens/llvmVersion/data
    
else:
    # All other types:
    1. Extract sandboxTokens, llvmVersion, pluginPath
    2. Create MTLConnectionCtx with llvmVersion -> dlopen framework
    3. If pluginPath: call SetPluginPath with targetData
    4. Extract "data" blob
    5. If requestType == 0x10: extract machOFD via xpc_fd_dup()
    6. Call setSandbox(sandboxTokens) -> sandbox_extension_consume() each token
    7. Call compileRequestMain()
    8. Call resetSandbox() -> sandbox_extension_release() each token
```

## Framework Version Mapping (dlopen)

The `llvmVersion` field maps to hardcoded framework paths:

| llvmVersion | Hex | Framework Path |
|-------------|-----|----------------|
| 32023 | 0x7D17 | `/System/Library/PrivateFrameworks/MTLCompiler.framework/Versions/32023/MTLCompiler` |
| 32024 | 0x7D18 | `/System/Library/PrivateFrameworks/MTLCompiler.framework/Versions/32024/MTLCompiler` |

Both versions exist on disk. The dlopen uses `RTLD_NOW|RTLD_LOCAL` (flags=5).

After dlopen, the service resolves these symbols:
- `MTLCodeGenServiceCreate`
- `MTLCodeGenServiceDestroy`
- `MTLCodeGenServiceBuildRequest`
- `MTLCodeGenServiceSetPluginPath`

Any other llvmVersion causes dlopen to receive NULL path, returning NULL handle. The code then calls through uninitialized function pointers.

## Live Test Results

### Test 1: Normal Compilation (baseline)
- Metal.framework transparently connects to MTLCompilerService
- Log: `Compilation BEGIN (ParentProcessName=mtl_xpc_probe_72917) Build request: MTLBuildLibraryFromSourceToArchive - source`
- Log: `Compilation SUCCESS ... Time 75.659416 ms`
- Service identifies client by `ParentProcessName=<binary>_<pid>`

### Test 2a: requestType 9 (handshake)
- **Result**: Empty dictionary reply `{ count = 0 }`
- `ProbGuardMalloc` not set (production build)
- No crash, no error. This is the version/capability check.

### Test 2b: requestType 0 with empty data, llvmVersion 32024
- **Result**: `Connection interrupted` (service crashed)
- **Crash**: SIGABRT in `MTLCompilerObject::buildRequest()` offset +7064
- The service parsed our 1-byte data, found it invalid, and called `abort()`
- Note: service did NOT gracefully return an error; it hard-crashed.

### Test 2c: requestType 0 with bogus llvmVersion 0x1234
- **Result**: `Connection interrupted` (service crashed)
- **Crash**: EXC_ARM_PAC_FAIL at 0xd63f091f
- Stack: `MTLConnectionCtx::MTLConnectionCtx` -> tried to call through function pointer from CompilerPluginInterface that was NULL (dlopen failed)
- PAC caught the invalid pointer authentication. Without PAC this would be arbitrary code execution via controlled function pointer.
- `consecutiveCrashCount: 1`

### Test 2d: requestType 0x10 with no machOFD
- **Result**: `Connection interrupted` (service crashed)
- **Crash**: SIGSEGV (KERN_INVALID_ADDRESS at 0x4d55545b52b26a2e)
- Stack: `metalfe::GPUArchiver::guessDescriptorExtension` -> `addDescriptor` -> `MTLGPUArchiverAddDescriptor` -> `generateMachO` -> `MTLCodeGenServiceBuildRequest` -> `compileRequestMain`
- The 1-byte data was passed through the MachO generation path. The service tried to parse it as a MachO buffer and dereferenced attacker-influenced data.
- The address 0x4d55545b52b26a2e contains ASCII "MUT[" which looks like a corrupted MachO magic check.

### Test 3: File Descriptor Snapshot
- MTLCompilerService processes have minimal FDs: stdin/stdout/stderr -> /dev/null
- Loaded libraries include GPUCompiler 32023, MTLRaytracingRuntime, MetalPerformancePrimitives
- No open network sockets or interesting file handles at rest.

## Sandbox Extension Token Flow

From RE analysis of `MTLSandboxExtensionContainer`:
1. Client sends `sandboxTokens` as an xpc_array of strings
2. Service iterates the array, calling `sandbox_extension_consume()` on each token
3. Failed consumption logs: "Failed to consume extension: %s"
4. Successful tokens are stored in a vector alongside their handles
5. After compilation completes: `sandbox_extension_release()` for each consumed token
6. This allows the (unsandboxed) service to access files the sandboxed client provides tokens for

Since MTLCompilerService has NO sandbox of its own, the sandbox extensions are consumed but don't meaningfully change its access -- the service already has full user-level access.

## Security-Relevant Findings

### Finding 1: Bogus llvmVersion -> PAC Failure (NULL Function Pointer Call)
- **Severity**: Medium (mitigated by PAC on ARM)
- Sending an unrecognized `llvmVersion` causes `dlopen(NULL, 5)` which opens the main executable, then `dlsym` returns unrelated symbols, and the code calls through a PAC-protected pointer
- PAC catches this on A18 Pro. On older hardware without PAC (Intel Macs), this would be a controllable function pointer call.
- The service does NOT validate llvmVersion before attempting dlopen.

### Finding 2: requestType 0x10 -> Unvalidated MachO Parse
- **Severity**: Medium-High
- Attacker-controlled data buffer is passed directly to `metalfe::GPUArchiver::guessDescriptorExtension` without size/magic validation
- The crash at an address containing ASCII "MUT[" suggests the parser is reading structured data from the input buffer
- This is a memory corruption vector in the LLVM-based GPU archiver
- Since the service runs as the calling user (no privilege boundary for same-user), the impact is primarily sandbox escape: a sandboxed app can trigger code execution in the unsandboxed MTLCompilerService

### Finding 3: No Input Validation on XPC Messages
- The service does NOT validate that required keys exist or have correct types before processing
- Empty/minimal data causes crashes rather than graceful error returns
- `buildRequest` calls `abort()` on invalid data instead of returning an error

### Finding 4: Service Runs Unsandboxed as Calling User
- `_MultipleInstances: true` means each client gets a dedicated process
- The process runs as the UID of the XPC client
- Only entitlement is `com.apple.developer.hardened-process`
- A sandboxed app that can craft XPC messages to MTLCompilerService gains code execution outside its sandbox

### Finding 5: pluginPath Allows Arbitrary dlopen
- The `pluginPath` key triggers `MTLCodeGenServiceSetPluginPath` which loads a compiler plugin from a client-specified path
- Combined with sandbox extension tokens, a client could potentially provide a path + token to load attacker-controlled code
- This needs further investigation: what validation (if any) exists on pluginPath?

## Next Steps

1. **pluginPath exploitation**: Test if pluginPath accepts arbitrary dylib paths and if code signing is validated on the loaded plugin
2. **machOFD fuzzing**: The requestType 0x10 path with controlled MachO data is the strongest crash primitive -- fuzz with valid-ish MachO headers
3. **Sandbox escape chain**: Confirm that a sandboxed app (e.g., Safari renderer) can connect to MTLCompilerService and exercise these paths
4. **Cross-user testing**: Since root instances exist, determine if a user-level process can target the root-owned MTLCompilerService instances
5. **sandboxTokens abuse**: Test if forged/invalid sandbox tokens cause additional parsing bugs

## Tool Artifacts

- **XPC probe**: `tools/custom/mtl-xpc-test/mtl_xpc_probe.m`
- **RE source**: `artifacts/ghidra-projects/mtl-re/mtl_xpc_handlers.c`
- **Crash reports**: `~/Library/Logs/DiagnosticReports/MTLCompilerService-2026-04-22-*.ips`
