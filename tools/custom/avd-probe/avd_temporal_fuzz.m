/*
 * avd_temporal_fuzz.m — Multi-frame H.264 temporal fuzzer for AppleAVD
 *
 * Generates multi-frame H.264 sequences (IDR + P-frames + B-frames) with
 * targeted corruptions in temporal prediction structures to trigger reference
 * management bugs in the AVD hardware decoder.
 *
 * Bug classes targeted:
 *   1. Reference picture list corruption (invalid ref indices, overflow)
 *   2. POC (Picture Order Count) anomalies (overflow, wrap, duplicate)
 *   3. MMCO (Memory Management Control Operations) state machine bugs
 *   4. Sliding window DPB management edge cases
 *   5. Long-term reference frame corruption
 *   6. Frame num gap handling (lost frame recovery)
 *   7. B-frame with invalid forward/backward references
 *   8. Rapid IDR insertion (DPB flush race)
 *   9. Max DPB size exhaustion
 *  10. Mixed field/frame reference corruption
 *
 * Build:
 *   clang -framework VideoToolbox -framework CoreMedia -framework CoreVideo \
 *         -framework CoreFoundation -framework Foundation \
 *         -O2 -o avd_temporal_fuzz avd_temporal_fuzz.m
 */

#import <Foundation/Foundation.h>
#import <VideoToolbox/VideoToolbox.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

// ============================================================
// Bit-level I/O
// ============================================================

typedef struct {
    uint8_t *buf;
    size_t   capacity;
    size_t   bit_pos;
} BitWriter;

static void bw_init(BitWriter *bw, uint8_t *buf, size_t capacity) {
    bw->buf = buf;
    bw->capacity = capacity;
    bw->bit_pos = 0;
    memset(buf, 0, capacity);
}

static void bw_write_bits(BitWriter *bw, uint32_t value, int bits) {
    for (int i = bits - 1; i >= 0; i--) {
        if (bw->bit_pos / 8 >= bw->capacity) return;
        if (value & (1u << i))
            bw->buf[bw->bit_pos / 8] |= (0x80 >> (bw->bit_pos % 8));
        bw->bit_pos++;
    }
}

static void bw_write_ue(BitWriter *bw, uint32_t value) {
    // Exp-Golomb unsigned
    uint32_t v = value + 1;
    int bits = 0;
    uint32_t tmp = v;
    while (tmp > 0) { bits++; tmp >>= 1; }
    for (int i = 0; i < bits - 1; i++) bw_write_bits(bw, 0, 1);
    bw_write_bits(bw, v, bits);
}

static void bw_write_se(BitWriter *bw, int32_t value) {
    // Exp-Golomb signed
    uint32_t mapped = (value <= 0) ? (uint32_t)(-2 * value) : (uint32_t)(2 * value - 1);
    bw_write_ue(bw, mapped);
}

static size_t bw_byte_count(BitWriter *bw) {
    return (bw->bit_pos + 7) / 8;
}

// ============================================================
// NAL unit construction helpers
// ============================================================

static const uint8_t start_code[] = {0x00, 0x00, 0x00, 0x01};

// Build SPS for multi-frame decode (supports P and B frames)
static size_t build_sps(uint8_t *out, int width, int height, int max_ref_frames, int poc_type) {
    size_t pos = 0;
    memcpy(out, start_code, 4); pos += 4;

    BitWriter bw;
    bw_init(&bw, out + pos, 256);

    // NAL header: forbidden=0, nal_ref_idc=3, nal_unit_type=7 (SPS)
    bw_write_bits(&bw, 0, 1);   // forbidden
    bw_write_bits(&bw, 3, 2);   // nal_ref_idc
    bw_write_bits(&bw, 7, 5);   // nal_unit_type = SPS

    // SPS content
    bw_write_bits(&bw, 66, 8);  // profile_idc = Baseline (66) or Main (77)
    bw_write_bits(&bw, 0, 1);   // constraint_set0
    bw_write_bits(&bw, 0, 1);   // constraint_set1
    bw_write_bits(&bw, 0, 1);   // constraint_set2
    bw_write_bits(&bw, 0, 1);   // constraint_set3
    bw_write_bits(&bw, 0, 4);   // reserved
    bw_write_bits(&bw, 30, 8);  // level_idc = 3.0
    bw_write_ue(&bw, 0);        // seq_parameter_set_id
    bw_write_ue(&bw, 0);        // log2_max_frame_num_minus4 → max_frame_num=16
    bw_write_ue(&bw, poc_type); // pic_order_cnt_type

    if (poc_type == 0) {
        bw_write_ue(&bw, 4);    // log2_max_pic_order_cnt_lsb_minus4 → max_poc_lsb=256
    } else if (poc_type == 1) {
        bw_write_bits(&bw, 0, 1); // delta_pic_order_always_zero_flag
        bw_write_se(&bw, 0);      // offset_for_non_ref_pic
        bw_write_se(&bw, 0);      // offset_for_top_to_bottom_field
        bw_write_ue(&bw, 0);      // num_ref_frames_in_pic_order_cnt_cycle
    }
    // poc_type == 2: nothing extra

    bw_write_ue(&bw, max_ref_frames); // max_num_ref_frames
    bw_write_bits(&bw, 0, 1);         // gaps_in_frame_num_value_allowed_flag

    int w_mbs = (width + 15) / 16;
    int h_mbs = (height + 15) / 16;
    bw_write_ue(&bw, w_mbs - 1);  // pic_width_in_mbs_minus1
    bw_write_ue(&bw, h_mbs - 1);  // pic_height_in_map_units_minus1
    bw_write_bits(&bw, 1, 1);     // frame_mbs_only_flag
    bw_write_bits(&bw, 0, 1);     // direct_8x8_inference_flag
    bw_write_bits(&bw, 0, 1);     // frame_cropping_flag
    bw_write_bits(&bw, 0, 1);     // vui_parameters_present_flag

    // RBSP trailing bits
    bw_write_bits(&bw, 1, 1);
    while (bw.bit_pos % 8) bw_write_bits(&bw, 0, 1);

    return pos + bw_byte_count(&bw);
}

// Build PPS
static size_t build_pps(uint8_t *out, int num_ref_idx_l0, int num_ref_idx_l1,
                        int weighted_pred, int cabac) {
    size_t pos = 0;
    memcpy(out, start_code, 4); pos += 4;

    BitWriter bw;
    bw_init(&bw, out + pos, 128);

    bw_write_bits(&bw, 0, 1);   // forbidden
    bw_write_bits(&bw, 3, 2);   // nal_ref_idc
    bw_write_bits(&bw, 8, 5);   // nal_unit_type = PPS

    bw_write_ue(&bw, 0);        // pic_parameter_set_id
    bw_write_ue(&bw, 0);        // seq_parameter_set_id
    bw_write_bits(&bw, cabac, 1); // entropy_coding_mode_flag
    bw_write_bits(&bw, 0, 1);   // bottom_field_pic_order_in_frame_present
    bw_write_ue(&bw, 0);        // num_slice_groups_minus1
    bw_write_ue(&bw, num_ref_idx_l0 > 0 ? num_ref_idx_l0 - 1 : 0); // num_ref_idx_l0_default_active_minus1
    bw_write_ue(&bw, num_ref_idx_l1 > 0 ? num_ref_idx_l1 - 1 : 0); // num_ref_idx_l1_default_active_minus1
    bw_write_bits(&bw, weighted_pred, 1); // weighted_pred_flag
    bw_write_bits(&bw, 0, 2);   // weighted_bipred_idc
    bw_write_se(&bw, 0);        // pic_init_qp_minus26
    bw_write_se(&bw, 0);        // pic_init_qs_minus26
    bw_write_se(&bw, 0);        // chroma_qp_index_offset
    bw_write_bits(&bw, 1, 1);   // deblocking_filter_control_present
    bw_write_bits(&bw, 0, 1);   // constrained_intra_pred
    bw_write_bits(&bw, 0, 1);   // redundant_pic_cnt_present

    bw_write_bits(&bw, 1, 1);
    while (bw.bit_pos % 8) bw_write_bits(&bw, 0, 1);

    return pos + bw_byte_count(&bw);
}

// Build slice header + minimal data for IDR/P/B frame
static size_t build_slice(uint8_t *out, int nal_type, int slice_type,
                          int frame_num, int poc_lsb, int idr_pic_id,
                          int first_mb, int ref_pic_list_mod,
                          const uint8_t *extra_data, size_t extra_len) {
    size_t pos = 0;
    memcpy(out, start_code, 4); pos += 4;

    BitWriter bw;
    bw_init(&bw, out + pos, 4096);

    // NAL header
    bw_write_bits(&bw, 0, 1);   // forbidden
    int ref_idc = (nal_type == 5 || slice_type == 0 || slice_type == 2) ? 3 : 0;
    bw_write_bits(&bw, ref_idc, 2); // nal_ref_idc
    bw_write_bits(&bw, nal_type, 5); // nal_unit_type (5=IDR, 1=non-IDR)

    // Slice header
    bw_write_ue(&bw, first_mb);     // first_mb_in_slice
    bw_write_ue(&bw, slice_type);   // slice_type (0=P, 1=B, 2=I, 7=I_ALL)

    bw_write_ue(&bw, 0);            // pic_parameter_set_id
    bw_write_bits(&bw, frame_num & 0xF, 4); // frame_num (4 bits for log2_max=4)

    if (nal_type == 5) {
        bw_write_ue(&bw, idr_pic_id); // idr_pic_id
    }

    // pic_order_cnt_lsb (8 bits for log2_max=8)
    bw_write_bits(&bw, poc_lsb & 0xFF, 8);

    // ref_pic_list_modification (for P and B slices)
    if (slice_type == 0 || slice_type == 1) {
        if (ref_pic_list_mod) {
            bw_write_bits(&bw, 1, 1); // ref_pic_list_modification_flag_l0
            // Modification command
            bw_write_ue(&bw, ref_pic_list_mod & 0x3); // modification_of_pic_nums_idc
            if ((ref_pic_list_mod & 0x3) < 2) {
                bw_write_ue(&bw, (ref_pic_list_mod >> 2) & 0xFF); // abs_diff_pic_num_minus1
            } else if ((ref_pic_list_mod & 0x3) == 2) {
                bw_write_ue(&bw, (ref_pic_list_mod >> 2) & 0xFF); // long_term_pic_num
            }
            bw_write_ue(&bw, 3); // end of modification (idc=3)
        } else {
            bw_write_bits(&bw, 0, 1); // no L0 modification
        }

        if (slice_type == 1) {
            bw_write_bits(&bw, 0, 1); // no L1 modification
        }
    }

    // dec_ref_pic_marking
    if (ref_idc > 0) {
        if (nal_type == 5) {
            bw_write_bits(&bw, 0, 1); // no_output_of_prior_pics
            bw_write_bits(&bw, 0, 1); // long_term_reference_flag
        } else {
            bw_write_bits(&bw, 0, 1); // adaptive_ref_pic_marking_mode_flag=0 (sliding window)
        }
    }

    // slice_qp_delta
    bw_write_se(&bw, 0);

    // deblocking
    bw_write_ue(&bw, 1); // disable_deblocking_filter_idc = 1 (disable)

    // Minimal slice data (all-skip for P/B, or I_PCM-like for IDR)
    size_t hdr_bytes = bw_byte_count(&bw);

    // Append extra (fuzzed) data if provided
    if (extra_data && extra_len > 0) {
        memcpy(out + pos + hdr_bytes, extra_data, extra_len);
        hdr_bytes += extra_len;
    } else {
        // Add minimal valid-ish macroblock data (all zeros = skip)
        int total_mbs = 4 * 4; // For a 64x64 frame (4x4 MBs)
        // Write mb_skip_run covering all MBs
        BitWriter dw;
        bw_init(&dw, out + pos + hdr_bytes, 256);
        bw_write_ue(&dw, total_mbs); // Skip all MBs
        bw_write_bits(&dw, 1, 1);    // RBSP stop bit
        while (dw.bit_pos % 8) bw_write_bits(&dw, 0, 1);
        hdr_bytes += bw_byte_count(&dw);
    }

    return pos + hdr_bytes;
}

// ============================================================
// VideoToolbox decode session management
// ============================================================

typedef struct {
    int decode_count;
    int error_count;
    OSStatus last_status;
    int crash_detected;
} DecodeContext;

static void decode_callback(void *ctx, void *source, OSStatus status,
                           VTDecodeInfoFlags flags, CVImageBufferRef buf,
                           CMTime pts, CMTime dur) {
    DecodeContext *dc = (DecodeContext *)ctx;
    dc->decode_count++;
    dc->last_status = status;
    if (status != noErr) dc->error_count++;
}

static VTDecompressionSessionRef create_session(const uint8_t *sps, size_t sps_len,
                                                 const uint8_t *pps, size_t pps_len,
                                                 DecodeContext *ctx) {
    // Create format description from SPS/PPS (skip start codes)
    const uint8_t *params[2] = {sps + 4, pps + 4};
    size_t sizes[2] = {sps_len - 4, pps_len - 4};

    CMFormatDescriptionRef fmt = NULL;
    OSStatus err = CMVideoFormatDescriptionCreateFromH264ParameterSets(
        kCFAllocatorDefault, 2, params, sizes, 4, &fmt);
    if (err != noErr || !fmt) return NULL;

    VTDecompressionOutputCallbackRecord cb = {
        .decompressionOutputCallback = decode_callback,
        .decompressionOutputRefCon = ctx,
    };

    VTDecompressionSessionRef session = NULL;
    err = VTDecompressionSessionCreate(kCFAllocatorDefault, fmt, NULL, NULL, &cb, &session);
    CFRelease(fmt);
    if (err != noErr) return NULL;

    return session;
}

// decode_frame removed — decoding done directly in main loop

// ============================================================
// Multi-frame sequence generation
// ============================================================

typedef struct {
    uint8_t *data;
    size_t len;
    int nal_type;
    int slice_type;
    int frame_num;
    int poc;
} FrameData;

#define MAX_FRAMES 32

typedef struct {
    FrameData frames[MAX_FRAMES];
    int count;
    uint8_t sps[256];
    size_t sps_len;
    uint8_t pps[128];
    size_t pps_len;
} Sequence;

static void seq_init(Sequence *s) {
    memset(s, 0, sizeof(*s));
}

static void seq_free(Sequence *s) {
    for (int i = 0; i < s->count; i++) {
        free(s->frames[i].data);
    }
    s->count = 0;
}

static void seq_add_frame(Sequence *s, int nal_type, int slice_type,
                          int frame_num, int poc, int idr_pic_id,
                          int ref_mod, const uint8_t *extra, size_t extra_len) {
    if (s->count >= MAX_FRAMES) return;
    FrameData *f = &s->frames[s->count];
    f->data = malloc(8192);
    f->len = build_slice(f->data, nal_type, slice_type, frame_num, poc,
                         idr_pic_id, 0, ref_mod, extra, extra_len);
    f->nal_type = nal_type;
    f->slice_type = slice_type;
    f->frame_num = frame_num;
    f->poc = poc;
    s->count++;
}

// ============================================================
// Temporal Mutation Strategies
// ============================================================

static uint32_t seed_state;
static uint32_t xrand(void) {
    seed_state ^= seed_state << 13;
    seed_state ^= seed_state >> 17;
    seed_state ^= seed_state << 5;
    return seed_state;
}

// Strategy 1: Reference picture list corruption
// Invalid ref_pic_list_modification values that point to non-existent frames
static void strategy_reflist_corruption(Sequence *s, int iter) {
    s->sps_len = build_sps(s->sps, 128, 128, 4, 0);
    s->pps_len = build_pps(s->pps, 1, 0, 0, 0);

    // IDR frame
    seq_add_frame(s, 5, 2, 0, 0, 0, 0, NULL, 0);

    // P-frame with corrupted ref list modification
    int ref_mod_value;
    switch (iter % 6) {
        case 0: ref_mod_value = 0 | (255 << 2); break;     // abs_diff_pic_num = 256 (way beyond DPB)
        case 1: ref_mod_value = 1 | (255 << 2); break;     // Same with different idc
        case 2: ref_mod_value = 2 | (127 << 2); break;     // long_term_pic_num = 127 (no LT refs)
        case 3: ref_mod_value = 0 | (0 << 2); break;       // abs_diff = 1 (valid, baseline)
        case 4: ref_mod_value = 0 | (65534 << 2); break;   // Huge diff (overflow attempt)
        case 5: ref_mod_value = 2 | (65534 << 2); break;   // Huge LT ref
    }
    seq_add_frame(s, 1, 0, 1, 2, 0, ref_mod_value, NULL, 0);

    // Another P-frame
    seq_add_frame(s, 1, 0, 2, 4, 0, ref_mod_value, NULL, 0);
}

// Strategy 2: POC anomalies
static void strategy_poc_anomalies(Sequence *s, int iter) {
    s->sps_len = build_sps(s->sps, 128, 128, 4, 0);
    s->pps_len = build_pps(s->pps, 1, 0, 0, 0);

    seq_add_frame(s, 5, 2, 0, 0, 0, 0, NULL, 0);

    int poc_values[8];
    switch (iter % 5) {
        case 0: // Duplicate POC values
            poc_values[0] = 2; poc_values[1] = 2; poc_values[2] = 2;
            break;
        case 1: // POC overflow (max_poc_lsb = 256)
            poc_values[0] = 254; poc_values[1] = 255; poc_values[2] = 0;
            break;
        case 2: // Backwards POC
            poc_values[0] = 10; poc_values[1] = 8; poc_values[2] = 6;
            break;
        case 3: // Large gaps
            poc_values[0] = 0; poc_values[1] = 200; poc_values[2] = 2;
            break;
        case 4: // All zero POC
            poc_values[0] = 0; poc_values[1] = 0; poc_values[2] = 0;
            break;
    }

    for (int i = 0; i < 3; i++) {
        seq_add_frame(s, 1, 0, i + 1, poc_values[i], 0, 0, NULL, 0);
    }
}

// Strategy 3: MMCO (adaptive ref pic marking) corruption
static void strategy_mmco_bugs(Sequence *s, int iter) {
    s->sps_len = build_sps(s->sps, 128, 128, 4, 0);
    s->pps_len = build_pps(s->pps, 1, 0, 0, 0);

    seq_add_frame(s, 5, 2, 0, 0, 0, 0, NULL, 0);

    // Build frames with adaptive ref pic marking
    // (We need to construct raw MMCO commands in the slice header)
    // For now, build P-frames that create DPB pressure
    for (int i = 1; i <= 8; i++) {
        seq_add_frame(s, 1, 0, i, i * 2, 0, 0, NULL, 0);
    }
}

// Strategy 4: Frame num gap (lost frame detection)
static void strategy_frame_num_gap(Sequence *s, int iter) {
    s->sps_len = build_sps(s->sps, 128, 128, 4, 0);
    s->pps_len = build_pps(s->pps, 1, 0, 0, 0);

    seq_add_frame(s, 5, 2, 0, 0, 0, 0, NULL, 0);

    // Create gaps in frame_num sequence
    int frame_nums[5];
    switch (iter % 4) {
        case 0: // Skip 1 frame
            frame_nums[0] = 1; frame_nums[1] = 3; frame_nums[2] = 4;
            break;
        case 1: // Skip many frames
            frame_nums[0] = 1; frame_nums[1] = 10; frame_nums[2] = 11;
            break;
        case 2: // Duplicate frame_num
            frame_nums[0] = 1; frame_nums[1] = 1; frame_nums[2] = 2;
            break;
        case 3: // Wrap around
            frame_nums[0] = 14; frame_nums[1] = 15; frame_nums[2] = 0;
            break;
    }

    for (int i = 0; i < 3; i++) {
        seq_add_frame(s, 1, 0, frame_nums[i], (frame_nums[i] + 1) * 2, 0, 0, NULL, 0);
    }
}

// Strategy 5: Rapid IDR insertion (DPB flush race)
static void strategy_rapid_idr(Sequence *s, int iter) {
    s->sps_len = build_sps(s->sps, 128, 128, 2, 0);
    s->pps_len = build_pps(s->pps, 1, 0, 0, 0);

    int pattern = iter % 4;
    for (int i = 0; i < 8; i++) {
        switch (pattern) {
            case 0: // IDR every frame
                seq_add_frame(s, 5, 2, 0, 0, i, 0, NULL, 0);
                break;
            case 1: // IDR-P-IDR-P alternating
                if (i % 2 == 0)
                    seq_add_frame(s, 5, 2, 0, 0, i/2, 0, NULL, 0);
                else
                    seq_add_frame(s, 1, 0, 1, 2, 0, 0, NULL, 0);
                break;
            case 2: // IDR with same idr_pic_id
                seq_add_frame(s, 5, 2, 0, 0, 0, 0, NULL, 0);
                break;
            case 3: // IDR then immediate P with stale ref
                if (i < 4)
                    seq_add_frame(s, 1, 0, i + 1, (i + 1) * 2, 0, 0, NULL, 0);
                else if (i == 4)
                    seq_add_frame(s, 5, 2, 0, 0, 1, 0, NULL, 0);
                else
                    seq_add_frame(s, 1, 0, i - 4, (i - 4) * 2, 0, 0, NULL, 0);
                break;
        }
    }
}

// Strategy 6: DPB exhaustion
static void strategy_dpb_exhaustion(Sequence *s, int iter) {
    int max_refs = (iter % 3) + 1; // 1-3 max refs
    s->sps_len = build_sps(s->sps, 128, 128, max_refs, 0);
    s->pps_len = build_pps(s->pps, 1, 0, 0, 0);

    seq_add_frame(s, 5, 2, 0, 0, 0, 0, NULL, 0);

    // Submit more ref frames than DPB can hold
    for (int i = 1; i <= max_refs + 4; i++) {
        seq_add_frame(s, 1, 0, i, i * 2, 0, 0, NULL, 0);
    }
}

// Strategy 7: B-frame reference confusion
static void strategy_bframe_confusion(Sequence *s, int iter) {
    s->sps_len = build_sps(s->sps, 128, 128, 4, 0);
    s->pps_len = build_pps(s->pps, 1, 1, 0, 0); // Enable L1 refs for B-frames

    seq_add_frame(s, 5, 2, 0, 0, 0, 0, NULL, 0);

    switch (iter % 4) {
        case 0: // B-frame before any P-frame (no forward ref)
            seq_add_frame(s, 1, 1, 1, 1, 0, 0, NULL, 0); // B-frame
            seq_add_frame(s, 1, 0, 2, 4, 0, 0, NULL, 0); // P-frame
            break;
        case 1: // B-frame with POC outside ref range
            seq_add_frame(s, 1, 0, 1, 2, 0, 0, NULL, 0);
            seq_add_frame(s, 1, 0, 2, 4, 0, 0, NULL, 0);
            seq_add_frame(s, 1, 1, 3, 200, 0, 0, NULL, 0); // B with far POC
            break;
        case 2: // Multiple B-frames between refs
            seq_add_frame(s, 1, 0, 1, 4, 0, 0, NULL, 0);
            for (int b = 0; b < 4; b++)
                seq_add_frame(s, 1, 1, 2 + b, 1 + b, 0, 0, NULL, 0);
            seq_add_frame(s, 1, 0, 6, 8, 0, 0, NULL, 0);
            break;
        case 3: // B-frame referencing non-existent future frame
            seq_add_frame(s, 1, 0, 1, 2, 0, 0, NULL, 0);
            seq_add_frame(s, 1, 1, 2, 3, 0, 0, NULL, 0); // B needs POC>3 forward ref
            // No forward ref ever arrives
            break;
    }
}

// Strategy 8: Random multi-frame chaos
static void strategy_random_chaos(Sequence *s, int iter) {
    int max_refs = (xrand() % 4) + 1;
    s->sps_len = build_sps(s->sps, 128, 128, max_refs, xrand() % 3);
    s->pps_len = build_pps(s->pps, (xrand() % 3) + 1, (xrand() % 2) + 1, 0, 0);

    int nframes = (xrand() % 8) + 3;
    for (int i = 0; i < nframes; i++) {
        int is_idr = (i == 0) || (xrand() % 5 == 0);
        int slice_type = is_idr ? 2 : (xrand() % 3); // 0=P, 1=B, 2=I
        int nal_type = is_idr ? 5 : 1;
        int frame_num = is_idr ? 0 : (xrand() % 16);
        int poc = xrand() % 256;
        int ref_mod = (xrand() % 3 == 0) ? (xrand() & 0xFFFF) : 0;

        uint8_t fuzz_data[128];
        size_t fuzz_len = xrand() % 64;
        for (size_t j = 0; j < fuzz_len; j++) fuzz_data[j] = xrand() & 0xFF;

        seq_add_frame(s, nal_type, slice_type, frame_num, poc,
                      is_idr ? (xrand() % 10) : 0, ref_mod,
                      fuzz_len > 0 ? fuzz_data : NULL, fuzz_len);
    }
}

// Strategy 9: POC type 2 (frame_num derived) stress
static void strategy_poc_type2(Sequence *s, int iter) {
    s->sps_len = build_sps(s->sps, 128, 128, 4, 2); // poc_type=2
    s->pps_len = build_pps(s->pps, 1, 0, 0, 0);

    seq_add_frame(s, 5, 2, 0, 0, 0, 0, NULL, 0);

    // With poc_type=2, POC is derived from frame_num
    // Test edge cases in derivation
    switch (iter % 3) {
        case 0: // Normal ascending
            for (int i = 1; i <= 5; i++)
                seq_add_frame(s, 1, 0, i, 0, 0, 0, NULL, 0); // POC ignored for type 2
            break;
        case 1: // Frame num jumps
            seq_add_frame(s, 1, 0, 1, 0, 0, 0, NULL, 0);
            seq_add_frame(s, 1, 0, 8, 0, 0, 0, NULL, 0);
            seq_add_frame(s, 1, 0, 2, 0, 0, 0, NULL, 0);
            break;
        case 2: // Frame num wrap
            for (int i = 12; i <= 16; i++)
                seq_add_frame(s, 1, 0, i & 0xF, 0, 0, 0, NULL, 0);
            break;
    }
}

// Strategy 10: Long sequence with mixed patterns
static void strategy_long_mixed(Sequence *s, int iter) {
    s->sps_len = build_sps(s->sps, 128, 128, 4, 0);
    s->pps_len = build_pps(s->pps, 2, 1, 0, 0);

    // IDR
    seq_add_frame(s, 5, 2, 0, 0, 0, 0, NULL, 0);

    // GOP: IDR P P B P B P IDR P ...
    int fn = 1, poc = 2;
    for (int i = 1; i < 16 && s->count < MAX_FRAMES; i++) {
        if (i == 8) {
            // Mid-stream IDR
            seq_add_frame(s, 5, 2, 0, 0, 1, 0, NULL, 0);
            fn = 1; poc = 2;
        } else if (i % 3 == 0) {
            // B-frame
            seq_add_frame(s, 1, 1, fn, poc - 1, 0, 0, NULL, 0);
            fn++; poc += 2;
        } else {
            // P-frame
            int ref_mod = (iter % 2 && i > 3) ? (0 | ((xrand() % 4) << 2)) : 0;
            seq_add_frame(s, 1, 0, fn, poc, 0, ref_mod, NULL, 0);
            fn++; poc += 2;
        }
    }
}

// ============================================================
// Main test runner
// ============================================================

typedef void (*strategy_fn)(Sequence *, int);

static const struct {
    const char *name;
    strategy_fn fn;
} strategies[] = {
    {"reflist_corruption",  strategy_reflist_corruption},
    {"poc_anomalies",       strategy_poc_anomalies},
    {"mmco_bugs",           strategy_mmco_bugs},
    {"frame_num_gap",       strategy_frame_num_gap},
    {"rapid_idr",           strategy_rapid_idr},
    {"dpb_exhaustion",      strategy_dpb_exhaustion},
    {"bframe_confusion",    strategy_bframe_confusion},
    {"random_chaos",        strategy_random_chaos},
    {"poc_type2",           strategy_poc_type2},
    {"long_mixed",          strategy_long_mixed},
};
#define NUM_STRATEGIES (sizeof(strategies) / sizeof(strategies[0]))

int main(int argc, char *argv[]) {
    @autoreleasepool {
        int target_strategy = (argc > 1) ? atoi(argv[1]) : 0; // 0=all
        uint32_t seed = (argc > 2) ? (uint32_t)atoi(argv[2]) : (uint32_t)time(NULL);
        int iters_per = (argc > 3) ? atoi(argv[3]) : 30;

        seed_state = seed;

        printf("=== AVD Multi-Frame Temporal Fuzzer ===\n");
        printf("Target: MacBook Neo (A18 Pro / t8140)\n");
        printf("Seed: %u, Iterations/strategy: %d\n\n", seed, iters_per);

        int total_tests = 0, total_errors = 0, total_crashes = 0;
        int total_interesting = 0;

        int start = (target_strategy > 0) ? target_strategy - 1 : 0;
        int end = (target_strategy > 0) ? target_strategy : (int)NUM_STRATEGIES;

        for (int si = start; si < end; si++) {
            printf("--- Strategy %d: %s ---\n", si + 1, strategies[si].name);
            int s_tests = 0, s_errors = 0, s_interesting = 0;

            for (int iter = 0; iter < iters_per; iter++) {
                Sequence seq;
                seq_init(&seq);
                strategies[si].fn(&seq, iter);

                if (seq.count == 0 || seq.sps_len == 0) {
                    seq_free(&seq);
                    continue;
                }

                // Create decode session
                DecodeContext ctx = {0};
                VTDecompressionSessionRef session = create_session(
                    seq.sps, seq.sps_len, seq.pps, seq.pps_len, &ctx);

                if (!session) {
                    s_tests++;
                    total_tests++;
                    seq_free(&seq);
                    continue;
                }

                // Decode all frames in sequence
                int decode_ok = 0, decode_err = 0;
                OSStatus worst_err = noErr;

                for (int fi = 0; fi < seq.count; fi++) {
                    FrameData *f = &seq.frames[fi];

                    // Build AVCC-format block
                    size_t nal_data_len = f->len - 4; // skip start code
                    uint8_t *avcc = malloc(4 + nal_data_len);
                    avcc[0] = (nal_data_len >> 24) & 0xFF;
                    avcc[1] = (nal_data_len >> 16) & 0xFF;
                    avcc[2] = (nal_data_len >> 8) & 0xFF;
                    avcc[3] = nal_data_len & 0xFF;
                    memcpy(avcc + 4, f->data + 4, nal_data_len);

                    CMBlockBufferRef block = NULL;
                    OSStatus err = CMBlockBufferCreateWithMemoryBlock(
                        kCFAllocatorDefault, avcc, 4 + nal_data_len,
                        kCFAllocatorMalloc, NULL, 0, 4 + nal_data_len, 0, &block);
                    if (err != noErr) { free(avcc); continue; }

                    CMSampleTimingInfo timing = {
                        .duration = CMTimeMake(1, 30),
                        .presentationTimeStamp = CMTimeMake(f->poc, 30),
                        .decodeTimeStamp = CMTimeMake(fi, 30),
                    };
                    size_t sampleSize = 4 + nal_data_len;

                    // Need format from session — use the one we created
                    CMFormatDescriptionRef fmt = NULL;
                    const uint8_t *ps[2] = {seq.sps + 4, seq.pps + 4};
                    size_t psz[2] = {seq.sps_len - 4, seq.pps_len - 4};
                    CMVideoFormatDescriptionCreateFromH264ParameterSets(
                        kCFAllocatorDefault, 2, ps, psz, 4, &fmt);

                    CMSampleBufferRef sample = NULL;
                    err = CMSampleBufferCreateReady(kCFAllocatorDefault, block, fmt,
                                                    1, 1, &timing, 1, &sampleSize, &sample);
                    if (fmt) CFRelease(fmt);
                    CFRelease(block);

                    if (err != noErr || !sample) continue;

                    err = VTDecompressionSessionDecodeFrame(
                        session, sample, 0, NULL, NULL);
                    CFRelease(sample);

                    if (err == noErr) {
                        decode_ok++;
                    } else {
                        decode_err++;
                        if (worst_err == noErr || err != -12909)
                            worst_err = err;
                    }
                }

                // Flush
                VTDecompressionSessionWaitForAsynchronousFrames(session);
                VTDecompressionSessionInvalidate(session);
                CFRelease(session);

                s_tests++;
                total_tests++;

                if (decode_err > 0) {
                    s_errors++;
                    total_errors++;
                }

                // Check for interesting results
                int interesting = 0;
                if (worst_err != noErr && worst_err != -12909 && worst_err != -8969) {
                    interesting = 1; // Non-standard error
                }
                if (ctx.crash_detected) {
                    interesting = 1;
                    total_crashes++;
                }
                if (decode_ok > 0 && seq.count > 1) {
                    // Multi-frame sequence accepted = interesting
                }

                if (interesting) {
                    s_interesting++;
                    total_interesting++;
                    printf("  [!] iter=%d frames=%d ok=%d err=%d worst=%d\n",
                           iter, seq.count, decode_ok, decode_err, (int)worst_err);
                }

                seq_free(&seq);
            }

            printf("  Tests: %d, Errors: %d, Interesting: %d\n\n",
                   s_tests, s_errors, s_interesting);
        }

        printf("=== SUMMARY ===\n");
        printf("Total tests:       %d\n", total_tests);
        printf("Total errors:      %d\n", total_errors);
        printf("Total crashes:     %d\n", total_crashes);
        printf("Total interesting: %d\n", total_interesting);
        printf("Seed: %u\n", seed);
    }
    return 0;
}
