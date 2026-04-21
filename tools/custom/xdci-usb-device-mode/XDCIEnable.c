/*
 * XDCIEnable - Kext to enable USB device mode on MacBook Neo (A18 Pro)
 *
 * Patches the usb-device-disable property in the IODeviceTree
 * from 1 to 0, then triggers re-probing of the XDCI driver.
 *
 * Security research tool for kernel debugging setup.
 */

#include <mach/mach_types.h>
#include <sys/systm.h>
#include <libkern/libkern.h>
#include <IOKit/IOLib.h>
#include <IOKit/IORegistryEntry.h>
#include <IOKit/IOService.h>
#include <IOKit/IOCatalogue.h>
#include <libkern/OSKextLib.h>

/* Forward declarations */
kern_return_t XDCIEnable_start(kmod_info_t *ki, void *d);
kern_return_t XDCIEnable_stop(kmod_info_t *ki, void *d);

KMOD_EXPLICIT_DECL(com.research.XDCIEnable, "1.0", XDCIEnable_start, XDCIEnable_stop)
__private_extern__ int _kext_apple_cc = __APPLE_CC__;

static bool patch_device_tree(void)
{
    IORegistryEntry *entry;
    OSData *data;
    bool patched = false;

    /*
     * Find the usb-drd node in the device tree.
     * Walk the IODeviceTree plane looking for a node with
     * the "usb-device-disable" property.
     */
    IORegistryIterator *iter = IORegistryIterator::iterateOver(
        gIODTPlane, kIORegistryIterateRecursively);

    if (!iter) {
        printf("XDCIEnable: failed to create device tree iterator\n");
        return false;
    }

    while ((entry = iter->getNextObject()) != NULL) {
        const char *name = entry->getName();
        OSObject *prop = entry->getProperty("usb-device-disable");

        if (prop) {
            printf("XDCIEnable: found usb-device-disable on node '%s'\n", name);

            data = OSDynamicCast(OSData, prop);
            if (data && data->getLength() >= 4) {
                const uint32_t *val = (const uint32_t *)data->getBytesNoCopy();
                printf("XDCIEnable: current value = 0x%08x\n", *val);

                if (*val != 0) {
                    /* Create new data with value 0 */
                    uint32_t newval = 0;
                    OSData *newdata = OSData::withBytes(&newval, sizeof(newval));
                    if (newdata) {
                        if (entry->setProperty("usb-device-disable", newdata)) {
                            printf("XDCIEnable: patched usb-device-disable to 0\n");
                            patched = true;
                        } else {
                            printf("XDCIEnable: setProperty failed\n");
                        }
                        newdata->release();
                    }
                } else {
                    printf("XDCIEnable: already disabled (value=0)\n");
                    patched = true;
                }
            }

            /* Also check for usb-restore-disable */
            OSObject *restoreProp = entry->getProperty("usb-restore-disable");
            if (restoreProp) {
                OSData *restoreData = OSDynamicCast(OSData, restoreProp);
                if (restoreData && restoreData->getLength() >= 4) {
                    const uint32_t *rval = (const uint32_t *)restoreData->getBytesNoCopy();
                    printf("XDCIEnable: usb-restore-disable = 0x%08x\n", *rval);
                    if (*rval != 0) {
                        uint32_t zero = 0;
                        OSData *zeroData = OSData::withBytes(&zero, sizeof(zero));
                        if (zeroData) {
                            entry->setProperty("usb-restore-disable", zeroData);
                            printf("XDCIEnable: patched usb-restore-disable to 0\n");
                            zeroData->release();
                        }
                    }
                }
            }

            /* Print all USB-related properties on this node for debugging */
            OSIterator *propIter = entry->getPropertyIterator();
            if (propIter) {
                OSSymbol *key;
                while ((key = OSDynamicCast(OSSymbol, propIter->getNextObject())) != NULL) {
                    const char *keyStr = key->getCStringNoCopy();
                    if (keyStr && (strstr(keyStr, "usb") || strstr(keyStr, "USB") ||
                                   strstr(keyStr, "device") || strstr(keyStr, "drd"))) {
                        printf("XDCIEnable:   property: %s\n", keyStr);
                    }
                }
                propIter->release();
            }
            break;
        }
    }
    iter->release();

    return patched;
}

static void trigger_xdci_reprobe(void)
{
    printf("XDCIEnable: attempting to trigger XDCI re-probe\n");

    /*
     * Try to find the XDCI service and terminate it so it re-probes.
     * When it re-probes, it will re-read usb-device-disable (now 0)
     * and enable device matching.
     */

    /* First try to terminate the existing XDCI driver */
    OSDictionary *match = IOService::serviceMatching("AppleUSBXDCIARM");
    if (match) {
        OSIterator *iter = IOService::getMatchingServices(match);
        if (iter) {
            IOService *service;
            while ((service = OSDynamicCast(IOService, iter->getNextObject())) != NULL) {
                printf("XDCIEnable: found XDCI service, requesting termination\n");
                service->terminate(kIOServiceRequired);
            }
            iter->release();
        } else {
            printf("XDCIEnable: no XDCI service found (expected - it didn't fully start)\n");
        }
        /* match is consumed by getMatchingServices */
    }

    /* Also try the base class */
    match = IOService::serviceMatching("AppleUSBXDCI");
    if (match) {
        OSIterator *iter = IOService::getMatchingServices(match);
        if (iter) {
            IOService *service;
            while ((service = OSDynamicCast(IOService, iter->getNextObject())) != NULL) {
                printf("XDCIEnable: found AppleUSBXDCI service, requesting termination\n");
                service->terminate(kIOServiceRequired);
            }
            iter->release();
        }
    }

    /*
     * Now try to trigger a re-scan of the usb-drd node.
     * Find the usb-drd provider and request re-matching.
     */
    IORegistryIterator *dtIter = IORegistryIterator::iterateOver(
        gIODTPlane, kIORegistryIterateRecursively);
    if (dtIter) {
        IORegistryEntry *entry;
        while ((entry = dtIter->getNextObject()) != NULL) {
            const char *name = entry->getName();
            if (name && strcmp(name, "usb-drd") == 0) {
                IOService *svc = OSDynamicCast(IOService, entry);
                if (svc) {
                    printf("XDCIEnable: found usb-drd as IOService, requesting re-match\n");

                    /* Try to register the service again to trigger matching */
                    OSDictionary *propTable = svc->dictionaryWithProperties();
                    if (propTable) {
                        /* Update the usb-device-disable in the property table too */
                        uint32_t zero = 0;
                        OSData *zeroData = OSData::withBytes(&zero, sizeof(zero));
                        if (zeroData) {
                            propTable->setObject("usb-device-disable", zeroData);
                            zeroData->release();
                        }
                        propTable->release();
                    }

                    /* Request re-matching by registering service */
                    svc->registerService(kIOServiceAsynchronous);
                    printf("XDCIEnable: registered usb-drd for re-matching\n");
                } else {
                    printf("XDCIEnable: usb-drd is not an IOService (is IORegistryEntry)\n");
                }
                break;
            }
        }
        dtIter->release();
    }

    /*
     * As a last resort, try to reload the XDCI kext.
     * This will cause it to re-probe and re-read the
     * (now patched) device tree property.
     */
    printf("XDCIEnable: requesting XDCI kext reload\n");
    kern_return_t kr;
    kr = OSKextRetainKextWithLoadTag(
        OSKextGetCurrentLoadTag());
    /* Can't easily unload/reload from within a kext,
     * but the re-registration above should trigger re-matching */
}

kern_return_t XDCIEnable_start(kmod_info_t *ki, void *d)
{
    printf("XDCIEnable: loading - USB device mode enabler for T8140\n");

    /* Step 1: Patch the device tree */
    bool patched = patch_device_tree();
    if (!patched) {
        printf("XDCIEnable: failed to patch device tree\n");
        printf("XDCIEnable: usb-device-disable property not found or already cleared\n");
    }

    /* Verify the patch */
    IORegistryIterator *iter = IORegistryIterator::iterateOver(
        gIODTPlane, kIORegistryIterateRecursively);
    if (iter) {
        IORegistryEntry *entry;
        while ((entry = iter->getNextObject()) != NULL) {
            OSObject *prop = entry->getProperty("usb-device-disable");
            if (prop) {
                OSData *data = OSDynamicCast(OSData, prop);
                if (data && data->getLength() >= 4) {
                    const uint32_t *val = (const uint32_t *)data->getBytesNoCopy();
                    printf("XDCIEnable: verify: usb-device-disable = 0x%08x\n", *val);
                }
                break;
            }
        }
        iter->release();
    }

    /* Step 2: Trigger XDCI re-probe */
    if (patched) {
        trigger_xdci_reprobe();
    }

    printf("XDCIEnable: done\n");
    return KERN_SUCCESS;
}

kern_return_t XDCIEnable_stop(kmod_info_t *ki, void *d)
{
    printf("XDCIEnable: unloading\n");
    /* Note: we don't restore usb-device-disable on unload
     * because the XDCI may be actively in use */
    return KERN_SUCCESS;
}
