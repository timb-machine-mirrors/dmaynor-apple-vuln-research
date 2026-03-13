/*
 * exclave_daemon_xpc_probe.m — Probe all conclave-host daemon XPC endpoints
 * Uses fork() isolation with timeouts to prevent hangs.
 *
 * Target: MacBook Air M5 (T8142), macOS 26.3.1
 * Build: clang -framework Foundation -o exclave_daemon_xpc_probe exclave_daemon_xpc_probe.m
 */

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#define TIMEOUT_SEC 8

typedef struct {
    const char *daemon;
    const char *conclave;
    const char *service;
    const char *description;
} ExclaveDaemon;

static ExclaveDaemon daemons[] = {
    {"alwaysonexclavesd", "com.apple.conclave.AlwaysOnExclaves",
     "com.apple.alwaysonexclaves", "Always-on exclave coordinator"},
    {"micactivityd", "com.apple.micactivityd.conclave",
     "com.apple.audio.isolated.micacticty.client.service", "Mic activity indicator"},
    {"audiomxd-registrar", "com.apple.audiomxd.conclave",
     "com.apple.audio.orchestrator.registrar.service", "Audio orchestrator"},
    {"audiomxd-voicetrigger", "com.apple.audiomxd.conclave",
     "com.apple.audio.voicetrigger.xpc", "Voice trigger"},
    {"historicalaudiod", "com.apple.historicalaudiod.conclave",
     "com.apple.audio.isolated.historicalaudio.client.service", "Historical audio"},
    {"cameracaptured", "com.apple.cameracaptured.conclave",
     "com.apple.cameracaptured", "Camera capture indicator"},
    {"corespeechd", "com.apple.corespeechd.conclave",
     "com.apple.corespeech_launchagent.xpc", "Voice trigger / Siri"},
    {"aonsensed", "com.apple.aonsensed.conclave",
     "com.apple.aonsensed.ipc", "Always-on sensing"},
    {"mobileassetd", "com.apple.mobileassetd.conclave",
     "com.apple.aps.mobileassetd", "Asset management"},
    {"WindowServer", "com.apple.backboardd.conclave",
     "com.apple.backboard.hid-services.xpc", "Display/UI compositing"},
    {NULL, NULL, NULL, NULL}
};

static volatile sig_atomic_t timed_out = 0;
static void alarm_handler(int sig) { timed_out = 1; _exit(99); }

static void dump_xpc_dict(xpc_object_t dict, const char *prefix) {
    xpc_dictionary_apply(dict, ^bool(const char *key, xpc_object_t value) {
        xpc_type_t vtype = xpc_get_type(value);
        if (vtype == XPC_TYPE_INT64) {
            printf("%s\"%s\" => %lld\n", prefix, key, xpc_int64_get_value(value));
        } else if (vtype == XPC_TYPE_UINT64) {
            printf("%s\"%s\" => %llu (uint)\n", prefix, key, xpc_dictionary_get_uint64(dict, key));
        } else if (vtype == XPC_TYPE_STRING) {
            printf("%s\"%s\" => \"%s\"\n", prefix, key, xpc_string_get_string_ptr(value));
        } else if (vtype == XPC_TYPE_BOOL) {
            printf("%s\"%s\" => %s\n", prefix, key, xpc_bool_get_value(value) ? "true" : "false");
        } else if (vtype == XPC_TYPE_DATA) {
            printf("%s\"%s\" => <data, %zu bytes>\n", prefix, key, xpc_data_get_length(value));
        } else if (vtype == XPC_TYPE_DICTIONARY) {
            printf("%s\"%s\" => <dict, %zu keys>\n", prefix, key, xpc_dictionary_get_count(value));
        } else if (vtype == XPC_TYPE_ARRAY) {
            printf("%s\"%s\" => <array, %zu items>\n", prefix, key, xpc_array_get_count(value));
        } else {
            char *desc = xpc_copy_description(value);
            printf("%s\"%s\" => %s\n", prefix, key, desc ? desc : "?");
            if (desc) free(desc);
        }
        return true;
    });
}

/* Run in forked child — probe one service */
static void probe_service_child(const char *service_name) {
    setbuf(stdout, NULL); /* unbuffered in child */
    signal(SIGALRM, alarm_handler);
    alarm(TIMEOUT_SEC);

    /* Step 1: Mach port lookup */
    mach_port_t port = MACH_PORT_NULL;
    kern_return_t kr = bootstrap_look_up(bootstrap_port, (char *)service_name, &port);
    if (kr == KERN_SUCCESS && port != MACH_PORT_NULL) {
        printf("  mach_port: ACCESSIBLE (0x%x)\n", port);
        mach_port_deallocate(mach_task_self(), port);
    } else {
        printf("  mach_port: DENIED (kr=%d)\n", kr);
        fflush(stdout); _exit(0);
    }

    /* Step 2: XPC connection + empty dict */
    xpc_connection_t conn = xpc_connection_create_mach_service(service_name, NULL, 0);
    if (!conn) { printf("  xpc_create: FAILED\n"); fflush(stdout); _exit(0); }

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        /* ignore async errors */
    });
    xpc_connection_resume(conn);

    /* Test: empty dict */
    xpc_object_t msg1 = xpc_dictionary_create(NULL, NULL, 0);
    xpc_object_t reply1 = xpc_connection_send_message_with_reply_sync(conn, msg1);
    if (reply1) {
        xpc_type_t type = xpc_get_type(reply1);
        if (type == XPC_TYPE_DICTIONARY) {
            size_t cnt = xpc_dictionary_get_count(reply1);
            printf("  xpc_empty: REPLY (%zu keys)\n", cnt);
            if (cnt > 0) dump_xpc_dict(reply1, "    ");
        } else if (type == XPC_TYPE_ERROR) {
            if (reply1 == XPC_ERROR_CONNECTION_INTERRUPTED)
                printf("  xpc_empty: CRASH (service crashed on empty msg)\n");
            else if (reply1 == XPC_ERROR_CONNECTION_INVALID)
                printf("  xpc_empty: INVALID (connection rejected)\n");
            else
                printf("  xpc_empty: ERROR\n");
        }
    } else {
        printf("  xpc_empty: NULL\n");
    }

    /* Re-create connection if it crashed */
    if (reply1 && xpc_get_type(reply1) == XPC_TYPE_ERROR &&
        reply1 == XPC_ERROR_CONNECTION_INTERRUPTED) {
        xpc_connection_cancel(conn);
        conn = xpc_connection_create_mach_service(service_name, NULL, 0);
        xpc_connection_set_event_handler(conn, ^(xpc_object_t e) {});
        xpc_connection_resume(conn);
    }

    /* Test: keyed message */
    xpc_object_t msg2 = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(msg2, "operation", "status");
    xpc_dictionary_set_uint64(msg2, "version", 1);
    xpc_object_t reply2 = xpc_connection_send_message_with_reply_sync(conn, msg2);
    if (reply2) {
        xpc_type_t type = xpc_get_type(reply2);
        if (type == XPC_TYPE_DICTIONARY) {
            size_t cnt = xpc_dictionary_get_count(reply2);
            printf("  xpc_keyed: REPLY (%zu keys)\n", cnt);
            if (cnt > 0) dump_xpc_dict(reply2, "    ");
        } else if (type == XPC_TYPE_ERROR) {
            if (reply2 == XPC_ERROR_CONNECTION_INTERRUPTED)
                printf("  xpc_keyed: CRASH\n");
            else
                printf("  xpc_keyed: ERROR\n");
        }
    }

    /* Test: conclave query */
    if (reply2 && xpc_get_type(reply2) == XPC_TYPE_ERROR &&
        reply2 == XPC_ERROR_CONNECTION_INTERRUPTED) {
        xpc_connection_cancel(conn);
        conn = xpc_connection_create_mach_service(service_name, NULL, 0);
        xpc_connection_set_event_handler(conn, ^(xpc_object_t e) {});
        xpc_connection_resume(conn);
    }

    xpc_object_t msg3 = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(msg3, "conclave", "status");
    xpc_dictionary_set_uint64(msg3, "opcode", 0);
    xpc_dictionary_set_bool(msg3, "query", true);
    xpc_object_t reply3 = xpc_connection_send_message_with_reply_sync(conn, msg3);
    if (reply3) {
        xpc_type_t type = xpc_get_type(reply3);
        if (type == XPC_TYPE_DICTIONARY) {
            size_t cnt = xpc_dictionary_get_count(reply3);
            if (cnt > 0) {
                printf("  xpc_conclave: REPLY (%zu keys)\n", cnt);
                dump_xpc_dict(reply3, "    ");
            }
        } else if (type == XPC_TYPE_ERROR && reply3 == XPC_ERROR_CONNECTION_INTERRUPTED) {
            printf("  xpc_conclave: CRASH\n");
        }
    }

    xpc_connection_cancel(conn);
    fflush(stdout);
    _exit(0);
}

int main(int argc, char **argv) {
    printf("=== Exclave Conclave-Host Daemon XPC Probe ===\n");
    printf("Target: MacBook Air M5 (T8142), macOS 26.3.1\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    printf("--- Exclave System Status ---\n");
    system("sysctl kern.exclaves_boot_stage kern.exclaves_status kern.exclaves_relaxed_requirements 2>/dev/null");
    printf("\n");

    for (int i = 0; daemons[i].daemon; i++) {
        printf("[%d] %s — %s\n", i+1, daemons[i].daemon, daemons[i].description);
        printf("  conclave: %s\n", daemons[i].conclave);
        printf("  service:  %s\n", daemons[i].service);
        fflush(stdout);

        pid_t pid = fork();
        if (pid == 0) {
            probe_service_child(daemons[i].service);
            _exit(0);
        } else if (pid > 0) {
            int status = 0;
            /* Wait with timeout */
            for (int t = 0; t < TIMEOUT_SEC * 10; t++) {
                pid_t w = waitpid(pid, &status, WNOHANG);
                if (w > 0) break;
                usleep(100000); /* 100ms */
            }
            pid_t w = waitpid(pid, &status, WNOHANG);
            if (w == 0) {
                kill(pid, SIGKILL);
                waitpid(pid, &status, 0);
                printf("  TIMEOUT (%ds) — service blocked on XPC reply\n", TIMEOUT_SEC);
            } else if (WIFEXITED(status)) {
                int code = WEXITSTATUS(status);
                if (code == 99) printf("  TIMEOUT (alarm) — service blocked\n");
            } else if (WIFSIGNALED(status)) {
                printf("  SIGNAL %d\n", WTERMSIG(status));
            }
        }
        printf("\n");
        fflush(stdout);
    }

    /* Additional Mach port probes */
    printf("=== Additional audiomxd services (Mach port only) ===\n");
    const char *extras[] = {
        "com.apple.audio.SystemSoundServer-OSX",
        "com.apple.airplay.agent.services",
        "com.apple.audio.AudioSession",
        "com.apple.coremedia.endpointuiagent.xpc",
        "com.apple.coremedia.routediscoverer.xpc",
        NULL
    };
    for (int i = 0; extras[i]; i++) {
        mach_port_t port = MACH_PORT_NULL;
        kern_return_t kr = bootstrap_look_up(bootstrap_port, (char *)extras[i], &port);
        printf("  %s: %s\n", extras[i],
               (kr == KERN_SUCCESS) ? "ACCESSIBLE" : "DENIED");
        if (kr == KERN_SUCCESS) mach_port_deallocate(mach_task_self(), port);
    }

    printf("\n=== Speculative exclave services (Mach port only) ===\n");
    const char *spec[] = {
        "com.apple.exclaved", "com.apple.exclave.service",
        "com.apple.exclavekextclient", "com.apple.exclave.audio",
        "com.apple.exclave.sensor", "com.apple.exclave.isp",
        "com.apple.exclave.debug", "com.apple.exclave.debugexfiltration",
        "com.apple.DebugExfiltration", "com.apple.exclaves.debug",
        NULL
    };
    for (int i = 0; spec[i]; i++) {
        mach_port_t port = MACH_PORT_NULL;
        kern_return_t kr = bootstrap_look_up(bootstrap_port, (char *)spec[i], &port);
        printf("  %s: %s\n", spec[i],
               (kr == KERN_SUCCESS) ? "ACCESSIBLE" : "DENIED");
        if (kr == KERN_SUCCESS) mach_port_deallocate(mach_task_self(), port);
    }

    printf("\nDone.\n");
    return 0;
}
