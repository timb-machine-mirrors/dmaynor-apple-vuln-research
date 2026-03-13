/*
 * mach_msg2_probe.c — mach_msg2_trap deep probe for MacBook Neo (A18 Pro)
 *
 * Tests the new IPC fast path, option bit manipulation, retry paths,
 * and edge cases in the mach_msg2 implementation.
 *
 * mach_msg2_trap has slot -47 (0x2f) and is the primary IPC mechanism
 * for ALL Mach messages, XPC services, and MIG calls.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <mach/mach.h>
#include <mach/mach_error.h>
#include <mach/mach_vm.h>
#include <mach/message.h>
#include <sys/time.h>
#include <dispatch/dispatch.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <signal.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static uint64_t now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

/* mach_msg2_trap is at trap -47. We can call it via mach_msg2 or
 * directly through the syscall interface. The kernel expects:
 *   mach_msg2_trap(data, options, msgh_bits, send_size, rcv_size,
 *                  rcv_name, timeout, priority)
 */

/* ========================================= */
/* Test 1: Basic mach_msg2 send/receive      */
/* ========================================= */
static void test_basic_msg2(void) {
    printf("\n=== Test 1: Basic mach_msg2 send/receive ===\n");

    mach_port_t port;
    kern_return_t kr;

    /* Create a local port for testing */
    kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
    if (kr != KERN_SUCCESS) {
        printf("  port_allocate: %s\n", mach_error_string(kr));
        return;
    }

    /* Insert send right */
    kr = mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND);
    if (kr != KERN_SUCCESS) {
        printf("  insert_right: %s\n", mach_error_string(kr));
        mach_port_deallocate(mach_task_self(), port);
        return;
    }

    /* Send a simple message */
    struct {
        mach_msg_header_t header;
        char body[64];
    } msg = {0};

    msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
    msg.header.msgh_size = sizeof(msg);
    msg.header.msgh_remote_port = port;
    msg.header.msgh_local_port = MACH_PORT_NULL;
    msg.header.msgh_id = 0x41414141;
    memset(msg.body, 'A', sizeof(msg.body));

    /* Use mach_msg which internally uses mach_msg2_trap */
    kr = mach_msg(&msg.header, MACH_SEND_MSG, sizeof(msg), 0,
                  MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
    printf("  send: %s (%d)\n", mach_error_string(kr), kr);

    /* Receive it */
    struct {
        mach_msg_header_t header;
        char body[256];
    } rcv = {0};

    kr = mach_msg(&rcv.header, MACH_RCV_MSG, 0, sizeof(rcv),
                  port, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
    printf("  recv: %s (%d), id=0x%x, size=%d\n",
           mach_error_string(kr), kr, rcv.header.msgh_id, rcv.header.msgh_size);

    /* Measure msg2 send-only throughput (queue up messages, drain later) */
    int count = 1000;
    uint64_t t0 = now_us();
    for (int i = 0; i < count; i++) {
        msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
        msg.header.msgh_size = sizeof(msg);
        msg.header.msgh_remote_port = port;
        msg.header.msgh_local_port = MACH_PORT_NULL;
        msg.header.msgh_id = i;

        kr = mach_msg(&msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT,
                      sizeof(msg), 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
        if (kr != KERN_SUCCESS) {
            printf("  send loop failed at %d: %s (0x%x)\n", i, mach_error_string(kr), kr);
            count = i;
            break;
        }
    }
    uint64_t dt = now_us() - t0;
    printf("  Throughput: %d sends in %.1f ms = %.0f msg/sec\n",
           count, dt/1000.0, count > 0 ? count * 1000000.0 / dt : 0);

    /* Drain */
    for (int i = 0; i < count; i++) {
        kr = mach_msg(&rcv.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(rcv),
                      port, 0, MACH_PORT_NULL);
        if (kr != KERN_SUCCESS) break;
    }

    mach_port_destroy(mach_task_self(), port);
}

/* ========================================= */
/* Test 2: Option bit edge cases             */
/* ========================================= */
static void test_option_bits(void) {
    printf("\n=== Test 2: Option bit edge cases ===\n");

    mach_port_t port;
    kern_return_t kr;
    kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
    if (kr != KERN_SUCCESS) return;
    mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND);

    struct {
        mach_msg_header_t header;
        char body[32];
    } msg = {0};

    /* Test various option flag combinations */
    /* mach_msg2_internal masks options with 0xFFFFFBBF (clears bits 6 and 10) */
    /* Bits: MACH_SEND_MSG=1, MACH_RCV_MSG=2, MACH_SEND_TIMEOUT=0x40, etc. */
    uint32_t test_options[] = {
        MACH_SEND_MSG,                           /* 0x1 - normal send */
        MACH_SEND_MSG | 0x40,                    /* with timeout bit */
        MACH_SEND_MSG | 0x400,                   /* bit 10 (cleared by mask) */
        MACH_SEND_MSG | 0x440,                   /* both cleared bits */
        MACH_SEND_MSG | 0x4441,                  /* retry mask bits */
        MACH_SEND_MSG | 0x80000000,              /* high bit */
        MACH_SEND_MSG | 0x7FFFFFFF,              /* all bits except high */
        MACH_SEND_MSG | MACH_SEND_TIMEOUT,       /* with proper timeout */
        MACH_RCV_MSG | MACH_RCV_TIMEOUT,         /* receive only with timeout */
        MACH_SEND_MSG | MACH_RCV_MSG | MACH_RCV_TIMEOUT, /* combined with timeout */
        0,                                        /* no operation */
        0xFFFFFFFF & ~MACH_RCV_MSG,              /* all bits except recv (avoid block) */
    };

    for (int i = 0; i < 12; i++) {
        msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
        msg.header.msgh_size = sizeof(msg);
        msg.header.msgh_remote_port = port;
        msg.header.msgh_local_port = MACH_PORT_NULL;
        msg.header.msgh_id = 0xBEEF;

        kr = mach_msg(&msg.header, test_options[i], sizeof(msg), sizeof(msg),
                      port, 0, MACH_PORT_NULL);
        printf("  options=0x%08x: %s (0x%x)\n",
               test_options[i], mach_error_string(kr), kr);

        /* Drain if needed */
        if (kr == KERN_SUCCESS && (test_options[i] & MACH_SEND_MSG)) {
            mach_msg_header_t drain = {0};
            mach_msg(&drain, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(drain),
                     port, 0, MACH_PORT_NULL);
        }
    }

    mach_port_destroy(mach_task_self(), port);
}

/* ========================================= */
/* Test 3: Message size edge cases           */
/* ========================================= */
static void test_msg_sizes(void) {
    printf("\n=== Test 3: Message size edge cases ===\n");

    mach_port_t port;
    kern_return_t kr;
    kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
    if (kr != KERN_SUCCESS) return;
    mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND);

    /* Test undersized messages */
    int sizes[] = {0, 4, 8, 16, 24, sizeof(mach_msg_header_t),
                   sizeof(mach_msg_header_t)+1, 64, 256, 1024, 4096,
                   8192, 16384, 65536};

    for (int s = 0; s < 14; s++) {
        char *buf = calloc(1, sizes[s] > 0 ? sizes[s] : 1);
        mach_msg_header_t *hdr = (mach_msg_header_t*)buf;

        if ((size_t)sizes[s] >= sizeof(mach_msg_header_t)) {
            hdr->msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
            hdr->msgh_size = sizes[s];
            hdr->msgh_remote_port = port;
            hdr->msgh_local_port = MACH_PORT_NULL;
            hdr->msgh_id = 0xDEAD;
        }

        kr = mach_msg(hdr, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizes[s], 0,
                      MACH_PORT_NULL, 0, MACH_PORT_NULL);
        printf("  size=%5d: %s (0x%x)\n", sizes[s], mach_error_string(kr), kr);

        if (kr == KERN_SUCCESS) {
            mach_msg_header_t drain = {0};
            mach_msg(&drain, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, 65536,
                     port, 0, MACH_PORT_NULL);
        }
        free(buf);
    }

    mach_port_destroy(mach_task_self(), port);
}

/* ========================================= */
/* Test 4: Complex message (OOL, ports)      */
/* ========================================= */
static void test_complex_msg(void) {
    printf("\n=== Test 4: Complex messages (OOL + port descriptors) ===\n");

    mach_port_t port;
    kern_return_t kr;
    kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
    if (kr != KERN_SUCCESS) return;
    mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND);

    /* Test: send OOL memory */
    struct {
        mach_msg_header_t header;
        mach_msg_body_t body;
        mach_msg_ool_descriptor_t ool;
    } ool_msg = {0};

    char ool_data[4096];
    memset(ool_data, 0xCC, sizeof(ool_data));

    ool_msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | MACH_MSGH_BITS_COMPLEX;
    ool_msg.header.msgh_size = sizeof(ool_msg);
    ool_msg.header.msgh_remote_port = port;
    ool_msg.header.msgh_local_port = MACH_PORT_NULL;
    ool_msg.header.msgh_id = 0xF00D;
    ool_msg.body.msgh_descriptor_count = 1;
    ool_msg.ool.address = ool_data;
    ool_msg.ool.size = sizeof(ool_data);
    ool_msg.ool.deallocate = 0;
    ool_msg.ool.copy = MACH_MSG_VIRTUAL_COPY;
    ool_msg.ool.type = MACH_MSG_OOL_DESCRIPTOR;

    kr = mach_msg(&ool_msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(ool_msg), 0,
                  MACH_PORT_NULL, 0, MACH_PORT_NULL);
    printf("  OOL 4KB send: %s (0x%x)\n", mach_error_string(kr), kr);

    /* Test: send port descriptor */
    struct {
        mach_msg_header_t header;
        mach_msg_body_t body;
        mach_msg_port_descriptor_t port_desc;
    } port_msg = {0};

    mach_port_t extra;
    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &extra);

    port_msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | MACH_MSGH_BITS_COMPLEX;
    port_msg.header.msgh_size = sizeof(port_msg);
    port_msg.header.msgh_remote_port = port;
    port_msg.header.msgh_local_port = MACH_PORT_NULL;
    port_msg.header.msgh_id = 0xBAAD;
    port_msg.body.msgh_descriptor_count = 1;
    port_msg.port_desc.name = extra;
    port_msg.port_desc.disposition = MACH_MSG_TYPE_MOVE_RECEIVE;
    port_msg.port_desc.type = MACH_MSG_PORT_DESCRIPTOR;

    kr = mach_msg(&port_msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(port_msg), 0,
                  MACH_PORT_NULL, 0, MACH_PORT_NULL);
    printf("  Port descriptor send: %s (0x%x)\n", mach_error_string(kr), kr);

    /* Test: large OOL (trying to find limits) */
    size_t ool_sizes[] = {0, 1, 4096, 65536, 1048576, 16*1048576};
    for (int i = 0; i < 6; i++) {
        void *big = NULL;
        if (ool_sizes[i] > 0) {
            big = calloc(1, ool_sizes[i]);
            if (!big) { printf("  OOL %zuKB: calloc failed\n", ool_sizes[i]/1024); continue; }
        }

        ool_msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | MACH_MSGH_BITS_COMPLEX;
        ool_msg.header.msgh_size = sizeof(ool_msg);
        ool_msg.header.msgh_remote_port = port;
        ool_msg.header.msgh_local_port = MACH_PORT_NULL;
        ool_msg.body.msgh_descriptor_count = 1;
        ool_msg.ool.address = big;
        ool_msg.ool.size = (mach_msg_size_t)ool_sizes[i];
        ool_msg.ool.deallocate = 0;
        ool_msg.ool.copy = MACH_MSG_VIRTUAL_COPY;
        ool_msg.ool.type = MACH_MSG_OOL_DESCRIPTOR;

        kr = mach_msg(&ool_msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(ool_msg), 0,
                      MACH_PORT_NULL, 0, MACH_PORT_NULL);
        printf("  OOL %7zuKB: %s (0x%x)\n", ool_sizes[i]/1024, mach_error_string(kr), kr);

        if (kr == KERN_SUCCESS) {
            /* Drain */
            char drain[256];
            mach_msg((mach_msg_header_t*)drain, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(drain),
                     port, 0, MACH_PORT_NULL);
        }
        free(big);
    }

    /* Test: corrupt descriptor count */
    printf("\n  --- Corrupt descriptor counts ---\n");
    struct {
        mach_msg_header_t header;
        mach_msg_body_t body;
        char pad[64];
    } corrupt_msg = {0};

    int desc_counts[] = {0, 1, 2, 10, 100, 0x7FFFFFFF, -1};
    for (int i = 0; i < 7; i++) {
        corrupt_msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | MACH_MSGH_BITS_COMPLEX;
        corrupt_msg.header.msgh_size = sizeof(corrupt_msg);
        corrupt_msg.header.msgh_remote_port = port;
        corrupt_msg.header.msgh_local_port = MACH_PORT_NULL;
        corrupt_msg.header.msgh_id = 0xBAD0;
        corrupt_msg.body.msgh_descriptor_count = desc_counts[i];

        kr = mach_msg(&corrupt_msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT,
                      sizeof(corrupt_msg), 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
        printf("    desc_count=%11d: %s (0x%x)\n", desc_counts[i], mach_error_string(kr), kr);

        if (kr == KERN_SUCCESS) {
            char drain[256];
            mach_msg((mach_msg_header_t*)drain, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(drain),
                     port, 0, MACH_PORT_NULL);
        }
    }

    mach_port_destroy(mach_task_self(), port);
}

/* ========================================= */
/* Test 5: __crossarch_trap (syscall 38)     */
/* ========================================= */
static void test_crossarch_trap(void) {
    printf("\n=== Test 5: __crossarch_trap (syscall 38) ===\n");

    /* __crossarch_trap is BSD syscall 38 (0x26) — completely undocumented */
    /* Try invoking it with various argument combinations */

    struct {
        long a0, a1, a2, a3;
        const char *desc;
    } tests[] = {
        {0, 0, 0, 0, "all zeros"},
        {1, 0, 0, 0, "a0=1"},
        {0, 1, 0, 0, "a0=0, a1=1"},
        {-1, -1, -1, -1, "all -1"},
        {0x41414141, 0, 0, 0, "a0=AAAA"},
        {getpid(), 0, 0, 0, "a0=self_pid"},
        {mach_task_self(), 0, 0, 0, "a0=task_self"},
        {0, 0, 0, 0x80000000, "a3=high_bit"},
    };

    for (int i = 0; i < 8; i++) {
        errno = 0;
        long ret = syscall(38, tests[i].a0, tests[i].a1, tests[i].a2, tests[i].a3);
        printf("  %s: ret=%ld errno=%d (%s)\n",
               tests[i].desc, ret, errno, strerror(errno));
    }

    /* Test wider argument range */
    printf("\n  --- Argument sweep ---\n");
    for (int op = 0; op < 32; op++) {
        errno = 0;
        long ret = syscall(38, op, 0, 0, 0);
        if (ret != -1 || errno != ENOSYS)  /* Only print non-ENOSYS responses */
            printf("  op=%2d: ret=%ld errno=%d (%s)\n", op, ret, errno, strerror(errno));
    }

    /* Check if it's related to Rosetta */
    printf("\n  --- Rosetta relation test ---\n");
    errno = 0;
    /* sysctl to check if Rosetta is available */
    int ret;
    size_t len = sizeof(ret);
    if (sysctlbyname("sysctl.proc_translated", &ret, &len, NULL, 0) == 0) {
        printf("  proc_translated: %d (0=native, 1=rosetta)\n", ret);
    } else {
        printf("  proc_translated: not available (%s)\n", strerror(errno));
    }
}

/* ========================================= */
/* Test 6: MIG routine accessibility         */
/* ========================================= */
static void test_mig_routines(void) {
    printf("\n=== Test 6: MIG Routine Accessibility ===\n");

    /* Test key MIG routines via their standard API wrappers */

    kern_return_t kr;

    /* mach_host: host_info */
    host_basic_info_data_t hinfo;
    mach_msg_type_number_t cnt = HOST_BASIC_INFO_COUNT;
    kr = host_info(mach_host_self(), HOST_BASIC_INFO, (host_info_t)&hinfo, &cnt);
    printf("  host_info: %s (cpu_type=%d, ncpus=%d, phys_mem=%llu MB)\n",
           mach_error_string(kr), hinfo.cpu_type, hinfo.max_cpus,
           hinfo.max_mem / 1048576);

    /* mach_host: host_statistics64 */
    vm_statistics64_data_t vmstat;
    cnt = HOST_VM_INFO64_COUNT;
    kr = host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vmstat, &cnt);
    printf("  host_statistics64: %s (free=%u, active=%u, wired=%u)\n",
           mach_error_string(kr),
           vmstat.free_count, vmstat.active_count, vmstat.wire_count);

    /* task: task_info */
    struct task_basic_info tinfo;
    cnt = TASK_BASIC_INFO_COUNT;
    kr = task_info(mach_task_self(), TASK_BASIC_INFO, (task_info_t)&tinfo, &cnt);
    printf("  task_info: %s (vsize=%lu MB, rsize=%lu MB)\n",
           mach_error_string(kr),
           tinfo.virtual_size / 1048576, tinfo.resident_size / 1048576);

    /* mach_vm: vm_region (non-recursive, simpler) */
    mach_vm_address_t addr = 0;
    mach_vm_size_t size = 0;
    vm_region_basic_info_data_64_t rinfo;
    cnt = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t obj;
    int regions = 0;

    while (regions < 500) {
        cnt = VM_REGION_BASIC_INFO_COUNT_64;
        kr = mach_vm_region(mach_task_self(), &addr, &size, VM_REGION_BASIC_INFO_64,
                            (vm_region_info_t)&rinfo, &cnt, &obj);
        if (kr != KERN_SUCCESS) break;
        regions++;
        addr += size;
        if (addr == 0) break;
    }
    printf("  vm_region: %d regions enumerated\n", regions);

    /* Test the new MIG routine: mach_vm_deferred_reclamation_buffer_query */
    /* This is in the mach_vm subsystem and should be accessible with task_read_t */
    printf("\n  --- New macOS 26 MIG routines ---\n");

    /* Try to get deferred reclamation buffer info on our own task */
    /* Note: buf_addr/buf_size would be used for deferred reclamation query
     * but we don't have the MIG routine binding available */
    /* MIG routine ID: mach_vm subsystem (4800) + offset for new routine */
    /* We can test via the task port directly */

    /* Test: mach_memory_entry page counts */
    mach_vm_address_t test_addr;
    kr = mach_vm_allocate(mach_task_self(), &test_addr, 4096*10, VM_FLAGS_ANYWHERE);
    if (kr == KERN_SUCCESS) {
        /* Touch some pages */
        memset((void*)test_addr, 0xAA, 4096*5);

        /* Create memory entry */
        mach_port_t entry;
        memory_object_size_t entry_size = 4096*10;
        kr = mach_make_memory_entry_64(mach_task_self(), &entry_size, test_addr,
                                        VM_PROT_READ, &entry, MACH_PORT_NULL);
        printf("  memory_entry create: %s (size=%llu)\n", mach_error_string(kr), entry_size);

        if (kr == KERN_SUCCESS) {
            /* Try to get page counts (new in macOS 26) */
            /* This would use MIG routine mach_memory_entry_get_page_counts */
            /* For now, just verify the entry is valid */
            printf("  memory_entry port: 0x%x\n", entry);
            mach_port_deallocate(mach_task_self(), entry);
        }
        mach_vm_deallocate(mach_task_self(), test_addr, 4096*10);
    }

    /* Test: port operations (new fast-path traps) */
    printf("\n  --- Port type/notification fast-path traps ---\n");
    mach_port_t test_port;
    kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &test_port);
    if (kr == KERN_SUCCESS) {
        /* mach_port_type (trap -76) */
        mach_port_type_t type;
        kr = mach_port_type(mach_task_self(), test_port, &type);
        printf("  port_type: %s (type=0x%x)\n", mach_error_string(kr), type);

        /* Request notification (trap -77) */
        mach_port_t prev;
        kr = mach_port_request_notification(mach_task_self(), test_port,
                                             MACH_NOTIFY_NO_SENDERS, 0,
                                             test_port, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev);
        printf("  request_notification(NO_SENDERS): %s\n", mach_error_string(kr));

        mach_port_destroy(mach_task_self(), test_port);
    }

    /* Test: port guard operations */
    printf("\n  --- Port guard operations ---\n");
    kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &test_port);
    if (kr == KERN_SUCCESS) {
        /* Guard the port */
        uint64_t guard_val = 0xDEADBEEFCAFEBABE;
        kr = mach_port_guard(mach_task_self(), test_port, guard_val, 1);
        printf("  port_guard: %s\n", mach_error_string(kr));

        /* Try to deallocate guarded port (should fail) */
        kr = mach_port_deallocate(mach_task_self(), test_port);
        printf("  deallocate guarded: %s\n", mach_error_string(kr));

        /* Unguard with wrong value */
        kr = mach_port_unguard(mach_task_self(), test_port, 0x1234);
        printf("  unguard(wrong): %s\n", mach_error_string(kr));

        /* Unguard with correct value */
        kr = mach_port_unguard(mach_task_self(), test_port, guard_val);
        printf("  unguard(correct): %s\n", mach_error_string(kr));

        mach_port_destroy(mach_task_self(), test_port);
    }
}

/* ========================================= */
/* Test 7: Voucher trap probing              */
/* ========================================= */
static void test_voucher_traps(void) {
    printf("\n=== Test 7: Voucher trap probing ===\n");

    kern_return_t kr;

    /* host_create_mach_voucher_trap (-70) */
    /* Test with minimal recipe */
    mach_port_t voucher = MACH_PORT_NULL;
    uint8_t recipe[128] = {0};

    /* Empty recipe */
    kr = host_create_mach_voucher(mach_host_self(), recipe, 0, &voucher);
    printf("  host_create_mach_voucher(empty): %s (voucher=0x%x)\n",
           mach_error_string(kr), voucher);
    if (voucher != MACH_PORT_NULL)
        mach_port_deallocate(mach_task_self(), voucher);

    /* Recipe with bogus type */
    struct {
        uint32_t key;
        uint32_t command;
        uint32_t previous_voucher;
        uint32_t content_size;
    } *entry = (void*)recipe;

    /* Test voucher creation rate */
    int count = 0;
    uint64_t t0 = now_us();
    for (int i = 0; i < 1000; i++) {
        voucher = MACH_PORT_NULL;
        kr = host_create_mach_voucher(mach_host_self(), recipe, 0, &voucher);
        if (kr != KERN_SUCCESS) break;
        count++;
        if (voucher != MACH_PORT_NULL)
            mach_port_deallocate(mach_task_self(), voucher);
    }
    uint64_t dt = now_us() - t0;
    printf("  Voucher creation: %d in %.1f ms (%.0f/sec)\n",
           count, dt/1000.0, count * 1000000.0 / dt);

    /* Recipe with various key types */
    uint32_t keys[] = {0, 1, 2, 3, 4, 0x41414141, 0xFFFFFFFF};
    for (int i = 0; i < 7; i++) {
        memset(recipe, 0, sizeof(recipe));
        entry->key = keys[i];
        entry->command = 1; /* MACH_VOUCHER_ATTR_REDEEM */
        entry->content_size = 0;
        entry->previous_voucher = 0;

        voucher = MACH_PORT_NULL;
        kr = host_create_mach_voucher(mach_host_self(), recipe, sizeof(*entry), &voucher);
        printf("  key=0x%08x cmd=REDEEM: %s\n", keys[i], mach_error_string(kr));
        if (voucher != MACH_PORT_NULL)
            mach_port_deallocate(mach_task_self(), voucher);
    }
}

static void alarm_handler(int s) {
    (void)s;
    printf("\n  [TIMEOUT - alarm fired]\n");
    fflush(stdout);
    _exit(1);
}

int main(void) {
    signal(SIGALRM, alarm_handler);
    alarm(25); /* 25 second global timeout */
    printf("=== Mach Trap & MIG Deep Probe ===\n");
    printf("Target: MacBook Neo (A18 Pro), macOS 26\n");
    printf("PID: %d, UID: %d\n", getpid(), getuid());
    printf("task_self: 0x%x\n", mach_task_self());

    typedef void (*test_fn)(void);
    struct { const char *name; test_fn fn; int timeout_sec; } tests[] = {
        {"crossarch_trap", test_crossarch_trap, 5},
        {"mig_routines", test_mig_routines, 8},
        {"basic_msg2", test_basic_msg2, 8},
        {"option_bits", test_option_bits, 8},
        {"msg_sizes", test_msg_sizes, 8},
        {"complex_msg", test_complex_msg, 8},
        {"voucher_traps", test_voucher_traps, 8},
    };

    for (int i = 0; i < 7; i++) {
        printf("\n--- Running %s ---\n", tests[i].name);
        fflush(stdout);

        pid_t child = fork();
        if (child == 0) {
            /* Child process — run the test */
            alarm(tests[i].timeout_sec);
            tests[i].fn();
            fflush(stdout);
            _exit(0);
        }

        /* Parent — wait with timeout */
        int status;
        for (int w = 0; w < tests[i].timeout_sec * 10; w++) {
            if (waitpid(child, &status, WNOHANG) > 0) {
                if (WIFSIGNALED(status))
                    printf("  [CRASHED: signal %d]\n", WTERMSIG(status));
                else if (WIFEXITED(status) && WEXITSTATUS(status) != 0)
                    printf("  [EXIT: %d]\n", WEXITSTATUS(status));
                goto next;
            }
            usleep(100000);
        }
        kill(child, SIGKILL);
        waitpid(child, &status, 0);
        printf("  [TIMEOUT after %ds]\n", tests[i].timeout_sec);
    next:
        fflush(stdout);
    }

    printf("\n=== Done ===\n");
    return 0;
}
