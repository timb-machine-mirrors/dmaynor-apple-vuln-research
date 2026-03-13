#include <stdio.h>
#include <string.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

int main(void) {
    printf("=== AppleHPM Deep Probe ===\n");
    io_iterator_t iter;
    io_service_t svc;
    kern_return_t kr;
    
    kr = IOServiceGetMatchingServices(kIOMainPortDefault,
             IOServiceMatching("AppleHPM"), &iter);
    if (kr != KERN_SUCCESS) return 1;
    
    int idx = 0;
    while ((svc = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        io_name_t name;
        IORegistryEntryGetName(svc, name);
        printf("\n--- Instance %d: %s ---\n", idx++, name);
        
        for (uint32_t type = 0; type < 8; type++) {
            io_connect_t conn;
            kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
            if (kr != KERN_SUCCESS) {
                if (kr != 0xe00002c2) printf("  type=%u: FAIL 0x%x\n", type, kr);
                continue;
            }
            printf("  type=%u: OPEN\n", type);
            
            /* Test selectors 0-63 with various input types */
            for (uint32_t sel = 0; sel < 64; sel++) {
                /* no-args */
                uint64_t out[8] = {0};
                uint32_t outcnt = 8;
                kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, out, &outcnt);
                if (kr == KERN_SUCCESS) {
                    printf("    sel %u (scalar/no-args): SUCCESS out=[", sel);
                    for (uint32_t i = 0; i < outcnt; i++) printf("%s%llu", i?",":"", out[i]);
                    printf("]\n");
                } else if (kr == 0xe00002bc) { /* BadArg - try with struct */
                    char buf[256] = {0};
                    size_t outsize = sizeof(buf);
                    kr = IOConnectCallStructMethod(conn, sel, buf, sizeof(buf), buf, &outsize);
                    if (kr == KERN_SUCCESS) {
                        printf("    sel %u (struct-256): SUCCESS outsize=%zu\n", sel, outsize);
                    } else if (kr != 0xe00002c2 && kr != 0xe00002bc) {
                        printf("    sel %u (struct): 0x%x\n", sel, kr);
                    }
                } else if (kr != 0xe00002c2) { /* Not unsupported */
                    printf("    sel %u: 0x%x\n", sel, kr);
                }
            }
            
            /* Try memory mapping */
            for (uint32_t mtype = 0; mtype < 8; mtype++) {
                mach_vm_address_t addr = 0;
                mach_vm_size_t size = 0;
                kr = IOConnectMapMemory64(conn, mtype, mach_task_self(), &addr, &size, kIOMapAnywhere);
                if (kr == KERN_SUCCESS) {
                    printf("    MEMORY MAP type=%u addr=0x%llx size=0x%llx\n", mtype, addr, size);
                    IOConnectUnmapMemory64(conn, mtype, mach_task_self(), addr);
                }
            }
            
            /* Try notification port */
            mach_port_t np = MACH_PORT_NULL;
            mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &np);
            for (uint32_t ntype = 0; ntype < 8; ntype++) {
                kr = IOConnectSetNotificationPort(conn, ntype, np, 0);
                if (kr == KERN_SUCCESS) printf("    NOTIF PORT type=%u: SET\n", ntype);
            }
            mach_port_deallocate(mach_task_self(), np);
            
            IOServiceClose(conn);
        }
        IOObjectRelease(svc);
    }
    IOObjectRelease(iter);
    return 0;
}
