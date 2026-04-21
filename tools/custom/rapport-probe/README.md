# rapport-probe

Active recon tool for the rapportd CompanionLink TCP listener on port 49152.

## Scope

- Targets `127.0.0.1:49152` only by default.
- Do **not** run against your own iPhone/iPad/Mac peers — the TXT-record
  identity leaks would show up in Apple diagnostic telemetry.
- Exercises the pre-pairing (SPairWait) state of the CLinkCnx state machine
  without attempting PAKE or pair-verify.

## What it does

1. **greet** — opens a TCP connection and prints the 4-byte greeting
   rapportd sends on accept (`01 00 00 00` on macOS 26.4.1 / rapport v715.2).
2. **enum** — fires one frame per TCP connection for each byte 0x00–0xFF
   (three-byte header, length=0, no payload), then scrapes the rapportd log
   for `Ignoring unhandled frame 0xXX (NAME)` messages and returns the map.
3. **send** — single-shot send of one frame with configurable type and
   length; holds connection open to let rapportd dispatch.

## Usage

```sh
# Must be on the same Mac as the rapportd process you're probing.
python3 rapport_probe.py greet
python3 rapport_probe.py enum
python3 rapport_probe.py send 0x10 0        # SessionStartRequest, len 0
```

## Output format for `enum`

```
0x00    Invalid
0x10    SessionStartRequest
0x11    SessionStartResponse
0x20    FamilyIdentityRequest
...
```

## Related findings

- `findings/os/rapport/rapportd-recon-phase1.md` — binary + entitlements + Mach
  endpoints + ObjC class inventory
- `findings/os/rapport/rapportd-wire-protocol-phase2.md` — TCP handshake, frame
  format, pre-trust reachability proof, TLV8 pair-verify capture

## Safety

- rapportd restarts cleanly via KeepAlive LaunchAgent on crash; single PoC
  crash is recoverable. Do not fuzz with payloads that would inject HID
  events into the local console.
- `sudo` not required. Runs as the unprivileged user.
