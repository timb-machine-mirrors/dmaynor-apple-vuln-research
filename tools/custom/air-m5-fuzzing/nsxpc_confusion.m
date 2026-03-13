/*
 * nsxpc_confusion.m — NSXPC Protocol Confusion Probe
 *
 * Many macOS services expect NSXPCConnection (Obj-C protocol-based IPC).
 * Sending raw XPC dicts to these triggers different code paths than normal
 * NSXPC messages. This can cause:
 * - Crashes from unexpected message format
 * - Info leaks from error messages containing internal state
 * - Logic bypasses if protocol validation is in the NSXPC layer
 *
 * Authorized security research tool.
 */
#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

/* NSXPC internal message keys (reverse-engineered) */
#define NSXPC_MSG_KEY_SELECTOR  "s"       /* selector string */
#define NSXPC_MSG_KEY_SEQUENCE  "sequence" /* sequence number */
#define NSXPC_MSG_KEY_PROXY     "p"       /* proxy number */
#define NSXPC_MSG_KEY_FLAGS     "f"       /* flags */
#define NSXPC_MSG_KEY_ARGS      "a"       /* serialized arguments */
#define NSXPC_MSG_KEY_INTERFACE "i"       /* interface name */

/* Exit codes */
#define EX_INVALID   10
#define EX_CRASHED   11
#define EX_REPLIED   12
#define EX_TIMEOUT   13
#define EX_ERROR     14
#define EX_REPLIED_DATA 15

typedef struct {
    const char *name;
    const char *desc;
    xpc_object_t (^make_msg)(void);
} probe_t;

static probe_t probes[] = {
    {
        "empty_dict", "Empty XPC dictionary",
        ^{ return xpc_dictionary_create(NULL, NULL, 0); }
    },
    {
        "nsxpc_skeleton", "NSXPC skeleton (selector + sequence)",
        ^{
            xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(m, NSXPC_MSG_KEY_SELECTOR, "ping");
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_SEQUENCE, 1);
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_PROXY, 0);
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_FLAGS, 0);
            return m;
        }
    },
    {
        "nsxpc_invalid_sel", "NSXPC with invalid selector",
        ^{
            xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(m, NSXPC_MSG_KEY_SELECTOR, "AAAA");
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_SEQUENCE, 1);
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_PROXY, 999);
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_FLAGS, 0);
            return m;
        }
    },
    {
        "nsxpc_null_args", "NSXPC with NULL args data",
        ^{
            xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(m, NSXPC_MSG_KEY_SELECTOR, "init");
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_SEQUENCE, 1);
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_PROXY, 0);
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_FLAGS, 0);
            uint8_t empty[1] = {0};
            xpc_dictionary_set_data(m, NSXPC_MSG_KEY_ARGS, empty, 0);
            return m;
        }
    },
    {
        "nsxpc_bogus_archive", "NSXPC with bogus NSKeyedArchiver data",
        ^{
            xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(m, NSXPC_MSG_KEY_SELECTOR, "remoteObjectProxy");
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_SEQUENCE, 1);
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_PROXY, 0);
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_FLAGS, 0x1);
            /* NSKeyedArchiver bplist header + garbage */
            uint8_t fake_archive[] = "bplist00AAAAAAAA";
            xpc_dictionary_set_data(m, NSXPC_MSG_KEY_ARGS, fake_archive, sizeof(fake_archive));
            return m;
        }
    },
    {
        "nsxpc_huge_proxy", "NSXPC with huge proxy number (OOB?)",
        ^{
            xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(m, NSXPC_MSG_KEY_SELECTOR, "ping");
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_SEQUENCE, 1);
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_PROXY, 0xFFFFFFFFFFFFFFFF);
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_FLAGS, 0);
            return m;
        }
    },
    {
        "nsxpc_interface", "NSXPC with interface name (type confusion)",
        ^{
            xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(m, NSXPC_MSG_KEY_SELECTOR, "version");
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_SEQUENCE, 1);
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_PROXY, 0);
            xpc_dictionary_set_uint64(m, NSXPC_MSG_KEY_FLAGS, 0);
            xpc_dictionary_set_string(m, NSXPC_MSG_KEY_INTERFACE, "NSObject");
            return m;
        }
    },
};

static int nprobes = sizeof(probes) / sizeof(probes[0]);

static void child_probe(const char *service, int probe_idx) {
    xpc_connection_t conn = xpc_connection_create_mach_service(service, NULL, 0);
    if (!conn) _exit(EX_INVALID);

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
    xpc_connection_resume(conn);

    xpc_object_t msg = probes[probe_idx].make_msg();

    __block int result = EX_TIMEOUT;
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
                    write(STDOUT_FILENO, desc, strlen(desc));
                    free((void*)desc);
                }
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

    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

    xpc_release(msg);
    xpc_connection_cancel(conn);
    _exit(result);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <service1> [service2] ...\n", argv[0]);
        fprintf(stderr, "  Or: %s --file <service_list.txt>\n", argv[0]);
        fprintf(stderr, "\nTests NSXPC protocol confusion with %d probe types:\n", nprobes);
        for (int i = 0; i < nprobes; i++)
            fprintf(stderr, "  [%d] %s — %s\n", i, probes[i].name, probes[i].desc);
        return 1;
    }

    /* Collect service names */
    char **services = NULL;
    int nsvc = 0;

    if (strcmp(argv[1], "--file") == 0 && argc > 2) {
        FILE *fp = fopen(argv[2], "r");
        if (!fp) { perror("fopen"); return 1; }
        char line[512];
        while (fgets(line, sizeof(line), fp)) {
            line[strcspn(line, "\n")] = 0;
            if (strlen(line) < 5 || line[0] == '#') continue;
            services = realloc(services, (nsvc + 1) * sizeof(char*));
            services[nsvc++] = strdup(line);
        }
        fclose(fp);
    } else {
        for (int i = 1; i < argc; i++) {
            services = realloc(services, (nsvc + 1) * sizeof(char*));
            services[nsvc++] = strdup(argv[i]);
        }
    }

    printf("=== NSXPC Protocol Confusion Probe ===\n");
    printf("Services: %d, Probes: %d, Total tests: %d\n\n", nsvc, nprobes, nsvc * nprobes);

    for (int s = 0; s < nsvc; s++) {
        printf("--- %s ---\n", services[s]);

        for (int p = 0; p < nprobes; p++) {
            int pipefd[2];
            pipe(pipefd);

            pid_t pid = fork();
            if (pid == 0) {
                close(pipefd[0]);
                dup2(pipefd[1], STDOUT_FILENO);
                close(pipefd[1]);
                child_probe(services[s], p);
                _exit(EX_ERROR);
            }

            close(pipefd[1]);
            char reply[512] = {0};
            ssize_t nr = read(pipefd[0], reply, sizeof(reply) - 1);
            if (nr > 0) reply[nr] = 0;
            close(pipefd[0]);

            int status;
            int waited = 0;
            for (int w = 0; w < 40; w++) {
                if (waitpid(pid, &status, WNOHANG) > 0) { waited = 1; break; }
                usleep(100000);
            }
            if (!waited) {
                kill(pid, SIGKILL);
                waitpid(pid, &status, 0);
                printf("  [%s] TIMEOUT (hung)\n", probes[p].name);
                continue;
            }

            if (WIFSIGNALED(status)) {
                printf("  [%s] SIGNAL %d *** CRASH ***\n", probes[p].name, WTERMSIG(status));
                continue;
            }

            int code = WEXITSTATUS(status);
            const char *label;
            switch (code) {
                case EX_CRASHED:   label = "CRASHED ***"; break;
                case EX_REPLIED:   label = "replied (empty)"; break;
                case EX_REPLIED_DATA: label = "REPLIED+DATA"; break;
                case EX_TIMEOUT:   label = "timeout"; break;
                case EX_INVALID:   label = "invalid"; break;
                case EX_ERROR:     label = "error"; break;
                default:           label = "unknown"; break;
            }
            if (code == EX_REPLIED_DATA || code == EX_CRASHED) {
                printf("  [%s] %s → %.200s\n", probes[p].name, label, reply);
            } else {
                printf("  [%s] %s\n", probes[p].name, label);
            }
        }
        printf("\n");
    }

    for (int i = 0; i < nsvc; i++) free(services[i]);
    free(services);
    return 0;
}
