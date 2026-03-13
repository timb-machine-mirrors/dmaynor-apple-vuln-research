/*
 * corespeechd_xpc_fuzz.m — Structured XPC fuzzing of corespeechd
 *
 * corespeechd crashes on empty XPC dict. This tool tries structured messages
 * to find code paths that DON'T crash (indicating reachable functionality).
 * corespeechd holds TCC:Mic+Camera+BT+ReadAll — highest-value exclave daemon.
 *
 * Build: clang -framework Foundation -o corespeechd_xpc_fuzz corespeechd_xpc_fuzz.m
 */

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <servers/bootstrap.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/time.h>
#include <signal.h>
#include <sys/wait.h>

#define TIMEOUT_SEC 5
#define SERVICE "com.apple.corespeech_launchagent.xpc"

static double now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

typedef struct {
    const char *description;
    void (*build_msg)(xpc_object_t msg);
} TestCase;

static void msg_empty(xpc_object_t msg) {
    /* empty dict — known crasher */
}

static void msg_nsxpc_skeleton(xpc_object_t msg) {
    /* NSXPC-style message skeleton */
    xpc_dictionary_set_uint64(msg, "f", 0x21);  /* flags */
    xpc_dictionary_set_uint64(msg, "sequence", 1);
    xpc_dictionary_set_string(msg, "interface", "com.apple.corespeech");
    xpc_dictionary_set_string(msg, "selector", "status");
}

static void msg_corespeech_start(xpc_object_t msg) {
    xpc_dictionary_set_string(msg, "command", "start");
    xpc_dictionary_set_uint64(msg, "type", 1);
}

static void msg_corespeech_voicetrigger(xpc_object_t msg) {
    xpc_dictionary_set_string(msg, "request", "voiceTriggerStatus");
}

static void msg_corespeech_dictation(xpc_object_t msg) {
    xpc_dictionary_set_string(msg, "operation", "startDictation");
    xpc_dictionary_set_uint64(msg, "sessionID", 12345);
}

static void msg_with_version(xpc_object_t msg) {
    xpc_dictionary_set_uint64(msg, "version", 1);
    xpc_dictionary_set_string(msg, "type", "status");
}

static void msg_corespeech_event(xpc_object_t msg) {
    xpc_dictionary_set_string(msg, "event", "audioSessionInterruption");
    xpc_dictionary_set_uint64(msg, "reason", 0);
}

static void msg_codable_body(xpc_object_t msg) {
    /* Mimic CodableBody format like audiomxd uses */
    uint8_t body[] = {0x13, 0x0a, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    xpc_dictionary_set_data(msg, "_CodableBody", body, sizeof(body));
    xpc_dictionary_set_uint64(msg, "_CodableCoderVersion", 1);
    xpc_dictionary_set_bool(msg, "_CodableIsSync", true);
    xpc_object_t arr = xpc_array_create(NULL, 0);
    xpc_dictionary_set_value(msg, "_CodableOutOfLine", arr);
    xpc_dictionary_set_value(msg, "_CodableOutOfLine4CodableObject", arr);
}

static void msg_nsxpc_flags(xpc_object_t msg) {
    /* NSXPC message with various flag values */
    xpc_dictionary_set_uint64(msg, "f", 0x1);  /* initial handshake */
    xpc_dictionary_set_uint64(msg, "sequence", 0);
}

static void msg_nsxpc_proxy(xpc_object_t msg) {
    xpc_dictionary_set_uint64(msg, "f", 0x201);  /* proxy protocol */
    xpc_dictionary_set_uint64(msg, "sequence", 1);
    xpc_dictionary_set_uint64(msg, "proxynum", 0);
}

static void msg_audit_token(xpc_object_t msg) {
    /* Message with 'root' key (some XPC services check this) */
    xpc_dictionary_set_bool(msg, "root", true);
    xpc_dictionary_set_uint64(msg, "pid", getpid());
}

static void msg_siri_request(xpc_object_t msg) {
    xpc_dictionary_set_string(msg, "SiriRequest", "status");
    xpc_dictionary_set_bool(msg, "isActive", false);
}

static void msg_audio_session(xpc_object_t msg) {
    xpc_dictionary_set_string(msg, "audioSession", "query");
    xpc_dictionary_set_uint64(msg, "sampleRate", 16000);
    xpc_dictionary_set_uint64(msg, "channels", 1);
}

static void msg_conclave_query(xpc_object_t msg) {
    xpc_dictionary_set_string(msg, "conclave", "com.apple.corespeechd.conclave");
    xpc_dictionary_set_string(msg, "action", "status");
}

static void msg_exclave_query(xpc_object_t msg) {
    xpc_dictionary_set_string(msg, "exclave", "query");
    xpc_dictionary_set_uint64(msg, "opcode", 0);
    xpc_dictionary_set_string(msg, "domain", "speech");
}

static void msg_tightbeam_init(xpc_object_t msg) {
    xpc_dictionary_set_string(msg, "tightbeam_service", "com.apple.corespeech");
    xpc_dictionary_set_uint64(msg, "endpoint_id", 0);
}

static void msg_registration(xpc_object_t msg) {
    xpc_dictionary_set_string(msg, "register", "client");
    xpc_dictionary_set_string(msg, "bundleID", "com.apple.test");
    xpc_dictionary_set_uint64(msg, "clientID", 42);
}

static void msg_hey_siri(xpc_object_t msg) {
    xpc_dictionary_set_string(msg, "triggerPhrase", "Hey Siri");
    xpc_dictionary_set_bool(msg, "enabled", false);
    xpc_dictionary_set_string(msg, "locale", "en-US");
}

static TestCase tests[] = {
    {"empty dict (baseline crash)", msg_empty},
    {"NSXPC skeleton (f=0x21)", msg_nsxpc_skeleton},
    {"corespeech start command", msg_corespeech_start},
    {"voiceTriggerStatus request", msg_corespeech_voicetrigger},
    {"startDictation operation", msg_corespeech_dictation},
    {"version+type status", msg_with_version},
    {"audioSessionInterruption event", msg_corespeech_event},
    {"CodableBody format", msg_codable_body},
    {"NSXPC flags=0x1 (handshake)", msg_nsxpc_flags},
    {"NSXPC proxy protocol", msg_nsxpc_proxy},
    {"audit token / root flag", msg_audit_token},
    {"SiriRequest status", msg_siri_request},
    {"audioSession query", msg_audio_session},
    {"conclave query", msg_conclave_query},
    {"exclave query", msg_exclave_query},
    {"tightbeam init", msg_tightbeam_init},
    {"client registration", msg_registration},
    {"Hey Siri trigger config", msg_hey_siri},
    {NULL, NULL}
};

static void alarm_handler(int sig) { _exit(99); }

static void test_child(int test_idx) {
    setbuf(stdout, NULL);
    signal(SIGALRM, alarm_handler);
    alarm(TIMEOUT_SEC);

    xpc_connection_t conn = xpc_connection_create_mach_service(SERVICE, NULL, 0);
    if (!conn) { printf("  CONNECT_FAIL\n"); _exit(2); }
    xpc_connection_set_event_handler(conn, ^(xpc_object_t e) {});
    xpc_connection_resume(conn);

    /* Let the daemon restart from previous crash */
    usleep(100000);

    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    tests[test_idx].build_msg(msg);

    double t0 = now_ms();
    xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
    double t1 = now_ms();

    if (!reply) {
        printf("  NULL_REPLY (%.1fms)\n", t1-t0);
    } else {
        xpc_type_t type = xpc_get_type(reply);
        if (type == XPC_TYPE_ERROR) {
            if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                printf("  CRASH (%.1fms)\n", t1-t0);
            } else if (reply == XPC_ERROR_CONNECTION_INVALID) {
                printf("  REJECTED (%.1fms)\n", t1-t0);
            } else {
                printf("  ERROR (%.1fms)\n", t1-t0);
            }
        } else if (type == XPC_TYPE_DICTIONARY) {
            size_t cnt = xpc_dictionary_get_count(reply);
            printf("  ***REPLY*** (%zu keys, %.1fms)\n", cnt, t1-t0);
            xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
                xpc_type_t vtype = xpc_get_type(value);
                if (vtype == XPC_TYPE_INT64)
                    printf("    \"%s\" => %lld\n", key, xpc_int64_get_value(value));
                else if (vtype == XPC_TYPE_STRING)
                    printf("    \"%s\" => \"%s\"\n", key, xpc_string_get_string_ptr(value));
                else if (vtype == XPC_TYPE_BOOL)
                    printf("    \"%s\" => %s\n", key, xpc_bool_get_value(value) ? "true" : "false");
                else if (vtype == XPC_TYPE_DATA)
                    printf("    \"%s\" => <data, %zu bytes>\n", key, xpc_data_get_length(value));
                else {
                    char *d = xpc_copy_description(value);
                    printf("    \"%s\" => %s\n", key, d ? d : "?");
                    if (d) free(d);
                }
                return true;
            });
        } else {
            char *d = xpc_copy_description(reply);
            printf("  OTHER: %s (%.1fms)\n", d ? d : "?", t1-t0);
            if (d) free(d);
        }
    }

    xpc_connection_cancel(conn);
    fflush(stdout);
    _exit(0);
}

int main() {
    printf("=== corespeechd Structured XPC Fuzzing ===\n");
    printf("Service: %s\n", SERVICE);
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    for (int i = 0; tests[i].description; i++) {
        printf("[%2d] %-40s", i+1, tests[i].description);
        fflush(stdout);

        pid_t pid = fork();
        if (pid == 0) {
            test_child(i);
            _exit(0);
        }

        int status = 0;
        for (int t = 0; t < TIMEOUT_SEC * 10; t++) {
            if (waitpid(pid, &status, WNOHANG) > 0) break;
            usleep(100000);
        }
        if (waitpid(pid, &status, WNOHANG) == 0) {
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            printf("  TIMEOUT (%ds)\n", TIMEOUT_SEC);
        }
        usleep(300000); /* Let daemon restart */
    }

    /* Now test all 4 crashing daemons with CodableBody format */
    printf("\n=== CodableBody format test on all crashers ===\n");
    const char *crashers[] = {
        "com.apple.audio.voicetrigger.xpc",
        "com.apple.audio.isolated.historicalaudio.client.service",
        "com.apple.corespeech_launchagent.xpc",
        "com.apple.aps.mobileassetd",
        NULL
    };
    const char *names[] = {"voicetrigger", "historicalaudiod", "corespeechd", "mobileassetd"};

    for (int i = 0; crashers[i]; i++) {
        printf("%-20s CodableBody: ", names[i]);
        fflush(stdout);

        pid_t pid = fork();
        if (pid == 0) {
            setbuf(stdout, NULL);
            signal(SIGALRM, alarm_handler);
            alarm(TIMEOUT_SEC);

            xpc_connection_t conn = xpc_connection_create_mach_service(crashers[i], NULL, 0);
            if (!conn) { printf("CONNECT_FAIL\n"); _exit(2); }
            xpc_connection_set_event_handler(conn, ^(xpc_object_t e) {});
            xpc_connection_resume(conn);
            usleep(200000);

            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            msg_codable_body(msg);

            double t0 = now_ms();
            xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
            double t1 = now_ms();

            if (reply && xpc_get_type(reply) == XPC_TYPE_ERROR &&
                reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                printf("CRASH (%.1fms)\n", t1-t0);
            } else if (reply && xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
                size_t cnt = xpc_dictionary_get_count(reply);
                printf("***REPLY*** (%zu keys, %.1fms)\n", cnt, t1-t0);
                xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
                    xpc_type_t vt = xpc_get_type(value);
                    if (vt == XPC_TYPE_DATA)
                        printf("  \"%s\" => <data, %zu bytes>\n", key, xpc_data_get_length(value));
                    else if (vt == XPC_TYPE_INT64)
                        printf("  \"%s\" => %lld\n", key, xpc_int64_get_value(value));
                    else if (vt == XPC_TYPE_STRING)
                        printf("  \"%s\" => \"%s\"\n", key, xpc_string_get_string_ptr(value));
                    return true;
                });
            } else {
                printf("OTHER (%.1fms)\n", t1-t0);
            }

            xpc_connection_cancel(conn);
            fflush(stdout);
            _exit(0);
        }

        int status;
        for (int t = 0; t < TIMEOUT_SEC * 10; t++) {
            if (waitpid(pid, &status, WNOHANG) > 0) break;
            usleep(100000);
        }
        if (waitpid(pid, &status, WNOHANG) == 0) {
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            printf("TIMEOUT\n");
        }
        usleep(300000);
    }

    printf("\nDone.\n");
    return 0;
}
