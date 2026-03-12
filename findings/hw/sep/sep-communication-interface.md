# SEP Communication Interface — MacBook Neo (A18 Pro)

## Date: 2026-03-12
## Phase: 3.2 Internal Boundaries

---

## Summary

The Secure Enclave Processor (SEP) on the A18 Pro communicates with the AP (Application Processor) through an ASCWrap v6 mailbox interface with 12 named endpoints, each serving a distinct security function. The SEP is protected by its own DART (IOMMU) and has a 34MB Trust Zone (TZ0) reserved memory region. An Exclave SEP Manager Proxy bridges the SEP into the new Exclave isolation framework. Over 100 processes actively hold KeyStore UserClients into the SEP subsystem.

---

## SEP Device Configuration

### Hardware
- **Compatible:** `iop-sep,ascwrap-v6` (IOP with ASCWrap v6 mailbox protocol)
- **Architecture:** AArch64 (dedicated ARM core)
- **MMIO regions:**
  - Primary: `0x7260000000` — 8,390,656 bytes (8MB)
  - Secondary: `0x7205000000` — 1,536 bytes (control registers)
- **Interrupts:** 4 interrupt lines (0x157, 0x158, 0x159, 0x15A)
- **Clock:** clock-id 0x186
- **SIKA support:** Enabled (`sika-support = 1`) — SEP Integrity Key Architecture
- **Firmware:** Pre-loaded (`sepfw-loaded = 1`)
- **Boot slot:** 3
- **CPU control:** Filtered (`cpu-ctrl-filtered`)
- **Power gates:** Present (empty data — managed by PMGR)

### Trust Zone (TZ0)
- **Size:** 0x02098000 = **33,947,648 bytes (~34MB)** of reserved memory exclusively for SEP
- **Status:** `tz0-size-set = 1` (configured by iBoot)
- **Purpose:** Isolated memory region inaccessible to AP — contains SEP firmware, keys, biometric data

### SEP DART (IOMMU)
- **Node:** `dart-sep` at physical address 0x70B80000
- **DART ID:** 3
- **Compatible:** `dart,t8110` (same generation as all other DARTs on this SoC)
- **Stream IDs:** `sid = 0x00000000, 0x00000001` (2 streams)
- **VM ranges:**
  - VM-0: base `0x0`, size `0xFFFF000000` (~1TB virtual space)
  - VM-1: base `0x10000`, size `0x5000000000` (~320GB virtual space)
- **Page size:** 4MB (`0x400000`) — large pages for SEP memory mapping
- **DART options:** `0x25`
- **IODeviceMemory:** Address 0x280400000 (128KB DART registers) + 0x300B00000 (16KB)

---

## SEP Endpoints (12)

The SEP exposes 12 named communication endpoints, each providing a specific security service:

| Endpoint | IOClass | UserClient | Purpose |
|----------|---------|------------|---------|
| `sep-endpoint,cntl` | AppleSEPDeviceService | — | SEP control/management channel |
| `sep-endpoint,hibe` | HibernationService | — | Secure hibernation (FileVault key escrow during sleep) |
| `sep-endpoint,stac` | AppleTrustedAccessoryManager | AppleTrustedAccessoryManagerUserClient | MFi accessory authentication |
| `sep-endpoint,xars` | AppleSEPXARTService | — | XART anti-replay (SEP monotonic counter service) |
| `sep-endpoint,xarm` | AppleSEPXARTService | — | XART manager (anti-replay management) |
| `sep-endpoint,pnon` | AppleSEPDeviceService | — | Unknown (possibly provisioning/nonce) |
| `sep-endpoint,hdcp` | AppleSEPHDCPManager | — | HDCP key management (6 display interfaces) |
| `sep-endpoint,sbio` | AppleMesaSEPDriver | AppleBiometricServicesUserClient | Touch ID biometric processing |
| `sep-endpoint,skdl` | CoreKDLDriver | CoreKDLUserClient | Key Derivation Layer — master key hierarchy |
| `sep-endpoint,sse` | AppleSSE | AppleSSEUserClient | Secure Storage Element — NFC/Apple Pay |
| `sep-endpoint,scrd` | AppleSEPDeviceService | — | Unknown (possibly secure credential) |
| `sep-endpoint,sks` | AppleSEPDeviceService | — | SEP KeyStore operations |

### Endpoint Access (Active UserClients)

| UserClient | Process | SEP Endpoint |
|------------|---------|--------------|
| AppleBiometricServicesUserClient | biometrickitd (PID 501) | sbio |
| AppleTrustedAccessoryManagerUserClient | coreauthd (PID 1338) | stac |
| CoreKDLUserClient | corekdld (PID 1291) | skdl |
| AppleSSEUserClient | nfcd (PID 540) | sse |
| AppleSSEUserClient | passd (PID 1405) | sse |
| AppleSSEUserClient | seserviced (PID 1760) | sse |
| AppleSEPUserClient | seputil (PID 1718) | manager (direct) |
| AppleKeyStoreUserClient | **106+ processes** | via AppleSEPKeyStore |

### Additional SEP Interfaces

| Interface | Purpose |
|-----------|---------|
| NVMeSEPNotifier | NVMe encryption key lifecycle — notifies SEP of storage events |
| ExclaveSEPManagerProxy | Bridges SEP into Exclave framework (IOExclaveProxy=Yes, IOProbeScore 10000) |
| AppleSEPGenericTransfer | Bulk data exchange with SEP (4 dependent kexts) |
| AppleSEPSharedMemoryChannel | Shared memory region for high-bandwidth SEP communication |

---

## SEP Kext Stack (13 kexts)

| Kext | Version | Size | Purpose |
|------|---------|------|---------|
| `com.apple.driver.AppleSEPManager` | 1.0.1 | 0xD67C (55KB) | Core SEP management, mailbox protocol |
| `com.apple.driver.AppleSEPKeyStore` | 2 | 0x55D4 (22KB) | SEP-backed key storage |
| `com.apple.driver.AppleCredentialManager` | 1.0 | 0x19DC8 (106KB) | Credential management via SEP |
| `com.apple.driver.AppleBiometricSensor` | 2 | 0xB7CC (47KB) | Mesa Touch ID sensor driver |
| `com.apple.driver.AppleMesaSEPDriver` | 100.99 | 0x9029 (37KB) | Touch ID ↔ SEP bridge |
| `com.apple.driver.AppleSSE` | 1.0 | 0x1EB8 (8KB) | Secure Storage Element (NFC/Apple Pay) |
| `com.apple.driver.AppleSEPHDCPManager` | 1.0.1 | 0x1425 (5KB) | HDCP key management |
| `com.apple.driver.ExclaveSEPManagerProxy` | 1 | 0xFB3 (4KB) | Exclave ↔ SEP bridge |
| `com.apple.driver.SEPHibernation` | 1 | 0x1108 (4KB) | Secure hibernation |
| `com.apple.iokit.AppleSEPGenericTransfer` | 1 | 0x1365 (5KB) | Bulk data transfer |
| `com.apple.driver.AppleFDEKeyStore` | 28.30 | 0xADE (3KB) | FileVault disk encryption keys |
| `com.apple.iokit.IOBiometricFamily` | 1 | 0x3648 (14KB) | Biometric framework |
| `com.apple.driver.AppleBiometricServices` | 1 | 0xCFD (3KB) | Biometric service layer |

**Total SEP kext code: ~313KB of kernel-mode code mediating SEP access**

---

## Daemons with SEP Access (Top 20 by Entitlement References)

| Daemon | SEP-related Entitlement Refs | Key Access |
|--------|------------------------------|------------|
| modelmanagerd | 62 | ML model key management |
| assetsubscriptiond | 28 | Asset subscription keys |
| triald_system | 17 | A/B testing key management |
| loginwindow | 9 | Login credential handling |
| aonsensed | 9 | Sensor key access (unsandboxed!) |
| nfcd | 8 | NFC/Apple Pay keys |
| applekeystored | 8 | Primary keystore daemon |
| ManagedClient | 7 | MDM key management |
| lskdd | 6 | LocalAuth smart card |
| dasd | 5 | Activity scheduler keys |

---

## Communication Architecture

```
AP (macOS kernel)
  │
  ├── AppleSEPManager ──── ASCWrap v6 Mailbox ──── SEP Processor
  │     │                     (4 interrupts)         │
  │     ├── 12 Endpoints ←─── Endpoint Protocol ────→│
  │     │                                             │
  │     ├── AppleSEPGenericTransfer (bulk data) ─────→│
  │     │                                             │
  │     └── AppleSEPSharedMemoryChannel ─────────────→│
  │                                                   │
  ├── dart-sep (DART ID 3) ───── IOMMU ─────────────→│ TZ0 (34MB)
  │                                                   │
  └── ExclaveSEPManagerProxy ─── Exclave Bridge ─────→│ (NEW)
```

### Mailbox Protocol
- **ASCWrap v6:** Apple's proprietary IOP mailbox protocol, versioned
- **Interrupt-driven:** 4 interrupt lines for bidirectional signaling
- **Shared memory:** `AppleSEPSharedMemoryChannel` for high-bandwidth transfers
- **Generic transfer:** `AppleSEPGenericTransfer` for structured data exchange
- **ROM panic bytes:** 0x1D8 (472 bytes of SEP ROM panic information available)

---

## Security Findings

### High Priority

1. **106+ processes hold AppleKeyStoreUserClient** — the most widely-opened kernel interface into SEP. Every process that accesses the Keychain holds a connection. This is the broadest SEP trust boundary crossing.

2. **ExclaveSEPManagerProxy is NEW** — bridges SEP into the Exclave framework. This is a new code path (not present on M-series) that adds a second trust domain boundary. Bugs in the proxy could bypass both Exclave and SEP isolation. `IOProbeScore = 10000` (maximum priority matching).

3. **modelmanagerd has 62 SEP-related entitlement references** — this daemon manages ML model assets and has deep SEP integration for model key management. Intelligence/AI stack deeply intertwined with SEP key infrastructure.

4. **NVMeSEPNotifier** — SEP is notified of NVMe storage events for encryption key lifecycle. Race conditions between NVMe operations and SEP key management could expose plaintext windows.

5. **DART page size = 4MB** — unusually large page size for SEP DART. Granularity of DMA protection is coarse — a single remapped page exposes 4MB of memory.

### Medium Priority

6. **`pnon` and `scrd` endpoints unmatched** — two SEP endpoints have no kernel driver registered. They are still reachable via `AppleSEPDeviceService` base class — potential for undocumented access if UserClient can be opened.

7. **6 HDCP interfaces on 1 endpoint** — `sep-endpoint,hdcp` has 6 `AppleHDCPInterface` children. HDCP key management for display output — compromise could enable content capture.

8. **Dual XART services** — `xars` and `xarm` both map to `AppleSEPXARTService`. XART provides anti-replay counters. Dual instances suggest master/slave or redundancy — understanding their relationship is important for anti-rollback bypass analysis.

9. **`aonsensed` has 9 SEP references and is unsandboxed** — always-on sensor daemon with SEP key access and no sandbox. Unusual privilege for a sensor daemon.

10. **AppleCredentialManager kext is the largest SEP kext (106KB)** — complex credential management logic in kernel mode. More code = more attack surface.

### Notable

11. **34MB TZ0 is the largest SEP memory allocation** — typical for A-series chips with biometric data, credential storage, and now ML model keys.

12. **SIKA (SEP Integrity Key Architecture) enabled** — hardware-backed integrity verification for SEP operations.

13. **Boot slot 3** — SEP firmware is loaded from the third boot slot in the Image4 chain.

---

## Commands Used
```bash
ioreg -p IODeviceTree -l -w0 | grep -A 15 '"sep"'
ioreg -l -w0 | grep -o "sep-endpoint,[a-z]*" | sort -u
ioreg -r -c AppleSEPManager -l -w0
ioreg -p IODeviceTree -l -w0 | grep -A 10 "dart-sep"
ioreg -l -w0 | grep "tz0-size"
ioreg -r -c ExclaveSEPManagerProxy
kextstat | grep -i "sep|keystore|biometric|credentialmanager|SSE"
# Daemon entitlement scan for SEP references
```
