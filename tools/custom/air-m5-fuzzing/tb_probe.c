#include <stdio.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

int main() {
    const char *services[] = {
        "IOThunderboltController",
        "IOThunderboltLocalNode", 
        "IOThunderboltSwitch",
        "AppleThunderboltNHI",
        "AppleThunderboltIP",
        "IOThunderboltFamilyUserClient",
        "AppleThunderboltPCIDownAdapter",
        "AppleThunderboltDPInAdapter",
        "AppleCentauriManager",
        NULL
    };
    
    for (int i = 0; services[i]; i++) {
        io_iterator_t iter;
        kern_return_t kr = IOServiceGetMatchingServices(
            kIOMainPortDefault, IOServiceMatching(services[i]), &iter);
        if (kr != KERN_SUCCESS) {
            printf("%-45s MATCH_FAILED (0x%x)\n", services[i], kr);
            continue;
        }
        
        int count = 0;
        io_service_t svc;
        io_connect_t conn = 0;
        kern_return_t open_kr = KERN_FAILURE;
        
        while ((svc = IOIteratorNext(iter))) {
            count++;
            if (count == 1) {
                // Try to open it
                for (uint32_t type = 0; type < 4; type++) {
                    open_kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
                    if (open_kr == KERN_SUCCESS) {
                        printf("%-45s FOUND(%d) OPEN type=%u conn=0x%x\n", 
                               services[i], count, type, conn);
                        
                        // Probe selectors 0-5
                        for (uint32_t sel = 0; sel < 6; sel++) {
                            uint64_t out[16];
                            uint32_t outcnt = 16;
                            kern_return_t skr = IOConnectCallScalarMethod(
                                conn, sel, NULL, 0, out, &outcnt);
                            printf("  sel=%u -> 0x%08x outcnt=%u", sel, skr, outcnt);
                            if (skr == 0 && outcnt > 0) {
                                printf(" out[0]=0x%llx", out[0]);
                            }
                            printf("\n");
                        }
                        IOServiceClose(conn);
                        conn = 0;
                        break;
                    }
                }
                if (open_kr != KERN_SUCCESS) {
                    printf("%-45s FOUND(%d) BLOCKED (0x%x)\n", 
                           services[i], count, open_kr);
                }
            }
            IOObjectRelease(svc);
        }
        IOObjectRelease(iter);
        if (count == 0) {
            printf("%-45s NOT FOUND\n", services[i]);
        }
    }
    return 0;
}
