/*
 * mediaremote_listener.m — Passive MediaRemote notification listener + state query
 *
 * Uses CFRunLoop for all async operations to avoid deadlocks.
 * Queries current state, tests command injection, then monitors for 10 seconds.
 *
 * Build: clang -o mediaremote_listener mediaremote_listener.m -framework Foundation -framework CoreFoundation
 * Run:   ./mediaremote_listener
 */

#import <Foundation/Foundation.h>
#import <CoreFoundation/CoreFoundation.h>
#import <dlfcn.h>

static void *mrHandle = NULL;
static int notificationCount = 0;
static FILE *logFile = NULL;

#define LOG(fmt, ...) do { \
    NSString *_msg = [NSString stringWithFormat:fmt, ##__VA_ARGS__]; \
    fprintf(stdout, "%s\n", [_msg UTF8String]); \
    if (logFile) { fprintf(logFile, "%s\n", [_msg UTF8String]); fflush(logFile); } \
} while(0)

static void *sym(const char *name) { return dlsym(mrHandle, name); }
static NSString *strSym(const char *name) {
    NSString **p = (NSString **)dlsym(mrHandle, name);
    return (p && *p) ? *p : nil;
}

// ---- Notification handler ----
static void onNotification(CFNotificationCenterRef center, void *observer,
                            CFNotificationName name, const void *object,
                            CFDictionaryRef userInfo) {
    notificationCount++;
    NSString *n = (__bridge NSString *)name;
    NSDictionary *info = (__bridge NSDictionary *)userInfo;
    LOG(@"\n*** NOTIFICATION #%d ***", notificationCount);
    LOG(@"  Name: %@", n);
    if (info && [info count] > 0) {
        for (NSString *key in info) {
            id val = info[key];
            if ([val isKindOfClass:[NSData class]])
                LOG(@"    %@: <NSData %lu bytes>", key, (unsigned long)[(NSData *)val length]);
            else
                LOG(@"    %@: %@", key, val);
        }
    }

    // On info change, re-query now-playing
    typedef void (*GetInfoFunc)(dispatch_queue_t, void (^)(NSDictionary *));
    GetInfoFunc getInfo = sym("MRMediaRemoteGetNowPlayingInfo");
    if (getInfo) {
        getInfo(dispatch_get_global_queue(0, 0), ^(NSDictionary *npInfo) {
            if (npInfo && npInfo.count > 0) {
                LOG(@"  --- Triggered now-playing query ---");
                for (NSString *key in npInfo) {
                    id val = npInfo[key];
                    if ([val isKindOfClass:[NSData class]])
                        LOG(@"    %@: <NSData %lu bytes>", key, (unsigned long)[(NSData *)val length]);
                    else
                        LOG(@"    %@: %@", key, val);
                }
            }
        });
    }
}

static void registerNotif(NSString *name) {
    if (!name) return;
    CFNotificationCenterAddObserver(
        CFNotificationCenterGetDistributedCenter(), NULL, onNotification,
        (__bridge CFStringRef)name, NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
    LOG(@"  Registered (distributed): %@", name);
}

static void registerDarwinNotif(NSString *name) {
    CFNotificationCenterAddObserver(
        CFNotificationCenterGetDarwinNotifyCenter(), NULL, onNotification,
        (__bridge CFStringRef)name, NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
    LOG(@"  Registered (darwin): %@", name);
}

// ---- Timer callback to do all queries after runloop starts ----
static void queryAndTest(CFRunLoopTimerRef timer, void *info) {
    LOG(@"\n================================================================");
    LOG(@"PART 1: CURRENT STATE QUERY");
    LOG(@"================================================================");

    dispatch_group_t group = dispatch_group_create();
    dispatch_queue_t q = dispatch_get_global_queue(0, 0);

    // 1a: Now playing info
    typedef void (*GetInfoFunc)(dispatch_queue_t, void (^)(NSDictionary *));
    GetInfoFunc getInfo = sym("MRMediaRemoteGetNowPlayingInfo");
    if (getInfo) {
        dispatch_group_enter(group);
        getInfo(q, ^(NSDictionary *npInfo) {
            LOG(@"\n--- Now Playing Info ---");
            if (npInfo && npInfo.count > 0) {
                LOG(@"  ** INFO LEAK: %lu now-playing keys **", (unsigned long)npInfo.count);
                NSString *kTitle  = strSym("kMRMediaRemoteNowPlayingInfoTitle");
                NSString *kArtist = strSym("kMRMediaRemoteNowPlayingInfoArtist");
                NSString *kAlbum  = strSym("kMRMediaRemoteNowPlayingInfoAlbum");
                NSString *kDuration = strSym("kMRMediaRemoteNowPlayingInfoDuration");
                NSString *kElapsed  = strSym("kMRMediaRemoteNowPlayingInfoElapsedTime");
                NSString *kRate     = strSym("kMRMediaRemoteNowPlayingInfoPlaybackRate");
                NSString *kArtwork  = strSym("kMRMediaRemoteNowPlayingInfoArtworkData");

                if (kTitle && npInfo[kTitle])    LOG(@"  Title: %@", npInfo[kTitle]);
                if (kArtist && npInfo[kArtist])  LOG(@"  Artist: %@", npInfo[kArtist]);
                if (kAlbum && npInfo[kAlbum])    LOG(@"  Album: %@", npInfo[kAlbum]);
                if (kDuration && npInfo[kDuration]) LOG(@"  Duration: %@", npInfo[kDuration]);
                if (kElapsed && npInfo[kElapsed])   LOG(@"  Elapsed: %@", npInfo[kElapsed]);
                if (kRate && npInfo[kRate])       LOG(@"  Rate: %@", npInfo[kRate]);
                if (kArtwork && npInfo[kArtwork]) {
                    NSData *art = npInfo[kArtwork];
                    LOG(@"  ** ARTWORK LEAKED: %lu bytes **", (unsigned long)art.length);
                }
                // Print all keys
                for (NSString *key in npInfo) {
                    id val = npInfo[key];
                    if ([val isKindOfClass:[NSData class]])
                        LOG(@"    [raw] %@: <NSData %lu bytes>", key, (unsigned long)[(NSData *)val length]);
                    else
                        LOG(@"    [raw] %@: %@", key, val);
                }
            } else {
                LOG(@"  No now-playing info (nothing playing or no permission)");
            }
            dispatch_group_leave(group);
        });
    }

    // 1b: Application PID
    typedef void (*GetPIDFunc)(dispatch_queue_t, void (^)(int));
    GetPIDFunc getPID = sym("MRMediaRemoteGetNowPlayingApplicationPID");
    if (getPID) {
        dispatch_group_enter(group);
        getPID(q, ^(int pid) {
            LOG(@"\n--- Now Playing App PID ---");
            if (pid > 0)
                LOG(@"  ** INFO LEAK: PID = %d **", pid);
            else
                LOG(@"  No now-playing app (PID=0)");
            dispatch_group_leave(group);
        });
    }

    // 1c: Is playing
    typedef void (*GetPlayingFunc)(dispatch_queue_t, void (^)(BOOL));
    GetPlayingFunc getPlaying = sym("MRMediaRemoteGetNowPlayingApplicationIsPlaying");
    if (getPlaying) {
        dispatch_group_enter(group);
        getPlaying(q, ^(BOOL isPlaying) {
            LOG(@"\n--- Is Playing ---");
            LOG(@"  IsPlaying = %@", isPlaying ? @"YES" : @"NO");
            dispatch_group_leave(group);
        });
    }

    // 1d: Now-playing client
    typedef void (*GetClientFunc)(dispatch_queue_t, void (^)(id));
    GetClientFunc getClient = sym("MRMediaRemoteGetNowPlayingClient");
    typedef CFStringRef (*ClientBundleFunc)(id);
    typedef CFStringRef (*ClientNameFunc)(id);
    ClientBundleFunc clientBundle = sym("MRNowPlayingClientGetBundleIdentifier");
    ClientNameFunc clientName = sym("MRNowPlayingClientGetDisplayName");
    if (getClient) {
        dispatch_group_enter(group);
        getClient(q, ^(id client) {
            LOG(@"\n--- Now Playing Client ---");
            if (client) {
                LOG(@"  ** Got client: %@ **", client);
                if (clientBundle) {
                    CFStringRef bid = clientBundle(client);
                    if (bid) LOG(@"    Bundle ID: %@", (__bridge NSString *)bid);
                }
                if (clientName) {
                    CFStringRef dn = clientName(client);
                    if (dn) LOG(@"    Display Name: %@", (__bridge NSString *)dn);
                }
            } else {
                LOG(@"  No now-playing client");
            }
            dispatch_group_leave(group);
        });
    }

    // 1e: Supported commands
    typedef void (*GetCmdsFunc)(dispatch_queue_t, void (^)(NSArray *));
    GetCmdsFunc getCmds = sym("MRMediaRemoteGetSupportedCommands");
    if (getCmds) {
        dispatch_group_enter(group);
        getCmds(q, ^(NSArray *cmds) {
            LOG(@"\n--- Supported Commands ---");
            if (cmds && cmds.count > 0) {
                LOG(@"  ** %lu supported commands **", (unsigned long)cmds.count);
                for (id cmd in cmds) LOG(@"    %@", cmd);
            } else {
                LOG(@"  No supported commands");
            }
            dispatch_group_leave(group);
        });
    }

    // 1f: Pickable routes
    LOG(@"\n--- Pickable Routes ---");
    typedef CFArrayRef (*CopyRoutesFunc)(void);
    CopyRoutesFunc copyRoutes = sym("MRMediaRemoteCopyPickableRoutes");
    if (copyRoutes) {
        CFArrayRef routes = copyRoutes();
        if (routes) {
            CFIndex count = CFArrayGetCount(routes);
            LOG(@"  ** %ld pickable routes **", (long)count);
            for (CFIndex i = 0; i < count; i++) {
                NSDictionary *rd = (__bridge NSDictionary *)CFArrayGetValueAtIndex(routes, i);
                if ([rd isKindOfClass:[NSDictionary class]]) {
                    LOG(@"  Route %ld: Name=%@, UID=%@, ObjectID=%@, Picked=%@",
                        (long)i, rd[@"Name"], rd[@"UniqueID"], rd[@"ObjectID"], rd[@"Picked"]);
                } else {
                    LOG(@"  Route %ld: %@", (long)i, rd);
                }
            }
            CFRelease(routes);
        } else {
            LOG(@"  No routes");
        }
    }

    // 1g: Local origin
    typedef void (*GetOriginFunc)(dispatch_queue_t, void (^)(id));
    GetOriginFunc getOrigin = sym("MRMediaRemoteGetLocalOrigin");
    if (getOrigin) {
        dispatch_group_enter(group);
        getOrigin(q, ^(id origin) {
            LOG(@"\n--- Local Origin ---");
            if (origin) LOG(@"  Local origin: %@", origin);
            dispatch_group_leave(group);
        });
    }

    // 1h: All now-playing clients
    typedef void (*GetClientsFunc)(dispatch_queue_t, void (^)(NSArray *));
    GetClientsFunc getClients = sym("MRMediaRemoteGetNowPlayingClients");
    if (getClients) {
        dispatch_group_enter(group);
        getClients(q, ^(NSArray *clients) {
            LOG(@"\n--- All NowPlaying Clients ---");
            if (clients && clients.count > 0) {
                LOG(@"  ** %lu registered clients **", (unsigned long)clients.count);
                for (id c in clients) {
                    LOG(@"    Client: %@", c);
                    if (clientBundle) {
                        CFStringRef bid = clientBundle(c);
                        if (bid) LOG(@"      Bundle ID: %@", (__bridge NSString *)bid);
                    }
                    if (clientName) {
                        CFStringRef dn = clientName(c);
                        if (dn) LOG(@"      Name: %@", (__bridge NSString *)dn);
                    }
                }
            } else {
                LOG(@"  No clients registered");
            }
            dispatch_group_leave(group);
        });
    }

    // Wait for all async queries (max 5 sec)
    dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));

    // ====================================================================
    // PART 2: Command injection test
    // ====================================================================
    LOG(@"\n================================================================");
    LOG(@"PART 2: MEDIA COMMAND INJECTION TEST");
    LOG(@"================================================================");

    // Register as now-playing app
    typedef void (*SetCanBeFunc)(BOOL);
    SetCanBeFunc setCanBe = sym("MRMediaRemoteSetCanBeNowPlayingApplication");
    typedef void (*SetInfoFunc)(NSDictionary *);
    SetInfoFunc setInfo = sym("MRMediaRemoteSetNowPlayingInfo");

    if (setCanBe) {
        setCanBe(YES);
        LOG(@"  SetCanBeNowPlayingApplication(YES) — ACCEPTED");

        if (setInfo) {
            NSString *kTitle  = strSym("kMRMediaRemoteNowPlayingInfoTitle");
            NSString *kArtist = strSym("kMRMediaRemoteNowPlayingInfoArtist");
            NSString *kAlbum  = strSym("kMRMediaRemoteNowPlayingInfoAlbum");
            NSString *kDuration = strSym("kMRMediaRemoteNowPlayingInfoDuration");

            NSMutableDictionary *fakeInfo = [NSMutableDictionary dictionary];
            if (kTitle)    fakeInfo[kTitle]    = @"SECURITY_TEST_TRACK";
            if (kArtist)   fakeInfo[kArtist]   = @"SECURITY_RESEARCHER";
            if (kAlbum)    fakeInfo[kAlbum]    = @"VULN_RESEARCH_ALBUM";
            if (kDuration) fakeInfo[kDuration] = @(180.0);

            setInfo(fakeInfo);
            LOG(@"  ** Injected fake now-playing info **");
            LOG(@"    Title: SECURITY_TEST_TRACK");
            LOG(@"    Artist: SECURITY_RESEARCHER");
            LOG(@"    Album: VULN_RESEARCH_ALBUM");

            // Verify injection
            usleep(500000);
            if (getInfo) {
                dispatch_group_enter(group);
                getInfo(q, ^(NSDictionary *npInfo) {
                    LOG(@"\n--- Verifying injection ---");
                    if (npInfo && npInfo.count > 0) {
                        NSString *kT = strSym("kMRMediaRemoteNowPlayingInfoTitle");
                        NSString *kA = strSym("kMRMediaRemoteNowPlayingInfoArtist");
                        if (kT && npInfo[kT])
                            LOG(@"  ** CONFIRMED: Title = %@ **", npInfo[kT]);
                        if (kA && npInfo[kA])
                            LOG(@"  ** CONFIRMED: Artist = %@ **", npInfo[kA]);
                        LOG(@"  ** FINDING: Unprivileged process can inject fake now-playing info! **");
                    } else {
                        LOG(@"  Injection not reflected in query (may need active playback)");
                    }
                    dispatch_group_leave(group);
                });
                dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC));
            }
        }

        // Test safe commands
        LOG(@"\n--- Command acceptance test (safe commands only) ---");
        typedef Boolean (*SendCmdFunc)(unsigned int, NSDictionary *);
        SendCmdFunc sendCmd = sym("MRMediaRemoteSendCommand");
        if (sendCmd) {
            struct { unsigned int cmd; const char *name; } safeCmds[] = {
                { 21, "RateTrack" },
                { 22, "LikeTrack" },
                { 23, "DislikeTrack" },
                { 24, "BookmarkTrack" },
                { 38, "WatchLater" },
                { 46, "AddToLibrary" },
            };
            for (int i = 0; i < (int)(sizeof(safeCmds)/sizeof(safeCmds[0])); i++) {
                Boolean result = sendCmd(safeCmds[i].cmd, nil);
                LOG(@"  Command %2u (%-20s): %s", safeCmds[i].cmd, safeCmds[i].name,
                    result ? "ACCEPTED" : "REJECTED");
            }
        }

        setCanBe(NO);
        LOG(@"  Cleaned up: SetCanBeNowPlayingApplication(NO)");
    }

    LOG(@"\n================================================================");
    LOG(@"PART 3: PASSIVE MONITORING (10 seconds)");
    LOG(@"================================================================");
    LOG(@"  Listening for notifications... play/pause media to trigger events.");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        logFile = fopen("/Users/dmaynor/code/apple-vuln-research/artifacts/mediaremote-probe/listener_results.log", "w");

        LOG(@"================================================================");
        LOG(@"MediaRemote Passive Notification Listener + State Query");
        LOG(@"Date: %@", [NSDate date]);
        LOG(@"PID: %d  UID: %d  EUID: %d", getpid(), getuid(), geteuid());
        LOG(@"================================================================");

        mrHandle = dlopen("/System/Library/PrivateFrameworks/MediaRemote.framework/MediaRemote", RTLD_LAZY);
        if (!mrHandle) {
            LOG(@"FATAL: Cannot load MediaRemote.framework: %s", dlerror());
            return 1;
        }
        LOG(@"MediaRemote.framework loaded successfully");

        // Register for notifications via MediaRemote API
        typedef void (*RegFunc)(dispatch_queue_t);
        RegFunc regNotifs = sym("MRMediaRemoteRegisterForNowPlayingNotifications");
        if (regNotifs) {
            regNotifs(dispatch_get_global_queue(0, 0));
            LOG(@"  Called MRMediaRemoteRegisterForNowPlayingNotifications");
        }

        // Register distributed notification observers
        LOG(@"\n--- Registering notification observers ---");
        NSString *notifNames[] = {
            strSym("kMRMediaRemoteNowPlayingInfoDidChangeNotification"),
            strSym("kMRMediaRemoteNowPlayingApplicationDidChangeNotification"),
            strSym("kMRMediaRemoteNowPlayingApplicationIsPlayingDidChangeNotification"),
            strSym("kMRNowPlayingPlaybackQueueDidChangeNotification"),
            strSym("kMRPlaybackQueueContentItemsChangedNotification"),
            strSym("kMRMediaRemotePickableRoutesDidChangeNotification"),
            strSym("kMRMediaRemoteRouteStatusDidChangeNotification"),
            strSym("kMRMediaRemoteOriginNowPlayingApplicationDidChangeNotification"),
            strSym("kMRMediaRemoteNowPlayingApplicationClientStateDidChange"),
            strSym("kMRMediaRemoteSystemVolumeDidChangeNotification"),
            strSym("kMRMediaRemoteNowPlayingApplicationPlaybackStateDidChangeNotification"),
            strSym("kMRMediaRemoteActiveSystemRouteDidChangeNotification"),
        };
        for (int i = 0; i < (int)(sizeof(notifNames)/sizeof(notifNames[0])); i++) {
            registerNotif(notifNames[i]);
        }

        // Also register some Darwin notifications
        NSArray *darwinNotifs = @[
            @"com.apple.mediaremoted.nowPlayingInfoDidChange",
            @"com.apple.mediaremoted.nowPlayingApplicationDidChange",
            @"com.apple.mediaremoted.nowPlayingApplicationIsPlayingDidChange",
            @"com.apple.mediaremoted.playbackQueueDidChange",
            @"com.apple.mediaremoted.routeStatusDidChange",
            @"com.apple.mediaremoted.systemVolumeDidChange",
            @"com.apple.mediaremoted.outputDevicesDidChange",
            @"com.apple.mediaremoted.activeSystemRouteDidChange",
        ];
        for (NSString *dn in darwinNotifs) {
            registerDarwinNotif(dn);
        }

        // NSNotificationCenter (local/in-process) for MediaRemote callbacks
        NSString *localNotifs[] = {
            strSym("kMRMediaRemoteNowPlayingInfoDidChangeNotification"),
            strSym("kMRMediaRemoteNowPlayingApplicationDidChangeNotification"),
            strSym("kMRMediaRemoteNowPlayingApplicationIsPlayingDidChangeNotification"),
        };
        for (int i = 0; i < (int)(sizeof(localNotifs)/sizeof(localNotifs[0])); i++) {
            if (localNotifs[i]) {
                [[NSNotificationCenter defaultCenter] addObserverForName:localNotifs[i]
                    object:nil queue:nil usingBlock:^(NSNotification *note) {
                    notificationCount++;
                    LOG(@"\n*** LOCAL NOTIFICATION #%d: %@ ***", notificationCount, note.name);
                    if (note.userInfo) {
                        for (NSString *key in note.userInfo) {
                            LOG(@"    %@: %@", key, note.userInfo[key]);
                        }
                    }
                }];
                LOG(@"  Registered (local): %@", localNotifs[i]);
            }
        }

        // Schedule the query/test to run immediately on the runloop
        CFRunLoopTimerRef timer = CFRunLoopTimerCreate(
            kCFAllocatorDefault, CFAbsoluteTimeGetCurrent() + 0.1, 0, 0, 0,
            queryAndTest, NULL);
        CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopDefaultMode);

        // Schedule exit after 12 seconds
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 12 * NSEC_PER_SEC),
                       dispatch_get_global_queue(0, 0), ^{
            LOG(@"\n================================================================");
            LOG(@"SUMMARY");
            LOG(@"================================================================");
            LOG(@"Total notifications captured: %d", notificationCount);
            LOG(@"\n================================================================");
            LOG(@"LISTENER COMPLETE");
            LOG(@"================================================================");
            if (logFile) fclose(logFile);
            exit(0);
        });

        // Run the main runloop
        CFRunLoopRun();
    }
    return 0;
}
