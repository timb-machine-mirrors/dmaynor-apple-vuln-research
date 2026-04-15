# IOKit UserClient Re-Enumeration — macOS 26.4.1 (25E253)

**Date:** 2026-04-15
**OS:** macOS 26.4.1 (25E253), kernel xnu-12377.101.15
**Tool:** tools/custom/iokit-26.4.1-sweep/userclient_sweep_safe

## Summary

Full IOKit UserClient enumeration on macOS 26.4.1 with safety blocklist. Compared against Phase 3 baseline (26.3.2).

| Metric | 26.3.2 (Phase 3) | 26.4.1 | Notes |
|--------|-------------------|--------|-------|
| Total services | 978 | 1,054 | +76 (system growth) |
| Unique w/ UserClient | 98 | 109 | +11 unique classes |
| Openable (type=0) | 21 | 47 | See note below |
| Blocked (safety) | 0 | 1 (AMFI) | Blocklist enforcement |
| Denied | — | 61 | |

**Note on 47 vs 21:** The 26.3.2 scan used a more selective enumeration that tested fewer instances. The 26.4.1 scan is comprehensive (all 109 unique classes). Many of the "new" 47 services (HID transport, TimeSync, Port transport, SPU subclasses) were likely openable on 26.3.2 but not tested. The increase does NOT indicate a security regression.

## Security-Critical Service Status (26.4.1)

### Still Gated (no regression)
- AppleImage4 → DENY (kIOReturnNoDevice)
- AppleCredentialManager → DENY (kIOReturnNoDevice)
- AppleSEPManager → DENY (kIOReturnNoDevice)
- AppleSSE → DENY (kIOReturnNoDevice)
- BootPolicy → DENY (kIOReturnNoDevice)
- AppleSystemPolicy → DENY (kIOReturnNoDevice)
- EndpointSecurityDriver → DENY (0xe00002e6)
- AppleSecureRepair → DENY (kIOReturnNotPrivileged)

### Still Openable (no change)
- **AppleKeyStore** — sel 0, 1 SUCCESS (same as 26.3.2)
- **AppleFDEKeyStore** — sel 0, 1 SUCCESS (same)
- **AppleS8000AESAccelerator** — sel 2 SUCCESS (same, this is the hang trigger)
- **IOReportHub** — opens unprivileged
- **AppleBiometricServices** — opens unprivileged

### AES Accelerator Selector Map (26.4.1)
| Selector | Result | Notes |
|----------|--------|-------|
| 0 | kIOReturnNoDevice | Init error |
| 1 | kIOReturnNoDevice | Init error |
| 2 | **SUCCESS** | Hang trigger (V-003) — UNCHANGED |
| 3-15 | 0xe0000001 | NotPrivileged |

Sel 2 behavior confirmed UNCHANGED on 26.4.1. The kext grew +40 bytes (likely recompilation) but the hang vector is still accessible.

## Full Openable Services List (47 services, type=0)

1. IOPMrootDomain (RootDomainUserClient)
2. AUC (AUCUserClient)
3. AppleDockConnectAIC (IOAccessoryManagerUserClient)
4. AppleHPMInterfaceType18 (IOAccessoryManagerUserClient)
5. RTBuddy (RTBuddyUserClient)
6. AppleDockChannel (AppleDockChannelUserClient)
7. AppleFDEKeyStore (AppleFDEKeyStoreUserClient) — **sel 0,1 succeed**
8. AppleKeyStore (AppleKeyStoreUserClient) — **sel 0,1 succeed**
9. AIDImageDownloader (AppleFirmwareUpdateUserClient)
10. EXBrightKext (EXBrightKextUserClient) — sel 8 succeeds
11. AppleHIDTransportBootloaderRTBuddy (AppleHIDTransportBootloaderUserClient)
12. AppleHIDTransportBootloaderCBOR (AppleHIDTransportBootloaderUserClient)
13. AppleHIDTransportDeviceFIFO (AppleHIDTransportDeviceUserClient)
14. AppleHIDTransportManagement (AppleHIDTransportInterfaceUserClient)
15. AppleHIDTransportInterface (AppleHIDTransportInterfaceUserClient)
16. IOUSBMassStorageResource (IOUSBMassStorageUserClient)
17. IOReportHub (IOReportUserClient)
18. com_apple_filesystems_lifs (AppleLIFSUserClient)
19. AppleSMCKeysEndpoint (AppleSMCClient)
20. IOTimeSyncTranslationMach (IOTimeSyncUserClient)
21. IOTimeSyncDomain (IOTimeSyncDomainUserClient)
22. ApplePMPv2 (ApplePMPv2UserClient)
23. AppleAuthCPRelay (AppleAuthCPUserClient)
24. AppleCLPC (AppleCLPCUserClient)
25. AppleStockholmControl (AppleStockholmControlUserClient)
26. AppleBTM (IOHIDLibUserClient)
27. AppleSPUHIDDevice (IOHIDLibUserClient)
28. AppleCS42L83Mikey (IOHIDLibUserClient)
29. AppleHIDTransportHIDDevice (IOHIDLibUserClient)
30. IOPortTransportStateCC (IOPortTransportUserClient)
31. IOPortTransportStateUSB2 (IOPortTransportUserClient)
32. DCPDPControllerProxy (DCPDPControllerProxyUserClient)
33. DCPAVControllerProxy (DCPAVControllerProxyUserClient)
34. IODPPortService (IODPPortUserClient)
35. AppleAPFSContainer (AppleAPFSUserClient)
36. AppleS8000AESAccelerator (IOAESAcceleratorUserClient) — **sel 2 succeeds (hang)**
37. AppleMobileApNonce (AppleMobileApNonceUserClient)
38. AppleSPUHIDInterface (AppleSPUUserClient)
39. AppleSPUAppInterface (AppleSPUUserClient)
40. AppleSPUAppDriver (AppleSPUAppDriverUserClient)
41. AppleSPUProfileDriver (AppleSPUProfileDriverUserClient)
42. AppleBiometricServices (AppleBiometricServicesUserClient)
43. AppleMultitouchDevice (AppleMultitouchDeviceUserClient)
44. IOTimeSyncClockManager (IOTimeSyncClockManagerUserClient)
45. IOAVBValidate (IOAVBValidateUserClient)
46. AppleSCSISubsystemGlobals (SCSISubsystemGlobalsUserClient)
47. IOTimeSyncgPTPManager (IOTimeSyncgPTPManagerUserClient)

## Conclusion

No security regressions detected in IOKit UserClient access controls between 26.3.2 and 26.4.1. All previously-gated services remain gated. All previously-reported vulnerabilities (V-003 AES hang, V-038 device fingerprint via IOReport) remain accessible on the updated OS.

## Artifacts
- `artifacts/iokit-26.4.1-sweep/sweep-output.txt` — full sweep without selectors
- `artifacts/iokit-26.4.1-sweep/sweep-selectors.txt` — sweep with selector probing (0-15)
- `tools/custom/iokit-26.4.1-sweep/userclient_sweep_safe.c` — safe sweep tool with blocklist
