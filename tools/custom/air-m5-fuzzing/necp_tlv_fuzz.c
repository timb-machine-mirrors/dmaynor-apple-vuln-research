/*
 * necp_tlv_fuzz.c — Coverage-Guided NECP TLV Syscall Fuzzer
 *
 * Fuzzes the NECP client action TLV parser via syscall 502.
 * Uses libFuzzer for coverage-guided mutation of TLV payloads.
 *
 * The NECP TLV parser handles dozens of type codes with nested
 * structures. Previous testing used fixed TLV payloads and found
 * a kernel memory leak (~585 bytes/object). This fuzzer explores
 * the full TLV parsing surface for memory corruption bugs.
 *
 * Build:
 *   clang -fsanitize=fuzzer -g -O2 necp_tlv_fuzz.c -o necp_tlv_fuzz
 *
 * Run:
 *   ./necp_tlv_fuzz corpus/ -dict=necp_tlv.dict -max_len=4096
 *   ./necp_tlv_fuzz corpus/ -dict=necp_tlv.dict -max_len=4096 -jobs=4
 *
 * Authorized security research — MacBook Air M5 (T8142)
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/syscall.h>

/* NECP action codes (from XNU bsd/net/necp.h) */
#define NECP_CLIENT_ACTION_ADD              1
#define NECP_CLIENT_ACTION_REMOVE           2
#define NECP_CLIENT_ACTION_COPY_PARAMETERS  3
#define NECP_CLIENT_ACTION_COPY_RESULT      4
#define NECP_CLIENT_ACTION_COPY_LIST        5
#define NECP_CLIENT_ACTION_AGENT            6
#define NECP_CLIENT_ACTION_COPY_AGENT       7
#define NECP_CLIENT_ACTION_SET_DISPOSITION  8
#define NECP_CLIENT_ACTION_COPY_INTERFACE   9
#define NECP_CLIENT_ACTION_SIGN            10
#define NECP_CLIENT_ACTION_COPY_ROUTE_STATISTICS 11

#define MAX_ACTIONS 11
#define MAX_FDS 4  /* Pool of NECP fds to test cross-fd interactions */

/* Persistent fd pool — reused across iterations for speed */
static int necp_fds[MAX_FDS] = {-1, -1, -1, -1};
static int fds_initialized = 0;
static uint64_t iteration_count = 0;

/* Client IDs created during ADD, reused for other actions */
static uint8_t known_clients[16][16]; /* Up to 16 known client UUIDs */
static int num_known_clients = 0;

static void init_fds(void) {
    if (fds_initialized) return;
    for (int i = 0; i < MAX_FDS; i++) {
        necp_fds[i] = syscall(501, 0, 0); /* necp_open */
    }
    fds_initialized = 1;
}

/* Periodically close and reopen fds to test cleanup paths */
static void maybe_recycle_fd(int idx) {
    if (necp_fds[idx] >= 0) {
        close(necp_fds[idx]);
    }
    necp_fds[idx] = syscall(501, 0, 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 3) return 0;   /* Need: fd_sel + action + at least 1 byte TLV */
    if (size > 8192) return 0; /* Kernel rejects huge buffers anyway */

    init_fds();
    iteration_count++;

    /* Byte 0: fd selector + flags */
    int fd_idx = data[0] % MAX_FDS;
    int fd = necp_fds[fd_idx];
    if (fd < 0) {
        maybe_recycle_fd(fd_idx);
        fd = necp_fds[fd_idx];
        if (fd < 0) return 0;
    }

    /* Byte 1: action selector */
    uint8_t raw_action = data[1];
    int action;

    if (raw_action < 200) {
        /* Normal action range: cycle through valid actions */
        action = (raw_action % MAX_ACTIONS) + 1;
    } else {
        /* Fuzz invalid action codes — test bounds checking */
        action = raw_action;
    }

    /* Bytes 2+: TLV payload (the core fuzzing target) */
    const uint8_t *tlv_data = data + 2;
    size_t tlv_size = size - 2;

    /* Client ID — either use a known one or let the fuzzer provide one */
    uint8_t client_id[16];
    if (num_known_clients > 0 && (raw_action % 4) != 0) {
        /* 75% chance: use a previously created client ID */
        int cidx = raw_action % num_known_clients;
        memcpy(client_id, known_clients[cidx], 16);
    } else {
        /* 25% chance or no known clients: zero ID (kernel assigns on ADD) */
        memset(client_id, 0, sizeof(client_id));
    }

    /* Execute the syscall */
    uint8_t result_buf[4096];
    size_t result_len = sizeof(result_buf);

    int rc;

    switch (action) {
    case NECP_CLIENT_ACTION_ADD:
        /* ADD: TLV data defines the client parameters */
        rc = syscall(502, fd, NECP_CLIENT_ACTION_ADD,
                     client_id, sizeof(client_id),
                     tlv_data, tlv_size);
        if (rc == 0 && num_known_clients < 16) {
            /* Save the returned client ID for later operations */
            memcpy(known_clients[num_known_clients], client_id, 16);
            num_known_clients++;
        }
        break;

    case NECP_CLIENT_ACTION_REMOVE:
        /* REMOVE: client_id identifies which client to remove */
        rc = syscall(502, fd, NECP_CLIENT_ACTION_REMOVE,
                     client_id, sizeof(client_id),
                     NULL, 0);
        break;

    case NECP_CLIENT_ACTION_COPY_PARAMETERS:
    case NECP_CLIENT_ACTION_COPY_RESULT:
    case NECP_CLIENT_ACTION_COPY_LIST:
    case NECP_CLIENT_ACTION_COPY_AGENT:
    case NECP_CLIENT_ACTION_COPY_INTERFACE:
    case NECP_CLIENT_ACTION_COPY_ROUTE_STATISTICS:
        /* COPY variants: read data back from kernel */
        rc = syscall(502, fd, action,
                     client_id, sizeof(client_id),
                     result_buf, result_len);
        break;

    case NECP_CLIENT_ACTION_AGENT:
        /* AGENT: interact with network agents via TLV */
        rc = syscall(502, fd, NECP_CLIENT_ACTION_AGENT,
                     client_id, sizeof(client_id),
                     tlv_data, tlv_size);
        break;

    case NECP_CLIENT_ACTION_SET_DISPOSITION:
        /* SET_DISPOSITION: modify client properties */
        rc = syscall(502, fd, NECP_CLIENT_ACTION_SET_DISPOSITION,
                     client_id, sizeof(client_id),
                     tlv_data, tlv_size);
        break;

    case NECP_CLIENT_ACTION_SIGN:
        /* SIGN: cryptographic signing of client parameters */
        rc = syscall(502, fd, NECP_CLIENT_ACTION_SIGN,
                     client_id, sizeof(client_id),
                     tlv_data, tlv_size);
        break;

    default:
        /* Fuzz with invalid action code */
        rc = syscall(502, fd, action,
                     client_id, sizeof(client_id),
                     tlv_data, tlv_size);
        break;
    }

    /* Periodically recycle fds to exercise cleanup paths */
    if (iteration_count % 10000 == 0) {
        maybe_recycle_fd(fd_idx);
        num_known_clients = 0; /* Reset client tracking */
    }

    (void)rc;
    return 0;
}
