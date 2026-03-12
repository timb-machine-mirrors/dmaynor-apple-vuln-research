# Inter-Processor Communication Channels — A18 Pro (t8140)

## Summary

The A18 Pro has **12 ASCWrap v6 firmware coprocessors**, **51 RTBuddy IPC endpoints**,
**3 Exclave secure mailboxes**, **30 Exclave service interfaces**, **58 AFK framework
endpoints**, and **2 DockChannel high-bandwidth pipes**. IPC between the AP (Application
Processor) and coprocessors uses a layered stack: ASCWrap mailbox → RTBuddy protocol →
named endpoints → AFK/SPU services. The Exclave subsystem adds a second, parallel IPC
path via SecureRTBuddyProxy for trusted communication with hardware-isolated services.

## IPC Architecture Layers

```
                     Userspace
                        │
              IOKit UserClient / Mach IPC
                        │
                    Kernel Kexts
                        │
        ┌───────────────┼───────────────┐
        │               │               │
   RTBuddy IPC     DockChannel      Exclave Mailbox
   (mailbox)      (high-bandwidth)  (SecureRTBuddyProxy)
        │               │               │
   Named Endpoints  MTP Transport   Exclave Services
   (AFK/SPU/DCP)                    (EDK + xnuproxy)
        │
   Coprocessor Firmware (RTKit OS)
```

## Firmware Coprocessors (12 ASCWrap v6 Instances)

All use `iop,ascwrap-v6` compatible (except SEP which uses `iop-sep,ascwrap-v6`):

| # | Coprocessor | Device | IOP Nub | Firmware | DART | Exclave Bridge |
|---|-------------|--------|---------|----------|------|----------------|
| 1 | AOP | aop@600000 | iop-aop-nub | t8140aop | dart-aop | aop-exclave-mailbox |
| 2 | AOP2 | aop2@1600000 | iop-aop2-nub | t8140aop | dart-aop | aop2-exclave-mailbox |
| 3 | PMP | pmp@F0E00000 | iop-pmp-nub | t8140pmp | dart-pmp | none |
| 4 | SEP | sep@72600000 | iop-sep-nub | (secure) | dart-sep | mapper-sep-exclave |
| 5 | SIO | sio@75E00000 | iop-sio-nub | — | dart-sio | none |
| 6 | ANS | ans@79600000 | iop-ans-nub | — | sart-ans | none |
| 7 | SMC | smc@FC600000 | iop-smc-nub | — | none | none |
| 8 | MTP | mtp@4600000 | iop-mtp-nub | — | dart-mtp | none |
| 9 | DCP | dcp@2E00000 | iop-dcp-nub | — | dart-dcp | dcp-exclave-mailbox |
| 10 | DCPext | dcpext@6E00000 | iop-dcpext-nub | — | dart-dcpext0 | mapper-dcpext0-exclave |
| 11 | GFX ASC | gfx-asc@72600000 | iop-gfx-nub | — | (embedded) | none |
| 12 | GFX1 ASC | gfx1-asc@72E00000 | iop-gfx1-nub | — | (embedded) | none |

**Notable:** Dual AOP instances (AOP + AOP2) — both with Exclave bridges. Dual GPU ASCs
(GFX + GFX1) — likely compute + render split. SEP has dedicated ASCWrap subclass.

## RTBuddy IPC Endpoints (51 total)

RTBuddy is Apple's coprocessor IPC protocol running over ASCWrap mailboxes. Each
coprocessor exposes numbered endpoints that map to specific services:

### DCP (Display Co-Processor) — 16 endpoints
Endpoints: 1, 2, 3, 4, 5, 6, 9, 10, 11, 12, 13, 14, 15, 18, 19, 24
- EPs 1-6, 9-15, 18-19: DCPEndpointV2 → AFKEPInterfaceServiceKextV2 (display operations)
- EP 24: AppleDCPLinkServiceSoC (DisplayPort link management)
- All use AFK (Apple Firmware Kit) framework for structured message passing

### DCPEXT (External Display) — 16 endpoints
Endpoints: 1, 2, 3, 4, 5, 6, 9, 10, 11, 12, 13, 14, 15, 18, 19, 24
- Mirror of DCP endpoints for external display output
- Same AFK endpoint structure

### AOP (Always-On Processor) — 5 endpoints
Endpoints: 1, 2, 3, 4, 12
- EP 1: AppleSPU (Sensor Processing Unit) — main sensor data
- EP 2: AppleSPU — secondary sensor
- EP 3: AppleSPU — tertiary sensor
- EP 4: AppleSPU — primary with 460ms busy time (most active)
- EP 12: AppleSPU — sensor group 7

### ANS (NVMe/Storage) — 2 endpoints
Endpoints: 1, 2
- EP 1: Storage command queue
- EP 2: Storage completion queue

### SMC (System Management Controller) — 2 endpoints
Endpoints: 1, 2
- EP 1: SMC command interface (fan, thermal, power)
- EP 2: SMC event/notification

### GFX/GFX1 (GPU) — 2 endpoints each (4 total)
Endpoints: 1, 2 per ASC
- Uses AGXFirmwareKextG16RTBuddy for GPU firmware communication
- AGXFirmwareKextRTBuddy64 (0x4000 bytes) — base GPU firmware IPC

### PMP (Power Management) — 1 endpoint
Endpoint: 1

### SIO (Serial I/O) — 1 endpoint
Endpoint: 1
- AppleSmartIO child — manages I2C/SPI/UART multiplexing

### TraceKit — 4 endpoints (debug)
Present on: DCP, DCPEXT, ANS, SMC
- Debug tracing for coprocessor firmware
- Active in production — potential info leak

## Exclave IPC (Secure Communication)

### Exclave Mailboxes (3 hardware nodes)
| Mailbox | Service | EDK Service | Role |
|---------|---------|-------------|------|
| aop-exclave-mailbox@5067C000 | SecureRTBuddyAOP | SecureRTBuddyAOP_EDK | AOP ↔ Exclave |
| aop2-exclave-mailbox@5167C000 | SecureRTBuddyAOP2 | SecureRTBuddyAOP2_EDK | AOP2 ↔ Exclave |
| dcp-exclave-mailbox@52E7C000 | SecureRTBuddyDCP | SecureRTBuddyDCP_EDK | DCP ↔ Exclave |

Each uses `iop,secure-rtbuddy-proxy` compatible and `SecureRTBuddyProxy` driver class.
SecureRTBuddyProxy (0x1878 bytes) implements the Exclave trust boundary enforcement.

### Exclave Services (30 named services, 15 pairs of service + EDK)

| Service | Purpose | Trust Boundary |
|---------|---------|----------------|
| com.apple.service.ANEExclave | Neural Engine compute | Hardware isolation |
| com.apple.service.AudioDriver | Audio processing | Exclave audio pipeline |
| com.apple.service.AudioDriverLPMic | Low-power microphone | Always-on audio |
| com.apple.service.AudioDriverVT | Voice Trigger | Siri hotword detection |
| com.apple.service.AudioSharedDARTMapper | Shared DMA mapping | Cross-domain DMA |
| com.apple.service.EXBrightCore | Brightness control | Display hardware |
| com.apple.service.EXDisplayPipeDriver | Display pipeline | Display hardware |
| com.apple.service.ExclaveDriverKit | DriverKit bridge | Driver isolation |
| com.apple.service.ExclaveSEPManager | SEP ↔ Exclave bridge | **Dual trust boundary** |
| com.apple.service.HelloDrivers | Boot animation | Display init |
| com.apple.service.HPMicAudioDriver | Headphone mic | Audio hardware |
| com.apple.service.ISPEngine | Camera/ISP | Image processing |
| com.apple.service.SecureRTBuddyAOP | AOP secure channel | Sensor trust |
| com.apple.service.SecureRTBuddyAOP2 | AOP2 secure channel | Sensor trust |
| com.apple.service.SecureRTBuddyDCP | DCP secure channel | Display trust |
| com.apple.service.XSPMIQueue | SPMI bus queuing | Power bus |

### Exclave DART Mappers (IOMMU mappings for Exclave communication)

| Mapper | Domain | Purpose |
|--------|--------|---------|
| mapper-exclave-aop@1 | AOP | AOP Exclave DMA space |
| mapper-exclave-aop2@11 | AOP2 | AOP2 Exclave DMA space |
| mapper-sep-exclave@2 | SEP | SEP ↔ Exclave shared memory |
| mapper-dcp-exclave@18 | DCP | Display Exclave DMA |
| mapper-dcpext0-exclave@18 | DCPEXT | External display Exclave DMA |
| mapper-isp-epipe0-exclave@4 | ISP | Camera endpoint 0 Exclave |
| mapper-isp-epipe1-exclave@5 | ISP | Camera endpoint 1 Exclave |
| mapper-isp-piodma0-exclave@8 | ISP | Camera PIO DMA 0 |
| mapper-isp-piodma1-exclave@9 | ISP | Camera PIO DMA 1 |
| mapper-isp-exclave-secure1@3 | ISP | Secure camera buffer |

**ISP has 5 Exclave DART mappers** — the most complex Exclave DMA configuration of
any subsystem, reflecting camera's hardware privacy indicator requirements.

### Exclave-Assigned Devices
Only one device is marked `exclave-assigned`: `exclaves-test` — the active development
node for the Exclave subsystem.

### Other Exclave Infrastructure
- `siri-exclave-timebase@482A8000` — shared timebase for Exclave Siri processing
- `hib-exclave-watchdog@482B0000` — watchdog timer for Exclave hibernation
- `dcp-exclave-ioreporting` — telemetry from display Exclave
- `isp-exclave-proxy` + `isp-exclave-s-proxy@61800000` — ISP Exclave proxy pair

## DockChannel (High-Bandwidth IPC) — 2 instances

| Channel | Compatible | Purpose | Registers |
|---------|-----------|---------|-----------|
| dockchannel-uart@F8128000 | aapl,dock-channels | Debug UART, serial console | 2 regions |
| dockchannel-mtp@4B00000 | dockchannel,t8002 | MTP transport (trackpad) | 6 regions |

DockChannel provides higher-bandwidth IPC than mailbox-based RTBuddy. The MTP DockChannel
has 6 register regions — likely separate read/write/control channels for the Multi-Touch
Processor (trackpad, Force Touch).

**Driver:** `com.apple.driver.AppleDockChannel` (0x1B9B bytes)
**Child:** `mtp-transport` (AppleDockChannelDevice) — bridges MTP firmware to kernel input stack

## AFK Framework (58 Endpoints)

Apple Firmware Kit (AFK) provides structured endpoint communication on top of RTBuddy:
- 30 AFKEPInterfaceServiceKextV2 instances (DCP: 15, DCPEXT: 15)
- 2 AFKFirmwareService instances (firmware management)
- DCP/DCPEXT endpoints implement display operations: mode setting, HDCP, link training,
  hotplug, color management, brightness, power state

## IPC-Related Kernel Extensions

| Kext | Size | Purpose |
|------|------|---------|
| com.apple.driver.RTBuddy | 0xA7B0 (43K) | Base RTBuddy IPC protocol |
| com.apple.driver.AppleA7IOP-ASCWrap-v6 | 0xAE0 (3K) | ASCWrap v6 mailbox driver |
| com.apple.driver.SecureRTBuddyProxy | 0x1878 (6K) | Exclave secure IPC bridge |
| com.apple.driver.AppleDockChannel | 0x1B9B (7K) | DockChannel high-BW IPC |
| com.apple.AGXFirmwareKextRTBuddy64 | 0x4000 (16K) | GPU firmware IPC |
| com.apple.AGXFirmwareKextG17PRTBuddy | 0x104E (4K) | G17P GPU-specific firmware IPC |
| com.apple.driver.AppleSmartIO2 | 0x4E50 (20K) | SmartIO multiplexer over RTBuddy |
| com.apple.iokit.EndpointSecurity | 0xD9EB (56K) | Endpoint Security framework (different) |

Total IPC kernel code: ~155 KB — compact but security-critical.

## Security Analysis

### Attack Surfaces

1. **51 RTBuddy endpoints** — each is a message handler in coprocessor firmware. Malformed
   messages to any endpoint could trigger firmware bugs. DCP alone has 16 endpoints.

2. **Exclave trust boundaries (NEW)** — ExclaveSEPManager bridges SEP and Exclave, creating
   a dual trust boundary. A vulnerability in either side's message validation could
   compromise the other. The `_EDK` (Exclave Development Kit) service variants alongside
   production services suggest active development.

3. **ISP Exclave complexity** — 5 DART mappers, 2 proxies for ISP-Exclave communication.
   This is the most complex Exclave DMA setup and the most likely to have mapping errors.

4. **TraceKit in production** — 4 debug trace endpoints active on DCP, DCPEXT, ANS, SMC.
   May leak firmware internal state or provide debug command injection paths.

5. **DockChannel MTP** — 6 register regions for trackpad IPC. Physical trackpad input
   passes through this channel — input injection from compromised MTP firmware.

6. **Audio Exclave services (4 separate services)** — AudioDriver, AudioDriverLPMic,
   AudioDriverVT, HPMicAudioDriver — always-on audio paths through Exclave. LPMic
   (Low-Power Microphone) is always active for Siri wake detection.

7. **SmartIO multiplexer** — SIO endpoint manages I2C/SPI/UART multiplexing. Compromise
   could redirect bus transactions between peripherals.

8. **Shared ASCWrap v6 stack** — All 12 coprocessors use the same ASCWrap v6 mailbox
   protocol. A vulnerability in the mailbox handling code affects all coprocessors.

### Cross-Platform Applicability

All IPC mechanisms are identical on iPhone 16 Pro (same t8140 silicon):
- Same 12 ASCWrap coprocessors (minus DCPext for external display)
- Same RTBuddy protocol and endpoint numbering
- Same Exclave services
- Same DockChannel for MTP
- iPhone adds cellular baseband IPC (not present on Mac)

### What's Protected
- Exclave mailboxes use SecureRTBuddyProxy with hardware-enforced isolation
- DART mappers provide per-coprocessor DMA isolation for Exclave channels
- SEP communication has dedicated ASCWrap subclass (AppleASCWrapV6SEP)
- AFK endpoints use structured message format (harder to fuzz than raw mailbox)

### What's NOT Protected
- RTBuddy protocol is not authenticated (relies on DART for isolation)
- TraceKit debug endpoints active in production
- No rate limiting on endpoint messages (potential DoS)
- DockChannel has no message authentication
- Multiple overlapping IPC paths (RTBuddy + Exclave + DockChannel for some subsystems)

## Commands Used

```bash
# ASCWrap instances
ioreg -p IOService -l | grep 'AppleASCWrapV6'

# RTBuddy endpoints
ioreg -p IOService -l | grep 'RTBuddyEndpointService'

# Exclave services
ioreg -p IODeviceTree -l | grep 'exclave-service'

# AFK endpoints
ioreg -p IOService -l | grep 'AFKEPInterface'

# DockChannel
ioreg -p IODeviceTree -l | grep 'dockchannel'

# IPC kexts
kextstat | grep -iE 'RTBuddy|AFK|mailbox|dockchannel|ASCWrap|SmartIO'
```

## SIP Limitations

No SIP blocks for IPC enumeration. All endpoint metadata visible via IORegistry.
Cannot observe actual message traffic or inject messages (requires kernel mode).

## Files

- This finding: `findings/hw/dart-iommu/inter-processor-comms.md`
- Related: `findings/hw/dart-iommu/dma-protections.md` (DART protecting IPC DMA)
- Related: `findings/hw/dart-iommu/mmio-regions.md` (MMIO backing IPC registers)
- Related: `findings/hw/sep/sep-communication.md` (SEP-specific IPC)
