/*
 * avb_xpc_probe.m — Test avbdeviced XPC services from unprivileged
 *
 * avbdeviced: root, NO sandbox, NO hardened runtime (flags=0x0), 5 XPC services
 * This is a benign connectivity test — just sends empty/status messages.
 *
 * Build: clang -framework Foundation -o avb_xpc_probe avb_xpc_probe.m
 * Run:   ./avb_xpc_probe
 *
 * Note: avbdeviced must be activated first. Try:
 *   sudo mkdir -p "/Library/Application Support/Apple"
 *   sudo touch "/Library/Application Support/Apple/com.apple.avbdeviced.devices"
 *   sudo launchctl kickstart system/com.apple.avbdeviced
 */

#import <Foundation/Foundation.h>

static int g_replyCount = 0;
static int g_totalTests = 0;

static void probeService(const char *name) {
    printf("\n[*] === %s ===\n", name);

    xpc_connection_t conn = xpc_connection_create_mach_service(name, NULL, 0);
    if (!conn) {
        printf("[-] Failed to create connection\n");
        return;
    }

    __block BOOL invalidated = NO;

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        if (event == XPC_ERROR_CONNECTION_INVALID) {
            printf("[-] %s: CONNECTION_INVALID (rejected)\n", name);
            invalidated = YES;
        } else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
            printf("[!] %s: INTERRUPTED (daemon crashed?)\n", name);
        } else {
            printf("[+] %s: Event: %s\n", name, xpc_copy_description(event));
        }
    });

    xpc_connection_resume(conn);

    // Test: empty message
    g_totalTests++;
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_main_queue(),
        ^(xpc_object_t reply) {
            g_replyCount++;
            if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
                if (reply == XPC_ERROR_CONNECTION_INVALID) {
                    printf("[-] %s empty: CONNECTION_INVALID\n", name);
                } else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                    printf("[!] %s empty: INTERRUPTED\n", name);
                } else {
                    printf("[-] %s empty: error\n", name);
                }
            } else {
                printf("[+] %s empty REPLY: %s\n", name, xpc_copy_description(reply));
            }
        });

    // Test: message with "command" key
    g_totalTests++;
    xpc_object_t msg2 = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(msg2, "command", "status");
    xpc_connection_send_message_with_reply(conn, msg2, dispatch_get_main_queue(),
        ^(xpc_object_t reply) {
            g_replyCount++;
            if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
                printf("[-] %s status: error\n", name);
            } else {
                printf("[+] %s status REPLY: %s\n", name, xpc_copy_description(reply));
            }
        });

    // Test: message with "action" key (NSXPC style)
    g_totalTests++;
    xpc_object_t msg3 = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(msg3, "action", "list");
    xpc_connection_send_message_with_reply(conn, msg3, dispatch_get_main_queue(),
        ^(xpc_object_t reply) {
            g_replyCount++;
            if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
                printf("[-] %s list: error\n", name);
            } else {
                printf("[+] %s list REPLY: %s\n", name, xpc_copy_description(reply));
            }
        });
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("=== avbdeviced XPC Probe ===\n");
        printf("UID: %d  PID: %d\n", getuid(), getpid());
        printf("Testing 5 Mach services from unprivileged context\n");

        const char *services[] = {
            "com.apple.avb.audio.driver",
            "com.apple.avb.audio.driver2",
            "com.apple.avb.audio.configuration",
            "com.apple.avb.acquiremode",
            "com.apple.avb.daemonconfig",
        };

        for (int i = 0; i < 5; i++) {
            probeService(services[i]);
        }

        // Wait for replies
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 8 * NSEC_PER_SEC),
            dispatch_get_main_queue(), ^{
                printf("\n[*] Timeout — %d/%d replies received\n", g_replyCount, g_totalTests);

                // Check for crash reports
                printf("[*] Checking for avbdeviced crashes...\n");
                system("ls -lt ~/Library/Logs/DiagnosticReports/avb* "
                       "/Library/Logs/DiagnosticReports/avb* 2>/dev/null | head -3");
                exit(0);
            });

        dispatch_main();
    }
    return 0;
}
