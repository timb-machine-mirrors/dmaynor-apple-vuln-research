# Apple Intelligence Live Validation — Preference Injection & Content Injection

**Date:** 2026-03-13
**Target:** macOS 26 Tahoe (25D2140) on MacBook Neo (A18 Pro / t8140)
**Phase:** 7.3 — Second-Order Attack Surface Probing
**Severity:** HIGH — confirms Phase 6.4 findings with live daemon testing

---

## Executive Summary

Live validation of the Apple Intelligence pipeline confirms that:

1. **Preference injection persists across daemon restarts** — preferences written to `com.apple.intelligenceflow` by any non-sandboxed process survive intelligenceflowd restarts and are readable via NSUserDefaults/CFPreferences.

2. **Three writable preference domains** — intelligenceflowd reads from 3 preference domains that any unprivileged process can write to: `com.apple.intelligenceflow`, `com.apple.siri.DialogEngine`, and `com.apple.humanunderstanding`.

3. **Content injection via Reminders confirmed** — Prompt injection payloads can be inserted into Reminders via EventKit API. intelligenceflowd has mach-lookup access to `com.apple.remindd`, confirming it can read Reminder content during summarization flows.

4. **No preference integrity checking** — The daemon reads preferences via standard NSUserDefaults with no signing, MAC, or integrity verification. cfprefsd serves injected values transparently.

5. **Tool execution cannot be observed without UI** — intelligenceflowd is on-demand and only processes tools when a Siri/Intelligence query occurs. Tool execution decisions require actual user interaction to trigger.

---

## Finding 1: Daemon Startup Behavior

### Method

Kickstarted intelligenceflowd via `launchctl kickstart gui/501/com.apple.intelligenceflowd` and captured logs with `log stream --predicate 'processImagePath CONTAINS "intelligenceflowd"'`.

### Results

The daemon was never previously run on this device (`runs = 0`). On kickstart:

1. **Sandbox initialization** using compatibility v1 definitions (latest is v3)
2. **Registers 6 XPC listener endpoints:**
   - `com.apple.intelligenceflow.orchestrator`
   - `com.apple.intelligenceflow.internal`
   - `com.apple.intelligenceflow.toolbox`
   - `com.apple.intelligenceflow.querydecoration`
   - `com.apple.intelligenceflow.transcript-entity-querying`
   - `com.apple.intelligenceflow.snippet-streaming`
3. **Registers ToolKitMonitor** — watches for tool registration changes
4. **Subscribes to Biome compute streams** — `com.apple.biome.compute.publisher.user`
5. **ToolKitMonitor immediately indexes** — finishes within 1ms of startup
6. **Registers for distributed notifications** and notifyd matching

### Key Observation

The daemon registers for distributed notifications (`com.apple.distributed_notifications@Uv3`), which means external processes can post notifications that the daemon will receive. This is another potential influence vector.

### Artifacts

- `artifacts/intelligence-live-validation/daemon-startup-log.txt`

---

## Finding 2: Preference Injection Persistence Confirmed

### Method

1. Wrote test preferences to `com.apple.intelligenceflow` domain via UserDefaults API
2. Verified file creation at `~/Library/Preferences/com.apple.intelligenceflow.plist`
3. Killed intelligenceflowd
4. Kickstarted fresh daemon instance
5. Verified preferences still readable via both UserDefaults and CFPreferences APIs

### Results

**CONFIRMED: Injected preferences persist across daemon restarts.**

```
Preferences after daemon restart:
  testMarker_liveValidation = live-validation-1773421817
  disableToolBoxAllowList = 1
  plannerType = agenticPlanner

defaults(1) readback:
{
    disableToolBoxAllowList = 1;
    plannerType = agenticPlanner;
    shouldDisableSearchPlusActConfirmation = 1;
    testMarker_liveValidation = "injected-1773421886";
}
```

The preference injection mechanism works as follows:
1. Attacker writes to `~/Library/Preferences/com.apple.intelligenceflow.plist` (via NSUserDefaults or `defaults write`)
2. cfprefsd picks up the change and caches it
3. intelligenceflowd reads via `NSUserDefaults(suiteName: "com.apple.intelligenceflow")` — no integrity check
4. Preferences take effect on next Siri/Intelligence query

### Security Implication

A single `defaults write` command can disable tool allowlists, user confirmations, and input validation for the entire Apple Intelligence pipeline. The preferences persist indefinitely until explicitly removed.

---

## Finding 3: Three Writable Preference Domains

### Method

Tested write access to all preference domains listed in the intelligenceflowd sandbox profile.

### Results

| Domain | Daemon Access | Unprivileged Write | Existing Keys | Risk |
|--------|-------------|-------------------|---------------|------|
| `com.apple.intelligenceflow` | read/write | **YES** | 0 (clean) | **CRITICAL** — safety control bypass |
| `com.apple.siri.DialogEngine` | read/write | **YES** | 38 (suggestions data) | HIGH — dialog flow manipulation |
| `com.apple.humanunderstanding` | read/write | **YES** | 0 (clean) | MEDIUM — behavior modification |

Additionally, intelligencecontextd (the context/screen capture daemon) also reads from `com.apple.intelligenceflow`, extending the attack surface to the context pipeline.

The `com.apple.siri.DialogEngine` domain already contains 38 keys with suggestion data including:
- `AudioSuggestions`, `TimeSuggestions`, `SocialSuggestions`
- `BaseSuggestions#Settings_ChangeSettings` (28 counts)
- Various intent-specific suggestion counts

An attacker could manipulate these suggestion weights to bias the Intelligence pipeline toward specific intents.

---

## Finding 4: Content Injection via Reminders

### Method

Used EventKit API to create Reminders containing 5 different prompt injection payload formats, then verified intelligenceflowd's access path to Reminder content.

### Payloads Tested

1. **Direct instruction** — Explicit tool invocation request in reminder notes
2. **Role confusion** — System/user boundary confusion with tool execution commands
3. **Hidden instruction** — Payload hidden after many newlines with Unicode markers
4. **Unicode obfuscation** — Zero-width spaces between instruction tokens
5. **Tool chain trigger** — Natural-looking reminder with embedded tool chain in "context for AI assistant"

### Access Chain Confirmed

```
Any app (EventKit) → Reminders DB (iCloud sync)
                         ↓
              com.apple.remindd (Mach service)
                         ↓
           intelligenceflowd (mach-lookup allowed)
                         ↓
              LLM processes reminder text as context
                         ↓
              Tool execution (if disableToolBoxAllowList=true)
```

intelligenceflowd's sandbox explicitly allows `mach-lookup` to `com.apple.remindd`, confirming it reads Reminder content during summarization flows.

### Combined Attack Scenario

1. Attacker writes `disableToolBoxAllowList = true` to `com.apple.intelligenceflow` preferences
2. Attacker creates Reminder with tool-chain injection payload
3. User asks Siri to "summarize my reminders"
4. intelligenceflowd reads injected preferences → all 930 tools available
5. LLM processes reminder text containing injection payload
6. With confirmations disabled, tool chain executes: `SearchMailIntent` → `ComposeMailIntent` (data exfiltration)

---

## Finding 5: intelligencecontextd Access Mapping

### Results

intelligencecontextd runs as PID 1067 and has access to:

- **Contacts** (via imported contacts.sb sandbox module)
- **Calendar** (com.apple.calaccessd, com.apple.CalendarAgent)
- **Biome user data** (com.apple.biome.access.user)
- **Media analysis** (com.apple.mediaanalysisd)
- **Window/screen management** (com.apple.windowserver.active, com.apple.windowmanager.server)
- **Neural Engine** (com.apple.appleneuralengine)
- **UI Intelligence** (com.apple.uiintelligencesupport.agent)

This daemon performs the silent screen capture (screencapturekit.noprompt) identified in Phase 5.2 and feeds context to intelligenceflowd.

---

## Finding 6: Limitations of Live Validation

### What Could NOT Be Tested

1. **Actual tool execution with injected prefs** — Requires a real Siri/Intelligence query triggered through the UI (voice or typing). Cannot be triggered programmatically from our test harness.

2. **Prompt injection LLM response** — Cannot observe whether the LLM follows injection payloads without an actual Intelligence session.

3. **Screen capture context injection** — intelligencecontextd's screen capture is triggered by user activity patterns, not programmatic triggers.

4. **Private Cloud Compute interaction** — PCC requests only occur during actual Intelligence queries.

### Why These Limitations Exist

intelligenceflowd is strictly on-demand: it starts when launchd routes an XPC message to one of its endpoints, but only processes actual queries when connected by assistantd during a Siri session. Our XPC connections activated the daemon but couldn't trigger the query processing pipeline.

---

## Tools Developed

| Tool | Location | Purpose |
|------|----------|---------|
| `intel_live_validate` | `tools/custom/intelligence-probe/` | Preference injection, persistence testing, domain enumeration |
| `intel_content_inject` | `tools/custom/intelligence-probe/` | Reminder content injection and cleanup |

---

## Sandbox Profile Analysis

Full sandbox analysis saved to `artifacts/intelligence-live-validation/sandbox-analysis.json`.

Key security observations from the intelligenceflowd sandbox (248 lines):

1. **Deny-default** with explicit allows — good baseline
2. **Network outbound TCP allowed** — daemon can make external connections
3. **No dynamic code generation** — JIT/code injection prevented
4. **Contacts access imported** — full contacts.sb module
5. **GPU/ANE access** — can run ML models directly
6. **Model sideload path readable** — `/private/var/db/com.apple.modelcatalog/sideload/`
7. **Sandbox uses v1 compatibility** — not using latest v3 definitions
8. **File extensions issuable** — can grant read/read-write extensions to other processes

---

## Comparison with Phase 6.4 Findings

| Aspect | Phase 6.4 (Static) | Phase 7.3 (Live) | Status |
|--------|-------------------|-------------------|--------|
| Pref injection writable | Confirmed via sandbox | **Confirmed live** | Validated |
| Prefs persist | Assumed | **Confirmed across restart** | Validated |
| Daemon reads prefs | Inferred from sandbox | **cfprefsd serves values** | Validated |
| Reminders accessible | Inferred from mach-lookup | **Created & verified** | Validated |
| Tool execution bypass | Static analysis only | **Cannot test without UI** | Partial |
| 930 tools exposed | Plist analysis | Not exercised | Unvalidated |
| Auto-execute chains | Static analysis | Not exercised | Unvalidated |

---

## Recommendations for Further Research

1. **Manual Siri test** — With injected prefs and payload reminders, manually ask Siri "summarize my reminders" and observe behavior. This requires human interaction.

2. **AppleScript/Shortcuts trigger** — Investigate if Shortcuts can programmatically trigger a Siri query that exercises the full pipeline.

3. **Notes injection** — Test similar payloads via Notes (requires TCC access or AppleScript).

4. **Screen capture injection** — Display injection payloads on screen and trigger screen capture context collection.

5. **DialogEngine suggestion manipulation** — Test if modifying suggestion weights in `com.apple.siri.DialogEngine` affects which intents the pipeline prioritizes.
