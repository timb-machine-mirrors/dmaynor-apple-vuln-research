/*
 * mediaremote_api_probe.m
 *
 * Probe mediaremoted via the MediaRemote.framework C API
 * This uses the framework's internal NSXPCConnection handling
 * to bypass the raw XPC rejection we saw with direct connections.
 *
 * mediaremoted runs as root with REPORT-ONLY sandbox.
 *
 * Compile: clang -o mediaremote_api_probe mediaremote_api_probe.m \
 *          -framework Foundation -framework CoreFoundation \
 *          -F/System/Library/PrivateFrameworks -framework MediaRemote \
 *          -fno-objc-arc
 * Run:     ./mediaremote_api_probe
 */

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// ============================================================================
// MediaRemote.framework C API declarations (private framework)
// ============================================================================

// Typedefs
typedef void (^MRMediaRemoteGetNowPlayingInfoCompletion)(CFDictionaryRef info);
typedef void (^MRMediaRemoteGetNowPlayingClientCompletion)(id client);
typedef void (^MRMediaRemoteGetBoolCompletion)(Boolean value);
typedef void (^MRMediaRemoteGetPIDCompletion)(int pid);
typedef void (^MRMediaRemoteGetStringCompletion)(CFStringRef str);
typedef void (^MRMediaRemoteGetSupportedCommandsCompletion)(CFArrayRef commands);
typedef void (^MRMediaRemoteGetPickableRoutesCompletion)(CFArrayRef routes);

// Command types for MRMediaRemoteSendCommand
typedef enum {
    kMRPlay = 0,
    kMRPause = 1,
    kMRTogglePlayPause = 2,
    kMRStop = 3,
    kMRNextTrack = 4,
    kMRPreviousTrack = 5,
    kMRToggleShuffle = 6,
    kMRToggleRepeat = 7,
    kMRStartForwardSeek = 8,
    kMREndForwardSeek = 9,
    kMRStartBackwardSeek = 10,
    kMREndBackwardSeek = 11,
    kMRGoBackFifteenSeconds = 12,
    kMRSkipFifteenSeconds = 13,
    kMRChangePlaybackRate = 20,
    kMRRateTrack = 21,
    kMRLikeTrack = 22,
    kMRDislikeTrack = 23,
    kMRBookmarkTrack = 24,
    kMRSeekToPlaybackPosition = 45,
    kMRChangeRepeatMode = 46,
    kMRChangeShuffleMode = 47,
    kMRChangePlaybackQueueOrigin = 48,
    kMREnableLanguageOption = 53,
    kMRDisableLanguageOption = 54,
} MRCommand;

// Function pointer types
typedef void (*MRMediaRemoteGetNowPlayingInfoFunc)(dispatch_queue_t queue, MRMediaRemoteGetNowPlayingInfoCompletion completion);
typedef void (*MRMediaRemoteGetNowPlayingApplicationPIDFunc)(dispatch_queue_t queue, MRMediaRemoteGetPIDCompletion completion);
typedef void (*MRMediaRemoteGetNowPlayingApplicationIsPlayingFunc)(dispatch_queue_t queue, MRMediaRemoteGetBoolCompletion completion);
typedef void (*MRMediaRemoteGetNowPlayingApplicationDisplayNameFunc)(int pid, dispatch_queue_t queue, MRMediaRemoteGetStringCompletion completion);
typedef Boolean (*MRMediaRemoteSendCommandFunc)(MRCommand command, NSDictionary *options);
typedef void (*MRMediaRemoteRegisterForNowPlayingNotificationsFunc)(dispatch_queue_t queue);
typedef void (*MRMediaRemoteGetSupportedCommandsFunc)(dispatch_queue_t queue, MRMediaRemoteGetSupportedCommandsCompletion completion);
typedef void (*MRMediaRemoteCopyPickableRoutesFunc)(dispatch_queue_t queue, MRMediaRemoteGetPickableRoutesCompletion completion);
typedef id (*MRMediaRemoteGetLocalOriginFunc)(void);
typedef void (*MRMediaRemoteGetNowPlayingClientFunc)(dispatch_queue_t queue, MRMediaRemoteGetNowPlayingClientCompletion completion);
typedef CFStringRef (*MRNowPlayingClientGetBundleIdentifierFunc)(id client);
typedef CFStringRef (*MRNowPlayingClientGetDisplayNameFunc)(id client);
typedef void (*MRMediaRemoteSetCanBeNowPlayingApplicationFunc)(Boolean canBe);

// Global function pointers
static MRMediaRemoteGetNowPlayingInfoFunc pMRGetNowPlayingInfo;
static MRMediaRemoteGetNowPlayingApplicationPIDFunc pMRGetNowPlayingPID;
static MRMediaRemoteGetNowPlayingApplicationIsPlayingFunc pMRGetIsPlaying;
static MRMediaRemoteGetNowPlayingApplicationDisplayNameFunc pMRGetDisplayName;
static MRMediaRemoteSendCommandFunc pMRSendCommand;
static MRMediaRemoteRegisterForNowPlayingNotificationsFunc pMRRegisterNotifications;
static MRMediaRemoteGetSupportedCommandsFunc pMRGetSupportedCommands;
static MRMediaRemoteCopyPickableRoutesFunc pMRCopyPickableRoutes;
static MRMediaRemoteGetLocalOriginFunc pMRGetLocalOrigin;
static MRMediaRemoteGetNowPlayingClientFunc pMRGetNowPlayingClient;
static MRNowPlayingClientGetBundleIdentifierFunc pMRClientGetBundleID;
static MRNowPlayingClientGetDisplayNameFunc pMRClientGetDisplayName;
static MRMediaRemoteSetCanBeNowPlayingApplicationFunc pMRSetCanBeNowPlaying;

// NowPlaying info keys
static CFStringRef *pkMRTitle;
static CFStringRef *pkMRArtist;
static CFStringRef *pkMRAlbum;
static CFStringRef *pkMRDuration;
static CFStringRef *pkMRElapsedTime;
static CFStringRef *pkMRPlaybackRate;
static CFStringRef *pkMRArtworkData;

// Notification names
static CFStringRef *pkMRNowPlayingInfoDidChange;
static CFStringRef *pkMRNowPlayingAppDidChange;
static CFStringRef *pkMRIsPlayingDidChange;

static FILE *log_file = NULL;

void log_result(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    if (log_file) {
        va_start(args, fmt);
        vfprintf(log_file, fmt, args);
        va_end(args);
        fflush(log_file);
    }
}

// ============================================================================
// Load framework symbols
// ============================================================================

BOOL load_framework(void) {
    void *handle = dlopen("/System/Library/PrivateFrameworks/MediaRemote.framework/MediaRemote", RTLD_LAZY);
    if (!handle) {
        log_result("FATAL: Cannot load MediaRemote.framework: %s\n", dlerror());
        return NO;
    }

    #define LOAD_FUNC(name, var) \
        var = (typeof(var))dlsym(handle, #name); \
        log_result("  %-55s %s\n", #name, var ? "OK" : "MISSING");

    #define LOAD_SYM(name, var) \
        var = (typeof(var))dlsym(handle, #name); \
        log_result("  %-55s %s\n", #name, var ? "OK" : "MISSING");

    log_result("\n--- Loading MediaRemote.framework symbols ---\n");

    LOAD_FUNC(MRMediaRemoteGetNowPlayingInfo, pMRGetNowPlayingInfo);
    LOAD_FUNC(MRMediaRemoteGetNowPlayingApplicationPID, pMRGetNowPlayingPID);
    LOAD_FUNC(MRMediaRemoteGetNowPlayingApplicationIsPlaying, pMRGetIsPlaying);
    LOAD_FUNC(MRMediaRemoteGetNowPlayingApplicationDisplayName, pMRGetDisplayName);
    LOAD_FUNC(MRMediaRemoteSendCommand, pMRSendCommand);
    LOAD_FUNC(MRMediaRemoteRegisterForNowPlayingNotifications, pMRRegisterNotifications);
    LOAD_FUNC(MRMediaRemoteGetSupportedCommands, pMRGetSupportedCommands);
    LOAD_FUNC(MRMediaRemoteCopyPickableRoutes, pMRCopyPickableRoutes);
    LOAD_FUNC(MRMediaRemoteGetLocalOrigin, pMRGetLocalOrigin);
    LOAD_FUNC(MRMediaRemoteGetNowPlayingClient, pMRGetNowPlayingClient);
    LOAD_FUNC(MRNowPlayingClientGetBundleIdentifier, pMRClientGetBundleID);
    LOAD_FUNC(MRNowPlayingClientGetDisplayName, pMRClientGetDisplayName);
    LOAD_FUNC(MRMediaRemoteSetCanBeNowPlayingApplication, pMRSetCanBeNowPlaying);

    LOAD_SYM(kMRMediaRemoteNowPlayingInfoTitle, pkMRTitle);
    LOAD_SYM(kMRMediaRemoteNowPlayingInfoArtist, pkMRArtist);
    LOAD_SYM(kMRMediaRemoteNowPlayingInfoAlbum, pkMRAlbum);
    LOAD_SYM(kMRMediaRemoteNowPlayingInfoDuration, pkMRDuration);
    LOAD_SYM(kMRMediaRemoteNowPlayingInfoElapsedTime, pkMRElapsedTime);
    LOAD_SYM(kMRMediaRemoteNowPlayingInfoPlaybackRate, pkMRPlaybackRate);
    LOAD_SYM(kMRMediaRemoteNowPlayingInfoArtworkData, pkMRArtworkData);

    LOAD_SYM(kMRMediaRemoteNowPlayingInfoDidChangeNotification, pkMRNowPlayingInfoDidChange);
    LOAD_SYM(kMRMediaRemoteNowPlayingApplicationDidChangeNotification, pkMRNowPlayingAppDidChange);
    LOAD_SYM(kMRMediaRemoteNowPlayingApplicationIsPlayingDidChangeNotification, pkMRIsPlayingDidChange);

    return YES;
}

// ============================================================================
// Test 1: Query Now Playing Info (info leak test)
// ============================================================================

void test_now_playing_info(void) {
    log_result("\n=== TEST: Query Now Playing Info ===\n");
    log_result("  (Can unprivileged process see what's playing?)\n\n");

    if (!pMRGetNowPlayingInfo) {
        log_result("  SKIP: MRMediaRemoteGetNowPlayingInfo not loaded\n");
        return;
    }

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    pMRGetNowPlayingInfo(dispatch_get_global_queue(0, 0), ^(CFDictionaryRef info) {
        if (info && CFDictionaryGetCount(info) > 0) {
            log_result("  ** INFO LEAK: NowPlaying info returned with %ld keys! **\n",
                CFDictionaryGetCount(info));

            // Dump all keys
            NSDictionary *dict = (__bridge NSDictionary *)info;
            for (NSString *key in dict) {
                id value = dict[key];
                if ([value isKindOfClass:[NSString class]]) {
                    log_result("    %s = \"%s\"\n", key.UTF8String, [value UTF8String]);
                } else if ([value isKindOfClass:[NSNumber class]]) {
                    log_result("    %s = %s\n", key.UTF8String, [[value description] UTF8String]);
                } else if ([value isKindOfClass:[NSData class]]) {
                    log_result("    %s = <data, %lu bytes>\n", key.UTF8String,
                        (unsigned long)[value length]);
                } else if ([value isKindOfClass:[NSDate class]]) {
                    log_result("    %s = %s\n", key.UTF8String, [[value description] UTF8String]);
                } else {
                    log_result("    %s = <%s>\n", key.UTF8String,
                        [NSStringFromClass([value class]) UTF8String]);
                }
            }

            // Specific sensitive fields
            if (pkMRTitle && *pkMRTitle) {
                CFStringRef title = CFDictionaryGetValue(info, *pkMRTitle);
                if (title) {
                    char buf[256];
                    CFStringGetCString(title, buf, sizeof(buf), kCFStringEncodingUTF8);
                    log_result("\n  ** SENSITIVE: Track title = \"%s\" **\n", buf);
                }
            }
            if (pkMRArtist && *pkMRArtist) {
                CFStringRef artist = CFDictionaryGetValue(info, *pkMRArtist);
                if (artist) {
                    char buf[256];
                    CFStringGetCString(artist, buf, sizeof(buf), kCFStringEncodingUTF8);
                    log_result("  ** SENSITIVE: Track artist = \"%s\" **\n", buf);
                }
            }
            if (pkMRAlbum && *pkMRAlbum) {
                CFStringRef album = CFDictionaryGetValue(info, *pkMRAlbum);
                if (album) {
                    char buf[256];
                    CFStringGetCString(album, buf, sizeof(buf), kCFStringEncodingUTF8);
                    log_result("  ** SENSITIVE: Track album = \"%s\" **\n", buf);
                }
            }
            if (pkMRArtworkData && *pkMRArtworkData) {
                CFDataRef artData = CFDictionaryGetValue(info, *pkMRArtworkData);
                if (artData) {
                    log_result("  ** SENSITIVE: Artwork data = %ld bytes (album art leaked!) **\n",
                        CFDataGetLength(artData));
                }
            }
        } else {
            log_result("  No now-playing info returned (nothing playing or access denied)\n");
        }
        dispatch_semaphore_signal(sem);
    });

    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
}

// ============================================================================
// Test 2: Query Now Playing Application PID
// ============================================================================

void test_now_playing_pid(void) {
    log_result("\n=== TEST: Query Now Playing Application PID ===\n");

    if (!pMRGetNowPlayingPID) {
        log_result("  SKIP: Function not loaded\n");
        return;
    }

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    pMRGetNowPlayingPID(dispatch_get_global_queue(0, 0), ^(int pid) {
        if (pid > 0) {
            log_result("  ** INFO LEAK: NowPlaying app PID = %d **\n", pid);

            // Try to get the display name
            if (pMRGetDisplayName) {
                dispatch_semaphore_t sem2 = dispatch_semaphore_create(0);
                pMRGetDisplayName(pid, dispatch_get_global_queue(0, 0), ^(CFStringRef name) {
                    if (name) {
                        char buf[256];
                        CFStringGetCString(name, buf, sizeof(buf), kCFStringEncodingUTF8);
                        log_result("  ** INFO LEAK: NowPlaying app name = \"%s\" **\n", buf);
                    }
                    dispatch_semaphore_signal(sem2);
                });
                dispatch_semaphore_wait(sem2, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
            }
        } else {
            log_result("  No now-playing app PID returned (pid=%d)\n", pid);
        }
        dispatch_semaphore_signal(sem);
    });

    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
}

// ============================================================================
// Test 3: Query Is Playing
// ============================================================================

void test_is_playing(void) {
    log_result("\n=== TEST: Query IsPlaying State ===\n");

    if (!pMRGetIsPlaying) {
        log_result("  SKIP: Function not loaded\n");
        return;
    }

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    pMRGetIsPlaying(dispatch_get_global_queue(0, 0), ^(Boolean isPlaying) {
        log_result("  ** INFO LEAK: IsPlaying = %s **\n", isPlaying ? "YES" : "NO");
        dispatch_semaphore_signal(sem);
    });

    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
}

// ============================================================================
// Test 4: Query Now Playing Client
// ============================================================================

void test_now_playing_client(void) {
    log_result("\n=== TEST: Query Now Playing Client ===\n");

    if (!pMRGetNowPlayingClient) {
        log_result("  SKIP: Function not loaded\n");
        return;
    }

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    pMRGetNowPlayingClient(dispatch_get_global_queue(0, 0), ^(id client) {
        if (client) {
            log_result("  ** INFO LEAK: Got NowPlaying client object: %s **\n",
                [[client description] UTF8String]);

            if (pMRClientGetBundleID) {
                CFStringRef bundleID = pMRClientGetBundleID(client);
                if (bundleID) {
                    char buf[256];
                    CFStringGetCString(bundleID, buf, sizeof(buf), kCFStringEncodingUTF8);
                    log_result("  ** INFO LEAK: Client bundleID = \"%s\" **\n", buf);
                }
            }
            if (pMRClientGetDisplayName) {
                CFStringRef name = pMRClientGetDisplayName(client);
                if (name) {
                    char buf[256];
                    CFStringGetCString(name, buf, sizeof(buf), kCFStringEncodingUTF8);
                    log_result("  ** INFO LEAK: Client displayName = \"%s\" **\n", buf);
                }
            }
        } else {
            log_result("  No now-playing client returned\n");
        }
        dispatch_semaphore_signal(sem);
    });

    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
}

// ============================================================================
// Test 5: Query Supported Commands
// ============================================================================

void test_supported_commands(void) {
    log_result("\n=== TEST: Query Supported Commands ===\n");

    if (!pMRGetSupportedCommands) {
        log_result("  SKIP: Function not loaded\n");
        return;
    }

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    pMRGetSupportedCommands(dispatch_get_global_queue(0, 0), ^(CFArrayRef commands) {
        if (commands) {
            log_result("  ** INFO LEAK: Got %ld supported commands **\n", CFArrayGetCount(commands));
            NSArray *arr = (__bridge NSArray *)commands;
            for (id cmd in arr) {
                log_result("    %s\n", [[cmd description] UTF8String]);
            }
        } else {
            log_result("  No supported commands returned\n");
        }
        dispatch_semaphore_signal(sem);
    });

    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
}

// ============================================================================
// Test 6: Query Pickable Routes (AirPlay targets)
// ============================================================================

void test_pickable_routes(void) {
    log_result("\n=== TEST: Query Pickable Routes (AirPlay Targets) ===\n");
    log_result("  (Can we see nearby AirPlay devices without TCC?)\n\n");

    if (!pMRCopyPickableRoutes) {
        log_result("  SKIP: Function not loaded\n");
        return;
    }

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    pMRCopyPickableRoutes(dispatch_get_global_queue(0, 0), ^(CFArrayRef routes) {
        if (routes) {
            log_result("  ** INFO LEAK: Got %ld pickable routes **\n", CFArrayGetCount(routes));
            NSArray *arr = (__bridge NSArray *)routes;
            for (id route in arr) {
                if ([route isKindOfClass:[NSDictionary class]]) {
                    NSDictionary *rd = (NSDictionary *)route;
                    log_result("    Route: %s\n", [[rd description] UTF8String]);
                    // Look for device names, IPs, etc
                    for (NSString *key in rd) {
                        if ([key containsString:@"Name"] || [key containsString:@"name"] ||
                            [key containsString:@"Address"] || [key containsString:@"address"] ||
                            [key containsString:@"UID"] || [key containsString:@"uid"] ||
                            [key containsString:@"Device"] || [key containsString:@"device"]) {
                            log_result("      ** SENSITIVE: %s = %s **\n",
                                key.UTF8String, [[rd[key] description] UTF8String]);
                        }
                    }
                } else {
                    log_result("    Route: %s\n", [[route description] UTF8String]);
                }
            }
        } else {
            log_result("  No pickable routes returned\n");
        }
        dispatch_semaphore_signal(sem);
    });

    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
}

// ============================================================================
// Test 7: Get Local Origin
// ============================================================================

void test_local_origin(void) {
    log_result("\n=== TEST: Get Local Origin ===\n");

    if (!pMRGetLocalOrigin) {
        log_result("  SKIP: Function not loaded\n");
        return;
    }

    id origin = pMRGetLocalOrigin();
    if (origin) {
        log_result("  ** INFO LEAK: Local origin = %s **\n", [[origin description] UTF8String]);
    } else {
        log_result("  No local origin returned\n");
    }
}

// ============================================================================
// Test 8: Register for notifications (passive monitoring)
// ============================================================================

void test_notification_monitoring(void) {
    log_result("\n=== TEST: Register for NowPlaying Notifications ===\n");
    log_result("  (Can we passively monitor what user is playing?)\n\n");

    if (!pMRRegisterNotifications) {
        log_result("  SKIP: Function not loaded\n");
        return;
    }

    __block int notif_count = 0;

    // Register observers before registering
    if (pkMRNowPlayingInfoDidChange && *pkMRNowPlayingInfoDidChange) {
        [[NSNotificationCenter defaultCenter] addObserverForName:(__bridge NSString *)*pkMRNowPlayingInfoDidChange
            object:nil queue:nil usingBlock:^(NSNotification *note) {
                notif_count++;
                log_result("  [NOTIF] NowPlayingInfoDidChange: %s\n",
                    [note.userInfo description].UTF8String);
            }];
        log_result("  Registered for NowPlayingInfoDidChange\n");
    }

    if (pkMRNowPlayingAppDidChange && *pkMRNowPlayingAppDidChange) {
        [[NSNotificationCenter defaultCenter] addObserverForName:(__bridge NSString *)*pkMRNowPlayingAppDidChange
            object:nil queue:nil usingBlock:^(NSNotification *note) {
                notif_count++;
                log_result("  [NOTIF] NowPlayingAppDidChange: %s\n",
                    [note.userInfo description].UTF8String);
            }];
        log_result("  Registered for NowPlayingAppDidChange\n");
    }

    if (pkMRIsPlayingDidChange && *pkMRIsPlayingDidChange) {
        [[NSNotificationCenter defaultCenter] addObserverForName:(__bridge NSString *)*pkMRIsPlayingDidChange
            object:nil queue:nil usingBlock:^(NSNotification *note) {
                notif_count++;
                log_result("  [NOTIF] IsPlayingDidChange: %s\n",
                    [note.userInfo description].UTF8String);
            }];
        log_result("  Registered for IsPlayingDidChange\n");
    }

    // Actually register with the daemon
    pMRRegisterNotifications(dispatch_get_main_queue());
    log_result("  ** Registered for NowPlaying notifications from daemon **\n");
    log_result("  Waiting 3 seconds for any notifications...\n");

    // Run the runloop briefly to receive notifications
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 3.0, false);

    log_result("  Received %d notifications during monitoring period\n", notif_count);
    if (notif_count > 0) {
        log_result("  ** FINDING: Can passively monitor user's media activity! **\n");
    }
}

// ============================================================================
// Test 9: Send Command (harmless test - query supported, don't actually toggle)
// ============================================================================

void test_send_command(void) {
    log_result("\n=== TEST: Send Command Capability ===\n");
    log_result("  (Testing if unprivileged process can send media commands)\n\n");

    if (!pMRSendCommand) {
        log_result("  SKIP: MRMediaRemoteSendCommand not loaded\n");
        return;
    }

    // DON'T actually send play/pause - just test if the API accepts the call
    // We'll send a "rate track" command with no options (no-op effectively)
    log_result("  Testing MRMediaRemoteSendCommand(kMRRateTrack, nil)...\n");
    Boolean result = pMRSendCommand(kMRRateTrack, nil);
    log_result("  Result: %s\n", result ? "ACCEPTED (command was dispatched!)" : "REJECTED");

    if (result) {
        log_result("  ** FINDING: Unprivileged process can send media remote commands! **\n");
        log_result("  ** This allows: play/pause, next/prev track, seek, volume control **\n");
    }
}

// ============================================================================
// Test 10: SetCanBeNowPlayingApplication
// ============================================================================

void test_set_can_be_now_playing(void) {
    log_result("\n=== TEST: SetCanBeNowPlayingApplication ===\n");
    log_result("  (Can we register as a now-playing app?)\n\n");

    if (!pMRSetCanBeNowPlaying) {
        log_result("  SKIP: Function not loaded\n");
        return;
    }

    // Try to register
    pMRSetCanBeNowPlaying(true);
    log_result("  Called SetCanBeNowPlayingApplication(true)\n");
    log_result("  (If accepted, we can inject fake now-playing info)\n");

    // Unregister
    usleep(500000);
    pMRSetCanBeNowPlaying(false);
    log_result("  Called SetCanBeNowPlayingApplication(false) to clean up\n");
}

// ============================================================================
// Main
// ============================================================================

int main(int argc, char *argv[]) {
    @autoreleasepool {
        log_file = fopen("/Users/dmaynor/code/apple-vuln-research/artifacts/mediaremote-probe/api_probe_results.log", "w");

        log_result("================================================================\n");
        log_result("mediaremoted API Probe Tool (via MediaRemote.framework)\n");
        log_result("Date: %s\n", [[[NSDate date] description] UTF8String]);
        log_result("PID: %d  UID: %d  EUID: %d\n", getpid(), getuid(), geteuid());
        log_result("================================================================\n");

        if (!load_framework()) {
            log_result("FATAL: Cannot load framework\n");
            return 1;
        }

        // Run tests
        test_now_playing_info();
        test_now_playing_pid();
        test_is_playing();
        test_now_playing_client();
        test_supported_commands();
        test_pickable_routes();
        test_local_origin();
        test_send_command();
        test_set_can_be_now_playing();
        test_notification_monitoring();

        // Summary
        log_result("\n================================================================\n");
        log_result("PROBE COMPLETE\n");
        log_result("================================================================\n");
        log_result("\nKey question: does mediaremoted gate any of the above on entitlements?\n");
        log_result("If now-playing info, app PID, pickable routes return data from an\n");
        log_result("unprivileged process (UID %d), this is an info leak since:\n", getuid());
        log_result("  - Track info reveals user listening habits\n");
        log_result("  - App PID reveals running applications\n");
        log_result("  - Pickable routes reveal nearby AirPlay devices (network topology)\n");
        log_result("  - Notification monitoring enables passive surveillance\n");
        log_result("  - Command sending enables unauthorized media control\n");

        if (log_file) {
            fclose(log_file);
            printf("\nResults saved to artifacts/mediaremote-probe/api_probe_results.log\n");
        }
    }
    return 0;
}
