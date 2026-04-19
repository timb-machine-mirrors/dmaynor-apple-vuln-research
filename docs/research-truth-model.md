# Research Truth Model

## Purpose

This document separates **canonical truth**, **narrative progress**, and
**synthesis** so that the repository no longer relies on `PROGRESS.md` as
both a journal and the source of current state.

## The Rule

**One mutable fact has one owner.**

A finding's current status, severity, exploitability, verification state,
disclosure state, and evidence pointers must live in exactly one canonical
record.

Narrative files may reference that record, but they must not redefine the
current state.

## Repository Planes

### 1. Canonical facts
Location:
- `catalog/findings/*.yaml`

Each finding gets one canonical record keyed by stable ID (`V-###`).
This is the only place where mutable status fields are authoritative.

### 2. Narrative / operator log
Location:
- `PROGRESS.md`
- `RESEARCH_STATE.md`

These files answer:
- what happened today?
- what changed?
- what is next?

They are journals, not the canonical source of truth.

### 3. Technical argument and evidence
Location:
- `findings/**/*.md`
- `artifacts/**`
- `tools/**`
- `reports/**`

These files contain the detailed reasoning, experiments, proof material,
PoCs, logs, and disclosure-ready drafts.

### 4. Synthesis
Location:
- `findings/analysis/vulnerability-catalog.md`
- `findings/analysis/attack-chain-synthesis.md`
- `findings/analysis/final-research-summary.md`

These files are derived views. They summarize and organize the campaign,
but they should not be the only place where state changes are tracked.

## Required State Separation

Every canonical finding record must keep the following independent fields:

- `verification_state`
  - `hypothesis`
  - `loop_confirmed`
  - `manually_verified`
  - `reproduced`
  - `independently_reproduced`

- `exploitability_state`
  - `surface_only`
  - `primitive_confirmed`
  - `chainable`
  - `end_to_end_confirmed`
  - `report_ready`

- `disclosure_state`
  - `internal`
  - `candidate`
  - `drafted`
  - `reported`
  - `patched`
  - `public`

A finding can be highly verified but not end-to-end exploitable, or
exploit-ready but not yet formally disclosed. These are distinct axes.

## Severity Ownership

`severity_current` is canonical in the YAML record.

If a severity changes:
1. update the canonical finding record
2. append a severity-history entry there
3. then update summaries or journals that mention the change

Do not move severity first in summary documents.

## Evidence Ownership

Canonical findings should point to evidence; they should not inline it.

Preferred fields:
- `finding_path`
- `report_paths`
- `artifact_paths`
- `tool_paths`

These paths should be stable and immutable once referenced.

## Allowed vs Disallowed Edits

### Allowed in `PROGRESS.md`
- timeline entries
- what was tested
- what changed
- what was learned
- references to finding IDs

### Not allowed in `PROGRESS.md` as the only source of truth
- authoritative vulnerability counts
- authoritative current severity
- authoritative current verification state
- authoritative disclosure status

If those values appear in `PROGRESS.md`, they must be treated as a journal
snapshot and remain subordinate to the canonical finding record.

## Migration Strategy

### Phase 1 — seed active findings
Create canonical YAML records for:
- findings with `V-###`
- anything already reported
- anything with a PoC
- anything with severity churn

### Phase 2 — make summaries secondary
Update synthesis docs so they explicitly describe themselves as summary
views over canonical records.

### Phase 3 — generate counts
Generate severity counts, verification counts, and disclosure counts from
`catalog/findings/*.yaml` instead of maintaining them manually.

## Failure Mode This Prevents

Without this split, the repo can drift into multiple competing truths:
- `PROGRESS.md` says one severity
- the markdown catalog says another
- the report draft says a third

This model prevents that by giving mutable state exactly one home.

## Minimal Operator Workflow

When a finding changes:
1. update `catalog/findings/V-###.yaml`
2. append evidence/report links there
3. reference the ID in `PROGRESS.md`
4. refresh summary docs later

That order keeps the journal from becoming canonical by accident.
