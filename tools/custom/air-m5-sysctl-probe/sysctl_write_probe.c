/*
 * sysctl_write_probe.c — Test which security-relevant sysctls are writable from unprivileged
 * Air M5 research tool
 *
 * Tests: read current value, attempt write, verify if value changed
 * Categories: security, kernel, network, debug, hardware
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <errno.h>
#include <unistd.h>

typedef struct {
    const char *name;
    const char *category;
    const char *description;
    int type; // 0=int, 1=string, 2=quad/long
} sysctl_target_t;

static sysctl_target_t targets[] = {
    // Security-critical kernel settings
    {"kern.securelevel", "security", "BSD security level", 0},
    {"kern.maxproc", "security", "Max processes system-wide", 0},
    {"kern.maxprocperuid", "security", "Max processes per UID", 0},
    {"kern.maxfilesperproc", "security", "Max open files per process", 0},
    {"kern.maxfiles", "security", "Max open files system-wide", 0},
    {"kern.coredump", "security", "Enable/disable core dumps", 0},
    {"kern.sugid_coredump", "security", "Core dump for setuid programs", 0},
    {"kern.nx", "security", "NX (no-execute) enforcement", 0},
    {"kern.stack_size", "security", "Default stack size", 0},
    {"kern.stack_depth_max", "security", "Max stack depth", 0},
    {"kern.ipc_portbt", "security", "IPC port backtrace", 0},

    // Exclave/hardware security
    {"kern.exclaves_relaxed_requirements", "exclave", "Exclave security requirements", 0},
    {"kern.hv_support", "security", "Hypervisor support", 0},
    {"kern.hv_vmx_supported", "security", "VMX support", 0},

    // Process/memory security
    {"kern.aslr", "security", "ASLR enabled", 0},
    {"kern.memorystatus_purge_on_warning", "memory", "Purge on memory warning", 0},
    {"kern.memorystatus_purge_on_urgent", "memory", "Purge on memory urgent", 0},
    {"kern.memorystatus_purge_on_critical", "memory", "Purge on memory critical", 0},

    // Network security
    {"net.inet.ip.forwarding", "network", "IP forwarding", 0},
    {"net.inet.ip.redirect", "network", "Send ICMP redirects", 0},
    {"net.inet.ip.ttl", "network", "Default TTL", 0},
    {"net.inet.ip.sourceroute", "network", "Source routing", 0},
    {"net.inet.ip.accept_sourceroute", "network", "Accept source routes", 0},
    {"net.inet.tcp.always_keepalive", "network", "TCP keepalive", 0},
    {"net.inet.tcp.mssdflt", "network", "TCP MSS default", 0},
    {"net.inet.tcp.keepidle", "network", "TCP keepidle", 0},
    {"net.inet.tcp.keepintvl", "network", "TCP keepinterval", 0},
    {"net.inet.tcp.keepcnt", "network", "TCP keep count", 0},
    {"net.inet.tcp.delayed_ack", "network", "TCP delayed ACK", 0},
    {"net.inet.tcp.log_in_vain", "network", "Log rejected TCP", 0},
    {"net.inet.udp.log_in_vain", "network", "Log rejected UDP", 0},
    {"net.inet.tcp.blackhole", "network", "TCP blackhole", 0},
    {"net.inet.udp.blackhole", "network", "UDP blackhole", 0},
    {"net.inet.icmp.bmcastecho", "network", "ICMP broadcast echo", 0},
    {"net.inet.icmp.maskrepl", "network", "ICMP mask reply", 0},
    {"net.inet.ip.maxfragpackets", "network", "Max frag packets", 0},
    {"net.inet6.ip6.forwarding", "network", "IPv6 forwarding", 0},
    {"net.inet6.ip6.accept_rtadv", "network", "IPv6 RA accept", 0},
    {"net.inet6.ip6.redirect", "network", "IPv6 redirects", 0},
    {"net.inet6.ip6.hlim", "network", "IPv6 hop limit", 0},

    // Skywalk/network stack
    {"net.link.generic.system.dlil_verbose", "network", "DLIL verbose logging", 0},
    {"net.link.generic.system.flow_advisory", "network", "Flow advisory", 0},

    // Debug/development
    {"kern.dtrace.err_verbose", "debug", "DTrace verbose errors", 0},
    {"kern.dtrace.global_maxsize", "debug", "DTrace max buffer", 0},
    {"kern.speculative_prefetch_max", "debug", "Speculative prefetch max", 0},
    {"kern.msgbuf", "debug", "Message buffer size", 0},
    {"kern.osproductversion", "debug", "OS product version", 1},
    {"kern.bootargs", "debug", "Boot arguments", 1},

    // Hardware/performance
    {"hw.l1icachesize", "hardware", "L1 I-cache size", 0},
    {"hw.l1dcachesize", "hardware", "L1 D-cache size", 0},
    {"hw.l2cachesize", "hardware", "L2 cache size", 0},
    {"hw.memsize", "hardware", "Physical memory", 2},
    {"hw.ncpu", "hardware", "Number of CPUs", 0},
    {"hw.physicalcpu", "hardware", "Physical CPUs", 0},

    // macOS-specific security
    {"security.mac.sandbox.sentinel", "mac", "Sandbox sentinel", 0},
    {"security.mac.max_slots", "mac", "MAC max slots", 0},
    {"security.mac.labelvnodes", "mac", "Label vnodes", 0},
    {"security.mac.device_enforce", "mac", "Device enforcement", 0},
    {"security.mac.pipe_enforce", "mac", "Pipe enforcement", 0},
    {"security.mac.posixsem_enforce", "mac", "POSIX sem enforcement", 0},
    {"security.mac.posixshm_enforce", "mac", "POSIX shm enforcement", 0},
    {"security.mac.proc_enforce", "mac", "Process enforcement", 0},
    {"security.mac.socket_enforce", "mac", "Socket enforcement", 0},
    {"security.mac.system_enforce", "mac", "System enforcement", 0},
    {"security.mac.sysvmsg_enforce", "mac", "SysV msg enforcement", 0},
    {"security.mac.sysvsem_enforce", "mac", "SysV sem enforcement", 0},
    {"security.mac.sysvshm_enforce", "mac", "SysV shm enforcement", 0},
    {"security.mac.vnode_enforce", "mac", "Vnode enforcement", 0},
    {"security.mac.vm_enforce", "mac", "VM enforcement", 0},

    // AMFI
    {"security.mac.amfi.trust_cache_status", "amfi", "AMFI trust cache", 0},
    {"security.mac.amfi.verbose_logging", "amfi", "AMFI verbose log", 0},

    {NULL, NULL, NULL, 0}
};

typedef struct {
    const char *name;
    int readable;
    int writable;
    int current_value_int;
    long long current_value_quad;
    char current_value_str[256];
    int type;
    int read_errno;
    int write_errno;
} result_t;

int main(int argc, char *argv[]) {
    printf("=== Sysctl Write Surface Probe ===\n");
    printf("UID: %d, EUID: %d, PID: %d\n\n", getuid(), geteuid(), getpid());

    result_t results[256];
    int n_results = 0;
    int n_readable = 0, n_writable = 0, n_blocked_read = 0;

    for (int i = 0; targets[i].name != NULL; i++) {
        result_t *r = &results[n_results];
        memset(r, 0, sizeof(result_t));
        r->name = targets[i].name;
        r->type = targets[i].type;

        // Try to read current value
        if (targets[i].type == 0) { // int
            int val = 0;
            size_t len = sizeof(val);
            if (sysctlbyname(targets[i].name, &val, &len, NULL, 0) == 0) {
                r->readable = 1;
                r->current_value_int = val;
                n_readable++;
            } else {
                r->read_errno = errno;
                n_blocked_read++;
            }
        } else if (targets[i].type == 1) { // string
            char buf[256] = {0};
            size_t len = sizeof(buf);
            if (sysctlbyname(targets[i].name, buf, &len, NULL, 0) == 0) {
                r->readable = 1;
                strncpy(r->current_value_str, buf, sizeof(r->current_value_str) - 1);
                n_readable++;
            } else {
                r->read_errno = errno;
                n_blocked_read++;
            }
        } else if (targets[i].type == 2) { // quad/long long
            long long val = 0;
            size_t len = sizeof(val);
            if (sysctlbyname(targets[i].name, &val, &len, NULL, 0) == 0) {
                r->readable = 1;
                r->current_value_quad = val;
                n_readable++;
            } else {
                r->read_errno = errno;
                n_blocked_read++;
            }
        }

        // Try to write current value back (safe — same value)
        if (r->readable) {
            if (targets[i].type == 0) {
                int val = r->current_value_int;
                if (sysctlbyname(targets[i].name, NULL, NULL, &val, sizeof(val)) == 0) {
                    r->writable = 1;
                    n_writable++;
                } else {
                    r->write_errno = errno;
                }
            } else if (targets[i].type == 1) {
                // Don't try to write strings — too risky
                r->write_errno = -1; // skipped
            } else if (targets[i].type == 2) {
                long long val = r->current_value_quad;
                if (sysctlbyname(targets[i].name, NULL, NULL, &val, sizeof(val)) == 0) {
                    r->writable = 1;
                    n_writable++;
                } else {
                    r->write_errno = errno;
                }
            }
        }

        n_results++;
    }

    // Print results by category
    printf("=== WRITABLE SYSCTLS (SECURITY CRITICAL) ===\n");
    for (int i = 0; i < n_results; i++) {
        if (results[i].writable) {
            printf("  [WRITABLE] %-45s = ", results[i].name);
            if (results[i].type == 0) printf("%d", results[i].current_value_int);
            else if (results[i].type == 2) printf("%lld", results[i].current_value_quad);
            else printf("%s", results[i].current_value_str);
            printf("\n");
        }
    }
    printf("\n");

    printf("=== READABLE BUT NOT WRITABLE ===\n");
    for (int i = 0; i < n_results; i++) {
        if (results[i].readable && !results[i].writable) {
            printf("  [READ-ONLY] %-44s = ", results[i].name);
            if (results[i].type == 0) printf("%d", results[i].current_value_int);
            else if (results[i].type == 2) printf("%lld", results[i].current_value_quad);
            else printf("%s", results[i].current_value_str);
            if (results[i].write_errno > 0)
                printf("  (write err: %d/%s)", results[i].write_errno, strerror(results[i].write_errno));
            printf("\n");
        }
    }
    printf("\n");

    printf("=== NOT READABLE ===\n");
    for (int i = 0; i < n_results; i++) {
        if (!results[i].readable) {
            printf("  [DENIED] %-47s (err: %d/%s)\n", results[i].name,
                   results[i].read_errno, strerror(results[i].read_errno));
        }
    }

    printf("\n=== SUMMARY ===\n");
    printf("Total tested:     %d\n", n_results);
    printf("Readable:         %d\n", n_readable);
    printf("Writable:         %d\n", n_writable);
    printf("Read-blocked:     %d\n", n_blocked_read);

    // Now scan for ALL writable sysctls using sysctl -a output parsing approach
    printf("\n=== BROAD SYSCTL WRITE SCAN ===\n");
    printf("Testing additional sysctls from known interesting prefixes...\n");

    // Additional dynamic probes for known high-value patterns
    const char *extra_probes[] = {
        "kern.singleuser",
        "kern.willshutdown",
        "kern.progressmeterenable",
        "kern.progressmeter",
        "kern.nbuf",
        "kern.maxvnodes",
        "kern.rage_vnode",
        "kern.tty.ptmx_max",
        "kern.posix.sem.max",
        "kern.ipc.maxsockbuf",
        "kern.ipc.somaxconn",
        "kern.ipc.nmbclusters",
        "kern.timer.longterm.qlen",
        "kern.timer.longterm.threshold",
        "kern.tfp.policy",
        "kern.flush_cache_on_write",
        "kern.monotonicclock_usecs",
        "kern.entropy.health.adaptive_proportion_test.reset_count",
        "machdep.cpu.address_bits.physical",
        "machdep.cpu.address_bits.virtual",
        "vfs.generic.nfs.client.access_cache_timeout",
        "vfs.generic.nfs.client.allow_async",
        "vfs.generic.nfs.client.statfs_rate_limit",
        "vfs.generic.apfs.allocated",
        NULL
    };

    int extra_writable = 0;
    for (int i = 0; extra_probes[i] != NULL; i++) {
        int val = 0;
        size_t len = sizeof(val);
        if (sysctlbyname(extra_probes[i], &val, &len, NULL, 0) == 0) {
            int write_val = val;
            if (sysctlbyname(extra_probes[i], NULL, NULL, &write_val, sizeof(write_val)) == 0) {
                printf("  [WRITABLE] %-45s = %d\n", extra_probes[i], val);
                extra_writable++;
            }
        }
    }

    if (extra_writable == 0) {
        printf("  No additional writable sysctls found in extra probes.\n");
    }

    printf("\nTotal extra writable: %d\n", extra_writable);

    return 0;
}
