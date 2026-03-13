/*
 * mte_test.c -- MTE4 Memory Tagging behavior verification
 *
 * Tests store-only MTE on MacBook Air M5 (T8142).
 * Verifies: tag checking on stores, no checking on loads,
 * tag brute-force feasibility, and timing differences.
 *
 * Authorized security research tool.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <signal.h>
#include <setjmp.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <unistd.h>
#include <mach/mach.h>

static sigjmp_buf jump_buf;
static volatile int fault_caught = 0;

static void segv_handler(int sig, siginfo_t *info, void *ctx) {
    (void)sig; (void)info; (void)ctx;
    fault_caught = 1;
    siglongjmp(jump_buf, 1);
}

static uint64_t time_ns(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000000ULL + (uint64_t)tv.tv_usec * 1000ULL;
}

/* ARM64 MTE intrinsics (if available) */
#if defined(__ARM_FEATURE_MEMORY_TAGGING) && __ARM_FEATURE_MEMORY_TAGGING
#include <arm_acle.h>
#define HAS_MTE_INTRINSICS 1
#else
#define HAS_MTE_INTRINSICS 0
#endif

/* Manual MTE tag manipulation via inline asm */
static void *set_tag(void *ptr, uint8_t tag) {
    uint64_t addr = (uint64_t)ptr;
    addr = (addr & 0x00FFFFFFFFFFFFFFULL) | ((uint64_t)(tag & 0xF) << 56);
    return (void *)addr;
}

static uint8_t get_tag(void *ptr) {
    return ((uint64_t)ptr >> 56) & 0xF;
}

int main() {
    printf("=== MTE4 Behavior Test (M5 / T8142) ===\n\n");
    
    /* Check MTE availability */
    printf("MTE intrinsics available: %s\n", HAS_MTE_INTRINSICS ? "YES" : "NO");
    printf("Page size: %d\n", getpagesize());
    
    /* Set up signal handler for tag faults */
    struct sigaction sa = {0};
    sa.sa_sigaction = segv_handler;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    
    /* Test 1: Allocate with mmap and check if MTE tags are supported */
    printf("\n--- Test 1: mmap + MTE tag support ---\n");
    
    size_t sz = 4096;
    void *mem = mmap(NULL, sz, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    printf("mmap base: %p (tag=%u)\n", mem, get_tag(mem));
    
    /* Write to verify basic access works */
    memset(mem, 0x41, 64);
    printf("Basic write: OK\n");
    
    /* Test 2: Try to set MTE tags via IRG (insert random tag) instruction */
    printf("\n--- Test 2: IRG instruction (insert random tag) ---\n");
    
#ifdef __aarch64__
    void *tagged_ptr = NULL;
    fault_caught = 0;
    
    if (sigsetjmp(jump_buf, 1) == 0) {
        /* IRG Xd, Xn — generate random tag */
        __asm__ volatile (
            "irg %0, %1"
            : "=r" (tagged_ptr)
            : "r" (mem)
        );
        printf("IRG succeeded: %p -> %p (tag=%u)\n", 
               mem, tagged_ptr, get_tag(tagged_ptr));
    } else {
        printf("IRG faulted (MTE not available for userspace)\n");
    }
    
    /* Test 3: Try STG (store tag) instruction */
    printf("\n--- Test 3: STG instruction (store allocation tag) ---\n");
    fault_caught = 0;
    
    if (sigsetjmp(jump_buf, 1) == 0) {
        void *tagged = set_tag(mem, 5);
        __asm__ volatile (
            "stg %0, [%0]"
            : : "r" (tagged)
            : "memory"
        );
        printf("STG succeeded: stored tag 5 at %p\n", tagged);
    } else {
        printf("STG faulted: %s\n", fault_caught ? "SIGBUS/SIGSEGV" : "unknown");
    }
    
    /* Test 4: Try LDG (load allocation tag) instruction */
    printf("\n--- Test 4: LDG instruction (load allocation tag) ---\n");
    fault_caught = 0;
    
    if (sigsetjmp(jump_buf, 1) == 0) {
        void *result = NULL;
        __asm__ volatile (
            "ldg %0, [%1]"
            : "=r" (result)
            : "r" (mem)
        );
        printf("LDG succeeded: tag at %p = %u\n", mem, get_tag(result));
    } else {
        printf("LDG faulted: MTE tag operations not available for userspace\n");
    }
    
    /* Test 5: Try ADDG (add with tag) */
    printf("\n--- Test 5: ADDG instruction ---\n");
    fault_caught = 0;
    
    if (sigsetjmp(jump_buf, 1) == 0) {
        void *result = NULL;
        __asm__ volatile (
            "addg %0, %1, #16, #3"  /* offset=16, tag_offset=3 */
            : "=r" (result)
            : "r" (mem)
        );
        printf("ADDG succeeded: %p -> %p (tag=%u)\n", 
               mem, result, get_tag(result));
    } else {
        printf("ADDG faulted\n");
    }
    
    /* Test 6: Try SUBG (subtract with tag) */
    printf("\n--- Test 6: SUBG instruction ---\n");
    fault_caught = 0;
    
    if (sigsetjmp(jump_buf, 1) == 0) {
        void *result = NULL;
        __asm__ volatile (
            "subg %0, %1, #0, #0"
            : "=r" (result)
            : "r" (mem)
        );
        printf("SUBG succeeded: %p -> %p (tag=%u)\n",
               mem, result, get_tag(result));
    } else {
        printf("SUBG faulted\n");
    }

    /* Test 7: Tagged pointer store test */
    printf("\n--- Test 7: Store with wrong tag (should fault if MTE active) ---\n");
    fault_caught = 0;
    
    if (sigsetjmp(jump_buf, 1) == 0) {
        /* Set a wrong tag in the pointer's top byte */
        void *wrong_tag = set_tag(mem, 0xA);
        volatile uint64_t *p = (volatile uint64_t *)wrong_tag;
        *p = 0xDEADBEEF;
        printf("Store with tag 0xA: succeeded (no fault) — MTE not enforcing on this page\n");
    } else {
        printf("Store with wrong tag: FAULTED — MTE is enforcing!\n");
    }
    
    /* Test 8: Tagged pointer load test */
    printf("\n--- Test 8: Load with wrong tag ---\n");
    fault_caught = 0;
    
    if (sigsetjmp(jump_buf, 1) == 0) {
        void *wrong_tag = set_tag(mem, 0xB);
        volatile uint64_t *p = (volatile uint64_t *)wrong_tag;
        uint64_t val = *p;
        printf("Load with tag 0xB: succeeded (val=0x%llx) — loads not checked (store-only mode)\n", val);
        (void)val;
    } else {
        printf("Load with wrong tag: FAULTED — unexpected for store-only mode\n");
    }
    
    /* Test 9: Timing test — store with matching vs mismatching tag */
    printf("\n--- Test 9: Timing comparison ---\n");
    
    /* Warm up */
    for (int i = 0; i < 1000; i++) {
        volatile uint64_t *p = (volatile uint64_t *)mem;
        *p = i;
    }
    
    uint64_t t0, t1;
    int N = 100000;
    
    /* Time stores with tag 0 (default/matching) */
    t0 = time_ns();
    for (int i = 0; i < N; i++) {
        volatile uint64_t *p = (volatile uint64_t *)mem;
        *p = i;
    }
    t1 = time_ns();
    printf("  Store (tag 0, matching): %llu ns / %d = %.1f ns/op\n", t1-t0, N, (double)(t1-t0)/N);
    
    /* Time stores with tag 5 (should be mismatched if MTE active) */
    void *tagged_mem = set_tag(mem, 5);
    t0 = time_ns();
    fault_caught = 0;
    if (sigsetjmp(jump_buf, 1) == 0) {
        for (int i = 0; i < N; i++) {
            volatile uint64_t *p = (volatile uint64_t *)tagged_mem;
            *p = i;
        }
        t1 = time_ns();
        printf("  Store (tag 5, mismatched): %llu ns / %d = %.1f ns/op\n", t1-t0, N, (double)(t1-t0)/N);
    } else {
        printf("  Store (tag 5, mismatched): FAULTED after some iterations\n");
    }
    
#else
    printf("Not ARM64 — MTE tests skipped\n");
#endif
    
    munmap(mem, sz);
    
    printf("\n=== MTE Test Complete ===\n");
    return 0;
}
