// lacontext_deep_probe.m — Deep LAContext credential & biometric probe
// Focus: type 0 credential, fingerprint hash tracking, ACM context, XPC
// Build: clang -framework Foundation -framework LocalAuthentication -framework Security -fobjc-arc -o lacontext_deep_probe lacontext_deep_probe.m

#import <Foundation/Foundation.h>
#import <LocalAuthentication/LocalAuthentication.h>
#import <objc/runtime.h>
#import <objc/message.h>
#import <dlfcn.h>

#pragma mark - Type 0 Credential Deep Probe

static void test_type0_credential(void) {
    printf("=== Type 0 Credential Deep Probe ===\n");
    LAContext *ctx = [[LAContext alloc] init];

    // Type 0 succeeded in initial probe — what does it do?
    NSData *testData = [@"TestPassword123" dataUsingEncoding:NSUTF8StringEncoding];

    // Set type 0
    BOOL result = [ctx setCredential:testData type:0];
    printf("  setCredential(15B, type=0) = %s\n", result ? "YES" : "NO");

    // Check if it's now set
    BOOL isSet = [ctx isCredentialSet:0];
    printf("  isCredentialSet(0) after set = %s\n", isSet ? "YES" : "NO");

    // Does type 0 affect policy evaluation?
    NSError *error = nil;
    BOOL canEval = [ctx canEvaluatePolicy:2 error:&error];
    printf("  canEvaluatePolicy(DeviceOwner) after type0 set = %s\n", canEval ? "YES" : "NO");

    // Try different data sizes
    uint8_t sizes[] = {0, 1, 4, 8, 16, 32, 64, 128, 255};
    for (int i = 0; i < 9; i++) {
        NSMutableData *data = [NSMutableData dataWithLength:sizes[i]];
        memset([data mutableBytes], 0x41, sizes[i]);
        BOOL r = [ctx setCredential:data type:0];
        printf("  setCredential(%dB, type=0) = %s\n", sizes[i], r ? "YES" : "NO");
    }

    // Does setting type 0 create a credential visible to other contexts?
    LAContext *ctx2 = [[LAContext alloc] init];
    BOOL isSet2 = [ctx2 isCredentialSet:0];
    printf("  isCredentialSet(0) on NEW context = %s\n", isSet2 ? "YES" : "NO");

    // Try reading back type 0 via private credentialOfType:error:
    SEL credSel = NSSelectorFromString(@"credentialOfType:error:");
    if ([ctx respondsToSelector:credSel]) {
        error = nil;
        @try {
            NSData *retrieved = ((id(*)(id, SEL, int, NSError**))objc_msgSend)(
                ctx, credSel, 0, &error);
            if (retrieved) {
                printf("  credentialOfType(0) = %lu bytes\n", (unsigned long)[retrieved length]);
                // Check if it matches what we set
                const uint8_t *bytes = [retrieved bytes];
                printf("    first 16 bytes: ");
                for (NSUInteger j = 0; j < MIN([retrieved length], 16); j++) {
                    printf("%02x", bytes[j]);
                }
                printf("\n");
            } else {
                printf("  credentialOfType(0) = nil, error: %s\n",
                       error ? [[error localizedDescription] UTF8String] : "none");
            }
        } @catch (NSException *e) {
            printf("  credentialOfType(0) EXCEPTION: %s\n", [[e reason] UTF8String]);
        }
    }

    // Set type 0 then try evaluatePolicy synchronously with interactionNotAllowed
    ctx.interactionNotAllowed = YES;
    [ctx setCredential:testData type:0];

    // evaluatePolicy:options:error: (synchronous private)
    SEL evalSel = NSSelectorFromString(@"evaluatePolicy:options:error:");
    if ([ctx respondsToSelector:evalSel]) {
        error = nil;
        @try {
            id result2 = ((id(*)(id, SEL, long long, id, NSError**))objc_msgSend)(
                ctx, evalSel, 2, @{}, &error);
            printf("  evaluatePolicy(2, {}, &err) with type0+noUI = %s, error: %s\n",
                   result2 ? "non-nil" : "nil",
                   error ? [[error localizedDescription] UTF8String] : "none");
        } @catch (NSException *e) {
            printf("  evaluatePolicy EXCEPTION: %s\n", [[e reason] UTF8String]);
        }
    }

    printf("\n");
}

#pragma mark - Fingerprint Hash Tracking

static void test_fingerprint_hash(void) {
    printf("=== Fingerprint/Biometric Hash Tracking ===\n");

    // evaluatedPolicyDomainState returns a hash that changes when biometrics change
    // This can be used to track if fingerprints were added/removed

    LAContext *ctx1 = [[LAContext alloc] init];
    LAContext *ctx2 = [[LAContext alloc] init];

    // Get domain state from two separate contexts
    NSError *error = nil;
    [ctx1 canEvaluatePolicy:1 error:&error]; // Must evaluate first

    NSData *state1 = ctx1.evaluatedPolicyDomainState;
    NSData *state2 = ctx2.evaluatedPolicyDomainState;

    if (state1) {
        printf("  ctx1 domainState: %lu bytes = ", (unsigned long)[state1 length]);
        const uint8_t *b = [state1 bytes];
        for (NSUInteger j = 0; j < [state1 length]; j++) printf("%02x", b[j]);
        printf("\n");
    } else {
        printf("  ctx1 domainState: nil\n");
    }

    if (state2) {
        printf("  ctx2 domainState: %lu bytes = ", (unsigned long)[state2 length]);
        const uint8_t *b = [state2 bytes];
        for (NSUInteger j = 0; j < [state2 length]; j++) printf("%02x", b[j]);
        printf("\n");
    } else {
        printf("  ctx2 domainState: nil (not evaluated yet)\n");
    }

    // New API: domainState.biometry.stateHash
    SEL domainStateSel = NSSelectorFromString(@"domainState");
    if ([ctx1 respondsToSelector:domainStateSel]) {
        @try {
            id ds = ((id(*)(id, SEL))objc_msgSend)(ctx1, domainStateSel);
            if (ds) {
                printf("  domainState object: %s\n", [[ds description] UTF8String]);
                // Try .biometry
                SEL bioSel = NSSelectorFromString(@"biometry");
                if ([ds respondsToSelector:bioSel]) {
                    id bio = ((id(*)(id, SEL))objc_msgSend)(ds, bioSel);
                    printf("    .biometry: %s\n", bio ? [[bio description] UTF8String] : "nil");
                    if (bio) {
                        SEL hashSel = NSSelectorFromString(@"stateHash");
                        if ([bio respondsToSelector:hashSel]) {
                            id hash = ((id(*)(id, SEL))objc_msgSend)(bio, hashSel);
                            printf("    .biometry.stateHash: %s\n",
                                   hash ? [[hash description] UTF8String] : "nil");
                        }
                    }
                }
                // Try .companion
                SEL compSel = NSSelectorFromString(@"companion");
                if ([ds respondsToSelector:compSel]) {
                    id comp = ((id(*)(id, SEL))objc_msgSend)(ds, compSel);
                    printf("    .companion: %s\n", comp ? [[comp description] UTF8String] : "nil");
                }
            }
        } @catch (NSException *e) {
            printf("  domainState EXCEPTION: %s\n", [[e reason] UTF8String]);
        }
    }

    // How many biometric samples are enrolled?
    // Check LABiometryFallbackRequirement, enrolled count, etc.
    SEL enrolledSel = NSSelectorFromString(@"enrolledBiometries");
    if ([ctx1 respondsToSelector:enrolledSel]) {
        @try {
            id enrolled = ((id(*)(id, SEL))objc_msgSend)(ctx1, enrolledSel);
            printf("  enrolledBiometries: %s\n",
                   enrolled ? [[enrolled description] UTF8String] : "nil");
        } @catch (NSException *e) {
            printf("  enrolledBiometries EXCEPTION: %s\n", [[e reason] UTF8String]);
        }
    }

    printf("\n");
}

#pragma mark - ACM Context Deep Probe

static void test_acm_deep(void) {
    printf("=== ACM Context Deep Probe ===\n");

    typedef int (*ACMContextCreateFunc)(uint64_t *ctx);
    typedef int (*ACMContextDeleteFunc)(uint64_t ctx, int flags);
    typedef int (*ACMContextContainsCredTypeFunc)(uint64_t ctx, int type, int *result);
    typedef int (*ACMContextAddCredFunc)(uint64_t ctx, int type, const void *data, size_t len);
    typedef int (*ACMContextVerifyPolicyFunc)(uint64_t ctx, int policy);
    typedef int (*ACMContextGetDataFunc)(uint64_t ctx, int tag, void *data, size_t *len);

    ACMContextCreateFunc acmCreate = dlsym(RTLD_DEFAULT, "ACMContextCreate");
    ACMContextDeleteFunc acmDelete = dlsym(RTLD_DEFAULT, "ACMContextDelete");
    ACMContextContainsCredTypeFunc acmContains = dlsym(RTLD_DEFAULT, "ACMContextContainsCredentialType");
    ACMContextAddCredFunc acmAdd = dlsym(RTLD_DEFAULT, "ACMContextAddCredential");
    ACMContextVerifyPolicyFunc acmVerify = dlsym(RTLD_DEFAULT, "ACMContextVerifyPolicy");
    ACMContextGetDataFunc acmGetData = dlsym(RTLD_DEFAULT, "ACMContextGetData");

    // Also look for global context functions
    typedef int (*ACMGlobalContextAddCredFunc)(int type, const void *data, size_t len);
    typedef int (*ACMGlobalContextVerifyFunc)(int policy);
    ACMGlobalContextAddCredFunc globalAdd = dlsym(RTLD_DEFAULT, "ACMGlobalContextAddCredential");
    ACMGlobalContextVerifyFunc globalVerify = dlsym(RTLD_DEFAULT, "ACMGlobalContextVerifyPolicy");

    printf("  ACMContextCreate: %s\n", acmCreate ? "found" : "NOT found");
    printf("  ACMContextAddCredential: %s\n", acmAdd ? "found" : "NOT found");
    printf("  ACMContextVerifyPolicy: %s\n", acmVerify ? "found" : "NOT found");
    printf("  ACMContextGetData: %s\n", acmGetData ? "found" : "NOT found");
    printf("  ACMGlobalContextAddCredential: %s\n", globalAdd ? "found" : "NOT found");
    printf("  ACMGlobalContextVerifyPolicy: %s\n", globalVerify ? "found" : "NOT found");

    if (!acmCreate) {
        printf("  ACM functions not available\n\n");
        return;
    }

    uint64_t ctx = 0;
    int ret = acmCreate(&ctx);
    printf("  ACMContextCreate: ret=%d, ctx=0x%llx\n", ret, ctx);

    if (ret != 0 || !ctx) {
        printf("  Failed to create ACM context\n\n");
        return;
    }

    // Check credential types 0-10
    if (acmContains) {
        printf("  --- Credential type enumeration ---\n");
        for (int t = 0; t <= 10; t++) {
            int result = -1;
            int r = acmContains(ctx, t, &result);
            printf("    type %d: ret=%d, present=%d\n", t, r, result);
        }
    }

    // Try adding credentials
    if (acmAdd) {
        printf("  --- Add credential attempts ---\n");
        uint8_t testData[16] = {0x41, 0x42, 0x43, 0x44};
        // Type 0 = passcode?
        int r = acmAdd(ctx, 0, testData, 4);
        printf("    addCredential(type=0, 4B): %d\n", r);
        r = acmAdd(ctx, 1, testData, 4);
        printf("    addCredential(type=1, 4B): %d\n", r);
        r = acmAdd(ctx, 3, testData, 4);
        printf("    addCredential(type=3, 4B): %d\n", r);
    }

    // Try verify policy
    if (acmVerify) {
        printf("  --- Verify policy ---\n");
        for (int p = 0; p < 8; p++) {
            int r = acmVerify(ctx, p);
            printf("    verifyPolicy(%d) = %d\n", p, r);
        }
    }

    // Try get data
    if (acmGetData) {
        printf("  --- Get data ---\n");
        uint8_t buf[256] = {0};
        for (int tag = 0; tag < 8; tag++) {
            size_t len = sizeof(buf);
            int r = acmGetData(ctx, tag, buf, &len);
            printf("    getData(tag=%d) = ret:%d, len:%zu\n", tag, r, len);
        }
    }

    // Try global context
    if (globalVerify) {
        printf("  --- Global context ---\n");
        int r = globalVerify(0);
        printf("    globalVerifyPolicy(0) = %d\n", r);
    }

    if (acmDelete) {
        acmDelete(ctx, 0);
    }

    printf("\n");
}

#pragma mark - CoreAuthentication XPC

static void test_coreauth_xpc(void) {
    printf("=== CoreAuthentication XPC Deep Probe ===\n");

    // Test all known coreauthd services
    const char *services[] = {
        "com.apple.CoreAuthentication.daemon",
        "com.apple.CoreAuthentication.daemon.libxpc",
        "com.apple.CoreAuthentication.daemon.EndpointProvider",
        "com.apple.LocalAuthentication.appassword",
        "com.apple.LocalAuthentication.aptouchid",
        "com.apple.LocalAuthentication.apd",
        "com.apple.LocalAuthentication.apctk",
        "com.apple.LocalAuthentication.AuthenticationHintsProvider",
        "com.apple.LocalAuthentication.RemoteUIHost",
    };

    for (int i = 0; i < 9; i++) {
        xpc_connection_t conn = xpc_connection_create_mach_service(
            services[i], NULL, 0);
        if (!conn) {
            printf("  %s: FAILED to create\n", services[i]);
            continue;
        }

        __block BOOL gotError = NO;
        xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
            if (xpc_get_type(event) == XPC_TYPE_ERROR) gotError = YES;
        });
        xpc_connection_resume(conn);

        // Try multiple message formats
        const char *operations[] = {"ping", "list", "status", "info", "getState"};
        BOOL anyReply = NO;

        for (int j = 0; j < 5 && !anyReply; j++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "operation", operations[j]);
            xpc_dictionary_set_int64(msg, "type", 0);

            xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
            if (reply && xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
                printf("  %s: DICT reply to '%s'\n", services[i], operations[j]);
                xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
                    printf("    %s = %s\n", key, xpc_copy_description(value));
                    return true;
                });
                anyReply = YES;
            }
        }

        if (!anyReply) {
            // Try NSXPC-style connection
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_uint64(msg, "f", 0x1); // flags
            xpc_dictionary_set_uint64(msg, "n", 1);    // sequence
            xpc_dictionary_set_string(msg, "s", "v1"); // version

            xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
            if (reply) {
                xpc_type_t type = xpc_get_type(reply);
                if (type == XPC_TYPE_DICTIONARY) {
                    printf("  %s: NSXPC-style DICT reply\n", services[i]);
                    xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
                        printf("    %s = %s\n", key, xpc_copy_description(value));
                        return true;
                    });
                } else if (type == XPC_TYPE_ERROR) {
                    if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                        printf("  %s: INTERRUPTED\n", services[i]);
                    } else if (reply == XPC_ERROR_CONNECTION_INVALID) {
                        printf("  %s: INVALID\n", services[i]);
                    } else {
                        printf("  %s: ERROR\n", services[i]);
                    }
                }
            }
        }

        xpc_connection_cancel(conn);
    }
    printf("\n");
}

#pragma mark - LAContext Properties Enumeration

static void test_all_properties(void) {
    printf("=== LAContext Property Enumeration ===\n");
    LAContext *ctx = [[LAContext alloc] init];

    // Enumerate all properties
    unsigned int propCount = 0;
    objc_property_t *props = class_copyPropertyList([LAContext class], &propCount);
    printf("  Total properties: %u\n", propCount);

    for (unsigned int i = 0; i < propCount; i++) {
        const char *name = property_getName(props[i]);
        const char *attrs = property_getAttributes(props[i]);

        SEL getSel = NSSelectorFromString([NSString stringWithUTF8String:name]);
        if ([ctx respondsToSelector:getSel]) {
            @try {
                id value = [ctx valueForKey:[NSString stringWithUTF8String:name]];
                if (value) {
                    NSString *desc = [value description];
                    if ([desc length] > 100) desc = [desc substringToIndex:100];
                    printf("  %s = %s\n", name, [desc UTF8String]);
                } else {
                    printf("  %s = nil\n", name);
                }
            } @catch (NSException *e) {
                printf("  %s = EXCEPTION\n", name);
            }
        } else {
            printf("  %s (no getter) attrs:%s\n", name, attrs);
        }
    }
    free(props);

    printf("\n");
}

#pragma mark - setCredential type cross-context persistence

static void test_credential_persistence(void) {
    printf("=== Credential Cross-Context Persistence ===\n");

    // Test if setCredential(type=0) on one context affects auth on another
    LAContext *setter = [[LAContext alloc] init];
    LAContext *checker = [[LAContext alloc] init];

    NSData *cred = [@"TestPassword123" dataUsingEncoding:NSUTF8StringEncoding];

    // Set on setter context
    BOOL setResult = [setter setCredential:cred type:0];
    printf("  Set on ctx1: %s\n", setResult ? "YES" : "NO");

    // Check on different context
    BOOL isSetOnOther = [checker isCredentialSet:0];
    printf("  isCredentialSet(0) on ctx2: %s\n", isSetOnOther ? "YES" : "NO");

    // Does type 0 map to application password (-1)?
    BOOL isAppPwd = [setter isCredentialSet:-1];
    printf("  isCredentialSet(-1) on ctx1: %s (after type=0 set)\n", isAppPwd ? "YES" : "NO");

    // Set application password, check type 0
    LAContext *ctx3 = [[LAContext alloc] init];
    BOOL r3 = [ctx3 setCredential:cred type:-1];
    printf("  setCredential(type=-1): %s\n", r3 ? "YES" : "NO");
    BOOL is0 = [ctx3 isCredentialSet:0];
    printf("  isCredentialSet(0) after type=-1 set: %s\n", is0 ? "YES" : "NO");

    printf("\n");
}

#pragma mark - setCoreCredential private method

static void test_core_credential(void) {
    printf("=== setCoreCredential (Private) ===\n");
    LAContext *ctx = [[LAContext alloc] init];

    // setCoreCredential:type:error: takes an NSData and type
    SEL coreSel = NSSelectorFromString(@"setCoreCredential:type:error:");
    if ([ctx respondsToSelector:coreSel]) {
        printf("  setCoreCredential:type:error: AVAILABLE\n");
        NSData *testData = [@"test" dataUsingEncoding:NSUTF8StringEncoding];
        NSError *error = nil;
        @try {
            // Types: try 0 (passcode), 1 (biometric), 3 (BANK/passcode?)
            for (int t = 0; t <= 5; t++) {
                error = nil;
                BOOL r = ((BOOL(*)(id, SEL, id, long long, NSError**))objc_msgSend)(
                    ctx, coreSel, testData, (long long)t, &error);
                printf("    setCoreCredential(4B, type=%d) = %s, error: %s\n",
                       t, r ? "YES" : "NO",
                       error ? [[error localizedDescription] UTF8String] : "none");
            }
        } @catch (NSException *e) {
            printf("    EXCEPTION: %s\n", [[e reason] UTF8String]);
        }
    } else {
        printf("  setCoreCredential:type:error: NOT available\n");
    }

    // coreCredentialOfType:error:
    SEL coreGetSel = NSSelectorFromString(@"coreCredentialOfType:error:");
    if ([ctx respondsToSelector:coreGetSel]) {
        printf("  coreCredentialOfType:error: AVAILABLE\n");
        for (int t = 0; t <= 5; t++) {
            NSError *error = nil;
            @try {
                id result = ((id(*)(id, SEL, long long, NSError**))objc_msgSend)(
                    ctx, coreGetSel, (long long)t, &error);
                printf("    coreCredentialOfType(%d) = %s, error: %s\n",
                       t, result ? [[result description] UTF8String] : "nil",
                       error ? [[error localizedDescription] UTF8String] : "none");
            } @catch (NSException *e) {
                printf("    EXCEPTION at type %d: %s\n", t, [[e reason] UTF8String]);
            }
        }
    } else {
        printf("  coreCredentialOfType:error: NOT available\n");
    }

    printf("\n");
}

#pragma mark - _checkCredentialRequiresExtractionEntitlements

static void test_extraction_entitlements(void) {
    printf("=== Credential Extraction Entitlement Check ===\n");
    LAContext *ctx = [[LAContext alloc] init];

    SEL checkSel = NSSelectorFromString(@"_checkCredentialRequiresExtractionEntitlements:");
    if ([ctx respondsToSelector:checkSel]) {
        printf("  _checkCredentialRequiresExtractionEntitlements: AVAILABLE\n");
        for (int t = -5; t <= 10; t++) {
            @try {
                BOOL requires = ((BOOL(*)(id, SEL, long long))objc_msgSend)(
                    ctx, checkSel, (long long)t);
                printf("    type %d: requires extraction entitlement = %s\n",
                       t, requires ? "YES" : "NO");
            } @catch (NSException *e) {
                printf("    type %d: EXCEPTION: %s\n", t, [[e reason] UTF8String]);
            }
        }
    } else {
        printf("  _checkCredentialRequiresExtractionEntitlements: NOT available\n");
    }

    printf("\n");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("LAContext Deep Credential Probe\n");
        printf("================================\n");
        printf("PID: %d, UID: %d, EUID: %d\n\n", getpid(), getuid(), geteuid());

        test_type0_credential();
        test_fingerprint_hash();
        test_credential_persistence();
        test_core_credential();
        test_extraction_entitlements();
        test_all_properties();
        test_acm_deep();
        test_coreauth_xpc();

        printf("=== Done ===\n");
    }
    return 0;
}
