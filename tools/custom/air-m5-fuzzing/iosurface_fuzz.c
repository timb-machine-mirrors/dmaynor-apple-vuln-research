/*
 * iosurface_fuzz.c — Systematic IOSurface selector fuzzer
 *
 * IOSurface has historically been a prolific bug source. Tests all selectors
 * 0-255 with multiple input format variations. Fork-isolated per selector.
 *
 * Authorized security research tool.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <signal.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

#define MAX_SEL 256
#define TIMEOUT_SEC 5

static uint64_t now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

/* Input variations */
typedef enum {
    INP_NONE,         /* No input */
    INP_SCALAR_1,     /* 1 scalar */
    INP_SCALAR_4,     /* 4 scalars */
    INP_STRUCT_16Z,   /* 16-byte zero struct */
    INP_STRUCT_64Z,   /* 64-byte zero struct */
    INP_STRUCT_256Z,  /* 256-byte zero struct */
    INP_STRUCT_64R,   /* 64-byte random struct */
    INP_STRUCT_1024Z, /* 1024-byte zero struct */
    INP_COMBINED,     /* scalar + struct combined */
    INP_COUNT
} input_type_t;

static const char *inp_name[] = {
    "none", "sc1", "sc4", "st16z", "st64z", "st256z", "st64r", "st1024z", "combined"
};

/* Child probes a single selector with a single input type */
/* Exit code: 0=SUCCESS, 1=standard_error, 2=interesting, 3=hang, 99=crash */
static void child_probe(io_connect_t conn, uint32_t sel, input_type_t inp) {
    char inbuf[1024];
    char outbuf[4096] = {0};
    size_t outsize = sizeof(outbuf);
    uint64_t scalars_in[4] = {0, 1, 0xDEAD, 0xFFFFFFFF};
    uint64_t scalars_out[16] = {0};
    uint32_t scalars_out_cnt = 16;
    kern_return_t kr;

    uint64_t t0 = now_us();

    switch (inp) {
        case INP_NONE:
            kr = IOConnectCallMethod(conn, sel, NULL, 0, NULL, 0,
                                     scalars_out, &scalars_out_cnt, outbuf, &outsize);
            break;
        case INP_SCALAR_1:
            kr = IOConnectCallScalarMethod(conn, sel, scalars_in, 1,
                                           scalars_out, &scalars_out_cnt);
            break;
        case INP_SCALAR_4:
            kr = IOConnectCallScalarMethod(conn, sel, scalars_in, 4,
                                           scalars_out, &scalars_out_cnt);
            break;
        case INP_STRUCT_16Z:
            memset(inbuf, 0, 16);
            outsize = sizeof(outbuf);
            kr = IOConnectCallStructMethod(conn, sel, inbuf, 16, outbuf, &outsize);
            break;
        case INP_STRUCT_64Z:
            memset(inbuf, 0, 64);
            outsize = sizeof(outbuf);
            kr = IOConnectCallStructMethod(conn, sel, inbuf, 64, outbuf, &outsize);
            break;
        case INP_STRUCT_256Z:
            memset(inbuf, 0, 256);
            outsize = sizeof(outbuf);
            kr = IOConnectCallStructMethod(conn, sel, inbuf, 256, outbuf, &outsize);
            break;
        case INP_STRUCT_64R:
            arc4random_buf(inbuf, 64);
            outsize = sizeof(outbuf);
            kr = IOConnectCallStructMethod(conn, sel, inbuf, 64, outbuf, &outsize);
            break;
        case INP_STRUCT_1024Z:
            memset(inbuf, 0, 1024);
            outsize = sizeof(outbuf);
            kr = IOConnectCallStructMethod(conn, sel, inbuf, 1024, outbuf, &outsize);
            break;
        case INP_COMBINED:
            memset(inbuf, 0, 64);
            outsize = sizeof(outbuf);
            scalars_out_cnt = 16;
            kr = IOConnectCallMethod(conn, sel, scalars_in, 2, inbuf, 64,
                                     scalars_out, &scalars_out_cnt, outbuf, &outsize);
            break;
        default:
            _exit(1);
    }

    uint64_t dt = now_us() - t0;

    /* Report result on stdout */
    if (kr == KERN_SUCCESS) {
        printf("SUCCESS sel=%u inp=%s dt=%lluus outsize=%zu scalarout=%u",
               sel, inp_name[inp], (unsigned long long)dt, outsize, scalars_out_cnt);
        /* Print output data if non-zero */
        int has_data = 0;
        for (size_t i = 0; i < outsize && i < 64; i++)
            if (outbuf[i]) { has_data = 1; break; }
        if (has_data) {
            printf(" data=");
            for (size_t i = 0; i < outsize && i < 64; i++)
                printf("%02x", (unsigned char)outbuf[i]);
        }
        for (uint32_t i = 0; i < scalars_out_cnt && i < 4; i++) {
            if (scalars_out[i]) printf(" so[%u]=%llx", i, scalars_out[i]);
        }
        printf("\n");
        _exit(0);
    }

    /* Interesting non-standard errors */
    if (kr != 0xe00002bc /* BadArg */ &&
        kr != 0xe00002c2 /* Unsupported */ &&
        kr != 0xe00002c1 /* NotPrivileged */ &&
        kr != 0xe00002cd /* NotPermitted */ &&
        kr != 0xe00002c7 /* NotReady */) {
        printf("INTERESTING sel=%u inp=%s kr=0x%x dt=%lluus\n",
               sel, inp_name[inp], kr, (unsigned long long)dt);
        _exit(2);
    }

    /* Slow responses are interesting */
    if (dt > 100000) { /* >100ms */
        printf("SLOW sel=%u inp=%s kr=0x%x dt=%lluus\n",
               sel, inp_name[inp], kr, (unsigned long long)dt);
        _exit(2);
    }

    _exit(1); /* Standard rejection */
}

int main(void) {
    printf("=== IOSurface Systematic Selector Fuzzer ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n");
    printf("Testing selectors 0-%d with %d input variations each\n\n", MAX_SEL-1, INP_COUNT);

    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("IOSurfaceRoot"));
    if (!svc) { printf("IOSurfaceRoot not found\n"); return 1; }

    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr != KERN_SUCCESS) {
        printf("IOServiceOpen failed: 0x%x\n", kr);
        return 1;
    }
    printf("Opened IOSurfaceRoot connection\n\n");

    int successes = 0, interesting = 0, hangs = 0, crashes = 0;

    for (uint32_t sel = 0; sel < MAX_SEL; sel++) {
        for (input_type_t inp = 0; inp < INP_COUNT; inp++) {
            int pipefd[2];
            pipe(pipefd);

            pid_t pid = fork();
            if (pid == 0) {
                close(pipefd[0]);
                dup2(pipefd[1], STDOUT_FILENO);
                close(pipefd[1]);

                /* Re-open connection in child (can't share across fork) */
                io_service_t csvc = IOServiceGetMatchingService(kIOMainPortDefault,
                    IOServiceMatching("IOSurfaceRoot"));
                io_connect_t cconn;
                if (!csvc || IOServiceOpen(csvc, mach_task_self(), 0, &cconn) != KERN_SUCCESS)
                    _exit(1);
                if (csvc) IOObjectRelease(csvc);

                child_probe(cconn, sel, inp);
                _exit(1);
            }

            close(pipefd[1]);

            /* Read child output */
            char buf[1024] = {0};
            ssize_t n = read(pipefd[0], buf, sizeof(buf)-1);
            if (n > 0) buf[n] = 0;
            close(pipefd[0]);

            /* Wait with timeout */
            int status;
            int waited = 0;
            for (int w = 0; w < TIMEOUT_SEC * 10; w++) {
                if (waitpid(pid, &status, WNOHANG) > 0) { waited = 1; break; }
                usleep(100000);
            }

            if (!waited) {
                kill(pid, SIGKILL);
                waitpid(pid, &status, 0);
                printf("HANG sel=%u inp=%s (killed after %ds)\n", sel, inp_name[inp], TIMEOUT_SEC);
                hangs++;
                continue;
            }

            if (WIFSIGNALED(status)) {
                printf("CRASH sel=%u inp=%s sig=%d\n", sel, inp_name[inp], WTERMSIG(status));
                crashes++;
                continue;
            }

            int code = WEXITSTATUS(status);
            if (code == 0) {
                /* SUCCESS — print output */
                printf("%s", buf);
                successes++;
            } else if (code == 2) {
                /* Interesting */
                printf("%s", buf);
                interesting++;
            }
            /* code == 1 is boring, skip silently */
        }

        if (sel % 32 == 31) {
            fprintf(stderr, "  [sel %u/%d] success=%d interesting=%d hang=%d crash=%d\n",
                    sel, MAX_SEL, successes, interesting, hangs, crashes);
        }
    }

    printf("\n=== SUMMARY ===\n");
    printf("Selectors tested: %d × %d = %d probes\n", MAX_SEL, INP_COUNT, MAX_SEL * INP_COUNT);
    printf("SUCCESS:     %d\n", successes);
    printf("INTERESTING: %d\n", interesting);
    printf("HANG:        %d\n", hangs);
    printf("CRASH:       %d  *** SECURITY RELEVANT ***\n", crashes);

    IOServiceClose(conn);
    return 0;
}
