// ============================================================================
// Mach OOL Message Spray Primitive
// Tests kernel memory pinning via out-of-line message descriptors.
// Undelivered messages with OOL data pin kernel pages.
//
// Phase 18.4 — Mach Port Spray & OOL Message Primitives
// Target: macOS 26 Tahoe on MacBook Neo (A18 Pro)
// ============================================================================

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <sys/sysctl.h>
#include <time.h>
#include <unistd.h>

#define PAGE_SIZE 16384  // arm64

// --- Get current wired memory ---
static uint64_t get_wired_pages(void) {
    vm_statistics64_data_t vm_stat;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    host_statistics64(mach_host_self(), HOST_VM_INFO64,
                     (host_info64_t)&vm_stat, &count);
    return vm_stat.wire_count;
}

// --- OOL message structure ---
typedef struct {
    mach_msg_header_t header;
    mach_msg_body_t body;
    mach_msg_ool_descriptor_t ool;
} ool_msg_t;

// --- Test 1: Single port OOL spray ---
static void test_single_port_spray(size_t ool_size, int msg_count) {
    printf("=== Single Port OOL Spray ===\n");
    printf("  OOL size: %zu bytes, messages: %d\n\n", ool_size, msg_count);

    uint64_t wired_before = get_wired_pages();

    // Create receive port with large queue
    mach_port_t port;
    kern_return_t kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
    if (kr != KERN_SUCCESS) {
        printf("  [-] Port allocation failed: %s\n", mach_error_string(kr));
        return;
    }

    // Set large queue limit
    mach_port_limits_t limits = { .mpl_qlimit = MACH_PORT_QLIMIT_MAX };
    kr = mach_port_set_attributes(mach_task_self(), port, MACH_PORT_LIMITS_INFO,
                                  (mach_port_info_t)&limits, MACH_PORT_LIMITS_INFO_COUNT);
    if (kr != KERN_SUCCESS) {
        printf("  [-] Queue limit set failed: %s\n", mach_error_string(kr));
        return;
    }

    // Insert send right
    kr = mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND);
    if (kr != KERN_SUCCESS) {
        printf("  [-] Send right insert failed: %s\n", mach_error_string(kr));
        return;
    }

    // Allocate OOL data
    void *ool_data = malloc(ool_size);
    if (!ool_data) {
        printf("  [-] OOL data malloc failed\n");
        return;
    }
    memset(ool_data, 0xAA, ool_size);

    // Spray messages
    int sent = 0;
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    for (int i = 0; i < msg_count; i++) {
        ool_msg_t msg = {0};
        msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | MACH_MSGH_BITS_COMPLEX;
        msg.header.msgh_size = sizeof(msg);
        msg.header.msgh_remote_port = port;
        msg.header.msgh_local_port = MACH_PORT_NULL;
        msg.header.msgh_id = 0x41414141 + i;
        msg.body.msgh_descriptor_count = 1;
        msg.ool.address = ool_data;
        msg.ool.size = (mach_msg_size_t)ool_size;
        msg.ool.deallocate = 0;
        msg.ool.copy = MACH_MSG_VIRTUAL_COPY;
        msg.ool.type = MACH_MSG_OOL_DESCRIPTOR;

        kr = mach_msg(&msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT,
                     sizeof(msg), 0, MACH_PORT_NULL, 100, MACH_PORT_NULL);
        if (kr != KERN_SUCCESS) {
            if (kr == MACH_SEND_TIMED_OUT) {
                printf("  Queue full after %d messages (queue limit reached)\n", sent);
            } else {
                printf("  Send failed at msg %d: %s (%d)\n", i, mach_error_string(kr), kr);
            }
            break;
        }
        sent++;
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;

    uint64_t wired_after = get_wired_pages();
    uint64_t wired_delta = wired_after - wired_before;

    printf("  Sent: %d messages in %.3fs (%.0f msg/sec)\n", sent, elapsed,
           sent / elapsed);
    printf("  Wired pages delta: %llu (%llu KB)\n", wired_delta, wired_delta * PAGE_SIZE / 1024);
    printf("  Expected kernel memory: %zu KB\n", (size_t)sent * ool_size / 1024);
    printf("  Efficiency: %.1f%%\n",
           wired_delta > 0 ? (double)(sent * ool_size) / (wired_delta * PAGE_SIZE) * 100 : 0);

    // Cleanup: drain messages to free kernel memory
    printf("  [*] Draining messages to free kernel memory...\n");
    for (int i = 0; i < sent; i++) {
        struct {
            mach_msg_header_t header;
            mach_msg_body_t body;
            mach_msg_ool_descriptor_t ool;
            mach_msg_trailer_t trailer;
        } recv_msg;
        kr = mach_msg(&recv_msg.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT,
                     0, sizeof(recv_msg), port, 100, MACH_PORT_NULL);
        if (kr != KERN_SUCCESS) break;
        // Deallocate received OOL
        if (recv_msg.ool.address) {
            mach_vm_deallocate(mach_task_self(),
                              (mach_vm_address_t)recv_msg.ool.address,
                              recv_msg.ool.size);
        }
    }

    uint64_t wired_cleanup = get_wired_pages();
    printf("  Wired after cleanup: delta=%lld (should be ~0)\n",
           (int64_t)(wired_cleanup - wired_before));

    free(ool_data);
    mach_port_deallocate(mach_task_self(), port);
    mach_port_mod_refs(mach_task_self(), port, MACH_PORT_RIGHT_RECEIVE, -1);
}

// --- Test 2: Multi-port spray (many ports, one msg each) ---
static void test_multi_port_spray(size_t ool_size, int port_count) {
    printf("=== Multi-Port OOL Spray ===\n");
    printf("  OOL size: %zu bytes, ports: %d\n\n", ool_size, port_count);

    uint64_t wired_before = get_wired_pages();

    mach_port_t *ports = calloc(port_count, sizeof(mach_port_t));
    if (!ports) {
        printf("  [-] Port array malloc failed\n");
        return;
    }

    void *ool_data = malloc(ool_size);
    memset(ool_data, 0xBB, ool_size);

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    int created = 0;
    for (int i = 0; i < port_count; i++) {
        kern_return_t kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &ports[i]);
        if (kr != KERN_SUCCESS) {
            printf("  Port allocation failed at %d: %s\n", i, mach_error_string(kr));
            break;
        }

        kr = mach_port_insert_right(mach_task_self(), ports[i], ports[i], MACH_MSG_TYPE_MAKE_SEND);
        if (kr != KERN_SUCCESS) break;

        ool_msg_t msg = {0};
        msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | MACH_MSGH_BITS_COMPLEX;
        msg.header.msgh_size = sizeof(msg);
        msg.header.msgh_remote_port = ports[i];
        msg.header.msgh_local_port = MACH_PORT_NULL;
        msg.header.msgh_id = 0xBBBB0000 + i;
        msg.body.msgh_descriptor_count = 1;
        msg.ool.address = ool_data;
        msg.ool.size = (mach_msg_size_t)ool_size;
        msg.ool.deallocate = 0;
        msg.ool.copy = MACH_MSG_VIRTUAL_COPY;
        msg.ool.type = MACH_MSG_OOL_DESCRIPTOR;

        kr = mach_msg(&msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT,
                     sizeof(msg), 0, MACH_PORT_NULL, 100, MACH_PORT_NULL);
        if (kr != KERN_SUCCESS) {
            printf("  Send failed at port %d: %s\n", i, mach_error_string(kr));
            break;
        }
        created++;
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;

    uint64_t wired_after = get_wired_pages();
    uint64_t wired_delta = wired_after - wired_before;

    printf("  Created: %d ports with OOL in %.3fs (%.0f/sec)\n",
           created, elapsed, created / elapsed);
    printf("  Wired pages delta: %llu (%llu KB)\n", wired_delta, wired_delta * PAGE_SIZE / 1024);
    printf("  Expected: %zu KB\n", (size_t)created * ool_size / 1024);
    printf("  Per-port overhead: ~%llu bytes\n",
           created > 0 ? (wired_delta * PAGE_SIZE) / created : 0);

    // Cleanup: destroy ports to free kernel memory
    printf("  [*] Destroying ports...\n");
    for (int i = 0; i < created; i++) {
        mach_port_destroy(mach_task_self(), ports[i]);
    }

    uint64_t wired_cleanup = get_wired_pages();
    printf("  Wired after cleanup: delta=%lld\n", (int64_t)(wired_cleanup - wired_before));

    free(ool_data);
    free(ports);
}

// --- Test 3: Maximum OOL message size ---
static void test_max_ool_size(void) {
    printf("=== Maximum OOL Message Size ===\n\n");

    mach_port_t port;
    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
    mach_port_limits_t limits = { .mpl_qlimit = MACH_PORT_QLIMIT_MAX };
    mach_port_set_attributes(mach_task_self(), port, MACH_PORT_LIMITS_INFO,
                            (mach_port_info_t)&limits, MACH_PORT_LIMITS_INFO_COUNT);
    mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND);

    // Test various OOL sizes
    size_t sizes[] = {
        4096,        // 4KB
        65536,       // 64KB
        262144,      // 256KB
        1048576,     // 1MB
        4194304,     // 4MB
        16777216,    // 16MB
        33554432,    // 32MB
        67108864,    // 64MB
        134217728,   // 128MB
    };

    for (int i = 0; i < sizeof(sizes)/sizeof(sizes[0]); i++) {
        size_t sz = sizes[i];
        void *data = malloc(sz);
        if (!data) {
            printf("  %8zu KB → malloc failed\n", sz / 1024);
            continue;
        }
        memset(data, 0xCC, sz);

        ool_msg_t msg = {0};
        msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | MACH_MSGH_BITS_COMPLEX;
        msg.header.msgh_size = sizeof(msg);
        msg.header.msgh_remote_port = port;
        msg.header.msgh_local_port = MACH_PORT_NULL;
        msg.header.msgh_id = 0xCCCC0000;
        msg.body.msgh_descriptor_count = 1;
        msg.ool.address = data;
        msg.ool.size = (mach_msg_size_t)sz;
        msg.ool.deallocate = 0;
        msg.ool.copy = MACH_MSG_VIRTUAL_COPY;
        msg.ool.type = MACH_MSG_OOL_DESCRIPTOR;

        kern_return_t kr = mach_msg(&msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT,
                                   sizeof(msg), 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL);

        printf("  %8zu KB → %s (%d)\n", sz / 1024,
               kr == KERN_SUCCESS ? "SUCCESS" : mach_error_string(kr), kr);

        // Drain if sent
        if (kr == KERN_SUCCESS) {
            struct {
                mach_msg_header_t header;
                mach_msg_body_t body;
                mach_msg_ool_descriptor_t ool;
                mach_msg_trailer_t trailer;
            } recv;
            mach_msg(&recv.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT,
                    0, sizeof(recv), port, 100, MACH_PORT_NULL);
            if (recv.ool.address)
                mach_vm_deallocate(mach_task_self(),
                                  (mach_vm_address_t)recv.ool.address, recv.ool.size);
        }

        free(data);
    }

    mach_port_destroy(mach_task_self(), port);
}

// --- Test 4: Port right extraction ---
static void test_port_right_extraction(void) {
    printf("=== Port Right Extraction from Unprivileged ===\n\n");

    // Test mach_port_extract_right
    mach_port_t port;
    kern_return_t kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
    printf("  Allocated port: %u\n", port);

    // Insert send right
    mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND);

    // Extract right
    mach_port_t extracted;
    mach_msg_type_name_t extracted_type;
    kr = mach_port_extract_right(mach_task_self(), port,
                                 MACH_MSG_TYPE_MAKE_SEND,
                                 &extracted, &extracted_type);
    printf("  Extract MAKE_SEND: %s (type=%d)\n",
           kr == KERN_SUCCESS ? "SUCCESS" : mach_error_string(kr), extracted_type);

    kr = mach_port_extract_right(mach_task_self(), port,
                                 MACH_MSG_TYPE_COPY_SEND,
                                 &extracted, &extracted_type);
    printf("  Extract COPY_SEND: %s (type=%d)\n",
           kr == KERN_SUCCESS ? "SUCCESS" : mach_error_string(kr), extracted_type);

    // Test extract from bootstrap port
    mach_port_t bootstrap;
    task_get_bootstrap_port(mach_task_self(), &bootstrap);
    printf("  Bootstrap port: %u\n", bootstrap);

    kr = mach_port_extract_right(mach_task_self(), bootstrap,
                                 MACH_MSG_TYPE_COPY_SEND,
                                 &extracted, &extracted_type);
    printf("  Extract from bootstrap: %s\n",
           kr == KERN_SUCCESS ? "SUCCESS" : mach_error_string(kr));

    // Test port space enumeration
    printf("\n  [*] Port space stats:\n");
    ipc_info_space_basic_t space_info;
    ipc_info_name_t *table;
    mach_msg_type_number_t table_count;
    ipc_info_tree_name_t *tree;
    mach_msg_type_number_t tree_count;

    kr = mach_port_space_basic_info(mach_task_self(), &space_info);
    if (kr == KERN_SUCCESS) {
        printf("    genno_mask: 0x%x\n", space_info.iisb_genno_mask);
        printf("    table_size: %u\n", space_info.iisb_table_size);
        printf("    table_next: %u\n", space_info.iisb_table_next);
        printf("    table_inuse: %u\n", space_info.iisb_table_inuse);
        printf("    reserved[0]: %u\n", space_info.iisb_reserved[0]);
        printf("    reserved[1]: %u\n", space_info.iisb_reserved[1]);
    } else {
        printf("    space_basic_info: %s\n", mach_error_string(kr));
    }

    mach_port_destroy(mach_task_self(), port);
}

// --- Test 5: Sustained memory pressure via OOL spray ---
static void test_sustained_pressure(int duration_sec) {
    printf("=== Sustained OOL Memory Pressure (%ds) ===\n\n", duration_sec);

    uint64_t wired_before = get_wired_pages();

    // Create many ports, each with maximum OOL messages
    int total_ports = 0;
    int total_msgs = 0;
    size_t total_ool = 0;
    mach_port_t ports[1000];

    struct timespec start, end, now;
    clock_gettime(CLOCK_MONOTONIC, &start);

    size_t ool_size = 1048576; // 1MB
    void *ool_data = malloc(ool_size);
    memset(ool_data, 0xDD, ool_size);

    while (total_ports < 1000) {
        clock_gettime(CLOCK_MONOTONIC, &now);
        double elapsed = (now.tv_sec - start.tv_sec) + (now.tv_nsec - start.tv_nsec) / 1e9;
        if (elapsed >= duration_sec) break;

        kern_return_t kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &ports[total_ports]);
        if (kr != KERN_SUCCESS) break;

        mach_port_limits_t limits = { .mpl_qlimit = MACH_PORT_QLIMIT_MAX };
        mach_port_set_attributes(mach_task_self(), ports[total_ports], MACH_PORT_LIMITS_INFO,
                                (mach_port_info_t)&limits, MACH_PORT_LIMITS_INFO_COUNT);
        mach_port_insert_right(mach_task_self(), ports[total_ports], ports[total_ports],
                              MACH_MSG_TYPE_MAKE_SEND);

        // Fill queue
        for (int m = 0; m < 5; m++) {
            ool_msg_t msg = {0};
            msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | MACH_MSGH_BITS_COMPLEX;
            msg.header.msgh_size = sizeof(msg);
            msg.header.msgh_remote_port = ports[total_ports];
            msg.header.msgh_local_port = MACH_PORT_NULL;
            msg.header.msgh_id = 0xDDDD0000;
            msg.body.msgh_descriptor_count = 1;
            msg.ool.address = ool_data;
            msg.ool.size = (mach_msg_size_t)ool_size;
            msg.ool.deallocate = 0;
            msg.ool.copy = MACH_MSG_VIRTUAL_COPY;
            msg.ool.type = MACH_MSG_OOL_DESCRIPTOR;

            kr = mach_msg(&msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT,
                         sizeof(msg), 0, MACH_PORT_NULL, 10, MACH_PORT_NULL);
            if (kr != KERN_SUCCESS) break;
            total_msgs++;
            total_ool += ool_size;
        }

        total_ports++;

        // Report progress every 100 ports
        if (total_ports % 100 == 0) {
            uint64_t wired_now = get_wired_pages();
            printf("  [%d ports, %d msgs] Wired: +%llu pages (+%llu MB), OOL: %zu MB\n",
                   total_ports, total_msgs,
                   wired_now - wired_before,
                   (wired_now - wired_before) * PAGE_SIZE / (1024*1024),
                   total_ool / (1024*1024));
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;

    uint64_t wired_after = get_wired_pages();
    uint64_t wired_delta = wired_after - wired_before;

    printf("\n  RESULT:\n");
    printf("    Ports: %d\n", total_ports);
    printf("    Messages: %d\n", total_msgs);
    printf("    OOL data: %zu MB\n", total_ool / (1024*1024));
    printf("    Wired delta: %llu pages (%llu MB)\n",
           wired_delta, wired_delta * PAGE_SIZE / (1024*1024));
    printf("    Time: %.3fs\n", elapsed);
    printf("    Rate: %.0f msgs/sec, %.1f MB/sec pinned\n",
           total_msgs / elapsed, total_ool / elapsed / (1024*1024));

    // Cleanup
    printf("  [*] Cleaning up %d ports...\n", total_ports);
    for (int i = 0; i < total_ports; i++) {
        mach_port_destroy(mach_task_self(), ports[i]);
    }

    uint64_t wired_cleanup = get_wired_pages();
    printf("  Wired after cleanup: delta=%lld\n", (int64_t)(wired_cleanup - wired_before));

    free(ool_data);
}

static void usage(void) {
    printf("Usage: mach_ool_spray <test> [args]\n\n");
    printf("  single <ool_kb> <count>  — Single port OOL spray\n");
    printf("  multi <ool_kb> <ports>   — Multi-port OOL spray\n");
    printf("  maxsize                  — Test maximum OOL message size\n");
    printf("  rights                   — Test port right extraction\n");
    printf("  pressure <seconds>       — Sustained memory pressure\n");
    printf("  all                      — Run all tests with defaults\n");
}

int main(int argc, const char *argv[]) {
    if (argc < 2) { usage(); return 1; }

    if (strcmp(argv[1], "single") == 0) {
        size_t ool_kb = argc > 2 ? atoi(argv[2]) : 256;
        int count = argc > 3 ? atoi(argv[3]) : 100;
        test_single_port_spray(ool_kb * 1024, count);
    } else if (strcmp(argv[1], "multi") == 0) {
        size_t ool_kb = argc > 2 ? atoi(argv[2]) : 64;
        int ports = argc > 3 ? atoi(argv[3]) : 500;
        test_multi_port_spray(ool_kb * 1024, ports);
    } else if (strcmp(argv[1], "maxsize") == 0) {
        test_max_ool_size();
    } else if (strcmp(argv[1], "rights") == 0) {
        test_port_right_extraction();
    } else if (strcmp(argv[1], "pressure") == 0) {
        int secs = argc > 2 ? atoi(argv[2]) : 5;
        test_sustained_pressure(secs);
    } else if (strcmp(argv[1], "all") == 0) {
        test_max_ool_size();
        printf("\n%s\n\n", "============================================================");
        test_port_right_extraction();
        printf("\n%s\n\n", "============================================================");
        test_single_port_spray(256 * 1024, 5); // 256KB × 5
        printf("\n%s\n\n", "============================================================");
        test_multi_port_spray(64 * 1024, 200); // 64KB × 200 ports
        printf("\n%s\n\n", "============================================================");
        test_sustained_pressure(3); // 3 seconds
    } else {
        usage();
        return 1;
    }

    return 0;
}
