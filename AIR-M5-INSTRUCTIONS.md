# MacBook Air M5 — Enumeration Instructions

## Quick Start

```bash
# 1. Clone the repo
git clone git@github.com:dmaynor/apple-vuln-research.git
cd apple-vuln-research

# 2. Run the enumeration script
./scripts/air-m5-enumerate.sh

# 3. Commit and push results
git add artifacts/air-m5-baseline/
git commit -m "Air M5 baseline enumeration data"
git push
```

## Or let Claude do it all

```bash
cd apple-vuln-research
claude -p "Run ./scripts/air-m5-enumerate.sh, review the output, then commit and push the results in artifacts/air-m5-baseline/" --allowedTools "Bash,Read,Write"
```

## What it collects

| File | Contents |
|------|----------|
| hw-info.txt | Chip, RAM, OS version |
| kexts.txt | Loaded kernel extensions |
| kext-paths.txt | All installed kext paths |
| ioreg-full.txt | Complete IORegistry dump |
| userclient-access.txt | DEXTs with allow-any-userclient-access |
| dext-entitlements.txt | All DEXT entitlements (codesign) |
| firmware-inventory.txt | Firmware file paths |
| iouser-services.txt | IOUserService instances (BT comparison) |
| peripherals.txt | BT/WiFi/NVMe details |
| bt-controller.txt | Bluetooth HCI controller IORegistry |
| bt-ioreg.txt | All Bluetooth-related IORegistry entries |
| iokit-classes.txt | IOKit class frequency |
| summary.txt | Quick stats |

## Key question we're answering

Does the M5 Air have the same `AppleSunriseBluetooth` DEXT with `allow-any-userclient-access=true`
and `IOUserService` (no client entitlement check) that we found on the A18 Pro Neo?

If yes → the BT bugs we found likely affect both (and probably iPhone 16 Pro too).
