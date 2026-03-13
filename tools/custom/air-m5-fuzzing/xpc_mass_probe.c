/*
 * xpc_mass_probe.c — Mass XPC Mach service probe
 *
 * Connects to every registered Mach service, sends an empty XPC dict,
 * and categorizes the response: CRASHED, REPLIED, INVALID, TIMEOUT.
 * Finds services that crash, leak data, or behave unexpectedly.
 *
 * Authorized security research tool.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <dispatch/dispatch.h>
#include <xpc/xpc.h>

typedef enum { R_INVALID, R_CRASHED, R_REPLIED, R_TIMEOUT, R_ERROR } result_t;

static result_t probe_service(const char *name, char *reply_desc, size_t desc_sz) {
    reply_desc[0] = 0;
    
    xpc_connection_t conn = xpc_connection_create_mach_service(name, NULL, 0);
    if (!conn) return R_INVALID;
    
    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
    xpc_connection_resume(conn);
    
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    
    /* Send with 3s timeout via dispatch semaphore */
    __block result_t result = R_TIMEOUT;
    __block xpc_object_t the_reply = NULL;
    
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t reply) {
            if (reply == XPC_ERROR_CONNECTION_INVALID) {
                result = R_INVALID;
            } else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                result = R_CRASHED;
            } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
                result = R_ERROR;
            } else {
                result = R_REPLIED;
                the_reply = reply;
                /* Don't release — we need it outside */
            }
            dispatch_semaphore_signal(sem);
        });
    
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
    
    if (result == R_REPLIED && the_reply) {
        const char *desc = xpc_copy_description(the_reply);
        if (desc) {
            snprintf(reply_desc, desc_sz, "%.200s", desc);
            free((void*)desc);
        }
    }
    
    xpc_release(msg);
    xpc_connection_cancel(conn);
    
    return result;
}

int main(int argc, char **argv) {
    printf("=== XPC Mass Mach Service Probe ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n\n");
    
    /* Get all registered Mach services from launchd */
    FILE *fp = popen("launchctl print system/ 2>/dev/null | grep 'com\\.' | awk '{print $NF}' | sort -u", "r");
    if (!fp) { perror("popen"); return 1; }
    
    char **services = NULL;
    int nsvc = 0;
    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\n")] = 0;
        if (strlen(line) < 5) continue;
        services = realloc(services, (nsvc + 1) * sizeof(char*));
        services[nsvc++] = strdup(line);
    }
    pclose(fp);
    
    /* Also get user domain services */
    fp = popen("launchctl print gui/$(id -u) 2>/dev/null | grep 'com\\.' | awk '{print $NF}' | sort -u", "r");
    if (fp) {
        while (fgets(line, sizeof(line), fp)) {
            line[strcspn(line, "\n")] = 0;
            if (strlen(line) < 5) continue;
            /* Check for duplicates */
            int dup = 0;
            for (int i = 0; i < nsvc; i++)
                if (strcmp(services[i], line) == 0) { dup = 1; break; }
            if (!dup) {
                services = realloc(services, (nsvc + 1) * sizeof(char*));
                services[nsvc++] = strdup(line);
            }
        }
        pclose(fp);
    }
    
    printf("Probing %d Mach services...\n\n", nsvc);
    
    int crashed = 0, replied = 0, invalid = 0, timeout = 0, errors = 0;
    
    /* First pass: find interesting ones */
    printf("=== CRASHED (service died on empty message) ===\n");
    for (int i = 0; i < nsvc; i++) {
        char desc[256] = {0};
        result_t r = probe_service(services[i], desc, sizeof(desc));
        
        switch (r) {
            case R_CRASHED:
                printf("  CRASH: %s\n", services[i]);
                crashed++;
                break;
            case R_REPLIED:
                replied++;
                break;
            case R_INVALID:
                invalid++;
                break;
            case R_TIMEOUT:
                timeout++;
                break;
            case R_ERROR:
                errors++;
                break;
        }
        
        /* Brief pause every 50 services */
        if (i % 50 == 49) {
            fprintf(stderr, "  [%d/%d] crashed=%d replied=%d...\r", i+1, nsvc, crashed, replied);
            usleep(100000);
        }
    }
    
    printf("\n=== REPLIED (returned non-error data) ===\n");
    for (int i = 0; i < nsvc; i++) {
        char desc[256] = {0};
        result_t r = probe_service(services[i], desc, sizeof(desc));
        if (r == R_REPLIED) {
            printf("  REPLY: %s → %.150s\n", services[i], desc);
        }
    }
    
    printf("\n=== SUMMARY ===\n");
    printf("Total services: %d\n", nsvc);
    printf("CRASHED: %d\n", crashed);
    printf("REPLIED: %d\n", replied);
    printf("INVALID: %d (not reachable)\n", invalid);
    printf("TIMEOUT: %d (hung or slow)\n", timeout);
    printf("ERROR:   %d\n", errors);
    
    for (int i = 0; i < nsvc; i++) free(services[i]);
    free(services);
    return 0;
}
