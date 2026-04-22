# AMFI DemoMode and OverridePath Export Analysis

**Date:** 2026-04-22
**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26 Tahoe
**Binary:** AppleMobileFileIntegrity.framework (extracted from dyld_shared_cache_arm64e)
**Method:** String analysis, export enumeration, disassembly — NO active calls, NO IOKit probing

---

## Executive Summary

`AMFIDemoModeSetState` and `AMFIShowOverridePath` are real exported symbols in the AMFI framework. DemoMode is an XPC-based state setter that communicates with amfid to set "demo state" on the device — it is gated by XPC entitlement checks on the amfid side, not in the framework itself. AMFIShowOverridePath is a const data pointer (not a function) in `__DATA_CONST,__const` that likely resolves to `/private/var/tmp/show_dev_mode`, which `AMFIShouldShowDeveloperModeSettings` checks at runtime. Neither provides a direct code signing bypass from userspace, but the `/private/var/tmp/show_dev_mode` file check is a notable ambient signal influencing AMFI's developer mode UI visibility.

---

## 1. AMFIDemoModeSetState — Detailed Analysis

### Symbol Details
```
Offset: 0x0000BF4C (T = TEXT, executable code)
Type:   Function (ARM64e, PAC-protected)
```

### Disassembly Walkthrough

```asm
AMFIDemoModeSetState:
  pacibsp                          ; PAC: pointer auth on entry
  stp x20, x19, [sp, #-0x20]!     ; save registers
  stp x29, x30, [sp, #0x10]       ; save frame pointer + LR
  add x29, sp, #0x10              ; set frame
  adrp x8, 0x28f652000            ; load from __DATA_CONST
  ldr x0, [x8, #0x3c8]           ; load AMFIConnection singleton/class ref
  bl _objc_msgSend$generic        ; call [AMFIConnection generic] (get XPC connection)
  mov x29, x29                    ; PAC: authenticate frame pointer
  bl <xpc_connection_send>        ; send XPC message
  mov x19, x0                    ; save connection
  mov w1, #0x10                   ; w1 = 16 (XPC message type/selector)
  bl <xpc_send_with_type>         ; send typed XPC message
  cbnz w0, success_path           ; if non-zero, success
  ; FAILURE PATH:
  mov x0, x19
  bl <release_connection>         ; release
  mov w0, #0xa                    ; return 10 (error code)
  retab                           ; return with PAC
  ; SUCCESS PATH:
  mov x0, x19
  bl AMFIDemoModeSetState.cold.1  ; tail call to cold path (logging + actual XPC call)
```

### Architecture
1. Framework obtains an `AMFIConnection` (XPC connection to `com.apple.amfi.nsxpc`)
2. Sends a typed message (type 0x10 = 16)
3. The XPC message invokes `setDemoState:withReply:` on amfid
4. The actual authorization check happens in **amfid** (the daemon), not in the framework
5. Returns error code 10 on failure (connection/permission error)

### Companion Functions (Same Pattern)
| Function | XPC Method | Purpose |
|----------|-----------|---------|
| AMFIDemoModeSetState | setDemoState:withReply: | Set device demo mode |
| AMFISupervisedModeSetState | setSupervisedState:withReply: | Set supervised mode |
| AMFIMDMModeEnroll | setManagedState:withReply: | MDM enrollment |
| AMFIMDMModeRemove | removeManagedStateWithReply: | MDM removal |

All four use the identical framework-side pattern: get connection, send typed XPC message, return success/error. The disassembly of `AMFISupervisedModeSetState` is byte-for-byte identical in structure to `AMFIDemoModeSetState` — same register usage, same branch pattern, only the cold path differs (different XPC method name).

### What "Demo Mode" Means for AMFI

Demo mode is the Apple Store/retail demo state. When a device is in demo mode:
- Provisioning profiles may be evaluated differently
- Certain developer-mode-like behaviors may be enabled for demo apps
- The SEP device state includes demo mode as a flag

The critical question is: **does demo mode relax code signing?**

Based on string analysis, the answer is: **indirectly, through SEP device state**. The XPC method `setDemoState:` modifies state that feeds into `AMFIGetSEPDeviceState`, which queries the SEP's understanding of the device's trust posture. If SEP demo state differs from production state in trust cache evaluation, code signing is affected.

### Gate Analysis
- **Framework side:** NO gate. Any process can call `AMFIDemoModeSetState()`.
- **XPC side:** The `com.apple.amfi.nsxpc` service is hosted by amfid, which is a platform binary. The XPC connection uses `NSXPCConnection` with `initWithMachServiceName:options:`. 
- **amfid side:** amfid will check the caller's entitlements and/or audit token. Only processes with appropriate entitlements (likely `com.apple.private.amfi.can-set-demo-state` or equivalent MDM-related entitlement) will have the XPC call succeed.
- **Effective gate:** Entitlement check in amfid (server-side), NOT in the framework (client-side).

### dlsym Callability
Yes, `AMFIDemoModeSetState` is callable via `dlsym()`:
```c
void *handle = dlopen("/System/Library/PrivateFrameworks/AppleMobileFileIntegrity.framework/AppleMobileFileIntegrity", RTLD_LAZY);
int (*fn)(int) = dlsym(handle, "AMFIDemoModeSetState");
int result = fn(1); // Will return 10 (error) without proper entitlements
```
The function takes what appears to be a single integer argument (the demo state value), passed via the XPC message. Without the required entitlement, amfid will reject the request and the function returns error code 10.

---

## 2. AMFIShowOverridePath — Detailed Analysis

### Symbol Details
```
Offset: 0x5AE71C18 (in original exports) / 0x28f652c18 (in extracted binary)
Type:   S (DATA symbol, NOT a function)
Section: __DATA_CONST,__const
```

### What It Is

`AMFIShowOverridePath` is a **const pointer to a string**, not a function. It lives in the read-only data section. Based on cross-referencing the binary's string table with the only filesystem path that matches the "override" + "show" semantics:

**The value is: `/private/var/tmp/show_dev_mode`**

This is the only filesystem path in the binary that:
1. Is not a plist path (`/Library/Preferences/com.apple.security.coderequirements.plist`)
2. Is not an IORegistry path (`IODeviceTree:/chosen`, `IODeviceTree:/options`)
3. Matches the "override" concept (overriding default developer mode visibility)

### How It's Used: AMFIShouldShowDeveloperModeSettings

The disassembly of `AMFIShouldShowDeveloperModeSettings` (offset 0x9550) reveals the logic:

```
AMFIShouldShowDeveloperModeSettings:
  1. Call amfi_developer_mode_status()
  2. If bit 0 set → return TRUE (dev mode already enabled, always show settings)
  3. Otherwise: [NSFileManager defaultManager] fileExistsAtPath:<AMFIShowOverridePath>
  4. If file exists → return TRUE (override: show dev mode settings)
  5. Otherwise: query IODeviceTree:/chosen for "security-mode-change-enable"
  6. If property exists and bit set → return TRUE
  7. Otherwise → return FALSE
```

### Decision Tree
```
AMFIShouldShowDeveloperModeSettings():
  ├─ amfi_developer_mode_status() & 0x1 → TRUE
  ├─ fileExistsAtPath:"/private/var/tmp/show_dev_mode" → TRUE
  ├─ IODeviceTree:/chosen "security-mode-change-enable" → TRUE
  └─ → FALSE
```

### Security Implications

1. **The file `/private/var/tmp/show_dev_mode` is in `/private/var/tmp/`** — this is writable by root. Creating this file would make `AMFIShouldShowDeveloperModeSettings` return TRUE.

2. **This does NOT enable developer mode** — it only controls whether the developer mode toggle appears in Settings/System Preferences. The actual developer mode state is controlled by the TXM boot state machine (sel 11/16) and sysctl `security.mac.amfi.developer_mode_status`.

3. **The IODeviceTree:/chosen `security-mode-change-enable` property** is set by the bootloader. This is the legitimate path — Apple's boot chain sets this property to indicate the device supports developer mode toggling.

4. **On macOS, this function is less critical** — developer mode settings are always accessible on macOS. This logic is more relevant on iOS where developer mode must be explicitly enabled.

### Is It an "Override" for Trust Evaluation?

**No.** AMFIShowOverridePath does NOT point to alternate trust evaluation configuration. It is a UI-level override that controls whether the developer mode settings UI is shown. It does not:
- Modify code signing policy
- Change trust cache behavior  
- Alter entitlement validation
- Bypass SIP or platform policy

---

## 3. Related Strings of Interest

### amfi_get_out_of_my_way
```
"Allowed by amfi_get_out_of_my_way: %s"
```
This is a **boot-arg** (`amfi_get_out_of_my_way=1`) that, when set, causes AMFI to allow ALL code regardless of signing status. It is the known AMFI bypass mechanism, but:
- Requires SIP disabled to set boot-args
- Requires reboot to take effect
- Not set on this system (`nvram` check confirmed)

### security-mode-change-enable
```
IODeviceTree:/chosen → "security-mode-change-enable"
```
This is a Device Tree property set by the bootloader. It indicates whether the device supports security mode changes (developer mode toggle). This is the "legitimate" way AMFI knows whether to show developer mode — it comes from the boot chain, not from userspace.

### Code Requirements Plist
```
/Library/Preferences/com.apple.security.coderequirements.plist
```
This plist, if it exists, allows customization of code requirements. It does NOT exist on this system. If it did, it could potentially influence the requirement validation in `AMFIRequirementsManager.checkCodeRequirementsPreference`.

### QA Mac App Store Certs
```
"security.mac.amfi.qa_root_certs_allowed"
"MAS QA Requirement not created"
"Restricted entitlements allowed by QA Mac App Store signing"
```
The sysctl `security.mac.amfi.qa_root_certs_allowed` controls whether QA/test signing certificates are accepted. The `_masQACertsAllowed` ivar on `AMFIPathValidator_macos` tracks this state. This is an internal-build-only feature.

---

## 4. Cross-Reference with Existing AMFI Research

### From amfi-userclient-struct-analysis.md
- Sel 16 (completeSecurityBootMode) and DemoMode are independent paths
- Sel 16 goes through IOKit UserClient directly to TXM
- DemoMode goes through XPC to amfid, then to SEP
- They affect different state machines (TXM boot state vs SEP device state)

### From amfi-boot-state-transition.md
- `security.codesigning.security_boot_mode_complete = 0` (not finalized)
- Developer mode is "supported" but "DISABLED"
- The boot state machine is separate from the demo/supervised/MDM state
- DemoMode would set a flag in SEP device state, not in TXM boot state

### The AMFI Dual Architecture (Updated)
```
                    AMFIDemoModeSetState
                    AMFISupervisedModeSetState
                    AMFIMDMModeEnroll
                            │
                    [XPC: com.apple.amfi.nsxpc]
                            │
                            ▼
                    ┌───────────────┐
                    │    amfid      │ ← Entitlement check HERE
                    │  (platform)   │
                    └───────┬───────┘
                            │
                    [SEP communication]
                            │
                            ▼
                    ┌───────────────┐
                    │     SEP       │ ← Device state storage
                    │ (Secure Enclave)│
                    └───────────────┘

AMFIShouldShowDeveloperModeSettings
                            │
            ┌───────────────┼──────────────────┐
            │               │                  │
    amfi_developer    fileExistsAtPath:   IODeviceTree:
    _mode_status()   "/private/var/tmp/   /chosen →
                      show_dev_mode"    "security-mode-
                                        change-enable"
```

---

## 5. Assessment

### AMFIDemoModeSetState
- **Threat level: LOW** from unprivileged attacker. The XPC entitlement gate in amfid blocks unauthorized callers.
- **Threat level: MEDIUM** if a process with MDM/provisioning entitlements is compromised. That process could set demo state, potentially affecting SEP trust evaluation.
- **Research value: MEDIUM.** Understanding the SEP device state differences between demo/production/supervised modes could reveal trust evaluation gaps. This requires SEP firmware analysis.

### AMFIShowOverridePath
- **Threat level: LOW.** It's a UI-level override for showing developer mode settings, not a code signing bypass.
- **The `/private/var/tmp/show_dev_mode` file** is writable by root. Creating it makes developer mode settings visible but does not enable developer mode.
- **Research value: LOW.** The file existence check is a convenience feature, not a security boundary.

### More Interesting Findings from This Analysis

1. **`/Library/Preferences/com.apple.security.coderequirements.plist`** — If this file exists, AMFI reads custom code requirements from it via `checkCodeRequirementsPreference`. This path is writable by root. Creating this file with crafted requirements could potentially influence code validation. **This warrants separate investigation.**

2. **`security.mac.amfi.qa_root_certs_allowed`** sysctl — Controls QA certificate acceptance. If this can be set (likely requires kernel/SIP modification), it enables QA signing acceptance.

3. **The identical pattern of DemoMode/SupervisedMode/MDMMode** — All three use the same XPC pattern with no framework-side gate. If any XPC method in amfid has a weaker entitlement check than the others, it becomes the path of least resistance.

---

## 6. Artifacts Generated

| File | Description |
|------|-------------|
| `artifacts/framework-comparison/amfi-strings.txt` | All strings from AMFI binary (626 lines) |
| `artifacts/framework-comparison/amfi-exports-demangled.txt` | Demangled nm exports (150 symbols) |
| `artifacts/framework-comparison/amfi-dyld-exports-full.txt` | Full dyld_info exports |
| `artifacts/framework-comparison/AppleMobileFileIntegrity` | Extracted binary from dyld shared cache |

---

## 7. Recommended Follow-Up

1. **Check if `/Library/Preferences/com.apple.security.coderequirements.plist` can influence validation** — Create the file as root with a permissive requirement and test if AMFI honors it. This is SAFE (no IOKit, no TXM).
2. **Enumerate amfid's XPC entitlement checks** — Reverse engineer amfid to determine exactly which entitlements gate `setDemoState:`, `setSupervisedState:`, and `setManagedState:`. 
3. **Compare SEP device state in demo vs production** — If we can read SEP state (`AMFIGetSEPDeviceState`), compare the output before/after demo mode toggle on a test device.
4. **Check `security-mode-change-enable` DT property** — Read this property from IODeviceTree to determine if the boot chain has enabled security mode changes on this hardware.
