/*
 * kprobe_reader - Userspace reader for KernelProbe ring buffer
 *
 * Reads /dev/kprobe and decodes entries to stdout.
 * Usage: sudo ./kprobe_reader [-f] [-t type]
 *   -f        follow mode (like tail -f)
 *   -t type   filter by event type (hex)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <stdint.h>
#include <signal.h>
#include <mach/mach_time.h>

#define KPROBE_DEVICE   "/dev/kprobe"
#define KPROBE_RESET    _IO('K', 1)
#define KPROBE_ENABLE   _IO('K', 2)
#define KPROBE_DISABLE  _IO('K', 3)
#define KPROBE_STATS    _IOR('K', 4, uint32_t)
#define READ_BUF_SIZE   (64 * 1024)

typedef struct {
    uint64_t    timestamp;
    uint32_t    type;
    uint32_t    pid;
    uint32_t    len;
    uint32_t    _pad;
    char        payload[];
} kprobe_entry_t;

static const char *event_name(uint32_t type)
{
    switch (type) {
    case 0x01: return "EXEC";
    case 0x02: return "FORK";
    case 0x03: return "MACH_TRAP";
    case 0x10: return "IOKIT_ATTACH";
    case 0x11: return "IOKIT_DETACH";
    case 0x12: return "IOKIT_OPEN";
    case 0x20: return "KEXT_LOAD";
    case 0x21: return "KEXT_UNLOAD";
    case 0x30: return "PANIC";
    case 0xFF: return "CUSTOM";
    default:   return "UNKNOWN";
    }
}

static volatile int g_running = 1;

static void sighandler(int sig)
{
    g_running = 0;
}

static void convert_timestamp(uint64_t mach_ts, char *buf, size_t bufsz)
{
    static mach_timebase_info_data_t tb = {0};
    if (tb.denom == 0)
        mach_timebase_info(&tb);
    uint64_t ns = mach_ts * tb.numer / tb.denom;
    uint64_t secs = ns / 1000000000ULL;
    uint64_t usecs = (ns % 1000000000ULL) / 1000;
    snprintf(buf, bufsz, "%llu.%06llu", secs, usecs);
}

int main(int argc, char *argv[])
{
    int follow = 0;
    uint32_t filter_type = 0;
    int do_filter = 0;
    int do_reset = 0;
    int do_stats = 0;
    int opt;

    while ((opt = getopt(argc, argv, "frt:s")) != -1) {
        switch (opt) {
        case 'f':
            follow = 1;
            break;
        case 't':
            filter_type = (uint32_t)strtoul(optarg, NULL, 16);
            do_filter = 1;
            break;
        case 'r':
            do_reset = 1;
            break;
        case 's':
            do_stats = 1;
            break;
        default:
            fprintf(stderr, "Usage: %s [-f] [-r] [-s] [-t type_hex]\n", argv[0]);
            fprintf(stderr, "  -f         follow mode\n");
            fprintf(stderr, "  -r         reset ring buffer\n");
            fprintf(stderr, "  -s         show stats\n");
            fprintf(stderr, "  -t 0xNN    filter by event type\n");
            return 1;
        }
    }

    int fd = open(KPROBE_DEVICE, O_RDONLY);
    if (fd < 0) {
        perror("open " KPROBE_DEVICE);
        fprintf(stderr, "Is the KernelProbe kext loaded?\n");
        return 1;
    }

    if (do_reset) {
        if (ioctl(fd, KPROBE_RESET) < 0)
            perror("ioctl RESET");
        else
            printf("Ring buffer reset.\n");
        close(fd);
        return 0;
    }

    if (do_stats) {
        uint32_t total = 0;
        if (ioctl(fd, KPROBE_STATS, &total) < 0)
            perror("ioctl STATS");
        else
            printf("Total entries: %u\n", total);
        close(fd);
        return 0;
    }

    signal(SIGINT, sighandler);
    signal(SIGTERM, sighandler);

    char *buf = malloc(READ_BUF_SIZE);
    if (!buf) {
        perror("malloc");
        close(fd);
        return 1;
    }

    printf("%-18s %-14s %6s  %s\n", "TIMESTAMP", "TYPE", "PID", "PAYLOAD");
    printf("%-18s %-14s %6s  %s\n", "---------", "----", "---", "-------");

    while (g_running) {
        ssize_t n = read(fd, buf, READ_BUF_SIZE);
        if (n <= 0) {
            if (!follow)
                break;
            usleep(100000);  /* 100ms poll */
            continue;
        }

        size_t offset = 0;
        while (offset + sizeof(kprobe_entry_t) <= (size_t)n) {
            kprobe_entry_t *entry = (kprobe_entry_t *)(buf + offset);

            if (entry->len == 0 && entry->type == 0 && entry->timestamp == 0)
                break;

            uint32_t entry_size = sizeof(kprobe_entry_t) + entry->len;
            entry_size = (entry_size + 7) & ~7;

            if (offset + entry_size > (size_t)n)
                break;

            if (!do_filter || entry->type == filter_type) {
                char ts[32];
                convert_timestamp(entry->timestamp, ts, sizeof(ts));

                /* Null-terminate payload for printing */
                char payload_str[513];
                uint32_t plen = entry->len;
                if (plen > 512) plen = 512;
                memcpy(payload_str, entry->payload, plen);
                payload_str[plen] = '\0';

                printf("%-18s %-14s %6u  %s\n",
                    ts, event_name(entry->type), entry->pid, payload_str);
            }

            offset += entry_size;
        }

        if (!follow)
            break;
    }

    free(buf);
    close(fd);
    return 0;
}
