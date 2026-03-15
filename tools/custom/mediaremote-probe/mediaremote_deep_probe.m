/*
 * mediaremote_deep_probe.m
 *
 * Deep probe: starts music playback briefly, then queries all info
 * Also tests: route enumeration, command dispatch, notification spying
 *
 * Compile: clang -o mediaremote_deep_probe mediaremote_deep_probe.m \
 *          -framework Foundation -framework CoreFoundation \
 *          -framework AppKit \
 *          -F/System/Library/PrivateFrameworks -framework MediaRemote \
 *          -fno-objc-arc
 */

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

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

// Function types
typedef void (^MRInfoCompletion)(CFDictionaryRef info);
typedef void (^MRBoolCompletion)(Boolean value);
typedef void (^MRPIDCompletion)(int pid);
typedef void (^MRStringCompletion)(CFStringRef str);
typedef void (^MRArrayCompletion)(CFArrayRef arr);
typedef void (^MRClientCompletion)(id client);
typedef Boolean (*MRSendCommandFunc)(int command, NSDictionary *options);

int main(int argc, char *argv[]) {
    @autoreleasepool {
        log_file = fopen("/Users/dmaynor/code/apple-vuln-research/artifacts/mediaremote-probe/deep_probe_results.log", "w");

        log_result("================================================================\n");
        log_result("mediaremoted Deep Probe\n");
        log_result("Date: %s\n", [[[NSDate date] description] UTF8String]);
        log_result("PID: %d  UID: %d\n", getpid(), getuid());
        log_result("================================================================\n");

        void *handle = dlopen("/System/Library/PrivateFrameworks/MediaRemote.framework/MediaRemote", RTLD_LAZY);
        if (!handle) {
            log_result("Cannot load MediaRemote: %s\n", dlerror());
            return 1;
        }

        // Load all needed symbols
        void (*pRegisterNotifications)(dispatch_queue_t) =
            dlsym(handle, "MRMediaRemoteRegisterForNowPlayingNotifications");
        void (*pGetNowPlayingInfo)(dispatch_queue_t, MRInfoCompletion) =
            dlsym(handle, "MRMediaRemoteGetNowPlayingInfo");
        void (*pGetPID)(dispatch_queue_t, MRPIDCompletion) =
            dlsym(handle, "MRMediaRemoteGetNowPlayingApplicationPID");
        void (*pGetIsPlaying)(dispatch_queue_t, MRBoolCompletion) =
            dlsym(handle, "MRMediaRemoteGetNowPlayingApplicationIsPlaying");
        void (*pGetDisplayName)(int, dispatch_queue_t, MRStringCompletion) =
            dlsym(handle, "MRMediaRemoteGetNowPlayingApplicationDisplayName");
        void (*pGetSupportedCommands)(dispatch_queue_t, MRArrayCompletion) =
            dlsym(handle, "MRMediaRemoteGetSupportedCommands");
        void (*pGetPickableRoutes)(dispatch_queue_t, MRArrayCompletion) =
            dlsym(handle, "MRMediaRemoteCopyPickableRoutes");
        void (*pGetNowPlayingClient)(dispatch_queue_t, MRClientCompletion) =
            dlsym(handle, "MRMediaRemoteGetNowPlayingClient");
        MRSendCommandFunc pSendCommand = dlsym(handle, "MRMediaRemoteSendCommand");
        id (*pGetLocalOrigin)(void) = dlsym(handle, "MRMediaRemoteGetLocalOrigin");

        CFStringRef *pkTitle = dlsym(handle, "kMRMediaRemoteNowPlayingInfoTitle");
        CFStringRef *pkArtist = dlsym(handle, "kMRMediaRemoteNowPlayingInfoArtist");
        CFStringRef *pkAlbum = dlsym(handle, "kMRMediaRemoteNowPlayingInfoAlbum");
        CFStringRef *pkDuration = dlsym(handle, "kMRMediaRemoteNowPlayingInfoDuration");
        CFStringRef *pkElapsed = dlsym(handle, "kMRMediaRemoteNowPlayingInfoElapsedTime");
        CFStringRef *pkRate = dlsym(handle, "kMRMediaRemoteNowPlayingInfoPlaybackRate");
        CFStringRef *pkArtwork = dlsym(handle, "kMRMediaRemoteNowPlayingInfoArtworkData");

        // Additional info keys
        CFStringRef *pkMRNowPlayingInfoDidChange = dlsym(handle, "kMRMediaRemoteNowPlayingInfoDidChangeNotification");
        CFStringRef *pkMRAppDidChange = dlsym(handle, "kMRMediaRemoteNowPlayingApplicationDidChangeNotification");
        CFStringRef *pkMRIsPlayingDidChange = dlsym(handle, "kMRMediaRemoteNowPlayingApplicationIsPlayingDidChangeNotification");

        // Register for notifications first
        log_result("\n--- Registering for notifications ---\n");
        if (pRegisterNotifications) {
            pRegisterNotifications(dispatch_get_main_queue());
            log_result("  Registered for NowPlaying notifications\n");
        }

        __block int notif_count = 0;

        if (pkMRNowPlayingInfoDidChange && *pkMRNowPlayingInfoDidChange) {
            [[NSNotificationCenter defaultCenter] addObserverForName:(__bridge NSString *)*pkMRNowPlayingInfoDidChange
                object:nil queue:nil usingBlock:^(NSNotification *note) {
                    notif_count++;
                    log_result("\n  [NOTIF-%d] NowPlayingInfoDidChange received\n", notif_count);
                }];
        }
        if (pkMRAppDidChange && *pkMRAppDidChange) {
            [[NSNotificationCenter defaultCenter] addObserverForName:(__bridge NSString *)*pkMRAppDidChange
                object:nil queue:nil usingBlock:^(NSNotification *note) {
                    notif_count++;
                    log_result("\n  [NOTIF-%d] AppDidChange received\n", notif_count);
                }];
        }
        if (pkMRIsPlayingDidChange && *pkMRIsPlayingDidChange) {
            [[NSNotificationCenter defaultCenter] addObserverForName:(__bridge NSString *)*pkMRIsPlayingDidChange
                object:nil queue:nil usingBlock:^(NSNotification *note) {
                    notif_count++;
                    log_result("\n  [NOTIF-%d] IsPlayingDidChange received\n", notif_count);
                }];
        }

        // Step 1: Open Music app to trigger now-playing
        log_result("\n--- Step 1: Opening Music app to trigger now-playing state ---\n");
        [[NSWorkspace sharedWorkspace] launchApplication:@"Music"];
        log_result("  Launched Music.app, waiting 3s...\n");

        // Run loop to process events
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 3.0, false);

        // Step 2: Query everything
        log_result("\n--- Step 2: Querying all info ---\n");

        dispatch_semaphore_t sem = dispatch_semaphore_create(0);
        dispatch_queue_t q = dispatch_get_global_queue(0, 0);

        // 2a: NowPlaying Info
        log_result("\n[QUERY] Now Playing Info:\n");
        if (pGetNowPlayingInfo) {
            pGetNowPlayingInfo(q, ^(CFDictionaryRef info) {
                if (info && CFDictionaryGetCount(info) > 0) {
                    log_result("  *** GOT NOW PLAYING INFO (%ld keys) ***\n", CFDictionaryGetCount(info));
                    NSDictionary *dict = (__bridge NSDictionary *)info;
                    for (NSString *key in [dict.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
                        id value = dict[key];
                        if ([value isKindOfClass:[NSData class]]) {
                            log_result("    %s = <data, %lu bytes>\n", key.UTF8String, (unsigned long)[value length]);
                        } else {
                            log_result("    %s = %s\n", key.UTF8String, [[value description] UTF8String]);
                        }
                    }
                } else {
                    log_result("  (empty or nil)\n");
                }
                dispatch_semaphore_signal(sem);
            });
            dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
        }

        // 2b: Application PID
        log_result("\n[QUERY] Now Playing App PID:\n");
        if (pGetPID) {
            pGetPID(q, ^(int pid) {
                log_result("  PID = %d\n", pid);
                if (pid > 0 && pGetDisplayName) {
                    dispatch_semaphore_t s2 = dispatch_semaphore_create(0);
                    pGetDisplayName(pid, q, ^(CFStringRef name) {
                        if (name) {
                            log_result("  App Name = %s\n",
                                [(__bridge NSString *)name UTF8String]);
                        }
                        dispatch_semaphore_signal(s2);
                    });
                    dispatch_semaphore_wait(s2, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
                }
                dispatch_semaphore_signal(sem);
            });
            dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
        }

        // 2c: Is Playing
        log_result("\n[QUERY] Is Playing:\n");
        if (pGetIsPlaying) {
            pGetIsPlaying(q, ^(Boolean isPlaying) {
                log_result("  IsPlaying = %s\n", isPlaying ? "YES" : "NO");
                dispatch_semaphore_signal(sem);
            });
            dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
        }

        // 2d: Supported Commands
        log_result("\n[QUERY] Supported Commands:\n");
        if (pGetSupportedCommands) {
            pGetSupportedCommands(q, ^(CFArrayRef commands) {
                if (commands && CFArrayGetCount(commands) > 0) {
                    log_result("  Got %ld commands:\n", CFArrayGetCount(commands));
                    NSArray *arr = (__bridge NSArray *)commands;
                    for (id cmd in arr) {
                        log_result("    %s\n", [[cmd description] UTF8String]);
                    }
                } else {
                    log_result("  (none)\n");
                }
                dispatch_semaphore_signal(sem);
            });
            dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
        }

        // 2e: Pickable Routes
        log_result("\n[QUERY] Pickable Routes:\n");
        if (pGetPickableRoutes) {
            pGetPickableRoutes(q, ^(CFArrayRef routes) {
                if (routes && CFArrayGetCount(routes) > 0) {
                    log_result("  *** GOT %ld ROUTES ***\n", CFArrayGetCount(routes));
                    NSArray *arr = (__bridge NSArray *)routes;
                    for (id route in arr) {
                        log_result("    %s\n", [[route description] UTF8String]);
                    }
                } else {
                    log_result("  (none)\n");
                }
                dispatch_semaphore_signal(sem);
            });
            dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
        }

        // 2f: NowPlaying Client
        log_result("\n[QUERY] NowPlaying Client:\n");
        if (pGetNowPlayingClient) {
            pGetNowPlayingClient(q, ^(id client) {
                if (client) {
                    log_result("  Client: %s\n", [[client description] UTF8String]);
                    CFStringRef (*getBID)(id) = dlsym(handle, "MRNowPlayingClientGetBundleIdentifier");
                    CFStringRef (*getName)(id) = dlsym(handle, "MRNowPlayingClientGetDisplayName");
                    int (*getPID)(id) = dlsym(handle, "MRNowPlayingClientGetProcessIdentifier");
                    if (getBID) {
                        CFStringRef bid = getBID(client);
                        if (bid) log_result("  BundleID: %s\n", [(__bridge NSString *)bid UTF8String]);
                    }
                    if (getName) {
                        CFStringRef name = getName(client);
                        if (name) log_result("  DisplayName: %s\n", [(__bridge NSString *)name UTF8String]);
                    }
                    if (getPID) {
                        int cpid = getPID(client);
                        log_result("  ClientPID: %d\n", cpid);
                    }
                } else {
                    log_result("  (none)\n");
                }
                dispatch_semaphore_signal(sem);
            });
            dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
        }

        // 2g: Local Origin
        log_result("\n[QUERY] Local Origin:\n");
        if (pGetLocalOrigin) {
            id origin = pGetLocalOrigin();
            log_result("  %s\n", origin ? [[origin description] UTF8String] : "(nil)");
        }

        // 2h: Try additional API functions
        log_result("\n[QUERY] Additional APIs:\n");

        // MRMediaRemoteGetNowPlayingApplicationPlaybackStateForOrigin
        void (*pGetStateForOrigin)(id, dispatch_queue_t, void(^)(int)) =
            dlsym(handle, "MRMediaRemoteGetNowPlayingApplicationPlaybackStateForOrigin");
        if (pGetStateForOrigin && pGetLocalOrigin) {
            id origin = pGetLocalOrigin();
            if (origin) {
                pGetStateForOrigin(origin, q, ^(int state) {
                    log_result("  PlaybackState for local origin = %d\n", state);
                    dispatch_semaphore_signal(sem);
                });
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
            }
        }

        // Step 3: Test command acceptance
        log_result("\n--- Step 3: Testing command acceptance ---\n");
        if (pSendCommand) {
            // Test various commands (non-destructive)
            struct { int cmd; const char *name; } cmds[] = {
                {2, "TogglePlayPause"},
                {4, "NextTrack"},
                {5, "PreviousTrack"},
                {6, "ToggleShuffle"},
                {7, "ToggleRepeat"},
                {21, "RateTrack"},
                {22, "LikeTrack"},
                {23, "DislikeTrack"},
                {24, "BookmarkTrack"},
                {-1, NULL}
            };

            for (int i = 0; cmds[i].name; i++) {
                // Don't actually send play/pause/next/prev - just test acceptance
                // Only test metadata commands that don't affect playback
                if (cmds[i].cmd >= 21) {
                    Boolean result = pSendCommand(cmds[i].cmd, nil);
                    log_result("  Command %2d (%-20s): %s\n", cmds[i].cmd, cmds[i].name,
                        result ? "ACCEPTED" : "REJECTED");
                } else {
                    log_result("  Command %2d (%-20s): SKIPPED (would affect playback)\n",
                        cmds[i].cmd, cmds[i].name);
                }
            }
        }

        // Brief runloop to catch any trailing notifications
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.0, false);

        // Summary
        log_result("\n================================================================\n");
        log_result("DEEP PROBE RESULTS SUMMARY\n");
        log_result("================================================================\n");
        log_result("Notifications received: %d\n", notif_count);
        log_result("\nAll queries and tests completed.\n");
        log_result("See above for data returned by each API call.\n");

        if (log_file) {
            fclose(log_file);
            printf("\nResults saved to artifacts/mediaremote-probe/deep_probe_results.log\n");
        }
    }
    return 0;
}
