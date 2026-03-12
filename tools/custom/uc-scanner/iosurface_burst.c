/*
 * iosurface_burst.c — IOSurface burst-lock memory pressure test
 *
 * Authorized security research tool for MacBook Neo (A18 Pro).
 *
 * Hypothesis: IOSurface uses lazy (virtual-only) allocation. If we create
 * many surfaces and then lock+write them all simultaneously, the burst of
 * physical page faults may outpace jetsam's ability to react, potentially
 * causing kernel OOM or other memory-pressure anomalies.
 *
 * Phases:
 *   1. Create N surfaces (lazy — no physical pages yet)
 *   2. Lock ALL surfaces and write 1 byte per page to force page faults
 *   3. Release everything and measure recovery
 *
 * Usage: ./iosurface_burst [-n count] [-s size_mb]
 *   -n count    Number of surfaces (default: 16)
 *   -s size_mb  Size of each surface in MB (default: 256)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <mach/mach.h>
#include <IOSurface/IOSurface.h>
#include <CoreFoundation/CoreFoundation.h>

#define PAGE_SZ          4096
#define MAX_TOTAL_BYTES  (4ULL * 1024 * 1024 * 1024)  /* 4 GB safety cap */
#define MIN_FREE_BYTES   (256ULL * 1024 * 1024)        /* 256 MB floor */

static volatile int g_stop = 0;

/* Surfaces tracked globally for cleanup on SIGINT */
static IOSurfaceRef *g_surfaces = NULL;
static int g_created = 0;

static void sighandler(int sig) {
    (void)sig;
    fprintf(stderr, "\n[!] SIGINT — cleaning up %d surfaces...\n", g_created);
    g_stop = 1;
}

static void cleanup_surfaces(void) {
    if (!g_surfaces) return;
    for (int i = 0; i < g_created; i++) {
        if (g_surfaces[i]) {
            IOSurfaceUnlock(g_surfaces[i], 0, NULL);   /* safe even if not locked */
            CFRelease(g_surfaces[i]);
            g_surfaces[i] = NULL;
        }
    }
    free(g_surfaces);
    g_surfaces = NULL;
    g_created = 0;
}

static uint64_t get_free_memory(void) {
    vm_statistics64_data_t vm_stat;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64,
                          (host_info64_t)&vm_stat, &count) != KERN_SUCCESS)
        return 0;
    return (uint64_t)vm_stat.free_count * vm_page_size;
}

static double time_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

/*
 * Create an IOSurface of approximately target_bytes.
 * We pick width/height/bpr to get close to the requested size.
 */
static IOSurfaceRef create_surface_bytes(size_t target_bytes) {
    /*
     * Use a single-plane BGRA surface.
     * bpr = width * 4, alloc ~= height * bpr
     * Pick width=8192 => bpr=32768, then height = target / bpr.
     */
    int width = 8192;
    int bpr = width * 4;   /* 32768 */
    int height = (int)(target_bytes / (size_t)bpr);
    if (height < 1) height = 1;

    CFMutableDictionaryRef props = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    int format = 'BGRA';
    CFNumberRef w  = CFNumberCreate(NULL, kCFNumberIntType, &width);
    CFNumberRef h  = CFNumberCreate(NULL, kCFNumberIntType, &height);
    CFNumberRef b  = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
    CFNumberRef f  = CFNumberCreate(NULL, kCFNumberIntType, &format);
    CFDictionarySetValue(props, kIOSurfaceWidth, w);
    CFDictionarySetValue(props, kIOSurfaceHeight, h);
    CFDictionarySetValue(props, kIOSurfaceBytesPerRow, b);
    CFDictionarySetValue(props, kIOSurfacePixelFormat, f);

    IOSurfaceRef surf = IOSurfaceCreate(props);
    CFRelease(w); CFRelease(h); CFRelease(b); CFRelease(f); CFRelease(props);
    return surf;
}

static void usage(const char *prog) {
    fprintf(stderr,
        "Usage: %s [-n count] [-s size_mb]\n"
        "  -n count    Number of surfaces to create (default: 16)\n"
        "  -s size_mb  Size of each surface in MB (default: 256)\n"
        "  Max total allocation: 4 GB\n"
        "  Safety floor: stops burst if free memory < 256 MB\n",
        prog);
}

int main(int argc, char **argv) {
    int n_surfaces = 16;
    int size_mb = 256;

    int opt;
    while ((opt = getopt(argc, argv, "n:s:h")) != -1) {
        switch (opt) {
            case 'n': n_surfaces = atoi(optarg); break;
            case 's': size_mb = atoi(optarg); break;
            case 'h': default: usage(argv[0]); return 1;
        }
    }

    size_t surface_bytes = (size_t)size_mb * 1024 * 1024;
    uint64_t total_bytes = (uint64_t)n_surfaces * surface_bytes;

    if (n_surfaces < 1 || size_mb < 1) {
        fprintf(stderr, "[!] Invalid parameters.\n");
        usage(argv[0]);
        return 1;
    }
    if (total_bytes > MAX_TOTAL_BYTES) {
        fprintf(stderr, "[!] Total %llu MB exceeds 4 GB safety cap. Reduce -n or -s.\n",
                total_bytes / (1024 * 1024));
        return 1;
    }

    signal(SIGINT, sighandler);
    signal(SIGTERM, sighandler);

    printf("=== IOSurface Burst-Lock Memory Pressure Test ===\n");
    printf("PID: %d, UID: %d\n", getpid(), getuid());
    printf("Config: %d surfaces x %d MB = %llu MB total\n",
           n_surfaces, size_mb, total_bytes / (1024 * 1024));
    printf("Safety: max 4 GB total, stop if free < 256 MB\n\n");

    g_surfaces = calloc(n_surfaces, sizeof(IOSurfaceRef));
    if (!g_surfaces) {
        fprintf(stderr, "[!] calloc failed\n");
        return 1;
    }

    uint64_t free_baseline = get_free_memory();
    printf("[baseline] Free memory: %llu MB\n\n", free_baseline / (1024 * 1024));

    /* ── Phase 1: Create all surfaces (lazy, no lock) ── */
    printf("── Phase 1: Create %d surfaces (lazy allocation) ──\n", n_surfaces);
    double t0 = time_now();

    for (int i = 0; i < n_surfaces && !g_stop; i++) {
        g_surfaces[i] = create_surface_bytes(surface_bytes);
        if (!g_surfaces[i]) {
            printf("  [%d] FAILED to create surface\n", i);
            break;
        }
        g_created++;
        size_t actual = IOSurfaceGetAllocSize(g_surfaces[i]);
        printf("  [%2d] ID=%u  alloc=%zu MB\n",
               i, IOSurfaceGetID(g_surfaces[i]), actual / (1024 * 1024));
    }

    double t1 = time_now();
    uint64_t free_after_create = get_free_memory();
    printf("\nPhase 1 done: %d surfaces in %.3f s\n", g_created, t1 - t0);
    printf("[after create] Free memory: %llu MB (delta from baseline: %+lld MB)\n\n",
           free_after_create / (1024 * 1024),
           (int64_t)(free_after_create - free_baseline) / (1024 * 1024));

    if (g_stop) { cleanup_surfaces(); return 0; }

    /* ── Phase 2: Burst lock + write (force physical pages) ── */
    printf("── Phase 2: Burst lock + write 1 byte/page ──\n");
    double t2 = time_now();

    int locked = 0;
    int pages_touched = 0;

    for (int i = 0; i < g_created && !g_stop; i++) {
        /* Safety check before each surface */
        uint64_t free_now = get_free_memory();
        if (free_now < MIN_FREE_BYTES) {
            printf("  [%2d] SAFETY STOP: free memory %llu MB < 256 MB floor\n",
                   i, free_now / (1024 * 1024));
            break;
        }

        kern_return_t kr = IOSurfaceLock(g_surfaces[i], 0, NULL);
        if (kr != kIOReturnSuccess) {
            printf("  [%2d] Lock FAILED: 0x%08x\n", i, kr);
            continue;
        }

        void *base = IOSurfaceGetBaseAddress(g_surfaces[i]);
        size_t alloc = IOSurfaceGetAllocSize(g_surfaces[i]);
        if (!base) {
            printf("  [%2d] GetBaseAddress returned NULL\n", i);
            IOSurfaceUnlock(g_surfaces[i], 0, NULL);
            continue;
        }

        /* Write 1 byte per page to force physical allocation */
        int surf_pages = 0;
        for (size_t off = 0; off < alloc && !g_stop; off += PAGE_SZ) {
            ((volatile uint8_t *)base)[off] = 0xAA;
            surf_pages++;
        }

        locked++;
        pages_touched += surf_pages;

        free_now = get_free_memory();
        printf("  [%2d] Locked+wrote %d pages (%zu MB)  free=%llu MB\n",
               i, surf_pages, alloc / (1024 * 1024), free_now / (1024 * 1024));
    }

    double t3 = time_now();
    uint64_t free_after_burst = get_free_memory();
    printf("\nPhase 2 done: %d surfaces locked, %d pages touched in %.3f s\n",
           locked, pages_touched, t3 - t2);
    printf("[after burst]  Free memory: %llu MB (delta from baseline: %+lld MB)\n\n",
           free_after_burst / (1024 * 1024),
           (int64_t)(free_after_burst - free_baseline) / (1024 * 1024));

    /* ── Phase 3: Release everything ── */
    printf("── Phase 3: Unlock and release all surfaces ──\n");
    double t4 = time_now();

    cleanup_surfaces();

    double t5 = time_now();
    uint64_t free_after_release = get_free_memory();
    printf("Phase 3 done: cleanup in %.3f s\n", t5 - t4);
    printf("[after release] Free memory: %llu MB (recovered: %+lld MB from burst)\n\n",
           free_after_release / (1024 * 1024),
           (int64_t)(free_after_release - free_after_burst) / (1024 * 1024));

    /* ── Summary ── */
    printf("=== Summary ===\n");
    printf("  Baseline free:      %4llu MB\n", free_baseline / (1024 * 1024));
    printf("  After create:       %4llu MB  (delta %+lld MB) — lazy alloc?\n",
           free_after_create / (1024 * 1024),
           (int64_t)(free_after_create - free_baseline) / (1024 * 1024));
    printf("  After burst write:  %4llu MB  (delta %+lld MB) — physical commit\n",
           free_after_burst / (1024 * 1024),
           (int64_t)(free_after_burst - free_baseline) / (1024 * 1024));
    printf("  After release:      %4llu MB  (delta %+lld MB) — recovery\n",
           free_after_release / (1024 * 1024),
           (int64_t)(free_after_release - free_baseline) / (1024 * 1024));
    printf("  Phase 1 (create):   %.3f s\n", t1 - t0);
    printf("  Phase 2 (burst):    %.3f s\n", t3 - t2);
    printf("  Phase 3 (release):  %.3f s\n", t5 - t4);
    printf("  Pages touched:      %d (%llu MB)\n", pages_touched,
           (uint64_t)pages_touched * PAGE_SZ / (1024 * 1024));

    if (free_after_create > free_baseline - (total_bytes / 4)) {
        printf("\n  [FINDING] Create phase used < 25%% of expected memory\n");
        printf("           => IOSurface likely uses lazy/virtual-only allocation\n");
    }
    if (free_after_burst < free_after_create / 2) {
        printf("  [FINDING] Burst phase consumed >50%% of remaining free memory\n");
        printf("           => Physical pages committed on lock+write\n");
    }

    printf("\n=== Done (PID %d survived) ===\n", getpid());
    return 0;
}
