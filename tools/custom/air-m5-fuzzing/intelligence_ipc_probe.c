/*
 * intelligence_ipc_probe.c — Apple Intelligence IPC surface probe
 *
 * Probes intelligenceflowd and related AI daemons via XPC/Mach IPC.
 * Tests for: tool auto-execution, prompt injection surface, unauthorized
 * model invocation, data exfiltration via AI responses.
 *
 * Authorized security research tool.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xpc/xpc.h>
#include <dispatch/dispatch.h>

static void probe_xpc_service(const char *name) {
    printf("\n--- Probing XPC service: %s ---\n", name);
    
    xpc_connection_t conn = xpc_connection_create_mach_service(
        name, NULL, 0);
    
    if (!conn) {
        printf("  FAILED to create connection\n");
        return;
    }
    
    __block int got_reply = 0;
    __block int got_error = 0;
    
    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        if (event == XPC_ERROR_CONNECTION_INVALID) {
            printf("  EVENT: Connection invalid\n");
            got_error = 1;
        } else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
            printf("  EVENT: Connection interrupted\n");
            got_error = 1;
        } else {
            printf("  EVENT: %s\n", xpc_copy_description(event));
        }
    });
    
    xpc_connection_resume(conn);
    
    /* Test 1: Empty message */
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    printf("  Sending empty dict...\n");
    xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
    if (reply) {
        xpc_type_t type = xpc_get_type(reply);
        if (type == XPC_TYPE_ERROR) {
            if (reply == XPC_ERROR_CONNECTION_INVALID)
                printf("  REPLY: Connection invalid (service doesn't exist or not permitted)\n");
            else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED)
                printf("  REPLY: Connection interrupted (service crashed?)\n");
            else
                printf("  REPLY: Error: %s\n", xpc_copy_description(reply));
        } else {
            printf("  REPLY: %s\n", xpc_copy_description(reply));
            got_reply = 1;
        }
    }
    xpc_release(msg);
    
    /* Test 2: Message with common method keys */
    if (!got_error) {
        const char *methods[] = {
            "processRequest", "evaluate", "predict", "generateText",
            "runTool", "executeTool", "getCapabilities", "listTools",
            "getModelInfo", "inferenceRequest", "query", "complete",
            NULL
        };
        
        for (int i = 0; methods[i]; i++) {
            msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "method", methods[i]);
            xpc_dictionary_set_string(msg, "prompt", "test");
            
            reply = xpc_connection_send_message_with_reply_sync(conn, msg);
            if (reply && xpc_get_type(reply) != XPC_TYPE_ERROR) {
                printf("  METHOD '%s': REPLIED: %s\n", methods[i],
                       xpc_copy_description(reply));
            }
            xpc_release(msg);
        }
    }
    
    xpc_connection_cancel(conn);
}

int main(void) {
    printf("=== Apple Intelligence IPC Surface Probe ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n\n");
    
    /* Known Apple Intelligence service names */
    const char *services[] = {
        /* Core AI services */
        "com.apple.intelligenceplatformd",
        "com.apple.IntelligencePlatformComputeService",
        "com.apple.intelligenceflowd",
        "com.apple.siri.morphunassetsupdaterd",
        "com.apple.siriinferenced",
        "com.apple.siri.context.service",
        "com.apple.suggestd",
        /* Writing tools / text generation */
        "com.apple.WritingTools",
        "com.apple.writingtools.WritingToolsUI",
        "com.apple.TextInput.IntelligentTextProcessing",
        /* Image generation */
        "com.apple.ImagePlayground",
        "com.apple.Genmoji",
        /* Notification / summary */
        "com.apple.notificationintelligenced",
        "com.apple.intelligencesummaryd",
        /* Private Cloud Compute */
        "com.apple.privatecomputecore",
        "com.apple.CloudAttestation",
        /* On-device model runtime */
        "com.apple.aned",                    /* ANE daemon */
        "com.apple.ANECompilerService",
        "com.apple.mlruntime",
        "com.apple.coreml.mlmodelc.compilerd",
        /* Siri / assistant */
        "com.apple.assistant.backedup",
        "com.apple.assistantd",
        "com.apple.siriactionsd",
        "com.apple.siriknowledged",
        NULL
    };
    
    for (int i = 0; services[i]; i++) {
        probe_xpc_service(services[i]);
    }
    
    printf("\n=== Done ===\n");
    return 0;
}
