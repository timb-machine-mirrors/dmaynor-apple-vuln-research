/*
 * test_vmflags_fixed.c — Test VM_FLAGS_FIXED behavior with mach_vm_reallocate
 *
 * Explores whether mach_vm_reallocate (MIG #4829) respects VM_FLAGS_FIXED
 * for explicit address placement, and how it interacts with existing mappings.
 *
 * Tests:
 *   1. VM_FLAGS_FIXED targeting an occupied address (page B) — does it fail or overwrite?
 *   2. VM_FLAGS_FIXED targeting a known-free address — does it land exactly there?
 *   3. VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE targeting an occupied address
 *   4. Edge case: VM_FLAGS_FIXED targeting the source address itself (no-op move?)
 *
 * Build: clang -o test_vmflags_fixed test_vmflags_fixed.c
 * Usage: ./test_vmflags_fixed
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
        case KERN_SUCCESS:            return "KERN_SUCCESS";
        case KERN_INVALID_ARGUMENT:   return "KERN_INVALID_ARGUMENT";
        case KERN_NO_SPACE:           return "KERN_NO_SPACE";
        case KERN_INVALID_ADDRESS:    return "KERN_INVALID_ADDRESS";
        case KERN_PROTECTION_FAILURE: return "KERN_PROTECTION_FAILURE";
        default: {
            static char buf[48];
            snprintf(buf, sizeof(buf), "kern_return=0x%x (%d)", kr, kr);
            return buf;
        }
    }
}

/* Check first 'len' bytes at addr: returns count matching 'pattern' */
static int count_pattern(mach_vm_address_t addr, mach_vm_size_t len, uint8_t pattern) {
    uint8_t *p = (uint8_t *)addr;
    int count = 0;
    for (mach_vm_size_t i = 0; i < len; i++) {
        if (p[i] == pattern) count++;
    }
    return count;
}

/* Safely read memory via mach_vm_read (won't SEGV on unmapped) */
static int safe_read_pattern(mach_vm_address_t addr, mach_vm_size_t len, uint8_t pattern) {
    vm_offset_t data = 0;
    mach_msg_type_number_t data_cnt = 0;
    kern_return_t kr = mach_vm_read(mach_task_self(), addr, len, &data, &data_cnt);
    if (kr != KERN_SUCCESS) return -1; /* unmapped */
    uint8_t *p = (uint8_t *)data;
    int count = 0;
    for (mach_msg_type_number_t i = 0; i < data_cnt; i++) {
        if (p[i] == pattern) count++;
    }
    mach_vm_deallocate(mach_task_self(), data, data_cnt);
    return count;
}

/*
 * Test 1: VM_FLAGS_FIXED targeting an occupied page
 *
 * Allocate A and B adjacent. Fill A=0xAA, B=0xBB.
 * Reallocate A with VM_FLAGS_FIXED targeting B's address.
 * Expected: KERN_NO_SPACE (address occupied) — but let's see.
 */
static void test_fixed_occupied(void) {
    kern_return_t kr;

    printf(CYAN "=== Test 1: VM_FLAGS_FIXED targeting occupied address ===" RESET "\n");

    /* Allocate page A */
    mach_vm_address_t a = 0;
    kr = mach_vm_allocate(mach_task_self(), &a, PAGE_SZ, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: allocate A: %s" RESET "\n", kr_str(kr));
        return;
    }

    /* Allocate page B immediately after A */
    mach_vm_address_t b = a + PAGE_SZ;
    kr = mach_vm_allocate(mach_task_self(), &b, PAGE_SZ, VM_FLAGS_FIXED);
    if (kr != KERN_SUCCESS) {
        /* Adjacent not available, allocate B anywhere */
        printf("  Adjacent alloc failed (%s), allocating B anywhere\n", kr_str(kr));
        b = 0;
        kr = mach_vm_allocate(mach_task_self(), &b, PAGE_SZ, VM_FLAGS_ANYWHERE);
        if (kr != KERN_SUCCESS) {
            printf(RED "  FAIL: allocate B: %s" RESET "\n", kr_str(kr));
            mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
            return;
        }
    }

    /* Fill patterns */
    memset((void *)a, 0xAA, PAGE_SZ);
    memset((void *)b, 0xBB, PAGE_SZ);
    printf("  A=0x%llx (0xAA), B=0x%llx (0xBB)\n", a, b);

    /* Try reallocate A with FIXED to B's address */
    mach_vm_address_t dst = b;
    mach_vm_size_t dst_size = PAGE_SZ;
    kr = mach_vm_reallocate(
        mach_task_self(),
        a, PAGE_SZ,
        &dst, dst_size,
        0,   /* align_mask */
        0,   /* source_disposition: DEALLOCATE_SOURCE */
        VM_FLAGS_FIXED
    );

    printf("  Reallocate A -> B addr (FIXED): %s\n", kr_str(kr));
    printf("  Requested dst=0x%llx, actual dst=0x%llx\n", b, dst);

    if (kr == KERN_SUCCESS) {
        printf(YELLOW "  SURPRISING: FIXED to occupied address SUCCEEDED" RESET "\n");
        printf("  dst=0x%llx, matches B? %s\n", dst, (dst == b) ? "YES" : "NO");

        /* Check what's at dst */
        int aa_count = count_pattern(dst, PAGE_SZ, 0xAA);
        int bb_count = count_pattern(dst, PAGE_SZ, 0xBB);
        printf("  Dst content: 0xAA=%d, 0xBB=%d (of %d)\n", aa_count, bb_count, PAGE_SZ);

        if (aa_count == PAGE_SZ) {
            printf(RED "  B was OVERWRITTEN with A's data — implicit overwrite!" RESET "\n");
        } else if (bb_count == PAGE_SZ) {
            printf("  B's data preserved — A was moved but B not touched?\n");
        }

        /* Check if A's original address is still mapped */
        int a_check = safe_read_pattern(a, PAGE_SZ, 0xAA);
        if (a_check < 0) {
            printf("  A's original address: DEALLOCATED\n");
        } else {
            printf("  A's original address: still mapped (%d/16384 = 0xAA)\n", a_check);
        }

        /* Cleanup */
        if (dst != a) mach_vm_deallocate(mach_task_self(), dst, dst_size);
        if (dst != b) mach_vm_deallocate(mach_task_self(), b, PAGE_SZ);
        /* A may be deallocated by reallocate */
        int a_still = safe_read_pattern(a, PAGE_SZ, 0xAA);
        if (a_still >= 0 && a != dst) mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
    } else {
        printf(GREEN "  Expected: FIXED to occupied address correctly rejected" RESET "\n");
        /* Cleanup */
        mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
        mach_vm_deallocate(mach_task_self(), b, PAGE_SZ);
    }
    printf("\n");
}

/*
 * Test 2: VM_FLAGS_FIXED targeting a free address
 *
 * Allocate A, fill with 0xAA.
 * Allocate a page, note its address, deallocate it to create a known-free slot.
 * Reallocate A with VM_FLAGS_FIXED to the free slot.
 * Expected: KERN_SUCCESS, dst == free_addr.
 */
static void test_fixed_free(void) {
    kern_return_t kr;

    printf(CYAN "=== Test 2: VM_FLAGS_FIXED targeting free address ===" RESET "\n");

    /* Allocate source page A */
    mach_vm_address_t a = 0;
    kr = mach_vm_allocate(mach_task_self(), &a, PAGE_SZ, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: allocate A: %s" RESET "\n", kr_str(kr));
        return;
    }
    memset((void *)a, 0xAA, PAGE_SZ);

    /* Create a known-free address: allocate then deallocate */
    mach_vm_address_t free_addr = 0;
    kr = mach_vm_allocate(mach_task_self(), &free_addr, PAGE_SZ, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: allocate temp: %s" RESET "\n", kr_str(kr));
        mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
        return;
    }
    mach_vm_address_t target = free_addr;
    mach_vm_deallocate(mach_task_self(), free_addr, PAGE_SZ);

    printf("  A=0x%llx (0xAA), target free=0x%llx\n", a, target);

    /* Reallocate A with FIXED to the free address */
    mach_vm_address_t dst = target;
    mach_vm_size_t dst_size = PAGE_SZ;
    kr = mach_vm_reallocate(
        mach_task_self(),
        a, PAGE_SZ,
        &dst, dst_size,
        0,
        0,   /* DEALLOCATE_SOURCE */
        VM_FLAGS_FIXED
    );

    printf("  Reallocate A -> free addr (FIXED): %s\n", kr_str(kr));

    if (kr == KERN_SUCCESS) {
        printf("  Requested=0x%llx, actual=0x%llx, exact_match=%s\n",
               target, dst, (dst == target) ? "YES" : "NO");

        int aa_count = count_pattern(dst, PAGE_SZ, 0xAA);
        printf("  Content at dst: %d/%d bytes = 0xAA\n", aa_count, PAGE_SZ);

        if (dst == target && aa_count == PAGE_SZ) {
            printf(GREEN "  PASS: FIXED placement to free address works correctly" RESET "\n");
        } else if (dst != target) {
            printf(YELLOW "  NOTE: Kernel placed at different address despite FIXED" RESET "\n");
        }

        /* Check source deallocation */
        int a_check = safe_read_pattern(a, PAGE_SZ, 0xAA);
        if (a_check < 0) {
            printf("  Source (A) deallocated: YES\n");
        } else {
            printf("  Source (A) still mapped: %d/16384 = 0xAA\n", a_check);
        }

        mach_vm_deallocate(mach_task_self(), dst, dst_size);
        if (a != dst) {
            int a_still = safe_read_pattern(a, PAGE_SZ, 0x00);
            if (a_still >= 0) mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
        }
    } else {
        printf(RED "  FAIL: FIXED to free address rejected: %s" RESET "\n", kr_str(kr));
        mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
    }
    printf("\n");
}

/*
 * Test 3: VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE targeting occupied address
 *
 * This combination should allow placement at an occupied address by
 * overwriting the existing mapping.
 */
static void test_fixed_overwrite(void) {
    kern_return_t kr;

    printf(CYAN "=== Test 3: VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE ===" RESET "\n");

    /* Allocate A and B */
    mach_vm_address_t a = 0;
    kr = mach_vm_allocate(mach_task_self(), &a, PAGE_SZ, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: allocate A: %s" RESET "\n", kr_str(kr));
        return;
    }

    mach_vm_address_t b = 0;
    kr = mach_vm_allocate(mach_task_self(), &b, PAGE_SZ, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: allocate B: %s" RESET "\n", kr_str(kr));
        mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
        return;
    }

    memset((void *)a, 0xAA, PAGE_SZ);
    memset((void *)b, 0xBB, PAGE_SZ);
    printf("  A=0x%llx (0xAA), B=0x%llx (0xBB)\n", a, b);

    /* Reallocate A with FIXED | OVERWRITE to B's address */
    mach_vm_address_t dst = b;
    mach_vm_size_t dst_size = PAGE_SZ;
    kr = mach_vm_reallocate(
        mach_task_self(),
        a, PAGE_SZ,
        &dst, dst_size,
        0,
        0,   /* DEALLOCATE_SOURCE */
        VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE
    );

    printf("  Reallocate A -> B (FIXED|OVERWRITE): %s\n", kr_str(kr));

    if (kr == KERN_SUCCESS) {
        printf("  Requested=0x%llx, actual=0x%llx, exact=%s\n",
               b, dst, (dst == b) ? "YES" : "NO");

        int aa_count = count_pattern(dst, PAGE_SZ, 0xAA);
        int bb_count = count_pattern(dst, PAGE_SZ, 0xBB);
        printf("  Content at dst: 0xAA=%d, 0xBB=%d (of %d)\n", aa_count, bb_count, PAGE_SZ);

        if (aa_count == PAGE_SZ) {
            printf(GREEN "  CONFIRMED: OVERWRITE replaced B's mapping with A's data" RESET "\n");
        } else if (bb_count == PAGE_SZ) {
            printf(YELLOW "  B's data survived — OVERWRITE didn't replace content?" RESET "\n");
        } else {
            printf(YELLOW "  Mixed content — unexpected state" RESET "\n");
        }

        /* Check A's original location */
        int a_check = safe_read_pattern(a, PAGE_SZ, 0xAA);
        if (a_check < 0) {
            printf("  Source (A) deallocated: YES\n");
        } else {
            printf("  Source (A) still mapped: %d/16384 = 0xAA\n", a_check);
        }

        /* B's address is now dst, clean up */
        mach_vm_deallocate(mach_task_self(), dst, dst_size);
        if (a != dst) {
            int a_still = safe_read_pattern(a, PAGE_SZ, 0x00);
            if (a_still >= 0) mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
        }
    } else {
        printf(YELLOW "  FIXED|OVERWRITE rejected: %s" RESET "\n", kr_str(kr));
        printf("  This means OVERWRITE flag is not supported by mach_vm_reallocate\n");
        mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
        mach_vm_deallocate(mach_task_self(), b, PAGE_SZ);
    }
    printf("\n");
}

/*
 * Test 4: VM_FLAGS_FIXED targeting the source address itself
 *
 * What happens if we reallocate A to its own address? In-place no-op?
 * Same size, same address — should it succeed trivially?
 */
static void test_fixed_self(void) {
    kern_return_t kr;

    printf(CYAN "=== Test 4: VM_FLAGS_FIXED targeting source address (self) ===" RESET "\n");

    mach_vm_address_t a = 0;
    kr = mach_vm_allocate(mach_task_self(), &a, PAGE_SZ, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: allocate A: %s" RESET "\n", kr_str(kr));
        return;
    }
    memset((void *)a, 0xCC, PAGE_SZ);
    printf("  A=0x%llx (0xCC)\n", a);

    /* Reallocate A to its own address with FIXED */
    mach_vm_address_t dst = a;
    mach_vm_size_t dst_size = PAGE_SZ;
    kr = mach_vm_reallocate(
        mach_task_self(),
        a, PAGE_SZ,
        &dst, dst_size,
        0,
        0,   /* DEALLOCATE_SOURCE */
        VM_FLAGS_FIXED
    );

    printf("  Reallocate A -> A (FIXED, same addr): %s\n", kr_str(kr));

    if (kr == KERN_SUCCESS) {
        printf("  dst=0x%llx, same_as_src=%s\n", dst, (dst == a) ? "YES" : "NO");
        int cc_count = count_pattern(dst, PAGE_SZ, 0xCC);
        printf("  Content preserved: %d/%d bytes = 0xCC\n", cc_count, PAGE_SZ);

        if (dst == a && cc_count == PAGE_SZ) {
            printf(GREEN "  PASS: Self-targeted FIXED is a no-op, data preserved" RESET "\n");
        } else {
            printf(YELLOW "  Unexpected: dst or content differs" RESET "\n");
        }
        mach_vm_deallocate(mach_task_self(), dst, dst_size);
    } else {
        printf(YELLOW "  Self-targeted FIXED rejected: %s" RESET "\n", kr_str(kr));
        mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
    }
    printf("\n");
}

/*
 * Test 5: VM_FLAGS_FIXED with growth (dst_size > src_size)
 *
 * Reallocate A (1 page) to a free address as 2 pages with FIXED.
 * Does the growth page get zeroed? Does it land exactly?
 */
static void test_fixed_growth(void) {
    kern_return_t kr;

    printf(CYAN "=== Test 5: VM_FLAGS_FIXED with growth (1 -> 2 pages) ===" RESET "\n");

    mach_vm_address_t a = 0;
    kr = mach_vm_allocate(mach_task_self(), &a, PAGE_SZ, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: allocate A: %s" RESET "\n", kr_str(kr));
        return;
    }
    memset((void *)a, 0xDD, PAGE_SZ);

    /* Create a 2-page free slot */
    mach_vm_address_t slot = 0;
    kr = mach_vm_allocate(mach_task_self(), &slot, PAGE_SZ * 2, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: allocate slot: %s" RESET "\n", kr_str(kr));
        mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
        return;
    }
    mach_vm_address_t target = slot;
    mach_vm_deallocate(mach_task_self(), slot, PAGE_SZ * 2);

    printf("  A=0x%llx (0xDD, 1 page), target=0x%llx (2-page slot)\n", a, target);

    mach_vm_address_t dst = target;
    mach_vm_size_t dst_size = PAGE_SZ * 2;
    kr = mach_vm_reallocate(
        mach_task_self(),
        a, PAGE_SZ,
        &dst, dst_size,
        0,
        0,   /* DEALLOCATE_SOURCE */
        VM_FLAGS_FIXED
    );

    printf("  Reallocate A -> target (FIXED, grow 1->2): %s\n", kr_str(kr));

    if (kr == KERN_SUCCESS) {
        printf("  Requested=0x%llx, actual=0x%llx, exact=%s\n",
               target, dst, (dst == target) ? "YES" : "NO");

        int dd_p1 = count_pattern(dst, PAGE_SZ, 0xDD);
        int zero_p2 = count_pattern(dst + PAGE_SZ, PAGE_SZ, 0x00);
        printf("  Page 1 (data): %d/%d bytes = 0xDD\n", dd_p1, PAGE_SZ);
        printf("  Page 2 (growth): %d/%d bytes = 0x00\n", zero_p2, PAGE_SZ);

        if (dd_p1 == PAGE_SZ && zero_p2 == PAGE_SZ) {
            printf(GREEN "  PASS: Data copied, growth page zeroed, exact placement" RESET "\n");
        } else if (dd_p1 == PAGE_SZ && zero_p2 < PAGE_SZ) {
            printf(RED "  BUG: Growth page not fully zeroed — potential info leak" RESET "\n");
            /* Sample non-zero bytes */
            uint8_t *p2 = (uint8_t *)(dst + PAGE_SZ);
            printf("  First non-zero bytes in growth page: ");
            int shown = 0;
            for (int i = 0; i < PAGE_SZ && shown < 16; i++) {
                if (p2[i] != 0x00) {
                    printf("%02x ", p2[i]);
                    shown++;
                }
            }
            printf("\n");
        }

        mach_vm_deallocate(mach_task_self(), dst, dst_size);
        if (a != dst) {
            int a_still = safe_read_pattern(a, PAGE_SZ, 0x00);
            if (a_still >= 0) mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
        }
    } else {
        printf(YELLOW "  FIXED with growth rejected: %s" RESET "\n", kr_str(kr));
        mach_vm_deallocate(mach_task_self(), a, PAGE_SZ);
    }
    printf("\n");
}

/*
 * Test 6: VM_FLAGS_FIXED with shrink (dst_size < src_size)
 *
 * Reallocate A (2 pages) to a free address as 1 page with FIXED.
 * Does it truncate correctly?
 */
static void test_fixed_shrink(void) {
    kern_return_t kr;

    printf(CYAN "=== Test 6: VM_FLAGS_FIXED with shrink (2 -> 1 page) ===" RESET "\n");

    mach_vm_address_t a = 0;
    kr = mach_vm_allocate(mach_task_self(), &a, PAGE_SZ * 2, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: allocate A: %s" RESET "\n", kr_str(kr));
        return;
    }
    memset((void *)a, 0xEE, PAGE_SZ);           /* page 1 */
    memset((void *)(a + PAGE_SZ), 0xFF, PAGE_SZ); /* page 2 */

    /* Create a free slot */
    mach_vm_address_t slot = 0;
    kr = mach_vm_allocate(mach_task_self(), &slot, PAGE_SZ, VM_FLAGS_ANYWHERE);
    if (kr != KERN_SUCCESS) {
        printf(RED "  FAIL: allocate slot: %s" RESET "\n", kr_str(kr));
        mach_vm_deallocate(mach_task_self(), a, PAGE_SZ * 2);
        return;
    }
    mach_vm_address_t target = slot;
    mach_vm_deallocate(mach_task_self(), slot, PAGE_SZ);

    printf("  A=0x%llx (2 pages: 0xEE,0xFF), target=0x%llx (1-page slot)\n", a, target);

    mach_vm_address_t dst = target;
    mach_vm_size_t dst_size = PAGE_SZ;
    kr = mach_vm_reallocate(
        mach_task_self(),
        a, PAGE_SZ * 2,
        &dst, dst_size,
        0,
        0,   /* DEALLOCATE_SOURCE */
        VM_FLAGS_FIXED
    );

    printf("  Reallocate A -> target (FIXED, shrink 2->1): %s\n", kr_str(kr));

    if (kr == KERN_SUCCESS) {
        printf("  Requested=0x%llx, actual=0x%llx, exact=%s\n",
               target, dst, (dst == target) ? "YES" : "NO");

        int ee_count = count_pattern(dst, PAGE_SZ, 0xEE);
        printf("  Dst content: %d/%d bytes = 0xEE (first page data)\n", ee_count, PAGE_SZ);

        if (ee_count == PAGE_SZ) {
            printf(GREEN "  PASS: Shrink preserved first page data at exact address" RESET "\n");
        }

        /* Check if source's second page is deallocated */
        int ff_check = safe_read_pattern(a + PAGE_SZ, PAGE_SZ, 0xFF);
        if (ff_check < 0) {
            printf("  Source page 2 (truncated): DEALLOCATED\n");
        } else {
            printf("  Source page 2 still mapped: %d/16384 = 0xFF\n", ff_check);
        }

        mach_vm_deallocate(mach_task_self(), dst, dst_size);
        if (a != dst) {
            int a_still = safe_read_pattern(a, PAGE_SZ, 0x00);
            if (a_still >= 0) mach_vm_deallocate(mach_task_self(), a, PAGE_SZ * 2);
        }
    } else {
        printf(YELLOW "  FIXED with shrink rejected: %s" RESET "\n", kr_str(kr));
        mach_vm_deallocate(mach_task_self(), a, PAGE_SZ * 2);
    }
    printf("\n");
}

int main(void) {
    printf(CYAN "================================================================" RESET "\n");
    printf(CYAN " mach_vm_reallocate VM_FLAGS_FIXED Behavior Test" RESET "\n");
    printf(CYAN " macOS 26.4.1 — A18 Pro (MacBook Neo)" RESET "\n");
    printf(CYAN " MIG trap #4829" RESET "\n");
    printf(CYAN "================================================================" RESET "\n\n");

    printf("VM_FLAGS_FIXED  = 0x%x\n", VM_FLAGS_FIXED);
    printf("VM_FLAGS_ANYWHERE = 0x%x\n", VM_FLAGS_ANYWHERE);
    printf("VM_FLAGS_OVERWRITE = 0x%x\n", VM_FLAGS_OVERWRITE);
    printf("Page size: %d\n\n", PAGE_SZ);

    test_fixed_occupied();
    test_fixed_free();
    test_fixed_overwrite();
    test_fixed_self();
    test_fixed_growth();
    test_fixed_shrink();

    printf(CYAN "=== SUMMARY ===" RESET "\n");
    printf("All VM_FLAGS_FIXED tests complete.\n");
    printf("Review results above for security-relevant behavior.\n");
    printf("Key questions answered:\n");
    printf("  - Does FIXED to occupied address silently overwrite? (Test 1)\n");
    printf("  - Does FIXED land at exact requested address? (Test 2)\n");
    printf("  - Does FIXED|OVERWRITE work as expected? (Test 3)\n");
    printf("  - Is self-targeted FIXED a safe no-op? (Test 4)\n");
    printf("  - Are growth pages zeroed with FIXED? (Test 5)\n");
    printf("  - Does shrink+FIXED truncate correctly? (Test 6)\n");

    return 0;
}
