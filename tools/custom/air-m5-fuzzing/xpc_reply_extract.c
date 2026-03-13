/*
 * xpc_reply_extract.c — Extract and display reply data from XPC services
 *
 * Targets the 86 services that returned non-error XPC dictionary replies
 * to an empty message. Captures and displays full reply contents.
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

static void probe_service(const char *name) {
    printf("\n=== %s ===\n", name);
    fflush(stdout);

    pid_t pid = fork();
    if (pid == 0) {
        xpc_connection_t conn = xpc_connection_create_mach_service(name, NULL, 0);
        if (!conn) _exit(1);
        xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
        xpc_connection_resume(conn);

        /* Test 1: Empty dict */
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        __block int done = 0;
        dispatch_semaphore_t sem = dispatch_semaphore_create(0);

        xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0,0),
            ^(xpc_object_t reply) {
                if (reply == XPC_ERROR_CONNECTION_INVALID) {
                    printf("  empty: INVALID\n");
                } else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                    printf("  empty: CRASHED\n");
                } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
                    printf("  empty: ERROR\n");
                } else {
                    const char *desc = xpc_copy_description(reply);
                    printf("  empty → %s\n", desc ? desc : "(null)");
                    if (desc) free((void*)desc);
                }
                dispatch_semaphore_signal(sem);
            });
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5*NSEC_PER_SEC));
        xpc_release(msg);

        /* Test 2: Keyed messages to extract more data */
        const char *keys[] = {"op","op","op","command","type","action","request",NULL};
        const char *vals[] = {"status","list","info","status","query","get","version",NULL};

        for (int i = 0; keys[i]; i++) {
            const char *k = keys[i];
            const char *v = vals[i];

            xpc_connection_t c2 = xpc_connection_create_mach_service(name, NULL, 0);
            if (!c2) continue;
            xpc_connection_set_event_handler(c2, ^(xpc_object_t e) {});
            xpc_connection_resume(c2);

            xpc_object_t m2 = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(m2, k, v);

            dispatch_semaphore_t s2 = dispatch_semaphore_create(0);
            xpc_connection_send_message_with_reply(c2, m2, dispatch_get_global_queue(0,0),
                ^(xpc_object_t reply) {
                    if (xpc_get_type(reply) != XPC_TYPE_ERROR) {
                        const char *d = xpc_copy_description(reply);
                        if (d) {
                            printf("  %s=%s → %s\n", k, v, d);
                            free((void*)d);
                        }
                    }
                    dispatch_semaphore_signal(s2);
                });
            dispatch_semaphore_wait(s2, dispatch_time(DISPATCH_TIME_NOW, 3*NSEC_PER_SEC));
            xpc_release(m2);
            xpc_connection_cancel(c2);
        }

        xpc_connection_cancel(conn);
        fflush(stdout);
        _exit(0);
    }

    int status;
    for (int w = 0; w < 100; w++) {
        if (waitpid(pid, &status, WNOHANG) > 0) {
            if (WIFSIGNALED(status))
                printf("  [CHILD CRASHED: sig=%d]\n", WTERMSIG(status));
            return;
        }
        usleep(100000);
    }
    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
    printf("  [TIMEOUT]\n");
}

int main(void) {
    printf("=== XPC Reply Data Extraction ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n");
    printf("Targeting security-sensitive services that returned data\n");

    /* Priority 1: Security-critical services */
    const char *p1[] = {
        "com.apple.authd",
        "com.apple.securityd.systemkeychain",
        "com.apple.securityd.xpc",
        "com.apple.security.syspolicy",
        "com.apple.security.translocation",
        "com.apple.fairplaydeviceidentityd",
        "com.apple.containermanagerd",
        "com.apple.containermanagerd.system",
        "com.apple.logd.admin",
        "com.apple.tailspind",
        "com.apple.ecosystem.processreporter",
        "com.apple.nehelper",
        "com.apple.pcapd-local",
        NULL
    };

    /* Priority 2: Data-rich services */
    const char *p2[] = {
        "com.apple.bluetooth.xpc",
        "com.apple.bluetooth.BTPacketLogger",
        "com.apple.mDNSResponder.control",
        "com.apple.mDNSResponder.log_utility",
        "com.apple.cfprefsd.daemon",
        "com.apple.modelmanager",
        "com.apple.mobileassetd.v2",
        "com.apple.siriactionsd.xpc",
        "com.apple.analyticsd",
        "com.apple.diagnosticpipeline.tasking.service",
        "com.apple.diagnosticservicesd",
        "com.apple.ecosystem.rosetta",
        NULL
    };

    /* Priority 3: Apple Intelligence / AI services */
    const char *p3[] = {
        "com.apple.ProactiveSummarization.server",
        "com.apple.omniSearch.search",
        "com.apple.omniSearch.personalSearch",
        "com.apple.omniSearch.answerSynthesis",
        "com.apple.omniSearch.echo",
        "com.apple.spotlight.SearchAgent",
        "com.apple.spotlight.ImportAgent",
        "com.apple.spotlight.IndexAgent",
        NULL
    };

    printf("\n--- PRIORITY 1: Security-Critical ---\n");
    for (int i = 0; p1[i]; i++) probe_service(p1[i]);

    printf("\n--- PRIORITY 2: Data-Rich ---\n");
    for (int i = 0; p2[i]; i++) probe_service(p2[i]);

    printf("\n--- PRIORITY 3: AI / Intelligence ---\n");
    for (int i = 0; p3[i]; i++) probe_service(p3[i]);

    printf("\n=== Extraction complete ===\n");
    return 0;
}
