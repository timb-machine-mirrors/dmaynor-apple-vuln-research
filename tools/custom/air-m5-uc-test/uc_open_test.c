#include <stdio.h>
#include <IOKit/IOKitLib.h>
int main() {
    const char *services[] = {
        "AppleKeyStore", "IOSurfaceRoot", "AppleAPFSContainer",
        "AppleSMC", "AppleSunriseBluetooth", "AppleBluetoothModule",
        "IOAESAccelerator", "IOReportHub", "AppleAuthCP",
        "AppleFDEKeyStore", "AppleMobileApNonce", NULL
    };
    for (int i = 0; services[i]; i++) {
        io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault,
            IOServiceMatching(services[i]));
        if (!svc) { printf("%-30s NOT FOUND\n", services[i]); continue; }
        io_connect_t conn = 0;
        kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        printf("%-30s %s (0x%x)\n", services[i], kr == 0 ? "OPEN" : "BLOCKED", kr);
        if (conn) IOServiceClose(conn);
        IOObjectRelease(svc);
    }
    return 0;
}
