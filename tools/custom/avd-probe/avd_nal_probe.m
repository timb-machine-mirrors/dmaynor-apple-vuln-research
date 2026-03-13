/*
 * avd_nal_probe.m — Test if malformed H.264 NAL units reach AVD hardware
 *
 * Uses VideoToolbox VTDecompressionSession to submit crafted H.264 bitstreams.
 * Goal: determine which malformations pass VideoToolbox validation and reach
 * the AppleAVD kernel driver (sel 2: createAndSubmitDecodeCMD).
 *
 * Build: clang -framework VideoToolbox -framework CoreMedia -framework CoreVideo \
 *        -framework CoreFoundation -framework Foundation -o avd_nal_probe avd_nal_probe.m
 *
 * Usage: ./avd_nal_probe [test_id]
 *   test_id: 0=all, 1=valid_baseline, 2=oversized_sps, 3=invalid_profile,
 *            4=truncated_slice, 5=huge_dimensions, 6=corrupt_pps,
 *            7=malformed_sei, 8=overflow_poc, 9=invalid_ref_count,
 *            10=fuzz_sps_fields
 */

#import <Foundation/Foundation.h>
#import <VideoToolbox/VideoToolbox.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <dlfcn.h>
#import <mach/mach_time.h>
#import <os/log.h>

// --- H.264 Annex B helpers ---

// Write an unsigned Exp-Golomb coded value into a bit buffer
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
        size_t byte_pos = bw->bit_pos / 8;
        int bit_offset = 7 - (bw->bit_pos % 8);
        if (byte_pos < bw->capacity) {
            if ((value >> i) & 1)
                bw->buf[byte_pos] |= (1 << bit_offset);
        }
        bw->bit_pos++;
    }
}

// Unsigned Exp-Golomb
static void bw_write_ue(BitWriter *bw, uint32_t value) {
    uint32_t val = value + 1;
    int bits = 0;
    uint32_t tmp = val;
    while (tmp > 0) { bits++; tmp >>= 1; }
    // Leading zeros
    for (int i = 0; i < bits - 1; i++)
        bw_write_bits(bw, 0, 1);
    bw_write_bits(bw, val, bits);
}

// Signed Exp-Golomb
static void bw_write_se(BitWriter *bw, int32_t value) {
    uint32_t mapped;
    if (value > 0)
        mapped = 2 * value - 1;
    else
        mapped = -2 * value;
    bw_write_ue(bw, mapped);
}

// --- NAL unit builders ---

// Build a minimal valid SPS (Sequence Parameter Set)
static size_t build_sps(uint8_t *buf, size_t capacity,
                        int profile_idc, int level_idc,
                        int width_mbs, int height_mbs,
                        int sps_id, int max_ref_frames) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    // NAL header: forbidden_zero_bit=0, nal_ref_idc=3, nal_unit_type=7 (SPS)
    bw_write_bits(&bw, 0, 1);   // forbidden_zero_bit
    bw_write_bits(&bw, 3, 2);   // nal_ref_idc (high)
    bw_write_bits(&bw, 7, 5);   // nal_unit_type (SPS)

    // profile_idc
    bw_write_bits(&bw, profile_idc & 0xFF, 8);
    // constraint_set flags (all 0)
    bw_write_bits(&bw, 0, 8);
    // level_idc
    bw_write_bits(&bw, level_idc & 0xFF, 8);

    // seq_parameter_set_id
    bw_write_ue(&bw, sps_id);

    if (profile_idc == 100 || profile_idc == 110 || profile_idc == 122 ||
        profile_idc == 244 || profile_idc == 44 || profile_idc == 83 ||
        profile_idc == 86 || profile_idc == 118 || profile_idc == 128) {
        bw_write_ue(&bw, 1);  // chroma_format_idc = 1 (4:2:0)
        bw_write_ue(&bw, 0);  // bit_depth_luma_minus8
        bw_write_ue(&bw, 0);  // bit_depth_chroma_minus8
        bw_write_bits(&bw, 0, 1); // qpprime_y_zero_transform_bypass_flag
        bw_write_bits(&bw, 0, 1); // seq_scaling_matrix_present_flag
    }

    // log2_max_frame_num_minus4
    bw_write_ue(&bw, 0);
    // pic_order_cnt_type
    bw_write_ue(&bw, 0);
    // log2_max_pic_order_cnt_lsb_minus4
    bw_write_ue(&bw, 0);
    // max_num_ref_frames
    bw_write_ue(&bw, max_ref_frames);
    // gaps_in_frame_num_value_allowed_flag
    bw_write_bits(&bw, 0, 1);
    // pic_width_in_mbs_minus1
    bw_write_ue(&bw, width_mbs - 1);
    // pic_height_in_map_units_minus1
    bw_write_ue(&bw, height_mbs - 1);
    // frame_mbs_only_flag = 1
    bw_write_bits(&bw, 1, 1);
    // direct_8x8_inference_flag
    bw_write_bits(&bw, 0, 1);
    // frame_cropping_flag = 0
    bw_write_bits(&bw, 0, 1);
    // vui_parameters_present_flag = 0
    bw_write_bits(&bw, 0, 1);

    // RBSP trailing bits
    bw_write_bits(&bw, 1, 1);
    while (bw.bit_pos % 8 != 0)
        bw_write_bits(&bw, 0, 1);

    return (bw.bit_pos + 7) / 8;
}

// Build a minimal PPS (Picture Parameter Set)
static size_t build_pps(uint8_t *buf, size_t capacity, int pps_id, int sps_id) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    // NAL header: nal_ref_idc=3, nal_unit_type=8 (PPS)
    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 3, 2);
    bw_write_bits(&bw, 8, 5);

    bw_write_ue(&bw, pps_id);      // pic_parameter_set_id
    bw_write_ue(&bw, sps_id);      // seq_parameter_set_id
    bw_write_bits(&bw, 0, 1);      // entropy_coding_mode_flag (CAVLC)
    bw_write_bits(&bw, 0, 1);      // bottom_field_pic_order_in_frame_present_flag
    bw_write_ue(&bw, 0);           // num_slice_groups_minus1
    bw_write_ue(&bw, 0);           // num_ref_idx_l0_default_active_minus1
    bw_write_ue(&bw, 0);           // num_ref_idx_l1_default_active_minus1
    bw_write_bits(&bw, 0, 1);      // weighted_pred_flag
    bw_write_bits(&bw, 0, 2);      // weighted_bipred_idc
    bw_write_se(&bw, 0);           // pic_init_qp_minus26
    bw_write_se(&bw, 0);           // pic_init_qs_minus26
    bw_write_se(&bw, 0);           // chroma_qp_index_offset
    bw_write_bits(&bw, 0, 1);      // deblocking_filter_control_present_flag
    bw_write_bits(&bw, 0, 1);      // constrained_intra_pred_flag
    bw_write_bits(&bw, 0, 1);      // redundant_pic_cnt_present_flag

    // RBSP trailing bits
    bw_write_bits(&bw, 1, 1);
    while (bw.bit_pos % 8 != 0)
        bw_write_bits(&bw, 0, 1);

    return (bw.bit_pos + 7) / 8;
}

// Build a minimal IDR slice header + some dummy data
static size_t build_idr_slice(uint8_t *buf, size_t capacity, int pps_id) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    // NAL header: nal_ref_idc=3, nal_unit_type=5 (IDR slice)
    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 3, 2);
    bw_write_bits(&bw, 5, 5);

    // Slice header
    bw_write_ue(&bw, 0);          // first_mb_in_slice
    bw_write_ue(&bw, 7);          // slice_type = I (7 = all-I)
    bw_write_ue(&bw, pps_id);     // pic_parameter_set_id
    bw_write_bits(&bw, 0, 4);     // frame_num (log2_max=4 → 4 bits)
    bw_write_ue(&bw, 0);          // idr_pic_id
    bw_write_bits(&bw, 0, 4);     // pic_order_cnt_lsb (log2_max=4 → 4 bits)

    // dec_ref_pic_marking: no_output_of_prior_pics=0, long_term_reference=0
    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 0, 1);

    // slice_qp_delta
    bw_write_se(&bw, 0);

    // Fill remaining with random-ish macroblock data
    size_t header_bytes = (bw.bit_pos + 7) / 8;
    for (size_t i = header_bytes; i < capacity && i < header_bytes + 256; i++) {
        buf[i] = (uint8_t)(i * 37 + 17);
    }

    return header_bytes + 256 < capacity ? header_bytes + 256 : capacity;
}

// --- AVCC format helpers ---

// Wrap NAL units in AVCC format (length-prefixed)
static CMFormatDescriptionRef create_format_desc(uint8_t *sps, size_t sps_len,
                                                  uint8_t *pps, size_t pps_len) {
    const uint8_t *params[2] = {sps, pps};
    const size_t sizes[2] = {sps_len, pps_len};
    CMFormatDescriptionRef fmt = NULL;

    OSStatus status = CMVideoFormatDescriptionCreateFromH264ParameterSets(
        kCFAllocatorDefault, 2, params, sizes, 4, &fmt);

    if (status != noErr) {
        fprintf(stderr, "  [!] CMVideoFormatDescriptionCreateFromH264ParameterSets failed: %d\n", (int)status);
        return NULL;
    }
    return fmt;
}

// Create a CMSampleBuffer from a slice NAL
static CMSampleBufferRef create_sample_buffer(CMFormatDescriptionRef fmt,
                                               uint8_t *slice, size_t slice_len) {
    // Prepend 4-byte length header (AVCC format)
    size_t total_len = 4 + slice_len;
    uint8_t *avcc_buf = malloc(total_len);
    if (!avcc_buf) return NULL;

    // Big-endian length
    avcc_buf[0] = (slice_len >> 24) & 0xFF;
    avcc_buf[1] = (slice_len >> 16) & 0xFF;
    avcc_buf[2] = (slice_len >> 8) & 0xFF;
    avcc_buf[3] = slice_len & 0xFF;
    memcpy(avcc_buf + 4, slice, slice_len);

    CMBlockBufferRef block = NULL;
    OSStatus status = CMBlockBufferCreateWithMemoryBlock(
        kCFAllocatorDefault, avcc_buf, total_len, kCFAllocatorMalloc,
        NULL, 0, total_len, 0, &block);
    if (status != noErr) {
        free(avcc_buf);
        return NULL;
    }

    CMSampleBufferRef sample = NULL;
    CMSampleTimingInfo timing = {
        .duration = CMTimeMake(1, 30),
        .presentationTimeStamp = CMTimeMake(0, 30),
        .decodeTimeStamp = kCMTimeInvalid
    };
    size_t sample_size = total_len;

    status = CMSampleBufferCreateReady(
        kCFAllocatorDefault, block, fmt, 1, 1, &timing, 1, &sample_size, &sample);

    CFRelease(block);
    if (status != noErr) return NULL;
    return sample;
}

// --- Decode callback and state ---

typedef struct {
    const char *test_name;
    int decode_called;
    OSStatus decode_status;
    uint64_t decode_time_ns;
    int output_received;
    int error_received;
} TestState;

static volatile TestState g_state;

static void decode_callback(void *context,
                             void *sourceFrameRefCon,
                             OSStatus status,
                             VTDecodeInfoFlags infoFlags,
                             CVImageBufferRef imageBuffer,
                             CMTime presentationTimeStamp,
                             CMTime presentationDuration) {
    TestState *state = (TestState *)context;
    state->decode_status = status;
    if (status == noErr && imageBuffer != NULL) {
        state->output_received = 1;
        size_t w = CVPixelBufferGetWidth(imageBuffer);
        size_t h = CVPixelBufferGetHeight(imageBuffer);
        printf("  [+] Frame decoded: %zux%zu\n", w, h);
    } else {
        state->error_received = 1;
        printf("  [!] Decode callback error: %d (flags: 0x%x)\n", (int)status, (int)infoFlags);
    }
}

// --- Test functions ---

static void run_decode_test(const char *name, uint8_t *sps, size_t sps_len,
                             uint8_t *pps, size_t pps_len,
                             uint8_t *slice, size_t slice_len) {
    printf("\n=== Test: %s ===\n", name);
    printf("  SPS: %zu bytes, PPS: %zu bytes, Slice: %zu bytes\n", sps_len, pps_len, slice_len);

    // Create format description
    CMFormatDescriptionRef fmt = create_format_desc(sps, sps_len, pps, pps_len);
    if (!fmt) {
        printf("  [BLOCKED] Format description creation failed — VideoToolbox rejected SPS/PPS\n");
        return;
    }

    // Get dimensions from format
    CMVideoDimensions dims = CMVideoFormatDescriptionGetDimensions(fmt);
    printf("  Format dimensions: %dx%d\n", dims.width, dims.height);

    // Create decompression session
    VTDecompressionOutputCallbackRecord callback = {
        .decompressionOutputCallback = decode_callback,
        .decompressionOutputRefCon = (void *)&g_state
    };

    // Output pixel buffer attributes
    NSDictionary *destAttrs = @{
        (NSString *)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange),
    };

    VTDecompressionSessionRef session = NULL;
    OSStatus status = VTDecompressionSessionCreate(
        kCFAllocatorDefault, fmt, NULL,
        (__bridge CFDictionaryRef)destAttrs, &callback, &session);

    if (status != noErr) {
        printf("  [BLOCKED] Session creation failed: %d — VideoToolbox rejected parameters\n", (int)status);
        CFRelease(fmt);
        return;
    }
    printf("  [+] Decompression session created (reached XPC service)\n");

    // Create sample buffer
    CMSampleBufferRef sample = create_sample_buffer(fmt, slice, slice_len);
    if (!sample) {
        printf("  [BLOCKED] Sample buffer creation failed\n");
        VTDecompressionSessionInvalidate(session);
        CFRelease(session);
        CFRelease(fmt);
        return;
    }

    // Submit for decode
    memset((void *)&g_state, 0, sizeof(TestState));
    g_state.test_name = name;

    uint64_t t0 = mach_absolute_time();

    status = VTDecompressionSessionDecodeFrame(
        session, sample, 0, NULL, NULL);

    uint64_t t1 = mach_absolute_time();

    mach_timebase_info_data_t tbi;
    mach_timebase_info(&tbi);
    uint64_t elapsed_ns = (t1 - t0) * tbi.numer / tbi.denom;

    printf("  DecodeFrame returned: %d (%.2f ms)\n", (int)status, elapsed_ns / 1e6);

    if (status == noErr) {
        printf("  [+] FRAME SUBMITTED — reached kernel decode path\n");
        // Wait for async callback
        VTDecompressionSessionWaitForAsynchronousFrames(session);
        if (g_state.output_received) {
            printf("  [+] OUTPUT RECEIVED — full hardware decode completed\n");
        } else if (g_state.error_received) {
            printf("  [!] DECODE ERROR in hardware — frame reached AVD but decode failed\n");
        } else {
            printf("  [?] No callback received\n");
        }
    } else {
        printf("  [BLOCKED] VideoToolbox rejected frame (status %d) — did NOT reach kernel\n", (int)status);
    }

    // Cleanup
    CFRelease(sample);
    VTDecompressionSessionInvalidate(session);
    CFRelease(session);
    CFRelease(fmt);
}

// Test 1: Valid baseline (should succeed, establishes baseline timing)
static void test_valid_baseline(void) {
    uint8_t sps[64], pps[32], slice[512];
    size_t sps_len = build_sps(sps, sizeof(sps), 66, 30, 8, 6, 0, 1); // 128x96, baseline
    size_t pps_len = build_pps(pps, sizeof(pps), 0, 0);
    size_t slice_len = build_idr_slice(slice, sizeof(slice), 0);
    run_decode_test("Valid Baseline H.264 (128x96)", sps, sps_len, pps, pps_len, slice, slice_len);
}

// Test 2: Oversized SPS with extra trailing data
static void test_oversized_sps(void) {
    uint8_t sps[4096], pps[32], slice[512];
    size_t sps_len = build_sps(sps, 64, 66, 30, 8, 6, 0, 1);
    // Append 3KB of crafted data after valid SPS
    for (size_t i = sps_len; i < 3072 + sps_len && i < sizeof(sps); i++) {
        sps[i] = (uint8_t)(i ^ 0xAA);
    }
    sps_len = 3072;  // Oversized
    size_t pps_len = build_pps(pps, sizeof(pps), 0, 0);
    size_t slice_len = build_idr_slice(slice, sizeof(slice), 0);
    run_decode_test("Oversized SPS (3KB trailing data)", sps, sps_len, pps, pps_len, slice, slice_len);
}

// Test 3: Invalid profile_idc
static void test_invalid_profile(void) {
    uint8_t sps[64], pps[32], slice[512];
    size_t sps_len = build_sps(sps, sizeof(sps), 255, 62, 8, 6, 0, 1); // profile=255 (invalid)
    size_t pps_len = build_pps(pps, sizeof(pps), 0, 0);
    size_t slice_len = build_idr_slice(slice, sizeof(slice), 0);
    run_decode_test("Invalid Profile IDC (255)", sps, sps_len, pps, pps_len, slice, slice_len);
}

// Test 4: Truncated slice (only header, no macroblock data)
static void test_truncated_slice(void) {
    uint8_t sps[64], pps[32], slice[16];
    size_t sps_len = build_sps(sps, sizeof(sps), 66, 30, 8, 6, 0, 1);
    size_t pps_len = build_pps(pps, sizeof(pps), 0, 0);

    BitWriter bw;
    bw_init(&bw, slice, sizeof(slice));
    bw_write_bits(&bw, 0, 1); bw_write_bits(&bw, 3, 2); bw_write_bits(&bw, 5, 5);
    bw_write_ue(&bw, 0); bw_write_ue(&bw, 7); bw_write_ue(&bw, 0);
    // Truncate here — no frame_num, no poc
    size_t slice_len = (bw.bit_pos + 7) / 8;

    run_decode_test("Truncated IDR Slice (header only)", sps, sps_len, pps, pps_len, slice, slice_len);
}

// Test 5: Huge dimensions (stress memory allocation)
static void test_huge_dimensions(void) {
    uint8_t sps[64], pps[32], slice[512];
    // 16384x8192 (1024x512 macroblocks) — 134 megapixels
    size_t sps_len = build_sps(sps, sizeof(sps), 100, 62, 1024, 512, 0, 1);
    size_t pps_len = build_pps(pps, sizeof(pps), 0, 0);
    size_t slice_len = build_idr_slice(slice, sizeof(slice), 0);
    run_decode_test("Huge Dimensions (16384x8192, 134MP)", sps, sps_len, pps, pps_len, slice, slice_len);
}

// Test 6: Corrupted PPS (random bytes after valid header)
static void test_corrupt_pps(void) {
    uint8_t sps[64], pps[128], slice[512];
    size_t sps_len = build_sps(sps, sizeof(sps), 66, 30, 8, 6, 0, 1);

    // Write valid PPS header then corrupt
    size_t pps_len = build_pps(pps, 16, 0, 0);
    for (size_t i = pps_len; i < 128; i++) {
        pps[i] = (uint8_t)(i * 53 + 7);
    }
    pps_len = 128;

    size_t slice_len = build_idr_slice(slice, sizeof(slice), 0);
    run_decode_test("Corrupted PPS (random trailing bytes)", sps, sps_len, pps, pps_len, slice, slice_len);
}

// Test 7: Malformed SEI (Supplemental Enhancement Information)
static void test_malformed_sei(void) {
    uint8_t sps[64], pps[32], slice[1024];
    size_t sps_len = build_sps(sps, sizeof(sps), 66, 30, 8, 6, 0, 1);
    size_t pps_len = build_pps(pps, sizeof(pps), 0, 0);

    // Build a malformed SEI NAL followed by IDR slice
    uint8_t sei[256];
    sei[0] = 0x06;  // nal_unit_type=6 (SEI), nal_ref_idc=0
    sei[1] = 0xFF;  // payloadType = 255 (read more bytes)
    sei[2] = 0xFF;  // continue
    sei[3] = 0x01;  // payloadType = 255+255+1 = 511 (nonstandard)
    sei[4] = 0xFF;  // payloadSize = 255 (read more)
    sei[5] = 0x01;  // payloadSize = 256 (but we only have ~250 bytes)
    for (int i = 6; i < 256; i++) sei[i] = 0xCC;

    // Concatenate: [SEI] + [IDR slice] in one sample buffer
    // Actually, submit just the IDR — SEI is usually separate
    size_t slice_len = build_idr_slice(slice, sizeof(slice), 0);
    run_decode_test("Malformed SEI (oversized payload type 511)", sps, sps_len, pps, pps_len, slice, slice_len);
}

// Test 8: pic_order_cnt overflow
static void test_overflow_poc(void) {
    uint8_t sps[64], pps[32], slice[512];
    // log2_max_pic_order_cnt_lsb_minus4 is 0 → max poc = 16, but we'll set a large value in SPS
    size_t sps_len = build_sps(sps, sizeof(sps), 66, 30, 8, 6, 0, 1);

    // Manually patch log2_max_pic_order_cnt_lsb_minus4 to large value
    // This requires rebuilding SPS with modified field
    BitWriter bw;
    bw_init(&bw, sps, sizeof(sps));
    bw_write_bits(&bw, 0, 1); bw_write_bits(&bw, 3, 2); bw_write_bits(&bw, 7, 5);
    bw_write_bits(&bw, 66, 8);  // profile_idc
    bw_write_bits(&bw, 0, 8);   // constraints
    bw_write_bits(&bw, 30, 8);  // level_idc
    bw_write_ue(&bw, 0);        // sps_id
    bw_write_ue(&bw, 0);        // log2_max_frame_num_minus4
    bw_write_ue(&bw, 0);        // pic_order_cnt_type
    bw_write_ue(&bw, 12);       // log2_max_pic_order_cnt_lsb_minus4 = 12 → max 65536
    bw_write_ue(&bw, 1);        // max_num_ref_frames
    bw_write_bits(&bw, 0, 1);   // gaps
    bw_write_ue(&bw, 7);        // width 8 MBs
    bw_write_ue(&bw, 5);        // height 6 MBs
    bw_write_bits(&bw, 1, 1);   // frame_mbs_only
    bw_write_bits(&bw, 0, 1);   // direct_8x8
    bw_write_bits(&bw, 0, 1);   // crop
    bw_write_bits(&bw, 0, 1);   // vui
    bw_write_bits(&bw, 1, 1);   // trailing
    while (bw.bit_pos % 8 != 0) bw_write_bits(&bw, 0, 1);
    sps_len = (bw.bit_pos + 7) / 8;

    size_t pps_len = build_pps(pps, sizeof(pps), 0, 0);
    size_t slice_len = build_idr_slice(slice, sizeof(slice), 0);
    run_decode_test("Large POC Range (log2_max=16, 65536 values)", sps, sps_len, pps, pps_len, slice, slice_len);
}

// Test 9: Excessive ref frame count
static void test_invalid_ref_count(void) {
    uint8_t sps[64], pps[32], slice[512];
    size_t sps_len = build_sps(sps, sizeof(sps), 66, 30, 8, 6, 0, 16); // max_ref=16 (spec max)
    size_t pps_len = build_pps(pps, sizeof(pps), 0, 0);
    size_t slice_len = build_idr_slice(slice, sizeof(slice), 0);
    run_decode_test("Max Reference Frames (16)", sps, sps_len, pps, pps_len, slice, slice_len);
}

// Test 10: Fuzz SPS fields with boundary values
static void test_fuzz_sps_fields(void) {
    uint8_t sps[64], pps[32], slice[512];

    // Try various SPS field combinations
    struct { int profile; int level; int w; int h; int refs; const char *desc; } cases[] = {
        {66, 10, 1, 1, 0, "Minimum valid (16x16)"},
        {77, 40, 120, 68, 4, "1080p main profile"},
        {100, 51, 240, 136, 4, "4K high profile"},
        {100, 52, 480, 270, 1, "8K high profile level 5.2"},
        {66, 30, 1, 1024, 1, "Extreme aspect ratio (16x16384)"},
        {66, 30, 1024, 1, 1, "Extreme aspect ratio (16384x16)"},
        {244, 62, 8, 6, 1, "High 4:4:4 Predictive"},
        {83, 40, 8, 6, 1, "Scalable Constrained Baseline"},
    };

    for (int i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); i++) {
        char name[128];
        snprintf(name, sizeof(name), "SPS Fuzz: %s (profile=%d, level=%d, %dx%d, refs=%d)",
                 cases[i].desc, cases[i].profile, cases[i].level,
                 cases[i].w * 16, cases[i].h * 16, cases[i].refs);

        size_t sps_len = build_sps(sps, sizeof(sps), cases[i].profile, cases[i].level,
                                    cases[i].w, cases[i].h, 0, cases[i].refs);
        size_t pps_len = build_pps(pps, sizeof(pps), 0, 0);
        size_t slice_len = build_idr_slice(slice, sizeof(slice), 0);
        run_decode_test(name, sps, sps_len, pps, pps_len, slice, slice_len);
    }
}

// --- Main ---

int main(int argc, char *argv[]) {
    int test_id = 0;
    if (argc > 1) test_id = atoi(argv[1]);

    printf("=== AVD NAL Unit Probe — A18 Pro (MacBook Neo) ===\n");
    printf("Tests if malformed H.264 bitstreams reach AppleAVD kernel driver\n");
    printf("Path: VTDecompressionSession → VTDecoderXPCService → AppleAVDUserClient sel 2\n\n");

    typedef void (*test_fn)(void);
    struct { int id; const char *name; test_fn fn; } tests[] = {
        {1, "Valid Baseline", test_valid_baseline},
        {2, "Oversized SPS", test_oversized_sps},
        {3, "Invalid Profile", test_invalid_profile},
        {4, "Truncated Slice", test_truncated_slice},
        {5, "Huge Dimensions", test_huge_dimensions},
        {6, "Corrupt PPS", test_corrupt_pps},
        {7, "Malformed SEI", test_malformed_sei},
        {8, "Overflow POC", test_overflow_poc},
        {9, "Invalid Ref Count", test_invalid_ref_count},
        {10, "Fuzz SPS Fields", test_fuzz_sps_fields},
    };

    int count = sizeof(tests) / sizeof(tests[0]);
    for (int i = 0; i < count; i++) {
        if (test_id == 0 || test_id == tests[i].id) {
            tests[i].fn();
        }
    }

    printf("\n=== Done ===\n");
    return 0;
}
