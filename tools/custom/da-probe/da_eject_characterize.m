// da_eject_characterize.m — DiskArbitration eject DoS impact characterization
// Phase 36.2: Tests which disk types can be ejected from unprivileged
// SAFE: Creates test DMGs for eject testing, does not touch system volumes
#import <Foundation/Foundation.h>
#import <DiskArbitration/DiskArbitration.h>
#include <signal.h>
#include <sys/stat.h>

static volatile int g_timeout = 0;
void handler(int sig) { g_timeout = 1; }

typedef struct {
    const char *name;
    int success;
    int failed;
    DAReturn failCode;
    char failReason[256];
} EjectResult;

static EjectResult g_results[32];
static int g_nResults = 0;

void ejectCallback(DADiskRef disk, DADissenterRef dissenter, void *context) {
    EjectResult *r = (EjectResult *)context;
    if (dissenter) {
        r->failed = 1;
        r->failCode = DADissenterGetStatus(dissenter);
        CFStringRef reason = DADissenterGetStatusString(dissenter);
        if (reason) {
            CFStringGetCString(reason, r->failReason, sizeof(r->failReason), kCFStringEncodingUTF8);
        }
    } else {
        r->success = 1;
    }
}

void unmountCallback(DADiskRef disk, DADissenterRef dissenter, void *context) {
    EjectResult *r = (EjectResult *)context;
    if (dissenter) {
        r->failed = 1;
        r->failCode = DADissenterGetStatus(dissenter);
    } else {
        r->success = 1;
    }
}

// Enumerate all disks and classify them
void diskAppearedCallback(DADiskRef disk, void *context) {
    NSMutableArray *disks = (__bridge NSMutableArray *)context;
    const char *bsd = DADiskGetBSDName(disk);
    CFDictionaryRef desc = DADiskCopyDescription(disk);
    if (!desc || !bsd) return;

    NSDictionary *d = (__bridge_transfer NSDictionary *)desc;
    [disks addObject:@{
        @"bsd": [NSString stringWithUTF8String:bsd],
        @"desc": d
    }];
}

int main(int argc, char *argv[]) {
    signal(SIGALRM, handler);
    alarm(60);

    @autoreleasepool {
        printf("=== DiskArbitration Eject DoS Characterization ===\n");
        printf("Phase 36.2\n\n");

        NSString *artifactDir = @"/Users/dmaynor/code/apple-vuln-research/artifacts/da-eject";
        [[NSFileManager defaultManager] createDirectoryAtPath:artifactDir
                                  withIntermediateDirectories:YES attributes:nil error:nil];

        DASessionRef session = DASessionCreate(kCFAllocatorDefault);
        if (!session) { printf("FAILED: DASessionCreate\n"); return 1; }
        DASessionScheduleWithRunLoop(session, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);

        // =====================================================
        // Step 1: Enumerate all mounted disks
        // =====================================================
        printf("--- Step 1: Disk Inventory ---\n");
        NSMutableArray *allDisks = [NSMutableArray new];
        DARegisterDiskAppearedCallback(session, NULL, diskAppearedCallback, (__bridge void *)allDisks);
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 2.0, false);

        printf("Found %lu disk entries:\n", (unsigned long)allDisks.count);
        NSMutableString *inventory = [NSMutableString new];
        for (NSDictionary *d in allDisks) {
            NSString *bsd = d[@"bsd"];
            NSDictionary *desc = d[@"desc"];
            NSString *volume = desc[(__bridge NSString *)kDADiskDescriptionVolumeNameKey] ?: @"(none)";
            NSString *model = desc[(__bridge NSString *)kDADiskDescriptionDeviceModelKey] ?: @"(none)";
            NSNumber *ejectable = desc[(__bridge NSString *)kDADiskDescriptionMediaEjectableKey];
            NSNumber *removable = desc[(__bridge NSString *)kDADiskDescriptionMediaRemovableKey];
            NSNumber *size = desc[(__bridge NSString *)kDADiskDescriptionMediaSizeKey];
            NSString *protocol = desc[(__bridge NSString *)kDADiskDescriptionDeviceProtocolKey] ?: @"(none)";
            NSString *mediaContent = desc[(__bridge NSString *)kDADiskDescriptionMediaContentKey] ?: @"(none)";
            BOOL isEjectable = [ejectable boolValue];
            BOOL isRemovable = [removable boolValue];

            NSString *line = [NSString stringWithFormat:@"  %-12s vol=%-20s model=%-25s eject=%d remov=%d proto=%-10s size=%.1fGB content=%@\n",
                bsd.UTF8String, volume.UTF8String, model.UTF8String,
                isEjectable, isRemovable, protocol.UTF8String,
                [size doubleValue] / 1e9, mediaContent];
            printf("%s", line.UTF8String);
            [inventory appendString:line];
        }

        // Save inventory
        [inventory writeToFile:[artifactDir stringByAppendingPathComponent:@"disk-inventory.txt"]
                    atomically:YES encoding:NSUTF8StringEncoding error:nil];

        // =====================================================
        // Step 2: Create test DMGs for eject testing
        // =====================================================
        printf("\n--- Step 2: Create Test DMGs ---\n");

        NSString *tmpDir = @"/tmp/da_eject_test";
        [[NSFileManager defaultManager] createDirectoryAtPath:tmpDir
                                  withIntermediateDirectories:YES attributes:nil error:nil];

        // Create 3 test DMGs
        NSArray *testDMGs = @[
            @{@"name": @"test_readonly", @"size": @"5m", @"rw": @NO},
            @{@"name": @"test_readwrite", @"size": @"5m", @"rw": @YES},
            @{@"name": @"test_with_files", @"size": @"10m", @"rw": @YES},
        ];

        NSMutableArray *mountedDMGs = [NSMutableArray new];

        for (NSDictionary *dmg in testDMGs) {
            NSString *name = dmg[@"name"];
            NSString *size = dmg[@"size"];
            NSString *dmgPath = [tmpDir stringByAppendingPathComponent:
                [NSString stringWithFormat:@"%@.dmg", name]];

            // Create DMG
            NSString *createCmd;
            if ([dmg[@"rw"] boolValue]) {
                createCmd = [NSString stringWithFormat:
                    @"hdiutil create -size %@ -fs HFS+ -volname %@ '%@' -ov 2>&1",
                    size, name, dmgPath];
            } else {
                // Create temp dir, create DMG from it
                NSString *srcDir = [tmpDir stringByAppendingPathComponent:@"src"];
                [[NSFileManager defaultManager] createDirectoryAtPath:srcDir
                                          withIntermediateDirectories:YES attributes:nil error:nil];
                createCmd = [NSString stringWithFormat:
                    @"hdiutil create -size %@ -fs HFS+ -volname %@ '%@' -ov 2>&1",
                    size, name, dmgPath];
            }

            printf("Creating %s... ", name.UTF8String);
            FILE *fp = popen(createCmd.UTF8String, "r");
            char buf[512];
            while (fgets(buf, sizeof(buf), fp)) {}
            int ret = pclose(fp);
            printf("exit=%d\n", ret);

            // Mount DMG
            NSString *mountCmd = [NSString stringWithFormat:
                @"hdiutil attach '%@' -noverify -noautoopen 2>&1", dmgPath];
            printf("Mounting %s... ", name.UTF8String);
            fp = popen(mountCmd.UTF8String, "r");
            NSMutableString *output = [NSMutableString new];
            while (fgets(buf, sizeof(buf), fp)) {
                [output appendString:[NSString stringWithUTF8String:buf]];
            }
            ret = pclose(fp);
            printf("exit=%d\n", ret);

            // Parse mount point and device
            NSArray *lines = [output componentsSeparatedByString:@"\n"];
            for (NSString *line in lines) {
                if ([line containsString:@"/Volumes/"]) {
                    // Extract BSD name from first column
                    NSString *trimmed = [line stringByTrimmingCharactersInSet:
                        [NSCharacterSet whitespaceCharacterSet]];
                    NSArray *parts = [trimmed componentsSeparatedByCharactersInSet:
                        [NSCharacterSet whitespaceCharacterSet]];
                    if (parts.count > 0) {
                        NSString *dev = [parts[0] lastPathComponent]; // e.g., disk5s1
                        // Find mount point
                        NSRange volRange = [line rangeOfString:@"/Volumes/"];
                        NSString *mountPoint = volRange.location != NSNotFound ?
                            [line substringFromIndex:volRange.location] : @"unknown";
                        mountPoint = [mountPoint stringByTrimmingCharactersInSet:
                            [NSCharacterSet whitespaceAndNewlineCharacterSet]];

                        [mountedDMGs addObject:@{
                            @"name": name,
                            @"device": dev,
                            @"mountPoint": mountPoint,
                            @"dmgPath": dmgPath,
                            @"rw": dmg[@"rw"]
                        }];
                        printf("  Mounted: %s at %s (%s)\n", dev.UTF8String,
                            mountPoint.UTF8String, name.UTF8String);
                    }
                }
            }
        }

        // If test_with_files is mounted, write a file to it
        for (NSDictionary *m in mountedDMGs) {
            if ([m[@"name"] isEqualToString:@"test_with_files"]) {
                NSString *testFile = [m[@"mountPoint"] stringByAppendingPathComponent:@"important_data.txt"];
                [@"This is important data that should not be lost\n"
                    writeToFile:testFile atomically:YES encoding:NSUTF8StringEncoding error:nil];
                printf("  Wrote test file to %s\n", testFile.UTF8String);
            }
        }

        // Brief pause to let DA settle
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.0, false);

        // =====================================================
        // Step 3: Test eject on each mounted DMG
        // =====================================================
        printf("\n--- Step 3: Eject Tests ---\n");

        NSMutableString *results = [NSMutableString new];
        [results appendString:@"DiskArbitration Eject DoS Characterization Results\n"];
        [results appendFormat:@"Date: %@\n\n", [NSDate date]];

        for (NSDictionary *m in mountedDMGs) {
            NSString *dev = m[@"device"];
            NSString *name = m[@"name"];

            // Get the whole-disk device (strip partition suffix for eject)
            // e.g., disk5s1 → disk5
            NSString *wholeDisk = dev;
            NSRange sRange = [dev rangeOfString:@"s" options:NSBackwardsSearch];
            if (sRange.location != NSNotFound && sRange.location > 4) {
                wholeDisk = [dev substringToIndex:sRange.location];
            }

            printf("Testing eject on %s (%s, whole=%s)...\n", dev.UTF8String, name.UTF8String, wholeDisk.UTF8String);

            DADiskRef disk = DADiskCreateFromBSDName(kCFAllocatorDefault, session, wholeDisk.UTF8String);
            if (!disk) {
                printf("  FAILED: Could not create DADiskRef\n");
                continue;
            }

            EjectResult r = {0};
            r.name = name.UTF8String;

            DADiskEject(disk, kDADiskEjectOptionDefault, ejectCallback, &r);

            // Wait for callback
            CFAbsoluteTime start = CFAbsoluteTimeGetCurrent();
            while (!r.success && !r.failed && !g_timeout) {
                CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, false);
                if (CFAbsoluteTimeGetCurrent() - start > 5.0) break;
            }

            if (r.success) {
                printf("  *** EJECT SUCCESS from unprivileged ***\n");
                [results appendFormat:@"%s (%s): EJECT SUCCESS from unprivileged\n", dev.UTF8String, name.UTF8String];

                // Check if mount point is gone
                struct stat st;
                BOOL mountGone = (stat(((NSString *)m[@"mountPoint"]).UTF8String, &st) != 0);
                printf("  Mount point gone: %s\n", mountGone ? "YES" : "NO");
                [results appendFormat:@"  Mount point gone: %s\n", mountGone ? "YES" : "NO"];
            } else if (r.failed) {
                printf("  EJECT FAILED: 0x%x %s\n", r.failCode, r.failReason);
                [results appendFormat:@"%s (%s): EJECT FAILED 0x%x %s\n", dev.UTF8String, name.UTF8String, r.failCode, r.failReason];
            } else {
                printf("  EJECT TIMEOUT (no callback in 5s)\n");
                [results appendFormat:@"%s (%s): EJECT TIMEOUT\n", dev.UTF8String, name.UTF8String];
            }

            CFRelease(disk);
        }

        // =====================================================
        // Step 4: Test eject on system volumes (READ-ONLY observation)
        // =====================================================
        printf("\n--- Step 4: System Volume Analysis (no eject attempted) ---\n");

        [results appendString:@"\nSystem Volume Analysis:\n"];
        for (NSDictionary *d in allDisks) {
            NSString *bsd = d[@"bsd"];
            NSDictionary *desc = d[@"desc"];
            NSNumber *ejectable = desc[(__bridge NSString *)kDADiskDescriptionMediaEjectableKey];
            NSString *volume = desc[(__bridge NSString *)kDADiskDescriptionVolumeNameKey] ?: @"(none)";
            NSString *protocol = desc[(__bridge NSString *)kDADiskDescriptionDeviceProtocolKey] ?: @"(none)";

            BOOL isEjectable = [ejectable boolValue];
            NSString *line = [NSString stringWithFormat:@"  %@ vol=%@ proto=%@ ejectable=%@\n",
                bsd, volume, protocol, isEjectable ? @"YES" : @"NO"];
            printf("%s", line.UTF8String);
            [results appendString:line];
        }

        // =====================================================
        // Step 5: Test rapid mount+eject cycle
        // =====================================================
        printf("\n--- Step 5: Rapid Mount+Eject Cycle ---\n");

        // Re-mount one DMG and time the eject
        NSString *cycleDMG = [tmpDir stringByAppendingPathComponent:@"test_readonly.dmg"];
        if ([[NSFileManager defaultManager] fileExistsAtPath:cycleDMG]) {
            int cycles = 0;
            CFAbsoluteTime cycleStart = CFAbsoluteTimeGetCurrent();

            for (int i = 0; i < 3; i++) {
                // Mount
                NSString *mountCmd = [NSString stringWithFormat:
                    @"hdiutil attach '%@' -noverify -noautoopen -quiet 2>&1", cycleDMG];
                FILE *fp = popen(mountCmd.UTF8String, "r");
                char buf[512];
                NSMutableString *mountOut = [NSMutableString new];
                while (fgets(buf, sizeof(buf), fp)) {
                    [mountOut appendString:[NSString stringWithUTF8String:buf]];
                }
                pclose(fp);

                // Find device name
                NSString *devName = nil;
                for (NSString *line in [mountOut componentsSeparatedByString:@"\n"]) {
                    if ([line containsString:@"/dev/disk"]) {
                        NSString *trimmed = [line stringByTrimmingCharactersInSet:
                            [NSCharacterSet whitespaceCharacterSet]];
                        NSArray *parts = [trimmed componentsSeparatedByCharactersInSet:
                            [NSCharacterSet whitespaceCharacterSet]];
                        if (parts.count > 0) {
                            devName = [parts[0] lastPathComponent];
                            // Get whole disk
                            NSRange sR = [devName rangeOfString:@"s" options:NSBackwardsSearch];
                            if (sR.location != NSNotFound && sR.location > 4)
                                devName = [devName substringToIndex:sR.location];
                        }
                    }
                }

                if (!devName) {
                    printf("  Cycle %d: mount failed\n", i);
                    continue;
                }

                // Eject via DA
                DADiskRef disk = DADiskCreateFromBSDName(kCFAllocatorDefault, session, devName.UTF8String);
                if (!disk) continue;

                EjectResult er = {0};
                er.name = "cycle";
                DADiskEject(disk, kDADiskEjectOptionDefault, ejectCallback, &er);

                CFAbsoluteTime eStart = CFAbsoluteTimeGetCurrent();
                while (!er.success && !er.failed && !g_timeout) {
                    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
                    if (CFAbsoluteTimeGetCurrent() - eStart > 5.0) break;
                }

                double elapsed = CFAbsoluteTimeGetCurrent() - eStart;
                printf("  Cycle %d: mount+eject %s (%.0fms)\n", i,
                    er.success ? "SUCCESS" : "FAILED", elapsed * 1000);

                CFRelease(disk);
                if (er.success) cycles++;
            }

            double totalTime = CFAbsoluteTimeGetCurrent() - cycleStart;
            printf("  %d/%d cycles in %.1fs (%.1f cycles/sec)\n",
                cycles, 3, totalTime, cycles / totalTime);
            [results appendFormat:@"\nRapid cycle: %d/3 cycles in %.1fs (%.1f/sec)\n",
                cycles, totalTime, cycles / totalTime];
        }

        // =====================================================
        // Cleanup
        // =====================================================
        printf("\n--- Cleanup ---\n");
        // Detach any remaining test DMGs
        system("hdiutil detach /Volumes/test_readonly 2>/dev/null");
        system("hdiutil detach /Volumes/test_readwrite 2>/dev/null");
        system("hdiutil detach /Volumes/test_with_files 2>/dev/null");
        // Remove temp files
        [[NSFileManager defaultManager] removeItemAtPath:tmpDir error:nil];
        printf("Cleaned up test DMGs\n");

        // Save results
        [results writeToFile:[artifactDir stringByAppendingPathComponent:@"eject-characterization.txt"]
                  atomically:YES encoding:NSUTF8StringEncoding error:nil];

        DASessionUnscheduleFromRunLoop(session, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
        CFRelease(session);

        printf("\n=== Done ===\n");
        printf("Results: artifacts/da-eject/eject-characterization.txt\n");
    }
    return 0;
}
