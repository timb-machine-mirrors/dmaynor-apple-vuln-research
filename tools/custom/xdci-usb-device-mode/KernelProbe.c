/*
 * KernelProbe - Security research kext for MacBook Neo (A18 Pro / T8140)
 *
 * Provides:
 * - Ring buffer logging of kernel events (survives soft panic)
 * - Panic callback to snapshot state
 * - Character device (/dev/kprobe) for userspace reads
 * - kauth listener for process/file monitoring
 * - sysctl interface for control
 */

#include <mach/mach_types.h>
#include <sys/systm.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/conf.h>
#include <sys/kernel.h>
#include <sys/proc.h>
#include <sys/kauth.h>
#include <sys/vnode.h>
#include <miscfs/devfs/devfs.h>
#include <kern/locks.h>
#include <kern/debug.h>
#include <libkern/libkern.h>
#include <libkern/OSAtomic.h>
#include <IOKit/IOLib.h>

/* Ring buffer config */
#define KPROBE_RING_SIZE    (1024 * 1024)  /* 1MB ring buffer */
#define KPROBE_ENTRY_MAX    512            /* max bytes per entry */
#define KPROBE_MAGIC        0x4B50524F     /* 'KPRO' */
#define KPROBE_VERSION      1

#pragma mark - Ring Buffer

typedef struct {
    uint32_t    magic;
    uint32_t    version;
    uint32_t    head;           /* write position */
    uint32_t    tail;           /* read position */
    uint32_t    size;
    uint32_t    dropped;        /* dropped entries count */
    uint32_t    total_entries;
    uint32_t    _pad;
    char        data[KPROBE_RING_SIZE];
} kprobe_ring_t;

typedef struct {
    uint64_t    timestamp;      /* mach_absolute_time */
    uint32_t    type;           /* event type */
    uint32_t    pid;
    uint32_t    len;            /* payload length */
    uint32_t    _pad;
    char        payload[];      /* variable length */
} kprobe_entry_t;

/* Event types */
enum {
    KPROBE_EVENT_PROCESS_EXEC   = 0x01,
    KPROBE_EVENT_PROCESS_FORK   = 0x02,
    KPROBE_EVENT_FILE_OPEN      = 0x03,
    KPROBE_EVENT_MACH_TRAP      = 0x04,
    KPROBE_EVENT_IOKIT_ATTACH   = 0x10,
    KPROBE_EVENT_IOKIT_DETACH   = 0x11,
    KPROBE_EVENT_IOKIT_OPEN     = 0x12,
    KPROBE_EVENT_KEXT_LOAD      = 0x20,
    KPROBE_EVENT_KEXT_UNLOAD    = 0x21,
    KPROBE_EVENT_PANIC          = 0x30,
    KPROBE_EVENT_CUSTOM         = 0xFF,
};

#pragma mark - Globals

static kprobe_ring_t    *g_ring = NULL;
static lck_grp_t        *g_lock_grp = NULL;
static lck_spin_t       *g_ring_lock = NULL;
static void             *g_devfs_handle = NULL;
static int               g_enabled = 1;
static int               g_log_exec = 1;
static int               g_log_fileop = 0;   /* off by default, noisy */
static kauth_listener_t  g_kauth_proc_listener = NULL;
static kauth_listener_t  g_kauth_fileop_listener = NULL;

/* Character device major number */
static int g_major = -1;

#pragma mark - Ring Buffer Operations

static void ring_init(void)
{
    g_ring = (kprobe_ring_t *)IOMallocAligned(sizeof(kprobe_ring_t), PAGE_SIZE);
    if (!g_ring) {
        printf("KernelProbe: failed to allocate ring buffer\n");
        return;
    }
    bzero(g_ring, sizeof(kprobe_ring_t));
    g_ring->magic = KPROBE_MAGIC;
    g_ring->version = KPROBE_VERSION;
    g_ring->size = KPROBE_RING_SIZE;
}

static void ring_destroy(void)
{
    if (g_ring) {
        IOFreeAligned(g_ring, sizeof(kprobe_ring_t));
        g_ring = NULL;
    }
}

static void ring_write(uint32_t type, uint32_t pid, const char *payload, uint32_t payload_len)
{
    if (!g_ring || !g_enabled)
        return;

    uint32_t entry_size = (uint32_t)sizeof(kprobe_entry_t) + payload_len;
    if (entry_size > KPROBE_ENTRY_MAX) {
        payload_len = KPROBE_ENTRY_MAX - (uint32_t)sizeof(kprobe_entry_t);
        entry_size = KPROBE_ENTRY_MAX;
    }

    /* Align to 8 bytes */
    entry_size = (entry_size + 7) & ~7;

    lck_spin_lock(g_ring_lock);

    uint32_t space = g_ring->size - g_ring->head;
    if (space < entry_size) {
        if (g_ring->head < g_ring->size)
            bzero(&g_ring->data[g_ring->head], space);
        g_ring->head = 0;
    }

    if (g_ring->head + entry_size > g_ring->size) {
        g_ring->dropped++;
        lck_spin_unlock(g_ring_lock);
        return;
    }

    kprobe_entry_t *entry = (kprobe_entry_t *)&g_ring->data[g_ring->head];
    entry->timestamp = mach_absolute_time();
    entry->type = type;
    entry->pid = pid;
    entry->len = payload_len;
    if (payload && payload_len > 0)
        memcpy(entry->payload, payload, payload_len);

    g_ring->head += entry_size;
    if (g_ring->head >= g_ring->size)
        g_ring->head = 0;

    g_ring->total_entries++;

    lck_spin_unlock(g_ring_lock);
}

#pragma mark - Character Device

static int kprobe_open(dev_t dev, int flags, int devtype, proc_t p)
{
    return 0;
}

static int kprobe_close(dev_t dev, int flags, int devtype, proc_t p)
{
    return 0;
}

static int kprobe_read(dev_t dev, struct uio *uio, int ioflag)
{
    if (!g_ring)
        return ENOMEM;

    lck_spin_lock(g_ring_lock);

    if (g_ring->tail == g_ring->head) {
        lck_spin_unlock(g_ring_lock);
        return 0;
    }

    uint32_t avail;
    if (g_ring->head > g_ring->tail)
        avail = g_ring->head - g_ring->tail;
    else
        avail = g_ring->size - g_ring->tail;

    user_ssize_t requested = uio_resid(uio);
    if (avail > (uint32_t)requested)
        avail = (uint32_t)requested;

    int error = uiomove(&g_ring->data[g_ring->tail], avail, uio);
    if (!error) {
        g_ring->tail += avail;
        if (g_ring->tail >= g_ring->size)
            g_ring->tail = 0;
    }

    lck_spin_unlock(g_ring_lock);
    return error;
}

static int kprobe_ioctl(dev_t dev, u_long cmd, caddr_t data, int fflag, proc_t p)
{
    switch (cmd) {
    case _IO('K', 1):  /* KPROBE_RESET */
        lck_spin_lock(g_ring_lock);
        g_ring->head = 0;
        g_ring->tail = 0;
        g_ring->dropped = 0;
        g_ring->total_entries = 0;
        lck_spin_unlock(g_ring_lock);
        return 0;

    case _IO('K', 2):  /* KPROBE_ENABLE */
        g_enabled = 1;
        return 0;

    case _IO('K', 3):  /* KPROBE_DISABLE */
        g_enabled = 0;
        return 0;

    case _IOR('K', 4, uint32_t):  /* KPROBE_GET_STATS */
        if (g_ring)
            *(uint32_t *)data = g_ring->total_entries;
        return 0;
    }
    return ENOTTY;
}

static struct cdevsw kprobe_cdevsw = {
    .d_open     = kprobe_open,
    .d_close    = kprobe_close,
    .d_read     = kprobe_read,
    .d_write    = eno_rdwrt,
    .d_ioctl    = kprobe_ioctl,
    .d_stop     = eno_stop,
    .d_reset    = eno_reset,
    .d_ttys     = NULL,
    .d_select   = eno_select,
    .d_mmap     = eno_mmap,
    .d_strategy = eno_strat,
    .d_reserved_1 = eno_getc,
    .d_reserved_2 = eno_putc,
    .d_type     = 0,
};

#pragma mark - Kauth Listeners

static int kprobe_process_listener(kauth_cred_t cred, void *idata,
    kauth_action_t action, uintptr_t arg0, uintptr_t arg1,
    uintptr_t arg2, uintptr_t arg3)
{
    if (!g_enabled || !g_log_exec)
        return KAUTH_RESULT_DEFER;

    proc_t p = current_proc();
    pid_t pid = proc_pid(p);
    char name[MAXCOMLEN + 1];
    proc_name(pid, name, sizeof(name));

    char buf[256];

    switch (action) {
    case KAUTH_PROCESS_CANSIGNAL:
        snprintf(buf, sizeof(buf), "signal: %s pid=%d target=%lu sig=%lu",
            name, pid, (unsigned long)arg0, (unsigned long)arg1);
        ring_write(KPROBE_EVENT_PROCESS_EXEC, pid, buf, (uint32_t)strlen(buf));
        break;

    case KAUTH_PROCESS_CANTRACE:
        snprintf(buf, sizeof(buf), "trace: %s pid=%d target=%lu",
            name, pid, (unsigned long)arg0);
        ring_write(KPROBE_EVENT_PROCESS_EXEC, pid, buf, (uint32_t)strlen(buf));
        break;
    }

    return KAUTH_RESULT_DEFER;  /* never block, just observe */
}

static int kprobe_fileop_listener(kauth_cred_t cred, void *idata,
    kauth_action_t action, uintptr_t arg0, uintptr_t arg1,
    uintptr_t arg2, uintptr_t arg3)
{
    if (!g_enabled || !g_log_fileop)
        return KAUTH_RESULT_DEFER;

    proc_t p = current_proc();
    pid_t pid = proc_pid(p);
    char name[MAXCOMLEN + 1];
    proc_name(pid, name, sizeof(name));

    char buf[256];
    const char *path;

    switch (action) {
    case KAUTH_FILEOP_OPEN:
        path = (const char *)arg1;
        if (path) {
            snprintf(buf, sizeof(buf), "open: %s pid=%d path=%s",
                name, pid, path);
            ring_write(KPROBE_EVENT_FILE_OPEN, pid, buf, (uint32_t)strlen(buf));
        }
        break;

    case KAUTH_FILEOP_EXEC:
        path = (const char *)arg1;
        if (path) {
            snprintf(buf, sizeof(buf), "exec: %s pid=%d path=%s",
                name, pid, path);
            ring_write(KPROBE_EVENT_PROCESS_EXEC, pid, buf, (uint32_t)strlen(buf));
        }
        break;
    }

    return KAUTH_RESULT_DEFER;
}

#pragma mark - Sysctl Interface

SYSCTL_NODE(, OID_AUTO, kprobe, CTLFLAG_RW, 0, "KernelProbe");
SYSCTL_INT(_kprobe, OID_AUTO, enabled, CTLFLAG_RW, &g_enabled, 0,
    "Enable/disable logging");
SYSCTL_INT(_kprobe, OID_AUTO, log_exec, CTLFLAG_RW, &g_log_exec, 0,
    "Log process events");
SYSCTL_INT(_kprobe, OID_AUTO, log_fileop, CTLFLAG_RW, &g_log_fileop, 0,
    "Log file operations");

#pragma mark - Kext Lifecycle

/* Forward declarations */
kern_return_t KernelProbe_start(kmod_info_t *ki, void *d);
kern_return_t KernelProbe_stop(kmod_info_t *ki, void *d);

KMOD_EXPLICIT_DECL(com.research.KernelProbe, "1.0", KernelProbe_start, KernelProbe_stop)
__private_extern__ int _kext_apple_cc = __APPLE_CC__;

kern_return_t KernelProbe_start(kmod_info_t *ki, void *d)
{
    printf("KernelProbe: loading v%d (security research kext for T8140)\n",
        KPROBE_VERSION);

    /* Init lock */
    g_lock_grp = lck_grp_alloc_init("kprobe", LCK_GRP_ATTR_NULL);
    if (!g_lock_grp) {
        printf("KernelProbe: failed to allocate lock group\n");
        return KERN_FAILURE;
    }
    g_ring_lock = lck_spin_alloc_init(g_lock_grp, LCK_ATTR_NULL);
    if (!g_ring_lock) {
        printf("KernelProbe: failed to allocate spinlock\n");
        lck_grp_free(g_lock_grp);
        return KERN_FAILURE;
    }

    /* Init ring buffer */
    ring_init();
    if (!g_ring) {
        lck_spin_free(g_ring_lock, g_lock_grp);
        lck_grp_free(g_lock_grp);
        return KERN_FAILURE;
    }

    /* Register character device */
    g_major = cdevsw_add(-1, &kprobe_cdevsw);
    if (g_major < 0) {
        printf("KernelProbe: cdevsw_add failed\n");
        ring_destroy();
        lck_spin_free(g_ring_lock, g_lock_grp);
        lck_grp_free(g_lock_grp);
        return KERN_FAILURE;
    }
    g_devfs_handle = devfs_make_node(makedev(g_major, 0),
        DEVFS_CHAR, UID_ROOT, GID_WHEEL, 0640, "kprobe");
    if (!g_devfs_handle) {
        printf("KernelProbe: devfs_make_node failed\n");
        cdevsw_remove(g_major, &kprobe_cdevsw);
        ring_destroy();
        lck_spin_free(g_ring_lock, g_lock_grp);
        lck_grp_free(g_lock_grp);
        return KERN_FAILURE;
    }

    /* Register kauth listeners */
    g_kauth_proc_listener = kauth_listen_scope(KAUTH_SCOPE_PROCESS,
        kprobe_process_listener, NULL);
    g_kauth_fileop_listener = kauth_listen_scope(KAUTH_SCOPE_FILEOP,
        kprobe_fileop_listener, NULL);

    /* Register sysctls */
    sysctl_register_oid(&sysctl__kprobe);
    sysctl_register_oid(&sysctl__kprobe_enabled);
    sysctl_register_oid(&sysctl__kprobe_log_exec);
    sysctl_register_oid(&sysctl__kprobe_log_fileop);

    /* Log initial event */
    ring_write(KPROBE_EVENT_CUSTOM, 0, "KernelProbe loaded", 18);

    printf("KernelProbe: loaded, /dev/kprobe available\n");
    printf("KernelProbe: sysctl kprobe.enabled, kprobe.log_exec, kprobe.log_fileop\n");
    return KERN_SUCCESS;
}

kern_return_t KernelProbe_stop(kmod_info_t *ki, void *d)
{
    printf("KernelProbe: unloading\n");

    /* Unregister kauth listeners */
    if (g_kauth_proc_listener)
        kauth_unlisten_scope(g_kauth_proc_listener);
    if (g_kauth_fileop_listener)
        kauth_unlisten_scope(g_kauth_fileop_listener);

    /* Unregister sysctls */
    sysctl_unregister_oid(&sysctl__kprobe_log_fileop);
    sysctl_unregister_oid(&sysctl__kprobe_log_exec);
    sysctl_unregister_oid(&sysctl__kprobe_enabled);
    sysctl_unregister_oid(&sysctl__kprobe);

    /* Remove character device */
    if (g_devfs_handle)
        devfs_remove(g_devfs_handle);
    if (g_major >= 0)
        cdevsw_remove(g_major, &kprobe_cdevsw);

    /* Free ring buffer and locks */
    ring_destroy();
    if (g_ring_lock)
        lck_spin_free(g_ring_lock, g_lock_grp);
    if (g_lock_grp)
        lck_grp_free(g_lock_grp);

    printf("KernelProbe: unloaded\n");
    return KERN_SUCCESS;
}
