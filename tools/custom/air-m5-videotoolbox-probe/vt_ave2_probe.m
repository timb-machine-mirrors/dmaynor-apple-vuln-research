/*
 * vt_ave2_probe.m — VideoToolbox-mediated AVE2 attack surface probe
 *
 * Creates a real VTCompressionSession to establish AVE2 encoder state,
 * then introspects the IOKit connection to understand the attack surface
 * when selectors have proper session context.
 *
 * Build: clang -o vt_ave2_probe vt_ave2_probe.m -framework VideoToolbox \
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

#pragma mark — IOKit probing helpers

static void probe_iokit_ave2_direct(void) {
    printf("\n=== Phase 1: Direct IOKit AVE2 probe (no framework) ===\n");

    io_service_t svc = IOServiceGetMatchingService(
        kIOMainPortDefault,
        IOServiceMatching("AppleAVE2Driver"));
    if (!svc) {
        printf("  [!] AppleAVE2Driver not found\n");
        return;
    }
    printf("  [+] AppleAVE2Driver service: 0x%x\n", svc);

    io_connect_t conn = 0;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    printf("  [+] IOServiceOpen type=0: kr=0x%x conn=0x%x\n", kr, conn);

    if (kr == KERN_SUCCESS && conn) {
        // Probe selectors 0-15 with scalar calls
        printf("\n  --- Scalar selector probe ---\n");
        for (uint32_t sel = 0; sel <= 15; sel++) {
            uint64_t out[4] = {0};
            uint32_t outCnt = 4;
            kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, out, &outCnt);
            if (kr != 0xe00002c9) { // Skip MIG_BAD_ID
                printf("  sel %2u: kr=0x%08x outCnt=%u", sel, kr, outCnt);
                if (outCnt > 0) {
                    printf(" out=[");
                    for (uint32_t i = 0; i < outCnt; i++)
                        printf("0x%llx%s", out[i], i < outCnt-1 ? "," : "");
                    printf("]");
                }
                printf("\n");
            }
        }

        // Probe with struct calls — various sizes
        printf("\n  --- Struct selector probe (sizes 8-64) ---\n");
        for (uint32_t sel = 1; sel <= 10; sel++) {
            uint32_t sizes[] = {8, 16, 32, 48, 64};
            for (int si = 0; si < 5; si++) {
                uint8_t inbuf[64] = {0};
                uint8_t outbuf[4096] = {0};
                size_t outsize = sizeof(outbuf);
                kr = IOConnectCallStructMethod(conn, sel, inbuf, sizes[si], outbuf, &outsize);
                if (kr != 0xe00002bc) { // Skip BadArg to reduce noise
                    printf("  sel %2u size=%2u: kr=0x%08x outsize=%zu\n",
                           sel, sizes[si], kr, outsize);
                }
            }
        }

        // Test memory mapping
        printf("\n  --- Memory mapping probe ---\n");
        for (uint32_t type = 0; type < 16; type++) {
            mach_vm_address_t addr = 0;
            mach_vm_size_t size = 0;
            kr = IOConnectMapMemory64(conn, type, mach_task_self(),
                                       &addr, &size, kIOMapAnywhere);
            if (kr == KERN_SUCCESS) {
                printf("  [!] Memory type %u MAPPED: addr=0x%llx size=0x%llx\n",
                       type, addr, size);
            }
        }

        // Test notification ports
        printf("\n  --- Notification port probe ---\n");
        for (uint32_t type = 0; type < 8; type++) {
            mach_port_t port = MACH_PORT_NULL;
            mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
            kr = IOConnectSetNotificationPort(conn, type, port, 0);
            if (kr == KERN_SUCCESS) {
                printf("  [!] Notification type %u ACCEPTED\n", type);
            }
            mach_port_deallocate(mach_task_self(), port);
        }

        IOServiceClose(conn);
    }
    IOObjectRelease(svc);
}

#pragma mark — VideoToolbox session creation

static int g_frame_count = 0;
static io_connect_t g_captured_conn = 0;

static void compression_callback(void *outputCallbackRefCon,
                                  void *sourceFrameRefCon,
                                  OSStatus status,
                                  VTEncodeInfoFlags infoFlags,
                                  CMSampleBufferRef sampleBuffer) {
    g_frame_count++;
    printf("  [callback] Frame %d encoded, status=%d flags=0x%x\n",
           g_frame_count, (int)status, infoFlags);

    if (sampleBuffer) {
        CMFormatDescriptionRef fmt = CMSampleBufferGetFormatDescription(sampleBuffer);
        if (fmt) {
            FourCharCode codec = CMFormatDescriptionGetMediaSubType(fmt);
            CMVideoDimensions dim = CMVideoFormatDescriptionGetDimensions(fmt);
            printf("           codec='%.4s' dim=%dx%d\n",
                   (char*)&codec, dim.width, dim.height);
        }
        size_t totalSize = CMSampleBufferGetTotalSampleSize(sampleBuffer);
        printf("           encoded size=%zu bytes\n", totalSize);
    }
}

static VTCompressionSessionRef create_encoder(int width, int height, CMVideoCodecType codec) {
    VTCompressionSessionRef session = NULL;

    CFMutableDictionaryRef encSpec = CFDictionaryCreateMutable(
        NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

    // Request hardware encoder
    CFDictionarySetValue(encSpec,
        kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder,
        kCFBooleanTrue);
    CFDictionarySetValue(encSpec,
        kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder,
        kCFBooleanTrue);

    OSStatus status = VTCompressionSessionCreate(
        NULL,           // allocator
        width, height,
        codec,
        encSpec,        // encoder spec
        NULL,           // source image buffer attributes
        NULL,           // compressed data allocator
        compression_callback,
        NULL,           // refcon
        &session);

    CFRelease(encSpec);

    printf("  VTCompressionSessionCreate: status=%d session=%p\n",
           (int)status, session);

    if (status == 0 && session) {
        // Set properties
        VTSessionSetProperty(session,
            kVTCompressionPropertyKey_RealTime, kCFBooleanTrue);
        VTSessionSetProperty(session,
            kVTCompressionPropertyKey_AllowFrameReordering, kCFBooleanFalse);

        // Query encoder info
        CFStringRef encoderID = NULL;
        status = VTSessionCopyProperty(session,
            kVTCompressionPropertyKey_EncoderID, NULL, &encoderID);
        if (status == 0 && encoderID) {
            char buf[256];
            CFStringGetCString(encoderID, buf, sizeof(buf), kCFStringEncodingUTF8);
            printf("  EncoderID: %s\n", buf);
            CFRelease(encoderID);
        }

        CFBooleanRef hwAccel = NULL;
        status = VTSessionCopyProperty(session,
            kVTCompressionPropertyKey_UsingHardwareAcceleratedVideoEncoder,
            NULL, &hwAccel);
        if (status == 0 && hwAccel) {
            printf("  Hardware accelerated: %s\n",
                   CFBooleanGetValue(hwAccel) ? "YES" : "NO");
            CFRelease(hwAccel);
        }
    }

    return session;
}

static CVPixelBufferRef create_test_frame(int width, int height) {
    CVPixelBufferRef pixelBuffer = NULL;

    NSDictionary *attrs = @{
        (id)kCVPixelBufferIOSurfacePropertiesKey: @{},
        (id)kCVPixelBufferWidthKey: @(width),
        (id)kCVPixelBufferHeightKey: @(height),
    };

    CVReturn cvr = CVPixelBufferCreate(
        NULL, width, height,
        kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange,
        (__bridge CFDictionaryRef)attrs,
        &pixelBuffer);

    if (cvr == kCVReturnSuccess && pixelBuffer) {
        CVPixelBufferLockBaseAddress(pixelBuffer, 0);
        // Fill with pattern
        void *base = CVPixelBufferGetBaseAddressOfPlane(pixelBuffer, 0);
        size_t stride = CVPixelBufferGetBytesPerRowOfPlane(pixelBuffer, 0);
        size_t planeH = CVPixelBufferGetHeightOfPlane(pixelBuffer, 0);
        if (base) memset(base, 0x80, stride * planeH);

        base = CVPixelBufferGetBaseAddressOfPlane(pixelBuffer, 1);
        stride = CVPixelBufferGetBytesPerRowOfPlane(pixelBuffer, 1);
        planeH = CVPixelBufferGetHeightOfPlane(pixelBuffer, 1);
        if (base) memset(base, 0x80, stride * planeH);

        CVPixelBufferUnlockBaseAddress(pixelBuffer, 0);
    }

    return pixelBuffer;
}

static void probe_ave2_during_session(void) {
    printf("\n=== Phase 2: AVE2 probing DURING active encoding session ===\n");

    // Check IOKit services before/after session
    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(
        kIOMainPortDefault,
        IOServiceMatching("AppleAVE2Driver"), &iter);

    if (kr == KERN_SUCCESS) {
        io_service_t svc;
        int idx = 0;
        while ((svc = IOIteratorNext(iter))) {
            io_name_t name;
            IORegistryEntryGetName(svc, name);

            // Get properties that might change during encoding
            CFMutableDictionaryRef props = NULL;
            IORegistryEntryCreateCFProperties(svc, &props, NULL, 0);
            if (props) {
                CFIndex count = CFDictionaryGetCount(props);
                printf("  AVE2 instance %d (%s): %ld properties\n",
                       idx, name, count);

                // Look for interesting runtime properties
                const char *keys[] = {
                    "IOUserClientClass", "IOResourceMatch",
                    "AppleAVE2HWVersion", "AVEType",
                    "IOPowerManagement", "clients"
                };
                for (int k = 0; k < 6; k++) {
                    CFStringRef cfkey = CFStringCreateWithCString(NULL, keys[k],
                        kCFStringEncodingUTF8);
                    CFTypeRef val = CFDictionaryGetValue(props, cfkey);
                    if (val) {
                        CFTypeID tid = CFGetTypeID(val);
                        if (tid == CFStringGetTypeID()) {
                            char buf[256];
                            CFStringGetCString(val, buf, sizeof(buf), kCFStringEncodingUTF8);
                            printf("    %s = %s\n", keys[k], buf);
                        } else if (tid == CFNumberGetTypeID()) {
                            int64_t num = 0;
                            CFNumberGetValue(val, kCFNumberSInt64Type, &num);
                            printf("    %s = %lld\n", keys[k], num);
                        } else if (tid == CFBooleanGetTypeID()) {
                            printf("    %s = %s\n", keys[k],
                                   CFBooleanGetValue(val) ? "true" : "false");
                        }
                    }
                    CFRelease(cfkey);
                }
                CFRelease(props);
            }
            IOObjectRelease(svc);
            idx++;
        }
        IOObjectRelease(iter);
    }
}

static void probe_iosurface_ave2_interaction(CVPixelBufferRef pixelBuffer) {
    printf("\n=== Phase 3: IOSurface-AVE2 interaction probe ===\n");

    IOSurfaceRef surface = CVPixelBufferGetIOSurface(pixelBuffer);
    if (!surface) {
        printf("  [!] No IOSurface backing this pixel buffer\n");
        return;
    }

    printf("  IOSurface ID: %u\n", IOSurfaceGetID(surface));
    printf("  IOSurface alloc size: %zu\n", IOSurfaceGetAllocSize(surface));
    printf("  IOSurface plane count: %zu\n", IOSurfaceGetPlaneCount(surface));
    printf("  IOSurface width: %zu height: %zu\n",
           IOSurfaceGetWidth(surface), IOSurfaceGetHeight(surface));
    printf("  IOSurface pixel format: 0x%x\n", IOSurfaceGetPixelFormat(surface));
    printf("  IOSurface seed: %u\n", IOSurfaceGetSeed(surface));
    printf("  IOSurface is in use: %d\n", IOSurfaceIsInUse(surface));

    // Check if surface has global lookup
    uint32_t sid = IOSurfaceGetID(surface);
    IOSurfaceRef looked = IOSurfaceLookup(sid);
    if (looked) {
        printf("  [+] IOSurface globally lookupable (cross-process accessible)\n");
        CFRelease(looked);
    }

    // Test if we can create a second IOSurface and use it
    for (size_t plane = 0; plane < IOSurfaceGetPlaneCount(surface); plane++) {
        printf("  Plane %zu: offset=%zu size=%zu stride=%zu\n",
               plane,
               IOSurfaceGetBytesPerRowOfPlane(surface, plane) * 0, // offset not directly available
               IOSurfaceGetHeightOfPlane(surface, plane) * IOSurfaceGetBytesPerRowOfPlane(surface, plane),
               IOSurfaceGetBytesPerRowOfPlane(surface, plane));
    }
}

static void probe_ave2_with_active_session(VTCompressionSessionRef session) {
    printf("\n=== Phase 4: IOKit probe with ACTIVE VT session ===\n");

    // Open a SECOND IOKit connection while framework has one
    io_service_t svc = IOServiceGetMatchingService(
        kIOMainPortDefault,
        IOServiceMatching("AppleAVE2Driver"));
    if (!svc) {
        printf("  [!] AppleAVE2Driver not found\n");
        return;
    }

    // Try multiple connection types
    for (uint32_t type = 0; type <= 3; type++) {
        io_connect_t conn = 0;
        kern_return_t kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
        if (kr != KERN_SUCCESS) continue;

        printf("\n  --- Type %u connection, probing with session active ---\n", type);

        // Scalar probes
        for (uint32_t sel = 0; sel <= 15; sel++) {
            uint64_t out[4] = {0};
            uint32_t outCnt = 4;
            kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, out, &outCnt);
            if (kr != 0xe00002c9) {
                printf("  sel %2u: kr=0x%08x outCnt=%u", sel, kr, outCnt);
                if (kr == KERN_SUCCESS && outCnt > 0) {
                    printf(" DATA=[");
                    for (uint32_t i = 0; i < outCnt; i++)
                        printf("0x%llx%s", out[i], i < outCnt-1 ? "," : "");
                    printf("]");
                }
                printf("\n");
            }
        }

        // Struct probes with output buffer
        printf("  --- Struct probes with output ---\n");
        for (uint32_t sel = 1; sel <= 10; sel++) {
            uint8_t inbuf[64] = {0};
            uint8_t outbuf[4096] = {0};
            size_t outsize = sizeof(outbuf);

            // Try with 8-byte input (common for handle/session ID)
            kr = IOConnectCallStructMethod(conn, sel, inbuf, 8, outbuf, &outsize);
            if (kr != 0xe00002bc) {
                printf("  sel %2u in=8: kr=0x%08x out=%zu", sel, kr, outsize);
                if (kr == KERN_SUCCESS && outsize > 0) {
                    printf(" DATA=");
                    for (size_t i = 0; i < (outsize > 32 ? 32 : outsize); i++)
                        printf("%02x", outbuf[i]);
                }
                printf("\n");
            }
        }

        // Memory mapping with session active
        for (uint32_t mtype = 0; mtype < 32; mtype++) {
            mach_vm_address_t addr = 0;
            mach_vm_size_t size = 0;
            kr = IOConnectMapMemory64(conn, mtype, mach_task_self(),
                                       &addr, &size, kIOMapAnywhere);
            if (kr == KERN_SUCCESS) {
                printf("  [!!!] Memory type %u MAPPED: addr=0x%llx size=0x%llx\n",
                       mtype, addr, size);
                // Dump first 64 bytes
                uint8_t *p = (uint8_t*)(uintptr_t)addr;
                printf("         First 64 bytes: ");
                for (int i = 0; i < 64 && i < (int)size; i++)
                    printf("%02x", p[i]);
                printf("\n");
            }
        }

        IOServiceClose(conn);
    }

    IOObjectRelease(svc);
}

static void probe_spu_profile(void) {
    printf("\n=== Phase 5: AppleSPUProfileDriver struct-aware probing ===\n");

    io_service_t svc = IOServiceGetMatchingService(
        kIOMainPortDefault,
        IOServiceMatching("AppleSPUProfileDriver"));
    if (!svc) {
        printf("  [!] AppleSPUProfileDriver not found\n");
        return;
    }

    io_connect_t conn = 0;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    printf("  IOServiceOpen: kr=0x%x conn=0x%x\n", kr, conn);

    if (kr == KERN_SUCCESS && conn) {
        // Sels 3, 8, 9 return different error for struct vs scalar
        // Probe with various struct sizes and patterns
        printf("\n  --- Struct probes on interesting selectors ---\n");
        uint32_t interesting[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};

        for (int si = 0; si < 12; si++) {
            uint32_t sel = interesting[si];
            printf("\n  Selector %u:\n", sel);

            // Various struct sizes
            uint32_t sizes[] = {4, 8, 12, 16, 24, 32, 48, 64, 128, 256, 512, 1024};
            for (int sz = 0; sz < 12; sz++) {
                uint8_t inbuf[1024] = {0};
                uint8_t outbuf[4096] = {0};
                size_t outsize = sizeof(outbuf);

                kr = IOConnectCallStructMethod(conn, sel, inbuf, sizes[sz], outbuf, &outsize);
                printf("    struct in=%4u: kr=0x%08x out=%zu", sizes[sz], kr, outsize);
                if (kr == KERN_SUCCESS && outsize > 0) {
                    printf(" DATA=");
                    for (size_t i = 0; i < (outsize > 32 ? 32 : outsize); i++)
                        printf("%02x", outbuf[i]);
                }
                printf("\n");

                // If first size got a non-BadArg non-standard error, try with pattern data
                if (kr != 0xe00002bc && kr != 0xe00002c9 && sizes[sz] <= 64) {
                    // Try with incrementing bytes
                    for (int i = 0; i < (int)sizes[sz]; i++) inbuf[i] = i;
                    outsize = sizeof(outbuf);
                    memset(outbuf, 0, sizeof(outbuf));
                    kern_return_t kr2 = IOConnectCallStructMethod(conn, sel, inbuf, sizes[sz], outbuf, &outsize);
                    if (kr2 != kr) {
                        printf("    struct in=%4u (pattern): kr=0x%08x out=%zu\n",
                               sizes[sz], kr2, outsize);
                    }

                    // Try with 0xFF fill
                    memset(inbuf, 0xFF, sizes[sz]);
                    outsize = sizeof(outbuf);
                    memset(outbuf, 0, sizeof(outbuf));
                    kr2 = IOConnectCallStructMethod(conn, sel, inbuf, sizes[sz], outbuf, &outsize);
                    if (kr2 != kr) {
                        printf("    struct in=%4u (0xFF):    kr=0x%08x out=%zu\n",
                               sizes[sz], kr2, outsize);
                    }
                }
            }

            // Also try scalar with input
            uint64_t scalIn[4] = {0, 1, 2, 3};
            uint64_t scalOut[4] = {0};
            uint32_t outCnt = 4;
            kr = IOConnectCallScalarMethod(conn, sel, scalIn, 4, scalOut, &outCnt);
            printf("    scalar in=4: kr=0x%08x outCnt=%u", kr, outCnt);
            if (kr == KERN_SUCCESS && outCnt > 0) {
                printf(" DATA=[");
                for (uint32_t i = 0; i < outCnt; i++)
                    printf("0x%llx%s", scalOut[i], i < outCnt-1 ? "," : "");
                printf("]");
            }
            printf("\n");

            // Try method (scalar in, struct out)
            uint8_t soutbuf[4096] = {0};
            size_t soutsize = sizeof(soutbuf);
            kr = IOConnectCallMethod(conn, sel, scalIn, 2, NULL, 0,
                                      NULL, NULL, soutbuf, &soutsize);
            if (kr != 0xe00002bc && kr != 0xe00002c9) {
                printf("    method scal→struct: kr=0x%08x outsize=%zu\n", kr, soutsize);
            }
        }

        // Test notification ports
        printf("\n  --- Notification ports ---\n");
        for (uint32_t type = 0; type < 4; type++) {
            mach_port_t port = MACH_PORT_NULL;
            mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
            kr = IOConnectSetNotificationPort(conn, type, port, 0);
            printf("  Notification type %u: kr=0x%08x\n", type, kr);
            mach_port_deallocate(mach_task_self(), port);
        }

        // Memory mapping
        printf("\n  --- Memory mapping ---\n");
        for (uint32_t mtype = 0; mtype < 16; mtype++) {
            mach_vm_address_t addr = 0;
            mach_vm_size_t size = 0;
            kr = IOConnectMapMemory64(conn, mtype, mach_task_self(),
                                       &addr, &size, kIOMapAnywhere);
            if (kr == KERN_SUCCESS) {
                printf("  [!!!] Memory type %u MAPPED: addr=0x%llx size=0x%llx\n",
                       mtype, addr, size);
            }
        }

        IOServiceClose(conn);
    }
    IOObjectRelease(svc);
}

int main(int argc, char *argv[]) {
    printf("=== VideoToolbox-Mediated AVE2 Attack Surface Probe ===\n");
    printf("Target: AppleAVE2Driver + AppleSPUProfileDriver\n");
    printf("PID: %d  UID: %d\n\n", getpid(), getuid());

    // Phase 1: Direct IOKit probe (baseline)
    probe_iokit_ave2_direct();

    // Phase 2: Create VideoToolbox encoder session
    printf("\n=== Phase 2: Creating VideoToolbox H264 encoder ===\n");
    VTCompressionSessionRef session = create_encoder(1920, 1080, kCMVideoCodecType_H264);

    if (session) {
        // Probe IOKit state changes after session creation
        probe_ave2_during_session();

        // Phase 3: Encode a frame and check IOSurface interaction
        printf("\n=== Phase 3: Encoding test frames ===\n");
        for (int f = 0; f < 3; f++) {
            CVPixelBufferRef pixelBuffer = create_test_frame(1920, 1080);
            if (!pixelBuffer) {
                printf("  [!] Failed to create pixel buffer\n");
                continue;
            }

            // Check IOSurface on first frame
            if (f == 0) {
                probe_iosurface_ave2_interaction(pixelBuffer);
            }

            CMTime pts = CMTimeMake(f * 1001, 30000);
            CMTime dur = CMTimeMake(1001, 30000);

            OSStatus status = VTCompressionSessionEncodeFrame(
                session, pixelBuffer, pts, dur, NULL, NULL, NULL);
            printf("  Frame %d encode submit: status=%d\n", f, (int)status);

            CVPixelBufferRelease(pixelBuffer);
        }

        // Flush to force encoding
        VTCompressionSessionCompleteFrames(session, kCMTimeInvalid);
        printf("  Flushed encoder, %d frames callback'd\n", g_frame_count);

        // Phase 4: Probe IOKit WHILE session is active and has encoded
        probe_ave2_with_active_session(session);

        // Try HEVC encoder too
        printf("\n=== Phase 2b: Creating HEVC encoder ===\n");
        VTCompressionSessionRef hevc = create_encoder(1920, 1080, kCMVideoCodecType_HEVC);
        if (hevc) {
            printf("  [+] HEVC encoder also created (2 concurrent sessions)\n");

            // Encode one HEVC frame
            CVPixelBufferRef pb = create_test_frame(1920, 1080);
            if (pb) {
                CMTime pts = CMTimeMake(0, 30000);
                CMTime dur = CMTimeMake(1001, 30000);
                VTCompressionSessionEncodeFrame(hevc, pb, pts, dur, NULL, NULL, NULL);
                VTCompressionSessionCompleteFrames(hevc, kCMTimeInvalid);
                CVPixelBufferRelease(pb);
            }

            VTCompressionSessionInvalidate(hevc);
            CFRelease(hevc);
        }

        VTCompressionSessionInvalidate(session);
        CFRelease(session);
    } else {
        printf("  [!] Failed to create VT encoder — probing without session\n");
    }

    // Phase 5: SPU Profile driver
    probe_spu_profile();

    printf("\n=== Probe complete ===\n");
    return 0;
}
