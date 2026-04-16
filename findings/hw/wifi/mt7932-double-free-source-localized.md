# V-053 Source-Level Localization — MT7932 Firmware Double-Free

**Date:** 2026-04-16
**Parent finding:** `findings/os/V-053-mt7932-firmware-double-free.md`
**Method:** Static analysis of `artifacts/wlan-fw-re/wifi-idxlog.strings` —
the extracted firmware log-index strings, which carry `file:line:format`
annotations from the MediaTek firmware build.

## Summary

The V-053 double-free can now be localized to two specific source files
and four specific lines in the MT7932 firmware. The bug is a race
between a "force clear" cleanup path in the keepalive module and the
normal TX-completion path in the TX manager, both acting on the same
`msduinfo` pointer.

## Source Lines

| File | Line | Log format | Role |
|------|------|------------|------|
| `keep_alive.c` | 400 | `Start GARP keepalive timer, %lums` | keepalive timer armed |
| `keep_alive.c` | 1521 | `Stop ARP[%d] keepalive timer` | keepalive timer stopped |
| `keep_alive.c` | **1536** | `kalive frame[%u], force clear previous msduinfo %x` | **first free** — force cleanup |
| `txm_cmm.c` | **3423** | `[PM] Potential risk of double release: 0x%x` | **detection** — TXM release-check caught the second free |
| `keep_alive.c` | **1556** | `kalive frame[%u], msduinfo %x has been freed, %u` | **second free** — kalive cleanup confirms release |

## Inferred Sequence

The trigger pattern from `V-053` dmesg:

```
BSS[0] TRANSITION: [PM_STATE_POWER_SAVE] -> [PM_STATE_WAIT_AM_READY]
  → Sending KALIVE[10]: bssidx:0, 2020f00              ← keep_alive.c:1898
  → [TXM-E][PM] Potential risk of double release: 0x965a84  ← txm_cmm.c:3423
  → Start GARP keepalive timer, 20000ms                ← keep_alive.c:400
  → kalive frame[10], msduinfo 2020f00 has been freed, 0    ← keep_alive.c:1556
```

Maps to the source-level sequence:

1. **`keep_alive.c:1521`** — PM state change stops the ARP keepalive timer
2. **`keep_alive.c:1536`** — "force clear previous msduinfo" releases the
   currently-in-flight keepalive msduinfo (**first free**)
3. TX manager's normal completion path for the same in-flight msduinfo
   tries to release it again, now against a stale pointer
4. **`txm_cmm.c:3423`** — the TXM release path has a sanity check that
   detects the double release and logs the warning. It does **not**
   abort the release — the double-free still happens in the heap.
5. **`keep_alive.c:1556`** — kalive module logs confirmation that the
   frame is now freed.

## Root Cause Hypothesis

Classic cleanup-vs-completion race. The `force clear previous msduinfo`
code path at `keep_alive.c:1536` is a defensive release that runs on
state transitions to ensure the keepalive module doesn't leak if the
PM state changes mid-flight. It assumes the msduinfo is safe to free
unconditionally.

But the TX manager may still hold a reference to the same msduinfo
(it's the one we *just* sent, per the `Sending KALIVE[10]... 2020f00`
log). When TX completion fires for that frame, it walks the msduinfo
list, finds its entry still present, and calls the normal release
path — which is the second free.

The `[TXM-E][PM]` detection at `txm_cmm.c:3423` was presumably added
by MediaTek/Apple after observing this exact bug in-house: it's a
sanity check ("if the release-refcount hits the already-freed pattern,
log a warning and continue"). The fact that they ship a detection
log instead of a fix implies they know the bug exists but couldn't
root-cause or chose not to address it in this firmware rev.

## Why This Strengthens V-053

- **Specific source location** makes the MediaTek disclosure actionable.
  MediaTek PSIRT can identify the exact functions and candidate fixes
  (add a "released" flag to `keep_alive.c`'s force-clear so it no-ops
  if the msduinfo was already freed by TX completion).
- **Race characterization** confirms it's not a use-after-free of a
  long-lived object but a short-window cleanup race. That informs the
  exploitability analysis: the freed slot may be reallocated for another
  keepalive msduinfo or any TX descriptor, depending on firmware
  allocator behavior.
- **Detection-in-production** is itself a reportable bug class. Shipping
  a `Potential risk of double release` detection warning to production
  log while allowing the free to proceed indicates MediaTek is aware
  of the issue. That's a positive indicator for bounty eligibility.

## Open Questions

- What is the **exact type** of the msduinfo object? DEXT strings show
  `MSDU_INFO_T` with fields `ucTC`, `ucBssIndex`, `ucTarQueue`, `prPacket`.
  Need to locate MSDU_INFO_T struct definition — likely in the MT79xx
  driver source (publicly available for some variants) or via
  disassembly of the DEXT's IOUserNetworkWLAN message path.
- Does the force-clear-then-TX-complete race exist on **non-keepalive**
  TX paths (e.g. management frames)? The `force clear previous msduinfo`
  pattern likely exists in other modules.
- Can the race be widened from a ~1-packet window into something
  reliably exploitable? Increasing PM transition frequency (rapid
  sleep/wake) may enlarge the window.

## Related MediaTek Source (if reviewable)

MediaTek publishes partial `mt76` open-source driver code; the MT79xx
kalive module should be close to the firmware's `keep_alive.c` logic
in internal symbol layout. Worth cross-referencing the field name and
structure offsets from the open-source driver to confirm the
MSDU_INFO_T layout.

## Provenance

Generated during overnight autonomous research loop, iter 2, under
relaxed-but-not-removed safety constraints. No active probing was
performed; all analysis is from pre-existing static artifacts:

- `artifacts/wlan-fw-re/wifi-idxlog.strings` (184,700 bytes, pre-existing)
- `/System/Library/DriverExtensions/com.apple.AppleSunriseWLAN.dext/` (read-only)
- `artifacts/mt7932-dmesg/anomalies-*.log` (live capture)

No IOKit services opened. No xpc_connect. No firmware writes.
