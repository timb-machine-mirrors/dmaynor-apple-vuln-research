/*
 * necp_deep.c — NECP deep analysis & info extraction
 *
 * We know necp_open/ADD/LIST/COPY/REMOVE all work from unprivileged.
 * This probe:
 * 1. Creates clients with various parameter types to find what's accepted
 * 2. Decodes the LIST response TLV structure
 * 3. Tests if we can influence other processes' network policy
 * 4. Checks what happens with action 18 (success, unknown purpose)
 * 5. Tests memory pressure via rapid client creation
 *
 * NECP TLV format: type(1 byte) + length(4 bytes) + value(N bytes)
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
#include <arpa/inet.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static uint64_t now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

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
    for (int w = 0; w < 150; w++) {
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

/* NECP parameter types (from XNU source / RE) */
#define NECP_TLV_NIL                   0
#define NECP_CLIENT_PARAMETER_APPLICATION 1
#define NECP_CLIENT_PARAMETER_REAL_APPLICATION 2
#define NECP_CLIENT_PARAMETER_DOMAIN   3
#define NECP_CLIENT_PARAMETER_ACCOUNT  4
#define NECP_CLIENT_PARAMETER_PID      5
#define NECP_CLIENT_PARAMETER_UID      6
#define NECP_CLIENT_PARAMETER_BOUND_INTERFACE 7
#define NECP_CLIENT_PARAMETER_TRAFFIC_CLASS 8
#define NECP_CLIENT_PARAMETER_IP_PROTOCOL 9
#define NECP_CLIENT_PARAMETER_LOCAL_ADDRESS 10
#define NECP_CLIENT_PARAMETER_REMOTE_ADDRESS 11
#define NECP_CLIENT_PARAMETER_FLAGS    15

static int build_tlv(char *buf, int offset, uint8_t type, const void *data, uint32_t len) {
    buf[offset] = type;
    memcpy(buf + offset + 1, &len, 4);
    if (data && len > 0)
        memcpy(buf + offset + 5, data, len);
    return offset + 5 + len;
}

/* ============================================ */
/* Phase 1: Decode LIST response                */
/* ============================================ */
static void phase_decode_list(void) {
    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) return;

    /* Add a client first */
    char client_id[16] = {0};
    char buffer[64] = {0};
    int off = 0;
    uint32_t pid_val = getpid();
    off = build_tlv(buffer, off, NECP_CLIENT_PARAMETER_APPLICATION, &pid_val, 4);

    syscall(502, fd, 1 /*ADD*/, client_id, sizeof(client_id), buffer, off);
    printf("  Created client: ");
    for (int i = 0; i < 16; i++) printf("%02x", (unsigned char)client_id[i]);
    printf("\n");

    /* LIST */
    char list_buf[8192] = {0};
    long r = syscall(502, fd, 4 /*LIST*/, client_id, sizeof(client_id),
                     list_buf, sizeof(list_buf));
    if (r <= 0) { printf("  LIST failed\n"); close(fd); return; }

    printf("  LIST returned %ld bytes. Decoding TLVs:\n", r);

    /* Parse TLV chain */
    int pos = 0;
    while (pos + 5 <= r) {
        uint8_t type = (uint8_t)list_buf[pos];
        uint32_t len;
        memcpy(&len, list_buf + pos + 1, 4);

        printf("    [offset=%d] type=%u len=%u", pos, type, len);

        if (pos + 5 + len > r) {
            printf(" (TRUNCATED)\n");
            break;
        }

        /* Decode known types */
        unsigned char *val = (unsigned char*)list_buf + pos + 5;
        if (len == 4 && (type == 1 || type == 2 || type == 5 || type == 6)) {
            uint32_t v;
            memcpy(&v, val, 4);
            printf(" value=%u (0x%x)", v, v);
        } else if (len == 16 && (type == 10 || type == 11)) {
            /* IPv4 sockaddr */
            struct sockaddr_in *sa = (struct sockaddr_in*)val;
            char ip[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip));
            printf(" addr=%s:%d", ip, ntohs(sa->sin_port));
        } else if (len > 0 && len <= 32) {
            printf(" hex=");
            for (uint32_t i = 0; i < len; i++)
                printf("%02x", val[i]);
        } else if (len > 32) {
            printf(" hex(first32)=");
            for (uint32_t i = 0; i < 32; i++)
                printf("%02x", val[i]);
            printf("...");
        }
        printf("\n");

        pos += 5 + len;
    }

    /* COPY the client too */
    char copy_buf[4096] = {0};
    r = syscall(502, fd, 3 /*COPY*/, client_id, sizeof(client_id),
                copy_buf, sizeof(copy_buf));
    if (r > 0) {
        printf("\n  COPY returned %ld bytes:\n", r);
        pos = 0;
        while (pos + 5 <= r) {
            uint8_t type = (uint8_t)copy_buf[pos];
            uint32_t len;
            memcpy(&len, copy_buf + pos + 1, 4);
            printf("    [offset=%d] type=%u len=%u", pos, type, len);
            if (len > 0 && len <= 32) {
                printf(" hex=");
                unsigned char *v = (unsigned char*)copy_buf + pos + 5;
                for (uint32_t i = 0; i < len; i++)
                    printf("%02x", v[i]);
            }
            printf("\n");
            pos += 5 + len;
            if (pos > r) break;
        }
    }

    close(fd);
}

/* ============================================ */
/* Phase 2: Parameter type exploration          */
/* ============================================ */
static void phase_param_types(void) {
    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) return;

    printf("  Testing which parameter types are accepted in ADD...\n");

    /* Test each parameter type 0-30 with 4-byte zero value */
    for (int ptype = 0; ptype <= 30; ptype++) {
        char client_id[16] = {0};
        char buffer[64] = {0};
        uint32_t val = 0;
        int off = build_tlv(buffer, 0, ptype, &val, 4);

        errno = 0;
        long r = syscall(502, fd, 1, client_id, sizeof(client_id), buffer, off);
        if (r == 0) {
            printf("    type=%d: ACCEPTED", ptype);
            printf(" id=");
            for (int i = 0; i < 4; i++) printf("%02x", (unsigned char)client_id[i]);
            printf("...\n");

            /* Clean up */
            syscall(502, fd, 2, client_id, sizeof(client_id), NULL, 0);
        } else if (errno != EINVAL) {
            printf("    type=%d: errno=%d (%s)\n", ptype, errno, strerror(errno));
        }
    }

    /* Test with specific interesting values */
    printf("\n  Testing targeted parameter combinations...\n");

    /* Remote address = 8.8.8.8:53 */
    {
        char client_id[16] = {0};
        char buffer[128] = {0};
        int off = 0;

        struct sockaddr_in remote;
        memset(&remote, 0, sizeof(remote));
        remote.sin_len = sizeof(remote);
        remote.sin_family = AF_INET;
        remote.sin_port = htons(53);
        inet_pton(AF_INET, "8.8.8.8", &remote.sin_addr);

        off = build_tlv(buffer, off, NECP_CLIENT_PARAMETER_REMOTE_ADDRESS,
                       &remote, sizeof(remote));

        uint8_t proto = 17; /* UDP */
        off = build_tlv(buffer, off, NECP_CLIENT_PARAMETER_IP_PROTOCOL,
                       &proto, 1);

        errno = 0;
        long r = syscall(502, fd, 1, client_id, sizeof(client_id), buffer, off);
        printf("    remote=8.8.8.8:53/UDP: %s\n",
               r == 0 ? "ACCEPTED" : strerror(errno));

        if (r == 0) {
            /* LIST to see what policy data we get back */
            char list_buf[4096] = {0};
            r = syscall(502, fd, 4, client_id, sizeof(client_id),
                        list_buf, sizeof(list_buf));
            if (r > 0) {
                printf("    LIST returned %ld bytes (policy for DNS query)\n", r);
                /* Dump first 128 bytes */
                printf("    data: ");
                for (long i = 0; i < r && i < 128; i++)
                    printf("%02x", (unsigned char)list_buf[i]);
                printf("\n");
            }
            syscall(502, fd, 2, client_id, sizeof(client_id), NULL, 0);
        }
    }

    /* Bound interface = en0 */
    {
        char client_id[16] = {0};
        char buffer[128] = {0};
        int off = 0;

        uint32_t ifindex = 1; /* en0 typically */
        off = build_tlv(buffer, off, NECP_CLIENT_PARAMETER_BOUND_INTERFACE,
                       &ifindex, sizeof(ifindex));

        errno = 0;
        long r = syscall(502, fd, 1, client_id, sizeof(client_id), buffer, off);
        printf("    bound_if=1(en0): %s\n",
               r == 0 ? "ACCEPTED" : strerror(errno));
        if (r == 0)
            syscall(502, fd, 2, client_id, sizeof(client_id), NULL, 0);
    }

    close(fd);
}

/* ============================================ */
/* Phase 3: Action 18 (unknown) exploration     */
/* ============================================ */
static void phase_action18(void) {
    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) return;

    printf("  Action 18 returned SUCCESS earlier. Testing with various inputs...\n");

    /* First add a client */
    char client_id[16] = {0};
    char buffer[64] = {0};
    uint32_t pid_val = getpid();
    int off = build_tlv(buffer, 0, NECP_CLIENT_PARAMETER_APPLICATION, &pid_val, 4);
    syscall(502, fd, 1, client_id, sizeof(client_id), buffer, off);

    /* Test action 18 with different buffer sizes */
    for (int sz = 0; sz <= 4096; sz = (sz == 0) ? 1 : sz * 2) {
        char *buf = calloc(1, sz > 0 ? sz : 1);
        char out[4096] = {0};

        errno = 0;
        uint64_t t0 = now_us();
        long r = syscall(502, fd, 18, client_id, sizeof(client_id), buf, sz);
        uint64_t dt = now_us() - t0;

        printf("    action=18 bufsize=%d: ret=%ld errno=%d dt=%lluus", sz, r, errno, (unsigned long long)dt);
        if (r > 0) {
            printf(" returned %ld bytes", r);
        }
        printf("\n");
        free(buf);
    }

    /* Test other interesting action codes more carefully */
    printf("\n  Extended action code sweep (0-30):\n");
    for (int act = 0; act <= 30; act++) {
        char buf[4096] = {0};
        errno = 0;
        uint64_t t0 = now_us();
        long r = syscall(502, fd, act, client_id, sizeof(client_id), buf, sizeof(buf));
        uint64_t dt = now_us() - t0;

        if (errno != EINVAL)
            printf("    action=%d: ret=%ld errno=%d (%s) dt=%lluus\n",
                   act, r, errno, strerror(errno), (unsigned long long)dt);
    }

    close(fd);
}

/* ============================================ */
/* Phase 4: Cross-process info leak test        */
/* ============================================ */
static void phase_cross_process(void) {
    printf("  Testing if we can see other processes' NECP state...\n");

    /* Open NECP fd and LIST without adding any clients */
    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) return;

    /* Try listing with a zeroed client_id */
    char client_id[16] = {0};
    char list_buf[16384] = {0};

    /* Create a few clients with PID of other processes */
    pid_t pids[] = {1, getppid(), 0};
    const char *names[] = {"launchd", "parent", "kernel"};

    for (int i = 0; i < 3; i++) {
        char buffer[64] = {0};
        uint32_t p = pids[i];
        int off = build_tlv(buffer, 0, NECP_CLIENT_PARAMETER_PID, &p, 4);

        memset(client_id, 0, sizeof(client_id));
        errno = 0;
        long r = syscall(502, fd, 1, client_id, sizeof(client_id), buffer, off);
        printf("    ADD with PID=%d (%s): %s", pids[i], names[i],
               r == 0 ? "ACCEPTED" : strerror(errno));
        if (r == 0) {
            /* LIST this client */
            memset(list_buf, 0, sizeof(list_buf));
            r = syscall(502, fd, 4, client_id, sizeof(client_id),
                        list_buf, sizeof(list_buf));
            if (r > 0) {
                printf(" LIST=%ld bytes", r);

                /* Check if we see different data vs our own PID */
                /* Look for IP addresses in the data */
                for (long j = 0; j + 4 <= r; j++) {
                    uint8_t *b = (uint8_t*)list_buf + j;
                    /* Check for common private IP patterns */
                    if (b[0] == 192 && b[1] == 168) {
                        printf(" found=192.168.%d.%d@%ld", b[2], b[3], j);
                    } else if (b[0] == 10) {
                        printf(" found=10.%d.%d.%d@%ld", b[1], b[2], b[3], j);
                    }
                }
            }
            printf("\n");
            syscall(502, fd, 2, client_id, sizeof(client_id), NULL, 0);
        } else {
            printf("\n");
        }
    }

    close(fd);
}

/* ============================================ */
/* Phase 5: Kernel memory pressure test         */
/* ============================================ */
static void phase_memory_pressure(void) {
    printf("  Testing kernel memory allocation via NECP clients...\n");

    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) return;

    /* Add clients with large parameter buffers */
    int count = 0;
    uint64_t t0 = now_us();

    for (int i = 0; i < 5000; i++) {
        char client_id[16] = {0};
        char buffer[1024] = {0};

        /* Build a large TLV chain */
        int off = 0;
        uint32_t pid_val = getpid();
        off = build_tlv(buffer, off, NECP_CLIENT_PARAMETER_APPLICATION, &pid_val, 4);

        /* Add some padding data */
        char domain[128];
        memset(domain, 'A', 127);
        domain[127] = 0;
        off = build_tlv(buffer, off, NECP_CLIENT_PARAMETER_DOMAIN, domain, 128);

        char account[128];
        memset(account, 'B', 127);
        account[127] = 0;
        off = build_tlv(buffer, off, NECP_CLIENT_PARAMETER_ACCOUNT, account, 128);

        errno = 0;
        long r = syscall(502, fd, 1, client_id, sizeof(client_id), buffer, off);
        if (r < 0) break;
        count++;
    }

    uint64_t dt = now_us() - t0;
    printf("  Created %d clients with ~270 bytes each in %lluus\n",
           count, (unsigned long long)dt);
    printf("  Estimated kernel allocation: ~%d KB\n", (count * 270) / 1024);
    printf("  Rate: %.0f clients/sec\n", count * 1000000.0 / dt);

    /* Don't clean up — let fd close do it */
    close(fd);
}

int main(void) {
    printf("=== NECP Deep Analysis & Info Extraction ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n\n");

    run_phase("Phase 1: Decode LIST TLV Response", phase_decode_list);
    run_phase("Phase 2: Parameter Type Exploration", phase_param_types);
    run_phase("Phase 3: Action 18 & Extended Actions", phase_action18);
    run_phase("Phase 4: Cross-Process Info Leak", phase_cross_process);
    run_phase("Phase 5: Kernel Memory Pressure", phase_memory_pressure);

    printf("=== NECP deep analysis complete ===\n");
    return 0;
}
