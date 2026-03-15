/*
 * mediaremote_xpc_probe.m
 *
 * XPC probe tool for mediaremoted (com.apple.mediaremoted.xpc and com.apple.mediacontrol.xpc)
 *
 * mediaremoted runs as root with a REPORT-ONLY sandbox.
 * This tool probes the XPC interface from an unprivileged context to:
 *   1. Test which messages are accepted
 *   2. Query now-playing info (potential info leak)
 *   3. Query device info, AirPlay targets
 *   4. Test volume/playback control from unprivileged
 *   5. Send malformed messages (crash testing)
 *
 * Compile: clang -o mediaremote_xpc_probe mediaremote_xpc_probe.m -framework Foundation -framework CoreFoundation
 * Run:     ./mediaremote_xpc_probe [--fuzz]
 */

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// ============================================================================
// Known MRXPC key constants (extracted from binary analysis)
// ============================================================================
#define MRXPC_MESSAGE_ID_KEY         "MRXPC_MESSAGE_ID_KEY"
#define MRXPC_COMMAND_KEY            "MRXPC_COMMAND_KEY"
#define MRXPC_COMMAND_OPTIONS_KEY    "MRXPC_COMMAND_OPTIONS_KEY"
#define MRXPC_BUNDLE_ID_KEY          "MRXPC_BUNDLE_ID_KEY"
#define MRXPC_VOLUME_VALUE_KEY       "MRXPC_VOLUME_VALUE_KEY"
#define MRXPC_PLAYBACK_STATE_KEY     "MRXPC_PLAYBACK_STATE_KEY"
#define MRXPC_BOOL_RESULT_KEY        "MRXPC_BOOL_RESULT_KEY"
#define MRXPC_ERROR_CODE_KEY         "MRXPC_ERROR_CODE_KEY"
#define MRXPC_NOTIFICATION_NAME_KEY  "MRXPC_NOTIFICATION_NAME_KEY"
#define MRXPC_ROUTE_UID_KEY          "MRXPC_ROUTE_UID_KEY"
#define MRXPC_ENDPOINT_UID_KEY       "MRXPC_ENDPOINT_UID_KEY"
#define MRXPC_CUSTOM_DATA_KEY        "MRXPC_CUSTOM_DATA_KEY"
#define MRXPC_NOWPLAYING_DISPLAYID_KEY "MRXPC_NOWPLAYING_DISPLAYID_KEY"
#define MRXPC_ROUTE_DISCOVERY_MODE_KEY "MRXPC_ROUTE_DISCOVERY_MODE_KEY"

// ============================================================================
// MRXPCMessage type enum (reconstructed from strings analysis)
// These are the "messageType" values sent in XPC dictionaries
// ============================================================================
typedef enum {
    MRXPCMsg_Unknown = 0,
    // Get/Query messages
    MRXPCMsg_GetNowPlayingClient = 1,
    MRXPCMsg_GetNowPlayingClients = 2,
    MRXPCMsg_GetNowPlayingPlayer = 3,
    MRXPCMsg_GetNowPlayingPlayers = 4,
    MRXPCMsg_GetPlaybackState = 5,
    MRXPCMsg_GetSupportedCommands = 6,
    MRXPCMsg_GetSystemVolume = 7,
    MRXPCMsg_GetSystemIsMuted = 8,
    MRXPCMsg_GetDeviceInfo = 9,
    MRXPCMsg_GetPickableRoutes = 10,
    MRXPCMsg_GetClientProperties = 11,
    MRXPCMsg_GetActiveOrigin = 12,
    MRXPCMsg_GetAvailableOrigins = 13,
    MRXPCMsg_GetAnyAppIsPlaying = 14,
    MRXPCMsg_GetElectedPlayerPath = 15,
    MRXPCMsg_GetNowPlayingState = 16,
    MRXPCMsg_GetPlayerProperties = 17,
    MRXPCMsg_GetAirPlaySecuritySettings = 18,
    MRXPCMsg_GetExternalDevice = 19,
    MRXPCMsg_GetVirtualOutputDevices = 20,
    MRXPCMsg_GetRecentAVOutputDeviceUIDs = 21,
    MRXPCMsg_GetActiveSystemEndpointUIDs = 22,
    MRXPCMsg_GetAirplayStatus = 23,
    MRXPCMsg_GetLastPlayingDate = 24,
    MRXPCMsg_GetPendingCommands = 25,
    MRXPCMsg_GetUIServerEndpoint = 26,
    MRXPCMsg_GetUIServiceRelayEndpoint = 27,
    MRXPCMsg_GetExternalScreenType = 28,
    MRXPCMsg_GetUserIdentityForDSID = 29,
    MRXPCMsg_GetMediaSuggestionDeviceUID = 30,
    // Set/Action messages
    MRXPCMsg_SendCommand = 50,
    MRXPCMsg_SetSystemVolume = 51,
    MRXPCMsg_SetSystemIsMuted = 52,
    MRXPCMsg_SetPlaybackState = 53,
    MRXPCMsg_SetPickedRoute = 54,
    MRXPCMsg_SetRouteDiscoveryMode = 55,
    MRXPCMsg_SetNowPlayingClient = 56,
    MRXPCMsg_SetNowPlayingPlayer = 57,
    MRXPCMsg_SetClientProperties = 58,
    MRXPCMsg_SetPlayerProperties = 59,
    MRXPCMsg_SetActiveOrigin = 60,
    MRXPCMsg_PostNotification = 61,
    MRXPCMsg_BroadcastCommand = 62,
    MRXPCMsg_AdjustSystemVolume = 63,
    MRXPCMsg_AdjustSystemVolumeByStep = 64,
    MRXPCMsg_DismissMediaControls = 65,
    MRXPCMsg_PresentMediaControls = 66,
    MRXPCMsg_HandlePing = 67,
    MRXPCMsg_SetKeepAlive = 68,
    MRXPCMsg_WakeMediaApp = 69,
    MRXPCMsg_WakePlayerService = 70,
    // Routing
    MRXPCMsg_SetApplicationPickedRoutes = 80,
    MRXPCMsg_UnpickAirPlayRoutes = 81,
    MRXPCMsg_SearchEndpointsForOutputDeviceUIDs = 82,
    MRXPCMsg_CreateEndpointWithDevices = 83,
    MRXPCMsg_CreateGroupWithDevices = 84,
    MRXPCMsg_MigrateFromEndpointToEndpoint = 85,
    MRXPCMsg_MigrateFromEndpointToOutputDevices = 86,
    MRXPCMsg_ResetOutputContext = 87,
    MRXPCMsg_ModifyOutputContext = 88,
    // Now playing session
    MRXPCMsg_StartNowPlayingSession = 100,
    MRXPCMsg_StopNowPlayingSession = 101,
    MRXPCMsg_ResumeNowPlayingSession = 102,
    MRXPCMsg_SetCanBeNowPlayingApp = 103,
    MRXPCMsg_SetCanBeNowPlayingPlayer = 104,
    MRXPCMsg_SetNowPlayingAppOverride = 105,
    // Application connection
    MRXPCMsg_CreateApplicationConnection = 110,
    MRXPCMsg_CloseApplicationConnection = 111,
    MRXPCMsg_SendApplicationConnectionMessage = 112,
    // External device/pairing
    MRXPCMsg_RegisterPairingHandler = 120,
    MRXPCMsg_UnregisterPairingHandler = 121,
    MRXPCMsg_CompletePairingHandler = 122,
    // Diagnostics
    MRXPCMsg_CollectDiagnostic = 130,
    MRXPCMsg_CollectClientDiagnostics = 131,
    // Voice
    MRXPCMsg_VoiceDataReceived = 140,
    MRXPCMsg_VoiceInputDeviceConnected = 141,
    MRXPCMsg_VoiceInputDeviceDisconnected = 142,
    MRXPCMsg_VoiceRecordingStateChanged = 143,
    // Group Session
    MRXPCMsg_RequestGroupSession = 150,
    MRXPCMsg_GroupSessionEvent = 151,
    MRXPCMsg_SystemGroupSessionStart = 152,
    MRXPCMsg_SystemGroupSessionStop = 153,
    // Critical section
    MRXPCMsg_CriticalSectionRegisterMonitor = 160,
    MRXPCMsg_CriticalSectionTransition = 161,
    MRXPCMsg_CriticalSectionUnregisterMonitor = 162,
    // Browsable content
    MRXPCMsg_BeginLoadingBrowsableContent = 170,
    MRXPCMsg_GetAppsSupportingBrowsableContentAPIs = 171,
    MRXPCMsg_GetSupportedBrowsableContentAPIs = 172,
    // Playback
    MRXPCMsg_RequestPlaybackInitialization = 180,
    MRXPCMsg_RequestNowPlayingPlaybackQueue = 181,
    MRXPCMsg_FetchPlaybackQueueParticipants = 182,
    MRXPCMsg_PlaybackSessionRequest = 183,
    // Agent
    MRXPCMsg_AgentEndpointAvailable = 190,
    MRXPCMsg_AgentCallChanged = 191,
    // Max for scan
    MRXPCMsg_MAX_SCAN = 200
} MRXPCMessageType;

// Result tracking
typedef struct {
    int msg_type;
    const char *name;
    const char *result;  // "REPLY", "INTERRUPTED", "TIMEOUT", "ERROR", "NO_REPLY"
    char detail[512];
} ProbeResult;

static ProbeResult results[512];
static int result_count = 0;
static FILE *log_file = NULL;

void log_result(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    if (log_file) {
        va_start(args, fmt);
        vfprintf(log_file, fmt, args);
        va_end(args);
        fflush(log_file);
    }
}

void record_result(int msg_type, const char *name, const char *result, const char *detail) {
    if (result_count < 512) {
        results[result_count].msg_type = msg_type;
        results[result_count].name = name;
        results[result_count].result = result;
        strncpy(results[result_count].detail, detail ? detail : "", 511);
        results[result_count].detail[511] = '\0';
        result_count++;
    }
}

// ============================================================================
// XPC connection helpers
// ============================================================================

xpc_connection_t connect_to_service(const char *service_name) {
    xpc_connection_t conn = xpc_connection_create_mach_service(
        service_name,
        NULL,
        0  // not privileged
    );

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        if (xpc_get_type(event) == XPC_TYPE_ERROR) {
            if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
                log_result("  [EVENT] Connection interrupted\n");
            } else if (event == XPC_ERROR_CONNECTION_INVALID) {
                log_result("  [EVENT] Connection invalid\n");
            } else {
                log_result("  [EVENT] Unknown error: %s\n", xpc_copy_description(event));
            }
        }
    });

    xpc_connection_resume(conn);
    return conn;
}

// Send message and wait for reply with timeout
xpc_object_t send_with_timeout(xpc_connection_t conn, xpc_object_t msg, double timeout_sec) {
    __block xpc_object_t reply_obj = NULL;
    __block BOOL done = NO;

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t reply) {
            reply_obj = reply;
            if (reply) {
                // prevent deallocation
                xpc_retain(reply);
            }
            done = YES;
            dispatch_semaphore_signal(sem);
        });

    long result = dispatch_semaphore_wait(sem,
        dispatch_time(DISPATCH_TIME_NOW, (int64_t)(timeout_sec * NSEC_PER_SEC)));

    if (result != 0) {
        return NULL;  // timeout
    }

    return reply_obj;
}

// ============================================================================
// Test: basic connectivity
// ============================================================================

void test_connectivity(const char *service_name) {
    log_result("\n=== Testing connectivity to %s ===\n", service_name);

    xpc_connection_t conn = connect_to_service(service_name);

    // Test 1: Empty dictionary
    log_result("\n[TEST] Empty dictionary message\n");
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_object_t reply = send_with_timeout(conn, msg, 3.0);

    if (reply == NULL) {
        log_result("  Result: TIMEOUT (no reply in 3s)\n");
        record_result(0, "empty_dict", "TIMEOUT", service_name);
    } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
        const char *desc = xpc_copy_description(reply);
        log_result("  Result: ERROR - %s\n", desc);
        record_result(0, "empty_dict", "ERROR", desc);
        free((void*)desc);
        xpc_release(reply);
    } else {
        const char *desc = xpc_copy_description(reply);
        log_result("  Result: REPLY - %s\n", desc);
        record_result(0, "empty_dict", "REPLY", desc);
        free((void*)desc);
        xpc_release(reply);
    }
    xpc_release(msg);

    // Test 2: Ping message
    log_result("\n[TEST] Ping message (messageType=67)\n");
    msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_int64(msg, "messageType", 67);
    xpc_dictionary_set_string(msg, MRXPC_MESSAGE_ID_KEY, "probe-ping-1");
    reply = send_with_timeout(conn, msg, 3.0);

    if (reply == NULL) {
        log_result("  Result: TIMEOUT\n");
        record_result(67, "HandlePing", "TIMEOUT", service_name);
    } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
        const char *desc = xpc_copy_description(reply);
        log_result("  Result: ERROR - %s\n", desc);
        record_result(67, "HandlePing", "ERROR", desc);
        free((void*)desc);
        xpc_release(reply);
    } else {
        const char *desc = xpc_copy_description(reply);
        log_result("  Result: REPLY - %s\n", desc);
        record_result(67, "HandlePing", "REPLY", desc);
        free((void*)desc);
        xpc_release(reply);
    }
    xpc_release(msg);

    xpc_connection_cancel(conn);
    xpc_release(conn);
}

// ============================================================================
// Test: message type scanning
// ============================================================================

typedef struct {
    int type;
    const char *name;
    const char *description;
} MessageDef;

static MessageDef known_messages[] = {
    // Info queries (most interesting for info leak)
    {1, "GetNowPlayingClient", "Query current now-playing app"},
    {2, "GetNowPlayingClients", "Query all now-playing clients"},
    {3, "GetNowPlayingPlayer", "Query current now-playing player"},
    {4, "GetNowPlayingPlayers", "Query all now-playing players"},
    {5, "GetPlaybackState", "Query playback state"},
    {6, "GetSupportedCommands", "Query supported remote commands"},
    {7, "GetSystemVolume", "Query system volume level"},
    {8, "GetSystemIsMuted", "Query mute state"},
    {9, "GetDeviceInfo", "Query device info (name, model, etc.)"},
    {10, "GetPickableRoutes", "Query available AirPlay/audio routes"},
    {11, "GetClientProperties", "Query client properties"},
    {12, "GetActiveOrigin", "Query active media origin"},
    {13, "GetAvailableOrigins", "Query available media origins"},
    {14, "GetAnyAppIsPlaying", "Check if any app is playing"},
    {15, "GetElectedPlayerPath", "Query elected player path"},
    {16, "GetNowPlayingState", "Query now-playing state"},
    {17, "GetPlayerProperties", "Query player properties"},
    {18, "GetAirPlaySecuritySettings", "Query AirPlay security config"},
    {19, "GetExternalDevice", "Query external devices"},
    {20, "GetVirtualOutputDevices", "Query virtual output devices"},
    {21, "GetRecentAVOutputDeviceUIDs", "Query recent output device UIDs"},
    {22, "GetActiveSystemEndpointUIDs", "Query active system endpoints"},
    {23, "GetAirplayStatus", "Query AirPlay status"},
    {24, "GetLastPlayingDate", "Query last playing timestamp"},
    {25, "GetPendingCommands", "Query pending remote commands"},
    {26, "GetUIServerEndpoint", "Get UI server XPC endpoint"},
    {27, "GetUIServiceRelayEndpoint", "Get UI relay endpoint"},
    {28, "GetExternalScreenType", "Query external screen type"},
    {29, "GetUserIdentityForDSID", "Query user identity for DSID"},
    {30, "GetMediaSuggestionDeviceUID", "Query media suggestion device"},
    // Control messages
    {50, "SendCommand", "Send remote control command"},
    {51, "SetSystemVolume", "Set system volume"},
    {52, "SetSystemIsMuted", "Set mute state"},
    {53, "SetPlaybackState", "Set playback state"},
    {54, "SetPickedRoute", "Pick an audio route"},
    {55, "SetRouteDiscoveryMode", "Set route discovery mode"},
    {61, "PostNotification", "Post a notification"},
    {62, "BroadcastCommand", "Broadcast command to all"},
    {63, "AdjustSystemVolume", "Adjust volume (relative)"},
    {64, "AdjustSystemVolumeByStep", "Adjust volume by step"},
    {65, "DismissMediaControls", "Dismiss media controls UI"},
    {66, "PresentMediaControls", "Present media controls UI"},
    {67, "HandlePing", "Ping/keepalive"},
    {68, "SetKeepAlive", "Set keepalive mode"},
    {69, "WakeMediaApp", "Wake media app"},
    {70, "WakePlayerService", "Wake player service"},
    // Diagnostic
    {130, "CollectDiagnostic", "Collect diagnostic info"},
    {131, "CollectClientDiagnostics", "Collect client diagnostics"},
    // Sentinel
    {-1, NULL, NULL}
};

void scan_message_types(const char *service_name) {
    log_result("\n=== Scanning known message types on %s ===\n", service_name);

    xpc_connection_t conn = connect_to_service(service_name);

    for (int i = 0; known_messages[i].name != NULL; i++) {
        MessageDef *m = &known_messages[i];

        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_int64(msg, "messageType", m->type);
        xpc_dictionary_set_string(msg, MRXPC_MESSAGE_ID_KEY, "probe-scan");

        log_result("  [%3d] %-40s ... ", m->type, m->name);

        xpc_object_t reply = send_with_timeout(conn, msg, 2.0);

        if (reply == NULL) {
            log_result("TIMEOUT\n");
            record_result(m->type, m->name, "TIMEOUT", service_name);
        } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
            if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                log_result("INTERRUPTED\n");
                record_result(m->type, m->name, "INTERRUPTED", service_name);
                // Reconnect
                xpc_connection_cancel(conn);
                xpc_release(conn);
                usleep(100000);
                conn = connect_to_service(service_name);
            } else if (reply == XPC_ERROR_CONNECTION_INVALID) {
                log_result("INVALID\n");
                record_result(m->type, m->name, "INVALID", service_name);
                xpc_connection_cancel(conn);
                xpc_release(conn);
                usleep(100000);
                conn = connect_to_service(service_name);
            } else {
                const char *desc = xpc_copy_description(reply);
                log_result("ERROR: %s\n", desc);
                record_result(m->type, m->name, "ERROR", desc);
                free((void*)desc);
            }
            if (reply != XPC_ERROR_CONNECTION_INTERRUPTED &&
                reply != XPC_ERROR_CONNECTION_INVALID) {
                xpc_release(reply);
            }
        } else {
            const char *desc = xpc_copy_description(reply);
            // Truncate for display
            char trunc[200];
            strncpy(trunc, desc, 199);
            trunc[199] = '\0';
            log_result("REPLY: %.180s%s\n", trunc, strlen(desc) > 180 ? "..." : "");
            record_result(m->type, m->name, "REPLY", desc);
            free((void*)desc);
            xpc_release(reply);
        }

        xpc_release(msg);
        usleep(50000);  // 50ms between messages
    }

    xpc_connection_cancel(conn);
    xpc_release(conn);
}

// ============================================================================
// Test: brute-force message type scan (0-200)
// ============================================================================

void brute_scan_message_types(const char *service_name) {
    log_result("\n=== Brute-force message type scan (0-200) on %s ===\n", service_name);

    xpc_connection_t conn = connect_to_service(service_name);
    int replies = 0, errors = 0, timeouts = 0, interrupts = 0;

    for (int type = 0; type <= 200; type++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_int64(msg, "messageType", type);
        xpc_dictionary_set_string(msg, MRXPC_MESSAGE_ID_KEY, "brute-scan");

        xpc_object_t reply = send_with_timeout(conn, msg, 1.5);

        if (reply == NULL) {
            timeouts++;
        } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
            if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                interrupts++;
                log_result("  [%3d] INTERRUPTED (possible crash or reject)\n", type);
                char detail[64];
                snprintf(detail, sizeof(detail), "type=%d", type);
                record_result(type, "brute_scan", "INTERRUPTED", detail);
                xpc_connection_cancel(conn);
                xpc_release(conn);
                usleep(200000);
                conn = connect_to_service(service_name);
            } else {
                errors++;
            }
            if (reply != XPC_ERROR_CONNECTION_INTERRUPTED &&
                reply != XPC_ERROR_CONNECTION_INVALID) {
                xpc_release(reply);
            }
        } else {
            replies++;
            const char *desc = xpc_copy_description(reply);
            log_result("  [%3d] REPLY: %.120s%s\n", type, desc, strlen(desc) > 120 ? "..." : "");
            char detail[64];
            snprintf(detail, sizeof(detail), "type=%d", type);
            record_result(type, "brute_scan_reply", "REPLY", detail);
            free((void*)desc);
            xpc_release(reply);
        }

        xpc_release(msg);
        usleep(20000);  // 20ms
    }

    log_result("\n  Summary: %d replies, %d errors, %d timeouts, %d interrupts\n",
        replies, errors, timeouts, interrupts);

    xpc_connection_cancel(conn);
    xpc_release(conn);
}

// ============================================================================
// Test: info leak queries
// ============================================================================

void test_info_leaks(const char *service_name) {
    log_result("\n=== Testing info leak potential on %s ===\n", service_name);

    xpc_connection_t conn = connect_to_service(service_name);

    // Test queries that might leak info without entitlements
    struct {
        int type;
        const char *name;
    } info_queries[] = {
        {7, "GetSystemVolume"},
        {8, "GetSystemIsMuted"},
        {9, "GetDeviceInfo"},
        {10, "GetPickableRoutes"},
        {14, "GetAnyAppIsPlaying"},
        {16, "GetNowPlayingState"},
        {1, "GetNowPlayingClient"},
        {2, "GetNowPlayingClients"},
        {5, "GetPlaybackState"},
        {21, "GetRecentAVOutputDeviceUIDs"},
        {22, "GetActiveSystemEndpointUIDs"},
        {23, "GetAirplayStatus"},
        {24, "GetLastPlayingDate"},
        {18, "GetAirPlaySecuritySettings"},
        {28, "GetExternalScreenType"},
        {130, "CollectDiagnostic"},
        {-1, NULL}
    };

    for (int i = 0; info_queries[i].name != NULL; i++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_int64(msg, "messageType", info_queries[i].type);
        xpc_dictionary_set_string(msg, MRXPC_MESSAGE_ID_KEY, "info-leak-test");

        log_result("\n--- %s (type=%d) ---\n", info_queries[i].name, info_queries[i].type);

        xpc_object_t reply = send_with_timeout(conn, msg, 3.0);

        if (reply == NULL) {
            log_result("  TIMEOUT\n");
        } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
            if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                log_result("  INTERRUPTED\n");
                xpc_connection_cancel(conn);
                xpc_release(conn);
                usleep(200000);
                conn = connect_to_service(service_name);
            } else {
                log_result("  ERROR\n");
            }
        } else {
            const char *desc = xpc_copy_description(reply);
            log_result("  REPLY:\n%s\n", desc);

            // Check for interesting data in reply
            if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
                // Check for volume value
                if (xpc_dictionary_get_value(reply, MRXPC_VOLUME_VALUE_KEY)) {
                    double vol = xpc_dictionary_get_double(reply, MRXPC_VOLUME_VALUE_KEY);
                    log_result("  ** INFO LEAK: System volume = %.2f **\n", vol);
                }
                // Check for bool result
                if (xpc_dictionary_get_value(reply, MRXPC_BOOL_RESULT_KEY)) {
                    bool val = xpc_dictionary_get_bool(reply, MRXPC_BOOL_RESULT_KEY);
                    log_result("  ** INFO LEAK: Bool result = %s **\n", val ? "true" : "false");
                }
                // Check for error code (tells us the message was processed)
                if (xpc_dictionary_get_value(reply, MRXPC_ERROR_CODE_KEY)) {
                    int64_t err = xpc_dictionary_get_int64(reply, MRXPC_ERROR_CODE_KEY);
                    log_result("  ** Message processed, error code = %lld **\n", err);
                }
                // Check for playback state
                if (xpc_dictionary_get_value(reply, MRXPC_PLAYBACK_STATE_KEY)) {
                    int64_t state = xpc_dictionary_get_int64(reply, MRXPC_PLAYBACK_STATE_KEY);
                    log_result("  ** INFO LEAK: Playback state = %lld **\n", state);
                }
                // Check for now playing display ID
                if (xpc_dictionary_get_value(reply, MRXPC_NOWPLAYING_DISPLAYID_KEY)) {
                    int64_t did = xpc_dictionary_get_int64(reply, MRXPC_NOWPLAYING_DISPLAYID_KEY);
                    log_result("  ** INFO LEAK: NowPlaying displayID = %lld **\n", did);
                }
                // Dump all keys
                log_result("  Reply keys: ");
                xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
                    xpc_type_t t = xpc_get_type(value);
                    if (t == XPC_TYPE_STRING) {
                        log_result("%s(str:\"%s\") ", key, xpc_string_get_string_ptr(value));
                    } else if (t == XPC_TYPE_INT64) {
                        log_result("%s(int:%lld) ", key, xpc_int64_get_value(value));
                    } else if (t == XPC_TYPE_DOUBLE) {
                        log_result("%s(dbl:%.2f) ", key, xpc_double_get_value(value));
                    } else if (t == XPC_TYPE_BOOL) {
                        log_result("%s(bool:%s) ", key, xpc_bool_get_value(value) ? "T" : "F");
                    } else if (t == XPC_TYPE_DATA) {
                        log_result("%s(data:%zuB) ", key, xpc_data_get_length(value));
                    } else if (t == XPC_TYPE_DICTIONARY) {
                        log_result("%s(dict) ", key);
                    } else if (t == XPC_TYPE_ARRAY) {
                        log_result("%s(array) ", key);
                    } else {
                        log_result("%s(other) ", key);
                    }
                    return true;
                });
                log_result("\n");
            }
            free((void*)desc);
            xpc_release(reply);
        }

        xpc_release(msg);
        usleep(100000);
    }

    xpc_connection_cancel(conn);
    xpc_release(conn);
}

// ============================================================================
// Test: control actions
// ============================================================================

void test_control_actions(const char *service_name) {
    log_result("\n=== Testing control actions on %s ===\n", service_name);

    xpc_connection_t conn = connect_to_service(service_name);

    // Test 1: Try to adjust volume by 0 (harmless probe)
    log_result("\n[TEST] AdjustSystemVolume by 0.0 (no-op probe)\n");
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_int64(msg, "messageType", 63);  // AdjustSystemVolume
    xpc_dictionary_set_string(msg, MRXPC_MESSAGE_ID_KEY, "ctrl-test-1");
    xpc_dictionary_set_double(msg, MRXPC_VOLUME_VALUE_KEY, 0.0);

    xpc_object_t reply = send_with_timeout(conn, msg, 3.0);
    if (reply && xpc_get_type(reply) != XPC_TYPE_ERROR) {
        const char *desc = xpc_copy_description(reply);
        log_result("  REPLY: %s\n", desc);
        log_result("  ** FINDING: Volume adjust accepted from unprivileged! **\n");
        free((void*)desc);
        xpc_release(reply);
    } else if (reply && reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
        log_result("  INTERRUPTED (rejected)\n");
        xpc_connection_cancel(conn);
        xpc_release(conn);
        usleep(200000);
        conn = connect_to_service(service_name);
    } else {
        log_result("  %s\n", reply ? "ERROR" : "TIMEOUT");
        if (reply && xpc_get_type(reply) == XPC_TYPE_ERROR) xpc_release(reply);
    }
    xpc_release(msg);

    // Test 2: Try PostNotification
    log_result("\n[TEST] PostNotification (test notification injection)\n");
    msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_int64(msg, "messageType", 61);
    xpc_dictionary_set_string(msg, MRXPC_MESSAGE_ID_KEY, "ctrl-test-2");
    xpc_dictionary_set_string(msg, MRXPC_NOTIFICATION_NAME_KEY, "com.apple.mediaremote.probe.test");

    reply = send_with_timeout(conn, msg, 3.0);
    if (reply && xpc_get_type(reply) != XPC_TYPE_ERROR) {
        const char *desc = xpc_copy_description(reply);
        log_result("  REPLY: %s\n", desc);
        log_result("  ** FINDING: Notification injection accepted! **\n");
        free((void*)desc);
        xpc_release(reply);
    } else if (reply && reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
        log_result("  INTERRUPTED\n");
        xpc_connection_cancel(conn);
        xpc_release(conn);
        usleep(200000);
        conn = connect_to_service(service_name);
    } else {
        log_result("  %s\n", reply ? "ERROR" : "TIMEOUT");
        if (reply && xpc_get_type(reply) == XPC_TYPE_ERROR) xpc_release(reply);
    }
    xpc_release(msg);

    // Test 3: SetRouteDiscoveryMode
    log_result("\n[TEST] SetRouteDiscoveryMode (can we trigger AirPlay discovery?)\n");
    msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_int64(msg, "messageType", 55);
    xpc_dictionary_set_string(msg, MRXPC_MESSAGE_ID_KEY, "ctrl-test-3");
    xpc_dictionary_set_int64(msg, MRXPC_ROUTE_DISCOVERY_MODE_KEY, 2);  // active discovery

    reply = send_with_timeout(conn, msg, 3.0);
    if (reply && xpc_get_type(reply) != XPC_TYPE_ERROR) {
        const char *desc = xpc_copy_description(reply);
        log_result("  REPLY: %s\n", desc);
        log_result("  ** FINDING: Route discovery mode change accepted! **\n");
        free((void*)desc);
        xpc_release(reply);
    } else if (reply && reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
        log_result("  INTERRUPTED\n");
        xpc_connection_cancel(conn);
        xpc_release(conn);
        usleep(200000);
        conn = connect_to_service(service_name);
    } else {
        log_result("  %s\n", reply ? "ERROR" : "TIMEOUT");
        if (reply && xpc_get_type(reply) == XPC_TYPE_ERROR) xpc_release(reply);
    }
    xpc_release(msg);

    // Test 4: SendCommand (try play/pause = command 0)
    log_result("\n[TEST] SendCommand (play/pause, command=0)\n");
    msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_int64(msg, "messageType", 50);
    xpc_dictionary_set_string(msg, MRXPC_MESSAGE_ID_KEY, "ctrl-test-4");
    xpc_dictionary_set_int64(msg, MRXPC_COMMAND_KEY, 0);  // togglePlayPause

    reply = send_with_timeout(conn, msg, 3.0);
    if (reply && xpc_get_type(reply) != XPC_TYPE_ERROR) {
        const char *desc = xpc_copy_description(reply);
        log_result("  REPLY: %s\n", desc);
        free((void*)desc);
        xpc_release(reply);
    } else if (reply && reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
        log_result("  INTERRUPTED\n");
        xpc_connection_cancel(conn);
        xpc_release(conn);
        usleep(200000);
        conn = connect_to_service(service_name);
    } else {
        log_result("  %s\n", reply ? "ERROR" : "TIMEOUT");
        if (reply && xpc_get_type(reply) == XPC_TYPE_ERROR) xpc_release(reply);
    }
    xpc_release(msg);

    // Test 5: WakeMediaApp
    log_result("\n[TEST] WakeMediaApp\n");
    msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_int64(msg, "messageType", 69);
    xpc_dictionary_set_string(msg, MRXPC_MESSAGE_ID_KEY, "ctrl-test-5");
    xpc_dictionary_set_string(msg, MRXPC_BUNDLE_ID_KEY, "com.apple.Music");

    reply = send_with_timeout(conn, msg, 3.0);
    if (reply && xpc_get_type(reply) != XPC_TYPE_ERROR) {
        const char *desc = xpc_copy_description(reply);
        log_result("  REPLY: %s\n", desc);
        log_result("  ** FINDING: Can wake apps via mediaremoted! **\n");
        free((void*)desc);
        xpc_release(reply);
    } else if (reply && reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
        log_result("  INTERRUPTED\n");
        xpc_connection_cancel(conn);
        xpc_release(conn);
        usleep(200000);
        conn = connect_to_service(service_name);
    } else {
        log_result("  %s\n", reply ? "ERROR" : "TIMEOUT");
        if (reply && xpc_get_type(reply) == XPC_TYPE_ERROR) xpc_release(reply);
    }
    xpc_release(msg);

    xpc_connection_cancel(conn);
    xpc_release(conn);
}

// ============================================================================
// Test: malformed messages (fuzz)
// ============================================================================

// Fuzz case builder functions
static void fuzz_negative_msgtype(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", -1);
}
static void fuzz_huge_msgtype(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", 0x7FFFFFFFFFFFFFFF);
}
static void fuzz_string_msgtype(xpc_object_t msg) {
    xpc_dictionary_set_string(msg, "messageType", "AAAA");
}
static void fuzz_null_msgid(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", 0);
    xpc_dictionary_set_value(msg, MRXPC_MESSAGE_ID_KEY, xpc_null_create());
}
static void fuzz_vol_string(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", 51);
    xpc_dictionary_set_string(msg, MRXPC_VOLUME_VALUE_KEY, "not_a_number");
}
static void fuzz_vol_nan(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", 51);
    xpc_dictionary_set_double(msg, MRXPC_VOLUME_VALUE_KEY, __builtin_nan(""));
}
static void fuzz_vol_neg(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", 51);
    xpc_dictionary_set_double(msg, MRXPC_VOLUME_VALUE_KEY, -999.0);
}
static void fuzz_vol_inf(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", 51);
    xpc_dictionary_set_double(msg, MRXPC_VOLUME_VALUE_KEY, __builtin_inf());
}
static void fuzz_big_data_64k(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", 9);
    char *buf = calloc(65536, 1);
    memset(buf, 'A', 65535);
    xpc_dictionary_set_data(msg, MRXPC_CUSTOM_DATA_KEY, buf, 65536);
    free(buf);
}
static void fuzz_big_data_1m(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", 9);
    char *buf = calloc(1048576, 1);
    memset(buf, 'B', 1048575);
    xpc_dictionary_set_data(msg, MRXPC_CUSTOM_DATA_KEY, buf, 1048576);
    free(buf);
}
static void fuzz_deep_nest(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", 9);
    xpc_object_t inner = xpc_dictionary_create(NULL, NULL, 0);
    xpc_object_t current = inner;
    for (int i = 0; i < 50; i++) {
        xpc_object_t next = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_value(current, "nested", next);
        xpc_release(next);
        current = next;
    }
    xpc_dictionary_set_value(msg, "payload", inner);
    xpc_release(inner);
}
static void fuzz_empty_keys(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", 7);
    xpc_dictionary_set_string(msg, "", "empty_key");
    xpc_dictionary_set_string(msg, MRXPC_MESSAGE_ID_KEY, "");
}
static void fuzz_fmtstr(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", 61);
    xpc_dictionary_set_string(msg, MRXPC_NOTIFICATION_NAME_KEY, "%s%s%s%s%s%s%s%s%n");
}
static void fuzz_cmd_maxint(xpc_object_t msg) {
    xpc_dictionary_set_int64(msg, "messageType", 50);
    xpc_dictionary_set_int64(msg, MRXPC_COMMAND_KEY, 0x7FFFFFFFFFFFFFFF);
}

typedef struct {
    const char *name;
    void (*build)(xpc_object_t msg);
} FuzzCase;

static FuzzCase fuzz_cases[] = {
    {"negative messageType", fuzz_negative_msgtype},
    {"huge messageType", fuzz_huge_msgtype},
    {"messageType as string", fuzz_string_msgtype},
    {"messageType=0 + null message_id", fuzz_null_msgid},
    {"volume as string", fuzz_vol_string},
    {"volume = NaN", fuzz_vol_nan},
    {"volume = -999", fuzz_vol_neg},
    {"volume = +infinity", fuzz_vol_inf},
    {"oversized data payload (64KB)", fuzz_big_data_64k},
    {"oversized data payload (1MB)", fuzz_big_data_1m},
    {"deeply nested dict", fuzz_deep_nest},
    {"empty string keys", fuzz_empty_keys},
    {"format string in notification name", fuzz_fmtstr},
    {"command with INT64_MAX options", fuzz_cmd_maxint},
    {NULL, NULL}
};

#define FUZZ_CASE_COUNT 14

void test_malformed_messages(const char *service_name) {
    log_result("\n=== Testing malformed messages on %s ===\n", service_name);

    xpc_connection_t conn = connect_to_service(service_name);
    int crash_count = 0;

    for (int i = 0; fuzz_cases[i].name != NULL; i++) {
        xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
        fuzz_cases[i].build(msg);

        log_result("\n  [FUZZ] %s ... ", fuzz_cases[i].name);

        xpc_object_t reply = send_with_timeout(conn, msg, 2.0);

        if (reply == NULL) {
            log_result("TIMEOUT\n");
        } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
            if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                crash_count++;
                log_result("** INTERRUPTED (possible crash!) **\n");
                record_result(i, fuzz_cases[i].name, "CRASH_CANDIDATE", service_name);
                xpc_connection_cancel(conn);
                xpc_release(conn);
                usleep(500000);  // wait for daemon restart
                conn = connect_to_service(service_name);
            } else {
                log_result("ERROR\n");
            }
        } else {
            const char *desc = xpc_copy_description(reply);
            log_result("REPLY: %.100s%s\n", desc, strlen(desc) > 100 ? "..." : "");
            free((void*)desc);
            xpc_release(reply);
        }

        xpc_release(msg);
        usleep(100000);
    }

    log_result("\n  Fuzz summary: %d potential crashes out of %d test cases\n",
        crash_count, FUZZ_CASE_COUNT);

    xpc_connection_cancel(conn);
    xpc_release(conn);
}

// ============================================================================
// Test: NSXPCConnection with protocol interface
// ============================================================================

void test_nsxpc_connection(void) {
    log_result("\n=== Testing NSXPCConnection to mediaremoted ===\n");

    // Try NSXPCConnection to com.apple.mediaremoted.xpc
    @autoreleasepool {
        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:@"com.apple.mediaremoted.xpc"
            options:0];

        // Don't set remoteObjectInterface - just see if we can connect
        conn.invalidationHandler = ^{
            log_result("  [NSXPCConnection] mediaremoted.xpc: invalidated\n");
        };
        conn.interruptionHandler = ^{
            log_result("  [NSXPCConnection] mediaremoted.xpc: interrupted\n");
        };

        [conn resume];
        log_result("  [NSXPCConnection] mediaremoted.xpc: connected (PID: %d)\n",
            conn.processIdentifier);

        // Try to get remote object proxy (will fail without protocol, but tests auth)
        id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
            log_result("  [NSXPCConnection] Remote proxy error: %s\n",
                error.localizedDescription.UTF8String);
        }];
        log_result("  [NSXPCConnection] Got proxy object: %p\n", proxy);

        usleep(500000);
        [conn invalidate];
    }

    // Try NSXPCConnection to com.apple.mediacontrol.xpc
    @autoreleasepool {
        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:@"com.apple.mediacontrol.xpc"
            options:0];

        conn.invalidationHandler = ^{
            log_result("  [NSXPCConnection] mediacontrol.xpc: invalidated\n");
        };
        conn.interruptionHandler = ^{
            log_result("  [NSXPCConnection] mediacontrol.xpc: interrupted\n");
        };

        [conn resume];
        log_result("  [NSXPCConnection] mediacontrol.xpc: connected (PID: %d)\n",
            conn.processIdentifier);

        usleep(500000);
        [conn invalidate];
    }
}

// ============================================================================
// Main
// ============================================================================

int main(int argc, char *argv[]) {
    @autoreleasepool {
        BOOL do_fuzz = NO;
        BOOL do_brute = NO;

        for (int i = 1; i < argc; i++) {
            if (strcmp(argv[i], "--fuzz") == 0) do_fuzz = YES;
            if (strcmp(argv[i], "--brute") == 0) do_brute = YES;
            if (strcmp(argv[i], "--all") == 0) { do_fuzz = YES; do_brute = YES; }
        }

        // Open log file
        log_file = fopen("/Users/dmaynor/code/apple-vuln-research/artifacts/mediaremote-probe/probe_results.log", "w");

        log_result("================================================================\n");
        log_result("mediaremoted XPC Probe Tool\n");
        log_result("Date: %s\n", [[[NSDate date] description] UTF8String]);
        log_result("PID: %d  UID: %d  EUID: %d\n", getpid(), getuid(), geteuid());
        log_result("================================================================\n");

        // Phase 1: Basic connectivity
        test_connectivity("com.apple.mediaremoted.xpc");
        test_connectivity("com.apple.mediacontrol.xpc");

        // Phase 2: NSXPCConnection test
        test_nsxpc_connection();

        // Phase 3: Known message type scan
        scan_message_types("com.apple.mediaremoted.xpc");
        scan_message_types("com.apple.mediacontrol.xpc");

        // Phase 4: Info leak testing
        test_info_leaks("com.apple.mediaremoted.xpc");

        // Phase 5: Control action testing
        test_control_actions("com.apple.mediaremoted.xpc");

        // Phase 6: Brute force scan (optional)
        if (do_brute) {
            brute_scan_message_types("com.apple.mediaremoted.xpc");
            brute_scan_message_types("com.apple.mediacontrol.xpc");
        }

        // Phase 7: Fuzz testing (optional)
        if (do_fuzz) {
            test_malformed_messages("com.apple.mediaremoted.xpc");
            test_malformed_messages("com.apple.mediacontrol.xpc");
        }

        // Summary
        log_result("\n================================================================\n");
        log_result("SUMMARY\n");
        log_result("================================================================\n");
        log_result("Total recorded results: %d\n\n", result_count);

        int replies = 0, interrupts = 0, crashes = 0;
        for (int i = 0; i < result_count; i++) {
            if (strcmp(results[i].result, "REPLY") == 0) replies++;
            if (strcmp(results[i].result, "INTERRUPTED") == 0) interrupts++;
            if (strcmp(results[i].result, "CRASH_CANDIDATE") == 0) crashes++;
        }

        log_result("Messages with REPLY: %d\n", replies);
        log_result("Messages INTERRUPTED: %d\n", interrupts);
        log_result("Potential crashes: %d\n", crashes);

        log_result("\nDetailed results:\n");
        for (int i = 0; i < result_count; i++) {
            log_result("  [%3d] %-40s %-12s %s\n",
                results[i].msg_type,
                results[i].name,
                results[i].result,
                results[i].detail);
        }

        if (log_file) {
            fclose(log_file);
            log_result("\nResults saved to artifacts/mediaremote-probe/probe_results.log\n");
        }

        return 0;
    }
}
