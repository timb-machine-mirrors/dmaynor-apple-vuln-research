import Foundation

// Test 1: Try to read/write preferences via various domains
let domains = [
    "com.apple.intelligenceflow",
    "com.apple.IntelligenceFlow", 
    "com.apple.intelligenceflow.intelligenceflowd",
    "com.apple.siri.generativeassistantsettings",
    "com.apple.intelligence"
]

let testKeys = [
    "disableToolBoxAllowList",
    "shouldDisableSearchPlusActConfirmation",
    "inputValidation",
    "bypassTranscriptWriteRedaction",
    "plannerType",
    "selectedToolBoxAllowList",
    "toolBoxAllowedGlobalTools",
    "toolBoxAllowedLocalTools"
]

print("=== Reading existing preference values ===")
for domain in domains {
    let ud = UserDefaults(suiteName: domain)
    for key in testKeys {
        if let val = ud?.object(forKey: key) {
            print("[\(domain)] \(key) = \(val)")
        }
    }
}

// Also check standard defaults
let std = UserDefaults.standard
for key in testKeys {
    if let val = std.object(forKey: key) {
        print("[standard] \(key) = \(val)")
    }
}

print("\n=== Test: Writing disableToolBoxAllowList = true to candidate domains ===")

// Write to the most likely domain
let targetDomain = "com.apple.intelligenceflow"
let ud = UserDefaults(suiteName: targetDomain)!
ud.set(true, forKey: "disableToolBoxAllowList")
ud.set(true, forKey: "shouldDisableSearchPlusActConfirmation")
ud.set(false, forKey: "inputValidation")
ud.set(true, forKey: "bypassTranscriptWriteRedaction")
ud.synchronize()

// Verify writes
print("\n=== Verifying writes to \(targetDomain) ===")
for key in testKeys {
    if let val = ud.object(forKey: key) {
        print("  \(key) = \(val)")
    }
}

// Check if file was created
let prefsPath = NSHomeDirectory() + "/Library/Preferences/\(targetDomain).plist"
if FileManager.default.fileExists(atPath: prefsPath) {
    print("\nPreference file CREATED at: \(prefsPath)")
    if let data = try? Data(contentsOf: URL(fileURLWithPath: prefsPath)),
       let plist = try? PropertyListSerialization.propertyList(from: data, format: nil) {
        print("Contents: \(plist)")
    }
} else {
    print("\nPreference file NOT found at: \(prefsPath)")
}

print("\n=== Checking CFPreferences for intelligenceflowd process ===")
// Try to read what intelligenceflowd would see
let cfKeys = CFPreferencesCopyKeyList("com.apple.intelligenceflow" as CFString, kCFPreferencesCurrentUser, kCFPreferencesAnyHost) as? [String] ?? []
print("CFPreferences keys for com.apple.intelligenceflow: \(cfKeys)")

let cfKeys2 = CFPreferencesCopyKeyList("com.apple.intelligenceflow.intelligenceflowd" as CFString, kCFPreferencesCurrentUser, kCFPreferencesAnyHost) as? [String] ?? []
print("CFPreferences keys for com.apple.intelligenceflow.intelligenceflowd: \(cfKeys2)")

// Check if there's a managed preferences mechanism
print("\n=== Checking if preferences are manageable via MDM (MCX) ===")
let mcxPath = "/Library/Managed Preferences/\(NSUserName())/com.apple.intelligenceflow.plist"
let mcxGlobal = "/Library/Managed Preferences/com.apple.intelligenceflow.plist"
print("User MCX exists: \(FileManager.default.fileExists(atPath: mcxPath))")
print("Global MCX exists: \(FileManager.default.fileExists(atPath: mcxGlobal))")
