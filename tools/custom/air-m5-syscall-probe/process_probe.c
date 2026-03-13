/*
 * process_probe.c — Process manipulation primitives from unprivileged
 *
 * Tests: exception ports, thread state, vm_remap, task ports,
 *        posix_spawn attributes, process_policy, coalition info
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <pthread.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach/thread_act.h>
#include <mach/exception_types.h>
#include <spawn.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

extern char **environ;

/* ============ exception port manipulation ============ */
static void probe_exception_ports(void) {
    printf("\n=== Exception Port Manipulation ===\n\n");

    /* Get current exception ports */
    exception_mask_t masks[32];
    mach_msg_type_number_t count = 32;
    mach_port_t ports[32];
    exception_behavior_t behaviors[32];
    thread_state_flavor_t flavors[32];

    kern_return_t kr = task_get_exception_ports(mach_task_self(),
        EXC_MASK_ALL, masks, &count, ports, behaviors, flavors);
    printf("  task_get_exception_ports → kr=%d, count=%u\n", kr, count);
    if (kr == KERN_SUCCESS) {
        for (mach_msg_type_number_t i = 0; i < count; i++) {
            printf("    [%u] mask=0x%x port=0x%x behavior=0x%x flavor=%d\n",
                   i, masks[i], ports[i], behaviors[i], flavors[i]);
        }
    }

    /* Set exception port on own task */
    mach_port_t exc_port;
    kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &exc_port);
    if (kr == KERN_SUCCESS) {
        kr = mach_port_insert_right(mach_task_self(), exc_port, exc_port, MACH_MSG_TYPE_MAKE_SEND);
        if (kr == KERN_SUCCESS) {
            kr = task_set_exception_ports(mach_task_self(),
                EXC_MASK_BAD_ACCESS | EXC_MASK_BAD_INSTRUCTION,
                exc_port,
                EXCEPTION_DEFAULT | MACH_EXCEPTION_CODES,
                ARM_THREAD_STATE64);
            printf("\n  task_set_exception_ports (BAD_ACCESS|BAD_INSTRUCTION) → kr=%d (%s)\n",
                   kr, mach_error_string(kr));
            if (kr == KERN_SUCCESS) {
                printf("  *** CAN SET OWN EXCEPTION PORTS ***\n");
                printf("  This enables: exception handler hijacking, anti-debugging, crash interception\n");
            }

            /* Try thread-level exception port */
            kr = thread_set_exception_ports(mach_thread_self(),
                EXC_MASK_BAD_ACCESS,
                exc_port,
                EXCEPTION_DEFAULT | MACH_EXCEPTION_CODES,
                ARM_THREAD_STATE64);
            printf("  thread_set_exception_ports → kr=%d (%s)\n", kr, mach_error_string(kr));
        }
        mach_port_deallocate(mach_task_self(), exc_port);
    }

    /* Try swapping exception ports with another process (should fail) */
    printf("\n  Cross-process exception port:\n");
    mach_port_t target;
    kr = task_for_pid(mach_task_self(), 1, &target);
    printf("    task_for_pid(launchd) → kr=%d (%s)\n", kr, mach_error_string(kr));
}

/* ============ thread state manipulation ============ */
static void probe_thread_state(void) {
    printf("\n=== Thread State Manipulation ===\n\n");

    /* Read own thread state */
    arm_thread_state64_t state;
    mach_msg_type_number_t count = ARM_THREAD_STATE64_COUNT;
    kern_return_t kr = thread_get_state(mach_thread_self(), ARM_THREAD_STATE64,
                                         (thread_state_t)&state, &count);
    printf("  thread_get_state (ARM_THREAD_STATE64) → kr=%d\n", kr);
    if (kr == KERN_SUCCESS) {
        printf("    pc=0x%llx lr=0x%llx sp=0x%llx fp=0x%llx\n",
               (uint64_t)state.__pc, (uint64_t)state.__lr,
               (uint64_t)state.__sp, (uint64_t)state.__fp);
        printf("    x0=0x%llx x1=0x%llx x16=0x%llx x17=0x%llx\n",
               state.__x[0], state.__x[1], state.__x[16], state.__x[17]);
        printf("    cpsr=0x%x\n", state.__cpsr);
    }

    /* Try setting thread state on a child thread */
    printf("\n  Thread state write on child thread:\n");
    mach_port_t child_thread;
    kr = thread_create(mach_task_self(), &child_thread);
    printf("    thread_create → kr=%d thread=0x%x\n", kr, child_thread);
    if (kr == KERN_SUCCESS) {
        /* Set PC to a known function */
        memset(&state, 0, sizeof(state));
        state.__pc = (uint64_t)printf;
        kr = thread_set_state(child_thread, ARM_THREAD_STATE64,
                             (thread_state_t)&state, ARM_THREAD_STATE64_COUNT);
        printf("    thread_set_state → kr=%d (%s)\n", kr, mach_error_string(kr));
        if (kr == KERN_SUCCESS) {
            printf("    *** CAN SET THREAD STATE (PC/registers) FROM UNPRIVILEGED ***\n");
        }
        thread_terminate(child_thread);
    }

    /* Try reading debug registers */
    printf("\n  Debug register access:\n");
    arm_debug_state64_t debug_state;
    count = ARM_DEBUG_STATE64_COUNT;
    kr = thread_get_state(mach_thread_self(), ARM_DEBUG_STATE64,
                         (thread_state_t)&debug_state, &count);
    printf("    ARM_DEBUG_STATE64 → kr=%d (%s)\n", kr, mach_error_string(kr));
    if (kr == KERN_SUCCESS) {
        printf("    Got %u words of debug state\n", count);
        for (int i = 0; i < 16; i++) {
            if (debug_state.__bvr[i] || debug_state.__bcr[i]) {
                printf("    BVR[%d]=0x%llx BCR[%d]=0x%llx\n", i, debug_state.__bvr[i], i, debug_state.__bcr[i]);
            }
        }
    }

    /* NEON/FP state */
    arm_neon_state64_t neon;
    count = ARM_NEON_STATE64_COUNT;
    kr = thread_get_state(mach_thread_self(), ARM_NEON_STATE64,
                         (thread_state_t)&neon, &count);
    printf("    ARM_NEON_STATE64 → kr=%d (%s), %u words\n", kr, mach_error_string(kr), count);
}

/* ============ vm_remap and memory manipulation ============ */
static void probe_vm_operations(void) {
    printf("\n=== VM Operations ===\n\n");

    /* vm_remap — can we remap other process memory? (should fail) */
    printf("  vm_remap on own task:\n");
    vm_address_t src = 0;
    vm_allocate(mach_task_self(), &src, 16384, VM_FLAGS_ANYWHERE);
    memset((void *)src, 0x41, 16384);

    vm_address_t dst = 0;
    vm_prot_t cur_prot, max_prot;
    kern_return_t kr = vm_remap(mach_task_self(), &dst, 16384, 0, VM_FLAGS_ANYWHERE,
                                 mach_task_self(), src, FALSE, &cur_prot, &max_prot, VM_INHERIT_NONE);
    printf("    vm_remap (self→self) → kr=%d, dst=0x%lx, prot=0x%x/0x%x\n",
           kr, dst, cur_prot, max_prot);
    if (kr == KERN_SUCCESS) {
        /* Verify write-through */
        *(char *)src = 0x42;
        printf("    write-through: src[0]=0x%02x dst[0]=0x%02x (should match: %s)\n",
               *(unsigned char *)src, *(unsigned char *)dst,
               *(char *)src == *(char *)dst ? "YES" : "NO");
    }

    /* mach_vm_region — enumerate memory regions */
    printf("\n  mach_vm_region enumeration (first 10 regions):\n");
    mach_vm_address_t addr = 0;
    for (int i = 0; i < 10; i++) {
        mach_vm_size_t size;
        vm_region_basic_info_data_64_t info;
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t obj;
        kr = mach_vm_region(mach_task_self(), &addr, &size, VM_REGION_BASIC_INFO_64,
                           (vm_region_info_t)&info, &count, &obj);
        if (kr != KERN_SUCCESS) break;
        printf("    0x%012llx-0x%012llx (%6llu KB) prot=%c%c%c/%c%c%c\n",
               addr, addr + size, size / 1024,
               info.protection & VM_PROT_READ ? 'r' : '-',
               info.protection & VM_PROT_WRITE ? 'w' : '-',
               info.protection & VM_PROT_EXECUTE ? 'x' : '-',
               info.max_protection & VM_PROT_READ ? 'r' : '-',
               info.max_protection & VM_PROT_WRITE ? 'w' : '-',
               info.max_protection & VM_PROT_EXECUTE ? 'x' : '-');
        addr += size;
    }

    /* Try mach_vm_protect — can we make memory W^X? */
    printf("\n  W^X testing:\n");
    vm_address_t wx_page = 0;
    kr = vm_allocate(mach_task_self(), &wx_page, 16384, VM_FLAGS_ANYWHERE);
    if (kr == KERN_SUCCESS) {
        /* Try RWX */
        kr = vm_protect(mach_task_self(), wx_page, 16384, FALSE,
                       VM_PROT_READ | VM_PROT_WRITE | VM_PROT_EXECUTE);
        printf("    vm_protect(RWX) → kr=%d (%s)\n", kr, mach_error_string(kr));

        /* Try RX then add W */
        kr = vm_protect(mach_task_self(), wx_page, 16384, FALSE,
                       VM_PROT_READ | VM_PROT_EXECUTE);
        printf("    vm_protect(R-X) → kr=%d\n", kr);
        kr = vm_protect(mach_task_self(), wx_page, 16384, FALSE,
                       VM_PROT_READ | VM_PROT_WRITE | VM_PROT_EXECUTE);
        printf("    vm_protect(RWX after RX) → kr=%d (%s)\n", kr, mach_error_string(kr));

        /* MAP_JIT behavior */
        printf("\n  MAP_JIT (pthread_jit_write_protect):\n");
        void *jit_map = mmap(NULL, 16384, PROT_READ | PROT_WRITE | PROT_EXEC,
                            MAP_PRIVATE | MAP_ANONYMOUS | MAP_JIT, -1, 0);
        printf("    mmap(MAP_JIT) → %p (errno=%d)\n", jit_map, jit_map == MAP_FAILED ? errno : 0);
        if (jit_map != MAP_FAILED) {
            /* JIT write protect toggle */
            pthread_jit_write_protect_np(0); /* allow write */
            memcpy(jit_map, "\xc0\x03\x5f\xd6", 4); /* RET instruction */
            pthread_jit_write_protect_np(1); /* protect */
            printf("    JIT write/protect toggle: SUCCESS\n");
            printf("    *** MAP_JIT ALLOWS W^X FROM UNPRIVILEGED ***\n");
            /* Try calling it */
            void (*jit_fn)(void) = jit_map;
            jit_fn();
            printf("    JIT code execution: SUCCESS\n");
            munmap(jit_map, 16384);
        }

        vm_deallocate(mach_task_self(), wx_page, 16384);
    }
}

/* ============ posix_spawn attribute probing ============ */
static void probe_posix_spawn(void) {
    printf("\n=== posix_spawn Attribute Probing ===\n\n");

    /* Can we set special attributes when spawning processes? */
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);

    /* Try POSIX_SPAWN_SETEXEC — replace current process */
    printf("  POSIX_SPAWN_SETEXEC flag → available (replaces current process image)\n");

    /* Try setting process group */
    int ret = posix_spawnattr_setpgroup(&attr, 0);
    printf("  posix_spawnattr_setpgroup(0) → ret=%d\n", ret);

    /* Try setting signal mask */
    sigset_t sigs;
    sigemptyset(&sigs);
    ret = posix_spawnattr_setsigmask(&attr, &sigs);
    printf("  posix_spawnattr_setsigmask → ret=%d\n", ret);

    /* Check what flags are available */
    short flags;
    posix_spawnattr_getflags(&attr, &flags);
    printf("  Current flags: 0x%x\n", flags);

    /* Try setting various flags */
    short flag_tests[] = {
        0x0001, /* POSIX_SPAWN_RESETIDS */
        0x0002, /* POSIX_SPAWN_SETPGROUP */
        0x0008, /* POSIX_SPAWN_SETSIGDEF */
        0x0010, /* POSIX_SPAWN_SETSIGMASK */
        0x0040, /* POSIX_SPAWN_SETEXEC */
        0x0100, /* POSIX_SPAWN_START_SUSPENDED */
        0x0200, /* _POSIX_SPAWN_DISABLE_ASLR */
        0x0800, /* _POSIX_SPAWN_ALLOW_DATA_EXEC */
        0x2000, /* _POSIX_SPAWN_HIGH_RES_TIMER */
    };
    const char *flag_names[] = {
        "RESETIDS", "SETPGROUP", "SETSIGDEF", "SETSIGMASK",
        "SETEXEC", "START_SUSPENDED", "DISABLE_ASLR",
        "ALLOW_DATA_EXEC", "HIGH_RES_TIMER",
    };

    printf("\n  posix_spawn flag testing (spawn /usr/bin/true):\n");
    for (size_t i = 0; i < sizeof(flag_tests)/sizeof(flag_tests[0]); i++) {
        posix_spawnattr_t a;
        posix_spawnattr_init(&a);
        posix_spawnattr_setflags(&a, flag_tests[i]);

        pid_t pid;
        char *argv[] = {"/usr/bin/true", NULL};
        int ret = posix_spawn(&pid, "/usr/bin/true", NULL, &a, argv, environ);
        printf("    %-20s (0x%04x) → ", flag_names[i], flag_tests[i]);
        if (ret == 0) {
            int status;
            waitpid(pid, &status, 0);
            printf("SUCCESS (pid=%d, exit=%d)\n", pid, WEXITSTATUS(status));
        } else {
            printf("FAILED (ret=%d: %s)\n", ret, strerror(ret));
        }
        posix_spawnattr_destroy(&a);
    }
}

/* ============ task port manipulation ============ */
static void probe_task_ports(void) {
    printf("\n=== Task Port Manipulation ===\n\n");

    /* task_get_special_port on self */
    printf("  task_get_special_port (self):\n");
    struct { int port_id; const char *name; } special_ports[] = {
        {1, "TASK_KERNEL_PORT"},
        {2, "TASK_HOST_PORT"},
        {3, "TASK_BOOTSTRAP_PORT"},
        {4, "TASK_AUDIT_PORT"},
        {7, "TASK_ACCESS_PORT"},
        {8, "TASK_DEBUG_CONTROL_PORT"},
        {9, "TASK_RESOURCE_NOTIFY_PORT"},
    };

    for (size_t i = 0; i < sizeof(special_ports)/sizeof(special_ports[0]); i++) {
        mach_port_t port = MACH_PORT_NULL;
        kern_return_t kr = task_get_special_port(mach_task_self(), special_ports[i].port_id, &port);
        printf("    %-30s → kr=%d port=0x%x\n", special_ports[i].name, kr, port);
    }

    /* Try task_set_special_port — replace bootstrap */
    printf("\n  task_set_special_port:\n");
    mach_port_t fake_port;
    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &fake_port);
    mach_port_insert_right(mach_task_self(), fake_port, fake_port, MACH_MSG_TYPE_MAKE_SEND);

    /* Try setting ACCESS_PORT */
    kern_return_t kr = task_set_special_port(mach_task_self(), 7, fake_port);
    printf("    set TASK_ACCESS_PORT → kr=%d (%s)\n", kr, mach_error_string(kr));

    /* Try setting DEBUG_CONTROL_PORT */
    kr = task_set_special_port(mach_task_self(), 8, fake_port);
    printf("    set TASK_DEBUG_CONTROL_PORT → kr=%d (%s)\n", kr, mach_error_string(kr));

    mach_port_deallocate(mach_task_self(), fake_port);
}

int main(int argc, char *argv[]) {
    setbuf(stdout, NULL); /* disable buffering */
    printf("Process Manipulation Probe — macOS 26 Tahoe, Apple M5\n");
    printf("======================================================\n");
    printf("UID: %d, PID: %d\n", getuid(), getpid());

    const char *mode = argc > 1 ? argv[1] : "all";

    if (strcmp(mode, "all") == 0 || strcmp(mode, "exception") == 0)
        probe_exception_ports();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "thread") == 0)
        probe_thread_state();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "vm") == 0)
        probe_vm_operations();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "spawn") == 0)
        probe_posix_spawn();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "task") == 0)
        probe_task_ports();

    printf("\n=== Probe Complete ===\n");
    return 0;
}
