# Apple Intelligence Planner Override Asset Tampering

**Date:** 2026-03-14
**Severity:** Medium (preference tampering), Low-Medium (key exposure)
**Component:** IntelligenceFlow (intelligenceflowd), MobileAsset UAF_IF_PlannerOverrides

## Summary

Investigated Apple Intelligence planner override assets for tampering opportunities. Found that all 6 planner configuration preference keys are writable by unprivileged user, including `sideloadModelPath` and `IFPlannerOverrides.allowListPath` which accept user-controlled filesystem paths. Additionally, AEA archive decryption keys for all planner override assets are shipped in a world-readable XML manifest alongside CDN download URLs.

## Findings

### 1. Preference-Based Planner Configuration (Medium)

All planner override preferences writable via `defaults write com.apple.intelligenceflow`:

| Key | Type | Value Set | Impact |
|-----|------|-----------|--------|
| agenticPlannerEnabled | bool | true | Enables agentic multi-step planning |
| plannerMaxSteps | int | 100 | Expands plan execution depth |
| plannerType | string | "agentic" | Switches planner mode |
| plannerModelOverride | string | arbitrary | May redirect model selection |
| sideloadModelPath | string | user-writable path | Could load tampered model |
| IFPlannerOverrides.allowListPath | string | user-writable path | Could expand allowed utterances |

The user-level preference file (`~/Library/Preferences/com.apple.intelligenceflow.plist`) is read by `intelligenceflowd`, which runs as a LaunchAgent at user level.

### 2. Asset Decryption Keys in Manifest (Low-Medium)

The manifest at `com_apple_MobileAsset_UAF_IF_PlannerOverrides.xml` contains base64 AES decryption keys and CDN URLs for all 3 downloadable asset archives. This enables offline download, decryption, and analysis of planner override assets without any privilege escalation.

### 3. Catalog.db — 1384 Tool-Calling Response Templates

The response generation catalog contains dialog templates for 31 Apple apps covering 7 response types. These templates control what Siri says during tool execution (confirmations, disambiguation, error handling). If the catalog could be tampered, an attacker could alter user-facing dialog to hide malicious actions.

### 4. allowList.trie — NL Router Utterance Control

Binary trie files (5.5-6.2KB) control which user utterances the planner routes to tool-calling vs general inference. If the trie loaded from `IFPlannerOverrides.allowListPath` were replaced with a permissive version, it could expand the attack surface of tool execution.

### 5. 6 Mach Services Exposed

The `intelligenceflowd` daemon exposes 6 Mach services, including `com.apple.intelligenceflow.toolbox` which handles tool-calling dispatch.

## Artifacts

- `/Users/dmaynor/code/apple-vuln-research/artifacts/intelligence-assets/catalog-responses-full.csv` — Full catalog.db export
- `/Users/dmaynor/code/apple-vuln-research/artifacts/intelligence-assets/useCases-en_US-strings.txt` — NL router use cases (English)
- `/Users/dmaynor/code/apple-vuln-research/artifacts/intelligence-assets/useCases-es_US-strings.txt` — NL router use cases (Spanish)
- `/Users/dmaynor/code/apple-vuln-research/artifacts/intelligence-assets/planner-override-tampering-results.md` — Full detailed results
- `/Users/dmaynor/code/apple-vuln-research/tools/custom/intelligence-probe/planner_asset_tamper.sh` — Testing tool

## Next Steps

1. Restart intelligenceflowd and verify if tampered preferences affect runtime behavior
2. Craft modified allowList.trie and test IFPlannerOverrides.allowListPath loading
3. Probe com.apple.intelligenceflow.toolbox Mach service
4. Test denylist notification clearing via `com.apple.siri.uaf.tool_retrieval.denylist`
