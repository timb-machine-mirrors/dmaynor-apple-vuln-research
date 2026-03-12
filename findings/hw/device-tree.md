# Phase 1.2: IODeviceTree Analysis — A18 Pro (MacBook Neo)

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26 Tahoe (25D2140)
**Kernel:** xnu-12377.91.3~2/RELEASE_ARM64_T8140

---

## Summary

The IODeviceTree reveals a rich coprocessor ecosystem with **21 DART (IOMMU) units**, extensive **Exclave** infrastructure (Apple's new coprocessor isolation framework), and a device layout that bridges iPhone A-series and Mac M-series architectures. The arm-io bus contains **~130 nodes** spanning coprocessors, DMA engines, display pipelines, audio subsystems, and security hardware.

---

## 1. Top-Level Device Tree Structure

| Node | Address | Type | Purpose |
|------|---------|------|---------|
| device-tree | — | IOPlatformExpertDevice | Root platform device |
| chosen | — | IOService | Boot configuration & security state |
| aliases | — | IOService | Device path aliases |
| memory@0 | 0x0 | IOService | Physical memory descriptor |
| options | — | IODTNVRAM | NVRAM storage |
| cpus | — | IOPlatformDevice | CPU cluster topology |
| pram@F18D4000 | 0xF18D4000 | IOPlatformDevice | Persistent RAM |
| vram@EB4B8000 | 0xEB4B8000 | IOPlatformDevice | Video RAM region |
| socd-trace-ram@DE73014 | 0xDE73014 | IOPlatformDevice | SoC debug trace RAM |
| hibernate@1 | 0x1 | IOPlatformDevice | Hibernation support |
| amfm-sunrise | — | IOPlatformDevice | AMFM subsystem |
| **arm-io@10F00000** | 0x10F00000 | IOPlatformDevice | **Main IO bus (all coprocessors)** |
| buttons | — | IOPlatformDevice | Physical button inputs |
| dock-debug-wireless | — | IOPlatformDevice | Wireless debug interface |
| dock-connect@82D8008 | 0x82D8008 | IOPlatformDevice | Dock connector |
| port-usb-c-1 | — | IOPlatformDevice | USB-C port 1 |
| port-usb-c-2 | — | IOPlatformDevice | USB-C port 2 |
| backlight | — | IOPlatformDevice | Display backlight |
| filesystems-props | — | IOPlatformDevice | Filesystem properties |
| fillmore | — | IOPlatformDevice | Fillmore subsystem (Bluetooth?) |
| sacm | — | IOPlatformDevice | Secure Access Control Module |
| defaults | — | IOPlatformDevice | Default settings |
| product | — | IOPlatformDevice | Product identification |
| iboot-syscfg | — | IOPlatformDevice | iBoot system config |
| exbright | — | IOPlatformDevice | External brightness (Exclave) |
| **exclaves-test** | — | IOPlatformDevice | **Exclave testing interface** |

**Notable:** Only 2 USB-C ports (vs 3 on M-series MacBook Pro). `exclaves-test` node present — suggests Exclave framework is actively being developed/tested.

---

## 2. Coprocessor Nodes (arm-io subtree)

### 2.1 SEP — Secure Enclave Processor
- **Address:** `sep@72600000`
- **Compatible:** `iop-sep,ascwrap-v6`
- **MMIO:** 0x282600000 (557KB) + 0x282000000 (384KB)
- **IOMMU:** Dual DART parent (0x7a, 0x7b)
- **Interrupts:** 4 (indices 0x158, 0x157, 0x15a, 0x159)
- **Key properties:**
  - `sepfw-booted` = 1 — SEP firmware is running
  - `sepfw-loaded` = 1 — SEP firmware loaded at boot
  - `sika-support` = 1 — SIKA (SEP Integrity Key Architecture) present
  - `aarch64` — 64-bit SEP
  - `aot-power` = 1 — Always-on power domain
  - `cpu-ctrl-filtered` — CPU control interface filtered (restricted)
- **Security notes:** SIKA support confirms hardware key hierarchy protection. SEP communicates via ASC mailbox (ascwrap-v6). DART-protected memory isolation.

### 2.2 ANE — Apple Neural Engine
- **Address:** `ane@F0000000`
- **Compatible:** `ane,t8132exclave` (Exclave-based!)
- **MMIO:** 0x400000000 (32MB) + 5 additional regions
- **IOMMU:** Dual DART parent
- **Key properties:**
  - `ane-type` = 0x200
  - `exclave-service` = `com.apple.service.ANEExclave`
  - `exclave-edk-service` = `com.apple.service.ANEExclave_EDK`
  - `exclave-assigned` — running in Exclave context
  - `pre-loaded` = 1 — firmware preloaded
  - `pmp-virt-notify` = 1 — PMP virtualization notifications
- **Security notes:** ANE runs inside the Exclave framework — a significant security boundary. Compatible string says `t8132exclave`, suggesting the ANE IP block is shared with M2 family but now wrapped in Exclave isolation. This is a newer security architecture than the standalone IOP model.

### 2.3 DCP — Display Coprocessor
- **Address:** `dcp@2E00000`
- **Compatible:** `iop,ascwrap-v6`
- **Role:** `DCP`
- **MMIO:** 0x4122E00000 (557KB) + 2 more regions
- **IOMMU:** Single DART parent
- **Interrupts:** 4
- **Key properties:**
  - `hdcp-channels` = 5 — HDCP support
  - `hdcp-parent` = SEP (0x74) — HDCP keys managed by SEP
  - Exclave service: `com.apple.service.SecureRTBuddyDCP`
- **Security notes:** DCP handles display output including HDCP. HDCP keys stored in SEP. DCP also has Exclave EDK service, indicating partial Exclave integration.

### 2.4 AOP — Always-On Processor
- **Address:** `aop@600000`
- **Compatible:** `iop,ascwrap-v6`
- **Role:** `AOP`
- **MMIO:** 0x310600000 (557KB) + 4 more regions
- **IOMMU:** Single DART parent
- **Key properties:**
  - `aot-power` = 1 — always-on power domain
  - Exclave services: `SecureRTBuddyAOP`, `AudioDriverLPMic` (low-power mic)
- **Security notes:** AOP handles "Hey Siri" and ambient sensing while the system sleeps. It has access to microphone data in low-power state. Also has a second instance: `aop2@1600000`.

### 2.5 ISP — Image Signal Processor
- **Address:** `isp@10000000`
- **Compatible:** `isp,isp-generic-ex`, `isp,s5l8960x`
- **Role:** `ISP`
- **MMIO:** 0x310000000 (67MB!) — largest MMIO region of any coprocessor
- **IOMMU:** 7 DART parents (most of any device)
- **Interrupts:** 5
- **Key properties:**
  - `exclave-service` = `com.apple.service.ISPEngine`
  - `exclave-assigned` — running in Exclave
  - `camera-front` = 1 — front camera present
  - `face-detection-support` = 1
  - `sensor-type` = 0x70
  - `fuse_aciphy_0` = 0x0f, `fuse_aciphy_1` = 0x11 — sensor interface fuses
  - `no-firmware-service` — no separate firmware loading service
  - Multiple SACA (sensor array camera alignment) functions
- **Security notes:** ISP has the most DART units (7) — reflecting complex DMA needs for camera pipelines. Runs in Exclave. 67MB MMIO region is a large attack surface if accessible. Has ANE integration functions (`function-ane_power_func`, `function-ane_ep_control`).

### 2.6 GPU
- **Address:** `sgx@70000000`
- **Compatible:** `gpu,t8140`
- **MMIO:** 0x480000000 (64MB) + 0x4800D0000 (1.2MB)
- **Interrupts:** 8 (most of any device)
- **Key properties:**
  - `gpu-num-perf-states` = 15
  - `metal-standard` = 1 — Metal API version
  - `opengl-standard` = 3
  - `procedural-antialiasing` — hardware AA support
  - `has-kf` = 1 — kernel function support
  - `agx-address-space-mgmt-mode` = 1
  - `gptbat-ready` = 1 — GPU page table BAT ready
  - `issue-gmmu-tlbis-at-retype` = 1 — GMMU TLB invalidation
  - Shared region: `gfx-shared-region-base` = 0x101FFF380000 (32GB)
  - Private VM region: 0xFFFFFC0000000000 (512MB)
- **Security notes:** GPU has its own address space management, shared memory regions, and a large MMIO surface. The `gfx-shared-region` is a potential inter-process data leakage vector. 15 DVFS states for power analysis.

### 2.7 SMC — System Management Controller
- **Address:** `smc@FC600000`
- **Compatible:** `iop,ascwrap-v6`
- **Role:** `SMC`
- **MMIO:** 0x30FC600000 (557KB) + 2 more regions
- **Security notes:** SMC controls power management, fans, sensors. On A18 Pro (like iPhones), SMC is integrated into the SoC rather than being a separate chip like on Intel Macs.

### 2.8 MTP — Multi-Touch Processor
- **Address:** `mtp@4600000`
- **Compatible:** `iop,ascwrap-v6`
- **Role:** `MTP`
- **MMIO:** 0x314600000 (557KB)
- **IOMMU:** Single DART parent
- **Security notes:** MTP handles trackpad/touch input. Runs its own firmware with TEXT, DATA, OS_LOG segments. DART-protected.

---

## 3. DART (IOMMU) Inventory

21 DART units protect coprocessor DMA access:

| DART Unit | Address | Protected Device |
|-----------|---------|-----------------|
| dart-apcie0 | 0x90000000 | PCIe controller |
| dart-aop | 0xFC0000 | Always-On Processor |
| dart-pmp | 0xF0300000 | Performance Monitor |
| dart-sep | 0x70B80000 | Secure Enclave |
| dart-sio | 0x75060000 | Serial IO |
| dart-rsm | 0xF99A0000 | RSM controller |
| dart-mtp | 0x4800000 | Multi-Touch Processor |
| dart-usb | 0xAF00000 | USB controller |
| dart-dcp | 0x2340000 | Display Coprocessor |
| dart-disp0 | 0x2300000 | Display pipe 0 |
| dart-dispgrt | 0x2320000 | Display grant table |
| dart-dcpext0 | 0x6340000 | External display DCP |
| dart-dispext0 | 0x6300000 | External display pipe |
| dart-scaler | 0x81260000 | Display scaler |
| dart-jpeg0-h17p | 0x7D020000 | JPEG encoder 0 |
| dart-jpeg1-h17p | 0x7D080000 | JPEG encoder 1 |
| dart-ave | 0x75080000 | Video encoder |
| dart-avd | 0x71020000 | Video decoder |
| dart-apr | 0x85020000 | APR (audio?) |
| dart-isp | 0x128C0000 | Image Signal Processor |
| dart-ane | 0xF1800000 | Neural Engine |

All DARTs use `dart,t8110` compatible string — same DART IP block as A16/M2 generation.

---

## 4. Exclave Infrastructure

**Exclave** is Apple's newer coprocessor isolation framework, providing stronger security boundaries than the older IOP/RTKit model. The following components have Exclave integration:

### Exclave Services Found:
| Service | Type | Component |
|---------|------|-----------|
| com.apple.service.ANEExclave | Runtime | Neural Engine |
| com.apple.service.ISPEngine | Runtime | Camera ISP |
| com.apple.service.AudioDriver | Runtime | Audio system |
| com.apple.service.AudioDriverVT | Runtime | Audio voice trigger |
| com.apple.service.AudioDriverLPMic | Runtime | Low-power mic |
| com.apple.service.AudioSharedDARTMapper | Runtime | Audio DMA |
| com.apple.service.SecureRTBuddyAOP | Runtime | AOP secure comms |
| com.apple.service.SecureRTBuddyAOP2 | Runtime | AOP2 secure comms |
| com.apple.service.SecureRTBuddyDCP | Runtime | DCP secure comms |
| com.apple.service.ExclaveSEPManager | Runtime | SEP management |
| com.apple.service.EXDisplayPipeDriver_xnuproxy | Runtime | Display pipe proxy |
| com.apple.service.EXBrightCore | Runtime | Brightness control |
| com.apple.service.HPMicAudioDriver | Runtime | HP mic audio |
| com.apple.service.HelloDrivers | Runtime | Exclave test |
| com.apple.service.ExclaveDriverKit | EDK | DriverKit bridge |
| com.apple.service.XSPMIQueue | Runtime | SPMI bus queue |

Each also has an `_EDK` (Exclave DriverKit) variant for the development/debug interface.

**Key finding:** `exclave-io-ranges` property contains a large memory map of Exclave-accessible IO regions — this maps the hardware boundary of what Exclaves can touch.

---

## 5. Chosen Node — Boot Security State

| Property | Value | Meaning |
|----------|-------|---------|
| chip-id | 0x8140 | A18 Pro (t8140) |
| board-id | 0x64 | J700AP board |
| secure-boot | 1 | Secure boot enforced |
| certificate-security-mode | 1 | Production security mode |
| certificate-production-status | 1 | Production device |
| effective-production-status-ap | 1 | AP in production mode |
| effective-production-status-sep | 1 | SEP in production mode |
| effective-security-mode-ap | 1 | AP security mode full |
| effective-security-mode-sep | 1 | SEP security mode full |
| debug-enabled | 0 | Debug fuses NOT blown |
| external-boot | 0 | No external boot |
| crypto-hash-method | sha2-384 | Boot chain hash algorithm |
| amfi-allows-trust-cache-load | 0 | No custom trust cache |
| amfi-exec-req-tc | 0 | No execution requires trust cache |
| non-apple-or-untrusted-code | 1 | Untrusted code flag set |
| security-downgradable | 1 | Can downgrade (interesting!) |
| security-domain | 1 | Security domain |
| dram-type | LPDDR5 | Memory type |
| dram-size | 0x200000000 | 8GB |
| dram-base | 0x100000000000 | DRAM base address |
| dram-vendor | Hynix | Memory vendor |
| dram-vendor-id | 6 | Hynix vendor ID |
| allowed-boot-args | trace,trace_wake,kperf,-x,-v,trm_enabled,trace_typefilter,nox86exec | Restricted boot-arg set |
| sepfw-load-at-boot | 1 | SEP firmware loaded at boot |
| boot-manifest-hash | 1ecd69c1...c96154 | Boot manifest hash (sha2-384) |
| unique-chip-id | 0x001a350a220b001c | Unique SoC ID |

**Security findings:**
- `security-downgradable` = 1 — the device allows security downgrade (unusual for production, may relate to macOS update flexibility)
- `allowed-boot-args` is tightly restricted — only tracing/profiling args allowed
- `non-apple-or-untrusted-code` = 1 — indicates third-party code execution is expected (macOS, not locked like iPhone)
- Debug fuses NOT blown, but debug is disabled via policy
- DRAM at high address (0x100000000000) — 48-bit address space

---

## 6. CPU Topology (Device Tree View)

| CPU | Cluster | Type | Compatible | L2 Cache Size | L2 Cache ID |
|-----|---------|------|-----------|---------------|-------------|
| cpu0@0 | 0 | E | apple,sawtooth | 16KB (0x4000) | 0 |
| cpu1@1 | 0 | E | apple,sawtooth | 16KB | 0 |
| cpu2@2 | 0 | E | apple,sawtooth | 16KB | 0 |
| cpu3@3 | 0 | E | apple,sawtooth | 16KB | 0 |
| cpu4@100 | 1 | P | apple,everest | — | 1 |
| cpu5@101 | 1 | P | apple,everest | — | 1 |

- **E-cores:** "Sawtooth" microarchitecture, cluster 0
- **P-cores:** "Everest" microarchitecture, cluster 1
- Note: The l2-cache-size in the device tree appears to show per-core L2 allocation, not total cluster L2

---

## 7. Other Notable Nodes

### Wireless
- **bluetooth@F:** `bluetooth,n88` — Bluetooth (n88 = codename)
- **wlan:** `wlan-pcie,bcm4387` — Broadcom BCM4387 WiFi (PCIe)

### Storage
- **ans@79600000:** Apple NVMe Storage controller
- **sart-ans:** Secure ART for NVMe

### USB/Thunderbolt
- **usb-drd@A280000:** `usb-drd,t8140` — USB dual-role device, t8140-specific
- **atc-phy0:** `atc-phy,t8130` — Apple Thunderbolt/USB-C PHY (t8130 IP block)
- **atc0-dpphy:** DisplayPort over USB-C

### Security Hardware
- **aes@7500C000:** `aes,s8000` — AES hardware accelerator
- **sacm:** Secure Access Control Module
- **secure-repair@F81F0000:** Secure repair interface

### Audio
- **admac:** Apple DMA Controller (4 instances — base NS, leap NS, leap S, leap S RX proxy)
- **Audio codecs:** CS42L83 (headphone/mic), MAX98360 (speaker amp)

### Debug Infrastructure
- **socd-trace-ram@DE73014:** SoC debug trace RAM
- **apple-processor-trace:** Processor trace unit
- **cpu-debug-interface:** CPU debug
- **dockchannel-uart@F8128000:** UART debug via dock channel

---

## 8. A18 Pro vs M-Series Observations

| Feature | A18 Pro (t8140) | M-series (typical) |
|---------|-----------------|---------------------|
| Compatible base | arm-io,t8140 | arm-io,t6000+ |
| GPU | gpu,t8140 | gpu,t600x |
| DART type | dart,t8110 | dart,t8110 (same) |
| USB | usb-drd,t8140 | usb-drd,t600x |
| Exclave services | 16+ services | Varies by generation |
| USB-C ports | 2 | 2-3 |
| ATC PHY | atc-phy,t8130 | atc-phy,t600x |
| AOP instances | 2 (aop, aop2) | Usually 1 |
| ANE compatible | ane,t8132exclave | ane,t8103+ |

**Key differences:**
1. **Dual AOP** (aop + aop2) — unusual, may relate to iPhone heritage (Hey Siri + motion coprocessor?)
2. **Exclave-native ANE** — using `t8132exclave` compatible, suggesting the Exclave isolation is the newer standard
3. **Only 2 USB-C ports** — more like an iPhone/iPad than a MacBook Pro
4. **`exclaves-test` node present** — suggests active Exclave framework development

---

## 9. Security Attack Surface Summary

### High-Interest Targets:
1. **Exclave boundaries** — New isolation framework with 16+ services. Boundary violations could compromise multiple coprocessors.
2. **GPU shared memory regions** — `gfx-shared-region` at 32GB could leak data between processes
3. **ISP with 7 DARTs** — Complex DMA topology = more chances for DART bypass
4. **AOP always-on access** — Microphone access while system sleeps
5. **`security-downgradable` = 1** — Investigate what this allows
6. **DART t8110 shared IP** — Same DART across all protected devices; one vulnerability affects all
7. **Dual AOP instances** — Second AOP (aop2) purpose unclear; may have less scrutiny

### Blocked by SIP:
- Direct MMIO access to coprocessor regions
- DART configuration registers
- Exclave memory map inspection beyond device tree properties

---

## Artifacts

| File | Description |
|------|-------------|
| `artifacts/device-tree/iodevicetree-full.txt` | Complete IODeviceTree dump (7275 lines) |
| `artifacts/device-tree/arm-io-nodes.txt` | All arm-io child nodes |
| `artifacts/device-tree/compatible-strings.txt` | All compatible strings in device tree |
| `artifacts/device-tree/chosen-node.txt` | Full chosen node properties |
