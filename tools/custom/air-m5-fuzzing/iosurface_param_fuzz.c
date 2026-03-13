/*
 * iosurface_param_fuzz.c — Coverage-Guided IOSurface Parameter Fuzzer
 *
 * Fuzzes IOSurfaceCreate() with unusual parameter combinations:
 * - Extreme width/height values
 * - Non-standard pixel formats
 * - Mismatched bytesPerRow / allocSize
 * - Unusual bytesPerElement values
 * - Multiple plane configurations
 *
 * IOSurface has no per-process creation limit. Previous testing showed
 * clean resource management but only tested standard BGRA format.
 * The kernel IOSurface driver handles dozens of pixel formats with
 * different allocation math — ideal for integer overflow / confusion bugs.
 *
 * Build:
 *   clang -fsanitize=fuzzer -g -O2 -framework IOSurface -framework CoreFoundation \
 *     iosurface_param_fuzz.c -o iosurface_param_fuzz
 *
 * Run:
 *   ./iosurface_param_fuzz corpus/ -max_len=256 -jobs=4
 *
 * Authorized security research — MacBook Air M5 (T8142)
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <IOSurface/IOSurface.h>
#include <CoreFoundation/CoreFoundation.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

/* Known pixel formats from IOSurface/CoreVideo headers */
static const uint32_t pixel_formats[] = {
    0x42475241, /* BGRA (kCVPixelFormatType_32BGRA) */
    0x41524742, /* ARGB (kCVPixelFormatType_32ARGB) */
    0x52474241, /* RGBA */
    0x32595559, /* 2vuy (kCVPixelFormatType_422YpCbCr8) */
    0x79757673, /* yuvs */
    0x76323130, /* v210 (kCVPixelFormatType_422YpCbCr10) */
    0x4C303038, /* L008 (8-bit luma) */
    0x66000000, /* 'f' - 32-bit float */
    0x72000000, /* 'r' - 16-bit float */
    0x68000000, /* 'h' - half float */
    0x4F535431, /* OST1 */
    0x00000001, /* 1 - monochrome */
    0x00000018, /* 24 - 24-bit RGB */
    0x00000020, /* 32 - 32-bit ARGB */
    0x00000028, /* 40 - 40-bit */
    0x00000030, /* 48 - 48-bit RGB */
    0xDEADBEEF, /* Invalid - test rejection */
    0x00000000, /* Zero - test rejection */
    0xFFFFFFFF, /* Max - test rejection */
};
#define NUM_PIXEL_FORMATS (sizeof(pixel_formats) / sizeof(pixel_formats[0]))

static CFNumberRef make_cfnum(int val) {
    return CFNumberCreate(NULL, kCFNumberIntType, &val);
}

static uint32_t read_u32(const uint8_t *p) {
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}

static uint16_t read_u16(const uint8_t *p) {
    uint16_t v;
    memcpy(&v, p, 2);
    return v;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    /*
     * Input format (minimum 20 bytes):
     * [0:4]   width_raw
     * [4:8]   height_raw
     * [8:10]  bpe_raw
     * [10:12] format_selector
     * [12:16] bpr_override (0 = auto-calculate)
     * [16:20] alloc_override (0 = auto-calculate)
     * [20:21] flags (bit 0: use planes, bit 1: global flag, bit 2: force alloc mismatch)
     * [21+]   extra plane data if flags bit 0 set
     */
    if (size < 21) return 0;

    uint32_t width_raw = read_u32(data);
    uint32_t height_raw = read_u32(data + 4);
    uint16_t bpe_raw = read_u16(data + 8);
    uint16_t fmt_sel = read_u16(data + 10);
    uint32_t bpr_override = read_u32(data + 12);
    uint32_t alloc_override = read_u32(data + 16);
    uint8_t flags = data[20];

    /* Constrain dimensions to avoid allocating absurd amounts of memory
     * but still test edge cases */
    uint32_t width = (width_raw % 16384) + 1;   /* 1 - 16384 */
    uint32_t height = (height_raw % 16384) + 1;  /* 1 - 16384 */

    /* Allow extreme small values too */
    if (width_raw < 4) width = width_raw; /* 0, 1, 2, 3 */
    if (height_raw < 4) height = height_raw;

    /* Bytes per element: 0-64 range with emphasis on common values */
    uint32_t bpe = (bpe_raw % 64) + 1;
    if (bpe_raw < 8) bpe = bpe_raw; /* Allow 0 */

    /* Pixel format: either from known list or raw fuzzed value */
    uint32_t pixel_format;
    if (fmt_sel < NUM_PIXEL_FORMATS * 4) {
        pixel_format = pixel_formats[fmt_sel % NUM_PIXEL_FORMATS];
    } else {
        /* Raw fuzzed format — tests unknown format handling */
        pixel_format = read_u32(data + 10); /* Reinterpret bytes */
    }

    /* Calculate or override bytesPerRow */
    uint32_t bpr;
    if (bpr_override == 0) {
        bpr = width * bpe; /* Standard calculation */
    } else {
        bpr = bpr_override; /* Fuzzed — may be inconsistent with width*bpe */
    }

    /* Calculate or override allocSize */
    uint32_t alloc_size;
    if (alloc_override == 0) {
        /* Clamp to avoid huge allocations */
        uint64_t calc = (uint64_t)bpr * height;
        if (calc > 64 * 1024 * 1024) return 0; /* Cap at 64 MB */
        alloc_size = (uint32_t)calc;
    } else if (flags & 0x04) {
        /* Force mismatch — alloc_size doesn't match bpr*height */
        alloc_size = alloc_override % (64 * 1024 * 1024);
    } else {
        alloc_size = alloc_override % (64 * 1024 * 1024);
    }

    if (alloc_size == 0) alloc_size = 1;

    /* Build the IOSurface properties dictionary */
    CFMutableDictionaryRef props = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

    CFNumberRef cf_w = make_cfnum((int)width);
    CFNumberRef cf_h = make_cfnum((int)height);
    CFNumberRef cf_bpe = make_cfnum((int)bpe);
    CFNumberRef cf_bpr = make_cfnum((int)bpr);
    CFNumberRef cf_as = make_cfnum((int)alloc_size);
    CFNumberRef cf_pf = make_cfnum((int)pixel_format);

    CFDictionarySetValue(props, kIOSurfaceWidth, cf_w);
    CFDictionarySetValue(props, kIOSurfaceHeight, cf_h);
    CFDictionarySetValue(props, kIOSurfaceBytesPerElement, cf_bpe);
    CFDictionarySetValue(props, kIOSurfaceBytesPerRow, cf_bpr);
    CFDictionarySetValue(props, kIOSurfaceAllocSize, cf_as);
    CFDictionarySetValue(props, kIOSurfacePixelFormat, cf_pf);

    /* Optional: global surface (shared across processes) */
    if (flags & 0x02) {
        CFBooleanRef cf_global = kCFBooleanTrue;
        CFDictionarySetValue(props, kIOSurfaceIsGlobal, cf_global);
    }

    /* Create the surface */
    IOSurfaceRef surf = IOSurfaceCreate(props);

    if (surf) {
        /* Probe the surface to exercise kernel code paths */
        IOSurfaceGetWidth(surf);
        IOSurfaceGetHeight(surf);
        IOSurfaceGetBytesPerRow(surf);
        IOSurfaceGetAllocSize(surf);
        IOSurfaceGetPixelFormat(surf);
        IOSurfaceGetElementWidth(surf);
        IOSurfaceGetElementHeight(surf);
        IOSurfaceGetPlaneCount(surf);

        /* Lock and touch a page to exercise the VM path */
        if (IOSurfaceLock(surf, 0, NULL) == kIOReturnSuccess) {
            void *base = IOSurfaceGetBaseAddress(surf);
            if (base) {
                /* Write a single byte to fault in the first page */
                *(volatile uint8_t *)base = 0x42;
            }
            IOSurfaceUnlock(surf, 0, NULL);
        }

        /* Immediately release — we're testing creation/teardown */
        CFRelease(surf);
    }

    /* Cleanup */
    CFRelease(props);
    CFRelease(cf_w);
    CFRelease(cf_h);
    CFRelease(cf_bpe);
    CFRelease(cf_bpr);
    CFRelease(cf_as);
    CFRelease(cf_pf);

    return 0;
}
