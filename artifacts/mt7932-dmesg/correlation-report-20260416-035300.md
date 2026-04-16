# MT7932 Stimulus↔Event Correlation Report

- **Parsed input:** `parsed-20260415-225941.jsonl`
- **Stimulus input:** `stimulus-20260416-033246.jsonl`
- **Total capture duration:** 53.3 min
- **Baseline duration (outside windows):** 50.3 min
- **Stimulus windows:** 5 across 5 labels, window=[t−5.0s, t+30.0s]
- **Threshold multiplier:** 3.0x over baseline rate

## Baseline (idle)

914,760 events over 50.3 min = 303.0 ev/s

## http_get_medium

12,964 events over 0.6 min of window time (1 windows) = 369.6 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `unknown` | 9673 | 275.75 | 227.14 | 1.21x |  |
| `fw_coex` | 1000 | 28.51 | 22.42 | 1.27x |  |
| `fw_pm_transition` | 535 | 15.25 | 12.32 | 1.24x |  |
| `drv_cca_stats` | 524 | 14.94 | 12.13 | 1.23x |  |
| `fw_cmd:0xc4` | 120 | 3.42 | 2.60 | 1.32x |  |
| `fw_cmd:0xf7` | 119 | 3.39 | 2.50 | 1.36x |  |
| `drv_tx_cmd:0xc4` | 117 | 3.34 | 2.61 | 1.28x |  |
| `drv_tx_cmd:0xf7` | 107 | 3.05 | 2.40 | 1.27x |  |
| `fw_cmd:0x88` | 53 | 1.51 | 1.29 | 1.17x |  |
| `drv_tx_cmd:0x88` | 50 | 1.43 | 1.29 | 1.11x |  |

## http_get_small

14,078 events over 0.6 min of window time (1 windows) = 401.6 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `fw_kalive` | 1 | 0.03 | 0.01 | 3.44x | **YES** |
| `fw_kalive_free` | 1 | 0.03 | 0.01 | 3.31x | **YES** |
| `unknown` | 10535 | 300.51 | 227.14 | 1.32x |  |
| `fw_coex` | 1011 | 28.84 | 22.42 | 1.29x |  |
| `fw_pm_transition` | 582 | 16.60 | 12.32 | 1.35x |  |
| `drv_cca_stats` | 570 | 16.26 | 12.13 | 1.34x |  |
| `drv_tx_cmd:0xc4` | 122 | 3.48 | 2.61 | 1.33x |  |
| `fw_cmd:0xc4` | 122 | 3.48 | 2.60 | 1.34x |  |
| `fw_cmd:0xf7` | 122 | 3.48 | 2.50 | 1.39x |  |
| `drv_tx_cmd:0xf7` | 118 | 3.37 | 2.40 | 1.40x |  |
| `fw_cmd:0x88` | 65 | 1.85 | 1.29 | 1.44x |  |
| `drv_tx_cmd:0x88` | 63 | 1.80 | 1.29 | 1.39x |  |

## networksetup_getnet

4,659 events over 0.6 min of window time (1 windows) = 132.9 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `fw_kalive` | 1 | 0.03 | 0.01 | 3.45x | **YES** |
| `fw_kalive_free` | 1 | 0.03 | 0.01 | 3.31x | **YES** |
| `unknown` | 3503 | 99.95 | 227.14 | 0.44x |  |
| `fw_coex` | 310 | 8.85 | 22.42 | 0.39x |  |
| `fw_pm_transition` | 194 | 5.54 | 12.32 | 0.45x |  |
| `drv_cca_stats` | 180 | 5.14 | 12.13 | 0.42x |  |
| `drv_tx_cmd:0xc4` | 38 | 1.08 | 2.61 | 0.41x |  |
| `fw_cmd:0xc4` | 38 | 1.08 | 2.60 | 0.42x |  |
| `drv_tx_cmd:0xf7` | 37 | 1.06 | 2.40 | 0.44x |  |
| `fw_cmd:0xf7` | 37 | 1.06 | 2.50 | 0.42x |  |
| `drv_tx_cmd:0x88` | 19 | 0.54 | 1.29 | 0.42x |  |
| `fw_cmd:0x88` | 19 | 0.54 | 1.29 | 0.42x |  |

## ping_gateway

14,962 events over 0.6 min of window time (1 windows) = 384.2 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `fw_double_free` | 1 | 0.03 | 0.00 | 6.46x | **YES** |
| `unknown` | 11107 | 285.23 | 227.14 | 1.26x |  |
| `fw_coex` | 1217 | 31.25 | 22.42 | 1.39x |  |
| `fw_pm_transition` | 601 | 15.43 | 12.32 | 1.25x |  |
| `drv_cca_stats` | 600 | 15.41 | 12.13 | 1.27x |  |
| `drv_tx_cmd:0xf7` | 131 | 3.36 | 2.40 | 1.40x |  |
| `drv_tx_cmd:0xc4` | 129 | 3.31 | 2.61 | 1.27x |  |
| `fw_cmd:0xc4` | 128 | 3.29 | 2.60 | 1.26x |  |
| `fw_cmd:0xf7` | 127 | 3.26 | 2.50 | 1.31x |  |
| `fw_cmd:0x88` | 73 | 1.87 | 1.29 | 1.45x |  |
| `drv_tx_cmd:0x88` | 71 | 1.82 | 1.29 | 1.41x |  |

## wdutil_info

13,185 events over 0.6 min of window time (1 windows) = 375.2 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `unknown` | 9830 | 279.75 | 227.14 | 1.23x |  |
| `fw_coex` | 1058 | 30.11 | 22.42 | 1.34x |  |
| `fw_pm_transition` | 537 | 15.28 | 12.32 | 1.24x |  |
| `drv_cca_stats` | 533 | 15.17 | 12.13 | 1.25x |  |
| `fw_cmd:0xc4` | 119 | 3.39 | 2.60 | 1.30x |  |
| `drv_tx_cmd:0xc4` | 118 | 3.36 | 2.61 | 1.28x |  |
| `drv_tx_cmd:0xf7` | 107 | 3.05 | 2.40 | 1.27x |  |
| `fw_cmd:0xf7` | 105 | 2.99 | 2.50 | 1.20x |  |
| `drv_tx_cmd:0x88` | 56 | 1.59 | 1.29 | 1.24x |  |
| `fw_cmd:0x88` | 55 | 1.57 | 1.29 | 1.21x |  |
