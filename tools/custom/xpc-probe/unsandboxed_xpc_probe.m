// unsandboxed_xpc_probe.m — Probe unsandboxed root daemon XPC services
// Authorized security research on MacBook Neo (A18 Pro)
// Phase 12.2: Tests which XPC services are connectable from unprivileged
// Does NOT send harmful payloads — only connects and probes method availability

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <stdio.h>
#include <sys/time.h>
#include <mach/mach.h>

static double now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

typedef struct {
    const char *service;
    BOOL connectable;
    double connect_time_ms;
    const char *error;
    BOOL got_reply;
    const char *reply_info;
} ProbeResult;

// Probe a Mach service via raw XPC
static ProbeResult probe_xpc_service(const char *name) {
    ProbeResult r = {name, NO, 0, NULL, NO, NULL};

    double t0 = now_ms();
    xpc_connection_t conn = xpc_connection_create_mach_service(
        name, NULL, 0);

    if (!conn) {
        r.error = "xpc_connection_create_mach_service returned NULL";
        r.connect_time_ms = now_ms() - t0;
        return r;
    }

    __block BOOL gotError = NO;
    __block const char *errMsg = NULL;

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        if (xpc_get_type(event) == XPC_TYPE_ERROR) {
            if (event == XPC_ERROR_CONNECTION_INVALID) {
                gotError = YES;
                errMsg = "CONNECTION_INVALID";
            } else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
                gotError = YES;
                errMsg = "CONNECTION_INTERRUPTED";
            } else if (event == XPC_ERROR_TERMINATION_IMMINENT) {
                gotError = YES;
                errMsg = "TERMINATION_IMMINENT";
            }
        }
    });

    xpc_connection_resume(conn);
    r.connect_time_ms = now_ms() - t0;
    r.connectable = YES;

    // Send a simple ping message
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(msg, "ping", "test");

    __block xpc_object_t reply = NULL;
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t response) {
            reply = response;
            dispatch_semaphore_signal(sem);
        });

    // Wait up to 2 seconds
    long result = dispatch_semaphore_wait(sem,
        dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC));

    if (result == 0 && reply) {
        r.got_reply = YES;
        if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
            if (reply == XPC_ERROR_CONNECTION_INVALID) {
                r.reply_info = "ERROR:CONNECTION_INVALID (rejected)";
                r.connectable = NO;
            } else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                r.reply_info = "ERROR:CONNECTION_INTERRUPTED";
            } else {
                r.reply_info = "ERROR:other";
            }
        } else if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
            r.reply_info = xpc_copy_description(reply);
        } else {
            r.reply_info = xpc_copy_description(reply);
        }
    } else {
        r.reply_info = "TIMEOUT (2s)";
    }

    if (gotError) {
        r.error = errMsg;
    }

    xpc_connection_cancel(conn);
    return r;
}

// Probe a Mach service via NSXPCConnection
static void probe_nsxpc_service(const char *name) {
    @autoreleasepool {
        NSString *svcName = [NSString stringWithUTF8String:name];

        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:svcName options:0];

        if (!conn) {
            printf("  [NSXPC] %s: alloc returned nil\n", name);
            return;
        }

        // Set a dummy protocol (just to get the connection)
        // We'll catch the error on first message
        __block BOOL gotError = NO;
        __block NSString *errorStr = nil;

        conn.invalidationHandler = ^{
            gotError = YES;
            errorStr = @"invalidated";
        };
        conn.interruptionHandler = ^{
            gotError = YES;
            errorStr = @"interrupted";
        };

        double t0 = now_ms();
        @try {
            [conn resume];
            double t1 = now_ms();

            // Give it a moment
            usleep(100000); // 100ms

            if (gotError) {
                printf("  [NSXPC] %s: %s (%.1fms)\n", name,
                       [errorStr UTF8String], t1-t0);
            } else {
                printf("  [NSXPC] %s: CONNECTED (%.1fms) — no immediate rejection\n",
                       name, t1-t0);
            }
        } @catch (NSException *e) {
            printf("  [NSXPC] %s: EXCEPTION: %s\n", name,
                   [[e description] UTF8String]);
        }

        [conn invalidate];
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== Unsandboxed Root Daemon XPC Probe ===\n");
        printf("Phase 12.2 — PID: %d, UID: %d\n\n", getpid(), getuid());

        // Tier 1: High-value unsandboxed root daemons
        const char *tier1_services[] = {
            // remoted
            "com.apple.remoted.coredevice",
            // coreauthd
            "com.apple.LocalAuthentication.AuthenticationHintsProvider",
            // storagekitd
            "com.apple.storagekitd.dm",
            // syspolicyd (MIG port)
            "com.apple.security.AppleSystemPolicy.mig",
            // amfid
            "com.apple.amfi.nsxpc",
            // deviceinterfaced
            "com.apple.deviceinterfaced.tadfu-transport-server",
            // configd
            "com.apple.SystemConfiguration.configd",
            // powerd
            "com.apple.PowerManagement.control",
            // WirelessRadioManagerd
            "com.apple.WirelessRadioManager",
            // sysmond
            "com.apple.sysmond",
            // corecaptured
            "com.apple.corecaptured",
            // eligibilityd
            "com.apple.eligibilityd",
            // diskarbitrationd
            "com.apple.DiskArbitration.diskarbitrationd",
            // keybagd
            "com.apple.mobile.keybagd.xpc",
            // biometrickitd
            "com.apple.biometrickitd",
            // backupd
            "com.apple.backupd",
            // fairplayd
            "com.apple.fairplayd.xpc",
            // installd
            "com.apple.installd",
            // ospredictiond
            "com.apple.usernotifications.delegate.com.apple.osintelligence.notifications",
            // liquiddetectiond
            "com.apple.ldcm.ldcm-server",
            // XProtect
            "com.apple.XprotectFramework.PluginService",
            // firewall
            "com.apple.ALF.ApplicationFirewall.message",
            // logind
            "com.apple.logind",
            // launchservicesd
            "com.apple.coreservices.launchservicesd",
            // system_installd
            "com.apple.system_installd.CacheDelete",
            // memory maintenance
            "com.apple.mmaintenanced.server",
            NULL
        };

        printf("=== Raw XPC Connection Probe ===\n");
        printf("%-55s %5s %8s %s\n", "Service", "Conn?", "Time(ms)", "Reply/Error");
        printf("%-55s %5s %8s %s\n", "-------", "-----", "--------", "-----------");

        for (int i = 0; tier1_services[i]; i++) {
            ProbeResult r = probe_xpc_service(tier1_services[i]);
            printf("%-55s %5s %8.1f %s%s%s\n",
                   r.service,
                   r.connectable ? "YES" : "NO",
                   r.connect_time_ms,
                   r.reply_info ? r.reply_info : "",
                   r.error ? " [" : "",
                   r.error ? r.error : "");
            if (r.error && r.reply_info) printf("%s]\n", "");
        }

        // Also try NSXPC connections for the interesting ones
        printf("\n=== NSXPC Connection Probe (top targets) ===\n");
        const char *nsxpc_targets[] = {
            "com.apple.remoted.coredevice",
            "com.apple.LocalAuthentication.AuthenticationHintsProvider",
            "com.apple.storagekitd.dm",
            "com.apple.amfi.nsxpc",
            "com.apple.sysmond",
            "com.apple.eligibilityd",
            "com.apple.mobile.keybagd.xpc",
            "com.apple.PowerManagement.control",
            NULL
        };

        for (int i = 0; nsxpc_targets[i]; i++) {
            probe_nsxpc_service(nsxpc_targets[i]);
        }

        // Probe some services that may have extra endpoints
        printf("\n=== Additional Endpoint Discovery ===\n");
        {
            // Try common Apple XPC naming patterns for high-value daemons
            const char *extra_services[] = {
                // remoted variants
                "com.apple.remoted",
                "com.apple.remoted.xpc",
                "com.apple.remoted.lockdown",
                // coreauthd variants
                "com.apple.CoreAuthentication.daemon",
                "com.apple.CoreAuthentication.agent",
                "com.apple.LocalAuthentication",
                "com.apple.LocalAuthentication.EvaluationProvider",
                // storagekitd variants
                "com.apple.storagekitd",
                "com.apple.storagekitd.operator",
                // sysmond variants
                "com.apple.sysmond.cache",
                "com.apple.sysmond.reader",
                // powerd variants
                "com.apple.powerd",
                "com.apple.powerd.user",
                // configd variants
                "com.apple.SystemConfiguration.SCDynamicStore",
                "com.apple.SystemConfiguration.SCNetworkConnection",
                NULL
            };

            printf("%-55s %5s %8s %s\n", "Service", "Conn?", "Time(ms)", "Reply/Error");
            for (int i = 0; extra_services[i]; i++) {
                ProbeResult r = probe_xpc_service(extra_services[i]);
                printf("%-55s %5s %8.1f %s\n",
                       r.service,
                       r.connectable ? "YES" : "NO",
                       r.connect_time_ms,
                       r.reply_info ? r.reply_info : "");
            }
        }

        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
