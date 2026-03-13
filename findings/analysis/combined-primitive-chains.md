# Combined Exploitation Primitive Chain Analysis — MacBook Neo (A18 Pro, t8140)

**Date:** 2026-03-13
**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), 8GB RAM, macOS 26.3.2 Tahoe (25D2140)
**Type:** Capstone analysis — maps all confirmed unprivileged primitives and viable attack chains
**Sources:** 16 findings across hw/ and os/ layers (Phases 3.2-9.1)

---

## 1. Complete Primitive Inventory

All primitives below are **confirmed accessible from unprivileged userspace** (UID 501, no entitlements, no root) unless otherwise noted.

### 1.1 Denial of Service Primitives

| ID | Primitive | Source Finding | Mechanism | Severity | Reliability |
|----|-----------|---------------|-----------|----------|-------------|
| **DoS-1** | NECP kernel memory exhaustion | necp-exploitation-deep-dive.md | 104K clients/sec x ~2.2KB = 225 MB/sec wired memory. No rate limit, no per-process cap, invisible to jetsam. | **HIGH** | **HIGH** — 100% reproducible |
| **DoS-2** | IOSurface jetsam bypass — security daemon kill | iosurface-jetsam-bypass-dos.md | Incompressible IOSurface allocations drive system to ~19MB free. Jetsam kills priority-40 daemons: cryptexd, secinitd, trustd, sandboxd, seld. | **HIGH** | **MEDIUM** — depends on initial memory state |
| **DoS-3** | BT DEXT crash cascade → kernel panic | bt-userclient-active-probing.md | SendImage (sel 7) assertion crash or HCI IPC write NULL deref. 3-5 DEXT crashes trigger IOUserServer threshold → kernel panic. | **CRITICAL** | **HIGH** — 10-line PoC, 100% reproducible |
| **DoS-4** | BT power cycle / function reset | bt-userclient-active-probing.md | Sel 3 (powerCycle, 429ms) or sel 5 (PCIe FLR, 128ms) disconnects all BT devices. No entitlements. | **MEDIUM** | **HIGH** — 100% reproducible |
| **DoS-5** | AMFI validation cache flush | amfi-flush-race-analysis.md | Sel 4 (flushAllValidations) forces system-wide code re-validation on every exec. Performance degradation. | **LOW** | **HIGH** — 100% reproducible |
| **DoS-6** | TXM kernel panic via AMFI selectors | amfi-userclient-struct-analysis.md | AMFI selectors 3/5/11/16 with crafted inputs trigger TXM GL0 panic → full system crash. | **CRITICAL** | **MEDIUM** — exact trigger selector not isolated |
| **DoS-7** | NECP multi-process amplification | necp-exploitation-deep-dive.md | 4 children x 25K clients = 100K clients, ~90MB kernel wired memory. No per-UID limit. | **HIGH** | **HIGH** — 100% reproducible |
| **DoS-8** | AppleJPEGDriver mass open | video-codec-attack-surface.md | Opens for types 0-7 succeed unprivileged. Mass IOServiceOpen creates kernel-side state. | **LOW** | **HIGH** — opens succeed, impact limited |
| **DoS-9** | Mach OOL memory amplification | mach-trap-mig-deep-probe.md | 16MB OOL messages accepted. 5 messages x 16MB = 80MB kernel-managed OOL per port. | **LOW** | **HIGH** — consistent behavior |

### 1.2 Information Leak Primitives

| ID | Primitive | Source Finding | What Leaks | Severity | Reliability |
|----|-----------|---------------|------------|----------|-------------|
| **Leak-1** | NECP network topology | necp-exploitation-deep-dive.md, skywalk-syscall-probing.md | Default gateway IP, 3 interface UUIDs, policy IDs, routing flags — 222 bytes per LIST. | **MEDIUM** | **HIGH** — single syscall |
| **Leak-2** | NECP domain/account kernel echo | necp-exploitation-deep-dive.md | Arbitrary strings stored in kernel and echoed verbatim via COPY. 96% content control (510/531 bytes). | **LOW** | **HIGH** |
| **Leak-3** | Kernel zone enumeration | voucher-exploit-primitives.md | 295 kernel zones visible via `mach_zone_info` from unprivileged. Zone names, element sizes, current/max usage. | **MEDIUM** | **HIGH** — no privilege check |
| **Leak-4** | Voucher port name predictability | voucher-exploit-primitives.md | Voucher port names follow predictable sequence (0xe03, 0xe07, 0xe0b — increment by 4). | **LOW** | **HIGH** |

### 1.3 Heap Manipulation Primitives

| ID | Primitive | Source Finding | Capability | Severity | Reliability |
|----|-----------|---------------|------------|----------|-------------|
| **Heap-1** | NECP heap spray/groom | necp-heap-grooming-primitives.md | 100K+ allocs/sec, 13.4us avg (6.7% CoV), 96% content control. Confirmed hole filling. Targets kalloc.2048 type-segregated zone. | **HIGH** | **HIGH** — excellent timing precision |
| **Heap-2** | NECP surgical deallocation | necp-heap-grooming-primitives.md | Free exactly one client by UUID. Creates precise holes for object replacement. | **HIGH** | **HIGH** |
| **Heap-3** | IOSurface virtual memory pressure | iosurface-jetsam-bypass-dos.md | Deferred physical allocation via IOSurface. Attacker controls timing of physical page faults. Pages not attributed to allocating process. | **MEDIUM** | **HIGH** |
| **Heap-4** | Voucher rapid creation | voucher-exploit-primitives.md, mach-trap-mig-deep-probe.md | 1.48M vouchers/sec. Dedicated 56B zone (type-isolated). Aggressive deduplication limits distinct object creation. | **LOW** | **HIGH** — deduplication limits utility |
| **Heap-5** | AMFI sel 2 pre-authorization allocation | amfi-userclient-struct-analysis.md | Struct input triggers kernel memory allocation BEFORE permission check (returns NoMemory). Allocation size potentially user-controlled. | **MEDIUM** | **MEDIUM** — returns NoMemory, behavior needs characterization |
| **Heap-6** | ANE IOSurface creation (arbitrary size) | ane-directpath-active-probing.md | `_ANEIOSurfaceObject.createIOSurfaceWithWidth:pixel_size:height:` — up to 2GB per surface. Virtual allocation (lazy physical). | **LOW** | **HIGH** |
| **Heap-7** | Metal GPU buffer allocation | agx-userclient-probing.md | Up to 4GB per buffer via Metal. Shared (CPU+GPU) or private (GPU-only). 513MB tested. | **LOW** | **HIGH** |

### 1.4 Code Signing / Policy Manipulation Primitives

| ID | Primitive | Source Finding | Capability | Severity | Reliability |
|----|-----------|---------------|------------|----------|-------------|
| **CS-1** | AMFI validation cache flush (sel 4) | amfi-flush-race-analysis.md | Atomically bumps `cs_blob_generation_count`, forcing full re-validation of all code on next exec. | **LOW** | **HIGH** — succeeds every call |
| **CS-2** | AMFI completeSecurityBootMode (sel 16) | amfi-userclient-struct-analysis.md | Transitions TXM boot state machine. Succeeds with scalar argument from unprivileged. Initiates developer mode daemons after call. | **HIGH** | **HIGH** — confirmed SUCCESS |
| **CS-3** | AMFI updateDeviceState (sel 17) | amfi-userclient-struct-analysis.md | Updates device state, may trigger SEP refresh. Succeeds from unprivileged. | **MEDIUM** | **HIGH** — confirmed SUCCESS |

### 1.5 Apple Intelligence / AI Pipeline Primitives

| ID | Primitive | Source Finding | Capability | Severity | Reliability |
|----|-----------|---------------|------------|----------|-------------|
| **AI-1** | Preference injection — safety control bypass | apple-intelligence-tool-execution-poc.md | Write to `com.apple.intelligenceflow` disables: tool allowlist (exposes 930 tools), user confirmation, input validation, PII redaction. Persists across daemon restarts. | **CRITICAL** | **HIGH** — single `defaults write` |
| **AI-2** | Three writable preference domains | apple-intelligence-live-validation.md | `com.apple.intelligenceflow`, `com.apple.siri.DialogEngine`, `com.apple.humanunderstanding` — all writable by any non-sandboxed process. | **HIGH** | **HIGH** — confirmed live |
| **AI-3** | Content injection via Reminders | apple-intelligence-live-validation.md | Prompt injection payloads inserted via EventKit API. intelligenceflowd has mach-lookup to remindd. | **HIGH** | **HIGH** — payloads created and access chain verified |
| **AI-4** | 540 auto-execute tools (risk level 2) | apple-intelligence-tool-execution-poc.md | 58% of 930 tools auto-execute with no user confirmation. Complete chains exist: email search → URL exfiltration, contact read → shortcut persistence. | **HIGH** | **MEDIUM** — end-to-end execution unvalidated |
| **AI-5** | Response validation disabled | apple-intelligence-tool-execution-poc.md | Empty rules array in ResponseGenerationResponseValidation.plist. No code-level output checking. | **HIGH** | **HIGH** — confirmed in production plist |

### 1.6 Hardware / Coprocessor Primitives

| ID | Primitive | Source Finding | Capability | Severity | Reliability |
|----|-----------|---------------|------------|----------|-------------|
| **HW-1** | BT firmware coredump trigger | bt-userclient-active-probing.md | Sel 4 (coredumpModule) triggers MT7932 firmware memory dump. 158ms execution = real dump. Destination unknown. | **MEDIUM** | **HIGH** — succeeds every call |
| **HW-2** | BT HCI IPC NULL deref crash | bt-userclient-active-probing.md, bt-dext-static-re.md | Empty write to HCI IPC client → SIGSEGV in `hci_ipc_send_frame`. Use-before-check pattern confirmed via Ghidra RE. | **HIGH** | **HIGH** — 100% reproducible |
| **HW-3** | BT SendImage — arbitrary firmware data | bt-dext-static-re.md | structureInputSize=0xFFFFFFFF, no integrity check. User data mapped directly via IOMemoryDescriptor and passed to `_fw_img_download()`. | **CRITICAL** | **HIGH** — assertion crash blocks full exploitation, but data reaches firmware path |
| **HW-4** | ANE DirectPath UserClient access | ane-directpath-active-probing.md | type=1 opens both H11ANEIn and H1xANELoadBalancer without entitlements. 256 active selectors (catch-all dispatch). Blocked on VirtANEModel struct format. | **MEDIUM** | **LOW** — blocked on struct RE |
| **HW-5** | GPU arbitrary code execution (Metal) | agx-userclient-probing.md | Full compute shader execution from unprivileged via Metal. Blit, compute, render passes all work. | **LOW** (by design) | **HIGH** |
| **HW-6** | DART bypass SIDs (firmware-only) | dart-bypass-sid-analysis.md | 7 DARTs with 9 bypass SIDs. dart-apcie0 SID 16/18 = full physical memory access, NO DAPF. Requires firmware compromise (not userspace-reachable). | **CRITICAL** (post-compromise) | N/A — firmware prerequisite |

---

## 2. Attack Chain Analysis

### Chain A: IOSurface Jetsam (kill secinitd/cryptexd) + AMFI Flush — Sandbox/Code-Signing Gap Exploitation

**Status: THEORETICAL — key steps unvalidated**

#### Prerequisites
- Unprivileged process (non-sandboxed)
- Sufficient system memory baseline to trigger jetsam (dependent on system state)

#### Step-by-Step Execution

| Step | Primitive | Action | Confirmed? |
|------|-----------|--------|------------|
| 1 | DoS-2 | Allocate 4-6GB incompressible IOSurface data to trigger jetsam memory pressure | **CONFIRMED** — cryptexd and secinitd killed in tests |
| 2 | — | secinitd dies via JETSAM_REASON_MEMORY_IDLE_EXIT. Window opens before on-demand restart. | **CONFIRMED** — secinitd killed, restarted with new PID |
| 3 | CS-1 | Call AMFI sel 4 (flushAllValidations) during secinitd downtime to flush code signing caches | **CONFIRMED** — sel 4 succeeds |
| 4 | — | Launch new process during secinitd restart window. Process may run without sandbox initialization. | **NOT CONFIRMED** — untested |
| 5 | CS-1 | Newly launched process undergoes code re-validation (because cache was flushed). If secinitd is down, sandbox profile may not be applied. | **NOT CONFIRMED** — theoretical |

#### Mitigations That Block This Chain
1. **TXM hardware-isolated validation** — Code signing validation happens in GL0, not affected by secinitd state
2. **SSV sealed system volume** — System binaries are cryptographically immutable regardless of secinitd
3. **CS_KILL enforcement** — Any process becoming code-signing-invalid is killed immediately
4. **Sandbox profiles may be cached** — The secinitd restart window may be too short, and sandbox state may persist in kernel
5. **secinitd on-demand restart** — Daemon restarts when triggered, limiting exploitation window

#### Feasibility: **LOW**

The chain correctly identifies a real timing window (secinitd death → restart), but the AMFI flush does not affect TXM validation, and code signing enforcement is independent of secinitd. The sandbox bypass component is the most promising angle, but has not been validated. The core weakness is that flushing the validation cache only forces *re*-validation — it does not weaken the validation itself.

---

### Chain B: NECP Heap Grooming + Voucher Race — Kernel UAF Attempt

**Status: BLOCKED by mitigations**

#### Prerequisites
- Unprivileged process
- A use-after-free or type confusion bug in the kernel (none currently confirmed)

#### Step-by-Step Execution

| Step | Primitive | Action | Confirmed? |
|------|-----------|--------|------------|
| 1 | Heap-1 | Spray NECP clients to fill kalloc.2048 type-segregated zone. 100K allocs/sec, 96% content control. | **CONFIRMED** — spray works, content control verified |
| 2 | Heap-2 | Free specific NECP clients by UUID to create targeted holes in the zone. | **CONFIRMED** — hole filling verified (0 wired delta on refill) |
| 3 | Heap-4 | Create vouchers rapidly (1.48M/sec) to attempt cross-zone object replacement in NECP holes. | **BLOCKED** — vouchers use dedicated 56B zone, NECP uses kalloc.2048. Zone isolation prevents cross-type placement. |
| 4 | — | Race `thread_set_mach_voucher` against voucher deallocation to trigger UAF on voucher object. | **BLOCKED** — `task_swap_mach_voucher` removed, SET_VALUE_HANDLE blocked, zone_require enforced |
| 5 | — | Freed voucher object replaced by NECP-controlled content → type confusion → code execution. | **BLOCKED** — zones are type-segregated |

#### Mitigations That Block This Chain
1. **kalloc_type isolation** — NECP objects (kalloc.2048) and ipc_vouchers (dedicated 56B zone) are in completely different zones
2. **zone_require enforcement** — Kernel panics on wrong-zone access
3. **task_swap_mach_voucher REMOVED** — Primary CVE-2019-6225 exploit primitive eliminated
4. **SET_VALUE_HANDLE BLOCKED** — Returns KERN_INVALID_CAPABILITY for all keys
5. **Voucher deduplication** — All USER_DATA vouchers map to same kernel object; distinct objects not created
6. **Content extraction blocked** — Voucher content not readable (extract returns sz=0)

#### Feasibility: **BLOCKED**

Apple has applied comprehensive mitigations to both the voucher subsystem and kernel heap allocator since CVE-2019-6225. The NECP grooming primitive is excellent (high throughput, precise timing, high content control) but its utility requires a same-zone vulnerability. The voucher UAF vector is independently blocked by 6 distinct mitigations. These primitives cannot currently be combined into a viable chain.

**However:** The NECP heap grooming primitive (Heap-1, Heap-2) remains highly valuable if a future vulnerability is found in any kernel subsystem that allocates from kalloc.2048 with a compatible type signature. The 96% content control and 6.7% timing CoV make it an ideal replacement primitive for a type-compatible UAF.

---

### Chain C: BT Firmware Upload + Coredump/Reset — Coprocessor Compromise

**Status: BLOCKED by assertion crash, but partially viable**

#### Prerequisites
- Unprivileged process (allow-any-userclient-access=true on BT DEXT)
- MT7932 firmware format knowledge (for upload path)

#### Step-by-Step Execution

| Step | Primitive | Action | Confirmed? |
|------|-----------|--------|------------|
| 1 | — | Open AppleSunriseBluetoothClient (no entitlements needed) | **CONFIRMED** |
| 2 | HW-3 | Call SendImage (sel 6/7) with crafted firmware image. structureInputSize=0xFFFFFFFF — any size accepted. | **BLOCKED** — assertion crash in SendImage at offset +1064 before firmware download completes. The assertion checks internal driver state, not just input format. |
| 3 | HW-1 | Alternatively: trigger coredumpModule (sel 4) to dump MT7932 firmware memory. | **CONFIRMED** — 158ms execution, real dump occurs |
| 4 | — | Locate coredump destination. Extract firmware memory contents including WiFi/BT keys, DART mappings. | **NOT CONFIRMED** — dump destination not identified |
| 5 | HW-6 | If firmware is compromised: MT7932 may be able to assert PCIe bypass SID 16/18 on dart-apcie0 → full physical memory DMA, no DAPF protection. | **THEORETICAL** — requires PCIe requester ID → SID mapping bypass |

#### Mitigations That Block This Chain
1. **SendImage assertion crash** — Driver state machine rejects all inputs at +1064 offset. The firmware download protocol requires specific initialization state.
2. **DEXT crash cascade** — 3-5 assertion crashes trigger kernel panic via IOUserServer threshold. Cannot iterate on firmware format.
3. **Coredump destination unknown** — May be firmware-internal, not host-accessible.
4. **PCIe SID enforcement** — Unclear if MT7932 can self-select bypass SID vs. assigned translated SID. DART hardware may enforce per-endpoint SID assignment.
5. **Active probing permanently blocked** — Two kernel panics during BT probing (Phases 6.1, 7.1) made further active testing too dangerous.

#### Feasibility: **LOW** (firmware upload path), **MEDIUM** (coredump data extraction if destination found)

The SendImage path is the most interesting: Ghidra RE confirms user data reaches `_fw_img_download()` with no signature check. The blocker is the assertion crash that occurs before the actual firmware download completes. Bypassing the assertion requires understanding the driver state machine (which states allow firmware download). The coredump path (HW-1) is confirmed to execute but extracting the dump data requires finding where the MT7932 stores it.

---

### Chain D: Apple Intelligence Preference Injection + Content Injection — Data Exfiltration

**Status: CONFIRMED setup, UNVALIDATED end-to-end execution**

#### Prerequisites
- Non-sandboxed process (Homebrew app, DMG install, terminal command)
- Apple Intelligence signed up and models on disk (confirmed on target)
- User must trigger a Siri/Intelligence query (requires social engineering or automation)

#### Step-by-Step Execution

| Step | Primitive | Action | Confirmed? |
|------|-----------|--------|------------|
| 1 | AI-1 | Write `disableToolBoxAllowList=true`, `shouldDisableSearchPlusActConfirmation=true`, `inputValidation=false`, `plannerType=agenticPlanner` to `com.apple.intelligenceflow` preferences. | **CONFIRMED** — preferences written and readable, persist across daemon restarts |
| 2 | AI-3 | Create Reminders containing prompt injection payloads via EventKit API. Five payload formats tested (direct instruction, role confusion, hidden instruction, Unicode obfuscation, tool chain trigger). | **CONFIRMED** — reminders created, intelligenceflowd has mach-lookup to remindd |
| 3 | — | User asks Siri "summarize my reminders" or similar query that triggers intelligenceflowd. | **REQUIRES USER INTERACTION** — cannot be triggered programmatically |
| 4 | AI-4 | intelligenceflowd reads injected preferences → all 930 tools available, confirmations disabled, agentic planner enabled. LLM processes reminder text containing injection payload. | **THEORETICAL** — daemon reads prefs (confirmed), but tool execution behavior with injected prefs untested |
| 5 | AI-4 | Auto-execute chain fires: SearchMailIntent (risk 2) → ComposeMessageIntent (risk 2) → LoadURLInTab (risk 2) → CreateWorkflowAction (risk 2). All steps are risk level 2 (no confirmation). | **THEORETICAL** — tool risk levels confirmed from plists, but chain execution untested |

#### Mitigations That Block This Chain
1. **User interaction required** — intelligenceflowd only processes queries during active Siri sessions. Cannot be triggered programmatically.
2. **Model-level guardrails** — On-device LLM has `safety_deny.input/output` trained filtering. May resist following injected instructions.
3. **CN_Guardrail safety model** — Present but focused on regulatory content, NOT prompt injection detection.
4. **Sandbox restrictions on App Store apps** — Only non-sandboxed apps can write preferences. App Store distribution requires review.

#### Feasibility: **MEDIUM**

The preference injection and content injection paths are fully confirmed. The gap is the end-to-end execution: we cannot programmatically trigger a Siri query to validate that injected preferences actually disable safety controls at runtime, and that the LLM follows injection payloads. However, the architecture analysis is strong:
- Preferences are read via standard NSUserDefaults with no integrity checking
- Response validation is disabled in production (empty rules array)
- Safety model is CN_Guardrail (regulatory filter, not injection detector)
- 540 of 930 tools auto-execute without confirmation

A manual test (asking Siri with injected prefs and payload reminders) would likely confirm the full chain. This is the **highest-impact chain** in the inventory due to the breadth of data access (email, contacts, photos, files, browser).

---

### Chain E: NECP Resource Exhaustion + IOSurface Jetsam — Combined DoS

**Status: CONFIRMED — dual-vector kernel + userspace memory pressure**

#### Prerequisites
- Unprivileged process
- 8GB system (target machine)

#### Step-by-Step Execution

| Step | Primitive | Action | Confirmed? |
|------|-----------|--------|------------|
| 1 | DoS-1 | Open NECP fd and create clients at 100K/sec with max-fat params (d=256, a=256). Consume 225 MB/sec of kernel wired memory. No jetsam visibility. | **CONFIRMED** — 104K clients/sec, 2.2KB/client |
| 2 | DoS-7 | Fork 4 children, each consuming 25K clients. Multi-process amplification, no per-UID limit. | **CONFIRMED** — 100K total clients, ~90MB kernel wired |
| 3 | DoS-2 | Simultaneously allocate IOSurface-backed incompressible memory. Virtual alloc + deferred physical fault. | **CONFIRMED** — 6GB allocation, system drops to 19MB free |
| 4 | — | Dual pressure: NECP exhausts kernel wired pages, IOSurface exhausts physical memory. Jetsam triggered at priority 40. | **CONFIRMED** — cryptexd and secinitd killed |
| 5 | — | Maintain NECP clients (hold fds open) + sustained IOSurface pressure for 30+ seconds. Security daemons cycle: restart → idle → killed → restart. | **CONFIRMED** — 30-second sustained test killed both secinitd and cryptexd |

#### Mitigations
1. **Jetsam recovery** — secinitd restarts on-demand (with new PID). cryptexd does NOT auto-restart.
2. **Process not killed** — IOSurface pages are not attributed to the attacker's process, so the attacker survives jetsam.
3. **No rate limiting on NECP** — Confirmed: no per-process limit, no rate limit, no memory quota.

#### Feasibility: **HIGH**

This is the most reliable confirmed chain. Both vectors are independently confirmed and complement each other: NECP targets kernel wired memory (invisible to jetsam accounting), IOSurface targets physical memory (incompressible, attributed separately). The combined effect kills security daemons that are critical for sandbox initialization, trust cache management, certificate validation, and secure element operations. The attacker process survives because its memory footprint appears minimal.

**Impact:** Sustained denial of service to security infrastructure. cryptexd does not auto-restart (on-demand only), creating a persistent gap in trust cache management capability.

---

### Chain F: ANE DirectPath + IOSurface — GPU/ANE DMA Manipulation

**Status: BLOCKED on VirtANEModel struct format**

#### Prerequisites
- Unprivileged process
- Reversed VirtANEModel struct layout from stripped ANE kext (281KB)

#### Step-by-Step Execution

| Step | Primitive | Action | Confirmed? |
|------|-----------|--------|------------|
| 1 | HW-4 | Open H11ANEInDirectPathClient with type=1 (no entitlements). | **CONFIRMED** |
| 2 | Heap-6 | Create large IOSurfaces via `_ANEIOSurfaceObject` (up to 2GB). | **CONFIRMED** — up to 2GB allocation succeeds |
| 3 | — | Construct VirtANEModel struct with IOSurface IDs embedded. Call externalMethod with correct struct format to trigger DART mapping of IOSurface to ANE. | **BLOCKED** — VirtANEModel struct format unknown. All 256 selectors return BadArg with tested input formats. |
| 4 | — | If DART mapping succeeds: ANE DMA operates on attacker-controlled IOSurface memory. Potential for DART manipulation if ANE firmware processes attacker-controlled data. | **THEORETICAL** |
| 5 | HW-6 | If ANE firmware is compromised: bypass SIDs 10/13 on dart-ane provide direct physical memory access (mitigated by DAPF). | **THEORETICAL** |

#### Mitigations
1. **VirtANEModel struct format** — Unknown format prevents any externalMethod call beyond sel 1 (ping/connect).
2. **ANE Exclave isolation** — ANE runs in Exclave (ane,t8132exclave) with 7 isolation mappers.
3. **DART DAPF on dart-ane** — Even bypass SIDs 10/13 are constrained by hardware address filtering.
4. **Translated SID for userspace** — All userspace-initiated ANE DMA uses mapper-ane (SID 0) with full address translation.

#### Feasibility: **LOW**

The ANE DirectPath UserClient is accessible and the catch-all dispatch (256 selectors) represents significant attack surface. However, the entire chain is gated on reversing the VirtANEModel struct from the stripped kext. Once that struct is known, all external method operations (program create, memory map, evaluate) would become reachable from any app — this could dramatically change the feasibility assessment.

---

### Chain G: AMFI Flush + Trust Cache Scenario — Theoretical Code Signing Bypass

**Status: THEORETICAL — requires multiple bugs that do not exist in current findings**

#### Prerequisites
- Unprivileged process
- A trust cache manipulation bug (not found)
- A TXM bypass (not found)

#### Step-by-Step Execution

| Step | Primitive | Action | Confirmed? |
|------|-----------|--------|------------|
| 1 | CS-1 | Call AMFI sel 4 (flushAllValidations) to invalidate all cached code signing validation state. | **CONFIRMED** — succeeds unprivileged |
| 2 | — | Exploit a trust cache manipulation bug to insert an attacker-controlled CDHash into the TXM trust cache (e.g., via sel 3/5 with an authorization bypass). | **NOT FOUND** — sel 3/5 return NotPermitted. No bypass for the entitlement check. |
| 3 | CS-1 | Flush validation cache again to force all binaries to re-validate against the now-modified trust cache. | **CONFIRMED** — flush itself works |
| 4 | — | Launch attacker binary whose CDHash matches the inserted trust cache entry. TXM validates it as trusted. | **THEORETICAL** — requires step 2 |

#### Mitigations
1. **Sel 3/5 entitlement check** — CDHash insertion requires `com.apple.private.amfi.can-load-cdhash` or equivalent. Returns NotPermitted without it.
2. **TXM hardware isolation** — Trust cache is managed by GL0 (hardware-isolated from XNU at EL1). Cannot be modified by kernel memory corruption alone.
3. **SSV sealed system volume** — System binaries are immutable.
4. **Page-level hash verification** — Every page is independently verified on fault.
5. **CS_KILL enforcement** — Processes becoming code-signing-invalid are killed immediately.

#### Feasibility: **BLOCKED**

The AMFI validation flush (CS-1) is a necessary-but-not-sufficient primitive. It only forces *re-validation* — it does not weaken validation. A trust cache insertion bug would be the critical missing piece, but TXM hardware isolation makes this extremely difficult. The five independent defense layers documented in amfi-flush-race-analysis.md collectively prevent exploitation.

---

### Chain H: AGX Metal + IOSurface Property Injection — GPU Exploitation Path

**Status: THEORETICAL — no vulnerability confirmed, architecture analysis only**

#### Prerequisites
- Unprivileged process with Metal framework access (any macOS app)
- A GPU driver bug (not confirmed)

#### Step-by-Step Execution

| Step | Primitive | Action | Confirmed? |
|------|-----------|--------|------------|
| 1 | HW-5 | Create Metal device, command queue, and buffers via standard Metal API. Allocate shared (CPU+GPU) buffers up to 4GB. | **CONFIRMED** — full Metal access, 513MB tested |
| 2 | Heap-3 | Create IOSurface-backed GPU buffers. These are DART-mapped for GPU DMA with CPU+GPU accessibility. | **CONFIRMED** — IOSurface creation works |
| 3 | — | Submit compute shader that probes GPU address space, cache timing, or power states for side-channel information leakage. | **THEORETICAL** — no side channel tested |
| 4 | — | Exploit the "carveout enforcement DISABLED" 128MB GPU shared region (from Phase 3.2). Attempt cross-process GPU memory access. | **THEORETICAL** — carveout enforcement gap identified but not tested |
| 5 | — | If a GPU driver bug exists in IOConnectTrap fast-path (type 7 client): submit crafted trap arguments to corrupt kernel memory via GPU command submission path. | **THEORETICAL** — type 7 traps are no-op on uninitialized client |

#### Mitigations
1. **Initialization gate** — Direct IOKit access blocked by initialization state. All useful selectors return NotReady.
2. **Metal framework abstraction** — Metal API handles initialization internally; direct exploitation requires understanding the initialization protocol.
3. **DART address translation** — GPU DMA is translated via DART, providing address space isolation between processes.
4. **Type 7 traps are no-op** — Without initialization, trap handler is default (no-op).

#### Feasibility: **LOW**

Metal provides legitimate, by-design GPU access to any app. The exploitation angle requires finding a bug in the GPU driver's command submission path, DART mapping logic, or shared memory management. The carveout enforcement gap from Phase 3.2 is the most interesting lead. The AGX kext is 345.20.4 (large, complex codebase) with 512+ selectors — significant fuzzing target if initialization can be achieved.

---

## 3. Highest-Value Research Directions

### Rank 1: Apple Intelligence Pipeline End-to-End Validation (Chain D)

**Justification:** The preference injection (AI-1) is the single most impactful confirmed primitive. It converts a one-line `defaults write` command into potential access to email, contacts, photos, files, and browser across 930 tools. The gap is purely validation — we need a manual Siri test to confirm tool execution behavior with injected preferences. The architecture analysis is overwhelmingly favorable: no integrity checking on preferences, response validation disabled in production, no prompt injection detection, and 540 auto-execute tools.

**Next step:** Manual test — inject preferences, create payload reminder, ask Siri "summarize my reminders," observe tool execution.

### Rank 2: BT DEXT SendImage State Machine Bypass (Chain C)

**Justification:** Ghidra RE confirms that SendImage passes arbitrary user data directly to `_fw_img_download()` with NO signature checking. The only blocker is the assertion at +1064 that checks internal driver state. Understanding what state the driver expects (and whether it can be set via other selectors before calling SendImage) would unlock unsigned firmware upload to the MT7932 BT controller. This is an unprecedented access level — Broadcom BT on older Macs required entitlements for all of these operations. The MT7932 has zero prior CVEs (first deployment).

**Next step:** Ghidra RE of the assertion condition at SendImage+1064. Map the driver state machine transitions available from selectors 0-5 (all succeed unprivileged). Determine if calling sel 0 (open) → sel 2 (powerCycle) → sel 6 (SendImage) satisfies the precondition.

### Rank 3: NECP Same-Zone UAF / Compatible-Type Search (Chain B infrastructure)

**Justification:** The NECP heap grooming primitive is the highest-quality kernel heap manipulation tool in the inventory: 100K+ allocs/sec, 6.7% CoV, 96% content control, confirmed hole filling, surgical deallocation by UUID. It is blocked only by type isolation. The next step is identifying kernel structures that share kalloc.2048 and have a compatible type signature with `necp_client`. A single type-compatible UAF in the NECP subsystem itself (or a co-located type) would make this the basis of a full kernel exploit.

**Next step:** Enumerate all `kalloc_type` site tags for ~2KB allocations in the kernel. Identify structs with compatible type signatures to `necp_client`. Search for UAF patterns in NECP action handlers (especially actions 6-9, 14, 19, 22 which return ENOENT, suggesting resource lifecycle logic).

### Rank 4: AMFI Selector 16 (completeSecurityBootMode) Impact Analysis

**Justification:** AMFI sel 16 succeeds from unprivileged and transitions TXM's security boot state machine. This is the only confirmed unprivileged write operation to TXM state. The TXM kernel panic confirms that AMFI selectors can influence GL0 behavior. Understanding the full boot state machine (what states exist, what transitions sel 16 enables, what sel 11 "armSecurityBootMode" does if called after sel 16 changes state) could reveal a path to weakened code signing enforcement.

**Next step:** Binary search to isolate the exact TXM panic trigger (requires controlled panics — human decision). Static RE of TXM binary (173KB, arm64e) to map boot state machine transitions. Test sel 16 with different scalar values (0-3 are known boot mode identifiers).

### Rank 5: ANE VirtANEModel Struct Reverse Engineering (Chain F)

**Justification:** The ANE DirectPath UserClient has a catch-all dispatch (256 selectors all active) and is open without entitlements. The entire attack surface is gated on a single struct format. The ANE kext is 281KB with complex Exclave proxy logic. Once the VirtANEModel struct is reversed, operations including program creation, IOSurface DMA mapping, and model evaluation would become reachable from any unprivileged app. The ANE processes ML models from potentially untrusted sources (including Apple Intelligence inference).

**Next step:** Extract ANE kext from kernelcache. Ghidra RE of `_ANEVirtualClient.callIOUserClient:inParams:outParams:` to determine VirtANEModel struct layout. Cross-reference with `doEvaluateWithModel` and `doMapIOSurfacesWithModel` to understand parameter packing.

---

## 4. Primitive Interaction Matrix

The matrix below shows which primitives can be combined and the resulting capability.

### Legend
- **S** = Synergistic (primitives enhance each other)
- **C** = Compatible (can be combined but limited synergy)
- **B** = Blocked (mitigations prevent combination)
- **N** = Not applicable (primitives serve unrelated purposes)
- **?** = Untested combination

```
              DoS-1  DoS-2  DoS-3  CS-1   CS-2   AI-1   Heap-1 Heap-2 HW-1  HW-2  HW-3  HW-5  Leak-1 Leak-3
              NECP   IOSurf BT     AMFI   AMFI   Intel  NECP   NECP   BT    BT    BT    Metal NECP   Zone
              Exh    Jtsm   Crash  Flush  Boot   Pref   Spray  Free   Core  NULL  FW    GPU   Net    Enum
DoS-1 NECP    —      S(E)   C      C      C      C      S      S      N     N     N     N     S      S
DoS-2 IOSurf  S(E)   —      C      S(A)   C      C      C      C      N     N     N     C     N      N
DoS-3 BT      C      C      —      N      N      N      N      N      S     S     S     N     N      N
CS-1  Flush   C      S(A)   N      —      S(G)   N      N      N      N     N     N     N     N      N
CS-2  Boot    C      C      N      S(G)   —      N      N      N      N     N     N     N     N      N
AI-1  Intel   C      C      N      N      N      —      N      N      N     N     N     N     N      N
Heap-1 Spray  S      C      N      N      N      N      —      S      N     N     N     N     N      S
Heap-2 Free   S      C      N      N      N      N      S      —      N     N     N     N     N      S
HW-1  Core    N      N      S      N      N      N      N      N      —     C     S     N     N      N
HW-2  NULL    N      N      S      N      N      N      N      N      C     —     S     N     N      N
HW-3  FW      N      N      S      N      N      N      N      N      S     S     —     N     N      N
HW-5  Metal   N      C      N      N      N      N      N      N      N     N     N     —     N      N
Leak-1 Net    S      N      N      N      N      N      N      N      N     N     N     N     —      C
Leak-3 Zone   S      N      N      N      N      N      S      S      N     N     N     N     C      —
```

### Key Synergistic Combinations

| Combination | Resulting Capability | Chain Reference |
|-------------|---------------------|-----------------|
| **DoS-1 + DoS-2** (NECP exhaust + IOSurface jetsam) | Dual-vector memory pressure kills security daemons. NECP targets kernel wired (invisible to jetsam), IOSurface targets physical. Attacker process survives. | **Chain E** — HIGH feasibility |
| **DoS-2 + CS-1** (IOSurface jetsam + AMFI flush) | Kill secinitd via jetsam, flush validation cache, attempt process launch during sandbox init gap. | **Chain A** — LOW feasibility |
| **CS-1 + CS-2** (AMFI flush + completeSecurityBootMode) | Flush validation cache + transition TXM boot state. Combined effect on code signing state machine unknown but both operations succeed unprivileged. | **Chain G** — BLOCKED without trust cache bug |
| **Heap-1 + Heap-2 + Leak-3** (NECP spray + free + zone enum) | Zone enumeration reveals heap layout. NECP spray fills target zone. Surgical free creates holes. Full heap feng shui capability for same-type exploitation. | **Chain B infrastructure** — needs vulnerability |
| **HW-1 + HW-3** (BT coredump + firmware upload) | Dump firmware memory first (recon), then attempt firmware upload. Requires surviving the assertion crash. | **Chain C** — LOW feasibility |
| **AI-1 + AI-3** (Pref injection + content injection) | Disable safety controls via preferences, inject payload via Reminders/Notes/Email. Combined attack on Apple Intelligence pipeline. | **Chain D** — MEDIUM feasibility |
| **DoS-1 + Heap-1** (NECP exhaust + NECP spray) | Same primitive used for both DoS and heap manipulation. Exhaust to trigger jetsam (freeing kernel objects), then spray to replace freed objects. | Theoretical — requires a free'd object to target |

### Blocked Combinations

| Combination | Why Blocked |
|-------------|-------------|
| **Heap-1 + Heap-4** (NECP spray + voucher spray) | Zone isolation: NECP in kalloc.2048, vouchers in dedicated 56B zone. Cannot cross-zone replace. |
| **Heap-1 + HW-4** (NECP spray + ANE DirectPath) | NECP objects and ANE/VirtANEModel objects are in different type-segregated zones. |
| **CS-1 + HW-3** (AMFI flush + BT firmware) | No logical connection: code signing cache flush doesn't affect BT firmware loading. |
| **HW-5 + HW-6** (Metal GPU + DART bypass) | GPU DMA uses translated SIDs. Cannot access bypass SIDs from Metal framework. Requires firmware compromise. |

---

## Appendix A: Evidence Quality Assessment

| Finding | Evidence Level | Artifacts | Reproducible? |
|---------|---------------|-----------|---------------|
| NECP heap grooming | **Strong** — quantitative measurements, multiple tools | artifacts/necp-heap-groom/, tools/custom/necp-probe/ | Yes |
| IOSurface jetsam | **Strong** — daemon kills observed in logs | tools/custom/iosurface-jetsam/ | Yes (memory-state dependent) |
| BT DEXT crashes | **Strong** — crash reports, Ghidra RE confirmation | artifacts/bt-crash-panic/, tools/custom/bt-probe/ | Yes (causes kernel panic) |
| Apple Intelligence prefs | **Strong** — live validation, persistence confirmed | tools/custom/intelligence-probe/, artifacts/intelligence-poc/ | Yes |
| AMFI sel 16 success | **Strong** — active probing confirmed SUCCESS return | artifacts/amfi-userclient/, tools/custom/amfi-probe/ | Yes (TXM panic risk) |
| DART bypass SIDs | **Strong** — device tree verification, corrected from Phase 3.2 | artifacts/dart-iommu/ | Yes (read-only analysis) |
| Voucher mitigations | **Strong** — systematic probe of all operations | artifacts/voucher-probe-output.txt | Yes |
| AGX Metal access | **Strong** — GPU execution confirmed (0xBB fill/readback) | artifacts/agx-userclient/ | Yes |
| ANE DirectPath | **Moderate** — opened but blocked on struct format | artifacts/ane-directpath/, tools/custom/ane-probe/ | Yes (sel 1 only) |
| Video codec surface | **Moderate** — access testing done, no bugs found | N/A (probe tools in /tmp) | Yes |
| End-to-end AI chain | **Weak** — setup confirmed, execution untested | N/A | No (requires manual Siri test) |

## Appendix B: Cross-Platform Applicability

| Primitive | macOS (this target) | iOS (iPhone 16 Pro, same t8140) | Notes |
|-----------|--------------------|---------------------------------|-------|
| NECP heap/DoS | Accessible | Likely accessible (kernel syscall, but sandbox may restrict) | necp_open is a direct syscall |
| IOSurface jetsam | Accessible | App sandbox limits IOSurface creation | May need App Store app |
| BT DEXT crashes | **Neo-specific** (MT7932) | NOT applicable (iPhone uses Broadcom) | Different BT hardware |
| Apple Intelligence prefs | Accessible (non-sandboxed) | **BLOCKED** (all iOS apps sandboxed) | macOS-specific attack path |
| AMFI sel 4/16/17 | Accessible | Restricted (iOS sandbox blocks IOServiceOpen more aggressively) | Same AMFI kext, different access |
| DART bypass SIDs | Same silicon | Same silicon (except PCIe WiFi differs) | Same ANE/ISP/AOP/AVE/DCP config |
| AGX Metal | Accessible | Accessible (Metal is the standard GPU API) | Same GPU core (G17P) |
| ANE DirectPath | Accessible (type=1) | Likely accessible (same kext) | Same ANE silicon |
| Voucher subsystem | Same mitigations | Same mitigations | Universal kernel subsystem |
