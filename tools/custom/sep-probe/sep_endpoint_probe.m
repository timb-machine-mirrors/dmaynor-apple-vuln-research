// sep_endpoint_probe.m — Probe SEP endpoints beyond AppleKeyStore
// Compile: clang -framework IOKit -framework Foundation -framework Security sep_endpoint_probe.m -o sep_endpoint_probe

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <Security/Security.h>
#include <stdio.h>
#include <string.h>
#include <mach/mach.h>
#include <dlfcn.h>

// SEP-related IOKit service names from Phase 3.2
// Endpoints: cntl/hibe/stac/xars/xarm/pnon/hdcp/sbio/skdl/sse/scrd/sks
static const char *sep_services[] = {
    // Direct SEP services
    "AppleSEPManager",
    "AppleSEPKeyStore",           // AppleKeyStore (already probed)
    "AppleFDEKeyStore",           // FileVault (already probed)
    "AppleSEPCredentialManager",
    "AppleSSE",                   // Secure Storage Engine
    "AppleSKS",                   // Secure Key Store
    "AppleSBIO",                  // Secure Biometrics
    "AppleHDCP",                  // HDCP key management via SEP
    "AppleSEPKeyStoreManager",

    // SEP-adjacent services
    "AppleCredentialManager",
    "AppleKeyStoreUserClient",
    "AppleSEPManagerProxy",
    "ExclaveSEPManagerProxy",

    // Biometric-related
    "AppleBiometricServices",
    "AppleMesaSEPDriver",
    "AppleMesaPlatinum",

    // Secure storage
    "AppleSecureStorageElement",
    "AppleSIKAManager",
    "AppleARMTrustCache",

    // Attestation
    "AppleDeviceIdentityStore",
    "AppleAttestationService",

    NULL
};

void enumerate_sep_services(void) {
    printf("=== SEP-Related IOKit Service Enumeration ===\n\n");

    for (int i = 0; sep_services[i] != NULL; i++) {
        io_service_t service = IOServiceGetMatchingService(
            kIOMainPortDefault,
            IOServiceMatching(sep_services[i]));

        if (service) {
            // Try to open
            io_connect_t conn = 0;
            kern_return_t kr;

            // Try types 0-3
            int opened = 0;
            for (uint32_t type = 0; type < 4; type++) {
                kr = IOServiceOpen(service, mach_task_self(), type, &conn);
                if (kr == KERN_SUCCESS) {
                    printf("[OPEN]   %-40s type=%u conn=%u\n", sep_services[i], type, conn);
                    opened = 1;

                    // Quick selector scan
                    int successes = 0, notpriv = 0, badarg = 0, other = 0;
                    for (uint32_t sel = 0; sel < 32; sel++) {
                        uint64_t out[16] = {0};
                        uint32_t outCnt = 16;
                        kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, out, &outCnt);
                        if (kr == KERN_SUCCESS) successes++;
                        else if (kr == 0xe00002c9) notpriv++;
                        else if (kr == 0xe00002bc) badarg++;
                        else other++;
                    }
                    printf("         sels 0-31: %d success, %d notpriv, %d badarg, %d other\n",
                           successes, notpriv, badarg, other);

                    IOServiceClose(conn);
                    break; // Only need first successful type
                }
            }

            if (!opened) {
                const char *errStr = "unknown";
                kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
                switch (kr) {
                    case 0xe00002c9: errStr = "NotPrivileged"; break;
                    case 0xe00002c2: errStr = "Error"; break;
                    case 0xe0000010: errStr = "ExclusiveAccess"; break;
                    case 0xe00002be: errStr = "Unsupported"; break;
                    case 0xe00002cd: errStr = "NotAttached"; break;
                    default: break;
                }
                printf("[CLOSED] %-40s type=0 err=0x%x (%s)\n", sep_services[i], kr, errStr);
            }

            IOObjectRelease(service);
        } else {
            printf("[ABSENT] %-40s (not registered)\n", sep_services[i]);
        }
    }
}

void probe_sep_ioreg(void) {
    printf("\n=== SEP IORegistry Properties ===\n\n");

    // Find all SEP-related entries
    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(
        kIOMainPortDefault,
        IOServiceMatching("AppleSEPManager"),
        &iter);

    if (kr == KERN_SUCCESS) {
        io_service_t service;
        while ((service = IOIteratorNext(iter))) {
            CFMutableDictionaryRef props = NULL;
            if (IORegistryEntryCreateCFProperties(service, &props, NULL, 0) == KERN_SUCCESS) {
                // Print interesting properties
                CFIndex count = CFDictionaryGetCount(props);
                printf("AppleSEPManager: %ld properties\n", count);

                const void *keys[count], *values[count];
                CFDictionaryGetKeysAndValues(props, keys, values);
                for (CFIndex j = 0; j < count; j++) {
                    char keyBuf[128];
                    CFStringGetCString(keys[j], keyBuf, sizeof(keyBuf), kCFStringEncodingUTF8);
                    CFTypeID tid = CFGetTypeID(values[j]);
                    if (tid == CFStringGetTypeID()) {
                        char vBuf[256];
                        CFStringGetCString(values[j], vBuf, sizeof(vBuf), kCFStringEncodingUTF8);
                        printf("  %-40s = \"%s\"\n", keyBuf, vBuf);
                    } else if (tid == CFNumberGetTypeID()) {
                        long long val = 0;
                        CFNumberGetValue(values[j], kCFNumberLongLongType, &val);
                        printf("  %-40s = %lld\n", keyBuf, val);
                    } else if (tid == CFBooleanGetTypeID()) {
                        printf("  %-40s = %s\n", keyBuf,
                               CFBooleanGetValue(values[j]) ? "YES" : "NO");
                    } else if (tid == CFDataGetTypeID()) {
                        printf("  %-40s = <%ld bytes>\n", keyBuf, CFDataGetLength(values[j]));
                    }
                }
                CFRelease(props);
            }
            IOObjectRelease(service);
        }
        IOObjectRelease(iter);
    }

    // Also check for SEP children
    printf("\n--- SEP Endpoint Children ---\n");
    const char *sepClasses[] = {
        "AppleSEPEndpoint",
        "AppleSEPKeyStore",
        "AppleKeyStore",
        "AppleMesaSEPDriver",
        "AppleHDCPSEPDriver",
        "AppleSSEClient",
        NULL
    };

    for (int i = 0; sepClasses[i]; i++) {
        kr = IOServiceGetMatchingServices(kIOMainPortDefault,
            IOServiceMatching(sepClasses[i]), &iter);
        if (kr == KERN_SUCCESS) {
            io_service_t s;
            int count = 0;
            while ((s = IOIteratorNext(iter))) {
                count++;

                // Get endpoint name
                io_name_t name;
                IORegistryEntryGetName(s, name);

                // Check for useful properties
                CFTypeRef endpointTag = IORegistryEntryCreateCFProperty(s, CFSTR("endpoint-tag"), NULL, 0);
                CFTypeRef sepEP = IORegistryEntryCreateCFProperty(s, CFSTR("sep-endpoint"), NULL, 0);

                char tagStr[32] = "";
                if (endpointTag) {
                    if (CFGetTypeID(endpointTag) == CFStringGetTypeID())
                        CFStringGetCString(endpointTag, tagStr, sizeof(tagStr), kCFStringEncodingUTF8);
                    else if (CFGetTypeID(endpointTag) == CFDataGetTypeID()) {
                        CFDataRef d = (CFDataRef)endpointTag;
                        snprintf(tagStr, sizeof(tagStr), "<%ld bytes>", CFDataGetLength(d));
                    }
                    CFRelease(endpointTag);
                }

                printf("  %-30s  name=%-25s  endpoint-tag=%s\n",
                       sepClasses[i], name, tagStr[0] ? tagStr : "(none)");

                if (sepEP) CFRelease(sepEP);
                IOObjectRelease(s);
            }
            if (count == 0) printf("  %-30s  (0 instances)\n", sepClasses[i]);
            IOObjectRelease(iter);
        }
    }
}

void probe_security_framework(void) {
    printf("\n=== Security.framework SEP Operations ===\n\n");

    // Test SecKey operations — some go through SEP
    printf("--- SecKey Generation (Secure Enclave) ---\n");

    // Try to generate a key in the Secure Enclave
    CFMutableDictionaryRef attrs = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

    CFDictionarySetValue(attrs, kSecAttrKeyType, kSecAttrKeyTypeECSECPrimeRandom);
    CFDictionarySetValue(attrs, kSecAttrKeySizeInBits, (__bridge CFNumberRef)@256);
    CFDictionarySetValue(attrs, kSecAttrTokenID, kSecAttrTokenIDSecureEnclave);

    CFMutableDictionaryRef privAttrs = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(privAttrs, kSecAttrIsPermanent, kCFBooleanFalse);
    CFDictionarySetValue(attrs, kSecPrivateKeyAttrs, privAttrs);

    CFErrorRef error = NULL;
    SecKeyRef key = SecKeyCreateRandomKey(attrs, &error);

    if (key) {
        printf("  SEP key generation: SUCCESS\n");

        // Get public key
        SecKeyRef pubKey = SecKeyCopyPublicKey(key);
        if (pubKey) {
            CFDataRef pubData = SecKeyCopyExternalRepresentation(pubKey, NULL);
            if (pubData) {
                printf("  Public key: %ld bytes\n", CFDataGetLength(pubData));
                CFRelease(pubData);
            }
            CFRelease(pubKey);
        }

        // Test signing
        CFDataRef testData = CFDataCreate(NULL, (UInt8*)"test", 4);
        CFDataRef sig = SecKeyCreateSignature(key, kSecKeyAlgorithmECDSASignatureMessageX962SHA256,
                                              testData, &error);
        if (sig) {
            printf("  SEP signing: SUCCESS (%ld byte signature)\n", CFDataGetLength(sig));
            CFRelease(sig);
        } else {
            CFStringRef errDesc = CFErrorCopyDescription(error);
            char buf[256];
            CFStringGetCString(errDesc, buf, sizeof(buf), kCFStringEncodingUTF8);
            printf("  SEP signing: FAILED — %s\n", buf);
            CFRelease(errDesc);
            if (error) CFRelease(error);
        }

        CFRelease(testData);
        CFRelease(key);
    } else {
        CFStringRef errDesc = CFErrorCopyDescription(error);
        char buf[256];
        CFStringGetCString(errDesc, buf, sizeof(buf), kCFStringEncodingUTF8);
        printf("  SEP key generation: FAILED — %s\n", buf);
        CFRelease(errDesc);
        if (error) CFRelease(error);
    }

    CFRelease(privAttrs);
    CFRelease(attrs);

    // Test device attestation
    printf("\n--- Device Attestation ---\n");

    // Check for DCAppAttestService
    void *handle = dlopen("/System/Library/PrivateFrameworks/DeviceCheckInternal.framework/DeviceCheckInternal", RTLD_LAZY);
    if (handle) {
        printf("  DeviceCheckInternal.framework: LOADED\n");
        // Check for attestation classes
        Class dcClass = NSClassFromString(@"DCAppAttestService");
        if (dcClass) {
            printf("  DCAppAttestService: AVAILABLE\n");
            // Check if supported
            id service = [dcClass performSelector:@selector(sharedService)];
            if (service) {
                printf("  sharedService: %s\n", [[service description] UTF8String]);
            }
        } else {
            printf("  DCAppAttestService: NOT FOUND\n");
        }
        dlclose(handle);
    } else {
        printf("  DeviceCheckInternal.framework: NOT AVAILABLE\n");
    }

    // Check DeviceCheck public API
    printf("\n--- DeviceCheck Public API ---\n");
    void *dcHandle = dlopen("/System/Library/Frameworks/DeviceCheck.framework/DeviceCheck", RTLD_LAZY);
    if (dcHandle) {
        Class dcDevice = NSClassFromString(@"DCDevice");
        if (dcDevice) {
            id device = [dcDevice performSelector:@selector(currentDevice)];
            if (device) {
                BOOL supported = [[device valueForKey:@"isSupported"] boolValue];
                printf("  DCDevice.isSupported: %s\n", supported ? "YES" : "NO");
            }
        }
        dlclose(dcHandle);
    }
}

void probe_sep_keychain_ops(void) {
    printf("\n=== Keychain SEP Operations (Unprivileged) ===\n\n");

    // Test various keychain access that goes through SEP

    // 1. Add a keychain item with SEP protection
    printf("--- Adding SEP-protected keychain item ---\n");
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecAttrService, CFSTR("com.research.sep-test"));
    CFDictionarySetValue(query, kSecAttrAccount, CFSTR("sep-probe"));
    CFDictionarySetValue(query, kSecValueData, CFDataCreate(NULL, (UInt8*)"test", 4));

    // Use access control with biometric
    SecAccessControlRef acl = SecAccessControlCreateWithFlags(NULL,
        kSecAttrAccessibleWhenUnlockedThisDeviceOnly,
        kSecAccessControlPrivateKeyUsage,  // SEP-bound
        NULL);
    if (acl) {
        CFDictionarySetValue(query, kSecAttrAccessControl, acl);
    }

    // Delete first if exists
    SecItemDelete(query);

    OSStatus status = SecItemAdd(query, NULL);
    printf("  SecItemAdd (SEP-protected): %d (%s)\n", (int)status,
           status == errSecSuccess ? "SUCCESS" :
           status == -25293 ? "authFailed" :
           status == -25299 ? "duplicateItem" : "other");

    // Clean up
    SecItemDelete(query);
    CFRelease(query);
    if (acl) CFRelease(acl);

    // 2. Query SecureEnclave key count
    printf("\n--- Querying Secure Enclave keys ---\n");
    CFMutableDictionaryRef keyQuery = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(keyQuery, kSecClass, kSecClassKey);
    CFDictionarySetValue(keyQuery, kSecAttrTokenID, kSecAttrTokenIDSecureEnclave);
    CFDictionarySetValue(keyQuery, kSecReturnAttributes, kCFBooleanTrue);
    CFDictionarySetValue(keyQuery, kSecMatchLimit, kSecMatchLimitAll);

    CFTypeRef result = NULL;
    status = SecItemCopyMatching(keyQuery, &result);
    if (status == errSecSuccess && result) {
        CFArrayRef items = (CFArrayRef)result;
        printf("  Secure Enclave keys found: %ld\n", CFArrayGetCount(items));
        for (CFIndex i = 0; i < CFArrayGetCount(items) && i < 5; i++) {
            CFDictionaryRef item = CFArrayGetValueAtIndex(items, i);
            CFStringRef label = CFDictionaryGetValue(item, kSecAttrLabel);
            CFStringRef appLabel = CFDictionaryGetValue(item, kSecAttrApplicationLabel);
            if (label) {
                char buf[128];
                CFStringGetCString(label, buf, sizeof(buf), kCFStringEncodingUTF8);
                printf("    [%ld] label=\"%s\"\n", i, buf);
            }
        }
        if (CFArrayGetCount(items) > 5) printf("    ... +%ld more\n", CFArrayGetCount(items) - 5);
        CFRelease(result);
    } else {
        printf("  Secure Enclave keys: %d (%s)\n", (int)status,
               status == errSecItemNotFound ? "none found" : "error");
    }
    CFRelease(keyQuery);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("SEP Endpoint Probe — Beyond AppleKeyStore\n");
        printf("==========================================\n\n");

        enumerate_sep_services();
        probe_sep_ioreg();
        probe_security_framework();
        probe_sep_keychain_ops();
    }
    return 0;
}
