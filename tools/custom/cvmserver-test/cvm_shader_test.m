// cvm_shader_test.m — Observe CVMServer → AMFI code signing chain
// Compiles a trivial Metal shader and checks if CVMServer registers
// a cdhash with AMFI. This is NORMAL app behavior (any Metal app does this).
//
// Build:
//   clang -framework Metal -framework Foundation -fobjc-arc \
//     -o cvm_shader_test cvm_shader_test.m
//
// Usage:
//   ./cvm_shader_test

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <sys/stat.h>
#include <dirent.h>
#include <string.h>
#include <time.h>

// Snapshot the CVMS directory contents before and after shader compilation
static NSArray<NSDictionary *> *snapshotCVMSDirectory(void) {
    NSMutableArray *entries = [NSMutableArray array];
    NSString *path = @"/private/var/db/CVMS";
    NSFileManager *fm = [NSFileManager defaultManager];
    NSError *error = nil;
    NSArray *files = [fm contentsOfDirectoryAtPath:path error:&error];
    if (error) {
        NSLog(@"[CVMS] Cannot read %@: %@", path, error.localizedDescription);
        return entries;
    }
    for (NSString *file in files) {
        NSString *full = [path stringByAppendingPathComponent:file];
        NSDictionary *attrs = [fm attributesOfItemAtPath:full error:nil];
        [entries addObject:@{
            @"name": file,
            @"size": attrs[NSFileSize] ?: @0,
            @"modified": attrs[NSFileModificationDate] ?: [NSDate date]
        }];
    }
    return entries;
}

static void printSnapshot(NSString *label, NSArray<NSDictionary *> *snap) {
    NSLog(@"[CVMS] --- %@ (%lu entries) ---", label, (unsigned long)snap.count);
    for (NSDictionary *e in snap) {
        NSLog(@"[CVMS]   %@ (%@ bytes, mod %@)", e[@"name"], e[@"size"], e[@"modified"]);
    }
}

static NSSet<NSString *> *namesFromSnapshot(NSArray<NSDictionary *> *snap) {
    NSMutableSet *s = [NSMutableSet set];
    for (NSDictionary *e in snap) {
        [s addObject:e[@"name"]];
    }
    return s;
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSLog(@"=== CVMServer → AMFI Chain Observer ===");
        NSLog(@"PID: %d", getpid());

        // 1. Snapshot CVMS directory BEFORE
        NSArray *before = snapshotCVMSDirectory();
        printSnapshot(@"BEFORE shader compile", before);

        // 2. Get Metal device
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (!device) {
            NSLog(@"[ERROR] No Metal device available");
            return 1;
        }
        NSLog(@"[METAL] Device: %@", device.name);

        // 3. Trivial compute shader — just doubles values in a buffer
        NSString *shaderSource = @""
            "#include <metal_stdlib>\n"
            "using namespace metal;\n"
            "\n"
            "kernel void double_values(\n"
            "    device float *data [[buffer(0)]],\n"
            "    uint tid [[thread_position_in_grid]])\n"
            "{\n"
            "    data[tid] = data[tid] * 2.0;\n"
            "}\n";

        NSLog(@"[METAL] Compiling shader...");
        NSDate *compileStart = [NSDate date];

        NSError *error = nil;
        MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
        id<MTLLibrary> library = [device newLibraryWithSource:shaderSource
                                                      options:opts
                                                        error:&error];
        NSTimeInterval elapsed = [[NSDate date] timeIntervalSinceDate:compileStart];

        if (!library) {
            NSLog(@"[ERROR] Shader compilation failed: %@", error.localizedDescription);
            return 1;
        }
        NSLog(@"[METAL] Shader compiled successfully in %.3f seconds", elapsed);
        NSLog(@"[METAL] Library functions: %@", library.functionNames);

        // 4. Verify the function exists
        id<MTLFunction> fn = [library newFunctionWithName:@"double_values"];
        if (fn) {
            NSLog(@"[METAL] Function 'double_values' found, type: %ld",
                  (long)fn.functionType);
        }

        // Brief pause to let CVMServer finish writing
        [NSThread sleepForTimeInterval:0.5];

        // 5. Snapshot CVMS directory AFTER
        NSArray *after = snapshotCVMSDirectory();
        printSnapshot(@"AFTER shader compile", after);

        // 6. Diff
        NSSet *beforeNames = namesFromSnapshot(before);
        NSSet *afterNames = namesFromSnapshot(after);
        NSMutableSet *newFiles = [afterNames mutableCopy];
        [newFiles minusSet:beforeNames];

        if (newFiles.count > 0) {
            NSLog(@"[RESULT] NEW files in /private/var/db/CVMS/:");
            for (NSString *name in newFiles) {
                NSLog(@"[RESULT]   + %@", name);
            }
            NSLog(@"[RESULT] CVMServer wrote %lu new code-signed object(s)",
                  (unsigned long)newFiles.count);
            NSLog(@"[CHAIN] CVMServer → AMFI registration LIKELY occurred");
            NSLog(@"[CHAIN] (Check log stream output for AMFI cdhash confirmation)");
        } else {
            NSLog(@"[RESULT] No new files in CVMS directory");
            NSLog(@"[NOTE] Shader may have been cached from prior compilation");
            NSLog(@"[NOTE] Check if cvmsCodeSignObj files exist with recent timestamps");

            // Check for recently modified files
            for (NSDictionary *e in after) {
                NSDate *mod = e[@"modified"];
                if ([[NSDate date] timeIntervalSinceDate:mod] < 5.0) {
                    NSLog(@"[RESULT] Recently modified: %@ (%.1fs ago)",
                          e[@"name"],
                          [[NSDate date] timeIntervalSinceDate:mod]);
                }
            }
        }

        // 7. Quick check: is CVMServer running?
        NSLog(@"[INFO] Checking CVMServer process...");
        system("ps aux | grep -i [C]VMServer");

        NSLog(@"=== Test complete ===");
    }
    return 0;
}
