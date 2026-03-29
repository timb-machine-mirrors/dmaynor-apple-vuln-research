#!/usr/bin/env bash
# uarp_xpc_probe.sh — Send structured XPC messages to UARP services
# Tests standaloneCommandListener and uarp.endpoint.control from uid=501
# Run as: bash uarp_xpc_probe.sh (NO sudo — testing unprivileged access)
# Output: ~/uarp_xpc_probe_<timestamp>.txt

TIMESTAMP=$(date +%Y%m%d_%H%M%S)
OUTFILE="${HOME}/uarp_xpc_probe_${TIMESTAMP}.txt"

log()     { echo "$*" | tee -a "${OUTFILE}"; }
section() {
    log ""
    log "════════════════════════════════════════════════════════════════"
    log "  $*"
    log "════════════════════════════════════════════════════════════════"
}

log "uarp_xpc_probe.sh — $(date)"
log "uid=$(id -u) euid=$(id -u) — intentionally NOT root"
log "Output: ${OUTFILE}"

# ── compile and run the probe ─────────────────────────────────────────────────

section "XPC probe — standaloneCommandListener + endpoint.control"

PROBE=$(mktemp /tmp/uarp_xpc_XXXX.m)
cat > "${PROBE}" << 'OBJCEOF'
#import <Foundation/Foundation.h>
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <xpc/xpc.h>
#include <stdio.h>
#include <dispatch/dispatch.h>

// ── helpers ──────────────────────────────────────────────────────────────────

static void dump_xpc(const char *label, xpc_object_t obj, int depth) {
    if (!obj) { printf("%s%s: (null)\n", label, ""); return; }
    char indent[64] = {0};
    for (int i = 0; i < depth * 2 && i < 60; i++) indent[i] = ' ';

    xpc_type_t t = xpc_get_type(obj);
    if (t == XPC_TYPE_DICTIONARY) {
        printf("%s%s: {dict}\n", indent, label);
        xpc_dictionary_apply(obj, ^bool(const char *key, xpc_object_t val) {
            dump_xpc(key, val, depth + 1);
            return true;
        });
    } else if (t == XPC_TYPE_ARRAY) {
        printf("%s%s: [array len=%zu]\n", indent, label,
               xpc_array_get_count(obj));
    } else if (t == XPC_TYPE_STRING) {
        printf("%s%s: \"%s\"\n", indent, label, xpc_string_get_string_ptr(obj));
    } else if (t == XPC_TYPE_INT64) {
        printf("%s%s: %lld\n", indent, label, xpc_int64_get_value(obj));
    } else if (t == XPC_TYPE_UINT64) {
        printf("%s%s: %llu\n", indent, label, xpc_uint64_get_value(obj));
    } else if (t == XPC_TYPE_BOOL) {
        printf("%s%s: %s\n", indent, label,
               xpc_bool_get_value(obj) ? "true" : "false");
    } else if (t == XPC_TYPE_DATA) {
        printf("%s%s: <data %zu bytes>\n", indent, label,
               xpc_data_get_length(obj));
    } else if (t == XPC_TYPE_ERROR) {
        printf("%s%s: ERROR: %s\n", indent, label,
               xpc_dictionary_get_string(obj, XPC_ERROR_KEY_DESCRIPTION));
    } else {
        printf("%s%s: <type=%s>\n", indent, label,
               xpc_type_get_name(t));
    }
}

// ── send synchronous XPC message with timeout ────────────────────────────────

static xpc_object_t send_xpc_sync(xpc_connection_t conn,
                                   xpc_object_t msg,
                                   uint64_t timeout_ns) {
    __block xpc_object_t result = NULL;
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    xpc_connection_send_message_with_reply(conn, msg,
        dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0),
        ^(xpc_object_t reply) {
            result = xpc_retain(reply);
            dispatch_semaphore_signal(sem);
        });

    dispatch_semaphore_wait(sem,
        dispatch_time(DISPATCH_TIME_NOW, timeout_ns));
    return result;
}

// ── probe a service ──────────────────────────────────────────────────────────

static void probe_service(const char *service_name,
                           const char *msg_name,
                           xpc_object_t extra_dict) {

    printf("\n── %s ──\n", service_name);
    printf("  Message: %s\n", msg_name);

    xpc_connection_t conn = xpc_connection_create_mach_service(
        service_name, NULL,
        XPC_CONNECTION_MACH_SERVICE_PRIVILEGED
    );
    if (!conn) {
        printf("  [-] xpc_connection_create_mach_service failed\n");
        return;
    }

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        if (xpc_get_type(event) == XPC_TYPE_ERROR) {
            // connection error — expected for some
        }
    });
    xpc_connection_resume(conn);

    // Build message
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(msg, "XPCType", msg_name);
    xpc_dictionary_set_uint64(msg, "version", 1);

    // Copy extra keys if provided
    if (extra_dict) {
        xpc_dictionary_apply(extra_dict, ^bool(const char *key, xpc_object_t val) {
            xpc_dictionary_set_value(msg, key, val);
            return true;
        });
    }

    printf("  Sending message...\n");
    xpc_object_t reply = send_xpc_sync(conn, msg, 3 * NSEC_PER_SEC);

    if (!reply) {
        printf("  [~] No reply within 3 seconds (service may not speak this protocol)\n");
    } else {
        xpc_type_t rt = xpc_get_type(reply);
        if (rt == XPC_TYPE_ERROR) {
            printf("  [-] XPC error: %s\n",
                   xpc_dictionary_get_string(reply,
                       XPC_ERROR_KEY_DESCRIPTION));
        } else {
            printf("  [+] Got reply:\n");
            dump_xpc("reply", reply, 2);
        }
        xpc_release(reply);
    }

    xpc_release(msg);
    xpc_connection_cancel(conn);
    xpc_release(conn);
}

// ── try ObjC XPC protocol via NSXPCConnection ────────────────────────────────

static void probe_objc_xpc(const char *service_name) {
    printf("\n── ObjC XPC: %s ──\n", service_name);

    NSXPCConnection *conn = [[NSXPCConnection alloc]
        initWithMachServiceName:@(service_name)
        options:0];

    if (!conn) {
        printf("  [-] NSXPCConnection creation failed\n");
        return;
    }

    conn.remoteObjectInterface = [NSXPCInterface
        interfaceWithProtocol:@protocol(NSObject)];

    [conn resume];

    // Test if the connection is functional
    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
        printf("  [-] Remote object error: %s\n",
               [[err description] UTF8String]);
    }];

    printf("  proxy: %s\n", proxy ? "obtained" : "nil");
    printf("  connection state: active\n");

    [conn invalidate];
}

int main(void) {
    printf("Running as uid=%d euid=%d\n", getuid(), geteuid());
    printf("Testing UARP XPC services from unprivileged context\n\n");

    // ── 1. standaloneCommandListener — raw XPC ────────────────────────────

    printf("=== 1. standaloneCommandListener — known interface methods ===\n");

    // dynamicAssetSolicitation with empty model number
    {
        xpc_object_t extras = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(extras, "modelNumber", "");
        xpc_dictionary_set_string(extras, "notifyService",
            "com.apple.uarp.test.solicitation");
        probe_service(
            "com.apple.accessoryupdater.uarp.standaloneCommandListener",
            "dynamicAssetSolicitation",
            extras
        );
        xpc_release(extras);
    }

    // dynamicAssetSolicitation with a known AirPods model
    {
        xpc_object_t extras = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(extras, "modelNumber", "A2032");
        xpc_dictionary_set_string(extras, "notifyService",
            "com.apple.uarp.test.solicitation");
        probe_service(
            "com.apple.accessoryupdater.uarp.standaloneCommandListener",
            "dynamicAssetSolicitation",
            extras
        );
        xpc_release(extras);
    }

    // Try different message type names that might match internal dispatch
    const char *scl_msg_types[] = {
        "dynamicAssetSolicitation",
        "DynamicAssetSolicitation",
        "solicitation",
        "assetRequest",
        "firmwareRequest",
        "command",
        NULL
    };

    printf("\n=== 1b. standaloneCommandListener — message type enumeration ===\n");
    for (int i = 0; scl_msg_types[i]; i++) {
        probe_service(
            "com.apple.accessoryupdater.uarp.standaloneCommandListener",
            scl_msg_types[i],
            NULL
        );
    }

    // ── 2. uarp.endpoint.control — query methods ─────────────────────────

    printf("\n=== 2. uarp.endpoint.control — query interface ===\n");

    const char *query_types[] = {
        "queryNumberOfEndpoints",
        "queryNumberOfComponents",
        "queryFirmwareVersion",
        "queryHardwareVersion",
        "querySerialNumber",
        "queryModelName",
        "queryProductionMode",
        "querySecurityMode",
        "querySecurityDomain",
        "queryHardwareFusingType",
        NULL
    };

    for (int i = 0; query_types[i]; i++) {
        xpc_object_t extras = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(extras, "endpointNumber", 0);
        xpc_dictionary_set_uint64(extras, "componentNumber", 0);
        probe_service(
            "com.apple.uarp.endpoint.control",
            query_types[i],
            extras
        );
        xpc_release(extras);
    }

    // ── 3. accessoryupdater.uarp — main interface ─────────────────────────

    printf("\n=== 3. accessoryupdater.uarp — main interface ===\n");

    const char *main_types[] = {
        "getStatus",
        "status",
        "listAccessories",
        "accessories",
        "getVersion",
        "ping",
        NULL
    };

    for (int i = 0; main_types[i]; i++) {
        probe_service(
            "com.apple.accessoryupdater.uarp",
            main_types[i],
            NULL
        );
    }

    // ── 4. uarpassetmanager.settings — settings read ──────────────────────

    printf("\n=== 4. uarpassetmanager.settings ===\n");

    const char *settings_types[] = {
        "getSettings",
        "getAllSettings",
        "settings",
        "getConfiguration",
        NULL
    };

    for (int i = 0; settings_types[i]; i++) {
        probe_service(
            "com.apple.uarpassetmanager.settings",
            settings_types[i],
            NULL
        );
    }

    // ── 5. uarppersonalization ────────────────────────────────────────────

    printf("\n=== 5. uarppersonalization ===\n");
    probe_service("com.apple.uarppersonalization", "getPersonalizationInfo", NULL);
    probe_service("com.apple.uarppersonalization", "personalizationStatus", NULL);

    // ── 6. MobileAccessoryUpdater.defaultClient ───────────────────────────

    printf("\n=== 6. MobileAccessoryUpdater.defaultClient ===\n");

    const char *client_types[] = {
        "getAccessories",
        "accessories",
        "getUpdates",
        "checkForUpdates",
        "listDevices",
        NULL
    };

    for (int i = 0; client_types[i]; i++) {
        probe_service(
            "com.apple.MobileAccessoryUpdater.defaultClient",
            client_types[i],
            NULL
        );
    }

    // ── 7. ObjC XPC interface probe ───────────────────────────────────────

    printf("\n=== 7. NSXPCConnection probe (ObjC protocol discovery) ===\n");

    const char *objc_services[] = {
        "com.apple.accessoryupdater.uarp.standaloneCommandListener",
        "com.apple.accessoryupdater.uarp",
        "com.apple.uarp.endpoint.control",
        "com.apple.MobileAccessoryUpdater.defaultClient",
        NULL
    };

    for (int i = 0; objc_services[i]; i++) {
        probe_objc_xpc(objc_services[i]);
    }

    printf("\n\nDone.\n");
    return 0;
}
OBJCEOF

BIN=$(mktemp /tmp/uarp_xpc_XXXX)
echo "Compiling..." | tee -a "${OUTFILE}"
if clang -framework Foundation -o "${BIN}" "${PROBE}" 2>&1 | tee -a "${OUTFILE}"; then
    echo "" | tee -a "${OUTFILE}"
    echo "Running as uid=$(id -u)..." | tee -a "${OUTFILE}"
    "${BIN}" 2>&1 | tee -a "${OUTFILE}"
else
    echo "[-] Compile failed" | tee -a "${OUTFILE}"
fi

rm -f "${PROBE}" "${BIN}"

section "Log correlation — UARP activity during probe"
log "Checking unified log for UARP activity triggered by probe..."
log show --predicate \
    'subsystem CONTAINS "uarp" OR subsystem CONTAINS "accessoryupdater" OR process CONTAINS "uarpd" OR process CONTAINS "accessoryupdaterd"' \
    --info \
    --last 2m \
    2>/dev/null | tail -50 | tee -a "${OUTFILE}" || true

section "SUMMARY"
log "Timestamp: $(date)"
log "Output:    ${OUTFILE}"
log ""
log "Key questions:"
log "  1. Does standaloneCommandListener respond to dynamicAssetSolicitation from uid=501?"
log "  2. Does endpoint.control return firmware version/hardware info without entitlements?"
log "  3. What message format do these services actually speak?"
log "  4. Does any service log reveal the expected XPC key schema?"
log ""
log "Done."