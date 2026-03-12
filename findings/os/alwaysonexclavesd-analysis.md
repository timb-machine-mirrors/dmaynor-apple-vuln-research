# alwaysonexclavesd — Unsandboxed Exclave Coordinator Analysis

**Date:** 2026-03-12
**Phase:** 5.3 Exclave Framework Deep Dive
**Target:** Mac17,5 (J700AP), Apple A18 Pro (t8140), macOS 26 Tahoe

---

## Summary

`alwaysonexclavesd` is a compact Swift daemon (197KB) that serves as the host coordinator for the "Always-On Exclaves" conclave (`com.apple.conclave.AlwaysOnExclaves`). It runs as **root with no sandbox profile** and auto-restarts on crash. Its role is to launch the hardware-isolated Always-On Engine (AOE) in the ExclaveOS environment, run worker/message threads that bridge between the AP and Exclave, and forward XPC connections from other daemons.

---

## Binary Details

| Property | Value |
|----------|-------|
| Path | `/usr/libexec/alwaysonexclavesd` |
| Size | 197,760 bytes (197 KB) |
| Architecture | Universal (x86_64 + arm64e) |
| Symbols | 6 (extremely stripped) |
| Build | AlwaysOnExclaves-22.0.2 |
| Source | `alwaysonexclavesd/alwaysonexclavesd.swift`, `alwaysonexclavesd/forwarder.swift` |
| Language | Swift |

### Linked Frameworks
- `AlwaysOnExclavesServices.framework` (private, in shared cache — not on disk)
- `Tightbeam.framework` (IPC framework for structured messaging)
- `Foundation`, `libswiftXPC`, `libswiftIOKit`

---

## Launchd Configuration

```
Label: com.apple.alwaysonexclavesd
Program: /usr/libexec/alwaysonexclavesd
_Conclave: com.apple.conclave.AlwaysOnExclaves
KeepAlive:
  AfterInitialDemand: true   (restart after first activation)
  Crashed: true               (restart on crash)
  SuccessfulExit: false       (restart if exits cleanly too)
EnablePressuredExit: true
EnableTransactions: true
MachServices:
  com.apple.alwaysonexclaves: true
```

**Key observation:** This daemon auto-restarts under ALL conditions — crash, clean exit, and after first demand. Combined with `_Conclave` key, launchd assigns the task to the named conclave at launch time (kernel calls `exclaves_launch_conclave`).

---

## Entitlements

| Entitlement | Value |
|-------------|-------|
| `com.apple.private.exclaves.conclave-host` | true |

**Only one entitlement.** This is the most minimally-entitled conclave host. Compare with:
- coreaudiod: conclave-host + kernel-domain + 150+ other entitlements
- aonsensed: conclave-host + unsandboxed + CoreML + camera + BT
- WindowServer: conclave-host + indicator timing + GPU + display

---

## Sandbox Status

**NO SANDBOX PROFILE.** Confirmed:
- No sandbox profile file exists for alwaysonexclavesd
- No `com.apple.private.sandbox.profile` in entitlements
- No `sandbox-container` or `sandbox-profile` in launchd plist
- Runs as root with full filesystem/network/IPC access

### Why Unsandboxed?

Based on the binary analysis, the daemon needs:
1. **`kern.task_conclave` sysctl access** — reads the kernel conclave assignment
2. **Raw pthread creation** with custom stack sizes — creates worker and message threads for AOE
3. **Direct `_exclaves_ctl_trap` syscall access** — calls `exclaves_aoe_setup`, `exclaves_aoe_work_loop`, `exclaves_aoe_message_loop`
4. **XPC listener for forwarding** — accepts connections on `com.apple.alwaysonexclaves` and forwards them (with entitlement check)

The Exclave syscalls (`exclaves_aoe_*`) are raw Mach traps, not traditional Mach IPC, and may require capabilities that sandbox profiles don't easily grant. However, the daemon's actual requirements are narrow — the lack of sandbox appears to be an oversight or expedient choice, not a fundamental requirement.

---

## Functional Architecture

### 2 Swift Classes

1. **`Daemon`** (main entry point)
   - Reads `kern.task_conclave` sysctl to get assigned conclave name
   - Calls `exclaves_launch_conclave()` to launch the hardware Exclave
   - Calls `exclaves_aoe_setup()` to initialize AOE
   - Creates `N` worker threads (`exclaves_aoe_work_loop()`) — each blocks in kernel servicing Exclave work items
   - Creates `N` message threads (`exclaves_aoe_message_loop()`) — each blocks in kernel processing Exclave messages
   - Fatal error if any loop returns: "exclaves_aoe_work_loop unexpectedly returned" / "exclaves_aoe_message_loop unexpectedly returned"

2. **`AlwaysOnExclavesForwarder`**
   - XPC listener on `com.apple.alwaysonexclaves`
   - Validates connecting client has `com.apple.private.exclaves.conclave-host` entitlement
   - Forwards connections to the Exclave service
   - Logs: "[Forwarder] Sender does not have the required entitlement" on rejection

### Exclave Syscalls Used

| Syscall | Purpose |
|---------|---------|
| `exclaves_launch_conclave()` | Launch the named conclave in ExclaveOS hardware isolation |
| `exclaves_aoe_setup()` | Initialize Always-On Engine communication |
| `exclaves_aoe_work_loop()` | Blocking loop — services work items from ExclaveOS |
| `exclaves_aoe_message_loop()` | Blocking loop — processes messages from ExclaveOS |

All four syscalls go through `_exclaves_ctl_trap` (Mach trap -88) → kernel → SPTM/TXM → ExclaveOS.

---

## What Runs Inside the Exclave

The "Always-On Exclaves" conclave hosts the following ExclaveOS services (from earlier research):
- **Always-on audio** — LPMic voice trigger (Siri hotword detection)
- **Always-on sensors** — accelerometer, ambient light, proximity via AOP
- **Sound analysis** — continuous audio classification
- **Sensor data copy** — `SensorCopyRequest` service

The ExclaveOS runtime includes Espresso (ML inference), SoundAnalysis, Vision, and credential management frameworks — all running in hardware isolation from the AP kernel.

---

## Security Assessment

### Risk: Unsandboxed Root Daemon

| Factor | Assessment |
|--------|------------|
| **Process privilege** | root (uid 0) — full system access |
| **Sandbox** | NONE — no profile, no container |
| **Auto-restart** | Always — crash, exit, or on-demand |
| **Code complexity** | LOW — 197KB, 2 Swift classes, minimal logic |
| **Attack surface** | LOW — only accepts XPC with entitlement check, no network, no file parsing |
| **Blast radius if compromised** | HIGH — root + conclave-host = can launch/interact with any Exclave |

### Risk Analysis

**The daemon itself is low-risk due to minimal complexity.** It's essentially a thin bridge:
- Tiny codebase (197KB, almost entirely framework stubs)
- No file parsing, no network, no complex data handling
- XPC forwarder checks entitlements before forwarding
- Worker/message threads block in kernel — minimal userspace code

**However, the lack of sandbox is concerning because:**
1. If compromised (e.g., via a bug in `AlwaysOnExclavesServices.framework` in shared cache), attacker gets root + Exclave access
2. The `Tightbeam.framework` linkage adds IPC deserialization surface that could be targeted
3. Auto-restart on crash means exploit attempts get infinite retries
4. Root + no sandbox = full filesystem/network/IPC access for lateral movement

### Why This Matters

The daemon is the bridge between the untrusted AP and the trusted ExclaveOS. If an attacker can achieve code execution here, they can:
- Forward malicious XPC to the Exclave (confused deputy)
- Manipulate AOE worker/message threads
- Interfere with always-on sensor data (privacy indicator suppression)
- Use root + no sandbox for lateral movement to any system service

### Recommendation

Sandbox profile should be added. The daemon's actual requirements are narrow:
- Mach service `com.apple.alwaysonexclaves` (listener)
- `kern.task_conclave` sysctl (read)
- Exclave syscalls (kernel trap, not Mach IPC)
- pthread creation

All of these are expressible in a deny-default sandbox profile.

---

## SIP Blocks

None — all analysis performed from userspace.
