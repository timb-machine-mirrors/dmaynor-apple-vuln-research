/*
 * vuln_surface_scan.m — Unified Vulnerability Surface Scanner
 *
 * Enumerates all security-relevant attack surface on macOS in one shot:
 *   - IOKit UserClients (open/entitlement status)
 *   - Writable sysctls (security-relevant)
 *   - Mach services (reachable from unprivileged)
 *   - Sandbox profile audit (report-only detection)
 *   - Entitlement scan on key binaries
 *   - LaunchDaemon/Agent inventory with XPC endpoints
 *   - TCC database accessible state
 *   - New binary detection (vs known baseline)
 *
 * Output: JSON + human-readable summary to stdout or file.
 * Designed for diffing across OS versions.
 *
 * Build:
 *   clang -framework Foundation -framework IOKit -framework Security \
 *         -framework ServiceManagement -O2 -fobjc-arc \
 *         -o vuln_surface_scan vuln_surface_scan.m
 *
 * Usage:
 *   ./vuln_surface_scan                    # full scan, JSON to stdout
 *   ./vuln_surface_scan --output scan.json # save to file
 *   ./vuln_surface_scan --section iokit    # single section
 *   ./vuln_surface_scan --diff old.json    # diff against previous scan
 *   ./vuln_surface_scan --summary          # human-readable summary only
 *
 * Copyright 2026 — Apple Silicon Vulnerability Research
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <sys/sysctl.h>
#import <mach/mach.h>
#import <servers/bootstrap.h>
#import <dlfcn.h>

#ifndef kIOMainPortCompat
#define kIOMainPortCompat kIOMasterPortDefault
#endif

// IOKit blocklist — these services WILL kernel panic if opened
static NSArray *blockedServices(void) {
    return @[
        @"AppleSunriseBluetooth",
        @"AppleBluetoothModule",
        @"AppleMobileFileIntegrity",
    ];
}

static BOOL isBlockedService(NSString *name) {
    for (NSString *blocked in blockedServices()) {
        if ([name containsString:blocked]) return YES;
    }
    if ([name containsString:@"Sunrise"] && [name containsString:@"Bluetooth"]) return YES;
    if ([name containsString:@"HCI_IPC"]) return YES;
    if ([name containsString:@"AMFI"]) return YES;
    return NO;
}

#pragma mark - IOKit UserClient Enumeration

static NSDictionary *scanIOKitUserClients(void) {
    NSMutableArray *results = [NSMutableArray array];
    NSMutableDictionary *stats = [NSMutableDictionary dictionary];

    int openable = 0, blocked = 0, gated = 0, total = 0;

    io_iterator_t iterator;
    // Match all IOService instances
    CFMutableDictionaryRef matchDict = IOServiceMatching("IOService");
    kern_return_t kr = IOServiceGetMatchingServices(
        kIOMainPortCompat,
        matchDict,
        &iterator
    );
    if (kr != KERN_SUCCESS) {
        return @{@"error": @"IOServiceGetMatchingServices failed"};
    }

    io_service_t service;
    NSMutableSet *seen = [NSMutableSet set];

    while ((service = IOIteratorNext(iterator)) != IO_OBJECT_NULL) {
        io_name_t className;
        IOObjectGetClass(service, className);
        NSString *name = [NSString stringWithUTF8String:className];

        if ([seen containsObject:name]) {
            IOObjectRelease(service);
            continue;
        }
        [seen addObject:name];
        total++;

        NSMutableDictionary *entry = [NSMutableDictionary dictionary];
        entry[@"class"] = name;

        // Get bundle ID
        CFMutableDictionaryRef props = NULL;
        if (IORegistryEntryCreateCFProperties(service, &props, kCFAllocatorDefault, 0) == KERN_SUCCESS && props) {
            NSDictionary *p = (__bridge_transfer NSDictionary *)props;
            if (p[@"CFBundleIdentifier"]) entry[@"bundle"] = p[@"CFBundleIdentifier"];
            if (p[@"IOUserClientClass"]) entry[@"userclient_class"] = p[@"IOUserClientClass"];
        }

        if (isBlockedService(name)) {
            entry[@"status"] = @"BLOCKLISTED";
            entry[@"reason"] = @"kernel_panic_risk";
            blocked++;
        } else {
            // Try to open — this is the key test
            io_connect_t conn = IO_OBJECT_NULL;
            kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
            if (kr == KERN_SUCCESS) {
                entry[@"status"] = @"OPEN_UNPRIVILEGED";
                openable++;
                IOServiceClose(conn);
            } else if (kr == kIOReturnNotPermitted || kr == kIOReturnNotPrivileged) {
                entry[@"status"] = @"ENTITLEMENT_GATED";
                entry[@"error_code"] = [NSString stringWithFormat:@"0x%x", kr];
                gated++;
            } else {
                entry[@"status"] = @"OPEN_FAILED";
                entry[@"error_code"] = [NSString stringWithFormat:@"0x%x", kr];
            }
        }

        [results addObject:entry];
        IOObjectRelease(service);
    }
    IOObjectRelease(iterator);

    stats[@"total_classes"] = @(total);
    stats[@"openable_unprivileged"] = @(openable);
    stats[@"entitlement_gated"] = @(gated);
    stats[@"blocklisted"] = @(blocked);

    return @{@"services": results, @"stats": stats};
}

#pragma mark - Sysctl Writability Scanner

typedef struct {
    const char *name;
    const char *category;
} sysctl_target;

static NSDictionary *scanSysctls(void) {
    // Security-relevant sysctls to test writability
    sysctl_target targets[] = {
        {"vm.panic_ws_crash", "kernel_panic"},
        {"security.mac.sandbox.audio_active", "sandbox_bypass"},
        {"debug.toggle_address_reuse", "aslr_weakening"},
        {"vfs.nspace.prevent_materialization", "icloud_dos"},
        {"kern.rage_vnode", "vnode_behavior"},
        {"kern.check_openevt", "audit"},
        {"kern.maxfiles", "resource_limit"},
        {"kern.maxfilesperproc", "resource_limit"},
        {"kern.maxproc", "resource_limit"},
        {"kern.maxprocperuid", "resource_limit"},
        {"kern.ipc.maxsockbuf", "network"},
        {"kern.ipc.somaxconn", "network"},
        {"net.inet.ip.forwarding", "network_pivot"},
        {"net.inet.ip.redirect", "network"},
        {"net.inet.tcp.msl", "network"},
        {"net.inet.udp.maxdgram", "network"},
        {"security.mac.sandbox.sentinel", "sandbox"},
        {"debug.iotrace", "iokit_debug"},
        {NULL, NULL}
    };

    NSMutableArray *results = [NSMutableArray array];
    int writable = 0, readable = 0, missing = 0;

    for (int i = 0; targets[i].name; i++) {
        NSMutableDictionary *entry = [NSMutableDictionary dictionary];
        entry[@"name"] = [NSString stringWithUTF8String:targets[i].name];
        entry[@"category"] = [NSString stringWithUTF8String:targets[i].category];

        // Read current value
        int val = 0;
        size_t len = sizeof(val);
        int ret = sysctlbyname(targets[i].name, &val, &len, NULL, 0);
        if (ret == 0) {
            entry[@"readable"] = @YES;
            entry[@"value"] = @(val);
            readable++;

            // Test writability by writing same value back
            int newval = val;
            ret = sysctlbyname(targets[i].name, NULL, NULL, &newval, sizeof(newval));
            if (ret == 0) {
                entry[@"writable"] = @YES;
                entry[@"status"] = @"WRITABLE_UNPRIVILEGED";
                writable++;
            } else {
                entry[@"writable"] = @NO;
                entry[@"status"] = @"READ_ONLY";
            }
        } else {
            entry[@"readable"] = @NO;
            entry[@"status"] = @"NOT_FOUND";
            missing++;
        }

        [results addObject:entry];
    }

    return @{
        @"sysctls": results,
        @"stats": @{
            @"tested": @(readable + missing),
            @"readable": @(readable),
            @"writable_unprivileged": @(writable),
            @"not_found": @(missing)
        }
    };
}

#pragma mark - Mach Service Reachability

static NSDictionary *scanMachServices(void) {
    // Key services to test reachability
    NSArray *services = @[
        @"com.apple.SecurityServer",
        @"com.apple.securityd",
        @"com.apple.securityd.general",
        @"com.apple.trustd",
        @"com.apple.analyticsd",
        @"com.apple.remoted",
        @"com.apple.configd.session",
        @"com.apple.CoreAuthentication.daemon",
        @"com.apple.LocalAuthentication.userauthd",
        @"com.apple.toolkitd.xpc",
        @"com.apple.icloudwebd",
        @"com.apple.IntelligencePlatform",
        @"com.apple.intelligenceplatformd",
        @"com.apple.intelligenceflowd",
        @"com.apple.siri.SiriVoiceAssistant",
        @"com.apple.siriinferenced",
        @"com.apple.mediaremoted.xpc",
        @"com.apple.corespeechd",
        @"com.apple.registerassistantservice",
        @"com.apple.uarpd",
        @"com.apple.secd",
        @"com.apple.ScreenTimeAgent",
        @"com.apple.ScreenTimeSettingsAgent",
        @"com.apple.storagede.helper",
    ];

    NSMutableArray *results = [NSMutableArray array];
    int reachable = 0;

    for (NSString *svc in services) {
        NSMutableDictionary *entry = [NSMutableDictionary dictionary];
        entry[@"service"] = svc;

        mach_port_t port = MACH_PORT_NULL;
        kern_return_t kr = bootstrap_look_up(bootstrap_port, [svc UTF8String], &port);
        if (kr == KERN_SUCCESS && port != MACH_PORT_NULL) {
            entry[@"reachable"] = @YES;
            entry[@"status"] = @"REACHABLE_UNPRIVILEGED";
            reachable++;
            mach_port_deallocate(mach_task_self(), port);
        } else {
            entry[@"reachable"] = @NO;
            entry[@"status"] = @"NOT_REACHABLE";
            entry[@"error_code"] = [NSString stringWithFormat:@"0x%x", kr];
        }
        [results addObject:entry];
    }

    return @{
        @"services": results,
        @"stats": @{
            @"tested": @(services.count),
            @"reachable_unprivileged": @(reachable)
        }
    };
}

#pragma mark - Sandbox Profile Audit

static NSDictionary *scanSandboxProfiles(void) {
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *profileDir = @"/System/Library/Sandbox/Profiles";
    NSMutableArray *results = [NSMutableArray array];
    int reportOnly = 0, denyDefault = 0, total = 0;

    NSError *err = nil;
    NSArray *files = [fm contentsOfDirectoryAtPath:profileDir error:&err];
    if (!files) {
        return @{@"error": [err localizedDescription]};
    }

    for (NSString *file in files) {
        if (![file hasSuffix:@".sb"]) continue;
        total++;

        NSString *path = [profileDir stringByAppendingPathComponent:file];
        NSString *content = [NSString stringWithContentsOfFile:path
                                                      encoding:NSUTF8StringEncoding
                                                         error:nil];
        if (!content) continue;

        NSMutableDictionary *entry = [NSMutableDictionary dictionary];
        entry[@"profile"] = file;
        entry[@"size"] = @(content.length);

        // Check for report-only mode (training wheels)
        BOOL hasAllowReport = [content containsString:@"(allow (with report) default)"];
        BOOL hasDenyDefault = [content containsString:@"(deny default)"];
        BOOL hasCommentedDeny = [content containsString:@";;; (deny default)"] ||
                                [content containsString:@";; (deny default)"];

        if (hasAllowReport) {
            entry[@"enforcement"] = @"REPORT_ONLY";
            entry[@"severity"] = @"HIGH";
            reportOnly++;
        } else if (hasDenyDefault && !hasCommentedDeny) {
            entry[@"enforcement"] = @"DENY_DEFAULT";
            denyDefault++;
        } else if (hasCommentedDeny) {
            entry[@"enforcement"] = @"DENY_COMMENTED_OUT";
            entry[@"severity"] = @"HIGH";
            reportOnly++;
        } else {
            entry[@"enforcement"] = @"CUSTOM";
        }

        // Check for interesting patterns
        NSMutableArray *flags = [NSMutableArray array];
        if ([content containsString:@"allow-any-userclient-access"])
            [flags addObject:@"allow_any_userclient"];
        if ([content containsString:@"(allow network-outbound)"])
            [flags addObject:@"unrestricted_network"];
        if ([content containsString:@"(allow file-write*)"])
            [flags addObject:@"unrestricted_file_write"];
        if ([content containsString:@"user-preference-write"])
            [flags addObject:@"pref_write"];
        if ([content containsString:@"user-preference-read"])
            [flags addObject:@"pref_read"];
        if (flags.count > 0) entry[@"flags"] = flags;

        [results addObject:entry];
    }

    return @{
        @"profiles": results,
        @"stats": @{
            @"total_profiles": @(total),
            @"report_only_or_commented": @(reportOnly),
            @"deny_default_enforced": @(denyDefault)
        }
    };
}

#pragma mark - Binary Entitlement Scanner

static NSDictionary *scanBinaryEntitlements(void) {
    // Key binaries to check
    NSArray *binaries = @[
        @"/usr/sbin/networksetup",
        @"/usr/sbin/scutil",
        @"/usr/libexec/amfid",
        @"/usr/libexec/configd",
        @"/usr/libexec/sandboxd",
        @"/usr/libexec/uarpd",
        @"/usr/libexec/uarpassetmanagerd",
        @"/usr/libexec/uarphidd",
        @"/usr/libexec/uarppersonalizationd",
        @"/usr/bin/bputil",
        @"/usr/bin/bioutil",
        @"/usr/bin/archiveutil",
        @"/usr/bin/security",
        @"/usr/sbin/spctl",
        @"/usr/libexec/syspolicyd",
        @"/usr/libexec/tccd",
        @"/usr/libexec/trustd",
        @"/usr/libexec/secd",
    ];

    NSMutableArray *results = [NSMutableArray array];

    for (NSString *path in binaries) {
        NSMutableDictionary *entry = [NSMutableDictionary dictionary];
        entry[@"path"] = path;

        NSFileManager *fm = [NSFileManager defaultManager];
        if (![fm fileExistsAtPath:path]) {
            entry[@"status"] = @"NOT_FOUND";
            [results addObject:entry];
            continue;
        }

        NSDictionary *attrs = [fm attributesOfItemAtPath:path error:nil];
        entry[@"size"] = attrs[NSFileSize] ?: @0;

        // Get SHA256 hash
        NSTask *task = [[NSTask alloc] init];
        task.launchPath = @"/usr/bin/shasum";
        task.arguments = @[@"-a", @"256", path];
        NSPipe *pipe = [NSPipe pipe];
        task.standardOutput = pipe;
        task.standardError = [NSPipe pipe];
        @try {
            [task launch];
            [task waitUntilExit];
            NSData *data = [[pipe fileHandleForReading] readDataToEndOfFile];
            NSString *output = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
            NSString *hash = [[output componentsSeparatedByString:@" "] firstObject];
            if (hash) entry[@"sha256"] = hash;
        } @catch (NSException *e) {}

        // Get entitlements via codesign
        NSTask *csTask = [[NSTask alloc] init];
        csTask.launchPath = @"/usr/bin/codesign";
        csTask.arguments = @[@"-d", @"--entitlements", @"-", @"--xml", path];
        NSPipe *csPipe = [NSPipe pipe];
        csTask.standardOutput = csPipe;
        csTask.standardError = [NSPipe pipe];
        @try {
            [csTask launch];
            [csTask waitUntilExit];
            NSData *csData = [[csPipe fileHandleForReading] readDataToEndOfFile];
            if (csData.length > 0) {
                // Parse plist
                NSError *plistErr = nil;
                id plist = [NSPropertyListSerialization propertyListWithData:csData
                                                                    options:NSPropertyListImmutable
                                                                     format:NULL
                                                                      error:&plistErr];
                if (plist && [plist isKindOfClass:[NSDictionary class]]) {
                    NSMutableArray *entKeys = [NSMutableArray array];
                    for (NSString *key in plist) {
                        [entKeys addObject:key];
                    }
                    entry[@"entitlement_count"] = @(entKeys.count);
                    entry[@"entitlements"] = entKeys;

                    // Flag dangerous entitlements
                    NSMutableArray *dangerous = [NSMutableArray array];
                    for (NSString *key in entKeys) {
                        if ([key containsString:@"writeconfig"]) [dangerous addObject:key];
                        if ([key containsString:@"root"]) [dangerous addObject:key];
                        if ([key containsString:@"task_for_pid"]) [dangerous addObject:key];
                        if ([key containsString:@"allow-any-userclient"]) [dangerous addObject:key];
                        if ([key containsString:@"AuthorizationServices"]) [dangerous addObject:key];
                    }
                    if (dangerous.count > 0) entry[@"dangerous_entitlements"] = dangerous;
                }
            }
        } @catch (NSException *e) {}

        entry[@"status"] = @"SCANNED";
        [results addObject:entry];
    }

    return @{@"binaries": results};
}

#pragma mark - LaunchDaemon/Agent Inventory

static NSDictionary *scanLaunchServices(void) {
    NSArray *dirs = @[
        @"/System/Library/LaunchDaemons",
        @"/System/Library/LaunchAgents",
        @"/Library/LaunchDaemons",
        @"/Library/LaunchAgents",
    ];

    NSMutableArray *results = [NSMutableArray array];
    NSFileManager *fm = [NSFileManager defaultManager];
    int totalDaemons = 0, totalAgents = 0;
    int withMachServices = 0;

    for (NSString *dir in dirs) {
        BOOL isDaemon = [dir containsString:@"Daemon"];
        NSArray *files = [fm contentsOfDirectoryAtPath:dir error:nil];
        if (!files) continue;

        for (NSString *file in files) {
            if (![file hasSuffix:@".plist"]) continue;
            if (isDaemon) totalDaemons++;
            else totalAgents++;

            NSString *path = [dir stringByAppendingPathComponent:file];
            NSDictionary *plist = [NSDictionary dictionaryWithContentsOfFile:path];
            if (!plist) continue;

            NSMutableDictionary *entry = [NSMutableDictionary dictionary];
            entry[@"label"] = plist[@"Label"] ?: file;
            entry[@"type"] = isDaemon ? @"daemon" : @"agent";
            entry[@"path"] = path;

            // Extract MachServices
            NSDictionary *machServices = plist[@"MachServices"];
            if (machServices && machServices.count > 0) {
                entry[@"mach_services"] = [machServices allKeys];
                entry[@"mach_service_count"] = @(machServices.count);
                withMachServices++;
            }

            // Check program path
            NSString *program = plist[@"Program"];
            NSArray *programArgs = plist[@"ProgramArguments"];
            if (program) entry[@"program"] = program;
            else if (programArgs.count > 0) entry[@"program"] = programArgs[0];

            // Check for interesting properties
            if (plist[@"UserName"]) entry[@"user"] = plist[@"UserName"];
            if ([plist[@"RunAtLoad"] boolValue]) entry[@"run_at_load"] = @YES;

            [results addObject:entry];
        }
    }

    return @{
        @"services": results,
        @"stats": @{
            @"total_daemons": @(totalDaemons),
            @"total_agents": @(totalAgents),
            @"with_mach_services": @(withMachServices)
        }
    };
}

#pragma mark - Kext Inventory

static NSDictionary *scanKexts(void) {
    NSTask *task = [[NSTask alloc] init];
    task.launchPath = @"/usr/sbin/kextstat";
    task.arguments = @[@"-l"];
    NSPipe *pipe = [NSPipe pipe];
    task.standardOutput = pipe;
    task.standardError = [NSPipe pipe];

    NSMutableArray *results = [NSMutableArray array];
    @try {
        [task launch];
        [task waitUntilExit];
        NSData *data = [[pipe fileHandleForReading] readDataToEndOfFile];
        NSString *output = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
        NSArray *lines = [output componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]];

        for (NSString *line in lines) {
            if (line.length < 10) continue;
            // Parse kextstat output: Index Refs Address Size Wired Name (Version)
            NSArray *parts = [line componentsSeparatedByCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
            NSMutableArray *filtered = [NSMutableArray array];
            for (NSString *p in parts) {
                if (p.length > 0) [filtered addObject:p];
            }
            if (filtered.count < 6) continue;

            NSMutableDictionary *entry = [NSMutableDictionary dictionary];
            entry[@"bundle_id"] = filtered[5];
            entry[@"address"] = filtered[2];
            entry[@"size"] = filtered[3];

            // Extract version in parens
            NSString *rest = [filtered componentsJoinedByString:@" "];
            NSRange open = [rest rangeOfString:@"(" options:NSBackwardsSearch];
            NSRange close = [rest rangeOfString:@")" options:NSBackwardsSearch];
            if (open.location != NSNotFound && close.location != NSNotFound) {
                NSRange vRange = NSMakeRange(open.location + 1, close.location - open.location - 1);
                if (vRange.location + vRange.length <= rest.length) {
                    entry[@"version"] = [rest substringWithRange:vRange];
                }
            }

            [results addObject:entry];
        }
    } @catch (NSException *e) {}

    return @{@"kexts": results, @"stats": @{@"total": @(results.count)}};
}

#pragma mark - System Identity

static NSDictionary *scanSystemIdentity(void) {
    NSMutableDictionary *identity = [NSMutableDictionary dictionary];

    // OS version
    NSProcessInfo *pi = [NSProcessInfo processInfo];
    identity[@"os_version"] = pi.operatingSystemVersionString;
    identity[@"os_major"] = @(pi.operatingSystemVersion.majorVersion);
    identity[@"os_minor"] = @(pi.operatingSystemVersion.minorVersion);
    identity[@"os_patch"] = @(pi.operatingSystemVersion.patchVersion);

    // Hardware
    char model[256] = {0};
    size_t len = sizeof(model);
    if (sysctlbyname("hw.model", model, &len, NULL, 0) == 0)
        identity[@"hw_model"] = [NSString stringWithUTF8String:model];

    char machine[256] = {0};
    len = sizeof(machine);
    if (sysctlbyname("hw.machine", machine, &len, NULL, 0) == 0)
        identity[@"hw_machine"] = [NSString stringWithUTF8String:machine];

    int ncpu = 0;
    len = sizeof(ncpu);
    if (sysctlbyname("hw.ncpu", &ncpu, &len, NULL, 0) == 0)
        identity[@"cpu_count"] = @(ncpu);

    int64_t memsize = 0;
    len = sizeof(memsize);
    if (sysctlbyname("hw.memsize", &memsize, &len, NULL, 0) == 0)
        identity[@"memory_bytes"] = @(memsize);

    char osversion[64] = {0};
    len = sizeof(osversion);
    if (sysctlbyname("kern.osversion", osversion, &len, NULL, 0) == 0)
        identity[@"build_version"] = [NSString stringWithUTF8String:osversion];

    char osrelease[256] = {0};
    len = sizeof(osrelease);
    if (sysctlbyname("kern.osrelease", osrelease, &len, NULL, 0) == 0)
        identity[@"kernel_release"] = [NSString stringWithUTF8String:osrelease];

    char version[512] = {0};
    len = sizeof(version);
    if (sysctlbyname("kern.version", version, &len, NULL, 0) == 0)
        identity[@"kernel_version"] = [NSString stringWithUTF8String:version];

    // Timestamp
    identity[@"scan_timestamp"] = [[NSDate date] description];
    identity[@"scanner_version"] = @"1.0.0";

    return identity;
}

#pragma mark - Diff Engine

static NSDictionary *diffScans(NSDictionary *oldScan, NSDictionary *newScan) {
    NSMutableDictionary *diff = [NSMutableDictionary dictionary];

    // Diff IOKit services
    if (oldScan[@"iokit"] && newScan[@"iokit"]) {
        NSMutableDictionary *ioOld = [NSMutableDictionary dictionary];
        NSMutableDictionary *ioNew = [NSMutableDictionary dictionary];

        for (NSDictionary *s in oldScan[@"iokit"][@"services"])
            ioOld[s[@"class"]] = s;
        for (NSDictionary *s in newScan[@"iokit"][@"services"])
            ioNew[s[@"class"]] = s;

        NSMutableArray *added = [NSMutableArray array];
        NSMutableArray *removed = [NSMutableArray array];
        NSMutableArray *changed = [NSMutableArray array];

        for (NSString *k in ioNew) {
            if (!ioOld[k]) [added addObject:ioNew[k]];
            else if (![ioNew[k][@"status"] isEqual:ioOld[k][@"status"]]) {
                [changed addObject:@{
                    @"class": k,
                    @"old_status": ioOld[k][@"status"],
                    @"new_status": ioNew[k][@"status"]
                }];
            }
        }
        for (NSString *k in ioOld) {
            if (!ioNew[k]) [removed addObject:ioOld[k]];
        }

        diff[@"iokit"] = @{@"added": added, @"removed": removed, @"changed": changed};
    }

    // Diff sysctls
    if (oldScan[@"sysctls"] && newScan[@"sysctls"]) {
        NSMutableDictionary *sOld = [NSMutableDictionary dictionary];
        NSMutableDictionary *sNew = [NSMutableDictionary dictionary];

        for (NSDictionary *s in oldScan[@"sysctls"][@"sysctls"])
            sOld[s[@"name"]] = s;
        for (NSDictionary *s in newScan[@"sysctls"][@"sysctls"])
            sNew[s[@"name"]] = s;

        NSMutableArray *changed = [NSMutableArray array];
        for (NSString *k in sNew) {
            if (sOld[k] && ![sNew[k][@"status"] isEqual:sOld[k][@"status"]]) {
                [changed addObject:@{
                    @"sysctl": k,
                    @"old_status": sOld[k][@"status"],
                    @"new_status": sNew[k][@"status"]
                }];
            }
        }
        diff[@"sysctls"] = @{@"changed": changed};
    }

    // Diff sandbox profiles
    if (oldScan[@"sandbox"] && newScan[@"sandbox"]) {
        NSMutableDictionary *sbOld = [NSMutableDictionary dictionary];
        NSMutableDictionary *sbNew = [NSMutableDictionary dictionary];

        for (NSDictionary *s in oldScan[@"sandbox"][@"profiles"])
            sbOld[s[@"profile"]] = s;
        for (NSDictionary *s in newScan[@"sandbox"][@"profiles"])
            sbNew[s[@"profile"]] = s;

        NSMutableArray *added = [NSMutableArray array];
        NSMutableArray *removed = [NSMutableArray array];
        NSMutableArray *changed = [NSMutableArray array];

        for (NSString *k in sbNew) {
            if (!sbOld[k]) [added addObject:sbNew[k]];
            else if (![sbNew[k][@"enforcement"] isEqual:sbOld[k][@"enforcement"]]) {
                [changed addObject:@{
                    @"profile": k,
                    @"old_enforcement": sbOld[k][@"enforcement"],
                    @"new_enforcement": sbNew[k][@"enforcement"]
                }];
            }
        }
        for (NSString *k in sbOld) {
            if (!sbNew[k]) [removed addObject:sbOld[k]];
        }

        diff[@"sandbox"] = @{@"added": added, @"removed": removed, @"changed": changed};
    }

    // Diff kexts
    if (oldScan[@"kexts"] && newScan[@"kexts"]) {
        NSMutableDictionary *kOld = [NSMutableDictionary dictionary];
        NSMutableDictionary *kNew = [NSMutableDictionary dictionary];

        for (NSDictionary *k in oldScan[@"kexts"][@"kexts"])
            kOld[k[@"bundle_id"]] = k;
        for (NSDictionary *k in newScan[@"kexts"][@"kexts"])
            kNew[k[@"bundle_id"]] = k;

        NSMutableArray *added = [NSMutableArray array];
        NSMutableArray *removed = [NSMutableArray array];
        NSMutableArray *versionChanged = [NSMutableArray array];

        for (NSString *k in kNew) {
            if (!kOld[k]) [added addObject:kNew[k]];
            else if (kNew[k][@"version"] && kOld[k][@"version"] &&
                     ![kNew[k][@"version"] isEqual:kOld[k][@"version"]]) {
                [versionChanged addObject:@{
                    @"bundle_id": k,
                    @"old_version": kOld[k][@"version"],
                    @"new_version": kNew[k][@"version"]
                }];
            }
        }
        for (NSString *k in kOld) {
            if (!kNew[k]) [removed addObject:kOld[k]];
        }

        diff[@"kexts"] = @{@"added": added, @"removed": removed, @"version_changed": versionChanged};
    }

    // Diff binaries
    if (oldScan[@"binaries"] && newScan[@"binaries"]) {
        NSMutableDictionary *bOld = [NSMutableDictionary dictionary];
        NSMutableDictionary *bNew = [NSMutableDictionary dictionary];

        for (NSDictionary *b in oldScan[@"binaries"][@"binaries"])
            bOld[b[@"path"]] = b;
        for (NSDictionary *b in newScan[@"binaries"][@"binaries"])
            bNew[b[@"path"]] = b;

        NSMutableArray *hashChanged = [NSMutableArray array];
        for (NSString *k in bNew) {
            if (bOld[k] && bNew[k][@"sha256"] && bOld[k][@"sha256"] &&
                ![bNew[k][@"sha256"] isEqual:bOld[k][@"sha256"]]) {
                [hashChanged addObject:@{
                    @"path": k,
                    @"old_hash": bOld[k][@"sha256"],
                    @"new_hash": bNew[k][@"sha256"]
                }];
            }
        }
        diff[@"binaries"] = @{@"hash_changed": hashChanged};
    }

    return diff;
}

#pragma mark - Main

static void printSummary(NSDictionary *scan) {
    fprintf(stderr, "\n=== VULNERABILITY SURFACE SCAN SUMMARY ===\n\n");

    NSDictionary *id = scan[@"identity"];
    fprintf(stderr, "System: %s (%s)\n",
            [id[@"os_version"] UTF8String],
            [id[@"build_version"] UTF8String]);
    fprintf(stderr, "Kernel: %s\n", [id[@"kernel_release"] UTF8String]);
    fprintf(stderr, "Hardware: %s\n", [id[@"hw_model"] UTF8String]);
    fprintf(stderr, "Scan: %s\n\n", [id[@"scan_timestamp"] UTF8String]);

    // IOKit
    NSDictionary *ioStats = scan[@"iokit"][@"stats"];
    fprintf(stderr, "IOKit UserClients:\n");
    fprintf(stderr, "  Total classes:          %d\n", [ioStats[@"total_classes"] intValue]);
    fprintf(stderr, "  Openable unprivileged:  %d\n", [ioStats[@"openable_unprivileged"] intValue]);
    fprintf(stderr, "  Entitlement-gated:      %d\n", [ioStats[@"entitlement_gated"] intValue]);
    fprintf(stderr, "  Blocklisted:            %d\n\n", [ioStats[@"blocklisted"] intValue]);

    // Sysctls
    NSDictionary *scStats = scan[@"sysctls"][@"stats"];
    fprintf(stderr, "Security Sysctls:\n");
    fprintf(stderr, "  Tested:                 %d\n", [scStats[@"tested"] intValue]);
    fprintf(stderr, "  Writable unprivileged:  %d\n\n", [scStats[@"writable_unprivileged"] intValue]);

    // Mach services
    NSDictionary *msStats = scan[@"mach_services"][@"stats"];
    fprintf(stderr, "Mach Services:\n");
    fprintf(stderr, "  Tested:                 %d\n", [msStats[@"tested"] intValue]);
    fprintf(stderr, "  Reachable unprivileged: %d\n\n", [msStats[@"reachable_unprivileged"] intValue]);

    // Sandbox
    NSDictionary *sbStats = scan[@"sandbox"][@"stats"];
    fprintf(stderr, "Sandbox Profiles:\n");
    fprintf(stderr, "  Total profiles:         %d\n", [sbStats[@"total_profiles"] intValue]);
    fprintf(stderr, "  Report-only/commented:  %d\n", [sbStats[@"report_only_or_commented"] intValue]);
    fprintf(stderr, "  Deny-default enforced:  %d\n\n", [sbStats[@"deny_default_enforced"] intValue]);

    // Kexts
    NSDictionary *kStats = scan[@"kexts"][@"stats"];
    fprintf(stderr, "Kexts:\n");
    fprintf(stderr, "  Loaded:                 %d\n\n", [kStats[@"total"] intValue]);

    // Launch services
    NSDictionary *lsStats = scan[@"launch_services"][@"stats"];
    fprintf(stderr, "LaunchDaemons/Agents:\n");
    fprintf(stderr, "  Daemons:                %d\n", [lsStats[@"total_daemons"] intValue]);
    fprintf(stderr, "  Agents:                 %d\n", [lsStats[@"total_agents"] intValue]);
    fprintf(stderr, "  With Mach services:     %d\n\n", [lsStats[@"with_mach_services"] intValue]);

    fprintf(stderr, "==========================================\n\n");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSArray *args = [[NSProcessInfo processInfo] arguments];
        BOOL summaryOnly = NO;
        NSString *outputPath = nil;
        NSString *diffPath = nil;
        NSString *sectionFilter = nil;

        for (NSUInteger i = 1; i < args.count; i++) {
            if ([args[i] isEqualToString:@"--summary"]) {
                summaryOnly = YES;
            } else if ([args[i] isEqualToString:@"--output"] && i + 1 < args.count) {
                outputPath = args[++i];
            } else if ([args[i] isEqualToString:@"--diff"] && i + 1 < args.count) {
                diffPath = args[++i];
            } else if ([args[i] isEqualToString:@"--section"] && i + 1 < args.count) {
                sectionFilter = args[++i];
            } else if ([args[i] isEqualToString:@"--help"]) {
                fprintf(stderr, "Usage: vuln_surface_scan [options]\n");
                fprintf(stderr, "  --output FILE   Save JSON to file\n");
                fprintf(stderr, "  --diff FILE     Diff against previous scan JSON\n");
                fprintf(stderr, "  --section NAME  Only run: iokit, sysctls, mach, sandbox, binaries, kexts, launch\n");
                fprintf(stderr, "  --summary       Print human-readable summary to stderr\n");
                fprintf(stderr, "  --help          This message\n");
                return 0;
            }
        }

        NSMutableDictionary *scan = [NSMutableDictionary dictionary];

        // Always collect identity
        fprintf(stderr, "[*] Collecting system identity...\n");
        scan[@"identity"] = scanSystemIdentity();

        // Run sections
        if (!sectionFilter || [sectionFilter isEqualToString:@"iokit"]) {
            fprintf(stderr, "[*] Scanning IOKit UserClients (blocklist active)...\n");
            scan[@"iokit"] = scanIOKitUserClients();
        }
        if (!sectionFilter || [sectionFilter isEqualToString:@"sysctls"]) {
            fprintf(stderr, "[*] Testing sysctl writability...\n");
            scan[@"sysctls"] = scanSysctls();
        }
        if (!sectionFilter || [sectionFilter isEqualToString:@"mach"]) {
            fprintf(stderr, "[*] Probing Mach service reachability...\n");
            scan[@"mach_services"] = scanMachServices();
        }
        if (!sectionFilter || [sectionFilter isEqualToString:@"sandbox"]) {
            fprintf(stderr, "[*] Auditing sandbox profiles...\n");
            scan[@"sandbox"] = scanSandboxProfiles();
        }
        if (!sectionFilter || [sectionFilter isEqualToString:@"binaries"]) {
            fprintf(stderr, "[*] Scanning binary entitlements...\n");
            scan[@"binaries"] = scanBinaryEntitlements();
        }
        if (!sectionFilter || [sectionFilter isEqualToString:@"kexts"]) {
            fprintf(stderr, "[*] Inventorying loaded kexts...\n");
            scan[@"kexts"] = scanKexts();
        }
        if (!sectionFilter || [sectionFilter isEqualToString:@"launch"]) {
            fprintf(stderr, "[*] Enumerating LaunchDaemons/Agents...\n");
            scan[@"launch_services"] = scanLaunchServices();
        }

        // Handle diff mode
        if (diffPath) {
            NSData *oldData = [NSData dataWithContentsOfFile:diffPath];
            if (oldData) {
                NSDictionary *oldScan = [NSJSONSerialization JSONObjectWithData:oldData options:0 error:nil];
                if (oldScan) {
                    fprintf(stderr, "[*] Diffing against %s...\n", [diffPath UTF8String]);
                    NSDictionary *diffResult = diffScans(oldScan, scan);
                    scan[@"diff"] = diffResult;
                    scan[@"diff_baseline"] = diffPath;
                }
            } else {
                fprintf(stderr, "[!] Could not read diff baseline: %s\n", [diffPath UTF8String]);
            }
        }

        // Print summary
        if (!sectionFilter) {
            printSummary(scan);
        }

        // Serialize JSON
        NSError *jsonErr = nil;
        NSData *jsonData = [NSJSONSerialization dataWithJSONObject:scan
                                                           options:NSJSONWritingPrettyPrinted | NSJSONWritingSortedKeys
                                                             error:&jsonErr];
        if (!jsonData) {
            fprintf(stderr, "[!] JSON serialization failed: %s\n",
                    [[jsonErr localizedDescription] UTF8String]);
            return 1;
        }

        if (outputPath) {
            [jsonData writeToFile:outputPath atomically:YES];
            fprintf(stderr, "[+] Scan saved to %s (%lu bytes)\n",
                    [outputPath UTF8String], (unsigned long)jsonData.length);
        } else if (!summaryOnly) {
            // Write JSON to stdout
            NSString *json = [[NSString alloc] initWithData:jsonData encoding:NSUTF8StringEncoding];
            printf("%s\n", [json UTF8String]);
        }

        fprintf(stderr, "[+] Scan complete.\n");
        return 0;
    }
}
