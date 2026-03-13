# Cross-Platform Diff: MacBook Neo (A18 Pro) vs MacBook Air (M5)

**Date:** 2026-03-12
**Neo:** Apple A18 Pro (T8140), 8GB, macOS 26.0 (25D2140)
**Air:** Apple M5 (T8142), 24GB, macOS 26.3.1 (25D2128)

---

## Executive Summary

The M5 Air represents a **significant security improvement** over the A18 Pro Neo in wireless
and hardware isolation, while maintaining an identical OS-level attack surface. The Neo's BT
bugs are **MediaTek-specific** and do not affect the M5. However, the M5 introduces new,
unstudied attack surfaces (Apple Centauri wireless, WiFi 7, Thunderbolt 4).

---

## Hardware Comparison

| Property | Neo (A18 Pro) | Air (M5) | Delta |
|----------|--------------|----------|-------|
| Chip ID | T8140 | T8142 | Different silicon |
| Cores | 2P + 4E (6) | 4P + 6E (10) | +4 cores |
| RAM | 8 GB | 24 GB | +16 GB |
| GPU | G16G (AGXMetalG17P) | G17G | New generation |
| MTE | NOT present | **MTE4 present** | Major improvement |
| FPAC | Yes | Yes | Same |
| SME | SME2 | SME2p1 | Newer |
| CTRRv | v3 | **v3** | Same |
| SPTM/TXM | Yes | Yes | Same |
| Thunderbolt | **None** | **TB4 (40 Gb/s)** | New attack surface |
| DARTs | 21 | **29** | +8 |
| arm-io nodes | ~130 | **181** | +51 |
| RTBuddy endpoints | 51 | **69** | +18 |
| Exclave services | 3 mailboxes | **11 services** | Major expansion |
| MMIO regions | 426 (2.3 GB) | 306 | Fewer (simpler peripheral set) |

## Wireless Stack — THE Critical Difference

| Property | Neo (A18 Pro) | Air (M5) |
|----------|--------------|----------|
| WiFi chip | **MediaTek MT7932** (Sunrise) | **Apple Proxima** (Centauri) |
| WiFi standard | WiFi 6E | **WiFi 7 (802.11be)** |
| WiFi DEXT | AppleSunriseWLAN | AppleCentauriAlpha |
| WiFi allow-any-userclient | **YES** | NO |
| WiFi kernel gating | IOUserNetworkWLAN (proper) | IOUserNetworkWLAN (proper) |
| BT chip | **MediaTek MT7932** | **Apple N1** (CentauriBeta) |
| BT DEXT | **AppleSunriseBluetooth** | **AppleCentauriBeta** |
| BT allow-any-userclient | **YES** (CRITICAL) | **NO** |
| BT test-driver | **YES** (CRITICAL) | **NO** |
| BT app-sandbox | **NO** | **YES** |
| BT JTAG/debug code | YES (jtag_detect_enable) | **NO** (clean binary) |
| BT custom allocator | YES (TLSF) | NO |
| BT binary size | ~200KB + MediaTek btmtk | 132KB (Apple-written) |
| BT bugs found | **3 (NULL deref, assert, unprotected ops)** | **0 (different driver)** |

### Impact on Neo BT Bugs
- **Bug 1 (NULL deref in hci_ipc_send_frame):** Neo-only — Sunrise-specific code
- **Bug 2 (SendImage assertion):** Neo-only — Sunrise-specific selector
- **Bug 3 (unprivileged powerCycle/coredump/FLR):** Neo-only — requires allow-any-userclient-access
- **Affected devices:** Only those with MediaTek MT7932 (MacBook Neo / A18 Pro Macs)

## OS-Level Attack Surface (Largely Identical)

| Metric | Neo | Air | Delta |
|--------|-----|-----|-------|
| Loaded kexts | 249 | 256 | +7 |
| On-disk kexts | 748 | **898** | +150 |
| DEXTs | 16 | **22** | +6 |
| IOService nodes | 1,685 | **2,214** | +529 |
| IOKit classes | 381 | **445** | +64 |
| UserClient types | 48 | **56** | +8 |
| Mach services | 2,007 | ~2,000 | Same |
| LaunchDaemons | 422 | 425 | +3 |
| LaunchAgents | 460 | 460 | Same |
| XPC services | 380 | **437** | +57 |
| Sandbox profiles | 501 | 501 | Same |
| Frameworks | 2,454 | 2,454 | Identical |
| Entitlement keys | 2,377 | 2,009 | -368 (sampling) |
| Intelligence services | 29+ | 21+ | Same (some conditional) |
| BSD syscalls | 459 | 462 | +3 |
| Network interfaces | 15 | **22** | +7 |

## Unprivileged IOKit UserClient Access

| Service | Neo | Air |
|---------|-----|-----|
| AppleKeyStore | OPEN | OPEN |
| IOSurfaceRoot | OPEN | OPEN |
| AppleAPFSContainer | OPEN | OPEN |
| AppleSMC | OPEN | OPEN |
| IOAESAccelerator | OPEN | OPEN |
| IOReportHub | OPEN | OPEN |
| AppleAuthCP | OPEN | OPEN |
| AppleFDEKeyStore | OPEN | OPEN |
| AppleMobileApNonce | OPEN | OPEN |
| AppleSunriseBluetooth | **OPEN** | **NOT FOUND** |

## Apple Intelligence (Identical Attack Surface)

Both platforms share the same Intelligence stack:
- intelligenceflowd with kTCCServiceAll read access
- siriactionsd with kTCCServiceAll prompting capability (NEW finding on Air)
- generativeexperiencesd with OpenAI keychain credentials
- Tool auto-execution architecture present on both
- Prompt injection vectors identical (screen capture, email, contacts)
- disableToolBoxAllowList preference bypass (confirmed on Neo, needs dyld cache extraction on Air)

**New Air finding:** siriinferenced uses `temporary-sandbox` (runtime-widening capability)

## ANE (More Locked Down on M5)

| Property | Neo | Air |
|----------|-----|-----|
| DirectPathClient | ANY APP (no entitlement) | **Not found in ioreg** |
| UserClient | DirectPathClient | H1xANELoadBalancerClient |
| Entitlement required | NO (DirectPath) | **YES** (ane.iokit-user-access) |
| DART bypass SIDs | 10, 13 | 10, 13 (same) |
| Frameworks | 14 | **16** (+2: ParavirtualizedANE, RemoteCoreML) |
| Exclave isolation | Yes | Yes |
| mlmodelc files | — | 319 (fuzzing seeds) |

## Exclave Framework (Expanded on M5)

| Property | Neo | Air |
|----------|-----|-----|
| Boot stage | 100 | 100 |
| Loaded kexts | 3-8 | 3 |
| Conclave-host daemons | 9 | 9 (identical) |
| ExclaveOS shared cache | ~100 MB | 96 MB |
| ExclaveOS frameworks | 82+ | 45 |
| alwaysonexclavesd | Unsandboxed root | Unsandboxed root (same) |
| Exclave DART mappers | — | 6 (4 for ISP alone) |
| DebugExfiltration.framework | — | **In production ExclaveOS** |

## New M5-Specific Attack Surfaces

1. **Thunderbolt 4** — PCIe tunneling, XDomain networking, 40 Gb/s DMA. Neo had none.
2. **Apple Centauri WiFi/BT** — First in-house wireless silicon. Zero prior research.
   - WiFi 7 (802.11be) frame parsing — entirely new protocol
   - AppleCentauriManager.kext (23KB, kernel-resident)
   - AirshipCentauriHelperMemregionUserClient (memory region mapping)
   - AirshipCentauriHelperBootUserClient (firmware boot control)
   - 32MB PCI BAR1 on Control function
3. **MTE4** — Hardware memory tagging. Conservative mode (store-only, async disabled).
4. **Third display pipeline** (dcpext1) — additional DCP attack surface
5. **HelloDrivers exclave** — Biometric processing in hardware isolation
6. **Possible UWB** via AOP rose channel (not confirmed)

## Neo-Only Attack Surfaces

1. **MediaTek MT7932 BT** — 3 bugs, unprivileged crash→kernel panic, firmware upload
2. **MediaTek MT7932 WiFi debug** — JTAG, ATE, MFG code in production binary
3. **TLSF custom allocator** in BT DEXT — heap corruption target
4. **allow-any-userclient-access on BT** — IOUserService with no client gating

## Priority Research Targets by Platform

### Neo (continue)
1. Phase 7: BT vulnerability deep analysis (SendImage firmware path, HCI injection)
2. Phase 6.3: ANE DirectPathClient (still open on Neo)
3. Phase 6.4: Intelligence prompt injection PoC

### Air (new)
1. Apple Centauri wireless stack (WiFi 7 + BT N1) — brand new, zero prior research
2. Thunderbolt 4 DMA attack surface
3. CentauriBeta UserClient analysis (is it actually gated?)
4. MTE4 bypass research (store-only mode may have gaps)
