#import <Foundation/Foundation.h>
#import <DiskArbitration/DiskArbitration.h>
#include <signal.h>

void handler(int sig) { exit(0); }

DADissenterRef claimReleaseCallback(DADiskRef disk, void *context) {
    printf("[CLAIM RELEASE REQUESTED] on %s — DENYING\n", DADiskGetBSDName(disk) ?: "?");
    // Return a dissenter to DENY the release request
    return DADissenterCreate(kCFAllocatorDefault, kDAReturnBusy, CFSTR("Claimed by research"));
}

void claimCB(DADiskRef disk, DADissenterRef d, void *ctx) {
    if (d) printf("[CLAIM] FAILED: 0x%x\n", DADissenterGetStatus(d));
    else printf("[CLAIM] SUCCESS on %s — holding exclusive claim\n", DADiskGetBSDName(disk) ?: "?");
}

int main(int argc, char *argv[]) {
    signal(SIGALRM, handler);
    
    if (argc < 2) {
        printf("Usage: %s <bsd-name> [hold-seconds]\n", argv[0]);
        printf("  Claims disk and holds for specified time (default 5s)\n");
        printf("  While held, try diskutil operations from another terminal\n");
        return 1;
    }
    
    const char *bsdName = argv[1];
    int holdTime = argc > 2 ? atoi(argv[2]) : 5;
    alarm(holdTime + 5); // safety timeout
    
    @autoreleasepool {
        printf("=== DADiskClaim Impact Test ===\n");
        printf("Target: %s, Hold: %ds\n\n", bsdName, holdTime);
        
        DASessionRef s = DASessionCreate(kCFAllocatorDefault);
        DASessionScheduleWithRunLoop(s, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
        
        DADiskRef disk = DADiskCreateFromBSDName(kCFAllocatorDefault, s, bsdName);
        if (!disk) { printf("Failed to create disk ref\n"); return 1; }
        
        // Claim with release callback that denies release
        printf("Claiming %s with deny-release callback...\n", bsdName);
        DADiskClaim(disk, kDADiskClaimOptionDefault, claimReleaseCallback, NULL, claimCB, NULL);
        
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.0, false);
        
        printf("Holding claim for %d seconds...\n", holdTime);
        printf("Try running 'diskutil unmount %s' or 'diskutil eject %s' from another terminal\n\n", bsdName, bsdName);
        
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, (CFTimeInterval)holdTime, false);
        
        printf("\nReleasing claim.\n");
        DADiskUnclaim(disk);
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.5, false);
        
        CFRelease(disk);
        DASessionUnscheduleFromRunLoop(s, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
        CFRelease(s);
        printf("Done.\n");
    }
    return 0;
}
