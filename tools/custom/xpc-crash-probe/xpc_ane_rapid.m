// Test rapid XPC connections to aned to check for crash amplification
#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <stdio.h>
#include <sys/time.h>

static uint64_t time_us(void) {
    struct timeval tv; gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

int main(void) {
    printf("=== Rapid XPC Connection Test to aned ===\n\n");
    
    // Send 100 rapid connections to aned
    int success = 0, interrupted = 0, invalid = 0, other = 0;
    uint64_t t0 = time_us();
    
    for (int i = 0; i < 100; i++) {
        @autoreleasepool {
            xpc_connection_t conn = xpc_connection_create_mach_service(
                "com.apple.appleneuralengine", NULL, 0);
            xpc_connection_set_event_handler(conn, ^(xpc_object_t e) {});
            xpc_connection_activate(conn);
            
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "crash_test");
            xpc_dictionary_set_int64(msg, "type", 999);
            
            xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
            if (reply) {
                if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) interrupted++;
                else if (reply == XPC_ERROR_CONNECTION_INVALID) invalid++;
                else if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) success++;
                else other++;
            }
            xpc_connection_cancel(conn);
        }
    }
    
    uint64_t elapsed = time_us() - t0;
    printf("100 connections in %llu ms\n", elapsed / 1000);
    printf("  success=%d interrupted=%d invalid=%d other=%d\n", success, interrupted, invalid, other);
    printf("  rate: %.0f conns/sec\n", 100.0 * 1000000 / elapsed);
    
    // Check if aned is still running
    printf("\n--- aned process status ---\n");
    system("ps aux | grep -i ane | grep -v grep");
    
    // Check launchd for crash counts
    printf("\n--- aned launchd status ---\n");
    system("launchctl print system/com.apple.appleneuralengine 2>&1 | grep -i -E 'crash|throttle|consecutive|state|runs|pid'");
    system("launchctl print system/com.apple.ANECompilerService 2>&1 | grep -i -E 'crash|throttle|consecutive|state|runs|pid'");
    
    return 0;
}
