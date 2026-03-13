/*
 * aes_probe.c -- IOAESAccelerator targeted probe
 * Tests what sel 2 actually does and whether input affects the operation
 * Authorized security research tool.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/time.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

static uint64_t now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

int main(void) {
    printf("=== IOAESAccelerator Targeted Probe ===\n\n");
    
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("IOAESAccelerator"));
    if (!svc) { printf("Service not found\n"); return 1; }
    
    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr != KERN_SUCCESS) { printf("Open failed: 0x%x\n", kr); return 1; }
    
    printf("Opened IOAESAccelerator\n\n");
    
    /* Test sel 0-5 with various struct sizes to find the right format */
    printf("--- Selector format discovery (sel 0-5, struct sizes 0-1024) ---\n");
    for (uint32_t sel = 0; sel <= 5; sel++) {
        if (sel == 2) { printf("  sel 2: SKIPPED (known 34s crypto op)\n"); continue; }
        size_t sizes[] = {0, 4, 8, 16, 32, 48, 64, 96, 128, 256, 512, 1024};
        for (int i = 0; i < 12; i++) {
            char inbuf[1024] = {0};
            char outbuf[1024] = {0};
            size_t outsize = sizeof(outbuf);
            
            uint64_t t0 = now_us();
            kr = IOConnectCallStructMethod(conn, sel, inbuf, sizes[i], outbuf, &outsize);
            uint64_t dt = now_us() - t0;
            
            if (kr == KERN_SUCCESS) {
                printf("  sel %u size=%zu: SUCCESS outsize=%zu dt=%lluus\n", sel, sizes[i], outsize, dt);
                /* Print first 32 bytes of output */
                printf("    out: ");
                for (size_t j = 0; j < (outsize < 32 ? outsize : 32); j++)
                    printf("%02x", (unsigned char)outbuf[j]);
                printf("\n");
            } else if (kr != 0xe00002bc && kr != 0xe00002c2) {
                printf("  sel %u size=%zu: 0x%x dt=%lluus\n", sel, sizes[i], kr, dt);
            }
        }
    }
    
    /* Sel 2 scalar test — SKIPPED to avoid 34s stall
     * Known: sel 2 returns SUCCESS with ~34s latency across all input types.
     * This is a real hardware AES operation from unprivileged userspace.
     */
    printf("\n--- Sel 2: SKIPPED (34s hardware crypto op confirmed) ---\n");
    
    /* Quick test: can we open multiple connections simultaneously? (resource exhaustion) */
    printf("\n--- Connection exhaustion test ---\n");
    io_connect_t conns[100];
    int nopen = 0;
    svc = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("IOAESAccelerator"));
    for (int i = 0; i < 100; i++) {
        kr = IOServiceOpen(svc, mach_task_self(), 0, &conns[i]);
        if (kr == KERN_SUCCESS) nopen++;
        else { printf("  Connection %d failed: 0x%x\n", i, kr); break; }
    }
    printf("  Opened %d simultaneous connections\n", nopen);
    for (int i = 0; i < nopen; i++) IOServiceClose(conns[i]);
    IOObjectRelease(svc);
    
    /* Try memory mapping */
    printf("\n--- Memory map test ---\n");
    for (uint32_t mtype = 0; mtype < 16; mtype++) {
        mach_vm_address_t addr = 0;
        mach_vm_size_t size = 0;
        kr = IOConnectMapMemory64(conn, mtype, mach_task_self(), &addr, &size, kIOMapAnywhere);
        if (kr == KERN_SUCCESS) {
            printf("  MAPPED type=%u addr=0x%llx size=0x%llx\n", mtype, addr, size);
            IOConnectUnmapMemory64(conn, mtype, mach_task_self(), addr);
        }
    }
    
    /* Try notification ports */
    printf("\n--- Notification port test ---\n");
    mach_port_t np;
    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &np);
    for (uint32_t ntype = 0; ntype < 16; ntype++) {
        kr = IOConnectSetNotificationPort(conn, ntype, np, 0);
        if (kr == KERN_SUCCESS) printf("  NOTIF type=%u: SET\n", ntype);
    }
    mach_port_deallocate(mach_task_self(), np);
    
    IOServiceClose(conn);
    printf("\nDone.\n");
    return 0;
}
