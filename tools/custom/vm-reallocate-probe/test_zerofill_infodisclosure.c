/*
 * test_zerofill_infodisclosure.c — Test ZERO_FILL_SOURCE info disclosure bug
 *
 * Tests whether VM_REALLOCATE_ZERO_FILL_SOURCE actually zeroes the source
 * when the kernel optimizes to keep the same address (in-place growth).
 *
 * The finding from vm_reallocate_probe.c showed that when ANYWHERE is used
 * and the region stays in place, ZERO_FILL_SOURCE is silently a no-op.
 * This test confirms and characterizes the info disclosure:
 *
 * 1. Allocate a page, fill with known pattern (0xDE)
 * 2. Reallocate in-place with ZERO_FILL_SOURCE
 * 3. Check if source region still has the pattern (BUG) or is zeroed (correct)
 * 4. Force an actual move by pre-allocating adjacent space
 * 5. Check if ZERO_FILL_SOURCE works when a real move occurs
 *
 * Build: clang -o test_zerofill_infodisclosure test_zerofill_infodisclosure.c
 * Usage: ./test_zerofill_infodisclosure
 *
 * Author: dmaynor — Apple Silicon Vuln Research
 * Date: 2026-04-15
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach/vm_statistics.h>

#define PAGE_SZ 16384  /* ARM64 page size */

#define RED     "\033[0;31m"
#define GREEN   "\033[0;32m"
#define YELLOW  "\033[0;33m"
#define CYAN    "\033[0;36m"
#define RESET   "\033[0m"

static const char *kr_str(kern_return_t kr) {
    switch (kr) {
        case KERN_SUCCESS: return "KERN_SUCCESS";
        case KERN_INVALID_ARGUMENT: return "KERN_INVALID_ARGUMENT";
        case KERN_NO_SPACE: return "KERN_NO_SPACE";
        default: {
            static char buf[48];
            snprintf(buf, sizeof(buf), "0x%x", kr);
            return buf;
        }
    }
}

/*
 * Test 1: In-place reallocate with ZERO_FILL_SOURCE
 * Expected correct behavior: source should be zeroed
 * Actual behavior (from prior testing): source retains data
 */
static int test_inplace_zerofill(void) {
    kern_return_t kr;
    mach_vm_address_t src = 0;
    mach_vm_size_t src_size = PAGE_SZ;

    printf(CYAN "=== Test 1: In-Place ZERO_FILL_SOURCE ===" RESET "\n");

    /* Allocate source page */
    kr = mach_vm_allocate(mach_task_self(), &src, src_size, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: allocate src: %s" RESET "\n", kr_str(kr));
        return -1;
    }

    /* Fill with known pattern */
    memset((void *)src, 0xDE, src_size);
    printf("  Allocated src at 0x%llx, filled with 0xDE\n", src);

    /* Verify pattern before reallocate */
    uint8_t *p = (uint8_t *)src;
    int pre_ok = 1;
    for (size_t i = 0; i < src_size; i++) {
        if (p[i] != 0xDE) { pre_ok = 0; break; }
    }
    printf("  Pre-reallocate pattern: %s\n", pre_ok ? "intact" : "CORRUPTED");

    /* Reallocate same size with ZERO_FILL_SOURCE + ANYWHERE */
    mach_vm_address_t dst = 0;
    mach_vm_size_t dst_size = src_size;

    kr = mach_vm_reallocate(
        mach_task_self(),
        src, src_size,
        &dst, dst_size,
        0,  /* align_mask */
        1,  /* VM_REALLOCATE_ZERO_FILL_SOURCE */
        VM_FLAGS_ANYWHERE
    );

    printf("  mach_vm_reallocate result: %s\n", kr_str(kr));
    printf("  src=0x%llx, dst=0x%llx, same_addr=%s\n",
           src, dst, (src == dst) ? "YES (in-place)" : "NO (moved)");

    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: reallocate failed" RESET "\n");
        mach_vm_deallocate(mach_task_self(), src, src_size);
        return -1;
    }

    if (src == dst) {
        /* In-place case: check if source was zeroed */
        int still_has_data = 0;
        int zero_count = 0;
        int pattern_count = 0;
        p = (uint8_t *)src;
        for (size_t i = 0; i < src_size; i++) {
            if (p[i] == 0xDE) pattern_count++;
            else if (p[i] == 0x00) zero_count++;
        }

        printf("  Source region bytes: 0xDE=%d, 0x00=%d, other=%d (of %d)\n",
               pattern_count, zero_count,
               (int)src_size - pattern_count - zero_count, (int)src_size);

        if (pattern_count == (int)src_size) {
            printf(RED "  BUG CONFIRMED: ZERO_FILL_SOURCE is NO-OP when in-place!" RESET "\n");
            printf(RED "  All %d bytes retain original 0xDE pattern — stale data disclosure" RESET "\n",
                   (int)src_size);
            mach_vm_deallocate(mach_task_self(), dst, dst_size);
            return 1; /* Bug confirmed */
        } else if (zero_count == (int)src_size) {
            printf(GREEN "  CORRECT: Source properly zeroed after in-place reallocate" RESET "\n");
            mach_vm_deallocate(mach_task_self(), dst, dst_size);
            return 0;
        } else {
            printf(YELLOW "  PARTIAL: Mixed state — %d pattern, %d zero" RESET "\n",
                   pattern_count, zero_count);
            mach_vm_deallocate(mach_task_self(), dst, dst_size);
            return 2; /* Unexpected */
        }
    } else {
        /* Moved case: check if OLD source address is now zeroed or deallocated */
        printf("  Region moved — checking source at 0x%llx\n", src);
        /* Source may be deallocated (SEGV) or zeroed, try reading carefully */
        /* Use mach_vm_read to safely check */
        vm_offset_t data = 0;
        mach_msg_type_number_t data_cnt = 0;
        kr = mach_vm_read(mach_task_self(), src, PAGE_SZ, &data, &data_cnt);
        if (kr != KERN_SUCCESS) {
            printf("  Source region DEALLOCATED (read failed: %s)\n", kr_str(kr));
            printf(YELLOW "  ZERO_FILL_SOURCE with move = source unmapped (not zero-filled)" RESET "\n");
        } else {
            p = (uint8_t *)data;
            int z = 0;
            for (size_t i = 0; i < data_cnt; i++) {
                if (p[i] == 0) z++;
            }
            printf("  Source region readable: %d/%d bytes are zero\n", z, data_cnt);
            if (z == (int)data_cnt) {
                printf(GREEN "  CORRECT: Source zero-filled after move" RESET "\n");
            } else {
                printf(RED "  BUG: Source not fully zeroed after move" RESET "\n");
            }
            mach_vm_deallocate(mach_task_self(), data, data_cnt);
        }
        mach_vm_deallocate(mach_task_self(), dst, dst_size);
        return 0;
    }
}

/*
 * Test 2: Force a MOVE by blocking adjacent space, then test ZERO_FILL
 * If ZERO_FILL works when an actual move happens but not in-place,
 * that confirms the bug is specifically in the optimization path.
 */
static int test_forced_move_zerofill(void) {
    kern_return_t kr;
    printf("\n" CYAN "=== Test 2: Forced Move ZERO_FILL_SOURCE ===" RESET "\n");

    /* Allocate source */
    mach_vm_address_t src = 0;
    kr = mach_vm_allocate(mach_task_self(), &src, PAGE_SZ, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: allocate src: %s" RESET "\n", kr_str(kr));
        return -1;
    }

    /* Block adjacent space to prevent in-place growth */
    mach_vm_address_t blocker = src + PAGE_SZ;
    kr = mach_vm_allocate(mach_task_self(), &blocker, PAGE_SZ, VM_FLAGS_FIXED);
    if (kr != KERN_SUCCESS) {
        /* Adjacent space already taken — try with overwrite */
        printf("  Adjacent 0x%llx not available (%s), trying further\n", blocker, kr_str(kr));
        /* Just allocate blocker anywhere — the forced move uses growth to require relocation */
        blocker = 0;
        kr = mach_vm_allocate(mach_task_self(), &blocker, PAGE_SZ, VM_FLAGS_ANYWHERE);
    }

    /* Fill source with pattern */
    memset((void *)src, 0xBE, PAGE_SZ);
    printf("  Source at 0x%llx (filled 0xBE), blocker at 0x%llx\n", src, blocker);

    /* Try to GROW (2x size) with ZERO_FILL_SOURCE — should force a move if blocker is adjacent */
    mach_vm_address_t dst = 0;
    mach_vm_size_t dst_size = PAGE_SZ * 2;  /* Growth forces move if blocked */

    kr = mach_vm_reallocate(
        mach_task_self(),
        src, PAGE_SZ,
        &dst, dst_size,
        0,
        1,  /* VM_REALLOCATE_ZERO_FILL_SOURCE */
        VM_FLAGS_ANYWHERE
    );

    printf("  Reallocate (grow 1→2 pages): %s\n", kr_str(kr));
    printf("  src=0x%llx, dst=0x%llx, moved=%s\n",
           src, dst, (src == dst) ? "NO" : "YES");

    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: reallocate failed" RESET "\n");
        mach_vm_deallocate(mach_task_self(), src, PAGE_SZ);
        mach_vm_deallocate(mach_task_self(), blocker, PAGE_SZ);
        return -1;
    }

    /* Check destination data integrity (first page should have 0xBE) */
    uint8_t *dp = (uint8_t *)dst;
    int dst_pattern = 0;
    for (size_t i = 0; i < PAGE_SZ; i++) {
        if (dp[i] == 0xBE) dst_pattern++;
    }
    printf("  Destination first page: %d/%d bytes = 0xBE\n", dst_pattern, PAGE_SZ);

    /* Check if growth pages are zeroed */
    int growth_zeros = 0;
    for (size_t i = PAGE_SZ; i < dst_size; i++) {
        if (dp[i] == 0x00) growth_zeros++;
    }
    printf("  Destination growth page: %d/%d bytes = 0x00\n", growth_zeros, PAGE_SZ);

    if (src != dst) {
        /* Region moved — check source */
        vm_offset_t data = 0;
        mach_msg_type_number_t data_cnt = 0;
        kr = mach_vm_read(mach_task_self(), src, PAGE_SZ, &data, &data_cnt);
        if (kr != KERN_SUCCESS) {
            printf("  Source DEALLOCATED despite ZERO_FILL_SOURCE flag!\n");
            printf(YELLOW "  When move occurs: source is DEALLOCATED, not zero-filled" RESET "\n");
        } else {
            uint8_t *sp = (uint8_t *)data;
            int src_zeros = 0, src_pattern = 0;
            for (size_t i = 0; i < data_cnt; i++) {
                if (sp[i] == 0x00) src_zeros++;
                else if (sp[i] == 0xBE) src_pattern++;
            }
            printf("  Source after move: 0xBE=%d, 0x00=%d (of %d)\n",
                   src_pattern, src_zeros, data_cnt);
            if (src_zeros == (int)data_cnt) {
                printf(GREEN "  CORRECT: Source zero-filled after move" RESET "\n");
            } else if (src_pattern > 0) {
                printf(RED "  BUG: Source retains %d pattern bytes after move with ZERO_FILL!" RESET "\n",
                       src_pattern);
            }
            mach_vm_deallocate(mach_task_self(), data, data_cnt);
        }
    } else {
        /* In-place even with growth — check data at src */
        uint8_t *sp = (uint8_t *)src;
        int src_pattern = 0;
        for (size_t i = 0; i < PAGE_SZ; i++) {
            if (sp[i] == 0xBE) src_pattern++;
        }
        printf("  In-place (even with blocker): source still has %d/%d pattern bytes\n",
               src_pattern, PAGE_SZ);
    }

    mach_vm_deallocate(mach_task_self(), dst, dst_size);
    mach_vm_deallocate(mach_task_self(), blocker, PAGE_SZ);
    return 0;
}

/*
 * Test 3: Multiple iterations to confirm consistency
 */
static int test_consistency(void) {
    printf("\n" CYAN "=== Test 3: Consistency (10 iterations) ===" RESET "\n");
    int bugs = 0, correct = 0, errors = 0;

    for (int i = 0; i < 10; i++) {
        kern_return_t kr;
        mach_vm_address_t src = 0;
        kr = mach_vm_allocate(mach_task_self(), &src, PAGE_SZ, VM_FLAGS_ANYWHERE);
        if (kr != KERN_SUCCESS) { errors++; continue; }

        memset((void *)src, 0xAA + i, PAGE_SZ);

        mach_vm_address_t dst = 0;
        kr = mach_vm_reallocate(mach_task_self(), src, PAGE_SZ,
                                &dst, PAGE_SZ, 0,
                                1, /* ZERO_FILL_SOURCE */
                                VM_FLAGS_ANYWHERE);
        if (kr != KERN_SUCCESS) {
            mach_vm_deallocate(mach_task_self(), src, PAGE_SZ);
            errors++;
            continue;
        }

        if (src == dst) {
            uint8_t *p = (uint8_t *)src;
            int has_pattern = (p[0] == (uint8_t)(0xAA + i));
            if (has_pattern) bugs++;
            else correct++;
        } else {
            /* Moved — check source via mach_vm_read */
            vm_offset_t data = 0;
            mach_msg_type_number_t cnt = 0;
            kr = mach_vm_read(mach_task_self(), src, PAGE_SZ, &data, &cnt);
            if (kr == KERN_SUCCESS) {
                uint8_t *p = (uint8_t *)data;
                if (p[0] == 0x00) correct++;
                else bugs++;
                mach_vm_deallocate(mach_task_self(), data, cnt);
            } else {
                /* Source unmapped = effectively "not zero-filled" but also not leaked */
                printf("  [%d] Source unmapped after move\n", i);
                correct++; /* Not an info disclosure if unmapped */
            }
        }

        mach_vm_deallocate(mach_task_self(), dst, PAGE_SZ);
    }

    printf("  Results: %d bug (stale data), %d correct, %d errors\n", bugs, correct, errors);
    if (bugs > 0) {
        printf(RED "  BUG CONFIRMED in %d/10 iterations" RESET "\n", bugs);
    } else {
        printf(GREEN "  All iterations behaved correctly" RESET "\n");
    }
    return bugs;
}

/*
 * Test 4: DEALLOCATE_SOURCE vs ZERO_FILL_SOURCE comparison
 */
static int test_option_comparison(void) {
    printf("\n" CYAN "=== Test 4: DEALLOCATE_SOURCE vs ZERO_FILL_SOURCE ===" RESET "\n");

    for (int opt = 0; opt <= 1; opt++) {
        const char *opt_name = opt ? "ZERO_FILL_SOURCE" : "DEALLOCATE_SOURCE";
        kern_return_t kr;
        mach_vm_address_t src = 0;
        kr = mach_vm_allocate(mach_task_self(), &src, PAGE_SZ, VM_FLAGS_ANYWHERE);
        if (kr != KERN_SUCCESS) continue;

        memset((void *)src, 0xCC, PAGE_SZ);

        mach_vm_address_t dst = 0;
        kr = mach_vm_reallocate(mach_task_self(), src, PAGE_SZ,
                                &dst, PAGE_SZ, 0,
                                opt, VM_FLAGS_ANYWHERE);

        printf("  %s: kr=%s, src=0x%llx, dst=0x%llx, same=%s\n",
               opt_name, kr_str(kr), src, dst,
               (src == dst) ? "YES" : "NO");

        if (kr == KERN_SUCCESS && src == dst) {
            uint8_t *p = (uint8_t *)src;
            int pattern_count = 0;
            for (size_t i = 0; i < PAGE_SZ; i++) {
                if (p[i] == 0xCC) pattern_count++;
            }
            printf("    In-place: %d/%d bytes retain 0xCC pattern\n", pattern_count, PAGE_SZ);
        }

        if (kr == KERN_SUCCESS)
            mach_vm_deallocate(mach_task_self(), dst, PAGE_SZ);
    }

    return 0;
}

int main(void) {
    printf(CYAN "================================================" RESET "\n");
    printf(CYAN " mach_vm_reallocate ZERO_FILL_SOURCE Info Disclosure Test" RESET "\n");
    printf(CYAN " macOS 26.4.1 (25E253) — A18 Pro" RESET "\n");
    printf(CYAN "================================================" RESET "\n\n");

    int result1 = test_inplace_zerofill();
    int result2 = test_forced_move_zerofill();
    int result3 = test_consistency();
    test_option_comparison();

    printf("\n" CYAN "=== SUMMARY ===" RESET "\n");
    if (result1 == 1 || result3 > 0) {
        printf(RED "VULNERABILITY CONFIRMED: ZERO_FILL_SOURCE is a no-op on in-place reallocate" RESET "\n");
        printf(RED "Stale data persists in source region when callers expect it to be zeroed" RESET "\n");
        printf("Impact: If any kernel/framework code relies on ZERO_FILL_SOURCE to clear\n");
        printf("sensitive data (keys, tokens, passwords) from the source region, the data\n");
        printf("remains readable by any code with access to that address range.\n");
    } else {
        printf(GREEN "No info disclosure detected — ZERO_FILL_SOURCE works correctly" RESET "\n");
    }

    return (result1 == 1 || result3 > 0) ? 1 : 0;
}
