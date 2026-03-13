# Apple Intelligence IPC Active Probe Results - MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Device:** MacBook Air M5 (Mac17,3) - Apple M5 (T8142)
**OS:** macOS 26.3.1 (Build 25D2128)
**Phase:** 6.4 - Active IPC Probing
**Tool:** `tools/custom/air-m5-fuzzing/intelligence_probe.c`

---

## Executive Summary

Active probing of 32 Apple Intelligence XPC/Mach endpoints from an unprivileged process (uid=501) reveals that **all 30 Mach ports are reachable via bootstrap_look_up**, but most enforce entitlement checks at connection or message time. One critical exception: **`com.apple.siriactionsd.xpc` returns a structured reply (with `_CodableBody` payload) to an unprivileged caller**. Additionally, `generativeexperiencesd` holds **`com.apple.openai` keychain access group** credentials and has **no dedicated sandbox profile**. The `siriactionsd` daemon holds **`kTCCServiceAll` prompting capability**, making it the most dangerous confused-deputy target in the Intelligence stack.

---

## 1. Service Reachability Matrix

All services run in the user domain (`gui/501/`), not `system/`.

### 1.1 Services That Responded or Did Not Block

| Service Endpoint | Mach | XPC | Reply | Entitlement Block | Notes |
|---|---|---|---|---|---|
| `com.apple.siriactionsd.xpc` | YES | YES | **YES** | NO | **Returns _CodableBody data to unprivileged caller** |
| `com.apple.intelligenceplatform.Sysdiagnose` | YES | YES | no | no | Connection interrupted (no entitlement error) |
| `com.apple.generativeexperiences.summarization` | YES | YES | no | no | Connection interrupted; **killed probe process (signal 138)** |
| `com.apple.generativeexperiences.classification` | YES | YES | no | no | Connection interrupted |
| `com.apple.generativeexperiences.retriever` | YES | YES | no | no | Connection interrupted |
| `com.apple.intelligenceplatform.InferenceSupport` | YES | YES | no | no | Connection invalid (delayed check) |
| `com.apple.intelligenceflow.contextIntelligence` | YES | YES | no | no | Connection invalid |
| `com.apple.generativeexperiences.generativeexperiencessession` | YES | YES | no | no | Connection invalid |

### 1.2 Services That Enforce Entitlement Checks

| Service Endpoint | Block Type |
|---|---|
| `com.apple.intelligenceplatform.Internal` | connection interrupted |
| `com.apple.intelligenceplatform.Feedback` | connection interrupted |
| `com.apple.intelligenceplatform.EventLog` | connection interrupted |
| `com.apple.intelligenceplatform.Knosis` | connection interrupted |
| `com.apple.intelligenceplatform.KGSimulation` | connection interrupted |
| `com.apple.intelligenceplatform.AssetRegistry` | connection interrupted |
| `com.apple.intelligenceplatform.Lighthouse` | connection invalid |
| `com.apple.intelligenceplatform.EntityResolution` | connection invalid |
| `com.apple.generativeexperiences.availability.internal` | connection invalid |
| `com.apple.generativeexperiences.corefollowup` | connection invalid |
| `com.apple.generativeexperiences.FailureTracking` | connection interrupted |
| `com.apple.generativeexperiences.sysdiagnose` | connection invalid |
| `com.apple.generativeexperiences.availabilityService` | connection invalid |
| `com.apple.generativeexperiences.ExternalPartnerCredentialStorage` | connection invalid |
| `com.apple.siri.VoiceShortcuts.xpc` | connection interrupted |
| `com.apple.intelligenceflow.context` | connection invalid |
| `com.apple.intelligenceflow.uiContext` | connection invalid |
| `com.apple.intelligentroutingd.xpc.media` | connection interrupted |
| `com.apple.siriinferenced` | connection interrupted |
| `com.apple.siriinferenced.remembers` | connection interrupted |
| `com.apple.sirisuggestions` | connection interrupted |
| `com.apple.siriinferenced.signals` | connection interrupted |
| `com.apple.intelligenceflowd` | connection invalid |

### 1.3 Unreachable (No Mach Port)

| Service | Notes |
|---|---|
| `com.apple.uiintelligencesupport.agent` | Non-launching, no bootstrap port |
| `com.apple.intelligenceflowd` | Not bootstrapped at probe time (active count=0) |

---

## 2. Critical Finding: siriactionsd Accepts Unprivileged XPC Messages

**Impact: HIGH**

`com.apple.siriactionsd.xpc` is the **only** Intelligence service endpoint that returned a structured `_CodableBody` reply to our unprivileged probe. The reply contained a 212-byte binary payload, suggesting the service processed the message and returned a coded error response rather than dropping the connection.

**Why this matters:**

siriactionsd holds extreme entitlements:
```
com.apple.private.tcc.allow:
  - kTCCServiceAddressBook
  - kTCCServiceAppleEvents
  - kTCCServiceCalendar
  - kTCCServiceMediaLibrary
  - kTCCServicePhotos
  - kTCCServiceScreenCapture
  - kTCCServiceSystemPolicyAppData

com.apple.private.tcc.allow-prompting:
  - kTCCServiceAll          <-- Can prompt for ANY TCC service
```

Additional high-value entitlements:
- `com.apple.frontboard.launchapplications` -- can launch arbitrary apps
- `com.apple.developer.homekit` + `com.apple.homekit.private-spi-access` -- HomeKit control
- `com.apple.CommCenter.fine-grained` -- cellular data/preferences write
- `com.apple.developer.icloud-services` -- CloudKit/CloudDocuments access
- `com.apple.fileprovider.acl-write` -- file provider ACL modification
- `com.apple.intents.extension.discovery` -- discovers Siri intent extensions
- `lsopen`, `appleevent-send`, `job-creation` -- sandbox allows process launch

**Confused Deputy Risk:** If a crafted XPC message can invoke a Shortcut action, the caller would inherit siriactionsd's TCC grants (Contacts, Calendar, Photos, Screen Capture, Media Library, App Data) without user consent prompts.

**Next Steps:**
1. Reverse-engineer the `_CodableBody` protocol to craft valid action requests
2. Test whether Shortcut invocation bypasses TCC prompting
3. Test AppleEvent forwarding through siriactionsd

---

## 3. Critical Finding: generativeexperiencesd OpenAI Keychain Access

**Impact: HIGH**

```
keychain-access-groups:
  - com.apple.openai
  - com.apple.openai.xcode
```

Additionally:
- `com.apple.private.system-keychain` -- system keychain access
- `com.apple.private.security.storage.AppleIntelligencePlatform`
- `com.apple.private.security.storage.MobileAssetGenerativeModels`
- `com.apple.accounts.appleaccount.fullaccess` -- full Apple Account access
- `com.apple.private.accounts.allaccounts` -- access to all accounts

The `ExternalPartnerCredentialStorage` endpoint (entitlement-blocked, but exists) confirms this daemon manages third-party AI provider credentials. The `com.apple.openai` keychain group likely stores the ChatGPT integration API keys/tokens.

**No Sandbox Profile:** There is **no** `/System/Library/Sandbox/Profiles/com.apple.generativeexperiencesd.sb` file. This daemon may run with a weaker or inherited sandbox.

**Keychain Probe Result:**
```
$ security find-generic-password -s "com.apple.generativeexperiencesd"
security: SecKeychainSearchCopyNext: The specified item could not be found in the keychain.
```
Items are likely stored under the `com.apple.openai` access group, not indexed by the daemon's service name.

---

## 4. Critical Finding: summarization Endpoint Kills Probe Process

**Impact: MEDIUM (potential for exploitation)**

The `com.apple.generativeexperiences.summarization` endpoint terminated our probe process with signal 138 (SIGBUS) upon connection attempt. This could indicate:
- An aggressive guard/crash-on-invalid-client mechanism
- A memory-mapped IPC path that fails when the client lacks proper setup
- A potential crash-oracle for brute-forcing valid message formats

---

## 5. Sandbox Analysis

### 5.1 Daemons WITH Sandbox Profiles

| Daemon | Sandbox Profile |
|---|---|
| intelligenceplatformd | `com.apple.intelligenceplatformd.sb` |
| intelligenceflowd | `com.apple.intelligenceflow.intelligenceflowd.sb` |
| intelligencecontextd | `com.apple.intelligenceflow.intelligencecontextd.sb` |
| intelligencetasksd | `com.apple.intelligencetasksd.sb` |
| intelligentroutingd | `com.apple.intelligentroutingd.sb` |
| callintelligenced | `com.apple.callintelligenced.sb` |
| siriactionsd | `com.apple.siriactionsd.sb` |
| siriinferenced | `com.apple.siriinferenced.sb` |
| IntelligencePlatformComputeService | `com.apple.intelligenceplatform.IntelligencePlatformComputeService.sb` |

### 5.2 Daemons WITHOUT Sandbox Profiles

| Daemon | Notes |
|---|---|
| **generativeexperiencesd** | Holds OpenAI keychain, system keychain access, full Apple Account access |
| suggestd | 37+ endpoints, extensive Personalization Portrait access |

### 5.3 Key Sandbox Observations

**intelligenceflowd sandbox** allows:
- Read of `com.apple.siri.generativeassistantsettings` (ChatGPT settings)
- Read from ModelCatalog sideload path: `/private/var/db/com.apple.modelcatalog/sideload/`
- Full GPU access (AGX, ANE, IOAccelDevice)
- Mach lookup to `com.apple.intelligenceplatform.View`, `com.apple.coreduetd.people`, `com.apple.parsecd`

**siriactionsd sandbox** allows:
- `appleevent-send` -- can send AppleEvents to other processes
- `lsopen` -- can open URLs/files
- `job-creation` -- can create launchd jobs
- Mach lookup to 65+ services including `com.apple.tccd.system`, `com.apple.securityd`, `com.apple.photos.service`, `com.apple.contactsd`, `com.apple.calaccessd`, `com.apple.homed.xpc`, `com.apple.medialibraryd.xpc`

**intelligenceplatformd sandbox** allows:
- ANE (Apple Neural Engine) direct access
- Full GPU access
- Write to `com.apple.intelligenceplatform` preferences
- Mach lookup to `com.apple.appleneuralengine`, `com.apple.biome.access.*`, `com.apple.coreduetd.people`

---

## 6. XPC Service Bundles

| Bundle | Location |
|---|---|
| IntelligencePlatformComputeService.xpc | `IntelligencePlatformCompute.framework/XPCServices/` |
| IntelligenceFlowAppIntentsExtension.appex | `/System/Library/ExtensionKit/Extensions/` |
| IntelligencePlatformDataActionsAppIntentsExtension.appex | `/System/Library/ExtensionKit/Extensions/` |

The ComputeService XPC has entitlements for `com.apple.intelligenceplatform.Internal`, `com.apple.intelligenceplatform.Coordination`, `com.apple.intelligenceplatform.EventLog`, `com.apple.linkd.transcript.privileged`, and ANE access.

---

## 7. disableToolBoxAllowList Preference

No results found in either:
- `defaults read com.apple.intelligenceplatformd` (domain empty/nonexistent)
- `strings` search of `dyld_shared_cache_arm64e` for "disableToolBoxAllowList"

The preference key was not found in the dyld shared cache, suggesting it may have been renamed, removed, or is only present in internal/seed builds.

---

## 8. Actionable Attack Surface Summary

### Tier 1 - Immediately Explorable

| Target | Why | Risk |
|---|---|---|
| `siriactionsd.xpc` | Accepts messages from unprivileged; holds kTCCServiceAll prompting + 7 auto-granted TCC services | Confused deputy: TCC bypass, arbitrary app launch, HomeKit control |
| `generativeexperiencesd` (no sandbox) | OpenAI keychain access, system keychain, no sandbox profile | Credential theft, token extraction if memory corruption found |

### Tier 2 - Requires Further Research

| Target | Why | Risk |
|---|---|---|
| `summarization` endpoint | Kills connecting process -- unusual behavior suggests fragile IPC path | Crash oracle, potential memory corruption |
| `classification` / `retriever` endpoints | Accept connections without entitlement blocks | May accept crafted inference requests |
| `intelligenceplatform.Sysdiagnose` | Accepts connections without entitlement block | May leak diagnostic data |
| `IntelligencePlatformComputeService.xpc` | Direct ANE/GPU access, privileged entitlements | Model execution hijacking |

### Tier 3 - Entitlement-Gated (Requires Privilege Escalation First)

| Target | Why | Risk |
|---|---|---|
| `intelligenceplatform.Knosis` | Knowledge graph read/write | User knowledge exfiltration |
| `ExternalPartnerCredentialStorage` | OpenAI/ChatGPT tokens | API key theft |
| `intelligenceflow.context` | Screen content, UI context | Surveillance |
| `intelligenceflowd` | Orchestrator with kTCCServiceAll read | Full TCC database dump |

---

## 9. Recommended Next Steps

1. **Reverse-engineer siriactionsd XPC protocol**: Decode the `_CodableBody` response format; craft messages that invoke Shortcut actions through the unguarded `siriactionsd.xpc` endpoint.
2. **Test siriactionsd TCC confused deputy**: Attempt to trigger Contacts/Photos/Calendar access through crafted XPC action requests.
3. **Probe generativeexperiencesd memory**: Since it has no sandbox, any memory corruption (heap overflow in model loading, format string in prompt processing) gives direct keychain access.
4. **Investigate summarization crash**: Determine why the endpoint kills the connecting process -- this is atypical and may indicate exploitable behavior.
5. **Check ModelCatalog sideload path**: The `intelligenceflowd` sandbox allows reads from `/private/var/db/com.apple.modelcatalog/sideload/` -- test if writing to this path (if writable) can inject a malicious model.
6. **Keychain extraction**: Attempt `security find-generic-password -a "com.apple.openai"` and variations to locate ChatGPT integration tokens.
