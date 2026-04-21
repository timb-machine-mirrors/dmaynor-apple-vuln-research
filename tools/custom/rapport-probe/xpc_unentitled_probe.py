#!/usr/bin/env python3
"""
XPC unentitled connection probe for rapportd's 11 user-domain mach endpoints.

Purpose: for each mach service rapportd publishes, attempt an unprivileged
xpc_connection from a regular user process with NO special entitlements.
Record whether the connection is accepted, whether a ping is routed, and
what error rapportd (or launchd) returns. Watch unified log for
'Missing entitlement' markers to identify the gate keyword.

Safety: read-only — we only send an xpc_dictionary ping. No PAKE
credential submission, no state mutation. rapportd has KeepAlive so
a crashed connection would just be logged.
"""

from __future__ import annotations

import argparse
import ctypes
import ctypes.util
import os
import subprocess
import sys
import time

# ---- libxpc bindings ----------------------------------------------------

# On macOS 11+ most system dylibs live only in the dyld shared cache — they
# are not on disk. libSystem re-exports libxpc, so load libSystem and resolve
# xpc_* through it.
libxpc = ctypes.CDLL(ctypes.util.find_library("System") or "/usr/lib/libSystem.B.dylib")
libsystem = libxpc

_XPC_TYPE_ERROR = ctypes.c_void_p.in_dll(libxpc, "_xpc_type_error")
_XPC_TYPE_DICTIONARY = ctypes.c_void_p.in_dll(libxpc, "_xpc_type_dictionary")
_XPC_ERROR_CONNECTION_INVALID = ctypes.c_void_p.in_dll(
    libxpc, "_xpc_error_connection_invalid"
)
_XPC_ERROR_CONNECTION_INTERRUPTED = ctypes.c_void_p.in_dll(
    libxpc, "_xpc_error_connection_interrupted"
)

xpc_type_t = ctypes.c_void_p
xpc_object_t = ctypes.c_void_p
xpc_connection_t = ctypes.c_void_p
dispatch_queue_t = ctypes.c_void_p

# xpc_connection_create_mach_service(const char *name, dispatch_queue_t q, uint64_t flags)
libxpc.xpc_connection_create_mach_service.restype = xpc_connection_t
libxpc.xpc_connection_create_mach_service.argtypes = [
    ctypes.c_char_p,
    dispatch_queue_t,
    ctypes.c_uint64,
]

xpc_handler_t = ctypes.CFUNCTYPE(None, xpc_object_t)

libxpc.xpc_connection_set_event_handler.restype = None
libxpc.xpc_connection_set_event_handler.argtypes = [xpc_connection_t, xpc_handler_t]

libxpc.xpc_connection_activate.restype = None
libxpc.xpc_connection_activate.argtypes = [xpc_connection_t]

libxpc.xpc_connection_cancel.restype = None
libxpc.xpc_connection_cancel.argtypes = [xpc_connection_t]

libxpc.xpc_connection_send_message_with_reply_sync.restype = xpc_object_t
libxpc.xpc_connection_send_message_with_reply_sync.argtypes = [
    xpc_connection_t,
    xpc_object_t,
]

libxpc.xpc_dictionary_create.restype = xpc_object_t
libxpc.xpc_dictionary_create.argtypes = [
    ctypes.POINTER(ctypes.c_char_p),
    ctypes.POINTER(xpc_object_t),
    ctypes.c_size_t,
]

libxpc.xpc_dictionary_set_string.restype = None
libxpc.xpc_dictionary_set_string.argtypes = [
    xpc_object_t,
    ctypes.c_char_p,
    ctypes.c_char_p,
]

libxpc.xpc_dictionary_set_uint64.restype = None
libxpc.xpc_dictionary_set_uint64.argtypes = [
    xpc_object_t,
    ctypes.c_char_p,
    ctypes.c_uint64,
]

libxpc.xpc_dictionary_get_string.restype = ctypes.c_char_p
libxpc.xpc_dictionary_get_string.argtypes = [xpc_object_t, ctypes.c_char_p]

libxpc.xpc_get_type.restype = xpc_type_t
libxpc.xpc_get_type.argtypes = [xpc_object_t]

libxpc.xpc_copy_description.restype = ctypes.c_char_p
libxpc.xpc_copy_description.argtypes = [xpc_object_t]

libxpc.xpc_release.restype = None
libxpc.xpc_release.argtypes = [xpc_object_t]

# ------------------------------------------------------------------------


def describe(obj: int) -> str:
    if not obj:
        return "<null>"
    desc = libxpc.xpc_copy_description(obj)
    return desc.decode("utf-8", errors="replace") if desc else "<no-desc>"


def probe_service(name: str) -> dict:
    out = {
        "service": name,
        "connected": False,
        "reply_received": False,
        "reply_type_error": False,
        "reply_description": None,
        "send_time_ms": None,
    }
    queue = None  # main queue proxy: passing NULL → uses some default
    conn = libxpc.xpc_connection_create_mach_service(
        name.encode("utf-8"), queue, 0
    )
    if not conn:
        out["error"] = "xpc_connection_create_mach_service returned NULL"
        return out

    # We don't install a proper event handler (threading gets ugly).
    # Just activate and send_sync.
    def _noop_handler(_obj):
        return

    handler = xpc_handler_t(_noop_handler)
    libxpc.xpc_connection_set_event_handler(conn, handler)
    libxpc.xpc_connection_activate(conn)

    msg = libxpc.xpc_dictionary_create(None, None, 0)
    libxpc.xpc_dictionary_set_string(msg, b"probe", b"apple-vuln-research-idea-002")
    libxpc.xpc_dictionary_set_uint64(msg, b"op", 0)

    out["connected"] = True
    t0 = time.monotonic()
    reply = libxpc.xpc_connection_send_message_with_reply_sync(conn, msg)
    dt = (time.monotonic() - t0) * 1000.0
    out["send_time_ms"] = round(dt, 1)

    if reply:
        out["reply_received"] = True
        rtype = libxpc.xpc_get_type(reply)
        out["reply_type_error"] = rtype == _XPC_TYPE_ERROR.value
        out["reply_description"] = describe(reply)[:400]
        libxpc.xpc_release(reply)

    libxpc.xpc_release(msg)
    libxpc.xpc_connection_cancel(conn)
    libxpc.xpc_release(conn)
    return out


SERVICES = [
    "com.apple.rapport.RPPairing",
    "com.apple.PairingManager",
    "com.apple.rapport.private-discovery",
    "com.apple.rapport.people",
    "com.apple.rapport",
    "com.apple.rapport.remote-text-input",
    "com.apple.rapport.StatusUpdates",
    "com.apple.RemoteDisplay",
    "com.apple.CompanionLink",
    "com.apple.private.alloy.nearby-idswake",
    "com.apple.private.alloy.coreduet.sync-idswake",
]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--services",
        nargs="*",
        default=SERVICES,
        help="override service list",
    )
    args = parser.parse_args()

    print("pid:", os.getpid())
    print("euid:", os.geteuid(), "uid:", os.getuid())
    print("probing", len(args.services), "services")
    print()

    results = []
    for svc in args.services:
        print(f"=== {svc}")
        r = probe_service(svc)
        results.append(r)
        for k, v in r.items():
            if k == "service":
                continue
            if isinstance(v, str) and len(v) > 300:
                v = v[:300] + "…"
            print(f"    {k}: {v}")
        print()

    # Short summary table
    print("SUMMARY")
    for r in results:
        status = "ERR" if r.get("reply_type_error") else (
            "OK" if r.get("reply_received") else "no-reply"
        )
        desc = (r.get("reply_description") or "")[:120].replace("\n", " ")
        print(f"  {r['service']:<55} {status:<8} {desc}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
