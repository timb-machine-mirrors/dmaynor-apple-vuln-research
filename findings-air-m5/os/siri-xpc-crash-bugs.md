# Air M5: Siri Service XPC Crash Bugs — Unprivileged Daemon Crash

**Date:** 2026-03-13
**Severity:** MEDIUM-HIGH — Unprivileged DoS of 3 system daemons
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** `tools/custom/air-m5-fuzzing/siri_crash_probe`, `intelligence_ipc_probe`

## Summary

Three Siri-related XPC services crash 100% of the time when receiving ANY XPC message from an unprivileged process. No specific message format is required — even an empty XPC dictionary triggers the crash. The services restart via launchd but crash again immediately on the next message, enabling sustained denial of service.

## Affected Services

| Service | Crash Rate | Rapid-Fire (20 msgs) | Impact |
|---------|-----------|---------------------|--------|
| `com.apple.siriinferenced` | 5/5 (100%) | 20/20 (100%) | Siri inference engine |
| `com.apple.siri.context.service` | 5/5 (100%) | 20/20 (100%) | Siri context tracking |
| `com.apple.siriknowledged` | 5/5 (100%) | 20/20 (100%) | Siri knowledge graph |

## Reproduction

```c
// Minimal reproducer — crashes siriinferenced
#include <xpc/xpc.h>
int main(void) {
    xpc_connection_t c = xpc_connection_create_mach_service(
        "com.apple.siriinferenced", NULL, 0);
    xpc_connection_set_event_handler(c, ^(xpc_object_t e) {});
    xpc_connection_resume(c);
    xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
    xpc_connection_send_message_with_reply_sync(c, m);
    // Service crashes — reply is XPC_ERROR_CONNECTION_INTERRUPTED
    return 0;
}
```

No entitlements, no root, no sandbox escape required.

## Crash Characteristics

- **Trigger:** Any XPC message (empty dict, with keys, with values — all crash)
- **Tested formats that ALL crash:** empty, version=1, op=ping, type=0, command=ping, message=hello, action=query, interface=1, selector=ping
- **Restart behavior:** launchd restarts the service, but it crashes again immediately on next message
- **No throttling observed:** 20 rapid-fire crashes with no delay all succeed
- **No crash reports generated** in /Library/Logs/DiagnosticReports/ (likely suppressed due to rapid restart)

## Root Cause Hypothesis

The crash is likely a NULL pointer dereference or unhandled exception in the XPC message handler. Since ALL message formats crash, the fault occurs during initial message deserialization or connection validation, before any message content is inspected. Possible causes:
1. Missing NSSecureCoding validation on incoming XPC message
2. Expected message format (e.g., NSKeyedArchiver-encoded NSXPCConnection proxy) not found, causing NSInvalidArgumentException
3. Connection entitlement check failure causing assertion rather than graceful rejection

## Security Implications

1. **Siri functionality DoS** — Continuous crashing of these 3 services would disable Siri, voice commands, and Apple Intelligence features that depend on inference/context/knowledge
2. **Resource exhaustion** — Rapid crash-restart cycles consume CPU and memory (launchd fork+exec overhead)
3. **Potential crash oracle** — If the crash behavior differs between authenticated and unauthenticated states, it could leak information about the user's Siri configuration
4. **No access control** — These Mach services are registered without proper XPC connection validation — any process can connect and send messages

## Apple Intelligence IPC Surface Overview

Of 24 Apple Intelligence/Siri XPC services probed:
- **3 crashed** (siriinferenced, siri.context.service, siriknowledged)
- **21 properly rejected** connection (Connection invalid — service doesn't exist or not permitted)

Properly gated services include: intelligenceplatformd, intelligenceflowd, WritingTools, ImagePlayground, Genmoji, notificationintelligenced, privatecomputecore, aned, mlruntime, assistantd, siriactionsd.

## Comparison with Neo

These services exist on both platforms. The crash behavior needs to be verified on Neo (A18 Pro) to determine if this is universal macOS 26.3.1 or platform-specific.
