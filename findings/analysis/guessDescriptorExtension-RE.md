# metalfe::GPUArchiver::guessDescriptorExtension — RE Analysis

## Date: 2026-04-22
## Binary: libGPUCompilerImpl.dylib (from dyld shared cache)
## Path: /System/Library/PrivateFrameworks/GPUCompiler.framework/Versions/32023/Libraries/libGPUCompilerImpl.dylib

## Summary

The function determines file extension type for Metal descriptors by inspecting buffer content. A type confusion bug allows XPC input bytes to be treated as a heap pointer, creating an unprivileged read primitive from MTLCompilerService's address space.

## How Input Becomes the Faulting Address

1. XPC payload arrives via requestType 0x10
2. Payload bytes populate a `MemoryBuffer` object's fields
3. At `[MemoryBuffer+0x8]`, bytes that should be `BufferStart` (a pointer to heap) instead contain raw XPC payload content
4. Function does `ldp x8, x9, [x20, #0x8]` — loads BufferStart and BufferEnd
5. Checks size >= 8 bytes: `sub x9, x9, x8; cmp x9, #0x8`
6. If passes: reads 4 bytes at `BufferStart + 4` via `ldr w10, [x21]`
7. **Read address = (8 bytes from XPC payload at MemoryBuffer+0x8) + 4**

## Crash Details

- FAR: 0x4d55545b52b26a2e (ASCII: "MUT[R..." — raw XPC data)
- ESR: Data Abort, byte read, Translation fault
- Faulting instruction: `ldr w10, [x21]` at function offset +0x628

## Exploitation: Comparison Oracle

The 4 bytes read from the controlled address are compared against 11 known magic values:
- `.pipelines-json`, `.mtlp-json`/`.mtlp`, `.mtl4-json`/`.mtl4`
- `.airp-json`/`.airp`, `.aird`/`.airf`/`.aira`/`.airo`/`.airc`/`.airs`
- `.btnf-json`/`.btnf`

By observing:
- **Crash** (SIGSEGV) = address unmapped → no info
- **Error response** "not a binary flatbuffer" = address mapped but size check failed
- **Match on specific extension** = 4 bytes at target address match known magic

This creates a limited but real information leak:
- Can determine if an arbitrary address is mapped (crash vs. response)
- Can detect specific 4-byte values at mapped addresses
- Throttled by 10-second consecutive crash timeout

## Write Path

**None found.** All stores in the function write to local stack variables (the extension table). The controlled pointer is only used for reads.

## Impact

- **No root needed** — any Metal-using app can send requestType 0x10
- **No entitlements needed**
- MTLCompilerService has flags=0x0 (no hardened runtime)
- Read primitive from compiler's address space (contains compiled shader code, heap metadata)

## Artifacts

- Disassembly: artifacts/ghidra-projects/gpucompiler-re/guessDescriptorExtension-disasm.txt
- Decompiled: artifacts/ghidra-projects/gpucompiler-re/gpuarchiver-decompiled.c
- Crash reports: artifacts/mtl-crashes/
