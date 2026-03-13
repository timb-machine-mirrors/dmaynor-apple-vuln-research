/*
 * ane_probe.c — ANE DirectPath UserClient probe tool
 *
 * Opens H11ANEInDirectPathClient and H1xANELoadBalancerDirectPathClient
 * (both accessible without entitlements from any app) and systematically
 * enumerates external methods via selector probing.
 *
 * Also tests _ANEClient XPC interface to aned daemon.
 *
 * Authorized security research tool for MacBook Neo (A18 Pro / t8140).
 *
 * Usage:
 *   ./ane_probe --scan             # Probe all DirectPath selectors
 *   ./ane_probe --open-only        # Just test opening UserClients
 *   ./ane_probe --xpc              # Test XPC to aned
 *   ./ane_probe --iosurface        # Test IOSurface creation for ANE
 *   ./ane_probe --all              # Run all probes
 *   ./ane_probe --json             # JSON output
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOReturn.h>
#include <IOSurface/IOSurface.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>

#define MAX_SELECTOR 256
#define STRUCT_BUF_SIZE 4096

/* --- Error name helper --- */
static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case kIOReturnSuccess:         return "SUCCESS";
        case kIOReturnError:           return "Error";
        case kIOReturnBadArgument:     return "BadArg";
        case kIOReturnNotPermitted:    return "NotPermitted";
        case kIOReturnUnsupported:     return "Unsupported";
        case kIOReturnNotPrivileged:   return "NotPrivileged";
        case kIOReturnNotReadable:     return "NotReadable";
        case kIOReturnNoMemory:        return "NoMemory";
        case kIOReturnNotOpen:         return "NotOpen";
        case kIOReturnExclusiveAccess: return "Exclusive";
        case kIOReturnNoResources:     return "NoResources";
        case kIOReturnBusy:            return "Busy";
        case kIOReturnTimeout:         return "Timeout";
        case kIOReturnAborted:         return "Aborted";
        case kIOReturnOffline:         return "Offline";
        case kIOReturnNotReady:        return "NotReady";
        case kIOReturnInternalError:   return "InternalError";
        case kIOReturnNoDevice:        return "NoDevice";
        case kIOReturnNotFound:        return "NotFound";
        default:                       return "Other";
    }
}

/* --- Timing helper --- */
static double elapsed_us(struct timespec *start, struct timespec *end) {
    return (end->tv_sec - start->tv_sec) * 1e6 +
           (end->tv_nsec - start->tv_nsec) / 1e3;
}

/* --- Probe result --- */
typedef struct {
    kern_return_t kr;
    double time_us;
} probe_result_t;

/* --- Call ExternalMethod with timing --- */
static probe_result_t call_method(io_connect_t conn, uint32_t selector,
                                   uint64_t *scalar_in, uint32_t scalar_in_cnt,
                                   void *struct_in, size_t struct_in_size,
                                   uint64_t *scalar_out, uint32_t *scalar_out_cnt,
                                   void *struct_out, size_t *struct_out_size) {
    probe_result_t result;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    result.kr = IOConnectCallMethod(conn, selector,
                                     scalar_in, scalar_in_cnt,
                                     struct_in, struct_in_size,
                                     scalar_out, scalar_out_cnt,
                                     struct_out, struct_out_size);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    result.time_us = elapsed_us(&t0, &t1);
    return result;
}

/* --- Selector probe result --- */
typedef struct {
    uint32_t selector;
    kern_return_t no_args;
    kern_return_t scalar_1_in;
    kern_return_t scalar_out;
    kern_return_t struct_in_small;
    kern_return_t struct_in_large;
    kern_return_t struct_out;
    double no_args_time;
    bool active;          /* Not Unsupported */
    bool succeeds;        /* Returns SUCCESS */
    bool needs_scalar;    /* Different result with scalar */
    bool needs_struct;    /* Different result with struct */
} selector_result_t;

/* --- UserClient target --- */
typedef struct {
    const char *name;           /* Human name */
    const char *service_class;  /* IOServiceMatching class */
    uint32_t uc_type;           /* IOServiceOpen type arg */
} uc_target_t;

static uc_target_t targets[] = {
    {"H11ANEInDirectPathClient",              "H11ANEIn",            0},
    {"H1xANELoadBalancerDirectPathClient",    "H1xANELoadBalancer",  0},
    /* Also try type=1 for DirectPath (some drivers use type to select UC class) */
    {"H11ANEInDirectPathClient (type=1)",     "H11ANEIn",            1},
    {"H1xANELoadBalancerDirectPathClient (type=1)", "H1xANELoadBalancer", 1},
    /* Type=2 for VirtIO / hints */
    {"H11ANEIn (type=2)",                     "H11ANEIn",            2},
    {"H1xANELoadBalancer (type=2)",           "H1xANELoadBalancer",  2},
};
#define NUM_TARGETS (sizeof(targets) / sizeof(targets[0]))

/* --- Open UserClient --- */
static io_connect_t open_uc(const char *service_class, uint32_t type, kern_return_t *out_kr) {
    CFMutableDictionaryRef match = IOServiceMatching(service_class);
    if (!match) {
        *out_kr = kIOReturnNotFound;
        return IO_OBJECT_NULL;
    }
    io_service_t service = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!service) {
        *out_kr = kIOReturnNotFound;
        return IO_OBJECT_NULL;
    }
    io_connect_t conn = IO_OBJECT_NULL;
    *out_kr = IOServiceOpen(service, mach_task_self(), type, &conn);
    IOObjectRelease(service);
    return conn;
}

/* ===================================================================
 *  1. Open Test — try opening each target
 * =================================================================== */
static void test_open(bool json) {
    if (!json) printf("\n=== ANE UserClient Open Test ===\n\n");
    if (json) printf("  \"open_results\": [\n");

    for (int i = 0; i < (int)NUM_TARGETS; i++) {
        kern_return_t kr;
        io_connect_t conn = open_uc(targets[i].service_class, targets[i].uc_type, &kr);

        if (json) {
            printf("    {\"target\": \"%s\", \"type\": %u, \"result\": \"0x%x\", \"name\": \"%s\", \"opened\": %s}%s\n",
                   targets[i].name, targets[i].uc_type,
                   kr, err_name(kr),
                   conn ? "true" : "false",
                   i < (int)NUM_TARGETS - 1 ? "," : "");
        } else {
            printf("  %-50s type=%u → 0x%08x (%s) %s\n",
                   targets[i].name, targets[i].uc_type,
                   kr, err_name(kr),
                   conn ? "✓ OPENED" : "✗ failed");
        }

        if (conn) IOServiceClose(conn);
    }

    if (json) printf("  ],\n");
}

/* ===================================================================
 *  2. Selector Scan — probe selectors 0..MAX_SELECTOR
 * =================================================================== */
static int scan_selectors(io_connect_t conn, const char *name, bool json,
                           selector_result_t *results, int max_sel) {
    int active_count = 0;
    uint8_t struct_buf[STRUCT_BUF_SIZE];
    memset(struct_buf, 0x41, sizeof(struct_buf));

    if (!json) printf("\n--- Scanning selectors for %s ---\n", name);

    for (int sel = 0; sel < max_sel; sel++) {
        selector_result_t *r = &results[sel];
        r->selector = sel;

        /* Probe 1: no args */
        probe_result_t p = call_method(conn, sel, NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
        r->no_args = p.kr;
        r->no_args_time = p.time_us;

        /* Quick check: if Unsupported, skip detailed probing */
        if (p.kr == kIOReturnUnsupported) {
            r->active = false;
            continue;
        }
        r->active = true;
        active_count++;

        /* Probe 2: 1 scalar in */
        uint64_t scalar_val = 0;
        p = call_method(conn, sel, &scalar_val, 1, NULL, 0, NULL, NULL, NULL, NULL);
        r->scalar_1_in = p.kr;
        r->needs_scalar = (r->scalar_1_in != r->no_args);

        /* Probe 3: scalar out (16 slots) */
        uint64_t out_scalars[16] = {0};
        uint32_t out_cnt = 16;
        p = call_method(conn, sel, NULL, 0, NULL, 0, out_scalars, &out_cnt, NULL, NULL);
        r->scalar_out = p.kr;

        /* Probe 4: small struct in (64 bytes) */
        p = call_method(conn, sel, NULL, 0, struct_buf, 64, NULL, NULL, NULL, NULL);
        r->struct_in_small = p.kr;

        /* Probe 5: large struct in (4096 bytes) */
        p = call_method(conn, sel, NULL, 0, struct_buf, 4096, NULL, NULL, NULL, NULL);
        r->struct_in_large = p.kr;
        r->needs_struct = (r->struct_in_small != r->no_args || r->struct_in_large != r->no_args);

        /* Probe 6: struct out */
        uint8_t out_buf[STRUCT_BUF_SIZE];
        size_t out_size = sizeof(out_buf);
        p = call_method(conn, sel, NULL, 0, NULL, 0, NULL, NULL, out_buf, &out_size);
        r->struct_out = p.kr;

        r->succeeds = (r->no_args == kIOReturnSuccess);

        /* Print interesting results */
        if (!json && r->active) {
            const char *flag = "";
            if (r->succeeds) flag = " *** SUCCESS ***";
            else if (r->needs_scalar) flag = " [scalar-sensitive]";
            else if (r->needs_struct) flag = " [struct-sensitive]";

            if (r->succeeds || r->needs_scalar || r->needs_struct ||
                r->no_args != kIOReturnBadArgument) {
                printf("  sel %3d: no_args=%-14s scalar=%-14s struct64=%-14s struct4k=%-14s out=%-14s time=%.0fus%s\n",
                       sel, err_name(r->no_args), err_name(r->scalar_1_in),
                       err_name(r->struct_in_small), err_name(r->struct_in_large),
                       err_name(r->struct_out), r->no_args_time, flag);
            }
        }
    }

    if (!json) {
        printf("  Total active: %d / %d\n", active_count, max_sel);
    }

    return active_count;
}

/* ===================================================================
 *  3. XPC Test — connect to aned Mach service
 * =================================================================== */
static void test_xpc(bool json) {
    if (!json) printf("\n=== ANE XPC (aned Mach Service) Test ===\n\n");

    /* Try to load AppleNeuralEngine.framework */
    void *fw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_LAZY);
    if (!fw) {
        if (!json) printf("  Failed to load AppleNeuralEngine.framework: %s\n", dlerror());
        else printf("  \"xpc_result\": {\"error\": \"framework_load_failed\"},\n");
        return;
    }
    if (!json) printf("  Loaded AppleNeuralEngine.framework\n");

    /* Get _ANEClient class */
    Class ane_client = objc_getClass("_ANEClient");
    if (!ane_client) {
        if (!json) printf("  _ANEClient class not found\n");
        else printf("  \"xpc_result\": {\"error\": \"class_not_found\"},\n");
        dlclose(fw);
        return;
    }
    if (!json) printf("  Found _ANEClient class\n");

    /* Enumerate methods */
    unsigned int method_count = 0;
    Method *methods = class_copyMethodList(ane_client, &method_count);
    if (!json) printf("  _ANEClient instance methods: %u\n", method_count);

    int interesting = 0;
    for (unsigned int i = 0; i < method_count; i++) {
        SEL sel = method_getName(methods[i]);
        const char *name = sel_getName(sel);
        const char *types = method_getTypeEncoding(methods[i]);
        if (!json) {
            /* Only print first 30 and any "do" methods */
            if (i < 30 || strncmp(name, "do", 2) == 0 || strstr(name, "Direct") ||
                strstr(name, "evaluate") || strstr(name, "load") || strstr(name, "compile")) {
                printf("    [%2u] %s  (%s)\n", i, name, types ? types : "?");
                interesting++;
            }
        }
    }
    if (!json && interesting < (int)method_count)
        printf("    ... and %d more methods\n", method_count - interesting);

    /* Try creating a shared connection */
    if (!json) printf("\n  Attempting _ANEClient sharedConnection...\n");

    /* Use objc_msgSend to call +sharedConnection */
    id (*msgSend)(Class, SEL) = (id (*)(Class, SEL))objc_msgSend;
    SEL shared_sel = sel_registerName("sharedConnection");
    id client = msgSend(ane_client, shared_sel);
    if (client) {
        if (!json) printf("  ✓ sharedConnection returned %p\n", client);

        /* Check properties */
        SEL conn_sel = sel_registerName("conn");
        id conn_obj = msgSend((Class)client, conn_sel);
        if (!json) printf("  conn property: %p\n", conn_obj);

        SEL vc_sel = sel_registerName("virtualClient");
        id vc_obj = msgSend((Class)client, vc_sel);
        if (!json) printf("  virtualClient property: %p\n", vc_obj);

        /* If virtualClient exists, it does direct IOKit calls */
        if (vc_obj) {
            if (!json) printf("  ✓ virtualClient present — DirectPath IOKit access available\n");

            /* Enumerate _ANEVirtualClient methods */
            Class vc_class = object_getClass(vc_obj);
            unsigned int vc_method_count = 0;
            Method *vc_methods = class_copyMethodList(vc_class, &vc_method_count);
            if (!json) printf("  _ANEVirtualClient methods: %u\n", vc_method_count);
            for (unsigned int i = 0; i < vc_method_count && i < 20; i++) {
                const char *mname = sel_getName(method_getName(vc_methods[i]));
                if (!json) printf("    [%2u] %s\n", i, mname);
            }
            if (vc_method_count > 20 && !json)
                printf("    ... and %u more\n", vc_method_count - 20);
            free(vc_methods);
        }

        /* Try echo (ping) via private protocol */
        if (!json) printf("\n  Testing _ANEDaemonConnection methods...\n");
        Class daemon_conn_class = objc_getClass("_ANEDaemonConnection");
        if (daemon_conn_class) {
            unsigned int dc_count = 0;
            Method *dc_methods = class_copyMethodList(daemon_conn_class, &dc_count);
            if (!json) printf("  _ANEDaemonConnection methods: %u\n", dc_count);
            for (unsigned int i = 0; i < dc_count; i++) {
                const char *mname = sel_getName(method_getName(dc_methods[i]));
                if (!json) printf("    [%2u] %s\n", i, mname);
            }
            free(dc_methods);
        }
    } else {
        if (!json) printf("  ✗ sharedConnection returned nil\n");
    }

    free(methods);
    if (json) printf("  \"xpc_result\": {\"framework_loaded\": true, \"client_class\": true, \"methods\": %u, \"shared_connection\": %s},\n",
                      method_count, client ? "true" : "false");
    /* Don't dlclose — framework may still be in use */
}

/* ===================================================================
 *  4. IOSurface Test — create ANE-style surfaces
 * =================================================================== */
static void test_iosurface(bool json) {
    if (!json) printf("\n=== ANE IOSurface Creation Test ===\n\n");

    /* Test creating IOSurfaces similar to what ANE uses */
    struct {
        const char *name;
        int width;
        int height;
        int bytes_per_element;
        int bytes_per_row;
        OSType pixel_format;
    } test_surfaces[] = {
        {"Tiny (1x1 fp16)",          1,    1,    2,     2,    0},
        {"Small tensor (224x224)",    224,  224,  2,     448,  0},
        {"Medium tensor (1024x1)",    1024, 1,    4,     4096, 0},
        {"Large weights (16M)",       4096, 1024, 4,     16384, 0},
        {"Huge allocation (64M)",     4096, 4096, 4,     16384, 0},
        {"Zero width",                0,    224,  2,     0,    0},
        {"Zero height",               224,  0,    2,     448,  0},
        {"Negative-like (0xFFFF)",     0xFFFF, 1, 2,     0x1FFFE, 0},
        {"Max int32 width",           0x7FFFFFFF, 1, 1,  0x7FFFFFFF, 0},
    };
    int num_tests = sizeof(test_surfaces) / sizeof(test_surfaces[0]);

    if (json) printf("  \"iosurface_results\": [\n");

    for (int i = 0; i < num_tests; i++) {
        /* Build properties dict */
        CFMutableDictionaryRef props = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 0,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

        int w = test_surfaces[i].width;
        int h = test_surfaces[i].height;
        int bpe = test_surfaces[i].bytes_per_element;
        int bpr = test_surfaces[i].bytes_per_row;

        CFNumberRef width_ref = CFNumberCreate(NULL, kCFNumberIntType, &w);
        CFNumberRef height_ref = CFNumberCreate(NULL, kCFNumberIntType, &h);
        CFNumberRef bpe_ref = CFNumberCreate(NULL, kCFNumberIntType, &bpe);
        CFNumberRef bpr_ref = CFNumberCreate(NULL, kCFNumberIntType, &bpr);

        CFDictionarySetValue(props, kIOSurfaceWidth, width_ref);
        CFDictionarySetValue(props, kIOSurfaceHeight, height_ref);
        CFDictionarySetValue(props, kIOSurfaceBytesPerElement, bpe_ref);
        CFDictionarySetValue(props, kIOSurfaceBytesPerRow, bpr_ref);

        IOSurfaceRef surface = IOSurfaceCreate(props);

        if (json) {
            printf("    {\"name\": \"%s\", \"width\": %d, \"height\": %d, \"bpe\": %d, \"created\": %s",
                   test_surfaces[i].name, w, h, bpe, surface ? "true" : "false");
            if (surface) {
                printf(", \"alloc_size\": %zu, \"id\": %u",
                       IOSurfaceGetAllocSize(surface), IOSurfaceGetID(surface));
            }
            printf("}%s\n", i < num_tests - 1 ? "," : "");
        } else {
            if (surface) {
                printf("  %-30s %dx%d bpe=%d → ✓ created (alloc=%zu, id=%u)\n",
                       test_surfaces[i].name, w, h, bpe,
                       IOSurfaceGetAllocSize(surface), IOSurfaceGetID(surface));
                CFRelease(surface);
            } else {
                printf("  %-30s %dx%d bpe=%d → ✗ failed\n",
                       test_surfaces[i].name, w, h, bpe);
            }
        }

        CFRelease(width_ref);
        CFRelease(height_ref);
        CFRelease(bpe_ref);
        CFRelease(bpr_ref);
        CFRelease(props);
    }

    if (json) printf("  ],\n");
}

/* ===================================================================
 *  5. ANEServices Direct Path — try ANEServicesDeviceOpen
 * =================================================================== */
static void test_ane_services(bool json) {
    if (!json) printf("\n=== ANEServices Direct Device Open Test ===\n\n");

    void *fw = dlopen("/System/Library/PrivateFrameworks/ANEServices.framework/ANEServices", RTLD_LAZY);
    if (!fw) {
        if (!json) printf("  Failed to load ANEServices.framework: %s\n", dlerror());
        return;
    }
    if (!json) printf("  Loaded ANEServices.framework\n");

    /* Try to find key exported functions */
    typedef int (*device_open_fn)(void *);
    typedef int (*check_priv_fn)(void *);

    device_open_fn device_open = (device_open_fn)dlsym(fw, "ANEServicesDeviceOpen");
    check_priv_fn check_priv = (check_priv_fn)dlsym(fw, "ANEServicesCheckPrivilegedVMAccess");

    if (!json) {
        printf("  ANEServicesDeviceOpen: %p\n", device_open);
        printf("  ANEServicesCheckPrivilegedVMAccess: %p\n", check_priv);
    }

    /* List all ANEServices exports */
    void *init_fn = dlsym(fw, "ANEServicesInitializePlatformServices");
    void *prog_create = dlsym(fw, "ANEServicesProgramCreate");
    void *prog_destroy = dlsym(fw, "ANEServicesProgramDestroy");
    void *mem_map = dlsym(fw, "ANEServicesProgramMemoryMapRequest");
    void *direct_req = dlsym(fw, "ANEServicesProgramProcessRequestDirect");

    if (!json) {
        printf("  ANEServicesInitializePlatformServices: %p\n", init_fn);
        printf("  ANEServicesProgramCreate: %p\n", prog_create);
        printf("  ANEServicesProgramDestroy: %p\n", prog_destroy);
        printf("  ANEServicesProgramMemoryMapRequest: %p\n", mem_map);
        printf("  ANEServicesProgramProcessRequestDirect: %p\n", direct_req);
    }

    /* Don't actually call these without understanding the struct layouts */
}

/* ===================================================================
 *  MAIN
 * =================================================================== */
int main(int argc, char **argv) {
    bool do_open = false, do_scan = false, do_xpc = false;
    bool do_iosurface = false, do_services = false;
    bool json = false;
    bool do_all = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--open-only") == 0) do_open = true;
        else if (strcmp(argv[i], "--scan") == 0) do_scan = true;
        else if (strcmp(argv[i], "--xpc") == 0) do_xpc = true;
        else if (strcmp(argv[i], "--iosurface") == 0) do_iosurface = true;
        else if (strcmp(argv[i], "--services") == 0) do_services = true;
        else if (strcmp(argv[i], "--json") == 0) json = true;
        else if (strcmp(argv[i], "--all") == 0) do_all = true;
        else {
            fprintf(stderr, "Usage: %s [--open-only] [--scan] [--xpc] [--iosurface] [--services] [--all] [--json]\n", argv[0]);
            return 1;
        }
    }

    if (!do_open && !do_scan && !do_xpc && !do_iosurface && !do_services && !do_all)
        do_all = true;

    if (do_all) {
        do_open = do_scan = do_xpc = do_iosurface = do_services = true;
    }

    printf("%s", json ? "{\n" : "ANE DirectPath UserClient Probe — A18 Pro (t8140)\n");
    printf("%s", json ? "" : "================================================\n");

    /* 1. Open test */
    if (do_open || do_scan)
        test_open(json);

    /* 2. Selector scan on each successfully opened client */
    if (do_scan) {
        if (!json) printf("\n=== Selector Scan ===\n");

        for (int i = 0; i < (int)NUM_TARGETS; i++) {
            kern_return_t kr;
            io_connect_t conn = open_uc(targets[i].service_class, targets[i].uc_type, &kr);
            if (!conn) continue;

            selector_result_t *results = calloc(MAX_SELECTOR, sizeof(selector_result_t));
            int active = scan_selectors(conn, targets[i].name, json, results, MAX_SELECTOR);

            /* Summary */
            int success_count = 0, scalar_sens = 0, struct_sens = 0;
            for (int s = 0; s < MAX_SELECTOR; s++) {
                if (results[s].succeeds) success_count++;
                if (results[s].needs_scalar) scalar_sens++;
                if (results[s].needs_struct) struct_sens++;
            }

            if (json) {
                printf("  \"%s_scan\": {\"active\": %d, \"success\": %d, \"scalar_sensitive\": %d, \"struct_sensitive\": %d, \"total_probed\": %d},\n",
                       targets[i].service_class, active, success_count, scalar_sens, struct_sens, MAX_SELECTOR);
            } else {
                printf("\n  Summary for %s:\n", targets[i].name);
                printf("    Active (not Unsupported): %d\n", active);
                printf("    Succeed (no args):        %d\n", success_count);
                printf("    Scalar-sensitive:         %d\n", scalar_sens);
                printf("    Struct-sensitive:         %d\n", struct_sens);
            }

            free(results);
            IOServiceClose(conn);
        }
    }

    /* 3. XPC test */
    if (do_xpc)
        test_xpc(json);

    /* 4. IOSurface test */
    if (do_iosurface)
        test_iosurface(json);

    /* 5. ANEServices test */
    if (do_services)
        test_ane_services(json);

    if (json) printf("  \"probe_complete\": true\n}\n");
    else printf("\n=== Probe complete ===\n");

    return 0;
}
