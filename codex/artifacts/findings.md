# Apple Silicon Security Research Findings

This report is maintained automatically by `crash_research_loop.py`.

            ## com.apple.driver.AppleJPEGDriver:a4a72cfd3d39

            - First seen: `2026-04-15 17:33:11.67 -0400`
            - Report source: `/Library/Logs/DiagnosticReports/panic-full-2026-04-15-173311.0002.panic`
            - Process: `kernel_task`
            - Faulting module: `com.apple.driver.AppleJPEGDriver`
            - Faulting binary: `/System/Library/Extensions/AppleJPEGDriver.kext`
            - Module kind: `kext`
            - Fault address: `0xfffffe003ed68f14`
            - Finding status: `candidate`
            - Bug class: `null dereference`
            - Severity: `high`
            - Ghidra status: `skipped-nonimportable-bundle`
            - Function: `unresolved`
            - Function entry: `unknown`

            ### Root Cause Analysis

            The fault address is near zero, which is consistent with a missing pointer validation before dereference. Static confirmation is still pending because Ghidra did not return a decompiled function for this crash yet. Crash metadata reports `panic(cpu 3 caller 0xfffffe004185f434): Kernel data abort. at pc 0xfffffe003ed68f14, lr 0x73f7fe003ed68ee4 (saved state: 0xfffffe5c02dc7470)`, which is folded into the triage decision.

            ### Crash Context

            - Exception type: `kernel panic`
            - Exception summary: `panic(cpu 3 caller 0xfffffe004185f434): Kernel data abort. at pc 0xfffffe003ed68f14, lr 0x73f7fe003ed68ee4 (saved state: 0xfffffe5c02dc7470)`
            - Signal: `unknown`
            - Key metadata: `{"loaded_kexts": "1", "panicked_task": "433 pages, 1 threads: pid 58575: iokit_discovery_fuzz\\nPanicked thread: 0xfffffe1f46c8ee80, backtrace: 0xfffffe5c02dc6a00, tid: 541326\\n\\t\\t  lr: 0xfffffe0040f2f244  fp: 0xfffffe5c02dc6aa0\\n\\t\\t  lr: 0xfffffe00410d6f58  fp: 0xfffffe5c02dc6b10\\n\\t\\t  lr: 0xfffffe00410d4eec  fp: 0xfffffe5c02dc6bd0\\n\\t\\t  lr: 0xfffffe0040edde2c  fp: 0xfffffe5c02dc6be0\\n\\t\\t  lr: 0xfffffe0040f2f58c  fp: 0xfffffe5c02dc6f80\\n\\t\\t  lr: 0xfffffe0040f2eb84  fp: 0xfffffe5c02dc7150\\n\\t\\t  lr: 0xfffffe0041850150  fp: 0xfffffe5c02dc7170\\n\\t\\t  lr: 0xfffffe004185f434  fp: 0xfffffe5c02dc72f0\\n\\t\\t  lr: 0xfffffe00410d6d90  fp: 0xfffffe5c02dc7390\\n\\t\\t  lr: 0xfffffe00410d5200  fp: 0xfffffe5c02dc7450\\n\\t\\t  lr: 0xfffffe0040edde2c  fp: 0xfffffe5c02dc7460\\n\\t\\t  lr: 0xfffffe003ed68f14  fp: 0xfffffe5c02dc77f0\\n\\t\\t  lr: 0xfffffe003ed68ab8  fp: 0xfffffe5c02dc7870\\n\\t\\t  lr: 0xfffffe0041794084  fp: 0xfffffe5c02dc78a0\\n\\t\\t  lr: 0xfffffe004179436c  fp: 0xfffffe5c02dc7a30\\n\\t\\t  lr: 0xfffffe0041092e18  fp: 0xfffffe5c02dc7b50\\n\\t\\t  lr: 0xfffffe0040f5f128  fp: 0xfffffe5c02dc7bf0\\n\\t\\t  lr: 0xfffffe0040f0a0ac  fp: 0xfffffe5c02dc7c50\\n\\t\\t  lr: 0xfffffe0040f1fd2c  fp: 0xfffffe5c02dc7ca0\\n\\t\\t  lr: 0xfffffe0040f202b4  fp: 0xfffffe5c02dc7da0\\n\\t\\t  lr: 0xfffffe00410cf394  fp: 0xfffffe5c02dc7e50\\n\\t\\t  lr: 0xfffffe00410d54a8  fp: 0xfffffe5c02dc7f10\\n\\t\\t  lr: 0xfffffe0040edde2c  fp: 0xfffffe5c02dc7f20\\n\\t\\t  lr: 0x0000000180c3fc34  fp: 0x0000000000000000\\n      Kernel Extensions in backtrace:\\n         com.apple.driver.AppleJPEGDriver(7.7.9)[44530213-6160-3DB4-9987-BC76BCBE423D]@0xfffffe003ed5d9b0->0xfffffe003ed8519b\\n            dependency: com.apple.driver.AppleARMPlatform(1.0.2)[5DA29013-052B-37DE-83A7-BE38F6B2243F]@0xfffffe003e4b19b0->0xfffffe003e504d73\\n            dependency: com.apple.iokit.CoreAnalyticsFamily(1)[2DB7AFBD-4AD8-32A9-9C49-BE889D959F2B]@0xfffffe003f67c250->0xfffffe003f684c27\\n            dependency: com.apple.iokit.IOSurface(393.5.7)[FF2F8375-AC77-319C-B2EB-D557AFA9951F]@0xfffffe0040345070->0xfffffe0040374e53\\n\\n\\nlast started kext at 3573334840: com.apple.filesystems.autofs\\t3.0 (addr 0xfffffe003d762600, size 5927)\\nloaded kexts: (skipped, see boot kernelcache)\\n\\n\","}`

            ### Stack Summary

            - `com.apple.driver.AppleJPEGDriver(7.7.9)[44530213-6160-3DB4-9987-BC76BCBE423D]@0xfffffe003ed5d9b0->0xfffffe003ed8519b`
- `dependency: com.apple.driver.AppleARMPlatform(1.0.2)[5DA29013-052B-37DE-83A7-BE38F6B2243F]@0xfffffe003e4b19b0->0xfffffe003e504d73`
- `dependency: com.apple.iokit.CoreAnalyticsFamily(1)[2DB7AFBD-4AD8-32A9-9C49-BE889D959F2B]@0xfffffe003f67c250->0xfffffe003f684c27`
- `dependency: com.apple.iokit.IOSurface(393.5.7)[FF2F8375-AC77-319C-B2EB-D557AFA9951F]@0xfffffe0040345070->0xfffffe0040374e53`
- `last started kext at 3573334840: com.apple.filesystems.autofs	3.0 (addr 0xfffffe003d762600, size 5927)`

            ### Decompiled Function

            ```c
            Ghidra did not return decompiled output.
            ```

            ### Nearby Instructions

            ```asm
            No nearby instructions captured.
            ```

            ### Additional Test Inputs

            - Probe initialization and teardown paths with partially constructed objects and invalid handle lifetimes.

            ### Notes

            - Resolved path is a driver bundle without an importable on-disk Mach-O: /System/Library/Extensions/AppleJPEGDriver.kext

