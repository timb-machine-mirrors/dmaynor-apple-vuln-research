// kernel_info_probe.m — Systematic kernel info leak enumeration
// Phase 14.2: sysctl, proc_info, host_info Mach traps
// Build: clang -framework Foundation -o kernel_info_probe kernel_info_probe.m
// Run: ./kernel_info_probe

#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/proc_info.h>
#include <libproc.h>
#include <mach/mach.h>
#include <mach/host_info.h>
#include <mach/vm_statistics.h>
#include <mach/task_info.h>
#include <mach/thread_info.h>
#include <unistd.h>
#include <pwd.h>
#include <signal.h>

// ============================================================
// PART 1: Sysctl enumeration
// ============================================================

typedef struct {
    char name[256];
    int oid[CTL_MAXNAME];
    size_t oidlen;
    int type;
    size_t datalen;
    int readable;
    int sensitive; // flagged as potentially sensitive
    char value_preview[256];
} sysctl_entry_t;

static int g_total_sysctls = 0;
static int g_readable = 0;
static int g_sensitive = 0;

static int is_sensitive_name(const char *name) {
    // Flag sysctls that might leak sensitive info
    const char *patterns[] = {
        "kern.bootargs", "kern.uuid", "kern.bootsessionuuid",
        "hw.serial", "kern.hostname", "kern.osversion",
        "machdep.cpu", "kern.slide", "vm.kernel_page",
        "security", "kern.securelevel", "kern.aslr",
        "net.inet.tcp", "net.inet.udp", "net.route",
        "kern.proc", "kern.argmax", "kern.maxproc",
        "hw.memsize", "hw.physicalcpu", "hw.logicalcpu",
        "kern.osrelease", "kern.version", "kern.stackshot",
        "kern.coredump", "kern.sugid_coredump",
        "kern.nx", "kern.tfw_version", "hw.optional",
        "kern.iossupportversion", "kern.osproductversion",
        "kern.hv_vmm_present", "machdep.misc",
        NULL
    };
    for (int i = 0; patterns[i]; i++) {
        if (strstr(name, patterns[i])) return 1;
    }
    return 0;
}

static void enumerate_sysctl_tree(int *oid, size_t oidlen) {
    int next[CTL_MAXNAME + 2];
    size_t nextlen;
    char name[256];
    size_t namelen;

    // Get next OID
    int lookup[CTL_MAXNAME + 2];
    lookup[0] = 0; // CTL_UNSPEC
    lookup[1] = 2; // next
    memcpy(lookup + 2, oid, oidlen * sizeof(int));

    while (1) {
        nextlen = sizeof(next);
        if (sysctl(lookup, (u_int)(oidlen + 2), next, &nextlen, NULL, 0) < 0) break;

        size_t next_oidlen = nextlen / sizeof(int);

        // Check if we've gone past our subtree
        if (next_oidlen < oidlen) break;
        int past = 0;
        for (size_t i = 0; i < oidlen && i < next_oidlen; i++) {
            if (next[i] != oid[i]) { past = 1; break; }
        }
        if (past && oidlen > 0) break;

        // Get name
        int name_oid[CTL_MAXNAME + 2];
        name_oid[0] = 0;
        name_oid[1] = 1; // name
        memcpy(name_oid + 2, next, next_oidlen * sizeof(int));
        namelen = sizeof(name);
        if (sysctl(name_oid, (u_int)(next_oidlen + 2), name, &namelen, NULL, 0) < 0) {
            snprintf(name, sizeof(name), "oid.%d", next[0]);
        }

        g_total_sysctls++;

        // Try to read value
        char buf[4096];
        size_t buflen = sizeof(buf);
        memset(buf, 0, sizeof(buf));
        int readable = (sysctl(next, (u_int)next_oidlen, buf, &buflen, NULL, 0) == 0);

        int sensitive = is_sensitive_name(name);

        if (readable) {
            g_readable++;
            if (sensitive) {
                g_sensitive++;
                // Print sensitive readable sysctls
                printf("[SENSITIVE] %s (len=%zu): ", name, buflen);
                if (buflen > 0 && buflen <= 256) {
                    // Try as string
                    int is_string = 1;
                    for (size_t i = 0; i < buflen - 1; i++) {
                        if (buf[i] == 0) { is_string = 0; break; }
                        if (buf[i] < 0x20 || buf[i] > 0x7e) { is_string = 0; break; }
                    }
                    if (is_string && buflen > 1) {
                        printf("\"%.*s\"\n", (int)(buflen - 1), buf);
                    } else if (buflen == sizeof(int)) {
                        printf("%d (0x%x)\n", *(int *)buf, *(unsigned int *)buf);
                    } else if (buflen == sizeof(long long)) {
                        printf("%lld (0x%llx)\n", *(long long *)buf, *(unsigned long long *)buf);
                    } else {
                        printf("[binary %zu bytes]\n", buflen);
                    }
                } else {
                    printf("[%zu bytes]\n", buflen);
                }
            }
        }

        // Set up for next iteration
        memcpy(lookup + 2, next, next_oidlen * sizeof(int));
        oidlen = next_oidlen;
    }
}

static void test_sysctl(void) {
    printf("\n========================================\n");
    printf("PART 1: Sysctl Enumeration\n");
    printf("========================================\n");

    // Enumerate all sysctls from root
    int root[] = {1}; // CTL_KERN
    enumerate_sysctl_tree(root, 0);

    printf("\n[SYSCTL SUMMARY] Total: %d, Readable: %d (%.1f%%), Sensitive+Readable: %d\n",
           g_total_sysctls, g_readable, 100.0 * g_readable / g_total_sysctls, g_sensitive);

    // Specifically test high-value sysctls
    printf("\n--- High-value sysctl checks ---\n");

    struct { const char *name; } checks[] = {
        {"kern.bootargs"},
        {"kern.uuid"},
        {"kern.bootsessionuuid"},
        {"kern.version"},
        {"kern.osversion"},
        {"kern.osproductversion"},
        {"kern.hostname"},
        {"hw.memsize"},
        {"hw.physicalcpu"},
        {"hw.logicalcpu"},
        {"hw.cputype"},
        {"hw.cpusubtype"},
        {"hw.cpufamily"},
        {"hw.cpufrequency_max"},
        {"hw.optional.arm.FEAT_MTE"},
        {"hw.optional.arm.FEAT_MTE2"},
        {"hw.optional.arm.FEAT_MTE4"},
        {"hw.optional.arm.FEAT_BTI"},
        {"hw.optional.arm.FEAT_FPAC"},
        {"hw.optional.arm.FEAT_SME"},
        {"hw.optional.arm.FEAT_SME2"},
        {"machdep.cpu.brand_string"},
        {"kern.maxproc"},
        {"kern.maxfiles"},
        {"kern.securelevel"},
        {"kern.nx"},
        {"kern.aslr"},
        {"kern.slide"},
        {"kern.stack_size"},
        {"kern.coredump"},
        {"kern.sugid_coredump"},
        {"security.mac.sandbox.sentinel"},
        {"vm.swapusage"},
        {"kern.hv_vmm_present"},
        {"kern.iossupportversion"},
        {NULL}
    };

    for (int i = 0; checks[i].name; i++) {
        char buf[4096];
        size_t buflen = sizeof(buf);
        memset(buf, 0, sizeof(buf));

        if (sysctlbyname(checks[i].name, buf, &buflen, NULL, 0) == 0) {
            printf("  %-45s = ", checks[i].name);
            // Detect type
            int is_str = 1;
            for (size_t j = 0; j < buflen - 1 && buflen > 1; j++) {
                if (buf[j] < 0x20 || buf[j] > 0x7e) { is_str = 0; break; }
            }
            if (is_str && buflen > 1 && buf[buflen-1] == 0) {
                printf("\"%s\"\n", buf);
            } else if (buflen == 4) {
                printf("%d (0x%08x)\n", *(int *)buf, *(unsigned *)buf);
            } else if (buflen == 8) {
                printf("%lld (0x%016llx)\n", *(long long *)buf, *(unsigned long long *)buf);
            } else {
                printf("[%zu bytes]\n", buflen);
            }
        } else {
            printf("  %-45s = [DENIED/MISSING]\n", checks[i].name);
        }
    }
}

// ============================================================
// PART 2: proc_info enumeration
// ============================================================

static void test_proc_info(void) {
    printf("\n========================================\n");
    printf("PART 2: proc_info syscall probing\n");
    printf("========================================\n");

    // List all visible processes
    int pids[4096];
    int count = proc_listallpids(pids, sizeof(pids));
    printf("proc_listallpids: %d processes visible\n", count);

    // Categorize by UID accessibility
    int own_procs = 0, root_procs = 0, other_procs = 0;
    int info_accessible = 0;

    for (int i = 0; i < count && i < 4096; i++) {
        struct proc_bsdinfo info;
        int ret = proc_pidinfo(pids[i], PROC_PIDTBSDINFO, 0, &info, sizeof(info));
        if (ret > 0) {
            info_accessible++;
            if (info.pbi_uid == getuid()) own_procs++;
            else if (info.pbi_uid == 0) root_procs++;
            else other_procs++;
        }
    }
    printf("Info accessible: %d/%d (own=%d, root=%d, other=%d)\n",
           info_accessible, count, own_procs, root_procs, other_procs);

    // Test what info we can get about interesting processes
    printf("\n--- Cross-process info extraction ---\n");

    struct { const char *name; pid_t pid; } targets[] = {
        {"kernel_task", 0},
        {"launchd", 1},
        {NULL, 0}
    };

    // Also find some interesting daemons
    for (int i = 0; i < count && i < 4096; i++) {
        struct proc_bsdinfo info;
        if (proc_pidinfo(pids[i], PROC_PIDTBSDINFO, 0, &info, sizeof(info)) <= 0) continue;

        char path[PROC_PIDPATHINFO_MAXSIZE];
        int pathlen = proc_pidpath(pids[i], path, sizeof(path));

        // Test various info types for each accessible process
        if (pids[i] == 1 || info.pbi_uid == 0) {
            // Try to get detailed info about root processes
            struct proc_taskinfo tinfo;
            int tret = proc_pidinfo(pids[i], PROC_PIDTASKINFO, 0, &tinfo, sizeof(tinfo));

            // Just report a few interesting ones
            if (pids[i] <= 5 || strstr(info.pbi_name, "securityd") ||
                strstr(info.pbi_name, "kernel") || strstr(info.pbi_name, "WindowServer")) {
                printf("  PID %5d %-25s uid=%-5d", pids[i], info.pbi_name, info.pbi_uid);
                if (tret > 0) {
                    printf(" threads=%d vsize=%lluMB rsize=%lluMB",
                           tinfo.pti_threadnum,
                           tinfo.pti_virtual_size / 1048576,
                           tinfo.pti_resident_size / 1048576);
                }
                if (pathlen > 0) {
                    // Just show last component
                    char *base = strrchr(path, '/');
                    printf(" path=...%s", base ? base : path);
                }
                printf("\n");
            }
        }
    }

    // Test proc_pidinfo for our own process — what's accessible
    printf("\n--- Self-process info flavors ---\n");
    pid_t mypid = getpid();

    // Test all flavors
    struct { int flavor; const char *name; size_t size; } flavors[] = {
        {PROC_PIDTBSDINFO, "TBSDINFO", sizeof(struct proc_bsdinfo)},
        {PROC_PIDTASKINFO, "TASKINFO", sizeof(struct proc_taskinfo)},
        {PROC_PIDTASKALLINFO, "TASKALLINFO", sizeof(struct proc_taskallinfo)},
        {PROC_PIDTHREADINFO, "THREADINFO", sizeof(struct proc_threadinfo)},
        {PROC_PIDLISTTHREADS, "LISTTHREADS", 4096},
        {PROC_PIDREGIONINFO, "REGIONINFO", sizeof(struct proc_regioninfo)},
        {PROC_PIDREGIONPATHINFO, "REGIONPATHINFO", sizeof(struct proc_regionwithpathinfo)},
        {PROC_PIDVNODEPATHINFO, "VNODEPATHINFO", sizeof(struct proc_vnodepathinfo)},
        {PROC_PIDPATHINFO, "PATHINFO", PROC_PIDPATHINFO_MAXSIZE},
        {PROC_PIDLISTFDS, "LISTFDS", 4096},
        {0, NULL, 0}
    };

    for (int i = 0; flavors[i].name; i++) {
        char buf[8192];
        memset(buf, 0, sizeof(buf));
        int ret = proc_pidinfo(mypid, flavors[i].flavor, 0, buf, (int)flavors[i].size);
        printf("  %-20s: %s (%d bytes)\n", flavors[i].name, ret > 0 ? "OK" : "DENIED", ret);
    }

    // Test cross-process: can we read fd list of other processes?
    printf("\n--- Cross-process fd/region access ---\n");
    for (int i = 0; i < count && i < 20; i++) {
        if (pids[i] == mypid) continue;
        struct proc_bsdinfo binfo;
        if (proc_pidinfo(pids[i], PROC_PIDTBSDINFO, 0, &binfo, sizeof(binfo)) <= 0) continue;
        if (binfo.pbi_uid != 0) continue; // Focus on root processes

        char fds[16384];
        int fdret = proc_pidinfo(pids[i], PROC_PIDLISTFDS, 0, fds, sizeof(fds));

        char regions[4096];
        int regret = proc_pidinfo(pids[i], PROC_PIDREGIONINFO, 0, regions, sizeof(regions));

        struct proc_taskinfo tinfo;
        int tret = proc_pidinfo(pids[i], PROC_PIDTASKINFO, 0, &tinfo, sizeof(tinfo));

        if (fdret > 0 || regret > 0 || tret > 0) {
            printf("  PID %5d %-20s: fds=%s(%d) regions=%s(%d) task=%s(%d)\n",
                   pids[i], binfo.pbi_name,
                   fdret > 0 ? "OK" : "NO", fdret,
                   regret > 0 ? "OK" : "NO", regret,
                   tret > 0 ? "OK" : "NO", tret);
        }
        if (fdret > 0 && fdret >= (int)sizeof(struct proc_fdinfo)) {
            int nfds = fdret / sizeof(struct proc_fdinfo);
            printf("    → %d file descriptors readable for root process %s!\n", nfds, binfo.pbi_name);
        }
    }
}

// ============================================================
// PART 3: Mach host info
// ============================================================

static void test_mach_host(void) {
    printf("\n========================================\n");
    printf("PART 3: Mach host_info traps\n");
    printf("========================================\n");

    mach_port_t host = mach_host_self();

    // HOST_BASIC_INFO
    {
        host_basic_info_data_t info;
        mach_msg_type_number_t count = HOST_BASIC_INFO_COUNT;
        kern_return_t kr = host_info(host, HOST_BASIC_INFO, (host_info_t)&info, &count);
        printf("HOST_BASIC_INFO: %s\n", kr == KERN_SUCCESS ? "OK" : "DENIED");
        if (kr == KERN_SUCCESS) {
            printf("  max_cpus=%d, avail_cpus=%d, memory=%llu MB, cpu_type=%d, cpu_subtype=%d\n",
                   info.max_cpus, info.avail_cpus, info.max_mem / 1048576,
                   info.cpu_type, info.cpu_subtype);
        }
    }

    // HOST_VM_INFO
    {
        vm_statistics64_data_t vmstat;
        mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
        kern_return_t kr = host_statistics64(host, HOST_VM_INFO64, (host_info64_t)&vmstat, &count);
        printf("HOST_VM_INFO64: %s\n", kr == KERN_SUCCESS ? "OK" : "DENIED");
        if (kr == KERN_SUCCESS) {
            printf("  free=%llu MB, active=%llu MB, inactive=%llu MB, wired=%llu MB\n",
                   (uint64_t)vmstat.free_count * 16384 / 1048576,
                   (uint64_t)vmstat.active_count * 16384 / 1048576,
                   (uint64_t)vmstat.inactive_count * 16384 / 1048576,
                   (uint64_t)vmstat.wire_count * 16384 / 1048576);
            printf("  pageins=%llu, pageouts=%llu, faults=%llu, cow=%llu\n",
                   vmstat.pageins, vmstat.pageouts, vmstat.faults, vmstat.cow_faults);
            printf("  compressions=%llu, decompressions=%llu, swapins=%llu, swapouts=%llu\n",
                   vmstat.compressions, vmstat.decompressions, vmstat.swapins, vmstat.swapouts);
            printf("  zero_fill=%llu, reactivations=%llu, purges=%llu\n",
                   vmstat.zero_fill_count, vmstat.reactivations, vmstat.purges);
        }
    }

    // HOST_LOAD_INFO
    {
        host_load_info_data_t load;
        mach_msg_type_number_t count = HOST_LOAD_INFO_COUNT;
        kern_return_t kr = host_statistics(host, HOST_LOAD_INFO, (host_info_t)&load, &count);
        printf("HOST_LOAD_INFO: %s\n", kr == KERN_SUCCESS ? "OK" : "DENIED");
        if (kr == KERN_SUCCESS) {
            printf("  avenrun[0]=%d avenrun[1]=%d avenrun[2]=%d\n",
                   load.avenrun[0], load.avenrun[1], load.avenrun[2]);
            printf("  mach_factor[0]=%d mach_factor[1]=%d\n",
                   load.mach_factor[0], load.mach_factor[1]);
        }
    }

    // HOST_CPU_LOAD_INFO
    {
        host_cpu_load_info_data_t cpuload;
        mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
        kern_return_t kr = host_statistics(host, HOST_CPU_LOAD_INFO, (host_info_t)&cpuload, &count);
        printf("HOST_CPU_LOAD_INFO: %s\n", kr == KERN_SUCCESS ? "OK" : "DENIED");
        if (kr == KERN_SUCCESS) {
            printf("  user=%u, system=%u, idle=%u, nice=%u\n",
                   cpuload.cpu_ticks[CPU_STATE_USER], cpuload.cpu_ticks[CPU_STATE_SYSTEM],
                   cpuload.cpu_ticks[CPU_STATE_IDLE], cpuload.cpu_ticks[CPU_STATE_NICE]);
        }
    }

    // HOST_SCHED_INFO
    {
        host_sched_info_data_t sched;
        mach_msg_type_number_t count = HOST_SCHED_INFO_COUNT;
        kern_return_t kr = host_info(host, HOST_SCHED_INFO, (host_info_t)&sched, &count);
        printf("HOST_SCHED_INFO: %s\n", kr == KERN_SUCCESS ? "OK" : "DENIED");
        if (kr == KERN_SUCCESS) {
            printf("  min_timeout=%d, min_quantum=%d\n", sched.min_timeout, sched.min_quantum);
        }
    }

    // Try privileged info
    printf("\n--- Privileged host info ---\n");

    // host_processor_info
    {
        processor_info_array_t cpuInfo;
        mach_msg_type_number_t cpuInfoCount;
        natural_t cpuCount;
        kern_return_t kr = host_processor_info(host, PROCESSOR_CPU_LOAD_INFO, &cpuCount, &cpuInfo, &cpuInfoCount);
        printf("host_processor_info(CPU_LOAD): %s", kr == KERN_SUCCESS ? "OK" : "DENIED");
        if (kr == KERN_SUCCESS) {
            printf(" — %u CPUs, %u info entries\n", cpuCount, cpuInfoCount);
            // Per-CPU load info
            processor_cpu_load_info_t loadInfo = (processor_cpu_load_info_t)cpuInfo;
            for (unsigned i = 0; i < cpuCount && i < 4; i++) {
                printf("  CPU%u: user=%u sys=%u idle=%u nice=%u\n", i,
                       loadInfo[i].cpu_ticks[CPU_STATE_USER],
                       loadInfo[i].cpu_ticks[CPU_STATE_SYSTEM],
                       loadInfo[i].cpu_ticks[CPU_STATE_IDLE],
                       loadInfo[i].cpu_ticks[CPU_STATE_NICE]);
            }
            if (cpuCount > 4) printf("  ... (%u more CPUs)\n", cpuCount - 4);
            vm_deallocate(mach_task_self(), (vm_address_t)cpuInfo, cpuInfoCount * sizeof(int));
        } else {
            printf("\n");
        }
    }

    // Try to get special ports
    printf("\n--- Host special ports ---\n");
    for (int port_id = 1; port_id <= 20; port_id++) {
        mach_port_t special;
        kern_return_t kr = host_get_special_port(host, HOST_LOCAL_NODE, port_id, &special);
        if (kr == KERN_SUCCESS && special != MACH_PORT_NULL) {
            printf("  host_special_port[%d]: accessible (port=%u)\n", port_id, special);
            mach_port_deallocate(mach_task_self(), special);
        }
    }

    // task_for_pid attempts
    printf("\n--- task_for_pid probes ---\n");
    pid_t targets[] = {0, 1, getppid()};
    const char *names[] = {"kernel", "launchd", "parent"};
    for (int i = 0; i < 3; i++) {
        mach_port_t task;
        kern_return_t kr = task_for_pid(mach_task_self(), targets[i], &task);
        printf("  task_for_pid(%s/%d): %s (kr=0x%x)\n", names[i], targets[i],
               kr == KERN_SUCCESS ? "OK" : "DENIED", kr);
        if (kr == KERN_SUCCESS) {
            mach_port_deallocate(mach_task_self(), task);
        }
    }
}

// ============================================================
// PART 4: Additional kernel interfaces
// ============================================================

static void test_additional(void) {
    printf("\n========================================\n");
    printf("PART 4: Additional kernel info interfaces\n");
    printf("========================================\n");

    // kqueue / kevent info
    printf("--- proc_info rusage ---\n");
    struct rusage_info_v4 ri;
    int ret = proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&ri);
    printf("proc_pid_rusage(self): %s\n", ret == 0 ? "OK" : "DENIED");
    if (ret == 0) {
        printf("  mem_phys_footprint=%llu, cpu_time_user=%llu ns, cpu_time_sys=%llu ns\n",
               ri.ri_phys_footprint,
               ri.ri_user_time, ri.ri_system_time);
    }

    // Try for other processes
    ret = proc_pid_rusage(1, RUSAGE_INFO_V4, (rusage_info_t *)&ri);
    printf("proc_pid_rusage(launchd): %s\n", ret == 0 ? "OK" : "DENIED");
    if (ret == 0) {
        printf("  [INFO LEAK] launchd: mem=%llu, cpu_user=%llu, cpu_sys=%llu\n",
               ri.ri_phys_footprint, ri.ri_user_time, ri.ri_system_time);
    }

    // Kernel boot UUID
    printf("\n--- Interesting sysctls for fingerprinting ---\n");
    char buf[256];
    size_t len;

    const char *fingerprint_sysctls[] = {
        "kern.bootsessionuuid",
        "kern.uuid",
        "hw.machine",
        "hw.model",
        "hw.targettype",
        "hw.product",
        "kern.ostype",
        "kern.osrelease",
        "kern.osrevision",
        "kern.boottime",
        "machdep.cpu.cores_per_package",
        "machdep.cpu.core_count",
        "machdep.cpu.thread_count",
        "machdep.cpu.logical_per_package",
        "hw.perflevel0.physicalcpu",
        "hw.perflevel1.physicalcpu",
        "hw.perflevel0.cpusperl2",
        "hw.perflevel1.cpusperl2",
        "hw.perflevel0.l1dcachesize",
        "hw.perflevel0.l2cachesize",
        "hw.perflevel1.l1dcachesize",
        "hw.perflevel1.l2cachesize",
        NULL
    };

    for (int i = 0; fingerprint_sysctls[i]; i++) {
        len = sizeof(buf);
        memset(buf, 0, sizeof(buf));
        if (sysctlbyname(fingerprint_sysctls[i], buf, &len, NULL, 0) == 0) {
            printf("  %-42s = ", fingerprint_sysctls[i]);
            // Detect type
            int is_str = 1;
            for (size_t j = 0; j + 1 < len; j++) {
                if (buf[j] < 0x20 || buf[j] > 0x7e) { is_str = 0; break; }
            }
            if (is_str && len > 1 && buf[len-1] == 0) {
                printf("%s\n", buf);
            } else if (len == 4) {
                printf("%d\n", *(int *)buf);
            } else if (len == 8) {
                printf("%lld\n", *(long long *)buf);
            } else {
                printf("[%zu bytes]\n", len);
            }
        }
    }

    // KASLR slide (should be blocked)
    printf("\n--- KASLR slide check ---\n");
    len = sizeof(buf);
    if (sysctlbyname("kern.slide", buf, &len, NULL, 0) == 0) {
        printf("  [CRITICAL] kern.slide readable: 0x%llx\n", *(unsigned long long *)buf);
    } else {
        printf("  kern.slide: DENIED (correct behavior)\n");
    }

    // Zone info
    printf("\n--- Zone info ---\n");
    len = sizeof(buf);
    if (sysctlbyname("kern.zleak.active", buf, &len, NULL, 0) == 0) {
        printf("  kern.zleak.active: %d\n", *(int *)buf);
    }

    // Check if we can read /dev/kmem or /dev/mem
    printf("\n--- Device file access ---\n");
    const char *devs[] = {"/dev/kmem", "/dev/mem", "/dev/dtrace", "/dev/oslog", NULL};
    for (int i = 0; devs[i]; i++) {
        FILE *f = fopen(devs[i], "r");
        printf("  %-20s: %s\n", devs[i], f ? "ACCESSIBLE" : "denied");
        if (f) fclose(f);
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("Kernel Info Leak Probe — Phase 14.2\n");
        printf("Target: Apple M5 (T8142), macOS 26\n");
        printf("PID: %d, UID: %d, EUID: %d\n\n", getpid(), getuid(), geteuid());

        test_sysctl();
        test_proc_info();
        test_mach_host();
        test_additional();

        printf("\n========================================\n");
        printf("Kernel Info Leak Probe complete.\n");
        printf("========================================\n");
    }
    return 0;
}
