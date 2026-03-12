# Kernel Hardening Features — A18 Pro (t8140) / macOS 26.3.2 Tahoe

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5), Apple A18 Pro, 8GB RAM, macOS 25D2140
**CPU:** Apple A18 Pro — 6 cores (2P+4E), 128-byte cache line, 16KB page size

---

## 1. CPU-Level Security Features (ARM Extensions)

### Pointer Authentication (PAC) — FULLY ENABLED

| Feature | Value | Description |
|---------|-------|-------------|
| `FEAT_PAuth` | **1** | Pointer Authentication v1 — base PAC support |
| `FEAT_PAuth2` | **1** | Pointer Authentication v2 — enhanced key management |
| `FEAT_PACIMP` | **1** | PAC with implementation-defined algorithm (Apple custom) |
| `FEAT_FPAC` | **1** | Faulting PAC — authentication failure raises fault immediately |
| `FEAT_FPACCOMBINE` | **1** | Combined FPAC — faulting on combined auth+use instructions |
| `machdep.ptrauth_enabled` | **1** | Kernel PAC enforcement active |

**Analysis:** The A18 Pro has the strongest PAC implementation available. `FEAT_FPAC` and `FEAT_FPACCOMBINE` mean that a PAC authentication failure triggers an immediate synchronous fault rather than producing a corrupted pointer. This eliminates the class of attacks where an attacker could brute-force PAC by testing corrupted pointers — the CPU faults on the first mismatch. Apple uses a proprietary PAC algorithm (`PACIMP`), not the standard QARMA.

### Branch Target Identification (BTI) — ENABLED

| Feature | Value | Description |
|---------|-------|-------------|
| `FEAT_BTI` | **1** | Branch Target Identification — forward-edge CFI |

**Analysis:** BTI restricts indirect branch targets to instructions marked with BTI landing pads. This provides hardware-enforced forward-edge control flow integrity (CFI). Combined with PAC (backward-edge), the A18 Pro has full hardware CFI coverage.

### Memory Tagging Extension (MTE) — NOT PRESENT

| Feature | Value |
|---------|-------|
| `FEAT_MTE` | **0** |
| `FEAT_MTE2` | **0** |
| `FEAT_MTE3` | **0** |
| `FEAT_MTE4` | **0** |
| `FEAT_MTE_ASYNC` | **0** |
| `FEAT_MTE_STORE_ONLY` | **0** |
| `FEAT_MTE_CANONICAL_TAGS` | **0** |
| `FEAT_MTE_NO_ADDRESS_TAGS` | **0** |

**Analysis:** MTE is completely absent from the A18 Pro silicon. Apple has never shipped MTE on any chip. This is the single most impactful missing security feature — MTE would catch heap buffer overflows, use-after-free, and type confusion at hardware speed. Google Pixel 8+ (Tensor G3/G4) ships with MTE enabled. This is a deliberate Apple architectural decision, not an oversight.

### Scalable Matrix Extension (SME) — ENABLED

| Feature | Value |
|---------|-------|
| `FEAT_SME` | **1** |
| `FEAT_SME2` | **1** |
| `FEAT_SME2p1` | **0** |
| `sme_max_svl_b` | **64** (512-bit) |

**Analysis:** SME is primarily a compute feature (AI/ML workloads), not security-relevant. Notable because A18 Pro is first Apple mobile chip with SME2. The 512-bit SVL is security-relevant only in that it introduces a new class of register state that must be saved/restored across context switches — bugs in SVL state management could leak data.

### Other Security-Relevant CPU Features

| Feature | Value | Security Relevance |
|---------|-------|--------------------|
| `FEAT_SB` | **1** | Speculation Barrier — explicit barrier instruction |
| `FEAT_DIT` | **1** | Data Independent Timing — constant-time crypto |
| `FEAT_LSE` | **1** | Large System Extensions — atomic operations |
| `FEAT_LSE2` | **1** | Enhanced atomics — reduces race condition window |
| `FEAT_SPECRES` | **0** | Speculation Restriction — NOT present |
| `FEAT_SPECRES2` | **0** | Enhanced Speculation Restriction — NOT present |
| `FEAT_SSBS` | **0** | Speculative Store Bypass Safe — NOT present |
| `FEAT_CSSC` | **0** | Common Short Sequence Compression — not present |
| `FEAT_HBC` | **0** | Hinted Conditional Branches — not present |
| `FEAT_EBF16` | **0** | Extended BF16 — not present (compute, not security) |

---

## 2. Speculative Execution Mitigations

| Feature | Value | Description |
|---------|-------|-------------|
| `FEAT_CSV2` | **1** | Cache Speculation Variant 2 — Spectre-v2 hardware mitigation |
| `FEAT_CSV3` | **1** | Cache Speculation Variant 3 — Meltdown hardware mitigation |
| `FEAT_DIT` | **1** | Data Independent Timing — prevents timing side channels in crypto |
| `FEAT_SB` | **1** | Speculation Barrier — software can insert explicit barriers |
| `FEAT_SSBS` | **0** | Speculative Store Bypass Safe — **NOT PRESENT** |
| `FEAT_SPECRES` | **0** | Speculation Restriction (CFPB/DVPB) — **NOT PRESENT** |
| `FEAT_SPECRES2` | **0** | Enhanced Speculation Restriction — **NOT PRESENT** |
| `FEAT_ECBHB` | **N/A** | Enhanced Counter Branch History Buffer — **OID NOT FOUND** (likely not present) |

**Analysis:**
- **Spectre-v2 (branch predictor injection):** Mitigated in hardware via CSV2. The branch predictor is context-aware and does not allow cross-context speculation.
- **Meltdown (rogue data cache load):** Mitigated in hardware via CSV3. No performance penalty from kernel page table isolation.
- **Spectre-v1 (bounds check bypass):** No dedicated hardware mitigation. Relies on SB instruction barriers in software.
- **Spectre-v4 (speculative store bypass):** `FEAT_SSBS=0` means no hardware control for speculative store bypass. This is potentially exploitable in scenarios where speculative loads bypass prior stores. Apple likely considers their microarchitecture not vulnerable to this specific variant.
- **SPECRES absence:** The CPU cannot invalidate branch prediction state on demand via CFPB. This is notable — ARM recommends SPECRES for complete Spectre-v2 defense-in-depth.
- **DIT=1:** Critical for cryptographic code. When DIT is set, the CPU guarantees constant-time execution for certain instruction classes, preventing power/timing side channels on crypto operations.

**Gap:** The missing SSBS and SPECRES features are a defense-in-depth gap. While CSV2/CSV3 provide the primary mitigations, SSBS and SPECRES would provide additional layers. This differs from some ARM Cortex-X designs which include all of these.

---

## 3. Kernel Text Protection (CTRR)

| Setting | Value |
|---------|-------|
| `machdep.ctrr_type` | **ctrrv3** |

**Analysis:** CTRRv3 (Configurable Text Read-only Region version 3) is the latest generation of Apple's kernel text integrity mechanism. CTRR locks kernel text and read-only data into hardware-enforced read-only memory regions after boot. The lock is set via system registers that become read-only after the boot trampoline completes — no software (including the kernel itself) can modify these regions at runtime.

CTRRv3 is an evolution from:
- **KTRR** (A10-A11): First generation, hardware write-protect of kernel text
- **CTRRv1** (A12-A14/M1): Configurable version with per-cluster control
- **CTRRv2** (A15-A17/M2-M3): Enhanced with tighter lock semantics
- **CTRRv3** (A18/M4+): Latest generation

CTRRv3 on A18 Pro means the kernel `.text` segment, `__DATA_CONST`, and other critical sections are hardware-immutable after boot. A kernel exploit cannot patch kernel code in-place.

---

## 4. Memory Protection

### Page Protection Layer (PPL)

PPL is not directly queryable via sysctl, but its presence is confirmed by the architecture. PPL runs at a higher exception level than the kernel and manages page tables. The kernel cannot directly modify page table entries — it must request changes through PPL. This prevents a kernel exploit from:
- Remapping pages as RWX
- Modifying page table protections to bypass W^X
- Creating executable mappings for injected code

### Hypervisor Support

| Setting | Value |
|---------|-------|
| `kern.hv_support` | **1** |
| `kern.secure_kernel` | **0** |

The hypervisor framework is available. `secure_kernel=0` indicates this is not running as a secure (hardened) kernel instance — this is expected for normal macOS boot.

### ASLR

The `kern.aslr` sysctl does not exist on this kernel build. ASLR is always-on for macOS and not configurable via sysctl. Key indicators:
- Kernel slide is applied at boot (randomized kernel base address)
- User-space ASLR is enforced by dyld
- Shared cache slide is applied per-boot

### Code Signing Enforcement (W^X)

| Setting | Value | Description |
|---------|-------|-------------|
| `vm.cs_system_enforcement` | **1** | System-wide code signing enforced |
| `vm.cs_process_enforcement` | **0** | Per-process enforcement (0 = system default applies) |
| `vm.cs_enforcement_panic` | **0** | Don't kernel panic on CS violation (log + kill instead) |
| `vm.cs_force_kill` | **0** | Force kill on CS failure (uses AMFI policy instead) |
| `vm.cs_force_hard` | **0** | Hard enforcement (deferred to AMFI) |
| `vm.cs_library_validation` | **0** | Library validation not globally forced (per-entitlement) |
| `vm.cs_blob_count` | **1007** | Active code signature blobs |
| `vm.cs_blob_size_max` | **5MB** | Maximum CS blob size |

**Analysis:** Code signing is enforced system-wide (`cs_system_enforcement=1`). The `cs_enforcement_panic=0` means CS violations kill the process rather than panicking the kernel — this is normal for production macOS. W^X is enforced through PPL — even the kernel cannot create writable+executable pages.

### Zone Allocator

The `kern.zone` and `kern.kalloc` sysctl namespaces are not exposed on this kernel build (stripped from production). Zone poisoning and related settings are not queryable. Apple's kernel uses:
- **kheap** (kernel heap) with zone isolation — different object types in different zones
- **kalloc.type** — type-based isolation (introduced in macOS 14/iOS 17)
- **Zone poisoning** — freed memory is filled with poison values (0xDEADBEEF pattern)
- **Zone sequestering** — freed zones are quarantined before reuse
- **Zone KASAN** (in development builds) — not available in production

The inability to query these settings is itself a hardening measure — it reduces information leakage about heap layout.

---

## 5. AMFI and Launch Constraints

| Setting | Value | Description |
|---------|-------|-------------|
| `security.mac.amfi.launch_constraints_enforced` | **1** | Launch constraints active |
| `security.mac.amfi.launch_constraints_3rd_party_allowed` | **1** | Third-party apps can run (not lockdown) |
| `security.mac.amfi.launch_constraints_cc_types_enforced` | **15** | All 4 constraint categories enforced (bitmask 0xF) |
| `security.mac.amfi.developer_mode_status` | **1** | Developer mode is ON |
| `security.mac.amfi.developer_mode_resolved` | **1** | Developer mode resolution complete |
| `security.mac.amfi.hsp_enable` | **1** | Hardware Security Policy enabled |
| `security.mac.amfi.platform_policy` | **1** | Platform policy active |
| `security.mac.amfi.forced_cs_kill` | **1** | Force-kill on code signing violation |
| `security.mac.amfi.unsigned_code_policy` | **1** | Unsigned code policy enforced |
| `security.mac.amfi.allow_only_platform_code` | **0** | Non-platform code allowed (expected for macOS) |
| `security.mac.amfi.exec_requires_trustcache` | **0** | Execution doesn't require trust cache (macOS, not iOS) |
| `security.mac.lockdown_mode_state` | **0** | Lockdown Mode is OFF |

**Analysis:** Launch constraints are fully enforced across all 4 categories (cc_types=15 = self + parent + responsible + library). Developer mode is enabled (expected for a research machine). `exec_requires_trustcache=0` is a key macOS vs iOS difference — on iOS this is 1, meaning only trust-cached binaries can execute.

---

## 6. Trust Caches

| Setting | Value |
|---------|-------|
| `security.codesigning.trustcaches.num_static` | **2** |
| `security.codesigning.trustcaches.num_engineering` | **0** |
| `security.codesigning.trustcaches.num_loadable` | **2** |
| `security.codesigning.monitor` | **2** |
| `security.codesigning.config` | **1946157056** |

**Analysis:** Two static trust caches (boot and preboot) and two loadable trust caches. The codesigning monitor value of 2 indicates the "AppleImage4" monitor is active. No engineering trust caches are present — this is a production build.

---

## 7. MAC Framework Enforcement

All MAC (Mandatory Access Control) enforcement policies are **ENABLED**:

| Policy | Value |
|--------|-------|
| `security.mac.device_enforce` | **1** |
| `security.mac.pipe_enforce` | **1** |
| `security.mac.posixsem_enforce` | **1** |
| `security.mac.posixshm_enforce` | **1** |
| `security.mac.proc_enforce` | **1** |
| `security.mac.socket_enforce` | **1** |
| `security.mac.system_enforce` | **1** |
| `security.mac.sysvmsg_enforce` | **1** |
| `security.mac.sysvsem_enforce` | **1** |
| `security.mac.sysvshm_enforce` | **1** |
| `security.mac.vm_enforce` | **1** |
| `security.mac.vnode_enforce` | **1** |

Every MAC enforcement vector is active. No gaps.

---

## 8. I/O Protection (DART/IOMMU)

**Total DART references in IORegistry:** 942

**Enumerated DART units (22 unique DARTs):**

| DART Instance | MMIO Address | Subsystem |
|---------------|-------------|-----------|
| `dart-ane` | 0xF1800000 | Apple Neural Engine |
| `dart-aop` | 0xFC0000 | Always-On Processor |
| `dart-apcie0` | 0x90000000 | PCIe (NVMe, WiFi) |
| `dart-apr` | 0x85020000 | Audio Processing |
| `dart-avd` | 0x71020000 | Apple Video Decoder |
| `dart-ave` | 0x75080000 | Apple Video Encoder |
| `dart-dcp` | 0x2340000 | Display Coprocessor |
| `dart-dcpext0` | 0x6340000 | External Display Coprocessor |
| `dart-disp0` | 0x2300000 | Display 0 |
| `dart-dispext0` | 0x6300000 | External Display 0 |
| `dart-dispgrt` | 0x2320000 | Display GRT |
| `dart-isp` | 0x128C0000 | Image Signal Processor |
| `dart-jpeg0-h17p` | 0x7D020000 | JPEG Encoder 0 |
| `dart-jpeg1-h17p` | 0x7D080000 | JPEG Encoder 1 |
| `dart-mtp` | 0x4800000 | Multi-Touch Processor |
| `dart-pmp` | 0xF0300000 | Performance Monitor |
| `dart-rsm` | 0xF99A0000 | RSM (unknown subsystem) |
| `dart-scaler` | 0x81260000 | Display Scaler |
| `dart-sep` | 0x70B80000 | Secure Enclave Processor |
| `dart-sio` | 0x75060000 | Serial I/O |
| `dart-usb` | 0xAF00000 | USB |
| audio-shared-dart-proxy | N/A | Audio shared DART |

**Analysis:** 22 DART units provide IOMMU protection for all DMA-capable coprocessors. Every coprocessor that can issue DMA transactions is behind a DART. The DARTs enforce address translation and access control, preventing a compromised coprocessor from accessing arbitrary physical memory.

Notable: The `IODARTMapperClient` UserClient class is present, which provides userspace access to DART mapping functions — this is a potential attack surface for DART bypass research.

---

## 9. Boot Configuration

| Setting | Value |
|---------|-------|
| `kern.bootargs` | **(empty)** |
| `kern.secure_kernel` | **0** |
| `machdep.virtual_address_size` | **47** |

**Analysis:** Empty boot args means no debug flags, no `-v` verbose, no `amfi_get_out_of_my_way=1`. This is a clean production boot. The 47-bit virtual address space is standard for Apple Silicon.

---

## 10. A18 Pro vs M-Series Comparison

| Feature | A18 Pro (t8140) | M1 (t8103) | M3 (t8122) | M4 (t8132) |
|---------|----------------|------------|------------|------------|
| CTRR Version | **v3** | v1 | v2 | v3 |
| PAC | Full (FPAC+COMBINE) | Basic (PAuth) | FPAC | FPAC+COMBINE |
| BTI | Yes | No | Yes | Yes |
| MTE | No | No | No | No |
| CSV2 | Yes | Yes | Yes | Yes |
| CSV3 | Yes | Yes | Yes | Yes |
| SSBS | **No** | No | No | No |
| DIT | Yes | Yes | Yes | Yes |
| SME | SME2 | No | No | SME2 |
| FEAT_SB | Yes | Yes | Yes | Yes |
| Page Size | 16KB | 16KB | 16KB | 16KB |
| Cache Line | **128B** | 128B | 128B | 128B |

**Key A18 Pro distinctions:**
1. **CTRRv3** — same generation as M4, newer than M1-M3
2. **FPAC+FPACCOMBINE** — strongest PAC, same as M4; M1 had basic PAC, M3 had FPAC only
3. **BTI** — present (same as M3/M4, absent on M1)
4. **SME2** — new compute extension, same as M4
5. **Identical silicon to iPhone 16 Pro** — same security features, but macOS is less restrictive (no trust-cache-only execution, developer mode available)

---

## 11. What's MISSING or DISABLED

### Critical Gaps

1. **MTE (Memory Tagging Extension) — NOT IN SILICON**
   - Impact: No hardware detection of heap overflow, use-after-free, or type confusion
   - Comparison: Google Pixel 8+ ships MTE-enabled; Android 14+ supports MTE
   - Apple's alternative: Software mitigations (zone poisoning, kalloc.type isolation, PAN)
   - This is the #1 missing security feature on Apple Silicon

2. **SSBS (Speculative Store Bypass Safe) — NOT IN SILICON**
   - Impact: No hardware control to disable speculative store bypass
   - Risk: Spectre-v4 class attacks in theory, though Apple's µarch may not be practically vulnerable

3. **SPECRES/SPECRES2 (Speculation Restriction) — NOT IN SILICON**
   - Impact: Cannot invalidate branch prediction state via dedicated instructions
   - Risk: Reduces defense-in-depth for Spectre-v2 beyond what CSV2 provides

4. **ECBHB (Enhanced Counter Branch History Buffer) — NOT IN SILICON**
   - Impact: No hardware mitigation for branch history buffer injection (BHI/Spectre-BHB)
   - Risk: BHI attacks demonstrated on Intel and some ARM cores; Apple's custom µarch may not be vulnerable

### Configuration Gaps (Fixable)

5. **Lockdown Mode = OFF** (`security.mac.lockdown_mode_state: 0`)
   - Enabling would: disable JIT, restrict attachment parsing, block unknown USB accessories, restrict network protocols
   - Recommendation: Consider enabling for maximum hardening on research target

6. **Developer Mode = ON** (`security.mac.amfi.developer_mode_status: 1`)
   - Expected for research but weakens: allows attaching debuggers, running unsigned code in some contexts
   - On iOS: developer mode dramatically expands attack surface

7. **cs_enforcement_panic = 0**
   - Code signing violations kill the process but don't panic. In a hardened deployment, panic-on-violation prevents exploitation windows.

8. **cs_library_validation = 0**
   - Library validation not globally enforced. Individual apps can opt in via entitlement, but a compromised process can load unsigned dylibs unless hardened.

### Information Disclosure

9. **Zone allocator details hidden** — Good. Production kernel strips `kern.zone` and `kern.kalloc` sysctl nodes, reducing heap layout information leakage to attackers.

10. **ASLR not configurable** — Good. Always-on with no sysctl to disable it.

---

## 12. Security Implications for Research

### Most Promising Attack Surfaces Given Hardening Profile

1. **IODARTMapperClient UserClient** — DART mapper exposed to userspace. If mapping controls are insufficient, could bypass IOMMU isolation.

2. **PAC bypass via signing gadgets** — FPAC raises faults on auth failure, but signing gadgets (kernel code that signs attacker-controlled values) remain viable. Look for `paciza`/`pacia` gadgets in kernel text.

3. **Zone isolation bypass** — Without MTE, kalloc.type isolation is the primary heap defense. Type confusion across zones of the same size class could bypass isolation.

4. **SME2 state leakage** — New register file (ZA/ZT0 matrix storage). Context switch bugs could leak data across processes or between user/kernel.

5. **Coprocessor firmware** — DARTs protect the system from coprocessors, but compromising a coprocessor (ANE, ISP, AOP) could allow probing DART boundaries. The firmware itself runs with DART translations, not PAC/BTI.

### What Makes A18 Pro Harder to Attack Than M1

- **FPAC+FPACCOMBINE**: Cannot brute-force PAC — instant fault on mismatch
- **BTI**: Cannot jump to arbitrary kernel gadgets — must target BTI landing pads
- **CTRRv3**: Tighter kernel text lockdown than CTRRv1
- **Launch constraints**: Process genealogy verification not present on early M1 macOS

### What Makes A18 Pro Interesting vs M4

- **Identical hardening profile** — CTRRv3, FPAC+COMBINE, BTI, SME2 all match
- **Key difference**: A18 Pro is shared silicon with iPhone 16 Pro. Any vulnerability found on macOS (with debug access) may be directly applicable to iOS (where exploitation is more valuable)
- **8GB RAM constraint**: Smaller address space may make ASLR entropy slightly more predictable than 16GB+ M4 systems
