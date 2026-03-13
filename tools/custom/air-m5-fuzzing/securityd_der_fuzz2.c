/*
 * securityd_der_fuzz2.c — Round 2 DER fuzzer: deep SOSPeerInfo structure probing
 *
 * Round 1 confirmed: ops 107-108 parse DER with 3 error levels (-6, -1, -2).
 * Round 2 strategy: craft valid DER prefixes to push deeper into the parser,
 * then fuzz individual fields to trigger bugs in deeper code paths.
 *
 * Focuses on:
 * 1. Valid plist+dict wrapper (SOSPeerInfo may be inside plist container)
 * 2. Correct SEQUENCE structure with fuzzed subfields
 * 3. Integer overflow in nested length calculations
 * 4. Malformed EC public key DER (SOSPeerInfo uses EC keys)
 * 5. Large string fields for heap corruption
 * 6. Apple-specific ccder extensions
 *
 * Authorized security research — MacBook Air M5 (T8142)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <dispatch/dispatch.h>
#include <xpc/xpc.h>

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
    if (rc != 0) { xpc_connection_cancel(conn); return NULL; }
    xpc_connection_cancel(conn);
    return result;
}

typedef struct {
    int64_t error_code;
    char error_domain[128];
    char error_desc[256];
    int has_error;
    int timed_out;
    int has_status;
} fuzz_result_t;

static fuzz_result_t parse_reply(xpc_object_t reply) {
    __block fuzz_result_t res = {0};
    if (!reply) { res.timed_out = 1; return res; }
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
        }
        return true;
    });
    return res;
}

/* DER construction helpers */
static size_t der_len(uint8_t *buf, size_t len) {
    if (len < 0x80) { buf[0] = (uint8_t)len; return 1; }
    if (len < 0x100) { buf[0] = 0x81; buf[1] = (uint8_t)len; return 2; }
    buf[0] = 0x82; buf[1] = (uint8_t)(len >> 8); buf[2] = (uint8_t)len; return 3;
}

static size_t der_int(uint8_t *buf, int64_t val) {
    buf[0] = 0x02;
    if (val >= 0 && val < 128) { buf[1] = 0x01; buf[2] = (uint8_t)val; return 3; }
    if (val >= -128 && val < 128) { buf[1] = 0x01; buf[2] = (uint8_t)(val & 0xff); return 3; }
    /* multi-byte */
    buf[1] = 0x04;
    buf[2] = (uint8_t)(val >> 24); buf[3] = (uint8_t)(val >> 16);
    buf[4] = (uint8_t)(val >> 8); buf[5] = (uint8_t)val;
    return 6;
}

static size_t der_utf8(uint8_t *buf, const char *str) {
    size_t slen = strlen(str);
    buf[0] = 0x0c;
    size_t llen = der_len(buf + 1, slen);
    memcpy(buf + 1 + llen, str, slen);
    return 1 + llen + slen;
}

static size_t der_octet(uint8_t *buf, const uint8_t *data, size_t dlen) {
    buf[0] = 0x04;
    size_t llen = der_len(buf + 1, dlen);
    if (data && dlen > 0) memcpy(buf + 1 + llen, data, dlen);
    return 1 + llen + dlen;
}

static size_t der_seq_wrap(uint8_t *buf, const uint8_t *content, size_t clen) {
    buf[0] = 0x30;
    size_t llen = der_len(buf + 1, clen);
    memcpy(buf + 1 + llen, content, clen);
    return 1 + llen + clen;
}

/* Build a SOSPeerInfo-like structure with control over each field */
static size_t build_sospeerinfo(uint8_t *out, int version, const char *peer_id,
    const uint8_t *gestalt, size_t gestalt_len,
    const uint8_t *pubkey, size_t pubkey_len,
    const uint8_t *sig, size_t sig_len) {
    uint8_t inner[65536];
    size_t pos = 0;

    pos += der_int(inner + pos, version);
    pos += der_utf8(inner + pos, peer_id);

    if (gestalt && gestalt_len > 0) {
        /* Already encoded gestalt */
        inner[pos++] = 0x30;
        size_t llen = der_len(inner + pos, gestalt_len);
        pos += llen;
        memcpy(inner + pos, gestalt, gestalt_len);
        pos += gestalt_len;
    } else {
        inner[pos++] = 0x30; inner[pos++] = 0x00;
    }

    pos += der_octet(inner + pos, pubkey, pubkey_len);
    pos += der_octet(inner + pos, sig, sig_len);

    return der_seq_wrap(out, inner, pos);
}

#define MAX_BUF 65536

typedef struct {
    uint8_t data[MAX_BUF];
    size_t len;
    char desc[128];
} tc_t;

#define MAX_TC 300
static tc_t tcs[MAX_TC];
static int ntc = 0;

static void tc_add(const char *desc, const uint8_t *d, size_t l) {
    if (ntc >= MAX_TC || l > MAX_BUF) return;
    tc_t *t = &tcs[ntc++];
    memcpy(t->data, d, l);
    t->len = l;
    strncpy(t->desc, desc, sizeof(t->desc) - 1);
}

static void generate(void) {
    uint8_t buf[MAX_BUF];
    size_t len;

    /* === 1. Minimal valid-ish SOSPeerInfo structures === */

    /* Version 1-5 with short peerID */
    for (int v = 0; v <= 5; v++) {
        char desc[64];
        snprintf(desc, sizeof(desc), "spi-v%d-minimal", v);
        len = build_sospeerinfo(buf, v, "AAAA", NULL, 0, NULL, 0, NULL, 0);
        tc_add(desc, buf, len);
    }

    /* === 2. peerID length variations === */
    {
        /* Empty peerID */
        len = build_sospeerinfo(buf, 1, "", NULL, 0, NULL, 0, NULL, 0);
        tc_add("spi-empty-peerid", buf, len);

        /* 1-byte peerID */
        len = build_sospeerinfo(buf, 1, "X", NULL, 0, NULL, 0, NULL, 0);
        tc_add("spi-1byte-peerid", buf, len);

        /* 255-byte peerID */
        char long_id[256];
        memset(long_id, 'P', 255); long_id[255] = '\0';
        len = build_sospeerinfo(buf, 1, long_id, NULL, 0, NULL, 0, NULL, 0);
        tc_add("spi-255byte-peerid", buf, len);

        /* 1000-byte peerID */
        char huge_id[1001];
        memset(huge_id, 'Q', 1000); huge_id[1000] = '\0';
        len = build_sospeerinfo(buf, 1, huge_id, NULL, 0, NULL, 0, NULL, 0);
        tc_add("spi-1000byte-peerid", buf, len);

        /* UUID-format peerID (realistic) */
        len = build_sospeerinfo(buf, 1, "550e8400-e29b-41d4-a716-446655440000",
            NULL, 0, NULL, 0, NULL, 0);
        tc_add("spi-uuid-peerid", buf, len);
    }

    /* === 3. Gestalt dictionary variations === */
    {
        /* Single key-value gestalt */
        uint8_t g1[32];
        size_t gp = 0;
        /* SEQUENCE { UTF8 "DeviceName", UTF8 "Test" } */
        uint8_t kv[32];
        size_t kvp = 0;
        kvp += der_utf8(kv + kvp, "DeviceName");
        kvp += der_utf8(kv + kvp, "TestDevice");
        gp = der_seq_wrap(g1, kv, kvp) - 2; /* remove outer SEQ tag+len, we add it in build */
        /* Actually let's just put the raw kv entries */
        len = build_sospeerinfo(buf, 1, "test-id", kv, kvp, NULL, 0, NULL, 0);
        tc_add("spi-gestalt-1kv", buf, len);

        /* Gestalt with special chars */
        uint8_t g2[64];
        size_t g2p = 0;
        g2p += der_utf8(g2 + g2p, "Model");
        g2p += der_utf8(g2 + g2p, "Mac17,5\x00\xff\xfe");
        len = build_sospeerinfo(buf, 1, "test", g2, g2p, NULL, 0, NULL, 0);
        tc_add("spi-gestalt-nullbyte", buf, len);
    }

    /* === 4. Public key variations (EC keys are 65 bytes uncompressed) === */
    {
        /* Valid-looking EC P-256 uncompressed public key (65 bytes: 04 || x || y) */
        uint8_t ec_key[65];
        ec_key[0] = 0x04; /* uncompressed point */
        memset(ec_key + 1, 0xAA, 32); /* fake x */
        memset(ec_key + 33, 0xBB, 32); /* fake y */
        len = build_sospeerinfo(buf, 1, "test-key", NULL, 0, ec_key, 65, NULL, 0);
        tc_add("spi-ec-pubkey-65b", buf, len);

        /* Compressed EC key (33 bytes) */
        uint8_t ec_comp[33];
        ec_comp[0] = 0x02;
        memset(ec_comp + 1, 0xCC, 32);
        len = build_sospeerinfo(buf, 1, "test-comp", NULL, 0, ec_comp, 33, NULL, 0);
        tc_add("spi-ec-pubkey-compressed", buf, len);

        /* DER-encoded SubjectPublicKeyInfo wrapping EC key */
        uint8_t spki[128];
        size_t sp = 0;
        /* SEQUENCE { SEQUENCE { OID ecPublicKey, OID P-256 }, BIT STRING { key } } */
        uint8_t alg_inner[] = {
            0x06, 0x07, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01, /* OID 1.2.840.10045.2.1 */
            0x06, 0x08, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07 /* OID P-256 */
        };
        uint8_t alg_seq[32];
        size_t alg_len = der_seq_wrap(alg_seq, alg_inner, sizeof(alg_inner));

        /* BIT STRING: 0x00 padding + 0x04 uncompressed + 64 bytes */
        uint8_t bitstr[69];
        bitstr[0] = 0x03; /* BIT STRING tag */
        bitstr[1] = 0x42; /* 66 bytes */
        bitstr[2] = 0x00; /* 0 unused bits */
        bitstr[3] = 0x04; /* uncompressed */
        memset(bitstr + 4, 0xDD, 64);

        uint8_t spki_inner[128];
        memcpy(spki_inner, alg_seq, alg_len);
        memcpy(spki_inner + alg_len, bitstr, 68);
        sp = der_seq_wrap(spki, spki_inner, alg_len + 68);

        len = build_sospeerinfo(buf, 1, "test-spki", NULL, 0, spki, sp, NULL, 0);
        tc_add("spi-spki-ec-p256", buf, len);

        /* Oversized key (4096 bytes — malloc stress) */
        uint8_t *bigkey = calloc(4096, 1);
        bigkey[0] = 0x04;
        memset(bigkey + 1, 0xEE, 4095);
        len = build_sospeerinfo(buf, 1, "bigkey", NULL, 0, bigkey, 4096, NULL, 0);
        tc_add("spi-bigkey-4096", buf, len);
        free(bigkey);
    }

    /* === 5. Signature variations === */
    {
        /* ECDSA signature (DER-encoded: SEQ { INT r, INT s }) */
        uint8_t sig_inner[68];
        sig_inner[0] = 0x02; sig_inner[1] = 0x20; /* INT, 32 bytes */
        memset(sig_inner + 2, 0x11, 32);
        sig_inner[34] = 0x02; sig_inner[35] = 0x20;
        memset(sig_inner + 36, 0x22, 32);
        uint8_t sig[72];
        size_t siglen = der_seq_wrap(sig, sig_inner, 68);

        uint8_t ec_key[65];
        ec_key[0] = 0x04;
        memset(ec_key + 1, 0xAA, 64);

        len = build_sospeerinfo(buf, 1, "test-sig", NULL, 0, ec_key, 65, sig, siglen);
        tc_add("spi-full-ec-sig", buf, len);

        /* Signature with r=0 (edge case) */
        memset(sig_inner + 2, 0x00, 32);
        siglen = der_seq_wrap(sig, sig_inner, 68);
        len = build_sospeerinfo(buf, 1, "sig-r0", NULL, 0, ec_key, 65, sig, siglen);
        tc_add("spi-sig-r-zero", buf, len);
    }

    /* === 6. Double-wrapped (plist container hypothesis) === */
    {
        /* Maybe peer-info expects a binary plist wrapping the DER? Try: */
        uint8_t spi[256];
        size_t spi_len = build_sospeerinfo(spi, 1, "plist-wrap", NULL, 0, NULL, 0, NULL, 0);

        /* Wrap in another SEQUENCE (double-wrap) */
        uint8_t outer[512];
        size_t olen = der_seq_wrap(outer, spi, spi_len);
        tc_add("spi-double-wrapped", outer, olen);

        /* Wrap in OCTET STRING (might be how it's transported) */
        uint8_t octet_wrap[512];
        size_t owlen = der_octet(octet_wrap, spi, spi_len);
        tc_add("spi-octet-wrapped", octet_wrap, owlen);
    }

    /* === 7. Fields with context-specific tags (Apple extensions) === */
    {
        /* SOSPeerInfo might use [0] IMPLICIT, [1] EXPLICIT etc. for extensions */
        uint8_t inner[128];
        size_t pos = 0;
        pos += der_int(inner + pos, 2); /* version 2 */
        pos += der_utf8(inner + pos, "ctx-test");
        inner[pos++] = 0x30; inner[pos++] = 0x00; /* gestalt */
        inner[pos++] = 0x04; inner[pos++] = 0x00; /* pubkey */
        inner[pos++] = 0x04; inner[pos++] = 0x00; /* sig */
        /* Extra: context-specific [0] with data */
        inner[pos++] = 0xa0; inner[pos++] = 0x04;
        inner[pos++] = 0x02; inner[pos++] = 0x02; inner[pos++] = 0x01; inner[pos++] = 0x00;
        len = der_seq_wrap(buf, inner, pos);
        tc_add("spi-v2-with-ctx0", buf, len);

        /* [1] EXPLICIT with nested structure */
        pos = 0;
        pos += der_int(inner + pos, 2);
        pos += der_utf8(inner + pos, "ctx1-test");
        inner[pos++] = 0x30; inner[pos++] = 0x00;
        inner[pos++] = 0x04; inner[pos++] = 0x00;
        inner[pos++] = 0x04; inner[pos++] = 0x00;
        inner[pos++] = 0xa1; inner[pos++] = 0x06;
        inner[pos++] = 0x0c; inner[pos++] = 0x04; memcpy(inner + pos, "ext1", 4); pos += 4;
        len = der_seq_wrap(buf, inner, pos);
        tc_add("spi-v2-with-ctx1", buf, len);
    }

    /* === 8. Fuzz around length boundary (127/128/255/256) === */
    {
        size_t boundaries[] = {126, 127, 128, 129, 254, 255, 256, 257, 65534, 65535};
        for (int bi = 0; bi < 10; bi++) {
            size_t blen = boundaries[bi];
            if (blen > MAX_BUF - 256) continue;
            char desc[64];
            snprintf(desc, sizeof(desc), "spi-peerid-len-%zu", blen);
            char *long_id = calloc(blen + 1, 1);
            memset(long_id, 'A', blen);
            len = build_sospeerinfo(buf, 1, long_id, NULL, 0, NULL, 0, NULL, 0);
            tc_add(desc, buf, len);
            free(long_id);
        }
    }

    /* === 9. Missing fields (truncated SOSPeerInfo) === */
    {
        /* Just version */
        uint8_t inner[8];
        size_t pos = der_int(inner, 1);
        len = der_seq_wrap(buf, inner, pos);
        tc_add("spi-version-only", buf, len);

        /* Version + peerID, no gestalt/key/sig */
        pos = der_int(inner, 1);
        pos += der_utf8(inner + pos, "AB");
        len = der_seq_wrap(buf, inner, pos);
        tc_add("spi-version-peerid-only", buf, len);

        /* Version + peerID + gestalt, no key/sig */
        uint8_t inner2[32];
        pos = der_int(inner2, 1);
        pos += der_utf8(inner2 + pos, "AB");
        inner2[pos++] = 0x30; inner2[pos++] = 0x00;
        len = der_seq_wrap(buf, inner2, pos);
        tc_add("spi-no-key-no-sig", buf, len);

        /* Version + peerID + gestalt + key, no sig */
        uint8_t inner3[64];
        pos = der_int(inner3, 1);
        pos += der_utf8(inner3 + pos, "AB");
        inner3[pos++] = 0x30; inner3[pos++] = 0x00;
        pos += der_octet(inner3 + pos, (uint8_t[]){0x04, 0xAA, 0xBB}, 3);
        len = der_seq_wrap(buf, inner3, pos);
        tc_add("spi-no-sig", buf, len);
    }

    /* === 10. Type confusion in fields === */
    {
        /* peerID as INTEGER instead of UTF8String */
        uint8_t inner[32];
        size_t pos = 0;
        pos += der_int(inner + pos, 1);
        pos += der_int(inner + pos, 42); /* peerID should be UTF8String */
        inner[pos++] = 0x30; inner[pos++] = 0x00;
        inner[pos++] = 0x04; inner[pos++] = 0x00;
        inner[pos++] = 0x04; inner[pos++] = 0x00;
        len = der_seq_wrap(buf, inner, pos);
        tc_add("spi-peerid-as-integer", buf, len);

        /* version as UTF8String instead of INTEGER */
        pos = 0;
        pos += der_utf8(inner + pos, "1"); /* version should be INTEGER */
        pos += der_utf8(inner + pos, "AB");
        inner[pos++] = 0x30; inner[pos++] = 0x00;
        inner[pos++] = 0x04; inner[pos++] = 0x00;
        inner[pos++] = 0x04; inner[pos++] = 0x00;
        len = der_seq_wrap(buf, inner, pos);
        tc_add("spi-version-as-utf8", buf, len);

        /* gestalt as OCTET STRING instead of SEQUENCE */
        pos = 0;
        pos += der_int(inner + pos, 1);
        pos += der_utf8(inner + pos, "AB");
        pos += der_octet(inner + pos, (uint8_t[]){0x41}, 1); /* gestalt as OCTET */
        inner[pos++] = 0x04; inner[pos++] = 0x00;
        inner[pos++] = 0x04; inner[pos++] = 0x00;
        len = der_seq_wrap(buf, inner, pos);
        tc_add("spi-gestalt-as-octet", buf, len);

        /* pubkey as SEQUENCE instead of OCTET STRING */
        pos = 0;
        pos += der_int(inner + pos, 1);
        pos += der_utf8(inner + pos, "AB");
        inner[pos++] = 0x30; inner[pos++] = 0x00;
        inner[pos++] = 0x30; inner[pos++] = 0x00; /* pubkey as SEQUENCE */
        inner[pos++] = 0x04; inner[pos++] = 0x00;
        len = der_seq_wrap(buf, inner, pos);
        tc_add("spi-pubkey-as-sequence", buf, len);
    }

    /* === 11. Extra trailing data === */
    {
        uint8_t spi[128];
        size_t spi_len = build_sospeerinfo(spi, 1, "trail", NULL, 0, NULL, 0, NULL, 0);
        /* Append garbage after valid structure */
        memset(spi + spi_len, 0xDE, 32);
        tc_add("spi-trailing-garbage", spi, spi_len + 32);

        /* Append another valid SEQUENCE */
        uint8_t extra[] = {0x30, 0x03, 0x02, 0x01, 0x00};
        memcpy(spi + spi_len, extra, sizeof(extra));
        tc_add("spi-trailing-sequence", spi, spi_len + sizeof(extra));
    }

    /* === 12. Alternate key names === */
    /* Maybe the key isn't "peer-info" but something else? Test alternatives */
    /* This is handled in the main loop below */

    printf("[*] Generated %d test cases\n", ntc);
}

int main(int argc, char **argv) {
    printf("=== securityd DER Fuzzer Round 2 ===\n");
    printf("Target: ops 107-108 deep SOSPeerInfo structure probing\n");
    printf("MacBook Air M5 (T8142), macOS 26.3.1\n");
    printf("PID: %d\n\n", getpid());

    int timeout_ms = 5000;
    int verbose = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--timeout") == 0 && i + 1 < argc)
            timeout_ms = atoi(argv[++i]);
        else if (strcmp(argv[i], "-v") == 0) verbose = 1;
    }

    generate();

    const char *svc = "com.apple.securityd.xpc";
    int ops[] = {107, 108};

    /* Also test alternate key names on a few cases */
    const char *key_names[] = {"peer-info", "peerinfo", "peer_info", "application", "applicant",
                               "data", "cfdata", "cfobject"};
    int num_keys = sizeof(key_names) / sizeof(key_names[0]);

    int crashes = 0, timeouts = 0, interesting = 0, tested = 0;
    /* Track error code distribution */
    int err_counts[16] = {0};

    for (int oi = 0; oi < 2; oi++) {
        int op = ops[oi];
        printf("\n=== Op %d: %d test cases ===\n\n", op, ntc);

        for (int i = 0; i < ntc; i++) {
            tc_t *tc = &tcs[i];
            tested++;

            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_uint64(msg, "operation", (uint64_t)op);
            xpc_dictionary_set_data(msg, "peer-info", tc->data, tc->len);

            struct timespec t1, t2;
            clock_gettime(CLOCK_MONOTONIC, &t1);
            xpc_object_t reply = send_xpc_timeout(svc, msg, timeout_ms);
            clock_gettime(CLOCK_MONOTONIC, &t2);
            double elapsed = (t2.tv_sec - t1.tv_sec) * 1000.0 + (t2.tv_nsec - t1.tv_nsec) / 1e6;

            fuzz_result_t res = parse_reply(reply);

            /* Track error distribution */
            if (res.has_error && res.error_code >= -15 && res.error_code <= 0)
                err_counts[(int)(-res.error_code)]++;

            int is_interesting = 0;
            const char *tag = "";

            if (res.timed_out) { is_interesting = 1; tag = "TIMEOUT"; timeouts++; }
            else if (!reply) { is_interesting = 1; tag = "NO-REPLY"; crashes++; }
            else if (res.has_error && (res.error_code != -6 && res.error_code != -1 && res.error_code != -2)) {
                is_interesting = 1; tag = "NEW-ERROR"; interesting++;
            }
            else if (!res.has_error) { is_interesting = 1; tag = "SUCCESS?!"; interesting++; }
            else if (elapsed > 100) { is_interesting = 1; tag = "SLOW"; interesting++; }
            /* Also flag deeper parse errors (-1 means parsed further than -6) */
            else if (res.error_code == -1) tag = "PARSED-SEQ";
            else if (res.error_code == -2) tag = "PARSED-DEEP";

            if (verbose || is_interesting) {
                printf("[%d] op=%d %-35s len=%-5zu %6.1fms err=%lld [%s]",
                    i + 1, op, tc->desc, tc->len, elapsed, res.error_code, tag);
                if (res.error_desc[0]) printf(" \"%s\"", res.error_desc);
                printf("\n");
            }

            if (reply) xpc_release(reply);
            xpc_release(msg);
            usleep(500);
        }
    }

    /* Test alternate key names with a valid structure */
    printf("\n=== Testing alternate key names (op 107) ===\n\n");
    uint8_t test_spi[64];
    size_t test_len = build_sospeerinfo(test_spi, 1, "key-test", NULL, 0, NULL, 0, NULL, 0);
    for (int ki = 0; ki < num_keys; ki++) {
        tested++;
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 107);
        xpc_dictionary_set_data(msg, key_names[ki], test_spi, test_len);

        xpc_object_t reply = send_xpc_timeout(svc, msg, timeout_ms);
        fuzz_result_t res = parse_reply(reply);

        printf("  key=%-20s err=%lld dom=%s desc=\"%s\"\n",
            key_names[ki], res.error_code, res.error_domain, res.error_desc);

        if (reply) xpc_release(reply);
        xpc_release(msg);
    }

    printf("\n=== Error Code Distribution ===\n");
    for (int i = 0; i < 16; i++) {
        if (err_counts[i] > 0) printf("  -%d: %d times\n", i, err_counts[i]);
    }

    printf("\n=== Summary ===\n");
    printf("Tested:      %d\n", tested);
    printf("Timeouts:    %d\n", timeouts);
    printf("No-reply:    %d\n", crashes);
    printf("Interesting: %d (new error codes, success, slow)\n", interesting);

    if (crashes > 0) printf("!!! CRASH DETECTED !!!\n");
    if (timeouts > 0) printf("!!! TIMEOUT/HANG DETECTED !!!\n");

    return (crashes > 0 || timeouts > 0) ? 1 : 0;
}
