/*
 * skywalk_probe2.c — Fork-isolated Skywalk network stack probe
 *
 * Each test phase runs in a forked child to prevent SIGABRT from
 * killing the entire probe.
 *
 * Authorized security research tool.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/syscall.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <dlfcn.h>

static void run_phase(const char *name, void (*fn)(void)) {
    printf("--- %s ---\n", name);
    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
        fn();
        fflush(stdout);
        _exit(0);
    }
    int status;
    for (int w = 0; w < 100; w++) {
        if (waitpid(pid, &status, WNOHANG) > 0) {
            if (WIFSIGNALED(status))
                printf("  [CRASHED: signal %d]\n", WTERMSIG(status));
            goto done;
        }
        usleep(100000);
    }
    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
    printf("  [TIMEOUT — killed]\n");
done:
    printf("\n");
    fflush(stdout);
}

static void phase_devices(void) {
    const char *devs[] = {
        "/dev/nexus", "/dev/skywalk", "/dev/fsctl", "/dev/flowswitch",
        "/dev/channel", "/dev/utun", "/dev/ndrv0", NULL
    };
    for (int i = 0; devs[i]; i++) {
        int fd = open(devs[i], O_RDWR);
        if (fd >= 0) {
            printf("  %s: OPEN (fd=%d) ***\n", devs[i], fd);
            close(fd);
        } else {
            printf("  %s: %s\n", devs[i], strerror(errno));
        }
    }
}

static void phase_libs(void) {
    const char *candidates[] = {
        "/System/Library/PrivateFrameworks/SkyWalk.framework/SkyWalk",
        "/System/Library/PrivateFrameworks/Skywalk.framework/Skywalk",
        "/usr/lib/libnetwork.dylib",
        "/usr/lib/libsystem_kernel.dylib",
        NULL
    };

    const char *syms[] = {
        "os_channel_create", "os_nexus_controller_create",
        "os_channel_attr_create", "os_nexus_attr_create",
        "__channel_open", "__nexus_open", "__nexus_register",
        "nxctl_open", "nxctl_close",
        "os_channel_ring_get", "os_channel_slot_get",
        "os_channel_sync", "os_channel_get_fd",
        NULL
    };

    for (int i = 0; candidates[i]; i++) {
        void *h = dlopen(candidates[i], RTLD_LAZY);
        if (!h) continue;
        printf("  %s: LOADED\n", candidates[i]);
        for (int j = 0; syms[j]; j++) {
            void *s = dlsym(h, syms[j]);
            if (s) printf("    %s = %p\n", syms[j], s);
        }
    }
}

static void phase_kexts(void) {
    FILE *fp = popen("kmutil showloaded 2>/dev/null | grep -iE 'skywalk|nexus|flowswitch|channel|packet' | head -20", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) printf("  %s", line);
        pclose(fp);
    }
}

static void phase_ioreg(void) {
    FILE *fp = popen("ioreg -l 2>/dev/null | grep -iE 'skywalk|nexus.*provider|flowswitch' | head -20", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) printf("  %s", line);
        pclose(fp);
    }
}

static void phase_socket_ioctls(void) {
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { printf("  socket() failed: %s\n", strerror(errno)); return; }

    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strlcpy(ifr.ifr_name, "en0", sizeof(ifr.ifr_name));

    /* Standard ioctls */
    if (ioctl(sock, 0xc0206969 /* SIOCGIFFLAGS */, &ifr) == 0)
        printf("  SIOCGIFFLAGS en0: flags=0x%x\n", ifr.ifr_flags);

    /* Probe for Skywalk-specific ioctls (0x80-0x90 range in 'i' group) */
    for (unsigned long base = 0xc0686980; base <= 0xc06869a0; base++) {
        memset(&ifr, 0, sizeof(ifr));
        strlcpy(ifr.ifr_name, "en0", sizeof(ifr.ifr_name));
        int r = ioctl(sock, base, &ifr);
        if (r == 0)
            printf("  ioctl(0x%lx): SUCCESS ***\n", base);
        else if (errno != ENOTTY)
            printf("  ioctl(0x%lx): %s\n", base, strerror(errno));
    }
    close(sock);
}

static void phase_utun(void) {
    /* Try creating a utun interface (pseudo-tunnel) */
    int fd = socket(PF_SYSTEM, SOCK_DGRAM, 2 /* SYSPROTO_CONTROL */);
    if (fd < 0) {
        printf("  PF_SYSTEM socket: %s\n", strerror(errno));
        return;
    }
    printf("  PF_SYSTEM/SYSPROTO_CONTROL socket: OPEN (fd=%d)\n", fd);

    /* Try to get the utun control ID */
    struct ctl_info {
        uint32_t ctl_id;
        char ctl_name[96];
    } info;
    memset(&info, 0, sizeof(info));
    strlcpy(info.ctl_name, "com.apple.net.utun_control", sizeof(info.ctl_name));

    if (ioctl(fd, 0xc0644e03 /* CTLIOCGINFO */, &info) == 0) {
        printf("  utun_control id: %u\n", info.ctl_id);

        /* Try to create utun interface */
        struct sockaddr_ctl {
            uint8_t sc_len;
            uint8_t sc_family;
            uint16_t ss_sysaddr;
            uint32_t sc_id;
            uint32_t sc_unit;
            uint32_t sc_reserved[5];
        } addr;
        memset(&addr, 0, sizeof(addr));
        addr.sc_len = sizeof(addr);
        addr.sc_family = AF_SYSTEM;
        addr.ss_sysaddr = 2;
        addr.sc_id = info.ctl_id;
        addr.sc_unit = 0; /* auto-assign */

        if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) == 0) {
            printf("  utun connect: SUCCESS *** — created tunnel interface\n");
            /* Check what interface we got */
            char ifname[32] = {0};
            socklen_t iflen = sizeof(ifname);
            getsockopt(fd, 2 /* SYSPROTO_CONTROL */, 2 /* UTUN_OPT_IFNAME */,
                       ifname, &iflen);
            printf("  Interface: %s\n", ifname);
        } else {
            printf("  utun connect: %s\n", strerror(errno));
        }
    } else {
        printf("  CTLIOCGINFO utun: %s\n", strerror(errno));
    }
    close(fd);

    /* Also try netsrc */
    fd = socket(PF_SYSTEM, SOCK_DGRAM, 2);
    if (fd >= 0) {
        struct ctl_info info2;
        memset(&info2, 0, sizeof(info2));
        strlcpy(info2.ctl_name, "com.apple.netsrc", sizeof(info2.ctl_name));
        if (ioctl(fd, 0xc0644e03, &info2) == 0)
            printf("  netsrc control id: %u\n", info2.ctl_id);
        close(fd);
    }
}

static void phase_bpf(void) {
    for (int i = 0; i < 8; i++) {
        char path[32];
        snprintf(path, sizeof(path), "/dev/bpf%d", i);
        int fd = open(path, O_RDWR);
        if (fd >= 0) {
            printf("  %s: OPEN ***\n", path);
            close(fd);
        } else if (errno == EBUSY) {
            printf("  %s: EBUSY (in use)\n", path);
        } else {
            printf("  %s: %s\n", path, strerror(errno));
        }
    }
}

static void phase_necp(void) {
    /* NECP (Network Extension Control Policy) — Apple's policy engine */
    int fd = open("/dev/necp", O_RDWR);
    if (fd >= 0) {
        printf("  /dev/necp: OPEN ***\n", fd);
        close(fd);
    } else {
        printf("  /dev/necp: %s\n", strerror(errno));
    }

    /* Try NECP syscalls */
    /* necp_open (SYS_necp_open = 501 on some) */
    for (int sn = 501; sn <= 510; sn++) {
        errno = 0;
        long r = syscall(sn, 0, 0);
        if (errno != ENOSYS)
            printf("  syscall(%d): ret=%ld errno=%d (%s)\n", sn, r, errno, strerror(errno));
    }
}

int main(void) {
    printf("=== Skywalk / Network Stack Deep Probe ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n\n");

    run_phase("Phase 1: Device Nodes", phase_devices);
    run_phase("Phase 2: Skywalk Libraries & Symbols", phase_libs);
    run_phase("Phase 3: Kernel Extensions", phase_kexts);
    run_phase("Phase 4: IOKit Skywalk Services", phase_ioreg);
    run_phase("Phase 5: Socket ioctls", phase_socket_ioctls);
    run_phase("Phase 6: Tunnel Interface (utun)", phase_utun);
    run_phase("Phase 7: BPF Access", phase_bpf);
    run_phase("Phase 8: NECP & Network Policy", phase_necp);

    printf("=== Skywalk probe complete ===\n");
    return 0;
}
