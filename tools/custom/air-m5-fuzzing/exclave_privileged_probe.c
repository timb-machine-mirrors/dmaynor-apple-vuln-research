/*
 * exclave_privileged_probe.c — Privileged exclave Mach trap probing
 *
 * With root/sudo, tests _exclaves_ctl_trap (trap #88) with more scope
 * values and opcodes. Previous unprivileged probing found scope=1 EINTR
 * vs Neo's ENOTDIR. Now testing with root to see if any new operations
 * become available.
 *
 * Authorized security research tool.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/syscall.h>

/* _exclaves_ctl_trap: trap 88 */
#define SYS_exclaves_ctl 88

int main(void) {
    printf("=== Privileged Exclave Trap Probe (M5/T8142) ===\n");
    printf("UID: %d, EUID: %d\n\n", getuid(), geteuid());
    
    /* Test all scope values 0-15 with opcode 0 */
    printf("--- Scope sweep (op=0) ---\n");
    for (int scope = 0; scope < 16; scope++) {
        errno = 0;
        long ret = syscall(SYS_exclaves_ctl, scope, 0, 0, 0, 0);
        int err = errno;
        printf("  scope=%2d op=0: ret=%ld errno=%d (%s)\n", scope, ret, err, strerror(err));
    }
    
    /* Test scope 0 with all opcodes 0-31 */
    printf("\n--- Opcode sweep scope=0 ---\n");
    for (int op = 0; op < 32; op++) {
        errno = 0;
        long ret = syscall(SYS_exclaves_ctl, 0, op, 0, 0, 0);
        int err = errno;
        if (err != 53) /* Skip ECONNABORTED (53) which is uniform gating */
            printf("  scope=0 op=%2d: ret=%ld errno=%d (%s)\n", op, ret, err, strerror(err));
    }
    printf("  (ECONNABORTED responses omitted — uniform entitlement gating)\n");
    
    /* Test scope 1 with opcodes 0-31 */
    printf("\n--- Opcode sweep scope=1 ---\n");
    for (int op = 0; op < 32; op++) {
        errno = 0;
        long ret = syscall(SYS_exclaves_ctl, 1, op, 0, 0, 0);
        int err = errno;
        printf("  scope=1 op=%2d: ret=%ld errno=%d (%s)\n", op, ret, err, strerror(err));
    }
    
    /* Test scope 2-5 with opcodes 0-7 (potential new surfaces) */
    printf("\n--- Extended scope/op combinations ---\n");
    for (int scope = 2; scope <= 5; scope++) {
        for (int op = 0; op < 8; op++) {
            errno = 0;
            long ret = syscall(SYS_exclaves_ctl, scope, op, 0, 0, 0);
            int err = errno;
            if (err != 53 && err != 22) /* Skip uniform rejections */
                printf("  scope=%d op=%d: ret=%ld errno=%d (%s)\n", scope, op, ret, err, strerror(err));
        }
    }
    printf("  (ECONNABORTED/EINVAL responses omitted)\n");
    
    /* Test with non-zero arg values for scope 1 (the interesting one) */
    printf("\n--- Scope 1 with arguments ---\n");
    uint64_t args[] = {0, 1, 0x100, 0x1000, 0xFFFFFFFF, 0xDEADBEEF};
    for (int a = 0; a < 6; a++) {
        errno = 0;
        long ret = syscall(SYS_exclaves_ctl, 1, 0, args[a], 0, 0);
        int err = errno;
        printf("  scope=1 op=0 arg=0x%llx: ret=%ld errno=%d (%s)\n", 
               args[a], ret, err, strerror(err));
    }
    
    printf("\nDone.\n");
    return 0;
}
