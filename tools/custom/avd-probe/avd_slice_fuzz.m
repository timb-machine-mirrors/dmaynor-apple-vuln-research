/*
 * avd_slice_fuzz.m — Structure-aware H.264 slice fuzzer for AppleAVD
 *
 * Generates valid H.264 bitstreams (SPS+PPS pass VideoToolbox validation)
 * with targeted corruptions in slice data that reaches the hardware decoder.
 *
 * Targets the 64px-4096px "deep decode" range where AVD hardware actually
 * processes data (returns -12909 kVTVideoDecoderBadDataErr, not -8969 fast-reject).
 *
 * Mutation strategies:
 *   1. Slice header field corruption (first_mb, slice_type, qp_delta, ref overrides)
 *   2. Macroblock data bit-flips (single, burst, progressive)
 *   3. Slice data truncation (various points within the data)
 *   4. NAL unit type confusion (non-IDR where IDR expected, etc.)
 *   5. Multi-slice submissions (overlapping, out-of-order first_mb)
 *   6. CABAC vs CAVLC mismatch (PPS says one, data uses other)
 *   7. Extreme exp-golomb values in slice header
 *   8. Deblocking filter parameter corruption
 *   9. Reference picture list manipulation
 *  10. Weighted prediction table corruption
 *
 * Build:
 *   clang -framework VideoToolbox -framework CoreMedia -framework CoreVideo \
 *         -framework CoreFoundation -framework Foundation \
 *         -O2 -o avd_slice_fuzz avd_slice_fuzz.m
 *
 * Usage: ./avd_slice_fuzz [strategy] [seed] [count]
 *   strategy: 0=all, 1-10=specific strategy
 *   seed: random seed (default: time-based)
 *   count: iterations per strategy (default: 50)
 */

#import <Foundation/Foundation.h>
#import <VideoToolbox/VideoToolbox.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <mach/mach_time.h>
#import <sys/stat.h>
#import <dirent.h>
#import <dlfcn.h>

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
        size_t byte_pos = bw->bit_pos / 8;
        int bit_offset = 7 - (bw->bit_pos % 8);
        if (byte_pos < bw->capacity) {
            if ((value >> i) & 1)
                bw->buf[byte_pos] |= (1 << bit_offset);
        }
        bw->bit_pos++;
    }
}

static void bw_write_ue(BitWriter *bw, uint32_t value) {
    uint32_t val = value + 1;
    int bits = 0;
    uint32_t tmp = val;
    while (tmp > 0) { bits++; tmp >>= 1; }
    for (int i = 0; i < bits - 1; i++)
        bw_write_bits(bw, 0, 1);
    bw_write_bits(bw, val, bits);
}

static void bw_write_se(BitWriter *bw, int32_t value) {
    uint32_t mapped;
    if (value > 0) mapped = 2 * value - 1;
    else mapped = -2 * value;
    bw_write_ue(bw, mapped);
}

// ============================================================
// PRNG — xoshiro128** for reproducibility
// ============================================================

static uint32_t s_rng[4];

static uint32_t rotl(uint32_t x, int k) { return (x << k) | (x >> (32 - k)); }

static uint32_t rng_next(void) {
    uint32_t result = rotl(s_rng[1] * 5, 7) * 9;
    uint32_t t = s_rng[1] << 9;
    s_rng[2] ^= s_rng[0];
    s_rng[3] ^= s_rng[1];
    s_rng[1] ^= s_rng[2];
    s_rng[0] ^= s_rng[3];
    s_rng[2] ^= t;
    s_rng[3] = rotl(s_rng[3], 11);
    return result;
}

static void rng_seed(uint32_t seed) {
    // SplitMix32 to initialize
    for (int i = 0; i < 4; i++) {
        seed += 0x9e3779b9;
        uint32_t z = seed;
        z = (z ^ (z >> 16)) * 0x85ebca6b;
        z = (z ^ (z >> 13)) * 0xc2b2ae35;
        z = z ^ (z >> 16);
        s_rng[i] = z;
    }
}

static uint32_t rng_range(uint32_t min, uint32_t max) {
    if (min >= max) return min;
    return min + (rng_next() % (max - min + 1));
}

// ============================================================
// H.264 NAL builders
// ============================================================

// Dimensions in the "deep decode" range (64px - 4096px)
typedef struct {
    int width_mbs;
    int height_mbs;
    int profile_idc;   // 66=baseline, 77=main, 100=high
    int entropy_cabac;  // 0=CAVLC, 1=CABAC (only valid for main/high)
    int max_refs;
    int weighted_pred;
    int deblocking;
} StreamConfig;

static const StreamConfig CONFIGS[] = {
    // Various dimensions in the deep-decode range
    {8,   6,   66,  0, 1, 0, 0},  // 128x96 baseline CAVLC
    {16,  12,  66,  0, 1, 0, 0},  // 256x192 baseline
    {30,  17,  66,  0, 2, 0, 1},  // 480x272 baseline w/ deblock
    {60,  34,  77,  1, 2, 0, 1},  // 960x544 main CABAC
    {120, 68,  100, 1, 4, 0, 1},  // 1920x1088 high CABAC
    {240, 136, 100, 1, 4, 0, 1},  // 3840x2176 high CABAC (4K)
    {4,   4,   66,  0, 1, 0, 0},  // 64x64 minimum deep-decode
    {5,   5,   66,  0, 1, 0, 0},  // 80x80
    {8,   8,   100, 1, 1, 0, 0},  // 128x128 high
    {256, 144, 100, 1, 4, 1, 1},  // 4096x2304 weighted pred
};
#define N_CONFIGS (sizeof(CONFIGS) / sizeof(CONFIGS[0]))

static size_t build_sps(uint8_t *buf, size_t capacity, const StreamConfig *cfg, int sps_id) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    bw_write_bits(&bw, 0, 1);   // forbidden_zero_bit
    bw_write_bits(&bw, 3, 2);   // nal_ref_idc
    bw_write_bits(&bw, 7, 5);   // nal_unit_type = SPS

    bw_write_bits(&bw, cfg->profile_idc & 0xFF, 8);
    bw_write_bits(&bw, 0, 8);   // constraint flags
    bw_write_bits(&bw, 51, 8);  // level_idc (5.1 = generous)

    bw_write_ue(&bw, sps_id);

    if (cfg->profile_idc == 100 || cfg->profile_idc == 110 ||
        cfg->profile_idc == 122 || cfg->profile_idc == 244) {
        bw_write_ue(&bw, 1);        // chroma_format_idc = 4:2:0
        bw_write_ue(&bw, 0);        // bit_depth_luma_minus8
        bw_write_ue(&bw, 0);        // bit_depth_chroma_minus8
        bw_write_bits(&bw, 0, 1);   // qpprime_y_zero_transform_bypass
        bw_write_bits(&bw, 0, 1);   // seq_scaling_matrix_present
    }

    bw_write_ue(&bw, 0);                // log2_max_frame_num_minus4
    bw_write_ue(&bw, 0);                // pic_order_cnt_type
    bw_write_ue(&bw, 0);                // log2_max_pic_order_cnt_lsb_minus4
    bw_write_ue(&bw, cfg->max_refs);    // max_num_ref_frames
    bw_write_bits(&bw, 0, 1);           // gaps_in_frame_num
    bw_write_ue(&bw, cfg->width_mbs - 1);
    bw_write_ue(&bw, cfg->height_mbs - 1);
    bw_write_bits(&bw, 1, 1);           // frame_mbs_only
    bw_write_bits(&bw, 1, 1);           // direct_8x8_inference (required for high)
    bw_write_bits(&bw, 0, 1);           // frame_cropping
    bw_write_bits(&bw, 0, 1);           // vui_parameters_present

    bw_write_bits(&bw, 1, 1);
    while (bw.bit_pos % 8 != 0) bw_write_bits(&bw, 0, 1);

    return (bw.bit_pos + 7) / 8;
}

static size_t build_pps(uint8_t *buf, size_t capacity, const StreamConfig *cfg,
                         int pps_id, int sps_id) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 3, 2);
    bw_write_bits(&bw, 8, 5);   // PPS

    bw_write_ue(&bw, pps_id);
    bw_write_ue(&bw, sps_id);
    bw_write_bits(&bw, cfg->entropy_cabac, 1);  // entropy_coding_mode
    bw_write_bits(&bw, 0, 1);                   // bottom_field_pic_order
    bw_write_ue(&bw, 0);                        // num_slice_groups_minus1
    bw_write_ue(&bw, 0);                        // num_ref_idx_l0
    bw_write_ue(&bw, 0);                        // num_ref_idx_l1
    bw_write_bits(&bw, cfg->weighted_pred, 1);  // weighted_pred_flag
    bw_write_bits(&bw, 0, 2);                   // weighted_bipred_idc
    bw_write_se(&bw, 0);                        // pic_init_qp_minus26
    bw_write_se(&bw, 0);                        // pic_init_qs_minus26
    bw_write_se(&bw, 0);                        // chroma_qp_index_offset
    bw_write_bits(&bw, cfg->deblocking, 1);     // deblocking_filter_control
    bw_write_bits(&bw, 0, 1);                   // constrained_intra_pred
    bw_write_bits(&bw, 0, 1);                   // redundant_pic_cnt

    bw_write_bits(&bw, 1, 1);
    while (bw.bit_pos % 8 != 0) bw_write_bits(&bw, 0, 1);

    return (bw.bit_pos + 7) / 8;
}

// Build a valid IDR slice (type I) with filler macroblock data
static size_t build_valid_idr_slice(uint8_t *buf, size_t capacity,
                                     const StreamConfig *cfg, int pps_id,
                                     size_t fill_bytes) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    // NAL header
    bw_write_bits(&bw, 0, 1);   // forbidden_zero_bit
    bw_write_bits(&bw, 3, 2);   // nal_ref_idc
    bw_write_bits(&bw, 5, 5);   // nal_unit_type = IDR slice

    // Slice header
    bw_write_ue(&bw, 0);        // first_mb_in_slice
    bw_write_ue(&bw, 7);        // slice_type = I (all-I)
    bw_write_ue(&bw, pps_id);   // pic_parameter_set_id
    bw_write_bits(&bw, 0, 4);   // frame_num (log2_max=4 bits)
    bw_write_ue(&bw, 0);        // idr_pic_id
    bw_write_bits(&bw, 0, 4);   // pic_order_cnt_lsb

    // dec_ref_pic_marking for IDR
    bw_write_bits(&bw, 0, 1);   // no_output_of_prior_pics
    bw_write_bits(&bw, 0, 1);   // long_term_reference

    // slice_qp_delta
    bw_write_se(&bw, 0);

    if (cfg->deblocking) {
        // disable_deblocking_filter_idc
        bw_write_ue(&bw, 0);    // 0 = enabled
        bw_write_se(&bw, 0);    // slice_alpha_c0_offset_div2
        bw_write_se(&bw, 0);    // slice_beta_offset_div2
    }

    // Fill remaining with pseudo-macroblock data
    size_t header_bytes = (bw.bit_pos + 7) / 8;
    if (fill_bytes == 0) fill_bytes = 256;
    size_t end = header_bytes + fill_bytes;
    if (end > capacity) end = capacity;

    for (size_t i = header_bytes; i < end; i++) {
        buf[i] = (uint8_t)(i * 37 + 17);  // deterministic fill
    }

    return end;
}

// ============================================================
// VideoToolbox decode harness
// ============================================================

typedef struct {
    OSStatus decode_status;
    int output_received;
    int error_received;
} DecodeResult;

static volatile DecodeResult g_result;

static void decode_callback(void *ctx, void *srcRef, OSStatus status,
                              VTDecodeInfoFlags flags, CVImageBufferRef img,
                              CMTime pts, CMTime dur) {
    DecodeResult *r = (DecodeResult *)ctx;
    r->decode_status = status;
    if (status == noErr && img != NULL) {
        r->output_received = 1;
    } else {
        r->error_received = 1;
    }
}

typedef struct {
    int reached_kernel;    // DecodeFrame returned noErr (sent to XPC/kernel)
    int hw_error;          // Hardware returned error (decode attempted)
    int hw_success;        // Hardware decoded frame
    int vt_rejected;       // VideoToolbox rejected before kernel
    OSStatus vt_status;    // DecodeFrame return
    OSStatus hw_status;    // Callback status
    double elapsed_ms;
} FuzzResult;

static FuzzResult submit_frame(const StreamConfig *cfg,
                                uint8_t *sps, size_t sps_len,
                                uint8_t *pps, size_t pps_len,
                                uint8_t *slice, size_t slice_len) {
    FuzzResult fr = {0};

    const uint8_t *params[2] = {sps, pps};
    const size_t sizes[2] = {sps_len, pps_len};
    CMFormatDescriptionRef fmt = NULL;

    OSStatus st = CMVideoFormatDescriptionCreateFromH264ParameterSets(
        kCFAllocatorDefault, 2, params, sizes, 4, &fmt);
    if (st != noErr) { fr.vt_rejected = 1; fr.vt_status = st; return fr; }

    VTDecompressionOutputCallbackRecord cb = {
        .decompressionOutputCallback = decode_callback,
        .decompressionOutputRefCon = (void *)&g_result
    };
    NSDictionary *attrs = @{
        (NSString *)kCVPixelBufferPixelFormatTypeKey:
            @(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange),
    };

    VTDecompressionSessionRef session = NULL;
    st = VTDecompressionSessionCreate(kCFAllocatorDefault, fmt, NULL,
                                       (__bridge CFDictionaryRef)attrs, &cb, &session);
    if (st != noErr) { fr.vt_rejected = 1; fr.vt_status = st; CFRelease(fmt); return fr; }

    // AVCC length-prefix
    size_t total = 4 + slice_len;
    uint8_t *avcc = malloc(total);
    avcc[0] = (slice_len >> 24) & 0xFF;
    avcc[1] = (slice_len >> 16) & 0xFF;
    avcc[2] = (slice_len >> 8) & 0xFF;
    avcc[3] = slice_len & 0xFF;
    memcpy(avcc + 4, slice, slice_len);

    CMBlockBufferRef block = NULL;
    st = CMBlockBufferCreateWithMemoryBlock(kCFAllocatorDefault, avcc, total,
                                             kCFAllocatorMalloc, NULL, 0, total, 0, &block);
    if (st != noErr) {
        free(avcc);
        VTDecompressionSessionInvalidate(session); CFRelease(session); CFRelease(fmt);
        fr.vt_rejected = 1; fr.vt_status = st; return fr;
    }

    CMSampleBufferRef sample = NULL;
    CMSampleTimingInfo timing = {
        .duration = CMTimeMake(1, 30),
        .presentationTimeStamp = CMTimeMake(0, 30),
        .decodeTimeStamp = kCMTimeInvalid
    };
    size_t sz = total;
    st = CMSampleBufferCreateReady(kCFAllocatorDefault, block, fmt, 1, 1, &timing, 1, &sz, &sample);
    CFRelease(block);
    if (st != noErr) {
        VTDecompressionSessionInvalidate(session); CFRelease(session); CFRelease(fmt);
        fr.vt_rejected = 1; fr.vt_status = st; return fr;
    }

    memset((void *)&g_result, 0, sizeof(g_result));
    mach_timebase_info_data_t tbi;
    mach_timebase_info(&tbi);

    uint64_t t0 = mach_absolute_time();
    st = VTDecompressionSessionDecodeFrame(session, sample, 0, NULL, NULL);
    fr.vt_status = st;

    if (st == noErr) {
        fr.reached_kernel = 1;
        VTDecompressionSessionWaitForAsynchronousFrames(session);
        uint64_t t1 = mach_absolute_time();
        fr.elapsed_ms = ((t1 - t0) * tbi.numer / tbi.denom) / 1e6;
        fr.hw_status = g_result.decode_status;
        fr.hw_success = g_result.output_received;
        fr.hw_error = g_result.error_received;
    } else {
        uint64_t t1 = mach_absolute_time();
        fr.elapsed_ms = ((t1 - t0) * tbi.numer / tbi.denom) / 1e6;
        fr.vt_rejected = 1;
    }

    CFRelease(sample);
    VTDecompressionSessionInvalidate(session);
    CFRelease(session);
    CFRelease(fmt);
    return fr;
}

// ============================================================
// Crash report monitoring
// ============================================================

static int count_crash_reports(void) {
    int count = 0;
    const char *dirs[] = {
        "/Library/Logs/DiagnosticReports",
        NULL  // user dir added below
    };
    NSString *userDir = [NSString stringWithFormat:@"%@/Library/Logs/DiagnosticReports",
                          NSHomeDirectory()];

    for (int d = 0; d < 2; d++) {
        const char *path = (d == 0) ? dirs[0] : [userDir UTF8String];
        DIR *dir = opendir(path);
        if (!dir) continue;
        struct dirent *e;
        while ((e = readdir(dir)) != NULL) {
            if (strstr(e->d_name, ".panic") || strstr(e->d_name, ".ips"))
                count++;
        }
        closedir(dir);
    }
    return count;
}

// ============================================================
// Mutation strategies
// ============================================================

// Strategy 1: Slice header field corruptions
// Mutate slice header fields while keeping SPS/PPS valid
static size_t mutate_slice_header(uint8_t *buf, size_t capacity,
                                   const StreamConfig *cfg, int pps_id, int iter) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    // Vary NAL header
    int nal_type = 5;  // IDR by default
    int nal_ref_idc = 3;

    // Some iterations: use non-IDR type (1=non-IDR slice)
    if (iter % 7 == 0) nal_type = 1;
    // Some: use nal_ref_idc=0 (non-reference)
    if (iter % 11 == 0) nal_ref_idc = 0;

    bw_write_bits(&bw, 0, 1);          // forbidden_zero_bit
    bw_write_bits(&bw, nal_ref_idc, 2);
    bw_write_bits(&bw, nal_type, 5);

    // first_mb_in_slice — try various values including out-of-range
    uint32_t first_mb = 0;
    int total_mbs = cfg->width_mbs * cfg->height_mbs;
    switch (iter % 8) {
        case 0: first_mb = 0; break;                              // valid start
        case 1: first_mb = total_mbs / 2; break;                  // middle
        case 2: first_mb = total_mbs - 1; break;                  // last MB
        case 3: first_mb = total_mbs; break;                      // one past end
        case 4: first_mb = total_mbs * 2; break;                  // way past end
        case 5: first_mb = 0xFFFF; break;                         // large value
        case 6: first_mb = rng_range(0, total_mbs * 4); break;    // random
        case 7: first_mb = rng_range(0, 0xFFFFF); break;          // very large
    }
    bw_write_ue(&bw, first_mb);

    // slice_type — mix valid and invalid
    uint32_t slice_type = 7;  // I-slice
    switch (iter % 6) {
        case 0: slice_type = 7; break;   // I (all)
        case 1: slice_type = 2; break;   // I
        case 2: slice_type = 0; break;   // P (invalid for IDR without refs)
        case 3: slice_type = 1; break;   // B (invalid for IDR)
        case 4: slice_type = 5; break;   // P (all)
        case 5: slice_type = rng_range(0, 12); break;  // random
    }
    bw_write_ue(&bw, slice_type);

    bw_write_ue(&bw, pps_id);

    // frame_num (log2_max_frame_num=4, so 4 bits)
    uint32_t frame_num = (iter % 3 == 0) ? rng_range(0, 15) : 0;
    bw_write_bits(&bw, frame_num, 4);

    if (nal_type == 5) {
        // idr_pic_id
        uint32_t idr_id = (iter % 4 == 0) ? rng_range(0, 0xFFFF) : 0;
        bw_write_ue(&bw, idr_id);
    }

    // pic_order_cnt_lsb (4 bits)
    bw_write_bits(&bw, rng_range(0, 15), 4);

    if (nal_type == 5) {
        bw_write_bits(&bw, 0, 1);  // no_output_of_prior_pics
        bw_write_bits(&bw, 0, 1);  // long_term_reference
    }

    // slice_qp_delta — try extreme values
    int32_t qp_delta = 0;
    switch (iter % 5) {
        case 0: qp_delta = 0; break;
        case 1: qp_delta = 26; break;    // max valid
        case 2: qp_delta = -26; break;   // min valid
        case 3: qp_delta = 51; break;    // out of range
        case 4: qp_delta = (int32_t)rng_range(0, 200) - 100; break;
    }
    bw_write_se(&bw, qp_delta);

    if (cfg->deblocking) {
        uint32_t disable_deblock = rng_range(0, 2);
        bw_write_ue(&bw, disable_deblock);
        if (disable_deblock != 1) {
            bw_write_se(&bw, (int32_t)rng_range(0, 12) - 6);  // alpha offset
            bw_write_se(&bw, (int32_t)rng_range(0, 12) - 6);  // beta offset
        }
    }

    // Fill macroblock data
    size_t hdr_bytes = (bw.bit_pos + 7) / 8;
    size_t fill = rng_range(64, 512);
    size_t end = hdr_bytes + fill;
    if (end > capacity) end = capacity;
    for (size_t i = hdr_bytes; i < end; i++)
        buf[i] = (uint8_t)rng_next();

    return end;
}

// Strategy 2: Bit-flip mutations on valid slice data
static size_t mutate_bitflips(uint8_t *buf, size_t capacity,
                               const StreamConfig *cfg, int pps_id, int iter) {
    // Start with valid slice
    size_t len = build_valid_idr_slice(buf, capacity, cfg, pps_id, 512);

    int flip_mode = iter % 4;
    switch (flip_mode) {
        case 0: {
            // Single bit flip at random position
            size_t pos = rng_range(1, len - 1);  // skip NAL header byte
            int bit = rng_range(0, 7);
            buf[pos] ^= (1 << bit);
            break;
        }
        case 1: {
            // Burst flip: 1-4 consecutive bytes
            size_t pos = rng_range(1, len > 8 ? len - 8 : 1);
            int burst = rng_range(1, 4);
            for (int i = 0; i < burst && pos + i < len; i++)
                buf[pos + i] ^= (uint8_t)rng_next();
            break;
        }
        case 2: {
            // Progressive: flip every Nth byte
            int stride = rng_range(2, 16);
            for (size_t i = 1; i < len; i += stride)
                buf[i] ^= (uint8_t)rng_next();
            break;
        }
        case 3: {
            // Targeted: flip only in slice header area (bytes 1-8)
            size_t start = 1;
            size_t end = (len > 10) ? 10 : len;
            for (size_t i = start; i < end; i++) {
                if (rng_range(0, 1))
                    buf[i] ^= (1 << rng_range(0, 7));
            }
            break;
        }
    }
    return len;
}

// Strategy 3: Slice data truncation
static size_t mutate_truncation(uint8_t *buf, size_t capacity,
                                 const StreamConfig *cfg, int pps_id, int iter) {
    // Build a generous slice
    size_t full_len = build_valid_idr_slice(buf, capacity, cfg, pps_id, 1024);

    // Truncate at various points
    size_t trunc_len;
    switch (iter % 6) {
        case 0: trunc_len = 1; break;            // just NAL header
        case 1: trunc_len = 2; break;            // partial slice header
        case 2: trunc_len = 4; break;            // mid slice header
        case 3: trunc_len = 8; break;            // end of slice header
        case 4: trunc_len = full_len / 2; break; // half data
        case 5: trunc_len = rng_range(1, full_len); break;
    }
    if (trunc_len > full_len) trunc_len = full_len;
    return trunc_len;
}

// Strategy 4: NAL unit type confusion
static size_t mutate_nal_type(uint8_t *buf, size_t capacity,
                               const StreamConfig *cfg, int pps_id, int iter) {
    size_t len = build_valid_idr_slice(buf, capacity, cfg, pps_id, 256);

    // Replace NAL type byte
    uint8_t nal_types[] = {
        0x01,  // non-IDR slice, ref_idc=0
        0x21,  // non-IDR slice, ref_idc=1
        0x41,  // non-IDR slice, ref_idc=2
        0x65,  // IDR slice, ref_idc=3
        0x06,  // SEI
        0x09,  // AUD (access unit delimiter)
        0x0A,  // end of sequence
        0x0B,  // end of stream
        0x0C,  // filler data
        0x0D,  // SPS extension
        0x0E,  // prefix NAL
        0x0F,  // subset SPS
        0x13,  // coded slice of auxiliary picture
        0x14,  // coded slice extension
        0x15,  // coded slice extension for depth
        0x1F,  // unspecified (31)
        0x60,  // forbidden_zero_bit=0, ref=3, type=0 (unspecified)
        0x7F,  // max without forbidden bit
        0x80,  // forbidden_zero_bit=1 (INVALID)
        0xFF,  // all bits set (INVALID)
    };

    int idx = iter % (sizeof(nal_types) / sizeof(nal_types[0]));
    buf[0] = nal_types[idx];

    return len;
}

// Strategy 5: Multi-slice (multiple NAL units in one sample)
static size_t mutate_multi_slice(uint8_t *buf, size_t capacity,
                                  const StreamConfig *cfg, int pps_id, int iter) {
    // Build two slices concatenated (AVCC format: each with 4-byte length prefix)
    // Actually in AVCC, the length prefix is handled by the harness.
    // Here we just put raw NAL data — the harness wraps with one length.
    // For multi-NAL, we need to handle this differently.

    // Build first slice normally
    size_t s1_len = build_valid_idr_slice(buf, capacity / 2, cfg, pps_id, 128);

    // Build second slice with overlapping first_mb
    uint8_t s2[512];
    BitWriter bw;
    bw_init(&bw, s2, sizeof(s2));

    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 3, 2);
    bw_write_bits(&bw, 5, 5);  // IDR

    // Overlapping first_mb
    int total_mbs = cfg->width_mbs * cfg->height_mbs;
    uint32_t first_mb;
    switch (iter % 4) {
        case 0: first_mb = 0; break;               // duplicate first slice
        case 1: first_mb = total_mbs / 2; break;    // overlap middle
        case 2: first_mb = total_mbs; break;         // past end
        case 3: first_mb = rng_range(0, total_mbs * 2); break;
    }
    bw_write_ue(&bw, first_mb);
    bw_write_ue(&bw, 7);      // I slice
    bw_write_ue(&bw, pps_id);
    bw_write_bits(&bw, 0, 4); // frame_num
    bw_write_ue(&bw, 1);      // idr_pic_id (different from first)
    bw_write_bits(&bw, 0, 4); // poc
    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 0, 1);
    bw_write_se(&bw, 0);

    if (cfg->deblocking) {
        bw_write_ue(&bw, 0);
        bw_write_se(&bw, 0);
        bw_write_se(&bw, 0);
    }

    size_t s2_hdr = (bw.bit_pos + 7) / 8;
    for (size_t i = s2_hdr; i < sizeof(s2) && i < s2_hdr + 128; i++)
        s2[i] = (uint8_t)rng_next();
    size_t s2_len = s2_hdr + 128;

    // Concatenate: we put both NALs in the buffer with Annex B start codes
    // But AVCC format requires length prefixes, which our harness adds for one NAL.
    // Instead, just submit the first slice with corrupted second-half data
    // that looks like a partial second NAL.
    if (s1_len + s2_len > capacity) s2_len = capacity - s1_len;
    memcpy(buf + s1_len, s2, s2_len);

    return s1_len + s2_len;
}

// Strategy 6: CABAC/CAVLC mismatch
static size_t mutate_entropy_mismatch(uint8_t *buf, size_t capacity,
                                       const StreamConfig *cfg, int pps_id, int iter) {
    // Build slice with data that looks like CABAC when PPS says CAVLC (or vice versa)
    size_t len = build_valid_idr_slice(buf, capacity, cfg, pps_id, 256);

    if (cfg->entropy_cabac) {
        // PPS says CABAC. Fill with CAVLC-like data (lots of exp-golomb patterns)
        for (size_t i = 8; i < len; i++) {
            // Exp-golomb patterns: many leading zeros followed by value bits
            buf[i] = (uint8_t)(rng_range(0, 3) == 0 ? 0x00 : rng_next());
        }
    } else {
        // PPS says CAVLC. Fill with CABAC-like data (arithmetic coding patterns)
        // CABAC data has more uniform distribution
        for (size_t i = 8; i < len; i++) {
            buf[i] = (uint8_t)rng_next();
        }
    }

    return len;
}

// Strategy 7: Extreme exp-golomb values in slice header
static size_t mutate_extreme_expgolomb(uint8_t *buf, size_t capacity,
                                        const StreamConfig *cfg, int pps_id, int iter) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 3, 2);
    bw_write_bits(&bw, 5, 5);  // IDR

    // Extreme exp-golomb values stress the parser
    uint32_t extreme_vals[] = {
        0, 1, 127, 128, 255, 256, 511, 512,
        1023, 1024, 2047, 4095, 8191, 16383, 32767,
        65534,  // near max for 16-bit
        0xFFFE, // max safe ue value
    };
    int n_extreme = sizeof(extreme_vals) / sizeof(extreme_vals[0]);

    // first_mb
    bw_write_ue(&bw, extreme_vals[iter % n_extreme]);
    // slice_type
    bw_write_ue(&bw, extreme_vals[(iter + 3) % n_extreme] % 10);
    // pps_id
    bw_write_ue(&bw, pps_id);
    // frame_num
    bw_write_bits(&bw, 0, 4);
    // idr_pic_id
    bw_write_ue(&bw, extreme_vals[(iter + 5) % n_extreme]);
    // poc
    bw_write_bits(&bw, 0, 4);
    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 0, 1);
    // qp_delta with extreme values
    int32_t qp = (int32_t)(extreme_vals[(iter + 7) % n_extreme]) - 8192;
    bw_write_se(&bw, qp);

    size_t hdr = (bw.bit_pos + 7) / 8;
    size_t fill = rng_range(64, 256);
    size_t end = hdr + fill;
    if (end > capacity) end = capacity;
    for (size_t i = hdr; i < end; i++) buf[i] = (uint8_t)rng_next();

    return end;
}

// Strategy 8: Deblocking filter parameter corruption
static size_t mutate_deblock_params(uint8_t *buf, size_t capacity,
                                     const StreamConfig *cfg, int pps_id, int iter) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 3, 2);
    bw_write_bits(&bw, 5, 5);  // IDR

    bw_write_ue(&bw, 0);        // first_mb
    bw_write_ue(&bw, 7);        // I slice
    bw_write_ue(&bw, pps_id);
    bw_write_bits(&bw, 0, 4);   // frame_num
    bw_write_ue(&bw, 0);        // idr_pic_id
    bw_write_bits(&bw, 0, 4);   // poc
    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 0, 1);
    bw_write_se(&bw, 0);        // qp_delta

    // Deblocking params (even if PPS doesn't set deblocking_filter_control,
    // some decoders still read these if present)
    if (cfg->deblocking) {
        // disable_deblocking_filter_idc: spec says 0-2, try 3+
        uint32_t disable_idc;
        switch (iter % 5) {
            case 0: disable_idc = 0; break;   // normal
            case 1: disable_idc = 1; break;   // disabled
            case 2: disable_idc = 2; break;   // disabled at slice boundary
            case 3: disable_idc = 3; break;   // INVALID per spec
            case 4: disable_idc = rng_range(3, 255); break;
        }
        bw_write_ue(&bw, disable_idc);

        if (disable_idc != 1) {
            // Extreme alpha/beta offsets (spec: -6 to +6)
            int32_t alpha, beta;
            switch (iter % 4) {
                case 0: alpha = 6; beta = 6; break;       // max valid
                case 1: alpha = -6; beta = -6; break;     // min valid
                case 2: alpha = 100; beta = -100; break;  // way out of range
                case 3:
                    alpha = (int32_t)rng_range(0, 200) - 100;
                    beta = (int32_t)rng_range(0, 200) - 100;
                    break;
            }
            bw_write_se(&bw, alpha);
            bw_write_se(&bw, beta);
        }
    }

    size_t hdr = (bw.bit_pos + 7) / 8;
    size_t end = hdr + rng_range(128, 512);
    if (end > capacity) end = capacity;
    for (size_t i = hdr; i < end; i++) buf[i] = (uint8_t)rng_next();

    return end;
}

// Strategy 9: Reference picture list manipulation (for P/B slices)
static size_t mutate_ref_pic_list(uint8_t *buf, size_t capacity,
                                   const StreamConfig *cfg, int pps_id, int iter) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    // Use non-IDR NAL type so we can claim P/B slice with ref lists
    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 3, 2);
    bw_write_bits(&bw, 1, 5);  // non-IDR coded slice

    bw_write_ue(&bw, 0);        // first_mb
    bw_write_ue(&bw, 0);        // P slice
    bw_write_ue(&bw, pps_id);
    bw_write_bits(&bw, 1, 4);   // frame_num = 1 (not IDR)
    bw_write_bits(&bw, 1, 4);   // poc = 1

    // ref_pic_list_modification
    bw_write_bits(&bw, 1, 1);   // ref_pic_list_modification_flag_l0 = 1

    // Write modification operations
    switch (iter % 4) {
        case 0:
            // Subtract from reference index
            bw_write_ue(&bw, 0);    // modification_of_pic_nums_idc = 0
            bw_write_ue(&bw, rng_range(0, 0xFFFF));  // abs_diff_pic_num_minus1
            bw_write_ue(&bw, 3);    // end
            break;
        case 1:
            // Add to reference index
            bw_write_ue(&bw, 1);
            bw_write_ue(&bw, rng_range(0, 0xFFFF));
            bw_write_ue(&bw, 3);
            break;
        case 2:
            // Long-term reference
            bw_write_ue(&bw, 2);
            bw_write_ue(&bw, rng_range(0, 0xFFFF));
            bw_write_ue(&bw, 3);
            break;
        case 3:
            // Multiple operations
            for (int i = 0; i < rng_range(2, 8); i++) {
                bw_write_ue(&bw, rng_range(0, 2));
                bw_write_ue(&bw, rng_range(0, 0xFFF));
            }
            bw_write_ue(&bw, 3);    // end
            break;
    }

    // dec_ref_pic_marking
    bw_write_bits(&bw, 1, 1);   // adaptive_ref_pic_marking_mode = 1
    switch (iter % 3) {
        case 0:
            bw_write_ue(&bw, 1);    // short-term → unused
            bw_write_ue(&bw, rng_range(0, 0xFFF));
            bw_write_ue(&bw, 0);    // end
            break;
        case 1:
            bw_write_ue(&bw, 3);    // assign long-term
            bw_write_ue(&bw, rng_range(0, 0xFFF));
            bw_write_ue(&bw, rng_range(0, 0xFFF));
            bw_write_ue(&bw, 0);
            break;
        case 2:
            // Multiple marking operations
            for (int i = 0; i < rng_range(2, 6); i++) {
                bw_write_ue(&bw, rng_range(1, 5));
                bw_write_ue(&bw, rng_range(0, 0xFFF));
                if (rng_range(0, 1)) bw_write_ue(&bw, rng_range(0, 0xFFF));
            }
            bw_write_ue(&bw, 0);
            break;
    }

    bw_write_se(&bw, 0);  // qp_delta

    size_t hdr = (bw.bit_pos + 7) / 8;
    size_t end = hdr + rng_range(64, 256);
    if (end > capacity) end = capacity;
    for (size_t i = hdr; i < end; i++) buf[i] = (uint8_t)rng_next();

    return end;
}

// Strategy 10: Weighted prediction table corruption
static size_t mutate_weighted_pred(uint8_t *buf, size_t capacity,
                                    const StreamConfig *cfg, int pps_id, int iter) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    // Non-IDR P slice with weighted prediction
    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 2, 2);  // ref_idc=1
    bw_write_bits(&bw, 1, 5);  // non-IDR

    bw_write_ue(&bw, 0);        // first_mb
    bw_write_ue(&bw, 0);        // P slice
    bw_write_ue(&bw, pps_id);
    bw_write_bits(&bw, 1, 4);   // frame_num
    bw_write_bits(&bw, 1, 4);   // poc

    // ref_pic_list_modification: no
    bw_write_bits(&bw, 0, 1);

    // dec_ref_pic_marking: default
    bw_write_bits(&bw, 0, 1);

    // pred_weight_table (present because weighted_pred_flag=1 in PPS)
    if (cfg->weighted_pred) {
        // luma_log2_weight_denom
        uint32_t luma_denom = rng_range(0, 7);
        bw_write_ue(&bw, luma_denom);
        // chroma_log2_weight_denom
        bw_write_ue(&bw, rng_range(0, 7));

        // For each reference (num_ref_idx_l0 from PPS = 1)
        int n_refs = 1;
        for (int i = 0; i < n_refs; i++) {
            // luma_weight_flag
            bw_write_bits(&bw, 1, 1);
            // luma_weight
            int32_t weight, offset;
            switch (iter % 4) {
                case 0: weight = 1 << luma_denom; offset = 0; break;   // identity
                case 1: weight = 127; offset = -128; break;             // extreme
                case 2: weight = -128; offset = 127; break;             // negative extreme
                case 3:
                    weight = (int32_t)rng_range(0, 255) - 128;
                    offset = (int32_t)rng_range(0, 255) - 128;
                    break;
            }
            bw_write_se(&bw, weight);
            bw_write_se(&bw, offset);

            // chroma_weight_flag
            bw_write_bits(&bw, 1, 1);
            for (int c = 0; c < 2; c++) {
                bw_write_se(&bw, (int32_t)rng_range(0, 255) - 128);
                bw_write_se(&bw, (int32_t)rng_range(0, 255) - 128);
            }
        }
    }

    bw_write_se(&bw, 0);  // qp_delta

    if (cfg->deblocking) {
        bw_write_ue(&bw, 0);
        bw_write_se(&bw, 0);
        bw_write_se(&bw, 0);
    }

    size_t hdr = (bw.bit_pos + 7) / 8;
    size_t end = hdr + rng_range(64, 256);
    if (end > capacity) end = capacity;
    for (size_t i = hdr; i < end; i++) buf[i] = (uint8_t)rng_next();

    return end;
}

// ============================================================
// Strategy dispatch
// ============================================================

typedef size_t (*mutate_fn)(uint8_t *, size_t, const StreamConfig *, int, int);

static const struct {
    const char *name;
    mutate_fn fn;
} STRATEGIES[] = {
    {"slice_header_fields",    mutate_slice_header},
    {"bitflip_mutations",      mutate_bitflips},
    {"slice_truncation",       mutate_truncation},
    {"nal_type_confusion",     mutate_nal_type},
    {"multi_slice_overlap",    mutate_multi_slice},
    {"entropy_mismatch",       mutate_entropy_mismatch},
    {"extreme_expgolomb",      mutate_extreme_expgolomb},
    {"deblock_param_corrupt",  mutate_deblock_params},
    {"ref_pic_list_manip",     mutate_ref_pic_list},
    {"weighted_pred_corrupt",  mutate_weighted_pred},
};
#define N_STRATEGIES (sizeof(STRATEGIES) / sizeof(STRATEGIES[0]))

// ============================================================
// Main
// ============================================================

int main(int argc, char *argv[]) {
    @autoreleasepool {
        int strategy_filter = 0;  // 0 = all
        uint32_t seed = (uint32_t)time(NULL);
        int count = 50;

        if (argc > 1) strategy_filter = atoi(argv[1]);
        if (argc > 2) seed = (uint32_t)atoi(argv[2]);
        if (argc > 3) count = atoi(argv[3]);

        rng_seed(seed);

        printf("=== AVD Structure-Aware Slice Fuzzer — A18 Pro ===\n");
        printf("Seed: %u, Iterations per strategy: %d\n", seed, count);
        printf("Target: 64-4096px deep decode range (hardware processes data)\n");
        printf("Path: VTDecompressionSession → XPC → AppleAVD kernel → hardware\n\n");

        int crash_before = count_crash_reports();
        printf("Crash reports before: %d\n\n", crash_before);

        // Stats
        int total_tests = 0;
        int total_kernel_reach = 0;
        int total_hw_error = 0;
        int total_hw_success = 0;
        int total_vt_reject = 0;

        // Per-strategy stats
        typedef struct {
            int tests;
            int kernel_reach;
            int hw_error;
            int hw_success;
            int vt_reject;
            double max_time_ms;
            int interesting;  // unexpected results
        } StratStats;

        StratStats strat_stats[N_STRATEGIES] = {0};

        for (int s = 0; s < (int)N_STRATEGIES; s++) {
            if (strategy_filter > 0 && strategy_filter != s + 1) continue;

            printf("━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n");
            printf("Strategy %d: %s\n", s + 1, STRATEGIES[s].name);
            printf("━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n");

            for (int iter = 0; iter < count; iter++) {
                // Pick a random config from the deep-decode range
                int ci = rng_range(0, N_CONFIGS - 1);
                const StreamConfig *cfg = &CONFIGS[ci];

                uint8_t sps[128], pps[64], slice[4096];
                size_t sps_len = build_sps(sps, sizeof(sps), cfg, 0);
                size_t pps_len = build_pps(pps, sizeof(pps), cfg, 0, 0);

                // Apply mutation
                size_t slice_len = STRATEGIES[s].fn(slice, sizeof(slice), cfg, 0, iter);

                // Submit
                FuzzResult fr = submit_frame(cfg, sps, sps_len, pps, pps_len, slice, slice_len);

                // Classify result
                const char *tag;
                if (fr.hw_success) {
                    tag = "HW_SUCCESS";
                    strat_stats[s].hw_success++;
                    total_hw_success++;
                } else if (fr.hw_error) {
                    tag = "HW_ERROR";
                    strat_stats[s].hw_error++;
                    total_hw_error++;
                } else if (fr.reached_kernel) {
                    tag = "KERNEL_REACH";
                    strat_stats[s].kernel_reach++;
                    total_kernel_reach++;
                } else {
                    tag = "VT_REJECT";
                    strat_stats[s].vt_reject++;
                    total_vt_reject++;
                }

                strat_stats[s].tests++;
                total_tests++;
                if (fr.elapsed_ms > strat_stats[s].max_time_ms)
                    strat_stats[s].max_time_ms = fr.elapsed_ms;

                // Print interesting results (not just routine HW_ERROR)
                int interesting = 0;
                if (fr.hw_success) interesting = 1;  // mutated frame decoded!
                if (fr.elapsed_ms > 100.0) interesting = 1;  // slow = deep processing
                if (fr.hw_status != 0 && fr.hw_status != -12909 && fr.hw_status != -8969
                    && fr.reached_kernel) interesting = 1;  // unexpected error code

                if (interesting) {
                    strat_stats[s].interesting++;
                    printf("  [!] iter=%d cfg=%dx%d %-12s vt=%d hw=%d %.1fms slice=%zu\n",
                           iter, cfg->width_mbs * 16, cfg->height_mbs * 16,
                           tag, (int)fr.vt_status, (int)fr.hw_status,
                           fr.elapsed_ms, slice_len);
                }

                // Check for new crashes every 10 iterations
                if ((iter + 1) % 10 == 0) {
                    int crash_now = count_crash_reports();
                    if (crash_now > crash_before) {
                        printf("\n  [!!!] NEW CRASH DETECTED at strategy=%d iter=%d\n", s + 1, iter);
                        printf("  Config: %dx%d, slice_len=%zu, seed=%u\n",
                               cfg->width_mbs * 16, cfg->height_mbs * 16, slice_len, seed);
                        printf("  VT status: %d, HW status: %d\n",
                               (int)fr.vt_status, (int)fr.hw_status);
                        printf("  STOPPING — investigate crash reports\n\n");

                        // Print hex dump of the triggering slice
                        printf("  Slice hex (first 64 bytes):\n  ");
                        for (size_t i = 0; i < 64 && i < slice_len; i++) {
                            printf("%02x", slice[i]);
                            if ((i + 1) % 32 == 0) printf("\n  ");
                            else if ((i + 1) % 4 == 0) printf(" ");
                        }
                        printf("\n");
                        goto done;
                    }
                }
            }

            // Per-strategy summary
            printf("  Summary: %d tests, %d kernel-reach, %d hw-error, %d hw-success, "
                   "%d vt-reject, %d interesting, max %.1fms\n\n",
                   strat_stats[s].tests, strat_stats[s].kernel_reach + strat_stats[s].hw_error + strat_stats[s].hw_success,
                   strat_stats[s].hw_error, strat_stats[s].hw_success,
                   strat_stats[s].vt_reject, strat_stats[s].interesting,
                   strat_stats[s].max_time_ms);
        }

done:
        // Final summary
        printf("\n════════════════════════════════════════════════\n");
        printf("FINAL SUMMARY\n");
        printf("════════════════════════════════════════════════\n");
        printf("Total tests:        %d\n", total_tests);
        printf("Reached kernel:     %d (%.1f%%)\n", total_kernel_reach + total_hw_error + total_hw_success,
               total_tests > 0 ? 100.0 * (total_kernel_reach + total_hw_error + total_hw_success) / total_tests : 0.0);
        printf("  HW decoded:       %d\n", total_hw_success);
        printf("  HW error:         %d\n", total_hw_error);
        printf("  Kernel no-cb:     %d\n", total_kernel_reach);
        printf("VT rejected:        %d (%.1f%%)\n", total_vt_reject,
               total_tests > 0 ? 100.0 * total_vt_reject / total_tests : 0.0);

        printf("\nPer-strategy breakdown:\n");
        printf("  %-24s  %5s  %5s  %5s  %5s  %5s  %8s\n",
               "Strategy", "Tests", "Kern", "HWErr", "HWSuc", "VTRej", "MaxMs");
        for (int s = 0; s < (int)N_STRATEGIES; s++) {
            if (strat_stats[s].tests == 0) continue;
            int kern = strat_stats[s].kernel_reach + strat_stats[s].hw_error + strat_stats[s].hw_success;
            printf("  %-24s  %5d  %5d  %5d  %5d  %5d  %8.1f\n",
                   STRATEGIES[s].name,
                   strat_stats[s].tests, kern,
                   strat_stats[s].hw_error, strat_stats[s].hw_success,
                   strat_stats[s].vt_reject, strat_stats[s].max_time_ms);
        }

        int crash_after = count_crash_reports();
        printf("\nCrash reports: before=%d, after=%d, new=%d\n",
               crash_before, crash_after, crash_after - crash_before);
        if (crash_after > crash_before) {
            printf("[!!!] NEW CRASHES — check /Library/Logs/DiagnosticReports/\n");
        } else {
            printf("[OK] No new crashes\n");
        }

        printf("\nSeed for reproduction: %u\n", seed);
        printf("=== Done ===\n");
        return 0;
    }
}
