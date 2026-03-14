// gpu_shared_probe.m — Test GPU shared memory for cross-process data leakage
// From Phase 3.2: 128MB GPU shared region with carveout enforcement DISABLED
// Tests: shared buffer contents, IOSurface-backed textures, compute shader timing

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <stdio.h>
#include <string.h>
#include <mach/mach_time.h>

// Fill pattern for detection
#define MAGIC_PATTERN 0xDEADBEEF42424242ULL

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== GPU Shared Memory Carveout Probe ===\n");
        printf("UID: %d, PID: %d\n\n", getuid(), getpid());

        // Get Metal device
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (!device) {
            printf("[!] No Metal device\n");
            return 1;
        }
        printf("[+] Metal device: %s\n", [[device name] UTF8String]);
        printf("    Max buffer size: %lu MB\n", [device maxBufferLength] / (1024*1024));
        printf("    Unified memory: %s\n", [device hasUnifiedMemory] ? "YES" : "NO");

        // ===== Test 1: Check uninitialized shared buffer contents =====
        printf("\n=== Test 1: Uninitialized shared buffer scan ===\n");
        {
            // Create shared buffer (CPU + GPU accessible)
            size_t sizes[] = {4096, 65536, 1*1024*1024, 16*1024*1024, 64*1024*1024, 128*1024*1024};
            int nsizes = sizeof(sizes)/sizeof(sizes[0]);

            for (int s = 0; s < nsizes; s++) {
                size_t sz = sizes[s];
                id<MTLBuffer> buf = [device newBufferWithLength:sz
                    options:MTLResourceStorageModeShared];

                if (!buf) {
                    printf("  %zu bytes: allocation FAILED\n", sz);
                    continue;
                }

                // Scan for non-zero content (residual data from other processes)
                uint64_t *ptr = (uint64_t *)[buf contents];
                size_t words = sz / sizeof(uint64_t);
                size_t nonzero = 0;
                uint64_t first_nonzero_val = 0;
                size_t first_nonzero_off = 0;

                for (size_t i = 0; i < words; i++) {
                    if (ptr[i] != 0) {
                        if (nonzero == 0) {
                            first_nonzero_val = ptr[i];
                            first_nonzero_off = i * sizeof(uint64_t);
                        }
                        nonzero++;
                    }
                }

                if (nonzero > 0) {
                    printf("  %8zu bytes: %zu/%zu words non-zero (%.1f%%) — RESIDUAL DATA!\n",
                           sz, nonzero, words, 100.0 * nonzero / words);
                    printf("    First non-zero at offset 0x%zx: 0x%016llx\n",
                           first_nonzero_off, first_nonzero_val);

                    // Sample some non-zero values
                    printf("    Sample non-zero values: ");
                    int shown = 0;
                    for (size_t i = 0; i < words && shown < 8; i++) {
                        if (ptr[i] != 0) {
                            printf("0x%016llx ", ptr[i]);
                            shown++;
                        }
                    }
                    printf("\n");
                } else {
                    printf("  %8zu bytes: all zero (properly zeroed)\n", sz);
                }
            }
        }

        // ===== Test 2: Write pattern, release, reallocate =====
        printf("\n=== Test 2: Write-release-reallocate pattern ===\n");
        {
            // Write a pattern to a shared buffer, release it, allocate a new one
            // and check if we can see our own pattern (freed memory reuse)
            size_t sz = 16 * 1024 * 1024; // 16MB

            // Write pattern
            id<MTLBuffer> buf1 = [device newBufferWithLength:sz
                options:MTLResourceStorageModeShared];
            if (buf1) {
                uint64_t *ptr1 = (uint64_t *)[buf1 contents];
                for (size_t i = 0; i < sz / 8; i++) {
                    ptr1[i] = MAGIC_PATTERN ^ (i * 7);
                }
                printf("  Wrote pattern to 16MB shared buffer\n");

                // Release
                buf1 = nil;
                printf("  Released buffer\n");

                // Reallocate same size
                id<MTLBuffer> buf2 = [device newBufferWithLength:sz
                    options:MTLResourceStorageModeShared];
                if (buf2) {
                    uint64_t *ptr2 = (uint64_t *)[buf2 contents];
                    size_t matches = 0;
                    for (size_t i = 0; i < sz / 8; i++) {
                        if (ptr2[i] == (MAGIC_PATTERN ^ (i * 7))) {
                            matches++;
                        }
                    }
                    if (matches > 0) {
                        printf("  FOUND %zu pattern matches in new buffer — freed memory NOT zeroed!\n", matches);
                    } else {
                        // Check for any non-zero
                        size_t nonzero = 0;
                        for (size_t i = 0; i < sz / 8; i++) {
                            if (ptr2[i] != 0) nonzero++;
                        }
                        if (nonzero > 0) {
                            printf("  %zu non-zero words (different data) — memory reused but from different source\n", nonzero);
                        } else {
                            printf("  All zero — freed memory properly zeroed\n");
                        }
                    }
                    buf2 = nil;
                }
            }
        }

        // ===== Test 3: Private buffer scan (GPU-only) =====
        printf("\n=== Test 3: Private (GPU-only) buffer contents ===\n");
        {
            // Private buffers are GPU-only. On unified memory, the pages might
            // still be readable if mapped. Check if Metal exposes contents.
            id<MTLBuffer> privBuf = [device newBufferWithLength:1*1024*1024
                options:MTLResourceStorageModePrivate];
            if (privBuf) {
                // Private buffers don't have CPU-accessible contents
                printf("  Private 1MB buffer allocated (no CPU access by design)\n");
                printf("  Cannot read contents directly — need blit to shared buffer\n");

                // Create shared staging buffer
                id<MTLBuffer> staging = [device newBufferWithLength:1*1024*1024
                    options:MTLResourceStorageModeShared];

                if (staging) {
                    // Use blit to copy private → shared
                    id<MTLCommandQueue> queue = [device newCommandQueue];
                    id<MTLCommandBuffer> cmdBuf = [queue commandBuffer];
                    id<MTLBlitCommandEncoder> blit = [cmdBuf blitCommandEncoder];
                    [blit copyFromBuffer:privBuf sourceOffset:0
                           toBuffer:staging destinationOffset:0 size:1*1024*1024];
                    [blit endEncoding];
                    [cmdBuf commit];
                    [cmdBuf waitUntilCompleted];

                    uint64_t *ptr = (uint64_t *)[staging contents];
                    size_t nonzero = 0;
                    for (size_t i = 0; i < 1*1024*1024 / 8; i++) {
                        if (ptr[i] != 0) nonzero++;
                    }
                    if (nonzero > 0) {
                        printf("  Private buffer has %zu non-zero words — RESIDUAL GPU DATA!\n", nonzero);
                        printf("  First non-zero: 0x%016llx\n", ptr[0]);
                    } else {
                        printf("  Private buffer all zero\n");
                    }
                }
            }
        }

        // ===== Test 4: Compute shader timing (side channel) =====
        printf("\n=== Test 4: Compute shader timing probe ===\n");
        {
            // Create a trivial compute shader that reads memory and measures
            // if access time varies based on content (cache side channel)
            NSString *shaderSrc = @
            "#include <metal_stdlib>\n"
            "using namespace metal;\n"
            "kernel void read_probe(device uint *input [[buffer(0)]],\n"
            "                       device uint *output [[buffer(1)]],\n"
            "                       uint id [[thread_position_in_grid]]) {\n"
            "    uint sum = 0;\n"
            "    for (uint i = 0; i < 256; i++) {\n"
            "        sum += input[(id * 256 + i) % 262144];\n"  // 1MB read
            "    }\n"
            "    output[id] = sum;\n"
            "}\n";

            NSError *error = nil;
            id<MTLLibrary> lib = [device newLibraryWithSource:shaderSrc options:nil error:&error];
            if (!lib) {
                printf("  Shader compile error: %s\n", [[error description] UTF8String]);
            } else {
                id<MTLFunction> func = [lib newFunctionWithName:@"read_probe"];
                id<MTLComputePipelineState> pipeline = [device newComputePipelineStateWithFunction:func error:&error];

                if (pipeline) {
                    id<MTLBuffer> input = [device newBufferWithLength:1*1024*1024
                        options:MTLResourceStorageModeShared];
                    id<MTLBuffer> output = [device newBufferWithLength:4096
                        options:MTLResourceStorageModeShared];

                    id<MTLCommandQueue> queue = [device newCommandQueue];

                    // Warm up
                    for (int warm = 0; warm < 3; warm++) {
                        id<MTLCommandBuffer> cmd = [queue commandBuffer];
                        id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
                        [enc setComputePipelineState:pipeline];
                        [enc setBuffer:input offset:0 atIndex:0];
                        [enc setBuffer:output offset:0 atIndex:1];
                        [enc dispatchThreads:MTLSizeMake(1024, 1, 1)
                             threadsPerThreadgroup:MTLSizeMake(64, 1, 1)];
                        [enc endEncoding];
                        [cmd commit];
                        [cmd waitUntilCompleted];
                    }

                    // Measure timing
                    uint64_t total_ns = 0;
                    int runs = 10;
                    for (int r = 0; r < runs; r++) {
                        uint64_t start = mach_absolute_time();
                        id<MTLCommandBuffer> cmd = [queue commandBuffer];
                        id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
                        [enc setComputePipelineState:pipeline];
                        [enc setBuffer:input offset:0 atIndex:0];
                        [enc setBuffer:output offset:0 atIndex:1];
                        [enc dispatchThreads:MTLSizeMake(1024, 1, 1)
                             threadsPerThreadgroup:MTLSizeMake(64, 1, 1)];
                        [enc endEncoding];
                        [cmd commit];
                        [cmd waitUntilCompleted];
                        uint64_t end = mach_absolute_time();

                        mach_timebase_info_data_t tb;
                        mach_timebase_info(&tb);
                        uint64_t ns = (end - start) * tb.numer / tb.denom;
                        total_ns += ns;
                    }
                    printf("  Compute shader 1024 threads x 256 reads: avg %llu us\n",
                           total_ns / runs / 1000);
                }
            }
        }

        // ===== Test 5: Multiple process GPU buffer test =====
        printf("\n=== Test 5: Cross-process setup ===\n");
        {
            // Write a distinctive pattern to a shared buffer
            size_t sz = 4 * 1024 * 1024;
            id<MTLBuffer> sharedBuf = [device newBufferWithLength:sz
                options:MTLResourceStorageModeShared];
            if (sharedBuf) {
                uint32_t *ptr = (uint32_t *)[sharedBuf contents];
                // Write PID-stamped pattern
                for (size_t i = 0; i < sz / 4; i++) {
                    ptr[i] = (uint32_t)(getpid() << 16) | (i & 0xFFFF);
                }

                printf("  Wrote PID-stamped pattern (%d) to 4MB shared buffer\n", getpid());
                printf("  Buffer GPU address: %llu\n", (unsigned long long)[sharedBuf gpuAddress]);
                printf("  Keeping buffer alive for cross-process test...\n");

                // Don't release — let it exist while another process scans

                // Now allocate new buffers and check for OTHER process data
                for (int trial = 0; trial < 5; trial++) {
                    id<MTLBuffer> scanBuf = [device newBufferWithLength:sz
                        options:MTLResourceStorageModeShared];
                    if (scanBuf) {
                        uint32_t *sptr = (uint32_t *)[scanBuf contents];
                        size_t nonzero = 0;
                        size_t our_pattern = 0;
                        size_t foreign = 0;
                        for (size_t i = 0; i < sz / 4; i++) {
                            if (sptr[i] != 0) {
                                nonzero++;
                                if ((sptr[i] >> 16) == (uint32_t)getpid()) {
                                    our_pattern++;
                                } else {
                                    foreign++;
                                }
                            }
                        }
                        printf("  Trial %d: %zu nonzero, %zu our_pattern, %zu foreign\n",
                               trial, nonzero, our_pattern, foreign);
                        scanBuf = nil;
                    }
                }
            }
        }

        printf("\n=== GPU Shared Memory Probe Complete ===\n");
    }
    return 0;
}
