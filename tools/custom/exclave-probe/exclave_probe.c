/*
 * exclave_probe.c — _exclaves_ctl_trap opcode prober
 *
 * Systematically invokes each _exclaves_ctl_trap operation code from
 * unprivileged userspace to determine access control, error codes,
 * and reachability of each Exclave subsystem.
 *
 * Usage:
 *   ./exclave_probe              # Probe all opcodes
 *   ./exclave_probe --opcode 7   # Probe only lookup_service (opcode 7)
 *   ./exclave_probe --json       # JSON output
 *
 * Authorized security research tool for MacBook Neo (A18 Pro).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
#include <unistd.h>
#include <sys/time.h>
#include <mach/mach.h>

#include <dlfcn.h>

/*
 * Raw Mach trap via inline assembly.
 * Mach trap 88 = -0x58. The kernel dispatches based on x16.
 * x0-x7 are passed through as arguments.
 */
static int raw_exclaves_ctl_trap(uint64_t x0, uint64_t x1, uint64_t x2,
                                  uint64_t x3, uint64_t x4, uint64_t x5,
                                  uint64_t x6, uint64_t x7) {
    register uint64_t r0 __asm__("x0") = x0;
    register uint64_t r1 __asm__("x1") = x1;
    register uint64_t r2 __asm__("x2") = x2;
    register uint64_t r3 __asm__("x3") = x3;
    register uint64_t r4 __asm__("x4") = x4;
    register uint64_t r5 __asm__("x5") = x5;
    register uint64_t r6 __asm__("x6") = x6;
    register uint64_t r7 __asm__("x7") = x7;

    __asm__ volatile(
        "mov x16, #-0x58\n"
        "svc #0x80\n"
        : "+r"(r0)
        : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r6), "r"(r7)
        : "x16", "memory", "cc"
    );
    return (int)r0;
}

/*
 * Higher-level wrappers resolved via dlsym at runtime.
 * These are exported from libsystem_kernel (in dyld shared cache).
 */
typedef int (*exclaves_boot_t)(uint64_t, int);
typedef int (*exclaves_launch_conclave_t)(uint64_t, uint64_t, uint64_t);
typedef int (*exclaves_endpoint_call_t)(uint64_t, uint64_t, void *, uint64_t,
                                        uint64_t *, uint64_t *);
typedef int (*exclaves_lookup_service_t)(uint64_t, const char *, uint64_t *);
typedef int (*exclaves_outbound_buffer_create_t)(uint64_t, uint64_t, uint64_t *);
typedef int (*exclaves_inbound_buffer_create_t)(uint64_t, uint64_t, uint64_t *);
typedef int (*exclaves_sensor_create_t)(uint64_t, uint64_t, uint64_t *);
typedef int (*exclaves_sensor_start_t)(uint64_t, uint64_t, uint64_t *);
typedef int (*exclaves_sensor_stop_t)(uint64_t, uint64_t, uint64_t *);
typedef int (*exclaves_sensor_status_t)(uint64_t, uint64_t, uint64_t *);
typedef int (*exclaves_notification_create_t)(uint64_t, const char *, uint64_t *);
typedef int (*exclaves_indicator_min_on_time_t)(uint64_t, uint64_t, uint64_t *);
typedef int (*exclaves_audio_buffer_create_t)(uint64_t, uint64_t, uint64_t *);
typedef int (*exclaves_aoe_setup_t)(uint64_t, uint64_t, uint64_t);

static exclaves_boot_t fn_boot;
static exclaves_launch_conclave_t fn_launch_conclave;
static exclaves_endpoint_call_t fn_endpoint_call;
static exclaves_lookup_service_t fn_lookup_service;
static exclaves_outbound_buffer_create_t fn_outbound_buffer_create;
static exclaves_sensor_create_t fn_sensor_create;
static exclaves_sensor_start_t fn_sensor_start;
static exclaves_sensor_stop_t fn_sensor_stop;
static exclaves_sensor_status_t fn_sensor_status;
static exclaves_notification_create_t fn_notification_create;
static exclaves_indicator_min_on_time_t fn_indicator_min_on_time;
static exclaves_audio_buffer_create_t fn_audio_buffer_create;
static exclaves_aoe_setup_t fn_aoe_setup;

static void resolve_symbols(void) {
    void *h = RTLD_DEFAULT;
    fn_boot = (exclaves_boot_t)dlsym(h, "exclaves_boot");
    fn_launch_conclave = (exclaves_launch_conclave_t)dlsym(h, "exclaves_launch_conclave");
    fn_endpoint_call = (exclaves_endpoint_call_t)dlsym(h, "exclaves_endpoint_call");
    fn_lookup_service = (exclaves_lookup_service_t)dlsym(h, "exclaves_lookup_service");
    fn_outbound_buffer_create = (exclaves_outbound_buffer_create_t)dlsym(h, "exclaves_outbound_buffer_create");
    fn_sensor_create = (exclaves_sensor_create_t)dlsym(h, "exclaves_sensor_create");
    fn_sensor_start = (exclaves_sensor_start_t)dlsym(h, "exclaves_sensor_start");
    fn_sensor_stop = (exclaves_sensor_stop_t)dlsym(h, "exclaves_sensor_stop");
    fn_sensor_status = (exclaves_sensor_status_t)dlsym(h, "exclaves_sensor_status");
    fn_notification_create = (exclaves_notification_create_t)dlsym(h, "exclaves_notification_create");
    fn_indicator_min_on_time = (exclaves_indicator_min_on_time_t)dlsym(h, "exclaves_indicator_min_on_time");
    fn_audio_buffer_create = (exclaves_audio_buffer_create_t)dlsym(h, "exclaves_audio_buffer_create");
    fn_aoe_setup = (exclaves_aoe_setup_t)dlsym(h, "exclaves_aoe_setup");

    printf("Symbol resolution:\n");
    printf("  boot=%p launch_conclave=%p endpoint_call=%p lookup_service=%p\n",
           (void*)fn_boot, (void*)fn_launch_conclave,
           (void*)fn_endpoint_call, (void*)fn_lookup_service);
    printf("  outbound_buf=%p sensor_create=%p notification=%p indicator=%p\n",
           (void*)fn_outbound_buffer_create, (void*)fn_sensor_create,
           (void*)fn_notification_create, (void*)fn_indicator_min_on_time);
    printf("  audio_buf=%p aoe_setup=%p\n\n",
           (void*)fn_audio_buffer_create, (void*)fn_aoe_setup);
}

/* Operation code definitions (x1 register values) */
#define OP_ENDPOINT_CALL       0x01000000
#define OP_BUFFER_CREATE       0x02000000  /* outbound (x5=1) or inbound (x5=2) */
#define OP_INBOUND_COPYIN      0x03000000
#define OP_OUTBOUND_COPYOUT    0x04000000
#define OP_BOOT                0x05000000
#define OP_LAUNCH_CONCLAVE     0x06000000
#define OP_LOOKUP_SERVICE      0x07000000
#define OP_AUDIO_BUF_CREATE    0x08000000
#define OP_AUDIO_BUF_COPYOUT   0x09000000
#define OP_SENSOR_CREATE       0x0A000000
#define OP_SENSOR_START        0x0B000000
#define OP_SENSOR_STOP         0x0C000000
#define OP_SENSOR_STATUS       0x0D000000
#define OP_NOTIFICATION_CREATE 0x0E000000
#define OP_AOE_SETUP           0x0F000000
#define OP_AOE_MSG_LOOP        0x10000000
#define OP_AOE_WORK_LOOP       0x11000000
#define OP_INDICATOR_MIN_TIME  0x12000000

typedef struct {
    uint32_t opcode_num;      /* 1-18 */
    uint64_t opcode_val;      /* x1 value */
    const char *name;
    const char *description;
    bool skip_raw;            /* skip raw trap (use wrapper instead) */
    bool blocking;            /* known blocking call */
} opcode_info_t;

static const opcode_info_t opcodes[] = {
    { 1,  OP_ENDPOINT_CALL,       "endpoint_call",       "RPC to Exclave endpoint", false, false },
    { 2,  OP_BUFFER_CREATE,       "buffer_create",       "Create shared buffer (outbound/inbound)", false, false },
    { 3,  OP_INBOUND_COPYIN,      "inbound_copyin",      "Copy data into inbound buffer", false, false },
    { 4,  OP_OUTBOUND_COPYOUT,    "outbound_copyout",    "Copy from outbound buffer", false, false },
    { 5,  OP_BOOT,                "boot",                "Boot Exclave subsystem", false, false },
    { 6,  OP_LAUNCH_CONCLAVE,     "launch_conclave",     "Launch isolated conclave", false, false },
    { 7,  OP_LOOKUP_SERVICE,      "lookup_service",      "Look up Exclave service by name", false, false },
    { 8,  OP_AUDIO_BUF_CREATE,    "audio_buffer_create", "Create audio shared buffer", false, false },
    { 9,  OP_AUDIO_BUF_COPYOUT,   "audio_buffer_copyout","Copy from audio buffer", false, false },
    { 10, OP_SENSOR_CREATE,       "sensor_create",       "Create sensor handle", false, false },
    { 11, OP_SENSOR_START,        "sensor_start",        "Start sensor", false, false },
    { 12, OP_SENSOR_STOP,         "sensor_stop",         "Stop sensor", false, false },
    { 13, OP_SENSOR_STATUS,       "sensor_status",       "Query sensor status", false, false },
    { 14, OP_NOTIFICATION_CREATE, "notification_create",  "Create Exclave event notification", false, false },
    { 15, OP_AOE_SETUP,           "aoe_setup",           "Set up Always-On Exclave", false, false },
    { 16, OP_AOE_MSG_LOOP,        "aoe_message_loop",    "Enter AOE message loop", true, true },
    { 17, OP_AOE_WORK_LOOP,       "aoe_work_loop",       "Enter AOE work loop", true, true },
    { 18, OP_INDICATOR_MIN_TIME,  "indicator_min_time",  "Query indicator minimum on-time", false, false },
};
#define NUM_OPCODES (sizeof(opcodes) / sizeof(opcodes[0]))

typedef struct {
    int raw_ret;              /* Return from raw __exclaves_ctl_trap */
    int raw_errno;            /* errno after raw call */
    int wrapper_ret;          /* Return from wrapper function */
    int wrapper_errno;        /* errno after wrapper call */
    uint64_t raw_duration_us;
    uint64_t wrapper_duration_us;
    bool raw_tested;
    bool wrapper_tested;
    char notes[256];
} probe_result_t;

static uint64_t time_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

static const char *errno_name(int e) {
    switch (e) {
        case 0: return "SUCCESS";
        case 1: return "EPERM";
        case 2: return "ENOENT";
        case 4: return "EINTR";
        case 13: return "EACCES";
        case 14: return "EFAULT";
        case 20: return "ENOTDIR";
        case 22: return "EINVAL";
        case 45: return "ENOTSUP";
        case 46: return "ENOSYS";
        case 53: return "ECONNABORTED";
        case 78: return "ENOPROTOOPT";
        default: return "?";
    }
}

/* Also decode raw return values from the trap (same errno space) */
static const char *retval_name(int r) {
    return errno_name(r);
}

/* Probe via raw trap with zeroed args */
static void probe_raw(const opcode_info_t *op, probe_result_t *res) {
    if (op->blocking || op->skip_raw) {
        res->raw_tested = false;
        return;
    }

    res->raw_tested = true;
    errno = 0;

    uint64_t start = time_us();
    int ret = raw_exclaves_ctl_trap(
        0,                  /* x0: scope = 0 (default) */
        op->opcode_val,     /* x1: operation code */
        0, 0, 0, 0, 0, 0   /* x2-x7: zeroed */
    );
    uint64_t end = time_us();

    res->raw_ret = ret;
    res->raw_errno = errno;
    res->raw_duration_us = end - start;
}

/* Probe via wrapper functions with minimal valid-looking args */
static void probe_wrapper(const opcode_info_t *op, probe_result_t *res) {
    if (op->blocking) {
        res->wrapper_tested = false;
        snprintf(res->notes, sizeof(res->notes), "SKIPPED: blocking call");
        return;
    }

    res->wrapper_tested = true;
    errno = 0;

    uint64_t start = time_us();
    int ret = -1;

    switch (op->opcode_num) {
        case 1: { /* endpoint_call */
            if (!fn_endpoint_call) { res->wrapper_tested = false; return; }
            uint8_t buf[512];
            memset(buf, 0, sizeof(buf));
            uint64_t tag = 0, status = 0;
            ret = fn_endpoint_call(0, 0, buf, 512, &tag, &status);
            snprintf(res->notes, sizeof(res->notes),
                     "tag=0x%llx status=0x%llx", tag, status);
            break;
        }
        case 2: { /* outbound_buffer_create */
            if (!fn_outbound_buffer_create) { res->wrapper_tested = false; return; }
            uint64_t handle = 0;
            ret = fn_outbound_buffer_create(0, 0, &handle);
            snprintf(res->notes, sizeof(res->notes), "handle=0x%llx", handle);
            break;
        }
        case 3: { /* inbound_copyin — needs valid buffer handle first */
            ret = raw_exclaves_ctl_trap(0, OP_INBOUND_COPYIN, 0, 0, 0, 0, 0, 0);
            break;
        }
        case 4: { /* outbound_copyout — needs valid buffer handle first */
            ret = raw_exclaves_ctl_trap(0, OP_OUTBOUND_COPYOUT, 0, 0, 0, 0, 0, 0);
            break;
        }
        case 5: { /* boot */
            if (!fn_boot) { res->wrapper_tested = false; return; }
            ret = fn_boot(0, 0);
            break;
        }
        case 6: { /* launch_conclave */
            if (!fn_launch_conclave) { res->wrapper_tested = false; return; }
            ret = fn_launch_conclave(0, 0, 0);
            break;
        }
        case 7: { /* lookup_service — try known service names */
            if (!fn_lookup_service) { res->wrapper_tested = false; return; }
            uint64_t endpoint = 0;
            ret = fn_lookup_service(0, "com.apple.exclave.LogServer_xnuproxy", &endpoint);
            snprintf(res->notes, sizeof(res->notes),
                     "LogServer_xnuproxy: ret=%d endpoint=0x%llx", ret, endpoint);
            break;
        }
        case 8: { /* audio_buffer_create */
            if (!fn_audio_buffer_create) { res->wrapper_tested = false; return; }
            uint64_t handle = 0;
            ret = fn_audio_buffer_create(0, 0, &handle);
            snprintf(res->notes, sizeof(res->notes), "handle=0x%llx", handle);
            break;
        }
        case 9: { /* audio_buffer_copyout */
            ret = raw_exclaves_ctl_trap(0, OP_AUDIO_BUF_COPYOUT, 0, 0, 0, 0, 0, 0);
            break;
        }
        case 10: { /* sensor_create */
            if (!fn_sensor_create) { res->wrapper_tested = false; return; }
            uint64_t handle = 0;
            ret = fn_sensor_create(0, 0, &handle);
            snprintf(res->notes, sizeof(res->notes), "handle=0x%llx", handle);
            break;
        }
        case 11: { /* sensor_start */
            if (!fn_sensor_start) { res->wrapper_tested = false; return; }
            uint64_t status = 0;
            ret = fn_sensor_start(0, 0, &status);
            snprintf(res->notes, sizeof(res->notes), "status=0x%llx", status);
            break;
        }
        case 12: { /* sensor_stop */
            if (!fn_sensor_stop) { res->wrapper_tested = false; return; }
            uint64_t status = 0;
            ret = fn_sensor_stop(0, 0, &status);
            snprintf(res->notes, sizeof(res->notes), "status=0x%llx", status);
            break;
        }
        case 13: { /* sensor_status */
            if (!fn_sensor_status) { res->wrapper_tested = false; return; }
            uint64_t status = 0;
            ret = fn_sensor_status(0, 0, &status);
            snprintf(res->notes, sizeof(res->notes), "status=0x%llx", status);
            break;
        }
        case 14: { /* notification_create */
            if (!fn_notification_create) { res->wrapper_tested = false; return; }
            uint64_t notif_id = 0;
            ret = fn_notification_create(0, "com.apple.test", &notif_id);
            snprintf(res->notes, sizeof(res->notes), "notif_id=0x%llx", notif_id);
            break;
        }
        case 15: { /* aoe_setup */
            if (!fn_aoe_setup) { res->wrapper_tested = false; return; }
            ret = fn_aoe_setup(0, 0, 0);
            break;
        }
        case 18: { /* indicator_min_time */
            if (!fn_indicator_min_on_time) { res->wrapper_tested = false; return; }
            uint64_t time_val = 0;
            ret = fn_indicator_min_on_time(0, 0, &time_val);
            snprintf(res->notes, sizeof(res->notes), "time=0x%llx", time_val);
            break;
        }
        default:
            res->wrapper_tested = false;
            return;
    }

    uint64_t end = time_us();
    res->wrapper_ret = ret;
    res->wrapper_errno = errno;
    res->wrapper_duration_us = end - start;
}

/* Extended probes for lookup_service with known Exclave service names */
static void probe_lookup_services(void) {
    printf("\n=== Extended: Exclave Service Lookup ===\n");

    static const char *services[] = {
        "com.apple.exclave.LogServer_xnuproxy",
        "com.apple.exclave.AlwaysOnExclavesProxy",
        "com.apple.exclave.ExclaveIndicatorController",
        "com.apple.exclave.FrameMint",
        "com.apple.exclave.PanicInit",
        "com.apple.exclave.Stackshot",
        "com.apple.exclave.SensorCopyRequest",
        "com.apple.conclave.AlwaysOnExclaves",
        "com.apple.exclave.AudioCaptureServer",
        "com.apple.exclave.CoreSpeechExclave",
        "com.apple.exclave.VoiceTriggerExclave",
        "com.apple.exclave.ANEExclaveServices",
        "com.apple.exclave.ISP",
        "com.apple.exclave.DebugExfiltration",
        "com.apple.exclave.SharedMemory",
        "com.apple.exclave.TransitKit",
        "com.apple.exclave.ExclaveCredentialManager",
        /* Try without prefix too */
        "LogServer_xnuproxy",
        "AlwaysOnExclavesProxy",
        "ExclaveIndicatorController",
    };
    int n = sizeof(services) / sizeof(services[0]);

    for (int i = 0; i < n; i++) {
        uint64_t endpoint = 0;
        errno = 0;
        int ret = fn_lookup_service ? fn_lookup_service(0, services[i], &endpoint) : -1;
        int e = errno;
        printf("  %-50s -> ret=%d errno=%d(%s) endpoint=0x%llx\n",
               services[i], ret, e, errno_name(e), endpoint);
    }
}

/* Try different scope values to see if any are accepted */
static void probe_scopes(void) {
    printf("\n=== Extended: Scope/Domain Probing ===\n");

    /* Try boot with different scope values */
    uint64_t scopes[] = {
        0, 1, 2, 3, 4,
        MACH_PORT_NULL,
        mach_task_self(),
        mach_host_self(),
        0xFFFFFFFF,
        0x100,
        0x200,
    };
    int n = sizeof(scopes) / sizeof(scopes[0]);

    printf("  Testing exclaves_boot with different scope values:\n");
    for (int i = 0; i < n; i++) {
        errno = 0;
        int ret = fn_boot ? fn_boot(scopes[i], 0) : raw_exclaves_ctl_trap(scopes[i], OP_BOOT, 0, 0, 0, 0, 0, 0);
        int e = errno;
        printf("    scope=0x%llx -> ret=%d(%s) errno=%d(%s)\n",
               scopes[i], ret, retval_name(ret), e, errno_name(e));
    }

    printf("  Testing endpoint_call with scope=mach_task_self:\n");
    {
        uint8_t buf[512];
        memset(buf, 0, sizeof(buf));
        uint64_t tag = 0, status = 0;
        errno = 0;
        int ret = fn_endpoint_call ? fn_endpoint_call(mach_task_self(), 1, buf, 512, &tag, &status) : -1;
        int e = errno;
        printf("    scope=task_self endpoint=1 -> ret=%d errno=%d(%s) tag=0x%llx status=0x%llx\n",
               ret, e, errno_name(e), tag, status);
    }
}

/* Try raw trap with undocumented opcodes (beyond 0x12) */
static void probe_undocumented_opcodes(void) {
    printf("\n=== Extended: Undocumented Opcodes (0x13-0x20) ===\n");

    for (uint32_t op = 0x13; op <= 0x20; op++) {
        uint64_t opval = (uint64_t)op << 24;
        errno = 0;
        uint64_t start = time_us();
        int ret = raw_exclaves_ctl_trap(0, opval, 0, 0, 0, 0, 0, 0);
        uint64_t dur = time_us() - start;
        int e = errno;
        printf("  opcode=0x%02x (0x%08llx) -> ret=%d(%s) errno=%d(%s) %llu us\n",
               op, opval, ret, retval_name(ret), e, errno_name(e), dur);
    }
}

static void print_json_result(const opcode_info_t *op, const probe_result_t *res) {
    printf("  {\n");
    printf("    \"opcode\": %u,\n", op->opcode_num);
    printf("    \"opcode_val\": \"0x%08llx\",\n", op->opcode_val);
    printf("    \"name\": \"%s\",\n", op->name);
    printf("    \"description\": \"%s\",\n", op->description);
    if (res->raw_tested) {
        printf("    \"raw_return\": %d,\n", res->raw_ret);
        printf("    \"raw_errno\": %d,\n", res->raw_errno);
        printf("    \"raw_errno_name\": \"%s\",\n", errno_name(res->raw_errno));
        printf("    \"raw_duration_us\": %llu,\n", res->raw_duration_us);
    }
    if (res->wrapper_tested) {
        printf("    \"wrapper_return\": %d,\n", res->wrapper_ret);
        printf("    \"wrapper_errno\": %d,\n", res->wrapper_errno);
        printf("    \"wrapper_errno_name\": \"%s\",\n", errno_name(res->wrapper_errno));
        printf("    \"wrapper_duration_us\": %llu,\n", res->wrapper_duration_us);
    }
    if (res->notes[0])
        printf("    \"notes\": \"%s\",\n", res->notes);
    printf("    \"blocking\": %s\n", op->blocking ? "true" : "false");
    printf("  }");
}

int main(int argc, char **argv) {
    bool json_output = false;
    int specific_opcode = -1;
    bool extended = true;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--json") == 0)
            json_output = true;
        else if (strcmp(argv[i], "--opcode") == 0 && i + 1 < argc)
            specific_opcode = atoi(argv[++i]);
        else if (strcmp(argv[i], "--no-extended") == 0)
            extended = false;
    }

    resolve_symbols();

    if (!json_output) {
        printf("=== _exclaves_ctl_trap Opcode Prober ===\n");
        printf("PID: %d, UID: %d, EUID: %d\n", getpid(), getuid(), geteuid());
        printf("Task port: 0x%x\n\n", mach_task_self());
    } else {
        printf("{\n\"pid\": %d,\n\"uid\": %d,\n\"results\": [\n", getpid(), getuid());
    }

    probe_result_t results[NUM_OPCODES];
    memset(results, 0, sizeof(results));

    for (size_t i = 0; i < NUM_OPCODES; i++) {
        if (specific_opcode >= 0 && opcodes[i].opcode_num != (uint32_t)specific_opcode)
            continue;

        /* Raw trap probe */
        probe_raw(&opcodes[i], &results[i]);

        /* Wrapper probe */
        probe_wrapper(&opcodes[i], &results[i]);

        if (json_output) {
            if (i > 0 && specific_opcode < 0) printf(",\n");
            print_json_result(&opcodes[i], &results[i]);
        } else {
            printf("[%2u] %-25s (0x%08llx)\n", opcodes[i].opcode_num,
                   opcodes[i].name, opcodes[i].opcode_val);
            if (results[i].raw_tested) {
                printf("     RAW:     ret=%d(%s) errno=%d(%s) %llu us\n",
                       results[i].raw_ret, retval_name(results[i].raw_ret),
                       results[i].raw_errno, errno_name(results[i].raw_errno),
                       results[i].raw_duration_us);
            }
            if (results[i].wrapper_tested) {
                printf("     WRAPPER: ret=%d(%s) errno=%d(%s) %llu us\n",
                       results[i].wrapper_ret, retval_name(results[i].wrapper_ret),
                       results[i].wrapper_errno, errno_name(results[i].wrapper_errno),
                       results[i].wrapper_duration_us);
            }
            if (results[i].notes[0]) {
                printf("     NOTES:   %s\n", results[i].notes);
            }
            if (opcodes[i].blocking) {
                printf("     SKIPPED: blocking call\n");
            }
            printf("\n");
        }
    }

    if (json_output) {
        printf("\n]\n}\n");
    }

    /* Extended probes */
    if (extended && !json_output && specific_opcode < 0) {
        probe_lookup_services();
        probe_scopes();
        probe_undocumented_opcodes();
    }

    if (!json_output) {
        printf("\n=== Summary ===\n");
        int succeeded = 0, denied = 0, invalid = 0, nosys = 0, other = 0, skipped = 0;
        for (size_t i = 0; i < NUM_OPCODES; i++) {
            if (specific_opcode >= 0 && opcodes[i].opcode_num != (uint32_t)specific_opcode)
                continue;
            if (!results[i].raw_tested && !results[i].wrapper_tested) {
                skipped++;
                continue;
            }
            int e = results[i].wrapper_tested ? results[i].wrapper_errno : results[i].raw_errno;
            int r = results[i].wrapper_tested ? results[i].wrapper_ret : results[i].raw_ret;
            if (r == 0) succeeded++;
            else if (e == 1) denied++;   /* EPERM */
            else if (e == 22 || e == 4) invalid++;  /* EINVAL */
            else if (e == 46 || e == 78) nosys++;   /* ENOSYS */
            else other++;
        }
        printf("Succeeded: %d | Denied(EPERM): %d | Invalid(EINVAL): %d | ENOSYS: %d | Other: %d | Skipped: %d\n",
               succeeded, denied, invalid, nosys, other, skipped);
    }

    return 0;
}
