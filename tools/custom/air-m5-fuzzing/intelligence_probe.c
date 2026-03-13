/*
 * intelligence_probe.c - Apple Intelligence IPC Attack Surface Probe
 *
 * Attempts to connect to Apple Intelligence XPC/Mach services from an
 * unprivileged context and enumerate what is reachable. Tests whether
 * entitlement checks are enforced at connection time vs message time.
 *
 * Build: clang -o intelligence_probe intelligence_probe.c -framework Foundation -framework CoreFoundation
 * Usage: ./intelligence_probe [service_name]
 *        ./intelligence_probe          # probes all known services
 *        ./intelligence_probe com.apple.generativeexperiences.summarization
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xpc/xpc.h>
#include <dispatch/dispatch.h>
#include <mach/mach.h>
#include <mach/mach_port.h>
#include <servers/bootstrap.h>

/* ── Known Apple Intelligence Mach endpoints ── */
static const char *intelligence_services[] = {
    /* intelligenceplatformd endpoints */
    "com.apple.intelligenceplatform.Sysdiagnose",
    "com.apple.intelligenceplatform.Internal",
    "com.apple.intelligenceplatform.Feedback",
    "com.apple.intelligenceplatform.EventLog",
    "com.apple.intelligenceplatform.Knosis",
    "com.apple.intelligenceplatform.KGSimulation",
    "com.apple.intelligenceplatform.AssetRegistry",
    "com.apple.intelligenceplatform.Lighthouse",
    "com.apple.intelligenceplatform.InferenceSupport",
    "com.apple.intelligenceplatform.EntityResolution",

    /* generativeexperiencesd endpoints */
    "com.apple.generativeexperiences.availability.internal",
    "com.apple.generativeexperiences.summarization",
    "com.apple.generativeexperiences.corefollowup",
    "com.apple.generativeexperiences.classification",
    "com.apple.generativeexperiences.FailureTracking",
    "com.apple.generativeexperiences.sysdiagnose",
    "com.apple.generativeexperiences.generativeexperiencessession",
    "com.apple.generativeexperiences.availabilityService",
    "com.apple.generativeexperiences.ExternalPartnerCredentialStorage",
    "com.apple.generativeexperiences.retriever",

    /* siriactionsd endpoints */
    "com.apple.siri.VoiceShortcuts.xpc",
    "com.apple.siriactionsd.xpc",

    /* intelligencecontextd endpoints */
    "com.apple.intelligenceflow.context",
    "com.apple.intelligenceflow.uiContext",
    "com.apple.intelligenceflow.contextIntelligence",
    "com.apple.uiintelligencesupport.agent",

    /* intelligentroutingd */
    "com.apple.intelligentroutingd.xpc.media",

    /* siriinferenced */
    "com.apple.siriinferenced",
    "com.apple.siriinferenced.remembers",
    "com.apple.sirisuggestions",
    "com.apple.siriinferenced.signals",

    /* intelligenceflowd - talks to intelligenceplatform.View */
    "com.apple.intelligenceflowd",

    NULL
};

/* ── Result tracking ── */
typedef struct {
    const char *service;
    int mach_reachable;       /* bootstrap_look_up succeeded */
    int xpc_connected;        /* XPC connection established */
    int xpc_got_reply;        /* got any reply (even error) */
    int xpc_entitlement_err;  /* got entitlement error */
    char error_msg[256];
} probe_result_t;

/* ── Mach port bootstrap probe ── */
static int probe_mach_port(const char *service_name) {
    mach_port_t service_port = MACH_PORT_NULL;
    kern_return_t kr;

    kr = bootstrap_look_up(bootstrap_port, service_name, &service_port);
    if (kr == KERN_SUCCESS && service_port != MACH_PORT_NULL) {
        mach_port_deallocate(mach_task_self(), service_port);
        return 1;
    }
    return 0;
}

/* ── XPC connection probe ── */
static void probe_xpc_service(probe_result_t *result) {
    __block int done = 0;
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    xpc_connection_t conn = xpc_connection_create_mach_service(
        result->service, NULL, 0);

    if (!conn) {
        snprintf(result->error_msg, sizeof(result->error_msg),
                 "xpc_connection_create_mach_service returned NULL");
        return;
    }

    __block probe_result_t *res = result;

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        if (event == XPC_ERROR_CONNECTION_INVALID) {
            snprintf(res->error_msg, sizeof(res->error_msg),
                     "connection invalid");
        } else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
            snprintf(res->error_msg, sizeof(res->error_msg),
                     "connection interrupted");
        } else if (xpc_get_type(event) == XPC_TYPE_DICTIONARY) {
            const char *desc = xpc_copy_description(event);
            snprintf(res->error_msg, sizeof(res->error_msg),
                     "event: %.200s", desc ? desc : "(null)");
        }
        if (!done) {
            done = 1;
            dispatch_semaphore_signal(sem);
        }
    });

    xpc_connection_resume(conn);
    result->xpc_connected = 1;

    /* Send a minimal ping message to see if we get a response */
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(msg, "operation", "ping");
    xpc_dictionary_set_uint64(msg, "version", 1);

    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t reply) {
            if (reply == XPC_ERROR_CONNECTION_INVALID) {
                snprintf(res->error_msg, sizeof(res->error_msg),
                         "reply: connection invalid (entitlement check?)");
                res->xpc_entitlement_err = 1;
            } else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                snprintf(res->error_msg, sizeof(res->error_msg),
                         "reply: connection interrupted");
                res->xpc_entitlement_err = 1;
            } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
                const char *desc = xpc_copy_description(reply);
                snprintf(res->error_msg, sizeof(res->error_msg),
                         "reply error: %.200s", desc ? desc : "(null)");
                res->xpc_entitlement_err = 1;
            } else {
                const char *desc = xpc_copy_description(reply);
                snprintf(res->error_msg, sizeof(res->error_msg),
                         "reply: %.200s", desc ? desc : "(null)");
                res->xpc_got_reply = 1;
            }
            if (!done) {
                done = 1;
                dispatch_semaphore_signal(sem);
            }
        });

    /* Wait up to 3 seconds for reply */
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

    xpc_connection_cancel(conn);
}

/* ── Output formatting ── */
static void print_result(probe_result_t *r) {
    printf("  %-58s  mach=%-3s  xpc=%-3s  reply=%-3s  entchk=%-3s\n",
           r->service,
           r->mach_reachable ? "YES" : "no",
           r->xpc_connected ? "YES" : "no",
           r->xpc_got_reply ? "YES" : "no",
           r->xpc_entitlement_err ? "YES" : "no");
    if (r->error_msg[0]) {
        printf("    -> %s\n", r->error_msg);
    }
}

/* ── Main ── */
int main(int argc, char *argv[]) {
    printf("=== Apple Intelligence IPC Attack Surface Probe ===\n");
    printf("pid=%d  uid=%d  euid=%d\n\n", getpid(), getuid(), geteuid());

    if (argc > 1) {
        /* Probe a single service */
        probe_result_t result = {0};
        result.service = argv[1];
        printf("[*] Probing single service: %s\n\n", result.service);

        result.mach_reachable = probe_mach_port(result.service);
        probe_xpc_service(&result);
        print_result(&result);
        return 0;
    }

    /* Probe all known services */
    int total = 0, mach_ok = 0, xpc_ok = 0, reply_ok = 0, ent_blocked = 0;

    printf("[*] Probing %s known Intelligence service endpoints...\n\n",
           "all");
    printf("%-60s  %-8s %-8s %-8s %-8s\n",
           "SERVICE", "MACH", "XPC", "REPLY", "ENTCHK");
    printf("%-60s  %-8s %-8s %-8s %-8s\n",
           "-------", "----", "---", "-----", "------");

    for (int i = 0; intelligence_services[i]; i++) {
        probe_result_t result = {0};
        result.service = intelligence_services[i];

        result.mach_reachable = probe_mach_port(result.service);
        probe_xpc_service(&result);
        print_result(&result);

        total++;
        if (result.mach_reachable) mach_ok++;
        if (result.xpc_connected) xpc_ok++;
        if (result.xpc_got_reply) reply_ok++;
        if (result.xpc_entitlement_err) ent_blocked++;
    }

    printf("\n=== Summary ===\n");
    printf("Total services probed:     %d\n", total);
    printf("Mach port reachable:       %d\n", mach_ok);
    printf("XPC connection created:    %d\n", xpc_ok);
    printf("Got meaningful reply:      %d  <-- ACTIONABLE\n", reply_ok);
    printf("Entitlement-blocked:       %d\n", ent_blocked);
    printf("No response (timeout):     %d\n",
           total - reply_ok - ent_blocked);

    if (reply_ok > 0) {
        printf("\n[!] WARNING: %d service(s) responded to unprivileged probe!\n",
               reply_ok);
        printf("    These may accept unauthenticated messages.\n");
    }

    return 0;
}
