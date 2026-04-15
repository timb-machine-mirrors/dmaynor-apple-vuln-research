// userauthd_probe.m - Probe com.apple.LocalAuthentication.userauthd XPC service
// Tests connectivity, message handling, and error responses from unprivileged context
//
// Build: clang -framework Foundation -o userauthd_probe userauthd_probe.m
// Run:   ./userauthd_probe

#import <Foundation/Foundation.h>

// Callback to handle XPC connection events
static void connectionHandler(xpc_connection_t conn) {
    printf("[*] Connection event handler called\n");
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== userauthd XPC Probe ===\n");
        printf("Target: com.apple.LocalAuthentication.userauthd\n\n");

        // --- Test 1: NSXPCConnection approach ---
        printf("[1] Attempting NSXPCConnection to com.apple.LocalAuthentication.userauthd...\n");

        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:@"com.apple.LocalAuthentication.userauthd"
            options:0];

        // Set a generic interface - we don't know the protocol yet
        // Try with NSObjectProtocol first just to see if connection establishes
        conn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];

        __block BOOL gotError = NO;
        __block BOOL gotInvalidation = NO;
        __block NSString *errorDesc = nil;

        conn.interruptionHandler = ^{
            printf("[!] Connection interrupted\n");
            gotError = YES;
        };

        conn.invalidationHandler = ^{
            printf("[!] Connection invalidated\n");
            gotInvalidation = YES;
        };

        [conn resume];
        printf("[+] Connection resumed (service will launch on-demand)\n");

        // Try calling a basic method via proxy
        printf("[2] Attempting proxy call (description)...\n");

        id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
            errorDesc = [error description];
            printf("[!] Proxy error: %s\n", [errorDesc UTF8String]);
            gotError = YES;
        }];

        // Give it a moment for the connection + response
        dispatch_semaphore_t sem = dispatch_semaphore_create(0);

        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC),
                       dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
            printf("[*] Timeout reached\n");
            dispatch_semaphore_signal(sem);
        });

        // Try to invoke something on the proxy to trigger actual XPC message
        @try {
            NSString *desc = [proxy description];
            printf("[+] Proxy responded: %s\n", desc ? [desc UTF8String] : "(nil)");
        } @catch (NSException *e) {
            printf("[!] Exception calling proxy: %s - %s\n",
                   [[e name] UTF8String], [[e reason] UTF8String]);
        }

        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

        [conn invalidate];

        // --- Test 2: Try raw XPC connection ---
        printf("\n[3] Attempting raw xpc_connection to com.apple.LocalAuthentication.userauthd...\n");

        xpc_connection_t xconn = xpc_connection_create_mach_service(
            "com.apple.LocalAuthentication.userauthd",
            NULL,
            0  // not privileged
        );

        if (!xconn) {
            printf("[!] xpc_connection_create_mach_service returned NULL\n");
        } else {
            printf("[+] Raw XPC connection created\n");

            xpc_connection_set_event_handler(xconn, ^(xpc_object_t event) {
                if (event == XPC_ERROR_CONNECTION_INVALID) {
                    printf("[!] XPC: Connection invalid\n");
                } else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
                    printf("[!] XPC: Connection interrupted\n");
                } else {
                    const char *desc = xpc_copy_description(event);
                    printf("[*] XPC event: %s\n", desc);
                    free((void*)desc);
                }
            });

            xpc_connection_resume(xconn);
            printf("[+] Raw XPC connection resumed\n");

            // Send a simple dictionary message
            printf("[4] Sending probe message...\n");
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "operation", "ping");
            xpc_dictionary_set_uint64(msg, "version", 1);

            xpc_object_t reply = xpc_connection_send_message_with_reply_sync(xconn, msg);
            if (reply) {
                xpc_type_t type = xpc_get_type(reply);
                if (type == XPC_TYPE_DICTIONARY) {
                    const char *desc = xpc_copy_description(reply);
                    printf("[+] Got dictionary reply: %s\n", desc);
                    free((void*)desc);
                } else if (type == XPC_TYPE_ERROR) {
                    if (reply == XPC_ERROR_CONNECTION_INVALID) {
                        printf("[!] Reply: Connection invalid (access denied or service crashed)\n");
                    } else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                        printf("[!] Reply: Connection interrupted\n");
                    } else {
                        const char *desc = xpc_copy_description(reply);
                        printf("[!] Reply error: %s\n", desc);
                        free((void*)desc);
                    }
                } else {
                    const char *desc = xpc_copy_description(reply);
                    printf("[*] Reply (type=%s): %s\n", xpc_type_get_name(type), desc);
                    free((void*)desc);
                }
            } else {
                printf("[!] No reply received\n");
            }

            // Test 3: Send message mimicking LAContext evaluate
            printf("\n[5] Sending evaluate-style message...\n");
            xpc_object_t eval_msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(eval_msg, "function", "evaluatePolicy");
            xpc_dictionary_set_uint64(eval_msg, "policy", 1); // LAPolicyDeviceOwnerAuthenticationWithBiometrics
            xpc_dictionary_set_string(eval_msg, "reason", "probe test");

            xpc_object_t eval_reply = xpc_connection_send_message_with_reply_sync(xconn, eval_msg);
            if (eval_reply) {
                xpc_type_t type = xpc_get_type(eval_reply);
                if (type == XPC_TYPE_ERROR) {
                    if (eval_reply == XPC_ERROR_CONNECTION_INVALID) {
                        printf("[!] Evaluate reply: Connection invalid\n");
                    } else {
                        const char *desc = xpc_copy_description(eval_reply);
                        printf("[!] Evaluate reply error: %s\n", desc);
                        free((void*)desc);
                    }
                } else {
                    const char *desc = xpc_copy_description(eval_reply);
                    printf("[+] Evaluate reply: %s\n", desc);
                    free((void*)desc);
                }
            }

            xpc_connection_cancel(xconn);
        }

        // --- Test 3: Also probe CoreAuthentication.daemon (the older service) for comparison ---
        printf("\n[6] Probing com.apple.CoreAuthentication.daemon for comparison...\n");
        xpc_connection_t ca_conn = xpc_connection_create_mach_service(
            "com.apple.CoreAuthentication.daemon",
            NULL, 0);

        if (ca_conn) {
            xpc_connection_set_event_handler(ca_conn, ^(xpc_object_t event) {
                if (event == XPC_ERROR_CONNECTION_INVALID) {
                    printf("[!] CoreAuth daemon: Connection invalid\n");
                } else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
                    printf("[!] CoreAuth daemon: Connection interrupted\n");
                }
            });
            xpc_connection_resume(ca_conn);

            xpc_object_t ca_msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(ca_msg, "operation", "ping");

            xpc_object_t ca_reply = xpc_connection_send_message_with_reply_sync(ca_conn, ca_msg);
            if (ca_reply) {
                xpc_type_t type = xpc_get_type(ca_reply);
                if (type == XPC_TYPE_ERROR) {
                    printf("[*] CoreAuth daemon: error response (expected - likely needs entitlement)\n");
                } else {
                    const char *desc = xpc_copy_description(ca_reply);
                    printf("[+] CoreAuth daemon reply: %s\n", desc);
                    free((void*)desc);
                }
            }
            xpc_connection_cancel(ca_conn);
        }

        printf("\n=== Probe Complete ===\n");

        // Summary
        printf("\n--- Summary ---\n");
        printf("userauthd entitlements:\n");
        printf("  - com.apple.keystore.device (keychain access)\n");
        printf("  - com.apple.keystore.device.verify\n");
        printf("  - com.apple.private.applecredentialmanager.allow\n");
        printf("  - com.apple.private.applecredentialmanager.oti.config.allow\n");
        printf("  - com.apple.private.applekeystored\n");
        printf("  - IOKit: AppleCredentialManagerUserClient, AppleKeyStoreUserClient\n");
        printf("Service type: on-demand LaunchDaemon (EnablePressuredExit, EnableTransactions)\n");
        printf("Sandbox: NO DEDICATED SANDBOX PROFILE FOUND\n");
        printf("Binary: Swift 5+, universal (x86_64 + arm64e)\n");
        printf("Links: LocalAuthenticationCore (private framework)\n");
    }
    return 0;
}
