/*
 * iosurface_sel19.c — IOSurface selector 19 investigation
 * Scanner found sel 19 returns SUCCESS with struct-64z (zero-filled 64-byte struct)
 * Need to determine what this operation does and if it's exploitable.
 */
#include <stdio.h>
#include <string.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

int main(void) {
    printf("=== IOSurface Selector 19 Investigation ===\n");
    
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("IOSurfaceRoot"));
    if (!svc) { printf("Service not found\n"); return 1; }
    
    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr != KERN_SUCCESS) { printf("Open failed: 0x%x\n", kr); return 1; }
    printf("Opened IOSurfaceRootUserClient\n\n");
    
    /* Sel 19 with various zero-filled struct sizes */
    printf("--- Sel 19: struct size sweep (zero-filled) ---\n");
    size_t sizes[] = {4, 8, 16, 32, 48, 64, 80, 96, 128, 192, 256, 512, 1024, 2048, 4096};
    for (int i = 0; i < 15; i++) {
        char inbuf[4096] = {0};
        char outbuf[4096] = {0};
        size_t outsize = sizeof(outbuf);
        
        kr = IOConnectCallStructMethod(conn, 19, inbuf, sizes[i], outbuf, &outsize);
        if (kr == KERN_SUCCESS) {
            printf("  size=%4zu: SUCCESS outsize=%zu ", sizes[i], outsize);
            /* Check if output has non-zero data */
            int nonzero = 0;
            for (size_t j = 0; j < outsize && j < 64; j++)
                if (outbuf[j]) nonzero++;
            if (nonzero) {
                printf("DATA: ");
                for (size_t j = 0; j < (outsize < 64 ? outsize : 64); j++)
                    printf("%02x", (unsigned char)outbuf[j]);
            } else {
                printf("(all zeros)");
            }
            printf("\n");
        } else {
            printf("  size=%4zu: 0x%x\n", sizes[i], kr);
        }
    }
    
    /* Try sel 19 with non-zero struct content */
    printf("\n--- Sel 19: pattern-filled input ---\n");
    for (int pattern = 0; pattern < 4; pattern++) {
        char inbuf[64];
        char outbuf[4096] = {0};
        size_t outsize = sizeof(outbuf);
        
        switch (pattern) {
            case 0: memset(inbuf, 0xFF, 64); break;
            case 1: for (int j=0; j<64; j++) inbuf[j] = j; break;
            case 2: memset(inbuf, 0x41, 64); break;
            case 3: /* First 4 bytes = IOSurface ID guess */
                memset(inbuf, 0, 64);
                *(uint32_t*)inbuf = 1;
                break;
        }
        
        kr = IOConnectCallStructMethod(conn, 19, inbuf, 64, outbuf, &outsize);
        printf("  pattern=%d: kr=0x%x", pattern, kr);
        if (kr == KERN_SUCCESS) {
            printf(" outsize=%zu ", outsize);
            int nonzero = 0;
            for (size_t j = 0; j < outsize && j < 64; j++)
                if (outbuf[j]) nonzero++;
            if (nonzero) {
                printf("DATA: ");
                for (size_t j = 0; j < (outsize < 64 ? outsize : 64); j++)
                    printf("%02x", (unsigned char)outbuf[j]);
            }
        }
        printf("\n");
    }
    
    /* Also try adjacent selectors 18, 20 with various formats */
    printf("\n--- Adjacent selectors 18-20 with struct-64z ---\n");
    for (uint32_t sel = 18; sel <= 20; sel++) {
        char inbuf[64] = {0};
        char outbuf[4096] = {0};
        size_t outsize = sizeof(outbuf);
        kr = IOConnectCallStructMethod(conn, sel, inbuf, 64, outbuf, &outsize);
        printf("  sel %u: kr=0x%x", sel, kr);
        if (kr == KERN_SUCCESS) printf(" outsize=%zu", outsize);
        printf("\n");
    }
    
    /* Memory mapping test */
    printf("\n--- Memory map test ---\n");
    for (uint32_t mtype = 0; mtype < 8; mtype++) {
        mach_vm_address_t addr = 0;
        mach_vm_size_t size = 0;
        kr = IOConnectMapMemory64(conn, mtype, mach_task_self(), &addr, &size, kIOMapAnywhere);
        if (kr == KERN_SUCCESS) {
            printf("  MAPPED type=%u addr=0x%llx size=0x%llx\n", mtype, addr, size);
            /* Peek at first 32 bytes */
            printf("    data: ");
            for (int j = 0; j < 32; j++) printf("%02x", ((unsigned char*)addr)[j]);
            printf("\n");
            IOConnectUnmapMemory64(conn, mtype, mach_task_self(), addr);
        }
    }
    
    IOServiceClose(conn);
    printf("\nDone.\n");
    return 0;
}
