/*
 * mtp_hid_monitor.m — Monitor trackpad via IOHIDManager
 *
 * Uses the public IOHIDManager API to monitor multitouch/trackpad events.
 * Tests whether touch coordinates, finger positions, and pressure data
 * are accessible without TCC input monitoring permissions.
 *
 * Also correlates with IOKit shared memory changes.
 *
 * Phase 22.2
 * Build: clang -o mtp_hid_monitor mtp_hid_monitor.m -framework IOKit -framework CoreFoundation -framework Foundation -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <IOKit/hid/IOHIDManager.h>
#import <IOKit/hid/IOHIDDevice.h>
#import <IOKit/hid/IOHIDElement.h>
#import <IOKit/hid/IOHIDValue.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <pthread.h>

static volatile int g_eventCount = 0;
static volatile int g_touchEvents = 0;

/* Callback for HID input reports */
static void inputReportCallback(void *context, IOReturn result, void *sender,
                                 IOHIDReportType type, uint32_t reportID,
                                 uint8_t *report, CFIndex reportLength) {
    g_eventCount++;
    if (g_eventCount <= 20 || g_eventCount % 100 == 0) {
        printf("  [REPORT] type=%d id=%u len=%ld total=%d\n",
               type, reportID, reportLength, g_eventCount);
        if (reportLength > 0) {
            printf("    Data: ");
            for (int i = 0; i < reportLength && i < 64; i++)
                printf("%02x", report[i]);
            if (reportLength > 64) printf("...");
            printf("\n");
        }
    }
}

/* Callback for HID value changes */
static void valueCallback(void *context, IOReturn result, void *sender,
                           IOHIDValueRef value) {
    g_eventCount++;

    IOHIDElementRef elem = IOHIDValueGetElement(value);
    uint32_t page = IOHIDElementGetUsagePage(elem);
    uint32_t usage = IOHIDElementGetUsage(elem);
    CFIndex intVal = IOHIDValueGetIntegerValue(value);
    uint32_t len = IOHIDValueGetLength(value);

    /* Filter for touch-related events */
    if (page == 0x0D) { /* Digitizer page */
        g_touchEvents++;
        if (g_touchEvents <= 30 || g_touchEvents % 50 == 0) {
            printf("  [TOUCH] page=0x%02x usage=0x%02x val=%ld len=%u total=%d",
                   page, usage, intVal, len, g_touchEvents);

            /* Decode digitizer usages */
            switch (usage) {
                case 0x30: printf(" (Tip Pressure)"); break;
                case 0x31: printf(" (Barrel Pressure)"); break;
                case 0x32: printf(" (In Range)"); break;
                case 0x33: printf(" (Touch)"); break;
                case 0x42: printf(" (Tip Switch)"); break;
                case 0x47: printf(" (Touch Valid/Confidence)"); break;
                case 0x48: printf(" (Contact Width)"); break;
                case 0x49: printf(" (Contact Height)"); break;
                case 0x51: printf(" (Contact ID)"); break;
                case 0x53: printf(" (Device Index)"); break;
                case 0x54: printf(" (Contact Count)"); break;
                case 0x55: printf(" (Contact Count Maximum)"); break;
                case 0x56: printf(" (Scan Time)"); break;
                default: break;
            }
            printf("\n");
        }
    } else if (page == 0x01) { /* Generic Desktop page */
        if (usage == 0x30 || usage == 0x31) { /* X, Y */
            if (g_eventCount <= 30 || g_eventCount % 50 == 0) {
                printf("  [POS] %s=%ld\n", usage == 0x30 ? "X" : "Y", intVal);
            }
        }
    }
}

/* Device matching callback */
static void deviceMatchedCallback(void *context, IOReturn result, void *sender,
                                    IOHIDDeviceRef device) {
    CFStringRef product = IOHIDDeviceGetProperty(device, CFSTR(kIOHIDProductKey));
    CFNumberRef vendorID = IOHIDDeviceGetProperty(device, CFSTR(kIOHIDVendorIDKey));
    CFNumberRef productID = IOHIDDeviceGetProperty(device, CFSTR(kIOHIDProductIDKey));
    CFNumberRef usagePage = IOHIDDeviceGetProperty(device, CFSTR(kIOHIDPrimaryUsagePageKey));
    CFNumberRef usage = IOHIDDeviceGetProperty(device, CFSTR(kIOHIDPrimaryUsageKey));

    int vid = 0, pid = 0, upage = 0, usg = 0;
    if (vendorID) CFNumberGetValue(vendorID, kCFNumberIntType, &vid);
    if (productID) CFNumberGetValue(productID, kCFNumberIntType, &pid);
    if (usagePage) CFNumberGetValue(usagePage, kCFNumberIntType, &upage);
    if (usage) CFNumberGetValue(usage, kCFNumberIntType, &usg);

    printf("[+] Device matched: %s (VID=0x%04x PID=0x%04x page=0x%x usage=0x%x)\n",
           product ? [(__bridge NSString *)product UTF8String] : "(null)",
           vid, pid, upage, usg);

    /* Register for input reports from this device */
    IOHIDDeviceRegisterInputReportCallback(device, NULL, 0,
                                            inputReportCallback, NULL);

    /* Register value callback */
    IOHIDDeviceRegisterInputValueCallback(device, valueCallback, NULL);

    /* Get max input report size */
    CFNumberRef maxSize = IOHIDDeviceGetProperty(device,
        CFSTR(kIOHIDMaxInputReportSizeKey));
    int msize = 0;
    if (maxSize) CFNumberGetValue(maxSize, kCFNumberIntType, &msize);
    printf("    MaxInputReport: %d bytes\n", msize);

    /* Allocate report buffer */
    if (msize > 0) {
        uint8_t *buf = calloc(1, msize);
        IOHIDDeviceRegisterInputReportCallback(device, buf, msize,
                                                inputReportCallback, NULL);
    }

    /* Get all elements */
    CFArrayRef elements = IOHIDDeviceCopyMatchingElements(device, NULL, 0);
    if (elements) {
        CFIndex count = CFArrayGetCount(elements);
        printf("    Elements: %ld\n", count);

        /* Count by usage page */
        int digitizerCount = 0, genericCount = 0, otherCount = 0;
        for (CFIndex i = 0; i < count; i++) {
            IOHIDElementRef elem = (IOHIDElementRef)CFArrayGetValueAtIndex(elements, i);
            uint32_t page = IOHIDElementGetUsagePage(elem);
            if (page == 0x0D) digitizerCount++;
            else if (page == 0x01) genericCount++;
            else otherCount++;
        }
        printf("    Digitizer elements: %d\n", digitizerCount);
        printf("    Generic Desktop: %d\n", genericCount);
        printf("    Other: %d\n", otherCount);

        /* Show digitizer elements in detail */
        for (CFIndex i = 0; i < count; i++) {
            IOHIDElementRef elem = (IOHIDElementRef)CFArrayGetValueAtIndex(elements, i);
            uint32_t page = IOHIDElementGetUsagePage(elem);
            uint32_t usage = IOHIDElementGetUsage(elem);
            if (page == 0x0D) {
                CFIndex min = IOHIDElementGetLogicalMin(elem);
                CFIndex max = IOHIDElementGetLogicalMax(elem);
                uint32_t reportSize = IOHIDElementGetReportSize(elem);
                printf("    Dig[0x%02x]: min=%ld max=%ld bits=%u\n",
                       usage, min, max, reportSize);
            }
        }

        CFRelease(elements);
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MTP HID Monitor ===\n");
        printf("Phase 22.2 — IOHIDManager Touch Monitoring\n\n");

        /* Create HID manager */
        IOHIDManagerRef manager = IOHIDManagerCreate(kCFAllocatorDefault,
            kIOHIDOptionsTypeNone);
        if (!manager) {
            printf("[-] IOHIDManagerCreate failed\n");
            return 1;
        }

        /* Match trackpad/multitouch devices */
        /* Digitizer usage page = 0x0D, usage = 0x04 (Touch Screen) or 0x05 (Touch Pad) */
        NSDictionary *trackpadMatch = @{
            @(kIOHIDDeviceUsagePageKey): @(0x0D), /* Digitizer */
            @(kIOHIDDeviceUsageKey): @(0x05),     /* Touch Pad */
        };

        NSDictionary *touchScreenMatch = @{
            @(kIOHIDDeviceUsagePageKey): @(0x0D),
            @(kIOHIDDeviceUsageKey): @(0x04),     /* Touch Screen */
        };

        NSDictionary *digitizerMatch = @{
            @(kIOHIDDeviceUsagePageKey): @(0x0D),
        };

        /* Try matching all digitizer devices */
        NSArray *matchArray = @[trackpadMatch, touchScreenMatch, digitizerMatch];
        IOHIDManagerSetDeviceMatchingMultiple(manager,
            (__bridge CFArrayRef)matchArray);

        /* Register callbacks */
        IOHIDManagerRegisterDeviceMatchingCallback(manager,
            deviceMatchedCallback, NULL);

        /* Open manager */
        IOReturn ret = IOHIDManagerOpen(manager, kIOHIDOptionsTypeNone);
        printf("IOHIDManagerOpen: 0x%x (%s)\n",
               ret, ret == kIOReturnSuccess ? "SUCCESS" : "FAILED");

        if (ret != kIOReturnSuccess) {
            printf("  Trying with seize option...\n");
            ret = IOHIDManagerOpen(manager, kIOHIDOptionsTypeSeizeDevice);
            printf("  IOHIDManagerOpen(seize): 0x%x\n", ret);
        }

        /* Schedule on run loop */
        IOHIDManagerScheduleWithRunLoop(manager,
            CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);

        /* Also map IOKit shared memory for correlation */
        CFMutableDictionaryRef ioMatch = IOServiceMatching("AppleMultitouchDevice");
        io_service_t ioSvc = IOServiceGetMatchingService(kIOMainPortDefault, ioMatch);
        io_connect_t ioConn = 0;
        uint8_t *shmMem = NULL;
        mach_vm_address_t shmAddr = 0;
        mach_vm_size_t shmSize = 0;
        uint8_t *snapshot = NULL;

        if (ioSvc) {
            kern_return_t kr = IOServiceOpen(ioSvc, mach_task_self(), 0, &ioConn);
            IOObjectRelease(ioSvc);
            if (kr == KERN_SUCCESS) {
                kr = IOConnectMapMemory64(ioConn, 0, mach_task_self(),
                    &shmAddr, &shmSize, kIOMapAnywhere);
                if (kr == KERN_SUCCESS) {
                    shmMem = (uint8_t *)shmAddr;
                    snapshot = malloc(shmSize);
                    memcpy(snapshot, shmMem, shmSize);
                    printf("\n[+] IOKit shared memory: %llu bytes\n", shmSize);
                }
            }
        }

        /* Run for 15 seconds */
        printf("\n>>> TOUCH THE TRACKPAD NOW (15 seconds) <<<\n\n");

        int shmChanges = 0;
        CFAbsoluteTime start = CFAbsoluteTimeGetCurrent();

        while (CFAbsoluteTimeGetCurrent() - start < 15.0) {
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);

            /* Check shared memory */
            if (shmMem && snapshot) {
                int changes = 0;
                for (int i = 0; i < (int)shmSize; i++) {
                    if (shmMem[i] != snapshot[i]) changes++;
                }
                if (changes > 0) {
                    shmChanges++;
                    if (shmChanges <= 5)
                        printf("  [SHM] %d bytes changed\n", changes);
                    memcpy(snapshot, shmMem, shmSize);
                }
            }
        }

        /* Summary */
        printf("\n--- Summary ---\n");
        printf("  Total HID events: %d\n", g_eventCount);
        printf("  Touch-specific events: %d\n", g_touchEvents);
        printf("  Shared memory changes: %d\n", shmChanges);

        if (g_touchEvents > 0) {
            printf("\n  [!!!] Touch data received via IOHIDManager WITHOUT TCC!\n");
            printf("  Finger positions, pressure, and contact data accessible.\n");
        } else if (g_eventCount > 0) {
            printf("\n  [+] HID events received but no touch-specific data\n");
        } else {
            printf("\n  [-] No HID events received\n");
            printf("  IOHIDManager may require Input Monitoring TCC permission\n");
        }

        /* Cleanup */
        IOHIDManagerClose(manager, kIOHIDOptionsTypeNone);
        CFRelease(manager);
        if (shmMem) {
            IOConnectUnmapMemory64(ioConn, 0, mach_task_self(), shmAddr);
            free(snapshot);
        }
        if (ioConn) IOServiceClose(ioConn);

        printf("\n=== Complete ===\n");
    }
    return 0;
}
