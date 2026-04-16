# mt7932-dmesg-tap

Streams macOS `dmesg` and filters MediaTek MT7932 firmware/driver messages
from the AppleSunriseWLAN / AppleSunriseBluetooth DEXTs into structured
artifacts for offline analysis.

## Why

The MT7932 firmware ships with extensive debug logging left enabled in
production. Messages include:

- `CMD_ID:0xXX SECBUF:1 SEQ:NN LEN:L FID:F ECID:0xEE option:O` — every
  firmware command the driver sends, with sequence number, secure-buffer
  flag, length, and opaque option byte
- `BSS[0] TRANSITION: [PM_STATE_X] -> [PM_STATE_Y]` — power management
  state machine transitions
- `WAKE UP FROM DSLP (cnt N)` — deep-sleep wake counter
- `_whPwrCtrlDoDmashdlRsetflow reset done` — DMA scheduler resets
- `[TXM-E][PM] Potential risk of double release: 0xXXXX` — firmware heap
  self-diagnostics (this is how V-053 was caught)
- COEX reports, SmartCCA state, RCPI per-antenna, link quality, skb tracker

This is effectively a live debug port into the WiFi chip, accessible without
root (dmesg itself is privileged on macOS 26, so the tap requires sudo to
*read*, but the firmware does not gate what it logs).

## Output files

All written under `artifacts/mt7932-dmesg/`:

- `raw-<ts>.log` — unmodified dmesg lines matching the include filter
- `parsed-<ts>.jsonl` — one JSON event per line, structured by type
- `anomalies-<ts>.log` — human-readable anomaly records (also on stdout)
- `session-stats.json` — rolling summary updated every 10 s

### Parsed event schema

```json
{
  "ts": "2026-04-16T02:59:41.481973+00:00",
  "raw": "[  304.774091]: ... CMD_ID:0x7e SECBUF:1 SEQ:NN ...",
  "source": "fw" | "drv",
  "level": "I" | "E" | "W" | "D",
  "type": "fw_cmd" | "fw_pm_transition" | "fw_dslp_wake" |
          "fw_double_free" | "fw_fabric_coredump" | "fw_dma_reset" |
          "fw_smartcca" | "fw_coex" | "drv_tx_cmd" | "drv_link_quality" |
          "drv_perf" | "drv_per" | "drv_perf_nan" | "drv_ipv6" |
          "drv_skb_rx" | "drv_skb_tx" | "unknown",
  "data": { ... type-specific fields ... }
}
```

## Anomaly detection

Flagged as anomalies (written to `anomalies-<ts>.log` + stdout):

- **FW CMD sequence gaps** — gap > 5 in the per-firmware SEQ counter.
  False positives are expected (the tap misses CMD lines while dmesg is
  being polled); the useful signal is unusually *large* gaps during
  specific host activity.
- **`fw_double_free`** — any "double release" / "double free" text from
  the firmware. This is how V-053 was originally observed.
- **`fw_fabric_coredump`** — fabric error → coredump triggers.
- **Driver errors** — any `drv.E[...]` line.

## Usage

```bash
sudo python3 tools/custom/mt7932-dmesg-tap/mt7932_tap.py
# or bound duration:
sudo python3 tools/custom/mt7932-dmesg-tap/mt7932_tap.py --duration 600
```

Typical deployment in a tmux session so it survives terminal closes:

```bash
tmux new-session -d -s mt7932-tap \
  "sudo python3 tools/custom/mt7932-dmesg-tap/mt7932_tap.py 2>&1 | \
   tee artifacts/mt7932-dmesg/console.log"
```

## Known CMD_ID dictionary

| ID     | Best-guess name   | Source of guess                 |
|--------|-------------------|---------------------------------|
| 0x7e   | PERF_REPORT       | paired with `drv_perf` / TP report |
| 0x81   | PM_CTRL           | fires around PM_STATE transitions |
| 0x82   | STATS_UPDATE      | fires every perf-monitor cycle  |
| 0x85   | LINK_QUALITY      | paired with Link Quality prints |
| 0x88   | UNKNOWN_88        | unverified                      |
| 0xc4   | SCAN_OR_ROAM      | LEN:296, fires during scan      |
| 0xf7   | UNKNOWN           | most common, high-rate          |

Other observed IDs (0x79, 0x99, 0xbb, 0xcd, 0xf9) are low-frequency and
unidentified. Reverse engineering `btmtk_main_send_cmd` /
`asicConnac2xFillCmdTxdInfo` in the AppleSunriseWLAN DEXT is the next step
for filling these in.

## Limitations

- macOS `dmesg` has no follow mode, so the tap polls every 500 ms and
  diff-tracks the last-seen line. If the kernel buffer rotates faster
  than the poll interval, lines are lost — in practice throughput is
  ~140 lines/s and the buffer fits many minutes, so this is rare.
- The SEQ counter wraps at 256; the tap accounts for that but cannot
  distinguish "legitimate wraparound" from "missed 250 commands" in the
  worst case.

## Provenance

Tool rebuilt 2026-04-15 after the original script was lost from disk while
still running. Schema for parsed JSONL and session stats preserved by
reading the existing in-flight artifacts; behavior is functionally
equivalent to the lost original.
