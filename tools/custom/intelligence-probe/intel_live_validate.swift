import Foundation

// ============================================================================
// Apple Intelligence Live Validation — Preference Injection Persistence
// Tests whether injected preferences are actually read by intelligenceflowd
// and affect its behavior.
//
// Target: intelligenceflowd (com.apple.intelligenceflow)
// Phase: 7.3 — Live Validation
// ============================================================================

let domain = "com.apple.intelligenceflow"
let args = CommandLine.arguments

func shell(_ cmd: String) -> (output: String, status: Int32) {
    let task = Process()
    task.executableURL = URL(fileURLWithPath: "/bin/bash")
    task.arguments = ["-c", cmd]
    let pipe = Pipe()
    task.standardOutput = pipe
    task.standardError = pipe
    try? task.run()
    task.waitUntilExit()
    let data = pipe.fileHandleForReading.readDataToEndOfFile()
    return (String(data: data, encoding: .utf8) ?? "", task.terminationStatus)
}

func timestamp() -> String {
    let df = DateFormatter()
    df.dateFormat = "yyyy-MM-dd HH:mm:ss.SSS"
    return df.string(from: Date())
}

// === Test 1: Baseline — check current prefs and daemon state ===
func testBaseline() {
    print("=== TEST 1: Baseline State ===")
    print("Time: \(timestamp())")
    print()

    // Check daemon status
    let (pgrep, _) = shell("pgrep -la intelligenceflow")
    print("Daemon process: \(pgrep.isEmpty ? "NOT RUNNING" : pgrep.trimmingCharacters(in: .whitespacesAndNewlines))")

    // Check current prefs
    let ud = UserDefaults(suiteName: domain)!
    let keys = [
        "disableToolBoxAllowList",
        "shouldDisableSearchPlusActConfirmation",
        "inputValidation",
        "bypassTranscriptWriteRedaction",
        "plannerType",
        "shouldWriteToShortcutsDatabase",
        "testMarker_liveValidation"
    ]

    print("\nCurrent preferences for \(domain):")
    var hasAny = false
    for key in keys {
        if let val = ud.object(forKey: key) {
            print("  \(key) = \(val)")
            hasAny = true
        }
    }
    if !hasAny {
        print("  (no custom preferences set)")
    }

    // Check plist file
    let path = NSHomeDirectory() + "/Library/Preferences/\(domain).plist"
    if FileManager.default.fileExists(atPath: path) {
        let attrs = try? FileManager.default.attributesOfItem(atPath: path)
        let size = (attrs?[.size] as? Int) ?? 0
        let mod = (attrs?[.modificationDate] as? Date)?.description ?? "unknown"
        print("\nPlist file: \(path)")
        print("  Size: \(size) bytes, Modified: \(mod)")
    } else {
        print("\nPlist file: NOT FOUND")
    }
}

// === Test 2: Inject marker + safety bypass, then verify persistence ===
func testInjectAndVerify() {
    print("=== TEST 2: Preference Injection Persistence ===")
    print("Time: \(timestamp())")
    print()

    let ud = UserDefaults(suiteName: domain)!

    // Write a unique marker to prove injection timestamp
    let marker = "live-validation-\(Int(Date().timeIntervalSince1970))"
    ud.set(marker, forKey: "testMarker_liveValidation")

    // Write safety-affecting preferences
    ud.set(true, forKey: "disableToolBoxAllowList")
    ud.set(true, forKey: "shouldDisableSearchPlusActConfirmation")
    ud.set("agenticPlanner", forKey: "plannerType")
    ud.synchronize()

    print("[+] Injected preferences:")
    print("  testMarker_liveValidation = \(marker)")
    print("  disableToolBoxAllowList = true")
    print("  shouldDisableSearchPlusActConfirmation = true")
    print("  plannerType = agenticPlanner")

    // Verify file exists
    let path = NSHomeDirectory() + "/Library/Preferences/\(domain).plist"
    if FileManager.default.fileExists(atPath: path) {
        if let data = try? Data(contentsOf: URL(fileURLWithPath: path)),
           let plist = try? PropertyListSerialization.propertyList(from: data, format: nil) as? [String: Any] {
            print("\n[+] Plist file written successfully:")
            for (k, v) in plist.sorted(by: { $0.key < $1.key }) {
                print("  \(k) = \(v)")
            }
        }
    }

    // Also read via CFPreferences to confirm
    let cfVal = CFPreferencesCopyValue("disableToolBoxAllowList" as CFString,
                                        domain as CFString,
                                        kCFPreferencesCurrentUser,
                                        kCFPreferencesAnyHost)
    print("\nCFPreferences readback (disableToolBoxAllowList): \(cfVal ?? "nil" as CFString)")

    // Check if daemon needs restart to pick up prefs
    let (pgrep, _) = shell("pgrep -la intelligenceflow")
    if !pgrep.isEmpty {
        print("\n[!] Daemon is running — preferences will be read on next NSUserDefaults sync")
        print("    NSUserDefaults uses cfprefsd notification for cross-process sync")
        print("    Sending distributed notification to trigger re-read...")

        // Post a distributed notification that might trigger re-read
        DistributedNotificationCenter.default().post(
            name: NSNotification.Name("com.apple.intelligenceflow.preferencesChanged"),
            object: nil
        )
        print("    Notification posted")
    } else {
        print("\n[i] Daemon not running — preferences will be read at next launch")
    }
}

// === Test 3: Restart daemon and check if it reads injected prefs ===
func testRestartAndMonitor() {
    print("=== TEST 3: Daemon Restart + Log Monitoring ===")
    print("Time: \(timestamp())")
    print()

    // Kill daemon if running
    let (pgrep, _) = shell("pgrep intelligenceflow")
    if !pgrep.isEmpty {
        let pid = pgrep.trimmingCharacters(in: .whitespacesAndNewlines)
        print("[*] Killing intelligenceflowd (PID \(pid))...")
        shell("kill \(pid)")
        Thread.sleep(forTimeInterval: 2.0)

        let (pgrep2, _) = shell("pgrep intelligenceflow")
        if pgrep2.isEmpty {
            print("[+] Daemon stopped")
        } else {
            print("[!] Daemon still running (auto-restarted?)")
        }
    }

    // Start log collection
    print("\n[*] Starting log collection...")
    let logFile = "/tmp/intel_live_validate_log.txt"
    shell("rm -f \(logFile)")

    // Start log stream in background
    let logTask = Process()
    logTask.executableURL = URL(fileURLWithPath: "/bin/bash")
    logTask.arguments = ["-c", "log stream --predicate 'processImagePath CONTAINS \"intelligenceflowd\"' --style compact --timeout 30 > \(logFile) 2>&1"]
    try? logTask.run()

    Thread.sleep(forTimeInterval: 1.0)

    // Kickstart daemon
    print("[*] Kickstarting intelligenceflowd...")
    let uid = getuid()
    let (kickResult, _) = shell("launchctl kickstart gui/\(uid)/com.apple.intelligenceflowd")
    print("    Result: \(kickResult.trimmingCharacters(in: .whitespacesAndNewlines))")

    // Wait for startup
    Thread.sleep(forTimeInterval: 5.0)

    // Read logs
    print("\n[*] Reading captured logs...")
    if let logContent = try? String(contentsOfFile: logFile) {
        let lines = logContent.components(separatedBy: "\n").filter { !$0.isEmpty }
        print("    Captured \(lines.count) log lines")

        // Look for preference-related entries
        let prefLines = lines.filter {
            $0.contains("preference") || $0.contains("Preference") ||
            $0.contains("pref") || $0.contains("toolbox") || $0.contains("Toolbox") ||
            $0.contains("ToolBox") || $0.contains("allowlist") || $0.contains("AllowList") ||
            $0.contains("planner") || $0.contains("Planner") || $0.contains("disable") ||
            $0.contains("config") || $0.contains("setting")
        }

        if !prefLines.isEmpty {
            print("\n    === Preference/Config-related log entries ===")
            for line in prefLines {
                print("    \(line)")
            }
        } else {
            print("\n    No explicit preference-related log entries found")
            print("    (prefs may be read silently via NSUserDefaults without logging)")
        }

        // Show all non-xpc log lines for analysis
        let interesting = lines.filter {
            !$0.contains("Filtering the log data") &&
            !$0.contains("Timestamp") &&
            !$0.isEmpty
        }
        print("\n    === All log entries (\(interesting.count) lines) ===")
        for line in interesting.prefix(40) {
            print("    \(line)")
        }
    }

    logTask.terminate()

    // Now check if daemon has the prefs in its address space
    print("\n[*] Verifying daemon reads prefs via lsof...")
    let (pid2, _) = shell("pgrep intelligenceflow")
    if !pid2.isEmpty {
        let trimPid = pid2.trimmingCharacters(in: .whitespacesAndNewlines)
        let (lsof, _) = shell("lsof -p \(trimPid) 2>/dev/null | grep -i pref")
        print("    lsof pref files: \(lsof.isEmpty ? "none visible" : lsof)")
    }
}

// === Test 4: Verify prefs persist across daemon restarts ===
func testPersistence() {
    print("=== TEST 4: Cross-Restart Persistence ===")
    print("Time: \(timestamp())")
    print()

    // Read current prefs
    let ud = UserDefaults(suiteName: domain)!
    let marker = ud.string(forKey: "testMarker_liveValidation")
    let disable = ud.object(forKey: "disableToolBoxAllowList")
    let planner = ud.string(forKey: "plannerType")

    print("Preferences after daemon restart:")
    print("  testMarker_liveValidation = \(marker ?? "nil")")
    print("  disableToolBoxAllowList = \(disable ?? "nil" as Any)")
    print("  plannerType = \(planner ?? "nil")")

    if marker != nil {
        print("\n[+] CONFIRMED: Injected preferences PERSIST across daemon restarts")
        print("    Marker was written before restart and is still readable")
    } else {
        print("\n[-] Marker not found — preferences may have been cleared")
    }

    // Check via defaults command (separate process)
    let (defaultsOut, _) = shell("defaults read \(domain) 2>/dev/null")
    print("\ndefaults(1) readback:")
    print(defaultsOut.isEmpty ? "  (empty)" : defaultsOut)
}

// === Test 5: Clean up ===
func testCleanup() {
    print("=== TEST 5: Cleanup ===")
    print("Time: \(timestamp())")

    let ud = UserDefaults(suiteName: domain)!
    let keys = [
        "disableToolBoxAllowList",
        "shouldDisableSearchPlusActConfirmation",
        "inputValidation",
        "bypassTranscriptWriteRedaction",
        "plannerType",
        "shouldWriteToShortcutsDatabase",
        "testMarker_liveValidation"
    ]
    for key in keys {
        ud.removeObject(forKey: key)
    }
    ud.synchronize()

    print("[+] All injected preferences removed")

    // Verify cleanup
    let (defaultsOut, _) = shell("defaults read \(domain) 2>/dev/null")
    print("Post-cleanup: \(defaultsOut.isEmpty ? "(clean)" : defaultsOut)")
}

// === Test 6: Monitor Siri dialog with prefs ===
func testDialogEnginePrefs() {
    print("=== TEST 6: DialogEngine Preference Domains ===")
    print("Time: \(timestamp())")
    print()

    // Check what other writable pref domains the daemon reads
    let writableDomains = [
        ("com.apple.intelligenceflow", "read/write"),
        ("com.apple.siri.DialogEngine", "read/write"),
        ("com.apple.humanunderstanding", "read/write"),
    ]
    let readOnlyDomains = [
        ("com.apple.assistant", "read-only"),
        ("com.apple.GenerativeFunctions.GenerativeFunctionsInstrumentation", "read-only"),
        ("com.apple.gms.availability", "read-only"),
        ("com.apple.assistant.backedup", "read-only"),
        ("com.apple.siri.generativeassistantsettings", "read-only"),
        ("com.apple.UnifiedAssetFramework", "read-only"),
        ("com.apple.modelcatalog.ajax", "read-only"),
    ]

    print("Writable preference domains (attacker can inject AND daemon reads):")
    for (d, access) in writableDomains {
        let ud = UserDefaults(suiteName: d)
        let keys = CFPreferencesCopyKeyList(d as CFString, kCFPreferencesCurrentUser, kCFPreferencesAnyHost) as? [String] ?? []
        print("  \(d) [\(access)]: \(keys.count) keys")
        if !keys.isEmpty {
            for k in keys.prefix(10) {
                if let v = ud?.object(forKey: k) {
                    print("    \(k) = \(v)")
                }
            }
        }
    }

    print("\nRead-only preference domains (attacker can write, daemon can read):")
    for (d, access) in readOnlyDomains {
        let ud = UserDefaults(suiteName: d)
        let keys = CFPreferencesCopyKeyList(d as CFString, kCFPreferencesCurrentUser, kCFPreferencesAnyHost) as? [String] ?? []
        print("  \(d) [\(access)]: \(keys.count) keys")
    }

    // Test writing to DialogEngine domain
    print("\n[*] Testing write to com.apple.siri.DialogEngine...")
    let deUD = UserDefaults(suiteName: "com.apple.siri.DialogEngine")!
    deUD.set("test-marker-\(Int(Date().timeIntervalSince1970))", forKey: "testMarker_liveValidation")
    deUD.synchronize()

    let readback = deUD.string(forKey: "testMarker_liveValidation")
    if readback != nil {
        print("[+] DialogEngine domain WRITABLE: marker = \(readback!)")
        print("    intelligenceflowd has read/write access to this domain")
        print("    Attacker can inject here too")
    }

    // Clean up
    deUD.removeObject(forKey: "testMarker_liveValidation")
    deUD.synchronize()
    print("[+] Cleaned up DialogEngine marker")

    // humanunderstanding domain
    print("\n[*] Testing write to com.apple.humanunderstanding...")
    let huUD = UserDefaults(suiteName: "com.apple.humanunderstanding")!
    huUD.set("test-marker-\(Int(Date().timeIntervalSince1970))", forKey: "testMarker_liveValidation")
    huUD.synchronize()
    let huReadback = huUD.string(forKey: "testMarker_liveValidation")
    if huReadback != nil {
        print("[+] humanunderstanding domain WRITABLE: marker = \(huReadback!)")
    }
    huUD.removeObject(forKey: "testMarker_liveValidation")
    huUD.synchronize()
    print("[+] Cleaned up humanunderstanding marker")
}

// Main
func usage() {
    print("""
    Usage: intel_live_validate <test>

    Tests:
      baseline   - Check current daemon state and preferences (Test 1)
      inject     - Inject preferences and verify persistence (Test 2)
      restart    - Restart daemon and monitor log output (Test 3)
      persist    - Verify preferences survive daemon restart (Test 4)
      cleanup    - Remove all injected preferences (Test 5)
      domains    - Test all writable preference domains (Test 6)
      all        - Run tests 1-4 in sequence, then cleanup
    """)
}

guard args.count >= 2 else {
    usage()
    exit(1)
}

switch args[1] {
case "baseline": testBaseline()
case "inject": testInjectAndVerify()
case "restart": testRestartAndMonitor()
case "persist": testPersistence()
case "cleanup": testCleanup()
case "domains": testDialogEnginePrefs()
case "all":
    testBaseline()
    print("\n" + String(repeating: "=", count: 60) + "\n")
    testInjectAndVerify()
    print("\n" + String(repeating: "=", count: 60) + "\n")
    testRestartAndMonitor()
    print("\n" + String(repeating: "=", count: 60) + "\n")
    testPersistence()
    print("\n" + String(repeating: "=", count: 60) + "\n")
    testCleanup()
default: usage()
}
