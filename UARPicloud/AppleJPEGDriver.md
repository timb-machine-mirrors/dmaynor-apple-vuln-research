Full picture now. Let me work through the significant findings in priority order.

---

**1. SIP + Authenticated Root enabled — world-writable permissions are moot for direct replacement**

The 777/666 permissions on the Preboot firmware files are real but the threat model changes. Authenticated Root means the SSV seal prevents modification even as root via normal filesystem writes. The permissions are either a vestigial misconfiguration or relevant only through the UARP pipeline itself — not direct file replacement.

**2. im4m manifest diff — this is technically the most precise finding**

The differences are single-byte flag flips on specific Image4 tags:

| Tag | Production | Dev | Insecure |
|-----|-----------|-----|---------|
| `CPRO` (chip production) | `01ff` | `0100` | `0100` |
| `CSEC` (chip security) | `01ff` | `01ff` | `0100` |
| `EPRO` (effective production) | `01ff` | `0100` | `0100` |
| `ESEC` (effective security) | `01ff` | `01ff` | `0100` |

`ff` = enforcement required. `00` = not enforced.

Dev relaxes production silicon requirements but keeps security enforcement. Insecure drops both. Each manifest has a unique `srvn` (server nonce) — they're independently signed, not derived from each other.

**3. uarphidd VendorID watch list**

```
VendorID 1452  = Apple (0x05AC)
VendorID 10507 = Beats by Dre (0x290B)
```

HID matching is narrow and explicit. The HID surface is limited to these two vendors on usage page 0xFF00.

**4. standaloneCommandListener — unexplored Mach service**

```
"com.apple.accessoryupdater.uarp.standaloneCommandListener"
```

accessoryupdaterd exposes 7 Mach services total. `standaloneCommandListener` is the only one that implies out-of-band command injection — it's not part of the normal observer/transport/personalization flow. Worth probing directly.

**5. DASActivities — pre-populated binary plist data**

Three services have serialized state before any accessory was paired:
- `com.apple.uarpupdaterservice.display`
- `com.apple.UARPUpdaterServiceLegacyAudio`
- `com.apple.UARPUpdaterServiceUSBPD`

These are binary plists. Decode them:

```bash
sudo python3 << 'PYEOF'
import plistlib, subprocess, tempfile, os

DB = "/private/var/db/accessoryupdater/Library/Preferences/com.apple.uarp.database.plist"

with open(DB, 'rb') as f:
    top = plistlib.load(f)

activities = top.get('DASActivities', {})
for svc, blob in activities.items():
    print(f"\n{'='*60}")
    print(f"Service: {svc}")
    try:
        inner = plistlib.loads(bytes(blob))
        import json
        print(json.dumps(inner, default=str, indent=2))
    except Exception as e:
        print(f"  raw ({len(blob)} bytes): {bytes(blob)[:64].hex()}")
        print(f"  parse error: {e}")
PYEOF
```

**6. The hash file is self-referential**

```
/tmp/.BBE72B41...  contains the string "BBE72B41..."\n
```

The filename is the SHA256 of some artifact and the file contains that hash as ASCII. It's a marker/lock file — likely written by a daemon to signal that some first-boot task completed. The content is its own name. Probably written by the Centauri initialization path.

**7. `115 components` in ftab — the P/R/S/C/W series are new**

| Series | Count | Size range | Likely purpose |
|--------|-------|-----------|----------------|
| P002-P031 | 30 | ~280-410KB | PHY calibration per regulatory domain |
| R000-R026 | 27 | ~18-26KB | RF calibration tables |
| S000-S003 | 4 | ~2.5-2.7KB | Slot configs |
| C000-C012 | 19 | ~3-6KB | Certificate/crypto objects |
| W000-W001 | 2 | ~3.3KB | Unknown |
| `2ftb` | 1 | 592 bytes | Secondary table header |
| `ccaf` | 1 | 32 bytes | Auth footer/checksum |
| `bver` | 1 | 66 bytes | Build version string |

**Next steps — two tracks:**

```bash
# Track 1: decode DASActivities (above)

# Track 2: probe standaloneCommandListener
# First find out what's listening
sudo lsof -c accessoryupdaterd | grep -i "mach\|pipe\|unix"

# Bootstrap the Mach service name to get port
python3 << 'PYEOF'
import subprocess
result = subprocess.run(
    ['launchctl', 'print', 'system/com.apple.accessoryupdaterd'],
    capture_output=True, text=True
)
print(result.stdout)
PYEOF

# Track 3: read bver — 66 bytes is a version string
python3 << 'PYEOF'
import struct

with open('/tmp/FTABHarvest/centauri-symlink-ftab.bin', 'rb') as f:
    data = f.read()

# bver at offset 0x1900CBC, size 66
offset = 0x1900CBC
chunk = data[offset:offset+66]
print(f"bver raw: {chunk.hex()}")
print(f"bver ascii: {chunk}")
try:
    print(f"bver string: {chunk.decode('utf-8', errors='replace')}")
except:
    pass
PYEOF
```
