#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <setjmp.h>

static sigjmp_buf jmpbuf;
static volatile int got_signal = 0;

static void sighandler(int sig) {
    got_signal = sig;
    siglongjmp(jmpbuf, 1);
}

static long exclave_ctl(uint64_t scope, uint64_t op, uint64_t arg1, uint64_t arg2, uint64_t arg3) {
    register uint64_t x0 __asm__("x0") = scope;
    register uint64_t x1 __asm__("x1") = op;
    register uint64_t x2 __asm__("x2") = arg1;
    register uint64_t x3 __asm__("x3") = arg2;
    register uint64_t x4 __asm__("x4") = arg3;
    register uint64_t x16 __asm__("x16") = 88; /* SYS_exclaves_ctl */
    __asm__ volatile(
        "svc #0x80"
        : "+r"(x0), "+r"(x1)
        : "r"(x2), "r"(x3), "r"(x4), "r"(x16)
        : "memory", "cc"
    );
    if (x0 == (uint64_t)-1ULL) { errno = (int)x1; return -1; }
    errno = 0;
    return (long)x0;
}

int main(void) {
    printf("=== Privileged Exclave Probe v2 (M5/T8142) ===\n");
    printf("UID: %d EUID: %d\n\n", getuid(), geteuid());
    
    signal(SIGSEGV, sighandler);
    signal(SIGBUS, sighandler);
    signal(SIGABRT, sighandler);
    
    printf("--- Scope sweep (op=0) ---\n");
    for (int scope = 0; scope < 16; scope++) {
        got_signal = 0;
        if (sigsetjmp(jmpbuf, 1) != 0) {
            printf("  scope=%2d: SIGNAL %d\n", scope, got_signal);
            continue;
        }
        errno = 0;
        long r = exclave_ctl(scope, 0, 0, 0, 0);
        printf("  scope=%2d: ret=%ld errno=%d (%s)\n", scope, r, errno, strerror(errno));
    }
    
    printf("\n--- Scope 0 opcode sweep ---\n");
    for (int op = 0; op < 32; op++) {
        got_signal = 0;
        if (sigsetjmp(jmpbuf, 1) != 0) {
            printf("  op=%2d: SIGNAL %d\n", op, got_signal);
            continue;
        }
        errno = 0;
        long r = exclave_ctl(0, op, 0, 0, 0);
        if (errno != 53) /* skip ECONNABORTED */
            printf("  op=%2d: ret=%ld errno=%d (%s)\n", op, r, errno, strerror(errno));
    }
    printf("  (ECONNABORTED omitted)\n");
    
    printf("\n--- Scope 1 opcode sweep ---\n");
    for (int op = 0; op < 32; op++) {
        got_signal = 0;
        if (sigsetjmp(jmpbuf, 1) != 0) {
            printf("  op=%2d: SIGNAL %d\n", op, got_signal);
            continue;
        }
        errno = 0;
        long r = exclave_ctl(1, op, 0, 0, 0);
        printf("  op=%2d: ret=%ld errno=%d (%s)\n", op, r, errno, strerror(errno));
    }
    
    printf("\n--- Scope 1 op=0 with args ---\n");
    uint64_t args[] = {0, 1, 0x100, 0x1000, 0xFFFFFFFF};
    for (int a = 0; a < 5; a++) {
        got_signal = 0;
        if (sigsetjmp(jmpbuf, 1) != 0) {
            printf("  arg=0x%llx: SIGNAL %d\n", args[a], got_signal);
            continue;
        }
        errno = 0;
        long r = exclave_ctl(1, 0, args[a], 0, 0);
        printf("  arg=0x%llx: ret=%ld errno=%d (%s)\n", args[a], r, errno, strerror(errno));
    }
    
    printf("\nDone.\n");
    return 0;
}
