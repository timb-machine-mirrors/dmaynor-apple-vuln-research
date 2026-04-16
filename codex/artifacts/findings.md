# Autonomous Crash Analysis Findings

**Last Updated:** 2026-04-15 20:28:29
**Total Crashes Analyzed:** 13
**Critical:** 1
**High:** 0

---

## CRITICAL (1)

### panic-full-2026-04-15-173311.0002.panic
- **Category:** KERNEL_PANIC
- **Process:** iokit_discovery_fuzz\nPanicked
- **Signature:** `KERNEL_PANIC|com.apple.driver.AppleJPEGDriver|NULL_DEREF|8f14`
- **Faulting Module:** com.apple.driver.AppleJPEGDriver
- **Crash Address:** 0xfffffe003ed68f14
- **Signal/Fault:** NULL_DEREF

**Suggested Follow-up:**
- Fuzz the same selector with controlled pointer values
- Check if NULL can be replaced with attacker-controlled address
- Extract and disassemble com.apple.driver.AppleJPEGDriver
- Map the IOKit selector dispatch table
- Test adjacent selectors for similar bugs

## MEDIUM (1)

### shutdown_stall_2026-04-14-171017_Davids-MacBook.shutdownStall
- **Category:** SHUTDOWN_STALL
- **Process:** 
- **Signature:** `SHUTDOWN_STALL`

## LOW (11)

### JetsamEvent-2026-04-14-170754.ips
- **Category:** JETSAM
- **Process:** 
- **Signature:** `JETSAM`

### STExtractionService.privileged_2026-04-14-171803_Davids-MacBook.diag
- **Category:** DIAGNOSTIC
- **Process:** STExtractionService.privileged
- **Signature:** `DIAGNOSTIC|STExtractionService.privileged`

### Claude_2026-04-15-035951_Davids-MacBook.diag
- **Category:** DIAGNOSTIC
- **Process:** Claude
- **Signature:** `DIAGNOSTIC|Claude`

### com.apple.StreamingUnzipService.privileged_2026-04-14-165222_Davids-MacBook.diag
- **Category:** DIAGNOSTIC
- **Process:** com.apple.StreamingUnzipService.privileged
- **Signature:** `DIAGNOSTIC|com.apple.StreamingUnzipService.privileged`

### com.apple.MobileSoftwareUpdate.UpdateBrainService_2026-04-14-170352_Davids-MacBook.diag
- **Category:** DIAGNOSTIC
- **Process:** com.apple.MobileSoftwareUpdate.UpdateBrainService
- **Signature:** `DIAGNOSTIC|com.apple.MobileSoftwareUpdate.UpdateBrainService`

### biomesyncd_2026-04-14-163542_Davids-MacBook.diag
- **Category:** DIAGNOSTIC
- **Process:** biomesyncd
- **Signature:** `DIAGNOSTIC|biomesyncd`

### ANECompilerService_2026-04-14-171857_Davids-MacBook.cpu_resource.diag
- **Category:** CPU_RESOURCE
- **Process:** ANECompilerService
- **Signature:** `CPU_RESOURCE|ANECompilerService`

### corecaptured_2026-04-15-034331_Davids-MacBook.diag
- **Category:** DIAGNOSTIC
- **Process:** corecaptured
- **Signature:** `DIAGNOSTIC|corecaptured`

### ResetCounter-2026-04-15-173337.diag
- **Category:** DIAGNOSTIC
- **Process:** 
- **Signature:** `DIAGNOSTIC`

### ditto_2026-04-08-181207_Davids-MacBook.diag
- **Category:** DIAGNOSTIC
- **Process:** ditto
- **Signature:** `DIAGNOSTIC|ditto`

### system_installd_2026-04-10-034207_Davids-MacBook.diag
- **Category:** DIAGNOSTIC
- **Process:** system
- **Signature:** `DIAGNOSTIC|system`
