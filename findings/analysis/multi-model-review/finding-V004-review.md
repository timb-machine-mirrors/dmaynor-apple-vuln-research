# Finding V-004 Review: MT7932 BT Firmware Upload, No Validation
## Date: 2026-03-15

### Consensus Table

| Question | Codex | Gemini | Copilot | Consensus |
|----------|-------|--------|---------|-----------|
| Severity correct? | No -- Low/Medium at most | Yes -- Critical (architectural flaw) | No -- Medium, not Critical/High | DISAGREE (2:1 say overstated) |
| PoC sufficient? | No | No | No | AGREE -- insufficient |
| Would report? | No (hold until MT7932 path RE'd) | Yes (DoS + design flaw reportable now) | No (hold or bundle with BT panic report) | DISAGREE (2:1 say hold) |

### Severity Assessment

**Codex** rates Low/Medium. The analyzed path is `connac3`, not the actual MT7932 `btmtk_ipc_patch_download` path. The chip_state==RESET gate is unproven reachable from userspace. The FLR race is speculative and untested. Conclusion: static concern about missing validation in uncertain code paths.

**Gemini** rates Critical. Argues the complete lack of firmware signature validation is an architectural flaw regardless of current reachability. Notes that if the gate is bypassed (even via a separate vuln), persistent BT chip control follows. Apple awards bounties for design flaws that simplify exploit chains.

**Copilot** rates Medium. Calls it a "promising attack primitive" but not a proven security-boundary break. The MT7932-specific path is unanalyzed, reset-state reachability is unproven, and no concrete security effect has been demonstrated.

### PoC Sufficiency

All three models agree the PoC is insufficient. Common gaps:
- No minimal unprivileged reproducer on stock macOS
- No proof that `functionReset`/`powerCycle` can drive chip into required RESET state
- No evidence from the actual MT7932 path (`btmtk_ipc_patch_download`)
- No logs, crash artifacts, or return codes from real execution
- Missing: privilege model (entitlement/sandbox requirements to open the UserClient)
- Missing: device/OS/build matrix

### Missing Analysis

- **MT7932-specific path:** `btmtk_ipc_patch_download` (the real code path for chip ID 0x7932) is unanalyzed -- all signature-validation claims derive from the `connac3` path
- **Reset-state reachability:** No matrix of which selectors/sequences can force chip_state to 0x9
- **Hardware trust boundary:** Does the MT7932 boot ROM or chip ROM enforce signature validation after DMA transfer? (Codex, Copilot)
- **Post-exploitation impact:** Malicious BT firmware does not automatically mean host compromise; need DART/IOMMU escape analysis (Codex, Gemini)
- **IOMemoryDescriptor limits:** `structInputSize=0xFFFFFFFF` claimed but DriverKit may impose practical constraints (Copilot)
- **Entitlement gating:** Whether sandboxed/unprivileged code can open the BT UserClient (all three)

### Report Recommendation

**Majority: Do not report yet (2:1).** Codex and Copilot recommend holding until the MT7932 path is RE'd and a real reproducer exists. Gemini recommends reporting now, arguing the assertion-crash DoS is already valid and the missing-signature design flaw is reportable even without a full exploit chain.

**Compromise path:** Bundle the firmware-validation concern as supplementary evidence in the already-filed BT DEXT kernel panic report (V-002), and pursue the MT7932 path RE separately.

### Key Disagreements

1. **Severity gap (Critical vs Low/Medium):** Gemini treats missing firmware signatures as inherently Critical regardless of reachability; Codex and Copilot require demonstrated reachability to justify severity above Low/Medium.
2. **Reportability threshold:** Gemini considers design flaws reportable without a full exploit chain; Codex and Copilot require at least one concrete demonstrated impact.
3. **Whether connac3 analysis transfers to MT7932:** Gemini assumes it likely does; Codex and Copilot insist the IPC path may have different validation and must be independently verified.
