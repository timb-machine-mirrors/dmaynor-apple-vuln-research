/*
 * securityd_deep_probe.c — Deep probe of securityd unauthenticated operations
 *
 * Phase 10.1: Probe the 13 unauth operations (4-8, 19-27, 38) with
 * SecItem-style input keys to determine what they actually do.
 * Also sweep ops 51-200 for undocumented endpoints.
 *
 * Authorized security research tool — MacBook Air M5 (T8142)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dispatch/dispatch.h>
#include <xpc/xpc.h>
#include <time.h>

static void hexdump(const uint8_t *data, size_t len, int max) {
    if ((int)len > max) len = max;
    for (size_t i = 0; i < len; i += 16) {
        printf("        %04zx: ", i);
        for (size_t j = 0; j < 16; j++) {
            if (i + j < len) printf("%02x ", data[i + j]);
            else printf("   ");
        }
        printf(" |");
        for (size_t j = 0; j < 16 && i + j < len; j++) {
            uint8_t c = data[i + j];
            printf("%c", (c >= 0x20 && c < 0x7f) ? c : '.');
        }
        printf("|\n");
    }
}

static void print_reply_deep(xpc_object_t reply, int depth) {
    if (!reply) return;
    xpc_type_t type = xpc_get_type(reply);
    if (type == XPC_TYPE_DICTIONARY) {
        xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
            for (int i = 0; i < depth; i++) printf("  ");
            printf("\"%s\": ", key);
            xpc_type_t vt = xpc_get_type(value);
            if (vt == XPC_TYPE_INT64) printf("%lld\n", xpc_int64_get_value(value));
            else if (vt == XPC_TYPE_UINT64) printf("%llu (0x%llx)\n",
                xpc_uint64_get_value(value), xpc_uint64_get_value(value));
            else if (vt == XPC_TYPE_STRING) printf("\"%s\"\n", xpc_string_get_string_ptr(value));
            else if (vt == XPC_TYPE_BOOL) printf("%s\n", xpc_bool_get_value(value) ? "true" : "false");
            else if (vt == XPC_TYPE_DATA) {
                size_t len = xpc_data_get_length(value);
                printf("<data: %zu bytes>\n", len);
                hexdump(xpc_data_get_bytes_ptr(value), len, 256);
            } else if (vt == XPC_TYPE_DICTIONARY) {
                printf("{\n");
                print_reply_deep(value, depth + 1);
                for (int i = 0; i < depth; i++) printf("  ");
                printf("}\n");
            } else if (vt == XPC_TYPE_ARRAY) {
                size_t cnt = xpc_array_get_count(value);
                printf("[ %zu items ]\n", cnt);
                for (size_t idx = 0; idx < cnt && idx < 10; idx++) {
                    xpc_object_t item = xpc_array_get_value(value, idx);
                    for (int i = 0; i < depth + 1; i++) printf("  ");
                    printf("[%zu]: ", idx);
                    xpc_type_t it = xpc_get_type(item);
                    if (it == XPC_TYPE_STRING) printf("\"%s\"\n", xpc_string_get_string_ptr(item));
                    else if (it == XPC_TYPE_INT64) printf("%lld\n", xpc_int64_get_value(item));
                    else if (it == XPC_TYPE_DICTIONARY) {
                        printf("{\n");
                        print_reply_deep(item, depth + 2);
                        for (int i = 0; i < depth + 1; i++) printf("  ");
                        printf("}\n");
                    } else {
                        char *d = xpc_copy_description(item);
                        printf("%s\n", d ? d : "?");
                        if (d) free(d);
                    }
                }
            } else {
                char *d = xpc_copy_description(value);
                printf("%s\n", d ? d : "?");
                if (d) free(d);
            }
            return true;
        });
    }
}

typedef struct {
    int nkeys;
    int has_error;
    int64_t error_val;
    int has_status;
    int crashed;
    int timed_out;
} reply_summary_t;

static reply_summary_t send_and_analyze(const char *service, xpc_object_t msg,
                                         int verbose, const char *desc) {
    reply_summary_t sum = {0};
    xpc_connection_t conn = xpc_connection_create_mach_service(service, NULL, 0);
    if (!conn) { sum.timed_out = 1; return sum; }

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
    xpc_connection_resume(conn);

    __block reply_summary_t bsum = {0};
    __block xpc_object_t saved_reply = NULL;
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t reply) {
            if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                bsum.crashed = 1;
            } else if (reply == XPC_ERROR_CONNECTION_INVALID) {
                bsum.timed_out = 1;
            } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
                bsum.timed_out = 1;
            } else if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
                xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
                    bsum.nkeys++;
                    if (strcmp(key, "error") == 0 || strcmp(key, "status") == 0 ||
                        strcmp(key, "result") == 0) {
                        if (xpc_get_type(value) == XPC_TYPE_INT64) {
                            if (strcmp(key, "error") == 0) {
                                bsum.has_error = 1;
                                bsum.error_val = xpc_int64_get_value(value);
                            }
                            if (strcmp(key, "status") == 0) bsum.has_status = 1;
                        } else if (xpc_get_type(value) == XPC_TYPE_BOOL) {
                            if (strcmp(key, "status") == 0) bsum.has_status = 1;
                        }
                    }
                    return true;
                });
                if (verbose) saved_reply = xpc_retain(reply);
            }
            dispatch_semaphore_signal(sem);
        });

    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));

    if (verbose && saved_reply) {
        printf("    %s:\n", desc);
        print_reply_deep(saved_reply, 3);
        xpc_release(saved_reply);
    }

    xpc_connection_cancel(conn);
    sum = bsum;
    return sum;
}

/*
 * Test 1: Probe unauth ops with various input key combinations
 */
static void probe_unauth_ops_with_keys(void) {
    printf("\n╔══════════════════════════════════════════════════════════════╗\n");
    printf("║  TEST 1: Probe 13 Unauth Ops with Input Key Combinations   ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n\n");

    const char *svc = "com.apple.securityd.xpc";
    uint64_t unauth_ops[] = {4, 5, 6, 8, 19, 20, 21, 23, 24, 25, 26, 27, 38};
    int n_ops = sizeof(unauth_ops) / sizeof(unauth_ops[0]);

    /* Build probe messages inline */
    typedef struct { const char *desc; int id; } probe_def_t;
    probe_def_t probes[] = {
        {"empty (baseline)", 0},
        {"query=genp", 1}, {"query=inet", 2}, {"query=cert", 3},
        {"query=keys", 4}, {"query=idnt", 5},
        {"data=test", 6}, {"attributes={}", 7},
        {"keychain-path=default", 8},
        {"domain=user", 9}, {"domain=system", 10},
        {"label=test", 11}, {"accessGroup=*", 12},
        {"sync=1 (iCloud)", 13},
        {"return-data=true", 14}, {"return-ref=true", 15},
        {"tombstone=true", 16}, {"musr=<systemkeychain>", 17},
        {"viewhint=PCS-MasterKey", 18},
        {"prot=ak", 19}, {"prot=aku", 20},
    };
    int n_probes = sizeof(probes) / sizeof(probes[0]);

    for (int oi = 0; oi < n_ops; oi++) {
        uint64_t op = unauth_ops[oi];
        printf("  ┌─ Op %llu ─────────────────────────────────────\n", op);

        for (int pi = 0; pi < n_probes; pi++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_uint64(msg, "operation", op);

            /* Build probe-specific keys */
            xpc_object_t q;
            switch (probes[pi].id) {
            case 0: break; /* empty */
            case 1: case 2: case 3: case 4: case 5: {
                const char *cls[] = {NULL, "genp", "inet", "cert", "keys", "idnt"};
                q = xpc_dictionary_create(NULL, NULL, 0);
                xpc_dictionary_set_string(q, "class", cls[probes[pi].id]);
                xpc_dictionary_set_bool(q, "r_Attributes", true);
                xpc_dictionary_set_string(q, "m_Limit", "m_LimitAll");
                xpc_dictionary_set_value(msg, "query", q);
                break;
            }
            case 6: xpc_dictionary_set_string(msg, "data", "test"); break;
            case 7: q = xpc_dictionary_create(NULL, NULL, 0);
                    xpc_dictionary_set_value(msg, "attributes", q); break;
            case 8: xpc_dictionary_set_string(msg, "keychain-path",
                        "/Library/Keychains/System.keychain"); break;
            case 9: xpc_dictionary_set_string(msg, "domain", "user"); break;
            case 10: xpc_dictionary_set_string(msg, "domain", "system"); break;
            case 11: xpc_dictionary_set_string(msg, "label", "test"); break;
            case 12: xpc_dictionary_set_string(msg, "agrp", "*"); break;
            case 13: xpc_dictionary_set_bool(msg, "sync", true); break;
            case 14: xpc_dictionary_set_bool(msg, "r_Data", true); break;
            case 15: xpc_dictionary_set_bool(msg, "r_Ref", true); break;
            case 16: xpc_dictionary_set_bool(msg, "tomb", true); break;
            case 17: {
                uint8_t sysid[20]; memset(sysid, 0xff, sizeof(sysid));
                xpc_dictionary_set_data(msg, "musr", sysid, sizeof(sysid));
                break;
            }
            case 18: xpc_dictionary_set_string(msg, "vwht", "PCS-MasterKey"); break;
            case 19: xpc_dictionary_set_string(msg, "pdmn", "ak"); break;
            case 20: xpc_dictionary_set_string(msg, "pdmn", "aku"); break;
            }

            reply_summary_t r = send_and_analyze(svc, msg, 1, probes[pi].desc);

            /* Only print summary for non-verbose (verbose already printed) */
            if (r.crashed) printf("    %s: *** CRASHED ***\n", probes[pi].desc);
            else if (r.timed_out) printf("    %s: TIMEOUT/INVALID\n", probes[pi].desc);
            else if (r.nkeys == 0) {
                /* Don't print for empty baseline — already known */
                if (pi > 0) printf("    %s: EMPTY_SUCCESS (no change)\n", probes[pi].desc);
                else printf("    %s: EMPTY_SUCCESS\n", probes[pi].desc);
            }
            /* else: verbose output already printed */

            xpc_release(msg);
            usleep(10000); /* 10ms between probes */
        }
        printf("  └──────────────────────────────────────────────\n\n");
    }
}

/*
 * Test 2: SecItem queries with operation IDs (attempt keychain read)
 */
static void test_secitem_queries(void) {
    printf("\n╔══════════════════════════════════════════════════════════════╗\n");
    printf("║  TEST 2: SecItem Queries (ops 0-3) with Proper Format      ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n\n");

    const char *svc = "com.apple.securityd.xpc";

    /* SecItem classes to query */
    const char *classes[] = {"genp", "inet", "cert", "keys", "idnt"};
    const char *class_names[] = {"GenericPassword", "InternetPassword", "Certificate", "Key", "Identity"};

    /* Protection domains */
    const char *pdmns[] = {"ak", "ck", "dk", "aku", "cku", "dku", "akpu"};
    const char *pdmn_names[] = {"Always", "AfterFirstUnlock", "Always(ThisDeviceOnly)",
                                 "WhenUnlocked", "AfterFirstUnlock(ThisDevice)",
                                 "Always(ThisDevice)", "WhenPasscodeSet"};

    /* Op 0 = SecItemCopyMatching */
    printf("  --- Op 0 (SecItemCopyMatching) ---\n\n");
    for (int ci = 0; ci < 5; ci++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 0);

        xpc_object_t q = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(q, "class", classes[ci]);
        xpc_dictionary_set_bool(q, "r_Attributes", true);
        xpc_dictionary_set_string(q, "m_Limit", "m_LimitAll");
        xpc_dictionary_set_value(msg, "query", q);

        char desc[128];
        snprintf(desc, sizeof(desc), "CopyMatching class=%s (%s)", classes[ci], class_names[ci]);
        reply_summary_t r = send_and_analyze(svc, msg, 1, desc);

        if (r.crashed) printf("    *** CRASHED ***\n");
        else if (r.nkeys == 0) printf("    EMPTY (no matching items)\n");
        printf("\n");
        xpc_release(msg);
        usleep(20000);
    }

    /* Also try with access group wildcard */
    printf("  --- Op 0 with agrp=* (all access groups) ---\n\n");
    for (int ci = 0; ci < 3; ci++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 0);

        xpc_object_t q = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(q, "class", classes[ci]);
        xpc_dictionary_set_bool(q, "r_Attributes", true);
        xpc_dictionary_set_string(q, "m_Limit", "m_LimitAll");
        xpc_dictionary_set_string(q, "agrp", "*"); /* wildcard access group */
        xpc_dictionary_set_value(msg, "query", q);

        char desc[128];
        snprintf(desc, sizeof(desc), "CopyMatching class=%s agrp=*", classes[ci]);
        reply_summary_t r = send_and_analyze(svc, msg, 1, desc);

        if (r.nkeys == 0) printf("    EMPTY\n");
        printf("\n");
        xpc_release(msg);
        usleep(20000);
    }

    /* Try with return-data to get actual password/key data */
    printf("  --- Op 0 with r_Data=true (return data) ---\n\n");
    for (int ci = 0; ci < 2; ci++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 0);

        xpc_object_t q = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(q, "class", classes[ci]);
        xpc_dictionary_set_bool(q, "r_Data", true);
        xpc_dictionary_set_bool(q, "r_Attributes", true);
        xpc_dictionary_set_string(q, "m_Limit", "m_LimitAll");
        xpc_dictionary_set_value(msg, "query", q);

        char desc[128];
        snprintf(desc, sizeof(desc), "CopyMatching class=%s r_Data=true", classes[ci]);
        reply_summary_t r = send_and_analyze(svc, msg, 1, desc);
        printf("\n");
        xpc_release(msg);
        usleep(20000);
    }

    /* Op 3 = SecItemDelete — test if we can delete items */
    printf("  --- Op 3 (SecItemDelete) — SAFETY: uses non-existent label ---\n\n");
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 3);

        xpc_object_t q = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(q, "class", "genp");
        xpc_dictionary_set_string(q, "labl", "__SECURITYD_PROBE_NONEXISTENT__");
        xpc_dictionary_set_value(msg, "query", q);

        reply_summary_t r = send_and_analyze(svc, msg, 1, "Delete genp with fake label");
        printf("\n");
        xpc_release(msg);
    }
}

/*
 * Test 3: Extended operation sweep (51-200)
 */
static void sweep_extended_ops(void) {
    printf("\n╔══════════════════════════════════════════════════════════════╗\n");
    printf("║  TEST 3: Extended Operation Sweep (51-200)                  ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n\n");

    const char *svc = "com.apple.securityd.xpc";

    for (uint64_t op = 51; op <= 200; op++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", op);

        reply_summary_t r = send_and_analyze(svc, msg, 0, NULL);

        if (r.crashed) {
            printf("  [op %3llu] *** CRASHED ***\n", op);
        } else if (r.timed_out) {
            /* Skip timeouts silently — they mean "no handler" */
        } else if (r.nkeys > 0) {
            printf("  [op %3llu] REPLY(%d keys)", op, r.nkeys);
            if (r.has_error) printf(" error=%lld", r.error_val);
            if (r.has_status) printf(" +status");
            printf("\n");
            /* Re-send with verbose for interesting ops */
            xpc_object_t msg2 = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_uint64(msg2, "operation", op);
            char desc[64];
            snprintf(desc, sizeof(desc), "op %llu detail", op);
            send_and_analyze(svc, msg2, 1, desc);
            xpc_release(msg2);
        } else {
            printf("  [op %3llu] EMPTY_SUCCESS\n", op);
        }

        xpc_release(msg);
        usleep(10000);
    }
}

/*
 * Test 4: Connection state side-channel
 */
static void test_connection_state(void) {
    printf("\n╔══════════════════════════════════════════════════════════════╗\n");
    printf("║  TEST 4: Connection State Side-Channel                      ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n\n");

    const char *svc = "com.apple.securityd.xpc";

    /* Send op 9 (entitlement-gated) 5 times on same connection to see
     * if connection# and request# increment */
    printf("  Sending op 9 (keychain_backup) 5 times on same connection...\n\n");

    xpc_connection_t conn = xpc_connection_create_mach_service(svc, NULL, 0);
    if (!conn) { printf("  FAILED\n"); return; }
    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
    xpc_connection_resume(conn);

    for (int i = 0; i < 5; i++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 9);

        dispatch_semaphore_t sem = dispatch_semaphore_create(0);
        __block int attempt = i;

        xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
            ^(xpc_object_t reply) {
                printf("    [attempt %d] ", attempt);
                if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
                    xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
                        if (xpc_get_type(value) == XPC_TYPE_DATA) {
                            size_t len = xpc_data_get_length(value);
                            const uint8_t *bytes = xpc_data_get_bytes_ptr(value);
                            char text[256] = {0};
                            int tpos = 0;
                            for (size_t j = 0; j < len && tpos < 250; j++) {
                                if (bytes[j] >= 0x20 && bytes[j] < 0x7f)
                                    text[tpos++] = bytes[j];
                            }
                            printf("%s=\"%s\" ", key, text);
                        } else if (xpc_get_type(value) == XPC_TYPE_INT64) {
                            printf("%s=%lld ", key, xpc_int64_get_value(value));
                        }
                        return true;
                    });
                }
                printf("\n");
                dispatch_semaphore_signal(sem);
            });

        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
        xpc_release(msg);
        usleep(50000);
    }

    /* Now test with a NEW connection to see if conn# increments */
    printf("\n  Sending op 9 on NEW connection...\n");
    xpc_connection_cancel(conn);

    xpc_connection_t conn2 = xpc_connection_create_mach_service(svc, NULL, 0);
    xpc_connection_set_event_handler(conn2, ^(xpc_object_t event) {});
    xpc_connection_resume(conn2);

    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_uint64(msg, "operation", 9);
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    xpc_connection_send_message_with_reply(conn2, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t reply) {
            printf("    [new conn] ");
            if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
                xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
                    if (xpc_get_type(value) == XPC_TYPE_DATA) {
                        size_t len = xpc_data_get_length(value);
                        const uint8_t *bytes = xpc_data_get_bytes_ptr(value);
                        char text[256] = {0};
                        int tpos = 0;
                        for (size_t j = 0; j < len && tpos < 250; j++) {
                            if (bytes[j] >= 0x20 && bytes[j] < 0x7f)
                                text[tpos++] = bytes[j];
                        }
                        printf("%s=\"%s\" ", key, text);
                    } else if (xpc_get_type(value) == XPC_TYPE_INT64) {
                        printf("%s=%lld ", key, xpc_int64_get_value(value));
                    }
                    return true;
                });
            }
            printf("\n");
            dispatch_semaphore_signal(sem);
        });

    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
    xpc_release(msg);
    xpc_connection_cancel(conn2);
}

int main(int argc, char **argv) {
    printf("╔══════════════════════════════════════════════════════════════╗\n");
    printf("║  securityd Deep Probe — Phase 10.1                         ║\n");
    printf("║  MacBook Air M5 (T8142), macOS 26.3.1                      ║\n");
    printf("║  Authorized security research                               ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n");
    printf("PID: %d\n", getpid());

    int mode = 0;
    if (argc > 1) {
        if (strcmp(argv[1], "keys") == 0) mode = 1;
        else if (strcmp(argv[1], "secitem") == 0) mode = 2;
        else if (strcmp(argv[1], "sweep") == 0) mode = 3;
        else if (strcmp(argv[1], "state") == 0) mode = 4;
        else if (strcmp(argv[1], "all") == 0) mode = 0;
    }

    if (mode == 0 || mode == 1) probe_unauth_ops_with_keys();
    if (mode == 0 || mode == 2) test_secitem_queries();
    if (mode == 0 || mode == 3) sweep_extended_ops();
    if (mode == 0 || mode == 4) test_connection_state();

    printf("\n=== Deep probe complete ===\n");
    return 0;
}
