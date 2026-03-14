// sysctl_deep_probe.m — Enumerate all readable sysctls for info leak analysis
// Compile: clang -framework Foundation sysctl_deep_probe.m -o sysctl_deep_probe
// Usage: ./sysctl_deep_probe [--walk] [--security] [--hidden]

#import <Foundation/Foundation.h>
#include <sys/sysctl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <mach/mach.h>

// Walk the entire sysctl OID tree
void walk_oid_tree(int *oid, int oidlen, int depth, int *total, int *readable, int *denied, FILE *outf) {
    int next[CTL_MAXNAME + 2];
    size_t nextlen;

    // Get next OID
    int qoid[CTL_MAXNAME + 2];
    qoid[0] = 0; // sysctl internal
    qoid[1] = 2; // next
    memcpy(qoid + 2, oid, oidlen * sizeof(int));

    nextlen = sizeof(next);
    if (sysctl(qoid, oidlen + 2, next, &nextlen, NULL, 0) < 0) return;
    nextlen /= sizeof(int);

    // Check we haven't left the subtree
    if (oidlen > 0 && (nextlen < 1 || next[0] != oid[0])) return;

    // Get name
    char name[256] = {0};
    int nqoid[CTL_MAXNAME + 2];
    nqoid[0] = 0;
    nqoid[1] = 1; // name
    memcpy(nqoid + 2, next, nextlen * sizeof(int));
    size_t namelen = sizeof(name);
    if (sysctl(nqoid, nextlen + 2, name, &namelen, NULL, 0) < 0) {
        snprintf(name, sizeof(name), "oid.%d", next[0]);
    }

    // Get format/type
    char fmt[256] = {0};
    unsigned int kind = 0;
    int fqoid[CTL_MAXNAME + 2];
    fqoid[0] = 0;
    fqoid[1] = 4; // oidfmt
    memcpy(fqoid + 2, next, nextlen * sizeof(int));
    size_t fmtlen = sizeof(fmt);
    if (sysctl(fqoid, nextlen + 2, fmt, &fmtlen, NULL, 0) >= 0) {
        kind = *(unsigned int *)fmt;
    }

    (*total)++;

    // Try to read value
    char val[4096] = {0};
    size_t vallen = sizeof(val);
    int readOK = (sysctl(next, (u_int)nextlen, val, &vallen, NULL, 0) >= 0);

    if (readOK) {
        (*readable)++;
        int type = kind & CTLTYPE;
        const char *typeStr = "unknown";
        switch(type) {
            case CTLTYPE_INT: typeStr = "int"; break;
            case CTLTYPE_STRING: typeStr = "string"; break;
            case CTLTYPE_QUAD: typeStr = "quad"; break;
            case CTLTYPE_OPAQUE: typeStr = "opaque"; break;
            case CTLTYPE_NODE: typeStr = "node"; break;
        }

        char valStr[128] = "";
        switch(type) {
            case CTLTYPE_INT:
                if (vallen >= 4) snprintf(valStr, sizeof(valStr), "%d", *(int*)val);
                break;
            case CTLTYPE_STRING:
                snprintf(valStr, sizeof(valStr), "\"%.80s\"", val);
                break;
            case CTLTYPE_QUAD:
                if (vallen >= 8) snprintf(valStr, sizeof(valStr), "%lld", *(long long*)val);
                break;
            case CTLTYPE_OPAQUE:
                snprintf(valStr, sizeof(valStr), "<%zu bytes>", vallen);
                break;
        }

        if (outf) {
            fprintf(outf, "%-55s %-7s %s\n", name, typeStr, valStr);
        }
    } else {
        (*denied)++;
    }

    // Recurse
    if (*total < 50000) { // safety limit
        walk_oid_tree(next, (int)nextlen, depth + 1, total, readable, denied, outf);
    }
}

void enumerate_security_sysctls(void) {
    printf("=== Security-Relevant Sysctls ===\n\n");

    // Categorized security-relevant sysctl prefixes
    const char *securityKeys[] = {
        // Code signing & AMFI
        "security.codesigning",
        "security.mac.amfi",
        "security.mac.sandbox",

        // Kernel security
        "kern.secure_kernel",
        "kern.securelevel",
        "kern.usrstack",
        "kern.usrstack64",
        "kern.slide",
        "kern.kaslr",
        "kern.stack_size",
        "kern.stack_depth_max",
        "kern.aslr",
        "kern.singleuser",
        "kern.speculative_prefetch_max",

        // Process info
        "kern.maxproc",
        "kern.maxprocperuid",
        "kern.proc_all",
        "kern.nprocs",
        "kern.maxfilesperproc",

        // Memory
        "kern.memorystatus_level",
        "kern.memorystatus_apps_idle_delay_time",
        "kern.memorypressure_manual_trigger",
        "vm.swapusage",
        "vm.page_free_count",
        "vm.page_speculative_count",
        "vm.kern_lpage_count",

        // Network
        "net.inet.tcp.mssdflt",
        "net.inet.tcp.keepinit",
        "net.inet.ip.forwarding",
        "net.inet.ip.redirect",

        // Hardware
        "hw.memsize",
        "hw.physicalcpu",
        "hw.logicalcpu",
        "hw.cachelinesize",
        "hw.l1dcachesize",
        "hw.l2cachesize",
        "hw.pagesize",
        "hw.target",
        "hw.model",
        "hw.machine",
        "hw.product",

        // macOS-specific
        "kern.boottime",
        "kern.waketime",
        "kern.hostname",
        "kern.ostype",
        "kern.osrelease",
        "kern.osversion",
        "kern.osproductversion",
        "kern.uuid",
        "kern.bootsessionuuid",
        "kern.hv_support",
        "kern.hv_vmm_present",

        // Exclave / new
        "kern.exclaves_boot_stage",
        "kern.exclaves_status",
        "kern.task_conclave",

        // Debug / research mode
        "security.research_mode",
        "security.extended_research_mode",
        "security.restricted_execution_mode",
        "security.mac.device_enforce",
        "security.mac.platform_exec_logging",

        // Crypto
        "kern.entropy.health.startup_done",
        "kern.entropy.filter.total_sample_count",

        NULL
    };

    for (int i = 0; securityKeys[i] != NULL; i++) {
        char val[4096] = {0};
        size_t vallen = sizeof(val);
        int ret = sysctlbyname(securityKeys[i], val, &vallen, NULL, 0);

        if (ret == 0) {
            // Try to display value intelligently
            if (vallen == 4) {
                printf("[READABLE] %-55s = %d\n", securityKeys[i], *(int*)val);
            } else if (vallen == 8) {
                printf("[READABLE] %-55s = %lld\n", securityKeys[i], *(long long*)val);
            } else if (vallen > 0 && val[vallen-1] == '\0' && strlen(val) == vallen - 1) {
                printf("[READABLE] %-55s = \"%s\"\n", securityKeys[i], val);
            } else {
                printf("[READABLE] %-55s = <%zu bytes>\n", securityKeys[i], vallen);
            }
        } else {
            printf("[DENIED]   %-55s  errno=%d (%s)\n", securityKeys[i], errno, strerror(errno));
        }
    }
}

void search_hidden_sysctls(void) {
    printf("=== Searching for Hidden/Undocumented Sysctls ===\n\n");

    // Brute-force OID space for hidden sysctls not in the tree
    // Top-level OIDs: 0=sysctl, 1=kern, 2=vm, 3=vfs, 4=net, 5=debug, 6=hw, 7=machdep, 8=user
    // Plus Apple additions: 9=?, 10=?, ...

    int hidden = 0;

    // Check OID roots 0-20
    for (int root = 0; root <= 20; root++) {
        // Get name for this root
        char name[256] = {0};
        int nqoid[4] = {0, 1, root, 0};
        size_t namelen = sizeof(name);
        if (sysctl(nqoid, 3, name, &namelen, NULL, 0) >= 0) {
            printf("OID root %2d: %s\n", root, name);
        }
    }

    printf("\n--- Checking specific undocumented OIDs ---\n");

    // Try Apple-specific prefixes
    const char *undocumented[] = {
        "kern.dtrace",
        "kern.kdbg",
        "kern.monotonic",
        "kern.timer",
        "kern.willshutdown",
        "kern.progressmeterenable",
        "kern.ipc_portbt",
        "kern.sched",
        "kern.sched_pri_decay_band_limit",
        "kern.pmgt",
        "kern.pmtimeout",
        "kern.skywalk",
        "kern.bridge",
        "kern.codesigning",
        "kern.development",
        "kern.ptrauth",
        "kern.hv",
        "kern.sptm_panic_reason",
        "kern.txm_panic_reason",
        "kern.interrupt_count",
        "kern.wq_max_threads",
        "kern.ipc_voucher_trace",
        "kern.exc_resource_threads_enabled",
        "debug.toggle_address_reuse",
        "debug.iotrace",
        "debug.iokit",
        "debug.sched",
        "debug.bpf",
        "debug.darkwake",
        "debug.lowpri_throttle_enabled",
        "debug.intel",
        "machdep.cpu",
        "machdep.tsc",
        "machdep.misc",
        "machdep.vectors",
        "machdep.pmap",
        "machdep.memmap",
        "vfs.generic.nfs",
        "hw.optional",
        "hw.perflevel0",
        "hw.perflevel1",
        "hw.nperflevels",
        NULL
    };

    for (int i = 0; undocumented[i] != NULL; i++) {
        char val[4096] = {0};
        size_t vallen = sizeof(val);
        int ret = sysctlbyname(undocumented[i], val, &vallen, NULL, 0);
        if (ret == 0) {
            hidden++;
            if (vallen == 4) {
                printf("[FOUND] %-50s = %d\n", undocumented[i], *(int*)val);
            } else if (vallen == 8) {
                printf("[FOUND] %-50s = %lld\n", undocumented[i], *(long long*)val);
            } else if (vallen > 0 && vallen < 256 && val[vallen-1] == '\0') {
                printf("[FOUND] %-50s = \"%s\"\n", undocumented[i], val);
            } else {
                printf("[FOUND] %-50s = <%zu bytes>\n", undocumented[i], vallen);
            }
        }
    }

    // Check hw.optional.* feature flags (ARM capabilities)
    printf("\n--- ARM Feature Flags (hw.optional.*) ---\n");
    const char *armFeatures[] = {
        "hw.optional.arm.FEAT_FlagM",
        "hw.optional.arm.FEAT_FlagM2",
        "hw.optional.arm.FEAT_FHM",
        "hw.optional.arm.FEAT_DotProd",
        "hw.optional.arm.FEAT_SHA3",
        "hw.optional.arm.FEAT_RDM",
        "hw.optional.arm.FEAT_LSE",
        "hw.optional.arm.FEAT_LSE2",
        "hw.optional.arm.FEAT_SHA256",
        "hw.optional.arm.FEAT_SHA512",
        "hw.optional.arm.FEAT_SHA1",
        "hw.optional.arm.FEAT_AES",
        "hw.optional.arm.FEAT_PMULL",
        "hw.optional.arm.FEAT_SPECRES",
        "hw.optional.arm.FEAT_SB",
        "hw.optional.arm.FEAT_FRINTTS",
        "hw.optional.arm.FEAT_LRCPC",
        "hw.optional.arm.FEAT_LRCPC2",
        "hw.optional.arm.FEAT_FCMA",
        "hw.optional.arm.FEAT_JSCVT",
        "hw.optional.arm.FEAT_PAuth",
        "hw.optional.arm.FEAT_PAuth2",
        "hw.optional.arm.FEAT_FPAC",
        "hw.optional.arm.FEAT_DPB",
        "hw.optional.arm.FEAT_DPB2",
        "hw.optional.arm.FEAT_BF16",
        "hw.optional.arm.FEAT_I8MM",
        "hw.optional.arm.FEAT_ECV",
        "hw.optional.arm.FEAT_BTI",
        "hw.optional.arm.FEAT_DIT",
        "hw.optional.arm.FEAT_CSV2",
        "hw.optional.arm.FEAT_CSV3",
        "hw.optional.arm.FEAT_SSBS",
        "hw.optional.arm.FEAT_MTE",
        "hw.optional.arm.FEAT_MTE2",
        "hw.optional.arm.FEAT_ECBHB",
        "hw.optional.arm.FEAT_AFP",
        "hw.optional.arm.FEAT_RPRES",
        "hw.optional.arm.FEAT_SME",
        "hw.optional.arm.FEAT_SME2",
        "hw.optional.arm.FEAT_WFxT",
        "hw.optional.arm.FEAT_GPI",
        "hw.optional.arm.FEAT_RNG",
        "hw.optional.arm.FEAT_CLRBHB",
        "hw.optional.arm.FEAT_CONSTPACFIELD",
        NULL
    };

    int feat_present = 0, feat_absent = 0;
    for (int i = 0; armFeatures[i] != NULL; i++) {
        int val = 0;
        size_t vallen = sizeof(val);
        if (sysctlbyname(armFeatures[i], &val, &vallen, NULL, 0) == 0) {
            printf("  %-50s = %d %s\n", armFeatures[i], val,
                   val ? "(PRESENT)" : "(ABSENT)");
            if (val) feat_present++; else feat_absent++;
        }
    }
    printf("  Features: %d present, %d absent\n", feat_present, feat_absent);

    // Performance level info
    printf("\n--- Performance Levels ---\n");
    int nperflevels = 0;
    size_t sz = sizeof(nperflevels);
    if (sysctlbyname("hw.nperflevels", &nperflevels, &sz, NULL, 0) == 0) {
        printf("  hw.nperflevels = %d\n", nperflevels);
        for (int p = 0; p < nperflevels; p++) {
            char key[128];
            int val = 0;
            sz = sizeof(val);
            snprintf(key, sizeof(key), "hw.perflevel%d.physicalcpu", p);
            if (sysctlbyname(key, &val, &sz, NULL, 0) == 0)
                printf("  %-50s = %d\n", key, val);
            snprintf(key, sizeof(key), "hw.perflevel%d.logicalcpu", p);
            if (sysctlbyname(key, &val, &sz, NULL, 0) == 0)
                printf("  %-50s = %d\n", key, val);
            long long freq = 0;
            sz = sizeof(freq);
            snprintf(key, sizeof(key), "hw.perflevel%d.cpuspeeds", p);
            if (sysctlbyname(key, &freq, &sz, NULL, 0) == 0)
                printf("  %-50s = %lld\n", key, freq);
        }
    }

    printf("\n%d hidden/undocumented sysctls found\n", hidden);
}

void full_tree_walk(void) {
    printf("=== Full Sysctl Tree Walk ===\n\n");

    FILE *outf = fopen("/tmp/sysctl_full_dump.txt", "w");
    if (!outf) { perror("fopen"); return; }

    int total = 0, readable = 0, denied = 0;
    int root[1] = {0};

    // Walk from root
    walk_oid_tree(root, 0, 0, &total, &readable, &denied, outf);

    fclose(outf);
    printf("Tree walk complete: %d total, %d readable, %d denied\n", total, readable, denied);
    printf("Full dump: /tmp/sysctl_full_dump.txt\n");
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        if (argc > 1 && strcmp(argv[1], "--walk") == 0) {
            full_tree_walk();
        } else if (argc > 1 && strcmp(argv[1], "--security") == 0) {
            enumerate_security_sysctls();
        } else if (argc > 1 && strcmp(argv[1], "--hidden") == 0) {
            search_hidden_sysctls();
        } else {
            printf("Sysctl Deep Probe\n");
            printf("Usage:\n");
            printf("  %s --security  Check security-relevant sysctls\n", argv[0]);
            printf("  %s --hidden    Search for hidden/undocumented sysctls\n", argv[0]);
            printf("  %s --walk      Walk entire OID tree (writes to /tmp/sysctl_full_dump.txt)\n", argv[0]);

            printf("\n--- Running security mode ---\n\n");
            enumerate_security_sysctls();
        }
    }
    return 0;
}
