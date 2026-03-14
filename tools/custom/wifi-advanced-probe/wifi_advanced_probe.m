/*
 * wifi_advanced_probe.m — MT7932 WiFi Advanced Feature Probe
 *
 * Tests monitor mode, NAN/WiFi Aware, packet injection, and DEV/MFG
 * firmware commands accessible from unprivileged via Apple80211 IOCTLs.
 *
 * Phase 22.3 — MT7932 WiFi Advanced Features
 * Build: clang -o wifi_advanced_probe wifi_advanced_probe.m -framework IOKit -framework CoreFoundation -framework Foundation -framework CoreWLAN -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <CoreWLAN/CoreWLAN.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <ifaddrs.h>
#include <objc/runtime.h>

/* Apple80211 IOCTL definitions (from headers/reverse engineering) */
#define APPLE80211_IOC_CARD_CAPABILITIES 12
#define APPLE80211_IOC_SUPPORTED_CHANNELS 13
#define APPLE80211_IOC_LOCALE 28
#define APPLE80211_IOC_SCAN_REQ 82
#define APPLE80211_IOC_MONITOR_MODE 340  /* estimated */
#define APPLE80211_IOC_PEER_CACHE_MAXIMUM_SIZE 353

/* Apple80211 request structure */
struct apple80211_request {
    uint32_t version;
    uint32_t type;
    uint32_t sub_type;
    uint32_t len;
    uint8_t data[4096];
};

static const char *kr_name(kern_return_t kr) {
    switch (kr) {
        case 0: return "SUCCESS";
        case 0xe00002c1: return "BadArg";
        case 0xe00002c2: return "Error";
        case 0xe00002c7: return "NotAttached";
        case 0xe00002bc: return "NotPriv";
        case 0xe00002c9: return "NotReady";
        case 0xe00002d8: return "Unsupported";
        case 0xe00002eb: return "NotPermitted";
        default: {
            static char buf[32];
            snprintf(buf, sizeof(buf), "0x%08x", kr);
            return buf;
        }
    }
}

/* Test 1: Open WiFi IOKit UserClient */
static io_connect_t openWiFiUserClient(void) {
    printf("=== Test 1: WiFi UserClient Access ===\n");

    /* Try multiple service names */
    const char *names[] = {
        "IO80211Controller",
        "IO80211Interface",
        "AppleBCMWLANCore",
        "IOSkywalkInterface",
        "IO80211P2PInterface",
        NULL
    };

    for (int i = 0; names[i]; i++) {
        CFMutableDictionaryRef match = IOServiceMatching(names[i]);
        io_iterator_t iter;
        kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
        if (kr != KERN_SUCCESS) continue;

        io_service_t svc;
        while ((svc = IOIteratorNext(iter))) {
            printf("  Found: %s (0x%x)\n", names[i], svc);

            /* Try opening with different types */
            for (uint32_t type = 0; type < 4; type++) {
                io_connect_t conn;
                kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
                if (kr == KERN_SUCCESS) {
                    printf("    [+] Opened type %u: conn=0x%x\n", type, conn);
                    IOObjectRelease(svc);
                    IOObjectRelease(iter);
                    return conn;
                } else {
                    printf("    [-] Type %u: %s\n", type, kr_name(kr));
                }
            }
            IOObjectRelease(svc);
        }
        IOObjectRelease(iter);
    }

    return 0;
}

/* Test 2: CoreWLAN interface analysis */
static void testCoreWLANInterface(void) {
    printf("\n=== Test 2: CoreWLAN Interface Analysis ===\n");

    CWWiFiClient *client = [CWWiFiClient sharedWiFiClient];
    CWInterface *iface = [client interface];

    if (!iface) {
        printf("  [-] No WiFi interface available\n");
        return;
    }

    printf("  Interface: %s\n", [[iface interfaceName] UTF8String]);
    printf("  SSID: %s\n", [[iface ssid] UTF8String] ?: "(null/redacted)");
    printf("  BSSID: %s\n", [[iface bssid] UTF8String] ?: "(null/redacted)");
    printf("  Channel: %ld (band: %ld)\n",
           (long)[[iface wlanChannel] channelNumber],
           (long)[[iface wlanChannel] channelBand]);
    printf("  Country: %s\n", [[iface countryCode] UTF8String] ?: "(null)");
    printf("  PHY Mode: %ld\n", (long)[iface activePHYMode]);
    printf("  Security: %ld\n", (long)[iface security]);
    printf("  TX Power: %ld dBm\n", (long)[iface transmitPower]);
    printf("  TX Rate: %.1f Mbps\n", [iface transmitRate]);
    printf("  RSSI: %ld dBm\n", (long)[iface rssiValue]);
    printf("  Noise: %ld dBm\n", (long)[iface noiseMeasurement]);
    printf("  Hardware: %s\n", [[iface hardwareAddress] UTF8String] ?: "(null)");

    /* Check supported WiFi modes */
    printf("\n  Supported Modes:\n");
    NSSet *modes = [iface supportedWLANChannels];
    if (modes) {
        /* Count channels by band */
        int band2g = 0, band5g = 0, band6g = 0;
        for (CWChannel *ch in modes) {
            switch ([ch channelBand]) {
                case kCWChannelBand2GHz: band2g++; break;
                case kCWChannelBand5GHz: band5g++; break;
                case 3: band6g++; break; /* kCWChannelBand6GHz */
                default: break;
            }
        }
        printf("    2.4 GHz channels: %d\n", band2g);
        printf("    5 GHz channels: %d\n", band5g);
        printf("    6 GHz channels: %d\n", band6g);
    }

    /* Check for private methods */
    printf("\n  Private CoreWLAN Methods:\n");
    unsigned int methodCount = 0;
    Method *methods = class_copyMethodList([CWInterface class], &methodCount);
    int interesting = 0;
    for (unsigned int i = 0; i < methodCount; i++) {
        NSString *sel = NSStringFromSelector(method_getName(methods[i]));
        if ([sel containsString:@"monitor"] || [sel containsString:@"Monitor"] ||
            [sel containsString:@"inject"] || [sel containsString:@"Inject"] ||
            [sel containsString:@"NAN"] || [sel containsString:@"nan"] ||
            [sel containsString:@"aware"] || [sel containsString:@"Aware"] ||
            [sel containsString:@"p2p"] || [sel containsString:@"P2P"] ||
            [sel containsString:@"debug"] || [sel containsString:@"Debug"] ||
            [sel containsString:@"raw"] || [sel containsString:@"Raw"] ||
            [sel containsString:@"capture"] || [sel containsString:@"Capture"] ||
            [sel containsString:@"sniff"] || [sel containsString:@"Sniff"]) {
            printf("    %s\n", [sel UTF8String]);
            interesting++;
        }
    }
    free(methods);
    printf("    Total interesting: %d / %u\n", interesting, methodCount);

    /* Check CWWiFiClient methods too */
    methods = class_copyMethodList([CWWiFiClient class], &methodCount);
    for (unsigned int i = 0; i < methodCount; i++) {
        NSString *sel = NSStringFromSelector(method_getName(methods[i]));
        if ([sel containsString:@"monitor"] || [sel containsString:@"Monitor"] ||
            [sel containsString:@"NAN"] || [sel containsString:@"nan"] ||
            [sel containsString:@"aware"] || [sel containsString:@"Aware"] ||
            [sel containsString:@"debug"] || [sel containsString:@"sniff"]) {
            printf("    CWWiFiClient: %s\n", [sel UTF8String]);
        }
    }
    free(methods);
}

/* Test 3: WiFi IOKit service enumeration */
static void testWiFiIOKitServices(void) {
    printf("\n=== Test 3: WiFi IOKit Service Enumeration ===\n");

    /* Get full IORegistry for WiFi */
    io_registry_entry_t root = IORegistryGetRootEntry(kIOMainPortDefault);
    io_iterator_t iter;
    IORegistryEntryCreateIterator(root, kIOServicePlane,
        kIORegistryIterateRecursively, &iter);

    io_registry_entry_t entry;
    while ((entry = IOIteratorNext(iter))) {
        io_name_t name;
        IORegistryEntryGetName(entry, name);

        if (strstr(name, "WiFi") || strstr(name, "wifi") ||
            strstr(name, "80211") || strstr(name, "WLAN") ||
            strstr(name, "wlan") || strstr(name, "Sunrise") ||
            strstr(name, "sunrise") || strstr(name, "Izuba") ||
            strstr(name, "MTK") || strstr(name, "mtk") ||
            strstr(name, "NAN") || strstr(name, "P2P") ||
            strstr(name, "AirPort") || strstr(name, "airport")) {

            io_name_t className;
            IOObjectGetClass(entry, className);
            printf("  %s (%s)\n", name, className);

            /* Check for UserClient creation */
            io_connect_t conn;
            kern_return_t kr = IOServiceOpen(entry, mach_task_self(), 0, &conn);
            if (kr == KERN_SUCCESS) {
                printf("    [+] Opens from unprivileged!\n");
                IOServiceClose(conn);
            }
        }
        IOObjectRelease(entry);
    }
    IOObjectRelease(iter);
    IOObjectRelease(root);
}

/* Test 4: Apple80211 IOCTL probing via socket */
static void testApple80211IOCTLs(void) {
    printf("\n=== Test 4: Apple80211 IOCTL Probing ===\n");

    /* Get interface name */
    CWInterface *iface = [[CWWiFiClient sharedWiFiClient] interface];
    if (!iface) { printf("  [-] No interface\n"); return; }

    const char *ifname = [[iface interfaceName] UTF8String];
    printf("  Interface: %s\n", ifname);

    /* Try SIOCGA80211 ioctl */
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { printf("  [-] Socket failed\n"); return; }

    /* Apple80211 IOCTLs use the SIOCGA80211/SIOCSA80211 mechanism */
    /* SIOCGA80211 = _IOWR('i', 200, struct apple80211req) = 0xc0c86948 */
    /* SIOCSA80211 = _IOWR('i', 201, struct apple80211req) = 0xc0c86949 */

    struct apple80211req {
        char req_if_name[16];
        uint32_t req_type;
        uint32_t req_val;
        uint32_t req_len;
        void *req_data;
    };

    /* Key IOCTLs to test */
    struct {
        uint32_t type;
        const char *name;
        int is_set; /* 0=get, 1=set */
    } ioctls[] = {
        /* Monitor mode */
        { 340, "MONITOR_MODE (get)", 0 },
        { 341, "MONITOR_MODE_2 (get)", 0 },
        /* NAN/WiFi Aware */
        { 400, "NAN_START (get)", 0 },
        { 401, "NAN_STOP (get)", 0 },
        { 402, "NAN_CONFIG (get)", 0 },
        { 403, "NAN_PUBLISH (get)", 0 },
        { 404, "NAN_SUBSCRIBE (get)", 0 },
        /* Packet injection */
        { 450, "RAW_TX (get)", 0 },
        { 451, "INJECT (get)", 0 },
        /* Debug/DEV commands */
        { 500, "DEBUG_CMD (get)", 0 },
        { 501, "DEV_CMD (get)", 0 },
        { 502, "MFG_CMD (get)", 0 },
        /* Standard useful ones */
        { 1, "SSID (get)", 0 },
        { 4, "CHANNEL (get)", 0 },
        { 5, "TX_POWER (get)", 0 },
        { 12, "CAPABILITIES (get)", 0 },
        { 13, "SUPPORTED_CHANNELS (get)", 0 },
        { 57, "DRIVER_VERSION (get)", 0 },
        { 67, "HARDWARE_VERSION (get)", 0 },
        { 90, "MCS_INDEX (get)", 0 },
        { 28, "LOCALE (get)", 0 },
        /* Scan range */
        { 82, "SCAN_REQ (get)", 0 },
        { 100, "IOCTL_100 (get)", 0 },
        { 150, "IOCTL_150 (get)", 0 },
        { 200, "IOCTL_200 (get)", 0 },
        { 250, "IOCTL_250 (get)", 0 },
        { 300, "IOCTL_300 (get)", 0 },
        { 350, "IOCTL_350 (get)", 0 },
    };

    uint8_t data_buf[4096];

    for (int i = 0; i < sizeof(ioctls)/sizeof(ioctls[0]); i++) {
        memset(data_buf, 0, sizeof(data_buf));

        struct apple80211req req;
        memset(&req, 0, sizeof(req));
        strlcpy(req.req_if_name, ifname, sizeof(req.req_if_name));
        req.req_type = ioctls[i].type;
        req.req_val = 0;
        req.req_len = sizeof(data_buf);
        req.req_data = data_buf;

        int ret = ioctl(sock, 0xc0286948, &req); /* SIOCGA80211 */
        int err = errno;

        if (ret == 0) {
            printf("  [+] %3u %-30s → SUCCESS (len=%u)\n",
                   ioctls[i].type, ioctls[i].name, req.req_len);

            /* Show first few bytes of response */
            if (req.req_len > 0) {
                printf("      Data: ");
                int show = req.req_len < 64 ? req.req_len : 64;
                for (int j = 0; j < show; j++)
                    printf("%02x", data_buf[j]);
                if (req.req_len > 64) printf("...");
                printf("\n");

                /* Try to interpret as string */
                int hasNull = 0;
                for (int j = 0; j < (int)req.req_len; j++) {
                    if (data_buf[j] == 0) { hasNull = 1; break; }
                }
                if (hasNull && data_buf[0] >= 0x20 && data_buf[0] < 0x7f) {
                    printf("      String: %s\n", data_buf);
                }
            }
        } else {
            if (err == EOPNOTSUPP) {
                /* Skip unsupported — too many */
            } else if (err == EPERM) {
                printf("  [!] %3u %-30s → EPERM (needs root/entitlement)\n",
                       ioctls[i].type, ioctls[i].name);
            } else if (err == EINVAL) {
                printf("  [-] %3u %-30s → EINVAL (exists but wrong args)\n",
                       ioctls[i].type, ioctls[i].name);
            } else if (err != EOPNOTSUPP && err != ENXIO) {
                printf("  [-] %3u %-30s → errno=%d (%s)\n",
                       ioctls[i].type, ioctls[i].name, err, strerror(err));
            }
        }
    }

    /* Now scan a wider range for unexpected accessible IOCTLs */
    printf("\n  --- Wide IOCTL Scan (0-550) ---\n");
    int accessible = 0, eperm = 0, einval = 0, other = 0;

    for (uint32_t type = 0; type <= 550; type++) {
        memset(data_buf, 0, sizeof(data_buf));

        struct apple80211req req;
        memset(&req, 0, sizeof(req));
        strlcpy(req.req_if_name, ifname, sizeof(req.req_if_name));
        req.req_type = type;
        req.req_val = 0;
        req.req_len = sizeof(data_buf);
        req.req_data = data_buf;

        int ret = ioctl(sock, 0xc0286948, &req);
        int err = errno;

        if (ret == 0) {
            accessible++;
            printf("    [+] IOCTL %3u → SUCCESS (len=%u)", type, req.req_len);
            if (req.req_len > 0 && req.req_len <= 16) {
                printf(" data:");
                for (int j = 0; j < (int)req.req_len; j++)
                    printf("%02x", data_buf[j]);
            }
            printf("\n");
        } else if (err == EPERM) {
            eperm++;
        } else if (err == EINVAL) {
            einval++;
        } else if (err != EOPNOTSUPP && err != ENXIO) {
            other++;
        }
    }

    printf("\n  Wide scan results (0-550):\n");
    printf("    Accessible: %d\n", accessible);
    printf("    EPERM (root-gated): %d\n", eperm);
    printf("    EINVAL (exists, wrong args): %d\n", einval);
    printf("    Other errors: %d\n", other);

    /* Test SET IOCTLs for monitor mode */
    printf("\n  --- Monitor Mode SET Attempts ---\n");

    for (uint32_t mmType = 339; mmType <= 345; mmType++) {
        struct apple80211req req;
        memset(&req, 0, sizeof(req));
        strlcpy(req.req_if_name, ifname, sizeof(req.req_if_name));
        req.req_type = mmType;
        req.req_val = 1; /* enable */
        req.req_len = 0;
        req.req_data = NULL;

        int ret = ioctl(sock, 0xc0286949, &req); /* SIOCSA80211 (set) */
        int err = errno;

        printf("    SET %u val=1 → %s\n", mmType,
               ret == 0 ? "SUCCESS(!)" :
               err == EPERM ? "EPERM" :
               err == EOPNOTSUPP ? "EOPNOTSUPP" :
               strerror(err));
    }

    close(sock);
}

/* Test 5: Check for NAN/WiFi Aware framework */
static void testNANFramework(void) {
    printf("\n=== Test 5: NAN/WiFi Aware Framework ===\n");

    /* Try loading NearbyInteraction framework */
    void *ni = dlopen("/System/Library/Frameworks/NearbyInteraction.framework/"
                       "NearbyInteraction", RTLD_NOW);
    if (ni) {
        printf("  [+] NearbyInteraction.framework loaded\n");

        /* Check for NAN-related classes */
        unsigned int count = 0;
        Class *classes = objc_copyClassList(&count);
        for (unsigned int i = 0; i < count; i++) {
            const char *name = class_getName(classes[i]);
            if (name && (strstr(name, "NAN") || strstr(name, "Aware") ||
                         strstr(name, "NI") || strstr(name, "Nearby"))) {
                printf("    %s\n", name);
            }
        }
        free(classes);
        dlclose(ni);
    } else {
        printf("  [-] NearbyInteraction not available: %s\n", dlerror());
    }

    /* Check for WiFiAware private framework */
    void *wa = dlopen("/System/Library/PrivateFrameworks/"
                       "WiFiAware.framework/WiFiAware", RTLD_NOW);
    if (wa) {
        printf("  [+] WiFiAware.framework loaded\n");

        unsigned int count = 0;
        Class *classes = objc_copyClassList(&count);
        for (unsigned int i = 0; i < count; i++) {
            const char *name = class_getName(classes[i]);
            if (name && (strstr(name, "WiFiAware") || strstr(name, "NAN") ||
                         strstr(name, "WA") || strstr(name, "Aware"))) {
                printf("    %s\n", name);
            }
        }
        free(classes);
        dlclose(wa);
    } else {
        printf("  [-] WiFiAware.framework not found\n");
    }

    /* Check for NAN launchd services */
    printf("\n  NAN/Aware related services:\n");
    NSTask *task = [[NSTask alloc] init];
    task.executableURL = [NSURL fileURLWithPath:@"/bin/launchctl"];
    task.arguments = @[@"list"];
    NSPipe *pipe = [NSPipe pipe];
    task.standardOutput = pipe;
    task.standardError = [NSPipe pipe];
    @try {
        [task launch];
        [task waitUntilExit];
        NSData *data = [[pipe fileHandleForReading] readDataToEndOfFile];
        NSString *output = [[NSString alloc] initWithData:data
            encoding:NSUTF8StringEncoding];
        for (NSString *line in [output componentsSeparatedByString:@"\n"]) {
            NSString *l = [line lowercaseString];
            if ([l containsString:@"nan"] || [l containsString:@"aware"] ||
                [l containsString:@"nearby"] || [l containsString:@"sharingd"] ||
                [l containsString:@"airdrop"]) {
                printf("    %s\n", [line UTF8String]);
            }
        }
    } @catch (NSException *e) {}
}

/* Test 6: WiFi diagnostic / debug commands */
static void testWiFiDebugCommands(void) {
    printf("\n=== Test 6: WiFi Debug/DEV/MFG Commands ===\n");

    /* Check for airport command-line tool */
    NSFileManager *fm = [NSFileManager defaultManager];
    NSArray *paths = @[
        @"/System/Library/PrivateFrameworks/Apple80211.framework/Versions/A/Resources/airport",
        @"/usr/sbin/airport",
        @"/usr/local/bin/airport",
    ];

    for (NSString *path in paths) {
        if ([fm fileExistsAtPath:path]) {
            printf("  [+] airport found at: %s\n", [path UTF8String]);

            /* Run basic commands */
            NSTask *task = [[NSTask alloc] init];
            task.executableURL = [NSURL fileURLWithPath:path];
            task.arguments = @[@"-I"]; /* info */
            NSPipe *pipe = [NSPipe pipe];
            task.standardOutput = pipe;
            task.standardError = pipe;
            @try {
                [task launch];
                [task waitUntilExit];
                NSData *data = [[pipe fileHandleForReading] readDataToEndOfFile];
                NSString *output = [[NSString alloc] initWithData:data
                    encoding:NSUTF8StringEncoding];
                printf("  airport -I output:\n%s\n", [output UTF8String]);
            } @catch (NSException *e) {
                printf("  airport error: %s\n", [[e reason] UTF8String]);
            }
            break;
        }
    }

    /* Check Apple80211 framework for debug symbols */
    void *fw = dlopen("/System/Library/PrivateFrameworks/"
                       "Apple80211.framework/Apple80211", RTLD_NOW);
    if (fw) {
        printf("  [+] Apple80211.framework loaded\n");

        const char *debugSyms[] = {
            "Apple80211GetInfoCopy",
            "Apple80211GetPower",
            "Apple80211SetPower",
            "Apple80211SetMonitorMode",
            "Apple80211GetMonitorMode",
            "Apple80211ScanAsync",
            "Apple80211BindToInterface",
            "Apple80211Open",
            "Apple80211Close",
            "Apple80211Get",
            "Apple80211Set",
            "Apple80211Associate",
            "Apple80211Disassociate",
            "Apple80211StartMonitorMode",
            "Apple80211StopMonitorMode",
            "Apple80211SendRawFrame",
            "Apple80211InjectPacket",
            NULL
        };

        for (int i = 0; debugSyms[i]; i++) {
            void *sym = dlsym(fw, debugSyms[i]);
            if (sym) printf("    [+] %s: %p\n", debugSyms[i], sym);
        }

        dlclose(fw);
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("MT7932 WiFi Advanced Feature Probe — Phase 22.3\n\n");

        io_connect_t wifiConn = openWiFiUserClient();
        testCoreWLANInterface();
        testWiFiIOKitServices();
        testApple80211IOCTLs();
        testNANFramework();
        testWiFiDebugCommands();

        if (wifiConn) IOServiceClose(wifiConn);

        printf("\n=== Complete ===\n");
    }
    return 0;
}
