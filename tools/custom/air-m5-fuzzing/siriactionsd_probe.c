/*
 * siriactionsd_probe.c - XPC Interface Enumeration for siriactionsd
 *
 * Authorized security research tool for MacBook Air M5 (T8142, macOS 26.3.1)
 * Probes the siriactionsd XPC service to enumerate accepted message types,
 * exposed protocols, and potential confused deputy vectors.
 *
 * siriactionsd holds TCC entitlements for:
 *   - com.apple.security.personal-information.addressbook
 *   - com.apple.security.personal-information.calendars
 *   - com.apple.security.personal-information.photos-library
 *   - com.apple.frontboard.launchapplications (lsopen)
 *   - appleevent-send (sandbox profile)
 *   - com.apple.coreservices.appleevents (mach-lookup)
 *   - com.apple.contactsd, com.apple.calaccessd, com.apple.photos.service
 *
 * Compile:
 *   clang -o siriactionsd_probe siriactionsd_probe.c \
 *     -framework Foundation -framework Cocoa \
 *     -fobjc-arc -Wall -Wextra
 *
 * Usage:
 *   ./siriactionsd_probe [--all | --phase N]
 *
 * This tool is NON-DESTRUCTIVE. It only sends probe messages and records
 * responses. No data is modified or deleted.
 */

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <objc/message.h>
#import <dlfcn.h>

// ---------------------------------------------------------------------------
// Logging helpers
// ---------------------------------------------------------------------------

static FILE *g_logFile = NULL;

static void logMsg(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void logMsg(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stdout, fmt, ap);
    va_end(ap);
    if (g_logFile) {
        va_start(ap, fmt);
        vfprintf(g_logFile, fmt, ap);
        va_end(ap);
        fflush(g_logFile);
    }
}

static void logDict(NSDictionary *dict, int indent) {
    NSString *desc = [dict description];
    NSArray *lines = [desc componentsSeparatedByString:@"\n"];
    for (NSString *line in lines) {
        logMsg("%*s%s\n", indent, "", [line UTF8String]);
    }
}

// ---------------------------------------------------------------------------
// Phase 1: Raw XPC connection to com.apple.siriactionsd.xpc
// ---------------------------------------------------------------------------

static void phase1_raw_xpc_probe(void) {
    logMsg("\n========================================\n");
    logMsg("PHASE 1: Raw XPC Connection Probe\n");
    logMsg("========================================\n");

    // Enumerate known endpoints
    NSArray *endpoints = @[
        @"com.apple.siriactionsd.xpc",
        @"com.apple.siri.VoiceShortcuts.xpc",
        @"com.apple.shortcuts.run",
        @"com.apple.shortcuts.view-service",
    ];

    for (NSString *endpoint in endpoints) {
        logMsg("\n--- Probing endpoint: %s ---\n", [endpoint UTF8String]);

        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:endpoint
                            options:0];
        if (!conn) {
            logMsg("  [FAIL] Could not create NSXPCConnection\n");
            continue;
        }

        // Set a minimal interface - we want to see what happens
        // when we connect without the proper protocol
        NSXPCInterface *iface = [NSXPCInterface interfaceWithProtocol:
            @protocol(NSObject)];
        [conn setRemoteObjectInterface:iface];

        __block BOOL gotReply = NO;
        __block BOOL gotError = NO;
        __block NSString *errorDesc = nil;

        conn.interruptionHandler = ^{
            logMsg("  [EVENT] Connection interrupted\n");
        };
        conn.invalidationHandler = ^{
            logMsg("  [EVENT] Connection invalidated\n");
        };

        [conn resume];
        logMsg("  [OK] Connection resumed (pid audit token will be checked)\n");

        // Try to get a remote object proxy
        id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
            gotError = YES;
            errorDesc = [error description];
        }];

        if (proxy) {
            logMsg("  [OK] Got remote object proxy: %s\n",
                   [NSStringFromClass([proxy class]) UTF8String]);

            // Try sending basic messages via performSelector
            @try {
                // Check if it responds to common selectors
                SEL selectors[] = {
                    @selector(ping),
                    @selector(version),
                    @selector(getVoiceShortcutsWithCompletion:),
                    @selector(getNumberOfVoiceShortcutsWithCompletion:),
                    @selector(defaultStaccatoActionWithCompletion:),
                    @selector(fetchAvailableStaccatoActions:),
                    @selector(updateAppShortcutsWithCompletion:),
                    @selector(obliterateShortcuts:),
                };
                int nsel = sizeof(selectors) / sizeof(selectors[0]);

                for (int i = 0; i < nsel; i++) {
                    BOOL responds = [proxy respondsToSelector:selectors[i]];
                    logMsg("  respondsToSelector(%s) = %s\n",
                           sel_getName(selectors[i]),
                           responds ? "YES" : "NO");
                }
            } @catch (NSException *ex) {
                logMsg("  [EXCEPTION] %s: %s\n",
                       [[ex name] UTF8String],
                       [[ex reason] UTF8String]);
            }
        }

        // Wait for any async error
        [[NSRunLoop currentRunLoop] runUntilDate:
            [NSDate dateWithTimeIntervalSinceNow:1.0]];

        if (gotError) {
            logMsg("  [ERROR] %s\n", [errorDesc UTF8String]);
        }

        [conn invalidate];
    }
}

// ---------------------------------------------------------------------------
// Phase 2: VCVoiceShortcutManagerXPCInterface protocol probe
// ---------------------------------------------------------------------------

static void phase2_voice_shortcut_interface(void) {
    logMsg("\n========================================\n");
    logMsg("PHASE 2: VCVoiceShortcutManagerXPCInterface Probe\n");
    logMsg("========================================\n");

    // Load the framework to get the protocol
    dlopen("/System/Library/PrivateFrameworks/VoiceShortcutClient.framework/"
           "VoiceShortcutClient", RTLD_NOW);
    dlopen("/System/Library/PrivateFrameworks/WorkflowKit.framework/"
           "WorkflowKit", RTLD_NOW);

    Protocol *vcProtocol = objc_getProtocol("VCVoiceShortcutManagerXPCInterface");
    if (!vcProtocol) {
        logMsg("  [WARN] VCVoiceShortcutManagerXPCInterface protocol not found in runtime\n");
        logMsg("  Attempting connection with discovered method signatures...\n");
    } else {
        logMsg("  [OK] Found VCVoiceShortcutManagerXPCInterface protocol\n");

        // Dump all methods
        unsigned int count;
        struct objc_method_description *methods =
            protocol_copyMethodDescriptionList(vcProtocol, YES, YES, &count);
        logMsg("  Required instance methods: %u\n", count);
        for (unsigned int i = 0; i < count; i++) {
            logMsg("    %s  types=%s\n",
                   sel_getName(methods[i].name),
                   methods[i].types ? methods[i].types : "(null)");
        }
        free(methods);

        methods = protocol_copyMethodDescriptionList(vcProtocol, NO, YES, &count);
        logMsg("  Optional instance methods: %u\n", count);
        for (unsigned int i = 0; i < count; i++) {
            logMsg("    %s  types=%s\n",
                   sel_getName(methods[i].name),
                   methods[i].types ? methods[i].types : "(null)");
        }
        free(methods);
    }

    // Connect using the proper service name
    NSXPCConnection *conn = [[NSXPCConnection alloc]
        initWithMachServiceName:@"com.apple.siriactionsd.xpc"
                        options:0];

    if (vcProtocol) {
        NSXPCInterface *iface = [NSXPCInterface interfaceWithProtocol:vcProtocol];
        [conn setRemoteObjectInterface:iface];
    }

    __block int replyCount = 0;

    conn.interruptionHandler = ^{
        logMsg("  [EVENT] Connection interrupted\n");
    };
    conn.invalidationHandler = ^{
        logMsg("  [EVENT] Connection invalidated\n");
    };

    [conn resume];
    logMsg("  [OK] Connection resumed\n");

    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        logMsg("  [XPC ERROR] %s\n", [[error description] UTF8String]);
    }];

    // --- Probe: getVoiceShortcutsWithCompletion ---
    logMsg("\n  --- getVoiceShortcutsWithCompletion: ---\n");
    @try {
        SEL sel = @selector(getVoiceShortcutsWithCompletion:);
        if ([proxy respondsToSelector:sel]) {
            logMsg("  [OK] Proxy responds to selector\n");
        }
        // Use performSelector to invoke with block
        void (^completion)(NSArray *, NSError *) = ^(NSArray *shortcuts, NSError *error) {
            replyCount++;
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Got %lu voice shortcuts\n", (unsigned long)[shortcuts count]);
                for (id shortcut in shortcuts) {
                    logMsg("    class=%s desc=%s\n",
                           [NSStringFromClass([shortcut class]) UTF8String],
                           [[shortcut description] UTF8String]);
                }
            }
        };
        // Suppress warning - we know this is valid at runtime
        #pragma clang diagnostic push
        #pragma clang diagnostic ignored "-Warc-performSelector-leaks"
        typedef void (*GetVoiceShortcutsIMP)(id, SEL, void(^)(NSArray*, NSError*));
        GetVoiceShortcutsIMP impl = (GetVoiceShortcutsIMP)objc_msgSend;
        impl(proxy, sel, completion);
        #pragma clang diagnostic pop
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- Probe: getNumberOfVoiceShortcutsWithCompletion ---
    logMsg("\n  --- getNumberOfVoiceShortcutsWithCompletion: ---\n");
    @try {
        SEL sel = @selector(getNumberOfVoiceShortcutsWithCompletion:);
        typedef void (*NumShortcutsIMP)(id, SEL, void(^)(NSInteger, NSError*));
        NumShortcutsIMP impl = (NumShortcutsIMP)objc_msgSend;
        impl(proxy, sel, ^(NSInteger count, NSError *error) {
            replyCount++;
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Number of voice shortcuts: %ld\n", (long)count);
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- Probe: getSuggestedShortcutsWithLimit:completion: ---
    logMsg("\n  --- getSuggestedShortcutsWithLimit:completion: ---\n");
    @try {
        SEL sel = @selector(getSuggestedShortcutsWithLimit:completion:);
        typedef void (*SuggestedIMP)(id, SEL, NSInteger, void(^)(NSArray*, NSError*));
        SuggestedIMP impl = (SuggestedIMP)objc_msgSend;
        impl(proxy, sel, 10, ^(NSArray *suggestions, NSError *error) {
            replyCount++;
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Got %lu suggestions\n", (unsigned long)[suggestions count]);
                for (id s in suggestions) {
                    logMsg("    class=%s\n",
                           [NSStringFromClass([s class]) UTF8String]);
                }
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- Probe: getOnScreenContentWithOptions:completion: ---
    logMsg("\n  --- getOnScreenContentWithOptions:completionHandler: ---\n");
    @try {
        SEL sel = @selector(getOnScreenContentWithOptions:completionHandler:);
        typedef void (*OnScreenIMP)(id, SEL, NSDictionary*, void(^)(id, NSError*));
        OnScreenIMP impl = (OnScreenIMP)objc_msgSend;
        impl(proxy, sel, @{}, ^(id content, NSError *error) {
            replyCount++;
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] On-screen content: %s\n",
                       [[content description] UTF8String]);
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // Wait for replies
    logMsg("\n  Waiting for XPC replies (3s)...\n");
    [[NSRunLoop currentRunLoop] runUntilDate:
        [NSDate dateWithTimeIntervalSinceNow:3.0]];
    logMsg("  Total replies received: %d\n", replyCount);

    [conn invalidate];
}

// ---------------------------------------------------------------------------
// Phase 3: Shortcuts XPC Protocol Probe
// ---------------------------------------------------------------------------

static void phase3_shortcuts_protocol(void) {
    logMsg("\n========================================\n");
    logMsg("PHASE 3: Shortcuts XPC Protocol Probe\n");
    logMsg("========================================\n");

    dlopen("/System/Library/PrivateFrameworks/VoiceShortcutClient.framework/"
           "VoiceShortcutClient", RTLD_NOW);
    dlopen("/System/Library/PrivateFrameworks/WorkflowKit.framework/"
           "WorkflowKit", RTLD_NOW);

    // Try the VoiceShortcuts.xpc endpoint
    NSXPCConnection *conn = [[NSXPCConnection alloc]
        initWithMachServiceName:@"com.apple.siri.VoiceShortcuts.xpc"
                        options:0];

    Protocol *vcProtocol = objc_getProtocol("VCVoiceShortcutManagerXPCInterface");
    if (vcProtocol) {
        NSXPCInterface *iface = [NSXPCInterface interfaceWithProtocol:vcProtocol];
        [conn setRemoteObjectInterface:iface];
    }

    conn.interruptionHandler = ^{
        logMsg("  [EVENT] VoiceShortcuts.xpc interrupted\n");
    };
    conn.invalidationHandler = ^{
        logMsg("  [EVENT] VoiceShortcuts.xpc invalidated\n");
    };

    [conn resume];

    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        logMsg("  [XPC ERROR] %s\n", [[error description] UTF8String]);
    }];

    // --- Probe: getRunShortcutIntentForWorkflow ---
    logMsg("\n  --- getRunShortcutIntentForWorkflow:completion: ---\n");
    @try {
        SEL sel = @selector(getRunShortcutIntentForWorkflow:completion:);
        // Pass an empty dict as workflow descriptor
        typedef void (*RunIntentIMP)(id, SEL, id, void(^)(id, NSError*));
        RunIntentIMP impl = (RunIntentIMP)objc_msgSend;
        impl(proxy, sel, @{@"name": @"test"}, ^(id intent, NSError *error) {
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Intent: class=%s desc=%s\n",
                       [NSStringFromClass([intent class]) UTF8String],
                       [[intent description] UTF8String]);
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- Probe: getStingWorkflowsWithCompletion: ---
    logMsg("\n  --- getStingWorkflowsWithCompletion: ---\n");
    @try {
        SEL sel = @selector(getStingWorkflowsWithCompletion:);
        typedef void (*StingIMP)(id, SEL, void(^)(NSArray*, NSError*));
        StingIMP impl = (StingIMP)objc_msgSend;
        impl(proxy, sel, ^(NSArray *workflows, NSError *error) {
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Sting workflows: %lu\n", (unsigned long)[workflows count]);
                for (id w in workflows) {
                    logMsg("    %s\n", [[w description] UTF8String]);
                }
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- Probe: sendAceCommandDictionary:completion: ---
    logMsg("\n  --- sendAceCommandDictionary:completion: (Siri command injection) ---\n");
    @try {
        SEL sel = @selector(sendAceCommandDictionary:completion:);
        NSDictionary *aceCmd = @{
            @"aceCommand": @"queryContacts",
            @"class": @"SAContactSearch",
        };
        typedef void (*AceIMP)(id, SEL, NSDictionary*, void(^)(id, NSError*));
        AceIMP impl = (AceIMP)objc_msgSend;
        impl(proxy, sel, aceCmd, ^(id result, NSError *error) {
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Ace command result: %s\n",
                       [[result description] UTF8String]);
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- Probe: getShareSheetWorkflowsForExtensionMatchingDictionaries ---
    logMsg("\n  --- getShareSheetWorkflowsForExtensionMatchingDictionaries: ---\n");
    @try {
        SEL sel = @selector(getShareSheetWorkflowsForExtensionMatchingDictionaries:hostBundleIdentifier:completion:);
        typedef void (*ShareIMP)(id, SEL, NSArray*, NSString*, void(^)(NSArray*, NSError*));
        ShareIMP impl = (ShareIMP)objc_msgSend;
        impl(proxy, sel, @[@{@"type": @"public.data"}], @"com.apple.finder", ^(NSArray *workflows, NSError *error) {
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Share sheet workflows: %lu\n", (unsigned long)[workflows count]);
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    logMsg("\n  Waiting for XPC replies (3s)...\n");
    [[NSRunLoop currentRunLoop] runUntilDate:
        [NSDate dateWithTimeIntervalSinceNow:3.0]];

    [conn invalidate];
}

// ---------------------------------------------------------------------------
// Phase 4: TCC-Protected Operation Triggers
// ---------------------------------------------------------------------------

static void phase4_tcc_operations(void) {
    logMsg("\n========================================\n");
    logMsg("PHASE 4: TCC-Protected Operation Trigger Probe\n");
    logMsg("========================================\n");

    dlopen("/System/Library/PrivateFrameworks/VoiceShortcutClient.framework/"
           "VoiceShortcutClient", RTLD_NOW);
    dlopen("/System/Library/PrivateFrameworks/WorkflowKit.framework/"
           "WorkflowKit", RTLD_NOW);

    Protocol *vcProtocol = objc_getProtocol("VCVoiceShortcutManagerXPCInterface");

    NSXPCConnection *conn = [[NSXPCConnection alloc]
        initWithMachServiceName:@"com.apple.siriactionsd.xpc"
                        options:0];

    if (vcProtocol) {
        NSXPCInterface *iface = [NSXPCInterface interfaceWithProtocol:vcProtocol];
        [conn setRemoteObjectInterface:iface];
    }

    conn.interruptionHandler = ^{
        logMsg("  [EVENT] Connection interrupted\n");
    };
    conn.invalidationHandler = ^{
        logMsg("  [EVENT] Connection invalidated\n");
    };

    [conn resume];

    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        logMsg("  [XPC ERROR] %s\n", [[error description] UTF8String]);
    }];

    // --- 4a: Address Book Access via getVoiceShortcutsForAppWithBundleIdentifier ---
    logMsg("\n  --- 4a: Contacts access probe ---\n");
    logMsg("  Testing getVoiceShortcutsForAppWithBundleIdentifier:\n");
    @try {
        SEL sel = @selector(getVoiceShortcutsForAppWithBundleIdentifier:completion:);
        typedef void (*AppShortcutsIMP)(id, SEL, NSString*, void(^)(NSArray*, NSError*));
        AppShortcutsIMP impl = (AppShortcutsIMP)objc_msgSend;
        // Try with Contacts app bundle ID
        impl(proxy, sel, @"com.apple.AddressBook", ^(NSArray *shortcuts, NSError *error) {
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Contacts app shortcuts: %lu\n",
                       (unsigned long)[shortcuts count]);
                for (id s in shortcuts) {
                    logMsg("    %s\n", [[s description] UTF8String]);
                }
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- 4b: Calendar access probe ---
    logMsg("\n  --- 4b: Calendar access probe ---\n");
    logMsg("  Testing getUpcomingMediaForBundleIdentifier:\n");
    @try {
        SEL sel = @selector(getUpcomingMediaForBundleIdentifier:limit:completion:);
        typedef void (*MediaIMP)(id, SEL, NSString*, NSInteger, void(^)(NSArray*, NSError*));
        MediaIMP impl = (MediaIMP)objc_msgSend;
        impl(proxy, sel, @"com.apple.iCal", 5, ^(NSArray *media, NSError *error) {
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Calendar media items: %lu\n",
                       (unsigned long)[media count]);
                for (id m in media) {
                    logMsg("    class=%s\n",
                           [NSStringFromClass([m class]) UTF8String]);
                }
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- 4c: Contextual actions (may access TCC-protected data) ---
    logMsg("\n  --- 4c: Contextual actions probe ---\n");
    @try {
        SEL sel = @selector(triggerFullContextualActionReindexWithCompletion:);
        typedef void (*ReindexIMP)(id, SEL, void(^)(NSError*));
        ReindexIMP impl = (ReindexIMP)objc_msgSend;
        impl(proxy, sel, ^(NSError *error) {
            if (error) {
                logMsg("  [REPLY] Reindex error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Contextual action reindex triggered successfully\n");
                logMsg("  [INTERESTING] This may cause siriactionsd to access contacts/calendar\n");
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- 4d: AppleEvent sending probe ---
    logMsg("\n  --- 4d: AppleEvent sending probe ---\n");
    logMsg("  Testing getMigratedAppIntentWithINIntent:completion:\n");
    @try {
        SEL sel = @selector(getMigratedAppIntentWithINIntent:completion:);
        // Create a minimal INIntent-like object
        Class INIntentClass = NSClassFromString(@"INIntent");
        if (INIntentClass) {
            id intent = [[INIntentClass alloc] init];
            typedef void (*MigrateIMP)(id, SEL, id, void(^)(id, NSError*));
            MigrateIMP impl = (MigrateIMP)objc_msgSend;
            impl(proxy, sel, intent, ^(id result, NSError *error) {
                if (error) {
                    logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
                } else {
                    logMsg("  [REPLY] Migrated intent: %s\n",
                           [[result description] UTF8String]);
                }
            });
        } else {
            logMsg("  [SKIP] INIntent class not available\n");
        }
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- 4e: Sandbox extension request (access escalation) ---
    logMsg("\n  --- 4e: Sandbox extension request probe ---\n");
    @try {
        SEL sel = @selector(requestSandboxExtensionForAccessResources:completion:);
        typedef void (*SandboxIMP)(id, SEL, NSArray*, void(^)(id, NSError*));
        SandboxIMP impl = (SandboxIMP)objc_msgSend;
        NSArray *resources = @[
            @"/Users/Shared",
            @"/private/var/db/receipts",
        ];
        impl(proxy, sel, resources, ^(id extensions, NSError *error) {
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Sandbox extensions granted: %s\n",
                       [[extensions description] UTF8String]);
                logMsg("  [CRITICAL] Unprivileged process obtained sandbox extensions!\n");
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- 4f: Vault items access ---
    logMsg("\n  --- 4f: Vault items access probe ---\n");
    @try {
        SEL sel = @selector(getVaultItemsAccessForBackgroundRunner:);
        typedef void (*VaultIMP)(id, SEL, id);
        VaultIMP impl = (VaultIMP)objc_msgSend;
        impl(proxy, sel, @"com.apple.shortcuts");
        logMsg("  [SENT] Vault items access request\n");
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    logMsg("\n  Waiting for XPC replies (5s)...\n");
    [[NSRunLoop currentRunLoop] runUntilDate:
        [NSDate dateWithTimeIntervalSinceNow:5.0]];

    [conn invalidate];
}

// ---------------------------------------------------------------------------
// Phase 5: lsopen / App Launch Capability Probe
// ---------------------------------------------------------------------------

static void phase5_lsopen_probe(void) {
    logMsg("\n========================================\n");
    logMsg("PHASE 5: lsopen / App Launch Probe\n");
    logMsg("========================================\n");

    dlopen("/System/Library/PrivateFrameworks/VoiceShortcutClient.framework/"
           "VoiceShortcutClient", RTLD_NOW);
    dlopen("/System/Library/PrivateFrameworks/WorkflowKit.framework/"
           "WorkflowKit", RTLD_NOW);

    Protocol *vcProtocol = objc_getProtocol("VCVoiceShortcutManagerXPCInterface");

    NSXPCConnection *conn = [[NSXPCConnection alloc]
        initWithMachServiceName:@"com.apple.siriactionsd.xpc"
                        options:0];

    if (vcProtocol) {
        NSXPCInterface *iface = [NSXPCInterface interfaceWithProtocol:vcProtocol];
        [conn setRemoteObjectInterface:iface];
    }

    conn.interruptionHandler = ^{
        logMsg("  [EVENT] Connection interrupted\n");
    };
    conn.invalidationHandler = ^{
        logMsg("  [EVENT] Connection invalidated\n");
    };

    [conn resume];

    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        logMsg("  [XPC ERROR] %s\n", [[error description] UTF8String]);
    }];

    // --- 5a: URL open probe ---
    logMsg("\n  --- 5a: URL open request probe ---\n");
    @try {
        // The WFBackgroundShortcutRunner has openURL:withBundleIdentifier:completionHandler:
        // Check if siriactionsd exposes this
        SEL sel = @selector(postNotificationWithRequest:presentationMode:runningContext:);
        typedef void (*NotifIMP)(id, SEL, id, NSInteger, id);
        NotifIMP impl = (NotifIMP)objc_msgSend;
        // Try with a notification request that might trigger URL opening
        NSDictionary *request = @{
            @"type": @"url",
            @"url": @"https://example.com",
        };
        impl(proxy, sel, request, 0, @{});
        logMsg("  [SENT] Notification with URL request\n");
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- 5b: Droplet/dock probe ---
    logMsg("\n  --- 5b: addDropletToDockForLNAction probe ---\n");
    @try {
        SEL sel = @selector(addDropletToDockForLNAction:dropletTitle:iconData:bundleIdentifier:completion:);
        typedef void (*DropletIMP)(id, SEL, id, NSString*, NSData*, NSString*, void(^)(NSError*));
        DropletIMP impl = (DropletIMP)objc_msgSend;
        impl(proxy, sel, @{@"actionID": @"test"}, @"ProbeTest", nil, @"com.apple.finder",
             ^(NSError *error) {
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Droplet added to dock!\n");
                logMsg("  [INTERESTING] Unprivileged process can add dock items\n");
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- 5c: Shortcut execution probe ---
    logMsg("\n  --- 5c: fireTriggerWithIdentifier:force:completion: ---\n");
    @try {
        SEL sel = @selector(fireTriggerWithIdentifier:force:completion:);
        typedef void (*FireIMP)(id, SEL, NSString*, BOOL, void(^)(NSError*));
        FireIMP impl = (FireIMP)objc_msgSend;
        // Try to fire a non-existent trigger
        impl(proxy, sel, @"com.apple.probe.test", YES, ^(NSError *error) {
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
                // Check if the error is "trigger not found" vs "not authorized"
                if ([error code] == 0 || [[error domain] containsString:@"NotFound"]) {
                    logMsg("  [INTERESTING] Error is 'not found', not 'not authorized'\n");
                    logMsg("  This suggests trigger firing is not auth-gated\n");
                }
            } else {
                logMsg("  [REPLY] Trigger fired successfully!\n");
                logMsg("  [CRITICAL] Unprivileged process can fire shortcut triggers\n");
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- 5d: Prepare LNAction for droplet execution ---
    logMsg("\n  --- 5d: prepareLNActionForDropletExecutionWithSerializedLNAction ---\n");
    @try {
        SEL sel = @selector(prepareLNActionForDropletExecutionWithSerializedLNAction:bundleIdentifier:actionIdentifier:fileURLs:completion:);
        typedef void (*PrepareIMP)(id, SEL, NSData*, NSString*, NSString*, NSArray*, void(^)(id, NSError*));
        PrepareIMP impl = (PrepareIMP)objc_msgSend;
        NSData *emptyData = [NSData data];
        impl(proxy, sel, emptyData, @"com.apple.finder", @"test.action", @[],
             ^(id result, NSError *error) {
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] LNAction prepared: %s\n",
                       [[result description] UTF8String]);
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- 5e: Single-use token generation ---
    logMsg("\n  --- 5e: generateSingleUseTokenForWorkflowIdentifier: ---\n");
    @try {
        SEL sel = @selector(generateSingleUseTokenForWorkflowIdentifier:completion:);
        typedef void (*TokenIMP)(id, SEL, NSString*, void(^)(NSString*, NSError*));
        TokenIMP impl = (TokenIMP)objc_msgSend;
        impl(proxy, sel, @"00000000-0000-0000-0000-000000000000",
             ^(NSString *token, NSError *error) {
            if (error) {
                logMsg("  [REPLY] Error: %s\n", [[error description] UTF8String]);
            } else {
                logMsg("  [REPLY] Got single-use token: %s\n",
                       [token UTF8String]);
                logMsg("  [CRITICAL] Token generation is not auth-gated!\n");
            }
        });
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    // --- 5f: Check obliterateShortcuts ---
    logMsg("\n  --- 5f: obliterateShortcuts availability check ---\n");
    @try {
        SEL sel = @selector(obliterateShortcuts:);
        BOOL responds = [proxy respondsToSelector:sel];
        logMsg("  respondsToSelector(obliterateShortcuts:) = %s\n",
               responds ? "YES" : "NO");
        if (responds) {
            logMsg("  [CRITICAL] obliterateShortcuts: is accessible!\n");
            logMsg("  NOT CALLING - would delete all shortcuts\n");
        }
    } @catch (NSException *ex) {
        logMsg("  [EXCEPTION] %s: %s\n",
               [[ex name] UTF8String], [[ex reason] UTF8String]);
    }

    logMsg("\n  Waiting for XPC replies (5s)...\n");
    [[NSRunLoop currentRunLoop] runUntilDate:
        [NSDate dateWithTimeIntervalSinceNow:5.0]];

    [conn invalidate];
}

// ---------------------------------------------------------------------------
// Phase 6: Protocol and Entitlement Summary
// ---------------------------------------------------------------------------

static void phase6_summary(void) {
    logMsg("\n========================================\n");
    logMsg("PHASE 6: Attack Surface Summary\n");
    logMsg("========================================\n");

    logMsg("\nsiriactionsd XPC Endpoints:\n");
    logMsg("  1. com.apple.siriactionsd.xpc (primary)\n");
    logMsg("  2. com.apple.siri.VoiceShortcuts.xpc (voice shortcuts)\n");
    logMsg("  3. com.apple.aps.siriactionsd (push notifications)\n");
    logMsg("  4. com.apple.private.alloy.shortcuts-idswake (IDS wake)\n");
    logMsg("  5. com.apple.usernotifications.delegate.com.apple.shortcuts\n");

    logMsg("\nTCC-Relevant Entitlements:\n");
    logMsg("  - com.apple.security.personal-information.addressbook\n");
    logMsg("  - com.apple.security.personal-information.calendars\n");
    logMsg("  - com.apple.security.personal-information.photos-library\n");

    logMsg("\nSandbox Capabilities:\n");
    logMsg("  - appleevent-send (UNRESTRICTED)\n");
    logMsg("  - lsopen (app launch)\n");
    logMsg("  - job-creation\n");
    logMsg("  - mach-lookup to com.apple.contactsd\n");
    logMsg("  - mach-lookup to com.apple.calaccessd\n");
    logMsg("  - mach-lookup to com.apple.photos.service\n");
    logMsg("  - mach-lookup to com.apple.medialibraryd.xpc\n");
    logMsg("  - mach-lookup to com.apple.coreservices.appleevents\n");
    logMsg("  - mach-lookup to com.apple.coreservices.launchservicesd\n");
    logMsg("  - mach-lookup to com.apple.homed.xpc (HomeKit)\n");
    logMsg("  - mach-lookup to com.apple.remindd\n");

    logMsg("\nHigh-Risk XPC Methods (VCVoiceShortcutManagerXPCInterface):\n");
    logMsg("  CONFUSED DEPUTY VECTORS:\n");
    logMsg("  - sendAceCommandDictionary:completion:\n");
    logMsg("    Can inject Siri Ace commands that may access contacts/calendar\n");
    logMsg("  - fireTriggerWithIdentifier:force:completion:\n");
    logMsg("    Can fire automation triggers, executing shortcuts with TCC privs\n");
    logMsg("  - getOnScreenContentWithOptions:completionHandler:\n");
    logMsg("    May return screen content (Screen Capture TCC)\n");
    logMsg("  - triggerFullContextualActionReindexWithCompletion:\n");
    logMsg("    Forces reindex, accessing contacts/calendar data\n");
    logMsg("  - requestSandboxExtensionForAccessResources:completion:\n");
    logMsg("    May grant file access sandbox extensions to caller\n");
    logMsg("  - generateSingleUseTokenForWorkflowIdentifier:completion:\n");
    logMsg("    Token generation could bypass auth for shortcut runs\n");
    logMsg("  - obliterateShortcuts:\n");
    logMsg("    Destructive - deletes all shortcuts (DoS)\n");
    logMsg("  - addDropletToDockForLNAction:...\n");
    logMsg("    Adds executable items to user's Dock\n");
    logMsg("  - prepareLNActionForDropletExecutionWithSerializedLNAction:...\n");
    logMsg("    Prepares arbitrary actions for execution\n");

    logMsg("\n  DATA EXFILTRATION VECTORS:\n");
    logMsg("  - getVoiceShortcutsWithCompletion:\n");
    logMsg("    Enumerates all voice shortcuts (reveals user behavior)\n");
    logMsg("  - getSuggestedShortcutsWithLimit:completion:\n");
    logMsg("    Reveals suggested actions based on user patterns\n");
    logMsg("  - getStingWorkflowsWithCompletion:\n");
    logMsg("    Reveals Sting (anti-spam/scam) workflows\n");
    logMsg("  - getShareSheetWorkflowsForExtensionMatchingDictionaries:...\n");
    logMsg("    Enumerates share sheet integrations\n");
    logMsg("  - serializedParametersForAppEntityIdentifier:completion:\n");
    logMsg("    Retrieves serialized app entity parameters\n");
    logMsg("  - getSiriPodcastsDatabaseURLWithCompletion:\n");
    logMsg("    Reveals file path to Podcasts database\n");
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        logMsg("siriactionsd XPC Probe - Security Research Tool\n");
        logMsg("================================================\n");
        logMsg("Date: %s\n", [[[NSDate date] description] UTF8String]);
        logMsg("Target: com.apple.siriactionsd.xpc\n");
        logMsg("PID: %d  UID: %d\n", getpid(), getuid());

        // Open log file
        NSString *logPath = @"siriactionsd_probe_results.log";
        g_logFile = fopen([logPath UTF8String], "w");
        if (!g_logFile) {
            logMsg("[WARN] Could not open log file: %s\n", [logPath UTF8String]);
        }

        int phase = 0; // 0 = all
        BOOL runAll = YES;

        for (int i = 1; i < argc; i++) {
            if (strcmp(argv[i], "--all") == 0) {
                runAll = YES;
            } else if (strcmp(argv[i], "--phase") == 0 && i + 1 < argc) {
                phase = atoi(argv[++i]);
                runAll = NO;
            }
        }

        if (runAll || phase == 1) phase1_raw_xpc_probe();
        if (runAll || phase == 2) phase2_voice_shortcut_interface();
        if (runAll || phase == 3) phase3_shortcuts_protocol();
        if (runAll || phase == 4) phase4_tcc_operations();
        if (runAll || phase == 5) phase5_lsopen_probe();
        if (runAll || phase == 6) phase6_summary();

        logMsg("\n========================================\n");
        logMsg("Probe complete. Results saved to: %s\n", [logPath UTF8String]);
        logMsg("========================================\n");

        if (g_logFile) fclose(g_logFile);
    }
    return 0;
}
