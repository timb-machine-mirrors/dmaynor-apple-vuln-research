# intelligenceplatformd Network Exfiltration Path Analysis
## Date: 2026-03-14
## Severity: HIGH (architectural risk)

## Summary

intelligenceplatformd combines unrestricted outbound network access `(remote ip)`, massive data access (contacts, calendar, location, photos, 41 Biome behavioral streams, 50.7MB globalKnowledge.db), and no user-visible network monitoring. Apple's own rdar://149009042 acknowledges the network rule is overpermissive but the fix has NOT shipped as of macOS 26.2 (25D2140).

## Key Findings

### 1. rdar://149009042 Remains UNFIXED
- `(remote ip)` rule still present in sandbox profile
- Comment: "Clean this up after Sports Action is moved to its own appExtension"
- Build 25D2140 (March 7, 2026) — 8+ months since radar likely filed
- Allows TCP/UDP/ICMP/raw to ANY IP on ANY port

### 2. Data Access Scope
- **TCC-overridable:** Contacts, Calendar, Location, Photos, HomeKit
- **41 Biome streams:** Location history, app usage, health data, financial transactions, social interactions, device state, workout routes, media consumption
- **globalKnowledge.db:** 50.7MB aggregated behavioral profile
- **CoreDuet people interaction data**
- **11 Mach services for IPC** (Biome, Parsec, Photos, Location, etc.)

### 3. Attack Surface Into the Daemon
- 15 IOKit UserClient classes (AGX GPU 8 classes + ANE 2 classes + IOSurface + KeyStore + 4 others)
- AppIntents/DataActions extension hosting (loads third-party code)
- Biome event stream subscriptions
- Asset/model loading pipeline
- 11+ Mach service IPC endpoints

### 4. No Defensive Monitoring
- No user-visible network indicator when daemon connects
- No content filter installed by default
- macOS Application Firewall off by default
- No certificate pinning observed in binary
- No destination allowlisting — any IP reachable

## Exfiltration Chain Assessment

If an attacker achieves code execution in intelligenceplatformd:

1. **Entry vectors:** IOKit memory corruption (15 UserClient classes, GPU/ANE historically vulnerable), malicious AppIntents extension, Mach IPC abuse, model/asset poisoning
2. **Data harvest:** 41 Biome streams + contacts + calendar + location + photos + globalKnowledge.db
3. **Exfiltration:** TCP/UDP/ICMP to any IP, no user-visible indicator, no content filter
4. **Stealth:** Daemon runs as system LaunchAgent, network activity indistinguishable from legitimate Intelligence operations

## Cross-Platform Relevance
- intelligenceplatformd exists on all Apple Intelligence devices (iPhone 16+, iPad, Mac)
- iOS sandbox may be tighter but Biome access is platform-independent
- The `(remote ip)` rule may be macOS-specific (iOS typically uses `(remote tcp)`)

## Artifacts
- `artifacts/intelligence-network/network-exfiltration-analysis.md` — Full detailed analysis
- `artifacts/intelligence-network/com.apple.intelligenceplatformd.sb` — Sandbox profile copy
- `artifacts/intelligence-network/intelligenceplatformd-entitlements.plist` — Binary entitlements
