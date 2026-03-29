#!/usr/bin/env bash
# uarp_protocol_probe.sh — Discover UARP ObjC XPC protocol definitions
# and attempt typed method invocations via NSXPCConnection
# Run as: bash uarp_protocol_probe.sh (no sudo needed)
# Output: ~/uarp_protocol_<timestamp>.txt

TIMESTAMP=$(date +%Y%m%d_%H%M%S)
OUTFILE="${HOME}/uarp_protocol_${TIMESTAMP}.txt"
MAU_FW="/System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Versions/A/MobileAccessoryUpdater"
ACCESSORYD="/System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Support/accessoryupdaterd"
UARPD="/usr/libexec/uarpd"
CACHE="/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld/dyld_shared_cache_arm64e"

log()     { echo "$*" | tee -a "${OUTFILE}"; }
section() {
    log ""
    log "════════════════════════════════════════════════════════════════"
    log "  $*"
    log "════════════════════════════════════════════════════════════════"
}

log "uarp_protocol_probe.sh — $(date)"
log "uid=$(id -u) euid=$(id -u)"
log "Output: ${OUTFILE}"

# ── 1. ObjC protocol names ────────────────────────────────────────────────────

section "1. ObjC protocol names — MobileAccessoryUpdater framework"
symbols "${MAU_FW}" 2>/dev/null \
    | grep -i "protocol" \
    | grep -v "OUTLINED\|DEDUP\|copy_helper\|destroy_helper" \
    | sed 's/.*0x[0-9a-f]* ([^)]*) //' \
    | sed 's/ \[.*//' \
    | sort -u \
    | tee -a "${OUTFILE}"

section "2. ObjC protocol names — accessoryupdaterd binary"
symbols "${ACCESSORYD}" 2>/dev/null \
    | grep -i "protocol" \
    | grep -v "OUTLINED\|DEDUP" \
    | sed 's/.*0x[0-9a-f]* ([^)]*) //' \
    | sed 's/ \[.*//' \
    | sort -u \
    | tee -a "${OUTFILE}"

section "3. ObjC protocol names — from dyld cache (MobileAccessoryUpdater)"
dyld_info -objc "${CACHE}" \
  /System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Versions/A/MobileAccessoryUpdater \
  2>/dev/null | tee -a "${OUTFILE}" || log "[-] dyld_info -objc failed"

section "4. Protocol and interface strings — accessoryupdaterd"
strings "${ACCESSORYD}" 2>/dev/null \
    | grep -E "Protocol|XPCInterface|remoteInterface|exportedInterface|NSXPCConnection|defaultClient|standaloneCommand|endpointControl|personalization" \
    | grep -v "^/" \
    | sort -u \
    | tee -a "${OUTFILE}"

section "5. Protocol and interface strings — MobileAccessoryUpdater.framework"
strings "${MAU_FW}" 2>/dev/null \
    | grep -E "Protocol$|Protocol>|<[A-Z][A-Za-z]+Protocol|XPCInterface|remoteInterface|exportedInterface" \
    | sort -u \
    | tee -a "${OUTFILE}"

section "6. All @protocol declarations visible in framework symbols"
# Look for the ObjC protocol list section entries
nm -gU "${MAU_FW}" 2>/dev/null \
    | grep "__OBJC_PROTOCOL_\|_OBJC_PROTOCOL_\|\$_Protocol" \
    | awk '{print $NF}' \
    | sort -u \
    | tee -a "${OUTFILE}"

nm -gU "${ACCESSORYD}" 2>/dev/null \
    | grep "__OBJC_PROTOCOL_\|_OBJC_PROTOCOL_\|\$_Protocol" \
    | awk '{print $NF}' \
    | sort -u \
    | tee -a "${OUTFILE}"

section "7. defaultClient entitlement gate — who holds it"
log "Searching for binaries with com.apple.private.MobileAccessoryUpdater.defaultClient.access..."
find /System /usr/libexec /usr/lib 2>/dev/null \
    -type f \( -name "*.dylib" -o -perm +111 \) \
    | while read -r f; do
        if codesign -d --entitlements - "${f}" 2>/dev/null \
            | grep -q "defaultClient.access"; then
            log "  FOUND: ${f}"
            codesign -d --entitlements - "${f}" 2>/dev/null \
                | grep -A2 "defaultClient" | tee -a "${OUTFILE}"
        fi
    done

section "8. All XPC service names registered by accessoryupdaterd"
strings "${ACCESSORYD}" 2>/dev/null \
    | grep -E "^com\." \
    | sort -u \
    | tee -a "${OUTFILE}"

section "9. Compile and run ObjC runtime protocol inspector"
PROBE=$(mktemp /tmp/uarp_proto_XXXX.m)
cat > "${PROBE}" << 'OBJCEOF'
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>

// Enumerate all protocols registered after loading a framework
// to identify the XPC interface protocols

static NSSet *protocolsBefore;

static void snapshot_protocols(void) {
    unsigned int count = 0;
    Protocol * __unsafe_unretained *list = objc_copyProtocolList(&count);
    NSMutableSet *set = [NSMutableSet setWithCapacity:count];
    for (unsigned int i = 0; i < count; i++) {
        [set addObject:@(protocol_getName(list[i]))];
    }
    free(list);
    protocolsBefore = [set copy];
}

static void dump_new_protocols(const char *label) {
    unsigned int count = 0;
    Protocol * __unsafe_unretained *list = objc_copyProtocolList(&count);
    printf("\n── New protocols after loading %s ──\n", label);
    int found = 0;
    for (unsigned int i = 0; i < count; i++) {
        NSString *name = @(protocol_getName(list[i]));
        if (![protocolsBefore containsObject:name]) {
            printf("  %s\n", [name UTF8String]);

            // Dump methods
            unsigned int mc = 0;
            struct objc_method_description *methods =
                protocol_copyMethodDescriptionList(list[i], YES, YES, &mc);
            for (unsigned int j = 0; j < mc; j++) {
                printf("    required instance: %s  types=%s\n",
                    sel_getName(methods[j].name),
                    methods[j].types ? methods[j].types : "?");
            }
            free(methods);

            methods = protocol_copyMethodDescriptionList(list[i], NO, YES, &mc);
            for (unsigned int j = 0; j < mc; j++) {
                printf("    optional instance: %s  types=%s\n",
                    sel_getName(methods[j].name),
                    methods[j].types ? methods[j].types : "?");
            }
            free(methods);

            found++;
        }
    }
    free(list);
    if (!found) printf("  (none)\n");

    // Update snapshot
    NSMutableSet *set = [NSMutableSet setWithCapacity:count];
    list = objc_copyProtocolList(&count);
    for (unsigned int i = 0; i < count; i++) {
        [set addObject:@(protocol_getName(list[i]))];
    }
    free(list);
    protocolsBefore = [set copy];
}

static void dump_class_methods(const char *class_name) {
    Class cls = NSClassFromString(@(class_name));
    if (!cls) { printf("  Class %s not found\n", class_name); return; }

    printf("\n── %s instance methods ──\n", class_name);
    unsigned int mc = 0;
    Method *methods = class_copyMethodList(cls, &mc);
    for (unsigned int i = 0; i < mc; i++) {
        printf("  -[%s %s]\n", class_name, sel_getName(method_getName(methods[i])));
    }
    free(methods);

    printf("\n── %s class methods ──\n", class_name);
    methods = class_copyMethodList(object_getClass(cls), &mc);
    for (unsigned int i = 0; i < mc; i++) {
        printf("  +[%s %s]\n", class_name,
               sel_getName(method_getName(methods[i])));
    }
    free(methods);
}

int main(void) {
    @autoreleasepool {
        snapshot_protocols();

        // Load MobileAccessoryUpdater
        void *h1 = dlopen(
            "/System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/"
            "Versions/A/MobileAccessoryUpdater",
            RTLD_NOW | RTLD_GLOBAL
        );
        printf("MobileAccessoryUpdater: %s\n", h1 ? "loaded" : dlerror());
        dump_new_protocols("MobileAccessoryUpdater");

        // Load CoreUARP
        void *h2 = dlopen(
            "/System/Library/PrivateFrameworks/CoreUARP.framework/"
            "Versions/A/CoreUARP",
            RTLD_NOW | RTLD_GLOBAL
        );
        printf("\nCoreUARP: %s\n", h2 ? "loaded" : dlerror());
        dump_new_protocols("CoreUARP");

        // Load UARPKit
        void *h3 = dlopen(
            "/System/Library/PrivateFrameworks/UARPKit.framework/"
            "Versions/A/UARPKit",
            RTLD_NOW | RTLD_GLOBAL
        );
        printf("\nUARPKit: %s\n", h3 ? "loaded" : dlerror());
        dump_new_protocols("UARPKit");

        // Load UARPUpdaterService
        void *h4 = dlopen(
            "/System/Library/PrivateFrameworks/UARPUpdaterService.framework/"
            "Versions/A/UARPUpdaterService",
            RTLD_NOW | RTLD_GLOBAL
        );
        printf("\nUARPUpdaterService: %s\n", h4 ? "loaded" : dlerror());
        dump_new_protocols("UARPUpdaterService");

        // Load UARPAssetManager
        void *h5 = dlopen(
            "/System/Library/PrivateFrameworks/UARPAssetManager.framework/"
            "Versions/A/UARPAssetManager",
            RTLD_NOW | RTLD_GLOBAL
        );
        printf("\nUARPAssetManager: %s\n", h5 ? "loaded" : dlerror());
        dump_new_protocols("UARPAssetManager");

        // Dump all UARP-related classes and their XPC setup methods
        printf("\n\n=== UARP class inventory ===\n");
        int class_count = objc_getClassList(NULL, 0);
        Class *classes = malloc(sizeof(Class) * class_count);
        class_count = objc_getClassList(classes, class_count);
        for (int i = 0; i < class_count; i++) {
            const char *name = class_getName(classes[i]);
            if (strstr(name, "UARP") || strstr(name, "Accessory") ||
                strstr(name, "Standalone") || strstr(name, "Endpoint") ||
                strstr(name, "Updater")) {
                printf("  %s\n", name);
            }
        }
        free(classes);

        // Dump specific classes likely to implement the XPC interface
        printf("\n\n=== Key class method lists ===\n");
        const char *key_classes[] = {
            "UARPStandaloneCommandManagerListener",
            "UARPStandaloneCommandProvider",
            "UARPEndpointControllerInternal",
            "UARPServiceUpdaterDASMatchingRule",
            "MobileAccessoryUpdaterDefaultClient",
            "UARPMobileAccessoryUpdater",
            NULL
        };
        for (int i = 0; key_classes[i]; i++) {
            dump_class_methods(key_classes[i]);
        }

        // Try to instantiate and inspect the standalone command listener
        printf("\n\n=== UARPStandaloneCommandProvider instantiation ===\n");
        Class scpClass = NSClassFromString(@"UARPStandaloneCommandProvider");
        if (scpClass) {
            id instance = [[scpClass alloc] init];
            printf("  instance: %s\n", instance ?
                [[NSString stringWithFormat:@"%@", instance] UTF8String] :
                "nil (init returned nil)");

            // Inspect what protocols it conforms to
            unsigned int pc = 0;
            Protocol * __unsafe_unretained *protos =
                class_copyProtocolList(scpClass, &pc);
            printf("  conforms to %u protocols:\n", pc);
            for (unsigned int j = 0; j < pc; j++) {
                printf("    <%s>\n", protocol_getName(protos[j]));
            }
            free(protos);
        } else {
            printf("  Class not found after framework load\n");
        }

        // NSXPCConnection with proper interface — attempt typed call
        printf("\n\n=== NSXPCConnection typed interface probe ===\n");

        // Find protocol named *Listener* or *Provider* or *Client* or *Protocol*
        unsigned int total = 0;
        Protocol * __unsafe_unretained *all = objc_copyProtocolList(&total);
        printf("Scanning %u registered protocols for UARP candidates...\n", total);
        for (unsigned int i = 0; i < total; i++) {
            const char *pname = protocol_getName(all[i]);
            if (strstr(pname, "UARP") || strstr(pname, "Accessory") ||
                strstr(pname, "Standalone") || strstr(pname, "Firmware") ||
                strstr(pname, "Endpoint")) {
                printf("  Candidate: %s\n", pname);
            }
        }
        free(all);
    }
    return 0;
}
OBJCEOF

BIN=$(mktemp /tmp/uarp_proto_XXXX)
log "Compiling protocol inspector..."
if clang -framework Foundation -o "${BIN}" "${PROBE}" 2>&1 | tee -a "${OUTFILE}"; then
    log ""
    log "Running..."
    "${BIN}" 2>&1 | tee -a "${OUTFILE}"
else
    log "[-] Compile failed"
fi
rm -f "${PROBE}" "${BIN}"

section "10. UARPUpdaterService XPC method signatures from dyld cache"
dyld_info -exports "${CACHE}" \
  /System/Library/PrivateFrameworks/UARPUpdaterService.framework/Versions/A/UARPUpdaterService \
  2>/dev/null | grep -i "xpc\|interface\|protocol\|listener\|provider\|client" \
  | tee -a "${OUTFILE}" || log "[-] dyld_info failed for UARPUpdaterService"

section "11. Log check — what gets logged when XPC connects"
log "Enabling private log data temporarily..."
sudo log config --mode "private_data:on" 2>/dev/null || true

log "Sending a test connection to standaloneCommandListener..."
TINY=$(mktemp /tmp/uarp_tiny_XXXX.m)
cat > "${TINY}" << 'TINYEOF'
#import <Foundation/Foundation.h>
int main(void) {
    NSXPCConnection *c = [[NSXPCConnection alloc]
        initWithMachServiceName:@"com.apple.accessoryupdater.uarp.standaloneCommandListener"
        options:0];
    [c resume];
    sleep(1);
    [c invalidate];
    return 0;
}
TINYEOF
TINYBIN=$(mktemp /tmp/uarp_tiny_XXXX)
clang -framework Foundation -o "${TINYBIN}" "${TINY}" 2>/dev/null
"${TINYBIN}" 2>/dev/null &
TINYPID=$!
sleep 2
kill "${TINYPID}" 2>/dev/null || true
rm -f "${TINY}" "${TINYBIN}"

log "Checking logs for connection attempt..."
log show \
    --predicate 'subsystem CONTAINS "uarp" OR subsystem CONTAINS "accessoryupdater" OR process CONTAINS "uarpd" OR process CONTAINS "accessoryupdaterd"' \
    --info \
    --last 30s \
    2>/dev/null | tee -a "${OUTFILE}" || true

sudo log config --mode "private_data:off" 2>/dev/null || true

section "SUMMARY"
log "Timestamp: $(date)"
log "Output:    ${OUTFILE}"
log ""
log "Key outputs:"
log "  Section 9 — ObjC protocol names + method signatures (the money shot)"
log "  Section 9 — UARPStandaloneCommandProvider/Listener class method lists"
log "  Section 9 — Protocol conformance list for key classes"
log "  Section 11 — Log entries showing what the daemon sees on connect"
log ""
log "Done."