/*
 * dart_probe.c -- DART (Device Address Resolution Table) mapper client probe
 * Attempts to open IODARTMapperClient and IODARTClient from userspace
 * Authorized security research tool.
 */
#include <stdio.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>

static void probe_service_class(const char *class_name) {
    io_iterator_t iter;
    io_service_t svc;
    kern_return_t kr;
    int found = 0, opened = 0, failed = 0;
    
    kr = IOServiceGetMatchingServices(kIOMainPortDefault,
             IOServiceMatching(class_name), &iter);
    if (kr != KERN_SUCCESS) {
        printf("[%s] No matching services\n", class_name);
        return;
    }
    
    while ((svc = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        found++;
        io_name_t name;
        IORegistryEntryGetName(svc, name);
        
        for (uint32_t type = 0; type < 4; type++) {
            io_connect_t conn;
            kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
            if (kr == KERN_SUCCESS) {
                opened++;
                printf("  [OPEN] %s type=%d conn=0x%x\n", name, type, conn);
                
                /* Try a few selectors */
                for (uint32_t sel = 0; sel < 10; sel++) {
                    uint64_t out[4] = {0};
                    uint32_t outcnt = 4;
                    kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, out, &outcnt);
                    if (kr == KERN_SUCCESS) {
                        printf("    sel %u: SUCCESS out=[%llu,%llu,%llu,%llu]\n",
                               sel, out[0], out[1], out[2], out[3]);
                    } else if (kr != 0xe00002c2 /* unsupported */ && kr != 0xe00002bc /* badarg */) {
                        printf("    sel %u: 0x%x\n", sel, kr);
                    }
                }
                IOServiceClose(conn);
            } else if (kr != 0xe00002e2 /* not permitted */) {
                failed++;
                printf("  [FAIL] %s type=%d kr=0x%x\n", name, type, kr);
            }
        }
        IOObjectRelease(svc);
    }
    IOObjectRelease(iter);
    printf("[%s] found=%d opened=%d failed=%d\n\n", class_name, found, opened, failed);
}

int main(void) {
    printf("=== DART/RTBuddy/SPMI Probe (M5/T8142) ===\n\n");
    
    const char *classes[] = {
        "IODARTMapper", "IODART", "RTBuddyService",
        "AppleARMSPMIDevice", "AppleARMSPMIController",
        "AppleGPIO", "AppleHPM", "AppleTypeCRetimer",
        "AppleTunneledPCIE", "IOThunderboltSwitch",
        NULL
    };
    
    for (int i = 0; classes[i]; i++) {
        probe_service_class(classes[i]);
    }
    return 0;
}
