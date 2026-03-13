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
- [~] Extract AppleCentauriBeta.dext arm64e binary from /System/Library/DriverExtensions/
- [~] Identify all exported symbols and classes
- [ ] Enumerate UserClient methods (ExternalMethod dispatch table)
- [ ] Decompile key functions: open, close, ExternalMethod, power management
- [ ] Document CentauriBeta attack surface — findings-air-m5/hw/centauri-bt-deep-dive.md

### 8.3.2 CentauriAlpha (WiFi 7) RE
- [ ] Extract AppleCentauriAlpha.dext arm64e binary
- [ ] Identify WiFi 7 (802.11be) specific handlers — MLO, TID-to-link mapping, EHT
- [ ] Enumerate IOCTL handlers (compare count vs Neo's 486 Sunrise IOCTLs)
- [ ] Test IOServiceOpen from unprivileged — verify gated by IOUserNetworkWLAN
- [ ] Map firmware loading path (compare vs Neo's connac3/SendImage)
- [ ] Document CentauriAlpha attack surface — findings-air-m5/hw/centauri-wifi-deep-dive.md

### 8.3.3 CentauriControl RE
- [ ] Extract AppleCentauriControl.dext — what coordinates WiFi+BT?
- [ ] AirshipCentauriHelperMemregionUserClient — memory region mapping, what does it expose?
- [ ] AirshipCentauriHelperBootUserClient — firmware boot control, who can access it?
- [ ] Map 32MB PCI BAR1 on Control function — what's mapped there?
- [ ] Document CentauriControl findings — findings-air-m5/hw/centauri-control-deep-dive.md

## Phase 8.4: Thunderbolt 4 Attack Surface ✅ COMPLETE
- [x] Enumerate TB4 IOKit service tree — 2x NHIType7, Type7 controllers, USB4 v2
- [x] Map TB4 DART configuration — bypass SIDs 253/255, 4MB granularity, relaxed-rw-protections
- [x] Assess PCIe tunneling — WiFi/BT on same PCIe fabric, XDomain active en1@80Gbps
- [x] Document TB4 attack surface — findings-air-m5/hw/thunderbolt-attack-surface.md
- [ ] Test DMA protection for hot-plugged TB devices (REQUIRES HARDWARE)

## Phase 8.5: MTE4 Analysis
- [ ] Confirm MTE4 mode (store-only, async) via sysctl/kernel config
- [ ] Determine which processes/DEXTs run with MTE enabled
- [ ] Test if BT/WiFi DEXTs use MTE (CentauriBeta, CentauriAlpha)
- [ ] Research known gaps in store-only MTE mode
- [ ] Document MTE4 findings — findings-air-m5/os/mte4-analysis.md

## Phase 8.6: ANE Comparison
- [ ] Confirm ANE UserClient requires entitlement on M5 (vs open on Neo)
- [ ] Enumerate H1xANELoadBalancerClient methods
- [ ] Compare ANE DART config (bypass SIDs, mappers) vs Neo
- [ ] Test if DirectPathClient exists but is hidden
- [ ] Document ANE comparison — findings-air-m5/os/ane-m5-comparison.md

## Phase 6.4: Apple Intelligence Tool Execution PoC (SHARED — either machine)
- [ ] Craft prompt injection payload in email/message content
- [ ] Test disableToolBoxAllowList preference bypass (defaults write)
- [ ] Test auto-execute tool chain (risk level 2 tools, SearchMailIntent→ForwardMessageIntent)
- [ ] Test screen capture injection during summarization
- [ ] Document findings — findings-air-m5/os/intelligence-tool-execution-poc.md
