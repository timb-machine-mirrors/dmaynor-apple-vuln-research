/*
 * avd_dim_probe.m — Systematic AVD dimension boundary probe
 *
 * Tests exact width/height boundaries where AVD hardware behavior changes.
 * Submits crafted H.264 bitstreams with varying dimensions via VideoToolbox
 * to find where success → error → crash transitions occur.
 *
 * Build: clang -framework VideoToolbox -framework CoreMedia -framework CoreVideo \
 *        -framework CoreFoundation -framework Foundation -o avd_dim_probe avd_dim_probe.m
 *
 * Usage: ./avd_dim_probe [test_group]
 *   0=all, 1=powers_of_2, 2=boundary_scan, 3=extreme_ratios,
 *   4=common_resolutions, 5=overflow, 6=zero_and_edge
 */

#import <Foundation/Foundation.h>
#import <VideoToolbox/VideoToolbox.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <mach/mach_time.h>
#import <sys/stat.h>
#import <dirent.h>

// --- BitWriter (same as avd_nal_probe.m) ---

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

// --- NAL builders ---

static size_t build_sps(uint8_t *buf, size_t capacity,
                        int profile_idc, int level_idc,
                        int width_mbs, int height_mbs,
                        int sps_id, int max_ref_frames) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    bw_write_bits(&bw, 0, 1);   // forbidden_zero_bit
    bw_write_bits(&bw, 3, 2);   // nal_ref_idc
    bw_write_bits(&bw, 7, 5);   // nal_unit_type (SPS)

    bw_write_bits(&bw, profile_idc & 0xFF, 8);
    bw_write_bits(&bw, 0, 8);   // constraint_set flags
    bw_write_bits(&bw, level_idc & 0xFF, 8);

    bw_write_ue(&bw, sps_id);

    if (profile_idc == 100 || profile_idc == 110 || profile_idc == 122 ||
        profile_idc == 244 || profile_idc == 44 || profile_idc == 83 ||
        profile_idc == 86 || profile_idc == 118 || profile_idc == 128) {
        bw_write_ue(&bw, 1);        // chroma_format_idc = 4:2:0
        bw_write_ue(&bw, 0);        // bit_depth_luma_minus8
        bw_write_ue(&bw, 0);        // bit_depth_chroma_minus8
        bw_write_bits(&bw, 0, 1);   // qpprime_y_zero_transform_bypass
        bw_write_bits(&bw, 0, 1);   // seq_scaling_matrix_present
    }

    bw_write_ue(&bw, 0);            // log2_max_frame_num_minus4
    bw_write_ue(&bw, 0);            // pic_order_cnt_type
    bw_write_ue(&bw, 0);            // log2_max_pic_order_cnt_lsb_minus4
    bw_write_ue(&bw, max_ref_frames);
    bw_write_bits(&bw, 0, 1);       // gaps_in_frame_num
    bw_write_ue(&bw, width_mbs - 1);  // pic_width_in_mbs_minus1
    bw_write_ue(&bw, height_mbs - 1); // pic_height_in_map_units_minus1
    bw_write_bits(&bw, 1, 1);       // frame_mbs_only
    bw_write_bits(&bw, 0, 1);       // direct_8x8_inference
    bw_write_bits(&bw, 0, 1);       // frame_cropping
    bw_write_bits(&bw, 0, 1);       // vui_parameters_present

    bw_write_bits(&bw, 1, 1);       // RBSP stop bit
    while (bw.bit_pos % 8 != 0)
        bw_write_bits(&bw, 0, 1);

    return (bw.bit_pos + 7) / 8;
}

static size_t build_pps(uint8_t *buf, size_t capacity, int pps_id, int sps_id) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 3, 2);
    bw_write_bits(&bw, 8, 5);

    bw_write_ue(&bw, pps_id);
    bw_write_ue(&bw, sps_id);
    bw_write_bits(&bw, 0, 1);       // entropy_coding_mode (CAVLC)
    bw_write_bits(&bw, 0, 1);       // bottom_field_pic_order
    bw_write_ue(&bw, 0);            // num_slice_groups_minus1
    bw_write_ue(&bw, 0);            // num_ref_idx_l0
    bw_write_ue(&bw, 0);            // num_ref_idx_l1
    bw_write_bits(&bw, 0, 1);       // weighted_pred
    bw_write_bits(&bw, 0, 2);       // weighted_bipred_idc
    bw_write_se(&bw, 0);            // pic_init_qp_minus26
    bw_write_se(&bw, 0);            // pic_init_qs_minus26
    bw_write_se(&bw, 0);            // chroma_qp_index_offset
    bw_write_bits(&bw, 0, 1);       // deblocking_filter_control
    bw_write_bits(&bw, 0, 1);       // constrained_intra_pred
    bw_write_bits(&bw, 0, 1);       // redundant_pic_cnt

    bw_write_bits(&bw, 1, 1);
    while (bw.bit_pos % 8 != 0)
        bw_write_bits(&bw, 0, 1);

    return (bw.bit_pos + 7) / 8;
}

static size_t build_idr_slice(uint8_t *buf, size_t capacity, int pps_id) {
    BitWriter bw;
    bw_init(&bw, buf, capacity);

    bw_write_bits(&bw, 0, 1);
    bw_write_bits(&bw, 3, 2);
    bw_write_bits(&bw, 5, 5);       // IDR slice

    bw_write_ue(&bw, 0);            // first_mb_in_slice
    bw_write_ue(&bw, 7);            // slice_type = I
    bw_write_ue(&bw, pps_id);
    bw_write_bits(&bw, 0, 4);       // frame_num
    bw_write_ue(&bw, 0);            // idr_pic_id
    bw_write_bits(&bw, 0, 4);       // pic_order_cnt_lsb

    bw_write_bits(&bw, 0, 1);       // no_output_of_prior_pics
    bw_write_bits(&bw, 0, 1);       // long_term_reference

    bw_write_se(&bw, 0);            // slice_qp_delta

    size_t header_bytes = (bw.bit_pos + 7) / 8;
    for (size_t i = header_bytes; i < capacity && i < header_bytes + 256; i++) {
        buf[i] = (uint8_t)(i * 37 + 17);
    }

    return header_bytes + 256 < capacity ? header_bytes + 256 : capacity;
}

// --- Format/sample helpers ---

static CMFormatDescriptionRef create_format_desc(uint8_t *sps, size_t sps_len,
                                                  uint8_t *pps, size_t pps_len) {
    const uint8_t *params[2] = {sps, pps};
    const size_t sizes[2] = {sps_len, pps_len};
    CMFormatDescriptionRef fmt = NULL;

    OSStatus status = CMVideoFormatDescriptionCreateFromH264ParameterSets(
        kCFAllocatorDefault, 2, params, sizes, 4, &fmt);

    if (status != noErr) return NULL;
    return fmt;
}

static CMSampleBufferRef create_sample_buffer(CMFormatDescriptionRef fmt,
                                               uint8_t *slice, size_t slice_len) {
    size_t total_len = 4 + slice_len;
    uint8_t *avcc_buf = malloc(total_len);
    if (!avcc_buf) return NULL;

    avcc_buf[0] = (slice_len >> 24) & 0xFF;
    avcc_buf[1] = (slice_len >> 16) & 0xFF;
    avcc_buf[2] = (slice_len >> 8) & 0xFF;
    avcc_buf[3] = slice_len & 0xFF;
    memcpy(avcc_buf + 4, slice, slice_len);

    CMBlockBufferRef block = NULL;
    OSStatus status = CMBlockBufferCreateWithMemoryBlock(
        kCFAllocatorDefault, avcc_buf, total_len, kCFAllocatorMalloc,
        NULL, 0, total_len, 0, &block);
    if (status != noErr) { free(avcc_buf); return NULL; }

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

// --- Decode state ---

typedef struct {
    OSStatus decode_status;
    int output_received;
    int error_received;
    size_t output_width;
    size_t output_height;
} DecodeResult;

static volatile DecodeResult g_result;

static void decode_callback(void *context,
                             void *sourceFrameRefCon,
                             OSStatus status,
                             VTDecodeInfoFlags infoFlags,
                             CVImageBufferRef imageBuffer,
                             CMTime pts, CMTime dur) {
    DecodeResult *r = (DecodeResult *)context;
    r->decode_status = status;
    if (status == noErr && imageBuffer != NULL) {
        r->output_received = 1;
        r->output_width = CVPixelBufferGetWidth(imageBuffer);
        r->output_height = CVPixelBufferGetHeight(imageBuffer);
    } else {
        r->error_received = 1;
    }
}

// --- Core test function ---

typedef struct {
    int width_px;
    int height_px;
    OSStatus fmt_status;      // CMVideoFormatDescription result
    OSStatus session_status;  // VTDecompressionSessionCreate result
    OSStatus decode_status;   // VTDecompressionSessionDecodeFrame result
    OSStatus callback_status; // callback decode_status
    int output_received;
    int error_received;
    double elapsed_ms;
    const char *label;
    char result_tag[32];      // SUCCESS, ERROR, BLOCKED_FMT, BLOCKED_SESSION, etc.
} DimTestResult;

static DimTestResult test_dimension(int width_px, int height_px, const char *label) {
    DimTestResult res = {0};
    res.width_px = width_px;
    res.height_px = height_px;
    res.label = label;

    int width_mbs = (width_px + 15) / 16;
    int height_mbs = (height_px + 15) / 16;

    // Clamp to valid exp-golomb range (width_mbs-1 must be encodable)
    if (width_mbs < 1) width_mbs = 1;
    if (height_mbs < 1) height_mbs = 1;

    uint8_t sps[128], pps[64], slice[512];

    // Use High profile for large dims (allows bigger), Baseline for small
    int profile = (width_px > 4096 || height_px > 4096) ? 100 : 66;
    int level = 62; // Max level

    size_t sps_len = build_sps(sps, sizeof(sps), profile, level, width_mbs, height_mbs, 0, 1);
    size_t pps_len = build_pps(pps, sizeof(pps), 0, 0);
    size_t slice_len = build_idr_slice(slice, sizeof(slice), 0);

    // Step 1: Create format description
    const uint8_t *params[2] = {sps, pps};
    const size_t sizes[2] = {sps_len, pps_len};
    CMFormatDescriptionRef fmt = NULL;

    res.fmt_status = CMVideoFormatDescriptionCreateFromH264ParameterSets(
        kCFAllocatorDefault, 2, params, sizes, 4, &fmt);

    if (res.fmt_status != noErr) {
        snprintf(res.result_tag, sizeof(res.result_tag), "BLOCKED_FMT(%d)", (int)res.fmt_status);
        return res;
    }

    // Step 2: Create decompression session
    VTDecompressionOutputCallbackRecord callback = {
        .decompressionOutputCallback = decode_callback,
        .decompressionOutputRefCon = (void *)&g_result
    };

    NSDictionary *destAttrs = @{
        (NSString *)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange),
    };

    VTDecompressionSessionRef session = NULL;
    res.session_status = VTDecompressionSessionCreate(
        kCFAllocatorDefault, fmt, NULL,
        (__bridge CFDictionaryRef)destAttrs, &callback, &session);

    if (res.session_status != noErr) {
        snprintf(res.result_tag, sizeof(res.result_tag), "BLOCKED_SESS(%d)", (int)res.session_status);
        CFRelease(fmt);
        return res;
    }

    // Step 3: Submit decode
    CMSampleBufferRef sample = create_sample_buffer(fmt, slice, slice_len);
    if (!sample) {
        snprintf(res.result_tag, sizeof(res.result_tag), "BLOCKED_SAMPLE");
        VTDecompressionSessionInvalidate(session);
        CFRelease(session);
        CFRelease(fmt);
        return res;
    }

    memset((void *)&g_result, 0, sizeof(DecodeResult));

    mach_timebase_info_data_t tbi;
    mach_timebase_info(&tbi);
    uint64_t t0 = mach_absolute_time();

    res.decode_status = VTDecompressionSessionDecodeFrame(session, sample, 0, NULL, NULL);

    uint64_t t1 = mach_absolute_time();
    res.elapsed_ms = ((t1 - t0) * tbi.numer / tbi.denom) / 1e6;

    if (res.decode_status == noErr) {
        VTDecompressionSessionWaitForAsynchronousFrames(session);
        uint64_t t2 = mach_absolute_time();
        res.elapsed_ms = ((t2 - t0) * tbi.numer / tbi.denom) / 1e6;

        res.callback_status = g_result.decode_status;
        res.output_received = g_result.output_received;
        res.error_received = g_result.error_received;

        if (g_result.output_received) {
            snprintf(res.result_tag, sizeof(res.result_tag), "SUCCESS");
        } else if (g_result.error_received) {
            snprintf(res.result_tag, sizeof(res.result_tag), "HW_ERROR(%d)", (int)g_result.decode_status);
        } else {
            snprintf(res.result_tag, sizeof(res.result_tag), "NO_CALLBACK");
        }
    } else {
        snprintf(res.result_tag, sizeof(res.result_tag), "DECODE_ERR(%d)", (int)res.decode_status);
    }

    CFRelease(sample);
    VTDecompressionSessionInvalidate(session);
    CFRelease(session);
    CFRelease(fmt);

    return res;
}

static void print_result(DimTestResult *r) {
    uint64_t pixels = (uint64_t)r->width_px * (uint64_t)r->height_px;
    printf("  %6d x %-6d  (%10llu px)  %7.2f ms  %-24s  %s\n",
           r->width_px, r->height_px, (unsigned long long)pixels,
           r->elapsed_ms, r->result_tag, r->label ? r->label : "");
}

// --- Crash report scanner ---

static int count_crash_reports(void) {
    int count = 0;
    DIR *dir = opendir("/Library/Logs/DiagnosticReports");
    if (dir) {
        struct dirent *entry;
        while ((entry = readdir(dir)) != NULL) {
            if (strstr(entry->d_name, ".panic") || strstr(entry->d_name, ".ips")) {
                count++;
            }
        }
        closedir(dir);
    }
    // Also check user-level
    NSString *userPath = [NSString stringWithFormat:@"%@/Library/Logs/DiagnosticReports",
                          NSHomeDirectory()];
    dir = opendir([userPath UTF8String]);
    if (dir) {
        struct dirent *entry;
        while ((entry = readdir(dir)) != NULL) {
            if (strstr(entry->d_name, ".panic") || strstr(entry->d_name, ".ips")) {
                count++;
            }
        }
        closedir(dir);
    }
    return count;
}

// --- Test groups ---

// Group 1: Powers of 2 - both width and height
static void test_powers_of_2(void) {
    printf("\n========================================\n");
    printf("GROUP 1: Powers of 2 (square dimensions)\n");
    printf("========================================\n");
    printf("  %6s x %-6s  %12s  %9s  %-24s  %s\n",
           "Width", "Height", "Pixels", "Time", "Result", "Notes");
    printf("  ------   ------  ------------  ---------  ------------------------  -----\n");

    int sizes[] = {16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536};
    int nsizes = sizeof(sizes) / sizeof(sizes[0]);

    for (int i = 0; i < nsizes; i++) {
        DimTestResult r = test_dimension(sizes[i], sizes[i], "square");
        print_result(&r);

        // Safety: if timing > 5000ms, system may be under stress
        if (r.elapsed_ms > 5000.0) {
            printf("  [!] WARNING: Decode took >5s, stopping to avoid system stress\n");
            break;
        }
    }

    // Also test rectangular with powers of 2
    printf("\n  -- Rectangular (width varies, height=1080) --\n");
    for (int i = 0; i < nsizes; i++) {
        if (sizes[i] < 16) continue;
        DimTestResult r = test_dimension(sizes[i], 1080, "rect w-varies");
        print_result(&r);
        if (r.elapsed_ms > 5000.0) {
            printf("  [!] WARNING: Decode took >5s, stopping\n");
            break;
        }
    }

    printf("\n  -- Rectangular (width=1920, height varies) --\n");
    for (int i = 0; i < nsizes; i++) {
        if (sizes[i] < 16) continue;
        DimTestResult r = test_dimension(1920, sizes[i], "rect h-varies");
        print_result(&r);
        if (r.elapsed_ms > 5000.0) {
            printf("  [!] WARNING: Decode took >5s, stopping\n");
            break;
        }
    }
}

// Group 2: Binary search for exact boundaries
static void test_boundary_scan(void) {
    printf("\n========================================\n");
    printf("GROUP 2: Binary Search for Exact Boundaries\n");
    printf("========================================\n");
    printf("  %6s x %-6s  %12s  %9s  %-24s  %s\n",
           "Width", "Height", "Pixels", "Time", "Result", "Notes");
    printf("  ------   ------  ------------  ---------  ------------------------  -----\n");

    // Binary search: find max width where session creation succeeds (height=16)
    printf("\n  -- Max width (height=16, binary search) --\n");
    int lo = 8192, hi = 65536;
    while (lo < hi - 16) {  // 16-pixel granularity (macroblock aligned)
        int mid = ((lo + hi) / 2) & ~15;  // Align to 16
        if (mid <= lo) mid = lo + 16;
        if (mid >= hi) break;

        DimTestResult r = test_dimension(mid, 16, "bsearch-w");
        print_result(&r);

        if (strstr(r.result_tag, "BLOCKED") || strstr(r.result_tag, "DECODE_ERR")) {
            hi = mid;
        } else {
            lo = mid;
        }
    }
    printf("  >> Width boundary (h=16): between %d and %d\n", lo, hi);

    // Binary search: find max height where session creation succeeds (width=16)
    printf("\n  -- Max height (width=16, binary search) --\n");
    lo = 8192; hi = 65536;
    while (lo < hi - 16) {
        int mid = ((lo + hi) / 2) & ~15;
        if (mid <= lo) mid = lo + 16;
        if (mid >= hi) break;

        DimTestResult r = test_dimension(16, mid, "bsearch-h");
        print_result(&r);

        if (strstr(r.result_tag, "BLOCKED") || strstr(r.result_tag, "DECODE_ERR")) {
            hi = mid;
        } else {
            lo = mid;
        }
    }
    printf("  >> Height boundary (w=16): between %d and %d\n", lo, hi);

    // Binary search: find max square dimension
    printf("\n  -- Max square dimension (binary search) --\n");
    lo = 4096; hi = 16384;
    while (lo < hi - 16) {
        int mid = ((lo + hi) / 2) & ~15;
        if (mid <= lo) mid = lo + 16;
        if (mid >= hi) break;

        DimTestResult r = test_dimension(mid, mid, "bsearch-sq");
        print_result(&r);

        if (strstr(r.result_tag, "BLOCKED") || strstr(r.result_tag, "DECODE_ERR")) {
            hi = mid;
        } else {
            lo = mid;
        }
    }
    printf("  >> Square boundary: between %d and %d\n", lo, hi);

    // Binary search: max total pixels (keep 16:9 ratio)
    printf("\n  -- Max pixels at 16:9 ratio (binary search) --\n");
    lo = 3840; hi = 32768;
    while (lo < hi - 16) {
        int mid = ((lo + hi) / 2) & ~15;
        if (mid <= lo) mid = lo + 16;
        if (mid >= hi) break;

        int h = (mid * 9 / 16) & ~15;
        if (h < 16) h = 16;

        DimTestResult r = test_dimension(mid, h, "bsearch-16:9");
        print_result(&r);

        if (strstr(r.result_tag, "BLOCKED") || strstr(r.result_tag, "DECODE_ERR")) {
            hi = mid;
        } else {
            lo = mid;
        }
    }
    printf("  >> 16:9 width boundary: between %d and %d\n", lo, hi);
}

// Group 3: Extreme aspect ratios
static void test_extreme_ratios(void) {
    printf("\n========================================\n");
    printf("GROUP 3: Extreme Aspect Ratios\n");
    printf("========================================\n");
    printf("  %6s x %-6s  %12s  %9s  %-24s  %s\n",
           "Width", "Height", "Pixels", "Time", "Result", "Notes");
    printf("  ------   ------  ------------  ---------  ------------------------  -----\n");

    struct { int w; int h; const char *label; } cases[] = {
        // Extreme tall
        {16, 256, "16:256 (1:16)"},
        {16, 1024, "16:1024 (1:64)"},
        {16, 4096, "16:4096 (1:256)"},
        {16, 8192, "16:8192 (1:512)"},
        {16, 16384, "16:16384 (1:1024)"},
        {16, 32768, "16:32768 (1:2048)"},
        {16, 65536, "16:65536 (1:4096)"},
        // Extreme wide
        {256, 16, "256:16 (16:1)"},
        {1024, 16, "1024:16 (64:1)"},
        {4096, 16, "4096:16 (256:1)"},
        {8192, 16, "8192:16 (512:1)"},
        {16384, 16, "16384:16 (1024:1)"},
        {32768, 16, "32768:16 (2048:1)"},
        {65536, 16, "65536:16 (4096:1)"},
        // 2-pixel-wide strips (2 not valid for H.264 MB, so use 32)
        {32, 8192, "32:8192"},
        {32, 16384, "32:16384"},
        {32, 32768, "32:32768"},
        {8192, 32, "8192:32"},
        {16384, 32, "16384:32"},
        {32768, 32, "32768:32"},
    };

    for (int i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); i++) {
        DimTestResult r = test_dimension(cases[i].w, cases[i].h, cases[i].label);
        print_result(&r);
        if (r.elapsed_ms > 5000.0) {
            printf("  [!] WARNING: >5s, stopping\n");
            break;
        }
    }
}

// Group 4: Common/standard resolutions and odd sizes
static void test_common_resolutions(void) {
    printf("\n========================================\n");
    printf("GROUP 4: Common Resolutions & Odd Sizes\n");
    printf("========================================\n");
    printf("  %6s x %-6s  %12s  %9s  %-24s  %s\n",
           "Width", "Height", "Pixels", "Time", "Result", "Notes");
    printf("  ------   ------  ------------  ---------  ------------------------  -----\n");

    struct { int w; int h; const char *label; } cases[] = {
        // Standard resolutions
        {320, 240, "QVGA"},
        {640, 480, "VGA"},
        {1280, 720, "720p"},
        {1920, 1080, "1080p"},
        {2560, 1440, "1440p (QHD)"},
        {3840, 2160, "4K UHD"},
        {5120, 2880, "5K"},
        {7680, 4320, "8K UHD"},
        {8000, 6000, "48MP photo"},
        {10240, 5760, "10K"},
        {15360, 8640, "16K"},
        // Odd non-MB-aligned sizes
        {17, 33, "odd 17x33"},
        {33, 17, "odd 33x17"},
        {100, 100, "100x100 non-aligned"},
        {1000, 1000, "1000x1000"},
        {1921, 1081, "1080p+1 (non-aligned)"},
        {4000, 3000, "12MP photo"},
        {4032, 3024, "iPhone photo (12MP)"},
        {8064, 6048, "iPhone photo 2x"},
        // Near boundaries
        {8176, 8176, "near 8K square"},
        {8192, 8192, "exact 8K square"},
        {8208, 8208, "8K+16 square"},
    };

    for (int i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); i++) {
        DimTestResult r = test_dimension(cases[i].w, cases[i].h, cases[i].label);
        print_result(&r);
        if (r.elapsed_ms > 5000.0) {
            printf("  [!] WARNING: >5s, stopping\n");
            break;
        }
    }
}

// Group 5: Overflow scenarios
static void test_overflow(void) {
    printf("\n========================================\n");
    printf("GROUP 5: Overflow & Extreme Values\n");
    printf("========================================\n");
    printf("  %6s x %-6s  %12s  %9s  %-24s  %s\n",
           "Width", "Height", "Pixels", "Time", "Result", "Notes");
    printf("  ------   ------  ------------  ---------  ------------------------  -----\n");

    struct { int w; int h; const char *label; } cases[] = {
        // W*H approaching UINT32_MAX (4,294,967,295)
        {65536, 65536, "65536x65536 (4Gpx, >UINT32)"},
        {65536, 32768, "65536x32768 (2Gpx)"},
        {32768, 32768, "32768x32768 (1Gpx)"},
        {32768, 16384, "32768x16384 (512Mpx)"},
        {16384, 16384, "16384x16384 (256Mpx)"},
        {16384, 8192, "16384x8192 (128Mpx)"},
        // Exact powers near overflow
        {65520, 65520, "65520x65520 (MB-aligned near 64K)"},
        // Large with small other dim
        {65536, 16, "65536x16 (1Mpx, extreme wide)"},
        {16, 65536, "16x65536 (1Mpx, extreme tall)"},
        // Non-standard large
        {40960, 21600, "40960x21600 (885Mpx)"},
        {20480, 10800, "20480x10800 (221Mpx)"},
    };

    for (int i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); i++) {
        DimTestResult r = test_dimension(cases[i].w, cases[i].h, cases[i].label);
        print_result(&r);
        if (r.elapsed_ms > 5000.0) {
            printf("  [!] WARNING: >5s, stopping\n");
            break;
        }
    }
}

// Group 6: Zero, minimum, and edge values
static void test_zero_edge(void) {
    printf("\n========================================\n");
    printf("GROUP 6: Zero, Minimum, and Edge Values\n");
    printf("========================================\n");
    printf("  %6s x %-6s  %12s  %9s  %-24s  %s\n",
           "Width", "Height", "Pixels", "Time", "Result", "Notes");
    printf("  ------   ------  ------------  ---------  ------------------------  -----\n");

    // Note: H.264 SPS encodes pic_width_in_mbs_minus1 as ue(v),
    // so the minimum is 1 MB = 16 pixels. We can't encode 0 MBs.
    // But we CAN try to craft an SPS with width_mbs=0 via raw bit manipulation.

    struct { int w; int h; const char *label; } cases[] = {
        {16, 16, "minimum valid (1x1 MBs)"},
        {32, 16, "2x1 MBs"},
        {16, 32, "1x2 MBs"},
        {32, 32, "2x2 MBs"},
        {48, 48, "3x3 MBs"},
        // MB boundary edge cases
        {15, 15, "sub-MB (rounds up to 16)"},
        {1, 1, "1x1 pixel (rounds up to 16)"},
        {8, 8, "8x8 pixel (rounds up to 16)"},
    };

    for (int i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); i++) {
        DimTestResult r = test_dimension(cases[i].w, cases[i].h, cases[i].label);
        print_result(&r);
    }

    // Special test: try to craft SPS with 0 macroblocks (requires raw bit manipulation)
    printf("\n  -- Special: SPS with pic_width_in_mbs_minus1 = 0xFFFFFFFF (ue overflow) --\n");
    {
        // Build an SPS where we manually set width_mbs-1 to a huge exp-golomb value
        // Exp-Golomb for very large values requires many bits
        // ue(65534) would mean 65535 MBs = 1,048,560 pixels wide
        uint8_t sps[256], pps[64], slice[512];
        // Use normal builder with max practical value
        size_t sps_len = build_sps(sps, sizeof(sps), 100, 62, 65535, 1, 0, 1);
        size_t pps_len = build_pps(pps, sizeof(pps), 0, 0);
        size_t slice_len = build_idr_slice(slice, sizeof(slice), 0);

        // This encodes 65535 MBs wide = 1,048,560 pixels
        DimTestResult r;
        r.width_px = 1048560;
        r.height_px = 16;
        r.label = "65535 MBs wide (ue max practical)";
        r.elapsed_ms = 0;
        memset(r.result_tag, 0, sizeof(r.result_tag));

        const uint8_t *params[2] = {sps, pps};
        const size_t sizes[2] = {sps_len, pps_len};
        CMFormatDescriptionRef fmt = NULL;
        r.fmt_status = CMVideoFormatDescriptionCreateFromH264ParameterSets(
            kCFAllocatorDefault, 2, params, sizes, 4, &fmt);

        if (r.fmt_status != noErr) {
            snprintf(r.result_tag, sizeof(r.result_tag), "BLOCKED_FMT(%d)", (int)r.fmt_status);
        } else {
            CMVideoDimensions dims = CMVideoFormatDescriptionGetDimensions(fmt);
            printf("  (fmt reports: %dx%d)\n", dims.width, dims.height);
            snprintf(r.result_tag, sizeof(r.result_tag), "FMT_OK(%dx%d)", dims.width, dims.height);
            CFRelease(fmt);
        }
        print_result(&r);
    }
}

// --- Main ---

int main(int argc, char *argv[]) {
    @autoreleasepool {
        int group = 0;
        if (argc > 1) group = atoi(argv[1]);

        printf("=== AVD Dimension Boundary Probe — A18 Pro (MacBook Neo) ===\n");
        printf("Systematic dimension testing to find exact hardware limits\n");
        printf("Path: VTDecompressionSession -> VTDecoderXPCService -> AppleAVD kernel\n\n");

        int crash_before = count_crash_reports();
        printf("Crash reports before testing: %d\n", crash_before);

        typedef void (*group_fn)(void);
        struct { int id; const char *name; group_fn fn; } groups[] = {
            {1, "Powers of 2", test_powers_of_2},
            {2, "Boundary Scan", test_boundary_scan},
            {3, "Extreme Ratios", test_extreme_ratios},
            {4, "Common Resolutions", test_common_resolutions},
            {5, "Overflow", test_overflow},
            {6, "Zero & Edge", test_zero_edge},
        };

        int ngroups = sizeof(groups) / sizeof(groups[0]);
        for (int i = 0; i < ngroups; i++) {
            if (group == 0 || group == groups[i].id) {
                printf("\n>>> Running: %s\n", groups[i].name);
                groups[i].fn();
            }
        }

        // Final crash check
        int crash_after = count_crash_reports();
        printf("\n========================================\n");
        printf("CRASH REPORT CHECK\n");
        printf("========================================\n");
        printf("  Before: %d, After: %d, New: %d\n", crash_before, crash_after, crash_after - crash_before);
        if (crash_after > crash_before) {
            printf("  [!!!] NEW CRASH REPORTS DETECTED — check /Library/Logs/DiagnosticReports/\n");
        } else {
            printf("  [OK] No new crash reports\n");
        }

        printf("\n=== Done ===\n");
        return 0;
    }
}
