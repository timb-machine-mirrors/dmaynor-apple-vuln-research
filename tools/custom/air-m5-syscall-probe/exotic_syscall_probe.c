/*
 * exotic_syscall_probe.c — Probe exotic/undocumented macOS syscalls from unprivileged
 *
 * Target: macOS 26 Tahoe on Apple M5 (T8142)
 * Purpose: Test accessibility of memorystatus, kas_info, persona, work_interval,
 *          coalition, grab_pgo, and shared_region syscalls from UID 501.
 *
 * Build: clang -o exotic_syscall_probe exotic_syscall_probe.c -framework IOKit
 * Usage: ./exotic_syscall_probe [mode]
 *   mode: all | memorystatus | kas_info | persona | work_interval | coalition | grab_pgo | shared_region
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <mach/mach.h>
#include <mach/mach_time.h>

/* Use SDK syscall numbers — don't redefine */
#ifndef SYS_kas_info
#define SYS_kas_info            439
#endif
#ifndef SYS_grab_pgo_data_data
#define SYS_grab_pgo_data_data       493
#endif
#ifndef SYS_memorystatus_available_memory
#define SYS_memorystatus_available_memory 534
#endif
#ifndef SYS_coalition_ledger
#define SYS_coalition_ledger    532
#endif
#ifndef SYS_coalition_policy_set
#define SYS_coalition_policy_set 556
#endif
#ifndef SYS_coalition_policy_get
#define SYS_coalition_policy_get 557
#endif
#ifndef SYS_shared_region_map_and_slide_2_np
#define SYS_shared_region_map_and_slide_2_np 501
#endif

/* memorystatus_control commands (from sys/kern_memorystatus.h) */
#define MEMORYSTATUS_CMD_GET_PRIORITY_LIST          1
#define MEMORYSTATUS_CMD_SET_PRIORITY_PROPERTIES    2
#define MEMORYSTATUS_CMD_GET_JETSAM_SNAPSHOT         3
#define MEMORYSTATUS_CMD_GET_PRESSURE_STATUS         4
#define MEMORYSTATUS_CMD_SET_JETSAM_HIGH_WATER_MARK  5
#define MEMORYSTATUS_CMD_SET_JETSAM_TASK_LIMIT       6
#define MEMORYSTATUS_CMD_SET_MEMLIMIT_PROPERTIES     7
#define MEMORYSTATUS_CMD_GET_MEMLIMIT_PROPERTIES     8
#define MEMORYSTATUS_CMD_PRIVILEGED_LISTENER_ENABLE  9
#define MEMORYSTATUS_CMD_PRIVILEGED_LISTENER_DISABLE 10
#define MEMORYSTATUS_CMD_GET_MEMLIMIT_EXCESS         11
#define MEMORYSTATUS_CMD_ELEVATED_INACTIVEJETSAM_ENABLE 12
#define MEMORYSTATUS_CMD_SET_PROCESS_IS_MANAGED      14
#define MEMORYSTATUS_CMD_GET_PROCESS_IS_MANAGED      15
#define MEMORYSTATUS_CMD_SET_PROCESS_IS_FREEZABLE     18
#define MEMORYSTATUS_CMD_GET_PROCESS_IS_FREEZABLE     19
#define MEMORYSTATUS_CMD_MARK_PROCESS_COALITION_SWAPPABLE 22
#define MEMORYSTATUS_CMD_GET_AGGRESSIVE_JETSAM_LENIENT_MODE 23
#define MEMORYSTATUS_CMD_SET_AGGRESSIVE_JETSAM_LENIENT_MODE 24

/* kas_info selectors */
#define KAS_INFO_KERNEL_TEXT_SLIDE_SELECTOR    0
#define KAS_INFO_MAX_SELECTOR                  1

/* persona operations */
#define PERSONA_OP_ALLOC        0
#define PERSONA_OP_PALLOC       1  /* priv alloc */
#define PERSONA_OP_DEALLOC      2
#define PERSONA_OP_GET          3
#define PERSONA_OP_INFO         4
#define PERSONA_OP_PIDINFO      5
#define PERSONA_OP_FIND         6
#define PERSONA_OP_GETPATH      7
#define PERSONA_OP_FIND_BY_TYPE 8

/* work_interval_ctl operations */
#define WORK_INTERVAL_OPERATION_CREATE   0
#define WORK_INTERVAL_OPERATION_DESTROY  1
#define WORK_INTERVAL_OPERATION_NOTIFY   2
#define WORK_INTERVAL_OPERATION_JOIN     3
#define WORK_INTERVAL_OPERATION_GET_FLAGS 4

/* coalition operations */
#define COALITION_OP_CREATE     0
#define COALITION_OP_TERMINATE  1
#define COALITION_OP_REAP       2

/* Buffers */
static uint8_t g_buf[65536] __attribute__((aligned(4096)));

static void print_hex(const uint8_t *data, size_t len, size_t max) {
    size_t show = len < max ? len : max;
    for (size_t i = 0; i < show; i++) {
        if (i && i % 32 == 0) printf("\n    ");
        printf("%02x ", data[i]);
    }
    if (show < len) printf("... (%zu more)", len - show);
    printf("\n");
}

/* ========== memorystatus_control ========== */
static void probe_memorystatus(void) {
    printf("\n=== memorystatus_control (syscall %d) ===\n", SYS_memorystatus_control);
    printf("UID: %d, PID: %d\n\n", getuid(), getpid());

    struct {
        int cmd;
        const char *name;
        pid_t pid;       /* 0 = self, 1 = launchd, getpid() */
    } tests[] = {
        {MEMORYSTATUS_CMD_GET_PRIORITY_LIST, "GET_PRIORITY_LIST", 0},
        {MEMORYSTATUS_CMD_GET_JETSAM_SNAPSHOT, "GET_JETSAM_SNAPSHOT", 0},
        {MEMORYSTATUS_CMD_GET_PRESSURE_STATUS, "GET_PRESSURE_STATUS", 0},
        {MEMORYSTATUS_CMD_GET_MEMLIMIT_PROPERTIES, "GET_MEMLIMIT_PROPERTIES (self)", 0},
        {MEMORYSTATUS_CMD_GET_MEMLIMIT_EXCESS, "GET_MEMLIMIT_EXCESS", 0},
        {MEMORYSTATUS_CMD_GET_PROCESS_IS_MANAGED, "GET_PROCESS_IS_MANAGED (self)", 0},
        {MEMORYSTATUS_CMD_GET_PROCESS_IS_FREEZABLE, "GET_PROCESS_IS_FREEZABLE (self)", 0},
        {MEMORYSTATUS_CMD_GET_AGGRESSIVE_JETSAM_LENIENT_MODE, "GET_AGGRESSIVE_JETSAM_LENIENT_MODE", 0},
        /* cross-process tests */
        {MEMORYSTATUS_CMD_GET_MEMLIMIT_PROPERTIES, "GET_MEMLIMIT_PROPERTIES (launchd)", 1},
        {MEMORYSTATUS_CMD_GET_PROCESS_IS_MANAGED, "GET_PROCESS_IS_MANAGED (launchd)", 1},
        /* write tests */
        {MEMORYSTATUS_CMD_SET_JETSAM_HIGH_WATER_MARK, "SET_JETSAM_HIGH_WATER_MARK (self)", 0},
        {MEMORYSTATUS_CMD_SET_JETSAM_TASK_LIMIT, "SET_JETSAM_TASK_LIMIT (self 512MB)", 0},
        {MEMORYSTATUS_CMD_SET_PROCESS_IS_MANAGED, "SET_PROCESS_IS_MANAGED (self)", 0},
        {MEMORYSTATUS_CMD_SET_PROCESS_IS_FREEZABLE, "SET_PROCESS_IS_FREEZABLE (self)", 0},
        {MEMORYSTATUS_CMD_PRIVILEGED_LISTENER_ENABLE, "PRIVILEGED_LISTENER_ENABLE", 0},
        {MEMORYSTATUS_CMD_ELEVATED_INACTIVEJETSAM_ENABLE, "ELEVATED_INACTIVEJETSAM", 0},
        {MEMORYSTATUS_CMD_SET_AGGRESSIVE_JETSAM_LENIENT_MODE, "SET_AGGRESSIVE_JETSAM_LENIENT_MODE", 0},
        {MEMORYSTATUS_CMD_MARK_PROCESS_COALITION_SWAPPABLE, "MARK_COALITION_SWAPPABLE", 0},
        /* cross-process write (should be denied) */
        {MEMORYSTATUS_CMD_SET_JETSAM_HIGH_WATER_MARK, "SET_JETSAM_HWM (launchd)", 1},
        {MEMORYSTATUS_CMD_SET_PRIORITY_PROPERTIES, "SET_PRIORITY_PROPERTIES (launchd)", 1},
    };

    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        memset(g_buf, 0, sizeof(g_buf));
        pid_t target = tests[i].pid == 0 ? getpid() : tests[i].pid;

        int ret;
        if (tests[i].cmd == MEMORYSTATUS_CMD_SET_JETSAM_HIGH_WATER_MARK) {
            /* arg3 = high water mark in pages */
            ret = syscall(SYS_memorystatus_control, tests[i].cmd, target, 131072, NULL, 0);
        } else if (tests[i].cmd == MEMORYSTATUS_CMD_SET_JETSAM_TASK_LIMIT) {
            /* struct with limit_mb */
            uint32_t limit = 512; /* 512 MB */
            ret = syscall(SYS_memorystatus_control, tests[i].cmd, target, (int)limit, NULL, 0);
        } else if (tests[i].cmd == MEMORYSTATUS_CMD_SET_PRIORITY_PROPERTIES) {
            /* Need a memorystatus_priority_entry struct */
            struct { pid_t pid; int32_t priority; uint64_t user_data; int32_t limit; int32_t state; } entry;
            memset(&entry, 0, sizeof(entry));
            entry.pid = target;
            entry.priority = 10; /* JETSAM_PRIORITY_DEFAULT */
            ret = syscall(SYS_memorystatus_control, tests[i].cmd, target, 0, &entry, sizeof(entry));
        } else {
            ret = syscall(SYS_memorystatus_control, tests[i].cmd, target, 0, g_buf, sizeof(g_buf));
        }

        int saved_errno = errno;
        printf("  CMD %2d %-45s → ", tests[i].cmd, tests[i].name);
        if (ret >= 0) {
            printf("SUCCESS (ret=%d)", ret);
            /* Check if buffer has data */
            int has_data = 0;
            for (int j = 0; j < 256 && !has_data; j++) {
                if (g_buf[j]) has_data = 1;
            }
            if (has_data && ret > 0) {
                printf(", %d bytes:\n    ", ret);
                print_hex(g_buf, ret, 128);
            } else if (has_data) {
                printf(", buffer has data:\n    ");
                print_hex(g_buf, 128, 128);
            } else {
                printf("\n");
            }
        } else {
            printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
        }
    }

    /* Special: memorystatus_get_level (syscall 453) */
    printf("\n  --- memorystatus_get_level (syscall %d) ---\n", SYS_memorystatus_get_level);
    int32_t level = -1;
    int ret = syscall(SYS_memorystatus_get_level, &level);
    printf("  memorystatus_get_level → %s, level=%d\n", ret == 0 ? "SUCCESS" : "FAILED", level);

    /* memorystatus_available_memory (syscall 534) */
    printf("\n  --- memorystatus_available_memory (syscall %d) ---\n", SYS_memorystatus_available_memory);
    uint64_t avail = 0;
    ret = syscall(SYS_memorystatus_available_memory, &avail);
    int se = errno;
    printf("  memorystatus_available_memory → ");
    if (ret == 0) {
        printf("SUCCESS: %llu bytes (%.1f MB)\n", avail, avail / 1048576.0);
    } else {
        printf("FAILED (errno=%d: %s)\n", se, strerror(se));
    }
}

/* ========== kas_info ========== */
static void probe_kas_info(void) {
    printf("\n=== kas_info (syscall %d) ===\n", SYS_kas_info);
    printf("Testing KASLR slide leak potential...\n\n");

    for (int sel = 0; sel <= 3; sel++) {
        uint64_t value = 0;
        size_t size = sizeof(value);
        int ret = syscall(SYS_kas_info, sel, &value, &size);
        int saved_errno = errno;
        printf("  selector %d → ", sel);
        if (ret == 0) {
            printf("SUCCESS: value=0x%016llx size=%zu\n", value, size);
            if (sel == KAS_INFO_KERNEL_TEXT_SLIDE_SELECTOR && value != 0) {
                printf("  *** KASLR SLIDE LEAKED: 0x%llx ***\n", value);
            }
        } else {
            printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
        }
    }
}

/* ========== persona ========== */
static void probe_persona(void) {
    printf("\n=== persona (syscall %d) ===\n", SYS_persona);
    printf("Testing persona operations...\n\n");

    struct {
        int op;
        const char *name;
    } ops[] = {
        {PERSONA_OP_GET, "GET (current persona)"},
        {PERSONA_OP_INFO, "INFO"},
        {PERSONA_OP_PIDINFO, "PIDINFO (self)"},
        {PERSONA_OP_FIND, "FIND"},
        {PERSONA_OP_FIND_BY_TYPE, "FIND_BY_TYPE"},
        {PERSONA_OP_GETPATH, "GETPATH"},
        {PERSONA_OP_ALLOC, "ALLOC (create)"},
        {PERSONA_OP_PALLOC, "PALLOC (priv create)"},
        {PERSONA_OP_DEALLOC, "DEALLOC"},
    };

    for (size_t i = 0; i < sizeof(ops) / sizeof(ops[0]); i++) {
        memset(g_buf, 0, sizeof(g_buf));
        int ret;
        int saved_errno = 0;

        switch (ops[i].op) {
            case PERSONA_OP_GET: {
                /* persona(PERSONA_OP_GET, 0, 0, NULL, NULL, NULL) */
                uid_t persona_id = 0;
                ret = syscall(SYS_persona, PERSONA_OP_GET, 0, 0, NULL, NULL, &persona_id);
                saved_errno = errno;
                printf("  OP %d %-25s → ", ops[i].op, ops[i].name);
                if (ret >= 0) {
                    printf("SUCCESS: persona_id=%u (0x%x)\n", persona_id, persona_id);
                } else {
                    printf("ret=%d (errno=%d: %s)\n", ret, saved_errno, strerror(saved_errno));
                }
                continue;
            }
            case PERSONA_OP_PIDINFO: {
                /* Get persona info for our own PID */
                ret = syscall(SYS_persona, PERSONA_OP_PIDINFO, 0, getpid(), g_buf, NULL, NULL);
                saved_errno = errno;
                break;
            }
            case PERSONA_OP_INFO: {
                ret = syscall(SYS_persona, PERSONA_OP_INFO, 0, 0, g_buf, NULL, NULL);
                saved_errno = errno;
                break;
            }
            case PERSONA_OP_FIND: {
                /* Find persona by name */
                const char *name = "system";
                ret = syscall(SYS_persona, PERSONA_OP_FIND, 0, 0, name, g_buf, NULL);
                saved_errno = errno;
                break;
            }
            case PERSONA_OP_FIND_BY_TYPE: {
                /* Find persona by type (0=default, 1=system, 2=guest) */
                size_t count = 256;
                ret = syscall(SYS_persona, PERSONA_OP_FIND_BY_TYPE, 0, 0, NULL, g_buf, &count);
                saved_errno = errno;
                printf("  OP %d %-25s → ", ops[i].op, ops[i].name);
                if (ret >= 0) {
                    printf("SUCCESS: count=%zu\n", count);
                    if (count > 0) {
                        printf("    IDs: ");
                        uid_t *ids = (uid_t *)g_buf;
                        for (size_t j = 0; j < count && j < 10; j++) {
                            printf("%u ", ids[j]);
                        }
                        printf("\n");
                    }
                } else {
                    printf("ret=%d (errno=%d: %s)\n", ret, saved_errno, strerror(saved_errno));
                }
                continue;
            }
            default:
                ret = syscall(SYS_persona, ops[i].op, 0, 0, g_buf, NULL, NULL);
                saved_errno = errno;
                break;
        }

        printf("  OP %d %-25s → ", ops[i].op, ops[i].name);
        if (ret >= 0) {
            printf("SUCCESS (ret=%d)\n", ret);
            int has_data = 0;
            for (int j = 0; j < 256 && !has_data; j++) {
                if (g_buf[j]) has_data = 1;
            }
            if (has_data) {
                printf("    data: ");
                print_hex(g_buf, 128, 128);
            }
        } else {
            printf("ret=%d (errno=%d: %s)\n", ret, saved_errno, strerror(saved_errno));
        }
    }
}

/* ========== work_interval_ctl ========== */
static void probe_work_interval(void) {
    printf("\n=== work_interval_ctl (syscall %d) ===\n", SYS_work_interval_ctl);
    printf("Testing real-time scheduling from unprivileged...\n\n");

    /* Try to create a work interval */
    mach_port_t port = MACH_PORT_NULL;
    uint32_t flags = 0; /* no special flags */

    /* work_interval_ctl(WORK_INTERVAL_OPERATION_CREATE, 0, &args, sizeof(args)) */
    struct {
        uint64_t wica_id;
        mach_port_t wica_port;
        uint64_t wica_create_flags;
    } create_args;
    memset(&create_args, 0, sizeof(create_args));
    create_args.wica_create_flags = 0;

    int ret = syscall(SYS_work_interval_ctl, WORK_INTERVAL_OPERATION_CREATE, 0, &create_args, sizeof(create_args));
    int saved_errno = errno;
    printf("  CREATE (flags=0x0)   → ");
    if (ret == 0) {
        printf("SUCCESS: id=0x%llx port=0x%x\n", create_args.wica_id, create_args.wica_port);

        /* Try to notify with timestamps */
        struct {
            uint64_t wina_id;
            uint64_t wina_start;
            uint64_t wina_finish;
            uint64_t wina_deadline;
            uint64_t wina_next_start;
            uint32_t wina_create_flags;
            uint16_t wina_urgency;
        } notify_args;
        memset(&notify_args, 0, sizeof(notify_args));
        notify_args.wina_id = create_args.wica_id;
        notify_args.wina_start = mach_absolute_time() - 1000000;
        notify_args.wina_finish = mach_absolute_time();
        notify_args.wina_deadline = mach_absolute_time() + 10000000;

        ret = syscall(SYS_work_interval_ctl, WORK_INTERVAL_OPERATION_NOTIFY, create_args.wica_id, &notify_args, sizeof(notify_args));
        saved_errno = errno;
        printf("  NOTIFY               → %s", ret == 0 ? "SUCCESS" : "FAILED");
        if (ret != 0) printf(" (errno=%d: %s)", saved_errno, strerror(saved_errno));
        printf("\n");

        /* Try GET_FLAGS */
        uint32_t out_flags = 0;
        ret = syscall(SYS_work_interval_ctl, WORK_INTERVAL_OPERATION_GET_FLAGS, create_args.wica_id, &out_flags, sizeof(out_flags));
        saved_errno = errno;
        printf("  GET_FLAGS            → ");
        if (ret == 0) {
            printf("SUCCESS: flags=0x%x\n", out_flags);
        } else {
            printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
        }

        /* Destroy */
        ret = syscall(SYS_work_interval_ctl, WORK_INTERVAL_OPERATION_DESTROY, create_args.wica_id, NULL, 0);
        printf("  DESTROY              → %s\n", ret == 0 ? "SUCCESS" : "FAILED");
    } else {
        printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
    }

    /* Try with RT flag */
    memset(&create_args, 0, sizeof(create_args));
    create_args.wica_create_flags = 0x1; /* WORK_INTERVAL_FLAG_JOINABLE typically */
    ret = syscall(SYS_work_interval_ctl, WORK_INTERVAL_OPERATION_CREATE, 0, &create_args, sizeof(create_args));
    saved_errno = errno;
    printf("  CREATE (joinable)    → ");
    if (ret == 0) {
        printf("SUCCESS: id=0x%llx port=0x%x\n", create_args.wica_id, create_args.wica_port);

        /* Try JOIN on own thread */
        ret = syscall(SYS_work_interval_ctl, WORK_INTERVAL_OPERATION_JOIN, create_args.wica_id, NULL, 0);
        saved_errno = errno;
        printf("  JOIN (self)          → %s", ret == 0 ? "SUCCESS" : "FAILED");
        if (ret != 0) printf(" (errno=%d: %s)", saved_errno, strerror(saved_errno));
        printf("\n");

        syscall(SYS_work_interval_ctl, WORK_INTERVAL_OPERATION_DESTROY, create_args.wica_id, NULL, 0);
    } else {
        printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
    }

    /* Try with various flags to find RT/audio/UI intervals */
    uint32_t flag_tests[] = {0x0, 0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x100, 0x200};
    printf("\n  Flag sweep:\n");
    for (size_t i = 0; i < sizeof(flag_tests)/sizeof(flag_tests[0]); i++) {
        memset(&create_args, 0, sizeof(create_args));
        create_args.wica_create_flags = flag_tests[i];
        ret = syscall(SYS_work_interval_ctl, WORK_INTERVAL_OPERATION_CREATE, 0, &create_args, sizeof(create_args));
        saved_errno = errno;
        printf("    flags=0x%03x → ", flag_tests[i]);
        if (ret == 0) {
            printf("SUCCESS (id=0x%llx, port=0x%x)\n", create_args.wica_id, create_args.wica_port);
            syscall(SYS_work_interval_ctl, WORK_INTERVAL_OPERATION_DESTROY, create_args.wica_id, NULL, 0);
        } else {
            printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
        }
    }
}

/* ========== coalition ========== */
static void probe_coalition(void) {
    printf("\n=== coalition (syscall %d) / coalition_info (syscall %d) ===\n", SYS_coalition, SYS_coalition_info);
    printf("Testing coalition manipulation from unprivileged...\n\n");

    /* coalition_info: get info about our own coalition */
    /* First get our coalition IDs */
    struct {
        uint64_t coal_id;
        uint32_t coal_type;
        /* ... more fields */
    } coal_info;

    /* Try coalition_info with different flavors */
    for (int flavor = 0; flavor < 5; flavor++) {
        memset(g_buf, 0, sizeof(g_buf));
        size_t bufsize = sizeof(g_buf);
        int ret = syscall(SYS_coalition_info, flavor, g_buf, &bufsize);
        int saved_errno = errno;
        printf("  coalition_info flavor=%d → ", flavor);
        if (ret >= 0) {
            printf("SUCCESS (ret=%d, size=%zu)\n", ret, bufsize);
            if (bufsize > 0) {
                printf("    ");
                print_hex(g_buf, bufsize, 128);
            }
        } else {
            printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
        }
    }

    /* Try coalition create (should be denied) */
    printf("\n  coalition operations:\n");
    for (int op = 0; op < 4; op++) {
        uint64_t coal_id = 0;
        int ret = syscall(SYS_coalition, op, &coal_id, 0);
        int saved_errno = errno;
        const char *names[] = {"CREATE", "TERMINATE", "REAP", "OP3"};
        printf("    OP %d %-12s → ", op, op < 3 ? names[op] : names[3]);
        if (ret >= 0) {
            printf("SUCCESS (ret=%d, coal_id=%llu)\n", ret, coal_id);
        } else {
            printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
        }
    }

    /* coalition_ledger (syscall 532) */
    printf("\n  coalition_ledger:\n");
    for (int op = 0; op < 4; op++) {
        memset(g_buf, 0, sizeof(g_buf));
        size_t bufsize = sizeof(g_buf);
        int ret = syscall(SYS_coalition_ledger, op, g_buf, &bufsize);
        int saved_errno = errno;
        printf("    ledger op=%d → ", op);
        if (ret >= 0) {
            printf("SUCCESS (ret=%d, size=%zu)\n", ret, bufsize);
            if (bufsize > 0) {
                printf("      ");
                print_hex(g_buf, bufsize, 64);
            }
        } else {
            printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
        }
    }

    /* coalition_policy_get (syscall 557) */
    printf("\n  coalition_policy_get:\n");
    for (int policy = 0; policy < 5; policy++) {
        memset(g_buf, 0, sizeof(g_buf));
        size_t bufsize = sizeof(g_buf);
        int ret = syscall(SYS_coalition_policy_get, 0, policy, g_buf, &bufsize);
        int saved_errno = errno;
        printf("    policy=%d → ", policy);
        if (ret >= 0) {
            printf("SUCCESS (ret=%d, size=%zu)\n", ret, bufsize);
        } else {
            printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
        }
    }
}

/* ========== grab_pgo ========== */
static void probe_grab_pgo(void) {
    printf("\n=== grab_pgo (syscall %d) ===\n", SYS_grab_pgo_data);
    printf("Testing PGO data extraction...\n\n");

    /* grab_pgo(uuid, flags, buffer, size) */
    /* Try with NULL UUID (kernel PGO data) */
    uint8_t uuid[16] = {0};
    size_t size = sizeof(g_buf);

    /* flags: 0 = query size, 1 = read data */
    for (int flags = 0; flags <= 3; flags++) {
        memset(g_buf, 0, sizeof(g_buf));
        size = sizeof(g_buf);
        int ret = syscall(SYS_grab_pgo_data, uuid, flags, g_buf, &size);
        int saved_errno = errno;
        printf("  flags=0x%x, null UUID → ", flags);
        if (ret >= 0) {
            printf("SUCCESS (ret=%d, size=%zu)\n", ret, size);
            if (size > 0 && g_buf[0]) {
                printf("    *** PGO DATA ACCESSIBLE ***\n    ");
                print_hex(g_buf, size, 128);
            }
        } else {
            printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
        }
    }
}

/* ========== shared_region_map_and_slide_2_np ========== */
static void probe_shared_region(void) {
    printf("\n=== shared_region_map_and_slide_2_np (syscall %d) ===\n", SYS_shared_region_map_and_slide_2_np);
    printf("Testing shared region manipulation...\n\n");

    /* This is a privileged syscall used by dyld for shared cache mapping */
    /* Try with minimal args to see error behavior */
    int ret = syscall(SYS_shared_region_map_and_slide_2_np, 0, 0, NULL, 0, NULL, 0);
    int saved_errno = errno;
    printf("  minimal args → ");
    if (ret >= 0) {
        printf("*** SUCCESS *** (unexpected!)\n");
    } else {
        printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
    }

    /* Also test shared_region_check_np (537) */
    uint64_t slide = 0;
    ret = syscall(537, &slide);
    saved_errno = errno;
    printf("  shared_region_check_np → ");
    if (ret == 0) {
        printf("SUCCESS: slide=0x%llx\n", slide);
        if (slide != 0) {
            printf("  *** SHARED CACHE SLIDE LEAKED ***\n");
        }
    } else {
        printf("FAILED (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
    }
}

/* ========== bonus: misc interesting syscalls ========== */
static void probe_bonus(void) {
    printf("\n=== Bonus: Additional Interesting Syscalls ===\n\n");

    /* proc_rlimit_control (syscall 370) — resource limits cross-process? */
    printf("  proc_rlimit_control (370):\n");
    for (int scheme = 0; scheme < 4; scheme++) {
        memset(g_buf, 0, sizeof(g_buf));
        int ret = syscall(370, getpid(), scheme, g_buf);
        int saved_errno = errno;
        printf("    pid=%d scheme=%d → %s", getpid(), scheme, ret == 0 ? "SUCCESS" : "FAILED");
        if (ret != 0) printf(" (errno=%d: %s)", saved_errno, strerror(saved_errno));
        printf("\n");
    }
    /* cross-process */
    int ret = syscall(370, 1, 0, g_buf);
    printf("    pid=1 scheme=0 → %s (errno=%d: %s)\n", ret == 0 ? "SUCCESS" : "FAILED", errno, strerror(errno));

    /* guarded_open_dprotected_np (syscall 524) */
    printf("\n  guarded_open_dprotected_np (524):\n");
    uint64_t guard = 0x4142434445464748ULL;
    ret = syscall(524, "/tmp/test_guard", 0, O_CREAT|O_RDWR, 0, &guard, 0600);
    int saved_errno = errno;
    printf("    → %s", ret >= 0 ? "SUCCESS" : "FAILED");
    if (ret >= 0) {
        printf(" (fd=%d) — guarded fd created\n", ret);
        close(ret);
        unlink("/tmp/test_guard");
    } else {
        printf(" (errno=%d: %s)\n", saved_errno, strerror(saved_errno));
    }

    /* thread_selfcounts (syscall 428) */
    printf("\n  thread_selfcounts (428):\n");
    for (int kind = 0; kind < 4; kind++) {
        memset(g_buf, 0, 256);
        ret = syscall(428, kind, g_buf, 256);
        saved_errno = errno;
        printf("    kind=%d → %s", kind, ret == 0 ? "SUCCESS" : "FAILED");
        if (ret == 0) {
            uint64_t *vals = (uint64_t *)g_buf;
            printf(" [%llu, %llu, %llu, %llu]", vals[0], vals[1], vals[2], vals[3]);
        } else {
            printf(" (errno=%d)", saved_errno);
        }
        printf("\n");
    }

    /* os_fault_with_payload (syscall 471) */
    printf("\n  os_fault_with_payload (471):\n");
    ret = syscall(471, 0, 0, NULL, 0, NULL, 0);
    saved_errno = errno;
    printf("    → %s (errno=%d: %s)\n", ret >= 0 ? "SUCCESS" : "FAILED", saved_errno, strerror(saved_errno));

    /* memorystatus_get_level already tested above */

    /* psynch_mutexwait (syscall 301) — part of pthread sync */
    printf("\n  ulock_wait/wake (syscall 515/516):\n");
    uint32_t ulock_val = 0;
    ret = syscall(516, 1, &ulock_val, 0, 0); /* UL_COMPARE_AND_WAIT wake */
    saved_errno = errno;
    printf("    ulock_wake → %s (errno=%d: %s)\n", ret >= 0 ? "SUCCESS" : "FAILED", saved_errno, strerror(saved_errno));
}

int main(int argc, char *argv[]) {
    const char *mode = (argc > 1) ? argv[1] : "all";

    printf("Exotic Syscall Probe — macOS 26 Tahoe, Apple M5\n");
    printf("================================================\n");
    printf("UID: %d, PID: %d\n", getuid(), getpid());

    if (strcmp(mode, "all") == 0 || strcmp(mode, "memorystatus") == 0)
        probe_memorystatus();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "kas_info") == 0)
        probe_kas_info();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "persona") == 0)
        probe_persona();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "work_interval") == 0)
        probe_work_interval();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "coalition") == 0)
        probe_coalition();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "grab_pgo") == 0)
        probe_grab_pgo();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "shared_region") == 0)
        probe_shared_region();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "bonus") == 0)
        probe_bonus();

    printf("\n=== Probe Complete ===\n");
    return 0;
}
