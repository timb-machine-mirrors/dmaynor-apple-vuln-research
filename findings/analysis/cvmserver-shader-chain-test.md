# CVMServer -> AMFI Code Signing Chain Test Results

**Date:** 2026-04-22
**Platform:** Apple A18 Pro, macOS 26.4.1 (Tahoe)
**Test binary PID:** 62673 (Metal), 62947 (OpenCL), 63308 (OpenGL)

## Objective

Verify whether CVMServer registers compiled GPU code with AMFI via cdhash
when a normal app compiles a shader.

## What the RE showed (cvm_decompiled.c)

`_cvmsCodeSignObjectFileImageFromElem` (@ 0x100004b90):
1. Writes compiled element to `/private/var/db/CVMS/cvmsCodeSignObjXXXXXXXXXXXXXXXX`
2. Creates `SecStaticCode` from that path
3. Extracts `kSecCodeInfoUnique` (the cdhash) via `SecCodeCopySigningInformation`
4. Opens `AppleMobileFileIntegrity` IOService
5. Calls `IOConnectCallMethod(connection, selector=3, ...)` with the cdhash bytes
6. Calls `SecCodeMapMemory` to map the signed code

This function is called from `_cvmsServerElementBuild` (@ 0x1000040e8) but
**only when flag `(*(byte *)(element + 0xa5) & 1) != 0`** (lines 3570-3575
and 3913-3920 of the decompilation).

## Test Results

### Test 1: Metal shader compilation
- **Path:** app -> `com.apple.MTLCompilerService` (XPC)
- **CVMServer involved:** NO
- **CVMS files created:** NO
- **AMFI registration observed:** NO
- Metal compilation on A18 uses `MTLCompilerService` exclusively.
  MTLCompilerService has NO strings for `AppleMobileFileIntegrity`,
  `cvmsCodeSignObj`, or any AMFI-related functions.

### Test 2: OpenCL kernel compilation
- **Path:** app -> `com.apple.cvmsServ` (XPC, confirmed in logs)
- **CVMServer involved:** YES (XPC connection established)
- **CVMS files created:** NO
- **AMFI registration observed:** NO
- CVMServer accepted the connection but the 0xa5 flag was not set.

### Test 3: OpenGL GLSL shader compilation
- **Path:** app -> `com.apple.cvmsServ` (XPC, confirmed in logs)
- **CVMServer involved:** YES (XPC connection established)
- **OpenGL version reported:** "4.1 Metal - 90.5" (OpenGL layered on Metal)
- **CVMS files created:** NO
- **AMFI registration observed:** NO
- Same behavior as OpenCL. CVMServer handled the connection but no
  code signing path triggered.

## Key Finding: AMFI Registration Path is Architecture-Dependent

The CVMServer -> AMFI code signing chain EXISTS in the binary (confirmed by
strings: `AppleMobileFileIntegrity`, `/private/var/db/CVMS/cvmsCodeSignObj*`)
but is **NOT triggered on Apple Silicon A18 Pro**.

The conditional at element offset 0xa5 bit 0 gates entry to the code signing
path. On A18, this flag is never set because:

1. **Apple Silicon uses unified memory** — compiled GPU code doesn't need to
   be written to a separate file and mapped as executable. The code stays in
   shared memory accessible to both CPU and GPU.

2. **The code signing path was designed for Intel Macs** where compiled GPU
   code (from LLVM-based GPU compilers) needed to be written to disk, signed,
   registered with AMFI, and then memory-mapped for execution.

3. **Metal bypasses CVMServer entirely** on Apple Silicon, using
   `MTLCompilerService` which is an XPC service within the Metal framework
   itself. MTLCompilerService has no AMFI registration code.

## Implications for Research

1. **The CVMServer -> AMFI chain is a dead path on A18.** It exists in the
   binary for backward compatibility (Intel translation / Rosetta) but
   does not execute during normal Apple Silicon GPU usage.

2. **MTLCompilerService is the actual compilation service** for Metal on
   Apple Silicon. It compiles shaders without AMFI registration, suggesting
   compiled GPU code on Apple Silicon either:
   - Lives entirely in GPU-private memory (not subject to AMFI)
   - Is covered by the parent process's existing code signing
   - Uses a different trust mechanism

3. **Attack surface reassessment needed:**
   - CVMServer AMFI attack surface is Intel/Rosetta only
   - MTLCompilerService attack surface is the relevant one for A18
   - The lack of AMFI registration for compiled GPU code on Apple Silicon
     could be a design gap if that code can influence CPU execution

## CVMServer Process State

```
CVMServer PID: 522, running as root
Binary: /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/CVMServer
File descriptors: minimal (stdin/stdout/stderr only + dyld)
No active CVMS directory files, no IOKit connections observed
```

## Files

- Test source: `tools/custom/cvmserver-test/cvm_shader_test.m` (Metal)
- Test source: `tools/custom/cvmserver-test/cvm_opencl_test.m` (OpenCL)
- Test source: `tools/custom/cvmserver-test/cvm_opengl_test.m` (OpenGL)
- RE source: `artifacts/ghidra-projects/cvm-re/cvm_decompiled.c`
