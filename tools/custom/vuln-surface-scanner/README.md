# vuln_surface_scan — Unified Vulnerability Surface Scanner

Enumerates all security-relevant attack surface on macOS in one shot, producing
structured JSON output designed for cross-version diffing.

## Sections Scanned

| Section | What It Does |
|---------|-------------|
| **iokit** | Opens every IOKit service class (blocklist enforced), reports open/gated/failed |
| **sysctls** | Tests 18 security-relevant sysctls for unprivileged writability |
| **mach** | Probes 24 Mach services for unprivileged reachability via bootstrap_look_up |
| **sandbox** | Audits all .sb profiles for report-only mode, commented deny-default, dangerous flags |
| **binaries** | SHA256 + entitlement extraction on 18 key security binaries |
| **kexts** | Full loaded kext inventory with versions and sizes |
| **launch** | All LaunchDaemons/Agents with Mach service endpoint extraction |

## Build

```sh
clang -framework Foundation -framework IOKit -framework Security \
      -framework ServiceManagement -O2 -fobjc-arc \
      -o vuln_surface_scan vuln_surface_scan.m
```

## Usage

```sh
# Full scan, JSON to stdout
./vuln_surface_scan

# Save to file with human-readable summary
./vuln_surface_scan --output scan.json --summary

# Single section only
./vuln_surface_scan --section iokit

# Diff against a previous scan
./vuln_surface_scan --output new.json --diff old.json

# Help
./vuln_surface_scan --help
```

## Diff Mode

Pass `--diff old.json` to compare against a previous scan. The output JSON will
include a `diff` key with `added`, `removed`, and `changed` entries for IOKit
services, sysctls, sandbox profiles, kexts, and binary hashes.

## Safety

The IOKit scanner enforces the project blocklist — it will NOT open:
- AppleSunriseBluetooth / AppleBluetoothModule (kernel panic risk)
- AppleMobileFileIntegrity (TXM panic risk)
- Any service matching *Sunrise*Bluetooth*, *HCI_IPC*, *AMFI*

## Output Format

612KB JSON with 8 top-level sections. Each section includes a `stats` summary
and detailed per-item results. Designed for `jq` queries and Python analysis.
