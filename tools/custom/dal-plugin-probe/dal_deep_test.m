// ============================================================================
// DAL Plugin Deep Load Test
// More thorough testing of legacy DAL plugin loading mechanisms on macOS 26.
// Tests CFPlugIn loading, CMIO DAL Assistant registration, and library
// validation bypass.
//
// Phase 22.1 — Legacy DAL Camera Plugin Injection
// ============================================================================

#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreMediaIO/CMIOHardware.h>
#include <dlfcn.h>
#include <stdio.h>
#include <sys/stat.h>
#include <mach-o/dyld.h>

// Test 1: dlopen the plugin directly
static void testDlopen(void) {
    printf("=== Test 1: dlopen Plugin Library ===\n");

    NSString *libPath = [NSHomeDirectory() stringByAppendingPathComponent:
        @"Library/CoreMediaIO/Plug-Ins/DAL/ResearchProbeDAL.plugin/Contents/MacOS/ResearchProbeDAL"];

    void *handle = dlopen([libPath UTF8String], RTLD_NOW);
    if (handle) {
        printf("  [+] dlopen SUCCEEDED — library loaded!\n");

        // Try to find factory function
        void *factory = dlsym(handle, "ResearchProbeDALPluginFactory");
        printf("  Factory function: %p\n", factory);

        if (factory) {
            printf("  [!] Factory function found — plugin code is executable\n");

            // Call it to verify
            typedef void *(*FactoryFunc)(CFAllocatorRef, CFUUIDRef);
            FactoryFunc f = (FactoryFunc)factory;

            CFUUIDRef typeUUID = CFUUIDCreateFromString(NULL,
                CFSTR("757D0974-A498-11D8-9B3C-000A95AF9C6A"));
            void *result = f(NULL, typeUUID);
            printf("  Factory result: %p\n", result);
            CFRelease(typeUUID);
        }

        dlclose(handle);
    } else {
        printf("  [-] dlopen FAILED: %s\n", dlerror());
    }
}

// Test 2: CFPlugIn with explicit URL
static void testCFPlugInExplicit(void) {
    printf("\n=== Test 2: CFPlugIn Load (Explicit) ===\n");

    NSString *pluginPath = [NSHomeDirectory() stringByAppendingPathComponent:
        @"Library/CoreMediaIO/Plug-Ins/DAL/ResearchProbeDAL.plugin"];

    // Check Info.plist is valid
    NSString *plistPath = [pluginPath stringByAppendingPathComponent:@"Contents/Info.plist"];
    NSDictionary *plist = [NSDictionary dictionaryWithContentsOfFile:plistPath];
    if (plist) {
        printf("  Info.plist valid: YES\n");
        printf("    BundleID: %s\n", [[plist objectForKey:@"CFBundleIdentifier"] UTF8String]);
        printf("    Factories: %s\n", [[[plist objectForKey:@"CFPlugInFactories"] description] UTF8String]);
        printf("    Types: %s\n", [[[plist objectForKey:@"CFPlugInTypes"] description] UTF8String]);
    } else {
        printf("  Info.plist: NOT PARSEABLE\n");
    }

    // Try NSBundle first
    NSBundle *bundle = [NSBundle bundleWithPath:pluginPath];
    if (bundle) {
        printf("  NSBundle created: YES\n");
        BOOL loaded = [bundle load];
        printf("  NSBundle load: %s\n", loaded ? "SUCCESS" : "FAILED");
        if (!loaded) {
            printf("  Load error: probably library validation\n");
        }

        // Check the principal class
        Class principal = [bundle principalClass];
        printf("  Principal class: %s\n", principal ? NSStringFromClass(principal).UTF8String : "none");
    } else {
        printf("  NSBundle: FAILED to create\n");
    }

    // Try CFBundle
    CFURLRef url = CFURLCreateWithFileSystemPath(NULL,
        (__bridge CFStringRef)pluginPath, kCFURLPOSIXPathStyle, true);
    CFBundleRef cfBundle = CFBundleCreate(NULL, url);
    if (cfBundle) {
        printf("  CFBundle created: YES\n");
        Boolean loaded = CFBundleLoadExecutable(cfBundle);
        printf("  CFBundle load: %s\n", loaded ? "SUCCESS" : "FAILED");

        if (!loaded) {
            // Check the error
            CFErrorRef error = NULL;
            loaded = CFBundleLoadExecutableAndReturnError(cfBundle, &error);
            if (error) {
                CFStringRef desc = CFErrorCopyDescription(error);
                printf("  Error: %s\n", [(__bridge NSString *)desc UTF8String]);
                CFRelease(desc);
                CFRelease(error);
            }
        }

        CFRelease(cfBundle);
    } else {
        printf("  CFBundle: FAILED to create\n");
    }
    CFRelease(url);

    // Check CFPlugIn
    CFPlugInRef plugin = CFPlugInCreate(NULL,
        (__bridge CFURLRef)[NSURL fileURLWithPath:pluginPath]);
    if (plugin) {
        printf("  CFPlugIn created: YES\n");
        printf("  [+] Plugin loaded successfully!\n");
        CFRelease(plugin);
    } else {
        printf("  CFPlugIn: FAILED\n");
        printf("  -> Library Validation likely blocking ad-hoc signed bundle\n");
    }
}

// Test 3: Check CMIO DAL Assistant processes
static void testCMIODALAssistantProcess(void) {
    printf("\n=== Test 3: CMIO DAL Assistant Process ===\n");

    // On older macOS, there was a "com.apple.cmio.DALAssistant" process
    // that loaded DAL plugins out-of-process
    NSTask *task = [[NSTask alloc] init];
    task.executableURL = [NSURL fileURLWithPath:@"/usr/bin/pgrep"];
    task.arguments = @[@"-fl", @"DAL|cmio|CMIO"];
    NSPipe *pipe = [NSPipe pipe];
    task.standardOutput = pipe;
    task.standardError = [NSPipe pipe];
    @try {
        [task launch];
        [task waitUntilExit];
        NSData *data = [[pipe fileHandleForReading] readDataToEndOfFile];
        NSString *output = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
        if (output.length > 0) {
            printf("  DAL-related processes:\n%s\n", [output UTF8String]);
        } else {
            printf("  No DAL-related processes found\n");
        }
    } @catch (NSException *e) {
        printf("  pgrep error: %s\n", [[e reason] UTF8String]);
    }

    // Check for com.apple.cmio.registerassistantservice
    NSTask *task2 = [[NSTask alloc] init];
    task2.executableURL = [NSURL fileURLWithPath:@"/bin/launchctl"];
    task2.arguments = @[@"list"];
    NSPipe *pipe2 = [NSPipe pipe];
    task2.standardOutput = pipe2;
    task2.standardError = [NSPipe pipe];
    @try {
        [task2 launch];
        [task2 waitUntilExit];
        NSData *data = [[pipe2 fileHandleForReading] readDataToEndOfFile];
        NSString *output = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
        printf("  CMIO/DAL launchd services:\n");
        int found = 0;
        for (NSString *line in [output componentsSeparatedByString:@"\n"]) {
            if ([line containsString:@"cmio"] || [line containsString:@"CMIO"] ||
                [line containsString:@"DAL"] || [line containsString:@"dal"] ||
                [line containsString:@"registerassistant"]) {
                printf("    %s\n", [line UTF8String]);
                found++;
            }
        }
        if (!found) printf("    (none found)\n");
    } @catch (NSException *e) {
        printf("  launchctl error: %s\n", [[e reason] UTF8String]);
    }
}

// Test 4: Try to use CMIO property to enable DAL plugins
static void testCMIOProperties(void) {
    printf("\n=== Test 4: CMIO Hardware Properties ===\n");

    // kCMIOHardwarePropertyAllowScreenCaptureDevices = 'yes '
    struct {
        uint32_t selector;
        const char *name;
    } props[] = {
        { 'dall', "dall (DAL allow)" },
        { 'dalA', "dalA (DAL alternate)" },
        { 'yes ', "yes  (allow screen capture)" },
        { 'alls', "alls (allow all)" },
        { 'dalp', "dalp (DAL plugins)" },
        { 'dals', "dals (DAL scan)" },
        { kCMIOHardwarePropertyDevices, "devices" },
    };

    for (int i = 0; i < sizeof(props)/sizeof(props[0]); i++) {
        CMIOObjectPropertyAddress addr = {
            .mSelector = props[i].selector,
            .mScope = kCMIOObjectPropertyScopeGlobal,
            .mElement = kCMIOObjectPropertyElementMain
        };

        Boolean exists = CMIOObjectHasProperty(kCMIOObjectSystemObject, &addr);
        Boolean settable = false;
        if (exists) {
            CMIOObjectIsPropertySettable(kCMIOObjectSystemObject, &addr, &settable);
        }

        printf("  %-35s exists=%s settable=%s\n",
               props[i].name,
               exists ? "YES" : "no",
               settable ? "YES" : "no");

        if (exists && settable) {
            UInt32 val = 1;
            OSStatus err = CMIOObjectSetPropertyData(
                kCMIOObjectSystemObject, &addr, 0, NULL, sizeof(val), &val);
            printf("    -> Set to 1: err=%d\n", err);
        }
    }
}

// Test 5: Scan for any DAL-related symbols in CMIO framework
static void testCMIOSymbols(void) {
    printf("\n=== Test 5: CMIO DAL Symbol Check ===\n");

    void *cmio = dlopen("/System/Library/Frameworks/CoreMediaIO.framework/CoreMediaIO", RTLD_NOW);
    if (!cmio) {
        printf("  Cannot open CMIO framework\n");
        return;
    }

    const char *syms[] = {
        "CMIODALObjectShow",
        "CMIO_DAL_PlugIn_Create",
        "_CMIODALPlugin",
        "CMIOHALPlugIn",
        "CMIOObjectGetPropertyData",
        "CMIO_DAL_System_Create",
        "CMIODALSystemCreate",
        NULL
    };

    for (int i = 0; syms[i]; i++) {
        void *sym = dlsym(cmio, syms[i]);
        printf("  %-40s %s\n", syms[i], sym ? "FOUND" : "not found");
    }

    dlclose(cmio);
}

// Test 6: Check if library validation prevents loading
static void testLibraryValidation(void) {
    printf("\n=== Test 6: Library Validation Status ===\n");

    // Check our own binary's flags
    printf("  Our process:\n");

    // Check csops
    // CS_REQUIRE_LV = 0x2000
    uint32_t csflags = 0;
    int pid = getpid();

    // csops(pid, CS_OPS_STATUS, &csflags, sizeof(csflags))
    extern int csops(pid_t, unsigned int, void *, size_t);
    int ret = csops(pid, 0, &csflags, sizeof(csflags));
    if (ret == 0) {
        printf("    csflags: 0x%x\n", csflags);
        printf("    CS_VALID: %s\n", (csflags & 0x1) ? "YES" : "no");
        printf("    CS_ADHOC: %s\n", (csflags & 0x2) ? "YES" : "no");
        printf("    CS_HARD: %s\n", (csflags & 0x100) ? "YES" : "no");
        printf("    CS_KILL: %s\n", (csflags & 0x200) ? "YES" : "no");
        printf("    CS_REQUIRE_LV: %s\n", (csflags & 0x2000) ? "YES" : "no");
        printf("    CS_RUNTIME: %s\n", (csflags & 0x10000) ? "YES" : "no");
        printf("    CS_LINKER_SIGNED: %s\n", (csflags & 0x20000) ? "YES" : "no");
    } else {
        printf("    csops failed: %d\n", ret);
    }

    // Even without library validation, macOS 26 might have hardened runtime
    // that prevents loading unsigned plugins
    printf("\n  Key insight: if CS_REQUIRE_LV is set, only TeamID-matched\n");
    printf("  or Apple-signed libraries can be loaded.\n");
    printf("  If not set, ad-hoc signed bundles SHOULD load.\n");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("DAL Plugin Deep Load Test — Phase 22.1\n\n");

        testDlopen();
        testCFPlugInExplicit();
        testCMIODALAssistantProcess();
        testCMIOProperties();
        testCMIOSymbols();
        testLibraryValidation();

        printf("\n=== Summary ===\n");
        struct stat st;
        if (stat("/tmp/.dal_plugin_probe_result", &st) == 0 && st.st_size > 0) {
            printf("  [!!!] PLUGIN WAS LOADED — marker file detected\n");
            FILE *f = fopen("/tmp/.dal_plugin_probe_result", "r");
            if (f) {
                char buf[1024];
                while (fgets(buf, sizeof(buf), f)) printf("    %s", buf);
                fclose(f);
            }
        } else {
            printf("  Plugin NOT loaded via any CMIO path\n");
        }
    }
    return 0;
}
