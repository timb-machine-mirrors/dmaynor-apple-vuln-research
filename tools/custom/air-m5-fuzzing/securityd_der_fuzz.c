/*
 * securityd_der_fuzz.c — DER decoder fuzzer targeting securityd ops 107-108
 *
 * Ops 107-108 accept "peer-info" as DER-encoded SOSPeerInfo data.
 * The CFDER decoder is reached from unprivileged with no entitlement check.
 * DER/ASN.1 parsers are historically rich sources of memory corruption bugs.
 *
 * Strategy:
 * 1. Well-formed DER SEQUENCE wrapping various payloads
 * 2. Truncated DER at various points
 * 3. Oversized length fields (integer overflow)
 * 4. Deeply nested structures (stack overflow)
 * 5. Invalid tag bytes
 * 6. Zero-length elements
 * 7. Length-value mismatches
 * 8. Huge allocation triggers (length says gigabytes)
 * 9. Negative-length encoding (high bit in short form)
 * 10. Realistic SOSPeerInfo skeleton with fuzzed fields
 *
 * Authorized security research — MacBook Air M5 (T8142)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <dispatch/dispatch.h>
#include <xpc/xpc.h>

/* --- XPC helpers --- */

static xpc_object_t send_xpc_timeout(const char *svc, xpc_object_t msg, int timeout_ms) {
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
    long rc = dispatch_semaphore_wait(sem,
        dispatch_time(DISPATCH_TIME_NOW, (int64_t)timeout_ms * NSEC_PER_MSEC));
    if (rc != 0) {
        /* timeout */
        xpc_connection_cancel(conn);
        return NULL;
    }
    xpc_connection_cancel(conn);
    return result;
}

/* Extract error info from reply */
typedef struct {
    int64_t error_code;
    char error_domain[128];
    char error_desc[256];
    int has_error;
    int has_status;
    int64_t status;
    int timed_out;
} fuzz_result_t;

static fuzz_result_t parse_reply(xpc_object_t reply) {
    __block fuzz_result_t res = {0};
    if (!reply) {
        res.timed_out = 1;
        return res;
    }

    xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
        xpc_type_t vt = xpc_get_type(value);
        if (strcmp(key, "error") == 0 && vt == XPC_TYPE_DICTIONARY) {
            res.has_error = 1;
            xpc_object_t code = xpc_dictionary_get_value(value, "code");
            if (code && xpc_get_type(code) == XPC_TYPE_INT64)
                res.error_code = xpc_int64_get_value(code);
            const char *dom = xpc_dictionary_get_string(value, "domain");
            if (dom) strncpy(res.error_domain, dom, sizeof(res.error_domain) - 1);
            const char *desc = xpc_dictionary_get_string(value, "description");
            if (desc) strncpy(res.error_desc, desc, sizeof(res.error_desc) - 1);
        } else if (strcmp(key, "status") == 0) {
            res.has_status = 1;
            if (vt == XPC_TYPE_INT64) res.status = xpc_int64_get_value(value);
            else if (vt == XPC_TYPE_BOOL) res.status = xpc_bool_get_value(value) ? 1 : 0;
        }
        return true;
    });
    return res;
}

/* --- DER test case generators --- */

/* Helper: build DER length encoding */
static size_t der_encode_length(uint8_t *buf, size_t len) {
    if (len < 0x80) {
        buf[0] = (uint8_t)len;
        return 1;
    } else if (len < 0x100) {
        buf[0] = 0x81;
        buf[1] = (uint8_t)len;
        return 2;
    } else if (len < 0x10000) {
        buf[0] = 0x82;
        buf[1] = (uint8_t)(len >> 8);
        buf[2] = (uint8_t)len;
        return 3;
    } else if (len < 0x1000000) {
        buf[0] = 0x83;
        buf[1] = (uint8_t)(len >> 16);
        buf[2] = (uint8_t)(len >> 8);
        buf[3] = (uint8_t)len;
        return 4;
    } else {
        buf[0] = 0x84;
        buf[1] = (uint8_t)(len >> 24);
        buf[2] = (uint8_t)(len >> 16);
        buf[3] = (uint8_t)(len >> 8);
        buf[4] = (uint8_t)len;
        return 5;
    }
}

/* Helper: wrap payload in DER SEQUENCE */
static size_t der_wrap_sequence(uint8_t *out, const uint8_t *payload, size_t plen) {
    out[0] = 0x30; /* SEQUENCE */
    size_t llen = der_encode_length(out + 1, plen);
    memcpy(out + 1 + llen, payload, plen);
    return 1 + llen + plen;
}

#define MAX_CASE_SIZE 65536
#define MAX_CASES 512

typedef struct {
    uint8_t data[MAX_CASE_SIZE];
    size_t len;
    char desc[128];
} test_case_t;

static test_case_t cases[MAX_CASES];
static int num_cases = 0;

static void add_case(const char *desc, const uint8_t *data, size_t len) {
    if (num_cases >= MAX_CASES || len > MAX_CASE_SIZE) return;
    test_case_t *tc = &cases[num_cases++];
    memcpy(tc->data, data, len);
    tc->len = len;
    strncpy(tc->desc, desc, sizeof(tc->desc) - 1);
}

static void generate_cases(void) {
    uint8_t buf[MAX_CASE_SIZE];
    uint8_t payload[MAX_CASE_SIZE];

    /* === Category 1: Empty/minimal inputs === */
    add_case("empty", (uint8_t[]){}, 0);
    add_case("single-zero", (uint8_t[]){0x00}, 1);
    add_case("single-0xff", (uint8_t[]){0xff}, 1);

    /* === Category 2: Valid DER structure, empty content === */
    /* Empty SEQUENCE */
    add_case("empty-SEQUENCE", (uint8_t[]){0x30, 0x00}, 2);
    /* Empty SET */
    add_case("empty-SET", (uint8_t[]){0x31, 0x00}, 2);
    /* Empty OCTET STRING */
    add_case("empty-OCTET-STRING", (uint8_t[]){0x04, 0x00}, 2);
    /* Empty BIT STRING */
    add_case("empty-BIT-STRING", (uint8_t[]){0x03, 0x01, 0x00}, 3);
    /* Empty UTF8String */
    add_case("empty-UTF8String", (uint8_t[]){0x0c, 0x00}, 2);
    /* NULL */
    add_case("NULL", (uint8_t[]){0x05, 0x00}, 2);
    /* BOOLEAN TRUE */
    add_case("BOOLEAN-TRUE", (uint8_t[]){0x01, 0x01, 0xff}, 3);
    /* INTEGER 0 */
    add_case("INTEGER-0", (uint8_t[]){0x02, 0x01, 0x00}, 3);

    /* === Category 3: Truncated DER === */
    /* SEQUENCE with length but no content */
    add_case("truncated-SEQ-no-content", (uint8_t[]){0x30, 0x10}, 2);
    /* SEQUENCE with partial content */
    add_case("truncated-SEQ-partial", (uint8_t[]){0x30, 0x10, 0x02, 0x01}, 4);
    /* Length byte says long form, then EOF */
    add_case("truncated-long-length", (uint8_t[]){0x30, 0x82}, 2);
    add_case("truncated-long-length-partial", (uint8_t[]){0x30, 0x82, 0x01}, 3);
    /* Tag byte only */
    for (uint8_t tag = 0; tag <= 0x1f; tag++) {
        char desc[64];
        snprintf(desc, sizeof(desc), "tag-only-0x%02x", tag);
        add_case(desc, &tag, 1);
    }

    /* === Category 4: Oversized length fields === */
    /* SEQUENCE claiming 0x7fffffff bytes */
    add_case("huge-len-SEQ-7fff",
        (uint8_t[]){0x30, 0x84, 0x7f, 0xff, 0xff, 0xff, 0x02, 0x01, 0x00}, 9);
    /* SEQUENCE claiming 0xffffffff bytes */
    add_case("huge-len-SEQ-ffff",
        (uint8_t[]){0x30, 0x84, 0xff, 0xff, 0xff, 0xff, 0x02, 0x01, 0x00}, 9);
    /* OCTET STRING claiming 1GB */
    add_case("huge-len-OCTET-1GB",
        (uint8_t[]){0x04, 0x84, 0x40, 0x00, 0x00, 0x00}, 6);
    /* 5-byte length encoding claiming 0 */
    add_case("long-form-zero-len",
        (uint8_t[]){0x30, 0x84, 0x00, 0x00, 0x00, 0x00}, 6);
    /* Indefinite length (BER, not valid DER) */
    add_case("indefinite-length",
        (uint8_t[]){0x30, 0x80, 0x02, 0x01, 0x00, 0x00, 0x00}, 7);

    /* === Category 5: Deeply nested structures === */
    /* 100 nested SEQUENCEs */
    {
        size_t pos = 0;
        for (int i = 0; i < 100 && pos < MAX_CASE_SIZE - 2; i++) {
            buf[pos++] = 0x30;
            buf[pos++] = (uint8_t)((100 - i) * 2); /* approximation */
        }
        /* innermost: INTEGER 0 */
        if (pos < MAX_CASE_SIZE - 3) {
            buf[pos++] = 0x02; buf[pos++] = 0x01; buf[pos++] = 0x00;
        }
        add_case("100-nested-SEQUENCE", buf, pos);
    }

    /* 500 nested SEQUENCEs (deep recursion) */
    {
        size_t pos = 0;
        for (int i = 0; i < 500 && pos < MAX_CASE_SIZE - 2; i++) {
            buf[pos++] = 0x30;
            buf[pos++] = 0x80; /* indefinite (will be malformed) */
        }
        add_case("500-nested-SEQ-indefinite", buf, pos);
    }

    /* === Category 6: Invalid tag bytes === */
    uint8_t invalid_tags[] = {0x1f, 0x3f, 0x5f, 0x7f, 0x9f, 0xbf, 0xdf, 0xff,
                              0x80, 0xc0, 0xe0, 0xa0, 0x60};
    for (size_t i = 0; i < sizeof(invalid_tags); i++) {
        char desc[64];
        snprintf(desc, sizeof(desc), "invalid-tag-0x%02x-with-data", invalid_tags[i]);
        uint8_t tc[] = {invalid_tags[i], 0x04, 0x41, 0x41, 0x41, 0x41};
        add_case(desc, tc, 6);
    }

    /* High-tag-number form */
    add_case("high-tag-number",
        (uint8_t[]){0x1f, 0x81, 0x00, 0x04, 0x41, 0x41, 0x41, 0x41}, 8);
    add_case("high-tag-huge",
        (uint8_t[]){0x1f, 0x87, 0xff, 0xff, 0xff, 0x7f, 0x01, 0x00}, 8);

    /* === Category 7: Length-value mismatches === */
    /* SEQUENCE says 5 bytes, but has 3 */
    add_case("len-gt-content",
        (uint8_t[]){0x30, 0x05, 0x02, 0x01, 0x00}, 5);
    /* SEQUENCE says 1 byte, but has 5 */
    add_case("len-lt-content",
        (uint8_t[]){0x30, 0x01, 0x02, 0x01, 0x00, 0x02, 0x01, 0x00}, 8);
    /* Inner element extends past outer */
    add_case("inner-extends-past-outer",
        (uint8_t[]){0x30, 0x03, 0x04, 0x10, 0x41}, 5);

    /* === Category 8: SOSPeerInfo skeleton (realistic) === */
    /*
     * SOSPeerInfo is: SEQUENCE {
     *   version: INTEGER,
     *   peerID: UTF8String,
     *   gestalt: SEQUENCE { ... },
     *   publicKey: OCTET STRING (DER-encoded public key),
     *   signature: OCTET STRING
     * }
     * We craft plausible skeletons with fuzzed fields.
     */

    /* Minimal skeleton: SEQ { INT(1), UTF8("test"), SEQ{}, OCTET(""), OCTET("") } */
    {
        uint8_t inner[] = {
            0x02, 0x01, 0x01,           /* INTEGER 1 (version) */
            0x0c, 0x04, 't','e','s','t',/* UTF8String "test" (peerID) */
            0x30, 0x00,                 /* SEQUENCE {} (gestalt) */
            0x04, 0x00,                 /* OCTET STRING empty (pubkey) */
            0x04, 0x00,                 /* OCTET STRING empty (signature) */
        };
        size_t slen = der_wrap_sequence(buf, inner, sizeof(inner));
        add_case("SOSPeerInfo-minimal-skeleton", buf, slen);
    }

    /* Skeleton with 256-byte "public key" (all zeros) */
    {
        uint8_t inner[512];
        size_t pos = 0;
        inner[pos++] = 0x02; inner[pos++] = 0x01; inner[pos++] = 0x02; /* version 2 */
        inner[pos++] = 0x0c; inner[pos++] = 0x08;
        memcpy(inner + pos, "deadbeef", 8); pos += 8; /* peerID */
        inner[pos++] = 0x30; inner[pos++] = 0x00; /* gestalt */
        /* 256-byte OCTET STRING (fake public key) */
        inner[pos++] = 0x04; inner[pos++] = 0x82; inner[pos++] = 0x01; inner[pos++] = 0x00;
        memset(inner + pos, 0x41, 256); pos += 256;
        inner[pos++] = 0x04; inner[pos++] = 0x00; /* empty signature */
        size_t slen = der_wrap_sequence(buf, inner, pos);
        add_case("SOSPeerInfo-fake-pubkey-256", buf, slen);
    }

    /* Skeleton with huge version number (8-byte integer) */
    {
        uint8_t inner[] = {
            0x02, 0x08, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, /* huge version */
            0x0c, 0x01, 'A',       /* peerID */
            0x30, 0x00,             /* gestalt */
            0x04, 0x01, 0x00,       /* pubkey */
            0x04, 0x01, 0x00,       /* sig */
        };
        size_t slen = der_wrap_sequence(buf, inner, sizeof(inner));
        add_case("SOSPeerInfo-huge-version", buf, slen);
    }

    /* Skeleton with negative version */
    {
        uint8_t inner[] = {
            0x02, 0x01, 0x80,       /* version = -128 */
            0x0c, 0x01, 'A',
            0x30, 0x00,
            0x04, 0x01, 0x00,
            0x04, 0x01, 0x00,
        };
        size_t slen = der_wrap_sequence(buf, inner, sizeof(inner));
        add_case("SOSPeerInfo-negative-version", buf, slen);
    }

    /* Skeleton with nested gestalt containing many entries */
    {
        uint8_t inner[4096];
        size_t pos = 0;
        inner[pos++] = 0x02; inner[pos++] = 0x01; inner[pos++] = 0x01;
        inner[pos++] = 0x0c; inner[pos++] = 0x04; memcpy(inner + pos, "fuzz", 4); pos += 4;
        /* Large gestalt with 50 key-value pairs */
        inner[pos++] = 0x30; /* SEQUENCE tag for gestalt */
        size_t gestalt_len_pos = pos;
        inner[pos++] = 0x82; pos += 2; /* 2-byte length placeholder */
        for (int i = 0; i < 50; i++) {
            /* SEQUENCE { UTF8String key, UTF8String value } */
            inner[pos++] = 0x30;
            inner[pos++] = 0x0c; /* 12 bytes */
            inner[pos++] = 0x0c; inner[pos++] = 0x04;
            snprintf((char *)inner + pos, 5, "k%03d", i); pos += 4;
            inner[pos++] = 0x0c; inner[pos++] = 0x04;
            snprintf((char *)inner + pos, 5, "v%03d", i); pos += 4;
        }
        /* Fix gestalt length */
        size_t glen = pos - gestalt_len_pos - 3;
        inner[gestalt_len_pos + 1] = (uint8_t)(glen >> 8);
        inner[gestalt_len_pos + 2] = (uint8_t)glen;

        inner[pos++] = 0x04; inner[pos++] = 0x01; inner[pos++] = 0x00;
        inner[pos++] = 0x04; inner[pos++] = 0x01; inner[pos++] = 0x00;
        size_t slen = der_wrap_sequence(buf, inner, pos);
        add_case("SOSPeerInfo-large-gestalt-50kv", buf, slen);
    }

    /* === Category 9: Constructed vs primitive confusion === */
    /* Constructed OCTET STRING (bit 5 set) */
    add_case("constructed-OCTET-STRING",
        (uint8_t[]){0x24, 0x06, 0x04, 0x02, 0x41, 0x42, 0x04, 0x00}, 8);
    /* Primitive SEQUENCE (bit 5 clear — invalid) */
    add_case("primitive-SEQUENCE",
        (uint8_t[]){0x10, 0x03, 0x02, 0x01, 0x00}, 5);
    /* Constructed INTEGER (invalid) */
    add_case("constructed-INTEGER",
        (uint8_t[]){0x22, 0x03, 0x02, 0x01, 0x00}, 5);

    /* === Category 10: Context-specific tags (IMPLICIT/EXPLICIT) === */
    for (int i = 0; i < 8; i++) {
        char desc[64];
        uint8_t tag_c = 0xa0 | i; /* context-specific, constructed */
        uint8_t tag_p = 0x80 | i; /* context-specific, primitive */
        uint8_t tc_c[] = {tag_c, 0x03, 0x02, 0x01, 0x00};
        uint8_t tc_p[] = {tag_p, 0x03, 0x41, 0x42, 0x43};
        snprintf(desc, sizeof(desc), "context-constructed-%d", i);
        add_case(desc, tc_c, 5);
        snprintf(desc, sizeof(desc), "context-primitive-%d", i);
        add_case(desc, tc_p, 5);
    }

    /* === Category 11: Repeated/duplicate fields === */
    {
        uint8_t inner[] = {
            0x02, 0x01, 0x01,  /* version 1 */
            0x02, 0x01, 0x02,  /* version 2 (duplicate!) */
            0x0c, 0x01, 'A',
            0x30, 0x00,
            0x04, 0x01, 0x00,
            0x04, 0x01, 0x00,
        };
        size_t slen = der_wrap_sequence(buf, inner, sizeof(inner));
        add_case("SOSPeerInfo-duplicate-version", buf, slen);
    }

    /* === Category 12: Random data at various sizes === */
    srand((unsigned)time(NULL));
    size_t rand_sizes[] = {16, 64, 256, 1024, 4096, 16384, 65535};
    for (size_t si = 0; si < sizeof(rand_sizes)/sizeof(rand_sizes[0]); si++) {
        size_t rlen = rand_sizes[si];
        if (rlen > MAX_CASE_SIZE) rlen = MAX_CASE_SIZE;
        for (size_t j = 0; j < rlen; j++)
            payload[j] = (uint8_t)(rand() & 0xff);
        char desc[64];
        snprintf(desc, sizeof(desc), "random-%zu-bytes", rlen);
        add_case(desc, payload, rlen);

        /* Also wrapped in SEQUENCE */
        if (rlen < MAX_CASE_SIZE - 6) {
            size_t slen = der_wrap_sequence(buf, payload, rlen);
            snprintf(desc, sizeof(desc), "random-in-SEQ-%zu", rlen);
            add_case(desc, buf, slen);
        }
    }

    /* === Category 13: Specific CFDER edge cases === */
    /* ccder_decode_len with length = 0x80 (reserved in DER) */
    add_case("reserved-len-0x80",
        (uint8_t[]){0x30, 0x80}, 2);
    /* Length says 127 bytes, only 1 present */
    add_case("len-127-content-1",
        (uint8_t[]){0x30, 0x7f, 0x00}, 3);
    /* Multi-byte length says 0 (non-minimal) */
    add_case("non-minimal-len-81-00",
        (uint8_t[]){0x30, 0x81, 0x00}, 3);
    add_case("non-minimal-len-82-0000",
        (uint8_t[]){0x30, 0x82, 0x00, 0x00}, 4);
    /* 127 zero bytes */
    {
        memset(buf, 0, 129);
        buf[0] = 0x30; buf[1] = 0x7f;
        add_case("SEQ-127-zeros", buf, 129);
    }

    /* === Category 14: OID-focused (parsers often have OID handling bugs) === */
    /* Valid OID: 1.2.840.113549.1.1.1 (RSA) */
    add_case("OID-RSA",
        (uint8_t[]){0x06, 0x09, 0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x01}, 11);
    /* OID with all-0x80 continuation bytes (never terminates) */
    add_case("OID-nonterminating",
        (uint8_t[]){0x06, 0x08, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80}, 10);
    /* OID with huge component */
    add_case("OID-huge-component",
        (uint8_t[]){0x06, 0x06, 0x2a, 0x87, 0xff, 0xff, 0xff, 0x7f}, 8);
    /* Zero-length OID */
    add_case("OID-empty", (uint8_t[]){0x06, 0x00}, 2);

    printf("[*] Generated %d test cases\n", num_cases);
}

/* === Main fuzzing loop === */

int main(int argc, char **argv) {
    printf("=== securityd DER Decoder Fuzzer ===\n");
    printf("Target: ops 107-108 (SOSPeerInfo DER parser)\n");
    printf("MacBook Air M5 (T8142), macOS 26.3.1\n");
    printf("PID: %d\n\n", getpid());

    int op = 107; /* default to op 107 */
    int timeout_ms = 3000;
    int verbose = 0;
    int only_interesting = 1;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--op") == 0 && i + 1 < argc)
            op = atoi(argv[++i]);
        else if (strcmp(argv[i], "--timeout") == 0 && i + 1 < argc)
            timeout_ms = atoi(argv[++i]);
        else if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0)
            verbose = 1;
        else if (strcmp(argv[i], "--all") == 0)
            only_interesting = 0;
        else if (strcmp(argv[i], "--both") == 0)
            op = 0; /* will test both 107 and 108 */
        else if (strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [--op 107|108] [--both] [--timeout ms] [-v] [--all]\n", argv[0]);
            printf("  --op N      Test only operation N (default: 107)\n");
            printf("  --both      Test both ops 107 and 108\n");
            printf("  --timeout   XPC reply timeout in ms (default: 3000)\n");
            printf("  -v          Verbose: print all replies\n");
            printf("  --all       Print all results (not just interesting ones)\n");
            return 0;
        }
    }

    generate_cases();

    const char *svc = "com.apple.securityd.xpc";
    int ops_to_test[2];
    int num_ops = 0;
    if (op == 0) {
        ops_to_test[0] = 107;
        ops_to_test[1] = 108;
        num_ops = 2;
    } else {
        ops_to_test[0] = op;
        num_ops = 1;
    }

    int crashes = 0, timeouts = 0, interesting = 0, tested = 0;
    /* Track baseline: what's the "normal" error for invalid DER? */
    char baseline_domain[128] = {0};
    int64_t baseline_code = 0;
    int baseline_set = 0;

    for (int oi = 0; oi < num_ops; oi++) {
        int cur_op = ops_to_test[oi];
        printf("\n=== Testing op %d with %d cases (timeout=%dms) ===\n\n", cur_op, num_cases, timeout_ms);

        for (int i = 0; i < num_cases; i++) {
            test_case_t *tc = &cases[i];
            tested++;

            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_uint64(msg, "operation", (uint64_t)cur_op);
            xpc_dictionary_set_data(msg, "peer-info", tc->data, tc->len);

            struct timespec t1, t2;
            clock_gettime(CLOCK_MONOTONIC, &t1);
            xpc_object_t reply = send_xpc_timeout(svc, msg, timeout_ms);
            clock_gettime(CLOCK_MONOTONIC, &t2);

            double elapsed_ms = (t2.tv_sec - t1.tv_sec) * 1000.0 +
                               (t2.tv_nsec - t1.tv_nsec) / 1e6;

            fuzz_result_t res = parse_reply(reply);

            /* Determine if result is interesting */
            int is_interesting = 0;
            const char *tag = "NORMAL";

            if (res.timed_out) {
                is_interesting = 1;
                tag = "TIMEOUT";
                timeouts++;
            } else if (!baseline_set && res.has_error) {
                /* First error becomes baseline */
                strncpy(baseline_domain, res.error_domain, sizeof(baseline_domain) - 1);
                baseline_code = res.error_code;
                baseline_set = 1;
            } else if (res.has_error) {
                /* Different error domain or code from baseline */
                if (strcmp(res.error_domain, baseline_domain) != 0 || res.error_code != baseline_code) {
                    is_interesting = 1;
                    tag = "DIFF-ERROR";
                    interesting++;
                }
            } else if (!res.has_error && !res.has_status) {
                is_interesting = 1;
                tag = "NO-ERROR";
                interesting++;
            } else if (res.has_status && res.status != 0) {
                is_interesting = 1;
                tag = "STATUS-NONZERO";
                interesting++;
            }

            /* Hang detection: >2x timeout could mean kernel hang */
            if (elapsed_ms > timeout_ms * 0.8 && !res.timed_out) {
                is_interesting = 1;
                tag = "SLOW";
                interesting++;
            }

            /* Empty reply (securityd may have crashed) */
            if (!reply && !res.timed_out) {
                is_interesting = 1;
                tag = "NO-REPLY";
                crashes++;
            }

            if (verbose || is_interesting || !only_interesting) {
                printf("[%d/%d] op=%d %-40s len=%-5zu %7.1fms [%s]",
                    i + 1, num_cases, cur_op, tc->desc, tc->len, elapsed_ms, tag);
                if (res.has_error)
                    printf(" err=%lld dom=%s", res.error_code, res.error_domain);
                if (res.has_status)
                    printf(" status=%lld", res.status);
                if (res.error_desc[0])
                    printf(" desc=\"%.60s\"", res.error_desc);
                printf("\n");

                /* Print first 32 bytes of input for interesting cases */
                if (is_interesting && tc->len > 0) {
                    printf("  input[0:%zu]: ", tc->len < 32 ? tc->len : (size_t)32);
                    for (size_t j = 0; j < tc->len && j < 32; j++)
                        printf("%02x", tc->data[j]);
                    printf("\n");
                }
            }

            if (reply) xpc_release(reply);
            xpc_release(msg);

            /* Brief pause to avoid overwhelming securityd */
            usleep(1000);
        }
    }

    printf("\n=== Summary ===\n");
    printf("Tested:      %d cases\n", tested);
    printf("Timeouts:    %d\n", timeouts);
    printf("Crashes:     %d\n", crashes);
    printf("Interesting: %d (non-baseline responses)\n", interesting);
    if (baseline_set)
        printf("Baseline:    domain=%s code=%lld\n", baseline_domain, baseline_code);
    printf("\n");

    if (timeouts > 0)
        printf("!!! WARNING: %d timeouts — securityd may be hanging on some inputs !!!\n", timeouts);
    if (crashes > 0)
        printf("!!! WARNING: %d cases got no reply — securityd may have crashed !!!\n", crashes);
    if (interesting > 0)
        printf("!!! INTERESTING: %d cases produced non-baseline responses — investigate !!!\n", interesting);

    return (crashes > 0 || timeouts > 0) ? 1 : 0;
}
