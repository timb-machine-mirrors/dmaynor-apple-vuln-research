/*
 * necp_deep_neo.c — Deep NECP analysis for MacBook Neo (A18 Pro)
 *
 * Focus: policy enumeration, action 18 investigation, session
 * open with correct args, TLV parameter fuzzing, and NECP flow
 * registration.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>
#include <sys/wait.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static uint64_t now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

static void run_phase(const char *name, void (*fn)(void)) {
    printf("\n=== %s ===\n", name);
    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) { fn(); fflush(stdout); _exit(0); }
    int status;
    for (int w = 0; w < 100; w++) {
        if (waitpid(pid, &status, WNOHANG) > 0) {
            if (WIFSIGNALED(status)) printf("  [CRASHED: signal %d]\n", WTERMSIG(status));
            goto done;
        }
        usleep(100000);
    }
    kill(pid, SIGKILL); waitpid(pid, &status, 0);
    printf("  [TIMEOUT]\n");
done: fflush(stdout);
}

/* ============================================ */
/* Phase 1: necp_session_open with correct args */
/* ============================================ */
static void phase_session_open(void) {
    printf("  Testing necp_session_open with various arg combinations...\n\n");

    /* necp_session_open(int flags) — macOS 26 may require specific flags */
    for (int flags = 0; flags < 32; flags++) {
        errno = 0;
        int fd = (int)syscall(504, flags, 0);
        if (fd >= 0) {
            printf("  flags=%d: SUCCESS fd=%d\n", flags, fd);
            close(fd);
        } else if (errno != EINVAL && errno != EPERM) {
            printf("  flags=%d: errno=%d (%s)\n", flags, errno, strerror(errno));
        }
    }

    /* Try with session flags used by system daemons */
    uint64_t daemon_flags[] = {0, 1, 2, 4, 8, 0x10, 0x20, 0x100, 0x200, 0x1000};
    for (int i = 0; i < 10; i++) {
        errno = 0;
        int fd = (int)syscall(504, daemon_flags[i]);
        if (fd >= 0 || (errno != EINVAL && errno != EPERM))
            printf("  flags=0x%llx: fd=%d errno=%d (%s)\n",
                   daemon_flags[i], fd, errno, strerror(errno));
        if (fd >= 0) close(fd);
    }
}

/* ============================================ */
/* Phase 2: NECP Action 18 Deep Investigation   */
/* ============================================ */
static void phase_action_18(void) {
    printf("  Investigating action 18...\n\n");

    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) { printf("  necp_open failed\n"); return; }

    /* First add a client */
    char cid[16] = {0};
    char params[270] = {0};
    params[0] = 1; /* APPLICATION */
    *(uint32_t*)(params+1) = 4;
    *(uint32_t*)(params+5) = getpid();
    syscall(502, fd, 1, cid, 16, params, 9);

    /* Action 18 with our client ID */
    char buf[4096] = {0};
    errno = 0;
    long r = syscall(502, fd, 18, cid, 16, buf, sizeof(buf));
    printf("  action=18 with client: ret=%ld errno=%d\n", r, errno);
    if (r > 0) {
        printf("  Response data (%ld bytes): ", r);
        for (long i = 0; i < r && i < 128; i++) printf("%02x", (unsigned char)buf[i]);
        printf("\n");
    }

    /* Action 18 with zero client ID */
    memset(buf, 0, sizeof(buf));
    char zero_cid[16] = {0};
    errno = 0;
    r = syscall(502, fd, 18, zero_cid, 16, buf, sizeof(buf));
    printf("  action=18 with zero cid: ret=%ld errno=%d\n", r, errno);

    /* Action 18 repeated — does it change state? */
    for (int i = 0; i < 5; i++) {
        memset(buf, 0, sizeof(buf));
        errno = 0;
        r = syscall(502, fd, 18, cid, 16, buf, sizeof(buf));
        printf("  action=18 repeat %d: ret=%ld errno=%d\n", i, r, errno);
    }

    /* Check if action 18 affects LIST output */
    memset(buf, 0, sizeof(buf));
    long n1 = syscall(502, fd, 4, cid, 16, buf, sizeof(buf));
    printf("  LIST after action 18: %ld bytes\n", n1);

    close(fd);
}

/* ============================================ */
/* Phase 3: NECP TLV Parameter Fuzzing          */
/* ============================================ */
static void phase_tlv_fuzz(void) {
    printf("  NECP TLV parameter type fuzzing...\n\n");

    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) return;

    /* Test all 32 TLV parameter types (0-31) */
    printf("  [TLV type sweep 0-31 — ADD with each type]\n");
    for (int type = 0; type <= 31; type++) {
        char cid[16] = {0};
        char params[128] = {0};
        params[0] = (char)type;
        *(uint32_t*)(params+1) = 4;
        *(uint32_t*)(params+5) = 0x41414141;

        errno = 0;
        long r = syscall(502, fd, 1, cid, 16, params, 9);
        printf("    type=%2d: %s", type, r >= 0 ? "ACCEPTED" : strerror(errno));
        if (r >= 0) {
            /* Check what LIST returns for this type */
            char buf[4096] = {0};
            long n = syscall(502, fd, 4, cid, 16, buf, sizeof(buf));
            printf(" (LIST=%ld bytes)", n);
            syscall(502, fd, 2, cid, 16, NULL, 0);
        }
        printf("\n");
    }

    /* Test large TLV values */
    printf("\n  [Large TLV value test]\n");
    int sizes[] = {0, 4, 64, 256, 1024, 4096, 8192, 16384};
    for (int i = 0; i < 8; i++) {
        char cid[16] = {0};
        int total = 5 + sizes[i];
        char *params = calloc(1, total);
        if (!params) continue;
        params[0] = 1;
        *(uint32_t*)(params+1) = sizes[i];
        memset(params+5, 'A', sizes[i]);

        errno = 0;
        long r = syscall(502, fd, 1, cid, 16, params, total);
        printf("    size=%5d: %s\n", sizes[i], r >= 0 ? "ACCEPTED" : strerror(errno));
        if (r >= 0) syscall(502, fd, 2, cid, 16, NULL, 0);
        free(params);
    }

    /* Test multi-TLV chains */
    printf("\n  [Multi-TLV chain test]\n");
    char cid[16] = {0};
    char multi[512] = {0};
    int off = 0;
    for (int t = 0; t < 10; t++) {
        multi[off] = t; off++;
        *(uint32_t*)(multi+off) = 4; off += 4;
        *(uint32_t*)(multi+off) = t * 100; off += 4;
    }
    errno = 0;
    long r = syscall(502, fd, 1, cid, 16, multi, off);
    printf("    10-TLV chain: %s (total %d bytes)\n", r >= 0 ? "ACCEPTED" : strerror(errno), off);
    if (r >= 0) {
        char buf[4096] = {0};
        long n = syscall(502, fd, 4, cid, 16, buf, sizeof(buf));
        printf("    LIST response: %ld bytes\n", n);
        syscall(502, fd, 2, cid, 16, NULL, 0);
    }

    close(fd);
}

/* ============================================ */
/* Phase 4: NECP Match Policy Deep Probe        */
/* ============================================ */
static void phase_match_policy(void) {
    printf("  NECP match_policy deep probe...\n\n");

    /* necp_match_policy(conditions, condition_size, result) */
    /* Condition TLV types from XNU: */
    /* 1=APPLICATION, 2=REAL_APPLICATION, 3=DOMAIN, 4=ACCOUNT, 5=IF_TYPE,
       6=LOCAL_ADDR, 7=REMOTE_ADDR, 8=PID, etc. */

    struct {
        int type;
        const char *name;
        int val_size;
        uint32_t val;
    } conditions[] = {
        {1, "APPLICATION", 16, 0},
        {2, "REAL_APPLICATION", 16, 0},
        {5, "IF_TYPE", 4, 1},
        {8, "PID", 4, 0},
        {9, "UID", 4, 501},
        {11, "TRAFFIC_CLASS", 4, 0},
        {14, "ENTITLEMENT", 0, 0},
        {15, "SIGNING_IDENTIFIER", 0, 0},
    };

    for (int i = 0; i < 8; i++) {
        char cond[256] = {0};
        char result[4096] = {0};
        int len = 0;

        cond[len] = (char)conditions[i].type; len++;
        *(uint32_t*)(cond+len) = conditions[i].val_size; len += 4;
        if (conditions[i].val_size == 4) {
            uint32_t v = conditions[i].val ? conditions[i].val : (uint32_t)getpid();
            *(uint32_t*)(cond+len) = v;
        }
        len += conditions[i].val_size;

        errno = 0;
        long r = syscall(503, cond, len, result);
        printf("  type=%2d (%s): ret=%ld errno=%d (%s)\n",
               conditions[i].type, conditions[i].name, r, errno, strerror(errno));
        if (r > 0) {
            printf("    result (%ld bytes): ", r);
            for (long j = 0; j < r && j < 64; j++) printf("%02x", (unsigned char)result[j]);
            printf("\n");
        }
    }

    /* Try with local address condition */
    printf("\n  [Local address match]\n");
    char cond[256] = {0};
    char result[4096] = {0};
    int len = 0;
    cond[len++] = 6; /* LOCAL_ADDR */
    struct sockaddr_in sa = {0};
    sa.sin_len = sizeof(sa);
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = inet_addr("192.168.0.1");
    *(uint32_t*)(cond+len) = sizeof(sa); len += 4;
    memcpy(cond+len, &sa, sizeof(sa)); len += sizeof(sa);

    errno = 0;
    long r = syscall(503, cond, len, result);
    printf("  LOCAL_ADDR(192.168.0.1): ret=%ld errno=%d (%s)\n", r, errno, strerror(errno));
    if (r > 0) {
        printf("    result (%ld bytes): ", r);
        for (long j = 0; j < r && j < 128; j++) printf("%02x", (unsigned char)result[j]);
        printf("\n");
    }

    /* Remote address */
    memset(cond, 0, sizeof(cond));
    memset(result, 0, sizeof(result));
    len = 0;
    cond[len++] = 7; /* REMOTE_ADDR */
    sa.sin_addr.s_addr = inet_addr("8.8.8.8");
    *(uint32_t*)(cond+len) = sizeof(sa); len += 4;
    memcpy(cond+len, &sa, sizeof(sa)); len += sizeof(sa);

    errno = 0;
    r = syscall(503, cond, len, result);
    printf("  REMOTE_ADDR(8.8.8.8): ret=%ld errno=%d (%s)\n", r, errno, strerror(errno));
    if (r > 0) {
        printf("    result (%ld bytes): ", r);
        for (long j = 0; j < r && j < 128; j++) printf("%02x", (unsigned char)result[j]);
        printf("\n");
    }
}

/* ============================================ */
/* Phase 5: NECP with bound sockets             */
/* ============================================ */
static void phase_necp_socket(void) {
    printf("  NECP with bound sockets...\n\n");

    /* Create a UDP socket and bind it */
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { printf("  socket failed\n"); return; }

    struct sockaddr_in sa = {0};
    sa.sin_len = sizeof(sa);
    sa.sin_family = AF_INET;
    sa.sin_port = 0;
    sa.sin_addr.s_addr = INADDR_ANY;
    bind(sock, (struct sockaddr*)&sa, sizeof(sa));

    socklen_t salen = sizeof(sa);
    getsockname(sock, (struct sockaddr*)&sa, &salen);
    printf("  Bound UDP socket on port %d\n", ntohs(sa.sin_port));

    /* Create NECP fd and add client with bound flow */
    int nfd = (int)syscall(501, 0, 0);
    if (nfd < 0) { close(sock); return; }

    /* Add client with BOUND_INTERFACE parameter */
    char cid[16] = {0};
    char params[128] = {0};
    int off = 0;
    params[off++] = 1; /* APPLICATION */
    *(uint32_t*)(params+off) = 4; off += 4;
    *(uint32_t*)(params+off) = getpid(); off += 4;

    errno = 0;
    long r = syscall(502, nfd, 1, cid, 16, params, off);
    printf("  ADD client: %s\n", r >= 0 ? "ok" : strerror(errno));

    if (r >= 0) {
        /* LIST to see routing info */
        char buf[4096] = {0};
        long n = syscall(502, nfd, 4, cid, 16, buf, sizeof(buf));
        printf("  LIST: %ld bytes\n", n);

        /* Parse for sockaddr entries */
        long pos = 0;
        while (pos + 5 <= n) {
            uint8_t type = (uint8_t)buf[pos];
            uint32_t len = *(uint32_t*)(buf + pos + 1);
            if (pos + 5 + len > (unsigned long)n) break;
            if (type == 212 && len >= 8) {
                uint8_t *sap = (uint8_t*)(buf + pos + 5);
                if (sap[1] == AF_INET)
                    printf("    Leaked IP: %u.%u.%u.%u\n", sap[4], sap[5], sap[6], sap[7]);
            }
            pos += 5 + len;
        }
    }

    close(nfd);
    close(sock);
}

/* ============================================ */
/* Phase 6: NECP client with domain/account     */
/* ============================================ */
static void phase_necp_domain(void) {
    printf("  NECP domain/account parameter info leak...\n\n");

    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) return;

    /* Add client with domain condition */
    char cid[16] = {0};
    char params[512] = {0};
    int off = 0;

    /* Type 3 = DOMAIN */
    params[off++] = 3;
    const char *domain = "apple.com";
    *(uint32_t*)(params+off) = (uint32_t)strlen(domain) + 1; off += 4;
    memcpy(params+off, domain, strlen(domain) + 1); off += strlen(domain) + 1;

    /* Type 4 = ACCOUNT */
    params[off++] = 4;
    const char *account = "test-account";
    *(uint32_t*)(params+off) = (uint32_t)strlen(account) + 1; off += 4;
    memcpy(params+off, account, strlen(account) + 1); off += strlen(account) + 1;

    errno = 0;
    long r = syscall(502, fd, 1, cid, 16, params, off);
    printf("  ADD(domain=apple.com, account=test-account): %s\n",
           r >= 0 ? "ACCEPTED" : strerror(errno));

    if (r >= 0) {
        char buf[4096] = {0};
        long n = syscall(502, fd, 4, cid, 16, buf, sizeof(buf));
        printf("  LIST: %ld bytes\n", n);

        /* Does COPY return our domain/account? */
        memset(buf, 0, sizeof(buf));
        n = syscall(502, fd, 3, cid, 16, buf, sizeof(buf));
        printf("  COPY: %ld bytes\n", n);
        if (n > 0) {
            printf("  COPY data: ");
            for (long i = 0; i < n && i < 256; i++) printf("%02x", (unsigned char)buf[i]);
            printf("\n");
            /* Check if domain string is in the response */
            for (long i = 0; i < n - 9; i++) {
                if (memcmp(buf+i, "apple.com", 9) == 0) {
                    printf("  *** DOMAIN STRING FOUND AT OFFSET %ld ***\n", i);
                    break;
                }
            }
        }
    }

    close(fd);
}

/* ============================================ */
/* Phase 7: NECP memory pressure test           */
/* ============================================ */
static void phase_necp_memory(void) {
    printf("  NECP kernel memory consumption measurement...\n\n");

    /* Create clients with maximum parameter size */
    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) return;

    int target = 10000;
    int created = 0;
    uint64_t t0 = now_us();

    for (int i = 0; i < target; i++) {
        char cid[16] = {0};
        /* Build a fat TLV chain (~270 bytes) */
        char params[270] = {0};
        int off = 0;
        params[off++] = 1; /* APPLICATION */
        *(uint32_t*)(params+off) = 4; off += 4;
        *(uint32_t*)(params+off) = getpid(); off += 4;

        params[off++] = 3; /* DOMAIN */
        *(uint32_t*)(params+off) = 128; off += 4;
        memset(params+off, 'D', 128); off += 128;

        params[off++] = 4; /* ACCOUNT */
        *(uint32_t*)(params+off) = 128; off += 4;
        memset(params+off, 'A', 128); off += 128;

        errno = 0;
        long r = syscall(502, fd, 1, cid, 16, params, off);
        if (r < 0) break;
        created++;
    }
    uint64_t dt = now_us() - t0;
    double rate = created * 1000000.0 / dt;
    double mem_est = created * 512.0; /* ~512 bytes kernel alloc per client */

    printf("  Created %d NECP clients in %llu us (%.0f/sec)\n", created, dt, rate);
    printf("  Estimated kernel memory: %.1f MB (at ~512 bytes/client)\n", mem_est / 1048576.0);
    printf("  Sustained rate: %.1f MB/sec kernel consumption\n",
           rate * 512.0 / 1048576.0);

    close(fd); /* Releases all clients */
}

int main(void) {
    printf("=== NECP Deep Analysis — MacBook Neo (A18 Pro) ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    run_phase("Phase 1: Session Open Flags", phase_session_open);
    run_phase("Phase 2: Action 18 Investigation", phase_action_18);
    run_phase("Phase 3: TLV Parameter Fuzzing", phase_tlv_fuzz);
    run_phase("Phase 4: Match Policy Deep Probe", phase_match_policy);
    run_phase("Phase 5: NECP with Bound Sockets", phase_necp_socket);
    run_phase("Phase 6: Domain/Account Leak", phase_necp_domain);
    run_phase("Phase 7: Memory Pressure", phase_necp_memory);

    printf("\n=== NECP Deep Analysis Complete ===\n");
    return 0;
}
