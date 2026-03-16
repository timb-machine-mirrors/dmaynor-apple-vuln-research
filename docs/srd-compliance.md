# Apple SRD Program Compliance Tracking

**Date:** 2026-03-16  
**Reference:** https://security.apple.com/research-device/  
**Scope:** MacBook Neo (A18 Pro / t8140) — authorized research device used as iPhone 16 Pro proxy

---

## SRD Program Requirements

The Apple Security Research Device program requires participants to:

1. **Prompt Reporting** — Any vulnerability found, tested, validated, or confirmed must be reported promptly to Apple Security Research.
2. **Third-Party Reporting** — If a vulnerability is found in third-party code, it must also be reported to the relevant third party.
3. **Device Security** — The SRD must remain on research premises and be used only for security research.
4. **Authorized Access** — Only authorized persons may use or access the device.

---

## Requirement 1: Prompt Reporting to Apple

### ✅ REPORTED (4 findings, submitted 2026-03-14)

| Report # | Finding | CVSS | Status |
|----------|---------|------|--------|
| 1 | V-002: TXM kernel panic via AMFI sel 16 | 7.7 (High) | Submitted 2026-03-14 |
| 2 | V-001: MT7932 BT DEXT kernel panic (3 vectors) | 7.5 (High) | Submitted 2026-03-14 |
| 3 | V-006: Apple Intelligence preference injection | 3.3 (Low) | Submitted 2026-03-14 |
| 4 | Siri XPC crash DoS (3 services) | 4.0 (Medium) | Submitted 2026-03-14 |

### ⚠️ PENDING SUBMISSION (2 findings — action required)

The following vulnerabilities are fully verified with complete reports and proof-of-concept code, but have **not yet been submitted to Apple**. The SRD prompt-reporting requirement applies.

| Report File | Finding | CVSS | Verification | Action |
|-------------|---------|------|--------------|--------|
| `reports/05-networksetup-dns-proxy-hijack.md` | V-036: networksetup confused deputy (DNS/proxy hijack, all writes from UID 501) | 7.1 (High) | E2E validated on Neo (7/7 vectors), scutil --dns confirmed | **SUBMIT TO APPLE** |
| `reports/06-aes-accelerator-kernel-hang.md` | V-003: IOAESAccelerator uninterruptible kernel hang (unkillable zombie, SIGKILL fails) | 7.5 (High) | Confirmed on 2 devices (A18 Pro + M5), STAT:U verified | **SUBMIT TO APPLE** |

Both reports are complete, include minimal PoC code, root cause analysis, and suggested remediation. No further investigation is needed before submission.

### 📋 ADDITIONAL CANDIDATES (assessed, human decision required)

| Finding | CVSS | Assessment |
|---------|------|------------|
| V-041: vm.panic_ws_crash writable sysctl (kernel panic enabler) | 7.7 | Write confirmed on both devices; write-to-1 NOT tested for safety. Recommend reporting. |
| V-042: security.mac.sandbox.audio_active writable sysctl | 4.3 | Bi-directional write confirmed on both devices. Sandbox policy manipulation. |
| V-004: MT7932 BT firmware upload, no validation | N/A | Active testing blocked due to kernel panic risk. Static RE confirmed. Candidate for reporting once safe testing approach identified. |

---

## Requirement 2: Third-Party Reporting to MediaTek

The SRD program requires that bugs found in third-party code also be reported to the relevant third party.

### ⚠️ MEDIATEK NOT NOTIFIED (action required)

Report #2 (V-001: BT DEXT kernel panic) was submitted to Apple on 2026-03-14. However, the root cause analysis and static analysis of the `AppleSunriseBluetooth` DriverKit extension (which wraps MediaTek MT7932 firmware) identified the following third-party issues that require disclosure to MediaTek:

| Issue | Finding | Relevance |
|-------|---------|-----------|
| `jtag_detect_enable` function in production firmware | Report #2 static analysis | Debug/JTAG backdoor in production MediaTek firmware binary |
| `test-driver` entitlement in production DEXT build | Report #2 static analysis | Development entitlement shipped in production build |
| V-004: No firmware signature/format validation in `SendImage` | vulnerability-catalog.md | `structureInputSize=0xFFFFFFFF`, no magic check, no signature verification in MediaTek firmware download path |

**Required action:** Submit a disclosure report to MediaTek (PSIRT: psirt@mediatek.com) covering the above findings. Reference Apple Report #2 as the parent disclosure. The Apple DEXT wraps MediaTek firmware, so both parties need to be informed.

**Suggested MediaTek disclosure contents:**
1. `jtag_detect_enable` function present in production MT7932 firmware (security/physical access risk)
2. `test-driver` entitlement in production MT7932 DEXT build
3. Lack of firmware image validation in the firmware download path (no signature, no magic byte, only trivial `section_num < 0xB` check)

---

## Requirement 3: Device Security

| Requirement | Status | Notes |
|-------------|--------|-------|
| Device remains on research premises | ✅ Compliant | MacBook Neo used as dedicated research machine, not personal device |
| No unauthorized persons | ✅ Compliant | Single researcher |
| No Apple Pay research | ✅ Compliant | Apple Pay explicitly excluded from research scope |
| Third-party apps not targeted | ✅ Compliant | Research focuses on OS/kernel/driver components |

---

## Summary

| Requirement | Status | Priority |
|-------------|--------|----------|
| Report V-036 (networksetup) to Apple | ⚠️ **PENDING** | **HIGH — submit immediately** |
| Report V-003 (IOAESAccelerator) to Apple | ⚠️ **PENDING** | **HIGH — submit immediately** |
| Notify MediaTek of JTAG/test-driver/firmware issues | ⚠️ **PENDING** | **HIGH — required by SRD rules** |
| Consider reporting V-041, V-042 to Apple | 📋 Recommended | Medium |
| Device security compliance | ✅ Met | — |
| Apple Pay exclusion | ✅ Met | — |

---

*This document was created on 2026-03-16 during an accuracy and completeness review of this repository against Apple SRD program requirements.*
