# AVD HEVC Multi-Frame Temporal Fuzzing Results

## Summary
700 test cases across 10 HEVC-specific temporal mutation strategies produced **0 crashes, 0 errors, 0 interesting results**. The AppleAVD hardware decoder on A18 Pro handles all HEVC temporal prediction edge cases, tile boundary configurations, and NAL type variations gracefully.

## Environment
- **Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26.3.2 Tahoe (25D2140)
- **Hardware:** avd,t8103 (same IP since M1), 20MB MMIO, 3 DART mappers, NO DAPF
- **Decode path:** App → VTDecompressionSession → VTDecoderXPCService → AppleAVD kernel driver → AVD hardware
- **Codec:** HEVC/H.265 via CMVideoFormatDescriptionCreateFromHEVCParameterSets

## Strategies Tested

| # | Strategy | Description | Tests | Crashes |
|---|----------|-------------|-------|---------|
| 1 | rps_corruption | Invalid Reference Picture Set indices, inline vs SPS RPS, out-of-bounds idx | 70 | 0 |
| 2 | nal_type_confusion | Wrong HEVC NAL types: TSA/STSA/RADL/RASL/CRA/BLA after IDR | 70 | 0 |
| 3 | tile_boundaries | Multiple tile configurations (2x2, 4x4, column-only, row-only), deblocking across tiles | 70 | 0 |
| 4 | poc_temporal_layers | POC space sizes (4-16 bits), wrap-around, duplicates, backwards, large gaps | 70 | 0 |
| 5 | cra_leading | CRA with RADL/RASL leading pictures, double CRA, many leading pics | 70 | 0 |
| 6 | temporal_id_stress | Mismatched temporal IDs, high TID without low, TID/NAL type conflicts | 70 | 0 |
| 7 | dpb_stress | DPB exhaustion with 1-4 max refs, overflow by 6 frames | 70 | 0 |
| 8 | rapid_irap | Rapid IDR/CRA/BLA insertion, alternating IRAP types, mixed BLA variants | 70 | 0 |
| 9 | tile_temporal | Combined tile configurations + temporal layer mixing + fuzzed data | 70 | 0 |
| 10 | hevc_chaos | Random HEVC NAL types, POC values, tile configs, temporal IDs, fuzzed data | 70 | 0 |

## HEVC-Specific Features Tested

### NAL Types Exercised
- **IRAP:** IDR_W_RADL (19), IDR_N_LP (20), CRA (21), BLA_W_LP (16), BLA_W_RADL (17), BLA_N_LP (18)
- **Trailing:** TRAIL_R (1), TRAIL_N (0)
- **Temporal Sub-layer:** TSA_R (3), TSA_N (2), STSA_R (5), STSA_N (4)
- **Leading:** RADL_R (7), RASL_R (9)

### Reference Picture Sets (RPS)
- SPS-defined RPS with various indices
- Inline (slice-level) RPS
- Out-of-bounds RPS index (beyond num_short_term_rps)
- Mixed SPS and inline RPS within same sequence

### Tile Configurations
- 1x1 (no tiles) through 4x4 (16 tiles)
- Column-only and row-only layouts
- Loop filter across tile boundaries enabled/disabled
- Tiles combined with temporal layer switching

### Parameter Sets
- Full VPS/SPS/PPS generated per test
- CTU size: 32x32 (log2_min_cb=8, log2_diff=2)
- Frame size: 128x128 pixels (4x4 CTUs)
- POC LSB sizes: 4, 8, 12, 16 bits
- Max ref frames: 1-5
- Chroma format: 4:2:0
- Profile: Main (1), Level: 3.1

## Key Observations
1. **0 session creation failures** — all VPS/SPS/PPS combinations accepted by VideoToolbox
2. **0 decode errors** — all HEVC frames accepted and processed without error
3. HEVC NAL type confusion (RASL/RADL/TSA/STSA after IDR) handled gracefully
4. CRA with leading pictures correctly processed
5. BLA (Broken Link Access) types accepted without error
6. Tile boundary configurations from 1x1 to 4x4 all work
7. POC wrap-around at various bit-widths (4-16) handled correctly
8. DPB overflow gracefully managed via sliding window eviction
9. Temporal ID mismatches silently accepted (no enforcement visible)

## Combined AVD Fuzzing Results (All Phases)

| Test Type | Codec | Tests | Crashes | Errors |
|-----------|-------|-------|---------|--------|
| Single-frame slice mutations (Phase 10.5) | H.264 | 1700 | 0 | 0 |
| Multi-frame temporal (Phase 11.2, H.264) | H.264 | 700 | 0 | 0 |
| Multi-frame HEVC temporal (Phase 11.2) | HEVC | 700 | 0 | 0 |
| **Total** | **—** | **3100** | **0** | **0** |

## Assessment
AVD hardware on A18 Pro (avd,t8103) is **extremely well-hardened** for both H.264 and HEVC:
- All HEVC-specific features (RPS, tiles, CRA/BLA, temporal layers) handled robustly
- No difference in error handling quality between H.264 and HEVC decode paths
- Despite same avd,t8103 IP since M1 (historical CVE targets), current implementation shows significant hardening

## Remaining Attack Surface
1. **AV1 decode path** — different codec architecture entirely (OBU-based, no start codes)
2. **Coverage-guided fuzzing** — generation-based approach may miss deep state bugs
3. **DRM decode path** (setCryptSession) — requires FairPlay entitlement
4. **State accumulation** over thousands of frames (our tests max at 12 frames)
5. **Concurrent HEVC + H.264 sessions** — cross-codec resource contention
6. **10-bit / HDR HEVC profiles** — Main 10, Main Still Picture
7. **Large tile counts** on large frames (8K with 100+ tiles)

## Tool
`tools/custom/avd-probe/avd_hevc_temporal_fuzz.m` — 10 HEVC mutation strategies, VPS/SPS/PPS generation, tile configuration, configurable seed and iteration count
