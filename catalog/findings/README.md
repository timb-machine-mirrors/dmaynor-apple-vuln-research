# Canonical Finding Records

This directory is the canonical mutable state layer for vulnerability
tracking.

## Rule

If a field changes over time, its authoritative value belongs here,
not in `PROGRESS.md` and not only in summary documents.

## File format

One file per finding:
- `V-001.yaml`
- `V-036.yaml`
- `V-047.yaml`

Use `catalog/findings/_template.yaml` for new records.

## Required fields

- `id`
- `title`
- `status`
- `verification_state`
- `exploitability_state`
- `severity_current`
- `disclosure_state`
- `finding_path`
- `artifact_paths`
- `tool_paths`
- `report_paths`
- `severity_history`

## Non-goals

This layer is not a replacement for detailed writeups.

Technical detail stays in:
- `findings/**`
- `reports/**`
- `artifacts/**`
- `tools/**`

## Migration note

During migration, markdown summaries may still contain stale counts or
stale status snapshots. When that happens, the YAML record in this
directory wins.
