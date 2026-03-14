// jpeg_exhaust_probe.m — AppleJPEG driver resource exhaustion & ImageIO bypass test
// Build: clang -framework Foundation -framework IOKit -framework ImageIO -framework CoreGraphics -fobjc-arc -o jpeg_exhaust_probe jpeg_exhaust_probe.m

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
#import <mach/mach.h>
#import <sys/time.h>

#pragma mark - JPEG Driver UserClient Enumeration

static void enumerate_jpeg_services(void) {
    printf("=== AppleJPEG IOKit Service Enumeration ===\n");

    // Find all JPEG-related services
    const char *serviceNames[] = {
        "AppleJPEGDriver",
        "AppleJPEGDriverUserClient",
        "AppleJPEG",
    };

    for (int i = 0; i < 3; i++) {
        CFMutableDictionaryRef match = IOServiceMatching(serviceNames[i]);
        io_iterator_t iter;
        kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);

        if (kr != KERN_SUCCESS) {
            printf("  %s: no services\n", serviceNames[i]);
            continue;
        }

        io_service_t svc;
        int count = 0;
        while ((svc = IOIteratorNext(iter))) {
            io_name_t name, className;
            IORegistryEntryGetName(svc, name);
            IOObjectGetClass(svc, className);
            printf("  %s: %s (class=%s, handle=%u)\n", serviceNames[i], name, className, svc);

            // Read properties
            CFTypeRef matchCat = IORegistryEntryCreateCFProperty(svc, CFSTR("IOMatchCategory"), kCFAllocatorDefault, 0);
            if (matchCat) {
                char buf[128];
                CFStringGetCString(matchCat, buf, sizeof(buf), kCFStringEncodingUTF8);
                printf("    IOMatchCategory: %s\n", buf);
                CFRelease(matchCat);
            }

            count++;
            IOObjectRelease(svc);
        }
        IOObjectRelease(iter);
        if (count == 0) printf("  %s: 0 instances\n", serviceNames[i]);
    }
    printf("\n");
}

#pragma mark - Connection Exhaustion Test

static void test_connection_exhaustion(void) {
    printf("=== JPEG Connection Exhaustion Test ===\n");

    CFMutableDictionaryRef match = IOServiceMatching("AppleJPEGDriver");
    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);

    if (kr != KERN_SUCCESS) {
        printf("  No AppleJPEGDriver found\n\n");
        return;
    }

    io_service_t svc = IOIteratorNext(iter);
    IOObjectRelease(iter);

    if (!svc) {
        printf("  No JPEG service available\n\n");
        return;
    }

    // Try opening many connections simultaneously
    io_connect_t *connections = calloc(1024, sizeof(io_connect_t));
    int openCount = 0;
    int failCount = 0;

    struct timeval start, end;
    gettimeofday(&start, NULL);

    for (int i = 0; i < 1024; i++) {
        // Try all types 0-7 round-robin
        uint32_t type = i % 8;
        kr = IOServiceOpen(svc, mach_task_self(), type, &connections[i]);
        if (kr == KERN_SUCCESS) {
            openCount++;
        } else {
            failCount++;
            connections[i] = 0;
            if (failCount == 1) {
                printf("  First failure at connection %d: 0x%x\n", i, kr);
            }
        }
    }

    gettimeofday(&end, NULL);
    double elapsed = (end.tv_sec - start.tv_sec) + (end.tv_usec - start.tv_usec) / 1e6;

    printf("  Opened: %d, Failed: %d, Time: %.3fs\n", openCount, failCount, elapsed);
    printf("  Rate: %.0f opens/sec\n", openCount / elapsed);

    // Close all
    for (int i = 0; i < 1024; i++) {
        if (connections[i]) {
            IOServiceClose(connections[i]);
        }
    }

    // Now test: can we open MORE than the system can handle?
    printf("\n  Attempting 4096 connections...\n");

    io_connect_t *bigPool = calloc(4096, sizeof(io_connect_t));
    openCount = 0;

    for (int i = 0; i < 4096; i++) {
        kr = IOServiceOpen(svc, mach_task_self(), i % 8, &bigPool[i]);
        if (kr == KERN_SUCCESS) {
            openCount++;
        } else {
            bigPool[i] = 0;
            if (openCount > 0 && i == openCount) {
                printf("  Limit reached at %d connections: 0x%x\n", i, kr);
            }
            break;
        }
    }

    printf("  Max simultaneous connections: %d\n", openCount);

    // Clean up
    for (int i = 0; i < 4096; i++) {
        if (bigPool[i]) IOServiceClose(bigPool[i]);
    }
    free(bigPool);
    free(connections);

    IOObjectRelease(svc);
    printf("\n");
}

#pragma mark - ImageIO Framework Path Test

static void test_imageio_decode(void) {
    printf("=== ImageIO JPEG Decode Path Test ===\n");

    // Create a minimal valid JPEG in memory
    // JPEG SOI (0xFFD8) + APP0 + minimal frame
    // Use CGImageSource to test if decode goes through IOKit or software

    // Create a 2x2 pixel JPEG using CGImageDestination
    CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(NULL, 2, 2, 8, 8, colorSpace,
        kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little);

    // Draw something
    CGContextSetRGBFillColor(ctx, 1.0, 0.0, 0.0, 1.0);
    CGContextFillRect(ctx, CGRectMake(0, 0, 2, 2));

    CGImageRef image = CGBitmapContextCreateImage(ctx);

    // Encode to JPEG
    NSMutableData *jpegData = [NSMutableData data];
    CGImageDestinationRef dest = CGImageDestinationCreateWithData(
        (__bridge CFMutableDataRef)jpegData,
        CFSTR("public.jpeg"), 1, NULL);
    CGImageDestinationAddImage(dest, image, NULL);
    CGImageDestinationFinalize(dest);

    printf("  Generated JPEG: %lu bytes\n", (unsigned long)[jpegData length]);

    // Now decode it and measure timing
    struct timeval start, end;
    gettimeofday(&start, NULL);

    for (int i = 0; i < 100; i++) {
        CGImageSourceRef src = CGImageSourceCreateWithData((__bridge CFDataRef)jpegData, NULL);
        if (src) {
            CGImageRef decoded = CGImageSourceCreateImageAtIndex(src, 0, NULL);
            if (decoded) CGImageRelease(decoded);
            CFRelease(src);
        }
    }

    gettimeofday(&end, NULL);
    double elapsed = (end.tv_sec - start.tv_sec) + (end.tv_usec - start.tv_usec) / 1e6;
    printf("  100 JPEG decodes: %.3fs (%.1fms/decode)\n", elapsed, elapsed * 10);

    // Now test with a large JPEG
    CGContextRef bigCtx = CGBitmapContextCreate(NULL, 4096, 4096, 8, 16384, colorSpace,
        kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little);
    CGContextSetRGBFillColor(bigCtx, 0.5, 0.5, 0.5, 1.0);
    CGContextFillRect(bigCtx, CGRectMake(0, 0, 4096, 4096));
    CGImageRef bigImage = CGBitmapContextCreateImage(bigCtx);

    NSMutableData *bigJpegData = [NSMutableData data];
    CGImageDestinationRef bigDest = CGImageDestinationCreateWithData(
        (__bridge CFMutableDataRef)bigJpegData,
        CFSTR("public.jpeg"), 1, NULL);
    CGImageDestinationAddImage(bigDest, bigImage, NULL);
    CGImageDestinationFinalize(bigDest);

    printf("  Generated 4096x4096 JPEG: %lu bytes (%.1f MB)\n",
           (unsigned long)[bigJpegData length],
           [bigJpegData length] / 1048576.0);

    gettimeofday(&start, NULL);
    for (int i = 0; i < 10; i++) {
        CGImageSourceRef src = CGImageSourceCreateWithData((__bridge CFDataRef)bigJpegData, NULL);
        if (src) {
            CGImageRef decoded = CGImageSourceCreateImageAtIndex(src, 0, NULL);
            if (decoded) CGImageRelease(decoded);
            CFRelease(src);
        }
    }
    gettimeofday(&end, NULL);
    elapsed = (end.tv_sec - start.tv_sec) + (end.tv_usec - start.tv_usec) / 1e6;
    printf("  10x 4096x4096 JPEG decodes: %.3fs (%.1fms/decode)\n", elapsed, elapsed * 100);

    // Check if hardware decode is used by monitoring timing for very large images
    printf("\n  --- Checking hardware vs software decode path ---\n");
    printf("  (Hardware decode typically has fixed overhead + DMA time)\n");
    printf("  (Software decode scales linearly with pixel count)\n");

    int sizes[] = {256, 512, 1024, 2048, 4096};
    for (int s = 0; s < 5; s++) {
        int sz = sizes[s];
        CGContextRef sCtx = CGBitmapContextCreate(NULL, sz, sz, 8, sz*4, colorSpace,
            kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little);
        CGContextSetRGBFillColor(sCtx, 0.3, 0.7, 0.2, 1.0);
        CGContextFillRect(sCtx, CGRectMake(0, 0, sz, sz));
        CGImageRef sImage = CGBitmapContextCreateImage(sCtx);

        NSMutableData *sData = [NSMutableData data];
        CGImageDestinationRef sDest = CGImageDestinationCreateWithData(
            (__bridge CFMutableDataRef)sData, CFSTR("public.jpeg"), 1, NULL);
        CGImageDestinationAddImage(sDest, sImage, NULL);
        CGImageDestinationFinalize(sDest);

        gettimeofday(&start, NULL);
        for (int i = 0; i < 50; i++) {
            CGImageSourceRef src = CGImageSourceCreateWithData((__bridge CFDataRef)sData, NULL);
            if (src) {
                CGImageRef decoded = CGImageSourceCreateImageAtIndex(src, 0, NULL);
                if (decoded) CGImageRelease(decoded);
                CFRelease(src);
            }
        }
        gettimeofday(&end, NULL);
        elapsed = (end.tv_sec - start.tv_sec) + (end.tv_usec - start.tv_usec) / 1e6;
        printf("    %dx%d (%luB): %.1fms/decode\n", sz, sz, (unsigned long)[sData length],
               elapsed * 1000 / 50);

        CGImageRelease(sImage);
        CGContextRelease(sCtx);
        CFRelease(sDest);
    }

    // Cleanup
    CFRelease(dest);
    CFRelease(bigDest);
    CGImageRelease(image);
    CGImageRelease(bigImage);
    CGContextRelease(ctx);
    CGContextRelease(bigCtx);
    CGColorSpaceRelease(colorSpace);

    printf("\n");
}

#pragma mark - Selector Probing (quick check)

static void probe_jpeg_selectors(void) {
    printf("=== JPEG UserClient Selector Quick Check ===\n");

    CFMutableDictionaryRef match = IOServiceMatching("AppleJPEGDriver");
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);

    if (!svc) {
        printf("  No AppleJPEGDriver\n\n");
        return;
    }

    // Open type 0
    io_connect_t conn = 0;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    if (kr != KERN_SUCCESS) {
        printf("  Cannot open type 0: 0x%x\n\n", kr);
        IOObjectRelease(svc);
        return;
    }

    printf("  Opened type 0 (conn=%u)\n", conn);

    // Scan selectors 0-31 with different calling conventions
    int notpriv = 0, badargy = 0, success = 0, other = 0;

    for (uint32_t sel = 0; sel < 32; sel++) {
        // No args
        uint64_t out[4] = {0};
        uint32_t outCnt = 4;
        kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, out, &outCnt);

        if (kr == 0) {
            success++;
            printf("  sel %u: SUCCESS out=[%llu,%llu,%llu,%llu]\n",
                   sel, out[0], out[1], out[2], out[3]);
        } else if (kr == 0xe00002c1) {
            notpriv++;
        } else if (kr == 0xe00002bc) {
            badargy++;
            printf("  sel %u: BadArg\n", sel);
        } else {
            other++;
            printf("  sel %u: 0x%x\n", sel, kr);
        }
    }

    printf("  Summary (0-31): %d Success, %d NotPriv, %d BadArg, %d Other\n",
           success, notpriv, badargy, other);

    // Test struct input on NotPriv selectors
    printf("\n  Testing struct input on sel 0...\n");
    uint8_t structIn[64] = {0};
    size_t structOutSize = 64;
    uint8_t structOut[64] = {0};

    kr = IOConnectCallStructMethod(conn, 0, structIn, 64, structOut, &structOutSize);
    printf("  sel 0 struct(64B): 0x%x, outSize=%zu\n", kr, structOutSize);

    IOServiceClose(conn);
    IOObjectRelease(svc);
    printf("\n");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("AppleJPEG Driver Resource Exhaustion Probe\n");
        printf("==========================================\n");
        printf("PID: %d, UID: %d, EUID: %d\n\n", getpid(), getuid(), geteuid());

        enumerate_jpeg_services();
        probe_jpeg_selectors();
        test_connection_exhaustion();
        test_imageio_decode();

        printf("=== Done ===\n");
    }
    return 0;
}
