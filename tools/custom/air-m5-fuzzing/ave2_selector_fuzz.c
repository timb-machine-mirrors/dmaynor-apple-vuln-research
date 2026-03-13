/*
 * ave2_selector_fuzz.c — Coverage-Guided AVE2 IOKit Selector Fuzzer
 *
 * Fuzzes AppleAVE2Driver IOKit external method selectors with
 * varied scalar/struct inputs. Previous testing discovered a hard
 * connection limit at 988. This fuzzer explores the method dispatch
 * table with mutated parameters.
 *
 * AVE2 is the hardware video encoder — historical target for
 * kernel exploitation (CVE-2023-32434 class bugs in video codecs).
 *
 * Build:
 *   clang -fsanitize=fuzzer -g -O2 -framework IOKit -framework CoreFoundation \
 *     ave2_selector_fuzz.c -o ave2_selector_fuzz
 *
 * Run:
 *   ./ave2_selector_fuzz corpus/ -max_len=512 -jobs=2
 *
 * Authorized security research — MacBook Air M5 (T8142)
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

/* Persistent connection — reused across iterations */
static io_connect_t g_conn = 0;
static int g_initialized = 0;
static uint64_t g_iterations = 0;

static int init_connection(void) {
    if (g_initialized && g_conn) return 1;

    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("AppleAVE2Driver"));
    if (!svc) return 0;

    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &g_conn);
    IOObjectRelease(svc);

    if (kr != KERN_SUCCESS) return 0;

    g_initialized = 1;
    return 1;
}

static void recycle_connection(void) {
    if (g_conn) {
        IOServiceClose(g_conn);
        g_conn = 0;
    }
    g_initialized = 0;
    init_connection();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    /*
     * Input format (minimum 10 bytes):
     * [0]     selector (0-255, but valid range is much smaller)
     * [1]     mode: 0=scalar-only, 1=struct-only, 2=mixed, 3=raw
     * [2:10]  scalar inputs (up to 2 x uint32_t)
     * [10+]   struct input data
     */
    if (size < 10) return 0;

    if (!init_connection()) return 0;

    g_iterations++;

    uint32_t selector = data[0]; /* Full 0-255 range to find valid selectors */
    uint8_t mode = data[1] % 4;

    /* Extract scalar inputs */
    uint64_t scalars[6];
    memset(scalars, 0, sizeof(scalars));
    scalars[0] = *(uint32_t *)(data + 2);
    scalars[1] = *(uint32_t *)(data + 6);

    /* Struct input */
    const void *struct_in = (size > 10) ? data + 10 : NULL;
    size_t struct_in_size = (size > 10) ? size - 10 : 0;
    if (struct_in_size > 4096) struct_in_size = 4096;

    /* Output buffers */
    uint64_t scalar_out[16] = {0};
    uint32_t scalar_out_cnt = 16;
    uint8_t struct_out[4096] = {0};
    size_t struct_out_size = sizeof(struct_out);

    kern_return_t kr;

    switch (mode) {
    case 0:
        /* Scalar-only: common for simple getters/setters */
        scalar_out_cnt = 4;
        kr = IOConnectCallScalarMethod(g_conn, selector,
            scalars, 2,
            scalar_out, &scalar_out_cnt);
        break;

    case 1:
        /* Struct-only: common for buffer-based operations */
        if (!struct_in || struct_in_size < 1) return 0;
        kr = IOConnectCallStructMethod(g_conn, selector,
            struct_in, struct_in_size,
            struct_out, &struct_out_size);
        break;

    case 2:
        /* Mixed: scalars + struct (most powerful — tests complex methods) */
        kr = IOConnectCallMethod(g_conn, selector,
            scalars, 2,           /* scalar input */
            struct_in, struct_in_size,  /* struct input */
            scalar_out, &scalar_out_cnt, /* scalar output */
            struct_out, &struct_out_size); /* struct output */
        break;

    case 3:
        /* Raw: pass fuzz data directly as both scalar and struct */
        {
            uint32_t raw_cnt = (size > 48) ? 6 : (uint32_t)(size / 8);
            for (uint32_t i = 0; i < raw_cnt && (i * 8 + 8) <= size; i++) {
                memcpy(&scalars[i], data + i * 8, 8);
            }
            kr = IOConnectCallMethod(g_conn, selector,
                scalars, raw_cnt,
                data, size,
                scalar_out, &scalar_out_cnt,
                struct_out, &struct_out_size);
        }
        break;
    }

    /* Periodically recycle connection to exercise teardown paths */
    if (g_iterations % 5000 == 0) {
        recycle_connection();
    }

    (void)kr;
    return 0;
}
