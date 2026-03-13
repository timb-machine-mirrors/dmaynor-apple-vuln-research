/*
 * xpc_sweep.c — Fork-isolated XPC Mach service sweep
 *
 * For each registered Mach service: fork a child that sends an empty XPC dict,
 * waits 3s for a reply, then exits with a code indicating the result.
 * Parent collects results safely — no single service can crash the sweep.
 *
 * Authorized security research tool.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <dispatch/dispatch.h>
#include <xpc/xpc.h>

/* Exit codes from child */
#define EX_INVALID   10
#define EX_CRASHED   11
#define EX_REPLIED   12
#define EX_TIMEOUT   13
#define EX_ERROR     14
#define EX_REPLIED_DATA 15  /* replied with non-trivial data */

static void child_probe(const char *name) {
    /* Child process — probe a single service */
    xpc_connection_t conn = xpc_connection_create_mach_service(name, NULL, 0);
    if (!conn) _exit(EX_INVALID);

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
    xpc_connection_resume(conn);

    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);

    __block int result = EX_TIMEOUT;
    __block char *reply_buf = calloc(512, 1);

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t reply) {
            if (reply == XPC_ERROR_CONNECTION_INVALID) {
                result = EX_INVALID;
            } else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                result = EX_CRASHED;
            } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
                result = EX_ERROR;
            } else {
                const char *desc = xpc_copy_description(reply);
                if (desc) {
                    snprintf(reply_buf, sizeof(reply_buf), "%s", desc);
                    free((void*)desc);
                }
                /* Check if it's a non-trivial reply (has keys) */
                if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
                    __block int nkeys = 0;
                    xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t val) {
                        nkeys++;
                        return true;
                    });
                    result = (nkeys > 0) ? EX_REPLIED_DATA : EX_REPLIED;
                } else {
                    result = EX_REPLIED;
                }
            }
            dispatch_semaphore_signal(sem);
        });

    long r = dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
    if (r != 0) result = EX_TIMEOUT;

    /* If we got reply data, write it to stdout so parent can read it */
    if ((result == EX_REPLIED || result == EX_REPLIED_DATA) && reply_buf[0]) {
        write(STDOUT_FILENO, reply_buf, strlen(reply_buf));
    }

    xpc_release(msg);
    xpc_connection_cancel(conn);
    _exit(result);
}

int main(int argc, char **argv) {
    printf("=== XPC Mass Sweep (fork-isolated) ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n\n");

    /* Collect service names from launchd */
    char **services = NULL;
    int nsvc = 0;
    char line[512];

    /* System domain */
    FILE *fp = popen("launchctl print system/ 2>/dev/null | grep -oE 'com\\.[a-zA-Z0-9._-]+' | sort -u", "r");
    if (fp) {
        while (fgets(line, sizeof(line), fp)) {
            line[strcspn(line, "\n")] = 0;
            if (strlen(line) < 8) continue;
            services = realloc(services, (nsvc + 1) * sizeof(char*));
            services[nsvc++] = strdup(line);
        }
        pclose(fp);
    }

    /* GUI domain */
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "launchctl print gui/%d 2>/dev/null | grep -oE 'com\\.[a-zA-Z0-9._-]+' | sort -u", getuid());
    fp = popen(cmd, "r");
    if (fp) {
        while (fgets(line, sizeof(line), fp)) {
            line[strcspn(line, "\n")] = 0;
            if (strlen(line) < 8) continue;
            int dup = 0;
            for (int i = 0; i < nsvc; i++)
                if (strcmp(services[i], line) == 0) { dup = 1; break; }
            if (!dup) {
                services = realloc(services, (nsvc + 1) * sizeof(char*));
                services[nsvc++] = strdup(line);
            }
        }
        pclose(fp);
    }

    printf("Found %d unique Mach services\n\n", nsvc);

    /* Categorize results */
    typedef struct { const char *name; char reply[512]; } entry_t;
    entry_t *crashed_list = NULL; int ncrashed = 0;
    entry_t *replied_list = NULL; int nreplied = 0;
    entry_t *replied_data_list = NULL; int nreplied_data = 0;
    entry_t *timeout_list = NULL; int ntimeout = 0;
    int ninvalid = 0, nerror = 0, nsignal = 0;

    for (int i = 0; i < nsvc; i++) {
        if (i % 100 == 0)
            fprintf(stderr, "  Progress: %d/%d (crashed=%d replied=%d timeout=%d)\n",
                    i, nsvc, ncrashed, nreplied + nreplied_data, ntimeout);

        int pipefd[2];
        pipe(pipefd);

        pid_t pid = fork();
        if (pid == 0) {
            /* Child: redirect stdout to pipe */
            close(pipefd[0]);
            dup2(pipefd[1], STDOUT_FILENO);
            close(pipefd[1]);
            child_probe(services[i]);
            _exit(EX_ERROR); /* Should not reach */
        }

        close(pipefd[1]);

        /* Read any reply data from child */
        char reply_data[512] = {0};
        ssize_t nread = read(pipefd[0], reply_data, sizeof(reply_data) - 1);
        if (nread > 0) reply_data[nread] = 0;
        close(pipefd[0]);

        /* Wait for child with timeout */
        int status;
        int waited = 0;
        for (int w = 0; w < 40; w++) { /* 4 seconds max */
            pid_t r = waitpid(pid, &status, WNOHANG);
            if (r > 0) { waited = 1; break; }
            usleep(100000);
        }

        if (!waited) {
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            timeout_list = realloc(timeout_list, (ntimeout + 1) * sizeof(entry_t));
            timeout_list[ntimeout].name = services[i];
            timeout_list[ntimeout].reply[0] = 0;
            ntimeout++;
            continue;
        }

        if (WIFSIGNALED(status)) {
            /* Child was killed by signal — interesting */
            printf("  SIGNAL: %s (sig=%d)\n", services[i], WTERMSIG(status));
            nsignal++;
            continue;
        }

        int code = WEXITSTATUS(status);
        switch (code) {
            case EX_CRASHED:
                crashed_list = realloc(crashed_list, (ncrashed + 1) * sizeof(entry_t));
                crashed_list[ncrashed].name = services[i];
                crashed_list[ncrashed].reply[0] = 0;
                ncrashed++;
                break;
            case EX_REPLIED:
                replied_list = realloc(replied_list, (nreplied + 1) * sizeof(entry_t));
                replied_list[nreplied].name = services[i];
                snprintf(replied_list[nreplied].reply, 512, "%s", reply_data);
                nreplied++;
                break;
            case EX_REPLIED_DATA:
                replied_data_list = realloc(replied_data_list, (nreplied_data + 1) * sizeof(entry_t));
                replied_data_list[nreplied_data].name = services[i];
                snprintf(replied_data_list[nreplied_data].reply, 512, "%s", reply_data);
                nreplied_data++;
                break;
            case EX_TIMEOUT:
                timeout_list = realloc(timeout_list, (ntimeout + 1) * sizeof(entry_t));
                timeout_list[ntimeout].name = services[i];
                timeout_list[ntimeout].reply[0] = 0;
                ntimeout++;
                break;
            case EX_INVALID:
                ninvalid++;
                break;
            case EX_ERROR:
                nerror++;
                break;
            default:
                printf("  UNKNOWN EXIT %d: %s\n", code, services[i]);
                break;
        }
    }

    /* Print results */
    printf("\n========================================\n");
    printf("=== CRASHED SERVICES (%d) ===\n", ncrashed);
    printf("========================================\n");
    for (int i = 0; i < ncrashed; i++)
        printf("  %s\n", crashed_list[i].name);

    printf("\n========================================\n");
    printf("=== REPLIED WITH DATA (%d) ===\n", nreplied_data);
    printf("========================================\n");
    for (int i = 0; i < nreplied_data; i++)
        printf("  %s → %.200s\n", replied_data_list[i].name, replied_data_list[i].reply);

    printf("\n========================================\n");
    printf("=== REPLIED (empty) (%d) ===\n", nreplied);
    printf("========================================\n");
    for (int i = 0; i < nreplied; i++)
        printf("  %s → %.200s\n", replied_list[i].name, replied_list[i].reply);

    printf("\n========================================\n");
    printf("=== TIMEOUT (%d) ===\n", ntimeout);
    printf("========================================\n");
    for (int i = 0; i < ntimeout; i++)
        printf("  %s\n", timeout_list[i].name);

    printf("\n========================================\n");
    printf("=== SUMMARY ===\n");
    printf("========================================\n");
    printf("Total: %d services\n", nsvc);
    printf("CRASHED:      %d  *** SECURITY RELEVANT ***\n", ncrashed);
    printf("REPLIED+DATA: %d  *** INFO DISCLOSURE ***\n", nreplied_data);
    printf("REPLIED:      %d\n", nreplied);
    printf("TIMEOUT:      %d  (possible hang vectors)\n", ntimeout);
    printf("INVALID:      %d  (not reachable)\n", ninvalid);
    printf("ERROR:        %d\n", nerror);
    printf("SIGNAL:       %d  (child killed by signal)\n", nsignal);

    free(crashed_list);
    free(replied_list);
    free(replied_data_list);
    free(timeout_list);
    for (int i = 0; i < nsvc; i++) free(services[i]);
    free(services);
    return 0;
}
