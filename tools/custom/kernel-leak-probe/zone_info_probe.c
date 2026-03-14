// zone_info_probe.c — Kernel zone info leak analysis
// Tests mach_zone_info/mach_memory_info for KASLR/heap layout leaks
// Phase 19.3 — apple-vuln-research
//
// Compile: clang -framework IOKit zone_info_probe.c -o zone_info_probe

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/sysctl.h>
#include <unistd.h>
#include <mach/mach.h>
#include <mach/mach_host.h>

// mach_zone_info — enumerate all kernel zones
static void probe_zone_info(void) {
    printf("=== mach_zone_info ===\n\n");

    mach_zone_name_t *names = NULL;
    mach_zone_info_t *info = NULL;
    mach_msg_type_number_t name_count = 0, info_count = 0;

    kern_return_t kr = mach_zone_info(mach_host_self(),
        &names, &name_count, &info, &info_count);

    if (kr != KERN_SUCCESS) {
        printf("mach_zone_info: 0x%x (%s)\n", kr, mach_error_string(kr));
        printf("NOTE: mach_zone_info may be restricted on production kernels\n");
        return;
    }

    printf("Zone count: %u\n\n", name_count);

    // Analyze for KASLR/layout information
    uint64_t total_cur_size = 0;
    uint64_t total_max_size = 0;
    int zones_with_address = 0;
    int largest_zone_idx = -1;
    uint64_t largest_zone_size = 0;

    printf("%-40s %8s %10s %10s %10s %10s\n",
        "Zone Name", "ElemSz", "CurSize", "MaxSize", "Alloc", "Free");
    printf("%-40s %8s %10s %10s %10s %10s\n",
        "----------------------------------------", "--------", "----------",
        "----------", "----------", "----------");

    for (unsigned i = 0; i < name_count && i < info_count; i++) {
        uint64_t elem_size = info[i].mzi_elem_size;
        uint64_t cur_size = info[i].mzi_cur_size;
        uint64_t max_size = info[i].mzi_max_size;
        uint64_t count = info[i].mzi_count;
        uint64_t free = 0; // mzi_free_count not in current struct

        total_cur_size += cur_size;
        total_max_size += max_size;

        if (cur_size > largest_zone_size) {
            largest_zone_size = cur_size;
            largest_zone_idx = i;
        }

        // Print interesting zones
        if (cur_size > 0) {
            printf("%-40s %8llu %10llu %10llu %10llu %10llu\n",
                names[i].mzn_name, elem_size, cur_size, max_size, count, free);
        }
    }

    printf("\n=== Zone Statistics ===\n");
    printf("Total zones: %u\n", name_count);
    printf("Total current size: %llu MB\n", total_cur_size / (1024*1024));
    printf("Total max size: %llu MB\n", total_max_size / (1024*1024));
    if (largest_zone_idx >= 0) {
        printf("Largest zone: %s (%llu MB)\n",
            names[largest_zone_idx].mzn_name, largest_zone_size / (1024*1024));
    }

    // Check for address-like values in zone info
    printf("\n=== Address Leak Analysis ===\n");
    for (unsigned i = 0; i < name_count && i < info_count; i++) {
        // Check if any field looks like a kernel address
        uint64_t vals[] = {info[i].mzi_cur_size, info[i].mzi_max_size,
                           info[i].mzi_elem_size, info[i].mzi_count};
        for (int j = 0; j < 4; j++) {
            if ((vals[j] >> 40) == 0xFFFFFF || (vals[j] >> 40) == 0xFFFFFE) {
                printf("  POTENTIAL KADDR: zone=%s field=%d value=0x%016llx\n",
                    names[i].mzn_name, j, vals[j]);
                zones_with_address++;
            }
        }
    }
    if (zones_with_address == 0) {
        printf("  No kernel addresses leaked via zone info fields\n");
    }

    // Look for KASLR-sensitive zone names
    printf("\n=== Security-Relevant Zones ===\n");
    const char *sec_patterns[] = {
        "ipc", "task", "thread", "proc", "port", "voucher",
        "trust", "amfi", "sandbox", "mac_", "cs_blob",
        "kalloc", "vm_map", "pmap", "iokit", "bsd"
    };
    for (unsigned i = 0; i < name_count; i++) {
        for (int p = 0; p < 16; p++) {
            if (strstr(names[i].mzn_name, sec_patterns[p])) {
                printf("  %-40s elem=%llu cur=%llu max=%llu count=%llu\n",
                    names[i].mzn_name,
                    info[i].mzi_elem_size, info[i].mzi_cur_size,
                    info[i].mzi_max_size, info[i].mzi_count);
                break;
            }
        }
    }

    vm_deallocate(mach_task_self(), (vm_address_t)names,
        name_count * sizeof(mach_zone_name_t));
    vm_deallocate(mach_task_self(), (vm_address_t)info,
        info_count * sizeof(mach_zone_info_t));
}

// mach_memory_info — get kernel memory usage details
static void probe_memory_info(void) {
    printf("\n=== mach_memory_info ===\n\n");

    mach_zone_name_t *names2 = NULL;
    mach_zone_info_t *info2 = NULL;
    mach_memory_info_t *mem_info = NULL;
    mach_msg_type_number_t nc2 = 0, ic2 = 0, mc = 0;

    kern_return_t kr = mach_memory_info(mach_host_self(),
        &names2, &nc2, &info2, &ic2, &mem_info, &mc);

    if (kr != KERN_SUCCESS) {
        printf("mach_memory_info: 0x%x (%s)\n", kr, mach_error_string(kr));
        return;
    }

    unsigned n_entries = mc / (sizeof(mach_memory_info_t) / sizeof(integer_t));
    printf("Memory info entries: %u (from %u raw)\n\n", n_entries, mc);

    printf("%-40s %12s %12s %12s %8s\n", "Name", "Site", "Size", "Free", "Flags");
    printf("%-40s %12s %12s %12s %8s\n",
        "----------------------------------------", "------------",
        "------------", "------------", "--------");

    int addr_leaks = 0;
    for (unsigned i = 0; i < n_entries; i++) {
        if (mem_info[i].size > 0) {
            printf("%-40s 0x%08llx %12llu %12llu 0x%04llx\n",
                mem_info[i].name,
                mem_info[i].site,
                mem_info[i].size,
                mem_info[i].free,
                mem_info[i].flags);

            // Check site field for kernel addresses
            if ((mem_info[i].site >> 40) == 0xFFFFFF ||
                (mem_info[i].site >> 40) == 0xFFFFFE) {
                printf("  ^^^ KERNEL ADDRESS IN SITE FIELD: 0x%016llx\n", mem_info[i].site);
                addr_leaks++;
            }
        }
    }

    printf("\nKernel address leaks found: %d\n", addr_leaks);

    if (names2) vm_deallocate(mach_task_self(), (vm_address_t)names2, nc2 * sizeof(mach_zone_name_t));
    if (info2) vm_deallocate(mach_task_self(), (vm_address_t)info2, ic2 * sizeof(mach_zone_info_t));
    if (mem_info) vm_deallocate(mach_task_self(), (vm_address_t)mem_info, mc * sizeof(integer_t));
}

// host_zone_info — alternative zone query
static void probe_host_zone_info(void) {
    printf("\n=== host_zone_info (alternative) ===\n\n");

    // Try the host_zone_info MIG call directly
    kern_return_t kr;

    // First check basic host info
    host_basic_info_data_t hinfo;
    mach_msg_type_number_t hcount = HOST_BASIC_INFO_COUNT;
    kr = host_info(mach_host_self(), HOST_BASIC_INFO, (host_info_t)&hinfo, &hcount);
    if (kr == KERN_SUCCESS) {
        printf("Host: %d CPUs, %llu MB memory\n", hinfo.max_cpus,
            hinfo.max_mem / (1024*1024));
    }

    // Try vm_info
    vm_statistics64_data_t vmstat;
    mach_msg_type_number_t vmcount = HOST_VM_INFO64_COUNT;
    kr = host_statistics64(mach_host_self(), HOST_VM_INFO64,
        (host_info64_t)&vmstat, &vmcount);
    if (kr == KERN_SUCCESS) {
        printf("VM: free=%llu active=%llu inactive=%llu wired=%llu (pages)\n",
            (uint64_t)vmstat.free_count,
            (uint64_t)vmstat.active_count,
            (uint64_t)vmstat.inactive_count,
            (uint64_t)vmstat.wire_count);
        printf("    compressor=%llu compressed=%llu\n",
            (uint64_t)vmstat.compressor_page_count,
            (uint64_t)vmstat.total_uncompressed_pages_in_compressor);
    }
}

// Timing-based zone occupancy analysis
static void probe_zone_timing(void) {
    printf("\n=== Zone Occupancy Timing Analysis ===\n\n");
    printf("Polling mach_zone_info 5 times at 1s intervals...\n\n");

    for (int iter = 0; iter < 5; iter++) {
        mach_zone_name_t *names = NULL;
        mach_zone_info_t *info = NULL;
        mach_msg_type_number_t nc = 0, ic = 0;

        uint64_t t0, t1;
        struct timeval tv;
        gettimeofday(&tv, NULL);
        t0 = (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;

        kern_return_t kr = mach_zone_info(mach_host_self(), &names, &nc, &info, &ic);

        gettimeofday(&tv, NULL);
        t1 = (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;

        if (kr == KERN_SUCCESS) {
            // Sum up a few key zones
            uint64_t ipc_ports = 0, tasks = 0, threads = 0;
            for (unsigned i = 0; i < nc && i < ic; i++) {
                if (strstr(names[i].mzn_name, "ipc_port"))
                    ipc_ports = info[i].mzi_count;
                else if (strcmp(names[i].mzn_name, "tasks") == 0)
                    tasks = info[i].mzi_count;
                else if (strcmp(names[i].mzn_name, "threads") == 0)
                    threads = info[i].mzi_count;
            }
            printf("  [%d] %llu us | ports=%llu tasks=%llu threads=%llu zones=%u\n",
                iter, t1-t0, ipc_ports, tasks, threads, nc);

            vm_deallocate(mach_task_self(), (vm_address_t)names,
                nc * sizeof(mach_zone_name_t));
            vm_deallocate(mach_task_self(), (vm_address_t)info,
                ic * sizeof(mach_zone_info_t));
        } else {
            printf("  [%d] FAILED: 0x%x\n", iter, kr);
        }

        if (iter < 4) sleep(1);
    }
}

// Check kernel sysctl for address leaks
static void probe_sysctl_leaks(void) {
    printf("\n=== Kernel sysctl Address Leak Check ===\n\n");

    // Try to read kernel addresses via sysctl
    struct {
        const char *name;
        int type; // 0=int, 1=long, 2=string, 3=opaque
    } sysctls[] = {
        {"kern.boottime", 0},
        {"kern.version", 2},
        {"kern.osversion", 2},
        {"kern.uuid", 2},
        {"kern.bootsessionuuid", 2},
        {"vm.loadavg", 3},
        {"hw.memsize", 1},
        {"machdep.cpu.brand_string", 2},
        {"security.mac.sandbox.enabled", 0},
        {"kern.maxproc", 0},
        {"kern.maxfiles", 0},
        {"kern.maxfilesperproc", 0},
        {NULL, 0}
    };

    for (int i = 0; sysctls[i].name; i++) {
        char buf[256] = {0};
        size_t len = sizeof(buf);
        int ret = sysctlbyname(sysctls[i].name, buf, &len, NULL, 0);
        if (ret == 0) {
            if (sysctls[i].type == 2) {
                printf("  %-40s = %s\n", sysctls[i].name, buf);
            } else if (sysctls[i].type == 1) {
                printf("  %-40s = %lld\n", sysctls[i].name, *(long long *)buf);
            } else {
                printf("  %-40s = %d\n", sysctls[i].name, *(int *)buf);
            }

            // Check for kernel addresses in raw data
            for (size_t j = 0; j + 7 < len; j++) {
                uint64_t val = *(uint64_t *)(buf + j);
                if ((val >> 40) == 0xFFFFFF || (val >> 40) == 0xFFFFFE) {
                    printf("    ^^^ POTENTIAL KADDR at offset %zu: 0x%016llx\n", j, val);
                }
            }
        } else {
            printf("  %-40s = (error %d)\n", sysctls[i].name, ret);
        }
    }

    // Check for KASLR-relevant sysctls
    printf("\n  Security-relevant sysctls:\n");
    const char *sec_sysctls[] = {
        "security.codesigning.security_boot_mode_complete",
        "security.mac.amfi.developer_mode_status",
        "kern.hv_vmm_present",
        "kern.secure_kernel",
        "kern.development_kernel",
        NULL
    };
    for (int i = 0; sec_sysctls[i]; i++) {
        int val = 0;
        size_t len = sizeof(val);
        if (sysctlbyname(sec_sysctls[i], &val, &len, NULL, 0) == 0) {
            printf("  %-50s = %d\n", sec_sysctls[i], val);
        }
    }
}

int main(void) {
    printf("Kernel Info Leak Analysis — Phase 19.3\n");
    printf("apple-vuln-research\n");
    printf("=========================================\n\n");

    probe_zone_info();
    probe_memory_info();
    probe_host_zone_info();
    probe_zone_timing();
    probe_sysctl_leaks();

    return 0;
}
