/*
 * securityd_der_fuzz3.c — Round 3: Apple ccder plist format for SOSPeerInfo
 *
 * Apple's SOSPeerInfo uses a custom DER format:
 * SEQUENCE {
 *   OCTET STRING (signed description = ccder-encoded plist dictionary),
 *   OCTET STRING (signature bytes)
 * }
 *
 * The ccder plist dict format:
 * SEQUENCE { key1_utf8, val1, key2_utf8, val2, ... }
 * where keys are UTF8Strings and values depend on type.
 *
 * Known SOSPeerInfo keys: "peerID", "version", "gestalt", "publicKey"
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
    char error_desc[512];
    int has_error;
    int timed_out;
} fuzz_result_t;

static fuzz_result_t parse_reply(xpc_object_t reply) {
    __block fuzz_result_t res = {0};
    if (!reply) { res.timed_out = 1; return res; }
    xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
        if (strcmp(key, "error") == 0 && xpc_get_type(value) == XPC_TYPE_DICTIONARY) {
            res.has_error = 1;
            xpc_object_t code = xpc_dictionary_get_value(value, "code");
            if (code) res.error_code = xpc_int64_get_value(code);
            const char *dom = xpc_dictionary_get_string(value, "domain");
            if (dom) strncpy(res.error_domain, dom, sizeof(res.error_domain) - 1);
            const char *desc = xpc_dictionary_get_string(value, "description");
            if (desc) strncpy(res.error_desc, desc, sizeof(res.error_desc) - 1);
        }
        return true;
    });
    return res;
}

static void print_full_reply(xpc_object_t reply) {
    if (!reply) { printf("    (null)\n"); return; }
    char *desc = xpc_copy_description(reply);
    if (desc) { printf("    %s\n", desc); free(desc); }
}

/* DER helpers */
static size_t der_len(uint8_t *buf, size_t len) {
    if (len < 0x80) { buf[0] = (uint8_t)len; return 1; }
    if (len < 0x100) { buf[0] = 0x81; buf[1] = (uint8_t)len; return 2; }
    buf[0] = 0x82; buf[1] = (uint8_t)(len >> 8); buf[2] = (uint8_t)len; return 3;
}

/* Build TLV: tag + length + value */
static size_t der_tlv(uint8_t *buf, uint8_t tag, const uint8_t *val, size_t vlen) {
    buf[0] = tag;
    size_t llen = der_len(buf + 1, vlen);
    if (val && vlen > 0) memcpy(buf + 1 + llen, val, vlen);
    return 1 + llen + vlen;
}

static size_t der_utf8(uint8_t *buf, const char *s) {
    return der_tlv(buf, 0x0c, (const uint8_t *)s, strlen(s));
}

static size_t der_octet(uint8_t *buf, const uint8_t *d, size_t l) {
    return der_tlv(buf, 0x04, d, l);
}

static size_t der_int_val(uint8_t *buf, int64_t v) {
    uint8_t vbuf[8];
    int nbytes = 0;
    if (v >= 0 && v < 128) { vbuf[0] = (uint8_t)v; nbytes = 1; }
    else { vbuf[0] = (uint8_t)(v >> 24); vbuf[1] = (uint8_t)(v >> 16);
           vbuf[2] = (uint8_t)(v >> 8); vbuf[3] = (uint8_t)v; nbytes = 4; }
    return der_tlv(buf, 0x02, vbuf, nbytes);
}

static size_t der_seq(uint8_t *buf, const uint8_t *content, size_t clen) {
    return der_tlv(buf, 0x30, content, clen);
}

/* Build ccder plist dictionary: SEQUENCE { key1, val1, key2, val2, ... } */
/* This is Apple's custom DER encoding for plist dictionaries */

/* Build signed SOSPeerInfo envelope: SEQUENCE { OCTET(description_der), OCTET(sig) } */
static size_t build_sospeerinfo_envelope(uint8_t *out, size_t outsz,
    const uint8_t *desc_der, size_t desc_len,
    const uint8_t *sig, size_t sig_len) {
    uint8_t inner[65536];
    size_t pos = 0;
    pos += der_octet(inner + pos, desc_der, desc_len);
    pos += der_octet(inner + pos, sig, sig_len);
    if (pos > outsz - 5) return 0;
    return der_seq(out, inner, pos);
}

#define BUF_SZ 65536

static void test_case(const char *svc, int op, const char *desc,
    const uint8_t *data, size_t len, int timeout_ms) {
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_uint64(msg, "operation", (uint64_t)op);
    xpc_dictionary_set_data(msg, "peer-info", data, len);

    struct timespec t1, t2;
    clock_gettime(CLOCK_MONOTONIC, &t1);
    xpc_object_t reply = send_xpc_timeout(svc, msg, timeout_ms);
    clock_gettime(CLOCK_MONOTONIC, &t2);
    double elapsed = (t2.tv_sec - t1.tv_sec) * 1000.0 + (t2.tv_nsec - t1.tv_nsec) / 1e6;

    fuzz_result_t res = parse_reply(reply);

    const char *tag = "";
    if (res.timed_out) tag = "TIMEOUT!!!";
    else if (!reply) tag = "CRASH!!!";
    else if (res.error_code == -6) tag = "null-input";
    else if (res.error_code == -1) tag = "decode-fail";
    else if (res.error_code == -2) tag = "deep-fail";
    else if (res.error_code == -50) tag = "param-err";
    else if (!res.has_error) tag = "SUCCESS!!!";
    else tag = "NEW-ERR";

    int interesting = (res.timed_out || !reply || !res.has_error ||
        (res.error_code != -6 && res.error_code != -1 && res.error_code != -2 && res.error_code != -50));

    printf("  %-45s len=%-5zu %6.1fms err=%-4lld %-12s",
        desc, len, elapsed, res.error_code, tag);
    if (res.error_desc[0]) printf(" \"%s\"", res.error_desc);
    if (interesting) printf(" *** INVESTIGATE ***");
    printf("\n");

    if (interesting && reply) print_full_reply(reply);

    if (reply) xpc_release(reply);
    xpc_release(msg);
    usleep(500);
}

int main(void) {
    printf("=== securityd DER Fuzzer Round 3 — ccder plist format ===\n");
    printf("MacBook Air M5 (T8142), macOS 26.3.1\n");
    printf("PID: %d\n\n", getpid());

    const char *svc = "com.apple.securityd.xpc";
    int timeout = 5000;

    uint8_t buf[BUF_SZ];
    uint8_t inner[BUF_SZ];
    size_t len;

    printf("=== Format 1: SEQUENCE { OCTET(dict_der), OCTET(sig) } ===\n\n");

    /* 1a. Empty description + empty signature */
    {
        uint8_t empty_desc[2] = {0x30, 0x00}; /* empty SEQUENCE = empty dict */
        len = build_sospeerinfo_envelope(buf, BUF_SZ, empty_desc, 2, NULL, 0);
        test_case(svc, 107, "envelope-empty-desc-empty-sig", buf, len, timeout);
    }

    /* 1b. Description with peerID + version as ccder dict */
    {
        size_t dp = 0;
        dp += der_utf8(inner + dp, "peerID");
        dp += der_utf8(inner + dp, "test-device-001");
        dp += der_utf8(inner + dp, "version");
        dp += der_utf8(inner + dp, "2");
        uint8_t desc_der[256];
        size_t dlen = der_seq(desc_der, inner, dp);
        len = build_sospeerinfo_envelope(buf, BUF_SZ, desc_der, dlen, NULL, 0);
        test_case(svc, 107, "envelope-dict-peerid-version-str", buf, len, timeout);
    }

    /* 1c. Version as INTEGER */
    {
        size_t dp = 0;
        dp += der_utf8(inner + dp, "peerID");
        dp += der_utf8(inner + dp, "test-002");
        dp += der_utf8(inner + dp, "version");
        dp += der_int_val(inner + dp, 2);
        uint8_t desc_der[256];
        size_t dlen = der_seq(desc_der, inner, dp);
        len = build_sospeerinfo_envelope(buf, BUF_SZ, desc_der, dlen, NULL, 0);
        test_case(svc, 107, "envelope-dict-version-as-int", buf, len, timeout);
    }

    /* 1d. Full SOS dict with gestalt */
    {
        size_t dp = 0;
        dp += der_utf8(inner + dp, "gestalt");

        /* gestalt is a nested dict: SEQ { "DeviceName", "TestMac", ... } */
        uint8_t gestalt_inner[128];
        size_t gp = 0;
        gp += der_utf8(gestalt_inner + gp, "DeviceName");
        gp += der_utf8(gestalt_inner + gp, "TestMac");
        gp += der_utf8(gestalt_inner + gp, "ComputerName");
        gp += der_utf8(gestalt_inner + gp, "research-mac");
        uint8_t gestalt_dict[256];
        size_t gdlen = der_seq(gestalt_dict, gestalt_inner, gp);
        memcpy(inner + dp, gestalt_dict, gdlen); dp += gdlen;

        dp += der_utf8(inner + dp, "peerID");
        dp += der_utf8(inner + dp, "550e8400-e29b-41d4-a716-446655440000");
        dp += der_utf8(inner + dp, "publicKey");
        /* EC P-256 public key as OCTET STRING */
        uint8_t fake_key[65];
        fake_key[0] = 0x04;
        memset(fake_key + 1, 0xAA, 64);
        dp += der_octet(inner + dp, fake_key, 65);
        dp += der_utf8(inner + dp, "version");
        dp += der_utf8(inner + dp, "2");

        uint8_t desc_der[512];
        size_t dlen = der_seq(desc_der, inner, dp);

        /* Fake 64-byte ECDSA signature */
        uint8_t fake_sig[64];
        memset(fake_sig, 0x33, 64);

        len = build_sospeerinfo_envelope(buf, BUF_SZ, desc_der, dlen, fake_sig, 64);
        test_case(svc, 107, "envelope-full-sos-dict-gestalt", buf, len, timeout);
    }

    printf("\n=== Format 2: Direct ccder plist dictionary (no envelope) ===\n\n");

    /* Maybe peer-info is the dict directly, not wrapped in envelope */
    {
        size_t dp = 0;
        dp += der_utf8(inner + dp, "peerID");
        dp += der_utf8(inner + dp, "direct-test-001");
        dp += der_utf8(inner + dp, "version");
        dp += der_utf8(inner + dp, "2");
        len = der_seq(buf, inner, dp);
        test_case(svc, 107, "direct-dict-peerid-version", buf, len, timeout);
    }

    /* With publicKey */
    {
        size_t dp = 0;
        dp += der_utf8(inner + dp, "peerID");
        dp += der_utf8(inner + dp, "direct-test-002");
        dp += der_utf8(inner + dp, "publicKey");
        uint8_t key[65];
        key[0] = 0x04; memset(key + 1, 0x55, 64);
        dp += der_octet(inner + dp, key, 65);
        dp += der_utf8(inner + dp, "version");
        dp += der_utf8(inner + dp, "2");
        len = der_seq(buf, inner, dp);
        test_case(svc, 107, "direct-dict-with-pubkey", buf, len, timeout);
    }

    printf("\n=== Format 3: CFPropertyList DER (different from ccder) ===\n\n");
    /* Apple also has a CFPropertyList DER format used in some security contexts */

    /* Try: just the raw plist dict as SEQUENCE of alternating key/value */
    {
        /* Alphabetical key order (Apple sorts keys in DER) */
        size_t dp = 0;
        dp += der_utf8(inner + dp, "peerID");
        dp += der_utf8(inner + dp, "AABBCCDD-1122-3344-5566-778899AABB00");
        len = der_seq(buf, inner, dp);
        test_case(svc, 107, "dict-just-peerid", buf, len, timeout);
    }

    printf("\n=== Format 4: Try on op 108 (may differ from 107) ===\n\n");

    /* 4a. Full envelope format */
    {
        size_t dp = 0;
        dp += der_utf8(inner + dp, "peerID");
        dp += der_utf8(inner + dp, "test-108");
        dp += der_utf8(inner + dp, "version");
        dp += der_utf8(inner + dp, "2");
        uint8_t desc_der[256];
        size_t dlen = der_seq(desc_der, inner, dp);
        len = build_sospeerinfo_envelope(buf, BUF_SZ, desc_der, dlen, NULL, 0);
        test_case(svc, 108, "108-envelope-dict", buf, len, timeout);
    }

    /* 4b. Direct dict */
    {
        size_t dp = 0;
        dp += der_utf8(inner + dp, "peerID");
        dp += der_utf8(inner + dp, "test-108-direct");
        dp += der_utf8(inner + dp, "version");
        dp += der_utf8(inner + dp, "2");
        len = der_seq(buf, inner, dp);
        test_case(svc, 108, "108-direct-dict", buf, len, timeout);
    }

    printf("\n=== Format 5: Stress test — large values ===\n\n");

    /* Large peerID in envelope */
    {
        char big_id[8192];
        memset(big_id, 'X', 8191); big_id[8191] = '\0';
        size_t dp = 0;
        dp += der_utf8(inner + dp, "peerID");
        dp += der_utf8(inner + dp, big_id);
        uint8_t desc_der[16384];
        size_t dlen = der_seq(desc_der, inner, dp);
        len = build_sospeerinfo_envelope(buf, BUF_SZ, desc_der, dlen, NULL, 0);
        test_case(svc, 107, "envelope-8k-peerid", buf, len, timeout);
    }

    /* 100 key-value pairs */
    {
        size_t dp = 0;
        for (int i = 0; i < 100 && dp < BUF_SZ - 100; i++) {
            char k[16], v[16];
            snprintf(k, sizeof(k), "key%03d", i);
            snprintf(v, sizeof(v), "val%03d", i);
            dp += der_utf8(inner + dp, k);
            dp += der_utf8(inner + dp, v);
        }
        uint8_t desc_der[BUF_SZ];
        size_t dlen = der_seq(desc_der, inner, dp);
        len = build_sospeerinfo_envelope(buf, BUF_SZ, desc_der, dlen, NULL, 0);
        test_case(svc, 107, "envelope-100-kv-pairs", buf, len, timeout);
    }

    /* Large signature (32KB) */
    {
        size_t dp = 0;
        dp += der_utf8(inner + dp, "peerID");
        dp += der_utf8(inner + dp, "bigsig");
        uint8_t desc_der[256];
        size_t dlen = der_seq(desc_der, inner, dp);
        uint8_t *bigsig = calloc(32768, 1);
        memset(bigsig, 0xDD, 32768);
        len = build_sospeerinfo_envelope(buf, BUF_SZ, desc_der, dlen, bigsig, 32768);
        test_case(svc, 107, "envelope-32k-signature", buf, len, timeout);
        free(bigsig);
    }

    printf("\n=== Format 6: Binary plist wrapping ===\n\n");

    /* Maybe the "peer-info" value is binary plist that WRAPS DER data? */
    /* Binary plist header: bplist00 */
    {
        uint8_t bplist_test[32] = {
            0x62, 0x70, 0x6c, 0x69, 0x73, 0x74, 0x30, 0x30, /* bplist00 */
            0x44, /* data type, 4 bytes */
            0x30, 0x02, 0x02, 0x01, /* a tiny DER SEQUENCE */
        };
        test_case(svc, 107, "bplist-wrapping-der", bplist_test, 13, timeout);
    }

    printf("\n=== Complete ===\n");
    return 0;
}
