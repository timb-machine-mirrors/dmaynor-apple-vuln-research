# MT7932 Stimulus↔Event Correlation Report

- **Parsed input:** `parsed-20260415-225941.jsonl`
- **Stimulus input:** `stimulus-20260416-033246.jsonl`
- **Total capture duration:** 74.8 min
- **Baseline duration (outside windows):** 69.5 min
- **Stimulus windows:** 9 across 8 labels, window=[t−5.0s, t+30.0s]
- **Threshold multiplier:** 3.0x over baseline rate

## Baseline (idle)

1,340,486 events over 69.5 min = 321.6 ev/s

## dns_burst

13,926 events over 0.6 min of window time (1 windows) = 395.8 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `unknown` | 10574 | 300.52 | 241.00 | 1.25x |  |
| `fw_coex` | 916 | 26.03 | 23.83 | 1.09x |  |
| `fw_pm_transition` | 586 | 16.65 | 13.16 | 1.27x |  |
| `drv_cca_stats` | 576 | 16.37 | 12.96 | 1.26x |  |
| `drv_tx_cmd:0xc4` | 124 | 3.52 | 2.82 | 1.25x |  |
| `fw_cmd:0xc4` | 123 | 3.50 | 2.79 | 1.25x |  |
| `fw_cmd:0xf7` | 101 | 2.87 | 2.62 | 1.10x |  |
| `drv_tx_cmd:0xf7` | 99 | 2.81 | 2.52 | 1.12x |  |
| `drv_tx_cmd:0x88` | 61 | 1.73 | 1.38 | 1.25x |  |
| `fw_cmd:0x88` | 60 | 1.71 | 1.39 | 1.23x |  |
| `drv_station_stats` | 44 | 1.25 | 1.00 | 1.26x |  |
| `drv_tx_cmd:0x85` | 39 | 1.11 | 0.93 | 1.19x |  |
| `fw_cmd:0x85` | 39 | 1.11 | 0.93 | 1.20x |  |
| `drv_tx_cmd:0x81` | 39 | 1.11 | 0.83 | 1.34x |  |
| `fw_cmd:0x81` | 38 | 1.08 | 0.83 | 1.30x |  |

## http_get_medium

12,964 events over 0.6 min of window time (1 windows) = 369.6 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `unknown` | 9673 | 275.75 | 241.00 | 1.14x |  |
| `fw_coex` | 1000 | 28.51 | 23.83 | 1.20x |  |
| `fw_pm_transition` | 535 | 15.25 | 13.16 | 1.16x |  |
| `drv_cca_stats` | 524 | 14.94 | 12.96 | 1.15x |  |
| `fw_cmd:0xc4` | 120 | 3.42 | 2.79 | 1.22x |  |
| `fw_cmd:0xf7` | 119 | 3.39 | 2.62 | 1.30x |  |
| `drv_tx_cmd:0xc4` | 117 | 3.34 | 2.82 | 1.18x |  |
| `drv_tx_cmd:0xf7` | 107 | 3.05 | 2.52 | 1.21x |  |
| `fw_cmd:0x88` | 53 | 1.51 | 1.39 | 1.09x |  |
| `drv_tx_cmd:0x88` | 50 | 1.43 | 1.38 | 1.03x |  |
| `drv_station_stats` | 41 | 1.17 | 1.00 | 1.17x |  |
| `fw_cmd:0x85` | 40 | 1.14 | 0.93 | 1.23x |  |
| `drv_tx_cmd:0x85` | 38 | 1.08 | 0.93 | 1.16x |  |
| `fw_cmd:0x81` | 35 | 1.00 | 0.83 | 1.20x |  |
| `drv_tx_cmd:0x81` | 34 | 0.97 | 0.83 | 1.17x |  |

## http_get_small

14,078 events over 0.6 min of window time (1 windows) = 401.6 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `fw_kalive` | 1 | 0.03 | 0.01 | 3.13x | **YES** |
| `fw_kalive_free` | 1 | 0.03 | 0.01 | 3.05x | **YES** |
| `unknown` | 10535 | 300.51 | 241.00 | 1.25x |  |
| `fw_coex` | 1011 | 28.84 | 23.83 | 1.21x |  |
| `fw_pm_transition` | 582 | 16.60 | 13.16 | 1.26x |  |
| `drv_cca_stats` | 570 | 16.26 | 12.96 | 1.25x |  |
| `drv_tx_cmd:0xc4` | 122 | 3.48 | 2.82 | 1.23x |  |
| `fw_cmd:0xc4` | 122 | 3.48 | 2.79 | 1.25x |  |
| `fw_cmd:0xf7` | 122 | 3.48 | 2.62 | 1.33x |  |
| `drv_tx_cmd:0xf7` | 118 | 3.37 | 2.52 | 1.34x |  |
| `fw_cmd:0x88` | 65 | 1.85 | 1.39 | 1.33x |  |
| `drv_tx_cmd:0x88` | 63 | 1.80 | 1.38 | 1.30x |  |
| `drv_tx_cmd:0x85` | 46 | 1.31 | 0.93 | 1.41x |  |
| `drv_station_stats` | 43 | 1.23 | 1.00 | 1.23x |  |
| `fw_cmd:0x85` | 43 | 1.23 | 0.93 | 1.33x |  |
| `drv_per` | 39 | 1.11 | 0.76 | 1.46x |  |
| `drv_tx_cmd:0x82` | 39 | 1.11 | 0.77 | 1.45x |  |

## idle_baseline

25,821 events over 1.2 min of window time (2 windows) = 368.9 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `drv_tx_cmd:0xec` | 5 | 0.07 | 0.00 | 15.67x | **YES** |
| `fw_cmd:0xec` | 5 | 0.07 | 0.00 | 14.89x | **YES** |
| `drv_tx_cmd:0x6b` | 5 | 0.07 | 0.01 | 12.95x | **YES** |
| `drv_tx_cmd:0x13` | 3 | 0.04 | 0.00 | 11.91x | **YES** |
| `fw_cmd:0x13` | 3 | 0.04 | 0.00 | 11.91x | **YES** |
| `fw_cmd:0x6b` | 5 | 0.07 | 0.01 | 11.03x | **YES** |
| `drv_tx_cmd:0x14` | 1 | 0.01 | 0.00 | 8.51x | **YES** |
| `fw_cmd:0x14` | 1 | 0.01 | 0.00 | 8.51x | **YES** |
| `fw_cmd:0x5d` | 9 | 0.13 | 0.04 | 3.25x | **YES** |
| `fw_double_free` | 1 | 0.01 | 0.00 | 3.13x | **YES** |
| `fw_cmd:0xd6` | 36 | 0.51 | 0.17 | 3.07x | **YES** |
| `unknown` | 19581 | 279.72 | 241.00 | 1.16x |  |
| `fw_coex` | 1636 | 23.37 | 23.83 | 0.98x |  |
| `drv_cca_stats` | 970 | 13.86 | 12.96 | 1.07x |  |
| `fw_pm_transition` | 969 | 13.84 | 13.16 | 1.05x |  |
| `fw_cmd:0xf7` | 301 | 4.30 | 2.62 | 1.64x |  |
| `drv_tx_cmd:0xf7` | 266 | 3.80 | 2.52 | 1.51x |  |
| `fw_cmd:0xc4` | 229 | 3.27 | 2.79 | 1.17x |  |
| `drv_tx_cmd:0xc4` | 224 | 3.20 | 2.82 | 1.13x |  |
| `drv_tx_cmd:0x88` | 105 | 1.50 | 1.38 | 1.08x |  |
| `fw_cmd:0x88` | 105 | 1.50 | 1.39 | 1.08x |  |
| `drv_station_stats` | 79 | 1.13 | 1.00 | 1.13x |  |
| `fw_smartcca` | 74 | 1.06 | 0.69 | 1.54x |  |
| `drv_tx_cmd:0x85` | 72 | 1.03 | 0.93 | 1.10x |  |
| `fw_cmd:0x85` | 72 | 1.03 | 0.93 | 1.11x |  |
| `drv_tx_cmd:0x81` | 67 | 0.96 | 0.83 | 1.15x |  |

## networksetup_getinfo

13,000 events over 0.6 min of window time (1 windows) = 371.1 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `fw_kalive` | 1 | 0.03 | 0.01 | 3.13x | **YES** |
| `fw_kalive_free` | 1 | 0.03 | 0.01 | 3.05x | **YES** |
| `unknown` | 9733 | 277.87 | 241.00 | 1.15x |  |
| `fw_coex` | 956 | 27.29 | 23.83 | 1.15x |  |
| `fw_pm_transition` | 565 | 16.13 | 13.16 | 1.23x |  |
| `drv_cca_stats` | 543 | 15.50 | 12.96 | 1.20x |  |
| `drv_tx_cmd:0xc4` | 115 | 3.28 | 2.82 | 1.16x |  |
| `fw_cmd:0xc4` | 115 | 3.28 | 2.79 | 1.18x |  |
| `drv_tx_cmd:0xf7` | 91 | 2.60 | 2.52 | 1.03x |  |
| `fw_cmd:0xf7` | 91 | 2.60 | 2.62 | 0.99x |  |
| `fw_cmd:0x88` | 58 | 1.66 | 1.39 | 1.19x |  |
| `drv_tx_cmd:0x88` | 56 | 1.60 | 1.38 | 1.16x |  |
| `drv_station_stats` | 40 | 1.14 | 1.00 | 1.15x |  |
| `drv_tx_cmd:0x85` | 39 | 1.11 | 0.93 | 1.19x |  |
| `fw_cmd:0x85` | 39 | 1.11 | 0.93 | 1.20x |  |
| `drv_tx_cmd:0x81` | 34 | 0.97 | 0.83 | 1.17x |  |
| `fw_cmd:0x81` | 34 | 0.97 | 0.83 | 1.17x |  |

## networksetup_getnet

11,802 events over 0.6 min of window time (1 windows) = 336.7 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `drv_tx_cmd:0x5d` | 15 | 0.43 | 0.03 | 12.65x | **YES** |
| `drv_tx_cmd:0xd6` | 60 | 1.71 | 0.15 | 11.59x | **YES** |
| `fw_cmd:0x5d` | 15 | 0.43 | 0.04 | 10.81x | **YES** |
| `fw_cmd:0xd6` | 60 | 1.71 | 0.17 | 10.22x | **YES** |
| `drv_tx_cmd:0x03` | 1 | 0.03 | 0.00 | 5.95x | **YES** |
| `fw_cmd:0x03` | 1 | 0.03 | 0.01 | 5.41x | **YES** |
| `fw_kalive` | 1 | 0.03 | 0.01 | 3.13x | **YES** |
| `fw_kalive_free` | 1 | 0.03 | 0.01 | 3.05x | **YES** |
| `unknown` | 8828 | 251.88 | 241.00 | 1.05x |  |
| `fw_coex` | 763 | 21.77 | 23.83 | 0.91x |  |
| `fw_pm_transition` | 436 | 12.44 | 13.16 | 0.95x |  |
| `drv_cca_stats` | 429 | 12.24 | 12.96 | 0.94x |  |
| `fw_cmd:0xf7` | 133 | 3.79 | 2.62 | 1.45x |  |
| `drv_tx_cmd:0xf7` | 128 | 3.65 | 2.52 | 1.45x |  |
| `fw_cmd:0xc4` | 91 | 2.60 | 2.79 | 0.93x |  |
| `drv_tx_cmd:0xc4` | 87 | 2.48 | 2.82 | 0.88x |  |
| `drv_tx_cmd:0x88` | 47 | 1.34 | 1.38 | 0.97x |  |
| `fw_cmd:0x88` | 47 | 1.34 | 1.39 | 0.96x |  |
| `fw_cmd:0x85` | 38 | 1.08 | 0.93 | 1.17x |  |
| `drv_tx_cmd:0x85` | 37 | 1.06 | 0.93 | 1.13x |  |
| `fw_smartcca` | 37 | 1.06 | 0.69 | 1.53x |  |
| `drv_station_stats` | 32 | 0.91 | 1.00 | 0.92x |  |
| `drv_perf_nan` | 31 | 0.88 | 0.76 | 1.16x |  |

## ping_gateway

14,962 events over 0.6 min of window time (1 windows) = 384.2 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `fw_double_free` | 1 | 0.03 | 0.00 | 5.63x | **YES** |
| `unknown` | 11107 | 285.23 | 241.00 | 1.18x |  |
| `fw_coex` | 1217 | 31.25 | 23.83 | 1.31x |  |
| `fw_pm_transition` | 601 | 15.43 | 13.16 | 1.17x |  |
| `drv_cca_stats` | 600 | 15.41 | 12.96 | 1.19x |  |
| `drv_tx_cmd:0xf7` | 131 | 3.36 | 2.52 | 1.34x |  |
| `drv_tx_cmd:0xc4` | 129 | 3.31 | 2.82 | 1.17x |  |
| `fw_cmd:0xc4` | 128 | 3.29 | 2.79 | 1.18x |  |
| `fw_cmd:0xf7` | 127 | 3.26 | 2.62 | 1.25x |  |
| `fw_cmd:0x88` | 73 | 1.87 | 1.39 | 1.35x |  |
| `drv_tx_cmd:0x88` | 71 | 1.82 | 1.38 | 1.32x |  |
| `drv_station_stats` | 46 | 1.18 | 1.00 | 1.19x |  |
| `fw_cmd:0x85` | 44 | 1.13 | 0.93 | 1.22x |  |
| `drv_tx_cmd:0x85` | 43 | 1.10 | 0.93 | 1.18x |  |
| `drv_tx_cmd:0x81` | 38 | 0.98 | 0.83 | 1.18x |  |
| `fw_cmd:0x81` | 37 | 0.95 | 0.83 | 1.15x |  |

## wdutil_info

13,185 events over 0.6 min of window time (1 windows) = 375.2 ev/s

| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |
|-------|-----------|-------------|--------------|-------|---------|
| `unknown` | 9830 | 279.75 | 241.00 | 1.16x |  |
| `fw_coex` | 1058 | 30.11 | 23.83 | 1.26x |  |
| `fw_pm_transition` | 537 | 15.28 | 13.16 | 1.16x |  |
| `drv_cca_stats` | 533 | 15.17 | 12.96 | 1.17x |  |
| `fw_cmd:0xc4` | 119 | 3.39 | 2.79 | 1.21x |  |
| `drv_tx_cmd:0xc4` | 118 | 3.36 | 2.82 | 1.19x |  |
| `drv_tx_cmd:0xf7` | 107 | 3.05 | 2.52 | 1.21x |  |
| `fw_cmd:0xf7` | 105 | 2.99 | 2.62 | 1.14x |  |
| `drv_tx_cmd:0x88` | 56 | 1.59 | 1.38 | 1.15x |  |
| `fw_cmd:0x88` | 55 | 1.57 | 1.39 | 1.13x |  |
| `drv_station_stats` | 41 | 1.17 | 1.00 | 1.17x |  |
| `drv_tx_cmd:0x85` | 37 | 1.05 | 0.93 | 1.13x |  |
| `fw_cmd:0x85` | 37 | 1.05 | 0.93 | 1.14x |  |
| `fw_cmd:0x81` | 35 | 1.00 | 0.83 | 1.20x |  |
| `drv_tx_cmd:0x81` | 34 | 0.97 | 0.83 | 1.17x |  |
