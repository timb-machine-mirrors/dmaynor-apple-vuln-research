/*
 * aes_open_only.c — Minimal IOAESAccelerator open test (NO selectors called)
 * V-003 re-verification: confirms unprivileged IOServiceOpen still works.
 * Build: clang -o aes_open_only aes_open_only.c -framework IOKit -framework CoreFoundation
 */
#include <stdio.h>
#include <unistd.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

int main(void) {
    printf("=== V-003 Re-verification: IOAESAccelerator open-only test ===\n");
    printf("PID: %d  UID: %d  EUID: %d\n\n", getpid(), getuid(), geteuid());

    /* Find the service */
    io_service_t service = IOServiceGetMatchingService(
        kIOMainPortDefault,
        IOServiceMatching("AppleS8000AESAccelerator"));

    if (service == IO_OBJECT_NULL) {
        printf("[FAIL] AppleS8000AESAccelerator service not found in IORegistry.\n");
        return 1;
    }
    printf("[OK] Service found: AppleS8000AESAccelerator (handle: 0x%x)\n", service);

    /* Open a UserClient connection — type 0, no entitlements */
    io_connect_t conn = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);

    if (kr != KERN_SUCCESS) {
        printf("[FAIL] IOServiceOpen returned 0x%08x — access denied or unavailable.\n", kr);
        printf("  If this fails, V-003 may be mitigated.\n");
        return 1;
    }

    printf("[OK] IOServiceOpen succeeded (connection: 0x%x)\n", conn);
    printf("  No entitlements required. Unprivileged UserClient access confirmed.\n");
    printf("  V-003 precondition STILL PRESENT.\n\n");

    /* Close immediately — NO selectors called */
    IOServiceClose(conn);
    printf("[OK] IOServiceClose completed. No selectors were invoked.\n");
    printf("\nRESULT: IOAESAccelerator remains accessible from unprivileged (uid=%d).\n", getuid());

    return 0;
}
