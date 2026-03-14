// remoted_rsd_probe.m — Probe remoted via RemoteServiceDiscovery framework API
// The raw XPC returns "ERROR" for everything. Try the framework C API instead.
// Usage: clang -framework Foundation -framework RemoteServiceDiscovery -F/System/Library/PrivateFrameworks -o remoted_rsd_probe remoted_rsd_probe.m && ./remoted_rsd_probe

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

// RemoteServiceDiscovery C API function types
typedef void *remote_device_t;
typedef void *remote_device_query_t;

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== remoted RSD Framework Probe ===\n");
        printf("UID: %d, PID: %d\n\n", getuid(), getpid());

        // Load RemoteServiceDiscovery framework
        void *rsd = dlopen("/System/Library/PrivateFrameworks/RemoteServiceDiscovery.framework/RemoteServiceDiscovery", RTLD_LAZY);
        if (!rsd) {
            printf("[!] Cannot load RemoteServiceDiscovery: %s\n", dlerror());
            return 1;
        }
        printf("[+] RemoteServiceDiscovery loaded\n");

        // Try to find C API functions
        const char *functions[] = {
            "remote_device_copy_all",
            "remote_device_copy_local",
            "remote_device_get_name",
            "remote_device_get_udid",
            "remote_device_get_type",
            "remote_device_copy_service_names",
            "remote_device_browse",
            "remote_device_browse_cancel",
            "remote_device_start_service",
            "remote_device_create_query",
            "remote_device_query_start",
            "remote_device_copy_properties",
            "remote_device_copy_property",
            "RemoteDeviceQueryCreate",
            "RemoteDeviceQuerySetHandler",
            "RemoteDeviceQueryStart",
            NULL
        };

        printf("\n[*] Scanning for C API functions:\n");
        for (int i = 0; functions[i]; i++) {
            void *fn = dlsym(rsd, functions[i]);
            printf("  %s: %s\n", functions[i], fn ? "FOUND" : "not found");
        }

        // Try to find all exported symbols matching remote_device
        printf("\n[*] Trying remote_device_copy_all...\n");
        typedef CFArrayRef (*remote_device_copy_all_t)(void);
        remote_device_copy_all_t copy_all = dlsym(rsd, "remote_device_copy_all");
        if (copy_all) {
            CFArrayRef devices = copy_all();
            if (devices) {
                printf("[+] Got device array: %ld devices\n", CFArrayGetCount(devices));
                for (CFIndex i = 0; i < CFArrayGetCount(devices); i++) {
                    void *dev = (void *)CFArrayGetValueAtIndex(devices, i);
                    printf("  Device %ld: %p\n", i, dev);
                }
                CFRelease(devices);
            } else {
                printf("  Returned NULL\n");
            }
        }

        printf("\n[*] Trying remote_device_copy_local...\n");
        typedef void* (*remote_device_copy_local_t)(void);
        remote_device_copy_local_t copy_local = dlsym(rsd, "remote_device_copy_local");
        if (copy_local) {
            void *local = copy_local();
            printf("  Result: %p\n", local);

            if (local) {
                // Try get_name
                typedef const char* (*get_name_t)(void*);
                get_name_t get_name = dlsym(rsd, "remote_device_get_name");
                if (get_name) {
                    const char *name = get_name(local);
                    printf("  Name: %s\n", name ? name : "(null)");
                }

                // Try get_udid
                typedef const char* (*get_udid_t)(void*);
                get_udid_t get_udid = dlsym(rsd, "remote_device_get_udid");
                if (get_udid) {
                    const char *udid = get_udid(local);
                    printf("  UDID: %s\n", udid ? udid : "(null)");
                }

                // Try copy_service_names
                typedef CFArrayRef (*copy_svc_t)(void*);
                copy_svc_t copy_svc = dlsym(rsd, "remote_device_copy_service_names");
                if (copy_svc) {
                    CFArrayRef svcs = copy_svc(local);
                    if (svcs) {
                        printf("  Services: %ld\n", CFArrayGetCount(svcs));
                        for (CFIndex j = 0; j < CFArrayGetCount(svcs) && j < 50; j++) {
                            CFStringRef s = CFArrayGetValueAtIndex(svcs, j);
                            char buf[256];
                            CFStringGetCString(s, buf, sizeof(buf), kCFStringEncodingUTF8);
                            printf("    [%ld] %s\n", j, buf);
                        }
                        CFRelease(svcs);
                    } else {
                        printf("  Services: NULL\n");
                    }
                }

                // Try copy_properties
                typedef CFDictionaryRef (*copy_props_t)(void*);
                copy_props_t copy_props = dlsym(rsd, "remote_device_copy_properties");
                if (copy_props) {
                    CFDictionaryRef props = copy_props(local);
                    if (props) {
                        printf("  Properties:\n");
                        NSLog(@"  %@", (__bridge NSDictionary *)props);
                        CFRelease(props);
                    } else {
                        printf("  Properties: NULL\n");
                    }
                }
            }
        }

        // Also try RemoteXPC framework
        printf("\n[*] Loading RemoteXPC framework...\n");
        void *rxpc = dlopen("/System/Library/PrivateFrameworks/RemoteXPC.framework/RemoteXPC", RTLD_LAZY);
        if (rxpc) {
            printf("[+] RemoteXPC loaded\n");

            const char *rxpc_fns[] = {
                "xpc_remote_connection_create_with_remote_service_name",
                "xpc_remote_connection_create",
                "xpc_remote_connection_send_message",
                "xpc_remote_connection_send_message_with_reply",
                "_xpc_remote_peer_copy_all",
                "xpc_remote_connection_copy_entitlement_value",
                NULL
            };
            for (int i = 0; rxpc_fns[i]; i++) {
                void *fn = dlsym(rxpc, rxpc_fns[i]);
                printf("  %s: %s\n", rxpc_fns[i], fn ? "FOUND" : "not found");
            }
        } else {
            printf("[!] Cannot load RemoteXPC: %s\n", dlerror());
        }

        // Try CoreDevice framework
        printf("\n[*] Loading CoreDevice framework...\n");
        void *coredev = dlopen("/System/Library/PrivateFrameworks/CoreDevice.framework/CoreDevice", RTLD_LAZY);
        if (coredev) {
            printf("[+] CoreDevice loaded\n");
        } else {
            printf("[!] Cannot load CoreDevice: %s\n", dlerror());
        }

        printf("\n=== RSD Probe complete ===\n");
    }
    return 0;
}
