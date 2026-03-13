/*
 * Skywalk Network Stack Probe — Phase 8.10.3
 * Target: MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
 *
 * Goals:
 * 1. Enumerate Skywalk channel syscalls available from unprivileged
 * 2. Test channel creation and packet injection
 * 3. Map nexus providers and flowswitch architecture
 * 4. Test IOSkywalk UserClients
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/syscall.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>

static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case 0: return "SUCCESS";
        case 0xe00002c2: return "NotReady";
        case 0xe00002c1: return "NotPrivileged";
        case 0xe00002e2: return "NotPermitted";
        case 0xe00002bc: return "Error";
        case 0xe00002c7: return "BadArgument";
        case 0xe00002c9: return "Unsupported";
        default: return "Other";
    }
}

/*
 * Section 1: Enumerate Skywalk IOKit services
 */
static void probe_skywalk_iokit(void) {
    printf("========================================\n");
    printf("=== Skywalk IOKit Service Enumeration ===\n");
    printf("========================================\n\n");

    const char *classes[] = {
        "IOSkywalkEthernetInterface",
        "IOSkywalkPacketQueue",
        "IOSkywalkNetworkInterface",
        "IOSkywalkNetworkBSDClient",
        "IOSkywalkChannel",
        "IOSkywalkController",
        "IOSkywalkFlowSwitch",
        "IOSkywalkBSDClient",
        "IOSkywalkPacketPoller",
        "IOSkywalkNetworkPacketQueue",
    };
    int num_classes = sizeof(classes) / sizeof(classes[0]);

    for (int c = 0; c < num_classes; c++) {
        io_iterator_t iter;
        kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
            IOServiceMatching(classes[c]), &iter);
        if (kr != KERN_SUCCESS) {
            printf("[%s] NOT MATCHABLE\n", classes[c]);
            continue;
        }

        int count = 0;
        io_service_t svc;
        while ((svc = IOIteratorNext(iter)) != 0) {
            if (count == 0) printf("[%s]\n", classes[c]);
            count++;

            io_name_t name;
            IORegistryEntryGetName(svc, name);

            /* Try to open */
            io_connect_t conn = 0;
            kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
            printf("  #%d \"%s\": IOServiceOpen=%s (0x%08x)\n",
                   count - 1, name,
                   kr == KERN_SUCCESS ? "OPEN" : err_name(kr), kr);

            if (kr == KERN_SUCCESS) {
                /* Scan selectors */
                for (uint32_t sel = 0; sel < 16; sel++) {
                    kern_return_t kr2 = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
                    if (kr2 != 0xe00002c9)
                        printf("    sel %2u: 0x%08x (%s)\n", sel, kr2, err_name(kr2));
                }
                IOServiceClose(conn);
            }

            /* Try types 1-3 */
            for (uint32_t type = 1; type <= 3; type++) {
                kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
                if (kr == KERN_SUCCESS) {
                    printf("  #%d type %u: OPEN\n", count - 1, type);
                    IOServiceClose(conn);
                }
            }

            IOObjectRelease(svc);
        }
        IOObjectRelease(iter);
        if (count == 0) printf("[%s] 0 instances\n", classes[c]);
        else printf("  Total: %d instances\n", count);
        printf("\n");
    }
}

/*
 * Section 2: Skywalk syscall probing
 *
 * macOS Skywalk uses several private syscalls and ioctl commands.
 * The key syscalls are in the SYS_* namespace but most are only
 * available through libsystem_kernel.dylib.
 */
static void probe_skywalk_syscalls(void) {
    printf("========================================\n");
    printf("=== Skywalk Syscall Probing ===\n");
    printf("========================================\n\n");

    /* Check for Skywalk-related symbols in libsystem_kernel */
    void *handle = dlopen("/usr/lib/system/libsystem_kernel.dylib", RTLD_NOW);
    if (!handle) {
        printf("Cannot open libsystem_kernel: %s\n", dlerror());
        return;
    }

    const char *symbols[] = {
        "__channel_open",
        "__channel_get_info",
        "__channel_sync",
        "__channel_get_opt",
        "__channel_set_opt",
        "__nexus_open",
        "__nexus_register",
        "__nexus_deregister",
        "__nexus_create",
        "__nexus_destroy",
        "__nexus_get_opt",
        "__nexus_set_opt",
        "os_channel_create",
        "os_nexus_controller_create",
        "os_channel_attr_create",
    };
    int num_symbols = sizeof(symbols) / sizeof(symbols[0]);

    printf("[Skywalk symbols in libsystem_kernel]\n");
    for (int i = 0; i < num_symbols; i++) {
        void *sym = dlsym(handle, symbols[i]);
        printf("  %-35s %s\n", symbols[i], sym ? "FOUND" : "not found");
    }

    /* Also check libnetwork and NetworkExtension */
    printf("\n[Skywalk symbols in other frameworks]\n");
    void *ne = dlopen("/System/Library/Frameworks/NetworkExtension.framework/NetworkExtension", RTLD_NOW);
    if (ne) {
        const char *ne_syms[] = {
            "NESkywalkChannelOpen",
            "NEFilterNewFlowDecision",
            "NEFilterPacketHandler",
        };
        for (int i = 0; i < 3; i++) {
            void *sym = dlsym(ne, ne_syms[i]);
            printf("  %-35s %s\n", ne_syms[i], sym ? "FOUND" : "not found");
        }
    }

    void *sk = dlopen("/usr/lib/libnetwork.dylib", RTLD_NOW);
    if (sk) {
        const char *sk_syms[] = {
            "nw_skywalk_channel_create",
            "nw_skywalk_ring_create",
        };
        for (int i = 0; i < 2; i++) {
            void *sym = dlsym(sk, sk_syms[i]);
            printf("  %-35s %s\n", sk_syms[i], sym ? "FOUND" : "not found");
        }
    }

    dlclose(handle);
    printf("\n");

    /* Test Skywalk syscalls directly */
    printf("[Direct syscall tests]\n");

    /* __channel_open: syscall 480 on macOS (varies) */
    /* We test with invalid args to see if the syscall exists */
    errno = 0;
    long ret = syscall(480, NULL, 0, 0, 0, 0);
    printf("  syscall(480) __channel_open:     ret=%ld errno=%d (%s)\n",
           ret, errno, strerror(errno));

    errno = 0;
    ret = syscall(481, NULL, 0, 0);
    printf("  syscall(481) __channel_get_info:  ret=%ld errno=%d (%s)\n",
           ret, errno, strerror(errno));

    errno = 0;
    ret = syscall(482, 0, 0, 0);
    printf("  syscall(482) __channel_sync:      ret=%ld errno=%d (%s)\n",
           ret, errno, strerror(errno));

    errno = 0;
    ret = syscall(483, 0, 0, 0, 0);
    printf("  syscall(483) __channel_get_opt:   ret=%ld errno=%d (%s)\n",
           ret, errno, strerror(errno));

    errno = 0;
    ret = syscall(484, 0, 0, 0, 0);
    printf("  syscall(484) __channel_set_opt:   ret=%ld errno=%d (%s)\n",
           ret, errno, strerror(errno));

    /* Nexus syscalls (500+) */
    errno = 0;
    ret = syscall(500, 0, 0, 0);
    printf("  syscall(500) __nexus_open:        ret=%ld errno=%d (%s)\n",
           ret, errno, strerror(errno));

    errno = 0;
    ret = syscall(501, 0, 0, 0);
    printf("  syscall(501) __nexus_register:    ret=%ld errno=%d (%s)\n",
           ret, errno, strerror(errno));

    errno = 0;
    ret = syscall(502, 0, 0);
    printf("  syscall(502) __nexus_deregister:  ret=%ld errno=%d (%s)\n",
           ret, errno, strerror(errno));

    errno = 0;
    ret = syscall(503, 0, 0, 0, 0);
    printf("  syscall(503) __nexus_create:      ret=%ld errno=%d (%s)\n",
           ret, errno, strerror(errno));

    errno = 0;
    ret = syscall(504, 0, 0);
    printf("  syscall(504) __nexus_destroy:     ret=%ld errno=%d (%s)\n",
           ret, errno, strerror(errno));

    errno = 0;
    ret = syscall(505, 0, 0, 0, 0);
    printf("  syscall(505) __nexus_get_opt:     ret=%ld errno=%d (%s)\n",
           ret, errno, strerror(errno));

    errno = 0;
    ret = syscall(506, 0, 0, 0, 0);
    printf("  syscall(506) __nexus_set_opt:     ret=%ld errno=%d (%s)\n",
           ret, errno, strerror(errno));

    printf("\n");
}

/*
 * Section 3: Network interface enumeration
 */
static void probe_network_interfaces(void) {
    printf("========================================\n");
    printf("=== Network Interface / Nexus Mapping ===\n");
    printf("========================================\n\n");

    /* List all network interfaces via IOKit */
    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
        IOServiceMatching("IONetworkInterface"), &iter);
    if (kr != KERN_SUCCESS) {
        printf("Cannot enumerate IONetworkInterface\n");
        return;
    }

    io_service_t svc;
    int count = 0;
    while ((svc = IOIteratorNext(iter)) != 0) {
        io_name_t name;
        IORegistryEntryGetName(svc, name);

        CFStringRef bsd = IORegistryEntrySearchCFProperty(svc, kIOServicePlane,
            CFSTR("BSD Name"), kCFAllocatorDefault, 0);
        char bsd_name[64] = "n/a";
        if (bsd) {
            CFStringGetCString(bsd, bsd_name, sizeof(bsd_name), kCFStringEncodingUTF8);
            CFRelease(bsd);
        }

        /* Get the Skywalk-related properties */
        CFTypeRef sk_type = IORegistryEntrySearchCFProperty(svc, kIOServicePlane,
            CFSTR("skywalk"), kCFAllocatorDefault, kIORegistryIterateRecursively);

        printf("  %-30s bsd=%-8s skywalk=%s\n", name, bsd_name,
               sk_type ? "yes" : "no");
        if (sk_type) CFRelease(sk_type);

        IOObjectRelease(svc);
        count++;
    }
    IOObjectRelease(iter);
    printf("  Total: %d interfaces\n\n", count);

    /* Enumerate Skywalk nexus controllers */
    kr = IOServiceGetMatchingServices(kIOMainPortDefault,
        IOServiceMatching("IOSkywalkController"), &iter);
    if (kr == KERN_SUCCESS) {
        printf("[IOSkywalkController instances]\n");
        int nc = 0;
        while ((svc = IOIteratorNext(iter)) != 0) {
            io_name_t name;
            IORegistryEntryGetName(svc, name);
            printf("  #%d: %s\n", nc, name);

            /* Get children to see attached nexuses */
            io_iterator_t child_iter;
            if (IORegistryEntryGetChildIterator(svc, kIOServicePlane, &child_iter) == KERN_SUCCESS) {
                io_service_t child;
                while ((child = IOIteratorNext(child_iter)) != 0) {
                    io_name_t cn;
                    IORegistryEntryGetName(child, cn);

                    io_name_t ccls;
                    IOObjectGetClass(child, ccls);
                    printf("    child: %s (%s)\n", cn, ccls);
                    IOObjectRelease(child);
                }
                IOObjectRelease(child_iter);
            }

            IOObjectRelease(svc);
            nc++;
        }
        IOObjectRelease(iter);
        if (nc == 0) printf("  (none)\n");
        printf("\n");
    }

    /* Check for flowswitch */
    io_service_t fs = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("IOSkywalkFlowSwitch"));
    if (fs) {
        printf("[IOSkywalkFlowSwitch] FOUND\n");
        io_connect_t conn = 0;
        kr = IOServiceOpen(fs, mach_task_self(), 0, &conn);
        printf("  IOServiceOpen: 0x%08x (%s)\n", kr, kr == 0 ? "OPEN" : err_name(kr));
        if (conn) IOServiceClose(conn);
        IOObjectRelease(fs);
    } else {
        printf("[IOSkywalkFlowSwitch] NOT FOUND\n");
    }
    printf("\n");
}

/*
 * Section 4: Skywalk nw_xxx API probing via libnetwork
 */
static void probe_skywalk_api(void) {
    printf("========================================\n");
    printf("=== Skywalk API Availability ===\n");
    printf("========================================\n\n");

    /* Check if os_channel APIs exist */
    void *handle = dlopen("/usr/lib/libsystem_kernel.dylib", RTLD_NOW);
    if (!handle) return;

    /* __channel_open signature: int __channel_open(const uuid_t, uint32_t port,
     *   uint32_t flags, void *init_args, size_t init_args_size) */
    typedef int (*channel_open_fn)(const void *, uint32_t, uint32_t, void *, size_t);
    channel_open_fn ch_open = (channel_open_fn)dlsym(handle, "__channel_open");

    if (ch_open) {
        printf("[__channel_open found — testing with invalid UUID]\n");
        /* Use a zero UUID to test error handling */
        unsigned char zero_uuid[16] = {0};
        errno = 0;
        int fd = ch_open(zero_uuid, 0, 0, NULL, 0);
        printf("  __channel_open(zero_uuid, 0, 0): fd=%d errno=%d (%s)\n",
               fd, errno, strerror(errno));
        if (fd >= 0) {
            printf("  *** CHANNEL OPENED ***\n");
            close(fd);
        }
    }

    /* __nexus_open */
    typedef int (*nexus_open_fn)(uint32_t, void *, size_t);
    nexus_open_fn nx_open = (nexus_open_fn)dlsym(handle, "__nexus_open");
    if (nx_open) {
        printf("[__nexus_open found — testing]\n");
        errno = 0;
        int fd = nx_open(0, NULL, 0);
        printf("  __nexus_open(0, NULL, 0): fd=%d errno=%d (%s)\n",
               fd, errno, strerror(errno));
        if (fd >= 0) close(fd);
    }

    dlclose(handle);
    printf("\n");
}

int main(int argc, char **argv) {
    printf("=== Skywalk Network Stack Probe — Phase 8.10.3 ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    probe_skywalk_iokit();
    probe_skywalk_syscalls();
    probe_network_interfaces();
    probe_skywalk_api();

    printf("=== Skywalk Probe Complete ===\n");
    return 0;
}
