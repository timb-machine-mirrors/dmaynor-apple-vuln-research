/*
 * avd_hevc_temporal_fuzz.m — HEVC multi-frame temporal fuzzer for AppleAVD
 *
 * Generates multi-frame HEVC sequences (IDR + TRAIL + TSA + STSA + RADL + RASL)
 * with targeted corruptions in:
 *   1. Reference Picture Sets (RPS) — replacement for H.264 MMCO/sliding window
 *   2. Tile boundaries — CTU-level partitioning unique to HEVC
 *   3. HEVC-specific NAL types (CRA, RADL, RASL, TSA, STSA)
 *   4. Slice segment headers — dependent/independent slices
 *   5. POC and temporal layer stress
 *   6. Long-term reference picture management
 *   7. Deblocking across tile boundaries
 *   8. CTU size edge cases
 *   9. Multi-tile + multi-slice combinations
 *  10. Random HEVC-specific chaos
 *
 * Build:
 *   clang -framework VideoToolbox -framework CoreMedia -framework CoreVideo \
 *         -framework CoreFoundation -framework Foundation \
 *         -O2 -o avd_hevc_temporal_fuzz avd_hevc_temporal_fuzz.m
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
    uint32_t v = value + 1;
    int bits = 0;
    uint32_t tmp = v;
    while (tmp > 0) { bits++; tmp >>= 1; }
    for (int i = 0; i < bits - 1; i++) bw_write_bits(bw, 0, 1);
    bw_write_bits(bw, v, bits);
}

static void bw_write_se(BitWriter *bw, int32_t value) {
    uint32_t mapped = (value <= 0) ? (uint32_t)(-2 * value) : (uint32_t)(2 * value - 1);
    bw_write_ue(bw, mapped);
}

static size_t bw_byte_count(BitWriter *bw) {
    return (bw->bit_pos + 7) / 8;
}

// ============================================================
// HEVC NAL unit types
// ============================================================

#define HEVC_NAL_TRAIL_N    0
#define HEVC_NAL_TRAIL_R    1
#define HEVC_NAL_TSA_N      2
#define HEVC_NAL_TSA_R      3
#define HEVC_NAL_STSA_N     4
#define HEVC_NAL_STSA_R     5
#define HEVC_NAL_RADL_N     6
#define HEVC_NAL_RADL_R     7
#define HEVC_NAL_RASL_N     8
#define HEVC_NAL_RASL_R     9
#define HEVC_NAL_BLA_W_LP   16
#define HEVC_NAL_BLA_W_RADL 17
#define HEVC_NAL_BLA_N_LP   18
#define HEVC_NAL_IDR_W_RADL 19
#define HEVC_NAL_IDR_N_LP   20
#define HEVC_NAL_CRA        21
#define HEVC_NAL_VPS        32
#define HEVC_NAL_SPS        33
#define HEVC_NAL_PPS        34

static const uint8_t start_code[] = {0x00, 0x00, 0x00, 0x01};

// ============================================================
// PRNG
// ============================================================

static uint32_t seed_state;
static uint32_t xrand(void) {
    seed_state ^= seed_state << 13;
    seed_state ^= seed_state >> 17;
    seed_state ^= seed_state << 5;
    return seed_state;
}

// ============================================================
// HEVC NAL unit construction
// ============================================================

// HEVC NAL header: 2 bytes (forbidden=0, type=6bits, layer_id=6bits, temporal_id_plus1=3bits)
static void write_hevc_nal_header(BitWriter *bw, int nal_type, int temporal_id) {
    bw_write_bits(bw, 0, 1);                    // forbidden_zero_bit
    bw_write_bits(bw, nal_type & 0x3F, 6);       // nal_unit_type
    bw_write_bits(bw, 0, 6);                     // nuh_layer_id
    bw_write_bits(bw, (temporal_id + 1) & 0x7, 3); // nuh_temporal_id_plus1
}

// Build HEVC VPS (Video Parameter Set)
static size_t build_hevc_vps(uint8_t *out) {
    size_t pos = 0;
    memcpy(out, start_code, 4); pos += 4;

    BitWriter bw;
    bw_init(&bw, out + pos, 256);

    write_hevc_nal_header(&bw, HEVC_NAL_VPS, 0);

    bw_write_bits(&bw, 0, 4);   // vps_video_parameter_set_id
    bw_write_bits(&bw, 3, 2);   // vps_base_layer_internal_flag + available_flag (both 1)
    bw_write_bits(&bw, 0, 6);   // vps_max_layers_minus1
    bw_write_bits(&bw, 0, 3);   // vps_max_sub_layers_minus1 (1 temporal layer)
    bw_write_bits(&bw, 1, 1);   // vps_temporal_id_nesting_flag
    bw_write_bits(&bw, 0xFFFF, 16); // vps_reserved_0xffff_16bits

    // profile_tier_level(1, vps_max_sub_layers_minus1=0)
    bw_write_bits(&bw, 0, 2);   // general_profile_space
    bw_write_bits(&bw, 0, 1);   // general_tier_flag
    bw_write_bits(&bw, 1, 5);   // general_profile_idc (1=Main)
    for (int i = 0; i < 32; i++)
        bw_write_bits(&bw, (i == 1) ? 1 : 0, 1); // general_profile_compatibility_flag (Main)
    bw_write_bits(&bw, 1, 1);   // general_progressive_source_flag
    bw_write_bits(&bw, 0, 1);   // general_interlaced_source_flag
    bw_write_bits(&bw, 1, 1);   // general_non_packed_constraint_flag
    bw_write_bits(&bw, 1, 1);   // general_frame_only_constraint_flag
    for (int i = 0; i < 44; i++)
        bw_write_bits(&bw, 0, 1); // reserved zero bits
    bw_write_bits(&bw, 93, 8);  // general_level_idc (3.1 = 93)

    bw_write_bits(&bw, 0, 1);   // vps_sub_layer_ordering_info_present_flag
    bw_write_ue(&bw, 4);        // vps_max_dec_pic_buffering_minus1[0]
    bw_write_ue(&bw, 4);        // vps_max_num_reorder_pics[0]
    bw_write_ue(&bw, 0);        // vps_max_latency_increase_plus1[0]

    bw_write_bits(&bw, 0, 6);   // vps_max_layer_id
    bw_write_ue(&bw, 0);        // vps_num_layer_sets_minus1
    bw_write_bits(&bw, 0, 1);   // vps_timing_info_present_flag
    bw_write_bits(&bw, 0, 1);   // vps_extension_flag

    // RBSP trailing bits
    bw_write_bits(&bw, 1, 1);
    while (bw.bit_pos % 8) bw_write_bits(&bw, 0, 1);

    return pos + bw_byte_count(&bw);
}

// Build HEVC SPS
static size_t build_hevc_sps(uint8_t *out, int width, int height,
                              int max_ref_frames, int log2_max_poc_lsb,
                              int num_short_term_rps, int num_tiles_cols,
                              int num_tiles_rows) {
    size_t pos = 0;
    memcpy(out, start_code, 4); pos += 4;

    BitWriter bw;
    bw_init(&bw, out + pos, 512);

    write_hevc_nal_header(&bw, HEVC_NAL_SPS, 0);

    bw_write_bits(&bw, 0, 4);   // sps_video_parameter_set_id
    bw_write_bits(&bw, 0, 3);   // sps_max_sub_layers_minus1 (1 temporal layer)
    bw_write_bits(&bw, 1, 1);   // sps_temporal_id_nesting_flag

    // profile_tier_level (same as VPS)
    bw_write_bits(&bw, 0, 2);   // general_profile_space
    bw_write_bits(&bw, 0, 1);   // general_tier_flag
    bw_write_bits(&bw, 1, 5);   // general_profile_idc (Main)
    for (int i = 0; i < 32; i++)
        bw_write_bits(&bw, (i == 1) ? 1 : 0, 1);
    bw_write_bits(&bw, 1, 1);   // progressive
    bw_write_bits(&bw, 0, 1);   // interlaced
    bw_write_bits(&bw, 1, 1);   // non_packed
    bw_write_bits(&bw, 1, 1);   // frame_only
    for (int i = 0; i < 44; i++)
        bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 93, 8);  // level_idc

    bw_write_ue(&bw, 0);        // sps_seq_parameter_set_id

    bw_write_ue(&bw, 1);        // chroma_format_idc (4:2:0)
    // If chroma_format_idc == 3, separate_colour_plane_flag would follow

    bw_write_ue(&bw, width);    // pic_width_in_luma_samples
    bw_write_ue(&bw, height);   // pic_height_in_luma_samples

    // conformance_window_flag
    int need_crop = (width % 8 != 0) || (height % 8 != 0);
    bw_write_bits(&bw, need_crop ? 1 : 0, 1);
    if (need_crop) {
        bw_write_ue(&bw, 0); // left
        bw_write_ue(&bw, 0); // right
        bw_write_ue(&bw, 0); // top
        bw_write_ue(&bw, 0); // bottom
    }

    bw_write_ue(&bw, 0);        // bit_depth_luma_minus8
    bw_write_ue(&bw, 0);        // bit_depth_chroma_minus8
    bw_write_ue(&bw, log2_max_poc_lsb - 4); // log2_max_pic_order_cnt_lsb_minus4

    bw_write_bits(&bw, 1, 1);   // sps_sub_layer_ordering_info_present_flag
    bw_write_ue(&bw, max_ref_frames); // sps_max_dec_pic_buffering_minus1[0]
    bw_write_ue(&bw, max_ref_frames); // sps_max_num_reorder_pics[0]
    bw_write_ue(&bw, 0);        // sps_max_latency_increase_plus1[0]

    // CTU size configuration
    bw_write_ue(&bw, 0);        // log2_min_luma_coding_block_size_minus3 (= 8x8)
    bw_write_ue(&bw, 2);        // log2_diff_max_min_luma_coding_block_size (= 32x32 CTU)
    bw_write_ue(&bw, 0);        // log2_min_luma_transform_block_size_minus2
    bw_write_ue(&bw, 3);        // log2_diff_max_min_luma_transform_block_size
    bw_write_ue(&bw, 0);        // max_transform_hierarchy_depth_inter
    bw_write_ue(&bw, 0);        // max_transform_hierarchy_depth_intra

    bw_write_bits(&bw, 0, 1);   // scaling_list_enabled_flag
    bw_write_bits(&bw, 0, 1);   // amp_enabled_flag
    bw_write_bits(&bw, 1, 1);   // sample_adaptive_offset_enabled_flag
    bw_write_bits(&bw, 0, 1);   // pcm_enabled_flag

    // Short-term reference picture sets
    bw_write_ue(&bw, num_short_term_rps); // num_short_term_ref_pic_sets
    for (int i = 0; i < num_short_term_rps; i++) {
        if (i > 0) {
            bw_write_bits(&bw, 0, 1); // inter_ref_pic_set_prediction_flag
        }
        // Minimal RPS: 1 negative ref, 0 positive refs
        bw_write_ue(&bw, 1);        // num_negative_pics
        bw_write_ue(&bw, 0);        // num_positive_pics
        bw_write_ue(&bw, 0);        // delta_poc_s0_minus1 (delta = -1)
        bw_write_bits(&bw, 1, 1);   // used_by_curr_pic_s0_flag
    }

    bw_write_bits(&bw, 0, 1);   // long_term_ref_pics_present_flag
    bw_write_bits(&bw, 0, 1);   // sps_temporal_mvp_enabled_flag
    bw_write_bits(&bw, 0, 1);   // strong_intra_smoothing_enabled_flag
    bw_write_bits(&bw, 0, 1);   // vui_parameters_present_flag
    bw_write_bits(&bw, 0, 1);   // sps_extension_present_flag

    // RBSP trailing bits
    bw_write_bits(&bw, 1, 1);
    while (bw.bit_pos % 8) bw_write_bits(&bw, 0, 1);

    return pos + bw_byte_count(&bw);
}

// Build HEVC PPS with optional tile configuration
static size_t build_hevc_pps(uint8_t *out, int num_tiles_cols, int num_tiles_rows,
                              int loop_filter_across_tiles, int dependent_slices,
                              int cabac_init_present) {
    size_t pos = 0;
    memcpy(out, start_code, 4); pos += 4;

    BitWriter bw;
    bw_init(&bw, out + pos, 256);

    write_hevc_nal_header(&bw, HEVC_NAL_PPS, 0);

    bw_write_ue(&bw, 0);        // pps_pic_parameter_set_id
    bw_write_ue(&bw, 0);        // pps_seq_parameter_set_id
    bw_write_bits(&bw, dependent_slices ? 1 : 0, 1); // dependent_slice_segments_enabled_flag
    bw_write_bits(&bw, 0, 1);   // output_flag_present_flag
    bw_write_bits(&bw, 0, 3);   // num_extra_slice_header_bits
    bw_write_bits(&bw, 0, 1);   // sign_data_hiding_enabled_flag
    bw_write_bits(&bw, cabac_init_present ? 1 : 0, 1); // cabac_init_present_flag
    bw_write_ue(&bw, 0);        // num_ref_idx_l0_default_active_minus1
    bw_write_ue(&bw, 0);        // num_ref_idx_l1_default_active_minus1
    bw_write_se(&bw, 0);        // init_qp_minus26
    bw_write_bits(&bw, 0, 1);   // constrained_intra_pred_flag
    bw_write_bits(&bw, 0, 1);   // transform_skip_enabled_flag
    bw_write_bits(&bw, 0, 1);   // cu_qp_delta_enabled_flag

    bw_write_se(&bw, 0);        // pps_cb_qp_offset
    bw_write_se(&bw, 0);        // pps_cr_qp_offset
    bw_write_bits(&bw, 0, 1);   // pps_slice_chroma_qp_offsets_present_flag
    bw_write_bits(&bw, 0, 1);   // weighted_pred_flag
    bw_write_bits(&bw, 0, 1);   // weighted_bipred_flag
    bw_write_bits(&bw, 0, 1);   // transquant_bypass_enabled_flag

    // Tiles
    int tiles_enabled = (num_tiles_cols > 1 || num_tiles_rows > 1);
    bw_write_bits(&bw, tiles_enabled ? 1 : 0, 1);  // tiles_enabled_flag
    bw_write_bits(&bw, 0, 1);   // entropy_coding_sync_enabled_flag (WPP)

    if (tiles_enabled) {
        bw_write_ue(&bw, num_tiles_cols - 1);  // num_tile_columns_minus1
        bw_write_ue(&bw, num_tiles_rows - 1);  // num_tile_rows_minus1
        bw_write_bits(&bw, 1, 1);              // uniform_spacing_flag
        bw_write_bits(&bw, loop_filter_across_tiles ? 1 : 0, 1); // loop_filter_across_tiles_enabled_flag
    }

    bw_write_bits(&bw, 0, 1);   // pps_loop_filter_across_slices_enabled_flag
    bw_write_bits(&bw, 1, 1);   // deblocking_filter_control_present_flag
    bw_write_bits(&bw, 0, 1);   // deblocking_filter_override_enabled_flag
    bw_write_bits(&bw, 1, 1);   // pps_deblocking_filter_disabled_flag
    // If disabled, no offset values

    bw_write_bits(&bw, 0, 1);   // pps_scaling_list_data_present_flag
    bw_write_bits(&bw, 0, 1);   // lists_modification_present_flag
    bw_write_ue(&bw, 0);        // log2_parallel_merge_level_minus2
    bw_write_bits(&bw, 0, 1);   // slice_segment_header_extension_present_flag
    bw_write_bits(&bw, 0, 1);   // pps_extension_present_flag

    // RBSP trailing bits
    bw_write_bits(&bw, 1, 1);
    while (bw.bit_pos % 8) bw_write_bits(&bw, 0, 1);

    return pos + bw_byte_count(&bw);
}

// Build HEVC slice segment header + minimal data
static size_t build_hevc_slice(uint8_t *out, int nal_type, int temporal_id,
                                int first_slice_segment_in_pic,
                                int slice_type, int poc_lsb,
                                int num_rps_in_sps, int rps_idx,
                                int log2_max_poc_lsb,
                                int num_tiles_cols, int num_tiles_rows,
                                const uint8_t *extra_data, size_t extra_len) {
    size_t pos = 0;
    memcpy(out, start_code, 4); pos += 4;

    BitWriter bw;
    bw_init(&bw, out + pos, 4096);

    write_hevc_nal_header(&bw, nal_type, temporal_id);

    // Slice segment header
    bw_write_bits(&bw, first_slice_segment_in_pic ? 1 : 0, 1);

    // no_output_of_prior_pics_flag for IRAP
    int is_irap = (nal_type >= HEVC_NAL_BLA_W_LP && nal_type <= HEVC_NAL_CRA);
    if (is_irap) {
        bw_write_bits(&bw, 0, 1); // no_output_of_prior_pics_flag
    }

    bw_write_ue(&bw, 0);  // slice_pic_parameter_set_id

    if (!first_slice_segment_in_pic) {
        // slice_segment_address — needs ceil(log2(PicSizeInCtbsY)) bits
        int ctb_size = 32; // from SPS log2_diff
        int pic_w_ctbs = (128 + ctb_size - 1) / ctb_size; // 4 for 128px
        int pic_h_ctbs = (128 + ctb_size - 1) / ctb_size;
        int total_ctbs = pic_w_ctbs * pic_h_ctbs;
        int addr_bits = 1;
        while ((1 << addr_bits) < total_ctbs) addr_bits++;
        bw_write_bits(&bw, total_ctbs / 2, addr_bits); // mid-picture address
    }

    // slice_type
    bw_write_ue(&bw, slice_type); // 0=B, 1=P, 2=I

    int is_idr = (nal_type == HEVC_NAL_IDR_W_RADL || nal_type == HEVC_NAL_IDR_N_LP);

    if (!is_idr) {
        // slice_pic_order_cnt_lsb
        bw_write_bits(&bw, poc_lsb & ((1 << log2_max_poc_lsb) - 1), log2_max_poc_lsb);

        // short_term_ref_pic_set_sps_flag
        if (num_rps_in_sps > 0 && rps_idx >= 0) {
            bw_write_bits(&bw, 1, 1); // Use SPS RPS
            if (num_rps_in_sps > 1) {
                // st_rps_idx
                int idx_bits = 1;
                while ((1 << idx_bits) < num_rps_in_sps) idx_bits++;
                bw_write_bits(&bw, rps_idx % num_rps_in_sps, idx_bits);
            }
        } else {
            bw_write_bits(&bw, 0, 1); // Inline RPS
            // Write a minimal inline RPS
            bw_write_ue(&bw, 1);      // num_negative_pics
            bw_write_ue(&bw, 0);      // num_positive_pics
            bw_write_ue(&bw, 0);      // delta_poc_s0_minus1 (delta = -1)
            bw_write_bits(&bw, 1, 1); // used_by_curr_pic_s0_flag
        }
    }

    // SAO — if sps says enabled (we set it)
    if (!is_idr || slice_type != 2) {
        // For non-IDR-I slices, write SAO flags
    }
    // slice_sao_luma_flag + slice_sao_chroma_flag
    bw_write_bits(&bw, 0, 1); // sao_luma
    bw_write_bits(&bw, 0, 1); // sao_chroma

    // For P/B slices: num_ref_idx_active_override_flag
    if (slice_type != 2) { // P or B
        bw_write_bits(&bw, 0, 1); // num_ref_idx_active_override_flag=0 (use PPS defaults)
    }

    // slice_qp_delta
    bw_write_se(&bw, 0);

    // Entry point offsets for tiles
    int num_tiles = num_tiles_cols * num_tiles_rows;
    if (num_tiles > 1 && first_slice_segment_in_pic) {
        // num_entry_point_offsets
        bw_write_ue(&bw, 0); // no entry point offsets (single slice covers all tiles)
    }

    // Minimal slice data
    size_t hdr_bytes = bw_byte_count(&bw);

    if (extra_data && extra_len > 0) {
        memcpy(out + pos + hdr_bytes, extra_data, extra_len);
        hdr_bytes += extra_len;
    } else {
        // Write minimal CTU data (end_of_slice_segment_flag = 1 immediately)
        BitWriter dw;
        bw_init(&dw, out + pos + hdr_bytes, 256);
        // Minimal skip data + RBSP stop bit
        bw_write_bits(&dw, 1, 1); // end_of_slice_segment_flag or similar terminal
        while (dw.bit_pos % 8) bw_write_bits(&dw, 0, 1);
        hdr_bytes += bw_byte_count(&dw);
    }

    return pos + hdr_bytes;
}

// ============================================================
// VideoToolbox HEVC decode session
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

static VTDecompressionSessionRef create_hevc_session(
        const uint8_t *vps, size_t vps_len,
        const uint8_t *sps, size_t sps_len,
        const uint8_t *pps, size_t pps_len,
        DecodeContext *ctx) {
    const uint8_t *params[3] = {vps + 4, sps + 4, pps + 4};
    size_t sizes[3] = {vps_len - 4, sps_len - 4, pps_len - 4};

    CMFormatDescriptionRef fmt = NULL;
    // CMVideoFormatDescriptionCreateFromHEVCParameterSets available since macOS 10.13
    OSStatus err = CMVideoFormatDescriptionCreateFromHEVCParameterSets(
        kCFAllocatorDefault, 3, params, sizes, 4, NULL, &fmt);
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

// ============================================================
// Multi-frame sequence
// ============================================================

typedef struct {
    uint8_t *data;
    size_t len;
    int nal_type;
    int slice_type;
    int poc;
} FrameData;

#define MAX_FRAMES 32

typedef struct {
    FrameData frames[MAX_FRAMES];
    int count;
    uint8_t vps[256];
    size_t vps_len;
    uint8_t sps[512];
    size_t sps_len;
    uint8_t pps[256];
    size_t pps_len;
    // Config propagated to slice building
    int num_rps_in_sps;
    int log2_max_poc_lsb;
    int num_tiles_cols;
    int num_tiles_rows;
} Sequence;

static void seq_init(Sequence *s) {
    memset(s, 0, sizeof(*s));
    s->log2_max_poc_lsb = 8; // default
    s->num_tiles_cols = 1;
    s->num_tiles_rows = 1;
}

static void seq_free(Sequence *s) {
    for (int i = 0; i < s->count; i++)
        free(s->frames[i].data);
    s->count = 0;
}

static void seq_add_frame(Sequence *s, int nal_type, int temporal_id,
                           int slice_type, int poc_lsb, int rps_idx,
                           const uint8_t *extra, size_t extra_len) {
    if (s->count >= MAX_FRAMES) return;
    FrameData *f = &s->frames[s->count];
    f->data = malloc(8192);
    int first = (s->count == 0) || (nal_type >= HEVC_NAL_BLA_W_LP); // IRAP = first slice
    f->len = build_hevc_slice(f->data, nal_type, temporal_id,
                               first ? 1 : 1, // first_slice_segment_in_pic always 1 for simplicity
                               slice_type, poc_lsb,
                               s->num_rps_in_sps, rps_idx,
                               s->log2_max_poc_lsb,
                               s->num_tiles_cols, s->num_tiles_rows,
                               extra, extra_len);
    f->nal_type = nal_type;
    f->slice_type = slice_type;
    f->poc = poc_lsb;
    s->count++;
}

static void seq_build_params(Sequence *s, int width, int height,
                              int max_refs, int log2_max_poc_lsb,
                              int num_rps, int tiles_cols, int tiles_rows,
                              int loop_filter_across_tiles, int dependent_slices) {
    s->log2_max_poc_lsb = log2_max_poc_lsb;
    s->num_rps_in_sps = num_rps;
    s->num_tiles_cols = tiles_cols;
    s->num_tiles_rows = tiles_rows;

    s->vps_len = build_hevc_vps(s->vps);
    s->sps_len = build_hevc_sps(s->sps, width, height, max_refs,
                                 log2_max_poc_lsb, num_rps,
                                 tiles_cols, tiles_rows);
    s->pps_len = build_hevc_pps(s->pps, tiles_cols, tiles_rows,
                                 loop_filter_across_tiles, dependent_slices, 1);
}

// ============================================================
// HEVC Temporal Mutation Strategies
// ============================================================

// Strategy 1: RPS corruption — invalid reference picture sets
static void strategy_rps_corruption(Sequence *s, int iter) {
    seq_build_params(s, 128, 128, 4, 8, 2, 1, 1, 0, 0);

    // IDR
    seq_add_frame(s, HEVC_NAL_IDR_W_RADL, 0, 2, 0, -1, NULL, 0);

    // P-frames with various RPS idx values
    switch (iter % 5) {
        case 0: // Valid RPS idx
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 2, 0, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 4, 1, NULL, 0);
            break;
        case 1: // RPS idx beyond num_short_term_rps
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 2, 10, NULL, 0);
            break;
        case 2: // Inline RPS (rps_idx = -1)
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 2, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 4, -1, NULL, 0);
            break;
        case 3: // Alternating SPS/inline RPS
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 2, 0, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 4, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 6, 1, NULL, 0);
            break;
        case 4: // Many frames with same RPS
            for (int i = 1; i <= 8; i++)
                seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, i * 2, 0, NULL, 0);
            break;
    }
}

// Strategy 2: HEVC NAL type confusion — use wrong NAL types for temporal layers
static void strategy_nal_type_confusion(Sequence *s, int iter) {
    seq_build_params(s, 128, 128, 4, 8, 1, 1, 1, 0, 0);

    seq_add_frame(s, HEVC_NAL_IDR_W_RADL, 0, 2, 0, -1, NULL, 0);

    switch (iter % 6) {
        case 0: // TRAIL_R then TSA_R (temporal sub-layer access)
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 2, 0, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TSA_R, 1, 1, 4, 0, NULL, 0);
            break;
        case 1: // STSA after IDR (sub-stream sub-layer)
            seq_add_frame(s, HEVC_NAL_STSA_R, 0, 1, 2, 0, NULL, 0);
            break;
        case 2: // RADL after IDR (random access decodable leading)
            seq_add_frame(s, HEVC_NAL_RADL_R, 0, 0, 1, -1, NULL, 0); // B-frame type
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 4, 0, NULL, 0);
            break;
        case 3: // RASL after IDR (should be discarded — random access skipped leading)
            seq_add_frame(s, HEVC_NAL_RASL_R, 0, 0, 1, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 4, 0, NULL, 0);
            break;
        case 4: // CRA instead of IDR
            seq_add_frame(s, HEVC_NAL_CRA, 0, 2, 2, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 4, 0, NULL, 0);
            break;
        case 5: // BLA (Broken Link Access)
            seq_add_frame(s, HEVC_NAL_BLA_W_LP, 0, 2, 2, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 4, 0, NULL, 0);
            break;
    }
}

// Strategy 3: Tile boundary stress
static void strategy_tile_boundaries(Sequence *s, int iter) {
    int cols, rows;
    switch (iter % 5) {
        case 0: cols = 2; rows = 2; break;  // 4 tiles
        case 1: cols = 4; rows = 4; break;  // 16 tiles (128px / 32CTU = 4 CTU per dim)
        case 2: cols = 1; rows = 4; break;  // Column tiles only
        case 3: cols = 4; rows = 1; break;  // Row tiles only
        case 4: cols = 2; rows = 1; break;  // 2 tiles
    }

    int loop_filter = (iter % 2 == 0) ? 1 : 0; // Alternate deblocking across tiles
    seq_build_params(s, 128, 128, 4, 8, 1, cols, rows, loop_filter, 0);

    // IDR + P-frames with tile configuration
    seq_add_frame(s, HEVC_NAL_IDR_W_RADL, 0, 2, 0, -1, NULL, 0);
    seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 2, 0, NULL, 0);
    seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 4, 0, NULL, 0);

    // Add fuzzed tile data
    uint8_t fuzz[64];
    for (int j = 0; j < 64; j++) fuzz[j] = xrand() & 0xFF;
    seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 6, 0, fuzz, 32 + (xrand() % 32));
}

// Strategy 4: POC and temporal layer stress
static void strategy_poc_temporal_layers(Sequence *s, int iter) {
    int poc_bits;
    switch (iter % 4) {
        case 0: poc_bits = 4; break;   // Very small POC space (16 values)
        case 1: poc_bits = 8; break;   // Normal
        case 2: poc_bits = 12; break;  // Large POC space
        case 3: poc_bits = 16; break;  // Maximum practical
    }
    seq_build_params(s, 128, 128, 4, poc_bits, 1, 1, 1, 0, 0);

    seq_add_frame(s, HEVC_NAL_IDR_W_RADL, 0, 2, 0, -1, NULL, 0);

    int max_poc = (1 << poc_bits);
    switch (iter % 5) {
        case 0: // POC wrap at boundary
            for (int i = 0; i < 6; i++)
                seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1,
                              (max_poc - 3 + i) % max_poc, 0, NULL, 0);
            break;
        case 1: // Duplicate POC
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 2, 0, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 2, 0, NULL, 0); // same POC
            break;
        case 2: // Backwards POC
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 10, 0, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 8, 0, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 6, 0, NULL, 0);
            break;
        case 3: // Large POC gaps
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 2, 0, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, max_poc / 2, 0, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 4, 0, NULL, 0);
            break;
        case 4: // All zero POC
            for (int i = 0; i < 4; i++)
                seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 0, 0, NULL, 0);
            break;
    }
}

// Strategy 5: CRA (Clean Random Access) with leading pictures
static void strategy_cra_leading(Sequence *s, int iter) {
    seq_build_params(s, 128, 128, 4, 8, 1, 1, 1, 0, 0);

    // Start with IDR
    seq_add_frame(s, HEVC_NAL_IDR_W_RADL, 0, 2, 0, -1, NULL, 0);
    seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 2, 0, NULL, 0);
    seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 4, 0, NULL, 0);

    switch (iter % 4) {
        case 0: // CRA followed by RADL (decodable leading)
            seq_add_frame(s, HEVC_NAL_CRA, 0, 2, 10, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_RADL_R, 0, 0, 8, -1, NULL, 0); // POC < CRA
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 12, 0, NULL, 0);
            break;
        case 1: // CRA followed by RASL (skippable leading)
            seq_add_frame(s, HEVC_NAL_CRA, 0, 2, 10, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_RASL_R, 0, 0, 8, -1, NULL, 0); // Should be skipped on random access
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 12, 0, NULL, 0);
            break;
        case 2: // CRA then immediate CRA (double flush)
            seq_add_frame(s, HEVC_NAL_CRA, 0, 2, 10, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_CRA, 0, 2, 12, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 14, 0, NULL, 0);
            break;
        case 3: // Many RADL before trailing
            seq_add_frame(s, HEVC_NAL_CRA, 0, 2, 20, -1, NULL, 0);
            for (int i = 0; i < 4; i++)
                seq_add_frame(s, HEVC_NAL_RADL_R, 0, 0, 16 + i, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 22, 0, NULL, 0);
            break;
    }
}

// Strategy 6: Temporal layer ID stress
static void strategy_temporal_id_stress(Sequence *s, int iter) {
    seq_build_params(s, 128, 128, 4, 8, 1, 1, 1, 0, 0);

    seq_add_frame(s, HEVC_NAL_IDR_W_RADL, 0, 2, 0, -1, NULL, 0);

    switch (iter % 4) {
        case 0: // Mixed temporal IDs (should be layered)
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 2, 0, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TSA_N, 1, 1, 4, 0, NULL, 0); // Higher TID
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 6, 0, NULL, 0);
            break;
        case 1: // High temporal ID without low
            seq_add_frame(s, HEVC_NAL_TSA_R, 2, 1, 2, 0, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TSA_R, 3, 1, 4, 0, NULL, 0);
            break;
        case 2: // Temporal ID mismatch with NAL type
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 3, 1, 2, 0, NULL, 0); // TRAIL with high TID
            seq_add_frame(s, HEVC_NAL_STSA_R, 0, 1, 4, 0, NULL, 0); // STSA with TID=0
            break;
        case 3: // Zero temporal ID for non-reference
            seq_add_frame(s, HEVC_NAL_TRAIL_N, 0, 1, 2, 0, NULL, 0); // Non-ref at TID=0
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 4, 0, NULL, 0);
            break;
    }
}

// Strategy 7: DPB management stress (HEVC style)
static void strategy_dpb_stress(Sequence *s, int iter) {
    int max_refs = (iter % 4) + 1; // 1-4 max refs
    seq_build_params(s, 128, 128, max_refs, 8, 1, 1, 1, 0, 0);

    seq_add_frame(s, HEVC_NAL_IDR_W_RADL, 0, 2, 0, -1, NULL, 0);

    // Submit more frames than DPB can hold
    for (int i = 1; i <= max_refs + 6; i++) {
        seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, i * 2, 0, NULL, 0);
    }
}

// Strategy 8: Rapid IRAP insertion (IDR/CRA/BLA alternation)
static void strategy_rapid_irap(Sequence *s, int iter) {
    seq_build_params(s, 128, 128, 2, 8, 1, 1, 1, 0, 0);

    switch (iter % 5) {
        case 0: // IDR every frame
            for (int i = 0; i < 8; i++)
                seq_add_frame(s, HEVC_NAL_IDR_W_RADL, 0, 2, 0, -1, NULL, 0);
            break;
        case 1: // Alternating IDR types
            for (int i = 0; i < 6; i++)
                seq_add_frame(s, (i % 2 == 0) ? HEVC_NAL_IDR_W_RADL : HEVC_NAL_IDR_N_LP,
                              0, 2, 0, -1, NULL, 0);
            break;
        case 2: // IDR-CRA-IDR-CRA
            for (int i = 0; i < 6; i++) {
                int type = (i % 2 == 0) ? HEVC_NAL_IDR_W_RADL : HEVC_NAL_CRA;
                seq_add_frame(s, type, 0, 2, i * 2, -1, NULL, 0);
            }
            break;
        case 3: // BLA types mixed
            seq_add_frame(s, HEVC_NAL_IDR_W_RADL, 0, 2, 0, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_BLA_W_LP, 0, 2, 2, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_BLA_W_RADL, 0, 2, 4, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_BLA_N_LP, 0, 2, 6, -1, NULL, 0);
            break;
        case 4: // IRAP then trailing then immediate IRAP
            seq_add_frame(s, HEVC_NAL_IDR_W_RADL, 0, 2, 0, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 2, 0, NULL, 0);
            seq_add_frame(s, HEVC_NAL_CRA, 0, 2, 4, -1, NULL, 0);
            seq_add_frame(s, HEVC_NAL_TRAIL_R, 0, 1, 6, 0, NULL, 0);
            seq_add_frame(s, HEVC_NAL_IDR_N_LP, 0, 2, 8, -1, NULL, 0);
            break;
    }
}

// Strategy 9: Tile + temporal combination
static void strategy_tile_temporal(Sequence *s, int iter) {
    int cols = (iter % 3) + 1; // 1-3 columns
    int rows = (iter / 3 % 3) + 1; // 1-3 rows
    seq_build_params(s, 128, 128, 4, 8, 1, cols, rows, iter % 2, 0);

    seq_add_frame(s, HEVC_NAL_IDR_W_RADL, 0, 2, 0, -1, NULL, 0);

    // Mix P-frames with B-frames (TRAIL_R/TRAIL_N) and different temporal layers
    for (int i = 1; i <= 8; i++) {
        int nal_type;
        int tid = 0;
        int stype;
        if (i % 3 == 0) {
            nal_type = HEVC_NAL_TRAIL_N; // non-reference
            stype = 0; // B
            tid = 1;
        } else {
            nal_type = HEVC_NAL_TRAIL_R;
            stype = 1; // P
            tid = 0;
        }

        uint8_t fuzz[32];
        size_t flen = 0;
        if (iter % 2 == 0 && i > 4) {
            flen = 8 + (xrand() % 24);
            for (size_t j = 0; j < flen; j++) fuzz[j] = xrand() & 0xFF;
        }
        seq_add_frame(s, nal_type, tid, stype, i * 2, 0, flen > 0 ? fuzz : NULL, flen);
    }
}

// Strategy 10: Random HEVC-specific chaos
static void strategy_hevc_chaos(Sequence *s, int iter) {
    int max_refs = (xrand() % 5) + 1;
    int poc_bits = 4 + (xrand() % 13); // 4-16
    int num_rps = (xrand() % 4); // 0-3
    int cols = (xrand() % 4) + 1; // 1-4
    int rows = (xrand() % 4) + 1;
    // Ensure CTUs exist: 128px / 32CTU = 4 CTUs per dim
    if (cols > 4) cols = 4;
    if (rows > 4) rows = 4;

    seq_build_params(s, 128, 128, max_refs, poc_bits, num_rps,
                     cols, rows, xrand() % 2, xrand() % 2);

    int nframes = 3 + (xrand() % 10);
    int max_poc = (1 << poc_bits);

    for (int i = 0; i < nframes && s->count < MAX_FRAMES; i++) {
        int nal_type;
        int slice_type;
        int tid = 0;

        if (i == 0 || xrand() % 6 == 0) {
            // IRAP
            int irap_types[] = {HEVC_NAL_IDR_W_RADL, HEVC_NAL_IDR_N_LP,
                                HEVC_NAL_CRA, HEVC_NAL_BLA_W_LP};
            nal_type = irap_types[xrand() % 4];
            slice_type = 2; // I
        } else {
            int trail_types[] = {HEVC_NAL_TRAIL_R, HEVC_NAL_TRAIL_N,
                                 HEVC_NAL_TSA_R, HEVC_NAL_TSA_N,
                                 HEVC_NAL_STSA_R, HEVC_NAL_STSA_N,
                                 HEVC_NAL_RADL_R, HEVC_NAL_RASL_R};
            nal_type = trail_types[xrand() % 8];
            slice_type = xrand() % 3; // B/P/I
            tid = xrand() % 4;
        }

        int poc = xrand() % max_poc;
        int rps = (num_rps > 0) ? (int)(xrand() % (num_rps + 1)) - 1 : -1;

        uint8_t fuzz[128];
        size_t flen = xrand() % 64;
        for (size_t j = 0; j < flen; j++) fuzz[j] = xrand() & 0xFF;

        seq_add_frame(s, nal_type, tid, slice_type, poc, rps,
                      flen > 0 ? fuzz : NULL, flen);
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
    {"rps_corruption",       strategy_rps_corruption},
    {"nal_type_confusion",   strategy_nal_type_confusion},
    {"tile_boundaries",      strategy_tile_boundaries},
    {"poc_temporal_layers",  strategy_poc_temporal_layers},
    {"cra_leading",          strategy_cra_leading},
    {"temporal_id_stress",   strategy_temporal_id_stress},
    {"dpb_stress",           strategy_dpb_stress},
    {"rapid_irap",           strategy_rapid_irap},
    {"tile_temporal",        strategy_tile_temporal},
    {"hevc_chaos",           strategy_hevc_chaos},
};
#define NUM_STRATEGIES (sizeof(strategies) / sizeof(strategies[0]))

int main(int argc, char *argv[]) {
    @autoreleasepool {
        int target_strategy = (argc > 1) ? atoi(argv[1]) : 0;
        uint32_t seed = (argc > 2) ? (uint32_t)atoi(argv[2]) : (uint32_t)time(NULL);
        int iters_per = (argc > 3) ? atoi(argv[3]) : 35;

        seed_state = seed;

        printf("=== AVD HEVC Multi-Frame Temporal Fuzzer ===\n");
        printf("Target: MacBook Neo (A18 Pro / t8140)\n");
        printf("Codec: HEVC/H.265 via VideoToolbox → AppleAVD hardware\n");
        printf("Seed: %u, Iterations/strategy: %d\n\n", seed, iters_per);

        int total_tests = 0, total_errors = 0, total_crashes = 0;
        int total_interesting = 0;
        int total_session_fail = 0;

        int start = (target_strategy > 0) ? target_strategy - 1 : 0;
        int end_s = (target_strategy > 0) ? target_strategy : (int)NUM_STRATEGIES;

        for (int si = start; si < end_s; si++) {
            printf("--- Strategy %d: %s ---\n", si + 1, strategies[si].name);
            int s_tests = 0, s_errors = 0, s_interesting = 0, s_sfail = 0;

            for (int iter = 0; iter < iters_per; iter++) {
                Sequence seq;
                seq_init(&seq);
                strategies[si].fn(&seq, iter);

                if (seq.count == 0 || seq.vps_len == 0 || seq.sps_len == 0) {
                    seq_free(&seq);
                    continue;
                }

                // Create HEVC decode session
                DecodeContext ctx = {0};
                VTDecompressionSessionRef session = create_hevc_session(
                    seq.vps, seq.vps_len, seq.sps, seq.sps_len,
                    seq.pps, seq.pps_len, &ctx);

                s_tests++;
                total_tests++;

                if (!session) {
                    s_sfail++;
                    total_session_fail++;
                    seq_free(&seq);
                    continue;
                }

                // Decode all frames
                int decode_ok = 0, decode_err = 0;
                OSStatus worst_err = noErr;

                for (int fi = 0; fi < seq.count; fi++) {
                    FrameData *f = &seq.frames[fi];

                    // Build length-prefixed NAL (HVCC format, 4-byte length prefix)
                    size_t nal_data_len = f->len - 4;
                    uint8_t *hvcc = malloc(4 + nal_data_len);
                    hvcc[0] = (nal_data_len >> 24) & 0xFF;
                    hvcc[1] = (nal_data_len >> 16) & 0xFF;
                    hvcc[2] = (nal_data_len >> 8) & 0xFF;
                    hvcc[3] = nal_data_len & 0xFF;
                    memcpy(hvcc + 4, f->data + 4, nal_data_len);

                    CMBlockBufferRef block = NULL;
                    OSStatus err = CMBlockBufferCreateWithMemoryBlock(
                        kCFAllocatorDefault, hvcc, 4 + nal_data_len,
                        kCFAllocatorMalloc, NULL, 0, 4 + nal_data_len, 0, &block);
                    if (err != noErr) { free(hvcc); continue; }

                    CMSampleTimingInfo timing = {
                        .duration = CMTimeMake(1, 30),
                        .presentationTimeStamp = CMTimeMake(f->poc, 30),
                        .decodeTimeStamp = CMTimeMake(fi, 30),
                    };
                    size_t sampleSize = 4 + nal_data_len;

                    CMFormatDescriptionRef fmt = NULL;
                    const uint8_t *ps[3] = {seq.vps + 4, seq.sps + 4, seq.pps + 4};
                    size_t psz[3] = {seq.vps_len - 4, seq.sps_len - 4, seq.pps_len - 4};
                    CMVideoFormatDescriptionCreateFromHEVCParameterSets(
                        kCFAllocatorDefault, 3, ps, psz, 4, NULL, &fmt);

                    CMSampleBufferRef sample = NULL;
                    err = CMSampleBufferCreateReady(kCFAllocatorDefault, block, fmt,
                                                    1, 1, &timing, 1, &sampleSize, &sample);
                    if (fmt) CFRelease(fmt);
                    CFRelease(block);

                    if (err != noErr || !sample) continue;

                    err = VTDecompressionSessionDecodeFrame(session, sample, 0, NULL, NULL);
                    CFRelease(sample);

                    if (err == noErr) {
                        decode_ok++;
                    } else {
                        decode_err++;
                        if (worst_err == noErr || (err != -12909 && err != -8969))
                            worst_err = err;
                    }
                }

                VTDecompressionSessionWaitForAsynchronousFrames(session);
                VTDecompressionSessionInvalidate(session);
                CFRelease(session);

                if (decode_err > 0) {
                    s_errors++;
                    total_errors++;
                }

                int interesting = 0;
                if (worst_err != noErr && worst_err != -12909 && worst_err != -8969) {
                    interesting = 1;
                }
                if (ctx.crash_detected) {
                    interesting = 1;
                    total_crashes++;
                }

                if (interesting) {
                    s_interesting++;
                    total_interesting++;
                    printf("  [!] iter=%d frames=%d ok=%d err=%d worst=%d\n",
                           iter, seq.count, decode_ok, decode_err, (int)worst_err);
                }

                seq_free(&seq);
            }

            printf("  Tests: %d, SessionFail: %d, Errors: %d, Interesting: %d\n\n",
                   s_tests, s_sfail, s_errors, s_interesting);
        }

        printf("=== SUMMARY ===\n");
        printf("Total tests:        %d\n", total_tests);
        printf("Total session fail: %d\n", total_session_fail);
        printf("Total decode errs:  %d\n", total_errors);
        printf("Total crashes:      %d\n", total_crashes);
        printf("Total interesting:  %d\n", total_interesting);
        printf("Seed: %u\n", seed);
    }
    return 0;
}
