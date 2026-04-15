/*
 * vm_reallocate_probe.c — Probe the new mach_vm_reallocate() kernel MIG routine
 *
 * New in macOS 26.4.1 (25E253), MIG routine #4829.
 * This routine relocates pages from a source range to a destination range
 * within the same VM map.
 *
 * Signature:
 *   kern_return_t mach_vm_reallocate(
 *       vm_map_t target_task,
 *       mach_vm_address_t src,
 *       mach_vm_size_t src_size,
 *       mach_vm_address_t *dst,
 *       mach_vm_size_t dst_size,
 *       mach_vm_offset_t align_mask,
 *       int options,       // VM_REALLOCATE_DEALLOCATE_SOURCE (0) or VM_REALLOCATE_ZERO_FILL_SOURCE (1)
 *       int flags          // VM_FLAGS_ANYWHERE, VM_FLAGS_FIXED, etc.
 *   );
 *
 * Build: clang -o vm_reallocate_probe vm_reallocate_probe.c -framework Foundation
 * Usage: ./vm_reallocate_probe
 *
 * Author: dmaynor — Apple Silicon Vuln Research
 * Date: 2026-04-14
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach/vm_statistics.h>
#include <signal.h>
#include <unistd.h>

/* Color output helpers */
#define RED     "\033[0;31m"
#define GREEN   "\033[0;32m"
#define YELLOW  "\033[0;33m"
#define CYAN    "\033[0;36m"
#define RESET   "\033[0m"

#define PAGE_SZ 16384  /* ARM64 page size */

static const char *kern_return_str(kern_return_t kr) {
    switch (kr) {
        case KERN_SUCCESS:              return "KERN_SUCCESS";
        case KERN_INVALID_ADDRESS:      return "KERN_INVALID_ADDRESS";
        case KERN_PROTECTION_FAILURE:   return "KERN_PROTECTION_FAILURE";
        case KERN_NO_SPACE:             return "KERN_NO_SPACE";
        case KERN_INVALID_ARGUMENT:     return "KERN_INVALID_ARGUMENT";
        case KERN_FAILURE:              return "KERN_FAILURE";
        case KERN_RESOURCE_SHORTAGE:    return "KERN_RESOURCE_SHORTAGE";
        case KERN_NOT_RECEIVER:         return "KERN_NOT_RECEIVER";
        case KERN_NO_ACCESS:            return "KERN_NO_ACCESS";
        case KERN_INVALID_RIGHT:        return "KERN_INVALID_RIGHT";
        case KERN_INVALID_VALUE:        return "KERN_INVALID_VALUE";
        case KERN_ABORTED:              return "KERN_ABORTED";
        default: {
            static char buf[64];
            snprintf(buf, sizeof(buf), "UNKNOWN (%d / 0x%x)", kr, kr);
            return buf;
        }
    }
}

/* Write a known pattern into memory for verification */
static void fill_pattern(void *addr, size_t len, uint8_t seed) {
    uint8_t *p = (uint8_t *)addr;
    for (size_t i = 0; i < len; i++) {
        p[i] = (uint8_t)(seed + (i & 0xFF));
    }
}

/* Verify pattern is intact */
static int verify_pattern(void *addr, size_t len, uint8_t seed) {
    uint8_t *p = (uint8_t *)addr;
    for (size_t i = 0; i < len; i++) {
        if (p[i] != (uint8_t)(seed + (i & 0xFF))) {
            return 0;
        }
    }
    return 1;
}

static void print_header(const char *title) {
    printf("\n" CYAN "========================================" RESET "\n");
    printf(CYAN "  %s" RESET "\n", title);
    printf(CYAN "========================================" RESET "\n\n");
}

/*
 * TEST 1: Basic reallocate — same size, ANYWHERE, DEALLOCATE_SOURCE
 */
static void test_basic_reallocate(void) {
    print_header("TEST 1: Basic reallocate (same size, ANYWHERE, DEALLOCATE_SOURCE)");

    kern_return_t kr;
    mach_vm_address_t src = 0;
    mach_vm_size_t src_size = PAGE_SZ * 4;  /* 4 pages */

    /* Allocate source */
    kr = mach_vm_allocate(mach_task_self(), &src, src_size, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: mach_vm_allocate src: %s" RESET "\n", kern_return_str(kr));
        return;
    }
    printf("  Allocated source: 0x%llx (size 0x%llx)\n", src, src_size);

    /* Fill with pattern */
    fill_pattern((void *)(uintptr_t)src, (size_t)src_size, 0xAA);

    /* Reallocate to new location, same size */
    mach_vm_address_t dst = 0;
    mach_vm_size_t dst_size = src_size;

    kr = mach_vm_reallocate(
        mach_task_self(),
        src,
        src_size,
        &dst,
        dst_size,
        0,                              /* align_mask: no special alignment */
        VM_REALLOCATE_DEALLOCATE_SOURCE, /* options: unmap source after move */
        VM_FLAGS_ANYWHERE               /* flags: kernel picks dst address */
    );

    printf("  mach_vm_reallocate returned: %s\n", kern_return_str(kr));
    if (kr == KERN_SUCCESS) {
        printf(GREEN "  SUCCESS: dst = 0x%llx" RESET "\n", dst);
        printf("  Source was at 0x%llx, dst at 0x%llx (delta: %lld bytes)\n",
               src, dst, (int64_t)(dst - src));

        /* Verify data integrity */
        if (verify_pattern((void *)(uintptr_t)dst, (size_t)dst_size, 0xAA)) {
            printf(GREEN "  Data integrity: PASSED (pattern preserved)" RESET "\n");
        } else {
            printf(RED "  Data integrity: FAILED (data corrupted)" RESET "\n");
        }

        /* Check if source is still accessible */
        /* Using volatile to avoid compiler optimization */
        volatile uint8_t *src_ptr = (volatile uint8_t *)(uintptr_t)src;
        /* Set up signal handler for SIGSEGV/SIGBUS */
        printf("  Checking if source address is unmapped...\n");
        /* We'll just check via mach_vm_region instead of risking a crash */
        mach_vm_address_t region_addr = src;
        mach_vm_size_t region_size = 0;
        vm_region_basic_info_data_64_t info;
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t obj_name;
        kr = mach_vm_region(mach_task_self(), &region_addr, &region_size,
                           VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info,
                           &count, &obj_name);
        if (kr == KERN_SUCCESS && region_addr == src) {
            printf(YELLOW "  WARNING: Source address still mapped (region at 0x%llx)" RESET "\n", region_addr);
        } else {
            printf(GREEN "  Source address properly unmapped after DEALLOCATE_SOURCE" RESET "\n");
        }

        /* Cleanup */
        mach_vm_deallocate(mach_task_self(), dst, dst_size);
    } else {
        /* Cleanup source if reallocate failed */
        mach_vm_deallocate(mach_task_self(), src, src_size);
    }
}

/*
 * TEST 2: Reallocate with ZERO_FILL_SOURCE
 */
static void test_zero_fill_source(void) {
    print_header("TEST 2: Reallocate with ZERO_FILL_SOURCE");

    kern_return_t kr;
    mach_vm_address_t src = 0;
    mach_vm_size_t src_size = PAGE_SZ * 2;

    kr = mach_vm_allocate(mach_task_self(), &src, src_size, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: mach_vm_allocate: %s" RESET "\n", kern_return_str(kr));
        return;
    }
    printf("  Source: 0x%llx\n", src);
    fill_pattern((void *)(uintptr_t)src, (size_t)src_size, 0xBB);

    mach_vm_address_t dst = 0;
    mach_vm_size_t dst_size = src_size;

    kr = mach_vm_reallocate(
        mach_task_self(),
        src, src_size,
        &dst, dst_size,
        0,
        VM_REALLOCATE_ZERO_FILL_SOURCE,  /* options: zero-fill source after move */
        VM_FLAGS_ANYWHERE
    );

    printf("  Result: %s\n", kern_return_str(kr));
    if (kr == KERN_SUCCESS) {
        printf(GREEN "  dst = 0x%llx" RESET "\n", dst);

        /* Verify destination data */
        if (verify_pattern((void *)(uintptr_t)dst, (size_t)dst_size, 0xBB)) {
            printf(GREEN "  Destination data: INTACT" RESET "\n");
        } else {
            printf(RED "  Destination data: CORRUPTED" RESET "\n");
        }

        /* Check if source is zeroed */
        uint8_t *src_p = (uint8_t *)(uintptr_t)src;
        int all_zero = 1;
        for (size_t i = 0; i < (size_t)src_size; i++) {
            if (src_p[i] != 0) {
                all_zero = 0;
                break;
            }
        }
        if (all_zero) {
            printf(GREEN "  Source zero-filled: YES (all zeros)" RESET "\n");
        } else {
            printf(YELLOW "  Source zero-filled: NO (still has data)" RESET "\n");
        }

        mach_vm_deallocate(mach_task_self(), dst, dst_size);
        mach_vm_deallocate(mach_task_self(), src, src_size);
    } else {
        mach_vm_deallocate(mach_task_self(), src, src_size);
    }
}

/*
 * TEST 3: Resize — grow allocation
 */
static void test_grow(void) {
    print_header("TEST 3: Grow allocation (1 page -> 4 pages)");

    kern_return_t kr;
    mach_vm_address_t src = 0;
    mach_vm_size_t src_size = PAGE_SZ;

    kr = mach_vm_allocate(mach_task_self(), &src, src_size, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: alloc: %s" RESET "\n", kern_return_str(kr));
        return;
    }
    fill_pattern((void *)(uintptr_t)src, (size_t)src_size, 0xCC);
    printf("  Source: 0x%llx (1 page)\n", src);

    mach_vm_address_t dst = 0;
    mach_vm_size_t dst_size = PAGE_SZ * 4;

    kr = mach_vm_reallocate(
        mach_task_self(),
        src, src_size,
        &dst, dst_size,
        0,
        VM_REALLOCATE_DEALLOCATE_SOURCE,
        VM_FLAGS_ANYWHERE
    );

    printf("  Result: %s\n", kern_return_str(kr));
    if (kr == KERN_SUCCESS) {
        printf(GREEN "  dst = 0x%llx (4 pages)" RESET "\n", dst);

        /* Verify original data in first page */
        if (verify_pattern((void *)(uintptr_t)dst, (size_t)src_size, 0xCC)) {
            printf(GREEN "  Original data preserved in first page: YES" RESET "\n");
        } else {
            printf(RED "  Original data preserved: NO" RESET "\n");
        }

        /* Check if extra pages are zeroed */
        uint8_t *extra = (uint8_t *)(uintptr_t)(dst + src_size);
        int extra_zero = 1;
        for (size_t i = 0; i < (size_t)(dst_size - src_size); i++) {
            if (extra[i] != 0) {
                extra_zero = 0;
                break;
            }
        }
        printf("  Extra pages zero-filled: %s\n",
               extra_zero ? GREEN "YES" RESET : RED "NO" RESET);

        mach_vm_deallocate(mach_task_self(), dst, dst_size);
    } else {
        mach_vm_deallocate(mach_task_self(), src, src_size);
    }
}

/*
 * TEST 4: Shrink allocation
 */
static void test_shrink(void) {
    print_header("TEST 4: Shrink allocation (4 pages -> 1 page)");

    kern_return_t kr;
    mach_vm_address_t src = 0;
    mach_vm_size_t src_size = PAGE_SZ * 4;

    kr = mach_vm_allocate(mach_task_self(), &src, src_size, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: alloc: %s" RESET "\n", kern_return_str(kr));
        return;
    }
    fill_pattern((void *)(uintptr_t)src, (size_t)src_size, 0xDD);
    printf("  Source: 0x%llx (4 pages)\n", src);

    mach_vm_address_t dst = 0;
    mach_vm_size_t dst_size = PAGE_SZ;

    kr = mach_vm_reallocate(
        mach_task_self(),
        src, src_size,
        &dst, dst_size,
        0,
        VM_REALLOCATE_DEALLOCATE_SOURCE,
        VM_FLAGS_ANYWHERE
    );

    printf("  Result: %s\n", kern_return_str(kr));
    if (kr == KERN_SUCCESS) {
        printf(GREEN "  dst = 0x%llx (1 page)" RESET "\n", dst);

        /* Verify first page of data preserved */
        if (verify_pattern((void *)(uintptr_t)dst, (size_t)dst_size, 0xDD)) {
            printf(GREEN "  Data preserved in shrunken region: YES" RESET "\n");
        } else {
            printf(RED "  Data preserved: NO" RESET "\n");
        }

        mach_vm_deallocate(mach_task_self(), dst, dst_size);
    } else {
        mach_vm_deallocate(mach_task_self(), src, src_size);
    }
}

/*
 * TEST 5: Fixed destination address
 */
static void test_fixed_dst(void) {
    print_header("TEST 5: Fixed destination address (VM_FLAGS_FIXED)");

    kern_return_t kr;
    mach_vm_address_t src = 0;
    mach_vm_size_t size = PAGE_SZ * 2;

    kr = mach_vm_allocate(mach_task_self(), &src, size, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: alloc src: %s" RESET "\n", kern_return_str(kr));
        return;
    }
    fill_pattern((void *)(uintptr_t)src, (size_t)size, 0xEE);

    /* Allocate a target region, then deallocate it to get a known-free address */
    mach_vm_address_t target = 0;
    kr = mach_vm_allocate(mach_task_self(), &target, size, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: alloc target: %s" RESET "\n", kern_return_str(kr));
        mach_vm_deallocate(mach_task_self(), src, size);
        return;
    }
    mach_vm_deallocate(mach_task_self(), target, size);

    printf("  Source: 0x%llx, Target (freed): 0x%llx\n", src, target);

    mach_vm_address_t dst = target;
    kr = mach_vm_reallocate(
        mach_task_self(),
        src, size,
        &dst, size,
        0,
        VM_REALLOCATE_DEALLOCATE_SOURCE,
        VM_FLAGS_FIXED  /* Place at exact address */
    );

    printf("  Result: %s\n", kern_return_str(kr));
    if (kr == KERN_SUCCESS) {
        printf("  Requested dst: 0x%llx, Got: 0x%llx %s\n",
               target, dst,
               (dst == target) ? GREEN "(EXACT MATCH)" RESET : RED "(DIFFERENT!)" RESET);

        if (verify_pattern((void *)(uintptr_t)dst, (size_t)size, 0xEE)) {
            printf(GREEN "  Data integrity: PASSED" RESET "\n");
        } else {
            printf(RED "  Data integrity: FAILED" RESET "\n");
        }
        mach_vm_deallocate(mach_task_self(), dst, size);
    } else {
        mach_vm_deallocate(mach_task_self(), src, size);
    }
}

/*
 * TEST 6: Alignment mask
 */
static void test_alignment(void) {
    print_header("TEST 6: Alignment mask (1MB alignment)");

    kern_return_t kr;
    mach_vm_address_t src = 0;
    mach_vm_size_t size = PAGE_SZ;

    kr = mach_vm_allocate(mach_task_self(), &src, size, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: alloc: %s" RESET "\n", kern_return_str(kr));
        return;
    }
    fill_pattern((void *)(uintptr_t)src, (size_t)size, 0xFF);

    mach_vm_address_t dst = 0;
    mach_vm_offset_t align_mask = (1ULL << 20) - 1;  /* 1MB alignment */

    kr = mach_vm_reallocate(
        mach_task_self(),
        src, size,
        &dst, size,
        align_mask,
        VM_REALLOCATE_DEALLOCATE_SOURCE,
        VM_FLAGS_ANYWHERE
    );

    printf("  Result: %s\n", kern_return_str(kr));
    if (kr == KERN_SUCCESS) {
        printf("  dst = 0x%llx\n", dst);
        printf("  1MB aligned: %s (dst & 0xFFFFF = 0x%llx)\n",
               (dst & align_mask) == 0 ? GREEN "YES" RESET : RED "NO" RESET,
               dst & align_mask);
        mach_vm_deallocate(mach_task_self(), dst, size);
    } else {
        mach_vm_deallocate(mach_task_self(), src, size);
    }
}

/*
 * TEST 7: Cross-task reallocate (SECURITY TEST)
 * Can we reallocate another process's memory?
 */
static void test_cross_task(void) {
    print_header("TEST 7: Cross-task reallocate (SECURITY — target launchd pid 1)");

    kern_return_t kr;
    mach_port_t target_task;

    /* Try to get task port for pid 1 (launchd) */
    kr = task_for_pid(mach_task_self(), 1, &target_task);
    if (kr != KERN_SUCCESS) {
        printf(YELLOW "  task_for_pid(1) failed: %s (expected without root/SIP)" RESET "\n",
               kern_return_str(kr));
        printf("  Skipping cross-task test (would need root + SIP disabled)\n");
        return;
    }

    /* If we got here, we have task port — try reallocate */
    mach_vm_address_t dst = 0;
    kr = mach_vm_reallocate(
        target_task,
        0x100000000ULL,  /* arbitrary address in target */
        PAGE_SZ,
        &dst,
        PAGE_SZ,
        0,
        VM_REALLOCATE_DEALLOCATE_SOURCE,
        VM_FLAGS_ANYWHERE
    );

    printf("  Cross-task reallocate result: %s\n", kern_return_str(kr));
    if (kr == KERN_SUCCESS) {
        printf(RED "  WARNING: Cross-task reallocate SUCCEEDED! dst = 0x%llx" RESET "\n", dst);
        printf(RED "  This could be a security issue — kernel allowed VM manipulation of another task" RESET "\n");
    } else {
        printf(GREEN "  Cross-task reallocate denied: %s" RESET "\n", kern_return_str(kr));
    }
    mach_port_deallocate(mach_task_self(), target_task);
}

/*
 * TEST 8: Invalid inputs — error code enumeration
 */
static void test_invalid_inputs(void) {
    print_header("TEST 8: Invalid input error codes");

    kern_return_t kr;
    mach_vm_address_t src = 0;
    mach_vm_address_t dst;

    /* Allocate a valid source for some tests */
    kr = mach_vm_allocate(mach_task_self(), &src, PAGE_SZ, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: alloc: %s" RESET "\n", kern_return_str(kr));
        return;
    }

    /* 8a: NULL source address (unmapped) */
    dst = 0;
    kr = mach_vm_reallocate(mach_task_self(), 0, PAGE_SZ, &dst, PAGE_SZ,
                            0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
    printf("  8a) src=0 (unmapped):              %s\n", kern_return_str(kr));

    /* 8b: Zero source size */
    dst = 0;
    kr = mach_vm_reallocate(mach_task_self(), src, 0, &dst, PAGE_SZ,
                            0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
    printf("  8b) src_size=0:                     %s\n", kern_return_str(kr));

    /* 8c: Zero dest size */
    dst = 0;
    kr = mach_vm_reallocate(mach_task_self(), src, PAGE_SZ, &dst, 0,
                            0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
    printf("  8c) dst_size=0:                     %s\n", kern_return_str(kr));

    /* 8d: Non-page-aligned source */
    dst = 0;
    kr = mach_vm_reallocate(mach_task_self(), src + 1, PAGE_SZ, &dst, PAGE_SZ,
                            0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
    printf("  8d) Non-page-aligned src:           %s\n", kern_return_str(kr));

    /* 8e: Bogus options value */
    dst = 0;
    kr = mach_vm_reallocate(mach_task_self(), src, PAGE_SZ, &dst, PAGE_SZ,
                            0, 0xDEAD, VM_FLAGS_ANYWHERE);
    printf("  8e) options=0xDEAD:                 %s\n", kern_return_str(kr));

    /* 8f: Bogus flags value */
    dst = 0;
    kr = mach_vm_reallocate(mach_task_self(), src, PAGE_SZ, &dst, PAGE_SZ,
                            0, VM_REALLOCATE_DEALLOCATE_SOURCE, 0x7FFFFFFF);
    printf("  8f) flags=0x7FFFFFFF:               %s\n", kern_return_str(kr));

    /* 8g: Huge size (overflow test) */
    dst = 0;
    kr = mach_vm_reallocate(mach_task_self(), src, PAGE_SZ, &dst, 0xFFFFFFFFFFFF0000ULL,
                            0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
    printf("  8g) dst_size=0xFFFFFFFFFFFF0000:    %s\n", kern_return_str(kr));

    /* 8h: Source + size overflow */
    dst = 0;
    kr = mach_vm_reallocate(mach_task_self(), 0xFFFFFFFFFFFFC000ULL, PAGE_SZ * 4, &dst, PAGE_SZ,
                            0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
    printf("  8h) src+size overflow:              %s\n", kern_return_str(kr));

    /* 8i: MACH_PORT_NULL as task */
    dst = 0;
    kr = mach_vm_reallocate(MACH_PORT_NULL, src, PAGE_SZ, &dst, PAGE_SZ,
                            0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
    printf("  8i) task=MACH_PORT_NULL:            %s\n", kern_return_str(kr));

    /* 8j: Overlapping src and fixed dst */
    dst = src;  /* Try to reallocate onto itself */
    kr = mach_vm_reallocate(mach_task_self(), src, PAGE_SZ, &dst, PAGE_SZ,
                            0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_FIXED);
    printf("  8j) Overlapping (dst==src, FIXED):  %s\n", kern_return_str(kr));

    /* 8k: Alignment mask with non-power-of-2 minus 1 */
    dst = 0;
    kr = mach_vm_reallocate(mach_task_self(), src, PAGE_SZ, &dst, PAGE_SZ,
                            0xDEADBEEF, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
    printf("  8k) align_mask=0xDEADBEEF:          %s\n", kern_return_str(kr));

    mach_vm_deallocate(mach_task_self(), src, PAGE_SZ);
}

/*
 * TEST 9: Reallocate after mach_vm_protect (read-only source)
 */
static void test_readonly_source(void) {
    print_header("TEST 9: Reallocate read-only source");

    kern_return_t kr;
    mach_vm_address_t src = 0;
    mach_vm_size_t size = PAGE_SZ;

    kr = mach_vm_allocate(mach_task_self(), &src, size, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: alloc: %s" RESET "\n", kern_return_str(kr));
        return;
    }
    fill_pattern((void *)(uintptr_t)src, (size_t)size, 0x42);

    /* Make source read-only */
    kr = mach_vm_protect(mach_task_self(), src, size, FALSE, VM_PROT_READ);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: protect: %s" RESET "\n", kern_return_str(kr));
        mach_vm_deallocate(mach_task_self(), src, size);
        return;
    }

    mach_vm_address_t dst = 0;
    kr = mach_vm_reallocate(mach_task_self(), src, size, &dst, size,
                            0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
    printf("  Read-only source reallocate: %s\n", kern_return_str(kr));
    if (kr == KERN_SUCCESS) {
        printf(GREEN "  dst = 0x%llx" RESET "\n", dst);

        /* Check if destination preserves protection */
        mach_vm_address_t region_addr = dst;
        mach_vm_size_t region_size = 0;
        vm_region_basic_info_data_64_t info;
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t obj_name;
        kr = mach_vm_region(mach_task_self(), &region_addr, &region_size,
                           VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info,
                           &count, &obj_name);
        if (kr == KERN_SUCCESS) {
            printf("  Destination protection: %s%s%s\n",
                   (info.protection & VM_PROT_READ) ? "R" : "-",
                   (info.protection & VM_PROT_WRITE) ? "W" : "-",
                   (info.protection & VM_PROT_EXECUTE) ? "X" : "-");
            if (!(info.protection & VM_PROT_WRITE)) {
                printf(YELLOW "  NOTE: Protection preserved (still read-only)" RESET "\n");
            } else {
                printf(RED "  SECURITY: Write protection NOT preserved after reallocate!" RESET "\n");
            }
        }

        if (verify_pattern((void *)(uintptr_t)dst, (size_t)size, 0x42)) {
            printf(GREEN "  Data integrity: PASSED" RESET "\n");
        }
        mach_vm_deallocate(mach_task_self(), dst, size);
    } else {
        mach_vm_deallocate(mach_task_self(), src, size);
    }
}

/*
 * TEST 10: Rapid fire — stress test for race conditions
 */
static void test_rapid_fire(void) {
    print_header("TEST 10: Rapid-fire reallocate (100 iterations)");

    kern_return_t kr;
    int success = 0, fail = 0;

    mach_vm_address_t addr = 0;
    kr = mach_vm_allocate(mach_task_self(), &addr, PAGE_SZ, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: initial alloc: %s" RESET "\n", kern_return_str(kr));
        return;
    }
    fill_pattern((void *)(uintptr_t)addr, PAGE_SZ, 0x77);

    for (int i = 0; i < 100; i++) {
        mach_vm_address_t new_addr = 0;
        kr = mach_vm_reallocate(mach_task_self(), addr, PAGE_SZ, &new_addr, PAGE_SZ,
                                0, VM_REALLOCATE_DEALLOCATE_SOURCE, VM_FLAGS_ANYWHERE);
        if (kr == KERN_SUCCESS) {
            success++;
            addr = new_addr;
        } else {
            fail++;
            printf(RED "  Iteration %d failed: %s" RESET "\n", i, kern_return_str(kr));
            break;
        }
    }

    printf("  Results: %d success, %d fail\n", success, fail);
    if (success == 100 && verify_pattern((void *)(uintptr_t)addr, PAGE_SZ, 0x77)) {
        printf(GREEN "  Data integrity after 100 relocations: PASSED" RESET "\n");
    } else if (success > 0) {
        printf(YELLOW "  Data integrity: %s" RESET "\n",
               verify_pattern((void *)(uintptr_t)addr, PAGE_SZ, 0x77) ? "PASSED" : "FAILED");
    }

    if (success > 0) {
        mach_vm_deallocate(mach_task_self(), addr, PAGE_SZ);
    }
}

int main(int argc, char *argv[]) {
    printf(CYAN "\nmach_vm_reallocate() Kernel Routine Probe" RESET "\n");
    printf("macOS 26.4.1 (25E253) — MIG routine #4829\n");
    printf("Target: %s\n", "mach_task_self()");
    printf("Page size: %d bytes\n", PAGE_SZ);
    printf("PID: %d\n\n", getpid());

    test_basic_reallocate();
    test_zero_fill_source();
    test_grow();
    test_shrink();
    test_fixed_dst();
    test_alignment();
    test_cross_task();
    test_invalid_inputs();
    test_readonly_source();
    test_rapid_fire();

    printf("\n" CYAN "========================================" RESET "\n");
    printf(CYAN "  ALL TESTS COMPLETE" RESET "\n");
    printf(CYAN "========================================" RESET "\n\n");

    return 0;
}
