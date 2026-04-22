# IOMFB display_storage_service XPC Reachability Analysis

## Date: 2026-04-22

## Summary

The `display_storage_service` XPC Mach service identified in the IOMFB_bics_daemon RE is **NOT reachable from unprivileged or even root contexts**. The service is hosted by the DCP (Display Co-Processor) firmware, not by any userspace daemon or kernel extension.

## Findings

### Service Architecture

- `display_storage_service` is a Mach service name used by `IOMFB_bics_daemon` as a **client** (not server)
- The daemon at `/usr/libexec/IOMFB_bics_daemon` (PID 109) connects to this service to perform erase/write/read operations on display storage
- The service is provided by the DCP firmware running on the Apple display coprocessor, exposed via the AFK (Apple Firmware Kit) endpoint system
- No userspace binary, kext, kernel collection, or DriverKit extension contains the string `display_storage_service` -- only `IOMFB_bics_daemon` itself

### XPC Protocol (from Ghidra RE)

Three commands identified in `FUN_1000042fc` and callers:

1. **erase**: `{"command": "erase"}` -- wipes display storage
2. **write**: `{"command": "write", "key": <uint64>, "content": <data>}` -- writes data to a keyed slot
3. **read**: `{"command": "read", "key": <uint64>}` -- reads data from a keyed slot, returns dictionary with content

Connection function creates dispatch queue `com.apple.disp.store.client` and connects via `xpc_connection_create_mach_service("display_storage_service", queue, 0)`.

### Reachability Test Results

| Context | Result |
|---------|--------|
| uid=501 (unprivileged) | Connection INVALID -- service not found/rejected |
| uid=0 (root) | Connection INVALID -- service not found/rejected |

Both NSXPCConnection and low-level xpc_connection_create_mach_service APIs were tested. Neither can reach the service.

### Why It's Unreachable

1. **No MachServices plist entry**: The `com.apple.iomfb_bics_daemon.plist` does not declare MachServices -- the daemon doesn't host the service
2. **DCP firmware-provided**: The service is provided by the DCP coprocessor firmware via an AFK endpoint. The AFK endpoint interface requires:
   - `com.apple.afk.user` entitlement (IOMFB_bics_daemon has this)
   - `com.apple.security.iokit-user-client-class: IOMobileFramebufferUserClient` entitlement
   - `AFKEndpointInterfaceUserClient` IOKit user client class access
3. **IOKit-mediated XPC**: The Mach service is likely registered through the IOKit/AFK subsystem, not through launchd, making it invisible to standard service discovery
4. **bics_mode = 0**: IORegistry shows `bics_mode = 0` on both display controllers (IOMFBBICSType 0 and 1), suggesting BICS storage may be inactive on this device

### IOMFB_bics_daemon Entitlements (for reference)

- `com.apple.AppleNVMeEAN.allow` -- NVMe EAN partition access
- `com.apple.afk.user` -- AFK endpoint access
- `com.apple.private.iomfb.set-block` -- IOMFB block write
- `com.apple.private.security.disk-device-access` -- raw disk access
- `com.apple.private.touch.eeprom.access` -- touch EEPROM access
- `com.apple.private.applesepmanager.allow` -- SEP access
- `platform-application` -- platform binary
- Sandbox: `iomfb_bics` profile (not found on disk -- likely compiled into sandbox kext)
- IOKit user clients: `IOMobileFramebufferUserClient`, `RootDomainUserClient`, `AFKEndpointInterfaceUserClient`

### Persistence Path Assessment

| Path | Reachability | Barrier |
|------|-------------|---------|
| AppleNVMeEAN IOKit | Entitlement-gated | `com.apple.AppleNVMeEAN.allow` entitlement required |
| Raw BIS partition (/dev/) | Entitlement-gated | `com.apple.private.security.disk-device-access` + sandbox |
| XPC display_storage_service | **Not reachable** | DCP firmware-hosted via AFK, requires IOKit user client + entitlements |

## Conclusion

The XPC `display_storage_service` path is the most restricted of the three persistence paths. It requires chaining through IOKit AFK endpoints with multiple private entitlements, making it effectively unreachable from any unprivileged (or even privileged) userspace process without the specific entitlement set held by `IOMFB_bics_daemon`.

The XPC path can be deprioritized. The NVMe EAN IOKit path remains the most promising attack surface for persistence research, as it at least has a standard IOKit user client interface (selector 5 = erase, per the decompiled code).

## Artifacts

- Probe tool: `/Users/dmaynor/code/apple-vuln-research/tools/custom/iomfb-persistence/display_storage_probe.m`
- RE source: `/Users/dmaynor/code/apple-vuln-research/artifacts/ghidra-projects/iomfb-re/iomfb_decompiled.c`
- Key function: `FUN_1000042fc` (XPC connection), `FUN_100004378` (erase), `FUN_100004470` (write), `FUN_100004cb0` (read)
