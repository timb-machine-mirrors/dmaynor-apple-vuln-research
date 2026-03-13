/*
 * necp_probe.c — NECP (Network Extension Control Policy) deep probe
 *
 * syscall(501) = necp_open() succeeds from unprivileged, returning a kernel fd.
 * This probes the NECP syscall interface to discover what operations
 * are accessible and what data can be extracted or manipulated.
 *
 * NECP syscalls (macOS arm64):
 *  501 = necp_open
 *  502 = necp_client_action
 *  503 = necp_match_policy
 *  504 = necp_session_open
 *  505 = necp_session_action
 *  506-510 = other necp/channel ops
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

/* ============================================ */
/* Phase 1: Open NECP fd and explore            */
/* ============================================ */
static void phase_necp_open(void) {
    printf("  Opening NECP fd via syscall(501)...\n");
    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) {
        printf("  necp_open failed: %s\n", strerror(errno));
        return;
    }
    printf("  necp_open: SUCCESS fd=%d\n", fd);

    /* Try to read from the fd */
    char buf[4096] = {0};
    ssize_t n = read(fd, buf, sizeof(buf));
    printf("  read(fd): ret=%zd errno=%d (%s)\n", n, errno, strerror(errno));
    if (n > 0) {
        printf("  DATA: ");
        for (ssize_t i = 0; i < n && i < 64; i++)
            printf("%02x", (unsigned char)buf[i]);
        printf("\n");
    }

    /* Can we open multiple? */
    int fds[20];
    int nfds = 0;
    for (int i = 0; i < 20; i++) {
        fds[i] = (int)syscall(501, 0, 0);
        if (fds[i] >= 0) nfds++;
        else break;
    }
    printf("  Multiple opens: %d fds opened\n", nfds);
    for (int i = 0; i < nfds; i++) close(fds[i]);

    close(fd);
}

/* ============================================ */
/* Phase 2: necp_client_action (502)            */
/* ============================================ */
static void phase_necp_client_action(void) {
    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) { printf("  necp_open failed\n"); return; }

    printf("  Testing necp_client_action (syscall 502)...\n");

    /* necp_client_action(fd, action, client_id, client_id_len, buffer, buffer_size)
     * Actions: 1=ADD, 2=REMOVE, 3=COPY, 4=LIST, etc.
     */
    char client_id[16] = {0};
    char buffer[4096] = {0};

    /* Action 4 = LIST — list all NECP clients */
    errno = 0;
    long r = syscall(502, fd, 4 /*LIST*/, client_id, sizeof(client_id),
                     buffer, sizeof(buffer));
    printf("  action=LIST: ret=%ld errno=%d (%s)\n", r, errno, strerror(errno));
    if (r > 0) {
        printf("  LIST DATA (%ld bytes): ", r);
        for (long i = 0; i < r && i < 128; i++)
            printf("%02x", (unsigned char)buffer[i]);
        printf("\n");
    }

    /* Action 3 = COPY — copy client state */
    memset(buffer, 0, sizeof(buffer));
    errno = 0;
    r = syscall(502, fd, 3 /*COPY*/, client_id, sizeof(client_id),
                buffer, sizeof(buffer));
    printf("  action=COPY: ret=%ld errno=%d (%s)\n", r, errno, strerror(errno));

    /* Action 1 = ADD — try to add a client */
    /* TLV format: type(1) + length(4) + value */
    memset(buffer, 0, sizeof(buffer));
    buffer[0] = 1; /* NECP_CLIENT_PARAMETER_APPLICATION */
    *(uint32_t*)(buffer+1) = 4;
    *(uint32_t*)(buffer+5) = getpid();

    errno = 0;
    r = syscall(502, fd, 1 /*ADD*/, client_id, sizeof(client_id),
                buffer, 9);
    printf("  action=ADD: ret=%ld errno=%d (%s)", r, errno, strerror(errno));
    if (r >= 0) {
        printf(" client_id=");
        for (int i = 0; i < 16; i++) printf("%02x", (unsigned char)client_id[i]);
    }
    printf("\n");

    /* If ADD worked, try to list again */
    if (r >= 0) {
        memset(buffer, 0, sizeof(buffer));
        errno = 0;
        r = syscall(502, fd, 4 /*LIST*/, client_id, sizeof(client_id),
                     buffer, sizeof(buffer));
        printf("  action=LIST (after ADD): ret=%ld errno=%d\n", r, errno);
        if (r > 0) {
            printf("  LIST DATA (%ld bytes): ", r);
            for (long i = 0; i < r && i < 128; i++)
                printf("%02x", (unsigned char)buffer[i]);
            printf("\n");
        }

        /* Try COPY on our new client */
        memset(buffer, 0, sizeof(buffer));
        errno = 0;
        r = syscall(502, fd, 3 /*COPY*/, client_id, sizeof(client_id),
                     buffer, sizeof(buffer));
        printf("  action=COPY (our client): ret=%ld errno=%d\n", r, errno);
        if (r > 0) {
            printf("  COPY DATA (%ld bytes): ", r);
            for (long i = 0; i < r && i < 128; i++)
                printf("%02x", (unsigned char)buffer[i]);
            printf("\n");
        }

        /* Try REMOVE */
        errno = 0;
        r = syscall(502, fd, 2 /*REMOVE*/, client_id, sizeof(client_id),
                     NULL, 0);
        printf("  action=REMOVE: ret=%ld errno=%d\n", r, errno);
    }

    /* Try all action codes 0-20 */
    printf("\n  Action code sweep (0-20):\n");
    for (int act = 0; act <= 20; act++) {
        if (act == 1 || act == 2 || act == 3 || act == 4) continue; /* Already tested */
        memset(buffer, 0, sizeof(buffer));
        memset(client_id, 0, sizeof(client_id));
        errno = 0;
        r = syscall(502, fd, act, client_id, sizeof(client_id),
                     buffer, sizeof(buffer));
        if (errno != EINVAL && errno != ENOSYS)
            printf("    action=%d: ret=%ld errno=%d (%s)\n", act, r, errno, strerror(errno));
    }

    close(fd);
}

/* ============================================ */
/* Phase 3: necp_match_policy (503)             */
/* ============================================ */
static void phase_necp_match_policy(void) {
    printf("  Testing necp_match_policy (syscall 503)...\n");

    /* necp_match_policy(conditions, condition_size, result) */
    char conditions[256] = {0};
    char result[4096] = {0};

    /* Try with empty conditions */
    errno = 0;
    long r = syscall(503, conditions, 0, result);
    printf("  empty conditions: ret=%ld errno=%d (%s)\n", r, errno, strerror(errno));

    /* Try with a basic condition TLV */
    /* Condition: match all (type=0, len=0) */
    conditions[0] = 0; /* type */
    *(uint32_t*)(conditions+1) = 0; /* length */

    errno = 0;
    r = syscall(503, conditions, 5, result);
    printf("  basic condition: ret=%ld errno=%d (%s)\n", r, errno, strerror(errno));
    if (r > 0) {
        printf("  POLICY RESULT (%ld bytes): ", r);
        for (long i = 0; i < r && i < 64; i++)
            printf("%02x", (unsigned char)result[i]);
        printf("\n");
    }

    /* Try with application PID condition */
    conditions[0] = 1; /* NECP_POLICY_CONDITION_APPLICATION */
    *(uint32_t*)(conditions+1) = 4;
    *(uint32_t*)(conditions+5) = getpid();

    errno = 0;
    r = syscall(503, conditions, 9, result);
    printf("  app PID condition: ret=%ld errno=%d (%s)\n", r, errno, strerror(errno));
    if (r > 0) {
        printf("  POLICY RESULT (%ld bytes): ", r);
        for (long i = 0; i < r && i < 128; i++)
            printf("%02x", (unsigned char)result[i]);
        printf("\n");
    }
}

/* ============================================ */
/* Phase 4: necp_session_open (504)             */
/* ============================================ */
static void phase_necp_session(void) {
    printf("  Testing necp_session_open (syscall 504)...\n");

    errno = 0;
    int fd = (int)syscall(504, 0, 0);
    printf("  necp_session_open: ret=%d errno=%d (%s)\n", fd, errno, strerror(errno));

    if (fd >= 0) {
        printf("  *** SESSION FD OPEN FROM UNPRIVILEGED ***\n");

        /* necp_session_action(fd, action, in_buffer, in_length, out_buffer, out_length) */
        char in_buf[256] = {0};
        char out_buf[4096] = {0};

        /* Try various session actions */
        for (int act = 0; act <= 10; act++) {
            errno = 0;
            long r = syscall(505, fd, act, in_buf, sizeof(in_buf),
                             out_buf, sizeof(out_buf));
            if (errno != EINVAL)
                printf("    session_action(%d): ret=%ld errno=%d (%s)\n",
                       act, r, errno, strerror(errno));
        }
        close(fd);
    }
}

/* ============================================ */
/* Phase 5: Skywalk channel syscalls            */
/* ============================================ */
static void phase_channel_syscalls(void) {
    printf("  Testing Skywalk channel syscalls (506-520)...\n");

    for (int sn = 506; sn <= 520; sn++) {
        errno = 0;
        long r = syscall(sn, 0, 0, 0, 0, 0, 0);
        if (errno != ENOSYS)
            printf("  syscall(%d): ret=%ld errno=%d (%s)\n", sn, r, errno, strerror(errno));
    }

    /* Try __nexus_open specifically */
    printf("\n  Trying __nexus_open patterns...\n");
    /* nexus_open needs: nexus_controller, flags */
    errno = 0;
    long r = syscall(506, 0, 0);
    printf("  syscall(506, 0, 0): ret=%ld errno=%d (%s)\n", r, errno, strerror(errno));

    /* Try __channel_open */
    errno = 0;
    r = syscall(507, 0, 0, 0, 0);
    printf("  syscall(507, 0,0,0,0): ret=%ld errno=%d (%s)\n", r, errno, strerror(errno));
}

/* ============================================ */
/* Phase 6: NECP resource exhaustion test       */
/* ============================================ */
static void phase_necp_exhaust(void) {
    printf("  Testing NECP fd exhaustion...\n");

    int count = 0;
    int fds[10000];
    for (int i = 0; i < 10000; i++) {
        fds[i] = (int)syscall(501, 0, 0);
        if (fds[i] < 0) break;
        count++;
    }
    printf("  Opened %d NECP fds before failure (errno=%d: %s)\n",
           count, errno, strerror(errno));

    /* Check what the limit is */
    if (count > 0)
        printf("  Last fd number: %d\n", fds[count-1]);

    /* Clean up */
    for (int i = 0; i < count; i++) close(fds[i]);

    /* Now test: can we add many clients to a single fd? */
    int fd = (int)syscall(501, 0, 0);
    if (fd < 0) return;

    int clients = 0;
    for (int i = 0; i < 1000; i++) {
        char client_id[16] = {0};
        char buffer[32] = {0};
        buffer[0] = 1; /* type */
        *(uint32_t*)(buffer+1) = 4;
        *(uint32_t*)(buffer+5) = getpid();

        errno = 0;
        long r = syscall(502, fd, 1 /*ADD*/, client_id, sizeof(client_id),
                         buffer, 9);
        if (r < 0) break;
        clients++;
    }
    printf("  Added %d NECP clients to single fd (errno=%d: %s)\n",
           clients, errno, strerror(errno));
    close(fd);
}

int main(void) {
    printf("=== NECP (Network Extension Control Policy) Deep Probe ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n\n");

    run_phase("Phase 1: necp_open", phase_necp_open);
    run_phase("Phase 2: necp_client_action", phase_necp_client_action);
    run_phase("Phase 3: necp_match_policy", phase_necp_match_policy);
    run_phase("Phase 4: necp_session_open", phase_necp_session);
    run_phase("Phase 5: Channel Syscalls", phase_channel_syscalls);
    run_phase("Phase 6: NECP Exhaustion", phase_necp_exhaust);

    printf("=== NECP probe complete ===\n");
    return 0;
}
