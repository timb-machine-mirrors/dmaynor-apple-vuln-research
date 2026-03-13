/*
 * xpc_data_extract.c — Deep XPC reply data extraction
 *
 * Connects to services that return data, extracts full reply contents
 * including binary CodableBody payloads, and hex dumps them for analysis.
 *
 * Authorized security research tool.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dispatch/dispatch.h>
#include <xpc/xpc.h>

static void hexdump(const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i += 16) {
        printf("    %04zx: ", i);
        for (size_t j = 0; j < 16; j++) {
            if (i + j < len)
                printf("%02x ", data[i + j]);
            else
                printf("   ");
        }
        printf(" |");
        for (size_t j = 0; j < 16 && i + j < len; j++) {
            uint8_t c = data[i + j];
            printf("%c", (c >= 0x20 && c < 0x7f) ? c : '.');
        }
        printf("|\n");
    }
}

static void print_xpc_value(xpc_object_t obj, int depth);

static void print_indent(int depth) {
    for (int i = 0; i < depth; i++) printf("  ");
}

static void print_xpc_value(xpc_object_t obj, int depth) {
    xpc_type_t type = xpc_get_type(obj);

    if (type == XPC_TYPE_DICTIONARY) {
        printf("{\n");
        xpc_dictionary_apply(obj, ^bool(const char *key, xpc_object_t value) {
            print_indent(depth + 1);
            printf("\"%s\": ", key);
            print_xpc_value(value, depth + 1);
            return true;
        });
        print_indent(depth);
        printf("}\n");
    } else if (type == XPC_TYPE_ARRAY) {
        printf("[\n");
        xpc_array_apply(obj, ^bool(size_t index, xpc_object_t value) {
            print_indent(depth + 1);
            printf("[%zu]: ", index);
            print_xpc_value(value, depth + 1);
            return true;
        });
        print_indent(depth);
        printf("]\n");
    } else if (type == XPC_TYPE_STRING) {
        printf("\"%s\"\n", xpc_string_get_string_ptr(obj));
    } else if (type == XPC_TYPE_INT64) {
        printf("%lld\n", xpc_int64_get_value(obj));
    } else if (type == XPC_TYPE_UINT64) {
        printf("%llu\n", xpc_uint64_get_value(obj));
    } else if (type == XPC_TYPE_BOOL) {
        printf("%s\n", xpc_bool_get_value(obj) ? "true" : "false");
    } else if (type == XPC_TYPE_DATA) {
        size_t len = xpc_data_get_length(obj);
        const uint8_t *bytes = xpc_data_get_bytes_ptr(obj);
        printf("<data: %zu bytes>\n", len);
        if (bytes && len > 0) {
            hexdump(bytes, len);
        }
    } else if (type == XPC_TYPE_UUID) {
        const uint8_t *uuid = xpc_uuid_get_bytes(obj);
        printf("<uuid: %02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x>\n",
            uuid[0], uuid[1], uuid[2], uuid[3], uuid[4], uuid[5], uuid[6], uuid[7],
            uuid[8], uuid[9], uuid[10], uuid[11], uuid[12], uuid[13], uuid[14], uuid[15]);
    } else if (type == XPC_TYPE_DOUBLE) {
        printf("%f\n", xpc_double_get_value(obj));
    } else if (type == XPC_TYPE_FD) {
        printf("<fd: %d>\n", xpc_fd_dup(obj));
    } else {
        const char *desc = xpc_copy_description(obj);
        printf("<%s>\n", desc ? desc : "unknown");
        if (desc) free((void *)desc);
    }
}

static void probe_service(const char *name) {
    printf("\n=== %s ===\n", name);

    xpc_connection_t conn = xpc_connection_create_mach_service(name, NULL, 0);
    if (!conn) { printf("  FAILED: could not create connection\n"); return; }

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
    xpc_connection_resume(conn);

    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);

    __block int done = 0;
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t reply) {
            if (reply == XPC_ERROR_CONNECTION_INVALID) {
                printf("  CONNECTION_INVALID\n");
            } else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                printf("  CONNECTION_INTERRUPTED (service crashed)\n");
            } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
                const char *desc = xpc_copy_description(reply);
                printf("  ERROR: %s\n", desc ? desc : "unknown");
                if (desc) free((void *)desc);
            } else {
                printf("  Reply:\n");
                print_xpc_value(reply, 2);
                done = 1;
            }
            dispatch_semaphore_signal(sem);
        });

    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));

    xpc_release(msg);
    xpc_connection_cancel(conn);
}

int main(int argc, char **argv) {
    printf("=== XPC Deep Data Extraction ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n");

    const char *targets[] = {
        "com.apple.modelmanager",
        "com.apple.siriactionsd.xpc",
        "com.apple.ProactiveSummarization.server",
        "com.apple.diagnosticservicesd",
        "com.apple.omniSearch.search",
        "com.apple.omniSearch.personalSearch",
        "com.apple.omniSearch.answerSynthesis",
        "com.apple.omniSearch.echo",
        "com.apple.backupd.xpc",
        "com.apple.securityd.systemkeychain",
        "com.apple.securityd.xpc",
        "com.apple.bluetooth.xpc",
        "com.apple.cfprefsd.daemon",
        "com.apple.containermanagerd",
        "com.apple.spotlight.SearchAgent",
    };
    int n = sizeof(targets) / sizeof(targets[0]);

    for (int i = 0; i < n; i++) {
        probe_service(targets[i]);
    }

    return 0;
}
