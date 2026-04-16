#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOReturn.h>
#include <mach/mach.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_FINDINGS_PER_SERVICE 64
#define MAX_SERVICES 16

static const size_t kStructSizes[] = {0, 8, 32, 128, 256};
static const size_t kStructSizeCount = sizeof(kStructSizes) / sizeof(kStructSizes[0]);

typedef struct {
    uint32_t selector;
    char method[16];
    size_t input_size;
    char kind[32];
    char return_code[20];
} finding_t;

typedef struct {
    char registry_name[128];
    char class_name[128];
    char status[32];
    char open_result[20];
    int selectors_probed;
    int interesting_findings;
    int finding_count;
    finding_t findings[MAX_FINDINGS_PER_SERVICE];
} service_result_t;

typedef struct {
    int services_matched;
    int services_opened;
    int selectors_probed;
    int total_findings;
    int interesting;
} stats_t;

static bool is_boring_return(kern_return_t kr) {
    return kr == kIOReturnBadArgument ||
           kr == kIOReturnNotPermitted ||
           kr == kIOReturnNotPrivileged ||
           kr == kIOReturnUnsupported ||
           kr == kIOReturnExclusiveAccess ||
           kr == kIOReturnInvalid ||
           kr == kIOReturnError;
}

static void format_return_code(kern_return_t kr, char *buffer, size_t size) {
    snprintf(buffer, size, "0x%08x", kr);
}

static void json_escape(FILE *stream, const char *value) {
    for (const unsigned char *p = (const unsigned char *)value; *p; ++p) {
        switch (*p) {
            case '\\':
                fputs("\\\\", stream);
                break;
            case '"':
                fputs("\\\"", stream);
                break;
            case '\n':
                fputs("\\n", stream);
                break;
            case '\r':
                fputs("\\r", stream);
                break;
            case '\t':
                fputs("\\t", stream);
                break;
            default:
                if (*p < 0x20) {
                    fprintf(stream, "\\u%04x", *p);
                } else {
                    fputc(*p, stream);
                }
        }
    }
}

static void add_finding(
    service_result_t *result,
    uint32_t selector,
    const char *method,
    size_t input_size,
    const char *kind,
    kern_return_t kr
) {
    if (result->finding_count >= MAX_FINDINGS_PER_SERVICE) {
        return;
    }
    finding_t *finding = &result->findings[result->finding_count++];
    finding->selector = selector;
    snprintf(finding->method, sizeof(finding->method), "%s", method);
    finding->input_size = input_size;
    snprintf(finding->kind, sizeof(finding->kind), "%s", kind);
    format_return_code(kr, finding->return_code, sizeof(finding->return_code));
    result->interesting_findings += 1;
}

static void fill_random(uint8_t *buffer, size_t size) {
    arc4random_buf(buffer, size);
}

static void fuzz_connection(io_connect_t connection, int selector_start, int selector_end, service_result_t *result) {
    uint8_t struct_input[256];
    uint8_t struct_output[256];
    uint64_t scalar_output[16];

    for (int selector = selector_start; selector <= selector_end; ++selector) {
        uint32_t scalar_output_count = 16;
        kern_return_t kr = IOConnectCallScalarMethod(connection, (uint32_t)selector, NULL, 0, scalar_output, &scalar_output_count);
        result->selectors_probed += 1;

        if (kr == KERN_SUCCESS) {
            add_finding(result, (uint32_t)selector, "scalar", 0, "scalar_success", kr);
        } else if (!is_boring_return(kr)) {
            add_finding(result, (uint32_t)selector, "scalar", 0, "scalar_unexpected", kr);
        }

        for (size_t idx = 0; idx < kStructSizeCount; ++idx) {
            size_t input_size = kStructSizes[idx];
            size_t output_size = sizeof(struct_output);
            memset(struct_input, 0, sizeof(struct_input));
            if (input_size > 0) {
                fill_random(struct_input, input_size);
            }

            kr = IOConnectCallStructMethod(
                connection,
                (uint32_t)selector,
                input_size > 0 ? struct_input : NULL,
                input_size,
                struct_output,
                &output_size
            );
            result->selectors_probed += 1;

            if (kr == KERN_SUCCESS) {
                add_finding(result, (uint32_t)selector, "struct", input_size, "struct_success", kr);
            } else if (!is_boring_return(kr)) {
                add_finding(result, (uint32_t)selector, "struct", input_size, "struct_unexpected", kr);
            }
        }
    }
}

static int write_report(
    const char *output_path,
    const char *target_name,
    int selector_start,
    int selector_end,
    const stats_t *stats,
    const service_result_t *results,
    int result_count
) {
    FILE *stream = fopen(output_path, "w");
    if (!stream) {
        perror("fopen");
        return 1;
    }

    time_t now = time(NULL);
    fprintf(stream, "{\n");
    fprintf(stream, "  \"timestamp\": %lld,\n", (long long)now);
    fprintf(stream, "  \"config\": {\n");
    fprintf(stream, "    \"name\": \"");
    json_escape(stream, target_name);
    fprintf(stream, "\",\n");
    fprintf(stream, "    \"selectors\": \"%d-%d\"\n", selector_start, selector_end);
    fprintf(stream, "  },\n");
    fprintf(stream, "  \"stats\": {\n");
    fprintf(stream, "    \"services_matched\": %d,\n", stats->services_matched);
    fprintf(stream, "    \"services_opened\": %d,\n", stats->services_opened);
    fprintf(stream, "    \"selectors_probed\": %d,\n", stats->selectors_probed);
    fprintf(stream, "    \"total_findings\": %d,\n", stats->total_findings);
    fprintf(stream, "    \"interesting\": %d\n", stats->interesting);
    fprintf(stream, "  },\n");
    fprintf(stream, "  \"results\": [\n");

    for (int idx = 0; idx < result_count; ++idx) {
        const service_result_t *result = &results[idx];
        fprintf(stream, "    {\n");
        fprintf(stream, "      \"registry_name\": \"");
        json_escape(stream, result->registry_name);
        fprintf(stream, "\",\n");
        fprintf(stream, "      \"class_name\": \"");
        json_escape(stream, result->class_name);
        fprintf(stream, "\",\n");
        fprintf(stream, "      \"status\": \"");
        json_escape(stream, result->status);
        fprintf(stream, "\",\n");
        fprintf(stream, "      \"open_result\": \"");
        json_escape(stream, result->open_result);
        fprintf(stream, "\",\n");
        fprintf(stream, "      \"selectors_probed\": %d,\n", result->selectors_probed);
        fprintf(stream, "      \"interesting_findings\": %d,\n", result->interesting_findings);
        fprintf(stream, "      \"findings\": [\n");

        for (int find_idx = 0; find_idx < result->finding_count; ++find_idx) {
            const finding_t *finding = &result->findings[find_idx];
            fprintf(stream, "        {\"selector\": %u, \"method\": \"%s\", \"input_size\": %zu, \"kind\": \"%s\", \"return_code\": \"%s\"}%s\n",
                    finding->selector,
                    finding->method,
                    finding->input_size,
                    finding->kind,
                    finding->return_code,
                    find_idx + 1 == result->finding_count ? "" : ",");
        }

        fprintf(stream, "      ]\n");
        fprintf(stream, "    }%s\n", idx + 1 == result_count ? "" : ",");
    }

    fprintf(stream, "  ]\n");
    fprintf(stream, "}\n");
    fclose(stream);
    return 0;
}

int main(int argc, char **argv) {
    const char *target_name = NULL;
    const char *output_path = NULL;
    int selector_start = 0;
    int selector_end = 24;

    for (int idx = 1; idx < argc; ++idx) {
        if (strcmp(argv[idx], "--name") == 0 && idx + 1 < argc) {
            target_name = argv[++idx];
        } else if (strcmp(argv[idx], "--selectors") == 0 && idx + 1 < argc) {
            if (sscanf(argv[++idx], "%d-%d", &selector_start, &selector_end) != 2) {
                fprintf(stderr, "invalid selector range\n");
                return 1;
            }
        } else if (strcmp(argv[idx], "--output") == 0 && idx + 1 < argc) {
            output_path = argv[++idx];
        } else if (strcmp(argv[idx], "--help") == 0) {
            fprintf(stderr, "usage: usb_name_fuzz --name NAME [--selectors N-M] --output FILE\n");
            return 0;
        }
    }

    if (!target_name || !output_path) {
        fprintf(stderr, "missing required arguments\n");
        return 1;
    }

    CFMutableDictionaryRef match = IOServiceMatching("IOService");
    if (!match) {
        fprintf(stderr, "IOServiceMatching failed\n");
        return 1;
    }

    io_iterator_t iterator = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iterator);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "IOServiceGetMatchingServices failed: 0x%08x\n", kr);
        return 1;
    }

    stats_t stats = {0};
    service_result_t results[MAX_SERVICES];
    memset(results, 0, sizeof(results));
    int result_count = 0;

    io_service_t service = IO_OBJECT_NULL;
    while ((service = IOIteratorNext(iterator)) != IO_OBJECT_NULL) {
        io_name_t registry_name = {0};
        io_name_t class_name = {0};
        io_connect_t connection = IO_OBJECT_NULL;

        IORegistryEntryGetName(service, registry_name);
        IOObjectGetClass(service, class_name);
        if (strcmp(registry_name, target_name) != 0 && strcmp(class_name, target_name) != 0) {
            IOObjectRelease(service);
            continue;
        }

        if (result_count >= MAX_SERVICES) {
            IOObjectRelease(service);
            break;
        }

        service_result_t *result = &results[result_count++];
        memset(result, 0, sizeof(*result));
        snprintf(result->registry_name, sizeof(result->registry_name), "%s", registry_name);
        snprintf(result->class_name, sizeof(result->class_name), "%s", class_name);
        stats.services_matched += 1;
        kr = IOServiceOpen(service, mach_task_self(), 0, &connection);
        format_return_code(kr, result->open_result, sizeof(result->open_result));
        if (kr != KERN_SUCCESS) {
            snprintf(result->status, sizeof(result->status), "%s", "OPEN_FAILED");
            IOObjectRelease(service);
            continue;
        }

        snprintf(result->status, sizeof(result->status), "%s", "OPENED");
        stats.services_opened += 1;
        fuzz_connection(connection, selector_start, selector_end, result);
        stats.selectors_probed += result->selectors_probed;
        stats.total_findings += result->finding_count;
        stats.interesting += result->interesting_findings;

        IOServiceClose(connection);
        IOObjectRelease(service);
    }

    IOObjectRelease(iterator);

    if (write_report(output_path, target_name, selector_start, selector_end, &stats, results, result_count) != 0) {
        return 1;
    }

    fprintf(stderr,
            "[*] usb_name_fuzz name=%s matched=%d opened=%d selectors=%d findings=%d interesting=%d\n",
            target_name,
            stats.services_matched,
            stats.services_opened,
            stats.selectors_probed,
            stats.total_findings,
            stats.interesting);

    return stats.interesting > 0 ? 2 : 0;
}
