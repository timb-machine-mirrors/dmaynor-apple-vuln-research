/*
 * vt_resource_exhaust.m — AVE2 + IOSurface resource exhaustion testing
 *
 * Tests: maximum HW encoder sessions, IOSurface memory pressure,
 * and whether resource exhaustion can DoS the video subsystem.
 *
 * Build: clang -o vt_resource_exhaust vt_resource_exhaust.m -framework VideoToolbox \
 *        -framework CoreMedia -framework CoreVideo -framework CoreFoundation \
 *        -framework IOKit -framework IOSurface -fobjc-arc
 */

#import <VideoToolbox/VideoToolbox.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <CoreFoundation/CoreFoundation.h>
#import <IOKit/IOKitLib.h>
#import <IOSurface/IOSurface.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach.h>
#include <sys/sysctl.h>

static void encode_cb(void *ref, void *src, OSStatus st,
                       VTEncodeInfoFlags f, CMSampleBufferRef b) {}

static void get_memory_stats(uint64_t *free_bytes, uint64_t *total_bytes) {
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    vm_statistics64_data_t vmstat;
    host_statistics64(mach_host_self(), HOST_VM_INFO64,
                      (host_info64_t)&vmstat, &count);
    vm_size_t page_size;
    host_page_size(mach_host_self(), &page_size);
    *free_bytes = (uint64_t)(vmstat.free_count + vmstat.inactive_count) * page_size;

    int mib[2] = {CTL_HW, HW_MEMSIZE};
    size_t len = sizeof(*total_bytes);
    sysctl(mib, 2, total_bytes, &len, NULL, 0);
}

#pragma mark — Test 1: IOSurface allocation limits

static void test_iosurface_memory_pressure(void) {
    printf("\n=== Test 1: IOSurface Memory Pressure ===\n");

    uint64_t free_before, total;
    get_memory_stats(&free_before, &total);
    printf("  System: total=%llu MB, free=%llu MB\n",
           total / (1024*1024), free_before / (1024*1024));

    // Allocate 4K IOSurfaces (13MB each)
    IOSurfaceRef surfaces[256] = {0};
    size_t total_alloc = 0;
    int count = 0;

    for (int i = 0; i < 256; i++) {
        NSDictionary *props = @{
            (id)kIOSurfaceWidth: @4096,
            (id)kIOSurfaceHeight: @2160,
            (id)kIOSurfaceBytesPerElement: @4,
            (id)kIOSurfacePixelFormat: @(kCVPixelFormatType_32BGRA),
        };
        surfaces[i] = IOSurfaceCreate((__bridge CFDictionaryRef)props);
        if (!surfaces[i]) {
            printf("  IOSurface allocation failed at %d (total=%zu MB)\n",
                   i, total_alloc / (1024*1024));
            break;
        }
        total_alloc += IOSurfaceGetAllocSize(surfaces[i]);
        count++;

        if (i % 50 == 49) {
            uint64_t free_now, dummy;
            get_memory_stats(&free_now, &dummy);
            printf("  %d surfaces: allocated=%zu MB, free=%llu MB (delta=%lld MB)\n",
                   i+1, total_alloc / (1024*1024),
                   free_now / (1024*1024),
                   (int64_t)(free_before - free_now) / (1024*1024));
        }
    }

    printf("  [+] Created %d IOSurfaces, total=%zu MB\n", count, total_alloc / (1024*1024));

    uint64_t free_after, dummy;
    get_memory_stats(&free_after, &dummy);
    printf("  Memory delta: %lld MB\n",
           (int64_t)(free_before - free_after) / (1024*1024));

    // Clean up
    for (int i = 0; i < count; i++) {
        CFRelease(surfaces[i]);
    }
}

#pragma mark — Test 2: Max concurrent IOKit connections to AVE2

static void test_ave2_connection_limit(void) {
    printf("\n=== Test 2: AVE2 IOKit Connection Limit ===\n");

    io_service_t svc = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("AppleAVE2Driver"));
    if (!svc) {
        printf("  [!] AppleAVE2Driver not found\n");
        return;
    }

    io_connect_t conns[1024] = {0};
    int count = 0;

    for (int i = 0; i < 1024; i++) {
        kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conns[i]);
        if (kr != KERN_SUCCESS) {
            printf("  Connection failed at %d: kr=0x%x\n", i, kr);
            break;
        }
        count++;
    }

    printf("  [+] Opened %d concurrent AVE2 IOKit connections\n", count);

    // Close all
    for (int i = 0; i < count; i++) {
        IOServiceClose(conns[i]);
    }
    IOObjectRelease(svc);
}

#pragma mark — Test 3: VTCompressionSession exhaustion (all codecs)

static void test_codec_session_limits(void) {
    printf("\n=== Test 3: Per-Codec HW Session Limits ===\n");

    struct { CMVideoCodecType type; const char *name; } codecs[] = {
        { kCMVideoCodecType_H264, "H264" },
        { kCMVideoCodecType_HEVC, "HEVC" },
    };

    for (int c = 0; c < 2; c++) {
        CFMutableDictionaryRef spec = CFDictionaryCreateMutable(
            NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFDictionarySetValue(spec,
            kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder, kCFBooleanTrue);

        VTCompressionSessionRef sessions[128] = {0};
        int count = 0;

        for (int i = 0; i < 128; i++) {
            OSStatus st = VTCompressionSessionCreate(NULL, 1920, 1080,
                codecs[c].type, spec, NULL, NULL, encode_cb, NULL, &sessions[i]);
            if (st != 0) {
                printf("  %s: session %d failed (status=%d)\n", codecs[c].name, i, (int)st);
                break;
            }
            count++;
        }

        printf("  [+] %s: %d concurrent HW sessions\n", codecs[c].name, count);

        for (int i = 0; i < count; i++) {
            VTCompressionSessionInvalidate(sessions[i]);
            CFRelease(sessions[i]);
        }
        CFRelease(spec);
    }

    // Test mixed H264 + HEVC
    printf("\n  --- Mixed codec test ---\n");
    CFMutableDictionaryRef spec = CFDictionaryCreateMutable(
        NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(spec,
        kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder, kCFBooleanTrue);

    VTCompressionSessionRef h264s[64] = {0}, hevcs[64] = {0};
    int h264_count = 0, hevc_count = 0;

    // Fill H264 first
    for (int i = 0; i < 64; i++) {
        OSStatus st = VTCompressionSessionCreate(NULL, 1920, 1080,
            kCMVideoCodecType_H264, spec, NULL, NULL, encode_cb, NULL, &h264s[i]);
        if (st != 0) break;
        h264_count++;
    }

    // Then try HEVC
    for (int i = 0; i < 64; i++) {
        OSStatus st = VTCompressionSessionCreate(NULL, 1920, 1080,
            kCMVideoCodecType_HEVC, spec, NULL, NULL, encode_cb, NULL, &hevcs[i]);
        if (st != 0) break;
        hevc_count++;
    }

    printf("  Mixed: %d H264 + %d HEVC = %d total HW sessions\n",
           h264_count, hevc_count, h264_count + hevc_count);

    for (int i = 0; i < h264_count; i++) {
        VTCompressionSessionInvalidate(h264s[i]);
        CFRelease(h264s[i]);
    }
    for (int i = 0; i < hevc_count; i++) {
        VTCompressionSessionInvalidate(hevcs[i]);
        CFRelease(hevcs[i]);
    }
    CFRelease(spec);
}

#pragma mark — Test 4: IOSurface with AVE2 — large format DMA stress

static void test_large_format_encode(void) {
    printf("\n=== Test 4: Large Format DMA Stress ===\n");

    CFMutableDictionaryRef spec = CFDictionaryCreateMutable(
        NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(spec,
        kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder, kCFBooleanTrue);

    // Create 4K encoder
    VTCompressionSessionRef session = NULL;
    OSStatus st = VTCompressionSessionCreate(NULL, 4096, 2160,
        kCMVideoCodecType_H264, spec, NULL, NULL, encode_cb, NULL, &session);
    CFRelease(spec);

    if (st != 0 || !session) {
        printf("  [!] 4K encoder failed: %d\n", (int)st);
        return;
    }

    // Rapid-fire encode with large IOSurface-backed buffers
    NSDictionary *attrs = @{
        (id)kCVPixelBufferIOSurfacePropertiesKey: @{},
    };

    int success = 0, fail = 0;
    for (int i = 0; i < 30; i++) {
        CVPixelBufferRef pb = NULL;
        CVPixelBufferCreate(NULL, 4096, 2160,
            kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange,
            (__bridge CFDictionaryRef)attrs, &pb);
        if (!pb) { fail++; continue; }

        // Fill with pattern that exercises encoder
        CVPixelBufferLockBaseAddress(pb, 0);
        uint8_t *ybase = CVPixelBufferGetBaseAddressOfPlane(pb, 0);
        if (ybase) {
            size_t stride = CVPixelBufferGetBytesPerRowOfPlane(pb, 0);
            size_t h = CVPixelBufferGetHeightOfPlane(pb, 0);
            // High-entropy pattern to stress encoder
            for (size_t row = 0; row < h; row++) {
                for (size_t col = 0; col < stride; col++) {
                    ybase[row * stride + col] = (uint8_t)((row * 7 + col * 13 + i * 31) & 0xFF);
                }
            }
        }
        CVPixelBufferUnlockBaseAddress(pb, 0);

        CMTime pts = CMTimeMake(i * 1001, 30000);
        st = VTCompressionSessionEncodeFrame(session, pb, pts, kCMTimeInvalid, NULL, NULL, NULL);
        if (st == 0) success++;
        else fail++;

        CVPixelBufferRelease(pb);
    }

    VTCompressionSessionCompleteFrames(session, kCMTimeInvalid);
    printf("  4K rapid-fire: %d success, %d fail (30 frames)\n", success, fail);

    VTCompressionSessionInvalidate(session);
    CFRelease(session);
}

#pragma mark — Test 5: VTDecompressionSession (AVD path)

static void test_decoder_access(void) {
    printf("\n=== Test 5: Video Decoder (AVD) Access via VTDecompression ===\n");

    // Create a minimal H264 NAL unit to test decoder path
    // SPS + PPS + IDR slice (minimal valid H264 stream)
    static const uint8_t sps[] = {
        0x67, 0x42, 0x00, 0x0a, 0xf8, 0x41, 0xa2
    };
    static const uint8_t pps[] = {
        0x68, 0xce, 0x38, 0x80
    };

    const uint8_t *paramSets[] = { sps, pps };
    const size_t paramSizes[] = { sizeof(sps), sizeof(pps) };

    CMFormatDescriptionRef fmt = NULL;
    OSStatus st = CMVideoFormatDescriptionCreateFromH264ParameterSets(
        NULL, 2, paramSets, paramSizes, 4, &fmt);
    printf("  Format description from H264 params: status=%d\n", (int)st);

    if (st == 0 && fmt) {
        VTDecompressionSessionRef decoder = NULL;
        VTDecompressionOutputCallbackRecord cb = { NULL, NULL };

        st = VTDecompressionSessionCreate(NULL, fmt, NULL, NULL, &cb, &decoder);
        printf("  VTDecompressionSessionCreate: status=%d decoder=%p\n",
               (int)st, decoder);

        if (st == 0 && decoder) {
            // Check if HW accelerated
            CFBooleanRef hwAccel = NULL;
            VTSessionCopyProperty(decoder,
                kVTDecompressionPropertyKey_UsingHardwareAcceleratedVideoDecoder,
                NULL, &hwAccel);
            if (hwAccel) {
                printf("  Hardware decoder: %s\n",
                       CFBooleanGetValue(hwAccel) ? "YES" : "NO");
                CFRelease(hwAccel);
            }

            VTDecompressionSessionInvalidate(decoder);
            CFRelease(decoder);
        }
        CFRelease(fmt);
    }
}

int main(int argc, char *argv[]) {
    printf("=== AVE2 + IOSurface Resource Exhaustion Probe ===\n");
    printf("PID: %d  UID: %d\n", getpid(), getuid());

    test_ave2_connection_limit();
    test_codec_session_limits();
    test_iosurface_memory_pressure();
    test_large_format_encode();
    test_decoder_access();

    printf("\n=== All tests complete ===\n");
    return 0;
}
