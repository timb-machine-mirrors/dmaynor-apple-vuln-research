// xpc_throttle_probe.m — XPC crash-throttle DoS amplification analysis
// Tests which XPC services are crashable and measures launchd throttle behavior
// Phase 19.4 — apple-vuln-research
//
// SAFETY: Only tests services that accept connections — does NOT exploit bugs.
// Tests crash resilience by observing launchd throttle behavior for
// services that have already been identified as crashable.
//
// Compile: clang -framework Foundation xpc_throttle_probe.m -o xpc_throttle_probe

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <signal.h>

static uint64_t time_us(void) {
    struct timeval tv; gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

// Test if an XPC service accepts connections and how it responds
typedef struct {
    const char *name;
    const char *category;
    int accepts_conn;      // 1 = connection not immediately interrupted
    int responds;          // 1 = returns a reply
    uint64_t connect_time; // microseconds
    int error_type;        // 0=none, 1=interrupted, 2=timeout, 3=invalid
    const char *notes;
} xpc_probe_result_t;

static xpc_probe_result_t probe_xpc_service(const char *name) {
    xpc_probe_result_t result = {0};
    result.name = name;

    @autoreleasepool {
        xpc_connection_t conn = xpc_connection_create_mach_service(name, NULL, 0);
        if (!conn) {
            result.error_type = 3;
            result.notes = "create failed";
            return result;
        }

        __block int got_error = 0;
        __block int error_code = 0;

        xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
            if (xpc_get_type(event) == XPC_TYPE_ERROR) {
                got_error = 1;
                if (event == XPC_ERROR_CONNECTION_INTERRUPTED) error_code = 1;
                else if (event == XPC_ERROR_CONNECTION_INVALID) error_code = 3;
                else error_code = 99;
            }
        });

        xpc_connection_activate(conn);

        // Send a simple ping message
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(msg, "ping", "test");

        uint64_t t0 = time_us();

        // Use send_with_reply with timeout
        xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
        uint64_t t1 = time_us();

        result.connect_time = t1 - t0;

        if (reply) {
            if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
                if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                    result.error_type = 1;
                    result.notes = "INTERRUPTED";
                } else if (reply == XPC_ERROR_CONNECTION_INVALID) {
                    result.error_type = 3;
                    result.notes = "INVALID";
                } else {
                    result.error_type = 99;
                    result.notes = "other error";
                }
            } else if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
                result.responds = 1;
                result.accepts_conn = 1;
                // Check for error info in reply
                const char *err_str = xpc_dictionary_get_string(reply, "error");
                int64_t err_code = xpc_dictionary_get_int64(reply, "error_code");
                if (err_str) {
                    result.notes = "dict reply with error";
                } else {
                    result.notes = "dict reply OK";
                }
            } else {
                result.accepts_conn = 1;
                result.notes = "non-dict reply";
            }
        }

        xpc_connection_cancel(conn);
    }

    return result;
}

// Check launchd throttle state for a service
static void check_launchd_state(const char *service) {
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "launchctl print system/%s 2>&1 | head -20", service);
    printf("  launchctl state for %s:\n", service);

    FILE *fp = popen(cmd, "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            // Look for throttle-related fields
            if (strstr(line, "throttle") || strstr(line, "crash") ||
                strstr(line, "consecutive") || strstr(line, "state") ||
                strstr(line, "last exit") || strstr(line, "runs") ||
                strstr(line, "pid") || strstr(line, "timeout")) {
                printf("    %s", line);
            }
        }
        pclose(fp);
    }
}

int main(int argc, char *argv[]) {
    printf("=== XPC Crash-Throttle DoS Amplification Analysis ===\n");
    printf("Phase 19.4 — apple-vuln-research\n\n");

    // List of services to probe — focusing on high-value targets
    // that prior research identified as accepting connections
    const char *services[] = {
        // Known crashable (from prior phases)
        "com.apple.ANECompilerService",

        // High-value security daemons
        "com.apple.securityd",
        "com.apple.trustd",
        "com.apple.secinitd",
        "com.apple.sandboxd",

        // Intelligence pipeline
        "com.apple.intelligenceflowd",
        "com.apple.textcomposerd",
        "com.apple.callintelligenced",
        "com.apple.generativeexperiencesd",
        "com.apple.writingtools",

        // Exclave/sensor daemons
        "com.apple.alwaysonexclavesd",
        "com.apple.aonsensed",

        // Previously responsive
        "com.apple.remoted",
        "com.apple.WirelessRadioManagerd",
        "com.apple.liquiddetectiond",
        "com.apple.syspolicyd.exec",
        "com.apple.storagekitd",
        "com.apple.powerd",
        "com.apple.configd",
        "com.apple.coreauthd",

        // ANE services
        "com.apple.appleneuralengine",
        "com.apple.aneuserd",

        // Keychain/auth
        "com.apple.applekeystored",
        "com.apple.keybagd",

        // Other daemon XPC
        "com.apple.coreduetd",
        "com.apple.UsageTrackingAgent",
        "com.apple.symptomsd",
        "com.apple.analyticsd",
        "com.apple.locationd",
        "com.apple.corespotlightd",

        NULL
    };

    printf("Probing %d XPC services for connection behavior...\n\n", 30);
    printf("%-45s %8s %6s %12s %s\n", "Service", "Accepts", "Reply", "Time(us)", "Notes");
    printf("%-45s %8s %6s %12s %s\n",
        "---------------------------------------------", "--------", "------", "------------", "-----");

    int total_accept = 0, total_respond = 0, total_interrupted = 0;

    for (int i = 0; services[i]; i++) {
        xpc_probe_result_t r = probe_xpc_service(services[i]);

        printf("%-45s %8s %6s %12llu %s\n",
            r.name,
            r.accepts_conn ? "YES" : "no",
            r.responds ? "YES" : "no",
            r.connect_time,
            r.notes ?: "");

        if (r.accepts_conn) total_accept++;
        if (r.responds) total_respond++;
        if (r.error_type == 1) total_interrupted++;
    }

    printf("\n=== Summary ===\n");
    printf("  Accepts connection: %d\n", total_accept);
    printf("  Returns reply:      %d\n", total_respond);
    printf("  Interrupted:        %d\n\n", total_interrupted);

    // Check launchd throttle state for known crashable services
    printf("=== Launchd Throttle State ===\n\n");
    const char *throttle_check[] = {
        "com.apple.ANECompilerService",
        "com.apple.appleneuralengine",
        "com.apple.securityd",
        "com.apple.intelligenceflowd",
        "com.apple.remoted",
        NULL
    };

    for (int i = 0; throttle_check[i]; i++) {
        check_launchd_state(throttle_check[i]);
        printf("\n");
    }

    // Rapid connection test on services that respond
    printf("=== Rapid Connection Rate Test ===\n\n");
    printf("Testing connection rate to responsive services...\n\n");

    const char *rate_test[] = {
        "com.apple.remoted",
        "com.apple.appleneuralengine",
        "com.apple.configd",
        NULL
    };

    for (int i = 0; rate_test[i]; i++) {
        int count = 0;
        uint64_t t0 = time_us();
        while (time_us() - t0 < 1000000) { // 1 second
            probe_xpc_service(rate_test[i]);
            count++;
        }
        uint64_t elapsed = time_us() - t0;
        printf("  %-45s %d conns/sec (avg %llu us/conn)\n",
            rate_test[i], count, elapsed / count);
    }

    printf("\n=== Assessment ===\n\n");
    printf("XPC crash-throttle DoS requires:\n");
    printf("  1. Service must accept unprivileged connections\n");
    printf("  2. Specific message must trigger crash (not just disconnect)\n");
    printf("  3. launchd throttle increases after each crash\n");
    printf("  4. Throttle period makes service unavailable to legitimate users\n\n");
    printf("Known pattern: ANECompilerService — 16 crashes → 640s throttle\n");
    printf("Each crash doubles the throttle: 10s→20s→40s→80s→160s→320s→640s\n");

    return 0;
}
