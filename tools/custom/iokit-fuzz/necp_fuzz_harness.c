/*
 * necp_fuzz_harness.c — NECP syscall fuzzer
 *
 * Fuzzes the NECP (Network Extension Control Policy) kernel interface
 * which is fully accessible from unprivileged userspace.
 *
 * Target syscalls:
 *   501: necp_open(flags, ...)
 *   502: necp_client_action(fd, action, client_id, client_id_len, buffer, buffer_size)
 *
 * Known attack surface (from Phase 8.1):
 *   - 28 valid actions (0-27)
 *   - Actions 1 (ADD), 4 (LIST), 5 (COPY), 13 (REMOVE) fully open
 *   - 225 MB/sec kernel alloc (temporary, reclaimed on close)
 *   - Agent UUID injection (no validation)
 *
 * Build: clang -g -fsanitize=fuzzer -o necp_fuzz necp_fuzz_harness.c
 * Run:   ./necp_fuzz -max_len=1024 -jobs=4 corpus/
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>

/* NECP actions from Phase 8.1 enumeration */
#define NECP_CLIENT_ACTION_ADD          1
#define NECP_CLIENT_ACTION_REMOVE       2
#define NECP_CLIENT_ACTION_COPY_PARAMS  3
#define NECP_CLIENT_ACTION_LIST         4
#define NECP_CLIENT_ACTION_COPY         5
#define NECP_CLIENT_ACTION_AGENT        6
#define NECP_CLIENT_ACTION_COPY_AGENT   7
#define NECP_CLIENT_ACTION_SET          8
#define NECP_CLIENT_ACTION_COPY_ROUTE   14
#define NECP_CLIENT_ACTION_UPDATE_CACHE 15
#define NECP_CLIENT_ACTION_SIGN         21
#define NECP_CLIENT_ACTION_GET_SIGNED   22

/* Keep one persistent fd to avoid exhaustion */
static int necp_fd = -1;
static uint8_t known_client_ids[16][16]; /* Store up to 16 client IDs */
static int num_clients = 0;

static void init_necp(void) {
    if (necp_fd >= 0) return;
    necp_fd = syscall(501, 0, 0); /* necp_open */
    if (necp_fd < 0) {
        fprintf(stderr, "necp_open failed\n");
    } else {
        fprintf(stderr, "necp_open: fd=%d\n", necp_fd);
    }
}

/*
 * Input format:
 *
 * Byte 0:       action (0-27, clamped)
 * Byte 1:       client_id source:
 *                 0 = zero client_id
 *                 1 = use stored client_id (from previous ADD)
 *                 2 = random client_id from fuzz data
 * Byte 2-3:     buffer_size hint (LE uint16)
 * Byte 4+:      buffer payload
 */

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 4) return 0;

    init_necp();
    if (necp_fd < 0) return 0;

    uint8_t action = data[0] % 28; /* 28 valid actions */
    uint8_t client_id_source = data[1] % 3;
    uint16_t buf_size_hint = (uint16_t)data[2] | ((uint16_t)data[3] << 8);

    const uint8_t *payload = data + 4;
    size_t payload_size = size - 4;

    /* Prepare client_id */
    uint8_t client_id[16] = {0};
    uint32_t client_id_len = 16;

    switch (client_id_source) {
    case 0: /* zero */
        break;
    case 1: /* stored from previous ADD */
        if (num_clients > 0) {
            int idx = (payload_size > 0 ? payload[0] : 0) % num_clients;
            memcpy(client_id, known_client_ids[idx], 16);
        }
        break;
    case 2: /* random from fuzz data */
        if (payload_size >= 16) {
            memcpy(client_id, payload, 16);
        }
        break;
    }

    /* Prepare buffer */
    size_t buffer_size = payload_size > 4096 ? 4096 : payload_size;
    if (buf_size_hint > 0 && buf_size_hint < buffer_size)
        buffer_size = buf_size_hint;

    uint8_t buffer[4096] = {0};
    if (buffer_size > 0 && payload_size > 0) {
        memcpy(buffer, payload, buffer_size > payload_size ? payload_size : buffer_size);
    }

    /* Call necp_client_action */
    int ret = syscall(502, necp_fd, action, client_id, client_id_len,
                      buffer, buffer_size);

    /* If ADD succeeded, store the client_id for future use */
    if (action == NECP_CLIENT_ACTION_ADD && ret == 0 && num_clients < 16) {
        memcpy(known_client_ids[num_clients], client_id, 16);
        num_clients++;
    }

    /* Periodically clean up clients to avoid fd exhaustion */
    if (num_clients >= 16) {
        /* Remove all clients */
        for (int i = 0; i < num_clients; i++) {
            syscall(502, necp_fd, NECP_CLIENT_ACTION_REMOVE,
                    known_client_ids[i], 16, NULL, 0);
        }
        num_clients = 0;
    }

    return 0;
}
