/*
 * mtp_probe.m — AppleMultitouchDevice UserClient Deep Probe
 *
 * Build: clang -o mtp_probe mtp_probe.m -framework IOKit -framework CoreFoundation -framework Foundation -fobjc-arc
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>

static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case 0: return "SUCCESS";
        case 0xe00002c1: return "BadArg";
        case 0xe00002c2: return "Error";
        case 0xe00002c7: return "NotAttached";
        case 0xe00002cd: return "NotAttached2";
        case 0xe00002bc: return "NotPriv";
        default: return "Unknown";
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== AppleMultitouchDevice Deep Probe ===\n\n");

        CFMutableDictionaryRef match = IOServiceMatching("AppleMultitouchDevice");
        io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
        if (!svc) { printf("Service not found\n"); return 1; }

        /* Get properties */
        CFMutableDictionaryRef props = NULL;
        IORegistryEntryCreateCFProperties(svc, &props, kCFAllocatorDefault, 0);
        if (props) {
            NSDictionary *d = (__bridge_transfer NSDictionary *)props;
            printf("--- IORegistry Properties ---\n");
            printf("  Multitouch ID: %@\n", d[@"Multitouch ID"]);
            printf("  Family ID: %@\n", d[@"Multitouch Family ID"]);
            printf("  Serial: %@\n", d[@"Multitouch Serial Number"]);

            NSDictionary *prefs = d[@"MultitouchPreferences"];
            if (prefs) {
                printf("  Preferences: %lu keys\n", (unsigned long)prefs.count);
                for (NSString *key in [prefs.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
                    printf("    %s = %s\n", [key UTF8String], [[prefs[key] description] UTF8String]);
                }
            }
        }

        /* Open */
        io_connect_t conn;
        kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        if (kr != KERN_SUCCESS) { printf("Open failed: 0x%x\n", kr); return 1; }
        printf("\nOpened connection: 0x%x\n", conn);

        /* Probe sel 0 (succeeds with scalar) */
        printf("\n--- Selector 0 (scalar probe) ---\n");
        for (uint64_t v = 0; v <= 5; v++) {
            uint64_t s_out[8] = {0};
            uint32_t s_out_cnt = 8;
            uint8_t buf[4096] = {0};
            size_t buf_sz = sizeof(buf);

            kr = IOConnectCallMethod(conn, 0, &v, 1, NULL, 0,
                s_out, &s_out_cnt, buf, &buf_sz);

            printf("  v=%llu → 0x%08x (%s) s_out=%u struct_out=%zu",
                v, kr, err_name(kr), s_out_cnt, buf_sz);
            if (kr == 0 && s_out_cnt > 0) {
                printf(" scalars:");
                for (uint32_t i = 0; i < s_out_cnt; i++)
                    printf(" 0x%llx", s_out[i]);
            }
            if (kr == 0 && buf_sz > 0) {
                int nz = 0;
                for (size_t i = 0; i < buf_sz; i++)
                    if (buf[i]) nz++;
                printf(" struct_nonzero=%d", nz);
                if (nz > 0) {
                    printf(" data:");
                    for (size_t i = 0; i < buf_sz && i < 64; i++)
                        printf("%02x", buf[i]);
                }
            }
            printf("\n");
        }

        /* Probe sel 3 (succeeds with scalar) */
        printf("\n--- Selector 3 (scalar probe) ---\n");
        for (uint64_t v = 0; v <= 5; v++) {
            uint64_t s_out[8] = {0};
            uint32_t s_out_cnt = 8;
            uint8_t buf[4096] = {0};
            size_t buf_sz = sizeof(buf);

            kr = IOConnectCallMethod(conn, 3, &v, 1, NULL, 0,
                s_out, &s_out_cnt, buf, &buf_sz);

            printf("  v=%llu → 0x%08x (%s) s_out=%u struct_out=%zu",
                v, kr, err_name(kr), s_out_cnt, buf_sz);
            if (kr == 0) {
                if (s_out_cnt > 0) {
                    printf(" scalars:");
                    for (uint32_t i = 0; i < s_out_cnt; i++)
                        printf(" 0x%llx", s_out[i]);
                }
            }
            printf("\n");
        }

        /* Probe sel 9 (succeeds with everything) */
        printf("\n--- Selector 9 (universal probe) ---\n");

        /* No args */
        {
            uint64_t s_out[8] = {0};
            uint32_t cnt = 8;
            uint8_t buf[4096] = {0};
            size_t sz = sizeof(buf);
            kr = IOConnectCallMethod(conn, 9, NULL, 0, NULL, 0,
                s_out, &cnt, buf, &sz);
            printf("  no_args → 0x%08x (%s) s_out=%u struct_out=%zu\n",
                kr, err_name(kr), cnt, sz);
            if (kr == 0 && cnt > 0) {
                printf("  scalars:");
                for (uint32_t i = 0; i < cnt; i++)
                    printf(" [%u]=0x%llx", i, s_out[i]);
                printf("\n");
            }
            if (kr == 0 && sz > 0) {
                printf("  struct out (%zu bytes): ", sz);
                for (size_t i = 0; i < sz && i < 128; i++)
                    printf("%02x", buf[i]);
                printf("\n");
            }
        }

        /* With scalar input */
        for (int n = 1; n <= 4; n++) {
            uint64_t s_in[4] = {0};
            uint64_t s_out[8] = {0};
            uint32_t cnt = 8;
            kr = IOConnectCallScalarMethod(conn, 9, s_in, n, s_out, &cnt);
            printf("  s_in=%d → 0x%08x (%s) s_out=%u\n",
                n, kr, err_name(kr), cnt);
        }

        /* With struct output of varying sizes */
        printf("\n  Struct output size probe:\n");
        size_t sizes[] = {4, 16, 64, 256, 1024, 4096};
        for (int i = 0; i < 6; i++) {
            uint8_t buf[4096] = {0xAA};
            size_t sz = sizes[i];
            kr = IOConnectCallStructMethod(conn, 9, NULL, 0, buf, &sz);
            int nz = 0;
            for (size_t j = 0; j < sz; j++) if (buf[j] != 0xAA && buf[j] != 0) nz++;
            printf("  req=%4zu actual=%zu nz=%d → 0x%08x (%s)\n",
                sizes[i], sz, nz, kr, err_name(kr));
        }

        /* sel 8 (NotAttached) */
        printf("\n--- Selector 8 ---\n");
        for (uint64_t v = 0; v <= 3; v++) {
            kr = IOConnectCallScalarMethod(conn, 8, &v, 1, NULL, NULL);
            printf("  v=%llu → 0x%08x (%s)\n", v, kr, err_name(kr));
        }

        /* Memory mapping test */
        printf("\n--- Memory Mapping ---\n");
        for (uint32_t type = 0; type < 8; type++) {
            mach_vm_address_t addr = 0;
            mach_vm_size_t size = 0;
            kr = IOConnectMapMemory64(conn, type, mach_task_self(),
                &addr, &size, kIOMapAnywhere);
            if (kr == KERN_SUCCESS) {
                printf("  *** type %u: MAPPED at 0x%llx size %llu ***\n",
                    type, addr, size);

                /* Read first 64 bytes */
                uint8_t *p = (uint8_t *)addr;
                printf("  DATA: ");
                for (int i = 0; i < 64 && i < (int)size; i++)
                    printf("%02x", p[i]);
                printf("\n");

                IOConnectUnmapMemory64(conn, type, mach_task_self(), addr);
            }
        }

        /* Notification port test */
        printf("\n--- Notification Port ---\n");
        mach_port_t notif;
        mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &notif);
        kr = IOConnectSetNotificationPort(conn, 0, notif, 0);
        printf("  SetNotificationPort(0): 0x%08x (%s)\n", kr, err_name(kr));
        kr = IOConnectSetNotificationPort(conn, 1, notif, 0);
        printf("  SetNotificationPort(1): 0x%08x (%s)\n", kr, err_name(kr));

        IOServiceClose(conn);
        IOObjectRelease(svc);
        printf("\n=== Complete ===\n");
    }
    return 0;
}
