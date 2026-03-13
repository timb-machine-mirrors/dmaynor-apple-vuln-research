/*
 * exclave_crash_verify.m — Verify crash reproducibility of conclave-host daemons
 * Tests: repeatability, launchd throttling, crash persistence
 *
 * Build: clang -framework Foundation -o exclave_crash_verify exclave_crash_verify.m
 */

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <servers/bootstrap.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/time.h>

typedef struct {
    const char *name;
    const char *service;
} CrashTarget;

static CrashTarget targets[] = {
    {"audiomxd-voicetrigger", "com.apple.audio.voicetrigger.xpc"},
    {"historicalaudiod", "com.apple.audio.isolated.historicalaudio.client.service"},
    {"corespeechd", "com.apple.corespeech_launchagent.xpc"},
    {"mobileassetd", "com.apple.aps.mobileassetd"},
    {NULL, NULL}
};

static double now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

static int probe_crash(const char *service) {
    xpc_connection_t conn = xpc_connection_create_mach_service(service, NULL, 0);
    if (!conn) return -1;
    xpc_connection_set_event_handler(conn, ^(xpc_object_t e) {});
    xpc_connection_resume(conn);

    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    double t0 = now_ms();
    xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
    double t1 = now_ms();

    int crashed = 0;
    if (reply) {
        xpc_type_t type = xpc_get_type(reply);
        if (type == XPC_TYPE_ERROR && reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
            crashed = 1;
        } else if (type == XPC_TYPE_DICTIONARY) {
            size_t cnt = xpc_dictionary_get_count(reply);
            printf("      REPLY (%zu keys, %.1fms)\n", cnt, t1-t0);
            xpc_connection_cancel(conn);
            return 2;
        }
    }

    xpc_connection_cancel(conn);
    if (crashed) {
        printf("      CRASH (%.1fms)\n", t1-t0);
        return 1;
    }
    printf("      NO_CRASH (%.1fms)\n", t1-t0);
    return 0;
}

int main() {
    printf("=== Exclave Conclave-Host Daemon Crash Verification ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    for (int t = 0; targets[t].name; t++) {
        printf("[%s] %s\n", targets[t].name, targets[t].service);

        int crash_count = 0;
        int total = 10;

        printf("  Rapid-fire test (%d attempts):\n", total);
        for (int i = 0; i < total; i++) {
            printf("    attempt %d: ", i+1);
            int result = probe_crash(targets[t].service);
            if (result == 1) crash_count++;
            usleep(200000); /* 200ms between attempts — let launchd restart */
        }
        printf("  Result: %d/%d crashes\n", crash_count, total);

        /* Check if service is still running after all crashes */
        mach_port_t port = MACH_PORT_NULL;
        kern_return_t kr = bootstrap_look_up(bootstrap_port, (char *)targets[t].service, &port);
        printf("  Post-crash Mach port: %s\n",
               (kr == KERN_SUCCESS) ? "STILL ACCESSIBLE (launchd restarted)" : "DENIED (throttled)");
        if (kr == KERN_SUCCESS) mach_port_deallocate(mach_task_self(), port);

        printf("\n");
    }

    /* Now test audiomxd orchestrator — the one that returns data */
    printf("=== audiomxd orchestrator data extraction ===\n");
    const char *svc = "com.apple.audio.orchestrator.registrar.service";
    xpc_connection_t conn = xpc_connection_create_mach_service(svc, NULL, 0);
    if (!conn) { printf("  FAILED to connect\n"); return 1; }
    xpc_connection_set_event_handler(conn, ^(xpc_object_t e) {});
    xpc_connection_resume(conn);

    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
    if (reply && xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
        const void *body = xpc_dictionary_get_data(reply, "_CodableBody", NULL);
        size_t body_len = 0;
        const void *body2 = xpc_dictionary_get_data(reply, "_CodableBody", &body_len);
        if (body2 && body_len > 0) {
            printf("  CodableBody (%zu bytes):\n    ", body_len);
            const uint8_t *bytes = (const uint8_t *)body2;
            for (size_t i = 0; i < body_len && i < 256; i++) {
                printf("%02x ", bytes[i]);
                if ((i+1) % 32 == 0) printf("\n    ");
            }
            printf("\n");

            /* Look for ASCII strings */
            printf("  Embedded strings:\n");
            for (size_t i = 0; i < body_len; i++) {
                if (bytes[i] >= 0x20 && bytes[i] < 0x7f) {
                    size_t start = i;
                    while (i < body_len && bytes[i] >= 0x20 && bytes[i] < 0x7f) i++;
                    if (i - start >= 4) {
                        printf("    @%zu: \"", start);
                        fwrite(bytes + start, 1, i - start, stdout);
                        printf("\"\n");
                    }
                }
            }
        }

        /* Test with different message formats */
        printf("\n  Testing different message keys:\n");
        const char *keys[] = {"register", "list", "enumerate", "components", "status", NULL};
        for (int k = 0; keys[k]; k++) {
            xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(m, keys[k], "probe");
            xpc_object_t r = xpc_connection_send_message_with_reply_sync(conn, m);
            if (r && xpc_get_type(r) == XPC_TYPE_DICTIONARY) {
                size_t cnt = xpc_dictionary_get_count(r);
                size_t blen = 0;
                xpc_dictionary_get_data(r, "_CodableBody", &blen);
                printf("    key=\"%s\": REPLY (%zu keys, body=%zu bytes)\n", keys[k], cnt, blen);
            } else if (r && xpc_get_type(r) == XPC_TYPE_ERROR) {
                printf("    key=\"%s\": ERROR\n", keys[k]);
            }
        }
    }
    xpc_connection_cancel(conn);

    printf("\nDone.\n");
    return 0;
}
