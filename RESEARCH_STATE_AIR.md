# Research State — MacBook Air M5 (T8142)

## Status: IN_PROGRESS
## Current Phase: 8 — Air-Specific Deep Dives
## Last Updated: 2026-03-12

---

## Phase 4.2: Air M5 Enumeration ✅ COMPLETE
- [x] Hardware fingerprinting (chip ID, device tree, firmware, boot chain)
- [x] OS enumeration (kexts, IOKit, services, entitlements, frameworks, security, daemons)
- [x] Attack surface mapping (external interfaces, internal boundaries, kernel)
- [x] Cross-platform diff with Neo — findings-air-m5/analysis/cross-platform-diff.md
- [x] BT architecture correction — findings-air-m5/hw/bt-m5-critical-correction.md

## Phase 8.3: Apple Centauri Deep Dive
### 8.3.1 CentauriBeta (Bluetooth N1) RE
- [x] Test IOServiceOpen from unprivileged process — ALL 24 IOUserService instances BLOCKED (centauri-bt-probe.md)
- [x] Compare entitlements and access model vs AppleSunriseBluetooth (Neo) — no allow-any-userclient, has app-sandbox
- [x] Extract AppleCentauriBeta.dext — 132KB stub + DriverKit shared cache frameworks
- [x] Identify all exported symbols and classes — CentauriSubsystem hierarchy, 6 UserClient classes
- [x] Enumerate UserClient methods — 10 dispatch methods on InterfaceUserClient, sendImage/readRegister/writeRegister on BootUserClient
- [x] Security comparison: no allow-any-userclient, no test-driver, has app-sandbox
- [x] Found: WriteMem32/ReadMem32 on Control, TriggerPanic exported, CentauriDebugTransportTest in prod
- [x] Document CentauriBeta attack surface — findings-air-m5/hw/centauri-bt-deep-dive.md
- [~] CentauriAlpha (WiFi) and CentauriControl deep dives (agent running)

### 8.3.2 CentauriAlpha (WiFi 7) RE
- [x] Extract AppleCentauriAlpha.dext arm64e binary
- [~] Identify WiFi 7 (802.11be) specific handlers — MLO, TID-to-link mapping, EHT
- [~] Enumerate IOCTL handlers (compare count vs Neo's 486 Sunrise IOCTLs)
- [~] Test IOServiceOpen from unprivileged — verify gated by IOUserNetworkWLAN
- [~] Map firmware loading path (compare vs Neo's connac3/SendImage)
- [ ] Document CentauriAlpha attack surface — findings-air-m5/hw/centauri-wifi-deep-dive.md

### 8.3.3 CentauriControl RE
- [~] Extract AppleCentauriControl.dext — what coordinates WiFi+BT?
- [~] AirshipCentauriHelperMemregionUserClient — memory region mapping, what does it expose?
- [~] AirshipCentauriHelperBootUserClient — firmware boot control, who can access it?
- [~] Map 32MB PCI BAR1 on Control function — what's mapped there?
- [ ] Document CentauriControl findings — findings-air-m5/hw/centauri-control-deep-dive.md

## Phase 8.4: Thunderbolt 4 Attack Surface ✅ COMPLETE
- [x] Enumerate TB4 IOKit service tree — 2x NHIType7, Type7 controllers, USB4 v2
- [x] Map TB4 DART configuration — bypass SIDs 253/255, 4MB granularity, relaxed-rw-protections
- [x] Assess PCIe tunneling — WiFi/BT on same PCIe fabric, XDomain active en1@80Gbps
- [x] Document TB4 attack surface — findings-air-m5/hw/thunderbolt-attack-surface.md
- [ ] Test DMA protection for hot-plugged TB devices (REQUIRES HARDWARE)

## Phase 8.5: MTE4 Analysis ✅ COMPLETE
- [x] Confirm MTE4 mode — store-only, async disabled, FEAT_MTE4 + FEAT_MTE2
- [x] Tags NOT in pointers (FEAT_MTE_NO_ADDRESS_TAGS) — separate tag storage pages
- [x] Kernel-only: ~2.2GB tagged memory (8.9% of RAM), userspace gets no MTE
- [x] UAF write/read both succeed in userspace — no enforcement
- [x] Store-only means read-based exploits bypass MTE entirely
- [x] Document findings — findings-air-m5/os/mte4-analysis.md

## Phase 8.6: ANE Comparison
- [ ] Confirm ANE UserClient requires entitlement on M5 (vs open on Neo)
- [ ] Enumerate H1xANELoadBalancerClient methods
- [ ] Compare ANE DART config (bypass SIDs, mappers) vs Neo
- [ ] Test if DirectPathClient exists but is hidden
- [ ] Document ANE comparison — findings-air-m5/os/ane-m5-comparison.md

## Phase 6.4: Apple Intelligence Tool Execution PoC (SHARED — either machine) 🔄
- [x] Test disableToolBoxAllowList preference bypass — WRITABLE from unprivileged
- [x] Validate siriactionsd kTCCServiceAll prompting + silent ScreenCapture/Contacts
- [x] Validate intelligenceflowd TCC manager read-all
- [x] Validate generativeexperiencesd OpenAI keychain credentials
- [x] Document findings — findings-air-m5/os/intelligence-tool-execution-poc.md
- [ ] Craft prompt injection payload in email/message content (MANUAL)
- [ ] Test auto-execute tool chain with active Siri session
- [ ] Test screen capture injection during summarization
