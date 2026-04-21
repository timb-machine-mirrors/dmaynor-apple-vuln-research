//
// reflect_cupairingdaemon.m
//
// Use dlopen + Obj-C runtime to enumerate methods on CUPairingDaemon,
// RPPairingReceiverController, and sibling Pairing classes that live in
// the dyld_shared_cache-only CoreUtils.framework / Rapport.framework
// bundles. This reveals which selectors rapportd's RPPairing mach-service
// listener exposes without us needing to extract binaries from the cache.
//
// Build: clang -framework Foundation -fobjc-arc \
//              tools/custom/rapport-probe/reflect_cupairingdaemon.m \
//              -o /tmp/reflect_cupairingdaemon
//

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <dlfcn.h>

static void dump_class(const char *name) {
    Class cls = objc_getClass(name);
    if (!cls) {
        fprintf(stderr, "  [MISS] class %s not found\n", name);
        return;
    }
    Class meta = object_getClass((id)cls);

    printf("\n=== CLASS %s  (super=%s)\n", name,
           class_getSuperclass(cls) ? class_getName(class_getSuperclass(cls)) : "(none)");

    // Instance methods
    unsigned count = 0;
    Method *m = class_copyMethodList(cls, &count);
    printf("  -- %u instance methods --\n", count);
    for (unsigned i = 0; i < count; i++) {
        SEL sel = method_getName(m[i]);
        const char *types = method_getTypeEncoding(m[i]);
        printf("    - [%s %s]   %s\n", name, sel_getName(sel), types ?: "");
    }
    if (m) free(m);

    // Class methods
    count = 0;
    m = class_copyMethodList(meta, &count);
    printf("  -- %u class methods --\n", count);
    for (unsigned i = 0; i < count; i++) {
        SEL sel = method_getName(m[i]);
        const char *types = method_getTypeEncoding(m[i]);
        printf("    + [%s %s]   %s\n", name, sel_getName(sel), types ?: "");
    }
    if (m) free(m);

    // Adopted protocols
    count = 0;
    Protocol *const *protos = class_copyProtocolList(cls, &count);
    printf("  -- %u protocols --\n", count);
    for (unsigned i = 0; i < count; i++) {
        printf("    <%s>\n", protocol_getName(protos[i]));
    }
    if (protos) free((void *)protos);
}

static void dump_protocol(const char *name) {
    Protocol *p = objc_getProtocol(name);
    if (!p) {
        fprintf(stderr, "  [MISS] protocol %s not found\n", name);
        return;
    }
    printf("\n=== PROTOCOL %s\n", name);
    unsigned count = 0;
    // required instance methods
    struct objc_method_description *md = protocol_copyMethodDescriptionList(p, YES, YES, &count);
    printf("  -- %u required instance methods --\n", count);
    for (unsigned i = 0; i < count; i++) {
        printf("    - %s   %s\n", sel_getName(md[i].name), md[i].types ?: "");
    }
    if (md) free(md);
    // optional instance methods
    count = 0;
    md = protocol_copyMethodDescriptionList(p, NO, YES, &count);
    printf("  -- %u optional instance methods --\n", count);
    for (unsigned i = 0; i < count; i++) {
        printf("    - %s   %s\n", sel_getName(md[i].name), md[i].types ?: "");
    }
    if (md) free(md);
}

int main(int argc, char **argv) {
    const char *paths[] = {
        "/System/Library/PrivateFrameworks/CoreUtils.framework/CoreUtils",
        "/System/Library/PrivateFrameworks/CoreUtilsSwift.framework/CoreUtilsSwift",
        "/System/Library/PrivateFrameworks/Rapport.framework/Rapport",
        NULL,
    };
    for (int i = 0; paths[i]; i++) {
        void *h = dlopen(paths[i], RTLD_NOW);
        if (!h) {
            fprintf(stderr, "[WARN] dlopen(%s) failed: %s\n", paths[i], dlerror());
        } else {
            printf("[OK] dlopen %s\n", paths[i]);
        }
    }

    // Classes that might host XPC listener logic
    const char *classes[] = {
        "CUPairingDaemon",
        "CUPairingSession",
        "CUPairingServer",
        "CUPairingSPAKE2",
        "CUPAKEConfig",
        "RPPairingReceiverController",
        "RPPairingDistributedActor",
        "RPPairingDaemon",
        "RPDaemon",
        "_TtC7Rapport27RPPairingReceiverController",
        "_TtC8rapportd25RPPairingDistributedActor",
        "_TtC7Rapport22RPPairingSenderControl",
        "_TtC7Rapport24RPPairingSenderController",
        NULL,
    };
    for (int i = 0; classes[i]; i++) {
        dump_class(classes[i]);
    }

    // Protocols
    const char *protos[] = {
        "RPDaemonXPCServerInterface",
        "RPCompanionLinkXPCServerInterface",
        "CUPairingDaemonXPCServerInterface",
        "CUPairingDaemonXPCClientInterface",
        "CUPairingDaemonXPCInterface",
        "CUPairingManagerXPCInterface",
        "Rapport.RPPairingDaemonXPCInterface",
        "Rapport.RPPairingReceiverControllerXPCClientInterface",
        "RPPairingReceiverControllerXPCClientInterface",
        "RPPrivateDiscoveryXPCDaemonInterface",
        "RPPeopleXPCDaemonInterface",
        "RPRemoteDisplayXPCClientInterface",
        NULL,
    };
    for (int i = 0; protos[i]; i++) {
        dump_protocol(protos[i]);
    }

    // Also enumerate all classes with names matching pairing
    printf("\n=== Pairing-named classes in runtime\n");
    unsigned n = 0;
    Class *all = objc_copyClassList(&n);
    for (unsigned i = 0; i < n; i++) {
        const char *nm = class_getName(all[i]);
        if (!nm) continue;
        if (strstr(nm, "airing") || strstr(nm, "PAKE") || strstr(nm, "Pake") ||
            strstr(nm, "RPP") || strstr(nm, "CUP")) {
            printf("  %s\n", nm);
        }
    }
    if (all) free(all);

    // All protocols
    printf("\n=== Pairing-named protocols in runtime\n");
    unsigned np = 0;
    Protocol * __unsafe_unretained * allP = objc_copyProtocolList(&np);
    for (unsigned i = 0; i < np; i++) {
        const char *nm = protocol_getName(allP[i]);
        if (!nm) continue;
        if (strstr(nm, "airing") || strstr(nm, "PAKE") || strstr(nm, "Pake") ||
            strstr(nm, "RPP") || strstr(nm, "CUP") || strstr(nm, "XPCServer") ||
            strstr(nm, "XPCClient")) {
            printf("  %s\n", nm);
        }
    }
    if (allP) free(allP);

    return 0;
}
