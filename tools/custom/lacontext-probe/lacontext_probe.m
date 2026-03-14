// lacontext_probe.m — LAContext private credential API probe
// Tests which private methods are accessible from unprivileged process
// Build: clang -framework Foundation -framework LocalAuthentication -framework Security -fobjc-arc -o lacontext_probe lacontext_probe.m

#import <Foundation/Foundation.h>
#import <LocalAuthentication/LocalAuthentication.h>
#import <objc/runtime.h>
#import <objc/message.h>
#import <dlfcn.h>

// Forward declarations for private methods
@interface LAContext (Private)
- (id)credentialOfType:(int)type error:(NSError **)error;
- (BOOL)setCredential:(NSData *)credential type:(int)type;
- (NSData *)credentialEncodingSeed;
- (id)credentialsUUID;
@end

static void enumerate_lacontext_methods(void) {
    printf("=== LAContext Method Enumeration ===\n");
    unsigned int count = 0;
    Method *methods = class_copyMethodList([LAContext class], &count);
    printf("Total methods: %u\n", count);

    int credential_count = 0;
    int evaluate_count = 0;

    for (unsigned int i = 0; i < count; i++) {
        SEL sel = method_getName(methods[i]);
        const char *name = sel_getName(sel);
        const char *typeEncoding = method_getTypeEncoding(methods[i]);

        if (strstr(name, "credential") || strstr(name, "Credential") ||
            strstr(name, "password") || strstr(name, "Password")) {
            printf("  [CRED] %s  types:%s\n", name, typeEncoding ?: "?");
            credential_count++;
        } else if (strstr(name, "evaluate") || strstr(name, "Evaluate") ||
                   strstr(name, "authenticate") || strstr(name, "Authenticate")) {
            printf("  [AUTH] %s  types:%s\n", name, typeEncoding ?: "?");
            evaluate_count++;
        }
    }
    printf("Credential methods: %d, Auth methods: %d, Total: %u\n\n",
           credential_count, evaluate_count, count);
    free(methods);
}

static void enumerate_protocols(void) {
    printf("=== LAContext Protocol Conformance ===\n");
    unsigned int count = 0;
    Protocol * __unsafe_unretained *protocols = class_copyProtocolList([LAContext class], &count);
    for (unsigned int i = 0; i < count; i++) {
        printf("  Protocol: %s\n", protocol_getName(protocols[i]));
    }
    printf("Total protocols: %u\n\n", count);
    free(protocols);
}

static void test_credential_types(void) {
    printf("=== Credential Type Probing ===\n");
    LAContext *ctx = [[LAContext alloc] init];

    // Known credential types:
    // LACredentialTypeApplicationPassword = -1
    // LACredentialTypeSmartCardPIN = -3
    int types[] = {-3, -2, -1, 0, 1, 2, 3, 4, 5, 10, 100};
    int num_types = sizeof(types) / sizeof(types[0]);

    for (int i = 0; i < num_types; i++) {
        @try {
            BOOL isSet = [ctx isCredentialSet:types[i]];
            printf("  isCredentialSet(%d) = %s\n", types[i], isSet ? "YES" : "NO");
        } @catch (NSException *e) {
            printf("  isCredentialSet(%d) = EXCEPTION: %s\n", types[i],
                   [[e reason] UTF8String]);
        }
    }
    printf("\n");

    // Test setCredential with application password
    printf("=== setCredential Tests ===\n");
    NSData *testCred = [@"TestPassword123" dataUsingEncoding:NSUTF8StringEncoding];

    // LACredentialTypeApplicationPassword = -1
    @try {
        BOOL result = [ctx setCredential:testCred type:-1];
        printf("  setCredential(appPassword, type=-1) = %s\n", result ? "YES" : "NO");
    } @catch (NSException *e) {
        printf("  setCredential(appPassword, type=-1) = EXCEPTION: %s\n",
               [[e reason] UTF8String]);
    }

    // Try type 0 (passcode?)
    @try {
        BOOL result = [ctx setCredential:testCred type:0];
        printf("  setCredential(testData, type=0) = %s\n", result ? "YES" : "NO");
    } @catch (NSException *e) {
        printf("  setCredential(testData, type=0) = EXCEPTION: %s\n",
               [[e reason] UTF8String]);
    }

    // Try setting nil credential
    @try {
        BOOL result = [ctx setCredential:nil type:-1];
        printf("  setCredential(nil, type=-1) = %s\n", result ? "YES" : "NO");
    } @catch (NSException *e) {
        printf("  setCredential(nil, type=-1) = EXCEPTION: %s\n",
               [[e reason] UTF8String]);
    }

    printf("\n");
}

static void test_credential_retrieval(void) {
    printf("=== Credential Retrieval (Private API) ===\n");
    LAContext *ctx = [[LAContext alloc] init];

    // First set a credential
    NSData *testCred = [@"TestPassword123" dataUsingEncoding:NSUTF8StringEncoding];
    [ctx setCredential:testCred type:-1];

    // Try private credentialOfType:error:
    SEL credSel = NSSelectorFromString(@"credentialOfType:error:");
    if ([ctx respondsToSelector:credSel]) {
        NSError *error = nil;
        @try {
            NSData *retrieved = ((id(*)(id, SEL, int, NSError**))objc_msgSend)(
                ctx, credSel, -1, &error);
            if (retrieved) {
                printf("  credentialOfType(-1) = %lu bytes: %s\n",
                       (unsigned long)[retrieved length],
                       [[retrieved description] UTF8String]);
            } else {
                printf("  credentialOfType(-1) = nil, error: %s\n",
                       error ? [[error description] UTF8String] : "none");
            }
        } @catch (NSException *e) {
            printf("  credentialOfType(-1) = EXCEPTION: %s\n",
                   [[e reason] UTF8String]);
        }
    } else {
        printf("  credentialOfType:error: NOT available\n");
    }

    // Try credentialEncodingSeed
    SEL seedSel = NSSelectorFromString(@"credentialEncodingSeed");
    if ([ctx respondsToSelector:seedSel]) {
        @try {
            NSData *seed = ((id(*)(id, SEL))objc_msgSend)(ctx, seedSel);
            if (seed) {
                printf("  credentialEncodingSeed = %lu bytes\n", (unsigned long)[seed length]);
            } else {
                printf("  credentialEncodingSeed = nil\n");
            }
        } @catch (NSException *e) {
            printf("  credentialEncodingSeed = EXCEPTION: %s\n",
                   [[e reason] UTF8String]);
        }
    } else {
        printf("  credentialEncodingSeed NOT available\n");
    }

    // Try credentialsUUID
    SEL uuidSel = NSSelectorFromString(@"credentialsUUID");
    if ([ctx respondsToSelector:uuidSel]) {
        @try {
            id uuid = ((id(*)(id, SEL))objc_msgSend)(ctx, uuidSel);
            printf("  credentialsUUID = %s\n", uuid ? [[uuid description] UTF8String] : "nil");
        } @catch (NSException *e) {
            printf("  credentialsUUID = EXCEPTION: %s\n",
                   [[e reason] UTF8String]);
        }
    } else {
        printf("  credentialsUUID NOT available\n");
    }

    printf("\n");
}

static void test_policy_evaluation(void) {
    printf("=== Policy Evaluation (No UI) ===\n");
    LAContext *ctx = [[LAContext alloc] init];

    NSError *error = nil;
    int policies[] = {1, 2, 3, 4, 5, 6, 7, 8};
    const char *policyNames[] = {
        "BiometricsOnly", "DeviceOwner", "BiometricsOrWatch", "WatchOnly",
        "Unknown5", "Unknown6", "Unknown7", "Unknown8"
    };

    for (int i = 0; i < 8; i++) {
        error = nil;
        BOOL can = [ctx canEvaluatePolicy:policies[i] error:&error];
        if (can) {
            printf("  canEvaluatePolicy(%d/%s) = YES\n", policies[i], policyNames[i]);
        } else {
            printf("  canEvaluatePolicy(%d/%s) = NO -- %ld: %s\n",
                   policies[i], policyNames[i],
                   (long)error.code, [[error localizedDescription] UTF8String]);
        }
    }
    printf("\n");
}

static void test_private_evaluate_methods(void) {
    printf("=== Private Evaluation Methods ===\n");
    LAContext *ctx = [[LAContext alloc] init];

    // Test evaluatePolicy:options:error: (private variant with options dict)
    SEL evalOptSel = NSSelectorFromString(@"evaluatePolicy:options:error:");
    if ([ctx respondsToSelector:evalOptSel]) {
        printf("  evaluatePolicy:options:error: AVAILABLE\n");
        NSError *error = nil;
        @try {
            NSDictionary *opts = @{};
            BOOL result = ((BOOL(*)(id, SEL, int, id, NSError**))objc_msgSend)(
                ctx, evalOptSel, 2, opts, &error);
            printf("    result = %s, error: %s\n",
                   result ? "YES" : "NO",
                   error ? [[error description] UTF8String] : "none");
        } @catch (NSException *e) {
            printf("    EXCEPTION: %s\n", [[e reason] UTF8String]);
        }
    } else {
        printf("  evaluatePolicy:options:error: NOT available\n");
    }

    // Test evaluateAccessControl:aksOperation:options:error:
    SEL evalACLSel = NSSelectorFromString(@"evaluateAccessControl:aksOperation:options:error:");
    printf("  evaluateAccessControl:aksOperation:options:error: %s\n",
           [ctx respondsToSelector:evalACLSel] ? "AVAILABLE" : "NOT available");

    // Test checkCredentialSatisfied:policy:reply:
    SEL checkSel = NSSelectorFromString(@"checkCredentialSatisfied:policy:reply:");
    printf("  checkCredentialSatisfied:policy:reply: %s\n",
           [ctx respondsToSelector:checkSel] ? "AVAILABLE" : "NOT available");

    printf("\n");
}

static void test_xpc_connection(void) {
    printf("=== CoreAuthentication XPC Connection Test ===\n");

    const char *services[] = {
        "com.apple.CoreAuthentication.daemon",
        "com.apple.CoreAuthentication.daemon.libxpc",
        "com.apple.LocalAuthentication.appassword",
        "com.apple.LocalAuthentication.aptouchid",
        "com.apple.LocalAuthentication.apd",
    };

    for (int i = 0; i < 5; i++) {
        xpc_connection_t conn = xpc_connection_create_mach_service(
            services[i], NULL, 0);
        if (conn) {
            xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
            xpc_connection_resume(conn);

            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "operation", "ping");

            xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
            if (reply) {
                xpc_type_t type = xpc_get_type(reply);
                if (type == XPC_TYPE_DICTIONARY) {
                    printf("  %s: DICT reply\n", services[i]);
                    xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
                        printf("    key: %s = %s\n", key, xpc_copy_description(value));
                        return true;
                    });
                } else if (type == XPC_TYPE_ERROR) {
                    if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                        printf("  %s: INTERRUPTED (rejected)\n", services[i]);
                    } else if (reply == XPC_ERROR_CONNECTION_INVALID) {
                        printf("  %s: INVALID\n", services[i]);
                    } else {
                        printf("  %s: ERROR\n", services[i]);
                    }
                } else {
                    printf("  %s: other reply type\n", services[i]);
                }
            }
            xpc_connection_cancel(conn);
        } else {
            printf("  %s: FAILED to create\n", services[i]);
        }
    }
    printf("\n");
}

static void test_biometric_info(void) {
    printf("=== Biometric Information Disclosure ===\n");
    LAContext *ctx = [[LAContext alloc] init];

    printf("  biometryType: %ld\n", (long)ctx.biometryType);
    const char *bioNames[] = {"None", "TouchID", "FaceID", "Unknown3", "OpticID"};
    int bioIdx = (int)ctx.biometryType;
    if (bioIdx >= 0 && bioIdx <= 4) {
        printf("  biometryType name: %s\n", bioNames[bioIdx]);
    }

    NSError *error = nil;
    BOOL canBio = [ctx canEvaluatePolicy:1 error:&error];
    printf("  biometrics enrolled: %s\n", canBio ? "YES" : "NO");
    if (!canBio) {
        printf("    error: %ld -- %s\n", (long)error.code,
               [[error localizedDescription] UTF8String]);
    }

    // evaluatedPolicyDomainState -- fingerprint template hash
    NSData *domainState = ctx.evaluatedPolicyDomainState;
    if (domainState) {
        printf("  evaluatedPolicyDomainState: %lu bytes -- ", (unsigned long)[domainState length]);
        const uint8_t *bytes = [domainState bytes];
        for (NSUInteger j = 0; j < MIN([domainState length], 32); j++) {
            printf("%02x", bytes[j]);
        }
        printf("\n");
    } else {
        printf("  evaluatedPolicyDomainState: nil (no biometric enrolled or not evaluated)\n");
    }

    // Private: maxBiometryFailures
    SEL maxFailSel = NSSelectorFromString(@"maxBiometryFailures");
    if ([ctx respondsToSelector:maxFailSel]) {
        NSNumber *maxFail = ((id(*)(id, SEL))objc_msgSend)(ctx, maxFailSel);
        printf("  maxBiometryFailures: %s\n", maxFail ? [[maxFail description] UTF8String] : "nil");
    }

    // interactionNotAllowed
    ctx.interactionNotAllowed = YES;
    error = nil;
    canBio = [ctx canEvaluatePolicy:2 error:&error];
    printf("  canEvaluatePolicy(DeviceOwner, noUI) = %s, error: %s\n",
           canBio ? "YES" : "NO",
           error ? [[error localizedDescription] UTF8String] : "none");

    printf("\n");
}

static void test_acm_context(void) {
    printf("=== ACM (Access Control Manager) Context ===\n");

    typedef int (*ACMContextCreateFunc)(uint64_t *ctx);
    ACMContextCreateFunc ACMContextCreate = dlsym(RTLD_DEFAULT, "ACMContextCreate");
    if (ACMContextCreate) {
        uint64_t acmCtx = 0;
        int ret = ACMContextCreate(&acmCtx);
        printf("  ACMContextCreate: ret=%d, ctx=0x%llx\n", ret, acmCtx);

        if (ret == 0 && acmCtx) {
            typedef int (*ACMContextContainsCredentialTypeFunc)(uint64_t ctx, int type, int *result);
            ACMContextContainsCredentialTypeFunc containsCred =
                dlsym(RTLD_DEFAULT, "ACMContextContainsCredentialType");
            if (containsCred) {
                int types[] = {0, 1, 2, 3, 4, 5};
                for (int i = 0; i < 6; i++) {
                    int result = -1;
                    int r = containsCred(acmCtx, types[i], &result);
                    printf("  ACMContextContainsCredentialType(%d) = ret:%d, result:%d\n",
                           types[i], r, result);
                }
            }

            typedef int (*ACMContextVerifyPolicyFunc)(uint64_t ctx, int policy);
            ACMContextVerifyPolicyFunc verifyPolicy =
                dlsym(RTLD_DEFAULT, "ACMContextVerifyPolicy");
            if (verifyPolicy) {
                for (int p = 0; p < 5; p++) {
                    int r = verifyPolicy(acmCtx, p);
                    printf("  ACMContextVerifyPolicy(%d) = %d\n", p, r);
                }
            }

            typedef int (*ACMContextDeleteFunc)(uint64_t ctx, int flags);
            ACMContextDeleteFunc ACMContextDelete =
                dlsym(RTLD_DEFAULT, "ACMContextDelete");
            if (ACMContextDelete) {
                ACMContextDelete(acmCtx, 0);
            }
        }
    } else {
        printf("  ACMContextCreate: NOT found in runtime\n");
    }

    printf("\n");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("LAContext Private Credential API Probe\n");
        printf("======================================\n");
        printf("PID: %d, UID: %d, EUID: %d\n\n", getpid(), getuid(), geteuid());

        enumerate_lacontext_methods();
        enumerate_protocols();
        test_credential_types();
        test_credential_retrieval();
        test_biometric_info();
        test_policy_evaluation();
        test_private_evaluate_methods();
        test_xpc_connection();
        test_acm_context();

        printf("=== Done ===\n");
    }
    return 0;
}
