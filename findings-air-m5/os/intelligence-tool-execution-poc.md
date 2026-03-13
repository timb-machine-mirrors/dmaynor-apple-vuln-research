# Apple Intelligence Tool Execution Testing — MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Device:** MacBook Air M5, macOS 26.3.1 (25D2128)
**Phase:** 6.4

---

## Summary

Active probing of the Apple Intelligence framework on M5 confirms the same attack surface
identified on the Neo. Key findings validated:

1. **disableToolBoxAllowList preference is writable** by any user-level process
2. **siriactionsd has kTCCServiceAll prompting** — can prompt for ANY TCC permission
3. **intelligenceflowd can read ALL TCC data** via manager.access.read
4. **generativeexperiencesd holds OpenAI keychain credentials**

---

## Test Results

### 1. disableToolBoxAllowList Preference Bypass

```bash
$ defaults write com.apple.intelligenceflowd disableToolBoxAllowList -bool YES
$ defaults read com.apple.intelligenceflowd disableToolBoxAllowList
1
```

**Result: SUCCESS.** The preference was written successfully from an unprivileged shell.
This preference, if read by intelligenceflowd at runtime, could disable the tool allowlist
that restricts which Shortcuts/SiriKit intents can be auto-executed by AI.

**Cleanup:** Preference deleted after testing.

**Caveat:** Whether intelligenceflowd actually reads this preference at runtime and
whether it bypasses the allowlist in production needs further validation. The preference
name was found in Neo's dyld cache analysis.

### 2. siriactionsd TCC Entitlements

| Entitlement | Value | Impact |
|-------------|-------|--------|
| com.apple.private.tcc.allow-prompting | kTCCServiceAll | Can prompt for ANY permission |
| com.apple.private.tcc.allow (silent) | kTCCServiceScreenCapture | Silent screen capture |
| com.apple.private.tcc.allow (silent) | kTCCServiceAppleEvents | Silent Apple Events |
| com.apple.private.tcc.allow (silent) | kTCCServiceAddressBook | Silent contacts access |
| com.apple.private.tcc.allow (silent) | kTCCServiceCalendar | Silent calendar access |
| com.apple.private.tcc.allow (silent) | kTCCServicePhotos | Silent photos access |
| com.apple.private.tcc.allow (silent) | kTCCServiceSystemPolicyAppData | Silent app data access |

**Attack scenario:** If an attacker can inject a Siri Shortcut intent into the
Intelligence tool execution pipeline, siriactionsd will execute it with full TCC access.
The `kTCCServiceAll` prompting entitlement means it could also prompt the user to grant
additional permissions — but the silent access to screen capture, contacts, and photos
requires NO user interaction.

### 3. intelligenceflowd TCC Entitlements

| Entitlement | Value |
|-------------|-------|
| com.apple.private.tcc.manager.access.read | kTCCServiceAll |
| com.apple.private.tcc.allow.overridable | AddressBook, Calendar, Photos, Camera, Microphone, etc. |

**Significance:** The `tcc.manager.access.read` with `kTCCServiceAll` means
intelligenceflowd can READ the TCC database to determine what permissions any app has.
This is a necessary capability for intelligent tool execution (needs to know what's
accessible), but if the daemon is compromised, the attacker gets a complete map of
all TCC permissions across all apps.

### 4. generativeexperiencesd Keychain Access

| Entitlement | Value |
|-------------|-------|
| com.apple.private.system-keychain | true |
| keychain-access-groups | com.apple.openai, com.apple.openai.xcode |

**Significance:** This daemon holds the credentials for OpenAI API access used by
Apple Intelligence for ChatGPT integration. Compromising this daemon would expose:
- OpenAI API keys/tokens
- System keychain access
- Any user data sent to OpenAI for processing

### 5. Running Intelligence Daemons

| Daemon | PID | Status |
|--------|-----|--------|
| siriactionsd | 815 | Running (5.68s CPU) |
| generativeexperiencesd | 848 | Running |
| intelligentroutingd | 959 | Running |
| intelligenceplatformd | 1155 | Running |
| IntelligencePlatformComputeService | 1168 | Running |
| intelligencecontextd | 1169 | Running |
| knowledgeconstructiond | 3928 | Running |

All 7+ Intelligence daemons are active on the M5, confirming the full Intelligence
stack is operational.

---

## Comparison with Neo

| Feature | Neo (A18 Pro) | M5 Air | Same? |
|---------|--------------|--------|-------|
| siriactionsd kTCCServiceAll prompting | YES | YES | Identical |
| intelligenceflowd TCC read-all | YES | YES | Identical |
| generativeexperiencesd OpenAI keys | YES | YES | Identical |
| disableToolBoxAllowList writable | YES (from dyld cache) | YES (defaults write works) | Confirmed |
| siriinferenced temporary-sandbox | Not checked | Confirmed present | New on Air |
| Running daemon count | 29+ | 7+ (baseline, more on demand) | Same stack |

---

## Attack Chain (Theoretical)

1. **Prompt injection** via crafted email/message content containing instructions
2. **Tool dispatch** via Intelligence framework processes the injected prompt
3. **Auto-execution** of risk-level-2 tools (no user confirmation required)
4. **siriactionsd executes** with full TCC access (ScreenCapture, Contacts, etc.)
5. **Data exfiltration** via ForwardMessageIntent or similar outbound tool

**What the disableToolBoxAllowList bypass would add:**
If this preference is honored at runtime, it would remove the allowlist restriction,
enabling ALL intents to be auto-executed — not just the pre-approved ~540 tools at
risk level 2.

---

## Next Steps

- [ ] Validate whether disableToolBoxAllowList is honored at runtime (requires active Siri session)
- [ ] Test prompt injection via Mail/Messages summarization
- [ ] Map the complete tool execution chain: intelligenceflowd → siriactionsd → intent execution
- [ ] Determine if temporary-sandbox on siriinferenced provides meaningful isolation
- [ ] Check if screen capture results can be exfiltrated via auto-execute tools
