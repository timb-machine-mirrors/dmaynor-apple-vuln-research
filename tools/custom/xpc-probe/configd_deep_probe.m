// configd_deep_probe.m — Deep SCDynamicStore enumeration from unprivileged
// Authorized security research on MacBook Neo (A18 Pro)
// Phase 15.4: Extract all readable network configuration, test write access
//
// Usage: clang -framework Foundation -framework SystemConfiguration -o configd_deep_probe configd_deep_probe.m && ./configd_deep_probe

#import <Foundation/Foundation.h>
#include <SystemConfiguration/SystemConfiguration.h>
#include <stdio.h>
#include <arpa/inet.h>

static void dump_dict(CFDictionaryRef dict, const char *prefix) {
    if (!dict) return;
    CFIndex count = CFDictionaryGetCount(dict);
    const void **keys = malloc(sizeof(void*) * count);
    const void **vals = malloc(sizeof(void*) * count);
    CFDictionaryGetKeysAndValues(dict, keys, vals);
    for (CFIndex i = 0; i < count; i++) {
        char kbuf[256] = {0};
        if (CFGetTypeID(keys[i]) == CFStringGetTypeID()) {
            CFStringGetCString(keys[i], kbuf, sizeof(kbuf), kCFStringEncodingUTF8);
        } else {
            snprintf(kbuf, sizeof(kbuf), "(non-string key)");
        }
        CFTypeID tid = CFGetTypeID(vals[i]);
        if (tid == CFStringGetTypeID()) {
            char vbuf[512] = {0};
            CFStringGetCString(vals[i], vbuf, sizeof(vbuf), kCFStringEncodingUTF8);
            printf("  %s%s = %s\n", prefix, kbuf, vbuf);
        } else if (tid == CFNumberGetTypeID()) {
            int64_t num = 0;
            CFNumberGetValue(vals[i], kCFNumberSInt64Type, &num);
            printf("  %s%s = %lld\n", prefix, kbuf, num);
        } else if (tid == CFBooleanGetTypeID()) {
            printf("  %s%s = %s\n", prefix, kbuf,
                   CFBooleanGetValue(vals[i]) ? "true" : "false");
        } else if (tid == CFArrayGetTypeID()) {
            printf("  %s%s = [array, %ld items]\n", prefix, kbuf,
                   CFArrayGetCount(vals[i]));
        } else if (tid == CFDictionaryGetTypeID()) {
            printf("  %s%s = {dict, %ld keys}\n", prefix, kbuf,
                   CFDictionaryGetCount(vals[i]));
        } else if (tid == CFDataGetTypeID()) {
            printf("  %s%s = <data, %ld bytes>\n", prefix, kbuf,
                   CFDataGetLength(vals[i]));
        } else {
            printf("  %s%s = (type %lu)\n", prefix, kbuf, tid);
        }
    }
    free(keys);
    free(vals);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== configd SCDynamicStore Deep Probe ===\n");
        printf("PID: %d, UID: %d\n\n", getpid(), getuid());

        SCDynamicStoreRef store = SCDynamicStoreCreate(NULL,
            CFSTR("security_deep_probe"), NULL, NULL);
        if (!store) {
            printf("[-] Failed to create SCDynamicStore\n");
            return 1;
        }

        // 1. Full key enumeration
        CFArrayRef allKeys = SCDynamicStoreCopyKeyList(store, CFSTR(".*"));
        if (!allKeys) {
            printf("[-] Failed to enumerate keys\n");
            return 1;
        }
        printf("[+] Total keys accessible: %ld\n\n", CFArrayGetCount(allKeys));

        // 2. Categorize and dump security-relevant keys
        printf("=== Security-Relevant Keys ===\n\n");

        // Network interface details (IP addresses, MAC, etc.)
        printf("--- Network Interfaces ---\n");
        CFArrayRef ifKeys = SCDynamicStoreCopyKeyList(store,
            CFSTR("State:/Network/Interface/.*/IPv4"));
        if (ifKeys) {
            for (CFIndex i = 0; i < CFArrayGetCount(ifKeys); i++) {
                CFStringRef key = CFArrayGetValueAtIndex(ifKeys, i);
                char kbuf[256];
                CFStringGetCString(key, kbuf, sizeof(kbuf), kCFStringEncodingUTF8);
                printf("\n[KEY] %s\n", kbuf);
                CFPropertyListRef val = SCDynamicStoreCopyValue(store, key);
                if (val) {
                    if (CFGetTypeID(val) == CFDictionaryGetTypeID()) {
                        dump_dict(val, "  ");
                    }
                    CFRelease(val);
                }
            }
            CFRelease(ifKeys);
        }

        // IPv6
        CFArrayRef if6Keys = SCDynamicStoreCopyKeyList(store,
            CFSTR("State:/Network/Interface/.*/IPv6"));
        if (if6Keys) {
            for (CFIndex i = 0; i < CFArrayGetCount(if6Keys); i++) {
                CFStringRef key = CFArrayGetValueAtIndex(if6Keys, i);
                char kbuf[256];
                CFStringGetCString(key, kbuf, sizeof(kbuf), kCFStringEncodingUTF8);
                printf("\n[KEY] %s\n", kbuf);
                CFPropertyListRef val = SCDynamicStoreCopyValue(store, key);
                if (val) {
                    if (CFGetTypeID(val) == CFDictionaryGetTypeID()) {
                        dump_dict(val, "  ");
                    }
                    CFRelease(val);
                }
            }
            CFRelease(if6Keys);
        }

        // DNS configuration
        printf("\n--- DNS Configuration ---\n");
        CFPropertyListRef dns = SCDynamicStoreCopyValue(store,
            CFSTR("State:/Network/Global/DNS"));
        if (dns) {
            if (CFGetTypeID(dns) == CFDictionaryGetTypeID()) {
                dump_dict(dns, "");
            }
            CFRelease(dns);
        }

        // Proxy configuration
        printf("\n--- Proxy Configuration ---\n");
        CFArrayRef proxyKeys = SCDynamicStoreCopyKeyList(store, CFSTR(".*Prox.*"));
        if (proxyKeys) {
            printf("Proxy-related keys: %ld\n", CFArrayGetCount(proxyKeys));
            for (CFIndex i = 0; i < CFArrayGetCount(proxyKeys); i++) {
                CFStringRef key = CFArrayGetValueAtIndex(proxyKeys, i);
                char kbuf[256];
                CFStringGetCString(key, kbuf, sizeof(kbuf), kCFStringEncodingUTF8);
                printf("\n[KEY] %s\n", kbuf);
                CFPropertyListRef val = SCDynamicStoreCopyValue(store, key);
                if (val) {
                    if (CFGetTypeID(val) == CFDictionaryGetTypeID()) {
                        dump_dict(val, "  ");
                    }
                    CFRelease(val);
                }
            }
            CFRelease(proxyKeys);
        }

        // VPN configuration
        printf("\n--- VPN Configuration ---\n");
        CFArrayRef vpnKeys = SCDynamicStoreCopyKeyList(store, CFSTR(".*VPN.*"));
        if (vpnKeys) {
            printf("VPN-related keys: %ld\n", CFArrayGetCount(vpnKeys));
            for (CFIndex i = 0; i < CFArrayGetCount(vpnKeys); i++) {
                CFStringRef key = CFArrayGetValueAtIndex(vpnKeys, i);
                char kbuf[256];
                CFStringGetCString(key, kbuf, sizeof(kbuf), kCFStringEncodingUTF8);
                CFPropertyListRef val = SCDynamicStoreCopyValue(store, key);
                if (val) {
                    printf("[KEY] %s\n", kbuf);
                    if (CFGetTypeID(val) == CFDictionaryGetTypeID()) {
                        dump_dict(val, "  ");
                    }
                    CFRelease(val);
                }
            }
            CFRelease(vpnKeys);
        }

        // PPP/modem credentials
        printf("\n--- PPP/Credential Keys ---\n");
        CFArrayRef pppKeys = SCDynamicStoreCopyKeyList(store, CFSTR(".*PPP.*"));
        if (pppKeys) {
            printf("PPP-related keys: %ld\n", CFArrayGetCount(pppKeys));
            for (CFIndex i = 0; i < CFArrayGetCount(pppKeys); i++) {
                CFStringRef key = CFArrayGetValueAtIndex(pppKeys, i);
                char kbuf[256];
                CFStringGetCString(key, kbuf, sizeof(kbuf), kCFStringEncodingUTF8);
                CFPropertyListRef val = SCDynamicStoreCopyValue(store, key);
                if (val) {
                    printf("[KEY] %s\n", kbuf);
                    if (CFGetTypeID(val) == CFDictionaryGetTypeID()) {
                        dump_dict(val, "  ");
                    }
                    CFRelease(val);
                }
            }
            CFRelease(pppKeys);
        }

        // AirPort/WiFi state
        printf("\n--- WiFi/AirPort State ---\n");
        CFArrayRef wifiKeys = SCDynamicStoreCopyKeyList(store,
            CFSTR("State:/Network/Interface/.*/AirPort"));
        if (wifiKeys) {
            for (CFIndex i = 0; i < CFArrayGetCount(wifiKeys); i++) {
                CFStringRef key = CFArrayGetValueAtIndex(wifiKeys, i);
                char kbuf[256];
                CFStringGetCString(key, kbuf, sizeof(kbuf), kCFStringEncodingUTF8);
                printf("\n[KEY] %s\n", kbuf);
                CFPropertyListRef val = SCDynamicStoreCopyValue(store, key);
                if (val) {
                    if (CFGetTypeID(val) == CFDictionaryGetTypeID()) {
                        dump_dict(val, "  ");
                    }
                    CFRelease(val);
                }
            }
            CFRelease(wifiKeys);
        }

        // Link state
        printf("\n--- Link State ---\n");
        CFArrayRef linkKeys = SCDynamicStoreCopyKeyList(store,
            CFSTR("State:/Network/Interface/.*/Link"));
        if (linkKeys) {
            for (CFIndex i = 0; i < CFArrayGetCount(linkKeys); i++) {
                CFStringRef key = CFArrayGetValueAtIndex(linkKeys, i);
                char kbuf[256];
                CFStringGetCString(key, kbuf, sizeof(kbuf), kCFStringEncodingUTF8);
                printf("[KEY] %s = ", kbuf);
                CFPropertyListRef val = SCDynamicStoreCopyValue(store, key);
                if (val) {
                    if (CFGetTypeID(val) == CFDictionaryGetTypeID()) {
                        dump_dict(val, "");
                    }
                    CFRelease(val);
                }
            }
            CFRelease(linkKeys);
        }

        // 3. Write tests
        printf("\n=== Write Access Tests ===\n");

        // Try to write to State: namespace (sometimes writable)
        NSDictionary *testDict = @{@"test": @"probe", @"pid": @(getpid())};
        const char *writeTargets[] = {
            "State:/Network/Test/SecurityProbe",
            "State:/Network/Global/DNS",
            "Setup:/Network/Service/test/IPv4",
            "State:/Users/Test",
            NULL
        };

        for (int i = 0; writeTargets[i]; i++) {
            CFStringRef key = CFStringCreateWithCString(NULL, writeTargets[i],
                kCFStringEncodingUTF8);
            BOOL wrote = SCDynamicStoreSetValue(store, key,
                (__bridge CFPropertyListRef)testDict);
            printf("  Write %s: %s\n", writeTargets[i],
                   wrote ? "SUCCESS (!)" : "FAILED (expected)");
            if (wrote) {
                // Clean up
                SCDynamicStoreRemoveValue(store, key);
                printf("    ^^^ SECURITY ISSUE: unprivileged write succeeded!\n");
            }
            CFRelease(key);
        }

        // 4. Notification monitoring test
        printf("\n=== Notification Registration ===\n");
        CFStringRef monitorKeys[] = {
            CFSTR("State:/Network/Global/IPv4"),
            CFSTR("State:/Network/Interface/en0/Link"),
            CFSTR("State:/Network/Global/DNS"),
        };
        CFArrayRef monitorArray = CFArrayCreate(NULL, (const void **)monitorKeys, 3,
            &kCFTypeArrayCallBacks);

        // Pattern-based monitoring
        CFStringRef monitorPatterns[] = {
            CFSTR("State:/Network/Interface/.*/IPv4"),
            CFSTR("State:/Network/Service/.*/PPP"),
        };
        CFArrayRef patternArray = CFArrayCreate(NULL, (const void **)monitorPatterns, 2,
            &kCFTypeArrayCallBacks);

        BOOL notifOk = SCDynamicStoreSetNotificationKeys(store, monitorArray, patternArray);
        printf("  Notification registration: %s\n",
               notifOk ? "SUCCESS (can monitor network changes)" : "FAILED");
        CFRelease(monitorArray);
        CFRelease(patternArray);

        // 5. Dump ALL Setup: keys (contain saved network config)
        printf("\n=== Setup Keys (saved config) ===\n");
        CFArrayRef setupKeys = SCDynamicStoreCopyKeyList(store, CFSTR("Setup:/.*"));
        if (setupKeys) {
            printf("Setup keys: %ld\n", CFArrayGetCount(setupKeys));
            for (CFIndex i = 0; i < CFArrayGetCount(setupKeys); i++) {
                CFStringRef key = CFArrayGetValueAtIndex(setupKeys, i);
                char kbuf[256];
                CFStringGetCString(key, kbuf, sizeof(kbuf), kCFStringEncodingUTF8);
                // Only dump keys that might contain credentials or sensitive data
                if (strstr(kbuf, "PPP") || strstr(kbuf, "VPN") ||
                    strstr(kbuf, "EAP") || strstr(kbuf, "Prox") ||
                    strstr(kbuf, "Secret") || strstr(kbuf, "Password") ||
                    strstr(kbuf, "Auth")) {
                    printf("\n[SENSITIVE?] %s\n", kbuf);
                    CFPropertyListRef val = SCDynamicStoreCopyValue(store, key);
                    if (val) {
                        if (CFGetTypeID(val) == CFDictionaryGetTypeID()) {
                            dump_dict(val, "  ");
                        }
                        CFRelease(val);
                    }
                }
            }
            CFRelease(setupKeys);
        }

        // 6. Summary
        printf("\n=== Summary ===\n");
        CFArrayRef stateKeys = SCDynamicStoreCopyKeyList(store, CFSTR("State:/.*"));
        setupKeys = SCDynamicStoreCopyKeyList(store, CFSTR("Setup:/.*"));
        printf("  State: keys readable: %ld\n", stateKeys ? CFArrayGetCount(stateKeys) : 0);
        printf("  Setup: keys readable: %ld\n", setupKeys ? CFArrayGetCount(setupKeys) : 0);
        printf("  Total keys: %ld\n", CFArrayGetCount(allKeys));
        if (stateKeys) CFRelease(stateKeys);
        if (setupKeys) CFRelease(setupKeys);

        CFRelease(allKeys);
        CFRelease(store);

        printf("\n=== configd Deep Probe Complete ===\n");
    }
    return 0;
}
