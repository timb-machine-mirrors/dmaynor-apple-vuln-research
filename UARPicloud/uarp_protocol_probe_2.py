#!/usr/bin/env python3
"""
uarp_protocol_probe.py — UARP Protocol Message Probe
=====================================================
Version 1.0.0 — zero external dependencies

Follows up on uarp_xpc_probe.py findings:
  - 6 OPEN endpoints confirmed from uid=501
  - com.apple.MobileAccessoryUpdater.defaultClient OPEN despite entitled tier
  - 5 new services discovered in bootstrap registry but not yet probed

This script does three things:

  Phase 1  Probe the 5 new bootstrap services not in the first scan
  Phase 2  Send minimal protocol messages to each OPEN endpoint and
           classify the daemon's response — determines whether auth
           is enforced per-connection (on resume) or per-message
  Phase 3  Deep probe of defaultClient using AUDaemonProtocol method
           sequence, ordered safest-first, stopping at first drop

Response taxonomy for message probes
-------------------------------------
  DELIVERED       message sent; connection still alive after settle period
                  -> no per-message entitlement check, or check passed
  DROPPED_FAST    connection invalidated/interrupted within 500ms of send
                  -> auth enforced on first message (audit token check)
  XPC_ERROR       got NSError callback on remote proxy
                  -> method reached daemon, returned error (most useful)
  EXCEPTION       ObjC exception during serialisation
                  -> wrong interface / type mismatch
  TIMEOUT_ALIVE   sent, waited full timeout, still alive, no response
                  -> fire-and-forget method accepted silently

Usage
-----
  python3 uarp_protocol_probe.py [--verbose] [--timeout SECONDS]
                                 [--output-dir DIR]

Output
------
  ~/uarp_protocol_probe_<timestamp>.txt
  ~/uarp_protocol_probe_<timestamp>.json

Requirements
------------
  clang (Xcode CLT), Python 3.6+, macOS with UARP subsystem running
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field, asdict
from datetime import datetime
from pathlib import Path
from typing import Optional

# ---------------------------------------------------------------------------
# Constants
# ---------------------------------------------------------------------------

SCRIPT_VERSION = "1.0.1"
TIMESTAMP_FORMAT = "%Y%m%d_%H%M%S"
OUTPUT_DIR = Path.cwd() / "logs"

# New services found in bootstrap registry but not probed in phase 1
NEW_SERVICES: list[tuple[str, str]] = [
    ("com.apple.uarp.endpoint.control",           "endpoint"),
    ("com.apple.uarp.endpoint.transport",          "endpoint"),
    ("com.apple.uarppersonalization",              "personalization"),
    ("com.apple.uarpassetmanager.uarp",            "aam"),
    ("com.apple.uarpassetmanager.settings",        "aam"),
]

# Services confirmed OPEN in the previous probe (from report)
OPEN_SERVICES: list[tuple[str, str]] = [
    ("com.apple.accessoryupdater.uarp",                   "open"),
    ("com.apple.accessoryupdater.uarp.standaloneCommandListener", "open"),
    ("com.apple.accessoryupdater.observer",               "open"),
    ("com.apple.MobileAccessoryUpdater",                  "open"),
    ("com.apple.MobileAccessoryUpdater.defaultClient",    "entitled"),
    ("com.apple.accessoryupdater.launchauhelper",         "entitled"),
]

# Message probe safety ordering — safest (read/no-op) to least safe
# Format: (method_selector, description, safety_note)
# These are from AUDaemonProtocol type encodings in phase 0 probe output
AUDAEMON_PROBE_METHODS = [
    # Simplest: progress: takes a double, pure reporting, no state change
    ("progress_double",
     "progress: (double 0.0)",
     "Fire-and-forget progress report — no state mutation"),

    # log:format: — logging call, int level + NSString
    ("log_int_format_string",
     "log:format: (int 0, NSString @'')",
     "Logging call — observing if log methods are proxied"),

    # accessoryDisconnected: — takes an object, observable state change
    ("accessoryDisconnected_nil",
     "accessoryDisconnected: (nil)",
     "Disconnect notification with nil arg — safe, expects object"),

    # reportAnalytics:info: — analytics, two object args
    ("reportAnalytics_nil_nil",
     "reportAnalytics:info: (nil, nil)",
     "Analytics report — observing if analytics methods reach daemon"),

    # personalizationRequest: — higher value, object arg
    # Only sent if prior methods show DELIVERED
    ("personalizationRequest_nil",
     "personalizationRequest: (nil)",
     "Personalization trigger with nil — key target method"),
]

# AUServiceProtocol methods for standaloneCommandListener
AUSERVICE_PROBE_METHODS = [
    ("queryDeviceList_block",
     "queryDeviceList: (empty reply block)",
     "Query device list — read-only, reply block"),

    ("personalizationResponse_nil_nil_nil",
     "personalizationResponse:response:status: (nil, nil, nil)",
     "Personalization response injection"),
]

LIVENESS_TIMEOUT_SECONDS = 3.0
POST_SEND_SETTLE_SECONDS = 0.5

# ---------------------------------------------------------------------------
# ObjC source: new service liveness probe (same pattern as phase 1)
# ---------------------------------------------------------------------------

OBJC_LIVENESS_SOURCE = r"""
#import <Foundation/Foundation.h>

static double g_timeout_ms = 3000.0;

static void probe_service(NSString *serviceName) {
    __block NSString *state = @"UNKNOWN";
    __block NSString *note  = @"";
    __block double elapsed  = 0.0;

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    NSDate *startTime = [NSDate date];

    NSXPCConnection *conn =
        [[NSXPCConnection alloc] initWithMachServiceName:serviceName
                                                 options:0];
    if (!conn) {
        printf("%s|NO_SERVICE|0|initWithMachServiceName returned nil\n",
               [serviceName UTF8String]);
        return;
    }

    conn.invalidationHandler = ^{
        elapsed = -[startTime timeIntervalSinceNow] * 1000.0;
        state   = @"AUTH_GATE";
        note    = @"invalidated immediately";
        dispatch_semaphore_signal(sem);
    };
    conn.interruptionHandler = ^{
        elapsed = -[startTime timeIntervalSinceNow] * 1000.0;
        state   = @"INTERRUPTED";
        note    = @"daemon closed transport";
        dispatch_semaphore_signal(sem);
    };

    [conn resume];

    dispatch_time_t deadline = dispatch_time(
        DISPATCH_TIME_NOW,
        (int64_t)(g_timeout_ms * NSEC_PER_MSEC));
    long fired = dispatch_semaphore_wait(sem, deadline);

    if (fired != 0) {
        elapsed = -[startTime timeIntervalSinceNow] * 1000.0;
        state   = @"OPEN";
        note    = [NSString stringWithFormat:@"alive after %.0fms", g_timeout_ms];
    }

    [conn invalidate];
    conn = nil;

    printf("%s|%s|%.0f|%s\n",
           [serviceName UTF8String],
           [state UTF8String], elapsed,
           [note UTF8String]);
    fflush(stdout);
    [NSThread sleepForTimeInterval:0.15];
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        if (argc < 3) {
            fprintf(stderr, "Usage: %s <timeout_ms> <svc>...\n", argv[0]);
            return 1;
        }
        g_timeout_ms = atof(argv[1]);
        if (g_timeout_ms <= 0.0) g_timeout_ms = 3000.0;
        for (int i = 2; i < argc; i++) {
            probe_service([NSString stringWithUTF8String:argv[i]]);
        }
    }
    return 0;
}
"""

# ---------------------------------------------------------------------------
# ObjC source: protocol message probe
# ---------------------------------------------------------------------------
#
# This is the main new capability. For each OPEN endpoint we:
#  1. Attempt with NIL interface (raw connection) — see if daemon drops
#  2. Load the framework, look up the real protocol, wire up interface
#  3. Send each probe method in safety order
#  4. Stop sequence if connection drops
#
# Output format:
#   ENDPOINT|PHASE|METHOD_ID|RESULT|ELAPSED_MS|DETAIL
# RESULT in: DELIVERED, DROPPED_FAST, XPC_ERROR, EXCEPTION, TIMEOUT_ALIVE

OBJC_MESSAGE_PROBE_SOURCE = r"""
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <objc/message.h>
#import <dlfcn.h>

/* ── Timing ── */
static double g_settle_ms  = 500.0;
static double g_timeout_ms = 3000.0;

/* ── Output ── */
static void emit(const char *ep, const char *phase,
                 const char *method, const char *result,
                 double elapsed, const char *detail) {
    printf("%s|%s|%s|%s|%.0f|%s\n",
           ep, phase, method, result, elapsed, detail);
    fflush(stdout);
}

/* ── Connection state tracker ── */
typedef struct {
    BOOL        invalidated;
    BOOL        interrupted;
    double      elapsed_ms;
    dispatch_semaphore_t sem;
    NSDate     *start;
} ConnState;

static NSXPCConnection *make_conn(const char *svc_cstr,
                                  ConnState *cs,
                                  Protocol *proto) {
    NSString *svc = [NSString stringWithUTF8String:svc_cstr];
    NSXPCConnection *conn =
        [[NSXPCConnection alloc] initWithMachServiceName:svc options:0];
    if (!conn) return nil;

    cs->invalidated = NO;
    cs->interrupted = NO;
    cs->elapsed_ms  = 0.0;
    cs->sem         = dispatch_semaphore_create(0);
    cs->start       = [NSDate date];

    conn.invalidationHandler = ^{
        cs->elapsed_ms  = -[cs->start timeIntervalSinceNow] * 1000.0;
        cs->invalidated = YES;
        dispatch_semaphore_signal(cs->sem);
    };
    conn.interruptionHandler = ^{
        cs->elapsed_ms  = -[cs->start timeIntervalSinceNow] * 1000.0;
        cs->interrupted = YES;
        dispatch_semaphore_signal(cs->sem);
    };

    if (proto) {
        NSXPCInterface *iface = [NSXPCInterface interfaceWithProtocol:proto];
        conn.remoteObjectInterface = iface;
    }
    [conn resume];
    return conn;
}

/* Wait settle_ms; return YES if still alive */
static BOOL wait_settle(ConnState *cs, double settle_ms) {
    dispatch_time_t t = dispatch_time(DISPATCH_TIME_NOW,
        (int64_t)(settle_ms * NSEC_PER_MSEC));
    long fired = dispatch_semaphore_wait(cs->sem, t);
    return (fired != 0);  /* timed out == still alive */
}

/* ── Framework + protocol loader ── */
static Protocol *load_protocol(const char *fw_path, const char *proto_name) {
    void *handle = dlopen(fw_path, RTLD_NOW | RTLD_GLOBAL);
    if (!handle) return nil;
    return NSProtocolFromString(
        [NSString stringWithUTF8String:proto_name]);
}

/* ════════════════════════════════════════════════
   Phase A: nil-interface raw connection probe
   Does the daemon drop on an untyped connection?
   ════════════════════════════════════════════════ */
static void probe_nil_interface(const char *svc) {
    ConnState cs;
    NSXPCConnection *conn = make_conn(svc, &cs, nil);
    if (!conn) {
        emit(svc, "A_nil_iface", "connect", "NO_SERVICE", 0, "conn is nil");
        return;
    }

    BOOL alive = wait_settle(&cs, g_settle_ms);
    double el  = -[cs.start timeIntervalSinceNow] * 1000.0;

    if (alive) {
        emit(svc, "A_nil_iface", "connect", "OPEN",
             el, "no drop on nil-interface connection");
    } else if (cs.invalidated) {
        emit(svc, "A_nil_iface", "connect", "AUTH_GATE",
             cs.elapsed_ms, "invalidated with nil interface");
    } else {
        emit(svc, "A_nil_iface", "connect", "INTERRUPTED",
             cs.elapsed_ms, "interrupted with nil interface");
    }
    [conn invalidate];
    conn = nil;
    [NSThread sleepForTimeInterval:0.1];
}

/* ════════════════════════════════════════════════
   AUDaemonProtocol methods
   (from runtime type encoding inventory)
   ════════════════════════════════════════════════ */

/* Local @protocol matching AUDaemonProtocol signatures exactly.
   We define it locally so we can call methods without the framework
   being loaded first — if the framework IS loaded the ObjC runtime
   will merge them into the same protocol object. */
@protocol AUDaemonProbe <NSObject>
@required
- (void)progress:(double)progress;
- (void)accessoryDisconnected:(id)accessory;
- (void)log:(int)level format:(NSString *)format;
- (void)personalizationRequest:(id)request;
- (void)reportAnalytics:(id)analytics info:(id)info;
- (void)didApply:(BOOL)success info:(id)info error:(id)error;
- (void)didBootstrap:(BOOL)success info:(id)info error:(id)error;
- (void)didDownload:(BOOL)success info:(id)info error:(id)error;
- (void)didFind:(BOOL)success info:(id)info
  updateAvailable:(BOOL)avail needsDownload:(BOOL)needs error:(id)error;
- (void)didFinish:(BOOL)success info:(id)info error:(id)error;
- (void)didPrepare:(BOOL)success info:(id)info error:(id)error;
@optional
- (void)issueNotification:(id)notification;
@end

/* AUServiceProtocol */
@protocol AUServiceProbe <NSObject>
@required
- (void)queryDeviceList:(void(^)(id))reply;
- (void)personalizationResponse:(id)resp
                       response:(id)response
                         status:(id)status;
- (void)deviceClassAttached:(id)deviceClass
                    options:(id)options
                  withReply:(void(^)(id))reply;
@end

/* MobileAccessoryUpdaterDelegate */
@protocol MAUDelegateProbe <NSObject>
@required
- (void)deviceClassAttached:(id)deviceClass;
- (void)stepComplete:(id)step
         deviceClass:(id)cls
          successful:(BOOL)ok
                info:(id)info
               error:(id)err;
@end

static void probe_audaemon(const char *svc, Protocol *proto) {
    /* Use local protocol if runtime one not available */
    Protocol *use_proto = proto ?
        proto : @protocol(AUDaemonProbe);

    ConnState cs;
    NSXPCConnection *conn = make_conn(svc, &cs, use_proto);
    if (!conn) {
        emit(svc, "B_proto", "connect", "NO_SERVICE", 0, "conn is nil");
        return;
    }

    /* Wait for initial settle */
    BOOL alive = wait_settle(&cs, g_settle_ms);
    if (!alive) {
        emit(svc, "B_proto", "connect", cs.invalidated ? "AUTH_GATE" : "INTERRUPTED",
             cs.elapsed_ms, "dropped before first message");
        [conn invalidate];
        return;
    }

    emit(svc, "B_proto", "connect", "OPEN",
         -[cs.start timeIntervalSinceNow] * 1000.0,
         "connection alive after settle");

    /* Reinitialise semaphore for per-message tracking */
#define RESET_SEM() cs.sem = dispatch_semaphore_create(0); \
                    cs.invalidated = NO; cs.interrupted = NO;

    /* Helper: wait settle_ms after a send */
#define SEND_AND_RECORD(method_id, send_expr) \
    do { \
        RESET_SEM() \
        NSDate *t0 = [NSDate date]; \
        __block NSError *xpc_err = nil; \
        @try { \
            id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *e) { \
                xpc_err = e; \
                dispatch_semaphore_signal(cs.sem); \
            }]; \
            send_expr; \
        } @catch (NSException *ex) { \
            emit(svc, "B_proto", method_id, "EXCEPTION", \
                 -[t0 timeIntervalSinceNow] * 1000.0, \
                 [[ex reason] UTF8String] ?: "unknown"); \
            break; \
        } \
        BOOL a = wait_settle(&cs, g_settle_ms); \
        double el = -[t0 timeIntervalSinceNow] * 1000.0; \
        if (!a && cs.invalidated) { \
            emit(svc, "B_proto", method_id, "DROPPED_FAST", \
                 cs.elapsed_ms, "connection invalidated after send"); \
            goto done; \
        } else if (!a && cs.interrupted) { \
            emit(svc, "B_proto", method_id, "DROPPED_FAST", \
                 cs.elapsed_ms, "connection interrupted after send"); \
            goto done; \
        } else if (xpc_err) { \
            emit(svc, "B_proto", method_id, "XPC_ERROR", el, \
                 [[xpc_err localizedDescription] UTF8String] ?: "?"); \
        } else { \
            emit(svc, "B_proto", method_id, "DELIVERED", el, \
                 "send completed, connection alive"); \
        } \
    } while (0);

    SEND_AND_RECORD("progress_0.0",
        [(id<AUDaemonProbe>)proxy progress:0.0])

    SEND_AND_RECORD("log_0_empty",
        [(id<AUDaemonProbe>)proxy log:0 format:@""])

    SEND_AND_RECORD("accessoryDisconnected_nil",
        [(id<AUDaemonProbe>)proxy accessoryDisconnected:nil])

    SEND_AND_RECORD("reportAnalytics_nil_nil",
        [(id<AUDaemonProbe>)proxy reportAnalytics:nil info:nil])

    SEND_AND_RECORD("personalizationRequest_nil",
        [(id<AUDaemonProbe>)proxy personalizationRequest:nil])

    SEND_AND_RECORD("didFind_NO_nil_NO_NO_nil",
        [(id<AUDaemonProbe>)proxy didFind:NO info:nil
             updateAvailable:NO needsDownload:NO error:nil])

    SEND_AND_RECORD("issueNotification_nil",
        [(id<AUDaemonProbe>)proxy issueNotification:nil])

done:
    [conn invalidate];
    conn = nil;
    [NSThread sleepForTimeInterval:0.2];

#undef RESET_SEM
#undef SEND_AND_RECORD
}

static void probe_auservice(const char *svc, Protocol *proto) {
    Protocol *use_proto = proto ? proto : @protocol(AUServiceProbe);

    ConnState cs;
    NSXPCConnection *conn = make_conn(svc, &cs, use_proto);
    if (!conn) {
        emit(svc, "C_service", "connect", "NO_SERVICE", 0, "conn is nil");
        return;
    }

    BOOL alive = wait_settle(&cs, g_settle_ms);
    if (!alive) {
        emit(svc, "C_service", "connect",
             cs.invalidated ? "AUTH_GATE" : "INTERRUPTED",
             cs.elapsed_ms, "dropped before first message");
        [conn invalidate];
        return;
    }

    emit(svc, "C_service", "connect", "OPEN",
         -[cs.start timeIntervalSinceNow] * 1000.0, "alive after settle");

    /* queryDeviceList — read-only, uses reply block */
    cs.sem = dispatch_semaphore_create(0);
    cs.invalidated = NO; cs.interrupted = NO;
    __block id device_list_result = nil;
    __block NSError *xpc_err = nil;
    NSDate *t0 = [NSDate date];

    @try {
        id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *e) {
            xpc_err = e;
            dispatch_semaphore_signal(cs.sem);
        }];
        [(id<AUServiceProbe>)proxy queryDeviceList:^(id list) {
            device_list_result = list;
            dispatch_semaphore_signal(cs.sem);
        }];
    } @catch (NSException *ex) {
        emit(svc, "C_service", "queryDeviceList", "EXCEPTION",
             -[t0 timeIntervalSinceNow] * 1000.0,
             [[ex reason] UTF8String] ?: "unknown");
        goto svc_done;
    }

    {
        dispatch_time_t dl = dispatch_time(DISPATCH_TIME_NOW,
            (int64_t)(g_timeout_ms * NSEC_PER_MSEC));
        long fired = dispatch_semaphore_wait(cs.sem, dl);
        double el  = -[t0 timeIntervalSinceNow] * 1000.0;

        if (!fired) {
            /* Got a response within timeout */
            if (cs.invalidated) {
                emit(svc, "C_service", "queryDeviceList", "DROPPED_FAST",
                     cs.elapsed_ms, "invalidated while waiting for reply");
            } else if (cs.interrupted) {
                emit(svc, "C_service", "queryDeviceList", "DROPPED_FAST",
                     cs.elapsed_ms, "interrupted while waiting for reply");
            } else if (xpc_err) {
                emit(svc, "C_service", "queryDeviceList", "XPC_ERROR", el,
                     [[xpc_err localizedDescription] UTF8String] ?: "?");
            } else {
                NSString *detail = device_list_result ?
                    [NSString stringWithFormat:@"REPLY_RECEIVED: %@",
                     [device_list_result description]] :
                    @"reply block called with nil";
                emit(svc, "C_service", "queryDeviceList", "REPLY_RECEIVED",
                     el, [detail UTF8String]);
            }
        } else {
            emit(svc, "C_service", "queryDeviceList", "TIMEOUT_ALIVE",
                 el, "no reply within timeout, connection still alive");
        }
    }

svc_done:
    [conn invalidate];
    conn = nil;
    [NSThread sleepForTimeInterval:0.2];
}

/* ════════════════════════════════════════════════
   Phase D: raw message send without any interface
   Uses NSInvocation to probe method dispatch
   ════════════════════════════════════════════════ */
static void probe_raw_message(const char *svc, SEL sel,
                               const char *method_id,
                               NSString *desc) {
    ConnState cs;
    NSXPCConnection *conn = make_conn(svc, &cs, nil);
    if (!conn) {
        emit(svc, "D_raw", method_id, "NO_SERVICE", 0, "conn is nil");
        return;
    }

    BOOL alive = wait_settle(&cs, g_settle_ms);
    if (!alive) {
        emit(svc, "D_raw", method_id,
             cs.invalidated ? "AUTH_GATE" : "INTERRUPTED",
             cs.elapsed_ms, "dropped before raw send");
        [conn invalidate];
        return;
    }

    cs.sem = dispatch_semaphore_create(0);
    cs.invalidated = NO; cs.interrupted = NO;
    NSDate *t0 = [NSDate date];

    @try {
        id proxy = [conn remoteObjectProxy];
        /* performSelector:withObject: for single-arg selectors */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Warc-performSelector-leaks"
        if ([proxy respondsToSelector:sel]) {
            [proxy performSelector:sel withObject:nil];
        } else {
            /* Force-send via objc_msgSend — proxy always responds */
            ((void(*)(id,SEL,id))objc_msgSend)(proxy, sel, nil);
        }
#pragma clang diagnostic pop
    } @catch(NSException *ex) {
        emit(svc, "D_raw", method_id, "EXCEPTION",
             -[t0 timeIntervalSinceNow] * 1000.0,
             [[ex reason] UTF8String] ?: "unknown");
        [conn invalidate];
        return;
    }

    BOOL a2 = wait_settle(&cs, g_settle_ms);
    double el = -[t0 timeIntervalSinceNow] * 1000.0;

    if (!a2 && cs.invalidated) {
        emit(svc, "D_raw", method_id, "DROPPED_FAST",
             cs.elapsed_ms, "invalidated after raw send");
    } else if (!a2 && cs.interrupted) {
        emit(svc, "D_raw", method_id, "DROPPED_FAST",
             cs.elapsed_ms, "interrupted after raw send");
    } else {
        emit(svc, "D_raw", method_id, "DELIVERED",
             el, "raw message survived settle period");
    }

    [conn invalidate];
    conn = nil;
    [NSThread sleepForTimeInterval:0.2];
}

/* ════════════════════════════════════════════════
   main
   argv: <settle_ms> <timeout_ms> <svc1> [<svc2>...]
   ════════════════════════════════════════════════ */
int main(int argc, const char *argv[]) {
    @autoreleasepool {
        if (argc < 4) {
            fprintf(stderr,
                "Usage: %s <settle_ms> <timeout_ms> <svc>...\n", argv[0]);
            return 1;
        }

        g_settle_ms  = atof(argv[1]);
        g_timeout_ms = atof(argv[2]);
        if (g_settle_ms  <= 0.0) g_settle_ms  = 500.0;
        if (g_timeout_ms <= 0.0) g_timeout_ms = 3000.0;

        /* Load MobileAccessoryUpdater framework once */
        static const char *fw =
            "/System/Library/PrivateFrameworks/"
            "MobileAccessoryUpdater.framework/"
            "MobileAccessoryUpdater";
        void *fw_handle = dlopen(fw, RTLD_NOW | RTLD_GLOBAL);
        if (!fw_handle) {
            fprintf(stderr, "[warn] framework load failed: %s\n", dlerror());
        }

        Protocol *p_daemon  = NSProtocolFromString(@"AUDaemonProtocol");
        Protocol *p_service = NSProtocolFromString(@"AUServiceProtocol");

        if (p_daemon) {
            fprintf(stderr, "[info] AUDaemonProtocol loaded from runtime\n");
        } else {
            fprintf(stderr, "[info] AUDaemonProtocol not in runtime, using local\n");
            p_daemon = @protocol(AUDaemonProbe);
        }

        for (int i = 3; i < argc; i++) {
            const char *svc = argv[i];
            fprintf(stderr, "\n[probe] %s\n", svc);
            fflush(stderr);

            /* A: nil interface */
            probe_nil_interface(svc);

            /* B: AUDaemonProtocol message sequence */
            probe_audaemon(svc, p_daemon);

            /* C: AUServiceProtocol — queryDeviceList with reply block */
            probe_auservice(svc, p_service ? p_service : nil);

            /* D: raw selector send — personalizationRequest: */
            probe_raw_message(svc,
                @selector(personalizationRequest:),
                "personalizationRequest_raw",
                @"personalizationRequest: via raw objc_msgSend");

            printf("---END_SVC---\n");
            fflush(stdout);
        }
    }
    return 0;
}
"""

# ---------------------------------------------------------------------------
# Data model
# ---------------------------------------------------------------------------

@dataclass
class LivenessResult:
    service_name: str
    tier: str
    state: str = "UNKNOWN"
    elapsed_ms: float = 0.0
    note: str = ""


@dataclass
class MessageResult:
    service_name: str
    phase: str
    method_id: str
    result: str = "UNKNOWN"
    elapsed_ms: float = 0.0
    detail: str = ""


@dataclass
class ProbeReport:
    script_version: str = SCRIPT_VERSION
    timestamp: str = ""
    hostname: str = ""
    os_version: str = ""
    hw_model: str = ""
    uid: int = 0
    euid: int = 0
    new_service_liveness: list[LivenessResult] = field(default_factory=list)
    message_results: list[MessageResult] = field(default_factory=list)
    summary: dict = field(default_factory=dict)


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def run(args: list[str], timeout: float = 30.0,
        input_text: Optional[str] = None) -> tuple[int, str, str]:
    try:
        r = subprocess.run(
            args, capture_output=True, text=True,
            timeout=timeout, input=input_text,
        )
        return r.returncode, r.stdout, r.stderr
    except subprocess.TimeoutExpired:
        return -1, "", f"timeout after {timeout}s"
    except FileNotFoundError:
        return -1, "", f"not found: {args[0]}"
    except Exception as e:
        return -1, "", str(e)


def banner(text: str) -> str:
    line = "=" * 70
    return f"\n{line}\n  {text}\n{line}"


def log(msg: str, v: bool = False, verbose: bool = False) -> None:
    if v and not verbose:
        return
    ts = datetime.now().strftime("%H:%M:%S.%f")[:-3]
    print(f"[{ts}] {msg}")


def compile_helper(src: str, out_path: str,
                   extra_flags: Optional[list[str]] = None) -> tuple[bool, str]:
    """Compile an ObjC helper. Returns (success, error)."""
    with tempfile.NamedTemporaryFile(suffix=".m", mode="w", delete=False) as f:
        f.write(src)
        src_path = f.name

    flags = ["clang", "-fobjc-arc", "-framework", "Foundation",
             "-O0", "-o", out_path, src_path]
    if extra_flags:
        flags.extend(extra_flags)

    rc, stdout, stderr = run(flags, timeout=30.0)
    os.unlink(src_path)
    return (rc == 0), stderr.strip()


def sysinfo() -> dict[str, str]:
    info: dict[str, str] = {}
    for cmd, key in [
        (["sw_vers", "-productVersion"], "os_version"),
        (["hostname"], "hostname"),
        (["sysctl", "-n", "hw.model"], "hw_model"),
    ]:
        rc, out, _ = run(cmd, timeout=5.0)
        info[key] = out.strip() if rc == 0 else "unknown"
    return info


# ---------------------------------------------------------------------------
# Phase 1: New service liveness probe
# ---------------------------------------------------------------------------

def phase_new_services(
    timeout_seconds: float,
    verbose: bool = False,
) -> list[LivenessResult]:
    log(banner("Phase 1 - New Service Liveness Probe"))
    log("  Services from bootstrap registry not probed in phase 0:")
    for svc, tier in NEW_SERVICES:
        log(f"    [{tier:15s}]  {svc}")

    with tempfile.NamedTemporaryFile(suffix="_liveness", delete=False) as f:
        helper_path = f.name

    log("\n  Compiling liveness probe helper...")
    ok, err = compile_helper(OBJC_LIVENESS_SOURCE, helper_path)
    if not ok:
        log(f"  COMPILE ERROR: {err}")
        os.unlink(helper_path)
        return [
            LivenessResult(service_name=s, tier=t, state="COMPILE_ERR")
            for s, t in NEW_SERVICES
        ]

    log("  Compiled OK.")
    svc_names = [s for s, _ in NEW_SERVICES]
    tier_map  = {s: t for s, t in NEW_SERVICES}
    timeout_ms = int(timeout_seconds * 1000)

    rc, stdout, stderr = run(
        [helper_path, str(timeout_ms)] + svc_names,
        timeout=timeout_seconds * len(svc_names) + 10.0,
    )
    try:
        os.unlink(helper_path)
    except OSError:
        pass

    results: list[LivenessResult] = []
    parsed: dict[str, LivenessResult] = {}

    for line in stdout.strip().splitlines():
        parts = line.split("|", 3)
        if len(parts) < 4:
            continue
        svc, state, elapsed_str, note = parts
        try:
            elapsed = float(elapsed_str)
        except ValueError:
            elapsed = 0.0
        r = LivenessResult(
            service_name=svc.strip(),
            tier=tier_map.get(svc.strip(), "?"),
            state=state.strip(),
            elapsed_ms=elapsed,
            note=note.strip(),
        )
        parsed[svc.strip()] = r

    for svc, tier in NEW_SERVICES:
        r = parsed.get(svc, LivenessResult(service_name=svc, tier=tier, state="UNKNOWN"))
        results.append(r)
        indicator = {
            "OPEN":       "OK   OPEN          <- ADD TO MESSAGE PROBE",
            "AUTH_GATE":  "NO   AUTH_GATE",
            "INTERRUPTED":"~~   INTERRUPTED   <- PROTOCOL EXPECTED",
            "NO_SERVICE": "--   NO_SERVICE",
        }.get(r.state, f"?? {r.state}")
        log(f"  [{r.tier:15s}]  {indicator:42s}  {svc}")

    return results


# ---------------------------------------------------------------------------
# Phase 2: Protocol message probe on OPEN endpoints
# ---------------------------------------------------------------------------

def phase_message_probe(
    open_services: list[tuple[str, str]],
    new_open_services: list[LivenessResult],
    settle_seconds: float,
    timeout_seconds: float,
    verbose: bool = False,
) -> list[MessageResult]:
    log(banner("Phase 2 - Protocol Message Probe on OPEN Endpoints"))

    # Combine confirmed-open services with newly discovered open ones
    targets: list[tuple[str, str]] = list(open_services)
    for r in new_open_services:
        if r.state == "OPEN":
            targets.append((r.service_name, r.tier))
            log(f"  Adding newly confirmed OPEN service: {r.service_name}")

    if not targets:
        log("  No OPEN services to probe.")
        return []

    log(f"\n  Targets ({len(targets)}):")
    for svc, tier in targets:
        log(f"    [{tier:9s}]  {svc}")

    with tempfile.NamedTemporaryFile(suffix="_msgprobe", delete=False) as f:
        helper_path = f.name

    log("\n  Compiling protocol message probe helper...")
    ok, err = compile_helper(OBJC_MESSAGE_PROBE_SOURCE, helper_path)
    if not ok:
        log(f"  COMPILE ERROR:\n{err}")
        os.unlink(helper_path)
        return [
            MessageResult(
                service_name=svc,
                phase="compile",
                method_id="all",
                result="COMPILE_ERR",
                detail=err[:120],
            )
            for svc, _ in targets
        ]

    log("  Compiled OK.")

    settle_ms  = int(settle_seconds  * 1000)
    timeout_ms = int(timeout_seconds * 1000)
    svc_names  = [s for s, _ in targets]

    # Estimate: per service = 7 messages * (settle + overhead)
    wall_estimate = len(targets) * 7 * (settle_seconds + 0.5)
    log(f"\n  Estimated wall-clock: ~{wall_estimate:.0f}s")
    log(f"  Settle per message: {settle_seconds}s  Timeout: {timeout_seconds}s\n")

    all_results: list[MessageResult] = []
    stdout_lines: list[str] = []

    # Run each service separately for better progress reporting
    for idx, (svc, tier) in enumerate(targets, 1):
        log(f"  [{idx:02d}/{len(targets):02d}]  {svc}  [{tier}]")
        svc_timeout = 7 * (settle_seconds + timeout_seconds + 1.0) + 10.0

        rc, stdout, stderr = run(
            [helper_path, str(settle_ms), str(timeout_ms), svc],
            timeout=svc_timeout,
        )

        if stderr.strip() and verbose:
            for line in stderr.strip().splitlines():
                log(f"         stderr: {line}", v=True, verbose=verbose)

        svc_results: list[MessageResult] = []
        for line in stdout.strip().splitlines():
            if line == "---END_SVC---":
                break
            parts = line.split("|", 5)
            if len(parts) < 6:
                continue
            endpoint, phase, method_id, result, elapsed_str, detail = parts
            try:
                elapsed = float(elapsed_str)
            except ValueError:
                elapsed = 0.0
            mr = MessageResult(
                service_name=endpoint.strip(),
                phase=phase.strip(),
                method_id=method_id.strip(),
                result=result.strip(),
                elapsed_ms=elapsed,
                detail=detail.strip(),
            )
            svc_results.append(mr)
            all_results.append(mr)

        # Print per-service summary
        for mr in svc_results:
            result_indicator = {
                "OPEN":           "  OPEN",
                "AUTH_GATE":      "  AUTH_GATE",
                "INTERRUPTED":    "  INTERRUPTED",
                "NO_SERVICE":     "  NO_SERVICE",
                "DELIVERED":      "  DELIVERED   <- method reached daemon",
                "DROPPED_FAST":   "  DROPPED     <- auth on first message",
                "XPC_ERROR":      "  XPC_ERROR   <- method dispatched, error returned",
                "REPLY_RECEIVED": "  REPLY       <- daemon responded to query",
                "TIMEOUT_ALIVE":  "  TIMEOUT     <- no response, still alive",
                "EXCEPTION":      "  EXCEPTION",
                "COMPILE_ERR":    "  COMPILE_ERR",
            }.get(mr.result, f"  {mr.result}")
            log(f"         {mr.phase:12s}  {mr.method_id:35s}  {result_indicator}")
            if mr.detail and verbose:
                log(f"                  {mr.detail}")

    try:
        os.unlink(helper_path)
    except OSError:
        pass

    return all_results


# ---------------------------------------------------------------------------
# Summary
# ---------------------------------------------------------------------------

def build_summary(
    liveness: list[LivenessResult],
    messages: list[MessageResult],
) -> dict:
    # Liveness
    new_open = [r.service_name for r in liveness if r.state == "OPEN"]
    new_interrupted = [r.service_name for r in liveness if r.state == "INTERRUPTED"]

    # Messages: highest-value results
    delivered = [m for m in messages if m.result == "DELIVERED"]
    xpc_errors = [m for m in messages if m.result == "XPC_ERROR"]
    replies = [m for m in messages if m.result == "REPLY_RECEIVED"]
    dropped = [m for m in messages if m.result == "DROPPED_FAST"]

    findings: list[str] = []

    if replies:
        for m in replies:
            findings.append(
                f"REPLY_RECEIVED: {m.service_name} / {m.method_id} "
                f"[{m.detail[:60]}]"
            )

    if xpc_errors:
        for m in xpc_errors:
            findings.append(
                f"XPC_ERROR (method reached daemon): "
                f"{m.service_name} / {m.method_id} [{m.detail[:60]}]"
            )

    if delivered:
        # Group by service, show which methods were delivered
        by_svc: dict[str, list[str]] = {}
        for m in delivered:
            by_svc.setdefault(m.service_name, []).append(m.method_id)
        for svc, methods in by_svc.items():
            findings.append(
                f"DELIVERED to {svc}: {', '.join(methods)}"
            )

    if new_open:
        for svc in new_open:
            findings.append(f"NEW OPEN endpoint: {svc}")

    # Auth posture analysis
    # If any method on defaultClient is DELIVERED → no per-message auth
    defaultclient_methods = [
        m for m in messages
        if "defaultClient" in m.service_name
        and m.result in ("DELIVERED", "XPC_ERROR", "REPLY_RECEIVED")
    ]
    if defaultclient_methods:
        findings.append(
            "AUTH POSTURE: defaultClient accepts messages from uid=501 "
            "(no per-message entitlement enforcement)"
        )
    elif any(
        m.service_name and "defaultClient" in m.service_name
        and m.result == "DROPPED_FAST"
        for m in messages
    ):
        findings.append(
            "AUTH POSTURE: defaultClient drops on first message "
            "(audit token checked per-message)"
        )

    return {
        "new_services_open": new_open,
        "new_services_interrupted": new_interrupted,
        "messages_delivered": len(delivered),
        "messages_xpc_error": len(xpc_errors),
        "messages_replied": len(replies),
        "messages_dropped_fast": len(dropped),
        "priority_findings": findings,
    }


# ---------------------------------------------------------------------------
# Report
# ---------------------------------------------------------------------------

def write_reports(report: ProbeReport, out_dir: Path) -> tuple[Path, Path]:
    ts = datetime.now().strftime(TIMESTAMP_FORMAT)
    txt_path  = out_dir / f"uarp_protocol_probe_{ts}.txt"
    json_path = out_dir / f"uarp_protocol_probe_{ts}.json"

    sep = "=" * 70
    lines: list[str] = [
        f"UARP Protocol Message Probe  v{report.script_version}",
        f"Timestamp:   {report.timestamp}",
        f"Host:        {report.hostname}",
        f"OS:          {report.os_version}  ({report.hw_model})",
        f"uid/euid:    {report.uid}/{report.euid}",
        "",
    ]

    lines += [sep, "PHASE 1 — NEW SERVICE LIVENESS", sep]
    for r in report.new_service_liveness:
        lines.append(
            f"  {r.state:12s}  {r.elapsed_ms:6.0f}ms  "
            f"[{r.tier:15s}]  {r.service_name}"
        )
        if r.note:
            lines.append(f"               {r.note}")

    lines += ["", sep, "PHASE 2 — PROTOCOL MESSAGE RESULTS", sep]

    # Group by service
    from collections import defaultdict
    by_svc: dict[str, list[MessageResult]] = defaultdict(list)
    for m in report.message_results:
        by_svc[m.service_name].append(m)

    for svc, results in by_svc.items():
        lines.append(f"\n  [{svc}]")
        for m in results:
            lines.append(
                f"    {m.phase:12s}  {m.method_id:35s}  "
                f"{m.result:16s}  {m.elapsed_ms:6.0f}ms"
            )
            if m.detail:
                lines.append(f"                 {m.detail}")

    lines += ["", sep, "SUMMARY", sep]
    s = report.summary
    lines.append(f"  New OPEN services:      {len(s.get('new_services_open', []))}")
    lines.append(f"  New INTERRUPTED:        {len(s.get('new_services_interrupted', []))}")
    lines.append(f"  Messages DELIVERED:     {s.get('messages_delivered', 0)}")
    lines.append(f"  XPC_ERROR (dispatched): {s.get('messages_xpc_error', 0)}")
    lines.append(f"  REPLY_RECEIVED:         {s.get('messages_replied', 0)}")
    lines.append(f"  DROPPED_FAST:           {s.get('messages_dropped_fast', 0)}")
    lines.append("")

    findings = s.get("priority_findings", [])
    if findings:
        lines.append("  PRIORITY FINDINGS:")
        for f_ in findings:
            lines.append(f"    * {f_}")
    else:
        lines.append("  No high-value results.")

    txt_path.write_text("\n".join(lines), encoding="utf-8")
    json_path.write_text(
        json.dumps(asdict(report), indent=2, default=str), encoding="utf-8"
    )
    return txt_path, json_path


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(
        description="UARP protocol message probe - zero pip deps",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )
    p.add_argument("--verbose", "-v", action="store_true")
    p.add_argument("--timeout", type=float, default=LIVENESS_TIMEOUT_SECONDS,
                   metavar="SECONDS",
                   help=f"XPC timeout (default: {LIVENESS_TIMEOUT_SECONDS}s)")
    p.add_argument("--settle", type=float, default=POST_SEND_SETTLE_SECONDS,
                   metavar="SECONDS",
                   help=f"Post-send settle period (default: {POST_SEND_SETTLE_SECONDS}s)")
    p.add_argument("--output-dir", type=Path, default=OUTPUT_DIR)
    return p.parse_args()


def main() -> int:
    args = parse_args()
    v = args.verbose

    print(f"\n{'=' * 70}")
    print(f"  UARP Protocol Message Probe  v{SCRIPT_VERSION}")
    print(f"  uid={os.getuid()}  euid={os.geteuid()}"
          f"  timeout={args.timeout}s  settle={args.settle}s")
    print(f"{'=' * 70}\n")

    si = sysinfo()
    log(f"Host:   {si['hostname']}")
    log(f"OS:     {si['os_version']}")
    log(f"Model:  {si['hw_model']}")

    report = ProbeReport(
        timestamp=datetime.now().isoformat(),
        hostname=si["hostname"],
        os_version=si["os_version"],
        hw_model=si["hw_model"],
        uid=os.getuid(),
        euid=os.geteuid(),
    )

    # Phase 1: new services
    report.new_service_liveness = phase_new_services(
        timeout_seconds=args.timeout,
        verbose=v,
    )

    # Phase 2: message probe on all OPEN endpoints
    report.message_results = phase_message_probe(
        open_services=OPEN_SERVICES,
        new_open_services=report.new_service_liveness,
        settle_seconds=args.settle,
        timeout_seconds=args.timeout,
        verbose=v,
    )

    report.summary = build_summary(
        liveness=report.new_service_liveness,
        messages=report.message_results,
    )

    # Terminal summary
    log(banner("RESULTS SUMMARY"))
    s = report.summary
    log(f"  DELIVERED:         {s.get('messages_delivered', 0)}  "
        f"<- methods that reached the daemon")
    log(f"  XPC_ERROR:         {s.get('messages_xpc_error', 0)}  "
        f"<- dispatched, error returned")
    log(f"  REPLY_RECEIVED:    {s.get('messages_replied', 0)}  "
        f"<- daemon responded to query")
    log(f"  DROPPED_FAST:      {s.get('messages_dropped_fast', 0)}  "
        f"<- auth on first message")
    log("")
    for finding in s.get("priority_findings", []):
        log(f"  * {finding}")

    args.output_dir.mkdir(parents=True, exist_ok=True)
    txt, jsn = write_reports(report, args.output_dir)
    log(f"\n  Report:  {txt}")
    log(f"  JSON:    {jsn}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
