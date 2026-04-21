/*
 * xdci_mode - Set USB-C port mode via IOAccessoryManagerUserClient
 *
 * Selector 1 = extConfigureUSBMode (1 scalar input)
 *
 * Known IOAccessoryUSBModeType values:
 *   0 = none?
 *   1 = device?
 *   2 = host (current)
 *   3 = dual-role?
 *   4 = seen on port 2 (USB 2.0 only port)
 *
 * Usage: sudo ./xdci_mode <mode_value>
 *        sudo ./xdci_mode --query
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

#define SELECTOR_CONFIGURE_USB_MODE     1
#define SELECTOR_CONFIGURE_POWER        0
#define SELECTOR_USB_CONNECT_ACTIVE     2

static io_connect_t open_accessory_manager(int port)
{
    io_iterator_t iter;
    io_service_t service;
    io_connect_t connect = 0;
    kern_return_t kr;
    int idx = 0;

    CFMutableDictionaryRef match = IOServiceMatching("AppleHPMInterfaceType18");
    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "Failed to find AppleHPMInterfaceType18\n");
        return 0;
    }

    while ((service = IOIteratorNext(iter)) != 0) {
        if (idx == port) {
            kr = IOServiceOpen(service, mach_task_self(), 0, &connect);
            if (kr != KERN_SUCCESS) {
                fprintf(stderr, "Failed to open service: 0x%x\n", kr);
                IOObjectRelease(service);
                IOObjectRelease(iter);
                return 0;
            }
            IOObjectRelease(service);
            IOObjectRelease(iter);
            return connect;
        }
        IOObjectRelease(service);
        idx++;
    }
    IOObjectRelease(iter);
    fprintf(stderr, "Port %d not found\n", port);
    return 0;
}

static void query_port_state(void)
{
    io_iterator_t iter;
    io_service_t service;
    kern_return_t kr;
    int idx = 0;

    CFMutableDictionaryRef match = IOServiceMatching("AppleHPMInterfaceType18");
    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) return;

    while ((service = IOIteratorNext(iter)) != 0) {
        char name[128];
        IORegistryEntryGetName(service, name);

        CFMutableDictionaryRef props = NULL;
        IORegistryEntryCreateCFProperties(service, &props, kCFAllocatorDefault, 0);
        if (props) {
            CFNumberRef modeRef = CFDictionaryGetValue(props, CFSTR("IOAccessoryUSBModeType"));
            CFNumberRef connRef = CFDictionaryGetValue(props, CFSTR("IOAccessoryUSBConnectType"));
            CFStringRef connStr = CFDictionaryGetValue(props, CFSTR("IOAccessoryUSBConnectString"));
            CFBooleanRef activeRef = CFDictionaryGetValue(props, CFSTR("IOAccessoryUSBActive"));
            CFBooleanRef ssRef = CFDictionaryGetValue(props, CFSTR("IOAccessoryUSBSuperSpeedActive"));

            int mode = 0, conn = 0;
            char connString[64] = "N/A";

            if (modeRef) CFNumberGetValue(modeRef, kCFNumberIntType, &mode);
            if (connRef) CFNumberGetValue(connRef, kCFNumberIntType, &conn);
            if (connStr) CFStringGetCString(connStr, connString, sizeof(connString), kCFStringEncodingUTF8);

            printf("Port %d (%s):\n", idx, name);
            printf("  USBModeType      = %d\n", mode);
            printf("  USBConnectType   = %d\n", conn);
            printf("  USBConnectString = %s\n", connString);
            printf("  USBActive        = %s\n", activeRef ? (CFBooleanGetValue(activeRef) ? "Yes" : "No") : "N/A");
            printf("  SuperSpeedActive = %s\n", ssRef ? (CFBooleanGetValue(ssRef) ? "Yes" : "No") : "N/A");
            printf("\n");

            CFRelease(props);
        }
        IOObjectRelease(service);
        idx++;
    }
    IOObjectRelease(iter);
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s --query\n", argv[0]);
        fprintf(stderr, "       %s <mode> [port]\n", argv[0]);
        fprintf(stderr, "       %s --connect-active <0|1> [port]\n", argv[0]);
        fprintf(stderr, "\nModes: 0=none 1=device? 2=host 3=dual? 4=usb2only?\n");
        fprintf(stderr, "Port: 0=first USB-C, 1=second USB-C (default: 0)\n");
        return 1;
    }

    if (strcmp(argv[1], "--query") == 0) {
        query_port_state();
        return 0;
    }

    int port = 0;
    if (argc >= 3 && strcmp(argv[1], "--connect-active") == 0) {
        uint64_t val = strtoull(argv[2], NULL, 0);
        if (argc >= 4) port = atoi(argv[3]);

        io_connect_t connect = open_accessory_manager(port);
        if (!connect) return 1;

        printf("Setting USBConnectActive to %llu on port %d (selector %d)...\n",
            val, port, SELECTOR_USB_CONNECT_ACTIVE);

        /* Selector 2 = extConfigureUSBConnectActive, 0 scalar inputs */
        kern_return_t kr = IOConnectCallScalarMethod(connect,
            SELECTOR_USB_CONNECT_ACTIVE, NULL, 0, NULL, NULL);
        printf("Result: 0x%x (%s)\n", kr,
            kr == KERN_SUCCESS ? "SUCCESS" : "FAILED");

        IOServiceClose(connect);
        return kr == KERN_SUCCESS ? 0 : 1;
    }

    uint64_t mode = strtoull(argv[1], NULL, 0);
    if (argc >= 3) port = atoi(argv[2]);

    printf("Current state:\n");
    query_port_state();

    io_connect_t connect = open_accessory_manager(port);
    if (!connect) return 1;

    printf("Setting USB mode to %llu on port %d (selector %d)...\n",
        mode, port, SELECTOR_CONFIGURE_USB_MODE);

    /* Selector 1 = extConfigureUSBMode, 1 scalar input */
    uint64_t input[1] = { mode };
    kern_return_t kr = IOConnectCallScalarMethod(connect,
        SELECTOR_CONFIGURE_USB_MODE, input, 1, NULL, NULL);

    printf("Result: 0x%x (%s)\n", kr,
        kr == KERN_SUCCESS ? "SUCCESS" : "FAILED");

    if (kr == KERN_SUCCESS) {
        printf("\nNew state:\n");
        /* Give it a moment */
        usleep(500000);
        query_port_state();
    }

    IOServiceClose(connect);
    return kr == KERN_SUCCESS ? 0 : 1;
}
