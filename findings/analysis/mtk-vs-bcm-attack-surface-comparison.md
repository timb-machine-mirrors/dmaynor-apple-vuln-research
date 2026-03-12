# MediaTek MT7932 vs Broadcom BCM43xx — Attack Surface Comparison

**Date:** 2026-03-12
**Phase:** 5.1 MediaTek MT7932 WiFi/BT Deep Dive
**Target:** Mac17,5 (J700AP), Apple A18 Pro (t8140), macOS 26 Tahoe

---

## Executive Summary

The MacBook Neo's MediaTek MT7932 ("Sunrise") WiFi/BT stack presents a **significantly larger and less mature attack surface** than the Broadcom BCM43xx stack it replaces. Key differences:

1. **`allow-any-userclient-access` entitlement** — MTK WiFi + BT both have it; BCM WiFi does **not**
2. **`test-driver` entitlement** — MTK BT has it; BCM WiFi does **not**
3. **No `hardened-process` entitlement** — MTK WiFi/BT both lack it; BCM WiFi **has** it
4. **Custom memory allocator (TLSF)** in MTK BT — BCM uses system allocators
5. **JTAG detection + PE_i_can_has_debugger** in MTK BT — not present in BCM DEXT
6. **Arbitrary firmware upload** via MTK BT SendImage (selector 7) — no equivalent in BCM
7. **Raw HCI/ACL/SCO/ISO channel read/write** via MTK BT IPC — no equivalent in BCM

The MT7932 is the **first MediaTek WiFi/BT chip in any Mac**, meaning Apple's integration is new code with less security review history than the decade-old Broadcom partnership. This is compounded by the chip being first-generation on PCIe (previous Mac BT used USB-attached Broadcom).

---

## 1. Architecture Comparison

| Aspect | Broadcom (BCM4387/4388) | MediaTek (MT7932) |
|--------|------------------------|-------------------|
| **Chip family** | BCM43xx (15+ years in Apple devices) | MT7932 "Sunrise/IZUBA" (**first** in any Mac) |
| **WiFi standard** | WiFi 6E (BCM4388) | WiFi 6E |
| **BT version** | BT 5.3 | BT 5.2+ with ISO/LE Audio |
| **Bus attachment** | PCIe (WiFi) + USB (BT on older) | **PCIe for both WiFi AND BT** (novel for Mac BT) |
| **Driver model** | DriverKit DEXT (macOS 14+) + kext fallback | DriverKit DEXT only (no kext fallback) |
| **WiFi binary size** | 10.3 MB (BCM DEXT) | 11.2 MB (MTK DEXT) |
| **WiFi symbols** | 28,779 | 10,314 |
| **BT driver** | Separate stack (AppleBroadcomBluetooth kext) | Separate DEXT (AppleSunriseBluetooth) |
| **Shared DART** | Separate DARTs per function | **Single shared DART** for WiFi+BT (DART ID 14) |
| **IOMMU bypass SIDs** | Unknown (not on this system) | **Yes** — PCIe bypass SID 16/18 with 2GB granularity |

### Key Architectural Difference: PCIe BT
Broadcom Macs historically attached BT over **USB**, isolating it from the PCIe DMA attack surface. The MT7932 puts **both WiFi and BT on PCIe**, sharing a DART. A BT firmware compromise gives the attacker:
- Shared PCIe BAR access with WiFi
- Shared DART mappings
- PCIe FLR capability over both functions
- Potential lateral movement WiFi ↔ BT via shared memory/coexistence interface

---

## 2. Entitlement Comparison (Critical)

| Entitlement | BCM WiFi DEXT | MTK WiFi DEXT | MTK BT DEXT |
|-------------|:---:|:---:|:---:|
| `driverkit.allow-any-userclient-access` | **NO** | **YES** | **YES** |
| `driverkit.test-driver` | **NO** | **NO** | **YES** |
| `hardened-process` | **YES** | **NO** | **NO** |
| `app-sandbox` | **YES** | **NO** | **NO** |
| `iokit.nvram-write-access` | YES | NO | NO |
| `iokit.system-nvram-allow` | YES | NO | NO |
| `bluetooth.driverkit` | N/A | N/A | YES |
| `wifi.driverkit` | YES | YES | N/A |
| `files.absolute-path.read-write /cores/` | NO | **YES** | **YES** |

### Analysis
- **`allow-any-userclient-access`**: The BCM DEXT does **not** have this — meaning access to BCM UserClients requires specific entitlements. The MTK DEXTs do, meaning **any process can open UserClients** to both WiFi and BT.
- **`test-driver`**: Only the MTK BT DEXT has this. This entitlement is typically for development/QA builds and may bypass DriverKit runtime validation checks.
- **`hardened-process` + `app-sandbox`**: The BCM DEXT runs as a hardened, sandboxed process. The MTK DEXTs have **neither** — they run with standard process protections only.
- **`/cores/ write access`**: Both MTK DEXTs can write coredumps to `/cores/`. The BCM DEXT cannot (it uses a different coredump mechanism).

**Verdict:** The MTK stack has 3 critical entitlement escalations vs BCM: unrestricted UserClient access, test-driver status, and no process hardening. This is the single biggest security regression.

---

## 3. IOCTL / ExternalMethod Attack Surface

| Metric | BCM WiFi | MTK WiFi | MTK BT |
|--------|----------|----------|--------|
| **Apple80211 IOCTL handlers** | ~2,186 get/set symbols | **486** documented handlers | N/A |
| **Interface classes** | Infra, NAN, AWDL, Proximity, APSTA, LowLatency | Infra, NAN, AWDL, SoftAP, LowLatency | N/A |
| **ExternalMethod selectors** | Via IO80211 framework | Via IO80211 framework | **9 + 2** (direct dispatch) |
| **Entitlement gate** | YES (no allow-any) | **NO** (allow-any) | **NO** (allow-any) |
| **Raw channel read/write** | NO | NO | **YES** (HCI/ACL/SCO/ISO) |
| **Firmware upload method** | NO (controlled by kext) | NO | **YES** (SendImage, 0xFFFFFFFF size) |
| **Coredump trigger** | NO (from userspace) | NO | **YES** (selector 4) |
| **PCIe FLR trigger** | NO (from userspace) | NO | **YES** (selector 5) |

### Analysis
The BCM WiFi DEXT actually has **more** IOCTL-style symbols (28,779 total, ~2,186 get/set), but they are **gated behind entitlement checks** because the DEXT lacks `allow-any-userclient-access`. The MTK stack's 486 WiFi IOCTLs + 11 BT ExternalMethods are all **reachable from any process**.

The MTK BT stack uniquely exposes:
- **Raw HCI read/write** — inject arbitrary HCI commands, read events
- **Firmware image upload** — arbitrary data to firmware loading pipeline
- **Coredump trigger** — dump MCU state including HCI snoop data
- **PCIe FLR** — denial of service + firmware reload race

None of these are exposed by the BCM DEXT.

---

## 4. Debug/Manufacturing Code in Production

| Feature | BCM WiFi DEXT | MTK WiFi DEXT | MTK BT DEXT |
|---------|:---:|:---:|:---:|
| Debug/test symbols | 793 | 305 | 76 |
| `PE_i_can_has_debugger` | NO | NO | **YES** |
| `JTAGDetectEnable` | NO | NO | **YES** (exported) |
| Manufacturing ATE functions | NO | **YES** (`MT_ATEStart`) | NO |
| Monitor mode | Unknown | **YES** (`monitorModeSetEnabled`) | N/A |
| Custom MD5/SHA1 | NO | **YES** | NO |
| Custom memory allocator | NO | NO | **YES** (TLSF) |
| MFG/DEV firmware in bundle | NO | **YES** | **YES** |
| Debug command interface | Unknown | **YES** (`apple80211 -dbg=`) | **YES** (Debug SOP) |
| HCI snoop logging | N/A | N/A | **YES** |
| Boot-arg configuration | Unknown | **YES** | **YES** |

The MTK stack ships significantly more debug and manufacturing code in the production binary than is typical for Apple's mature Broadcom integration.

---

## 5. Historical CVE Comparison

### Broadcom BCM43xx — Extensive CVE History

| Year | Key CVEs | Severity | Impact |
|------|----------|----------|--------|
| **2017** | CVE-2017-9417 ("Broadpwn") | CRITICAL | Zero-click WiFi RCE, firmware→kernel escalation |
| **2017** | CVE-2017-11120/11121 (Project Zero "Over The Air") | CRITICAL | WiFi firmware RCE via malformed frames, full exploit chain to kernel |
| **2019** | CVE-2019-8564, CVE-2019-9500/9501/9502/9503 | HIGH | brcmfmac driver heap overflow, signal handler UAF, kernel RCE |
| **2020** | CVE-2020-10367/10368/10369 ("Spectra") | HIGH | WiFi↔BT coexistence shared RAM exploit, cross-chip lateral movement |
| **2020** | KrØØk (CVE-2019-15126) | HIGH | WiFi traffic decryption via zeroed encryption key after disassociation |
| **2025** | Multiple | HIGH | Unauthenticated DoS via malformed frames |

**Total documented BCM WiFi/BT CVEs affecting Apple: ~30+ over 8 years**

Key research groups: Google Project Zero (Gal Beniamini), Exodus Intelligence (Nitay Artenstein), Quarkslab, University of Darmstadt (Spectra/Coexistence attacks)

### MediaTek WiFi/BT — Growing CVE History

| Year | Key CVEs | Severity | Impact |
|------|----------|----------|--------|
| **2024** | CVE-2024-20017 | CRITICAL (9.8) | Zero-click WiFi RCE via wappd buffer overflow (MT7622/MT7915) |
| **2024** | CVE-2024-27049 | HIGH | Linux mt76 driver UAF during device removal (mt7925e) |
| **2024** | CVE-2024-47715 | MEDIUM | mt76 kernel oops on mt7986 |
| **2024** | CVE-2024-20039/20040 + monthly bulletins | MEDIUM-HIGH | Multiple WiFi/BT issues in monthly security bulletins |
| **2025** | CVE-2025-20672 | HIGH | Heap overflow in BT driver (MT7902/MT7921/MT7922/MT7925/MT7927), local privilege escalation |

**Total documented MTK WiFi/BT CVEs: ~15-20 in monthly bulletins since April 2023**

### Comparative Analysis

| Factor | Broadcom | MediaTek |
|--------|----------|----------|
| **CVE volume** | ~30+ Apple-relevant | ~15-20 total (not Apple-specific) |
| **Zero-click RCE** | YES (Broadpwn, Over The Air) | YES (CVE-2024-20017) |
| **Firmware-level exploits** | Extensively researched | Minimally researched |
| **Kernel escalation chains** | Published (P0, Spectra) | None published |
| **Research community** | Very active (P0, academia, industry) | Growing, but much less attention |
| **Apple-specific research** | Extensive | **None** (MT7932 is brand new) |
| **Cross-chip attacks** | Demonstrated (Spectra: WiFi↔BT) | **Not yet researched** (shared DART is new) |
| **Time in Apple products** | 15+ years | **< 1 year** (MacBook Neo launch) |

**Critical insight**: Broadcom has more CVEs because it's been **extensively researched**. MediaTek has fewer CVEs not because it's more secure, but because **nobody has looked**. The MT7932 in Apple context has had **zero** public security research. Given that:
- CVE-2024-20017 showed MediaTek WiFi is vulnerable to zero-click RCE
- CVE-2025-20672 showed MediaTek BT drivers have heap overflows
- The MT7932 shares code lineage (connac3 protocol) with these vulnerable chips
- Apple's MTK integration is first-generation with weaker entitlement controls

The MT7932 likely has a **comparable or larger** actual vulnerability count, just undiscovered.

---

## 6. Attack Surface Scoring

### Scoring Methodology
Each factor scored 1-5 (5 = highest risk). Combined score indicates relative attack surface.

| Factor | BCM (M-series Macs) | MTK (MacBook Neo) | Notes |
|--------|:---:|:---:|-------|
| **UserClient access control** | 2 | **5** | allow-any-userclient-access is a game-changer |
| **Process hardening** | 2 | **4** | No hardened-process, no app-sandbox |
| **Debug code in production** | 2 | **5** | JTAG, PE_i_can_has_debugger, ATE, MFG FW |
| **Firmware upload surface** | 1 | **5** | SendImage accepts arbitrary data |
| **Raw protocol channel access** | 1 | **5** | HCI/ACL/SCO/ISO read/write |
| **Shared DART / DMA isolation** | 3 | **4** | Shared WiFi+BT DART, bypass SIDs |
| **Custom memory management** | 2 | **4** | TLSF allocator in BT |
| **Research maturity** | 1 | **5** | Zero published research on MT7932 |
| **Coredump/info disclosure** | 2 | **4** | Triggerable coredump with HCI snoop |
| **Cross-chip attack surface** | 3 | **4** | PCIe-attached BT shares DART with WiFi |
| **TOTAL** | **19/50** | **45/50** | **2.4x higher risk** |

---

## 7. Key Takeaways

### Why MTK is a Higher-Priority Target Than BCM

1. **Access control regression**: BCM's lack of `allow-any-userclient-access` means its IOCTL surface is gated. MTK's entire 486 WiFi IOCTL + 11 BT ExternalMethod surface is open to any process. This is the fundamental difference.

2. **First-generation integration risk**: Apple has worked with Broadcom for 15+ years. The MTK integration is brand new. New integrations historically have more security issues (incomplete entitlement lockdown, debug code shipping, overly permissive access).

3. **Unexplored attack surface**: The research community has spent years on Broadcom, producing Broadpwn, Over The Air, Spectra, and KrØØk. Zero public research exists on MT7932. Every hour of research has higher expected yield.

4. **Novel architecture**: PCIe-attached BT sharing a DART with WiFi is new for Mac. The Spectra research showed WiFi↔BT coexistence attacks are real on Broadcom — the MT7932's tighter coupling (shared DART) may make this easier, not harder.

5. **Firmware upload primitive**: `SendImage` accepting 0xFFFFFFFF bytes with `allow-any-userclient-access` is an extraordinarily powerful primitive. If firmware validation is bypassable, any app can replace BT firmware.

### Broadcom Lessons That Apply to MTK

| BCM Vulnerability Pattern | MTK Applicability | Risk |
|--------------------------|-------------------|------|
| Frame parsing heap overflow (Broadpwn) | 486 IOCTL handlers parse complex structs | **HIGH** |
| Firmware event frame injection (P0 Over The Air) | NAN vendor attributes, action frame TX | **HIGH** |
| WiFi↔BT coexistence memory sharing (Spectra) | Shared DART, PCIe BARs adjacent | **HIGH** |
| Zeroed key after disassociation (KrØØk) | New firmware, likely different key mgmt | **MEDIUM** |
| Host driver event frame parsing (P0 Pt.2) | IO80211 framework dispatches to MTK handlers | **HIGH** |
| Firmware memory corruption → backdoor (Broadpwn) | TLSF allocator, DMA firmware loading | **HIGH** |

### Recommended Research Priorities

| Priority | Target | Rationale |
|----------|--------|-----------|
| **P0** | BT SendImage firmware validation | Arbitrary data accepted, potential FW replacement |
| **P0** | BT IPC HCI command injection | Raw HCI write to controller |
| **P0** | WiFi NAN IOCTL fuzzing | 112 handlers, complex protocol, vendor attributes |
| **P1** | BT coredump info disclosure | Trigger coredump, check /cores/ readability |
| **P1** | WiFi InfraInterface IOCTL fuzzing | 210 handlers, cipher key access, action frame TX |
| **P1** | WiFi↔BT shared DART exploitation | Shared memory region, coexistence interface |
| **P2** | WiFi debug command interface | GPIO control, monitor mode, TX power |
| **P2** | BT TLSF allocator fuzzing | Custom allocator = custom bugs |
| **P3** | BT FLR + firmware reload race | DoS → firmware race condition |

---

## 8. Summary Table

| Dimension | BCM (Mature) | MTK (New) | Winner (Security) |
|-----------|:---:|:---:|:---:|
| Access control | Entitlement-gated | Open to all | **BCM** |
| Process isolation | Hardened + sandboxed | Neither | **BCM** |
| Debug code | Minimal | Extensive | **BCM** |
| Firmware upload | Not exposed | Arbitrary upload | **BCM** |
| Protocol channel access | Framework-mediated | Raw read/write | **BCM** |
| Research coverage | Extensive (8+ years) | Zero | **BCM** (more known bugs, but more vetted) |
| DMA isolation | Separate DARTs | Shared DART + bypass SIDs | **BCM** |
| Memory safety | System allocators | Custom TLSF | **BCM** |
| **Overall** | **Mature, hardened** | **New, permissive, under-researched** | **BCM by wide margin** |

The MacBook Neo's MediaTek MT7932 WiFi/BT stack is the most promising local attack surface on the system. Its combination of `allow-any-userclient-access`, first-generation integration, debug code in production, and zero prior security research makes it the highest-priority target for vulnerability discovery.

---

## References

- Google Project Zero, "Over The Air: Exploiting Broadcom's Wi-Fi Stack" (2017)
- Nitay Artenstein, "Broadpwn: Remotely Compromising Android and iOS" (Black Hat 2017)
- Jiska Classen et al., "Spectra: Attacks on Wireless Coexistence" (2021)
- SonicWall, "CVE-2024-20017: Zero-Click Vulnerability in MediaTek Wi-Fi Chipsets" (2024)
- MediaTek Product Security Bulletins (2023-2025)
- Apple DriverKit Security Documentation
