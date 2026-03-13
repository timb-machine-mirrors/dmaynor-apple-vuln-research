import Foundation

// ============================================================================
// Apple Intelligence Toolbox Probe
// Tests access to intelligenceflowd Mach services and tool enumeration
// ============================================================================

print("=== Apple Intelligence Toolbox Probe ===")
print("Date: \(Date())")

// Try to connect to intelligenceflowd Mach services
let services = [
    "com.apple.intelligenceflow.orchestrator",
    "com.apple.intelligenceflow.toolbox",
    "com.apple.intelligenceflow.internal",
    "com.apple.intelligenceflow.querydecoration",
    "com.apple.intelligenceflow.snippet-streaming",
    "com.apple.intelligenceflow.transcript-entity-querying",
    "com.apple.intelligenceflow.context",
    "com.apple.intelligenceflow.uiContext"
]

print("\n=== Testing Mach service connectivity ===")
for svc in services {
    let conn = NSXPCConnection(machServiceName: svc)
    conn.remoteObjectInterface = NSXPCInterface(with: NSObjectProtocol.self) // generic
    conn.resume()
    
    // Try to get remote object proxy - will trigger daemon launch
    let proxy = conn.remoteObjectProxyWithErrorHandler { error in
        // Expected - we don't know the real protocol
    }
    
    // Check if connection was established
    let pid = conn.processIdentifier
    if pid != 0 {
        print("  [✓] \(svc) → connected (PID: \(pid))")
    } else {
        print("  [?] \(svc) → connection initiated (PID unknown)")
    }
    
    conn.invalidate()
}

// Check if intelligenceflowd launched
print("\n=== Post-probe daemon check ===")
let task = Process()
task.executableURL = URL(fileURLWithPath: "/usr/bin/pgrep")
task.arguments = ["-l", "intelligenceflow"]
let pipe = Pipe()
task.standardOutput = pipe
try? task.run()
task.waitUntilExit()
let output = String(data: pipe.fileHandleForReading.readDataToEndOfFile(), encoding: .utf8) ?? ""
if output.isEmpty {
    print("intelligenceflowd: not running (did not launch)")
} else {
    print("intelligenceflowd: \(output.trimmingCharacters(in: .whitespacesAndNewlines))")
}

// Try to enumerate available tools via linkd
print("\n=== Testing linkd tool registry access ===")
let linkdServices = [
    "com.apple.linkd.registry",
    "com.apple.linkd",
    "com.apple.siri.VoiceShortcuts"
]

for svc in linkdServices {
    let conn = NSXPCConnection(machServiceName: svc)
    conn.remoteObjectInterface = NSXPCInterface(with: NSObjectProtocol.self)
    conn.resume()
    let pid = conn.processIdentifier
    print("  [\(pid != 0 ? "✓" : "?")] \(svc) → PID: \(pid)")
    conn.invalidate()
}

// Check: can we read the tool database directly?
print("\n=== Checking tool database access ===")
let toolDbPaths = [
    NSHomeDirectory() + "/Library/IntelligenceFlow/",
    NSHomeDirectory() + "/Library/Application Support/IntelligenceFlow/",
    "/private/var/db/com.apple.intelligenceflow/",
    NSHomeDirectory() + "/Library/Caches/com.apple.intelligenceflow/"
]

for path in toolDbPaths {
    let exists = FileManager.default.fileExists(atPath: path)
    if exists {
        let contents = try? FileManager.default.contentsOfDirectory(atPath: path)
        print("  [✓] \(path) exists: \(contents?.joined(separator: ", ") ?? "empty")")
    }
}

// Check linkd's tool database
let linkdDbPaths = [
    NSHomeDirectory() + "/Library/IntelligencePlatform/",
    NSHomeDirectory() + "/Library/Application Support/com.apple.linkd/",
    NSHomeDirectory() + "/Library/Caches/com.apple.linkd/"
]

for path in linkdDbPaths {
    let exists = FileManager.default.fileExists(atPath: path)
    if exists {
        let contents = try? FileManager.default.contentsOfDirectory(atPath: path)
        print("  [✓] \(path) exists: \(contents?.joined(separator: ", ") ?? "empty")")
    }
}

print("\n=== Summary ===")
print("Tool risk level breakdown from risk.json:")
print("  Risk 0 (confirmation required): 85 tools")
print("  Risk 1 (reduced confirmation):  305 tools")
print("  Risk 2 (auto-execute):          540 tools")
print("  TOTAL:                           930 tools")
print()
print("Critical auto-execute (risk 2) tools:")
print("  - ComposeMessageIntent (draft emails)")
print("  - SearchMailIntent (search all email)")
print("  - SummarizeConversationIntent (read email content)")
print("  - LoadURLInTab (load arbitrary URLs)")
print("  - CreateWorkflowAction (create persistent Shortcuts)")
print("  - SearchWebAssistantIntent (web search)")
print("  - CreateNewTab (open browser tabs)")
print()
print("Critical reduced-confirmation (risk 1) tools:")
print("  - send_message (send iMessage/SMS)")
print("  - SendDraftIntent (send email)")
print("  - ForwardMessageIntent (forward email)")
print("  - ReplyMessageIntent (reply to email)")
