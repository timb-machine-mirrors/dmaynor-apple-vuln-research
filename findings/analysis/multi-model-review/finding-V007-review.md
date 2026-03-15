# Finding V-007 Review: mediaremoted Report-Only Sandbox
## Date: 2026-03-15

### Consensus Table

| Question | Codex | Gemini | Copilot | Consensus |
|----------|-------|--------|---------|-----------|
| Severity correct? | No -- Informational/Low | Mixed -- Low to High depending on sub-finding | No -- Low/Informational | DISAGREE (nuanced) |
| PoC sufficient? | No | No | No | AGREE -- insufficient |
| Would report? | No | Partial (sandbox only) | No | AGREE -- do not report yet (majority) |

### Severity Assessment

**Codex** rates Informational to Low across the board. `MRMediaRemoteSendCommand` acceptance does not prove unauthorized state change -- media control from the logged-in user may be intended behavior. Passive monitoring registration succeeded but captured 0 notifications and no metadata. `SetCanBeNowPlayingApplication` returned success but no UI spoofing was demonstrated. Report-only sandbox is not a vulnerability without code execution in the daemon.

**Gemini** provides tiered ratings:
- Media commands/now-playing registration: Low (likely intended behavior unless TCC bypass proven)
- Passive monitoring privacy leak: Medium IF it bypasses the "Media & Apple Music" TCC prompt
- Report-only sandbox on a root daemon: High as a hardening bypass -- turns any memory corruption into full system compromise

**Copilot** rates Low/Informational. Notes the finding shows "promising architecture" but no proven security-boundary break. Same-user, same-session media control may be by design. The report-only sandbox is concerning but requires a separate code-execution vulnerability to be exploitable.

### PoC Sufficiency

All three agree the PoC is insufficient. The probe shows API acceptance but not impact. Missing:
- **Active playback test:** Reproduce with music playing to confirm actual metadata leak (track title, artist, artwork)
- **Post-condition verification:** Show Like/Dislike/Bookmark actually changed state in Music.app or another target
- **Sandboxed app test:** Prove a sandboxed app with no TCC permissions can still leak now-playing info (Gemini)
- **Sandbox enforcement proof:** If claiming report-only sandbox, demonstrate `mediaremoted` can write to a sensitive path like `/Library/LaunchDaemons/` that a real sandbox would block (Gemini)
- **UI spoofing demo:** Show fake now-playing registration surfaces attacker-controlled metadata in a trusted UI surface
- **Environment details:** macOS build, SIP state, user type, exact app tested

### Missing Analysis

- **Threat model:** Same-user/same-session vs cross-user/background/sandboxed-app behavior (all three)
- **Security boundary definition:** What specific policy is bypassed? Entitlement gate, TCC, app isolation, lock-screen/session isolation? (Codex, Copilot)
- **TCC interaction:** Does `mediaremoted` check for Music/Apple Music TCC permissions before returning metadata? (Gemini)
- **Cross-user leakage:** Can UID 501 see or control media of a different logged-in user? Would significantly elevate severity (Gemini)
- **Sandbox provenance:** Is the report-only sandbox hardcoded in the `.sb` profile or an artifact of SIP-disabled research machine? (Gemini)
- **Entitlement spoofing:** Can an unprivileged process trick the daemon into thinking it has `com.apple.nowplaying.entitlement`? (Gemini)
- **Framework exposure:** Is MediaRemote.framework intentionally available to third-party apps or just private-but-loadable? (Codex)
- **Causality gap:** Async "accepted" return is not evidence of action -- need post-condition checks (Codex)

### Report Recommendation

**Majority: Do not report yet (2:1 against, with Gemini partial).** Codex and Copilot say the finding lacks a clear security boundary bypass. Gemini recommends reporting the report-only sandbox as a standalone hardening bypass IF it can be empirically proven on a default macOS installation, but agrees the media command/notification findings are not ready.

**Priority next steps:**
1. Verify sandbox profile is report-only on stock SIP-enabled macOS (not a research-machine artifact)
2. Test with active music playback to confirm metadata leak
3. Test from a sandboxed app to prove TCC bypass
4. Verify cross-user media control/leak

### Key Disagreements

1. **Report-only sandbox significance:** Gemini considers a root daemon with unenforced sandbox a High finding on its own; Codex and Copilot consider it Informational without a paired code-execution vulnerability.
2. **Media control as intended behavior:** Codex strongly argues same-session media control may be by design; Gemini leaves open the possibility it bypasses TCC if proven; Copilot agrees with Codex.
3. **TCC bypass potential:** Gemini sees real potential for a privacy vulnerability if metadata is accessible without TCC prompt; Codex and Copilot require this to be demonstrated before rating above Informational.
