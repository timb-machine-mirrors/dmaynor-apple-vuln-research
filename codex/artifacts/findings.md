# Apple Silicon Security Research Findings

This report is maintained automatically by `crash_research_loop.py`.
            ## com.apple.driver.AppleJPEGDriver:a4a72cfd3d39

            - First seen: `2026-04-15 17:33:11.67 -0400`
            - Report source: `/Library/Logs/DiagnosticReports/panic-full-2026-04-15-173311.0002.panic`
            - Process: `kernel_task`
            - Faulting module: `com.apple.driver.AppleJPEGDriver`
            - Faulting binary: `/System/Library/Extensions/AppleJPEGDriver.kext`
            - Analysis target: `com.apple.driver.AppleJPEGDriver extracted from /Users/dmaynor/code/apple-vuln-research/artifacts/kernelcache-25E253-arm64e.macho`
            - Module kind: `kext`
            - Fault address: `0xfffffe003ed68f14`
            - Finding status: `probable`
            - Bug class: `null dereference`
            - Severity: `high`
            - Ghidra status: `ok`
            - Function: `resize`
            - Function entry: `fffffe0009210e6c`

            ### Root Cause Analysis

            The fault address is near zero, which is consistent with a missing pointer validation before dereference. Ghidra recovered `/* std::vector<unsigned int, std::allocator<unsigned int> >::resize(unsigned long) */` from `resize` at `fffffe0009210e6c`, which anchors the likely failing code path. The translated crash PC lands inside a vector resize path that allocates or extends backing storage and then zero-fills new elements. The crash-site instruction was `fffffe0009210f14 str wzr,[x10], #0x4`, so the fault occurred on a store into the computed destination buffer. Crash metadata reports `panic(cpu 3 caller 0xfffffe004185f434): Kernel data abort. at pc 0xfffffe003ed68f14, lr 0x73f7fe003ed68ee4 (saved state: 0xfffffe5c02dc7470)`, which is folded into the triage decision.

            ### Crash Context

            - Exception type: `kernel panic`
            - Exception summary: `panic(cpu 3 caller 0xfffffe004185f434): Kernel data abort. at pc 0xfffffe003ed68f14, lr 0x73f7fe003ed68ee4 (saved state: 0xfffffe5c02dc7470)`
            - Signal: `unknown`
            - Key metadata: `{"loaded_kexts": "1", "panicked_task": "433 pages, 1 threads: pid 58575: iokit_discovery_fuzz\nPanicked thread: 0xfffffe1f46c8ee80, backtrace: 0xfffffe5c02dc6a00, tid: 541326\n\t\t  lr: 0xfffffe0040f2f244  fp: 0xfffffe5c02dc6aa0\n\t\t  lr: 0xfffffe00410d6f58  fp: 0xfffffe5c02dc6b10\n\t\t  lr: 0xfffffe00410d4eec  fp: 0xfffffe5c02dc6bd0\n\t\t  lr: 0xfffffe0040edde2c  fp: 0xfffffe5c02dc6be0\n\t\t  lr: 0xfffffe0040f2f58c  fp: 0xfffffe5c02dc6f80\n\t\t  lr: 0xfffffe0040f2eb84  fp: 0xfffffe5c02dc7150\n\t\t  lr: 0xfffffe0041850150  fp: 0xfffffe5c02dc7170\n\t\t  lr: 0xfffffe004185f434  fp: 0xfffffe5c02dc72f0\n\t\t  lr: 0xfffffe00410d6d90  fp: 0xfffffe5c02dc7390\n\t\t  lr: 0xfffffe00410d5200  fp: 0xfffffe5c02dc7450\n\t\t  lr: 0xfffffe0040edde2c  fp: 0xfffffe5c02dc7460\n\t\t  lr: 0xfffffe003ed68f14  fp: 0xfffffe5c02dc77f0\n\t\t  lr: 0xfffffe003ed68ab8  fp: 0xfffffe5c02dc7870\n\t\t  lr: 0xfffffe0041794084  fp: 0xfffffe5c02dc78a0\n\t\t  lr: 0xfffffe004179436c  fp: 0xfffffe5c02dc7a30\n\t\t  lr: 0xfffffe0041092e18  fp: 0xfffffe5c02dc7b50\n\t\t  lr: 0xfffffe0040f5f128  fp: 0xfffffe5c02dc7bf0\n\t\t  lr: 0xfffffe0040f0a0ac  fp: 0xfffffe5c02dc7c50\n\t\t  lr: 0xfffffe0040f1fd2c  fp: 0xfffffe5c02dc7ca0\n\t\t  lr: 0xfffffe0040f202b4  fp: 0xfffffe5c02dc7da0\n\t\t  lr: 0xfffffe00410cf394  fp: 0xfffffe5c02dc7e50\n\t\t  lr: 0xfffffe00410d54a8  fp: 0xfffffe5c02dc7f10\n\t\t  lr: 0xfffffe0040edde2c  fp: 0xfffffe5c02dc7f20\n\t\t  lr: 0x0000000180c3fc34  fp: 0x0000000000000000\n      Kernel Extensions in backtrace:\n         com.apple.driver.AppleJPEGDriver(7.7.9)[44530213-6160-3DB4-9987-BC76BCBE423D]@0xfffffe003ed5d9b0->0xfffffe003ed8519b\n            dependency: com.apple.driver.AppleARMPlatform(1.0.2)[5DA29013-052B-37DE-83A7-BE38F6B2243F]@0xfffffe003e4b19b0->0xfffffe003e504d73\n            dependency: com.apple.iokit.CoreAnalyticsFamily(1)[2DB7AFBD-4AD8-32A9-9C49-BE889D959F2B]@0xfffffe003f67c250->0xfffffe003f684c27\n            dependency: com.apple.iokit.IOSurface(393.5.7)[FF2F8375-AC77-319C-B2EB-D557AFA9951F]@0xfffffe0040345070->0xfffffe0040374e53\n\n\nlast started kext at 3573334840: com.apple.filesystems.autofs\t3.0 (addr 0xfffffe003d762600, size 5927)\nloaded kexts: (skipped, see boot kernelcache)\n\n\","}`

            ### Stack Summary

            - `com.apple.driver.AppleJPEGDriver(7.7.9)[44530213-6160-3DB4-9987-BC76BCBE423D]@0xfffffe003ed5d9b0->0xfffffe003ed8519b`
- `dependency: com.apple.driver.AppleARMPlatform(1.0.2)[5DA29013-052B-37DE-83A7-BE38F6B2243F]@0xfffffe003e4b19b0->0xfffffe003e504d73`
- `dependency: com.apple.iokit.CoreAnalyticsFamily(1)[2DB7AFBD-4AD8-32A9-9C49-BE889D959F2B]@0xfffffe003f67c250->0xfffffe003f684c27`
- `dependency: com.apple.iokit.IOSurface(393.5.7)[FF2F8375-AC77-319C-B2EB-D557AFA9951F]@0xfffffe0040345070->0xfffffe0040374e53`
- `last started kext at 3573334840: com.apple.filesystems.autofs	3.0 (addr 0xfffffe003d762600, size 5927)`

            ### Decompiled Function

            ```c
            /* WARNING: Control flow encountered bad instruction data */
/* std::vector<unsigned int, std::allocator<unsigned int> >::resize(unsigned long) */

void __thiscall
std::vector<unsigned_int,std::allocator<unsigned_int>>::resize
          (vector<unsigned_int,std::allocator<unsigned_int>> *this,ulong param_1)

{
  code *pcVar1;
  undefined4 *puVar2;
  int iVar3;
  ulong uVar4;
  long lVar5;
  ulong uVar6;
  ulong uVar7;
  undefined4 *puVar8;
  long lVar9;
  undefined4 *puVar10;
  ulong unaff_x30;

  lVar5 = *(long *)this;
  puVar2 = *(undefined4 **)(this + 8);
  lVar9 = (long)puVar2 - lVar5;
  uVar6 = lVar9 >> 2;
  if (uVar6 < param_1) {
    uVar6 = param_1 - uVar6;
    if ((ulong)(*(long *)(this + 0x10) - (long)puVar2 >> 2) < uVar6) {
      uVar4 = *(long *)(this + 0x10) - lVar5;
      uVar7 = (long)uVar4 >> 1;
      if (uVar7 <= param_1) {
        uVar7 = param_1;
      }
      if (0x7ffffffffffffffb < uVar4) {
        uVar7 = 0x3fffffffffffffff;
      }
      if (uVar7 >> 0x3e != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0x800,0xfffffe0009210fec);
        (*pcVar1)();
      }
      uVar4 = func_0xfffffe000bb4b1d4(uVar7 * 4);
      puVar2 = (undefined4 *)(uVar4 + (long)(int)lVar9);
      if (lVar9 != (int)lVar9) {
        puVar2 = (undefined4 *)(uVar4 + lVar9 & 0xffffffffffff | 0x2bad000000000000);
      }
      lVar5 = uVar6 * 4;
      puVar10 = puVar2 + uVar6;
      puVar8 = puVar2;
      if ((((ulong)puVar2 ^ (ulong)puVar10) & 0xffc0000000000000) != 0) {
        puVar10 = (undefined4 *)((ulong)puVar10 & 0xffffffffffff | 0xc8a2000000000000);
      }
      do {
        *puVar8 = 0;
        lVar5 = lVar5 + -4;
        puVar8 = puVar8 + 1;
      } while (lVar5 != 0);
      uVar6 = uVar4 + uVar7 * 4;
      if (((uVar4 ^ uVar6) & 0xffc0000000000000) != 0) {
        uVar6 = uVar6 & 0xffffffffffff | 0xc8a2000000000000;
      }
      lVar5 = *(long *)this;
      uVar7 = (ulong)(*(long *)(this + 8) - lVar5) >> 2;
      lVar9 = uVar7 * -4;
      iVar3 = (int)lVar9;
      uVar4 = (long)puVar2 + (long)iVar3;
      if (lVar9 - iVar3 != 0) {
        uVar4 = (ulong)(puVar2 + -uVar7) & 0xffffffffffff | 0x2bad000000000000;
      }
      func_0xfffffe000b380bf0(uVar4,lVar5);
      *(ulong *)this = uVar4;
      *(undefined4 **)(this + 8) = puVar10;
      *(ulong *)(this + 0x10) = uVar6;
      if (lVar5 != 0) {
        if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) == 0) {
                    /* WARNING: Bad instruction - Truncating control flow here */
          halt_baddata();
        }
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe0009210f94);
        (*pcVar1)();
      }
    }
    else {
      lVar5 = uVar6 * 4;
      puVar10 = puVar2 + uVar6;
      if ((((ulong)puVar2 ^ (ulong)puVar10) & 0xffc0000000000000) != 0) {
        puVar10 = (undefined4 *)((ulong)puVar10 & 0xffffffffffff | 0xc8a2000000000000);
      }
      do {
        *puVar2 =
/* truncated */
            ```

            ### Nearby Instructions

            ```asm
            fffffe0009210e6c pacibsp
fffffe0009210e70 stp x24,x23,[sp, #-0x40]!
fffffe0009210e74 stp x22,x21,[sp, #0x10]
fffffe0009210e78 stp x20,x19,[sp, #0x20]
fffffe0009210e7c stp x29,x30,[sp, #0x30]
fffffe0009210e80 add x29,sp,#0x30
fffffe0009210e84 mov x19,x0
fffffe0009210e88 ldp x9,x8,[x0]
fffffe0009210e8c sub x21,x8,x9
fffffe0009210e90 asr x10,x21,#0x2
fffffe0009210e94 cmp x1,x21, ASR #0x2
fffffe0009210e98 b.ls 0xfffffe0009210f98
fffffe0009210e9c sub x22,x1,x10
fffffe0009210ea0 ldr x10,[x19, #0x10]
fffffe0009210ea4 sub x11,x10,x8
fffffe0009210ea8 cmp x22,x11, ASR #0x2
fffffe0009210eac b.ls 0xfffffe0009210fac
fffffe0009210eb0 orr x8,xzr,#0x7ffffffffffffffc
fffffe0009210eb4 sub x9,x10,x9
fffffe0009210eb8 asr x10,x9,#0x1
fffffe0009210ebc cmp x10,x1
fffffe0009210ec0 csel x10,x10,x1,hi
fffffe0009210ec4 cmp x9,x8
fffffe0009210ec8 mov x8,#0x3fffffffffffffff
fffffe0009210ecc csel x8,x10,x8,cc
fffffe0009210ed0 lsr x9,x8,#0x3e
fffffe0009210ed4 cbnz x9,0xfffffe0009210fe8
fffffe0009210ed8 lsl x20,x8,#0x2
fffffe0009210edc mov x0,x20
fffffe0009210ee0 bl 0xfffffe000bb4b1d4
fffffe0009210ee4 cmp x21,w21, SXTW 
fffffe0009210ee8 add x8,x0,w21, SXTW 
fffffe0009210eec add x16,x0,x21
fffffe0009210ef0 movk x16,#0x2bad, LSL #48
fffffe0009210ef4 csel x8,x8,x16,eq
fffffe0009210ef8 lsl x9,x22,#0x2
fffffe0009210efc add x22,x8,x9
fffffe0009210f00 eor x16,x8,x22
fffffe0009210f04 tst x16,#-0x40000000000000
fffffe0009210f08 b.eq 0xfffffe0009210f10
fffffe0009210f0c movk x22,#0xc8a2, LSL #48
fffffe0009210f10 mov x10,x8
fffffe0009210f14 str wzr,[x10], #0x4
fffffe0009210f18 subs x9,x9,#0x4
fffffe0009210f1c b.ne 0xfffffe0009210f14
fffffe0009210f20 add x23,x0,x20
fffffe0009210f24 eor x16,x0,x23
fffffe0009210f28 tst x16,#-0x40000000000000
fffffe0009210f2c b.eq 0xfffffe0009210f34
fffffe0009210f30 movk x23,#0xc8a2, LSL #48
fffffe0009210f34 ldp x20,x9,[x19]
fffffe0009210f38 sub x2,x9,x20
fffffe0009210f3c neg x9,x2, LSR #0x2
fffffe0009210f40 lsl x9,x9,#0x2
fffffe0009210f44 cmp x9,w9, SXTW 
fffffe0009210f48 add x21,x8,w9, SXTW 
fffffe0009210f4c add x16,x8,x9
fffffe0009210f50 movk x16,#0x2bad, LSL #48
fffffe0009210f54 csel x21,x21,x16,eq
fffffe0009210f58 mov x0,x21
fffffe0009210f5c mov x1,x20
fffffe0009210f60 bl 0xfffffe000b380bf0
fffffe0009210f64 stp x21,x22,[x19]
fffffe0009210f68 str x23,[x19, #0x10]
fffffe0009210f6c cbz x20,0xfffffe0009210fd4
fffffe0009210f70 mov x0,x20
fffffe0009210f74 ldp x29,x30,[sp, #0x30]
fffffe0009210f78 ldp x20,x19,[sp, #0x20]
fffffe0009210f7c ldp x22,x21,[sp, #0x10]
fffffe0009210f80 ldp x24,x23,[sp], #0x40
fffffe0009210f84 autibsp
fffffe0009210f88 eor x16,x30,x30, LSL #0x1
fffffe0009210f8c tbz x16,#0x3e,0xfffffe0009210f94
fffffe0009210f90 brk #0xc471
fffffe0009210f94 b 0xfffffe000bb4b1f4
fffffe0009210f98 cmp x1,x10
fffffe0009210f9c b.cs 0xfffffe0009210fd4
fffffe0009210fa0 add x8,x9,x1, LSL #0x2
fffffe0009210fa4 str x8,[x19, #0x8]
fffffe0009210fa8 b 0xfffffe0009210fd4
fffffe0009210fac lsl x9,x22,#0x2
fffffe0009210fb0 add x10,x8,x9
fffffe0009210fb4 eor x16,x8,x10
fffffe0009210fb8 tst x16,#-0x40000000000000
fffffe0009210fbc b.eq 0xfffffe0009210fc4
fffffe0009210fc0 movk x10,#0xc8a2, LSL #48
fffffe0009210fc4 str wzr,[x8], #0x4
fffffe0009210fc8 subs x9,x9,#0x4
fffffe0009210fcc b.ne 0xfffffe0009210fc4
fffffe0009210fd0 str x10,[x19, #0x8]
fffffe0009210fd4 ldp x29,x30,[sp, #0x30]
fffffe0009210fd8 ldp x20,x19,[sp, #0x20]
fffffe0009210fdc ldp x22,x21,[sp, #0x10]
fffffe0009210fe0 ldp x24,x23,[sp], #0x40
fffffe0009210fe4 retab
fffffe0009210fe8 brk #0x800
            ```

            ### Additional Test Inputs

            - Sweep element-count and size arguments across 0, 1, current length, growth-threshold, and near-overflow values to stress reallocation and zero-fill loops.
- Mutate requests that grow containers from empty or partially initialized state, especially after allocation failure or interrupted setup paths.
- Probe initialization and teardown paths with partially constructed objects and invalid handle lifetimes.

            ### Autonomous Follow-up Jobs

            - `succeeded` `Safe selector minimization` — Found 63 interesting selectors: [0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12]. Artifacts: `/Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/com.apple.driver.AppleJPEGDriver_a4a72cfd3d39/applejpeg-safe-selector-probe`. Command: `/Users/dmaynor/code/apple-vuln-research/tools/custom/iokit-discovery-fuzzer/jpeg_selector_probe --range 0 63 --output /Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/com.apple.driver.AppleJPEGDriver_a4a72cfd3d39/applejpeg-safe-selector-probe/selector_probe.json`.
- `succeeded` `Safe gated-path probe` — Exit 0. === Safe Probe Mode === [+] AppleJPEGDriver opened (conn=0x1e0b) [*] initializeDecoder (sel 0): 0x0 (SUCCESS) Artifacts: `/Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/com.apple.driver.AppleJPEGDriver_a4a72cfd3d39/applejpeg-safe-probe`. Command: `/Users/dmaynor/code/apple-vuln-research/tools/custom/iokit-discovery-fuzzer/v047_jpeg_poc --probe`.

            ### Notes

            - Using kernelcache-backed extraction path for com.apple.driver.AppleJPEGDriver.
- Translated crash PC 0xfffffe003ed68f14 using load base 0xfffffe003ed5d9b0 -> 0xfffffe0009210f14.

## campaign:usb-uvdm-uarp

- Kind: `campaign`
- First queued: `2026-04-16T02:31:11.691776+00:00`
- Target cluster: `AppleUVDM / UARP USB-C PD`
- Analysis target: `USB-C PD/UVDM + UARP updater cluster`
- Finding status: `campaign`
- Priority: `high`

### Why This Target

This campaign focuses on the USB-C PD/UARP/UVDM stack instead of generic USB host parsing. The always-on surface on this host is the UARP updater cluster, which exposes multiple reachable mach services under report-only sandboxes while mediating firmware-update and PD-controller flows. The kernel-side UVDM branch is treated as attach-dependent: prior platform enumeration showed AppleUVDM/DataEP nodes on Port 1, but the live sweep may report zero matches when that transport is not currently active. The goal is to turn either branch into a concrete crash that the main pipeline can attribute and, for drivers, decompile automatically.

### Planned Inputs

- Probe reachable UARP and MobileAccessoryUpdater mach services with empty dictionaries, command keys, and short-lived async connections.
- Sweep the live registry names `AppleUVDM`, `DataEP1`, `DataEP2`, and `AppleUVDMAceInterface` when present to identify selectors that accept malformed struct input.
- Treat zero-match UVDM sweeps as a host-state signal rather than a tool failure, and pivot effort toward the always-on UARP updater services until the transport becomes active.
- Avoid direct `AppleHPMUserClient` fuzzing until a mediated path or entitlement bypass exists, because raw HPM opens are already known to be gated on this host.

### Autonomous Follow-up Jobs

- `running` `UARP XPC surface probe` — Map which UARP and MobileAccessoryUpdater mach services stay alive or reject malformed empty-dictionary traffic from an unprivileged client. Artifacts: `/Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/campaign_usb-uvdm-uarp/usb-uarp-xpc-probe`. Command: `/Users/dmaynor/code/apple-vuln-research/tools/custom/uarp-probe/uarp_xpc_probe2`.
- `queued` `Accessory updater XPC probe` — Exercise the accessible accessory updater endpoints without invoking bless, mount, or NVRAM mutation. Artifacts: `/Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/campaign_usb-uvdm-uarp/usb-uarp-bless-probe`. Command: `/Users/dmaynor/code/apple-vuln-research/tools/custom/uarp-probe/uarp_bless_probe_v2`.
- `queued` `UVDM transport name sweep` — Run narrow selector fuzzing against the live registry name `AppleUVDM` instead of relying on class-based matching for the UVDM stack. Artifacts: `/Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/campaign_usb-uvdm-uarp/usb-uvdm-transport-name-fuzz`. Command: `zsh /Users/dmaynor/code/apple-vuln-research/codex/tools/run_usb_name_fuzz.sh --name AppleUVDM --selectors 0-24 --output /Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/campaign_usb-uvdm-uarp/usb-uvdm-transport-name-fuzz/results.json`.
- `queued` `UVDM DataEP1 name sweep` — Run narrow selector fuzzing against the live registry name `DataEP1` instead of relying on class-based matching for the UVDM stack. Artifacts: `/Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/campaign_usb-uvdm-uarp/usb-uvdm-endpoint1-name-fuzz`. Command: `zsh /Users/dmaynor/code/apple-vuln-research/codex/tools/run_usb_name_fuzz.sh --name DataEP1 --selectors 0-24 --output /Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/campaign_usb-uvdm-uarp/usb-uvdm-endpoint1-name-fuzz/results.json`.
- `queued` `UVDM DataEP2 name sweep` — Run narrow selector fuzzing against the live registry name `DataEP2` instead of relying on class-based matching for the UVDM stack. Artifacts: `/Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/campaign_usb-uvdm-uarp/usb-uvdm-endpoint2-name-fuzz`. Command: `zsh /Users/dmaynor/code/apple-vuln-research/codex/tools/run_usb_name_fuzz.sh --name DataEP2 --selectors 0-24 --output /Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/campaign_usb-uvdm-uarp/usb-uvdm-endpoint2-name-fuzz/results.json`.
- `queued` `UVDM ACE interface name sweep` — Run narrow selector fuzzing against the live registry name `AppleUVDMAceInterface` instead of relying on class-based matching for the UVDM stack. Artifacts: `/Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/campaign_usb-uvdm-uarp/usb-uvdm-ace-name-fuzz`. Command: `zsh /Users/dmaynor/code/apple-vuln-research/codex/tools/run_usb_name_fuzz.sh --name AppleUVDMAceInterface --selectors 0-24 --output /Users/dmaynor/code/apple-vuln-research/codex/artifacts/followup-jobs/campaign_usb-uvdm-uarp/usb-uvdm-ace-name-fuzz/results.json`.

### Notes

- Direct `AppleHPMUserClient` opens are already known to be permission-gated on this host, so the campaign starts with UARP and conditionally active UVDM nodes rather than the raw HPM userclient.
- Campaign jobs are safe probes or narrow selector sweeps; they do not intentionally invoke bless, mount, NVRAM writes, or broad all-services fuzzing.

