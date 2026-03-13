#include <stdio.h>
#include <stdint.h>
#include <errno.h>
#include <dlfcn.h>
#include <string.h>
#include <sys/time.h>

static long exclaves_ctl_trap(uint32_t opcode, uint32_t scope, uint64_t arg1, uint64_t arg2, uint64_t arg3) {
    register uint64_t x0 __asm__("x0") = opcode;
    register uint64_t x1 __asm__("x1") = scope;
    register uint64_t x2 __asm__("x2") = arg1;
    register uint64_t x3 __asm__("x3") = arg2;
    register uint64_t x4 __asm__("x4") = arg3;
    register uint64_t x16 __asm__("x16") = (uint64_t)(int64_t)(-88);
    __asm__ volatile("svc #0x80" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x16) : "memory", "cc");
    if ((int64_t)x0 < 0) { errno = (int)(-x0); return -1; }
    return (long)x0;
}

int main() {
    printf("=== _exclaves_ctl_trap probe (M5 Air) ===\n\n");

    // Check wrapper functions
    const char *wrappers[] = {
        "exclaves_endpoint_call", "exclaves_outbound_buffer_create",
        "exclaves_inbound_buffer_create", "exclaves_boot",
        "exclaves_named_buffer_create", "exclaves_named_buffer_copyin",
        "exclaves_named_buffer_copyout", "exclaves_sensor_create",
        "exclaves_sensor_start", "exclaves_sensor_stop",
        "exclaves_sensor_status", "exclaves_launch_conclave",
        "exclaves_notification_create", NULL
    };
    printf("Wrapper functions in libsystem_kernel:\n");
    for (int i = 0; wrappers[i]; i++) {
        void *sym = dlsym(RTLD_DEFAULT, wrappers[i]);
        printf("  %-40s %s\n", wrappers[i], sym ? "FOUND" : "not found");
    }

    printf("\nOpcode probe (scope=0):\n");
    for (uint32_t op = 0; op <= 20; op++) {
        errno = 0;
        long ret = exclaves_ctl_trap(op, 0, 0, 0, 0);
        printf("  op=%2u scope=0: ret=%ld errno=%d (%s)\n", op, ret, errno, strerror(errno));
    }

    printf("\nOpcode probe (scope=1):\n");
    for (uint32_t op = 0; op <= 20; op++) {
        errno = 0;
        long ret = exclaves_ctl_trap(op, 1, 0, 0, 0);
        printf("  op=%2u scope=1: ret=%ld errno=%d (%s)\n", op, ret, errno, strerror(errno));
    }

    // Try known exclave service names
    printf("\nService name probe:\n");
    const char *services[] = {
        "com.apple.AlwaysOnExclaves", "com.apple.exclave.audio",
        "com.apple.exclave.sensor", "com.apple.exclave.isp",
        "com.apple.PanicInit", "com.apple.LogServer", NULL
    };
    for (int i = 0; services[i]; i++) {
        errno = 0;
        long ret = exclaves_ctl_trap(1, 0, (uint64_t)services[i], strlen(services[i]), 0);
        printf("  %-40s ret=%ld errno=%d (%s)\n", services[i], ret, errno, strerror(errno));
    }

    printf("\nDone.\n");
    return 0;
}
