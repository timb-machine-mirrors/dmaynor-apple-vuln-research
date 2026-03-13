# Sudo Deep Probe Findings - MacBook Air M5 (T8142)
## Date: 2026-03-12

Raw data: `artifacts/air-m5/sudo-probing/`

---

## 1. DART (Device Address Resolution Table) Configuration

**Total DARTs found: 29** (all compatible with `dart,t8110`)

### DART Inventory with Options

| DART | dart-options | Bypass SIDs | Notable |
|------|-------------|-------------|---------|
| dart-acio0 | 0x37 | sat-dtf-apf-bypass-2 | Thunderbolt I/O, 24 SIDs |
| dart-acio1 | 0x37 | sat-dtf-apf-bypass-2 | Thunderbolt I/O, 24 SIDs |
| dart-ane | 0x07 | bypass-10 | Neural Engine, has exclave-sid |
| dart-aop | 0x37 | - | Always-On Processor |
| dart-apcie0 | 0x07 | bypass-16, bypass-18 | PCIe, bypass SIDs present |
| dart-apciec0 | - | - | PCIe controller, 256 SIDs |
| dart-apciec1 | - | - | PCIe controller, 256 SIDs |
| dart-apr | - | - | Audio processor |
| dart-avd | - | - | Video decoder |
| dart-ave | - | - | Video encoder |
| dart-dcp | 0x65 | - | Display coprocessor |
| dart-dcpext0 | - | - | External display |
| dart-dcpext1 | - | - | External display |
| dart-disp0 | 0x65 | - | Display |
| dart-disp0-isoc | - | - | Display isochronous |
| dart-dispext0 | - | - | External display |
| dart-dispext0-isoc | - | - | External disp isoc |
| dart-dispext1 | - | - | External display |
| dart-dispext1-isoc | - | - | External disp isoc |
| dart-isp | 0x25 | allow-apf-sid-remap | Image Signal Proc, exclave-sid |
| dart-jpeg | - | - | JPEG encoder/decoder |
| dart-mtp | - | - | Multi-touch processor |
| dart-pmp | 0x65 | sid-mcw=0x0d | Power management |
| dart-scaler | - | - | Scaler engine |
| dart-scdc | - | - | SCDC |
| dart-sep | 0x25 | - | Secure Enclave, exclave-sid |
| dart-sio | - | - | Serial I/O |
| dart-usb0 | - | - | USB, SIDs 0x01/0x0e |
| dart-usb1 | - | - | USB, SIDs 0x01/0x0e |

### dart-options Decoded (little-endian u32)
- **0x37**: Full translation with bypass capability
- **0x07**: Standard translation
- **0x65**: Locked/firmware-managed DART
- **0x25**: Firmware-managed with restrictions
- **0x27**: Hybrid mode

### Security-Relevant DART Findings
- **dart-apcie0** has `bypass-16` and `bypass-18` -- bypass SIDs allow DMA without DART translation
- **dart-ane** has `bypass-10` -- Neural Engine bypass SID
- **dart-isp** has `allow-apf-sid-remap` -- allows SID remapping, potential attack surface
- **dart-ane** and **dart-isp** have `exclave-sid` entries -- Exclave-accessible SIDs for secure processing
- **dart-sep** has `exclave-sid` -- SEP can map through DART to exclave memory
- All DARTs use `page-size` = 0x4000 (16KB pages), matching ARM64 kernel page size

---

## 2. Kernel Zone Allocation (zprint)

### Critical IOKit Zones

| Zone | Elem Size | Current | In-Use | Alloc Size |
|------|-----------|---------|--------|------------|
| iokit.IOSurface | 992 B | 726 | 436 | 32KB |
| ipc.ports | 144 B | 55,637 | 51,620 | 16KB |
| ipc.kmsgs | 256 B | 3,392 | 2,236 | 16KB |

**IOSurface zone**: 992 bytes per element, 726 max elements. This is a key target -- IOSurface objects are kernel allocations reachable from userspace via IOSurfaceRootUserClient.

### kalloc Zone Layout (data.kalloc.*)

| Size | Current Alloc | Max Elements | In-Use | Notes |
|------|--------------|-------------|--------|-------|
| 16 | 1072K | 68,608 | 42,538 | Heavily used (locks) |
| 32 | 16K | 512 | 23 | |
| 48 | 16K | 341 | 24 | |
| 64 | 16K | 256 | 0 | Empty |
| 96 | 208K | 2,218 | 1,962 | |
| 128 | 1248K | 9,984 | 9,740 | Near capacity |
| 192 | 16K | 85 | 60 | |
| 256 | 16K | 64 | 6 | |
| 384 | 64K | 170 | 98 | |
| 512 | 32K | 64 | 44 | |
| 768 | 16K | 21 | 0 | |
| 1024 | 224K | 224 | 7 | |
| 6144 | 48K | 8 | 1 | |
| 8192 | 16K | 2 | 0 | |

**Key observation**: `data.kalloc.128` is at 97.6% utilization (9,740/9,984). Zone pressure here could be interesting for heap shaping.

### Notable Type-Specific Zones
- `kalloc.type.var7[IOBMD_control]` -- 2336K dedicated to IOBufferMemoryDescriptor control structures
- `kalloc.type5.512[site.struct coalition]` -- 574K for coalitions

---

## 3. Memory Pressure / Jetsam Configuration

```
kern.memorystatus_level: 90                          (90% free)
kern.memorystatus_purge_on_warning: 2
kern.memorystatus_purge_on_urgent: 5
kern.memorystatus_purge_on_critical: 8
kern.memorystatus.kill_on_sustained_pressure_window_s: 600
kern.memorystatus.kill_on_sustained_pressure_delay_ms: 500
```

Memory level at 90% -- plenty of headroom. Jetsam is configured with 600s window for sustained pressure kills.

---

## 4. UserClient Attack Surface

### Top UserClient Classes (by instance count)

| UserClient Class | Instances | Attack Surface |
|-----------------|-----------|----------------|
| IOHIDEventServiceUserClient | 139 | HID event delivery |
| IODARTMapperClient | 109 | DART mapping control |
| IODARTClient | 29 | Direct DART access |
| IOHIDLibUserClient | 17 | HID device access |
| AppleSPUUserClient | 15 | Signal Processing Unit |
| RTBuddyUserClient | 14 | RTKit firmware interface |
| AppleARMSPMIDeviceUserClient | 8 | Power management bus |
| AppleARMIICUserClient | 8 | I2C bus |
| IOUSBDeviceInterfaceUserClient | 8 | USB device access |

### High-Value Targets for Research
- **IODARTMapperClient** (109 instances) -- direct mapper control, could influence DMA mappings
- **IODARTClient** (29 instances) -- DART configuration interface
- **RTBuddyUserClient** (14 instances) -- RTKit coprocessor firmware communication
- **AppleSEPUserClient** -- Secure Enclave interface
- **AppleKeyStoreUserClient** / **AppleKeyStoreTestUserClient** -- Key management
- **AppleImage4UserClient** -- Secure boot chain
- **AppleMobileFileIntegrityUserClient** -- AMFI policy
- **IOAESAcceleratorUserClient** -- Hardware crypto
- **EndpointSecurityDriverClient** -- ES subsystem

---

## 5. MTE (Memory Tagging Extension) Status

**MTE4 is ACTIVE and CONFIRMED:**
```
hw.optional.arm.FEAT_MTE: 1
hw.optional.arm.FEAT_MTE2: 1
hw.optional.arm.FEAT_MTE3: 0       (MTE3 NOT present)
hw.optional.arm.FEAT_MTE4: 1       (MTE4 present - Apple extension)
hw.optional.arm.FEAT_MTE_ASYNC: 0
hw.optional.arm.FEAT_MTE_STORE_ONLY: 1
hw.optional.arm.FEAT_MTE_CANONICAL_TAGS: 1
hw.optional.arm.FEAT_MTE_NO_ADDRESS_TAGS: 1
```

### MTE Runtime Statistics
- **Tagged pages**: 150,963 (active MTE-tagged memory pages)
- **Tag storage reserved**: 100 pages
- **Tag storage activations**: 7,688
- **Tag storage deactivations**: 2,380
- **Fragmentation**: 99% (tag storage is highly fragmented)
- **Compress pages**: 539 in compressor with 58,752 bytes overhead
- **Cell states**: 5,308 active, 3,925 disabled, 39,894 claimed

### MTE Analysis
- MTE_STORE_ONLY=1 means tags are checked on stores but NOT loads -- this is a significant limitation. Read-based exploitation (info leaks via tagged pointers) won't trigger faults.
- MTE_NO_ADDRESS_TAGS=1 means the system does not use address-embedded tags (uses separate tag storage instead).
- MTE3 is absent, MTE4 is present -- Apple's custom MTE4 extension for kernel heap hardening.
- High fragmentation (99%) could impact MTE coverage under memory pressure.

---

## 6. Loaded Kernel Extensions (254 kexts)

### Security-Critical Kexts

| Kext | Version | Notes |
|------|---------|-------|
| com.apple.security.sandbox | 300.0 | Sandbox MAC policy |
| com.apple.driver.AppleMobileFileIntegrity | 1.0.5 | AMFI code signing |
| com.apple.security.AppleImage4 | 7.0.0 | Secure boot |
| com.apple.driver.AppleSEPManager | 1.0.1 | Secure Enclave |
| com.apple.driver.AppleSEPKeyStore | 2 | SEP key storage |
| com.apple.iokit.IOSurface | 393.3.2 | Surface management |
| com.apple.AGXG17G | 345.20.4 | GPU driver (G17G) |
| com.apple.AGXFirmwareKextRTBuddy64 | 345.20.4 | GPU firmware |
| com.apple.driver.AppleSPU | 1 | Signal Processing Unit |

**GPU is AGXG17G** -- Apple G17G GPU (M5 generation). Driver version 345.20.4.

---

## 7. Security Parameters

### Kernel Security
```
kern.securelevel: 0                    (No BSD securelevel enforcement)
kern.secure_kernel: 0                  (Not hardened kernel mode)
hw.features.allows_security_research: 0  (NOT a Security Research Device)
```

### AMFI Configuration
```
security.mac.amfi.developer_mode_status: 1     (Developer mode ON)
security.mac.amfi.developer_mode_resolved: 1
security.mac.amfi.launch_constraints_enforced: 1
security.mac.amfi.hsp_enable: 1               (Hardware Security Policy)
security.mac.amfi.forced_cs_kill: 1            (Kill on code signing violation)
security.mac.amfi.unsigned_code_policy: 1
security.mac.amfi.platform_policy: 1
security.mac.amfi.allow_only_platform_code: 0  (Third-party code allowed)
```

### MAC Enforcement (ALL enabled)
```
security.mac.device_enforce: 1
security.mac.pipe_enforce: 1
security.mac.proc_enforce: 1
security.mac.socket_enforce: 1
security.mac.system_enforce: 1
security.mac.vm_enforce: 1
security.mac.vnode_enforce: 1
```

### Code Signing
```
security.codesigning.monitor: 2           (AppleMonitor active)
security.codesigning.trustcaches.num_static: 2
security.codesigning.trustcaches.num_loadable: 2
```

### Lockdown Mode & Gatekeeper
```
security.mac.lockdown_mode_state: 0        (Lockdown mode OFF)
security.mac.asp.policy.gatekeeper_enabled: 1
security.mac.asp.policy.strict_sip: 0     (Standard SIP, not strict)
```

---

## 8. DTrace Availability

DTrace is available but **severely limited by SIP**:
- 1,209 total probes available
- `io:::` provider is **blocked** (no kernel I/O tracing)
- Available providers: profile (tick/profile), NSAppNap, CFRunLoop, objc_runtime, cache, NSXPCConnection, codesign, AudioConverter, NSProgress, CFNetworkDTrace
- Userspace-only probing is possible; kernel probes require SIP disable

---

## Key Findings for Vulnerability Research

1. **DART bypass SIDs exist** on dart-apcie0 (bypass-16, bypass-18) and dart-ane (bypass-10). These allow untranslated DMA -- if a coprocessor can be made to use a bypass SID, it gets raw physical memory access.

2. **dart-isp has `allow-apf-sid-remap`** -- the ISP can remap its SIDs, which is unusual and could enable DART bypass if the ISP firmware is compromised.

3. **MTE is store-only** (MTE_STORE_ONLY=1) -- loads are NOT checked. This means:
   - Use-after-free reads won't trigger MTE faults
   - Info leak primitives remain viable even with MTE4
   - Only write-based exploitation triggers tag check

4. **kalloc.128 zone at 97.6% capacity** -- potential for zone pressure/exhaustion attacks on this size class.

5. **IODARTMapperClient (109 instances)** is the most common non-HID UserClient -- direct DART mapping manipulation from userspace deserves investigation.

6. **Developer mode is ON but this is NOT a Security Research Device** -- standard protections apply, no research exceptions.

7. **kern.securelevel=0** -- BSD securelevel is not enforced (normal for macOS).

8. **IOSurface zone uses 992-byte elements** -- falls in the kalloc.1024 bucket for cross-zone spray potential.
