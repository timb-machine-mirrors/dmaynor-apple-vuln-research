/*
 * test_src_zero.c — Follow-up: src=0 (unmapped) returns KERN_SUCCESS
 * Use signal handler for safety
 */
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <setjmp.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach/vm_statistics.h>

#define PAGE_SZ 16384

static sigjmp_buf jmpbuf;
static volatile sig_atomic_t got_signal = 0;

static void sig_handler(int sig) {
    got_signal = sig;
    siglongjmp(jmpbuf, 1);
}

int main(void) {
    kern_return_t kr;
    
    signal(SIGSEGV, sig_handler);
    signal(SIGBUS, sig_handler);
    
    printf("=== Test: src=0 (unmapped address) with ANYWHERE ===\n\n");
    
    mach_vm_address_t dst = 0;
    kr = mach_vm_reallocate(mach_task_self(), 0, PAGE_SZ, &dst, PAGE_SZ,
                            0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
    printf("A) src=0, src_size=PAGE, dst_size=PAGE: kr=%d dst=0x%llx\n", kr, dst);
    if (kr == KERN_SUCCESS && dst != 0) {
        if (sigsetjmp(jmpbuf, 1) == 0) {
            unsigned char *p = (unsigned char *)(uintptr_t)dst;
            int all_zero = 1;
            for (int i = 0; i < PAGE_SZ; i++) {
                if (p[i] != 0) { all_zero = 0; break; }
            }
            printf("   dst readable: YES, contents: %s\n", all_zero ? "ALL ZEROS" : "HAS DATA");
        } else {
            printf("   dst NOT readable (signal %d)\n", got_signal);
        }
        
        mach_vm_address_t ra = dst;
        mach_vm_size_t rs = 0;
        vm_region_basic_info_data_64_t info;
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t obj;
        kr = mach_vm_region(mach_task_self(), &ra, &rs, VM_REGION_BASIC_INFO_64,
                           (vm_region_info_t)&info, &count, &obj);
        if (kr == KERN_SUCCESS && ra == dst) {
            printf("   region at dst: prot=%s%s%s size=0x%llx\n",
                   (info.protection & VM_PROT_READ) ? "R" : "-",
                   (info.protection & VM_PROT_WRITE) ? "W" : "-",
                   (info.protection & VM_PROT_EXECUTE) ? "X" : "-",
                   rs);
        } else {
            printf("   NO region at dst (region_addr=0x%llx)\n", ra);
        }
        mach_vm_deallocate(mach_task_self(), dst, PAGE_SZ);
    } else if (kr == KERN_SUCCESS && dst == 0) {
        printf("   dst=0 returned (kernel returned address 0)\n");
    }
    
    printf("\n=== Test: Same-address optimization ===\n\n");
    mach_vm_address_t src = 0;
    kr = mach_vm_allocate(mach_task_self(), &src, PAGE_SZ * 2, VM_FLAGS_ANYWHERE);
    if (kr == KERN_SUCCESS) {
        memset((void*)(uintptr_t)src, 0xAA, PAGE_SZ * 2);
        printf("Allocated src=0x%llx (2 pages)\n", src);
        
        dst = 0;
        kr = mach_vm_reallocate(mach_task_self(), src, PAGE_SZ * 2, &dst, PAGE_SZ * 2,
                                0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
        printf("C) Same size ANYWHERE: kr=%d src=0x%llx dst=0x%llx same=%s\n",
               kr, src, dst, (src == dst) ? "YES" : "NO");
        
        if (kr == KERN_SUCCESS) {
            mach_vm_address_t dst2 = 0;
            kr = mach_vm_reallocate(mach_task_self(), dst, PAGE_SZ * 2, &dst2, PAGE_SZ * 4,
                                    0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
            printf("D) Grow 2->4 pages: kr=%d src=0x%llx dst=0x%llx same=%s\n",
                   kr, dst, dst2, (dst == dst2) ? "YES (in-place grow!)" : "NO (moved)");
            if (kr == KERN_SUCCESS) {
                mach_vm_deallocate(mach_task_self(), dst2, PAGE_SZ * 4);
            } else {
                mach_vm_deallocate(mach_task_self(), dst, PAGE_SZ * 2);
            }
        } else {
            mach_vm_deallocate(mach_task_self(), src, PAGE_SZ * 2);
        }
    }
    
    printf("\n=== Test: Shrink behavior ===\n\n");
    src = 0;
    kr = mach_vm_allocate(mach_task_self(), &src, PAGE_SZ * 4, VM_FLAGS_ANYWHERE);
    if (kr == KERN_SUCCESS) {
        mach_vm_size_t shrink_sizes[] = { PAGE_SZ * 3, PAGE_SZ * 2, PAGE_SZ };
        for (int i = 0; i < 3; i++) {
            dst = 0;
            /* Need fresh source each time */
            if (i > 0) {
                src = 0;
                kr = mach_vm_allocate(mach_task_self(), &src, PAGE_SZ * 4, VM_FLAGS_ANYWHERE);
                if (kr != KERN_SUCCESS) break;
            }
            kr = mach_vm_reallocate(mach_task_self(), src, PAGE_SZ * 4, &dst, shrink_sizes[i],
                                    0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
            printf("E%d) Shrink 4 pages -> %llu pages: kr=%d (%s)\n", 
                   i, shrink_sizes[i] / PAGE_SZ, kr,
                   kr == KERN_SUCCESS ? "SUCCESS" : kr == KERN_INVALID_ARGUMENT ? "INVALID_ARG" : "OTHER");
            if (kr == KERN_SUCCESS) {
                mach_vm_deallocate(mach_task_self(), dst, shrink_sizes[i]);
            } else {
                mach_vm_deallocate(mach_task_self(), src, PAGE_SZ * 4);
            }
        }
    }
    
    printf("\n=== Test: What about equal-size with ZERO_FILL? ===\n\n");
    src = 0;
    kr = mach_vm_allocate(mach_task_self(), &src, PAGE_SZ, VM_FLAGS_ANYWHERE);
    if (kr == KERN_SUCCESS) {
        memset((void*)(uintptr_t)src, 0xCC, PAGE_SZ);
        dst = 0;
        kr = mach_vm_reallocate(mach_task_self(), src, PAGE_SZ, &dst, PAGE_SZ,
                                0, VM_REALLOCATE_ZERO_FILL_SOURCE, VM_FLAGS_ANYWHERE);
        printf("F) Same size + ZERO_FILL: kr=%d src=0x%llx dst=0x%llx same=%s\n",
               kr, src, dst, (src == dst) ? "YES" : "NO");
        if (kr == KERN_SUCCESS && src != dst) {
            /* Check if source is actually zeroed */
            unsigned char *sp = (unsigned char *)(uintptr_t)src;
            int all_zero = 1;
            for (int i = 0; i < PAGE_SZ; i++) {
                if (sp[i] != 0) { all_zero = 0; break; }
            }
            printf("   Source zero-filled: %s\n", all_zero ? "YES" : "NO (still has data)");
            mach_vm_deallocate(mach_task_self(), dst, PAGE_SZ);
            mach_vm_deallocate(mach_task_self(), src, PAGE_SZ);
        } else if (kr == KERN_SUCCESS) {
            /* Same address returned - ZERO_FILL_SOURCE is a no-op when not moved? */
            unsigned char *sp = (unsigned char *)(uintptr_t)src;
            int has_cc = (sp[0] == 0xCC);
            printf("   Same addr returned. Data preserved=%s (ZERO_FILL was no-op)\n",
                   has_cc ? "YES" : "NO");
            mach_vm_deallocate(mach_task_self(), dst, PAGE_SZ);
        } else {
            mach_vm_deallocate(mach_task_self(), src, PAGE_SZ);
        }
    }
    
    return 0;
}
