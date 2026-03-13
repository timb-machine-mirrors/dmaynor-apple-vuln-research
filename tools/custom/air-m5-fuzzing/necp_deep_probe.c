/*
 * necp_deep_probe.c — Deep NECP exploitation probe
 *
 * Phase 10.2: Test policy manipulation, PID impersonation,
 * undocumented actions, and network state influence.
 *
 * NECP syscall interface:
 *   syscall(501) = necp_open(flags, ...)
 *   syscall(502, fd, action, ...) = necp_client_action(fd, action, client_id, id_len, buffer, len)
 *
 * Authorized security research tool — MacBook Air M5 (T8142)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/syscall.h>
#include <arpa/inet.h>

/* NECP TLV parameter types (from XNU headers) */
#define NECP_CLIENT_PARAMETER_APPLICATION     1
#define NECP_CLIENT_PARAMETER_PID            2
#define NECP_CLIENT_PARAMETER_REAL_APPLICATION 3
#define NECP_CLIENT_PARAMETER_DOMAIN         4
#define NECP_CLIENT_PARAMETER_ACCOUNT        5
#define NECP_CLIENT_PARAMETER_TRAFFIC_CLASS   6
#define NECP_CLIENT_PARAMETER_IP_PROTOCOL    7
#define NECP_CLIENT_PARAMETER_LOCAL_ADDRESS   8
#define NECP_CLIENT_PARAMETER_REMOTE_ADDRESS  9
#define NECP_CLIENT_PARAMETER_FLAGS          10
#define NECP_CLIENT_PARAMETER_REQUIRE_AGENT_TYPE 11
#define NECP_CLIENT_PARAMETER_PREFER_AGENT_TYPE  12
#define NECP_CLIENT_PARAMETER_AVOID_AGENT    13
#define NECP_CLIENT_PARAMETER_REQUIRE_AGENT  14
#define NECP_CLIENT_PARAMETER_BOUND_INTERFACE 15

/* NECP action codes */
#define NECP_CLIENT_ACTION_ADD       1
#define NECP_CLIENT_ACTION_REMOVE    2
#define NECP_CLIENT_ACTION_COPY      3
#define NECP_CLIENT_ACTION_LIST      4
#define NECP_CLIENT_ACTION_APPLY     5
#define NECP_CLIENT_ACTION_AGENT     6

static void hexdump(const uint8_t *data, size_t len, int max) {
    if ((int)len > max) len = max;
    for (size_t i = 0; i < len; i += 16) {
        printf("    %04zx: ", i);
        for (size_t j = 0; j < 16; j++) {
            if (i + j < len) printf("%02x ", data[i + j]);
            else printf("   ");
        }
        printf(" |");
        for (size_t j = 0; j < 16 && i + j < len; j++) {
            uint8_t c = data[i + j];
            printf("%c", (c >= 0x20 && c < 0x7f) ? c : '.');
        }
        printf("|\n");
    }
}

/* Build TLV parameter buffer */
static int build_tlv(uint8_t *buf, int offset, uint8_t type, const void *val, uint16_t len) {
    buf[offset] = type;
    buf[offset + 1] = (len >> 8) & 0xff;
    buf[offset + 2] = len & 0xff;
    /* Wait — NECP uses type(1) + length(4) in network byte order */
    /* Actually checking XNU source: NECP TLV is type(1) + length(4, network order) + data */
    buf[offset] = type;
    uint32_t nlen = htonl(len);
    memcpy(buf + offset + 1, &nlen, 4);
    if (val && len > 0) memcpy(buf + offset + 5, val, len);
    return offset + 5 + len;
}

static int necp_open(void) {
    return syscall(501, 0, 0);
}

static long necp_action(int fd, int action, void *cid, size_t cidlen,
                         void *buf, size_t buflen) {
    return syscall(502, fd, action, cid, cidlen, buf, buflen);
}

/*
 * Test 1: Complete action sweep (0-50)
 */
static void test_action_sweep(void) {
    printf("\n=== TEST 1: NECP Action Sweep (0-50) ===\n\n");

    int fd = necp_open();
    if (fd < 0) { printf("  necp_open failed: %s\n", strerror(errno)); return; }
    printf("  NECP fd=%d\n\n", fd);

    /* First add a client to have a valid client_id */
    uint8_t client_id[16] = {0};
    uint8_t params[32] = {0};
    int plen = 0;
    uint32_t pid = getpid();
    plen = build_tlv(params, plen, NECP_CLIENT_PARAMETER_PID, &pid, sizeof(pid));

    long ret = necp_action(fd, NECP_CLIENT_ACTION_ADD, client_id, 16, params, plen);
    printf("  ADD result: %ld (errno=%d %s)\n", ret, errno, ret < 0 ? strerror(errno) : "OK");
    printf("  Client ID: ");
    for (int i = 0; i < 16; i++) printf("%02x", client_id[i]);
    printf("\n\n");

    /* Sweep actions 0-50 */
    for (int action = 0; action <= 50; action++) {
        if (action == 1) continue; /* skip ADD — already done */

        uint8_t buf[4096] = {0};
        errno = 0;
        long r = necp_action(fd, action, client_id, 16, buf, sizeof(buf));

        if (r >= 0) {
            printf("  [action %2d] SUCCESS (ret=%ld)", action, r);
            if (r > 0 && r < 4096) printf(" — %ld bytes returned", r);
            printf("\n");
            if (r > 0 && r <= 512) hexdump(buf, r, 256);
        } else {
            int e = errno;
            const char *ename = "?";
            switch(e) {
                case EPERM: ename = "EPERM"; break;
                case ENOTSUP: ename = "ENOTSUP"; break;
                case EINVAL: ename = "EINVAL"; break;
                case ENOENT: ename = "ENOENT"; break;
                case EAUTH: ename = "EAUTH"; break;
                case ENOSYS: ename = "ENOSYS"; break;
                case ERANGE: ename = "ERANGE"; break;
                case ENOMEM: ename = "ENOMEM"; break;
                case EBUSY: ename = "EBUSY"; break;
                default: ename = strerror(e); break;
            }
            printf("  [action %2d] FAILED: %s (%d)\n", action, ename, e);
        }
    }

    close(fd);
}

/*
 * Test 2: APPLY (action 5) with various policy TLVs
 */
static void test_apply_policies(void) {
    printf("\n=== TEST 2: NECP APPLY (Action 5) Policy Attempts ===\n\n");

    struct {
        const char *desc;
        uint8_t params[256];
        int plen;
    } policies[10];
    int npolicies = 0;

    /* Policy 1: simple PID-only */
    {
        policies[npolicies].plen = 0;
        uint32_t pid = getpid();
        policies[npolicies].plen = build_tlv(policies[npolicies].params, 0,
            NECP_CLIENT_PARAMETER_PID, &pid, sizeof(pid));
        policies[npolicies].desc = "PID only (self)";
        npolicies++;
    }

    /* Policy 2: PID=0 (kernel) */
    {
        policies[npolicies].plen = 0;
        uint32_t pid = 0;
        policies[npolicies].plen = build_tlv(policies[npolicies].params, 0,
            NECP_CLIENT_PARAMETER_PID, &pid, sizeof(pid));
        policies[npolicies].desc = "PID=0 (kernel)";
        npolicies++;
    }

    /* Policy 3: PID=1 (launchd) */
    {
        policies[npolicies].plen = 0;
        uint32_t pid = 1;
        policies[npolicies].plen = build_tlv(policies[npolicies].params, 0,
            NECP_CLIENT_PARAMETER_PID, &pid, sizeof(pid));
        policies[npolicies].desc = "PID=1 (launchd)";
        npolicies++;
    }

    /* Policy 4: with local address */
    {
        int pl = 0;
        uint32_t pid = getpid();
        pl = build_tlv(policies[npolicies].params, pl,
            NECP_CLIENT_PARAMETER_PID, &pid, sizeof(pid));
        /* sockaddr_in for 0.0.0.0:0 */
        struct { uint8_t len; uint8_t family; uint16_t port; uint32_t addr; uint8_t zero[8]; } sa = {
            .len = 16, .family = 2 /* AF_INET */, .port = 0, .addr = 0
        };
        pl = build_tlv(policies[npolicies].params, pl,
            NECP_CLIENT_PARAMETER_LOCAL_ADDRESS, &sa, sizeof(sa));
        policies[npolicies].plen = pl;
        policies[npolicies].desc = "PID + local addr 0.0.0.0";
        npolicies++;
    }

    /* Policy 5: with remote address (1.1.1.1:443) */
    {
        int pl = 0;
        uint32_t pid = getpid();
        pl = build_tlv(policies[npolicies].params, pl,
            NECP_CLIENT_PARAMETER_PID, &pid, sizeof(pid));
        struct { uint8_t len; uint8_t family; uint16_t port; uint32_t addr; uint8_t zero[8]; } sa = {
            .len = 16, .family = 2, .port = htons(443), .addr = 0
        };
        inet_pton(AF_INET, "1.1.1.1", &sa.addr);
        pl = build_tlv(policies[npolicies].params, pl,
            NECP_CLIENT_PARAMETER_REMOTE_ADDRESS, &sa, sizeof(sa));
        policies[npolicies].plen = pl;
        policies[npolicies].desc = "PID + remote addr 1.1.1.1:443";
        npolicies++;
    }

    /* Policy 6: traffic class */
    {
        int pl = 0;
        uint32_t pid = getpid();
        pl = build_tlv(policies[npolicies].params, pl,
            NECP_CLIENT_PARAMETER_PID, &pid, sizeof(pid));
        uint32_t tc = 200; /* high priority */
        pl = build_tlv(policies[npolicies].params, pl,
            NECP_CLIENT_PARAMETER_TRAFFIC_CLASS, &tc, sizeof(tc));
        policies[npolicies].plen = pl;
        policies[npolicies].desc = "PID + traffic_class=200 (high priority)";
        npolicies++;
    }

    for (int i = 0; i < npolicies; i++) {
        int fd = necp_open();
        if (fd < 0) continue;

        uint8_t cid[16] = {0};
        /* Add client first */
        necp_action(fd, NECP_CLIENT_ACTION_ADD, cid, 16,
                     policies[i].params, policies[i].plen);

        /* Try APPLY */
        errno = 0;
        long ret = necp_action(fd, NECP_CLIENT_ACTION_APPLY, cid, 16,
                               policies[i].params, policies[i].plen);
        printf("  [%s] APPLY: ret=%ld errno=%d (%s)\n",
               policies[i].desc, ret, errno, ret < 0 ? strerror(errno) : "OK");

        close(fd);
    }
}

/*
 * Test 3: PID impersonation — check if LIST returns different routing for different PIDs
 */
static void test_pid_impersonation(void) {
    printf("\n=== TEST 3: PID Impersonation — Routing Differences ===\n\n");

    uint32_t pids[] = {0, 1, (uint32_t)getpid(), 42, 9999, 65535};
    const char *pid_names[] = {"kernel(0)", "launchd(1)", "self", "42", "9999", "65535"};

    for (int i = 0; i < 6; i++) {
        int fd = necp_open();
        if (fd < 0) continue;

        uint8_t cid[16] = {0};
        uint8_t params[32];
        int plen = build_tlv(params, 0, NECP_CLIENT_PARAMETER_PID, &pids[i], sizeof(pids[i]));

        necp_action(fd, NECP_CLIENT_ACTION_ADD, cid, 16, params, plen);

        uint8_t listbuf[4096] = {0};
        errno = 0;
        long r = necp_action(fd, NECP_CLIENT_ACTION_LIST, cid, 16, listbuf, sizeof(listbuf));

        printf("  PID=%s: LIST returned %ld bytes\n", pid_names[i], r);
        if (r > 0) {
            /* Extract key fields from TLV for comparison */
            /* Look for sockaddr (type=212) containing IP */
            int found_ip = 0;
            for (int off = 0; off < r - 10; off++) {
                if (listbuf[off] == 212 && off + 5 < r) {
                    /* Found type 212 — sockaddr */
                    uint8_t family = listbuf[off + 6];
                    if (family == 2 && off + 12 < r) { /* AF_INET */
                        char ipstr[INET_ADDRSTRLEN];
                        inet_ntop(AF_INET, &listbuf[off + 9], ipstr, sizeof(ipstr));
                        printf("    → IP: %s\n", ipstr);
                        found_ip = 1;
                    }
                }
            }
            if (!found_ip) {
                /* Dump first 64 bytes for comparison */
                hexdump(listbuf, r < 64 ? r : 64, 64);
            }
        }

        close(fd);
    }
}

/*
 * Test 4: Action 18 deep probe — what does the mystery action do?
 */
static void test_action18(void) {
    printf("\n=== TEST 4: Action 18 (Mystery) Deep Probe ===\n\n");

    int fd = necp_open();
    if (fd < 0) return;

    uint8_t cid[16] = {0};
    uint8_t params[32];
    uint32_t pid = getpid();
    int plen = build_tlv(params, 0, NECP_CLIENT_PARAMETER_PID, &pid, sizeof(pid));
    necp_action(fd, NECP_CLIENT_ACTION_ADD, cid, 16, params, plen);

    /* Test 18 with various buffer sizes */
    printf("  Action 18 with different output buffers:\n");
    int sizes[] = {0, 16, 64, 256, 1024, 4096};
    for (int i = 0; i < 6; i++) {
        uint8_t buf[4096] = {0xAA}; /* fill with sentinel */
        memset(buf, 0xAA, sizeof(buf));
        errno = 0;
        long r = necp_action(fd, 18, cid, 16, buf, sizes[i]);
        printf("    buf=%4d: ret=%ld errno=%d", sizes[i], r, errno);
        if (r > 0) {
            printf(" — %ld bytes returned\n", r);
            hexdump(buf, r < 128 ? r : 128, 128);
        } else if (r == 0) {
            /* Check if buffer was modified */
            int modified = 0;
            for (int j = 0; j < sizes[i] && j < 4096; j++) {
                if (buf[j] != 0xAA) { modified = 1; break; }
            }
            printf(" — buf %s\n", modified ? "MODIFIED" : "unchanged");
        } else {
            printf(" (%s)\n", strerror(errno));
        }
    }

    /* Test 18 repeatedly — does state change? */
    printf("\n  Action 18 repeated 5x (state change test):\n");
    for (int i = 0; i < 5; i++) {
        uint8_t buf[256] = {0};
        errno = 0;
        long r = necp_action(fd, 18, cid, 16, buf, sizeof(buf));
        printf("    [%d] ret=%ld errno=%d\n", i, r, errno);
    }

    close(fd);
}

/*
 * Test 5: COPY action — what state is returned?
 */
static void test_copy_state(void) {
    printf("\n=== TEST 5: COPY Action — Client State Dump ===\n\n");

    int fd = necp_open();
    if (fd < 0) return;

    /* Add client with rich parameters */
    uint8_t cid[16] = {0};
    uint8_t params[256];
    int pl = 0;
    uint32_t pid = getpid();
    pl = build_tlv(params, pl, NECP_CLIENT_PARAMETER_PID, &pid, sizeof(pid));

    /* Add domain */
    const char *domain = "test.example.com";
    pl = build_tlv(params, pl, NECP_CLIENT_PARAMETER_DOMAIN, domain, strlen(domain));

    /* Add remote address */
    struct { uint8_t len; uint8_t family; uint16_t port; uint32_t addr; uint8_t zero[8]; } sa = {
        .len = 16, .family = 2, .port = htons(443), .addr = 0
    };
    inet_pton(AF_INET, "1.1.1.1", &sa.addr);
    pl = build_tlv(params, pl, NECP_CLIENT_PARAMETER_REMOTE_ADDRESS, &sa, sizeof(sa));

    necp_action(fd, NECP_CLIENT_ACTION_ADD, cid, 16, params, pl);

    /* COPY client state */
    uint8_t statebuf[8192] = {0};
    errno = 0;
    long r = necp_action(fd, NECP_CLIENT_ACTION_COPY, cid, 16, statebuf, sizeof(statebuf));

    printf("  COPY result: %ld bytes\n", r);
    if (r > 0) {
        hexdump(statebuf, r < 512 ? r : 512, 512);

        /* Parse TLV structure */
        printf("\n  TLV parse:\n");
        int off = 0;
        while (off + 5 <= r) {
            uint8_t type = statebuf[off];
            uint32_t len;
            memcpy(&len, statebuf + off + 1, 4);
            len = ntohl(len);
            printf("    type=%3d len=%4u", type, len);

            if (off + 5 + len <= r) {
                /* Try to interpret based on type */
                if (len == 4) {
                    uint32_t val;
                    memcpy(&val, statebuf + off + 5, 4);
                    printf("  val=0x%08x (%u)", val, val);
                }
                if (type == 212 && len >= 8) { /* sockaddr */
                    uint8_t family = statebuf[off + 6];
                    if (family == 2 && len >= 12) {
                        char ipstr[INET_ADDRSTRLEN];
                        inet_ntop(AF_INET, statebuf + off + 9, ipstr, sizeof(ipstr));
                        uint16_t port;
                        memcpy(&port, statebuf + off + 7, 2);
                        printf("  → %s:%d", ipstr, ntohs(port));
                    }
                }
            }
            printf("\n");

            if (len == 0) break; /* avoid infinite loop */
            off += 5 + len;
        }
    }

    close(fd);
}

/*
 * Test 6: necp_open with different flags
 */
static void test_open_flags(void) {
    printf("\n=== TEST 6: necp_open() with Different Flags ===\n\n");

    for (uint32_t flags = 0; flags <= 16; flags++) {
        errno = 0;
        int fd = syscall(501, flags, 0);
        if (fd >= 0) {
            printf("  flags=0x%02x: fd=%d SUCCESS\n", flags, fd);
            close(fd);
        } else {
            printf("  flags=0x%02x: FAILED (%s)\n", flags, strerror(errno));
        }
    }

    /* Test with second argument */
    printf("\n  Testing second argument:\n");
    for (uint64_t arg2 = 0; arg2 <= 4; arg2++) {
        errno = 0;
        int fd = syscall(501, 0, arg2);
        if (fd >= 0) {
            printf("  arg2=%llu: fd=%d SUCCESS\n", arg2, fd);
            close(fd);
        } else {
            printf("  arg2=%llu: FAILED (%s)\n", arg2, strerror(errno));
        }
    }
}

int main(void) {
    printf("=== NECP Deep Exploitation Probe ===\n");
    printf("MacBook Air M5 (T8142), macOS 26.3.1\n");
    printf("PID: %d\n", getpid());

    test_open_flags();
    test_action_sweep();
    test_apply_policies();
    test_pid_impersonation();
    test_action18();
    test_copy_state();

    printf("\n=== Complete ===\n");
    return 0;
}
