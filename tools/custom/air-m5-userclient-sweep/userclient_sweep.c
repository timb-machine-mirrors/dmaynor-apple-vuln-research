/*
 * userclient_sweep.c — Comprehensive IOKit UserClient access probe for M5
 *
 * Enumerates ALL IOKit services with UserClient classes, attempts IOServiceOpen
 * from unprivileged userspace (types 0-3), and for successfully opened services,
 * probes external method selectors 0-31.
 *
 * Usage: ./userclient_sweep [--selectors] [--class ClassName]
 *   --selectors: Also probe external method selectors on opened services
 *   --class:     Only test the specified IOClass
 *
 * Build: clang -o userclient_sweep userclient_sweep.c -framework IOKit -framework CoreFoundation
 */

#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach.h>

#define MAX_TYPES 4
#define MAX_SELECTORS 32

static const char *ioreturn_name(kern_return_t kr) {
    switch (kr) {
        case KERN_SUCCESS:           return "SUCCESS";
        case 0xe00002bc:             return "kIOReturnError";
        case 0xe00002bd:             return "kIOReturnNoMemory";
        case 0xe00002be:             return "kIOReturnNoResources";
        case 0xe00002c1:             return "kIOReturnNotPrivileged";
        case 0xe00002c5:             return "kIOReturnExclusiveAccess";
        case 0xe00002c7:             return "kIOReturnBadArgument";
        case 0xe00002cd:             return "kIOReturnUnsupported";
        case 0xe00002d2:             return "kIOReturnNotFound";
        case 0xe00002e2:             return "kIOReturnNotPermitted";
        case 0xe00002f0:             return "kIOReturnInternalError";
        default:                     return "UNKNOWN";
    }
}

typedef struct {
    char class_name[256];
    int  type;
    kern_return_t open_result;
    int  selectors_tested;
    int  selectors_succeeded;
    kern_return_t selector_results[MAX_SELECTORS];
} probe_result_t;

static int probe_selectors(io_connect_t conn, probe_result_t *result) {
    int succeeded = 0;
    for (uint32_t sel = 0; sel < MAX_SELECTORS; sel++) {
        uint64_t output[4] = {0};
        uint32_t outputCnt = 4;
        kern_return_t kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, output, &outputCnt);
        result->selector_results[sel] = kr;
        if (kr == KERN_SUCCESS) succeeded++;
    }
    result->selectors_tested = MAX_SELECTORS;
    result->selectors_succeeded = succeeded;
    return succeeded;
}

int main(int argc, char **argv) {
    int do_selectors = 0;
    const char *filter_class = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--selectors") == 0) do_selectors = 1;
        else if (strcmp(argv[i], "--class") == 0 && i + 1 < argc) filter_class = argv[++i];
    }

    printf("=== M5 IOKit UserClient Comprehensive Sweep ===\n");
    printf("UID: %d, EUID: %d\n", getuid(), geteuid());
    printf("Selector probing: %s\n\n", do_selectors ? "ENABLED" : "DISABLED");

    /* Get the master port */
    mach_port_t masterPort;
    kern_return_t kr = IOMainPort(kIOMainPortDefault, &masterPort);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "IOMainPort failed: 0x%x\n", kr);
        return 1;
    }

    /* Enumerate all IOService instances */
    CFMutableDictionaryRef matchDict = IOServiceMatching("IOService");
    io_iterator_t iter;
    kr = IOServiceGetMatchingServices(masterPort, matchDict, &iter);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "IOServiceGetMatchingServices failed: 0x%x\n", kr);
        return 1;
    }

    /* Collect unique class names that have UserClient classes */
    int total_services = 0;
    int services_with_uc = 0;
    int total_opened = 0;
    int total_denied = 0;

    /* Track already-tested classes to avoid duplicates */
    char tested_classes[2048][256];
    int tested_count = 0;

    /* Results storage */
    probe_result_t results[2048];
    int result_count = 0;

    io_service_t service;
    while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        total_services++;

        /* Get the IOClass name */
        io_name_t className;
        IOObjectGetClass(service, className);

        /* Check if this class has a UserClientClass property */
        CFTypeRef ucClassRef = IORegistryEntryCreateCFProperty(service,
            CFSTR("IOUserClientClass"), kCFAllocatorDefault, 0);
        if (!ucClassRef) {
            IOObjectRelease(service);
            continue;
        }
        services_with_uc++;

        char ucClassName[256] = {0};
        if (CFGetTypeID(ucClassRef) == CFStringGetTypeID()) {
            CFStringGetCString(ucClassRef, ucClassName, sizeof(ucClassName), kCFStringEncodingUTF8);
        }
        CFRelease(ucClassRef);

        /* Skip if already tested this class */
        int already_tested = 0;
        char class_key[512];
        snprintf(class_key, sizeof(class_key), "%s|%s", className, ucClassName);
        for (int i = 0; i < tested_count; i++) {
            if (strcmp(tested_classes[i], class_key) == 0) {
                already_tested = 1;
                break;
            }
        }
        if (already_tested) {
            IOObjectRelease(service);
            continue;
        }
        if (tested_count < 2048) {
            strncpy(tested_classes[tested_count++], class_key, 255);
        }

        /* Apply filter if specified */
        if (filter_class && strcmp(className, filter_class) != 0) {
            IOObjectRelease(service);
            continue;
        }

        /* Try IOServiceOpen with types 0-3 */
        for (int type = 0; type < MAX_TYPES; type++) {
            io_connect_t conn = IO_OBJECT_NULL;
            kr = IOServiceOpen(service, mach_task_self(), type, &conn);

            probe_result_t *r = &results[result_count];
            strncpy(r->class_name, className, 255);
            r->type = type;
            r->open_result = kr;
            r->selectors_tested = 0;
            r->selectors_succeeded = 0;

            if (kr == KERN_SUCCESS && conn != IO_OBJECT_NULL) {
                total_opened++;
                printf("[OPEN] %s (UC: %s) type=%d → SUCCESS\n", className, ucClassName, type);

                if (do_selectors) {
                    int succ = probe_selectors(conn, r);
                    printf("       Selectors: %d/%d succeeded\n", succ, MAX_SELECTORS);
                    for (int s = 0; s < MAX_SELECTORS; s++) {
                        if (r->selector_results[s] != 0xe00002cd /* Unsupported */ &&
                            r->selector_results[s] != 0xe00002c7 /* BadArgument */) {
                            printf("         sel %2d: 0x%08x (%s)\n", s,
                                r->selector_results[s], ioreturn_name(r->selector_results[s]));
                        }
                    }
                }

                IOServiceClose(conn);
            } else {
                total_denied++;
                /* Only print non-SUCCESS results for type 0, or interesting results for other types */
                if (type == 0) {
                    printf("[DENY] %s (UC: %s) type=%d → 0x%08x (%s)\n",
                        className, ucClassName, type, kr, ioreturn_name(kr));
                } else if (kr != results[result_count - 1].open_result) {
                    /* Different error than previous type — interesting */
                    printf("[DENY] %s type=%d → 0x%08x (%s) [DIFFERS from type %d]\n",
                        className, type, kr, ioreturn_name(kr), type - 1);
                }
            }

            result_count++;
            if (result_count >= 2048) break;
        }

        IOObjectRelease(service);
        if (result_count >= 2048) break;
    }
    IOObjectRelease(iter);

    /* Summary */
    printf("\n=== SUMMARY ===\n");
    printf("Total IOService nodes: %d\n", total_services);
    printf("Services with UserClientClass: %d\n", services_with_uc);
    printf("Unique class|UC pairs tested: %d\n", tested_count);
    printf("IOServiceOpen attempts: %d\n", result_count);
    printf("Successful opens: %d\n", total_opened);
    printf("Denied opens: %d\n", total_denied);

    /* Print opened services summary */
    printf("\n=== OPENED SERVICES (unprivileged) ===\n");
    for (int i = 0; i < result_count; i++) {
        if (results[i].open_result == KERN_SUCCESS) {
            printf("  %s type=%d", results[i].class_name, results[i].type);
            if (results[i].selectors_tested > 0) {
                printf(" [%d/%d selectors]", results[i].selectors_succeeded, results[i].selectors_tested);
            }
            printf("\n");
        }
    }

    /* Print interesting denials (ExclusiveAccess, different per type) */
    printf("\n=== INTERESTING DENIALS ===\n");
    for (int i = 0; i < result_count; i++) {
        if (results[i].open_result == 0xe00002c5) { /* ExclusiveAccess */
            printf("  %s type=%d → ExclusiveAccess (factory exists, already held)\n",
                results[i].class_name, results[i].type);
        }
    }

    return 0;
}
