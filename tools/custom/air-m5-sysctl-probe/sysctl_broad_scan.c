/*
 * sysctl_broad_scan.c — Scan ALL sysctls from sysctl -a output for writability
 * Reads sysctl names from stdin, tests each for write access
 * Usage: sysctl -a 2>/dev/null | ./sysctl_broad_scan
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <errno.h>
#include <unistd.h>

int main(void) {
    char line[4096];
    int total = 0, readable = 0, writable = 0;

    printf("=== Broad Sysctl Write Scan ===\n");
    printf("UID: %d, PID: %d\n", getuid(), getpid());
    printf("Reading sysctl names from stdin...\n\n");

    printf("=== WRITABLE SYSCTLS ===\n");

    while (fgets(line, sizeof(line), stdin)) {
        // Parse "name: value" or "name = value" format
        char name[512];
        char *sep = strchr(line, ':');
        if (!sep) sep = strchr(line, '=');
        if (!sep) continue;

        size_t name_len = sep - line;
        if (name_len >= sizeof(name)) continue;
        strncpy(name, line, name_len);
        name[name_len] = '\0';

        // Trim trailing whitespace from name
        while (name_len > 0 && (name[name_len-1] == ' ' || name[name_len-1] == '\t')) {
            name[--name_len] = '\0';
        }

        if (name_len == 0) continue;
        total++;

        // Try reading as int first
        int ival = 0;
        size_t ilen = sizeof(ival);
        if (sysctlbyname(name, &ival, &ilen, NULL, 0) == 0 && ilen == sizeof(int)) {
            readable++;
            // Try writing back same value
            int wval = ival;
            if (sysctlbyname(name, NULL, NULL, &wval, sizeof(wval)) == 0) {
                writable++;
                printf("  [WRITABLE:int] %-55s = %d\n", name, ival);
                continue;
            }
        }

        // Try as long long
        long long qval = 0;
        size_t qlen = sizeof(qval);
        if (sysctlbyname(name, &qval, &qlen, NULL, 0) == 0 && qlen == sizeof(long long)) {
            // Try writing back
            long long wqval = qval;
            if (sysctlbyname(name, NULL, NULL, &wqval, sizeof(wqval)) == 0) {
                writable++;
                printf("  [WRITABLE:ll]  %-55s = %lld\n", name, qval);
                continue;
            }
        }
    }

    printf("\n=== SUMMARY ===\n");
    printf("Total scanned:  %d\n", total);
    printf("Writable:       %d\n", writable);

    return 0;
}
