#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach_error.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

static void try_open(const char *className, const char *matchKey) {
    io_service_t service = IOServiceGetMatchingService(
        kIOMainPortDefault,
        IOServiceMatching(className));

    if (service == IO_OBJECT_NULL) {
        printf("[%s] No service found via IOServiceMatching\n", className);
        return;
    }

    printf("[%s] Service found: 0x%x\n", className, service);

    for (uint32_t type = 0; type <= 3; type++) {
        io_connect_t conn = IO_OBJECT_NULL;
        kern_return_t kr = IOServiceOpen(service, mach_task_self(), type, &conn);
        printf("  IOServiceOpen(type=%u): kr=0x%x (%s)", type, kr,
               mach_error_string(kr));
        if (kr == KERN_SUCCESS) {
            printf(" -> conn=0x%x", conn);
            IOServiceClose(conn);
        }
        printf("\n");
    }
    IOObjectRelease(service);
}

static void try_open_nameMatch(const char *name) {
    CFMutableDictionaryRef match = IOServiceNameMatching(name);
    io_service_t service = IOServiceGetMatchingService(kIOMainPortDefault, match);

    if (service == IO_OBJECT_NULL) {
        printf("[name=%s] No service found via IOServiceNameMatching\n", name);
        return;
    }

    printf("[name=%s] Service found: 0x%x\n", name, service);

    for (uint32_t type = 0; type <= 3; type++) {
        io_connect_t conn = IO_OBJECT_NULL;
        kern_return_t kr = IOServiceOpen(service, mach_task_self(), type, &conn);
        printf("  IOServiceOpen(type=%u): kr=0x%x (%s)", type, kr,
               mach_error_string(kr));
        if (kr == KERN_SUCCESS) {
            printf(" -> conn=0x%x", conn);
            IOServiceClose(conn);
        }
        printf("\n");
    }
    IOObjectRelease(service);
}

static void enumerate_ane_userservices(void) {
    printf("\n=== Searching for IOUserService with ANE in IOUserClass ===\n");

    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(
        kIOMainPortDefault,
        IOServiceMatching("IOUserService"),
        &iter);

    if (kr != KERN_SUCCESS) {
        printf("IOServiceGetMatchingServices(IOUserService): kr=0x%x\n", kr);
        return;
    }

    io_service_t svc;
    int count = 0;
    while ((svc = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        CFStringRef cls = IORegistryEntryCreateCFProperty(
            svc, CFSTR("IOUserClass"), kCFAllocatorDefault, 0);
        if (cls) {
            char buf[256];
            CFStringGetCString(cls, buf, sizeof(buf), kCFStringEncodingUTF8);
            // Check if "ANE" or "ane" appears in the class name
            if (strcasestr(buf, "ane") || strcasestr(buf, "neural")) {
                printf("  Found IOUserService with IOUserClass=%s (svc=0x%x)\n", buf, svc);
                count++;
                // Try opening it
                for (uint32_t type = 0; type <= 3; type++) {
                    io_connect_t conn = IO_OBJECT_NULL;
                    kern_return_t kr2 = IOServiceOpen(svc, mach_task_self(), type, &conn);
                    printf("    IOServiceOpen(type=%u): kr=0x%x (%s)", type, kr2,
                           mach_error_string(kr2));
                    if (kr2 == KERN_SUCCESS) {
                        printf(" -> conn=0x%x", conn);
                        IOServiceClose(conn);
                    }
                    printf("\n");
                }
            }
            CFRelease(cls);
        }
        IOObjectRelease(svc);
    }
    IOObjectRelease(iter);
    printf("  Total ANE-related IOUserServices: %d\n", count);
}

static void enumerate_all_ane_services(void) {
    printf("\n=== Enumerating ALL services matching 'ANE' in class name ===\n");

    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(
        kIOMainPortDefault,
        IOServiceMatching("IOService"),
        &iter);

    if (kr != KERN_SUCCESS) {
        printf("IOServiceGetMatchingServices(IOService): kr=0x%x\n", kr);
        return;
    }

    io_service_t svc;
    int count = 0;
    while ((svc = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        io_name_t className;
        IOObjectGetClass(svc, className);
        if (strcasestr(className, "ane") || strcasestr(className, "neural")) {
            io_name_t name;
            IORegistryEntryGetName(svc, name);
            printf("  class=%s name=%s (svc=0x%x)\n", className, name, svc);
            count++;
        }
        IOObjectRelease(svc);
    }
    IOObjectRelease(iter);
    printf("  Total ANE-related IOServices: %d\n", count);
}

int main(void) {
    printf("=== ANE IOKit Probe Tool ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    // Try matching specific service classes
    const char *classes[] = {
        "AppleH16ANEInterface",
        "H11ANEIn",
        "H11ANEInUserClient",
        "H11ANEInDirectPathClient",
        "H1xANELoadBalancer",
        "H1xANELoadBalancerClient",
        "H1xANELoadBalancerDirectPathClient",
        "ANEClientHints",
        "ANEClientHintsUserClient",
        "ANEPrivilegedVMAccessUserClient",
        "AppleVirtIONeuralEngineDeviceUserClient",
        NULL
    };

    for (int i = 0; classes[i]; i++) {
        try_open(classes[i], classes[i]);
        printf("\n");
    }

    // Try name matching
    printf("=== Name-based matching ===\n");
    try_open_nameMatch("ane");
    printf("\n");
    try_open_nameMatch("H11ANE");
    printf("\n");
    try_open_nameMatch("ANEDriverRoot");
    printf("\n");

    // Enumerate IOUserServices with ANE
    enumerate_ane_userservices();

    // Enumerate all ANE-related IOServices
    enumerate_all_ane_services();

    return 0;
}
