/*
 * Skywalk Deep Probe — Phase 8.10.3 continued
 * Target: MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
 *
 * Use actual libsystem_kernel wrappers instead of raw syscall numbers.
 * Test nexus controller creation and channel opening.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <dlfcn.h>
#include <uuid/uuid.h>
#include <mach/mach.h>
#include <sys/sysctl.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

/* Skywalk nexus types from XNU headers */
#define NEXUS_TYPE_USER_PIPE      1
#define NEXUS_TYPE_KERNEL_PIPE    2
#define NEXUS_TYPE_NET_IF         3
#define NEXUS_TYPE_FLOW_SWITCH    4
#define NEXUS_TYPE_MONITOR        5

/* Channel ring direction */
#define CHANNEL_DIR_TX_RX     0
#define CHANNEL_DIR_TX        1
#define CHANNEL_DIR_RX        2

/*
 * Function pointer types for Skywalk kernel interfaces
 * These are the actual kernel trap wrappers in libsystem_kernel
 */
typedef int (*nexus_open_fn)(void);
typedef int (*nexus_register_fn)(int ctl_fd, const void *reg, size_t reg_len);
typedef int (*nexus_create_fn)(int ctl_fd, const uuid_t prov_uuid,
    const void *init, size_t init_len);
typedef int (*nexus_destroy_fn)(int ctl_fd, const uuid_t instance_uuid);
typedef int (*nexus_deregister_fn)(int ctl_fd, const uuid_t prov_uuid);
typedef int (*nexus_get_opt_fn)(int ctl_fd, uint32_t opt, void *aoptval, uint32_t *aoptlen);
typedef int (*nexus_set_opt_fn)(int ctl_fd, uint32_t opt, const void *aoptval, uint32_t aoptlen);

typedef int (*channel_open_fn)(const uuid_t uuid, uint32_t port,
    uint32_t flags, void *init, size_t init_len);
typedef int (*channel_get_info_fn)(int fd, void *info, size_t info_len);
typedef int (*channel_sync_fn)(int fd, uint32_t mode, uint32_t flags);
typedef int (*channel_get_opt_fn)(int fd, uint32_t opt, void *optval, uint32_t *optlen);
typedef int (*channel_set_opt_fn)(int fd, uint32_t opt, const void *optval, uint32_t optlen);

/* Higher-level os_* API types */
typedef void *os_nexus_controller_t;
typedef void *os_channel_t;
typedef void *os_channel_attr_t;

typedef os_nexus_controller_t (*os_nexus_controller_create_fn)(void);
typedef os_channel_attr_t (*os_channel_attr_create_fn)(void);
typedef os_channel_t (*os_channel_create_fn)(const uuid_t uuid, uint32_t port, uint32_t flags);

static void *sk_handle = NULL;

static void *sk_sym(const char *name) {
    void *sym = dlsym(sk_handle, name);
    return sym;
}

/*
 * Test 1: Nexus controller open
 */
static void test_nexus_open(void) {
    printf("=== Test 1: Nexus Controller Open ===\n\n");

    nexus_open_fn nx_open = (nexus_open_fn)sk_sym("__nexus_open");
    if (!nx_open) {
        printf("  __nexus_open: NOT FOUND\n");
        return;
    }

    errno = 0;
    int ctl_fd = nx_open();
    printf("  __nexus_open(): fd=%d errno=%d (%s)\n", ctl_fd, errno, strerror(errno));

    if (ctl_fd < 0) {
        printf("  BLOCKED — nexus controller not accessible from unprivileged\n\n");
        return;
    }

    printf("  *** NEXUS CONTROLLER OPENED (fd=%d) ***\n", ctl_fd);

    /* Test get_opt on the controller */
    nexus_get_opt_fn nx_getopt = (nexus_get_opt_fn)sk_sym("__nexus_get_opt");
    if (nx_getopt) {
        printf("\n  [Nexus get_opt probe]\n");
        for (uint32_t opt = 0; opt < 16; opt++) {
            char buf[4096] = {0};
            uint32_t len = sizeof(buf);
            errno = 0;
            int ret = nx_getopt(ctl_fd, opt, buf, &len);
            if (ret == 0) {
                printf("    opt %2u: SUCCESS len=%u [", opt, len);
                for (uint32_t i = 0; i < len && i < 32; i++)
                    printf("%02x", (unsigned char)buf[i]);
                printf("]\n");
            } else if (errno != EINVAL && errno != ENOPROTOOPT) {
                printf("    opt %2u: ret=%d errno=%d (%s)\n", opt, ret, errno, strerror(errno));
            }
        }
    }

    /* Try to register a nexus provider */
    printf("\n  [Nexus provider registration test]\n");
    nexus_register_fn nx_reg = (nexus_register_fn)sk_sym("__nexus_register");
    if (nx_reg) {
        /* Build a minimal nexus_register struct.
         * The exact format depends on the XNU version, but typically:
         * struct nxprov_reg { char name[64]; uint32_t type; ... }
         */
        struct {
            char name[64];
            uint32_t type;
            uint32_t flags;
            uint32_t ring_cnt;
            uint32_t ring_size;
            uint32_t buf_cnt;
            uint32_t buf_size;
            uint32_t max_frags;
            uint32_t max_pipes;
            uint32_t padding[8];
        } reg;
        memset(&reg, 0, sizeof(reg));

        /* Try each nexus type */
        const char *type_names[] = {"", "USER_PIPE", "KERNEL_PIPE", "NET_IF", "FLOW_SWITCH", "MONITOR"};
        for (uint32_t t = 1; t <= 5; t++) {
            snprintf(reg.name, sizeof(reg.name), "test_nexus_%u", t);
            reg.type = t;
            reg.ring_cnt = 2;
            reg.ring_size = 64;
            reg.buf_cnt = 64;
            reg.buf_size = 2048;
            reg.max_frags = 1;
            reg.max_pipes = 1;

            errno = 0;
            int ret = nx_reg(ctl_fd, &reg, sizeof(reg));
            printf("    type %u (%s): ret=%d errno=%d (%s)\n",
                   t, type_names[t], ret, errno, strerror(errno));
        }
    }

    /* Try to create a nexus instance */
    printf("\n  [Nexus instance creation test]\n");
    nexus_create_fn nx_create = (nexus_create_fn)sk_sym("__nexus_create");
    if (nx_create) {
        uuid_t prov_uuid;
        uuid_generate(prov_uuid);

        errno = 0;
        int ret = nx_create(ctl_fd, prov_uuid, NULL, 0);
        printf("    __nexus_create(random UUID): ret=%d errno=%d (%s)\n",
               ret, errno, strerror(errno));
    }

    close(ctl_fd);
    printf("\n");
}

/*
 * Test 2: Channel open
 */
static void test_channel_open(void) {
    printf("=== Test 2: Channel Open ===\n\n");

    channel_open_fn ch_open = (channel_open_fn)sk_sym("__channel_open");
    if (!ch_open) {
        printf("  __channel_open: NOT FOUND\n\n");
        return;
    }

    /* Try with zero UUID */
    uuid_t zero_uuid;
    uuid_clear(zero_uuid);
    errno = 0;
    int fd = ch_open(zero_uuid, 0, 0, NULL, 0);
    printf("  __channel_open(zero_uuid): fd=%d errno=%d (%s)\n",
           fd, errno, strerror(errno));
    if (fd >= 0) {
        printf("  *** CHANNEL OPENED ***\n");
        close(fd);
    }

    /* Try with random UUID */
    uuid_t rand_uuid;
    uuid_generate(rand_uuid);
    errno = 0;
    fd = ch_open(rand_uuid, 0, 0, NULL, 0);
    printf("  __channel_open(random_uuid): fd=%d errno=%d (%s)\n",
           fd, errno, strerror(errno));
    if (fd >= 0) {
        printf("  *** CHANNEL OPENED ***\n");
        close(fd);
    }

    /* Try different ports */
    for (uint32_t port = 0; port < 5; port++) {
        errno = 0;
        fd = ch_open(zero_uuid, port, 0, NULL, 0);
        if (fd >= 0 || errno != ENOENT) {
            printf("  __channel_open(zero, port=%u): fd=%d errno=%d (%s)\n",
                   port, fd, errno, strerror(errno));
            if (fd >= 0) close(fd);
        }
    }

    printf("\n");
}

/*
 * Test 3: os_* high-level API
 */
static void test_os_api(void) {
    printf("=== Test 3: os_* High-Level API ===\n\n");

    /* Try os_nexus_controller_create */
    os_nexus_controller_create_fn nc_create =
        (os_nexus_controller_create_fn)sk_sym("os_nexus_controller_create");
    if (nc_create) {
        errno = 0;
        os_nexus_controller_t nc = nc_create();
        printf("  os_nexus_controller_create(): %p errno=%d (%s)\n",
               nc, errno, strerror(errno));
        if (nc) printf("  *** NEXUS CONTROLLER CREATED ***\n");
    } else {
        printf("  os_nexus_controller_create: NOT FOUND\n");
    }

    /* Try os_channel_attr_create */
    os_channel_attr_create_fn ca_create =
        (os_channel_attr_create_fn)sk_sym("os_channel_attr_create");
    if (ca_create) {
        errno = 0;
        os_channel_attr_t attr = ca_create();
        printf("  os_channel_attr_create(): %p errno=%d (%s)\n",
               attr, errno, strerror(errno));
        if (attr) printf("  *** CHANNEL ATTR CREATED ***\n");
    } else {
        printf("  os_channel_attr_create: NOT FOUND\n");
    }

    printf("\n");
}

/*
 * Test 4: Enumerate existing Skywalk nexus providers via sysctl
 */
static void test_sysctl_info(void) {
    printf("=== Test 4: Skywalk sysctl Information ===\n\n");

    /* Try Skywalk-related sysctls */
    const char *sysctls[] = {
        "kern.skywalk.stats",
        "kern.skywalk.netns",
        "kern.skywalk.flowswitch",
        "kern.skywalk.nexus",
        "kern.skywalk.channel",
        "net.link.generic.system.ifcount",
        "net.link.generic.system.sk_channel_count",
    };

    for (int i = 0; i < 7; i++) {
        size_t len = 0;
        int ret = sysctlbyname(sysctls[i], NULL, &len, NULL, 0);
        printf("  %-45s ", sysctls[i]);
        if (ret == 0) {
            printf("exists (len=%zu)", len);
            if (len > 0 && len <= 8) {
                char buf[8] = {0};
                sysctlbyname(sysctls[i], buf, &len, NULL, 0);
                uint64_t val = 0;
                memcpy(&val, buf, len < 8 ? len : 8);
                printf(" = %llu", val);
            }
        } else {
            printf("errno=%d (%s)", errno, strerror(errno));
        }
        printf("\n");
    }

    printf("\n");
}

/*
 * Test 5: IOSkywalkNetworkBSDClient with different types
 */
static void test_bsd_client_types(void) {
    printf("=== Test 5: IOSkywalkNetworkBSDClient Type Sweep ===\n\n");

    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
        IOServiceMatching("IOSkywalkNetworkBSDClient"), &iter);
    if (kr != KERN_SUCCESS) return;

    io_service_t svc = IOIteratorNext(iter); /* First instance */
    if (!svc) { IOObjectRelease(iter); return; }

    for (uint32_t type = 0; type <= 20; type++) {
        io_connect_t conn = 0;
        kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
        if (kr == KERN_SUCCESS) {
            printf("  type %2u: *** OPEN ***\n", type);
            /* Scan selectors */
            for (uint32_t sel = 0; sel < 8; sel++) {
                kern_return_t kr2 = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
                if (kr2 != 0xe00002c9)
                    printf("    sel %u: 0x%08x\n", sel, kr2);
            }
            IOServiceClose(conn);
        } else if (kr != 0xe00002c7) {
            printf("  type %2u: 0x%08x\n", type, kr);
        }
    }

    IOObjectRelease(svc);
    IOObjectRelease(iter);
    printf("\n");
}

int main(int argc, char **argv) {
    printf("=== Skywalk Deep Probe — Phase 8.10.3 ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    sk_handle = dlopen("/usr/lib/system/libsystem_kernel.dylib", RTLD_NOW);
    if (!sk_handle) {
        printf("FATAL: Cannot open libsystem_kernel\n");
        return 1;
    }

    test_nexus_open();
    test_channel_open();
    test_os_api();
    test_sysctl_info();
    test_bsd_client_types();

    dlclose(sk_handle);
    printf("=== Skywalk Deep Probe Complete ===\n");
    return 0;
}
