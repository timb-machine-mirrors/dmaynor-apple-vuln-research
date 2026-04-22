# GPUCompiler Framework LLVM Attack Surface Analysis

**Date:** 2026-04-22
**Target:** `/System/Library/PrivateFrameworks/GPUCompiler.framework/Versions/32023/Libraries/libGPUCompilerImplLazy.dylib`
**Method:** Strings, symbols, and framework dependency analysis (no Ghidra -- binary too large at 49MB)

## Binary Profile

| Property | Value |
|----------|-------|
| Size | 49MB (51,846,144 bytes) |
| Architecture | Universal: x86_64 + arm64e |
| Version | 32023.255.1 |
| Exported symbols | 16 (extremely narrow public API) |
| AIR intrinsics | 217+ (`air.*` namespace) |
| Assertion strings | 63 |

## Exported API (Complete -- Only 6 Functions)

All exports go through the `__clang_metalfe_GPUCompiler_*` namespace:

```
compileFromSourceWrapper          -- MSL source -> AIR compilation
compileFromSourceToBufferWrapper  -- MSL source -> in-memory buffer
compileFromSourceToFileWrapper    -- MSL source -> file output
linkWrapper                       -- metallib linking
linkToBufferWrapper               -- metallib linking -> in-memory buffer
linkToFileWrapper                 -- metallib linking -> file output
```

**Key insight:** Only 6 entry points, but each drives the entire 49MB LLVM compiler pipeline internally. The compile functions parse Metal Shading Language (MSL) source. The link functions parse `.metallib` archives containing AIR bitcode.

## Dependency Chain

```
libGPUCompilerImplLazy.dylib
  -> libGPUCompilerImpl.dylib      (actual LLVM compiler)
  -> libllvm-flatbuffers.dylib     (FlatBuffers serialization)
  -> libarchive.2.dylib            (archive parsing -- metallib containers)
  -> libLLVM.dylib                 (LLVM backend)
  -> libc++, libSystem
```

**Three distinct parser attack surfaces in the dependency chain:**
1. **libarchive** -- metallib container parsing (well-studied, many historical CVEs)
2. **LLVM bitcode/bitstream** -- AIR bitcode parsing (fork of upstream LLVM, custom extensions)
3. **FlatBuffers** -- serialized compiler data structures

## Attack Surface #1: AIR Bitcode Parser

The binary contains LLVM bitcode/bitstream reader infrastructure. Key strings:

```
introduce a module file extension for testing purposes. The argument is parsed as blockname:major:minor:hashed:user info
Module is missing AIR version number
Module missing AIR version number metadata node
AIR version metadata node is malformed
ignoring metallib, metallib AIR version (
', file AIR version (
```

The AIR (Apple Intermediate Representation) format is a custom LLVM bitcode dialect. The parser must handle:
- Version negotiation between metallib AIR version and module AIR version
- GPU family targeting metadata
- 217+ custom AIR intrinsics (atomics, threadgroup ops, texture access, raytracing, mesh shaders, tensor ops)
- Precompiled module (`.pcm`) deserialization -- 30+ prebuilt variants found in framework

**Vulnerability class:** Malformed AIR bitcode with invalid version metadata, corrupted intrinsic declarations, or type mismatches could trigger parser bugs. LLVM bitstream readers have historically been vulnerable to integer overflow in block size calculations, out-of-bounds reads on malformed abbreviation records, and type confusion in metadata parsing.

## Attack Surface #2: Metallib Container Format

The linker functions process `.metallib` files, which are archive containers. The framework links against `libarchive.2.dylib` for container parsing.

Key metallib-related error strings:
```
cannot gather sources of unnamed metallib
ignoring metallib, metallib type is not compatible with ci libraries
ignoring metallib, metallib type is not compatible with lowering libraries
ignoring metallib, metallib was built for '
Compress MetalLib sections
```

**Vulnerability class:** Crafted metallib archives could exploit libarchive parsing (header manipulation, path traversal, decompression bombs) before the AIR bitcode parser is even reached. The "Compress MetalLib sections" string confirms metallib sections can be compressed -- decompression is an additional attack vector.

## Attack Surface #3: AST Deserialization

The binary contains full Clang AST serialization/deserialization infrastructure:

```
<undeserialized declarations>
<undeserialized lookups>
AST Deserialization Issue
AST Serialization Issue
Dump declarations that are deserialized from PCH, for testing
EAGERLY_DESERIALIZED_DECLS
```

This is used for precompiled Metal header modules (`.pcm` files). The framework ships 30+ prebuilt implicit modules. If an attacker can influence which `.pcm` file is loaded or substitute a crafted one, the AST deserializer becomes the target.

## Attack Surface #4: Built-in Static Analysis (Reachable?)

The binary contains the entire Clang static analyzer checker list (100+ checkers), including:
```
alpha.security.ArrayBound
alpha.security.ArrayBoundV2
security.insecureAPI.DeprecatedOrUnsafeBufferHandling
alpha.security.MallocOverflow
alpha.security.MmapWriteExec
alpha.security.ReturnPtrRange
alpha.security.cert.env.InvalidPtr
```

If the static analyzer runs during shader compilation, checker bugs become reachable from crafted shader input.

## Error Handling / Defensive Gaps

Overflow-related builtins present (compiler aware of overflow, but not all paths may check):
```
__builtin_add_overflow / __builtin_sub_overflow / __builtin_mul_overflow
__builtin_sadd_overflow / __builtin_ssub_overflow / __builtin_smul_overflow
(+ unsigned variants)
```

No CVE references, no "vulnerability" strings, no "security" fix markers found in the binary.

## MTLCompiler Framework Status

- **Binary:** Broken symlink -- `Versions/Current/MTLCompiler` does not exist
- **Exported symbols:** 0
- **Actual content:** Only contains `libmetal_boundscheck.a` (19KB, LLVM bitcode wrapper) and metadata plists
- **Conclusion:** MTLCompiler is a resource-only framework. All actual compilation work is done by GPUCompiler. The `libmetal_boundscheck.a` is linked into compiled shaders for runtime bounds checking.

## Neo vs Air M5 Comparison

| Property | Neo (Mac Studio M4 Ultra) | Air M5 |
|----------|---------------------------|--------|
| Binary size | 49MB | 49MB |
| Architecture | x86_64 + arm64e | x86_64 + arm64e |
| Exported symbols | 16 | 16 |
| Version | 32023.255.1 | 32023.255.1 |

**Identical binaries.** The GPUCompiler framework does not vary between M4 Ultra and M5 -- GPU-specific targeting happens at runtime via metadata, not different compiler builds. This means any vulnerability found here applies universally across all Apple Silicon Macs on the same OS version.

## Attack Chain Relevance

### CVMServer Chain
CVMServer loads GPUCompiler to compile OpenGL/OpenCL shaders on-the-fly. The attack path:
1. Application submits crafted shader source via OpenGL/CL API
2. CVMServer receives shader via XPC, invokes `compileFromSourceToBufferWrapper`
3. Full LLVM pipeline executes on attacker-controlled input
4. **CVMServer runs as root with no sandbox** (per prior findings)

### MTLCompilerService Chain
MTLCompilerService handles Metal shader compilation:
1. Application submits Metal shader library or source
2. Service invokes compile/link functions
3. The `linkWrapper` path parses `.metallib` files through libarchive + AIR bitcode
4. MTLCompilerService sandbox profile is the constraint here

## Priority Attack Vectors (Ranked)

1. **Crafted metallib via linkWrapper** -- Two parser stages (libarchive + AIR bitcode), reachable through Metal API `newLibraryWithData:`. Especially interesting through CVMServer which has no sandbox.

2. **Malformed AIR bitcode** -- Custom LLVM bitcode dialect with 217+ intrinsics. Apple's fork likely diverges from upstream LLVM, meaning upstream fuzzing may not cover Apple-specific parsing paths.

3. **MSL source compilation** -- Full C++-derived parser (Clang) on attacker-controlled source. Most complex attack surface but also most hardened (Clang is heavily fuzzed upstream).

4. **Precompiled module substitution** -- If the PCM search path can be influenced, crafted AST data becomes parseable. Lower likelihood but high impact.

## Recommendations

1. **Fuzz the metallib format** -- Create a corpus of valid `.metallib` files, mutate, and feed through `metal-lld` or directly via Metal API `newLibraryWithData:`. Target both libarchive container parsing and AIR bitcode parsing.

2. **Diff Apple's LLVM fork** -- Compare AIR bitcode reader against upstream `BitcodeReader.cpp`. Any Apple-specific block IDs or record types are high-value fuzzing targets.

3. **CVMServer is the delivery vehicle** -- Same compiler, but CVMServer runs as root with no sandbox. Any GPUCompiler bug found via Metal/MTLCompilerService should also be tested through the OpenGL/CVMServer path.

4. **libarchive version audit** -- Check if the bundled libarchive matches the latest patched version. Historical libarchive CVEs (especially in zip/gzip handlers) may apply.
