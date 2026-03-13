/*
 * xpc_hang_probe.c — Targeted XPC hang/DoS probe
 *
 * Tests services that timed out in the mass sweep to determine if they:
 * 1. Are just slow (eventually respond)
 * 2. Hang permanently (DoS vector)
 * 3. Hang the calling process (worse — caller-side DoS)
 *
 * Uses fork isolation with longer timeouts (15s) and repeated probes.
 *
 * Authorized security research tool.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <dispatch/dispatch.h>
#include <xpc/xpc.h>

#define TIMEOUT_SEC 15
#define PROBE_COUNT 3

typedef enum {
    R_INVALID, R_CRASHED, R_REPLIED, R_REPLIED_DATA, R_TIMEOUT, R_ERROR, R_HUNG_CHILD
} result_t;

static const char *result_name(result_t r) {
    switch (r) {
        case R_INVALID: return "INVALID";
        case R_CRASHED: return "CRASHED";
        case R_REPLIED: return "REPLIED";
        case R_REPLIED_DATA: return "REPLIED+DATA";
        case R_TIMEOUT: return "TIMEOUT";
        case R_ERROR: return "ERROR";
        case R_HUNG_CHILD: return "HUNG_CHILD";
        default: return "UNKNOWN";
    }
}

static void child_probe(const char *name) {
    xpc_connection_t conn = xpc_connection_create_mach_service(name, NULL, 0);
    if (!conn) _exit(10);

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
    xpc_connection_resume(conn);

    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);

    __block int result = 13; /* timeout */
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t reply) {
            if (reply == XPC_ERROR_CONNECTION_INVALID) result = 10;
            else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) result = 11;
            else if (xpc_get_type(reply) == XPC_TYPE_ERROR) result = 14;
            else {
                if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
                    __block int nkeys = 0;
                    xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t val) {
                        nkeys++;
                        return true;
                    });
                    result = (nkeys > 0) ? 15 : 12;
                } else {
                    result = 12;
                }
                /* Print reply description to stdout */
                const char *desc = xpc_copy_description(reply);
                if (desc) {
                    write(STDOUT_FILENO, desc, strlen(desc) > 500 ? 500 : strlen(desc));
                    free((void *)desc);
                }
            }
            dispatch_semaphore_signal(sem);
        });

    long r = dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)TIMEOUT_SEC * NSEC_PER_SEC));
    if (r != 0) result = 13;

    xpc_release(msg);
    xpc_connection_cancel(conn);
    _exit(result);
}

static result_t probe_service(const char *name, long *elapsed_ms, char *reply_buf, size_t buf_sz) {
    struct timeval start, end;
    gettimeofday(&start, NULL);

    int pipefd[2];
    pipe(pipefd);

    pid_t pid = fork();
    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);
        child_probe(name);
        _exit(14);
    }

    close(pipefd[1]);
    reply_buf[0] = 0;
    ssize_t nr = read(pipefd[0], reply_buf, buf_sz - 1);
    if (nr > 0) reply_buf[nr] = 0;
    close(pipefd[0]);

    /* Wait with generous timeout */
    int status;
    int waited = 0;
    for (int w = 0; w < (TIMEOUT_SEC + 5) * 10; w++) {
        if (waitpid(pid, &status, WNOHANG) > 0) { waited = 1; break; }
        usleep(100000);
    }

    gettimeofday(&end, NULL);
    *elapsed_ms = (end.tv_sec - start.tv_sec) * 1000 + (end.tv_usec - start.tv_usec) / 1000;

    if (!waited) {
        kill(pid, SIGKILL);
        waitpid(pid, &status, 0);
        return R_HUNG_CHILD;
    }

    if (WIFSIGNALED(status)) return R_CRASHED;

    int code = WEXITSTATUS(status);
    switch (code) {
        case 10: return R_INVALID;
        case 11: return R_CRASHED;
        case 12: return R_REPLIED;
        case 13: return R_TIMEOUT;
        case 14: return R_ERROR;
        case 15: return R_REPLIED_DATA;
        default: return R_ERROR;
    }
}

int main(int argc, char **argv) {
    /* High-impact timeout services from mass sweep */
    const char *targets[] = {
        "com.apple.thermald",           /* Thermal management — DoS = thermal protection loss */
        "com.apple.audio.coreaudiod",   /* Core audio — DoS = system audio loss */
        "com.apple.appleh13camerad",    /* Camera daemon — DoS = camera loss */
        "com.apple.timesync.manager",   /* Time sync — DoS = time services */
        "com.apple.timesync.ptp.manager",
        "com.apple.server.bluetooth",   /* BT server — DoS = bluetooth loss */
        "com.apple.cameracaptured",     /* Camera capture */
        "com.apple.fairplayd",          /* FairPlay DRM */
        "com.apple.nfcd",               /* NFC daemon */
        "com.apple.alwaysonexclaves",   /* Exclave services */
        "com.apple.taskgated",          /* Code signing validation */
        "com.apple.unfreed",            /* Unknown daemon */
        "com.apple.WirelessRadioManager", /* Radio management */
        "com.apple.musicd",             /* Music daemon */
        "com.apple.lskdd",              /* ??? */
    };
    int ntargets = sizeof(targets) / sizeof(targets[0]);

    printf("=== XPC Hang/DoS Probe ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n");
    printf("Timeout: %ds, Probes per service: %d\n\n", TIMEOUT_SEC, PROBE_COUNT);

    for (int t = 0; t < ntargets; t++) {
        printf("--- %s ---\n", targets[t]);
        for (int p = 0; p < PROBE_COUNT; p++) {
            long ms;
            char reply[512];
            result_t r = probe_service(targets[t], &ms, reply, sizeof(reply));

            printf("  [%d] %s (%ldms)", p + 1, result_name(r), ms);
            if (r == R_REPLIED_DATA || r == R_REPLIED)
                printf(" → %.200s", reply);
            if (r == R_HUNG_CHILD)
                printf(" *** CHILD PROCESS UNKILLABLE — KERNEL DoS ***");
            printf("\n");

            /* If child hung, that's the most interesting result — don't repeat */
            if (r == R_HUNG_CHILD) break;
        }
        printf("\n");
    }

    return 0;
}
