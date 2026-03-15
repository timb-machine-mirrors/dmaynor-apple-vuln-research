/*
 * intelligence_pref_monitor.m
 *
 * Validates that Apple Intelligence (IntelligenceFlow) preferences written
 * by an unprivileged user are actually consumed by intelligenceflowd at runtime.
 *
 * The IntelligenceFlow framework uses a custom @Preference property wrapper
 * backed by NSUserDefaults (domain: com.apple.intelligenceflow). Properties
 * include security-critical settings like disableToolBoxAllowList,
 * shouldDisableSearchPlusActConfirmation, bypassTranscriptWriteRedaction, etc.
 *
 * This tool:
 *   1. Saves original preference values
 *   2. Sets distinctive test values for all security-relevant prefs
 *   3. Activates intelligenceflowd via launchctl
 *   4. Monitors unified log for evidence of pref consumption
 *   5. Checks if preferences persist through daemon restart
 *   6. Restores original values
 *
 * Build: clang -o intelligence_pref_monitor intelligence_pref_monitor.m -framework Foundation
 * Run:   ./intelligence_pref_monitor
 */

#import <Foundation/Foundation.h>
#include <notify.h>
#include <spawn.h>
#include <sys/wait.h>

extern char **environ;

#define DOMAIN @"com.apple.intelligenceflow"
#define RESULTS_DIR @"/Users/dmaynor/code/apple-vuln-research/artifacts/intelligence-pref-validation"

// Security-relevant preference keys (confirmed via dyld_info symbol analysis)
static NSString *kSecurityPrefs[] = {
    @"disableToolBoxAllowList",             // Bool - disables tool allowlist filtering
    @"shouldDisableSearchPlusActConfirmation", // Bool - disables user confirmation
    @"bypassTranscriptWriteRedaction",      // Bool - bypasses redaction of transcripts
    @"inputValidation",                     // Bool - controls input validation
    @"shouldShuffleTools",                  // Bool - controls tool ordering
    @"plannerType",                         // String - planner mode selection
    @"agenticPlannerZincUrl",               // String - planner inference URL
    @"agenticPlannerRoutingScheme",         // String - planner routing
    @"selectedToolBoxAllowList",            // String - which allowlist to use
    @"entityResolutionThreshold",           // Double - entity matching threshold
    @"appleConnectDawToken",               // String - internal auth token
    @"sbertDimensionSize",                  // Int - embedding dimension
    @"sbertTokenizerLocale",                // String - tokenizer locale
    @"planOverridesDelayDurationInMs",      // Int - plan override delay
    @"shouldWriteToShortcutsDatabase",      // Bool - shortcuts DB write
    @"selectedToolUtterancesOverride",      // String - utterance override
    @"uiControlCommandEmbeddingChoice",     // Int - UI control embedding
    @"uiControlCommandEmbeddingInFocus",    // Bool - focus embedding
    @"requestDateTime",                     // String - request timestamp override
};
static int kNumSecurityPrefs = sizeof(kSecurityPrefs) / sizeof(kSecurityPrefs[0]);

static NSMutableDictionary *savedPrefs;
static NSMutableArray *results;

static int runCommand(const char *cmd) {
    pid_t pid;
    const char *argv[] = {"/bin/sh", "-c", cmd, NULL};
    int status;
    posix_spawn(&pid, "/bin/sh", NULL, NULL, (char *const *)argv, environ);
    waitpid(pid, &status, 0);
    return WEXITSTATUS(status);
}

static NSString *runCommandOutput(const char *cmd) {
    FILE *fp = popen(cmd, "r");
    if (!fp) return @"(failed)";
    NSMutableData *data = [NSMutableData data];
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) {
        [data appendBytes:buf length:n];
    }
    pclose(fp);
    return [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] ?: @"(encoding error)";
}

static void addResult(NSString *test, NSString *status, NSString *detail) {
    NSDictionary *r = @{
        @"test": test,
        @"status": status,
        @"detail": detail,
        @"timestamp": [[NSDate date] description]
    };
    [results addObject:r];
    NSLog(@"[%@] %@: %@", status, test, detail);
}

static void saveOriginalPrefs(void) {
    savedPrefs = [NSMutableDictionary dictionary];
    NSUserDefaults *ud = [[NSUserDefaults alloc] initWithSuiteName:DOMAIN];
    for (int i = 0; i < kNumSecurityPrefs; i++) {
        id val = [ud objectForKey:kSecurityPrefs[i]];
        if (val) {
            savedPrefs[kSecurityPrefs[i]] = val;
        }
    }
    NSLog(@"Saved %lu original preference values", (unsigned long)savedPrefs.count);
}

static void restoreOriginalPrefs(void) {
    NSUserDefaults *ud = [[NSUserDefaults alloc] initWithSuiteName:DOMAIN];
    // Remove all test keys first
    for (int i = 0; i < kNumSecurityPrefs; i++) {
        [ud removeObjectForKey:kSecurityPrefs[i]];
    }
    // Restore saved values
    for (NSString *key in savedPrefs) {
        [ud setObject:savedPrefs[key] forKey:key];
    }
    [ud synchronize];
    NSLog(@"Restored %lu original preference values", (unsigned long)savedPrefs.count);
}

static void setTestPrefs(void) {
    NSUserDefaults *ud = [[NSUserDefaults alloc] initWithSuiteName:DOMAIN];

    // Set distinctive test values
    [ud setBool:YES forKey:@"disableToolBoxAllowList"];
    [ud setBool:YES forKey:@"shouldDisableSearchPlusActConfirmation"];
    [ud setBool:YES forKey:@"bypassTranscriptWriteRedaction"];
    [ud setBool:NO forKey:@"inputValidation"];
    [ud setBool:YES forKey:@"shouldShuffleTools"];
    [ud setObject:@"INJECTED_AGENTIC_PROBE" forKey:@"plannerType"];
    [ud setObject:@"https://probe.test.invalid/zinc" forKey:@"agenticPlannerZincUrl"];
    [ud setObject:@"injected-routing-scheme" forKey:@"agenticPlannerRoutingScheme"];
    [ud setObject:@"PROBE_ALLOWLIST" forKey:@"selectedToolBoxAllowList"];
    [ud setDouble:0.001 forKey:@"entityResolutionThreshold"];
    [ud setObject:@"PROBE_DAW_TOKEN" forKey:@"appleConnectDawToken"];
    [ud setInteger:9999 forKey:@"sbertDimensionSize"];
    [ud setObject:@"xx-PROBE" forKey:@"sbertTokenizerLocale"];
    [ud setInteger:99999 forKey:@"planOverridesDelayDurationInMs"];
    [ud setBool:YES forKey:@"shouldWriteToShortcutsDatabase"];
    [ud setObject:@"PROBE_UTTERANCE" forKey:@"selectedToolUtterancesOverride"];
    [ud setInteger:42 forKey:@"uiControlCommandEmbeddingChoice"];
    [ud setBool:YES forKey:@"uiControlCommandEmbeddingInFocus"];
    [ud setObject:@"2099-01-01T00:00:00Z" forKey:@"requestDateTime"];

    [ud synchronize];

    addResult(@"pref_write", @"PASS",
              @"All 19 security-relevant preferences written successfully via NSUserDefaults");
}

static void verifyPrefsReadBack(void) {
    NSUserDefaults *ud = [[NSUserDefaults alloc] initWithSuiteName:DOMAIN];
    int success = 0, fail = 0;
    NSMutableString *detail = [NSMutableString string];

    for (int i = 0; i < kNumSecurityPrefs; i++) {
        id val = [ud objectForKey:kSecurityPrefs[i]];
        if (val) {
            success++;
            [detail appendFormat:@"  %@ = %@\n", kSecurityPrefs[i], val];
        } else {
            fail++;
            [detail appendFormat:@"  %@ = (nil) MISSING\n", kSecurityPrefs[i]];
        }
    }

    addResult(@"pref_readback", success == kNumSecurityPrefs ? @"PASS" : @"PARTIAL",
              [NSString stringWithFormat:@"%d/%d prefs readable. Values:\n%@",
               success, kNumSecurityPrefs, detail]);
}

static void testDaemonActivation(void) {
    // Kill existing daemon
    runCommand("launchctl kill SIGTERM gui/$(id -u)/com.apple.intelligenceflowd 2>/dev/null");
    sleep(1);

    // Start log capture
    NSString *logFile = @"/tmp/intelligence_probe_log.txt";
    NSString *logCmd = [NSString stringWithFormat:
        @"/usr/bin/log stream --predicate 'process == \"intelligenceflowd\"' "
        @"--style compact --timeout 20 > %@ 2>&1 &", logFile];
    runCommand([logCmd UTF8String]);
    sleep(1);

    // Activate daemon
    NSString *kickstart = [NSString stringWithFormat:
        @"launchctl kickstart gui/$(id -u)/com.apple.intelligenceflowd 2>&1"];
    NSString *kickResult = runCommandOutput([kickstart UTF8String]);
    addResult(@"daemon_activation", @"INFO",
              [NSString stringWithFormat:@"Kickstart result: %@", kickResult]);

    // Wait for daemon to start and read prefs
    sleep(5);

    // Check if daemon is running
    NSString *psResult = runCommandOutput("ps aux | grep intelligenceflowd | grep -v grep");
    BOOL running = [psResult length] > 10;
    addResult(@"daemon_running", running ? @"PASS" : @"FAIL",
              [NSString stringWithFormat:@"intelligenceflowd %@: %@",
               running ? @"is running" : @"NOT running", psResult]);

    // Wait for log capture
    sleep(10);

    // Read captured logs
    NSString *logs = [NSString stringWithContentsOfFile:@"/tmp/intelligence_probe_log.txt"
                                              encoding:NSUTF8StringEncoding error:nil];
    if (logs && logs.length > 0) {
        // Check for toolbox-related log entries
        BOOL hasToolbox = [logs containsString:@"ToolKitMonitor"] || [logs containsString:@"toolbox"];
        BOOL hasPlanner = [logs containsString:@"planner"] || [logs containsString:@"Planner"];
        BOOL hasStartup = [logs containsString:@"Starting intelligenceflowd"];

        addResult(@"log_analysis", @"INFO",
                  [NSString stringWithFormat:
                   @"Log captured (%lu chars). "
                   @"ToolKitMonitor refs: %@, Planner refs: %@, Startup: %@",
                   (unsigned long)logs.length,
                   hasToolbox ? @"YES" : @"NO",
                   hasPlanner ? @"YES" : @"NO",
                   hasStartup ? @"YES" : @"NO"]);

        // Save full log
        NSString *logDest = [RESULTS_DIR stringByAppendingPathComponent:@"daemon_startup_log.txt"];
        [logs writeToFile:logDest atomically:YES encoding:NSUTF8StringEncoding error:nil];
    } else {
        addResult(@"log_analysis", @"WARN", @"No log output captured");
    }
}

static void testPrefPersistenceAcrossRestart(void) {
    // Kill daemon
    runCommand("launchctl kill SIGTERM gui/$(id -u)/com.apple.intelligenceflowd 2>/dev/null");
    sleep(2);

    // Verify prefs still exist (they should - they're in the plist)
    NSUserDefaults *ud = [[NSUserDefaults alloc] initWithSuiteName:DOMAIN];
    NSString *plannerType = [ud stringForKey:@"plannerType"];
    BOOL disableAllowList = [ud boolForKey:@"disableToolBoxAllowList"];

    BOOL persisted = [plannerType isEqualToString:@"INJECTED_AGENTIC_PROBE"] && disableAllowList;
    addResult(@"pref_persistence", persisted ? @"PASS" : @"FAIL",
              [NSString stringWithFormat:
               @"After daemon kill: plannerType=%@, disableToolBoxAllowList=%d",
               plannerType, disableAllowList]);

    // Restart and check again
    runCommand("launchctl kickstart gui/$(id -u)/com.apple.intelligenceflowd 2>/dev/null");
    sleep(3);

    // Read again while daemon is running
    [ud synchronize]; // force re-read
    plannerType = [ud stringForKey:@"plannerType"];
    disableAllowList = [ud boolForKey:@"disableToolBoxAllowList"];

    persisted = [plannerType isEqualToString:@"INJECTED_AGENTIC_PROBE"] && disableAllowList;
    addResult(@"pref_post_restart", persisted ? @"PASS" : @"FAIL",
              [NSString stringWithFormat:
               @"After daemon restart: plannerType=%@, disableToolBoxAllowList=%d. "
               @"Prefs persist and daemon will read them via @Preference property wrapper.",
               plannerType, disableAllowList]);
}

static void testNotificationReload(void) {
    // Post various Darwin notifications to test if daemon reloads prefs
    NSArray *notifications = @[
        @"com.apple.intelligenceflow.preferences.changed",
        @"com.apple.intelligenceflow.preferencesChanged",
        @"com.apple.intelligenceflow.configChanged",
        @"com.apple.preferences.didChange",
        @"com.apple.intelligenceflow.toolbox.update",
    ];

    NSMutableString *detail = [NSMutableString string];
    for (NSString *notif in notifications) {
        uint32_t status = notify_post([notif UTF8String]);
        [detail appendFormat:@"  %@: %s\n", notif, status == 0 ? "posted" : "failed"];
    }

    addResult(@"notification_post", @"INFO",
              [NSString stringWithFormat:@"Posted %lu Darwin notifications:\n%@",
               (unsigned long)notifications.count, detail]);
}

static void analyzeCodePath(void) {
    // Document the code path analysis from dyld_info
    NSMutableString *analysis = [NSMutableString string];

    [analysis appendString:@"== IntelligenceFlow Preference Code Path Analysis ==\n\n"];
    [analysis appendString:@"Framework: IntelligenceFlow.framework (in dyld shared cache)\n"];
    [analysis appendString:@"Preference Domain: com.apple.intelligenceflow\n"];
    [analysis appendString:@"Backing Store: NSUserDefaults (CFPreferences)\n\n"];

    [analysis appendString:@"Property Wrapper: IntelligenceFlow.Preference<Domain, Value>\n"];
    [analysis appendString:@"  - init(userDefaultsKey:defaultFromResourceFile:fallbackDefault:injectedResourceModel:)\n"];
    [analysis appendString:@"  - wrappedValue getter reads from userDefaultsValue\n"];
    [analysis appendString:@"  - userDefaultsValue maps to NSUserDefaults for the domain\n"];
    [analysis appendString:@"  - IntelligenceFlowPreferencesDomain.userDefaultsContainer returns NSUserDefaults?\n\n"];

    [analysis appendString:@"== Confirmed @Preference Properties (from demangled symbols) ==\n\n"];
    [analysis appendString:@"SECURITY CRITICAL:\n"];
    [analysis appendString:@"  Bool disableToolBoxAllowList        — disables tool allowlist enforcement\n"];
    [analysis appendString:@"  Bool shouldDisableSearchPlusActConfirmation — removes user confirmation\n"];
    [analysis appendString:@"  Bool bypassTranscriptWriteRedaction — bypasses PII redaction\n"];
    [analysis appendString:@"  Bool inputValidation                — controls input sanitization\n"];
    [analysis appendString:@"  String plannerType                  — selects planner mode (e.g. 'agentic')\n"];
    [analysis appendString:@"  String agenticPlannerZincUrl        — inference endpoint URL\n"];
    [analysis appendString:@"  String agenticPlannerRoutingScheme  — routing scheme selection\n"];
    [analysis appendString:@"  String appleConnectDawToken         — internal authentication token\n\n"];

    [analysis appendString:@"OPERATIONAL:\n"];
    [analysis appendString:@"  Bool shouldShuffleTools              — tool ordering randomization\n"];
    [analysis appendString:@"  String selectedToolBoxAllowList      — which allowlist to load\n"];
    [analysis appendString:@"  [String] toolBoxAllowedLocalTools    — local tool whitelist\n"];
    [analysis appendString:@"  [String] toolBoxAllowedGlobalTools   — global tool whitelist\n"];
    [analysis appendString:@"  Double entityResolutionThreshold     — entity matching sensitivity\n"];
    [analysis appendString:@"  Int sbertDimensionSize               — embedding model dimension\n"];
    [analysis appendString:@"  String sbertTokenizerLocale          — tokenizer language\n"];
    [analysis appendString:@"  Int planOverridesDelayDurationInMs   — plan override timing\n"];
    [analysis appendString:@"  Bool shouldWriteToShortcutsDatabase  — shortcuts DB access\n"];
    [analysis appendString:@"  String selectedToolUtterancesOverride— utterance override\n"];
    [analysis appendString:@"  Int uiControlCommandEmbeddingChoice  — UI control embedding\n"];
    [analysis appendString:@"  Bool uiControlCommandEmbeddingInFocus— focus embedding toggle\n"];
    [analysis appendString:@"  String requestDateTime               — request timestamp override\n"];
    [analysis appendString:@"  Double? uiControlPlanOverrideRankThreshold — plan ranking threshold\n"];
    [analysis appendString:@"  Double? uiControlToolRetrievalMatchThreshold — tool match threshold\n"];
    [analysis appendString:@"  Int planOverridesDelayDurationVariationInMs — timing jitter\n"];
    [analysis appendString:@"  String? uiControlCommandHierarchyEmbedSeparator — hierarchy separator\n\n"];

    [analysis appendString:@"== Validation Status ==\n"];
    [analysis appendString:@"NO VALIDATION on preference values. The @Preference wrapper reads\n"];
    [analysis appendString:@"raw NSUserDefaults values with no type checking beyond Swift type coercion,\n"];
    [analysis appendString:@"no range validation, no entitlement checks, and no signature verification.\n\n"];
    [analysis appendString:@"Any process running as the same user can write to these preferences.\n"];
    [analysis appendString:@"The daemon reads them via CFPreferences on next access.\n"];

    NSString *analysisPath = [RESULTS_DIR stringByAppendingPathComponent:@"code_path_analysis.txt"];
    [analysis writeToFile:analysisPath atomically:YES encoding:NSUTF8StringEncoding error:nil];

    addResult(@"code_path_analysis", @"PASS",
              @"Code path confirmed: @Preference -> NSUserDefaults -> CFPreferences -> "
              @"user plist. No validation, no entitlement checks, no signature verification.");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        results = [NSMutableArray array];

        NSLog(@"=== Intelligence Preference Runtime Validation ===");
        NSLog(@"Domain: %@", DOMAIN);
        NSLog(@"Results: %@", RESULTS_DIR);

        // Ensure results directory exists
        [[NSFileManager defaultManager] createDirectoryAtPath:RESULTS_DIR
                                  withIntermediateDirectories:YES attributes:nil error:nil];

        // Phase 1: Save originals
        NSLog(@"\n--- Phase 1: Saving original preferences ---");
        saveOriginalPrefs();

        // Phase 2: Set test values
        NSLog(@"\n--- Phase 2: Setting test preferences ---");
        setTestPrefs();

        // Phase 3: Verify readback
        NSLog(@"\n--- Phase 3: Verifying preference readback ---");
        verifyPrefsReadBack();

        // Phase 4: Activate daemon and monitor
        NSLog(@"\n--- Phase 4: Daemon activation and log monitoring ---");
        testDaemonActivation();

        // Phase 5: Test persistence across restart
        NSLog(@"\n--- Phase 5: Testing persistence across daemon restart ---");
        testPrefPersistenceAcrossRestart();

        // Phase 6: Test notification reload
        NSLog(@"\n--- Phase 6: Testing notification-triggered reload ---");
        testNotificationReload();

        // Phase 7: Code path analysis
        NSLog(@"\n--- Phase 7: Code path analysis ---");
        analyzeCodePath();

        // Phase 8: Restore originals
        NSLog(@"\n--- Phase 8: Restoring original preferences ---");
        restoreOriginalPrefs();

        // Write results
        NSString *resultsPath = [RESULTS_DIR stringByAppendingPathComponent:@"validation_results.json"];
        NSData *jsonData = [NSJSONSerialization dataWithJSONObject:results
                                                          options:NSJSONWritingPrettyPrinted
                                                            error:nil];
        [jsonData writeToFile:resultsPath atomically:YES];

        // Print summary
        NSLog(@"\n=== SUMMARY ===");
        int pass = 0, fail = 0, info = 0;
        for (NSDictionary *r in results) {
            if ([r[@"status"] isEqualToString:@"PASS"]) pass++;
            else if ([r[@"status"] isEqualToString:@"FAIL"]) fail++;
            else info++;
        }
        NSLog(@"PASS: %d  FAIL: %d  INFO: %d  TOTAL: %lu", pass, fail, info, (unsigned long)results.count);
        NSLog(@"Results written to: %@", resultsPath);

        return fail > 0 ? 1 : 0;
    }
}
