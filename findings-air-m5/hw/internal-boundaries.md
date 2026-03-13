# Internal Security Boundaries - MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Device:** MacBook Air (Mac17,3), Apple M5, 10 cores (4S+6E), 24 GB
**Firmware:** 13822.81.10
**Provisioning UDID:** 00008142-001930140EC2401C

---

## 1. Secure Enclave Processor (SEP)

**Controller:** AppleASCWrapV6SEP (1 instance)
**Manager:** AppleSEPManager
**Shared Memory Channel:** AppleSEPSharedMemoryChannel (1 instance)

### SEP Endpoints (12 unique)

| Endpoint       | Function                          |
|----------------|-----------------------------------|
| sep-endpoint,cntl | Control endpoint                 |
| sep-endpoint,hdcp | HDCP key management              |
| sep-endpoint,hibe | Hibernation / sealed keys        |
| sep-endpoint,pnon | Persona / nonce                  |
| sep-endpoint,sbio | Secure biometrics (Touch ID)     |
| sep-endpoint,scrd | Secure credential storage        |
| sep-endpoint,skdl | Secure key deletion              |
| sep-endpoint,sks  | Secure key store                 |
| sep-endpoint,sse  | Secure storage engine            |
| sep-endpoint,stac | Secure token / attestation       |
| sep-endpoint,xarm | XART manager                     |
| sep-endpoint,xars | XART storage                     |

**SEP Services:** AppleSEPXARTService (2), AppleSEPHDCPManager (1), AppleSEPKeyStore (1)
**Total SEP device tree references:** 30

---

## 2. DART / IOMMU

**Total DART instances (device tree):** 29
**DART compatible string:** `dart,t8110`

> **Comparison to Neo (T8110):** Neo had 21 DARTs. The M5 has **29 DARTs (+8)**, a significant increase in IOMMU-isolated domains. The compatible string remains `dart,t8110`, indicating the same DART IP block generation but with more instances covering additional bus masters.

### Exclave-Specific DART Mappers (6)

| Mapper                       | Domain             |
|------------------------------|--------------------|
| mapper-exclave-aop           | AOP exclave        |
| mapper-sep-exclave           | SEP exclave        |
| mapper-isp-epipe0-exclave    | ISP exclave pipe 0 |
| mapper-isp-epipe1-exclave    | ISP exclave pipe 1 |
| mapper-isp-piodma0-exclave   | ISP PIO DMA 0      |
| mapper-isp-piodma1-exclave   | ISP PIO DMA 1      |

---

## 3. MMIO Regions

**Total device tree register entries:** 306

> **Comparison to Neo:** Neo had 426 MMIO regions. The M5 reports **306 regions**. This likely reflects the Air's reduced peripheral set (no ProMotion display, fewer Thunderbolt controllers) rather than a security regression. The Air is a single-die design vs. potential multi-die configurations.

---

## 4. Inter-Processor Communication (IPC)

### ASCWrap v6 Coprocessors (13 total: 12 AppleASCWrapV6 + 1 AppleASCWrapV6SEP)

> **Comparison to Neo:** Neo had 12 ASCWrapV6 coprocessors. M5 has **13 (12 + 1 SEP-specific)**, matching Neo's count plus a dedicated SEP wrapper.

### RTBuddy Firmware Managers (14 named instances)

| Coprocessor   | Role                                    |
|---------------|-----------------------------------------|
| RTBuddy(SMC)  | System Management Controller            |
| RTBuddy(SIO)  | Serial I/O                              |
| RTBuddy(PMP)  | Power Management Processor              |
| RTBuddy(MTP)  | Multi-Touch Processor                   |
| RTBuddy(GFX)  | GPU firmware primary                    |
| RTBuddy(GFX1) | GPU firmware secondary                  |
| RTBuddy(DCP)  | Display Coprocessor (internal)          |
| RTBuddy(DCPEXT0) | Display Coprocessor External 0       |
| RTBuddy(DCPEXT1) | Display Coprocessor External 1       |
| RTBuddy(AOP)  | Always-On Processor                     |
| RTBuddy(AOP2) | Always-On Processor secondary           |
| RTBuddy(ANS2) | Apple NVMe Storage v2                   |
| RTBuddy(ACIO0) | Apple Common I/O 0 (Thunderbolt/USB4)  |
| RTBuddy(ACIO1) | Apple Common I/O 1 (Thunderbolt/USB4)  |

### RTBuddy Endpoint Counts

- **RTBuddyEndpointService instances:** 69
- **RTBuddyService instances:** 14 (one per coprocessor)
- **DCP Endpoints (DCPEndpointV2):** 39
- **AGXFirmwareKextG17RTBuddy:** 2

> **Comparison to Neo:** Neo had 51 RTBuddy endpoints. M5 has **69 endpoints (+18)**. New coprocessors vs Neo: **AOP2** (second always-on processor), **GFX1** (second GPU firmware instance), **DCPEXT1** (second external display coprocessor). The GFX1 presence suggests the M5 GPU has a dual-firmware architecture.

---

## 5. Shared Memory / Buffer Surfaces

| Class                        | Count |
|------------------------------|-------|
| IOSurfaceRoot                | 1     |
| IOSurfaceRootUserClient      | 39    |
| AppleSEPSharedMemoryChannel  | 1     |
| AFKFirmwareService           | 2     |

> IOSurface remains the primary cross-process shared memory mechanism. 39 active user clients at time of enumeration.

---

## 6. Exclave / Conclave Domains

### Exclave Services (11 identified)

| Service                                      | Domain        |
|----------------------------------------------|---------------|
| com.apple.service.SecureRTBuddyAOP           | AOP-EXCLAVE   |
| com.apple.service.ExclaveSEPManager          | SEP-EXCLAVE   |
| com.apple.service.ANEExclave                 | ANE (Neural)  |
| com.apple.service.ISPEngine                  | ISP (Camera)  |
| com.apple.service.AudioDriver                | Audio         |
| com.apple.service.AudioDriverVT              | Audio VT      |
| com.apple.service.AudioSharedDARTMapper      | Audio DART    |
| com.apple.service.HPMicAudioDriver           | HP Mic Audio  |
| com.apple.service.EXBrightPILCore            | Brightness    |
| com.apple.service.HelloDrivers               | Hello/FaceID  |
| com.apple.service.AudioDriverLPMic           | LP Mic Audio  |

### Exclave Proxy Classes

- **IOExclaveProxy:** 1 (generic proxy)
- **ExclaveSEPManagerProxy:** 1 (SEP exclave bridge)
- **SecureRTBuddyProxy(AOP-EXCLAVE):** 1
- **SecureRTBuddyIOReporting(AOP-EXCLAVE):** 1

### Device Tree Exclave Compatible Strings

| Compatible String             | Count |
|-------------------------------|-------|
| iop,exclave-sep-manager       | 1     |
| isp,isp-exclave-proxy         | 1     |
| ane,t8132exclave              | 1     |
| exclaves-test                 | 1     |

> **Comparison to Neo:** Neo had 3 exclave mailboxes. M5 has **11 distinct exclave services** with dedicated DART mappers, a major expansion. New exclave domains not present on Neo include: **AudioDriverVT**, **AudioDriverLPMic**, **HPMicAudioDriver**, **AudioSharedDARTMapper**, **EXBrightPILCore**, **HelloDrivers**, and **ISPEngine** (2 instances). The exclave architecture has significantly matured -- audio, camera (ISP), neural engine (ANE), and biometric (Hello) subsystems now run in isolated exclave domains with their own DART mappings.

---

## 7. GPU Shared Regions

| Class                           | Count |
|---------------------------------|-------|
| AGXAcceleratorG17G              | 1     |
| AGXFirmwareKextG17RTBuddy       | 2     |
| AGXArmFirmwareMapper            | 1     |

- **GPU Generation:** G17G (new -- Neo was G15/G16 era)
- **Metal Plugin:** AGXMetalA12
- **VRAM reported:** 16384 MB (shared unified memory)
- **Active GPU buffer descriptors:** ~1940+ IOGPUBufferMemoryDescriptor

> The G17G GPU accelerator is new to this generation. The dual RTBuddy firmware instances (GFX + GFX1) suggest a partitioned GPU firmware model with two independent firmware execution contexts, potentially for workload isolation.

---

## Summary: Key Differences from Neo (T8110)

| Metric                        | Neo (T8110) | Air M5 (T8142) | Delta    |
|-------------------------------|-------------|-----------------|----------|
| DART instances                | 21          | 29              | +8       |
| ASCWrap v6 coprocessors       | 12          | 13              | +1 (SEP) |
| RTBuddy endpoints             | 51          | 69              | +18      |
| MMIO regions                  | 426         | 306             | -120     |
| Exclave mailboxes/services    | 3           | 11              | +8       |
| SEP endpoints                 | --          | 12              | --       |
| Named RTBuddy coprocessors    | --          | 14              | --       |

### New Security Boundaries on M5

1. **Expanded exclave architecture:** 11 exclave services vs 3 on Neo. Audio, ISP, ANE, and biometric subsystems now isolated in exclave domains with dedicated DART mappers.
2. **Dual GPU firmware (GFX/GFX1):** New G17G GPU runs two independent firmware contexts, potentially enabling GPU workload isolation.
3. **AOP2 coprocessor:** Second always-on processor, possibly for expanded ambient sensing with exclave isolation.
4. **6 exclave-specific DART mappers:** ISP alone has 4 dedicated exclave DART mappers (2 epipe + 2 piodma), indicating fine-grained DMA isolation for camera data.
5. **HelloDrivers exclave service:** Biometric processing (Face ID / camera-based authentication) now runs in an exclave domain, adding a hardware trust boundary around authentication.
6. **EXBrightPILCore exclave:** Display brightness pipeline moved to exclave, isolating ambient light sensor processing.

### Attack Surface Notes

- The exclave expansion significantly reduces the kernel's role as a trust intermediary for sensitive subsystems. Compromising the kernel no longer grants direct access to ISP, ANE, or audio data streams.
- The 6 exclave DART mappers for ISP are a notable hardening target -- each represents a DMA boundary that must be validated.
- The dual GPU firmware model (GFX/GFX1) is new and under-researched; the AGXFirmwareKextG17RTBuddy interface is a potential research target.
- SEP endpoint `sep-endpoint,scrd` (secure credential) and `sep-endpoint,sse` (secure storage engine) warrant investigation for credential extraction resistance.
