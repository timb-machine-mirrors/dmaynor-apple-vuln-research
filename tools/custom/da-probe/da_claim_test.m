#import <Foundation/Foundation.h>
#import <DiskArbitration/DiskArbitration.h>
#include <signal.h>

void handler(int sig) { exit(0); }

void claimCB(DADiskRef disk, DADissenterRef d, void *ctx) {
    if (d) printf("[CLAIM] FAILED: 0x%x\n", DADissenterGetStatus(d));
    else printf("[CLAIM] SUCCESS on %s\n", DADiskGetBSDName(disk) ?: "?");
}

void unmountCB(DADiskRef disk, DADissenterRef d, void *ctx) {
    if (d) {
        DAReturn s = DADissenterGetStatus(d);
        CFStringRef msg = DADissenterGetStatusString(d);
        char buf[256] = {0};
        if (msg) CFStringGetCString(msg, buf, sizeof(buf), kCFStringEncodingUTF8);
        printf("[UNMOUNT] FAILED: 0x%x (%s)\n", s, buf);
    } else {
        printf("[UNMOUNT] SUCCESS on %s\n", DADiskGetBSDName(disk) ?: "?");
    }
}

void ejectCB(DADiskRef disk, DADissenterRef d, void *ctx) {
    if (d) printf("[EJECT] FAILED: 0x%x\n", DADissenterGetStatus(d));
    else printf("[EJECT] SUCCESS on %s\n", DADiskGetBSDName(disk) ?: "?");
}

int main(void) {
    signal(SIGALRM, handler);
    alarm(10);
    
    @autoreleasepool {
        printf("=== DiskArbitration Claim/Unmount Test ===\n");
        DASessionRef s = DASessionCreate(kCFAllocatorDefault);
        DASessionScheduleWithRunLoop(s, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
        
        // Test 1: Claim disk images (safe — these are mounted DMGs)
        DADiskRef dmg = DADiskCreateFromBSDName(kCFAllocatorDefault, s, "disk5");
        if (dmg) {
            printf("Test 1: Claim disk5 (Claude DMG)...\n");
            DADiskClaim(dmg, kDADiskClaimOptionDefault, NULL, NULL, claimCB, NULL);
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.0, false);
            CFRelease(dmg);
        }
        
        // Test 2: Try unmount on a DMG partition (disk5s1 = Claude)
        // DON'T actually do this - just test what error we get
        DADiskRef dmgPart = DADiskCreateFromBSDName(kCFAllocatorDefault, s, "disk5s1");
        if (dmgPart) {
            printf("Test 2: Attempting unmount disk5s1 (Claude DMG partition)...\n");
            // Use kDADiskUnmountOptionDefault (not force)
            DADiskUnmount(dmgPart, kDADiskUnmountOptionDefault, unmountCB, NULL);
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 2.0, false);
            CFRelease(dmgPart);
        }
        
        // Test 3: Try eject on a DMG
        DADiskRef dmgEject = DADiskCreateFromBSDName(kCFAllocatorDefault, s, "disk5");
        if (dmgEject) {
            printf("Test 3: Attempting eject disk5 (Claude DMG)...\n");
            DADiskEject(dmgEject, kDADiskEjectOptionDefault, ejectCB, NULL);
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 2.0, false);
            CFRelease(dmgEject);
        }
        
        // Test 4: Try claim on system Data volume (DO NOT unmount)
        DADiskRef dataDisk = DADiskCreateFromBSDName(kCFAllocatorDefault, s, "disk3s5");
        if (dataDisk) {
            printf("Test 4: Claim disk3s5 (Data volume)...\n");
            DADiskClaim(dataDisk, kDADiskClaimOptionDefault, NULL, NULL, claimCB, NULL);
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.0, false);
            CFRelease(dataDisk);
        }
        
        DASessionUnscheduleFromRunLoop(s, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
        CFRelease(s);
        printf("Done.\n");
    }
    return 0;
}
