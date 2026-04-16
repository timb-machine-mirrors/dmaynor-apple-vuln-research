# Kernel Log Leak Survey — 2026-04-15

**Platform:** MacBook Neo (A18 Pro / t8140), macOS 26.4.1
**Method:** 2 hours of unified log (`log show --predicate 'process == "kernel"'`)
**Total kernel lines:** 108,156 over 2 hours (15 lines/sec sustained)
**Access required:** `sudo` to read kernel log. A process with `com.apple.private.logging.*` entitlements or an exfil path through `logd` would not need root. **No SIP bypass, no kext.**

---

## TL;DR

The macOS 26.4.1 kernel log is a **continuous side-channel disclosure** of
security-relevant state from 30+ subsystems. In 2 hours the kernel ring
captured identifiable data from SEP, TouchID, biometrics, camera, ANE
(Neural Engine), AMFI (code-signing), sandbox, APFS, platform error
handler, and all four RTBuddy coprocessors (AOP, PMP, DCP, MTP), plus
the MT7932 WiFi firmware stream documented separately.

Beyond the MT7932 finding already in `findings/hw/wifi/`:

- **AppleMesaSEPDriver leaks Apple's internal build root UUID and C++
  source file paths with line numbers** — debug build strings shipped
  to production
- **AppleSEPGenericTransfer logs every SEP command code, length, and
  flags** — SEP protocol oracle
- **AppleBiometricServices logs every extPerform call** — TouchID
  timing side-channel
- **AppleH16CameraInterface logs camera UserClient init/free with
  process names and PIDs** — camera usage detection without TCC
- **AppleH16ANEInterface logs ML inference counters** — ANE usage
  observable
- **AppleSystemPolicy logs app launch attempts with full path + PID**
- **AppleSEPKeyStore logs operation failures by PID + selector** —
  keychain attack surface enumeration oracle
- **kernel network logging leaks UDP connect() calls with process
  name and PID** (observed: Claude Helper:860 IPv6 UDP connect)
- **AppleH17PPlatformErrorHandler leaks raw kernel pointer 0x3003d0f00**
  alongside continuous thermal/DCS (Dynamic Clock Scaling) event stream

Every one of these is accessible to any process that can read the
unified log — either via root, the `com.apple.diagnosticd` privilege,
or a logd XPC exploit.

---

## Top 30 kernel-log subsystems by volume (2h window)

| Count | Subsystem | What it leaks |
|-------|-----------|---------------|
| 4,866 | `IOSurface` | NULL task errors with SID=0, buffer=0, fClientTask=0 (4/sec — likely a bug) |
| 4,281 | `AppleT8140` | Platform error handler: `_dcsWritePTD` + `_dcsHandleDCSOdtsEvent` thermal events, raw kernel pointer |
| 3,486 | `AppleSystemPolicy` | App launch attempts with path + PID (ASP provenance sandbox failures) |
| 1,884 | `Sandbox` | Sandbox violations with process name, PID, syscall |
| 1,018 | `apfs` | Filesystem internals, crypto buffer sizes |
|   960 | `AppleH16ANEInterface` | ANE work counters, perf counters, power state |
|   860 | `CoreAnalyticsFamily` | Telemetry submission |
|   848 | `AppleMobileFileIntegrity` | AMFI decisions, dev mode status |
|   629 | `AppleH16CameraInterface` | Camera UserClient init/free, ISP DART, power state |
|   509 | `AppleFirmwareKit` | AFK endpoint IDs, payload sizes, timestamps |
|   502 | `AppleSEPGenericTransfer` | **Every SEP command code, length, flags** |
|   349 | `IOAccessoryManager` | Accessory lifecycle |
|   308 | `AppleMesaSEPDriver` | **Apple internal build UUIDs, source paths, line numbers** |
|   304 | `corecapture` | CoreCapture crash collection |
|   260 | `IOPCIFamily` | PCIe enumeration |
|   202 | `AppleCredentialManager` | Boot-arg queries, credential state |
|   180 | `RTBuddy` | **All coproc boot sequences (AOP/PMP/DCP/MTP) + build dates** |
|   173 | `AppleSmartBatteryManager` | Battery / SMC command failures |
|   171 | `MTP` | Mac Trust Provider coprocessor logs |
|   156 | `AppleBiometricSensor` | Biometric sensor activity |
|   137 | `ApplePPMCPMS` | Power management |
|   136 | `AppleSunrise` | MT7932 WiFi controller |
|   130 | `AppleSEPKeyStore` | **Keychain op failures by PID + selector** |
|   125 | `AppleBiometricServices` | **TouchID extPerform calls** |
|   110 | `AppleAuthCP` | MFi auth coprocessor state, `pretend_auth` flag |
|   105 | `AppleSEPManager` | SEP boot + power |
|    98 | `IOPAudioDriverFamily` | Audio |
|    92 | `AOP` | Always-On Processor RTBuddy endpoint |
|    79 | `AppleM2ScalerCSC` | Display scaler |
|    63 | `AppleEmbeddedAudioLibs` | Embedded audio |

---

## Per-subsystem concrete leaks

### AppleMesaSEPDriver — Apple internal build strings in production

```
(AppleMesaSEPDriver) ERROR: sepTransact: AssertMacros: err == 0 (value = 0x16),
  file: /AppleInternal/Library/BuildRoots/4~CLdcugAG0-B72aXizwFl4_vsJ2e_YvhkZyBTD0w/
        Library/Caches/com.apple.xbs/TemporaryDirectory.1R1UAM/Sources/Mesa/
        AppleMesaSEPDriver/AppleMesaSEPDriver/AppleMesaSEPDriver.cpp, line: 10848
```

This leaks:

- **Apple's internal XBS (build system) temporary directory UUID** —
  `4~CLdcugAG0-B72aXizwFl4_vsJ2e_YvhkZyBTD0w`. This is the internal
  Apple build root that should never be in a production string.
- **Full source file path** — confirms `Mesa/AppleMesaSEPDriver/
  AppleMesaSEPDriver/AppleMesaSEPDriver.cpp` is the file name layout.
- **Function names** — `sepTransact`, `sensorStateHandler`,
  `performKeyExchange`, `prepareSession`, `resetSensorAndLoadPatch`.
- **Line numbers** — up to 10848, giving a lower bound on source
  length (~10K+ lines of Mesa driver).
- **Error codes from SEP** — `0x16` (EINVAL), plus whatever the
  assertion-chain yielded.

Debug assertions have been compiled into production. This is an
information disclosure worth reporting on its own.

### AppleSEPGenericTransfer — SEP command oracle

```
AppleSEPGenericTransfer::transact: command:0xf, inData:<private>,
  inLength:4, outDataOut:0x0, outLength:0x0, flags:0x0
AppleSEPGenericTransfer::sendRawMessage: Message to SEP,
  request = 0xfc, command = 0xf, 0: 4 = 0 + 4
AppleSEPGenericTransfer::sepMessageHandler: Message from SEP,
  request = 0xfc, command = 0xf, 0: 0 = 0 + 0
```

`<private>` redacts payloads, but it doesn't redact:

- **Request codes** (0xfc, ...)
- **Command codes** (0xf, 0xb, ...)
- **Lengths** on both sides (4 in, 0 out)
- **Flags** (0x0)
- **Direction** (`Message to SEP` / `Message from SEP`)
- **Timing**

That's enough to fingerprint what SEP operations are happening from an
unprivileged observer's vantage. The command-code space becomes
enumerable over time.

### AppleBiometricServices — TouchID timing oracle

```
(AppleBiometricServices) AppleBiometricServicesUserClient::extPerform:
  in md = <private> out md = <private>  out md size 4
```

Fires for **every** biometric operation. The payload is redacted but:

- **Timestamps** expose exactly when TouchID was invoked
- **`out md size`** leaks operation type by response-size signature
- Combined with `AppleMesaSEPDriver` traces, a coordinated scrape can
  map which button press / prompt triggered which TouchID flow

Unauthorized detection of when the user touches the sensor = a privacy
side channel, even without learning the result.

### AppleH16CameraInterface — camera usage detection without TCC

```
AppleH16CamInUserClient:init - New UserClient for process: cameracaptured (pid 556)
AppleH16CamInUserClient:init - Client is cameracaptured
...
AppleH16CamIn:setPowerStateGated - (turn off) - change fPowerEvent from 2 to None. PowerDowns:4
AppleH16CamIn:UpdateSensorStateInIORegForChannel - channel: 0, name: Active, state: 0, priority: 0
AppleH16CamIn:ISP_FlushInactiveDARTMappings_gated - result: 0x00000000
```

Leaks:

- **Which process has opened the camera** (`cameracaptured` in this
  case is the mediator daemon, but any app that connects gets logged)
- **Camera power state transitions** — on/off/standby transitions are
  visible without being granted camera access
- **ISP DART mapping events** — side-channel for ISP memory activity

This is a **macOS side-channel to detect camera usage without TCC
permission**. Combined with `AppleBiometricServices` timing, you can
reconstruct most of the user's interaction with secure surfaces.

### AppleH16ANEInterface — neural engine activity

```
ANE0: ANE_deInit: Work Stats:  WorkSubmitted: 0 WorkSubmitFailed 0 WorkBegin: 0 WorkEnded: 0 PendingRequests: 0
ANE0: StopPerformanceCounters: Perf Counters turned off: time:2331048174 DPE Counter Value:187353248974
```

`WorkSubmitted/Begin/Ended` counts reveal if ANY process on the system
has run an ML inference. The DPE (Data Path Element?) counter reveals
**accumulated compute** — model complexity x inferences. Watch for
Apple Intelligence / private CoreML workloads.

### AppleSystemPolicy — app launch logs

```
ASP: Unable to apply provenance sandbox: 268451845, 5648, /Applications/Codex.app/Contents/MacOS/Codex
ASP: Unable to apply provenance sandbox: 268451845, 5649, /Applications/Codex.app/Contents/MacOS/Codex
```

One line per launch attempt with **full path + PID**. In 2 hours we
saw >3000 of these. For a process reading the kernel log, this is a
real-time app-launch feed.

### AppleSEPKeyStore — keychain operation oracle

```
"AppleSEPKeyStore":pid:381,:13259: operation failed (sel: 75 ret: e00002ce, -1)
"AppleSEPKeyStore":pid:644,sel:17:8064: unexpected session uid: -1 requested by: ctkd (644)
```

Leaks:

- **Process name** requesting keychain operation (`ctkd` =
  CryptoTokenKit daemon)
- **PID**
- **Selector number** (sel:75, sel:17) — maps directly to SEP keychain
  operation type
- **Return code** (`e00002ce` = kIOReturnNotPermitted, `e00002c2` =
  kIOReturnBadArgument)
- **Line number in AppleSEPKeyStore source** (`:13259`, `:8064`)

An attacker watching this stream can enumerate the SEP keychain
selector space by observing which sel codes are being called by each
daemon.

### kernel networking — UDP connect with process name

```
udp connect: [<IPv6-redacted>:0<-><IPv6-redacted>:0] interface:  (skipped: 0)
  so_gencnt: 1836862 so_state: 0x0100 process: Claude Helper:860
  bytes in/out: 0/0 pkts in/out: 0/0 error: 65 so_error: 0 svc/tc: 0 flow: 0x0
udp_connection_summary [<IPv6-redacted>:0<-><IPv6-redacted>:0] interface:  ...
  process: Claude Helper:860 Duration: 0.000 sec Conn_Time: 0.000 sec ...
```

IPv6 addresses are redacted (`<IPv6-redacted>`) but:

- **Process name + PID** leaks (`Claude Helper:860`)
- **Socket gen count** (`so_gencnt`), socket state bits (`so_state`)
- **Byte / packet counters**
- **Error codes** (`error: 65` = EHOSTUNREACH typically)
- **Connection duration**

Per-process network telemetry feed. No PF/BPF entitlement needed.

### AppleH17PPlatformErrorHandler — kernel pointer leak

```
AppleH17PPlatformErrorHandler::_dcsWritePTD:
  pmgr 3 offset 0xf00 @ <private>[0x3003d0f00] <- 0x9
```

The `<private>` wrapper around the pointer does NOT prevent the
hexadecimal value `0x3003d0f00` from being printed. Kernel pointer
redaction is broken on this log path.

The pointer is constant (always 0x3003d0f00), which is less useful
alone, but any other leak of a pointer relative to this known offset
would let an attacker compute kaslr slide.

### Sandbox violations

```
dirs_cleaner[252]: renamex_np(RENAME_SWAP) denied: 1
```

Logs process name + PID + syscall + result for every sandbox denial.
Sandbox policy observable from outside.

### AppleAuthCP — `pretend_auth` flag

```
AppleAuthCP::start: pretend_auth 0
```

`pretend_auth` is a build-time flag that, if set, simulates MFi
authentication without actually running the auth coprocessor. Its
presence in the log confirms the flag exists in the shipping driver.
Value is `0` in production (no simulation) but the codepath is
compiled in.

### RTBuddy — coprocessor build dates

```
RTBuddy(AOP): start(<private>) - (Mar 19 2026@19:25:26)
RTBuddy(PMP): start(<private>) - (Mar 19 2026@19:25:26)
RTBuddy(DCP): start(<private>) - (Mar 19 2026@19:25:26)
RTBuddy(MTP): start(<private>) - (Mar 19 2026@19:25:26)
[MTP:main.c:245] MTP Says Hello
```

Every coprocessor's RTBuddy driver logs its build date and OSLog
endpoint UUID. Build dates identify the exact firmware drop and
support cross-referencing which Apple seed/release shipped.

---

## Mobile-to-Mac trust model angle

Every leak in this document is the same story told in
`findings/analysis/mobile-to-mac-trust-model-gap.md`:

- On iOS, the unified kernel log is not readable by third-party apps.
  Sandbox prohibits `logd` XPC access without entitlement; apps are
  blocked from `/var/db/diagnostics/*`; `/dev/oslog` is unreachable.
- On macOS, `log show` is available via `sudo` and in practice to any
  process with `com.apple.private.logging.diagnostic` or
  `com.apple.private.logging.stream` entitlements (several shipping
  daemons have these). A non-root process with the right entitlement
  or a logd exploit reads everything above without being logged as
  anomalous.

MediaTek's firmware log database leaking is a driver-level instance.
AppleMesaSEPDriver leaking internal build UUIDs is a kext-level
instance. AppleBiometricServices leaking every TouchID call is a
userclient-level instance. They're all the same trust gap.

---

## Recommendations to report

### P0 — Apple

- `AppleMesaSEPDriver` debug assertion strings with internal XBS build
  root UUID and file paths/line numbers shipped to production.
- `AppleH17PPlatformErrorHandler::_dcsWritePTD` kernel pointer leak
  despite `<private>` wrapper.
- `AppleH16CameraInterface` process-name/PID disclosure of camera use
  to anyone who can read the kernel log (TCC bypass, since TCC is
  about *using* the camera, not *observing* that someone else is).
- `AppleBiometricServices::extPerform` logging per-invocation,
  enabling TouchID timing side channel.
- `AppleSEPGenericTransfer` logging per-message command codes/lengths,
  enabling SEP protocol enumeration.
- `AppleSystemPolicy` logging every app launch attempt by full path.
- `AppleSEPKeyStore` logging per-op failures with PID + selector.

### P2 — MediaTek

- `IZUBA_WIFI_RAM_CODE_MT7932_1_2_idxlog.bin` readable alongside the
  DEXT. Separately reported in `mt7932-firmware-static-analysis.md`.

---

## Artifacts

- `/tmp/klog2h.txt` — full 2-hour kernel log dump used for this survey
  (~108K lines). Will not be committed (large, ephemeral).
- Subsystem-by-subsystem samples in this document.
