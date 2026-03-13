/*
 * securityd_targeted.c — Targeted probes for interesting securityd operations
 *
 * Tests:
 * 1. Security.framework SecItemCopyMatching (proper plist encoding)
 * 2. Op 94 deep probe (returns system-keychain/network-extension flags)
 * 3. Op 105 with "cfarray" key
 * 4. Ops 107-108 with "peer-info" key
 * 5. Op 90 deep probe (returns status)
 *
 * Authorized security research tool — MacBook Air M5 (T8142)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dispatch/dispatch.h>
#include <xpc/xpc.h>
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>

static void hexdump(const uint8_t *data, size_t len, int max) {
    if ((int)len > max) len = max;
    for (size_t i = 0; i < len; i += 16) {
        printf("    %04zx: ", i);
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

static void print_reply(xpc_object_t reply, int depth) {
    if (!reply || xpc_get_type(reply) != XPC_TYPE_DICTIONARY) return;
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
            print_reply(value, depth + 1);
            for (int i = 0; i < depth; i++) printf("  ");
            printf("}\n");
        } else if (vt == XPC_TYPE_ARRAY) {
            size_t cnt = xpc_array_get_count(value);
            printf("[ %zu items ]\n", cnt);
        } else {
            char *d = xpc_copy_description(value);
            printf("%s\n", d ? d : "?");
            if (d) free(d);
        }
        return true;
    });
}

static xpc_object_t send_xpc(const char *svc, xpc_object_t msg) {
    __block xpc_object_t result = NULL;
    xpc_connection_t conn = xpc_connection_create_mach_service(svc, NULL, 0);
    if (!conn) return NULL;
    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
    xpc_connection_resume(conn);

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t reply) {
            if (reply && xpc_get_type(reply) == XPC_TYPE_DICTIONARY)
                result = xpc_retain(reply);
            dispatch_semaphore_signal(sem);
        });
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    xpc_connection_cancel(conn);
    return result;
}

/*
 * Test 1: Security.framework SecItemCopyMatching (proper plist encoding)
 */
static void test_secitem_framework(void) {
    printf("\n=== TEST 1: Security.framework SecItemCopyMatching ===\n\n");

    struct { const char *name; CFStringRef kclass; } classes[] = {
        {"GenericPassword", kSecClassGenericPassword},
        {"InternetPassword", kSecClassInternetPassword},
        {"Certificate", kSecClassCertificate},
        {"Key", kSecClassKey},
        {"Identity", kSecClassIdentity},
    };

    for (int i = 0; i < 5; i++) {
        CFMutableDictionaryRef query = CFDictionaryCreateMutable(NULL, 0,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFDictionarySetValue(query, kSecClass, classes[i].kclass);
        CFDictionarySetValue(query, kSecReturnAttributes, kCFBooleanTrue);
        CFDictionarySetValue(query, kSecMatchLimit, kSecMatchLimitAll);

        CFArrayRef results = NULL;
        OSStatus status = SecItemCopyMatching(query, (CFTypeRef *)&results);

        printf("  %s: status=%d", classes[i].name, (int)status);
        if (status == errSecSuccess && results) {
            CFIndex count = CFArrayGetCount(results);
            printf(" — %ld items found!\n", count);

            /* Print first 3 items */
            for (CFIndex j = 0; j < count && j < 3; j++) {
                CFDictionaryRef item = CFArrayGetValueAtIndex(results, j);
                printf("    [%ld] ", j);

                /* Extract common attributes */
                CFStringRef label = CFDictionaryGetValue(item, kSecAttrLabel);
                CFStringRef acct = CFDictionaryGetValue(item, kSecAttrAccount);
                CFStringRef svc = CFDictionaryGetValue(item, kSecAttrService);
                CFStringRef agrp = CFDictionaryGetValue(item, kSecAttrAccessGroup);

                char buf[256];
                if (label && CFStringGetCString(label, buf, sizeof(buf), kCFStringEncodingUTF8))
                    printf("label=\"%.60s\" ", buf);
                if (acct && CFStringGetCString(acct, buf, sizeof(buf), kCFStringEncodingUTF8))
                    printf("acct=\"%.40s\" ", buf);
                if (svc && CFStringGetCString(svc, buf, sizeof(buf), kCFStringEncodingUTF8))
                    printf("svc=\"%.40s\" ", buf);
                if (agrp && CFStringGetCString(agrp, buf, sizeof(buf), kCFStringEncodingUTF8))
                    printf("agrp=\"%.40s\" ", buf);
                printf("\n");
            }
            if (count > 3) printf("    ... and %ld more\n", count - 3);
            CFRelease(results);
        } else if (status == errSecItemNotFound) {
            printf(" — no items (expected: our process has no keychain items)\n");
        } else {
            printf(" — error: %d\n", (int)status);
        }
        CFRelease(query);
    }
}

/*
 * Test 2: Op 94 deep probe — returns system-keychain/network-extension flags
 */
static void test_op94(void) {
    printf("\n=== TEST 2: Op 94 (Capability Query) ===\n\n");
    const char *svc = "com.apple.securityd.xpc";

    /* Try with no extra keys */
    printf("  Op 94 (empty):\n");
    xpc_object_t m1 = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_uint64(m1, "operation", 94);
    xpc_object_t r1 = send_xpc(svc, m1);
    if (r1) { print_reply(r1, 2); xpc_release(r1); }
    xpc_release(m1);

    /* Try with domain keys */
    const char *domains[] = {"user", "system", "common", "dynamic"};
    for (int i = 0; i < 4; i++) {
        printf("\n  Op 94 (domain=%s):\n", domains[i]);
        xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(m, "operation", 94);
        xpc_dictionary_set_string(m, "domain", domains[i]);
        xpc_object_t r = send_xpc(svc, m);
        if (r) { print_reply(r, 2); xpc_release(r); }
        xpc_release(m);
    }

    /* Try on systemkeychain service */
    printf("\n  Op 94 on securityd.systemkeychain:\n");
    xpc_object_t m2 = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_uint64(m2, "operation", 94);
    xpc_object_t r2 = send_xpc("com.apple.securityd.systemkeychain", m2);
    if (r2) { print_reply(r2, 2); xpc_release(r2); }
    xpc_release(m2);
}

/*
 * Test 3: Op 105 with "cfarray" key, ops 107-108 with "peer-info"
 */
static void test_input_key_ops(void) {
    printf("\n=== TEST 3: Operations with Expected Input Keys ===\n\n");
    const char *svc = "com.apple.securityd.xpc";

    /* Op 105: expects "cfarray" */
    printf("  Op 105 with cfarray=[]:\n");
    {
        xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(m, "operation", 105);
        xpc_object_t arr = xpc_array_create(NULL, 0);
        xpc_dictionary_set_value(m, "cfarray", arr);
        xpc_object_t r = send_xpc(svc, m);
        if (r) { print_reply(r, 2); xpc_release(r); }
        xpc_release(m);
    }

    printf("\n  Op 105 with cfarray=[\"test\"]:\n");
    {
        xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(m, "operation", 105);
        xpc_object_t arr = xpc_array_create(NULL, 0);
        xpc_array_set_string(arr, XPC_ARRAY_APPEND, "test");
        xpc_dictionary_set_value(m, "cfarray", arr);
        xpc_object_t r = send_xpc(svc, m);
        if (r) { print_reply(r, 2); xpc_release(r); }
        xpc_release(m);
    }

    /* Op 105 with cfarray as data (binary plist) */
    printf("\n  Op 105 with cfarray as xpc_data (empty array plist):\n");
    {
        xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(m, "operation", 105);
        /* Binary plist for empty CFArray */
        uint8_t empty_arr_plist[] = {
            0x62, 0x70, 0x6c, 0x69, 0x73, 0x74, 0x30, 0x30, /* bplist00 */
            0xa0, /* empty array */
            0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
            0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x09
        };
        xpc_dictionary_set_data(m, "cfarray", empty_arr_plist, sizeof(empty_arr_plist));
        xpc_object_t r = send_xpc(svc, m);
        if (r) { print_reply(r, 2); xpc_release(r); }
        xpc_release(m);
    }

    /* Op 107: expects "peer-info" */
    printf("\n  Op 107 with peer-info=<empty data>:\n");
    {
        xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(m, "operation", 107);
        uint8_t empty[1] = {0};
        xpc_dictionary_set_data(m, "peer-info", empty, 1);
        xpc_object_t r = send_xpc(svc, m);
        if (r) { print_reply(r, 2); xpc_release(r); }
        xpc_release(m);
    }

    printf("\n  Op 108 with peer-info=<empty data>:\n");
    {
        xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(m, "operation", 108);
        uint8_t empty[1] = {0};
        xpc_dictionary_set_data(m, "peer-info", empty, 1);
        xpc_object_t r = send_xpc(svc, m);
        if (r) { print_reply(r, 2); xpc_release(r); }
        xpc_release(m);
    }
}

/*
 * Test 4: Op 90 and other status-returning ops deep probe
 */
static void test_status_ops(void) {
    printf("\n=== TEST 4: Status-Returning Operations Deep Probe ===\n\n");
    const char *svc = "com.apple.securityd.xpc";

    uint64_t status_ops[] = {7, 18, 22, 29, 31, 90, 92, 94, 103, 110};
    for (int i = 0; i < 10; i++) {
        printf("  Op %llu:\n", status_ops[i]);
        xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(m, "operation", status_ops[i]);
        xpc_object_t r = send_xpc(svc, m);
        if (r) { print_reply(r, 2); xpc_release(r); }
        else printf("    (no reply)\n");
        xpc_release(m);
    }
}

int main(void) {
    printf("=== securityd Targeted Deep Probe ===\n");
    printf("MacBook Air M5 (T8142), macOS 26.3.1\n");
    printf("PID: %d\n", getpid());

    test_secitem_framework();
    test_op94();
    test_input_key_ops();
    test_status_ops();

    printf("\n=== Complete ===\n");
    return 0;
}
