/*
 * skywalk_neo_probe.c — Comprehensive Skywalk & NECP probe for MacBook Neo (A18 Pro)
 *
 * Tests all 12 Skywalk syscalls (nexus_open/register/deregister/create/destroy/
 * get_opt/set_opt, channel_open/get_info/sync/get_opt/set_opt) plus NECP syscalls
 * (501-505) and vsock from unprivileged userspace.
 *
 * Authorized security research tool.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <sys/sysctl.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <netinet/in.h>
#include <dlfcn.h>
#include <uuid/uuid.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

/* Skywalk nexus types */
#define NEXUS_TYPE_USER_PIPE      1
#define NEXUS_TYPE_KERNEL_PIPE    2
#define NEXUS_TYPE_NET_IF         3
#define NEXUS_TYPE_FLOW_SWITCH    4
#define NEXUS_TYPE_MONITOR        5

/* vsock constants */
#define AF_VSOCK 40
#define VMADDR_CID_ANY 0xFFFFFFFF
#define VMADDR_CID_HYPERVISOR 0
#define VMADDR_CID_LOCAL 1
#define VMADDR_CID_HOST 2
#define VMADDR_PORT_ANY 0xFFFFFFFF

struct sockaddr_vm {
    uint8_t svm_len;
    sa_family_t svm_family;
    uint16_t svm_reserved1;
    uint32_t svm_port;
    uint32_t svm_cid;
    uint8_t svm_zero[4];
};

/* Function pointer types for Skywalk kernel interfaces */
typedef int (*nexus_open_fn)(void);
typedef int (*nexus_register_fn)(int ctl_fd, const void *reg, size_t reg_len);
typedef int (*nexus_create_fn)(int ctl_fd, const uuid_t prov_uuid, const void *init, size_t init_len);
typedef int (*nexus_destroy_fn)(int ctl_fd, const uuid_t instance_uuid);
typedef int (*nexus_deregister_fn)(int ctl_fd, const uuid_t prov_uuid);
typedef int (*nexus_get_opt_fn)(int ctl_fd, uint32_t opt, void *aoptval, uint32_t *aoptlen);
typedef int (*nexus_set_opt_fn)(int ctl_fd, uint32_t opt, const void *aoptval, uint32_t aoptlen);
typedef int (*channel_open_fn)(const uuid_t uuid, uint32_t port, uint32_t flags, void *init, size_t init_len);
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
typedef void (*os_channel_attr_destroy_fn)(os_channel_attr_t);
typedef os_channel_t (*os_channel_create_fn)(const uuid_t uuid, uint32_t port, uint32_t flags);
typedef void (*os_channel_destroy_fn)(os_channel_t);

static void *sk_handle = NULL;
static int json_first = 1;
static FILE *json_fp = NULL;

static void *sk_sym(const char *name) {
    return dlsym(sk_handle, name);
}

static uint64_t now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

static void run_phase(const char *name, void (*fn)(void)) {
    printf("\n=== %s ===\n", name);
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
    fflush(stdout);
}

/* =========================================== */
/* Phase 1: Skywalk Nexus Syscalls             */
/* =========================================== */
static void phase_skywalk_nexus(void) {
    printf("  Probing Skywalk nexus syscalls via libsystem_kernel wrappers...\n\n");

    /* __nexus_open */
    nexus_open_fn nx_open = (nexus_open_fn)sk_sym("__nexus_open");
    int ctl_fd = -1;
    if (nx_open) {
        errno = 0;
        ctl_fd = nx_open();
        printf("  __nexus_open(): fd=%d errno=%d (%s)\n", ctl_fd, errno, strerror(errno));
    } else {
        printf("  __nexus_open: NOT FOUND\n");
    }

    if (ctl_fd >= 0) {
        printf("  *** NEXUS CONTROLLER OPENED ***\n\n");

        /* __nexus_get_opt — probe options 0-31 */
        nexus_get_opt_fn nx_getopt = (nexus_get_opt_fn)sk_sym("__nexus_get_opt");
        if (nx_getopt) {
            printf("  [nexus_get_opt sweep 0-31]\n");
            for (uint32_t opt = 0; opt < 32; opt++) {
                char buf[8192] = {0};
                uint32_t len = sizeof(buf);
                errno = 0;
                int ret = nx_getopt(ctl_fd, opt, buf, &len);
                if (ret == 0 || (errno != EINVAL && errno != ENOPROTOOPT))
                    printf("    opt %2u: ret=%d errno=%d len=%u\n", opt, ret, errno, len);
            }
        }

        /* __nexus_set_opt — probe options 0-15 */
        nexus_set_opt_fn nx_setopt = (nexus_set_opt_fn)sk_sym("__nexus_set_opt");
        if (nx_setopt) {
            printf("  [nexus_set_opt sweep 0-15]\n");
            for (uint32_t opt = 0; opt < 16; opt++) {
                uint32_t val = 0;
                errno = 0;
                int ret = nx_setopt(ctl_fd, opt, &val, sizeof(val));
                if (ret == 0 || (errno != EINVAL && errno != ENOPROTOOPT))
                    printf("    opt %2u: ret=%d errno=%d\n", opt, ret, errno);
            }
        }

        /* __nexus_register — try each nexus type */
        nexus_register_fn nx_reg = (nexus_register_fn)sk_sym("__nexus_register");
        if (nx_reg) {
            printf("  [nexus_register — 5 types]\n");
            const char *type_names[] = {"", "USER_PIPE", "KERNEL_PIPE", "NET_IF", "FLOW_SWITCH", "MONITOR"};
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

            for (uint32_t t = 1; t <= 5; t++) {
                memset(&reg, 0, sizeof(reg));
                snprintf(reg.name, sizeof(reg.name), "probe_%u", t);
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

        /* __nexus_create — with random UUID */
        nexus_create_fn nx_create = (nexus_create_fn)sk_sym("__nexus_create");
        if (nx_create) {
            uuid_t prov_uuid;
            uuid_generate(prov_uuid);
            errno = 0;
            int ret = nx_create(ctl_fd, prov_uuid, NULL, 0);
            printf("  __nexus_create(random UUID): ret=%d errno=%d (%s)\n",
                   ret, errno, strerror(errno));
        }

        /* __nexus_destroy */
        nexus_destroy_fn nx_destroy = (nexus_destroy_fn)sk_sym("__nexus_destroy");
        if (nx_destroy) {
            uuid_t rand_uuid;
            uuid_generate(rand_uuid);
            errno = 0;
            int ret = nx_destroy(ctl_fd, rand_uuid);
            printf("  __nexus_destroy(random UUID): ret=%d errno=%d (%s)\n",
                   ret, errno, strerror(errno));
        }

        /* __nexus_deregister */
        nexus_deregister_fn nx_dereg = (nexus_deregister_fn)sk_sym("__nexus_deregister");
        if (nx_dereg) {
            uuid_t rand_uuid;
            uuid_generate(rand_uuid);
            errno = 0;
            int ret = nx_dereg(ctl_fd, rand_uuid);
            printf("  __nexus_deregister(random UUID): ret=%d errno=%d (%s)\n",
                   ret, errno, strerror(errno));
        }

        close(ctl_fd);
    } else {
        printf("  Nexus controller NOT accessible — testing fallbacks\n");

        /* Try raw syscall numbers if wrappers fail differently */
        printf("  [Raw syscall probe 503-520]\n");
        for (int sn = 503; sn <= 520; sn++) {
            errno = 0;
            long r = syscall(sn, 0, 0, 0, 0, 0, 0);
            if (errno != ENOSYS)
                printf("    syscall(%d): ret=%ld errno=%d (%s)\n",
                       sn, r, errno, strerror(errno));
        }
    }
}

/* =========================================== */
/* Phase 2: Skywalk Channel Syscalls           */
/* =========================================== */
static void phase_skywalk_channel(void) {
    printf("  Probing Skywalk channel syscalls...\n\n");

    channel_open_fn ch_open = (channel_open_fn)sk_sym("__channel_open");
    if (!ch_open) {
        printf("  __channel_open: NOT FOUND\n");
        return;
    }

    /* Try zero UUID */
    uuid_t zero_uuid;
    uuid_clear(zero_uuid);
    errno = 0;
    int fd = ch_open(zero_uuid, 0, 0, NULL, 0);
    printf("  __channel_open(zero_uuid, port=0, flags=0): fd=%d errno=%d (%s)\n",
           fd, errno, strerror(errno));

    /* Try random UUID */
    uuid_t rand_uuid;
    uuid_generate(rand_uuid);
    errno = 0;
    fd = ch_open(rand_uuid, 0, 0, NULL, 0);
    printf("  __channel_open(random_uuid): fd=%d errno=%d (%s)\n",
           fd, errno, strerror(errno));

    /* Try each flag combination */
    printf("  [Channel open flag sweep]\n");
    for (uint32_t flags = 0; flags <= 16; flags++) {
        errno = 0;
        fd = ch_open(zero_uuid, 0, flags, NULL, 0);
        if (fd >= 0 || (errno != EINVAL && errno != ENOENT))
            printf("    flags=0x%x: fd=%d errno=%d (%s)\n",
                   flags, fd, errno, strerror(errno));
        if (fd >= 0) close(fd);
    }

    /* Try different ports */
    printf("  [Channel open port sweep]\n");
    uint32_t ports[] = {0, 1, 2, 3, 0xFFFF, 0xFFFFFFFF};
    for (int i = 0; i < 6; i++) {
        errno = 0;
        fd = ch_open(zero_uuid, ports[i], 0, NULL, 0);
        if (fd >= 0 || (errno != EINVAL && errno != ENOENT))
            printf("    port=0x%x: fd=%d errno=%d (%s)\n",
                   ports[i], fd, errno, strerror(errno));
        if (fd >= 0) close(fd);
    }

    /* os_channel_create */
    os_nexus_controller_create_fn nc_create =
        (os_nexus_controller_create_fn)sk_sym("os_nexus_controller_create");
    if (nc_create) {
        errno = 0;
        os_nexus_controller_t nc = nc_create();
        printf("  os_nexus_controller_create(): %p errno=%d (%s)\n",
               nc, errno, strerror(errno));
    }

    os_channel_attr_create_fn ca_create =
        (os_channel_attr_create_fn)sk_sym("os_channel_attr_create");
    if (ca_create) {
        errno = 0;
        os_channel_attr_t attr = ca_create();
        printf("  os_channel_attr_create(): %p errno=%d (%s)\n",
               attr, errno, strerror(errno));
        if (attr) {
            os_channel_attr_destroy_fn ca_destroy =
                (os_channel_attr_destroy_fn)sk_sym("os_channel_attr_destroy");
            if (ca_destroy) ca_destroy(attr);
        }
    }
}

/* =========================================== */
/* Phase 3: NECP Syscalls (501-505)            */
/* =========================================== */
static void phase_necp(void) {
    printf("  Testing NECP syscalls on A18 Neo...\n\n");

    /* necp_open (501) */
    errno = 0;
    int fd = (int)syscall(501, 0, 0);
    printf("  necp_open (501): fd=%d errno=%d (%s)\n", fd, errno, strerror(errno));

    if (fd < 0) {
        printf("  NECP blocked on Neo\n");
        return;
    }

    /* Multiple opens */
    int nfds = 0;
    int fds[100];
    for (int i = 0; i < 100; i++) {
        fds[i] = (int)syscall(501, 0, 0);
        if (fds[i] >= 0) nfds++;
        else break;
    }
    printf("  Multiple necp_open: %d/100 succeeded\n", nfds);
    for (int i = 0; i < nfds; i++) close(fds[i]);

    /* necp_client_action (502) — action sweep */
    printf("\n  [necp_client_action sweep — actions 0-30]\n");
    char client_id[16] = {0};
    char buffer[4096] = {0};

    /* ADD a client first */
    buffer[0] = 1; /* NECP_CLIENT_PARAMETER_APPLICATION */
    *(uint32_t*)(buffer+1) = 4;
    *(uint32_t*)(buffer+5) = getpid();
    errno = 0;
    long r = syscall(502, fd, 1 /*ADD*/, client_id, sizeof(client_id), buffer, 9);
    printf("    action=1 (ADD): ret=%ld errno=%d", r, errno);
    if (r >= 0) {
        printf(" client_id=");
        for (int i = 0; i < 16; i++) printf("%02x", (unsigned char)client_id[i]);
    }
    printf("\n");

    /* LIST */
    memset(buffer, 0, sizeof(buffer));
    errno = 0;
    r = syscall(502, fd, 4 /*LIST*/, client_id, sizeof(client_id), buffer, sizeof(buffer));
    printf("    action=4 (LIST): ret=%ld errno=%d", r, errno);
    if (r > 0) {
        printf(" data(%ld bytes)=", r);
        for (long i = 0; i < r && i < 64; i++) printf("%02x", (unsigned char)buffer[i]);
    }
    printf("\n");

    /* COPY */
    memset(buffer, 0, sizeof(buffer));
    errno = 0;
    r = syscall(502, fd, 3 /*COPY*/, client_id, sizeof(client_id), buffer, sizeof(buffer));
    printf("    action=3 (COPY): ret=%ld errno=%d bytes=%ld\n", r, errno, r > 0 ? r : 0);

    /* Sweep all action codes */
    for (int act = 0; act <= 30; act++) {
        if (act == 1 || act == 3 || act == 4) continue;
        char tmp_cid[16] = {0};
        memcpy(tmp_cid, client_id, 16);
        memset(buffer, 0, sizeof(buffer));
        errno = 0;
        r = syscall(502, fd, act, tmp_cid, sizeof(tmp_cid), buffer, sizeof(buffer));
        if (errno != EINVAL)
            printf("    action=%d: ret=%ld errno=%d (%s)\n", act, r, errno, strerror(errno));
    }

    /* REMOVE */
    errno = 0;
    r = syscall(502, fd, 2 /*REMOVE*/, client_id, sizeof(client_id), NULL, 0);
    printf("    action=2 (REMOVE): ret=%ld errno=%d\n", r, errno);

    /* necp_match_policy (503) */
    printf("\n  [necp_match_policy (503)]\n");
    char conditions[256] = {0};
    char result[4096] = {0};

    /* Empty */
    errno = 0;
    r = syscall(503, conditions, 0, result);
    printf("    empty conditions: ret=%ld errno=%d (%s)\n", r, errno, strerror(errno));

    /* PID condition */
    conditions[0] = 1;
    *(uint32_t*)(conditions+1) = 4;
    *(uint32_t*)(conditions+5) = getpid();
    errno = 0;
    r = syscall(503, conditions, 9, result);
    printf("    PID condition: ret=%ld errno=%d\n", r, errno);
    if (r > 0) {
        printf("    policy result (%ld bytes): ", r);
        for (long i = 0; i < r && i < 64; i++) printf("%02x", (unsigned char)result[i]);
        printf("\n");
    }

    /* necp_session_open (504) */
    printf("\n  [necp_session_open (504)]\n");
    errno = 0;
    int sess_fd = (int)syscall(504, 0, 0);
    printf("    necp_session_open: fd=%d errno=%d (%s)\n", sess_fd, errno, strerror(errno));

    if (sess_fd >= 0) {
        /* session_action (505) sweep */
        printf("  [necp_session_action sweep 0-15]\n");
        char in_buf[256] = {0};
        char out_buf[4096] = {0};
        for (int act = 0; act <= 15; act++) {
            errno = 0;
            r = syscall(505, sess_fd, act, in_buf, sizeof(in_buf), out_buf, sizeof(out_buf));
            if (errno != EINVAL)
                printf("    session_action(%d): ret=%ld errno=%d (%s)\n",
                       act, r, errno, strerror(errno));
        }
        close(sess_fd);
    }

    close(fd);
}

/* =========================================== */
/* Phase 4: NECP Resource Exhaustion Test      */
/* =========================================== */
static void phase_necp_exhaust(void) {
    printf("  NECP resource exhaustion test (limited)...\n\n");

    /* Open FDs */
    int count = 0;
    uint64_t t0 = now_us();
    for (int i = 0; i < 1000; i++) {
        int fd = (int)syscall(501, 0, 0);
        if (fd < 0) break;
        count++;
        close(fd); /* Close immediately to avoid fd exhaustion */
    }
    uint64_t dt = now_us() - t0;
    printf("  1000 necp_open+close cycles: %d succeeded in %llu us (%.0f/sec)\n",
           count, dt, count * 1000000.0 / dt);

    /* Client creation rate */
    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) return;

    int clients = 0;
    t0 = now_us();
    for (int i = 0; i < 5000; i++) {
        char cid[16] = {0};
        char params[16] = {0};
        params[0] = 1;
        *(uint32_t*)(params+1) = 4;
        *(uint32_t*)(params+5) = getpid();
        errno = 0;
        long r = syscall(502, fd, 1, cid, 16, params, 9);
        if (r < 0) break;
        clients++;
    }
    dt = now_us() - t0;
    printf("  5000 client ADD: %d succeeded in %llu us (%.0f/sec)\n",
           clients, dt, clients * 1000000.0 / dt);

    /* PID impersonation test */
    printf("\n  [PID impersonation test]\n");
    uint32_t test_pids[] = {0, 1, 2, 100, 999, 65535};
    const char *pid_names[] = {"kernel", "launchd", "kextcache", "arbitrary", "arbitrary", "arbitrary"};
    for (int i = 0; i < 6; i++) {
        char cid[16] = {0};
        char params[16] = {0};
        params[0] = 1;
        *(uint32_t*)(params+1) = 4;
        *(uint32_t*)(params+5) = test_pids[i];
        errno = 0;
        long r = syscall(502, fd, 1, cid, 16, params, 9);
        printf("    PID %6u (%s): %s\n", test_pids[i], pid_names[i],
               r >= 0 ? "ACCEPTED" : strerror(errno));
        if (r >= 0) syscall(502, fd, 2, cid, 16, NULL, 0);
    }

    close(fd);
}

/* =========================================== */
/* Phase 5: NECP Data Leak Analysis            */
/* =========================================== */
static void phase_necp_data_leak(void) {
    printf("  NECP data leak analysis...\n\n");

    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) { printf("  necp_open failed\n"); return; }

    /* Add client */
    char cid[16] = {0};
    char params[16] = {0};
    params[0] = 1;
    *(uint32_t*)(params+1) = 4;
    *(uint32_t*)(params+5) = getpid();
    syscall(502, fd, 1, cid, 16, params, 9);

    /* LIST to get routing data */
    char buf[8192] = {0};
    errno = 0;
    long n = syscall(502, fd, 4, cid, 16, buf, sizeof(buf));
    printf("  LIST response: %ld bytes\n", n);

    if (n > 0) {
        /* Parse TLV structure */
        long offset = 0;
        printf("  TLV structure:\n");
        while (offset + 5 <= n) {
            uint8_t type = (uint8_t)buf[offset];
            uint32_t len = *(uint32_t*)(buf + offset + 1);
            printf("    offset=%3ld type=%3u len=%4u", offset, type, len);

            if (offset + 5 + len > (unsigned long)n) {
                printf(" [TRUNCATED]\n");
                break;
            }

            /* Decode known types */
            if (type == 212 && len >= 16) {
                /* sockaddr — extract IP */
                uint8_t *sa = (uint8_t*)(buf + offset + 5);
                if (sa[1] == AF_INET && len >= 8) {
                    printf(" sockaddr_in=%u.%u.%u.%u", sa[4], sa[5], sa[6], sa[7]);
                } else if (sa[1] == AF_INET6 && len >= 28) {
                    printf(" sockaddr_in6=");
                    for (int i = 8; i < 24; i++) printf("%02x", sa[i]);
                }
            } else if (type == 6 && len >= 20) {
                /* Interface UUID + index */
                uint32_t idx = *(uint32_t*)(buf + offset + 5 + 16);
                char ustr[37];
                uuid_unparse(*(const uuid_t*)(buf + offset + 5), ustr);
                printf(" iface=%s idx=%u", ustr, idx);
            } else if (type == 5 && len == 4) {
                uint32_t result = *(uint32_t*)(buf + offset + 5);
                printf(" result=%u", result);
            } else if (type == 17 && len == 4) {
                uint32_t policy_id = *(uint32_t*)(buf + offset + 5);
                printf(" policy_id=%u", policy_id);
            } else if (len <= 8) {
                printf(" hex=");
                for (uint32_t i = 0; i < len; i++)
                    printf("%02x", (unsigned char)buf[offset + 5 + i]);
            }
            printf("\n");
            offset += 5 + len;
        }
    }

    /* COPY — get client state */
    memset(buf, 0, sizeof(buf));
    n = syscall(502, fd, 3, cid, 16, buf, sizeof(buf));
    printf("\n  COPY response: %ld bytes\n", n);
    if (n > 0) {
        printf("  First 128 bytes: ");
        for (long i = 0; i < n && i < 128; i++) printf("%02x", (unsigned char)buf[i]);
        printf("\n");
    }

    close(fd);
}

/* =========================================== */
/* Phase 6: vsock Interface Test               */
/* =========================================== */
static void phase_vsock(void) {
    printf("  Testing vsock (AF_VSOCK=%d)...\n\n", AF_VSOCK);

    /* Check vsock sysctls */
    const char *vsock_sysctls[] = {
        "net.vsock.sendspace",
        "net.vsock.recvspace",
        "net.vsock.pcbcount",
    };
    for (int i = 0; i < 3; i++) {
        size_t len = sizeof(uint64_t);
        uint64_t val = 0;
        int ret = sysctlbyname(vsock_sysctls[i], &val, &len, NULL, 0);
        printf("  %-30s ", vsock_sysctls[i]);
        if (ret == 0) printf("= %llu\n", val);
        else printf("errno=%d (%s)\n", errno, strerror(errno));
    }

    /* Try creating vsock socket */
    errno = 0;
    int sock = socket(AF_VSOCK, SOCK_STREAM, 0);
    printf("\n  socket(AF_VSOCK, SOCK_STREAM, 0): fd=%d errno=%d (%s)\n",
           sock, errno, strerror(errno));

    if (sock >= 0) {
        printf("  *** VSOCK SOCKET CREATED ***\n");

        /* Try bind */
        struct sockaddr_vm svm = {0};
        svm.svm_len = sizeof(svm);
        svm.svm_family = AF_VSOCK;
        svm.svm_port = 12345;
        svm.svm_cid = VMADDR_CID_ANY;
        errno = 0;
        int ret = bind(sock, (struct sockaddr*)&svm, sizeof(svm));
        printf("  bind(CID_ANY, port=12345): ret=%d errno=%d (%s)\n",
               ret, errno, strerror(errno));

        if (ret == 0) {
            errno = 0;
            ret = listen(sock, 5);
            printf("  listen(5): ret=%d errno=%d (%s)\n", ret, errno, strerror(errno));
        }

        /* Try connect to hypervisor */
        int sock2 = socket(AF_VSOCK, SOCK_STREAM, 0);
        if (sock2 >= 0) {
            svm.svm_cid = VMADDR_CID_HYPERVISOR;
            svm.svm_port = 1;
            errno = 0;
            ret = connect(sock2, (struct sockaddr*)&svm, sizeof(svm));
            printf("  connect(CID_HYPERVISOR, port=1): ret=%d errno=%d (%s)\n",
                   ret, errno, strerror(errno));
            close(sock2);
        }

        /* Try connect to host */
        sock2 = socket(AF_VSOCK, SOCK_STREAM, 0);
        if (sock2 >= 0) {
            svm.svm_cid = VMADDR_CID_HOST;
            svm.svm_port = 1;
            errno = 0;
            ret = connect(sock2, (struct sockaddr*)&svm, sizeof(svm));
            printf("  connect(CID_HOST, port=1): ret=%d errno=%d (%s)\n",
                   ret, errno, strerror(errno));
            close(sock2);
        }

        /* Try connect to local */
        sock2 = socket(AF_VSOCK, SOCK_STREAM, 0);
        if (sock2 >= 0) {
            svm.svm_cid = VMADDR_CID_LOCAL;
            svm.svm_port = 12345;
            errno = 0;
            ret = connect(sock2, (struct sockaddr*)&svm, sizeof(svm));
            printf("  connect(CID_LOCAL, port=12345): ret=%d errno=%d (%s)\n",
                   ret, errno, strerror(errno));
            close(sock2);
        }

        close(sock);
    }

    /* Try SOCK_DGRAM */
    errno = 0;
    sock = socket(AF_VSOCK, SOCK_DGRAM, 0);
    printf("  socket(AF_VSOCK, SOCK_DGRAM, 0): fd=%d errno=%d (%s)\n",
           sock, errno, strerror(errno));
    if (sock >= 0) close(sock);
}

/* =========================================== */
/* Phase 7: IOSkywalk IOKit Service Probing    */
/* =========================================== */
static void phase_iokit_skywalk(void) {
    printf("  Probing IOSkywalk IOKit services...\n\n");

    const char *classes[] = {
        "IOSkywalkNetworkBSDClient",
        "IOSkywalkEthernetInterface",
        "IOSkywalkNetworkInterface",
        "IOSkywalkPacketQueue",
        "IOSkywalkPacketBufferPool",
    };

    for (int c = 0; c < 5; c++) {
        io_iterator_t iter;
        kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
            IOServiceMatching(classes[c]), &iter);
        if (kr != KERN_SUCCESS) {
            printf("  %-35s no instances\n", classes[c]);
            continue;
        }

        int count = 0;
        io_service_t svc;
        io_service_t first_svc = 0;
        while ((svc = IOIteratorNext(iter))) {
            if (count == 0) first_svc = svc;
            else IOObjectRelease(svc);
            count++;
        }
        IOObjectRelease(iter);
        printf("  %-35s %d instances\n", classes[c], count);

        /* Try to open first instance */
        if (first_svc) {
            for (uint32_t type = 0; type <= 5; type++) {
                io_connect_t conn = 0;
                kr = IOServiceOpen(first_svc, mach_task_self(), type, &conn);
                if (kr == KERN_SUCCESS) {
                    printf("    type %u: OPEN — scanning selectors...\n", type);
                    for (uint32_t sel = 0; sel < 16; sel++) {
                        kern_return_t kr2 = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
                        if (kr2 != 0xe00002c9) /* not unsupported */
                            printf("      sel %u: 0x%08x\n", sel, kr2);
                    }
                    IOServiceClose(conn);
                } else if (kr != 0xe00002c7) { /* not BadArgument */
                    printf("    type %u: 0x%08x\n", type, kr);
                }
            }
            IOObjectRelease(first_svc);
        }
    }
}

/* =========================================== */
/* Phase 8: Skywalk sysctl Enumeration         */
/* =========================================== */
static void phase_skywalk_sysctl(void) {
    printf("  Skywalk sysctl enumeration...\n\n");

    const char *sysctls[] = {
        "kern.skywalk.verbose",
        "kern.skywalk.ring_stat_enable",
        "kern.skywalk.netif.netif_queue_stat_enable",
        "kern.skywalk.netif.default_drop",
        "kern.skywalk.flowswitch.rx_agg_tcp",
        "kern.skywalk.flowswitch.rx_agg_tcp_host",
        "kern.skywalk.flowswitch.gso_mtu",
        "kern.skywalk.flowswitch.ip_reass",
        "kern.skywalk.flowswitch.ipfm_frag_ttl",
        "kern.skywalk.flowswitch.ipfm_timeout_tcall_ival",
        "kern.skywalk.flowswitch.flow_route_expire",
        "net.link.generic.system.ifcount",
    };

    for (int i = 0; i < 12; i++) {
        size_t len = 0;
        int ret = sysctlbyname(sysctls[i], NULL, &len, NULL, 0);
        printf("  %-55s ", sysctls[i]);
        if (ret == 0 && len <= 8) {
            uint64_t val = 0;
            sysctlbyname(sysctls[i], &val, &len, NULL, 0);
            printf("= %llu\n", val);
        } else if (ret == 0) {
            printf("exists (len=%zu)\n", len);
        } else {
            printf("errno=%d (%s)\n", errno, strerror(errno));
        }
    }

    /* Try to set verbose (should fail unprivileged) */
    printf("\n  [Writable sysctl test]\n");
    uint32_t val = 1;
    errno = 0;
    int ret = sysctlbyname("kern.skywalk.verbose", NULL, NULL, &val, sizeof(val));
    printf("  set kern.skywalk.verbose=1: ret=%d errno=%d (%s)\n",
           ret, errno, strerror(errno));

    /* Per-interface flowswitch stats */
    printf("\n  [Per-interface flowswitch IP fragment stats]\n");
    const char *ifaces[] = {"en0", "ap1", "awdl0", "llw0"};
    for (int i = 0; i < 4; i++) {
        char sctl[128];
        snprintf(sctl, sizeof(sctl), "kern.skywalk.flowswitch.%s.ipfm.frag_count", ifaces[i]);
        size_t slen = sizeof(uint64_t);
        uint64_t v = 0;
        ret = sysctlbyname(sctl, &v, &slen, NULL, 0);
        if (ret == 0)
            printf("  %-55s = %llu\n", sctl, v);
    }
}

/* =========================================== */
/* Phase 9: Raw Skywalk Syscall Numbers        */
/* =========================================== */
static void phase_raw_syscalls(void) {
    printf("  Raw Skywalk syscall number probing...\n\n");

    /* The Skywalk syscalls are in the 0x1f7-0x202 range (503-514) */
    /* But also check extended range */
    struct {
        int num;
        const char *name;
    } syscalls[] = {
        {503, "necp_match_policy"},
        {504, "necp_session_open"},
        {505, "necp_session_action"},
        {506, "__nexus_open"},
        {507, "__nexus_register"},
        {508, "__nexus_deregister"},
        {509, "__nexus_create"},
        {510, "__nexus_destroy"},
        {511, "__nexus_get_opt"},
        {512, "__nexus_set_opt"},
        {513, "__channel_open"},
        {514, "__channel_get_info"},
        {515, "__channel_sync"},
        {516, "__channel_get_opt"},
        {517, "__channel_set_opt"},
        {518, "unknown_518"},
        {519, "unknown_519"},
        {520, "unknown_520"},
    };

    for (int i = 0; i < 18; i++) {
        errno = 0;
        long r = syscall(syscalls[i].num, 0, 0, 0, 0, 0, 0);
        printf("  %3d %-25s ret=%ld errno=%d (%s)\n",
               syscalls[i].num, syscalls[i].name, r, errno, strerror(errno));
    }
}

int main(int argc, char **argv) {
    printf("=== Skywalk & NECP Comprehensive Probe — MacBook Neo (A18 Pro) ===\n");
    printf("PID: %d, UID: %d\n", getpid(), getuid());
    printf("Target: MacBook Neo (Mac17,5), A18 Pro (t8140), macOS 26\n\n");

    sk_handle = dlopen("/usr/lib/system/libsystem_kernel.dylib", RTLD_NOW);
    if (!sk_handle) {
        printf("FATAL: Cannot open libsystem_kernel\n");
        return 1;
    }

    /* Also try libnetwork for os_* APIs */
    void *net_handle = dlopen("/usr/lib/libnetwork.dylib", RTLD_NOW);

    run_phase("Phase 1: Skywalk Nexus Syscalls", phase_skywalk_nexus);
    run_phase("Phase 2: Skywalk Channel Syscalls", phase_skywalk_channel);
    run_phase("Phase 3: NECP Syscalls (501-505)", phase_necp);
    run_phase("Phase 4: NECP Resource Exhaustion", phase_necp_exhaust);
    run_phase("Phase 5: NECP Data Leak Analysis", phase_necp_data_leak);
    run_phase("Phase 6: vsock Interface", phase_vsock);
    run_phase("Phase 7: IOSkywalk IOKit Services", phase_iokit_skywalk);
    run_phase("Phase 8: Skywalk sysctl", phase_skywalk_sysctl);
    run_phase("Phase 9: Raw Syscall Numbers", phase_raw_syscalls);

    if (net_handle) dlclose(net_handle);
    dlclose(sk_handle);

    printf("\n=== Probe Complete ===\n");
    return 0;
}
