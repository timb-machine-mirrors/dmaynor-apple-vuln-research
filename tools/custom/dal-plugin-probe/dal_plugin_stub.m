// ============================================================================
// Minimal CoreMediaIO DAL Plugin Stub
// Tests whether macOS 26 Tahoe still loads legacy DAL plugins from the
// user-writable ~/Library/CoreMediaIO/Plug-Ins/DAL/ directory.
//
// Phase 22.1 — Legacy DAL Camera Plugin Injection
// Target: macOS 26 Tahoe on MacBook Neo (A18 Pro)
//
// This plugin does nothing except log that it was loaded. If the log message
// appears when any app enumerates cameras, macOS 26 still scans this path.
// ============================================================================

#include <CoreFoundation/CoreFoundation.h>
#include <CoreMediaIO/CMIOHardwarePlugIn.h>
#include <syslog.h>
#include <stdio.h>
#include <os/log.h>

// Write a marker file when loaded — detectable without log access
static void writeLoadMarker(const char *phase) {
    char path[512];
    snprintf(path, sizeof(path), "/tmp/.dal_plugin_loaded_%d", getpid());
    FILE *f = fopen(path, "w");
    if (f) {
        fprintf(f, "DAL plugin loaded: phase=%s pid=%d uid=%d\n", phase, getpid(), getuid());
        fclose(f);
    }
    // Also write to a known location
    f = fopen("/tmp/.dal_plugin_probe_result", "a");
    if (f) {
        time_t now = time(NULL);
        fprintf(f, "[%ld] %s: pid=%d uid=%d euid=%d\n", now, phase, getpid(), getuid(), geteuid());
        fclose(f);
    }
}

// === CMIOHardwarePlugIn Interface Implementation ===

static HRESULT dal_QueryInterface(void *self, REFIID iid, LPVOID *ppv) {
    syslog(LOG_WARNING, "DAL_PROBE: QueryInterface called");
    writeLoadMarker("QueryInterface");
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG dal_AddRef(void *self) {
    syslog(LOG_WARNING, "DAL_PROBE: AddRef called");
    return 1;
}

static ULONG dal_Release(void *self) {
    syslog(LOG_WARNING, "DAL_PROBE: Release called");
    return 1;
}

static OSStatus dal_Initialize(CMIOHardwarePlugInRef self) {
    syslog(LOG_WARNING, "DAL_PROBE: Initialize called - PLUGIN LOADED BY CMIO!");
    writeLoadMarker("Initialize");
    os_log(OS_LOG_DEFAULT, "DAL_PROBE: Initialize - legacy plugin loaded from user dir");
    return kCMIOHardwareNoError;
}

static OSStatus dal_InitializeWithObjectID(CMIOHardwarePlugInRef self,
                                            CMIOObjectID objectID) {
    syslog(LOG_WARNING, "DAL_PROBE: InitializeWithObjectID called - objectID=%u", objectID);
    writeLoadMarker("InitializeWithObjectID");
    return kCMIOHardwareNoError;
}

static OSStatus dal_Teardown(CMIOHardwarePlugInRef self) {
    syslog(LOG_WARNING, "DAL_PROBE: Teardown called");
    writeLoadMarker("Teardown");
    return kCMIOHardwareNoError;
}

// Stub implementations for required interface methods
static void dal_ObjectShow(CMIOHardwarePlugInRef self, CMIOObjectID obj) {}

static Boolean dal_ObjectHasProperty(CMIOHardwarePlugInRef self,
                                      CMIOObjectID obj,
                                      const CMIOObjectPropertyAddress *addr) {
    return false;
}

static OSStatus dal_ObjectIsPropertySettable(CMIOHardwarePlugInRef self,
                                              CMIOObjectID obj,
                                              const CMIOObjectPropertyAddress *addr,
                                              Boolean *isSettable) {
    *isSettable = false;
    return kCMIOHardwareNoError;
}

static OSStatus dal_ObjectGetPropertyDataSize(CMIOHardwarePlugInRef self,
                                               CMIOObjectID obj,
                                               const CMIOObjectPropertyAddress *addr,
                                               UInt32 qualDataSize,
                                               const void *qualData,
                                               UInt32 *dataSize) {
    *dataSize = 0;
    return kCMIOHardwareUnknownPropertyError;
}

static OSStatus dal_ObjectGetPropertyData(CMIOHardwarePlugInRef self,
                                           CMIOObjectID obj,
                                           const CMIOObjectPropertyAddress *addr,
                                           UInt32 qualDataSize,
                                           const void *qualData,
                                           UInt32 dataSize,
                                           UInt32 *dataUsed,
                                           void *data) {
    *dataUsed = 0;
    return kCMIOHardwareUnknownPropertyError;
}

static OSStatus dal_ObjectSetPropertyData(CMIOHardwarePlugInRef self,
                                           CMIOObjectID obj,
                                           const CMIOObjectPropertyAddress *addr,
                                           UInt32 qualDataSize,
                                           const void *qualData,
                                           UInt32 dataSize,
                                           const void *data) {
    return kCMIOHardwareUnknownPropertyError;
}

static OSStatus dal_DeviceSuspend(CMIOHardwarePlugInRef self, CMIODeviceID dev) {
    return kCMIOHardwareNoError;
}

static OSStatus dal_DeviceResume(CMIOHardwarePlugInRef self, CMIODeviceID dev) {
    return kCMIOHardwareNoError;
}

static OSStatus dal_DeviceStartStream(CMIOHardwarePlugInRef self,
                                       CMIODeviceID dev,
                                       CMIOStreamID stream) {
    return kCMIOHardwareNoError;
}

static OSStatus dal_DeviceStopStream(CMIOHardwarePlugInRef self,
                                      CMIODeviceID dev,
                                      CMIOStreamID stream) {
    return kCMIOHardwareNoError;
}

static OSStatus dal_DeviceProcessAVCCommand(CMIOHardwarePlugInRef self,
                                             CMIODeviceID dev,
                                             CMIODeviceAVCCommand *cmd) {
    return kCMIOHardwareUnknownPropertyError;
}

static OSStatus dal_DeviceProcessRS422Command(CMIOHardwarePlugInRef self,
                                               CMIODeviceID dev,
                                               CMIODeviceRS422Command *cmd) {
    return kCMIOHardwareUnknownPropertyError;
}

static OSStatus dal_StreamCopyBufferQueue(CMIOHardwarePlugInRef self,
                                           CMIOStreamID stream,
                                           CMIODeviceStreamQueueAlteredProc queueAlteredProc,
                                           void *queueAlteredRefCon,
                                           CMSimpleQueueRef *queue) {
    *queue = NULL;
    return kCMIOHardwareNoError;
}

static OSStatus dal_StreamDeckPlay(CMIOHardwarePlugInRef self, CMIOStreamID stream) {
    return kCMIOHardwareNoError;
}

static OSStatus dal_StreamDeckStop(CMIOHardwarePlugInRef self, CMIOStreamID stream) {
    return kCMIOHardwareNoError;
}

static OSStatus dal_StreamDeckJog(CMIOHardwarePlugInRef self, CMIOStreamID stream,
                                   SInt32 speed) {
    return kCMIOHardwareNoError;
}

static OSStatus dal_StreamDeckCueTo(CMIOHardwarePlugInRef self, CMIOStreamID stream,
                                     Float64 frameno, Boolean play) {
    return kCMIOHardwareNoError;
}

// The actual vtable
static CMIOHardwarePlugInInterface gPluginInterface = {
    // IUnknown
    NULL, // _reserved
    dal_QueryInterface,
    dal_AddRef,
    dal_Release,
    // CMIOHardwarePlugIn
    dal_Initialize,
    dal_InitializeWithObjectID,
    dal_Teardown,
    dal_ObjectShow,
    dal_ObjectHasProperty,
    dal_ObjectIsPropertySettable,
    dal_ObjectGetPropertyDataSize,
    dal_ObjectGetPropertyData,
    dal_ObjectSetPropertyData,
    dal_DeviceSuspend,
    dal_DeviceResume,
    dal_DeviceStartStream,
    dal_DeviceStopStream,
    dal_DeviceProcessAVCCommand,
    dal_DeviceProcessRS422Command,
    dal_StreamCopyBufferQueue,
    dal_StreamDeckPlay,
    dal_StreamDeckStop,
    dal_StreamDeckJog,
    dal_StreamDeckCueTo,
};

static CMIOHardwarePlugInInterface *gPluginInterfacePtr = &gPluginInterface;

// CFPlugIn factory function — this is what CMIO calls to instantiate the plugin
void *ResearchProbeDALPluginFactory(CFAllocatorRef allocator, CFUUIDRef typeUUID) {
    syslog(LOG_WARNING, "DAL_PROBE: Factory function called! Plugin is being loaded.");
    writeLoadMarker("Factory");

    CFUUIDRef cmioDALPluginType = CFUUIDCreateFromString(NULL,
        CFSTR("757D0974-A498-11D8-9B3C-000A95AF9C6A")); // kCMIOHardwarePlugInTypeID

    if (CFEqual(typeUUID, cmioDALPluginType)) {
        syslog(LOG_WARNING, "DAL_PROBE: Type matches kCMIOHardwarePlugInTypeID — returning interface");
        writeLoadMarker("TypeMatch");
        CFRelease(cmioDALPluginType);
        return &gPluginInterfacePtr;
    }

    CFRelease(cmioDALPluginType);
    return NULL;
}
