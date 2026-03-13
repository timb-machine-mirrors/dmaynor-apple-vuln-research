/*
 * skywalk_probe.c — Skywalk network stack channel/nexus probing
 *
 * Tests what Skywalk syscalls are reachable from unprivileged userspace.
 * Skywalk is Apple's next-gen network stack (kernel bypass, channels, nexus).
 * This probes: channel creation, nexus registration, flowswitch access.
 *
 * Authorized security research tool.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/syscall.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <dlfcn.h>

/* Skywalk-related syscall numbers (macOS 26, arm64) */
/* These are discovered from the syscall table enumeration */

/* Try to find Skywalk channel via libsystem_kernel */
typedef void* os_channel_t;
typedef void* os_nexus_controller_t;

int main(void) {
    printf("=== Skywalk Network Stack Probe ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n\n");

    /* Phase 1: Check what Skywalk interfaces exist */
    printf("--- Phase 1: Skywalk Interface Enumeration ---\n");

    /* Check for nexusctl device */
    int nxctl = open("/dev/nexus", 0);
    printf("  /dev/nexus: %s\n", nxctl >= 0 ? "OPEN" : strerror(errno));
    if (nxctl >= 0) close(nxctl);

    nxctl = open("/dev/skywalk", 0);
    printf("  /dev/skywalk: %s\n", nxctl >= 0 ? "OPEN" : strerror(errno));
    if (nxctl >= 0) close(nxctl);

    nxctl = open("/dev/fsctl", 0);
    printf("  /dev/fsctl: %s\n", nxctl >= 0 ? "OPEN" : strerror(errno));
    if (nxctl >= 0) close(nxctl);

    /* Phase 2: Check for Skywalk dynamic libraries */
    printf("\n--- Phase 2: Skywalk Libraries ---\n");
    const char *libs[] = {
        "/usr/lib/libnetwork.dylib",
        "/usr/lib/libsystem_kernel.dylib",
        "/System/Library/PrivateFrameworks/SkyWalk.framework/SkyWalk",
        "/System/Library/PrivateFrameworks/NetworkExtension.framework/NetworkExtension",
        "/System/Library/PrivateFrameworks/Skywalk.framework/Skywalk",
        NULL
    };

    for (int i = 0; libs[i]; i++) {
        void *h = dlopen(libs[i], RTLD_LAZY | RTLD_NOLOAD);
        if (!h) h = dlopen(libs[i], RTLD_LAZY);
        if (h) {
            printf("  %s: LOADED\n", libs[i]);
            /* Look for channel/nexus symbols */
            const char *syms[] = {
                "os_channel_create", "os_nexus_controller_create",
                "os_channel_attr_create", "os_nexus_attr_create",
                "os_channel_get_fd", "os_channel_sync",
                "__channel_open", "__nexus_open", "__nexus_register",
                "nxctl_open", "nxctl_close",
                "os_channel_ring_get", "os_channel_slot_get",
                NULL
            };
            for (int j = 0; syms[j]; j++) {
                void *s = dlsym(h, syms[j]);
                if (s) printf("    %s: %p\n", syms[j], s);
            }
        } else {
            printf("  %s: not found\n", libs[i]);
        }
    }

    /* Phase 3: Try Skywalk-related ioctls on a socket */
    printf("\n--- Phase 3: Socket-level Skywalk ioctls ---\n");
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock >= 0) {
        /* SIOCGSKYWALKFLAGS and related */
        struct ifreq ifr;
        memset(&ifr, 0, sizeof(ifr));
        strlcpy(ifr.ifr_name, "en0", sizeof(ifr.ifr_name));

        /* Standard network ioctls to see what's available */
        unsigned long ioctls[] = {
            0xc0206969, /* SIOCGIFFLAGS */
            0xc0206925, /* SIOCGIFMETRIC */
            0xc020692b, /* SIOCGIFPHYS */
            0xc0206963, /* SIOCGIFMEDIA */
            0xc0686980, /* Skywalk-related? */
            0xc0686981,
            0xc0686982,
            0xc0686990, /* SIOCGSKYWALKCHANNELFLAGS? */
            0xc0686991,
            0xc06869a0,
            0
        };
        for (int i = 0; ioctls[i]; i++) {
            int r = ioctl(sock, ioctls[i], &ifr);
            if (r == 0)
                printf("  ioctl(0x%lx) on en0: SUCCESS\n", ioctls[i]);
            else if (errno != ENOTTY && errno != EINVAL)
                printf("  ioctl(0x%lx) on en0: %s (errno=%d)\n", ioctls[i], strerror(errno), errno);
        }
        close(sock);
    }

    /* Phase 4: Skywalk syscalls — channel_open, nexus_open */
    printf("\n--- Phase 4: Skywalk Syscalls ---\n");

    /* Try the __channel_open syscall (SYS___channel_open = 500 on some platforms) */
    /* On macOS arm64, Skywalk syscalls are in the 500+ range */
    /* We need to probe to find the actual numbers */
    printf("  Testing potential Skywalk syscall range (500-530)...\n");
    for (int sn = 500; sn <= 530; sn++) {
        errno = 0;
        long r = syscall(sn, 0, 0, 0, 0, 0, 0);
        if (errno == ENOSYS) continue; /* Not a valid syscall */
        printf("  syscall(%d): ret=%ld errno=%d (%s)\n", sn, r, errno, strerror(errno));
    }

    /* Also test higher ranges where Apple sometimes puts new syscalls */
    printf("  Testing syscall range (540-560)...\n");
    for (int sn = 540; sn <= 560; sn++) {
        errno = 0;
        long r = syscall(sn, 0, 0, 0, 0, 0, 0);
        if (errno == ENOSYS) continue;
        printf("  syscall(%d): ret=%ld errno=%d (%s)\n", sn, r, errno, strerror(errno));
    }

    /* Phase 5: Enumerate Skywalk-related kexts */
    printf("\n--- Phase 5: Skywalk Kernel Extensions ---\n");
    FILE *fp = popen("kextstat 2>/dev/null | grep -i 'skywalk\\|flowswitch\\|nexus\\|channel' | head -20", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp))
            printf("  %s", line);
        pclose(fp);
    }

    /* Phase 6: Check network extension entitlements */
    printf("\n--- Phase 6: Network Extension / Skywalk services ---\n");
    fp = popen("ioreg -l 2>/dev/null | grep -i 'skywalk\\|nexus.*provider\\|flowswitch' | head -20", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp))
            printf("  %s", line);
        pclose(fp);
    }

    /* Phase 7: Try to create a raw packet capture (BPF) channel */
    printf("\n--- Phase 7: BPF Access ---\n");
    for (int i = 0; i < 4; i++) {
        char bpf[32];
        snprintf(bpf, sizeof(bpf), "/dev/bpf%d", i);
        int fd = open(bpf, 2); /* O_RDWR */
        if (fd >= 0) {
            printf("  %s: OPEN (fd=%d)\n", bpf, fd);
            close(fd);
        } else {
            printf("  %s: %s\n", bpf, strerror(errno));
        }
    }

    printf("\nDone.\n");
    return 0;
}
