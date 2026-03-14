// daemon_deep_probe.m — Deep XPC probe of top unsandboxed root daemons
// Authorized security research on MacBook Neo (A18 Pro)
// Phase 15.4: Tests message formats, path traversal, symlink following, info leaks
// Does NOT send harmful payloads — only probes message handling and response behavior
//
// Usage: clang -framework Foundation -framework DiskArbitration -framework SystemConfiguration \
//        -framework IOKit -o daemon_deep_probe daemon_deep_probe.m && ./daemon_deep_probe

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <stdio.h>
#include <sys/time.h>
#include <mach/mach.h>
#include <SystemConfiguration/SystemConfiguration.h>
#include <IOKit/ps/IOPowerSources.h>
#include <IOKit/ps/IOPSKeys.h>

static double now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

// Send XPC message and return reply (or NULL on timeout)
static xpc_object_t send_xpc(const char *service, xpc_object_t msg, int timeout_sec) {
    xpc_connection_t conn = xpc_connection_create_mach_service(service, NULL, 0);
    if (!conn) return NULL;
    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
    xpc_connection_resume(conn);

    __block xpc_object_t reply = NULL;
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t response) {
            if (response && xpc_get_type(response) != XPC_TYPE_ERROR) {
                reply = response;
                xpc_retain(response);
            }
            dispatch_semaphore_signal(sem);
        });

    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, timeout_sec * NSEC_PER_SEC));
    xpc_connection_cancel(conn);
    return reply;
}

static void print_reply(const char *label, xpc_object_t reply) {
    if (reply) {
        char *desc = xpc_copy_description(reply);
        printf("  [REPLY] %s: %s\n", label, desc);
        free(desc);
        xpc_release(reply);
    } else {
        printf("  [REPLY] %s: (null/timeout/error)\n", label);
    }
}

// Test a single XPC message with timing
static void test_msg(const char *service, const char *label, xpc_object_t msg) {
    double t0 = now_ms();
    xpc_object_t reply = send_xpc(service, msg, 3);
    double dt = now_ms() - t0;
    printf("  [%.1fms] ", dt);
    print_reply(label, reply);
}

#pragma mark — configd (SystemConfiguration) probing

static void probe_configd(void) {
    printf("\n========================================\n");
    printf("=== configd (SystemConfiguration) ===\n");
    printf("========================================\n");

    // SCDynamicStore — the main configd IPC mechanism
    SCDynamicStoreRef store = SCDynamicStoreCreate(NULL,
        CFSTR("security_probe"), NULL, NULL);

    if (store) {
        printf("[+] SCDynamicStore opened successfully\n");

        // Enumerate all keys
        CFArrayRef keys = SCDynamicStoreCopyKeyList(store, CFSTR(".*"));
        if (keys) {
            printf("[+] Key enumeration: %ld keys total\n", CFArrayGetCount(keys));

            // Look for sensitive keys
            const char *interesting_patterns[] = {
                "Setup:/Network/Service/.*/PPP",
                "State:/Network/Interface/.*/AirPort",
                "Setup:/Network/Global/IPv4",
                "State:/Network/Global/DNS",
                "State:/Network/Global/IPv4",
                "Setup:/Network/Service/.*/Proxies",
                "State:/Network/Interface/en0/IPv4",
                "State:/Network/Interface/en0/IPv6",
                NULL
            };

            for (int i = 0; interesting_patterns[i]; i++) {
                CFStringRef pattern = CFStringCreateWithCString(NULL,
                    interesting_patterns[i], kCFStringEncodingUTF8);
                CFArrayRef matched = SCDynamicStoreCopyKeyList(store, pattern);
                if (matched && CFArrayGetCount(matched) > 0) {
                    printf("  [KEYS] %s: %ld matches\n", interesting_patterns[i],
                           CFArrayGetCount(matched));

                    // Try to read the first match
                    CFStringRef firstKey = CFArrayGetValueAtIndex(matched, 0);
                    CFPropertyListRef value = SCDynamicStoreCopyValue(store, firstKey);
                    if (value) {
                        char keyBuf[256];
                        CFStringGetCString(firstKey, keyBuf, sizeof(keyBuf), kCFStringEncodingUTF8);
                        printf("    [VALUE] %s = ", keyBuf);
                        CFShow(value);
                        CFRelease(value);
                    }
                }
                if (matched) CFRelease(matched);
                CFRelease(pattern);
            }

            // Count categories
            CFStringRef patterns[] = {
                CFSTR("Setup:/.*"), CFSTR("State:/.*"),
                CFSTR(".*Network.*"), CFSTR(".*VPN.*"),
                CFSTR(".*PPP.*"), CFSTR(".*Proxy.*"),
            };
            const char *names[] = {"Setup:", "State:", "Network", "VPN", "PPP", "Proxy"};
            for (int i = 0; i < 6; i++) {
                CFArrayRef m = SCDynamicStoreCopyKeyList(store, patterns[i]);
                if (m) {
                    printf("  [CATEGORY] %s: %ld keys\n", names[i], CFArrayGetCount(m));
                    CFRelease(m);
                }
            }

            CFRelease(keys);
        }

        // Try to write a key (should fail unprivileged but let's see)
        BOOL wrote = SCDynamicStoreSetValue(store,
            CFSTR("State:/Network/Test/SecurityProbe"),
            (__bridge CFPropertyListRef)@{@"test": @"probe"});
        printf("  [WRITE TEST] SCDynamicStoreSetValue: %s\n", wrote ? "SUCCESS" : "FAILED (expected)");

        // Try notification key registration
        CFStringRef notifKeys[] = {
            CFSTR("State:/Network/Global/IPv4"),
            CFSTR("State:/Network/Interface/en0/Link"),
        };
        CFArrayRef notifArray = CFArrayCreate(NULL, (const void **)notifKeys, 2, &kCFTypeArrayCallBacks);
        BOOL notifOk = SCDynamicStoreSetNotificationKeys(store, notifArray, NULL);
        printf("  [NOTIF] SetNotificationKeys: %s\n", notifOk ? "SUCCESS (can monitor)" : "FAILED");
        CFRelease(notifArray);

        CFRelease(store);
    } else {
        printf("[-] SCDynamicStore open FAILED\n");
    }

    // Also probe raw XPC with common configd command keys
    const char *svc = "com.apple.SystemConfiguration.configd";
    printf("\n  --- Raw XPC probe ---\n");

    // Try various message formats
    const char *cmds[] = {"list", "get", "set", "notifyadd", "snapshot", "help", NULL};
    for (int i = 0; cmds[i]; i++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(msg, "command", cmds[i]);
        test_msg(svc, cmds[i], msg);
        xpc_release(msg);
    }

    // Try with "request" key
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_int64(msg, "request", 1);
        test_msg(svc, "request=1", msg);
        xpc_release(msg);
    }
}

#pragma mark — powerd probing

static void probe_powerd(void) {
    printf("\n========================================\n");
    printf("=== powerd (PowerManagement) ===\n");
    printf("========================================\n");

    const char *svcs[] = {
        "com.apple.PowerManagement.control",
        "com.apple.iokit.powerdxpc",
        "com.apple.powerd.lowpowermode",
        NULL
    };

    // Test known command patterns from IOPMLib headers
    const char *commands[] = {
        "queryPowerSources",
        "getSystemPowerLog",
        "getCapabilities",
        "getAssertions",
        "getAssertionsByProcess",
        "getScheduledEvents",
        "getActivePMPreferences",
        "getUPSShutdownLevel",
        "getThermalState",
        "getBatteryWarningLevel",
        "getLowPowerMode",
        "getExternalPowerAdapterDetails",
        NULL
    };

    for (int si = 0; svcs[si]; si++) {
        printf("\n  --- %s ---\n", svcs[si]);
        for (int ci = 0; commands[ci]; ci++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", commands[ci]);
            test_msg(svcs[si], commands[ci], msg);
            xpc_release(msg);
        }

        // Also try integer command IDs
        for (int cmd = 0; cmd < 20; cmd++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_int64(msg, "command", cmd);
            char label[32];
            snprintf(label, sizeof(label), "cmd_int_%d", cmd);
            test_msg(svcs[si], label, msg);
            xpc_release(msg);
        }
    }

    // IOPMLib direct API — should work unprivileged
    printf("\n  --- IOPMLib API calls ---\n");

    // Power source info
    CFTypeRef psInfo = IOPSCopyPowerSourcesInfo();
    if (psInfo) {
        CFArrayRef psList = IOPSCopyPowerSourcesList(psInfo);
        if (psList) {
            printf("  [IOPSCopyPowerSourcesList] %ld sources\n", CFArrayGetCount(psList));
            for (CFIndex i = 0; i < CFArrayGetCount(psList); i++) {
                CFDictionaryRef desc = IOPSGetPowerSourceDescription(psInfo,
                    CFArrayGetValueAtIndex(psList, i));
                if (desc) {
                    printf("    Source %ld: ", i);
                    CFShow(desc);
                }
            }
            CFRelease(psList);
        }
        CFRelease(psInfo);
    }
}

#pragma mark — storagekitd probing

static void probe_storagekitd(void) {
    printf("\n========================================\n");
    printf("=== storagekitd ===\n");
    printf("========================================\n");

    const char *svcs[] = {
        "com.apple.storagekitd",
        "com.apple.storagekitd.dm",
        NULL
    };

    // Discover valid message format
    const char *cmds[] = {
        "list", "status", "info", "getDisks", "listDisks",
        "getVolumes", "getContainers", "getPartitions",
        "diskInfo", "erase", "mount", "unmount", "repair",
        NULL
    };

    for (int si = 0; svcs[si]; si++) {
        printf("\n  --- %s ---\n", svcs[si]);

        // Try string commands
        for (int ci = 0; cmds[ci]; ci++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", cmds[ci]);
            test_msg(svcs[si], cmds[ci], msg);
            xpc_release(msg);
        }

        // Try "operation" key
        for (int op = 0; op < 15; op++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_int64(msg, "operation", op);
            char label[32];
            snprintf(label, sizeof(label), "op_%d", op);
            test_msg(svcs[si], label, msg);
            xpc_release(msg);
        }

        // Try with path parameter (path traversal test)
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "info");
            xpc_dictionary_set_string(msg, "path", "/etc/passwd");
            test_msg(svcs[si], "info+path=/etc/passwd", msg);
            xpc_release(msg);
        }
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "info");
            xpc_dictionary_set_string(msg, "path", "../../../etc/passwd");
            test_msg(svcs[si], "info+path=traversal", msg);
            xpc_release(msg);
        }
    }
}

#pragma mark — coreauthd probing

static void probe_coreauthd(void) {
    printf("\n========================================\n");
    printf("=== coreauthd (CoreAuthentication) ===\n");
    printf("========================================\n");

    // coreauthd has many XPC endpoints
    const char *svcs[] = {
        "com.apple.CoreAuthentication.daemon",
        "com.apple.CoreAuthentication.daemon.libxpc",
        "com.apple.LocalAuthentication.AuthenticationHintsProvider",
        "com.apple.LocalAuthentication.apd",
        "com.apple.LocalAuthentication.apctk",
        "com.apple.LocalAuthentication.aptouchid",
        "com.apple.LocalAuthentication.appassword",
        "com.apple.LocalAuthentication.RemoteUIHost",
        "com.apple.LocalAuthentication.EndpointProvider",
        NULL
    };

    for (int si = 0; svcs[si]; si++) {
        printf("\n  --- %s ---\n", svcs[si]);

        // Test basic connectivity with different message formats
        xpc_object_t msg1 = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(msg1, "command", "status");
        test_msg(svcs[si], "cmd:status", msg1);
        xpc_release(msg1);

        xpc_object_t msg2 = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(msg2, "operation", "getPolicy");
        test_msg(svcs[si], "op:getPolicy", msg2);
        xpc_release(msg2);

        xpc_object_t msg3 = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_int64(msg3, "type", 1);
        test_msg(svcs[si], "type:1", msg3);
        xpc_release(msg3);

        // Test with entitlement claim in message (won't work but documents behavior)
        xpc_object_t msg4 = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(msg4, "mechanism", "builtin:authenticate,privileged");
        test_msg(svcs[si], "mechanism:authenticate", msg4);
        xpc_release(msg4);
    }

    // NSXPCConnection to coreauthd for protocol discovery
    printf("\n  --- NSXPCConnection protocol probing ---\n");
    @autoreleasepool {
        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:@"com.apple.CoreAuthentication.daemon" options:0];
        if (conn) {
            __block BOOL invalidated = NO;
            __block BOOL interrupted = NO;
            conn.invalidationHandler = ^{ invalidated = YES; };
            conn.interruptionHandler = ^{ interrupted = YES; };
            [conn resume];
            usleep(200000);
            printf("  [NSXPCConnection] coreauthd: invalidated=%d interrupted=%d\n",
                   invalidated, interrupted);
            [conn invalidate];
        }
    }
}

#pragma mark — syspolicyd probing

static void probe_syspolicyd(void) {
    printf("\n========================================\n");
    printf("=== syspolicyd (Gatekeeper/XProtect) ===\n");
    printf("========================================\n");

    const char *svcs[] = {
        "com.apple.security.syspolicy",
        "com.apple.security.syspolicy.exec",
        "com.apple.security.syspolicy.kext",
        "com.apple.security.AppleSystemPolicy.mig",
        NULL
    };

    const char *cmds[] = {
        "check", "assess", "status", "query", "enable",
        "getAssessment", "checkPolicy", "listRules",
        NULL
    };

    for (int si = 0; svcs[si]; si++) {
        printf("\n  --- %s ---\n", svcs[si]);
        for (int ci = 0; cmds[ci]; ci++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", cmds[ci]);
            test_msg(svcs[si], cmds[ci], msg);
            xpc_release(msg);
        }

        // MIG-style integer request
        for (int req = 0; req < 10; req++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_int64(msg, "request", req);
            char label[32];
            snprintf(label, sizeof(label), "req_%d", req);
            test_msg(svcs[si], label, msg);
            xpc_release(msg);
        }

        // Path-based assessment test
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "assess");
            xpc_dictionary_set_string(msg, "path", "/usr/bin/true");
            test_msg(svcs[si], "assess /usr/bin/true", msg);
            xpc_release(msg);
        }
    }
}

#pragma mark — sysmond probing

static void probe_sysmond(void) {
    printf("\n========================================\n");
    printf("=== sysmond (system-task-ports.read) ===\n");
    printf("========================================\n");

    const char *svc = "com.apple.sysmond";

    // Sysmond has task port reading capabilities — test what info we can get
    const char *cmds[] = {
        "status", "query", "getProcessInfo", "getSystemInfo",
        "subscribe", "getMetrics", "snapshot", "list",
        NULL
    };

    for (int ci = 0; cmds[ci]; ci++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(msg, "command", cmds[ci]);
        test_msg(svc, cmds[ci], msg);
        xpc_release(msg);
    }

    // Integer commands
    for (int cmd = 0; cmd < 20; cmd++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_int64(msg, "command", cmd);
        char label[32];
        snprintf(label, sizeof(label), "int_cmd_%d", cmd);
        test_msg(svc, label, msg);
        xpc_release(msg);
    }

    // Try with process info request format
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(msg, "type", "process");
        xpc_dictionary_set_int64(msg, "pid", 1);
        test_msg(svc, "type=process,pid=1", msg);
        xpc_release(msg);
    }
}

#pragma mark — deviceinterfaced probing

static void probe_deviceinterfaced(void) {
    printf("\n========================================\n");
    printf("=== deviceinterfaced (USB/DFU) ===\n");
    printf("========================================\n");

    const char *svcs[] = {
        "com.apple.deviceinterfaced.tadfu-transport-server",
        "com.apple.deviceinterfaced.device-interface-client",
        NULL
    };

    const char *cmds[] = {
        "list", "discover", "getDevices", "connect", "status",
        "startDFU", "getTransport", "enumerate",
        NULL
    };

    for (int si = 0; svcs[si]; si++) {
        printf("\n  --- %s ---\n", svcs[si]);
        for (int ci = 0; cmds[ci]; ci++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", cmds[ci]);
            test_msg(svcs[si], cmds[ci], msg);
            xpc_release(msg);
        }
    }
}

#pragma mark — WirelessRadioManager probing

static void probe_wireless_radio_manager(void) {
    printf("\n========================================\n");
    printf("=== WirelessRadioManagerd ===\n");
    printf("========================================\n");

    const char *svcs[] = {
        "com.apple.WirelessRadioManager",
        "com.apple.WirelessCoexManager",
        NULL
    };

    const char *cmds[] = {
        "getRadioState", "status", "getWiFiState", "getBluetoothState",
        "setAirplaneMode", "getAirplaneMode", "getRFExposure",
        "getCoexState", "listRadios", "query",
        NULL
    };

    for (int si = 0; svcs[si]; si++) {
        printf("\n  --- %s ---\n", svcs[si]);
        for (int ci = 0; cmds[ci]; ci++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", cmds[ci]);
            test_msg(svcs[si], cmds[ci], msg);
            xpc_release(msg);
        }

        // Integer commands
        for (int cmd = 0; cmd < 10; cmd++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_int64(msg, "command", cmd);
            char label[32];
            snprintf(label, sizeof(label), "int_cmd_%d", cmd);
            test_msg(svcs[si], label, msg);
            xpc_release(msg);
        }
    }
}

#pragma mark — diskarbitrationd probing

static void probe_diskarbitrationd(void) {
    printf("\n========================================\n");
    printf("=== diskarbitrationd ===\n");
    printf("========================================\n");

    // Use DiskArbitration framework API
    DASessionRef session = DASessionCreate(kCFAllocatorDefault);
    if (session) {
        printf("[+] DASession created\n");

        // Get the main disk
        DADiskRef disk = DADiskCreateFromBSDName(kCFAllocatorDefault, session, "disk0");
        if (disk) {
            CFDictionaryRef desc = DADiskCopyDescription(disk);
            if (desc) {
                printf("[+] disk0 description:\n");
                CFShow(desc);
                CFRelease(desc);
            }
            CFRelease(disk);
        }

        // Enumerate visible disks
        DADiskRef disk1 = DADiskCreateFromBSDName(kCFAllocatorDefault, session, "disk0s1");
        if (disk1) {
            CFDictionaryRef desc = DADiskCopyDescription(disk1);
            if (desc) {
                printf("[+] disk0s1 description:\n");
                CFShow(desc);
                CFRelease(desc);
            }
            CFRelease(disk1);
        }

        CFRelease(session);
    } else {
        printf("[-] DASession creation FAILED\n");
    }

    // Raw XPC probe
    const char *svc = "com.apple.DiskArbitration.diskarbitrationd";
    printf("\n  --- Raw XPC probe ---\n");

    const char *cmds[] = {
        "list", "status", "refresh", "mount", "unmount", "eject",
        "getDisks", "getDiskInfo",
        NULL
    };

    for (int ci = 0; cmds[ci]; ci++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(msg, "command", cmds[ci]);
        test_msg(svc, cmds[ci], msg);
        xpc_release(msg);
    }
}

#pragma mark — Additional high-value targets

static void probe_eligibilityd(void) {
    printf("\n========================================\n");
    printf("=== eligibilityd ===\n");
    printf("========================================\n");

    const char *svc = "com.apple.eligibilityd";

    // Eligibility determines feature availability
    const char *cmds[] = {
        "getEligibility", "checkFeature", "status", "listDomains",
        "getInputs", "getDomainAnswer", "forceDomainSetAnswer",
        "resetDomain", "getDomainState",
        NULL
    };

    for (int ci = 0; cmds[ci]; ci++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(msg, "command", cmds[ci]);
        test_msg(svc, cmds[ci], msg);
        xpc_release(msg);
    }

    // Try with domain parameter
    const char *domains[] = {
        "APPLE_INTELLIGENCE", "GENERATIVE_MODEL", "SIRI",
        "GREYMATTER", "STICKERS", "XCODE_LLM",
        NULL
    };

    for (int di = 0; domains[di]; di++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(msg, "command", "getDomainAnswer");
        xpc_dictionary_set_string(msg, "domain", domains[di]);
        char label[64];
        snprintf(label, sizeof(label), "getDomainAnswer:%s", domains[di]);
        test_msg(svc, label, msg);
        xpc_release(msg);
    }
}

static void probe_backupd(void) {
    printf("\n========================================\n");
    printf("=== backupd (Time Machine) ===\n");
    printf("========================================\n");

    const char *svc = "com.apple.backupd";

    const char *cmds[] = {
        "status", "getState", "getBackupInfo", "getDestination",
        "listSnapshots", "getExclusions", "getPreferences",
        NULL
    };

    for (int ci = 0; cmds[ci]; ci++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(msg, "command", cmds[ci]);
        test_msg(svc, cmds[ci], msg);
        xpc_release(msg);
    }
}

static void probe_installd(void) {
    printf("\n========================================\n");
    printf("=== installd / system_installd ===\n");
    printf("========================================\n");

    const char *svcs[] = {
        "com.apple.installd",
        "com.apple.system_installd.CacheDelete",
        NULL
    };

    const char *cmds[] = {
        "list", "install", "status", "getApps", "lookup",
        "installPath", "verify",
        NULL
    };

    for (int si = 0; svcs[si]; si++) {
        printf("\n  --- %s ---\n", svcs[si]);
        for (int ci = 0; cmds[ci]; ci++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", cmds[ci]);
            test_msg(svcs[si], cmds[ci], msg);
            xpc_release(msg);
        }

        // Path traversal test
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "install");
            xpc_dictionary_set_string(msg, "path", "/tmp/../../../etc/passwd");
            test_msg(svcs[si], "install+traversal", msg);
            xpc_release(msg);
        }
    }
}

#pragma mark — main

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== Unsandboxed Daemon Deep XPC Probe ===\n");
        printf("Phase 15.4 — PID: %d, UID: %d\n", getpid(), getuid());
        printf("Date: %s\n\n", [[[NSDate date] description] UTF8String]);

        // Probe each daemon
        probe_configd();
        probe_powerd();
        probe_storagekitd();
        probe_coreauthd();
        probe_syspolicyd();
        probe_sysmond();
        probe_deviceinterfaced();
        probe_wireless_radio_manager();
        probe_diskarbitrationd();
        probe_eligibilityd();
        probe_backupd();
        probe_installd();

        printf("\n=== Deep Probe Complete ===\n");
    }
    return 0;
}
