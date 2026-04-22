// display_storage_probe.m
// Connection-only probe for display_storage_service XPC Mach service
// Does NOT send any commands (erase/write/read) - connection test only
// Part of IOMFB BICS persistence path research

#import <Foundation/Foundation.h>
#include <stdio.h>
#include <xpc/xpc.h>

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("[*] display_storage_service XPC probe\n");
        printf("[*] Testing connection reachability from uid=%d\n", getuid());

        // Method 1: NSXPCConnection (high-level)
        printf("\n[+] Method 1: NSXPCConnection to display_storage_service\n");
        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:@"display_storage_service"
            options:0];

        if (!conn) {
            printf("[-] NSXPCConnection object is nil\n");
        } else {
            printf("[+] NSXPCConnection object created\n");

            __block BOOL invalidated = NO;
            __block BOOL interrupted = NO;

            conn.invalidationHandler = ^{
                printf("[!] NSXPCConnection INVALIDATED (service rejected or not found)\n");
                invalidated = YES;
            };
            conn.interruptionHandler = ^{
                printf("[!] NSXPCConnection INTERRUPTED\n");
                interrupted = YES;
            };

            [conn resume];
            printf("[*] NSXPCConnection resumed, waiting 3s...\n");
            [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:3]];

            if (!invalidated && !interrupted) {
                printf("[+] NSXPCConnection survived 3s without invalidation\n");
            }

            [conn invalidate];
        }

        // Method 2: Low-level xpc_connection (C API)
        printf("\n[+] Method 2: xpc_connection_create_mach_service\n");
        xpc_connection_t xconn = xpc_connection_create_mach_service(
            "display_storage_service", NULL, 0);

        if (!xconn) {
            printf("[-] xpc_connection_create_mach_service returned NULL\n");
        } else {
            printf("[+] xpc_connection object created\n");

            xpc_connection_set_event_handler(xconn, ^(xpc_object_t event) {
                xpc_type_t type = xpc_get_type(event);
                if (type == XPC_TYPE_ERROR) {
                    if (event == XPC_ERROR_CONNECTION_INVALID) {
                        printf("[!] XPC: Connection invalid (service not found/rejected)\n");
                    } else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
                        printf("[!] XPC: Connection interrupted\n");
                    } else if (event == XPC_ERROR_TERMINATION_IMMINENT) {
                        printf("[!] XPC: Termination imminent\n");
                    } else {
                        const char *desc = xpc_copy_description(event);
                        printf("[!] XPC error: %s\n", desc);
                    }
                } else {
                    const char *desc = xpc_copy_description(event);
                    printf("[+] XPC event received: %s\n", desc);
                }
            });

            xpc_connection_resume(xconn);
            printf("[*] xpc_connection resumed, waiting 3s...\n");

            // Run the runloop to receive events
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 3.0, false);

            xpc_connection_cancel(xconn);
        }

        printf("\n[*] Probe complete\n");
        return 0;
    }
}
