// nvme_ean_check.c — Safe enumeration probe for AppleNVMeEAN
// ONLY tests IOServiceOpen. Does NOT call selectors. Does NOT write data.
#include <stdio.h>
#include <unistd.h>
#include <IOKit/IOKitLib.h>

int main() {
    io_service_t svc = IOServiceGetMatchingService(
        kIOMasterPortDefault, IOServiceMatching("AppleNVMeEAN"));
    if (!svc) { printf("AppleNVMeEAN not found in IORegistry\n"); return 1; }
    printf("[+] AppleNVMeEAN found\n");

    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);

    printf("IOServiceOpen result: 0x%x (%s)\n", kr,
        kr == 0 ? "SUCCESS — OPENS FROM UNPRIVILEGED" :
        kr == 0xe00002c2 ? "kIOReturnError" :
        kr == 0xe00002cd ? "kIOReturnNotAttached" :
        kr == 0xe00002c7 ? "kIOReturnNotPrivileged" :
        kr == 0xe00002be ? "kIOReturnExclusiveAccess" : "other");

    if (kr == 0) {
        printf("[!] CRITICAL: AppleNVMeEAN opens from UID %d\n", getuid());
        printf("[!] NVMe EAN partition read/write potentially accessible\n");
        IOServiceClose(conn);
    }
    return 0;
}
