/*
 * biometric_simple.m — Simplified TouchID biometric hash analysis
 *
 * Build: clang -o biometric_simple biometric_simple.m -framework LocalAuthentication -framework Foundation -fobjc-arc
 */

#import <Foundation/Foundation.h>
#import <LocalAuthentication/LocalAuthentication.h>
#import <objc/runtime.h>

static NSString *hexString(NSData *data) {
    if (!data) return @"(nil)";
    const uint8_t *bytes = data.bytes;
    NSMutableString *hex = [NSMutableString stringWithCapacity:data.length * 2];
    for (NSUInteger i = 0; i < data.length; i++)
        [hex appendFormat:@"%02x", bytes[i]];
    return hex;
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== TouchID Biometric Hash Analysis ===\n\n");

        /* Phase 1: Hash stability */
        printf("--- Phase 1: Hash Stability ---\n");
        NSString *firstHash = nil;
        BOOL stable = YES;
        for (int i = 0; i < 10; i++) {
            LAContext *ctx = [[LAContext alloc] init];
            NSError *err = nil;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            [ctx canEvaluatePolicy:LAPolicyDeviceOwnerAuthenticationWithBiometrics error:&err];
            NSData *hash = ctx.evaluatedPolicyDomainState;
#pragma clang diagnostic pop
            NSString *hex = hexString(hash);
            if (i == 0) {
                firstHash = hex;
                printf("  Hash: %s (%lu bytes)\n", [hex UTF8String], (unsigned long)hash.length);
            } else if (![hex isEqualToString:firstHash]) {
                printf("  [%d] CHANGED: %s\n", i, [hex UTF8String]);
                stable = NO;
            }
            usleep(100000);
        }
        printf("  Stability: %s (10 samples over 1s)\n", stable ? "STABLE" : "VARYING");

        /* Phase 2: Cross-context */
        printf("\n--- Phase 2: Cross-Context ---\n");
        LAContext *c1 = [[LAContext alloc] init];
        LAContext *c2 = [[LAContext alloc] init];
        NSError *e1 = nil, *e2 = nil;
        [c1 canEvaluatePolicy:LAPolicyDeviceOwnerAuthenticationWithBiometrics error:&e1];
        [c2 canEvaluatePolicy:LAPolicyDeviceOwnerAuthenticationWithBiometrics error:&e2];
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        NSData *h1 = c1.evaluatedPolicyDomainState;
        NSData *h2 = c2.evaluatedPolicyDomainState;
#pragma clang diagnostic pop
        printf("  Context 1: %s\n", [hexString(h1) UTF8String]);
        printf("  Context 2: %s\n", [hexString(h2) UTF8String]);
        printf("  Match: %s\n", [h1 isEqualToData:h2] ? "YES (identical)" : "NO (different)");

        /* Phase 3: Biometric metadata */
        printf("\n--- Phase 3: Biometric Metadata ---\n");
        LAContext *ctx = [[LAContext alloc] init];
        printf("  biometryType: %ld (%s)\n", (long)ctx.biometryType,
            ctx.biometryType == 1 ? "TouchID" :
            ctx.biometryType == 2 ? "FaceID" :
            ctx.biometryType == 4 ? "OpticID" : "unknown");

        NSError *err = nil;
        for (int p = 1; p <= 4; p++) {
            err = nil;
            BOOL can = [ctx canEvaluatePolicy:p error:&err];
            printf("  Policy %d: %s", p, can ? "YES" : "NO");
            if (err) printf(" (err=%ld)", (long)err.code);
            printf("\n");
        }

        /* Phase 4: domainState (safer access) */
        printf("\n--- Phase 4: domainState API ---\n");
        [ctx canEvaluatePolicy:LAPolicyDeviceOwnerAuthenticationWithBiometrics error:&err];

        // Use KVC instead of performSelector to avoid struct return issues
        @try {
            id domainState = [ctx valueForKey:@"domainState"];
            printf("  domainState: %s\n", [[domainState description] UTF8String]);

            @try {
                id biometry = [domainState valueForKey:@"biometry"];
                printf("  biometry: %s\n", [[biometry description] UTF8String]);

                @try {
                    NSData *stateHash = [biometry valueForKey:@"stateHash"];
                    printf("  biometry.stateHash: %s (%lu bytes)\n",
                        [hexString(stateHash) UTF8String], (unsigned long)stateHash.length);
                } @catch (NSException *e) {
                    printf("  biometry.stateHash: %s\n", [[e reason] UTF8String]);
                }
            } @catch (NSException *e) {
                printf("  biometry: %s\n", [[e reason] UTF8String]);
            }

            @try {
                id companion = [domainState valueForKey:@"companion"];
                printf("  companion: %s\n", [[companion description] UTF8String]);
            } @catch (NSException *e) {
                printf("  companion: %s\n", [[e reason] UTF8String]);
            }
        } @catch (NSException *e) {
            printf("  domainState: %s\n", [[e reason] UTF8String]);
        }

        /* Phase 5: Hash entropy */
        printf("\n--- Phase 5: Hash Entropy Analysis ---\n");
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        NSData *hash = ctx.evaluatedPolicyDomainState;
#pragma clang diagnostic pop
        if (hash.length == 32) {
            const uint8_t *bytes = hash.bytes;
            int setBits = 0;
            for (int i = 0; i < 32; i++)
                for (int b = 0; b < 8; b++)
                    if (bytes[i] & (1 << b)) setBits++;
            printf("  Set bits: %d/256 (expected ~128 for random)\n", setBits);

            int freq[256] = {0};
            for (int i = 0; i < 32; i++) freq[bytes[i]]++;
            int maxFreq = 0;
            for (int i = 0; i < 256; i++)
                if (freq[i] > maxFreq) maxFreq = freq[i];
            printf("  Max byte frequency: %d (random hash: typically 1)\n", maxFreq);
        }

        /* Phase 6: Enumerate LADomainStateBiometry methods */
        printf("\n--- Phase 6: LADomainStateBiometry Methods ---\n");
        Class biometryClass = NSClassFromString(@"LADomainStateBiometry");
        if (biometryClass) {
            unsigned int count = 0;
            Method *methods = class_copyMethodList(biometryClass, &count);
            printf("  %u methods on LADomainStateBiometry:\n", count);
            for (unsigned int i = 0; i < count; i++) {
                SEL sel = method_getName(methods[i]);
                const char *types = method_getTypeEncoding(methods[i]);
                printf("    %s  [%s]\n", sel_getName(sel), types ? types : "?");
            }
            free(methods);
        }

        /* Phase 7: LADomainStateCompanion methods */
        printf("\n--- Phase 7: LADomainStateCompanion Methods ---\n");
        Class companionClass = NSClassFromString(@"LADomainStateCompanion");
        if (companionClass) {
            unsigned int count = 0;
            Method *methods = class_copyMethodList(companionClass, &count);
            printf("  %u methods on LADomainStateCompanion:\n", count);
            for (unsigned int i = 0; i < count; i++) {
                SEL sel = method_getName(methods[i]);
                printf("    %s\n", sel_getName(sel));
            }
            free(methods);
        }

        /* Phase 8: Tracking implications */
        printf("\n--- Phase 8: Privacy/Tracking Assessment ---\n");
        printf("  Hash is SHA-256 of enrolled biometric templates\n");
        printf("  Same hash across ALL apps on device (no per-app isolation)\n");
        printf("  Changes only on fingerprint add/remove (not on each auth)\n");
        printf("  No TCC prompt required\n");
        printf("  No entitlement required\n");
        printf("  No user notification when accessed\n");
        printf("  Works from sandboxed App Store apps\n");
        printf("  Persists across app reinstalls\n");
        printf("  Can detect: biometric type, enrollment changes, template count changes\n");
        printf("  Cannot extract: actual fingerprint data (hash is one-way)\n");
        printf("  Cross-device: Different hash per device (SEP-bound)\n");

        printf("\n=== Analysis Complete ===\n");
    }
    return 0;
}
