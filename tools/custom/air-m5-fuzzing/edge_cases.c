/*
 * edge_cases.c — Unusual/edge-case attack surface probe
 *
 * Targets:
 * 1. AppleSMC key enumeration (what keys are readable from unprivileged?)
 * 2. AMFI selector probing (what does sel 4/16/17 actually return?)
 * 3. New macOS 26 syscalls (debug_syscall_reject, record_system_event)
 * 4. Mach task/thread ports from unprivileged
 * 5. IOKit memory mapping on open services
 *
 * Authorized security research tool.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <signal.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

static uint64_t now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

/* ============================================ */
/* Test 1: AppleSMC key enumeration             */
/* ============================================ */
static void test_smc(void) {
    printf("=== Test 1: AppleSMC Key Enumeration ===\n");

    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("AppleSMC"));
    if (!svc) { printf("  AppleSMC not found\n\n"); return; }

    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr != KERN_SUCCESS) {
        printf("  Open failed: 0x%x\n\n", kr);
        return;
    }
    printf("  Opened AppleSMC\n");

    /* SMC uses specific struct format for key reads */
    /* Try known SMC key format: selector 2 = readKey */
    /* SMC input struct (32 bytes): key[4] + version + padding + cmd */

    /* First try the #KEY key to get total key count */
    struct {
        uint32_t key;
        uint8_t  version;
        uint8_t  padding[3];
        uint32_t data_size;
        uint32_t data_type;
        uint8_t  cmd;
        uint8_t  padding2[3];
        uint8_t  data[32];
    } __attribute__((packed)) smc_in, smc_out;

    /* Test selectors 0-5 with SMC-style struct */
    for (uint32_t sel = 0; sel <= 5; sel++) {
        memset(&smc_in, 0, sizeof(smc_in));
        memset(&smc_out, 0, sizeof(smc_out));

        /* Try #KEY */
        smc_in.key = 0x234B4559; /* '#KEY' in big-endian */
        smc_in.data_size = 4;
        smc_in.cmd = 5; /* kSMCReadKey */

        size_t outsize = sizeof(smc_out);
        kr = IOConnectCallStructMethod(conn, sel, &smc_in, sizeof(smc_in),
                                       &smc_out, &outsize);
        if (kr == KERN_SUCCESS) {
            printf("  sel %u #KEY: SUCCESS outsize=%zu data=", sel, outsize);
            for (size_t i = 0; i < outsize && i < 32; i++)
                printf("%02x", ((uint8_t*)&smc_out)[i]);
            printf("\n");
        } else if (kr != 0xe00002bc && kr != 0xe00002c2) {
            printf("  sel %u #KEY: 0x%x\n", sel, kr);
        }

        /* Try BCLM (battery charge limit) */
        memset(&smc_in, 0, sizeof(smc_in));
        smc_in.key = 0x42434C4D; /* 'BCLM' */
        smc_in.data_size = 1;
        smc_in.cmd = 5;

        outsize = sizeof(smc_out);
        memset(&smc_out, 0, sizeof(smc_out));
        kr = IOConnectCallStructMethod(conn, sel, &smc_in, sizeof(smc_in),
                                       &smc_out, &outsize);
        if (kr == KERN_SUCCESS) {
            printf("  sel %u BCLM: SUCCESS data=", sel);
            for (size_t i = 0; i < outsize && i < 32; i++)
                printf("%02x", ((uint8_t*)&smc_out)[i]);
            printf("\n");
        }

        /* Try TC0P (CPU temperature) */
        memset(&smc_in, 0, sizeof(smc_in));
        smc_in.key = 0x54433050; /* 'TC0P' */
        smc_in.data_size = 2;
        smc_in.cmd = 5;

        outsize = sizeof(smc_out);
        memset(&smc_out, 0, sizeof(smc_out));
        kr = IOConnectCallStructMethod(conn, sel, &smc_in, sizeof(smc_in),
                                       &smc_out, &outsize);
        if (kr == KERN_SUCCESS) {
            printf("  sel %u TC0P: SUCCESS data=", sel);
            for (size_t i = 0; i < outsize && i < 32; i++)
                printf("%02x", ((uint8_t*)&smc_out)[i]);
            printf("\n");
        }
    }

    IOServiceClose(conn);
    printf("\n");
}

/* ============================================ */
/* Test 2: AMFI selector data extraction        */
/* ============================================ */
static void test_amfi(void) {
    printf("=== Test 2: AMFI Selector Data Extraction ===\n");

    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("AppleMobileFileIntegrity"));
    if (!svc) { printf("  AMFI not found\n\n"); return; }

    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr != KERN_SUCCESS) {
        printf("  Open failed: 0x%x\n\n", kr);
        return;
    }
    printf("  Opened AMFI\n");

    /* Known-working selectors: 4, 16, 17 */
    uint32_t interesting_sels[] = {4, 16, 17, 0, 1, 2, 3, 5, 6, 7, 8};
    for (int i = 0; i < 11; i++) {
        uint32_t sel = interesting_sels[i];

        /* No args */
        {
            uint64_t scalars_out[16] = {0};
            uint32_t so_cnt = 16;
            char outbuf[1024] = {0};
            size_t outsize = sizeof(outbuf);

            uint64_t t0 = now_us();
            kr = IOConnectCallMethod(conn, sel, NULL, 0, NULL, 0,
                                     scalars_out, &so_cnt, outbuf, &outsize);
            uint64_t dt = now_us() - t0;

            printf("  sel %u (no-args): 0x%x dt=%lluus", sel, kr, (unsigned long long)dt);
            if (kr == KERN_SUCCESS) {
                printf(" so_cnt=%u outsize=%zu", so_cnt, outsize);
                for (uint32_t j = 0; j < so_cnt && j < 4; j++)
                    printf(" so[%u]=0x%llx", j, scalars_out[j]);
                if (outsize > 0) {
                    printf(" data=");
                    for (size_t j = 0; j < outsize && j < 32; j++)
                        printf("%02x", (unsigned char)outbuf[j]);
                }
            }
            printf("\n");
        }

        /* Scalar-1 (useful for sel 16) */
        {
            uint64_t scalars_in[1] = {0};
            uint64_t scalars_out[16] = {0};
            uint32_t so_cnt = 16;

            kr = IOConnectCallScalarMethod(conn, sel, scalars_in, 1,
                                           scalars_out, &so_cnt);
            if (kr == KERN_SUCCESS) {
                printf("  sel %u (sc1=0): SUCCESS so_cnt=%u", sel, so_cnt);
                for (uint32_t j = 0; j < so_cnt && j < 4; j++)
                    printf(" so[%u]=0x%llx", j, scalars_out[j]);
                printf("\n");
            }

            /* Try with our PID */
            scalars_in[0] = getpid();
            so_cnt = 16;
            memset(scalars_out, 0, sizeof(scalars_out));
            kr = IOConnectCallScalarMethod(conn, sel, scalars_in, 1,
                                           scalars_out, &so_cnt);
            if (kr == KERN_SUCCESS) {
                printf("  sel %u (sc1=pid): SUCCESS so_cnt=%u", sel, so_cnt);
                for (uint32_t j = 0; j < so_cnt && j < 4; j++)
                    printf(" so[%u]=0x%llx", j, scalars_out[j]);
                printf("\n");
            }
        }
    }

    IOServiceClose(conn);
    printf("\n");
}

/* ============================================ */
/* Test 3: Mach port/task introspection         */
/* ============================================ */
static void test_mach_ports(void) {
    printf("=== Test 3: Mach Port Introspection ===\n");

    /* Can we get info about other tasks? */
    mach_port_t self = mach_task_self();
    printf("  Our task port: 0x%x\n", self);

    /* Try task_for_pid for init (1) and a few interesting targets */
    pid_t targets[] = {0, 1, getppid()};
    const char *names[] = {"kernel_task", "launchd", "parent"};
    for (int i = 0; i < 3; i++) {
        mach_port_t port;
        kern_return_t kr = task_for_pid(self, targets[i], &port);
        printf("  task_for_pid(%s/%d): 0x%x%s\n", names[i], targets[i], kr,
               kr == KERN_SUCCESS ? " *** GOT IT ***" : "");
        if (kr == KERN_SUCCESS)
            mach_port_deallocate(self, port);
    }

    /* Can we enumerate host special ports? */
    printf("\n  Host special ports:\n");
    mach_port_t host = mach_host_self();
    for (int i = 0; i < 32; i++) {
        mach_port_t port;
        kern_return_t kr = host_get_special_port(host, HOST_LOCAL_NODE, i, &port);
        if (kr == KERN_SUCCESS && port != MACH_PORT_NULL) {
            printf("    port %d: 0x%x\n", i, port);
            mach_port_deallocate(self, port);
        }
    }

    /* Try processor_set_tasks — classic escalation path */
    mach_port_t pset, pset_priv;
    kern_return_t kr = host_processor_set_priv(host, MACH_PORT_NULL, &pset_priv);
    printf("\n  host_processor_set_priv: 0x%x\n", kr);

    printf("\n");
}

/* ============================================ */
/* Test 4: New macOS 26 Syscalls                */
/* ============================================ */
static void test_new_syscalls(void) {
    printf("=== Test 4: New macOS 26 Syscalls ===\n");

    /* Known new syscalls from enumeration:
     * debug_syscall_reject, debug_syscall_reject_config,
     * record_system_event, os_fault_with_payload
     */

    /* Scan for valid syscalls in interesting ranges */
    printf("  Probing syscall range 520-535 (potential new macOS 26 syscalls)...\n");
    for (int sn = 520; sn <= 535; sn++) {
        errno = 0;
        long r = syscall(sn, 0, 0, 0, 0, 0, 0);
        if (errno != ENOSYS) {
            printf("    syscall(%d): ret=%ld errno=%d (%s)\n", sn, r, errno, strerror(errno));
        }
    }

    /* os_fault_with_payload — can we trigger controlled faults? */
    printf("\n  Probing os_fault_with_payload range (550-570)...\n");
    for (int sn = 550; sn <= 570; sn++) {
        errno = 0;
        long r = syscall(sn, 0, 0, 0, 0, 0, 0);
        if (errno != ENOSYS) {
            printf("    syscall(%d): ret=%ld errno=%d (%s)\n", sn, r, errno, strerror(errno));
        }
    }

    /* Also check exclave-related syscalls (higher numbers) */
    printf("\n  Probing high-numbered syscalls (580-600)...\n");
    for (int sn = 580; sn <= 600; sn++) {
        errno = 0;
        long r = syscall(sn, 0, 0, 0, 0, 0, 0);
        if (errno != ENOSYS) {
            printf("    syscall(%d): ret=%ld errno=%d (%s)\n", sn, r, errno, strerror(errno));
        }
    }

    printf("\n");
}

/* ============================================ */
/* Test 5: IOKit memory mapping on open services */
/* ============================================ */
static void test_iokit_mmap(void) {
    printf("=== Test 5: IOKit Memory Mapping on Accessible Services ===\n");

    const char *services[] = {
        "AppleSMC", "IOSurfaceRoot", "AppleKeyStore",
        "AppleFDEKeyStore", "AppleMobileFileIntegrity",
        "AppleAPFSContainer",
        NULL
    };

    for (int i = 0; services[i]; i++) {
        io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault,
            IOServiceMatching(services[i]));
        if (!svc) continue;

        io_connect_t conn;
        kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        IOObjectRelease(svc);
        if (kr != KERN_SUCCESS) continue;

        int found = 0;
        for (uint32_t mtype = 0; mtype < 32; mtype++) {
            mach_vm_address_t addr = 0;
            mach_vm_size_t size = 0;
            kr = IOConnectMapMemory64(conn, mtype, mach_task_self(),
                                      &addr, &size, kIOMapAnywhere);
            if (kr == KERN_SUCCESS) {
                printf("  %s type=%u: MAPPED addr=0x%llx size=0x%llx", services[i], mtype, addr, size);
                /* Read first 32 bytes */
                if (size >= 32) {
                    printf(" first32=");
                    unsigned char *p = (unsigned char*)(uintptr_t)addr;
                    for (int j = 0; j < 32; j++)
                        printf("%02x", p[j]);
                }
                printf("\n");
                IOConnectUnmapMemory64(conn, mtype, mach_task_self(), addr);
                found = 1;
            }
        }
        if (!found)
            printf("  %s: no mappable memory types\n", services[i]);

        IOServiceClose(conn);
    }
    printf("\n");
}

static void run_isolated(const char *name, void (*func)(void)) {
    printf("[FORK] Running %s in isolated child...\n", name);
    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
        func();
        fflush(stdout);
        _exit(0);
    }
    int status;
    int waited = 0;
    for (int w = 0; w < 100; w++) { /* 10 seconds */
        if (waitpid(pid, &status, WNOHANG) > 0) { waited = 1; break; }
        usleep(100000);
    }
    if (!waited) {
        kill(pid, SIGKILL);
        waitpid(pid, &status, 0);
        printf("[FORK] %s: KILLED (timeout)\n\n", name);
    } else if (WIFSIGNALED(status)) {
        printf("[FORK] %s: CRASHED (signal %d)\n\n", name, WTERMSIG(status));
    } else {
        printf("[FORK] %s: exited %d\n\n", name, WEXITSTATUS(status));
    }
}

int main(void) {
    printf("=== Edge Case & Unusual Attack Surface Probe ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n");
    printf("macOS 26.3.1 (25D2128)\n\n");

    run_isolated("SMC", test_smc);
    run_isolated("AMFI", test_amfi);
    run_isolated("Mach Ports", test_mach_ports);
    run_isolated("New Syscalls", test_new_syscalls);
    run_isolated("IOKit mmap", test_iokit_mmap);

    printf("=== All edge case tests complete ===\n");
    return 0;
}
