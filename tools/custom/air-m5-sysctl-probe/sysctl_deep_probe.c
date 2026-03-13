/*
 * sysctl_deep_probe.c — Deep investigation of writable sysctls
 * Tests: modification, range, persistence, security implications
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <errno.h>
#include <unistd.h>
#include <time.h>

static void test_int_range(const char *name, int original) {
    printf("\n--- %s (current: %d) ---\n", name, original);

    // Test range of values
    int test_vals[] = {0, 1, -1, 2, 42, 100, 255, 1000, 0x7FFFFFFF, -2147483648};
    int n_tests = sizeof(test_vals) / sizeof(test_vals[0]);

    for (int i = 0; i < n_tests; i++) {
        int val = test_vals[i];
        errno = 0;
        int ret = sysctlbyname(name, NULL, NULL, &val, sizeof(val));
        if (ret == 0) {
            // Verify it actually changed
            int readback = 0;
            size_t len = sizeof(readback);
            sysctlbyname(name, &readback, &len, NULL, 0);
            printf("  write %11d → %s (readback: %d, %s)\n",
                   val, "OK", readback,
                   readback == val ? "CONFIRMED" : "CLAMPED/IGNORED");
        } else {
            printf("  write %11d → DENIED (errno: %d/%s)\n",
                   val, errno, strerror(errno));
        }
    }

    // Restore original
    sysctlbyname(name, NULL, NULL, &original, sizeof(original));
    int restored = 0;
    size_t len = sizeof(restored);
    sysctlbyname(name, &restored, &len, NULL, 0);
    printf("  restored → %d (match: %s)\n", restored,
           restored == original ? "yes" : "NO");
}

static void test_ll_range(const char *name, long long original) {
    printf("\n--- %s (current: %lld) ---\n", name, original);

    long long test_vals[] = {0, 1, -1, original + 1000000, original - 1000000, 0x7FFFFFFFFFFFFFFFLL};
    int n_tests = sizeof(test_vals) / sizeof(test_vals[0]);

    for (int i = 0; i < n_tests; i++) {
        long long val = test_vals[i];
        errno = 0;
        int ret = sysctlbyname(name, NULL, NULL, &val, sizeof(val));
        if (ret == 0) {
            long long readback = 0;
            size_t len = sizeof(readback);
            sysctlbyname(name, &readback, &len, NULL, 0);
            printf("  write %20lld → OK (readback: %lld, %s)\n",
                   val, readback,
                   readback == val ? "CONFIRMED" : "CLAMPED");
        } else {
            printf("  write %20lld → DENIED (errno: %d/%s)\n",
                   val, errno, strerror(errno));
        }
    }

    // Restore
    sysctlbyname(name, NULL, NULL, &original, sizeof(original));
}

int main(void) {
    printf("=== Deep Sysctl Write Investigation ===\n");
    printf("UID: %d, PID: %d\n", getuid(), getpid());

    // kern.rage_vnode — vnode rapid aging (performance/DoS)
    {
        int val = 0; size_t len = sizeof(val);
        sysctlbyname("kern.rage_vnode", &val, &len, NULL, 0);
        test_int_range("kern.rage_vnode", val);
    }

    // kern.system_version_compat — OS version spoofing
    {
        int val = 0; size_t len = sizeof(val);
        sysctlbyname("kern.system_version_compat", &val, &len, NULL, 0);
        test_int_range("kern.system_version_compat", val);
    }

    // kern.vfsnspace — VFS namespace notifications
    {
        int val = 0; size_t len = sizeof(val);
        sysctlbyname("kern.vfsnspace", &val, &len, NULL, 0);
        test_int_range("kern.vfsnspace", val);
    }

    // kern.aotmode — Always-On-Time display mode
    {
        int val = 0; size_t len = sizeof(val);
        sysctlbyname("kern.aotmode", &val, &len, NULL, 0);
        test_int_range("kern.aotmode", val);
    }

    // kern.monotoniclock_offset_usecs — monotonic clock offset (TIME MANIPULATION!)
    {
        long long val = 0; size_t len = sizeof(val);
        sysctlbyname("kern.monotoniclock_offset_usecs", &val, &len, NULL, 0);
        test_ll_range("kern.monotoniclock_offset_usecs", val);
    }

    // vm.panic_ws_crash — VM panic on working set crash
    {
        int val = 0; size_t len = sizeof(val);
        sysctlbyname("vm.panic_ws_crash", &val, &len, NULL, 0);
        printf("\n--- vm.panic_ws_crash (current: %d) ---\n", val);
        // DON'T write 1 — could cause kernel panic
        printf("  SKIPPING write test — setting to 1 could cause kernel panic\n");
        // Test if 0 write succeeds
        int zero = 0;
        if (sysctlbyname("vm.panic_ws_crash", NULL, NULL, &zero, sizeof(zero)) == 0)
            printf("  write 0 → OK (safe)\n");
    }

    // vfs.nspace.prevent_materialization — iCloud file materialization control
    {
        int val = 0; size_t len = sizeof(val);
        sysctlbyname("vfs.nspace.prevent_materialization", &val, &len, NULL, 0);
        test_int_range("vfs.nspace.prevent_materialization", val);
    }

    // vfs.nspace.thread_prevent_materialization
    {
        int val = 0; size_t len = sizeof(val);
        sysctlbyname("vfs.nspace.thread_prevent_materialization", &val, &len, NULL, 0);
        test_int_range("vfs.nspace.thread_prevent_materialization", val);
    }

    // debug.toggle_address_reuse — address reuse toggle (ASLR/heap related?)
    {
        int val = 0; size_t len = sizeof(val);
        sysctlbyname("debug.toggle_address_reuse", &val, &len, NULL, 0);
        test_int_range("debug.toggle_address_reuse", val);
    }

    // security.mac.sandbox.audio_active — sandbox audio active flag
    {
        int val = 0; size_t len = sizeof(val);
        sysctlbyname("security.mac.sandbox.audio_active", &val, &len, NULL, 0);
        test_int_range("security.mac.sandbox.audio_active", val);
    }

    // hibernate flags
    {
        const char *hib[] = {
            "kern.hibernategraphicsready",
            "kern.hibernatewakenotification",
            "kern.hibernatelockscreenready",
            "kern.hibernatehidready",
            NULL
        };
        printf("\n--- Hibernate flags ---\n");
        for (int i = 0; hib[i]; i++) {
            int val = 0; size_t len = sizeof(val);
            sysctlbyname(hib[i], &val, &len, NULL, 0);
            int one = 1;
            if (sysctlbyname(hib[i], NULL, NULL, &one, sizeof(one)) == 0) {
                int readback = 0;
                len = sizeof(readback);
                sysctlbyname(hib[i], &readback, &len, NULL, 0);
                printf("  %-45s write 1 → readback: %d\n", hib[i], readback);
                // Restore
                sysctlbyname(hib[i], NULL, NULL, &val, sizeof(val));
            }
        }
    }

    // kern.procname — process name
    {
        char pname[256] = {0};
        size_t len = sizeof(pname);
        sysctlbyname("kern.procname", pname, &len, NULL, 0);
        printf("\n--- kern.procname (current: '%s') ---\n", pname);
        // This is expected to be writable — it's per-process
        char *fakename = "WindowServer";
        if (sysctlbyname("kern.procname", NULL, NULL, fakename, strlen(fakename) + 1) == 0) {
            char readback[256] = {0};
            len = sizeof(readback);
            sysctlbyname("kern.procname", readback, &len, NULL, 0);
            printf("  Spoofed process name to: '%s'\n", readback);
            printf("  SECURITY: process name spoofing from unprivileged!\n");
        }
    }

    printf("\n=== DONE ===\n");
    return 0;
}
