/*
 * securityd_sos_probe.c — Deep SOS (Secure Object Sync) layer probing
 *
 * Round 3 confirmed: envelope format SEQUENCE { OCTET(dict_der), OCTET(sig) }
 * reaches com.apple.security.sos.error code 1040.
 *
 * This probe:
 * 1. Decodes the userinfo DER to understand what SOS is complaining about
 * 2. Iterates through all ops 40-135 with valid envelope format
 * 3. Tests if any SOS ops accept our crafted peer info
 * 4. Explores the SOS circle management API reachable from unprivileged
 *
 * Authorized security research — MacBook Air M5 (T8142)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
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

/* Build SOSPeerInfo envelope */
static size_t build_envelope(uint8_t *out, size_t outsz,
    const uint8_t *desc_der, size_t desc_len,
    const uint8_t *sig, size_t sig_len) {
    uint8_t inner[65536];
    size_t pos = 0;
    pos += der_octet(inner + pos, desc_der, desc_len);
    pos += der_octet(inner + pos, sig, sig_len);
    return der_seq(out, inner, pos);
}

/* Build a ccder plist dict with given key-value pairs */
static size_t build_dict(uint8_t *out, size_t outsz,
    const char *keys[], const uint8_t *vals[], const size_t val_lens[], int count) {
    uint8_t inner[65536];
    size_t pos = 0;
    for (int i = 0; i < count && pos < 65000; i++) {
        pos += der_utf8(inner + pos, keys[i]);
        memcpy(inner + pos, vals[i], val_lens[i]);
        pos += val_lens[i];
    }
    return der_seq(out, inner, pos);
}

/* Decode DER userinfo from SOS error */
static void decode_userinfo(xpc_object_t reply) {
    xpc_object_t err = xpc_dictionary_get_value(reply, "error");
    if (!err || xpc_get_type(err) != XPC_TYPE_DICTIONARY) return;

    xpc_object_t ui = xpc_dictionary_get_value(err, "userinfo");
    if (!ui || xpc_get_type(ui) != XPC_TYPE_DATA) return;

    const uint8_t *data = xpc_data_get_bytes_ptr(ui);
    size_t len = xpc_data_get_length(ui);

    printf("  userinfo DER (%zu bytes):\n", len);
    /* Simple DER decoder for ccder plist format */
    size_t pos = 0;
    while (pos < len) {
        uint8_t tag = data[pos++];
        if (pos >= len) break;

        /* Decode length */
        size_t elen;
        if (data[pos] < 0x80) {
            elen = data[pos++];
        } else if (data[pos] == 0x81) {
            pos++;
            if (pos >= len) break;
            elen = data[pos++];
        } else if (data[pos] == 0x82) {
            pos++;
            if (pos + 1 >= len) break;
            elen = (data[pos] << 8) | data[pos + 1];
            pos += 2;
        } else {
            printf("    [skip complex length at %zu]\n", pos);
            break;
        }

        if (pos + elen > len) {
            printf("    [truncated: need %zu bytes, have %zu]\n", elen, len - pos);
            break;
        }

        const char *tname = "???";
        switch (tag) {
            case 0x01: tname = "BOOL"; break;
            case 0x02: tname = "INT"; break;
            case 0x04: tname = "OCTET"; break;
            case 0x0c: tname = "UTF8"; break;
            case 0x30: tname = "SEQ"; break;
            case 0x31: tname = "SET"; break;
        }

        if (tag == 0x0c) {
            printf("    %s: \"%.*s\"\n", tname, (int)elen, data + pos);
        } else if (tag == 0x02 && elen <= 4) {
            int64_t val = 0;
            for (size_t i = 0; i < elen; i++)
                val = (val << 8) | data[pos + i];
            printf("    %s: %lld (0x%llx)\n", tname, val, val);
        } else if (tag == 0x30 || tag == 0x31) {
            printf("    %s (%zu bytes) — recurse:\n", tname, elen);
            /* Don't skip — let inner loop handle */
        } else {
            printf("    %s (tag=0x%02x, %zu bytes)\n", tname, tag, elen);
            pos += elen;
            continue;
        }

        if (tag != 0x30 && tag != 0x31)
            pos += elen;
    }
}

/* Probe a single op with peer-info envelope */
static void probe_op(const char *svc, int op, const char *desc,
    const uint8_t *data, size_t len, int timeout, int verbose) {
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_uint64(msg, "operation", (uint64_t)op);
    xpc_dictionary_set_data(msg, "peer-info", data, len);

    uint64_t t1 = mach_absolute_time();
    xpc_object_t reply = send_xpc_timeout(svc, msg, timeout);
    uint64_t t2 = mach_absolute_time();
    static mach_timebase_info_data_t tbi = {0};
    if (tbi.denom == 0) mach_timebase_info(&tbi);
    double elapsed = (double)(t2 - t1) * tbi.numer / tbi.denom / 1e6;

    int64_t err_code = 0;
    char domain[128] = {0};
    char err_desc[512] = {0};
    int has_error = 0;

    if (reply) {
        xpc_object_t err = xpc_dictionary_get_value(reply, "error");
        if (err && xpc_get_type(err) == XPC_TYPE_DICTIONARY) {
            has_error = 1;
            xpc_object_t code = xpc_dictionary_get_value(err, "code");
            if (code) err_code = xpc_int64_get_value(code);
            const char *dom = xpc_dictionary_get_string(err, "domain");
            if (dom) strncpy(domain, dom, sizeof(domain) - 1);
            const char *d = xpc_dictionary_get_string(err, "description");
            if (d) strncpy(err_desc, d, sizeof(err_desc) - 1);
        }
    }

    int interesting = (!reply || !has_error || err_code == 0 ||
        (strcmp(domain, "com.apple.security.sos.error") != 0 &&
         strcmp(domain, "com.apple.security.cfder.error") != 0 &&
         strcmp(domain, "NSOSStatusErrorDomain") != 0));

    printf("  op=%-3d %-35s %6.1fms err=%-6lld dom=%-35s",
        op, desc, elapsed, err_code, domain[0] ? domain : "(none)");
    if (err_desc[0]) printf(" \"%s\"", err_desc);
    if (interesting) printf(" *** INTERESTING ***");
    if (!reply) printf(" *** NO REPLY ***");
    printf("\n");

    if (verbose && reply && has_error && err_code == 1040)
        decode_userinfo(reply);

    if (reply) xpc_release(reply);
    xpc_release(msg);
    usleep(500);
}

int main(int argc, char **argv) {
    printf("=== securityd SOS Deep Probe ===\n");
    printf("MacBook Air M5 (T8142), macOS 26.3.1\n");
    printf("PID: %d\n\n", getpid());

    int verbose = (argc > 1 && strcmp(argv[1], "-v") == 0);
    const char *svc = "com.apple.securityd.xpc";
    int timeout = 5000;

    /* Build a standard test envelope */
    uint8_t inner[1024];
    size_t dp = 0;
    dp += der_utf8(inner + dp, "peerID");
    dp += der_utf8(inner + dp, "550e8400-e29b-41d4-a716-446655440000");
    dp += der_utf8(inner + dp, "version");
    dp += der_utf8(inner + dp, "2");
    uint8_t desc_der[1024];
    size_t dlen = der_seq(desc_der, inner, dp);
    uint8_t fake_sig[64];
    memset(fake_sig, 0x42, 64);
    uint8_t envelope[2048];
    size_t elen = build_envelope(envelope, sizeof(envelope), desc_der, dlen, fake_sig, 64);

    /* === Part 1: Decode the userinfo from error 1040 === */
    printf("=== Part 1: Decode SOS error userinfo ===\n\n");
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 107);
        xpc_dictionary_set_data(msg, "peer-info", envelope, elen);
        xpc_object_t reply = send_xpc_timeout(svc, msg, timeout);
        if (reply) {
            decode_userinfo(reply);
            xpc_release(reply);
        }
        xpc_release(msg);
    }

    /* === Part 2: Test all SOS-related ops (44-108) with envelope === */
    printf("\n=== Part 2: SOS ops with valid envelope ===\n\n");

    /* Ops that previously returned entitlement errors or empty success */
    int sos_ops[] = {
        /* Circle ops (44-76) */
        44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 56, 57, 59,
        61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76,
        /* Circle join (81-85) */
        81, 82, 83, 84, 85,
        /* DER-accepting (107-108) */
        107, 108,
        /* Misc SOS */
        89, 93, 105, 106,
        /* Empty success ops that might accept peer-info */
        60, 80, 86, 91, 100, 101, 102, 113,
    };
    int num_sos = sizeof(sos_ops) / sizeof(sos_ops[0]);

    for (int i = 0; i < num_sos; i++) {
        probe_op(svc, sos_ops[i], "envelope-peerid-v2", envelope, elen, timeout, verbose);
    }

    /* === Part 3: Test with different peer-info key names on SOS ops === */
    printf("\n=== Part 3: Alternate key names on SOS ops ===\n\n");

    const char *alt_keys[] = {"application", "applicant", "applicant-peer-info",
        "peer", "peers", "retirement-peer-info", "peer-info-array",
        "circle", "circle-info"};
    for (int ki = 0; ki < 9; ki++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 62); /* RejectApplicants */
        xpc_dictionary_set_data(msg, alt_keys[ki], envelope, elen);

        xpc_object_t reply = send_xpc_timeout(svc, msg, timeout);
        int64_t ec = 0;
        char dom[128] = {0};
        if (reply) {
            xpc_object_t err = xpc_dictionary_get_value(reply, "error");
            if (err && xpc_get_type(err) == XPC_TYPE_DICTIONARY) {
                xpc_object_t code = xpc_dictionary_get_value(err, "code");
                if (code) ec = xpc_int64_get_value(code);
                const char *d = xpc_dictionary_get_string(err, "domain");
                if (d) strncpy(dom, d, sizeof(dom) - 1);
            }
        }
        printf("  op=62 key=%-25s err=%-6lld dom=%s\n", alt_keys[ki], ec, dom);
        if (reply) xpc_release(reply);
        xpc_release(msg);
    }

    /* === Part 4: Test ops with both peer-info AND other keys === */
    printf("\n=== Part 4: Combined keys (peer-info + operation hints) ===\n\n");

    /* Some ops might need peer-info PLUS other parameters */
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 107);
        xpc_dictionary_set_data(msg, "peer-info", envelope, elen);
        xpc_dictionary_set_string(msg, "circle-name", "OctagonOSS");
        xpc_dictionary_set_uint64(msg, "flags", 0);
        xpc_object_t reply = send_xpc_timeout(svc, msg, timeout);
        printf("  op=107 + circle-name + flags: ");
        if (reply) {
            xpc_object_t err = xpc_dictionary_get_value(reply, "error");
            if (err && xpc_get_type(err) == XPC_TYPE_DICTIONARY) {
                xpc_object_t code = xpc_dictionary_get_value(err, "code");
                printf("err=%lld dom=%s\n",
                    code ? xpc_int64_get_value(code) : 0,
                    xpc_dictionary_get_string(err, "domain") ?: "?");
            } else printf("no error!\n");
            xpc_release(reply);
        } else printf("no reply\n");
        xpc_release(msg);
    }

    /* Try with "user-label" */
    {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(msg, "operation", 107);
        xpc_dictionary_set_data(msg, "peer-info", envelope, elen);
        xpc_dictionary_set_string(msg, "user-label", "test");
        xpc_object_t reply = send_xpc_timeout(svc, msg, timeout);
        printf("  op=107 + user-label: ");
        if (reply) {
            xpc_object_t err = xpc_dictionary_get_value(reply, "error");
            if (err) {
                xpc_object_t code = xpc_dictionary_get_value(err, "code");
                printf("err=%lld dom=%s\n",
                    code ? xpc_int64_get_value(code) : 0,
                    xpc_dictionary_get_string(err, "domain") ?: "?");
            } else printf("no error!\n");
            xpc_release(reply);
        } else printf("no reply\n");
        xpc_release(msg);
    }

    /* === Part 5: Crash test — rapidly send malformed envelopes === */
    printf("\n=== Part 5: Rapid-fire stress test (100 iterations) ===\n");
    {
        int crashes = 0, timeouts = 0;
        for (int i = 0; i < 100; i++) {
            /* Randomly mutate 1 byte in envelope */
            uint8_t mutant[2048];
            memcpy(mutant, envelope, elen);
            int mut_pos = rand() % (int)elen;
            mutant[mut_pos] ^= (uint8_t)(1 + (rand() % 255));

            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_uint64(msg, "operation", 107);
            xpc_dictionary_set_data(msg, "peer-info", mutant, elen);
            xpc_object_t reply = send_xpc_timeout(svc, msg, 2000);
            if (!reply) {
                /* Check if securityd crashed by trying a known-good op */
                xpc_object_t check = xpc_dictionary_create(NULL, NULL, 0);
                xpc_dictionary_set_uint64(check, "operation", 94);
                xpc_object_t check_reply = send_xpc_timeout(svc, check, 2000);
                if (!check_reply) {
                    printf("  !!! securityd appears DOWN after mutation at pos %d !!!\n", mut_pos);
                    crashes++;
                } else {
                    timeouts++;
                    xpc_release(check_reply);
                }
                xpc_release(check);
            } else {
                xpc_release(reply);
            }
            xpc_release(msg);
            usleep(100);
        }
        printf("  100 mutations: %d crashes, %d timeouts\n", crashes, timeouts);
    }

    printf("\n=== Complete ===\n");
    return 0;
}
