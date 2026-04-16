/*
 * AVDResearch — AppleAVD Attack Surface Research App
 *
 * Uses VideoToolbox to properly initialize AppleAVD, then probes
 * decoder internals from the inside with malformed codec data.
 *
 * Build: xcodebuild -project AVDResearch.xcodeproj -scheme AVDResearch
 * Or: clang -framework Foundation -framework VideoToolbox -framework CoreMedia \
 *           -framework IOKit -framework IOSurface -framework AVFoundation \
 *           -O2 -fobjc-arc -o AVDResearch main.m
 */

#import <Foundation/Foundation.h>
#import <VideoToolbox/VideoToolbox.h>
#import <CoreMedia/CoreMedia.h>
#import <IOKit/IOKitLib.h>
#import <IOSurface/IOSurface.h>
#import <AVFoundation/AVFoundation.h>

#pragma mark - Decode Callback

static int g_frameCount = 0;
static int g_errorCount = 0;
static int g_successCount = 0;

static void decodeCallback(void *ref, void *src, OSStatus status,
                           VTDecodeInfoFlags flags, CVImageBufferRef img,
                           CMTime pts, CMTime dur) {
    g_frameCount++;
    if (status == 0) g_successCount++;
    else g_errorCount++;
    
    if (g_frameCount <= 5 || g_frameCount % 100 == 0) {
        fprintf(stderr, "  [frame %d] status=%d flags=0x%x img=%p\n",
                g_frameCount, (int)status, flags, img);
    }
}

#pragma mark - Codec Test Helpers

static VTDecompressionSessionRef createH264Decoder(void) {
    uint8_t sps[] = {0x67, 0x42, 0xc0, 0x0a, 0xd9, 0x07, 0x3c, 0x04, 0x40};
    uint8_t pps[] = {0x68, 0xce, 0x38, 0x80};
    const uint8_t *ps[] = {sps, pps};
    const size_t pss[] = {sizeof(sps), sizeof(pps)};
    
    CMFormatDescriptionRef fmt = NULL;
    CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL, 2, ps, pss, 4, &fmt);
    if (!fmt) return NULL;
    
    VTDecompressionOutputCallbackRecord cb = {decodeCallback, NULL};
    VTDecompressionSessionRef sess = NULL;
    VTDecompressionSessionCreate(NULL, fmt, NULL, NULL, &cb, &sess);
    CFRelease(fmt);
    return sess;
}

static void submitFrame(VTDecompressionSessionRef sess, CMFormatDescriptionRef fmt,
                        uint8_t *data, size_t len, int frameIdx) {
    CMBlockBufferRef block = NULL;
    CMBlockBufferCreateWithMemoryBlock(NULL, data, len, kCFAllocatorNull,
                                       NULL, 0, len, 0, &block);
    
    CMSampleTimingInfo timing = {
        .duration = CMTimeMake(1, 30),
        .presentationTimeStamp = CMTimeMake(frameIdx, 30),
        .decodeTimeStamp = kCMTimeInvalid
    };
    size_t sampleSize = len;
    
    CMSampleBufferRef sample = NULL;
    CMSampleBufferCreateReady(NULL, block, fmt, 1, 1, &timing, 1, &sampleSize, &sample);
    
    if (sample) {
        VTDecodeFrameFlags decFlags = kVTDecodeFrame_EnableAsynchronousDecompression;
        VTDecodeInfoFlags infoFlags = 0;
        VTDecompressionSessionDecodeFrame(sess, sample, decFlags, NULL, &infoFlags);
        CFRelease(sample);
    }
    if (block) CFRelease(block);
}

#pragma mark - Fuzz Campaigns

static void fuzzH264SliceHeaders(void) {
    fprintf(stderr, "\n=== Campaign 1: H.264 Slice Header Fuzzing ===\n");
    
    // Create format description (kept separate for submitFrame)
    uint8_t sps[] = {0x67, 0x42, 0xc0, 0x0a, 0xd9, 0x07, 0x3c, 0x04, 0x40};
    uint8_t pps[] = {0x68, 0xce, 0x38, 0x80};
    const uint8_t *ps[] = {sps, pps};
    const size_t pss[] = {sizeof(sps), sizeof(pps)};
    CMFormatDescriptionRef fmt = NULL;
    CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL, 2, ps, pss, 4, &fmt);
    
    VTDecompressionSessionRef sess = createH264Decoder();
    if (!sess) { fprintf(stderr, "  Failed to create decoder\n"); return; }
    
    g_frameCount = g_errorCount = g_successCount = 0;
    
    // Generate 1000 malformed IDR frames with systematic mutations
    for (int i = 0; i < 1000; i++) {
        size_t frameSize = 32 + (arc4random_uniform(4064)); // 32-4096 bytes
        uint8_t *frame = malloc(frameSize);
        
        // Length prefix
        uint32_t nalLen = (uint32_t)(frameSize - 4);
        frame[0] = (nalLen >> 24) & 0xFF;
        frame[1] = (nalLen >> 16) & 0xFF;
        frame[2] = (nalLen >> 8) & 0xFF;
        frame[3] = nalLen & 0xFF;
        
        // NAL header — vary the type
        uint8_t nalTypes[] = {0x65, 0x61, 0x41, 0x01, 0x05, 0x06, 0x07, 0x08, 0x09};
        frame[4] = nalTypes[i % 9];
        
        // Mutation strategies for the payload
        switch (i % 8) {
            case 0: // All zeros
                memset(frame + 5, 0x00, frameSize - 5);
                break;
            case 1: // All ones (max exp-golomb)
                memset(frame + 5, 0xFF, frameSize - 5);
                break;
            case 2: // Random
                arc4random_buf(frame + 5, frameSize - 5);
                break;
            case 3: // Alternating
                for (size_t j = 5; j < frameSize; j++) frame[j] = (j & 1) ? 0xFF : 0x00;
                break;
            case 4: // Start code injection (confused framing)
                arc4random_buf(frame + 5, frameSize - 5);
                if (frameSize > 20) { frame[10] = 0; frame[11] = 0; frame[12] = 0; frame[13] = 1; }
                break;
            case 5: // Integer overflow triggers
                memset(frame + 5, 0x00, frameSize - 5);
                frame[5] = 0x9F; // Large first_mb_in_slice
                break;
            case 6: // SEI message flood
                frame[4] = 0x06; // SEI NAL
                memset(frame + 5, 0xFF, frameSize - 5);
                break;
            case 7: // Truncated to minimum
                frameSize = 8;
                frame[0] = 0; frame[1] = 0; frame[2] = 0; frame[3] = 4;
                frame[4] = 0x65; frame[5] = 0; frame[6] = 0; frame[7] = 0;
                break;
        }
        
        submitFrame(sess, fmt, frame, frameSize, i);
        free(frame);
    }
    
    VTDecompressionSessionWaitForAsynchronousFrames(sess);
    fprintf(stderr, "  Results: %d frames, %d errors, %d success\n",
            g_frameCount, g_errorCount, g_successCount);
    
    VTDecompressionSessionInvalidate(sess);
    CFRelease(sess);
    CFRelease(fmt);
}

static void fuzzProResFrames(void) {
    fprintf(stderr, "\n=== Campaign 2: ProRes Frame Fuzzing ===\n");
    
    // ProRes uses a different AppleAVD code path
    CMFormatDescriptionRef fmt = NULL;
    NSDictionary *ext = @{};
    CMVideoFormatDescriptionCreate(NULL, 'ap4h', 64, 64,
        (__bridge CFDictionaryRef)ext, &fmt);
    
    if (!fmt) { fprintf(stderr, "  Failed to create ProRes format\n"); return; }
    
    VTDecompressionOutputCallbackRecord cb = {decodeCallback, NULL};
    VTDecompressionSessionRef sess = NULL;
    VTDecompressionSessionCreate(NULL, fmt, NULL, NULL, &cb, &sess);
    
    if (!sess) { fprintf(stderr, "  Failed to create ProRes decoder\n"); CFRelease(fmt); return; }
    
    g_frameCount = g_errorCount = g_successCount = 0;
    
    // ProRes frame structure: frame header + picture header + slices
    for (int i = 0; i < 500; i++) {
        size_t frameSize = 256 + arc4random_uniform(8000);
        uint8_t *frame = calloc(1, frameSize);
        
        // ProRes frame header (first 8 bytes)
        uint32_t fsize = (uint32_t)frameSize;
        frame[0] = (fsize >> 24); frame[1] = (fsize >> 16);
        frame[2] = (fsize >> 8); frame[3] = fsize;
        frame[4] = 'i'; frame[5] = 'c'; frame[6] = 'p'; frame[7] = 'f'; // ProRes magic
        
        // Vary the header fields
        frame[8] = 0; // header size high
        frame[9] = 148; // header size low (standard)
        frame[10] = 0; // version
        frame[11] = (i % 4) + 1; // creator_id
        
        // Width/height
        frame[12] = 0; frame[13] = 64; // width
        frame[14] = 0; frame[15] = 64; // height
        
        // Mutation: randomize rest
        arc4random_buf(frame + 16, frameSize - 16);
        
        // Wrap in CMBlockBuffer without length prefix (ProRes is self-framing)
        CMBlockBufferRef block = NULL;
        CMBlockBufferCreateWithMemoryBlock(NULL, frame, frameSize, kCFAllocatorNull,
                                           NULL, 0, frameSize, 0, &block);
        
        CMSampleTimingInfo timing = {
            .duration = CMTimeMake(1, 30),
            .presentationTimeStamp = CMTimeMake(i, 30),
            .decodeTimeStamp = kCMTimeInvalid
        };
        size_t sampleSize = frameSize;
        
        CMSampleBufferRef sample = NULL;
        CMSampleBufferCreateReady(NULL, block, fmt, 1, 1, &timing, 1, &sampleSize, &sample);
        
        if (sample) {
            VTDecodeFrameFlags flags = kVTDecodeFrame_EnableAsynchronousDecompression;
            VTDecodeInfoFlags infoFlags = 0;
            VTDecompressionSessionDecodeFrame(sess, sample, flags, NULL, &infoFlags);
            CFRelease(sample);
        }
        if (block) CFRelease(block);
        free(frame);
    }
    
    VTDecompressionSessionWaitForAsynchronousFrames(sess);
    fprintf(stderr, "  Results: %d frames, %d errors, %d success\n",
            g_frameCount, g_errorCount, g_successCount);
    
    VTDecompressionSessionInvalidate(sess);
    CFRelease(sess);
    CFRelease(fmt);
}

#pragma mark - Main

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        fprintf(stderr, "=== AVDResearch: AppleAVD Attack Surface Research ===\n");
        fprintf(stderr, "=== Authorized security research, A18 Pro (t8140) ===\n\n");
        
        // Run fuzz campaigns
        fuzzH264SliceHeaders();
        fuzzProResFrames();
        
        fprintf(stderr, "\n=== All campaigns complete ===\n");
        fprintf(stderr, "Check /Library/Logs/DiagnosticReports/ for crashes\n");
        
        return 0;
    }
}
