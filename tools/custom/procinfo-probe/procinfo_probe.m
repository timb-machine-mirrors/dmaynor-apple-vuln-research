// procinfo_probe.m — Test process info accessible cross-UID from unprivileged
// What can UID 501 learn about root daemons and other users' processes?
// Part of Apple Silicon Vulnerability Research — Phase 35.4

#import <Foundation/Foundation.h>
#include <sys/sysctl.h>
#include <sys/proc_info.h>
#include <libproc.h>
#include <pwd.h>
#include <mach/mach.h>

static void enumerate_all_processes(void) {
    printf("\n=== All Visible Processes ===\n");

    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0};
    size_t size = 0;

    if (sysctl(mib, 4, NULL, &size, NULL, 0) < 0) {
        printf("[!] sysctl KERN_PROC_ALL size failed: %s\n", strerror(errno));
        return;
    }

    struct kinfo_proc *procs = malloc(size);
    if (sysctl(mib, 4, procs, &size, NULL, 0) < 0) {
        printf("[!] sysctl KERN_PROC_ALL failed: %s\n", strerror(errno));
        free(procs);
        return;
    }

    int nprocs = (int)(size / sizeof(struct kinfo_proc));
    printf("[+] %d processes visible\n", nprocs);

    // Count by UID
    NSMutableDictionary *uidCounts = [NSMutableDictionary dictionary];
    int rootCount = 0, userCount = 0, otherCount = 0;

    for (int i = 0; i < nprocs; i++) {
        uid_t uid = procs[i].kp_eproc.e_ucred.cr_uid;
        NSNumber *key = @(uid);
        uidCounts[key] = @([uidCounts[key] intValue] + 1);
        if (uid == 0) rootCount++;
        else if (uid == 501) userCount++;
        else otherCount++;
    }

    printf("  root(0): %d  user(501): %d  other: %d\n", rootCount, userCount, otherCount);
    printf("  Unique UIDs: %lu\n", (unsigned long)uidCounts.count);
    for (NSNumber *uid in [uidCounts keysSortedByValueUsingComparator:^NSComparisonResult(id a, id b) {
        return [b compare:a];
    }]) {
        struct passwd *pw = getpwuid([uid intValue]);
        printf("    uid=%d (%s): %d procs\n", [uid intValue],
               pw ? pw->pw_name : "?", [uidCounts[uid] intValue]);
    }

    // Show details for root processes
    printf("\n  Root daemon details:\n");
    for (int i = 0; i < nprocs; i++) {
        if (procs[i].kp_eproc.e_ucred.cr_uid != 0) continue;

        pid_t pid = procs[i].kp_proc.p_pid;
        char name[PROC_PIDPATHINFO_MAXSIZE];
        int ret = proc_pidpath(pid, name, sizeof(name));

        printf("    pid=%d  comm=%s", pid, procs[i].kp_proc.p_comm);
        if (ret > 0) printf("  path=%s", name);
        printf("  ppid=%d  pgid=%d  flags=0x%x",
               procs[i].kp_eproc.e_ppid,
               procs[i].kp_eproc.e_pgid,
               procs[i].kp_proc.p_flag);
        printf("\n");
    }

    free(procs);
}

static void probe_process_args(pid_t pid, const char *name) {
    printf("\n=== Process Args: pid=%d (%s) ===\n", pid, name);

    // KERN_PROCARGS2
    int mib[3] = {CTL_KERN, KERN_PROCARGS2, pid};
    size_t size = 0;

    if (sysctl(mib, 3, NULL, &size, NULL, 0) < 0) {
        printf("  [!] KERN_PROCARGS2 size failed: %s (errno=%d)\n", strerror(errno), errno);
        return;
    }

    char *buf = malloc(size);
    if (sysctl(mib, 3, buf, &size, NULL, 0) < 0) {
        printf("  [!] KERN_PROCARGS2 failed: %s (errno=%d)\n", strerror(errno), errno);
        free(buf);
        return;
    }

    // Parse: first 4 bytes = argc, then exec path, then null-padded args, then env
    int argc = *(int *)buf;
    printf("  [+] argc=%d  bufsize=%zu\n", argc, size);

    char *p = buf + sizeof(int);
    // Exec path
    printf("  exec: %s\n", p);
    p += strlen(p) + 1;

    // Skip padding nulls
    while (p < buf + size && *p == '\0') p++;

    // Args
    printf("  args:");
    int argn = 0;
    while (p < buf + size && argn < argc) {
        if (*p == '\0') { argn++; p++; continue; }
        printf(" [%d]=%s", argn, p);
        p += strlen(p) + 1;
        argn++;
    }
    printf("\n");

    // Environment variables
    printf("  env:\n");
    int envCount = 0;
    while (p < buf + size) {
        if (*p == '\0') { p++; continue; }
        // Redact values for security, just show key names
        char *eq = strchr(p, '=');
        if (eq) {
            printf("    %.*s=<redacted %zu bytes>\n", (int)(eq - p), p, strlen(eq + 1));
        }
        p += strlen(p) + 1;
        envCount++;
        if (envCount >= 50) { printf("    ... (truncated)\n"); break; }
    }
    printf("  Total env vars: %d\n", envCount);

    free(buf);
}

static void probe_process_fds(pid_t pid, const char *name) {
    printf("\n=== File Descriptors: pid=%d (%s) ===\n", pid, name);

    int bufsize = proc_pidinfo(pid, PROC_PIDLISTFDS, 0, NULL, 0);
    if (bufsize <= 0) {
        printf("  [!] PROC_PIDLISTFDS failed: %s (ret=%d)\n", strerror(errno), bufsize);
        return;
    }

    struct proc_fdinfo *fds = malloc(bufsize);
    int ret = proc_pidinfo(pid, PROC_PIDLISTFDS, 0, fds, bufsize);
    if (ret <= 0) {
        printf("  [!] PROC_PIDLISTFDS data failed\n");
        free(fds);
        return;
    }

    int nfds = ret / sizeof(struct proc_fdinfo);
    printf("  [+] %d file descriptors\n", nfds);

    int vnodeCount = 0, socketCount = 0, pipeCount = 0, kqueueCount = 0, otherCount = 0;
    for (int i = 0; i < nfds; i++) {
        switch (fds[i].proc_fdtype) {
            case PROX_FDTYPE_VNODE: vnodeCount++; break;
            case PROX_FDTYPE_SOCKET: socketCount++; break;
            case PROX_FDTYPE_PIPE: pipeCount++; break;
            case PROX_FDTYPE_KQUEUE: kqueueCount++; break;
            default: otherCount++; break;
        }
    }
    printf("  vnodes=%d sockets=%d pipes=%d kqueues=%d other=%d\n",
           vnodeCount, socketCount, pipeCount, kqueueCount, otherCount);

    // Try to get vnode paths
    for (int i = 0; i < nfds && i < 30; i++) {
        if (fds[i].proc_fdtype == PROX_FDTYPE_VNODE) {
            struct vnode_fdinfowithpath vnodeInfo;
            int ret2 = proc_pidfdinfo(pid, fds[i].proc_fd, PROC_PIDFDVNODEPATHINFO,
                                       &vnodeInfo, sizeof(vnodeInfo));
            if (ret2 > 0) {
                printf("    fd=%d vnode path=%s\n", fds[i].proc_fd, vnodeInfo.pvip.vip_path);
            }
        } else if (fds[i].proc_fdtype == PROX_FDTYPE_SOCKET) {
            struct socket_fdinfo socketInfo;
            int ret2 = proc_pidfdinfo(pid, fds[i].proc_fd, PROC_PIDFDSOCKETINFO,
                                       &socketInfo, sizeof(socketInfo));
            if (ret2 > 0) {
                printf("    fd=%d socket family=%d type=%d proto=%d\n",
                       fds[i].proc_fd,
                       socketInfo.psi.soi_family,
                       socketInfo.psi.soi_type,
                       socketInfo.psi.soi_protocol);
            }
        }
    }

    free(fds);
}

static void probe_task_info(pid_t pid, const char *name) {
    printf("\n=== Task Info: pid=%d (%s) ===\n", pid, name);

    struct proc_taskinfo tinfo;
    int ret = proc_pidinfo(pid, PROC_PIDTASKINFO, 0, &tinfo, sizeof(tinfo));
    if (ret <= 0) {
        printf("  [!] PROC_PIDTASKINFO failed: %s\n", strerror(errno));
        return;
    }

    printf("  [+] virtual_size=%llu MB  resident_size=%llu MB\n",
           tinfo.pti_virtual_size / (1024*1024),
           tinfo.pti_resident_size / (1024*1024));
    printf("      total_user=%.2fs  total_system=%.2fs\n",
           (double)tinfo.pti_total_user / 1e9,
           (double)tinfo.pti_total_system / 1e9);
    printf("      threads_user=%d  threads_system=%d\n",
           tinfo.pti_threads_user, tinfo.pti_threads_system);
    printf("      faults=%d  pageins=%d  cow_faults=%d\n",
           tinfo.pti_faults, tinfo.pti_pageins, tinfo.pti_cow_faults);
    printf("      messages_sent=%d  messages_received=%d\n",
           tinfo.pti_messages_sent, tinfo.pti_messages_received);
    printf("      syscalls_mach=%d  syscalls_unix=%d\n",
           tinfo.pti_syscalls_mach, tinfo.pti_syscalls_unix);
    printf("      csw=%d  threadnum=%d  numrunning=%d  priority=%d\n",
           tinfo.pti_csw, tinfo.pti_threadnum, tinfo.pti_numrunning, tinfo.pti_priority);
}

static void probe_region_info(pid_t pid, const char *name) {
    printf("\n=== Region Info: pid=%d (%s) ===\n", pid, name);

    struct proc_regionwithpathinfo rwpi;
    uint64_t addr = 0;
    int count = 0;

    while (count < 20) {
        int ret = proc_pidinfo(pid, PROC_PIDREGIONPATHINFO, addr, &rwpi, sizeof(rwpi));
        if (ret <= 0) break;

        if (rwpi.prp_vip.vip_path[0] != '\0') {
            printf("  0x%llx-0x%llx %s\n",
                   rwpi.prp_prinfo.pri_address,
                   rwpi.prp_prinfo.pri_address + rwpi.prp_prinfo.pri_size,
                   rwpi.prp_vip.vip_path);
        }

        addr = rwpi.prp_prinfo.pri_address + rwpi.prp_prinfo.pri_size;
        count++;
    }

    if (count == 0) printf("  [!] No regions accessible\n");
    else printf("  ... (showing first %d regions)\n", count);
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("Process Info Probe — Phase 35.4\n");
        printf("UID: %d  PID: %d\n", getuid(), getpid());

        // 1. Enumerate all visible processes
        enumerate_all_processes();

        // 2. Try to read args/env of key root daemons
        // Find some interesting PIDs
        int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0};
        size_t size = 0;
        sysctl(mib, 4, NULL, &size, NULL, 0);
        struct kinfo_proc *procs = malloc(size);
        sysctl(mib, 4, procs, &size, NULL, 0);
        int nprocs = (int)(size / sizeof(struct kinfo_proc));

        // Probe specific interesting daemons
        const char *targets[] = {"launchd", "kernel_task", "securityd", "trustd",
                                  "sshd", "loginwindow", "WindowServer",
                                  "intelligenceflowd", "aned", "tccd", NULL};

        for (int t = 0; targets[t]; t++) {
            for (int i = 0; i < nprocs; i++) {
                if (strcmp(procs[i].kp_proc.p_comm, targets[t]) == 0) {
                    pid_t pid = procs[i].kp_proc.p_pid;
                    uid_t uid = procs[i].kp_eproc.e_ucred.cr_uid;
                    printf("\n--- Target: %s (pid=%d, uid=%d) ---\n", targets[t], pid, uid);

                    probe_process_args(pid, targets[t]);
                    probe_process_fds(pid, targets[t]);
                    probe_task_info(pid, targets[t]);
                    probe_region_info(pid, targets[t]);
                    break;
                }
            }
        }

        free(procs);

        printf("\n=== DONE ===\n");
    }
    return 0;
}
