/*
 * XDCIEnable2 - Direct memory patch to enable XDCI on MacBook Neo
 *
 * Instead of patching the device tree (which the XDCI already cached),
 * this kext finds the running AppleUSBXDCIARM instance and:
 * 1. Clears the cached disable flag at object offset 0x1dc
 * 2. Calls registerService() to trigger re-matching
 *
 * This is a runtime memory patch — use at your own risk.
 */

#include <mach/mach_types.h>
#include <sys/systm.h>
#include <libkern/libkern.h>

static bool str_contains(const char *haystack, const char *needle) {
    if (!haystack || !needle) return false;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p; p++) {
        if (strncmp(p, needle, nlen) == 0) return true;
    }
    return false;
}
#include <IOKit/IOLib.h>
#include <IOKit/IORegistryEntry.h>
#include <IOKit/IODeviceTreeSupport.h>
#include <IOKit/IOService.h>

/* Forward declarations */
kern_return_t XDCIEnable2_start(kmod_info_t *ki, void *d);
kern_return_t XDCIEnable2_stop(kmod_info_t *ki, void *d);

KMOD_EXPLICIT_DECL(com.research.XDCIEnable, "1.0", XDCIEnable2_start, XDCIEnable2_stop)
__private_extern__ int _kext_apple_cc = __APPLE_CC__;

/*
 * The XDCI driver stores the usb-device-disable flag as a uint32 at
 * offset 0x1dc in its instance. We found this from:
 *   +0x160: LDR w8, [x19, #0x1dc]  — x19 = this pointer
 *   +0x164: TBZ x8, #0             — branch if bit 0 clear
 *
 * We'll scan a range of offsets in case the exact offset varies.
 */
#define DISABLE_FLAG_OFFSET     0x1dc
#define SCAN_RANGE              0x20    /* check +/- 32 bytes */

static bool patch_xdci_instance(void)
{
    OSDictionary *match;
    OSIterator *iter;
    IOService *service;
    bool found = false;

    /* Find all IOService instances — look for the XDCI nub/provider
     * The XDCI driver itself may not register as a service if matching
     * was disabled. Look for its provider instead. */

    /* First, try to find the XDCI ARM driver directly */
    match = IOService::serviceMatching("AppleUSBXDCIARM");
    if (match) {
        iter = IOService::getMatchingServices(match);
        if (iter) {
            while ((service = OSDynamicCast(IOService, iter->getNextObject())) != NULL) {
                printf("XDCIEnable2: found AppleUSBXDCIARM instance at %p\n", service);
                found = true;

                /* Read the current value at offset 0x1dc */
                uint8_t *obj = (uint8_t *)service;
                uint32_t *flagPtr = (uint32_t *)(obj + DISABLE_FLAG_OFFSET);
                printf("XDCIEnable2: value at offset 0x1dc = 0x%08x\n", *flagPtr);

                /* Scan nearby offsets to find the flag */
                for (int off = DISABLE_FLAG_OFFSET - SCAN_RANGE;
                     off <= (int)(DISABLE_FLAG_OFFSET + SCAN_RANGE);
                     off += 4) {
                    if (off < 0x100) continue; /* skip vtable/base class area */
                    uint32_t *p = (uint32_t *)(obj + off);
                    if (*p == 1) {
                        printf("XDCIEnable2: candidate disable flag at offset 0x%x = 1\n", off);
                    }
                }

                /* Clear the disable flag */
                if (*flagPtr & 1) {
                    printf("XDCIEnable2: clearing disable flag at offset 0x1dc\n");
                    *flagPtr = *flagPtr & ~1;
                    printf("XDCIEnable2: new value = 0x%08x\n", *flagPtr);
                }

                /* Also patch the device tree for good measure */
                const IORegistryPlane *dtPlane = IORegistryEntry::getPlane("IODeviceTree");
                if (dtPlane) {
                    IORegistryIterator *dtIter = IORegistryIterator::iterateOver(
                        dtPlane, kIORegistryIterateRecursively);
                    if (dtIter) {
                        IORegistryEntry *dtEntry;
                        while ((dtEntry = dtIter->getNextObject()) != NULL) {
                            OSObject *prop = dtEntry->getProperty("usb-device-disable");
                            if (prop) {
                                uint32_t zero = 0;
                                OSData *zeroData = OSData::withBytes(&zero, sizeof(zero));
                                if (zeroData) {
                                    dtEntry->setProperty("usb-device-disable", zeroData);
                                    printf("XDCIEnable2: patched device tree usb-device-disable to 0\n");
                                    zeroData->release();
                                }
                                break;
                            }
                        }
                        dtIter->release();
                    }
                }

                /* Now try to trigger re-matching */
                printf("XDCIEnable2: calling registerService on XDCI\n");
                service->registerService(kIOServiceAsynchronous);
            }
            iter->release();
        } else {
            printf("XDCIEnable2: AppleUSBXDCIARM not found as matching service\n");
        }
    }

    if (!found) {
        /* The XDCI may not be registered as a matchable service.
         * Walk the IOService plane looking for it by class name. */
        printf("XDCIEnable2: scanning IOService plane for XDCI instances...\n");

        IORegistryIterator *svcIter = IORegistryIterator::iterateOver(
            gIOServicePlane, kIORegistryIterateRecursively);
        if (svcIter) {
            IORegistryEntry *entry;
            while ((entry = svcIter->getNextObject()) != NULL) {
                const char *name = entry->getName();
                const OSMetaClass *mc = entry->getMetaClass();
                const char *className = mc ? mc->getClassName() : "unknown";

                if (str_contains(className, "XDCI") || str_contains(className, "xdci") ||
                    (name && str_contains(name, "XDCI"))) {
                    printf("XDCIEnable2: found IOService entry: name='%s' class='%s' at %p\n",
                        name ? name : "(null)", className, entry);

                    IOService *svc = OSDynamicCast(IOService, entry);
                    if (svc) {
                        found = true;
                        uint8_t *obj = (uint8_t *)svc;

                        /* Scan for the flag */
                        printf("XDCIEnable2: scanning object for disable flags...\n");
                        for (int off = 0x100; off < 0x300; off += 4) {
                            uint32_t *p = (uint32_t *)(obj + off);
                            if (*p == 1) {
                                printf("XDCIEnable2: value=1 at offset 0x%x\n", off);
                            }
                        }

                        /* Patch at known offset */
                        uint32_t *flagPtr = (uint32_t *)(obj + DISABLE_FLAG_OFFSET);
                        printf("XDCIEnable2: offset 0x1dc = 0x%08x\n", *flagPtr);
                        if (*flagPtr & 1) {
                            *flagPtr = *flagPtr & ~1;
                            printf("XDCIEnable2: PATCHED offset 0x1dc to 0x%08x\n", *flagPtr);
                        }

                        printf("XDCIEnable2: calling registerService()\n");
                        svc->registerService(kIOServiceAsynchronous);
                    }
                }
            }
            svcIter->release();
        }
    }

    return found;
}

kern_return_t XDCIEnable2_start(kmod_info_t *ki, void *d)
{
    printf("XDCIEnable2: loading — direct XDCI memory patch for T8140\n");

    bool ok = patch_xdci_instance();
    if (!ok) {
        printf("XDCIEnable2: WARNING — could not find XDCI instance to patch\n");
    }

    printf("XDCIEnable2: done\n");
    return KERN_SUCCESS;
}

kern_return_t XDCIEnable2_stop(kmod_info_t *ki, void *d)
{
    printf("XDCIEnable2: unloading\n");
    return KERN_SUCCESS;
}
