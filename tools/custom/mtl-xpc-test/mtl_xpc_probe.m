// mtl_xpc_probe.m — Observe MTLCompilerService XPC protocol
// Connects to com.apple.MTLCompilerService and sends minimal benign messages
// to understand the handshake, required keys, and error responses.
//
// Build:
//   clang -framework Foundation -framework Metal -fobjc-arc \
//     -o mtl_xpc_probe mtl_xpc_probe.m
//
// Usage:
//   ./mtl_xpc_probe

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <xpc/xpc.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// ---- Test 1: Normal Metal shader compilation to capture baseline behavior ----
static void testNormalCompilation(void) {
    NSLog(@"=== TEST 1: Normal Metal Shader Compilation ===");

    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (!device) {
        NSLog(@"[ERROR] No Metal device");
        return;
    }
    NSLog(@"[METAL] Device: %@", device.name);

    NSString *shader = @""
        "#include <metal_stdlib>\n"
        "using namespace metal;\n"
        "kernel void noop(uint tid [[thread_position_in_grid]]) {}\n";

    NSError *error = nil;
    MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
    NSDate *start = [NSDate date];
    id<MTLLibrary> lib = [device newLibraryWithSource:shader options:opts error:&error];
    NSTimeInterval elapsed = [[NSDate date] timeIntervalSinceDate:start];

    if (lib) {
        NSLog(@"[OK] Compiled in %.3fs, functions: %@", elapsed, lib.functionNames);
    } else {
        NSLog(@"[FAIL] Compile error: %@", error.localizedDescription);
    }
}

// ---- Utility: describe an xpc_object for logging ----
static NSString *describeXPCObject(xpc_object_t obj) {
    if (!obj) return @"(null)";
    char *desc = xpc_copy_description(obj);
    NSString *s = [NSString stringWithUTF8String:desc];
    free(desc);
    return s;
}

// ---- Test 2: Direct XPC connection to MTLCompilerService ----
static void testDirectXPCConnection(void) {
    NSLog(@"=== TEST 2: Direct XPC Connection to com.apple.MTLCompilerService ===");

    xpc_connection_t conn = xpc_connection_create("com.apple.MTLCompilerService", NULL);
    if (!conn) {
        NSLog(@"[FAIL] Could not create XPC connection");
        return;
    }

    __block BOOL gotError = NO;
    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        xpc_type_t type = xpc_get_type(event);
        if (type == XPC_TYPE_ERROR) {
            if (event == XPC_ERROR_CONNECTION_INVALID) {
                NSLog(@"[XPC-EVENT] Connection invalid");
            } else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
                NSLog(@"[XPC-EVENT] Connection interrupted");
            } else if (event == XPC_ERROR_TERMINATION_IMMINENT) {
                NSLog(@"[XPC-EVENT] Termination imminent");
            } else {
                NSLog(@"[XPC-EVENT] Unknown error: %@", describeXPCObject(event));
            }
            gotError = YES;
        } else {
            NSLog(@"[XPC-EVENT] Unexpected event: %@", describeXPCObject(event));
        }
    });

    xpc_connection_resume(conn);
    NSLog(@"[XPC] Connection resumed");

    // ---- Sub-test 2a: requestType 9 (handshake/version check) ----
    NSLog(@"--- 2a: requestType 9 (handshake) ---");
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "requestType", 9);
        xpc_dictionary_set_uint64(msg, "connectionId", 1);

        NSLog(@"[SEND] %@", describeXPCObject(msg));

        xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
        if (reply) {
            xpc_type_t rtype = xpc_get_type(reply);
            if (rtype == XPC_TYPE_DICTIONARY) {
                NSLog(@"[RECV] Dictionary reply: %@", describeXPCObject(reply));
                // Check for ProbGuardMalloc key (from RE)
                bool pgm = xpc_dictionary_get_bool(reply, "ProbGuardMalloc");
                NSLog(@"[RECV] ProbGuardMalloc: %s", pgm ? "YES" : "NO");
            } else if (rtype == XPC_TYPE_ERROR) {
                NSLog(@"[RECV] Error: %@", describeXPCObject(reply));
            } else {
                NSLog(@"[RECV] Unexpected type: %@", describeXPCObject(reply));
            }
        }
    }

    // ---- Sub-test 2b: requestType 0 with empty data (basic compile request) ----
    NSLog(@"--- 2b: requestType 0 with empty data ---");
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "requestType", 0);
        xpc_dictionary_set_uint64(msg, "connectionId", 1);
        // llvmVersion 0x7d18 = 32024 (current version from RE)
        xpc_dictionary_set_uint64(msg, "llvmVersion", 0x7d18);
        // Empty data
        uint8_t empty[1] = {0};
        xpc_dictionary_set_data(msg, "data", empty, 1);
        // Empty sandbox tokens array
        xpc_object_t tokens = xpc_array_create(NULL, 0);
        xpc_dictionary_set_value(msg, "sandboxTokens", tokens);

        NSLog(@"[SEND] %@", describeXPCObject(msg));

        xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
        if (reply) {
            xpc_type_t rtype = xpc_get_type(reply);
            if (rtype == XPC_TYPE_DICTIONARY) {
                NSLog(@"[RECV] Dictionary reply: %@", describeXPCObject(reply));
            } else if (rtype == XPC_TYPE_ERROR) {
                NSLog(@"[RECV] Error: %@", describeXPCObject(reply));
            } else {
                NSLog(@"[RECV] Type: %@", describeXPCObject(reply));
            }
        }
    }

    // ---- Sub-test 2c: requestType 0 with bogus llvmVersion ----
    NSLog(@"--- 2c: requestType 0 with bogus llvmVersion 0x1234 ---");
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "requestType", 0);
        xpc_dictionary_set_uint64(msg, "connectionId", 2);
        xpc_dictionary_set_uint64(msg, "llvmVersion", 0x1234);
        uint8_t empty[1] = {0};
        xpc_dictionary_set_data(msg, "data", empty, 1);
        xpc_object_t tokens = xpc_array_create(NULL, 0);
        xpc_dictionary_set_value(msg, "sandboxTokens", tokens);

        NSLog(@"[SEND] %@", describeXPCObject(msg));

        xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
        if (reply) {
            NSLog(@"[RECV] %@", describeXPCObject(reply));
        }
    }

    // ---- Sub-test 2d: requestType 0x10 (machOFD path) with no FD ----
    NSLog(@"--- 2d: requestType 0x10 (machOFD path) without FD ---");
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "requestType", 0x10);
        xpc_dictionary_set_uint64(msg, "connectionId", 3);
        xpc_dictionary_set_uint64(msg, "llvmVersion", 0x7d18);
        uint8_t empty[1] = {0};
        xpc_dictionary_set_data(msg, "data", empty, 1);
        xpc_object_t tokens = xpc_array_create(NULL, 0);
        xpc_dictionary_set_value(msg, "sandboxTokens", tokens);
        // Intentionally NOT setting machOFD — observe behavior

        NSLog(@"[SEND] %@", describeXPCObject(msg));

        xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
        if (reply) {
            NSLog(@"[RECV] %@", describeXPCObject(reply));
        }
    }

    // ---- Sub-test 2e: Enumerate reply keys ----
    NSLog(@"--- 2e: Send minimal valid and enumerate all reply keys ---");
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "requestType", 0);
        xpc_dictionary_set_uint64(msg, "connectionId", 4);
        xpc_dictionary_set_uint64(msg, "llvmVersion", 0x7d18);
        uint8_t empty[1] = {0};
        xpc_dictionary_set_data(msg, "data", empty, 1);
        xpc_object_t tokens = xpc_array_create(NULL, 0);
        xpc_dictionary_set_value(msg, "sandboxTokens", tokens);

        xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
        if (reply && xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
            NSLog(@"[ENUM] Reply keys:");
            xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
                NSLog(@"[ENUM]   key=%s type=%s value=%@",
                      key,
                      xpc_type_get_name(xpc_get_type(value)),
                      describeXPCObject(value));
                return true;
            });
        }
    }

    NSLog(@"[XPC] Waiting 2s for async events...");
    sleep(2);

    xpc_connection_cancel(conn);
    NSLog(@"[XPC] Connection cancelled");
}

// ---- Test 3: lsof snapshot during compilation ----
static void testLsofDuringCompile(void) {
    NSLog(@"=== TEST 3: File descriptor snapshot during compilation ===");

    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (!device) {
        NSLog(@"[ERROR] No Metal device");
        return;
    }

    // Compile something to ensure MTLCompilerService is active
    NSString *shader = @""
        "#include <metal_stdlib>\n"
        "using namespace metal;\n"
        "kernel void big_shader(\n"
        "    device float4 *in [[buffer(0)]],\n"
        "    device float4 *out [[buffer(1)]],\n"
        "    uint tid [[thread_position_in_grid]])\n"
        "{\n"
        "    float4 v = in[tid];\n"
        "    for (int i = 0; i < 100; i++) { v = v * v + v; }\n"
        "    out[tid] = v;\n"
        "}\n";

    // Snapshot MTLCompilerService PIDs before
    NSLog(@"[FD] Capturing lsof for MTLCompilerService...");
    system("lsof -c MTLCompil 2>/dev/null | head -40");

    // Trigger compilation
    NSError *error = nil;
    MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
    id<MTLLibrary> lib = [device newLibraryWithSource:shader options:opts error:&error];
    if (lib) {
        NSLog(@"[OK] Compiled, capturing post-compile lsof...");
        system("lsof -c MTLCompil 2>/dev/null | grep -E 'txt|mem|REG|PIPE|unix' | head -40");
    }
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSLog(@"=== MTLCompilerService XPC Protocol Probe ===");
        NSLog(@"PID: %d, UID: %d", getpid(), getuid());

        // Check MTLCompiler framework versions on disk
        NSLog(@"--- Framework version check ---");
        NSFileManager *fm = [NSFileManager defaultManager];
        NSArray *versions = @[
            @"/System/Library/PrivateFrameworks/MTLCompiler.framework/Versions/32023/MTLCompiler",
            @"/System/Library/PrivateFrameworks/MTLCompiler.framework/Versions/32024/MTLCompiler"
        ];
        for (NSString *path in versions) {
            BOOL exists = [fm fileExistsAtPath:path];
            NSLog(@"[FW] %@: %@", path, exists ? @"EXISTS" : @"NOT FOUND");
        }

        testNormalCompilation();
        testDirectXPCConnection();
        testLsofDuringCompile();

        NSLog(@"=== All tests complete ===");
    }
    return 0;
}
