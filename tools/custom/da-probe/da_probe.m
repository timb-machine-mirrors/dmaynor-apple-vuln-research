// da_probe.m — DiskArbitration framework unprivileged probe
#import <Foundation/Foundation.h>
#import <DiskArbitration/DiskArbitration.h>
#include <signal.h>

void handler(int sig) { printf("\nTIMEOUT\n"); exit(0); }

void diskAppearedCallback(DADiskRef disk, void *context) {
    const char *bsdName = DADiskGetBSDName(disk);
    CFDictionaryRef desc = DADiskCopyDescription(disk);
    printf("[DISK APPEARED] %s\n", bsdName ?: "(null)");
    if (desc) {
        // Extract key properties
        CFStringRef model = CFDictionaryGetValue(desc, kDADiskDescriptionDeviceModelKey);
        CFStringRef volume = CFDictionaryGetValue(desc, kDADiskDescriptionVolumeNameKey);
        CFStringRef mediaName = CFDictionaryGetValue(desc, kDADiskDescriptionMediaNameKey);
        CFBooleanRef ejectable = CFDictionaryGetValue(desc, kDADiskDescriptionMediaEjectableKey);
        CFBooleanRef removable = CFDictionaryGetValue(desc, kDADiskDescriptionMediaRemovableKey);
        CFBooleanRef writable = CFDictionaryGetValue(desc, kDADiskDescriptionMediaWritableKey);
        CFNumberRef size = CFDictionaryGetValue(desc, kDADiskDescriptionMediaSizeKey);
        CFUUIDRef uuid = CFDictionaryGetValue(desc, kDADiskDescriptionVolumeUUIDKey);
        
        char buf[256];
        if (model && CFStringGetCString(model, buf, sizeof(buf), kCFStringEncodingUTF8))
            printf("  Model: %s\n", buf);
        if (volume && CFStringGetCString(volume, buf, sizeof(buf), kCFStringEncodingUTF8))
            printf("  Volume: %s\n", buf);
        if (mediaName && CFStringGetCString(mediaName, buf, sizeof(buf), kCFStringEncodingUTF8))
            printf("  Media: %s\n", buf);
        if (ejectable) printf("  Ejectable: %s\n", CFBooleanGetValue(ejectable) ? "YES" : "NO");
        if (removable) printf("  Removable: %s\n", CFBooleanGetValue(removable) ? "YES" : "NO");
        if (writable) printf("  Writable: %s\n", CFBooleanGetValue(writable) ? "YES" : "NO");
        if (size) {
            long long sz;
            CFNumberGetValue(size, kCFNumberLongLongType, &sz);
            printf("  Size: %lld bytes (%.1f GB)\n", sz, sz / 1e9);
        }
        if (uuid) {
            CFStringRef uuidStr = CFUUIDCreateString(kCFAllocatorDefault, uuid);
            if (uuidStr && CFStringGetCString(uuidStr, buf, sizeof(buf), kCFStringEncodingUTF8))
                printf("  UUID: %s\n", buf);
            if (uuidStr) CFRelease(uuidStr);
        }
        CFRelease(desc);
    }
}

void unmountCallback(DADiskRef disk, DADissenterRef dissenter, void *context) {
    if (dissenter) {
        DAReturn status = DADissenterGetStatus(dissenter);
        printf("[UNMOUNT] FAILED: 0x%x\n", status);
    } else {
        printf("[UNMOUNT] SUCCESS\n");
    }
}

void claimCallback(DADiskRef disk, DADissenterRef dissenter, void *context) {
    if (dissenter) {
        printf("[CLAIM] FAILED: 0x%x\n", DADissenterGetStatus(dissenter));
    } else {
        printf("[CLAIM] SUCCESS — exclusive access to disk\n");
    }
}

int main(void) {
    signal(SIGALRM, handler);
    alarm(8);
    
    @autoreleasepool {
        printf("=== DiskArbitration Unprivileged Probe ===\n\n");
        
        DASessionRef session = DASessionCreate(kCFAllocatorDefault);
        if (!session) { printf("DASessionCreate failed\n"); return 1; }
        printf("DASession created OK\n");
        
        DASessionScheduleWithRunLoop(session, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
        
        // Register for disk appeared notifications
        DARegisterDiskAppearedCallback(session, NULL, diskAppearedCallback, NULL);
        printf("Registered disk appeared callback\n");
        
        // Run briefly to enumerate current disks
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 2.0, false);
        
        // Try to create disk ref for system disk
        printf("\n--- Direct Disk Operations ---\n");
        DADiskRef sysDisk = DADiskCreateFromBSDName(kCFAllocatorDefault, session, "disk0");
        if (sysDisk) {
            printf("disk0: created OK\n");
            CFDictionaryRef desc = DADiskCopyDescription(sysDisk);
            if (desc) {
                printf("disk0 description: %ld keys\n", CFDictionaryGetCount(desc));
                CFRelease(desc);
            }
            
            // Try DADiskClaim (exclusive access)
            printf("Attempting DADiskClaim on disk0...\n");
            DADiskClaim(sysDisk, kDADiskClaimOptionDefault, NULL, NULL, claimCallback, NULL);
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.0, false);
            
            CFRelease(sysDisk);
        }
        
        // Try data partition
        DADiskRef dataDisk = DADiskCreateFromBSDName(kCFAllocatorDefault, session, "disk3s1");
        if (dataDisk) {
            printf("\ndisk3s1 (Data): created OK\n");
            CFDictionaryRef desc = DADiskCopyDescription(dataDisk);
            if (desc) {
                CFStringRef vol = CFDictionaryGetValue(desc, kDADiskDescriptionVolumeNameKey);
                char buf[256];
                if (vol && CFStringGetCString(vol, buf, sizeof(buf), kCFStringEncodingUTF8))
                    printf("  Volume: %s\n", buf);
                CFRelease(desc);
            }
            
            // DON'T try unmount on system disk, just report
            printf("  (Not attempting unmount on system disk)\n");
            CFRelease(dataDisk);
        }
        
        // Try rename
        printf("\n--- DADiskRename test ---\n");
        DADiskRef testDisk = DADiskCreateFromBSDName(kCFAllocatorDefault, session, "disk3s1");
        if (testDisk) {
            printf("Attempting rename (would need auth)...\n");
            DADiskRename(testDisk, CFSTR("TestName"), kDADiskRenameOptionDefault, NULL, NULL);
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.0, false);
            CFRelease(testDisk);
        }
        
        DASessionUnscheduleFromRunLoop(session, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
        CFRelease(session);
        printf("\nDone.\n");
    }
    return 0;
}
