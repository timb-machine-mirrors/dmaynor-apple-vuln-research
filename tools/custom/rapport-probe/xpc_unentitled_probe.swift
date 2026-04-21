//
// xpc_unentitled_probe.swift
//
// Probe each of rapportd's 11 user-domain mach endpoints from an unentitled
// process. For every service: open an NSXPCConnection with a dummy protocol
// (a selector rapportd will definitely not implement), send a real NSXPC
// method call, observe if invalidation fires and what error is reported.
//
// Build:  swiftc -O tools/custom/rapport-probe/xpc_unentitled_probe.swift \
//              -o /tmp/xpc_unentitled_probe
// Run:    /tmp/xpc_unentitled_probe
//
// Safety: read-only dummy selector (no PAKE submission).

import Foundation

@objc(RPProbeUnknownProtocol)
protocol RPProbeUnknownProtocol: NSObjectProtocol {
    func rpProbePleaseIgnore(
        _ payload: Data,
        reply: @escaping (Bool, Error?) -> Void
    )
}

let services: [String] = [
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

struct Result {
    let service: String
    var connInvalidated: Bool = false
    var connInterrupted: Bool = false
    var proxyErr: String? = nil
    var replyReceived: Bool = false
    var replyOk: Bool = false
    var replyErr: String? = nil
    var elapsedMs: Int = 0
}

func probe(_ name: String) -> Result {
    var r = Result(service: name)
    let conn = NSXPCConnection(machServiceName: name, options: [])
    let iface = NSXPCInterface(with: RPProbeUnknownProtocol.self)
    conn.remoteObjectInterface = iface

    let invSem = DispatchSemaphore(value: 0)
    let replySem = DispatchSemaphore(value: 0)

    conn.invalidationHandler = {
        r.connInvalidated = true
        invSem.signal()
        replySem.signal()
    }
    conn.interruptionHandler = {
        r.connInterrupted = true
    }
    conn.resume()

    let start = DispatchTime.now()
    let proxyAny = conn.remoteObjectProxyWithErrorHandler { err in
        r.proxyErr = err.localizedDescription
        replySem.signal()
    }
    guard let proxy = proxyAny as? RPProbeUnknownProtocol else {
        r.proxyErr = "cast failed"
        conn.invalidate()
        return r
    }

    proxy.rpProbePleaseIgnore(Data()) { ok, err in
        r.replyReceived = true
        r.replyOk = ok
        r.replyErr = err?.localizedDescription
        replySem.signal()
    }

    _ = replySem.wait(timeout: .now() + .milliseconds(1500))
    let end = DispatchTime.now()
    r.elapsedMs = Int((end.uptimeNanoseconds - start.uptimeNanoseconds) / 1_000_000)
    conn.invalidate()
    return r
}

print("pid=\(getpid()) euid=\(geteuid()) uid=\(getuid())")
print("probing \(services.count) services, sending real NSXPC method\n")

for svc in services {
    let r = probe(svc)
    print("=== \(svc)")
    print("    invalidated:   \(r.connInvalidated)")
    print("    interrupted:   \(r.connInterrupted)")
    print("    proxyErr:      \(r.proxyErr ?? "-")")
    print("    replyReceived: \(r.replyReceived)  ok=\(r.replyOk) err=\(r.replyErr ?? "-")")
    print("    elapsedMs:     \(r.elapsedMs)")
    print()
}
