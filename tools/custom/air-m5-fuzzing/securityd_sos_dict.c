/*
 * securityd_sos_dict.c — SOS probe with correct dictionary format
 *
 * The SOS error "Expected dictionary got CFData" tells us:
 * - The description field should be a DER dictionary, NOT an OCTET STRING
 * - Format: SEQUENCE { description_dict_der_bytes, OCTET(signature_bytes) }
 * - But wait: the OUTER sequence contains OCTET STRING wrappers
 * - So maybe: SEQUENCE { raw_dict_bytes, raw_sig_bytes } without OCTET wrapping?
 * - Or maybe the ccder format differs from standard DER for the outer envelope
 *
 * Let's try multiple formats to find what gets past the "Expected dictionary" error.
 *
 * Authorized security research — MacBook Air M5 (T8142)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <mach/mach_time.h>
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

/* Print full XPC reply */
static void print_reply(xpc_object_t reply, int depth) {
    if (!reply) { printf("(null)\n"); return; }
    xpc_type_t t = xpc_get_type(reply);
    if (t == XPC_TYPE_DICTIONARY) {
        xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
            for (int i = 0; i < depth; i++) printf("  ");
            printf("\"%s\": ", key);
            xpc_type_t vt = xpc_get_type(value);
            if (vt == XPC_TYPE_INT64) printf("%lld\n", xpc_int64_get_value(value));
            else if (vt == XPC_TYPE_STRING) printf("\"%s\"\n", xpc_string_get_string_ptr(value));
            else if (vt == XPC_TYPE_BOOL) printf("%s\n", xpc_bool_get_value(value) ? "true" : "false");
            else if (vt == XPC_TYPE_DATA) {
                size_t len = xpc_data_get_length(value);
                printf("<data: %zu bytes>", len);
                if (len <= 128) {
                    const uint8_t *d = xpc_data_get_bytes_ptr(value);
                    printf(" ");
                    for (size_t i = 0; i < len && i < 64; i++) printf("%02x", d[i]);
                    if (len > 64) printf("...");
                }
                printf("\n");
            } else if (vt == XPC_TYPE_DICTIONARY) {
                printf("{\n");
                print_reply(value, depth + 1);
                for (int i = 0; i < depth; i++) printf("  ");
                printf("}\n");
            } else {
                char *d = xpc_copy_description(value);
                printf("%s\n", d ? d : "?");
                if (d) free(d);
            }
            return true;
        });
    }
}

/* DER helpers */
static size_t der_len(uint8_t *buf, size_t len) {
    if (len < 0x80) { buf[0] = (uint8_t)len; return 1; }
    if (len < 0x100) { buf[0] = 0x81; buf[1] = (uint8_t)len; return 2; }
    buf[0] = 0x82; buf[1] = (uint8_t)(len >> 8); buf[2] = (uint8_t)len; return 3;
}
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
static size_t der_seq(uint8_t *buf, const uint8_t *c, size_t l) {
    return der_tlv(buf, 0x30, c, l);
}

static void test(const char *svc, int op, const char *desc,
    const uint8_t *data, size_t len, int timeout) {
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_uint64(msg, "operation", (uint64_t)op);
    xpc_dictionary_set_data(msg, "peer-info", data, len);

    uint64_t t1 = mach_absolute_time();
    xpc_object_t reply = send_xpc_timeout(svc, msg, timeout);
    uint64_t t2 = mach_absolute_time();
    static mach_timebase_info_data_t tbi = {0};
    if (tbi.denom == 0) mach_timebase_info(&tbi);
    double elapsed = (double)(t2 - t1) * tbi.numer / tbi.denom / 1e6;

    printf("\n--- %s (op=%d, %zu bytes, %.1fms) ---\n", desc, op, len, elapsed);
    if (reply) {
        print_reply(reply, 1);
        xpc_release(reply);
    } else {
        printf("  NO REPLY (timeout/crash)\n");
    }
    xpc_release(msg);
    usleep(500);
}

int main(void) {
    printf("=== securityd SOS Dictionary Format Probe ===\n");
    printf("MacBook Air M5 (T8142), macOS 26.3.1\n");
    printf("PID: %d\n\n", getpid());

    const char *svc = "com.apple.securityd.xpc";
    int timeout = 5000;
    uint8_t buf[65536];
    uint8_t inner[65536];

    /* Build a ccder plist dict with SOSPeerInfo keys */
    size_t dp = 0;
    dp += der_utf8(inner + dp, "peerID");
    dp += der_utf8(inner + dp, "550e8400-e29b-41d4-a716-446655440000");
    dp += der_utf8(inner + dp, "version");
    dp += der_utf8(inner + dp, "2");
    uint8_t dict_der[1024];
    size_t dict_len = der_seq(dict_der, inner, dp);

    uint8_t sig[64];
    memset(sig, 0x42, 64);

    /*
     * Format A: SEQUENCE { SEQUENCE(dict), OCTET(sig) }
     * (dict as raw SEQUENCE, not wrapped in OCTET STRING)
     */
    {
        uint8_t inner2[2048];
        size_t p = 0;
        memcpy(inner2, dict_der, dict_len); p += dict_len;
        p += der_octet(inner2 + p, sig, 64);
        size_t len = der_seq(buf, inner2, p);
        test(svc, 107, "A: SEQ{SEQ(dict), OCTET(sig)}", buf, len, timeout);
    }

    /*
     * Format B: SEQUENCE { SEQUENCE(dict), SEQUENCE(sig_r_s) }
     * (signature as DER SEQUENCE of two INTEGERs = ECDSA)
     */
    {
        uint8_t sig_inner[68];
        sig_inner[0] = 0x02; sig_inner[1] = 0x20; memset(sig_inner + 2, 0x11, 32);
        sig_inner[34] = 0x02; sig_inner[35] = 0x20; memset(sig_inner + 36, 0x22, 32);
        uint8_t sig_seq[72];
        size_t sig_len = der_seq(sig_seq, sig_inner, 68);

        uint8_t inner2[2048];
        size_t p = 0;
        memcpy(inner2, dict_der, dict_len); p += dict_len;
        memcpy(inner2 + p, sig_seq, sig_len); p += sig_len;
        size_t len = der_seq(buf, inner2, p);
        test(svc, 107, "B: SEQ{SEQ(dict), SEQ(ecdsa_sig)}", buf, len, timeout);
    }

    /*
     * Format C: Raw dict (no outer SEQUENCE wrapper)
     * Just the dict SEQUENCE directly
     */
    test(svc, 107, "C: raw dict SEQUENCE", dict_der, dict_len, timeout);

    /*
     * Format D: OCTET STRING wrapping the dict
     */
    {
        uint8_t oct[1024];
        size_t len = der_octet(oct, dict_der, dict_len);
        test(svc, 107, "D: OCTET(dict)", oct, len, timeout);
    }

    /*
     * Format E: dict bytes without any DER wrapper (raw key-value pairs)
     */
    test(svc, 107, "E: raw key-value pairs (no SEQ)", inner, dp, timeout);

    /*
     * Format F: XPC data containing a dictionary (binary plist)
     * securityd might expect the peer-info to be a _CFXPCCreateXPCObjectFromCFObject-encoded dict
     */
    /* Use "peer-info" as XPC DICTIONARY instead of XPC DATA */
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 107);
        /* Create a nested XPC dict for peer-info */
        xpc_object_t pi = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(pi, "peerID", "550e8400-e29b-41d4-a716-446655440000");
        xpc_dictionary_set_uint64(pi, "version", 2);
        xpc_dictionary_set_value(msg, "peer-info", pi);

        printf("\n--- F: peer-info as XPC dict (op=107) ---\n");
        xpc_object_t reply = send_xpc_timeout(svc, msg, timeout);
        if (reply) { print_reply(reply, 1); xpc_release(reply); }
        else printf("  NO REPLY\n");
        xpc_release(msg);
    }

    /*
     * Format G: Full SOSPeerInfo with more keys and publicKey as nested DER
     */
    {
        size_t dp2 = 0;
        uint8_t inner2[4096];

        /* SOSPeerInfo dict in alphabetical key order (Apple sorts) */
        dp2 += der_utf8(inner2 + dp2, "ID"); /* some sources say ID not peerID */
        dp2 += der_utf8(inner2 + dp2, "550e8400-e29b-41d4-a716-446655440000");

        /* gestalt as nested dict */
        uint8_t gestalt[256];
        size_t gp = 0;
        gp += der_utf8(gestalt + gp, "ComputerName");
        gp += der_utf8(gestalt + gp, "TestMac");
        gp += der_utf8(gestalt + gp, "DeviceName");
        gp += der_utf8(gestalt + gp, "TestMac");
        uint8_t gestalt_dict[256];
        size_t gdlen = der_seq(gestalt_dict, gestalt, gp);

        dp2 += der_utf8(inner2 + dp2, "gestalt");
        memcpy(inner2 + dp2, gestalt_dict, gdlen); dp2 += gdlen;

        /* publicKey as OCTET STRING containing raw EC P-256 key */
        uint8_t pk[65];
        pk[0] = 0x04; memset(pk + 1, 0xAA, 64);
        dp2 += der_utf8(inner2 + dp2, "publicKey");
        dp2 += der_octet(inner2 + dp2, pk, 65);

        dp2 += der_utf8(inner2 + dp2, "version");
        dp2 += der_utf8(inner2 + dp2, "2");

        uint8_t dict2[4096];
        size_t d2len = der_seq(dict2, inner2, dp2);

        /* Format A with richer dict */
        uint8_t env[4096];
        size_t ep = 0;
        memcpy(env, dict2, d2len); ep += d2len;
        ep += der_octet(env + ep, sig, 64);
        size_t len = der_seq(buf, env, ep);
        test(svc, 107, "G: SEQ{rich_dict, OCTET(sig)}", buf, len, timeout);

        /* Also try raw dict */
        test(svc, 107, "G2: raw rich_dict", dict2, d2len, timeout);
    }

    /*
     * Format H: peer-info as plist-encoded CFData containing DER
     * Maybe securityd expects: peer-info = _CFXPCCreateXPCObjectFromCFObject(CFData(der_bytes))
     * In XPC, this would be just raw data — which is what we already send.
     * BUT maybe it's a CFDictionary that contains "SOSPeerInfoData" = CFData ?
     */
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 107);
        /* Nested: "peer-info" → dict { "SOSPeerInfoData": data } */
        xpc_object_t pi = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_data(pi, "SOSPeerInfoData", dict_der, dict_len);
        xpc_dictionary_set_value(msg, "peer-info", pi);

        printf("\n--- H: peer-info as dict containing SOSPeerInfoData (op=107) ---\n");
        xpc_object_t reply = send_xpc_timeout(svc, msg, timeout);
        if (reply) { print_reply(reply, 1); xpc_release(reply); }
        else printf("  NO REPLY\n");
        xpc_release(msg);
    }

    /*
     * Format I: Try with "peers" key as XPC array of data blobs
     */
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 107);
        xpc_object_t arr = xpc_array_create(NULL, 0);
        xpc_array_set_data(arr, XPC_ARRAY_APPEND, dict_der, dict_len);
        xpc_dictionary_set_value(msg, "peer-info", arr);

        printf("\n--- I: peer-info as XPC array of DER blobs (op=107) ---\n");
        xpc_object_t reply = send_xpc_timeout(svc, msg, timeout);
        if (reply) { print_reply(reply, 1); xpc_release(reply); }
        else printf("  NO REPLY\n");
        xpc_release(msg);
    }

    /*
     * Format J: Test op 108 with format A
     */
    {
        uint8_t inner2[2048];
        size_t p = 0;
        memcpy(inner2, dict_der, dict_len); p += dict_len;
        p += der_octet(inner2 + p, sig, 64);
        size_t len = der_seq(buf, inner2, p);
        test(svc, 108, "J: op108 SEQ{SEQ(dict), OCTET(sig)}", buf, len, timeout);
    }

    printf("\n=== Complete ===\n");
    return 0;
}
