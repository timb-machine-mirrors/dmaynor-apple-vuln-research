// ============================================
// AppleT8140MCC Test/Debug Interface Functions
// Filtered for: test, debug, enableDataStream,
//   mcc_debug, userClient, externalMethod,
//   dataCollection, dataStream
// ============================================

// ==== [TEST/DEBUG] operator.delete @ 0xfffffe00081460f0 ====
// Size: 1 bytes

/* MCDataStream::operator delete(void*, unsigned long)::kalloc_type_view_249 */

void MCDataStream::operator_delete(void *param_1,ulong param_2)

{
  code *pcVar1;
  
                    /* WARNING: Does not return */
  pcVar1 = (code *)UndefinedInstructionException(0,0xfffffe00081460f0);
  (*pcVar1)();
}



// ==== [TEST/DEBUG] operator.new @ 0xfffffe0008146270 ====
// Size: 1 bytes

/* MCDataStream::operator new(unsigned long)::kalloc_type_view_249 */

void * __thiscall MCDataStream::operator_new(MCDataStream *this,ulong param_1)

{
  code *pcVar1;
  
                    /* WARNING: Does not return */
  pcVar1 = (code *)UndefinedInstructionException(0,0xfffffe0008146270);
  (*pcVar1)();
}



// ==== [TEST/DEBUG] operator.delete @ 0xfffffe00081462b0 ====
// Size: 1 bytes

/* MCDataStream::operator delete(void*, unsigned long)::kalloc_type_view_249 */

void MCDataStream::operator_delete(void *param_1,ulong param_2)

{
  code *pcVar1;
  
                    /* WARNING: Does not return */
  pcVar1 = (code *)UndefinedInstructionException(0,0xfffffe00081462b0);
  (*pcVar1)();
}



// ==== [TEST/DEBUG] create @ 0xfffffe00097fb118 ====
// Size: 100 bytes

/* MemCacheEvent::create(MCClient*, MCDataStreamId, unsigned int) */

void MemCacheEvent::create(undefined8 param_1,undefined4 param_2,undefined4 param_3)

{
  long lVar1;
  
  lVar1 = (**(code **)(gMetaClass + 0xa8))();
  if (lVar1 != 0) {
    *(undefined4 *)(lVar1 + 0x20) = param_2;
    *(undefined4 *)(lVar1 + 0x24) = param_3;
    *(undefined8 *)(lVar1 + 0x28) = param_1;
    return;
  }
                    /* WARNING: Subroutine does not return */
  create();
}



// ==== [TEST/DEBUG] start @ 0xfffffe00097fb2b8 ====
// Size: 1880 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe00097fb804) */
/* WARNING: Removing unreachable block (ram,0xfffffe00097fb514) */
/* AppleMemCacheControllerV2::start(IOService*) */

undefined8 __thiscall
AppleMemCacheControllerV2::start(AppleMemCacheControllerV2 *this,IOService *param_1)

{
  long *plVar1;
  long *plVar2;
  long *plVar3;
  long *plVar4;
  undefined *puVar5;
  undefined *puVar6;
  code *pcVar7;
  int iVar8;
  undefined4 uVar9;
  uint uVar10;
  uint uVar11;
  undefined8 uVar12;
  long lVar13;
  IOService *pIVar14;
  MCPolicyMgr *this_00;
  long *plVar15;
  int *piVar16;
  char *pcVar17;
  long *plVar18;
  void *pvVar19;
  uint *puVar20;
  long lVar21;
  undefined8 *puVar22;
  long *plVar23;
  undefined8 uStack_168;
  uint local_4c;
  uint local_48;
  uint local_44;
  
  local_48 = 0;
  (**(code **)(*(long *)this + 0x290))(this,"IOUserClientClass","AppleMCCUserClientV2");
  uVar12 = func_0xfffffe000bbe7740();
  *(undefined8 *)(this + 0x140) = uVar12;
  *(undefined8 *)(this + 0xa8) = 0;
  *(undefined8 *)(this + 0xa0) = 0;
  *(undefined8 *)(this + 0xb8) = 0;
  *(undefined8 *)(this + 0xb0) = 0;
  *(undefined8 *)(this + 200) = 0;
  *(undefined8 *)(this + 0xc0) = 0;
  *(undefined8 *)(this + 0xd8) = 0;
  *(undefined8 *)(this + 0xd0) = 0;
  *(undefined8 *)(this + 0xe8) = 0;
  *(undefined8 *)(this + 0xe0) = 0;
  *(undefined8 *)(this + 0xf8) = 0;
  *(undefined8 *)(this + 0xf0) = 0;
  *(undefined8 *)(this + 0x108) = 0;
  *(undefined8 *)(this + 0x100) = 0;
  *(undefined8 *)(this + 0x118) = 0;
  *(undefined8 *)(this + 0x110) = 0;
  *(undefined8 *)(this + 0x128) = 0;
  *(undefined8 *)(this + 0x120) = 0;
  *(undefined8 *)(this + 0x138) = 0;
  *(undefined8 *)(this + 0x130) = 0;
  uVar12 = func_0xfffffe000b46c470(clientNotifyThread,this,2,1);
  *(undefined8 *)(this + 0x148) = uVar12;
  *(AppleMemCacheControllerV2 **)(this + 0x378) = this + 0x378;
  *(AppleMemCacheControllerV2 **)(this + 0x380) = this + 0x378;
  uVar12 = func_0xfffffe000bb87694();
  *(undefined8 *)(this + 0x388) = uVar12;
  func_0xfffffe000b9b8e8c(&sysctl__debug_mcc_debug);
  lVar13 = func_0xfffffe000bbf0828(this,periodicTracer);
  *(long *)(this + 0x158) = lVar13;
  if (lVar13 == 0) {
    if ((_gMccDebug != 0) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "Failed to setup timer for periodic tracing\n"), DAT_fffffe000c445029 != '\0')) {
      pcVar17 = "%s:%d: Failed to setup timer for periodic tracing\n\n";
      goto LAB_fffffe00097fb478;
    }
  }
  else {
    iVar8 = (**(code **)(**(long **)(this + 0x140) + 0x160))(*(long **)(this + 0x140),lVar13);
    if (((iVar8 != 0) && (_gMccDebug != 0)) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to add timer to workloop\n"),
       DAT_fffffe000c445029 != '\0')) {
      pcVar17 = "%s:%d: Failed to add timer to workloop\n\n";
LAB_fffffe00097fb478:
      func_0xfffffe000bb86ffc(pcVar17);
    }
  }
  lVar13 = func_0xfffffe000bb8f038("IODeviceTree:/arm-io/pmp/iop-pmp-nub",0,0,0,0);
  *(long *)(this + 0x98) = lVar13;
  if (lVar13 == 0) {
    uVar12 = func_0xfffffe000bb8f038("IODeviceTree:/arm-io/pmp0/iop-pmp0-nub",0,0,0,0);
    *(undefined8 *)(this + 0x98) = uVar12;
  }
  local_44 = 0;
  local_4c = 0;
  (**(code **)(*(long *)this + 0x8e8))(this,"pmp_ptd_db_reg_idx",this + 0x3c8,this + 0x3d0);
  pIVar14 = (IOService *)
            (**(code **)(*(long *)this + 0x8e8))
                      (*(long *)this + 0x8e8,this,"pmp_ptd_update_reg_idx",this + 0x3d8,this + 0x3e0
                      );
  if ((*(long *)(this + 0x3d0) == 0) == (*(long *)(this + 0x3e0) == 0)) {
    pIVar14 = (IOService *)(**(code **)(*(long *)this + 0x8f0))(this,&local_4c);
    if ((int)pIVar14 != 0) goto LAB_fffffe00097fb9fc;
    this_00 = (MCPolicyMgr *)func_0xfffffe000bb865b4(MCPolicyMgr::operator_new);
    lVar13 = MCPolicyMgr::MCPolicyMgr(this_00,(IOService *)this,local_4c);
    *(long *)(this + 0x90) = lVar13;
    pIVar14 = (IOService *)0x0;
    if (lVar13 == 0) goto LAB_fffffe00097fba00;
    iVar8 = func_0xfffffe000bcb1a88("mcc_analyze",&local_44,4);
    if (iVar8 == 1) {
      configurePeriodicTracer((uint)this,1);
    }
    *(undefined4 *)(this + 0x370) = 0xffffffff;
    uVar12 = (**(code **)(*(long *)param_1 + 0x2d8))(param_1,"disable-mcc");
    plVar15 = (long *)func_0xfffffe000bb10a08(uVar12,*(undefined8 *)PTR_DAT_fffffe00081414d8);
    if ((plVar15 != (long *)0x0) &&
       (piVar16 = (int *)(**(code **)(*plVar15 + 0x198))(), *piVar16 != 0)) {
      *(undefined4 *)(this + 0x370) = 0;
    }
    iVar8 = func_0xfffffe000bcb1a88("-disable_mcc",&local_44,4);
    if (iVar8 == 1) {
      *(undefined4 *)(this + 0x370) = 0;
      if (((_gMccDebug & 0xfe) != 0) &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "Found -disable_mcc in boot-args, will skip switching to M$ into cache mode"),
         DAT_fffffe000c445029 != '\0')) {
        pcVar17 = 
        "%s:%d: Found -disable_mcc in boot-args, will skip switching to M$ into cache mode\n";
LAB_fffffe00097fb790:
        func_0xfffffe000bb86ffc(pcVar17);
      }
    }
    else {
      iVar8 = func_0xfffffe000bcb1a88("mcc_clampwaycount",&local_44,4);
      uVar10 = local_44;
      if (iVar8 == 1) {
        *(uint *)(this + 0x370) = local_44;
        uVar11 = (**(code **)(*(long *)this + 0x900))(this);
        if (uVar11 < uVar10) {
          uVar9 = (**(code **)(*(long *)this + 0x900))(this);
          *(undefined4 *)(this + 0x370) = uVar9;
        }
        if (((_gMccDebug & 0xfe) != 0) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "Found mcc_clampwaycount in boot-args. Way count clamped to %d ways\n"),
           DAT_fffffe000c445029 != '\0')) {
          pcVar17 = "%s:%d: Found mcc_clampwaycount in boot-args. Way count clamped to %d ways\n\n";
          goto LAB_fffffe00097fb790;
        }
      }
    }
    DAT_fffffe000c445098 = this;
    func_0xfffffe000b9b8e8c();
    puVar22 = (undefined8 *)(**(long **)(this + 0x90) + 0x70);
    (*(code *)*puVar22)(puVar22,*(long **)(this + 0x90),notifyClients,this,0);
    uVar10 = (**(code **)(*(long *)this + 0x938))(*(long *)this + 0x938,this);
    *(uint *)(this + 0x3c0) = uVar10;
    if (((100 < uVar10) && (*(undefined4 *)(this + 0x3c0) = 100, (_gMccDebug & 0xfe) != 0)) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "Limiting data collection counters to %d\n"), DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Limiting data collection counters to %d\n\n");
    }
    lVar13 = MemCacheCommandQueue::create((IOService *)this,sendCommandToPMP);
    *(long *)(this + 0x3f8) = lVar13;
    pIVar14 = (IOService *)0x0;
    if (lVar13 == 0) goto LAB_fffffe00097fba04;
    plVar15 = (long *)(**(code **)(*(long *)this + 0x6b8))(this);
    pIVar14 = (IOService *)(**(code **)(*plVar15 + 0x160))(plVar15,*(undefined8 *)(this + 0x3f8));
    if ((int)pIVar14 == 0) {
      getMCCProperty(this,"dcs-enable-thermal-loop",(char *)0x0,&local_48);
      if (local_48 == 0) {
LAB_fffffe00097fb9bc:
        uVar12 = (**(code **)(PTR_DAT_fffffe0008141510 + 0x600))(this,param_1);
        return uVar12;
      }
      if ((2 < _gMccDebug) &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Enabling DCS thermal control loop \n")
         , DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: Enabling DCS thermal control loop \n\n");
      }
      pIVar14 = (IOService *)getPTDIdx(this,"ptd-ranges-smc",(uint *)(this + 0x3f0),(uint *)0x0);
      if ((int)pIVar14 == 0) {
        (**(code **)(*(long *)this + 0x988))(this,param_1);
        goto LAB_fffffe00097fb9bc;
      }
      goto LAB_fffffe00097fba0c;
    }
  }
  else {
    pIVar14 = (IOService *)start(pIVar14);
LAB_fffffe00097fb9fc:
    pIVar14 = (IOService *)start(pIVar14);
LAB_fffffe00097fba00:
    pIVar14 = (IOService *)start(pIVar14);
LAB_fffffe00097fba04:
    pIVar14 = (IOService *)start(pIVar14);
  }
  pIVar14 = (IOService *)start(pIVar14);
LAB_fffffe00097fba0c:
  plVar15 = (long *)start(pIVar14);
  plVar18 = (long *)(**(code **)(*plVar15 + 0x6b8))();
  pvVar19 = (void *)(**(code **)(*plVar18 + 0x158))();
  if ((int)pvVar19 != 0) {
    lVar13 = clientNotifyThread(pvVar19);
    uStack_168 = 0;
    iVar8 = (**(code **)(**(long **)(lVar13 + 0x90) + 0x88))();
    puVar6 = PTR_DAT_fffffe0008141568;
    puVar5 = PTR_DAT_fffffe0008141520;
    if (iVar8 != 0) {
      uVar10 = 0;
      do {
        puVar20 = (uint *)(**(code **)(**(long **)(lVar13 + 0x90) + 0x80))
                                    (*(long **)(lVar13 + 0x90),uVar10);
        lVar21 = (**(code **)(**(long **)(lVar13 + 0x90) + 0x50))
                           (*(long **)(lVar13 + 0x90),*puVar20);
        if (lVar21 == 0) {
          if ((_gMccDebug != 0) &&
             (func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,puVar5,0,
                         "Failed to to find data stream object for stream %d\n"),
             DAT_fffffe000c445029 != '\0')) {
            func_0xfffffe000bb86ffc("%s:%d: Failed to to find data stream object for stream %d\n\n")
            ;
          }
        }
        else {
          (**(code **)(**(long **)(lVar13 + 0x90) + 0xc0))
                    (*(long **)(lVar13 + 0x90),lVar21,&uStack_168);
          uVar11 = *puVar20;
          if (0x40 < uVar11) {
                    /* WARNING: Subroutine does not return */
            periodicTracer();
          }
          if ((*(uint *)puVar6 & 0xfffffff7) != 0) {
            func_0xfffffe000b946590(uVar11 * 4 + 0x61d0300,uStack_168,0,0,0,0);
            uVar11 = *puVar20;
          }
          lVar21 = (ulong)uVar11 * 8;
          plVar15 = (long *)(lVar13 + 0x160 + (long)(int)lVar21);
          if (lVar21 != (int)lVar21) {
            plVar15 = (long *)(lVar13 + 0x160 + lVar21 & 0xffffffffffffU | 0x2bad000000000000);
          }
          if (*plVar15 != 0) {
            func_0xfffffe000bc4ee6c(*plVar15,uStack_168);
          }
        }
        uVar10 = uVar10 + 1;
        uVar11 = (**(code **)(**(long **)(lVar13 + 0x90) + 0x88))();
      } while (uVar10 < uVar11);
    }
    uVar12 = (**(code **)(**(long **)(lVar13 + 0x158) + 0x1f0))
                       (*(long **)(lVar13 + 0x158),*(undefined4 *)(lVar13 + 0x150));
    return uVar12;
  }
  func_0xfffffe000b417230(plVar15[0x71]);
  puVar5 = PTR_DAT_fffffe0008141520;
  plVar18 = plVar15 + 0x6f;
  plVar23 = (long *)plVar15[0x6f];
  if (plVar18 != plVar23) {
    do {
      plVar3 = (long *)plVar23[2];
      plVar4 = (long *)plVar23[3];
      plVar1 = plVar15 + 0x70;
      if (plVar3 != plVar18) {
        plVar1 = plVar3 + 3;
      }
      plVar2 = plVar18;
      if (plVar4 != plVar18) {
        plVar2 = plVar4 + 2;
      }
      if ((long *)*plVar1 != plVar23 || (long *)*plVar2 != plVar23) {
                    /* WARNING: Does not return */
        pcVar7 = (code *)SoftwareBreakpoint(0xbffd,0xfffffe00097fbc1c);
        (*pcVar7)();
      }
      if (plVar3 == plVar18) {
        plVar15[0x70] = (long)plVar4;
      }
      else {
        plVar3[3] = (long)plVar4;
      }
      if (plVar4 == plVar18) {
        *plVar18 = (long)plVar3;
      }
      else {
        plVar4[2] = (long)plVar3;
      }
      plVar23[2] = 0;
      plVar23[3] = 0;
      func_0xfffffe000b41862c(plVar15[0x71]);
      if ((_gMccDebug & 0xfc) != 0) {
        func_0xfffffe000897ecdc(plVar23[5]);
        MCDataStream::getStreamName((int)plVar23[4]);
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,puVar5,0,"Notifying client \'%s\' on stream \'%s\'. Size: 0x%x\n");
        if (DAT_fffffe000c445029 != '\0') {
          func_0xfffffe000897ecdc(plVar23[5]);
          MCDataStream::getStreamName((int)plVar23[4]);
          func_0xfffffe000bb86ffc("%s:%d: Notifying client \'%s\' on stream \'%s\'. Size: 0x%x\n\n")
          ;
        }
      }
      func_0xfffffe000897ed24(plVar23[5],(int)plVar23[4],*(undefined4 *)((long)plVar23 + 0x24));
      (**(code **)(*plVar23 + 0x28))(plVar23);
      func_0xfffffe000b417230(plVar15[0x71]);
      plVar23 = (long *)plVar15[0x6f];
    } while (plVar18 != plVar23);
  }
  func_0xfffffe000b41862c(plVar15[0x71]);
  return 0;
}



// ==== [TEST/DEBUG] clientNotifyThread @ 0xfffffe00097fba10 ====
// Size: 528 bytes

/* AppleMemCacheControllerV2::clientNotifyThread(void*) */

undefined8 AppleMemCacheControllerV2::clientNotifyThread(void *param_1)

{
  long *plVar1;
  long *plVar2;
  long *plVar3;
  long *plVar4;
  undefined *puVar5;
  undefined *puVar6;
  code *pcVar7;
  int iVar8;
  uint uVar9;
  long *plVar10;
  void *pvVar11;
  long lVar12;
  uint *puVar13;
  long lVar14;
  undefined8 uVar15;
  uint uVar16;
  long *plVar17;
  undefined8 uStack_f8;
  
  plVar10 = (long *)(**(code **)(*(long *)param_1 + 0x6b8))();
  pvVar11 = (void *)(**(code **)(*plVar10 + 0x158))();
  if ((int)pvVar11 != 0) {
    lVar12 = clientNotifyThread(pvVar11);
    uStack_f8 = 0;
    iVar8 = (**(code **)(**(long **)(lVar12 + 0x90) + 0x88))();
    puVar6 = PTR_DAT_fffffe0008141568;
    puVar5 = PTR_DAT_fffffe0008141520;
    if (iVar8 != 0) {
      uVar16 = 0;
      do {
        puVar13 = (uint *)(**(code **)(**(long **)(lVar12 + 0x90) + 0x80))
                                    (*(long **)(lVar12 + 0x90),uVar16);
        lVar14 = (**(code **)(**(long **)(lVar12 + 0x90) + 0x50))
                           (*(long **)(lVar12 + 0x90),*puVar13);
        if (lVar14 == 0) {
          if ((_gMccDebug != 0) &&
             (func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,puVar5,0,
                         "Failed to to find data stream object for stream %d\n"),
             DAT_fffffe000c445029 != '\0')) {
            func_0xfffffe000bb86ffc("%s:%d: Failed to to find data stream object for stream %d\n\n")
            ;
          }
        }
        else {
          (**(code **)(**(long **)(lVar12 + 0x90) + 0xc0))
                    (*(long **)(lVar12 + 0x90),lVar14,&uStack_f8);
          uVar9 = *puVar13;
          if (0x40 < uVar9) {
                    /* WARNING: Subroutine does not return */
            periodicTracer();
          }
          if ((*(uint *)puVar6 & 0xfffffff7) != 0) {
            func_0xfffffe000b946590(uVar9 * 4 + 0x61d0300,uStack_f8,0,0,0,0);
            uVar9 = *puVar13;
          }
          lVar14 = (ulong)uVar9 * 8;
          plVar10 = (long *)(lVar12 + 0x160 + (long)(int)lVar14);
          if (lVar14 != (int)lVar14) {
            plVar10 = (long *)(lVar12 + 0x160 + lVar14 & 0xffffffffffffU | 0x2bad000000000000);
          }
          if (*plVar10 != 0) {
            func_0xfffffe000bc4ee6c(*plVar10,uStack_f8);
          }
        }
        uVar16 = uVar16 + 1;
        uVar9 = (**(code **)(**(long **)(lVar12 + 0x90) + 0x88))();
      } while (uVar16 < uVar9);
    }
    uVar15 = (**(code **)(**(long **)(lVar12 + 0x158) + 0x1f0))
                       (*(long **)(lVar12 + 0x158),*(undefined4 *)(lVar12 + 0x150));
    return uVar15;
  }
  func_0xfffffe000b417230(*(undefined8 *)((long)param_1 + 0x388));
  puVar5 = PTR_DAT_fffffe0008141520;
  plVar10 = (long *)((long)param_1 + 0x378);
  plVar17 = *(long **)((long)param_1 + 0x378);
  if (plVar10 != plVar17) {
    do {
      plVar3 = (long *)plVar17[2];
      plVar4 = (long *)plVar17[3];
      plVar1 = (long *)((long)param_1 + 0x380);
      if (plVar3 != plVar10) {
        plVar1 = plVar3 + 3;
      }
      plVar2 = plVar10;
      if (plVar4 != plVar10) {
        plVar2 = plVar4 + 2;
      }
      if ((long *)*plVar1 != plVar17 || (long *)*plVar2 != plVar17) {
                    /* WARNING: Does not return */
        pcVar7 = (code *)SoftwareBreakpoint(0xbffd,0xfffffe00097fbc1c);
        (*pcVar7)();
      }
      if (plVar3 == plVar10) {
        *(long *)((long)param_1 + 0x380) = (long)plVar4;
      }
      else {
        plVar3[3] = (long)plVar4;
      }
      if (plVar4 == plVar10) {
        *plVar10 = (long)plVar3;
      }
      else {
        plVar4[2] = (long)plVar3;
      }
      plVar17[2] = 0;
      plVar17[3] = 0;
      func_0xfffffe000b41862c(*(undefined8 *)((long)param_1 + 0x388));
      if ((_gMccDebug & 0xfc) != 0) {
        func_0xfffffe000897ecdc(plVar17[5]);
        MCDataStream::getStreamName((int)plVar17[4]);
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,puVar5,0,"Notifying client \'%s\' on stream \'%s\'. Size: 0x%x\n");
        if (DAT_fffffe000c445029 != '\0') {
          func_0xfffffe000897ecdc(plVar17[5]);
          MCDataStream::getStreamName((int)plVar17[4]);
          func_0xfffffe000bb86ffc("%s:%d: Notifying client \'%s\' on stream \'%s\'. Size: 0x%x\n\n")
          ;
        }
      }
      func_0xfffffe000897ed24(plVar17[5],(int)plVar17[4],*(undefined4 *)((long)plVar17 + 0x24));
      (**(code **)(*plVar17 + 0x28))(plVar17);
      func_0xfffffe000b417230(*(undefined8 *)((long)param_1 + 0x388));
      plVar17 = *(long **)((long)param_1 + 0x378);
    } while (plVar10 != plVar17);
  }
  func_0xfffffe000b41862c(*(undefined8 *)((long)param_1 + 0x388));
  return 0;
}



// ==== [TEST/DEBUG] periodicTracer @ 0xfffffe00097fbc20 ====
// Size: 564 bytes

/* AppleMemCacheControllerV2::periodicTracer() */

void __thiscall AppleMemCacheControllerV2::periodicTracer(AppleMemCacheControllerV2 *this)

{
  AppleMemCacheControllerV2 *pAVar1;
  undefined *puVar2;
  undefined *puVar3;
  int iVar4;
  uint uVar5;
  uint *puVar6;
  long lVar7;
  uint uVar8;
  undefined8 local_68;
  
  local_68 = 0;
  iVar4 = (**(code **)(**(long **)(this + 0x90) + 0x88))();
  puVar3 = PTR_DAT_fffffe0008141568;
  puVar2 = PTR_DAT_fffffe0008141520;
  if (iVar4 != 0) {
    uVar8 = 0;
    do {
      puVar6 = (uint *)(**(code **)(**(long **)(this + 0x90) + 0x80))(*(long **)(this + 0x90),uVar8)
      ;
      lVar7 = (**(code **)(**(long **)(this + 0x90) + 0x50))(*(long **)(this + 0x90),*puVar6);
      if (lVar7 == 0) {
        if (_gMccDebug != '\0') {
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,puVar2,0,"Failed to to find data stream object for stream %d\n");
          if (DAT_fffffe000c445029 != '\0') {
            func_0xfffffe000bb86ffc("%s:%d: Failed to to find data stream object for stream %d\n\n")
            ;
          }
        }
      }
      else {
        (**(code **)(**(long **)(this + 0x90) + 0xc0))(*(long **)(this + 0x90),lVar7,&local_68);
        uVar5 = *puVar6;
        if (0x40 < uVar5) {
                    /* WARNING: Subroutine does not return */
          periodicTracer();
        }
        if ((*(uint *)puVar3 & 0xfffffff7) != 0) {
          func_0xfffffe000b946590(uVar5 * 4 + 0x61d0300,local_68,0,0,0,0);
          uVar5 = *puVar6;
        }
        lVar7 = (ulong)uVar5 * 8;
        pAVar1 = this + (long)(int)lVar7 + 0x160;
        if (lVar7 != (int)lVar7) {
          pAVar1 = (AppleMemCacheControllerV2 *)
                   ((ulong)(this + lVar7 + 0x160) & 0xffffffffffff | 0x2bad000000000000);
        }
        if (*(long *)pAVar1 != 0) {
          func_0xfffffe000bc4ee6c(*(long *)pAVar1,local_68);
        }
      }
      uVar8 = uVar8 + 1;
      uVar5 = (**(code **)(**(long **)(this + 0x90) + 0x88))();
    } while (uVar8 < uVar5);
  }
  (**(code **)(**(long **)(this + 0x158) + 0x1f0))
            (*(long **)(this + 0x158),*(undefined4 *)(this + 0x150));
  return;
}



// ==== [TEST/DEBUG] setWayClampCount @ 0xfffffe00097fbfdc ====
// Size: 244 bytes

/* AppleMemCacheControllerV2::setWayClampCount(sysctl_oid*, void*, int, sysctl_req*) */

undefined8
AppleMemCacheControllerV2::setWayClampCount
          (sysctl_oid *param_1,void *param_2,int param_3,sysctl_req *param_4)

{
  int iVar1;
  undefined8 uVar2;
  long lVar3;
  code *pcVar4;
  undefined8 local_28;
  
  if (param_2 == (void *)0x0) {
    return 2;
  }
  local_28 = 0;
  if (*(long *)(param_4 + 0x30) == 0) {
    pcVar4 = *(code **)(*(long *)param_2 + 0x8a0);
    lVar3 = 0;
  }
  else {
    iVar1 = func_0xfffffe000bcb3cb0(0,param_2,param_3);
    if (iVar1 == 0) {
      return 0xe;
    }
    uVar2 = (**(code **)(param_4 + 0x48))(param_4,(long)&local_28 + 4,4);
    if ((int)uVar2 != 0) {
      return uVar2;
    }
    pcVar4 = *(code **)(*(long *)param_2 + 0x8a0);
    lVar3 = (long)&local_28 + 4;
  }
  iVar1 = (*pcVar4)(param_2,&local_28,lVar3);
  if (iVar1 != 0) {
    return 0xe;
  }
  uVar2 = (**(code **)(param_4 + 0x28))(param_4,&local_28,4);
  return uVar2;
}



// ==== [TEST/DEBUG] notifyClients @ 0xfffffe00097fc0d0 ====
// Size: 512 bytes

/* WARNING: Control flow encountered bad instruction data */
/* AppleMemCacheControllerV2::notifyClients(void*, MCDataStreamId, unsigned int) */

void __thiscall
AppleMemCacheControllerV2::notifyClients
          (AppleMemCacheControllerV2 *this,undefined8 param_2,undefined8 param_3,undefined8 param_4)

{
  AppleMemCacheControllerV2 *pAVar1;
  AppleMemCacheControllerV2 *pAVar2;
  code *pcVar3;
  bool bVar4;
  int iVar5;
  int iVar6;
  long *plVar7;
  ulong uVar8;
  long lVar9;
  AppleMemCacheControllerV2 *pAVar10;
  long lVar11;
  long lVar12;
  bool bVar13;
  ulong unaff_x30;
  
  plVar7 = (long *)(**(code **)(*(long *)this + 0x6b8))();
  uVar8 = (**(code **)(*plVar7 + 0x158))();
  if ((uVar8 & 1) == 0) {
    notifyClients();
  }
  else {
    lVar9 = (**(code **)(**(long **)(this + 0x90) + 0x50))(*(long **)(this + 0x90),param_3);
    if (lVar9 == 0) {
      return;
    }
    lVar9 = (**(code **)(**(long **)(this + 0x90) + 0x78))(*(long **)(this + 0x90),lVar9);
    if (lVar9 != 0) {
      bVar13 = false;
      pAVar1 = this + 0x378;
      lVar12 = 0;
      do {
        while ((lVar11 = *(long *)(this + lVar12 * 8 + 0xa0), lVar11 != 0 &&
               ((iVar5 = func_0xfffffe000897ecfc(lVar11), iVar5 == 2 ||
                ((iVar5 = *(int *)(lVar9 + 4), iVar6 = func_0xfffffe000897ecf0(lVar11),
                 iVar5 == iVar6 && (iVar5 = func_0xfffffe000897ecfc(lVar11), iVar5 == 1))))))) {
          lVar11 = MemCacheEvent::create(lVar11,param_3,param_4);
          func_0xfffffe000b417230(*(undefined8 *)(this + 0x388));
          pAVar10 = *(AppleMemCacheControllerV2 **)(this + 0x380);
          pAVar2 = pAVar1;
          if (pAVar10 != pAVar1) {
            pAVar2 = pAVar10 + 0x10;
          }
          if (*(AppleMemCacheControllerV2 **)pAVar2 != pAVar1) {
                    /* WARNING: Does not return */
            pcVar3 = (code *)SoftwareBreakpoint(0xbffd,0xfffffe00097fc2c8);
            (*pcVar3)();
          }
          *(AppleMemCacheControllerV2 **)(lVar11 + 0x10) = pAVar1;
          *(AppleMemCacheControllerV2 **)(lVar11 + 0x18) = pAVar10;
          if (pAVar10 == pAVar1) {
            *(long *)pAVar1 = lVar11;
          }
          else {
            *(long *)(pAVar10 + 0x10) = lVar11;
          }
          *(long *)(this + 0x380) = lVar11;
          func_0xfffffe000b41862c(*(undefined8 *)(this + 0x388));
          bVar13 = true;
          bVar4 = lVar12 == 0x13;
          lVar12 = lVar12 + 1;
          if (bVar4) goto LAB_fffffe00097fc274;
        }
        lVar12 = lVar12 + 1;
      } while (lVar12 != 0x14);
      if (!bVar13) {
        return;
      }
LAB_fffffe00097fc274:
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar3 = (code *)SoftwareBreakpoint(0xc471,0xfffffe00097fc2a0);
        (*pcVar3)();
      }
                    /* WARNING: Bad instruction - Truncating control flow here */
      halt_baddata();
    }
  }
                    /* WARNING: Subroutine does not return */
  notifyClients();
}



// ==== [TEST/DEBUG] sendCommandToPMP @ 0xfffffe00097fc384 ====
// Size: 236 bytes

/* AppleMemCacheControllerV2::sendCommandToPMP(MemCacheCommand*, MemCacheCommandQueue*) */

void AppleMemCacheControllerV2::sendCommandToPMP
               (MemCacheCommand *param_1,MemCacheCommandQueue *param_2)

{
  code *pcVar1;
  long *plVar2;
  ulong unaff_x30;
  undefined1 auVar3 [16];
  
  plVar2 = (long *)(**(code **)(*(long *)param_1 + 0x6b8))();
  auVar3 = (**(code **)(*plVar2 + 0x158))();
  if (((ulong)auVar3._0_8_ & 1) == 0) {
                    /* WARNING: Subroutine does not return */
    sendCommandToPMP(auVar3._0_8_,auVar3._8_8_);
  }
  if ((4 < _gMccDebug) &&
     (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Sending command to PMP\n"),
     DAT_fffffe000c445029 != '\0')) {
    func_0xfffffe000bb86ffc("%s:%d: Sending command to PMP\n\n");
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe00097fc468);
    (*pcVar1)();
  }
  MCPolicyMgr::sendCommandToPMP
            (*(MCPolicyMgr **)(param_1 + 0x90),(memcache_cmd_entry *)(param_2 + 0x28));
  return;
}



// ==== [TEST/DEBUG] getPTDIdx @ 0xfffffe00097fc470 ====
// Size: 628 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe00097fc8e8) */
/* WARNING: Removing unreachable block (ram,0xfffffe00097fc898) */
/* WARNING: Removing unreachable block (ram,0xfffffe00097fc9ac) */
/* AppleMemCacheControllerV2::getPTDIdx(char const*, unsigned int*, unsigned int*) */

long __thiscall
AppleMemCacheControllerV2::getPTDIdx
          (AppleMemCacheControllerV2 *this,char *param_1,uint *param_2,uint *param_3)

{
  undefined8 *puVar1;
  int iVar2;
  uint uVar3;
  char *pcVar4;
  long *plVar5;
  undefined8 uVar6;
  long lVar7;
  long lVar8;
  long *plVar9;
  IOService *pIVar10;
  uint *puVar11;
  ulong uVar12;
  undefined1 auVar13 [16];
  uint local_44;
  
  auVar13._8_8_ = param_1;
  auVar13._0_8_ = this;
  local_44 = 0;
  if (param_1 == (char *)0x0) {
    auVar13 = getPTDIdx((char *)this,(uint *)0x0,param_2);
  }
  else if (param_2 != (uint *)0x0) {
    iVar2 = getMCCProperty(this,param_1,(char *)0x0,&local_44);
    if (iVar2 == 0) {
      plVar5 = *(long **)(this + 0x98);
      if (plVar5 == (long *)0x0) {
        return 0xe00002c0;
      }
      uVar6 = (**(code **)(*plVar5 + 0x2d8))(plVar5,"ptd-range");
      plVar5 = (long *)func_0xfffffe000bb10a08(uVar6,*(undefined8 *)PTR_DAT_fffffe00081414d8);
      if (plVar5 == (long *)0x0) {
        if (_gMccDebug == 0) {
          return 0xe00002f0;
        }
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to find pmp ptd-range property");
        if (DAT_fffffe000c445029 == '\0') {
          return 0xe00002f0;
        }
        pcVar4 = "%s:%d: Failed to find pmp ptd-range property\n";
      }
      else {
        lVar7 = (**(code **)(*plVar5 + 0x198))();
        uVar3 = (**(code **)(*plVar5 + 0x160))(plVar5);
        if (0x1f < uVar3) {
          uVar12 = (ulong)(uVar3 >> 5);
          puVar11 = (uint *)(lVar7 + 4);
          do {
            if (puVar11[-1] == local_44) {
              *param_2 = *puVar11;
              if (param_3 == (uint *)0x0) {
                return 0;
              }
              *param_3 = puVar11[1];
              return 0;
            }
            puVar11 = puVar11 + 8;
            uVar12 = uVar12 - 1;
          } while (uVar12 != 0);
        }
        if (_gMccDebug == 0) {
          return 0xe00002f0;
        }
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "Failed to find handle %d for property %s");
        if (DAT_fffffe000c445029 == '\0') {
          return 0xe00002f0;
        }
        pcVar4 = "%s:%d: Failed to find handle %d for property %s\n";
      }
    }
    else {
      if (_gMccDebug == 0) {
        return 0xe00002f0;
      }
      func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to get property %s");
      if (DAT_fffffe000c445029 == '\0') {
        return 0xe00002f0;
      }
      pcVar4 = "%s:%d: Failed to get property %s\n";
    }
    func_0xfffffe000bb86ffc(pcVar4);
    return 0xe00002f0;
  }
  auVar13 = getPTDIdx(auVar13._0_8_,auVar13._8_8_,param_2);
  lVar7 = auVar13._0_8_;
  if (*(long *)(lVar7 + 0x3e0) != 0) {
    lVar8 = lVar7;
    if ((4 < _gMccDebug) &&
       (lVar8 = func_0xfffffe000bb5d0b4
                          (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                           "writePTD: index: 0x%x msg:0x%08llx\n"), DAT_fffffe000c445029 != '\0')) {
      lVar8 = func_0xfffffe000bb86ffc("%s:%d: writePTD: index: 0x%x msg:0x%08llx\n\n");
    }
    *(uint **)(*(long *)(lVar7 + 0x3e0) + (ulong)(uint)(auVar13._8_4_ << 3)) = param_2;
    return lVar8;
  }
  auVar13 = writePTD(auVar13._0_4_,auVar13._8_8_);
  lVar7 = *(long *)(auVar13._0_8_ + 0x3d0);
  if (lVar7 != 0) {
    plVar5 = (long *)(lVar7 + (ulong)(uint)(auVar13._8_4_ << 4));
    lVar7 = *plVar5;
    if (param_2 != (uint *)0x0) {
      *(byte *)param_2 = (byte)((uint)plVar5[1] >> 1) & 1;
    }
    if ((4 < _gMccDebug) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"readPTD: index: 0x%x msg: 0x%08llx\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: readPTD: index: 0x%x msg: 0x%08llx\n\n");
    }
    return lVar7;
  }
  plVar5 = (long *)readPTDMsg(auVar13._0_4_,auVar13._8_8_);
  lVar7 = *(long *)(*plVar5 + 0x990);
  if ((lVar7 == 0) &&
     (lVar7 = func_0xfffffe000bb109dc
                        (plVar5,
                         __ZN25AppleMemCacheControllerV218handleDCSOdtsEventEP18IOTimerEventSource_vfpthunk_
                         ,0), lVar7 == 0)) {
    lVar7 = 0;
  }
  lVar7 = func_0xfffffe000bbf0828(plVar5,lVar7);
  plVar5[0x7d] = lVar7;
  if (lVar7 == 0) {
    pIVar10 = (IOService *)initDCSThermalLoop((IOService *)0x0);
  }
  else {
    plVar9 = (long *)(**(code **)(*plVar5 + 0x6b8))(plVar5);
    pIVar10 = (IOService *)(**(code **)(*plVar9 + 0x160))(plVar9,plVar5[0x7d]);
    if ((int)pIVar10 == 0) {
      puVar1 = (undefined8 *)(*(long *)plVar5[0x7d] + 0x200);
                    /* WARNING: Could not recover jumptable at 0xfffffe00097fc9b8. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      lVar7 = (*(code *)*puVar1)((long *)plVar5[0x7d],1,1000000000,puVar1);
      return lVar7;
    }
  }
  auVar13 = initDCSThermalLoop(pIVar10);
  puVar1 = (undefined8 *)(*auVar13._0_8_ + 0x990);
                    /* WARNING: Could not recover jumptable at 0xfffffe00097fc9f4. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  lVar7 = (*(code *)*puVar1)(auVar13._0_8_,auVar13._8_8_,puVar1);
  return lVar7;
}



// ==== [TEST/DEBUG] writePTD @ 0xfffffe00097fc6e4 ====
// Size: 180 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe00097fc8e8) */
/* WARNING: Removing unreachable block (ram,0xfffffe00097fc898) */
/* WARNING: Removing unreachable block (ram,0xfffffe00097fc9ac) */
/* AppleMemCacheControllerV2::writePTD(unsigned int, unsigned long long) const */

AppleMemCacheControllerV2 * __thiscall
AppleMemCacheControllerV2::writePTD(AppleMemCacheControllerV2 *this,uint param_1,ulonglong param_2)

{
  undefined8 *puVar1;
  AppleMemCacheControllerV2 *pAVar2;
  long *plVar3;
  long *plVar4;
  IOService *pIVar5;
  long lVar6;
  undefined1 auVar7 [16];
  
  if (*(long *)(this + 0x3e0) != 0) {
    pAVar2 = this;
    if ((4 < _gMccDebug) &&
       (pAVar2 = (AppleMemCacheControllerV2 *)
                 func_0xfffffe000bb5d0b4
                           (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                            "writePTD: index: 0x%x msg:0x%08llx\n"), DAT_fffffe000c445029 != '\0'))
    {
      pAVar2 = (AppleMemCacheControllerV2 *)
               func_0xfffffe000bb86ffc("%s:%d: writePTD: index: 0x%x msg:0x%08llx\n\n");
    }
    *(ulonglong *)(*(long *)(this + 0x3e0) + (ulong)(param_1 << 3)) = param_2;
    return pAVar2;
  }
  auVar7 = writePTD((uint)this,(ulong)param_1);
  lVar6 = *(long *)(auVar7._0_8_ + 0x3d0);
  if (lVar6 == 0) {
    plVar3 = (long *)readPTDMsg(auVar7._0_4_,auVar7._8_8_);
    lVar6 = *(long *)(*plVar3 + 0x990);
    if ((lVar6 == 0) &&
       (lVar6 = func_0xfffffe000bb109dc
                          (plVar3,
                           __ZN25AppleMemCacheControllerV218handleDCSOdtsEventEP18IOTimerEventSource_vfpthunk_
                           ,0), lVar6 == 0)) {
      lVar6 = 0;
    }
    lVar6 = func_0xfffffe000bbf0828(plVar3,lVar6);
    plVar3[0x7d] = lVar6;
    if (lVar6 == 0) {
      pIVar5 = (IOService *)initDCSThermalLoop((IOService *)0x0);
    }
    else {
      plVar4 = (long *)(**(code **)(*plVar3 + 0x6b8))(plVar3);
      pIVar5 = (IOService *)(**(code **)(*plVar4 + 0x160))(plVar4,plVar3[0x7d]);
      if ((int)pIVar5 == 0) {
        puVar1 = (undefined8 *)(*(long *)plVar3[0x7d] + 0x200);
                    /* WARNING: Could not recover jumptable at 0xfffffe00097fc9b8. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
        pAVar2 = (AppleMemCacheControllerV2 *)
                 (*(code *)*puVar1)((long *)plVar3[0x7d],1,1000000000,puVar1);
        return pAVar2;
      }
    }
    auVar7 = initDCSThermalLoop(pIVar5);
    puVar1 = (undefined8 *)(*auVar7._0_8_ + 0x990);
                    /* WARNING: Could not recover jumptable at 0xfffffe00097fc9f4. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    pAVar2 = (AppleMemCacheControllerV2 *)(*(code *)*puVar1)(auVar7._0_8_,auVar7._8_8_,puVar1);
    return pAVar2;
  }
  puVar1 = (undefined8 *)(lVar6 + (ulong)(uint)(auVar7._8_4_ << 4));
  pAVar2 = (AppleMemCacheControllerV2 *)*puVar1;
  if ((byte *)param_2 != (byte *)0x0) {
    *(byte *)param_2 = (byte)((uint)puVar1[1] >> 1) & 1;
  }
  if ((4 < _gMccDebug) &&
     (func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"readPTD: index: 0x%x msg: 0x%08llx\n"),
     DAT_fffffe000c445029 != '\0')) {
    func_0xfffffe000bb86ffc("%s:%d: readPTD: index: 0x%x msg: 0x%08llx\n\n");
  }
  return pAVar2;
}



// ==== [TEST/DEBUG] readPTDMsg @ 0xfffffe00097fc798 ====
// Size: 176 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe00097fc8e8) */
/* WARNING: Removing unreachable block (ram,0xfffffe00097fc898) */
/* WARNING: Removing unreachable block (ram,0xfffffe00097fc9ac) */
/* AppleMemCacheControllerV2::readPTDMsg(unsigned int, bool*) const */

undefined8 __thiscall
AppleMemCacheControllerV2::readPTDMsg(AppleMemCacheControllerV2 *this,uint param_1,bool *param_2)

{
  undefined8 *puVar1;
  long *plVar2;
  long *plVar3;
  IOService *pIVar4;
  undefined8 uVar5;
  long lVar6;
  undefined1 auVar7 [16];
  
  if (*(long *)(this + 0x3d0) != 0) {
    puVar1 = (undefined8 *)(*(long *)(this + 0x3d0) + (ulong)(param_1 << 4));
    uVar5 = *puVar1;
    if (param_2 != (bool *)0x0) {
      *param_2 = (bool)((byte)((uint)puVar1[1] >> 1) & 1);
    }
    if ((4 < _gMccDebug) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"readPTD: index: 0x%x msg: 0x%08llx\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: readPTD: index: 0x%x msg: 0x%08llx\n\n");
    }
    return uVar5;
  }
  plVar2 = (long *)readPTDMsg((uint)this,(bool *)(ulong)param_1);
  lVar6 = *(long *)(*plVar2 + 0x990);
  if ((lVar6 == 0) &&
     (lVar6 = func_0xfffffe000bb109dc
                        (plVar2,
                         __ZN25AppleMemCacheControllerV218handleDCSOdtsEventEP18IOTimerEventSource_vfpthunk_
                         ,0), lVar6 == 0)) {
    lVar6 = 0;
  }
  lVar6 = func_0xfffffe000bbf0828(plVar2,lVar6);
  plVar2[0x7d] = lVar6;
  if (lVar6 == 0) {
    pIVar4 = (IOService *)initDCSThermalLoop((IOService *)0x0);
  }
  else {
    plVar3 = (long *)(**(code **)(*plVar2 + 0x6b8))(plVar2);
    pIVar4 = (IOService *)(**(code **)(*plVar3 + 0x160))(plVar3,plVar2[0x7d]);
    if ((int)pIVar4 == 0) {
      puVar1 = (undefined8 *)(*(long *)plVar2[0x7d] + 0x200);
                    /* WARNING: Could not recover jumptable at 0xfffffe00097fc9b8. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      uVar5 = (*(code *)*puVar1)((long *)plVar2[0x7d],1,1000000000,puVar1);
      return uVar5;
    }
  }
  auVar7 = initDCSThermalLoop(pIVar4);
  puVar1 = (undefined8 *)(*auVar7._0_8_ + 0x990);
                    /* WARNING: Could not recover jumptable at 0xfffffe00097fc9f4. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  uVar5 = (*(code *)*puVar1)(auVar7._0_8_,auVar7._8_8_,puVar1);
  return uVar5;
}



// ==== [TEST/DEBUG] copyMCStreams @ 0xfffffe00097fcb68 ====
// Size: 328 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe00097fcc58) */
/* AppleMemCacheControllerV2::copyMCStreams(MCDataStreamConfig**, unsigned int*) */

undefined8 __thiscall
AppleMemCacheControllerV2::copyMCStreams
          (AppleMemCacheControllerV2 *this,MCDataStreamConfig **param_1,uint *param_2)

{
  long *plVar1;
  ulong uVar2;
  MCDataStreamConfig *pMVar3;
  undefined8 uVar4;
  
  if ((param_1 != (MCDataStreamConfig **)0x0) && (param_2 != (uint *)0x0)) {
    uVar4 = 0xe00002c0;
    plVar1 = *(long **)(this + 0x98);
    if (plVar1 != (long *)0x0) {
      uVar4 = (**(code **)(*plVar1 + 0x2d8))(plVar1,"mcache-stream");
      plVar1 = (long *)func_0xfffffe000bb10a08(uVar4,*(undefined8 *)PTR_DAT_fffffe00081414d8);
      if (plVar1 == (long *)0x0) {
        uVar4 = 0xe00002f0;
      }
      else {
        uVar2 = (**(code **)(*plVar1 + 0x160))();
        uVar2 = uVar2 & 0xffffffff;
        *param_2 = (uint)(uVar2 / 0x30);
        pMVar3 = (MCDataStreamConfig *)
                 func_0xfffffe000bb86dc0
                           (&copyMCStreams(MCDataStreamConfig**,unsigned_int*)::kalloc_type_view_366
                            ,((uVar2 / 0x30) * 2 + uVar2 / 0x30) * 0x10);
        *param_1 = pMVar3;
        uVar4 = (**(code **)(*plVar1 + 0x198))(*plVar1 + 0x198,plVar1);
        func_0xfffffe000b380bf0(pMVar3,uVar4,(ulong)*param_2 * 0x30);
        uVar4 = 0;
      }
    }
    return uVar4;
  }
                    /* WARNING: Subroutine does not return */
  copyMCStreams((MCDataStreamConfig **)this,(uint *)param_1);
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV221setWayClampCountGatedEPiS0__block_invoke @ 0xfffffe00097fcd7c ====
// Size: 488 bytes

undefined8 ____ZN25AppleMemCacheControllerV221setWayClampCountGatedEPiS0__block_invoke(long param_1)

{
  long *plVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  undefined4 uVar5;
  
  plVar1 = *(long **)(param_1 + 0x20);
  if (*(long *)(param_1 + 0x28) != 0) {
    if ((long *)plVar1[0x12] == (long *)0x0) {
      if (_gMccDebug == '\0') {
        return 0xe00002c9;
      }
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "Policy manager not available to clamp way count\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: Policy manager not available to clamp way count\n\n");
        return 0xe00002c9;
      }
      return 0xe00002c9;
    }
    iVar3 = (**(code **)(*(long *)plVar1[0x12] + 0xa8))();
    if (iVar3 != 0) {
      if (_gMccDebug == '\0') {
        return 0xe00002c7;
      }
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "Way count cannot be clamped when SRAM buffer is allocated\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc
                  ("%s:%d: Way count cannot be clamped when SRAM buffer is allocated\n\n");
        return 0xe00002c7;
      }
      return 0xe00002c7;
    }
    uVar2 = **(uint **)(param_1 + 0x28);
    *(uint *)(plVar1 + 0x6e) = uVar2;
    if ((uVar2 != 0xffffffff) && (uVar4 = (**(code **)(*plVar1 + 0x900))(plVar1), uVar4 < uVar2)) {
      uVar5 = (**(code **)(*plVar1 + 0x900))(plVar1);
      *(undefined4 *)(plVar1 + 0x6e) = uVar5;
    }
    (**(code **)(*plVar1 + 0x8a8))(plVar1,1);
  }
  if (*(undefined4 **)(param_1 + 0x30) != (undefined4 *)0x0) {
    **(undefined4 **)(param_1 + 0x30) = (int)plVar1[0x6e];
  }
  return 0;
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV223configurePeriodicTracerEjj_block_invoke @ 0xfffffe00097fd108 ====
// Size: 680 bytes

undefined8 ____ZN25AppleMemCacheControllerV223configurePeriodicTracerEjj_block_invoke(long param_1)

{
  long *plVar1;
  int iVar2;
  uint uVar3;
  uint *puVar4;
  undefined8 uVar5;
  char *pcVar6;
  long lVar7;
  long lVar8;
  uint uVar9;
  ulong uVar10;
  uint local_64 [5];
  
  lVar8 = *(long *)(param_1 + 0x20);
  iVar2 = *(int *)(param_1 + 0x28);
  *(int *)(lVar8 + 0x150) = iVar2;
  if (iVar2 == 0) {
    (**(code **)(**(long **)(lVar8 + 0x158) + 0x238))();
    if (_gMccDebug < 3) {
      return 0;
    }
    func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Periodic tracer is disabled\n")
    ;
    if (DAT_fffffe000c445029 == '\0') {
      return 0;
    }
    pcVar6 = "%s:%d: Periodic tracer is disabled\n\n";
  }
  else {
    local_64[4] = 0;
    (**(code **)(**(long **)(lVar8 + 0x90) + 0x90))(*(long **)(lVar8 + 0x90),local_64 + 4,0);
    local_64[0] = local_64[4] >> 7;
    local_64[1] = 0;
    local_64[2] = 0;
    local_64[3] = 0x80;
    iVar2 = (**(code **)(**(long **)(lVar8 + 0x90) + 0x88))();
    if (iVar2 != 0) {
      uVar9 = 0;
      do {
        puVar4 = (uint *)(**(code **)(**(long **)(lVar8 + 0x90) + 0x80))
                                   (*(long **)(lVar8 + 0x90),uVar9);
        uVar10 = (ulong)*puVar4;
        if (*puVar4 < 0x42) {
          lVar7 = uVar10 * 8;
          plVar1 = (long *)(lVar8 + 0x160 + (long)(int)lVar7);
          if (lVar7 - (int)lVar7 != 0) {
            plVar1 = (long *)(lVar8 + 0x160 + lVar7 & 0xffffffffffffU | 0x2bad000000000000);
          }
          if (*plVar1 == 0) {
            uVar5 = MCDataStream::getStreamName(uVar10);
            lVar7 = func_0xfffffe000bc4ec7c
                              (lVar8,2,uVar10 | 0x20000,uVar5,0x900820000000000,1,local_64);
            *plVar1 = lVar7;
            if (lVar7 != 0) {
              func_0xfffffe000bc5005c(lVar8,lVar7,"AMC Stats","DataStream Cache Usage");
            }
          }
        }
        uVar9 = uVar9 + 1;
        uVar3 = (**(code **)(**(long **)(lVar8 + 0x90) + 0x88))();
      } while (uVar9 < uVar3);
    }
    (**(code **)(**(long **)(lVar8 + 0x158) + 0x1f0))
              (*(long **)(lVar8 + 0x158),*(undefined4 *)(lVar8 + 0x150));
    if (_gMccDebug < 3) {
      return 0;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Periodic tracer interval set to %dms\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0;
    }
    pcVar6 = "%s:%d: Periodic tracer interval set to %dms\n\n";
  }
  func_0xfffffe000bb86ffc(pcVar6);
  return 0;
}



// ==== [TEST/DEBUG] getDataStreamName @ 0xfffffe00097fd3b0 ====
// Size: 280 bytes

/* AppleMemCacheControllerV2::getDataStreamName(unsigned int) */

undefined8 __thiscall
AppleMemCacheControllerV2::getDataStreamName(AppleMemCacheControllerV2 *this,uint param_1)

{
  code *pcVar1;
  int iVar2;
  uint uVar3;
  undefined4 *puVar4;
  MCDataStream *this_00;
  undefined8 uVar5;
  uint uVar6;
  ulong unaff_x30;
  
  iVar2 = (**(code **)(**(long **)(this + 0x90) + 0x88))();
  if (iVar2 != 0) {
    uVar6 = 0;
    do {
      puVar4 = (undefined4 *)
               (**(code **)(**(long **)(this + 0x90) + 0x80))(*(long **)(this + 0x90),uVar6);
      if (puVar4 != (undefined4 *)0x0) {
        for (uVar3 = puVar4[3]; uVar3 <= (uint)puVar4[4]; uVar3 = uVar3 + 1) {
          if (param_1 == uVar3) {
            this_00 = (MCDataStream *)
                      (**(code **)(**(long **)(this + 0x90) + 0x50))
                                (*(long **)(this + 0x90),*puVar4);
            if (this_00 == (MCDataStream *)0x0) {
              return 0;
            }
            if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
              pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe00097fd4b0);
              (*pcVar1)();
            }
            uVar5 = MCDataStream::getStreamName(this_00);
            return uVar5;
          }
        }
      }
      uVar6 = uVar6 + 1;
      uVar3 = (**(code **)(**(long **)(this + 0x90) + 0x88))();
    } while (uVar6 < uVar3);
  }
  return 0;
}



// ==== [TEST/DEBUG] registerClient @ 0xfffffe00097fd7f4 ====
// Size: 464 bytes

/* AppleMemCacheControllerV2::registerClient(MCClientInfo*, MCClient**) */

undefined8 __thiscall
AppleMemCacheControllerV2::registerClient
          (AppleMemCacheControllerV2 *this,MCClientInfo *param_1,MCClient **param_2)

{
  char *pcVar1;
  undefined8 uVar2;
  undefined *local_90;
  undefined8 local_88;
  code *local_80;
  undefined *local_78;
  undefined8 *puStack_70;
  AppleMemCacheControllerV2 *local_68;
  MCClientInfo *pMStack_60;
  MCClient **local_58;
  undefined8 local_50;
  undefined8 *puStack_48;
  undefined8 local_40;
  undefined8 local_38;
  
  puStack_48 = &local_50;
  local_50 = 0;
  local_40 = 0x2000000000;
  local_38 = 0;
  if ((param_1 == (MCClientInfo *)0x0) || (param_2 == (MCClient **)0x0)) {
    uVar2 = 0xe00002c2;
    if ((_gMccDebug == '\0') ||
       (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Invalid arguments\n"),
       DAT_fffffe000c445029 == '\0')) goto LAB_fffffe00097fd9a0;
    pcVar1 = "%s:%d: Invalid arguments\n\n";
  }
  else {
    if (*(uint *)param_1 < 0x14) {
      uVar2 = (**(code **)(*(long *)this + 0x6b8))();
      local_90 = PTR_DAT_fffffe00081414b0;
      local_88 = 0x42000000;
      local_80 = 
      ____ZN25AppleMemCacheControllerV214registerClientEP12MCClientInfoPP8MCClient_block_invoke;
      puStack_70 = &local_50;
      local_78 = &__block_descriptor_tmp_80;
      local_68 = this;
      pMStack_60 = param_1;
      local_58 = param_2;
      uVar2 = func_0xfffffe000bbe7968(uVar2,&local_90);
      goto LAB_fffffe00097fd9a0;
    }
    uVar2 = 0xe00002c2;
    if (_gMccDebug == '\0') goto LAB_fffffe00097fd9a0;
    func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Invalid client id %d\n");
    if (DAT_fffffe000c445029 == '\0') goto LAB_fffffe00097fd9a0;
    pcVar1 = "%s:%d: Invalid client id %d\n\n";
  }
  uVar2 = 0xe00002c2;
  func_0xfffffe000bb86ffc(pcVar1);
LAB_fffffe00097fd9a0:
  func_0xfffffe000bb6c130(&local_50,8);
  return uVar2;
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV214registerClientEP12MCClientInfoPP8MCClient_block_invoke @ 0xfffffe00097fd9c4 ====
// Size: 648 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe00097fdb1c) */
/* WARNING: Removing unreachable block (ram,0xfffffe00097fda74) */

undefined8
____ZN25AppleMemCacheControllerV214registerClientEP12MCClientInfoPP8MCClient_block_invoke
          (long param_1)

{
  long lVar1;
  undefined8 *puVar2;
  long *plVar3;
  long lVar4;
  long lVar5;
  undefined8 uVar6;
  
  lVar1 = *(long *)(param_1 + 0x28) + 0xa0;
  lVar4 = (ulong)**(uint **)(param_1 + 0x30) * 8;
  puVar2 = (undefined8 *)(lVar1 + (int)lVar4);
  if (lVar4 - (int)lVar4 != 0) {
    puVar2 = (undefined8 *)(lVar1 + lVar4 & 0xffffffffffffU | 0x2bad000000000000);
  }
  *(undefined8 *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18) = *puVar2;
  lVar4 = *(long *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18);
  if (lVar4 == 0) {
    uVar6 = func_0xfffffe000897ea68();
    *(undefined8 *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18) = uVar6;
    lVar4 = *(long *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18);
    if (lVar4 == 0) {
      uVar6 = 0xe00002c9;
      if ((_gMccDebug != '\0') &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "Failed to alloc/initialize client object\n"), DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: Failed to alloc/initialize client object\n\n");
        uVar6 = 0xe00002c9;
      }
    }
    else {
      uVar6 = 0;
      puVar2 = *(undefined8 **)(param_1 + 0x38);
      lVar5 = (ulong)**(uint **)(param_1 + 0x30) * 8;
      plVar3 = (long *)(lVar1 + (int)lVar5);
      if (lVar5 - (int)lVar5 != 0) {
        plVar3 = (long *)(lVar1 + lVar5 & 0xffffffffffffU | 0x2bad000000000000);
      }
      *plVar3 = lVar4;
      *puVar2 = *(undefined8 *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18);
    }
  }
  else {
    uVar6 = 0xe00002c2;
    if (_gMccDebug != '\0') {
      func_0xfffffe000897ecf0(lVar4);
      plVar3 = (long *)func_0xfffffe000897ed08
                                 (*(undefined8 *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18));
      (**(code **)(*plVar3 + 0x3a8))(*plVar3 + 0x3a8,plVar3,0);
      func_0xfffffe000897ecfc(*(undefined8 *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18));
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "Client for id %d is already registered. Name: %s callbackOption: %d \n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000897ecf0(*(undefined8 *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18));
        plVar3 = (long *)func_0xfffffe000897ed08
                                   (*(undefined8 *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18)
                                   );
        (**(code **)(*plVar3 + 0x3a8))(*plVar3 + 0x3a8,plVar3,0);
        func_0xfffffe000897ecfc(*(undefined8 *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18));
        func_0xfffffe000bb86ffc
                  ("%s:%d: Client for id %d is already registered. Name: %s callbackOption: %d \n\n"
                  );
      }
    }
  }
  return uVar6;
}



// ==== [TEST/DEBUG] enableDataStream @ 0xfffffe00097fdc70 ====
// Size: 192 bytes

/* AppleMemCacheControllerV2::enableDataStream(MCDataStreamInfoObject*, MCDataStream**) */

void __thiscall
AppleMemCacheControllerV2::enableDataStream
          (AppleMemCacheControllerV2 *this,MCDataStreamInfoObject *param_1,MCDataStream **param_2)

{
  undefined8 uVar1;
  undefined *local_68;
  undefined8 local_60;
  code *local_58;
  undefined *local_50;
  AppleMemCacheControllerV2 *pAStack_48;
  MCDataStreamInfoObject *local_40;
  MCDataStream **ppMStack_38;
  
  uVar1 = (**(code **)(*(long *)this + 0x6b8))();
  local_68 = PTR_DAT_fffffe00081414b0;
  local_60 = 0x40000000;
  local_58 = 
  ____ZN25AppleMemCacheControllerV216enableDataStreamEP22MCDataStreamInfoObjectPP12MCDataStream_block_invoke
  ;
  local_50 = &__block_descriptor_tmp_81;
  pAStack_48 = this;
  local_40 = param_1;
  ppMStack_38 = param_2;
  func_0xfffffe000bbe7968(&local_50,uVar1,&local_68);
  return;
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV216enableDataStreamEP22MCDataStreamInfoObjectPP12MCDataStream_block_invoke @ 0xfffffe00097fdd30 ====
// Size: 60 bytes

void ____ZN25AppleMemCacheControllerV216enableDataStreamEP22MCDataStreamInfoObjectPP12MCDataStream_block_invoke
               (long param_1)

{
  long *plVar1;
  undefined8 *puVar2;
  
  plVar1 = *(long **)(*(long *)(param_1 + 0x20) + 0x90);
  puVar2 = (undefined8 *)(*plVar1 + 0x58);
                    /* WARNING: Could not recover jumptable at 0xfffffe00097fdd68. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)*puVar2)(plVar1,*(undefined8 *)(param_1 + 0x28),*(undefined8 *)(param_1 + 0x30),puVar2);
  return;
}



// ==== [TEST/DEBUG] disableDataStream @ 0xfffffe00097fdd6c ====
// Size: 180 bytes

/* AppleMemCacheControllerV2::disableDataStream(MCDataStream*) */

void __thiscall
AppleMemCacheControllerV2::disableDataStream(AppleMemCacheControllerV2 *this,MCDataStream *param_1)

{
  undefined8 uVar1;
  undefined *local_50;
  undefined8 local_48;
  code *local_40;
  undefined *local_38;
  AppleMemCacheControllerV2 *pAStack_30;
  MCDataStream *local_28;
  
  uVar1 = (**(code **)(*(long *)this + 0x6b8))();
  local_50 = PTR_DAT_fffffe00081414b0;
  local_48 = 0x40000000;
  local_40 = ____ZN25AppleMemCacheControllerV217disableDataStreamEP12MCDataStream_block_invoke;
  local_38 = &__block_descriptor_tmp_82;
  pAStack_30 = this;
  local_28 = param_1;
  func_0xfffffe000bbe7968(&local_38,uVar1,&local_50);
  return;
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV217disableDataStreamEP12MCDataStream_block_invoke @ 0xfffffe00097fde20 ====
// Size: 52 bytes

void ____ZN25AppleMemCacheControllerV217disableDataStreamEP12MCDataStream_block_invoke(long param_1)

{
  long *plVar1;
  undefined8 *puVar2;
  
  plVar1 = *(long **)(*(long *)(param_1 + 0x20) + 0x90);
  puVar2 = (undefined8 *)(*plVar1 + 0x60);
                    /* WARNING: Could not recover jumptable at 0xfffffe00097fde50. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)*puVar2)(plVar1,*(undefined8 *)(param_1 + 0x28),puVar2);
  return;
}



// ==== [TEST/DEBUG] disableAllDataStreams @ 0xfffffe00097fde54 ====
// Size: 172 bytes

/* AppleMemCacheControllerV2::disableAllDataStreams() */

void __thiscall AppleMemCacheControllerV2::disableAllDataStreams(AppleMemCacheControllerV2 *this)

{
  undefined8 uVar1;
  undefined *local_48;
  undefined8 local_40;
  code *local_38;
  undefined *local_30;
  AppleMemCacheControllerV2 *pAStack_28;
  
  uVar1 = (**(code **)(*(long *)this + 0x6b8))();
  local_48 = PTR_DAT_fffffe00081414b0;
  local_40 = 0x40000000;
  local_38 = ____ZN25AppleMemCacheControllerV221disableAllDataStreamsEv_block_invoke;
  local_30 = &__block_descriptor_tmp_83;
  pAStack_28 = this;
  func_0xfffffe000bbe7968(&local_30,uVar1,&local_48);
  return;
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV221disableAllDataStreamsEv_block_invoke @ 0xfffffe00097fdf00 ====
// Size: 52 bytes

void ____ZN25AppleMemCacheControllerV221disableAllDataStreamsEv_block_invoke(long param_1)

{
  long *plVar1;
  undefined8 *puVar2;
  
  plVar1 = *(long **)(*(long *)(param_1 + 0x20) + 0x90);
  puVar2 = (undefined8 *)(*plVar1 + 0x68);
                    /* WARNING: Could not recover jumptable at 0xfffffe00097fdf30. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)*puVar2)(plVar1,puVar2);
  return;
}



// ==== [TEST/DEBUG] testMode @ 0xfffffe00097fdf34 ====
// Size: 180 bytes

/* AppleMemCacheControllerV2::testMode(bool) */

void __thiscall AppleMemCacheControllerV2::testMode(AppleMemCacheControllerV2 *this,bool param_1)

{
  undefined8 uVar1;
  undefined *local_50;
  undefined8 local_48;
  code *local_40;
  undefined *local_38;
  AppleMemCacheControllerV2 *pAStack_30;
  undefined1 local_28;
  
  uVar1 = (**(code **)(*(long *)this + 0x6b8))();
  local_50 = PTR_DAT_fffffe00081414b0;
  local_48 = 0x40000000;
  local_40 = ____ZN25AppleMemCacheControllerV28testModeEb_block_invoke;
  local_38 = &__block_descriptor_tmp_84;
  pAStack_30 = this;
  local_28 = param_1;
  func_0xfffffe000bbe7968(&local_38,uVar1,&local_50);
  return;
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV28testModeEb_block_invoke @ 0xfffffe00097fdfe8 ====
// Size: 64 bytes

void ____ZN25AppleMemCacheControllerV28testModeEb_block_invoke(long param_1)

{
  long *plVar1;
  undefined8 *puVar2;
  
  plVar1 = *(long **)(*(long *)(param_1 + 0x20) + 0x90);
  puVar2 = (undefined8 *)(*plVar1 + 0xb0);
                    /* WARNING: Could not recover jumptable at 0xfffffe00097fe024. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)*puVar2)(plVar1,*(byte *)(param_1 + 0x28) & 1,puVar2);
  return;
}



// ==== [TEST/DEBUG] enableDataStreamForTest @ 0xfffffe00097fe028 ====
// Size: 180 bytes

/* AppleMemCacheControllerV2::enableDataStreamForTest(MCDataStreamUCReq*) */

void __thiscall
AppleMemCacheControllerV2::enableDataStreamForTest
          (AppleMemCacheControllerV2 *this,MCDataStreamUCReq *param_1)

{
  undefined8 uVar1;
  undefined *local_50;
  undefined8 local_48;
  code *local_40;
  undefined *local_38;
  AppleMemCacheControllerV2 *pAStack_30;
  MCDataStreamUCReq *local_28;
  
  uVar1 = (**(code **)(*(long *)this + 0x6b8))();
  local_50 = PTR_DAT_fffffe00081414b0;
  local_48 = 0x40000000;
  local_40 = 
  ____ZN25AppleMemCacheControllerV223enableDataStreamForTestEP17MCDataStreamUCReq_block_invoke;
  local_38 = &__block_descriptor_tmp_85;
  pAStack_30 = this;
  local_28 = param_1;
  func_0xfffffe000bbe7968(&local_38,uVar1,&local_50);
  return;
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV223enableDataStreamForTestEP17MCDataStreamUCReq_block_invoke @ 0xfffffe00097fe0dc ====
// Size: 52 bytes

void ____ZN25AppleMemCacheControllerV223enableDataStreamForTestEP17MCDataStreamUCReq_block_invoke
               (long param_1)

{
  long *plVar1;
  undefined8 *puVar2;
  
  plVar1 = *(long **)(*(long *)(param_1 + 0x20) + 0x90);
  puVar2 = (undefined8 *)(*plVar1 + 0xb8);
                    /* WARNING: Could not recover jumptable at 0xfffffe00097fe10c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)*puVar2)(plVar1,*(undefined8 *)(param_1 + 0x28),puVar2);
  return;
}



// ==== [TEST/DEBUG] copyDataStreamInfo @ 0xfffffe00097fe110 ====
// Size: 196 bytes

/* AppleMemCacheControllerV2::copyDataStreamInfo(MCDataStreamId, dataStreamInfo*) */

void __thiscall
AppleMemCacheControllerV2::copyDataStreamInfo
          (AppleMemCacheControllerV2 *this,undefined4 param_2,undefined8 param_3)

{
  undefined8 uVar1;
  undefined *local_68;
  undefined8 local_60;
  code *local_58;
  undefined *local_50;
  AppleMemCacheControllerV2 *pAStack_48;
  undefined8 local_40;
  undefined4 local_38;
  
  uVar1 = (**(code **)(*(long *)this + 0x6b8))();
  local_68 = PTR_DAT_fffffe00081414b0;
  local_60 = 0x40000000;
  local_58 = 
  ____ZN25AppleMemCacheControllerV218copyDataStreamInfoE14MCDataStreamIdP14dataStreamInfo_block_invoke
  ;
  local_50 = &__block_descriptor_tmp_87;
  pAStack_48 = this;
  local_40 = param_3;
  local_38 = param_2;
  func_0xfffffe000bbe7968(&local_50,uVar1,&local_68);
  return;
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV218copyDataStreamInfoE14MCDataStreamIdP14dataStreamInfo_block_invoke @ 0xfffffe00097fe1d4 ====
// Size: 208 bytes

undefined8
____ZN25AppleMemCacheControllerV218copyDataStreamInfoE14MCDataStreamIdP14dataStreamInfo_block_invoke
          (long param_1)

{
  int iVar1;
  MemCacheCommand *pMVar2;
  undefined8 uVar3;
  undefined8 uVar4;
  long lVar5;
  undefined8 local_40;
  undefined8 uStack_38;
  
  lVar5 = *(long *)(param_1 + 0x20);
  local_40 = 0;
  uStack_38 = 0;
  pMVar2 = (MemCacheCommand *)MemCacheCommand::create((memcache_cmd_entry *)&local_40,true);
  if (pMVar2 != (MemCacheCommand *)0x0) {
    iVar1 = (**(code **)(**(long **)(lVar5 + 0x90) + 0x40))();
    if (iVar1 != 0) {
      MemCacheCommandQueue::queueEvent(*(MemCacheCommandQueue **)(lVar5 + 0x3f8),pMVar2);
    }
    uVar3 = (**(code **)(**(long **)(lVar5 + 0x90) + 200))
                      (*(long **)(lVar5 + 0x90),*(undefined4 *)(param_1 + 0x30),
                       *(undefined8 *)(param_1 + 0x28));
    if ((int)uVar3 == 0) {
      lVar5 = *(long *)(param_1 + 0x28);
      uVar4 = func_0xfffffe000897ed14(*(undefined4 *)(lVar5 + 0x40));
      func_0xfffffe000b5409b4(lVar5 + 0x44,uVar4,0x20);
    }
    return uVar3;
  }
                    /* WARNING: Subroutine does not return */
  ___ZN25AppleMemCacheControllerV218copyDataStreamInfoE14MCDataStreamIdP14dataStreamInfo_block_invoke_cold_1
            ();
}



// ==== [TEST/DEBUG] queueEvent @ 0xfffffe00097fe35c ====
// Size: 436 bytes

/* MemCacheCommandQueue::queueEvent(MemCacheCommand*) */

void __thiscall
MemCacheCommandQueue::queueEvent(MemCacheCommandQueue *this,MemCacheCommand *param_1)

{
  MemCacheCommandQueue *pMVar1;
  MemCacheCommandQueue *pMVar2;
  code *pcVar3;
  MemCacheCommandQueue *pMVar4;
  
  if (param_1 == (MemCacheCommand *)0x0) {
    queueEvent((MemCacheCommand *)this);
  }
  else {
    func_0xfffffe000b417230(*(undefined8 *)(this + 0x68));
    pMVar1 = this + 0x58;
    pMVar4 = *(MemCacheCommandQueue **)(this + 0x60);
    pMVar2 = pMVar1;
    if (pMVar4 != pMVar1) {
      pMVar2 = pMVar4 + 0x10;
    }
    if (*(MemCacheCommandQueue **)pMVar2 == pMVar1) {
      *(MemCacheCommandQueue **)(param_1 + 0x10) = pMVar1;
      *(MemCacheCommandQueue **)(param_1 + 0x18) = pMVar4;
      if (pMVar4 == pMVar1) {
        *(MemCacheCommand **)pMVar1 = param_1;
      }
      else {
        *(MemCacheCommand **)(pMVar4 + 0x10) = param_1;
      }
      *(MemCacheCommand **)(this + 0x60) = param_1;
      func_0xfffffe000b41862c(*(undefined8 *)(this + 0x68));
      if ((4 < _gMccDebug) &&
         (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"EnQueued event \n"),
         DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: EnQueued event \n\n");
      }
      if (*(long *)(this + 0x30) != 0) {
        func_0xfffffe000bbe84d4(this);
      }
      if (((byte)param_1[0x20] & 1) != 0) {
        if ((4 < _gMccDebug) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "Blocking on for command completion\n"), DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc("%s:%d: Blocking on for command completion\n\n");
        }
        func_0xfffffe000bbe86b0(this,param_1 + 0x28,2);
        if ((4 < _gMccDebug) &&
           (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Command completed\n"),
           DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc("%s:%d: Command completed\n\n");
        }
      }
      return;
    }
  }
                    /* WARNING: Does not return */
  pcVar3 = (code *)SoftwareBreakpoint(0xbffd,0xfffffe00097fe510);
  (*pcVar3)();
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV29copyDSIDsE13MCPersistencePjj_block_invoke @ 0xfffffe00097fe794 ====
// Size: 368 bytes

undefined8 ____ZN25AppleMemCacheControllerV29copyDSIDsE13MCPersistencePjj_block_invoke(long param_1)

{
  int iVar1;
  uint uVar2;
  long lVar3;
  undefined8 uVar4;
  uint uVar5;
  long lVar6;
  ulong uVar7;
  
  if (*(long *)(param_1 + 0x28) == 0) {
    uVar4 = 0xe00002c2;
    if ((_gMccDebug != '\0') &&
       (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"dsidArray list is null\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: dsidArray list is null\n\n");
    }
  }
  else {
    lVar6 = *(long *)(param_1 + 0x20);
    iVar1 = (**(code **)(**(long **)(lVar6 + 0x90) + 0x88))();
    if (iVar1 != 0) {
      uVar5 = 0;
      uVar7 = 0;
      do {
        if (*(uint *)(param_1 + 0x30) <= uVar7) break;
        lVar3 = (**(code **)(**(long **)(lVar6 + 0x90) + 0x80))(*(long **)(lVar6 + 0x90),uVar5);
        if (*(int *)(lVar3 + 0x28) == *(int *)(param_1 + 0x34)) {
          uVar2 = *(uint *)(lVar3 + 0x14);
          for (; (uVar2 <= *(uint *)(lVar3 + 0x18) && (uVar7 < *(uint *)(param_1 + 0x30)));
              uVar7 = uVar7 + 1) {
            *(uint *)(*(long *)(param_1 + 0x28) + uVar7 * 4) = uVar2;
            uVar2 = uVar2 + 1;
          }
        }
        uVar5 = uVar5 + 1;
        uVar2 = (**(code **)(**(long **)(lVar6 + 0x90) + 0x88))();
      } while (uVar5 < uVar2);
    }
    uVar4 = 0;
  }
  return uVar4;
}



// ==== [TEST/DEBUG] dataCollector @ 0xfffffe00097fe904 ====
// Size: 568 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe00097fea5c) */
/* AppleMemCacheControllerV2::dataCollector() */

void __thiscall AppleMemCacheControllerV2::dataCollector(AppleMemCacheControllerV2 *this)

{
  uint uVar1;
  int iVar2;
  long lVar3;
  undefined8 uVar4;
  long lVar5;
  ulong uVar6;
  long lVar7;
  ulong uVar8;
  undefined8 local_38;
  
  local_38 = 0;
  uVar1 = *(uint *)(this + 0x3c0);
  if (((uVar1 != 0) && (*(long *)(this + 0x3a8) != 0)) && (*(long *)(this + 0x3b8) != 0)) {
    lVar3 = func_0xfffffe000bb86a70((ulong)uVar1 << 3);
    if (lVar3 == 0) {
      if ((_gMccDebug != '\0') &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "Failed to allocate memory of size %lu bytes\n"), DAT_fffffe000c445029 != '\0')
         ) {
        func_0xfffffe000bb86ffc("%s:%d: Failed to allocate memory of size %lu bytes\n\n");
      }
    }
    else {
      (**(code **)(*(long *)this + 0x930))(this,&local_38,lVar3,*(undefined4 *)(this + 0x3c0));
      if (*(long *)(this + 0x3a0) == 0) {
        *(long *)(this + 0x3a0) = lVar3;
        (**(code **)(**(long **)(this + 0x3a8) + 0x1f0))
                  (*(long **)(this + 0x3a8),*(undefined4 *)(this + 0x3b0));
      }
      else {
        func_0xfffffe000b58b03c(local_38,*(undefined8 *)(this + 0x3b8));
        iVar2 = *(int *)(this + 0x3c0);
        lVar5 = *(long *)(this + 0x3b8);
        *(int *)(lVar5 + 8) = iVar2;
        if (iVar2 != 0) {
          uVar6 = 0;
          lVar7 = *(long *)(this + 0x3a0);
          do {
            uVar8 = *(long *)(lVar3 + uVar6 * 8) - *(long *)(lVar7 + uVar6 * 8);
            if (0xfffffffe < uVar8) {
              uVar8 = 0xffffffff;
            }
            *(int *)(lVar5 + 0xc + uVar6 * 4) = (int)uVar8;
            uVar6 = uVar6 + 1;
          } while (uVar6 < *(uint *)(this + 0x3c0));
        }
        uVar6 = (**(code **)(**(long **)(this + 0x390) + 0x150))
                          (*(long **)(this + 0x390),lVar5,uVar1 * 4 + 0x10);
        if ((uVar6 & 1) == 0) {
          func_0xfffffe000bb86cb0(lVar3,(ulong)*(uint *)(this + 0x3c0) << 3);
        }
        else {
          uVar4 = *(undefined8 *)(this + 0x3a0);
          *(undefined8 *)(this + 0x3a0) = 0;
          func_0xfffffe000bb86cb0(uVar4,(ulong)*(uint *)(this + 0x3c0) << 3);
          *(long *)(this + 0x3a0) = lVar3;
          lVar3 = **(long **)(this + 0x3a8);
          (**(code **)(lVar3 + 0x1f0))
                    (lVar3 + 0x1f0,*(long **)(this + 0x3a8),*(undefined4 *)(this + 0x3b0));
        }
      }
    }
  }
  return;
}



// ==== [TEST/DEBUG] enableDataCollection @ 0xfffffe00097feb3c ====
// Size: 192 bytes

/* AppleMemCacheControllerV2::enableDataCollection(unsigned int, unsigned int) */

void __thiscall
AppleMemCacheControllerV2::enableDataCollection
          (AppleMemCacheControllerV2 *this,uint param_1,uint param_2)

{
  undefined8 uVar1;
  undefined *local_60;
  undefined8 local_58;
  code *local_50;
  undefined *local_48;
  AppleMemCacheControllerV2 *pAStack_40;
  uint local_38;
  uint uStack_34;
  
  uVar1 = (**(code **)(*(long *)this + 0x6b8))();
  local_60 = PTR_DAT_fffffe00081414b0;
  local_58 = 0x40000000;
  local_50 = ____ZN25AppleMemCacheControllerV220enableDataCollectionEjj_block_invoke;
  local_48 = &__block_descriptor_tmp_99;
  pAStack_40 = this;
  local_38 = param_1;
  uStack_34 = param_2;
  func_0xfffffe000bbe7968(&local_48,uVar1,&local_60);
  return;
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV220enableDataCollectionEjj_block_invoke @ 0xfffffe00097febfc ====
// Size: 756 bytes

undefined8 ____ZN25AppleMemCacheControllerV220enableDataCollectionEjj_block_invoke(long param_1)

{
  int iVar1;
  int iVar2;
  long lVar3;
  long lVar4;
  long *plVar5;
  char *pcVar6;
  long *plVar7;
  undefined8 uVar8;
  
  uVar8 = 0xe00002bd;
  plVar7 = *(long **)(param_1 + 0x20);
  lVar3 = plVar7[0x78];
  if ((int)lVar3 == 0) {
    return 0xe00002c7;
  }
  if (plVar7[0x75] == 0) {
    lVar4 = func_0xfffffe000bbf0828(plVar7,AppleMemCacheControllerV2::dataCollector);
    plVar7[0x75] = lVar4;
    if (lVar4 == 0) {
      if ((_gMccDebug == '\0') ||
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "Failed to setup timer for data collection\n"), DAT_fffffe000c445029 == '\0'))
      {
LAB_fffffe00097fedf8:
        uVar8 = 0xe00002c9;
        goto LAB_fffffe00097feeb0;
      }
      pcVar6 = "%s:%d: Failed to setup timer for data collection\n\n";
    }
    else {
      plVar5 = (long *)(**(code **)(*plVar7 + 0x6b8))(plVar7);
      iVar2 = (**(code **)(*plVar5 + 0x160))(plVar5,plVar7[0x75]);
      if (iVar2 == 0) goto LAB_fffffe00097fec34;
      if ((_gMccDebug == '\0') ||
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to add timer to workloop\n"),
         DAT_fffffe000c445029 == '\0')) goto LAB_fffffe00097fedf8;
      pcVar6 = "%s:%d: Failed to add timer to workloop\n\n";
    }
    func_0xfffffe000bb86ffc(pcVar6);
    uVar8 = 0xe00002c9;
    goto LAB_fffffe00097feeb0;
  }
LAB_fffffe00097fec34:
  iVar2 = (int)lVar3 * 4 + 0x10;
  if (plVar7[0x72] == 0) {
    iVar1 = 0x100;
    if (*(int *)(param_1 + 0x28) != 0) {
      iVar1 = *(int *)(param_1 + 0x28);
    }
    lVar3 = func_0xfffffe000bc416f4(iVar1,iVar2);
    plVar7[0x72] = lVar3;
    if (lVar3 != 0) goto LAB_fffffe00097fec64;
    if ((_gMccDebug == '\0') ||
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to initialize shared data queue")
       , DAT_fffffe000c445029 == '\0')) goto LAB_fffffe00097feeb0;
    pcVar6 = "%s:%d: Failed to initialize shared data queue\n";
  }
  else {
LAB_fffffe00097fec64:
    if (plVar7[0x77] != 0) {
LAB_fffffe00097fec7c:
      iVar2 = 0x10;
      if (*(int *)(param_1 + 0x2c) != 0) {
        iVar2 = *(int *)(param_1 + 0x2c);
      }
      *(int *)(plVar7 + 0x76) = iVar2;
      (**(code **)(*(long *)plVar7[0x75] + 0x1f0))();
      return 0;
    }
    lVar3 = func_0xfffffe000bb86a70(iVar2);
    plVar7[0x77] = lVar3;
    if (lVar3 != 0) goto LAB_fffffe00097fec7c;
    if ((_gMccDebug == '\0') ||
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "Failed to allocate memory for data packet(size: %u)\n"),
       DAT_fffffe000c445029 == '\0')) goto LAB_fffffe00097feeb0;
    pcVar6 = "%s:%d: Failed to allocate memory for data packet(size: %u)\n\n";
  }
  func_0xfffffe000bb86ffc(pcVar6);
LAB_fffffe00097feeb0:
  (**(code **)(*plVar7 + 0x918))(plVar7);
  return uVar8;
}



// ==== [TEST/DEBUG] disableDataCollection @ 0xfffffe00097feef0 ====
// Size: 172 bytes

/* AppleMemCacheControllerV2::disableDataCollection() */

void __thiscall AppleMemCacheControllerV2::disableDataCollection(AppleMemCacheControllerV2 *this)

{
  undefined8 uVar1;
  undefined *local_48;
  undefined8 local_40;
  code *local_38;
  undefined *local_30;
  AppleMemCacheControllerV2 *pAStack_28;
  
  uVar1 = (**(code **)(*(long *)this + 0x6b8))();
  local_48 = PTR_DAT_fffffe00081414b0;
  local_40 = 0x40000000;
  local_38 = ____ZN25AppleMemCacheControllerV221disableDataCollectionEv_block_invoke;
  local_30 = &__block_descriptor_tmp_100;
  pAStack_28 = this;
  func_0xfffffe000bbe7968(&local_30,uVar1,&local_48);
  return;
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV221disableDataCollectionEv_block_invoke @ 0xfffffe00097fef9c ====
// Size: 328 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe00097ff048) */

undefined8 ____ZN25AppleMemCacheControllerV221disableDataCollectionEv_block_invoke(long param_1)

{
  uint uVar1;
  long lVar2;
  long *plVar3;
  undefined8 uVar4;
  long *plVar5;
  
  plVar5 = *(long **)(param_1 + 0x20);
  uVar1 = *(uint *)(plVar5 + 0x78);
  if (uVar1 == 0) {
    uVar4 = 0xe00002c7;
  }
  else {
    lVar2 = plVar5[0x74];
    if (lVar2 != 0) {
      plVar5[0x74] = 0;
      func_0xfffffe000bb86cb0(lVar2,(ulong)uVar1 << 3);
      plVar5[0x74] = 0;
    }
    if ((long *)plVar5[0x75] != (long *)0x0) {
      (**(code **)(*(long *)plVar5[0x75] + 0x238))();
      plVar3 = (long *)(**(code **)(*plVar5 + 0x6b8))(plVar5);
      (**(code **)(*plVar3 + 0x168))(*plVar3 + 0x168,plVar3,plVar5[0x75]);
      (**(code **)(*(long *)plVar5[0x75] + 0x28))();
      plVar5[0x75] = 0;
    }
    if ((long *)plVar5[0x72] != (long *)0x0) {
      (**(code **)(*(long *)plVar5[0x72] + 0x28))();
    }
    plVar5[0x73] = 0;
    plVar5[0x72] = 0;
    uVar4 = 0;
    if (plVar5[0x77] != 0) {
      func_0xfffffe000bb86cb0(plVar5[0x77],uVar1 * 4 + 0x10);
      uVar4 = 0;
      plVar5[0x77] = 0;
    }
  }
  return uVar4;
}



// ==== [TEST/DEBUG] getDataCollectionMemDescriptor @ 0xfffffe00097ff0e4 ====
// Size: 224 bytes

/* AppleMemCacheControllerV2::getDataCollectionMemDescriptor() */

undefined8 __thiscall
AppleMemCacheControllerV2::getDataCollectionMemDescriptor(AppleMemCacheControllerV2 *this)

{
  undefined8 uVar1;
  undefined *local_70;
  undefined8 local_68;
  code *local_60;
  undefined *local_58;
  undefined8 *local_50;
  AppleMemCacheControllerV2 *pAStack_48;
  undefined8 local_40;
  undefined8 *local_38;
  undefined8 local_30;
  undefined8 local_28;
  
  local_40 = 0;
  local_30 = 0x2000000000;
  local_28 = 0;
  local_38 = &local_40;
  uVar1 = (**(code **)(*(long *)this + 0x6b8))();
  local_70 = PTR_DAT_fffffe00081414b0;
  local_68 = 0x42000000;
  local_60 = ____ZN25AppleMemCacheControllerV230getDataCollectionMemDescriptorEv_block_invoke;
  local_58 = &__block_descriptor_tmp_104;
  local_50 = &local_40;
  pAStack_48 = this;
  func_0xfffffe000bbe7968(&local_58,uVar1,&local_70);
  uVar1 = local_38[3];
  func_0xfffffe000bb6c130(&local_40,8);
  return uVar1;
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV230getDataCollectionMemDescriptorEv_block_invoke @ 0xfffffe00097ff1c4 ====
// Size: 252 bytes

undefined8
____ZN25AppleMemCacheControllerV230getDataCollectionMemDescriptorEv_block_invoke(long param_1)

{
  undefined8 uVar1;
  long lVar2;
  
  lVar2 = *(long *)(param_1 + 0x28);
  if (*(long *)(lVar2 + 0x398) == 0) {
    if (*(long **)(lVar2 + 0x390) == (long *)0x0) {
      if ((_gMccDebug != '\0') &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"There is no shared data queue\n"),
         DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: There is no shared data queue\n\n");
      }
    }
    else {
      uVar1 = (**(code **)(**(long **)(lVar2 + 0x390) + 0x160))();
      *(undefined8 *)(lVar2 + 0x398) = uVar1;
      *(undefined8 *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18) = uVar1;
      (**(code **)(**(long **)(lVar2 + 0x398) + 0x20))();
    }
  }
  else {
    *(long *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18) = *(long *)(lVar2 + 0x398);
  }
  return 0;
}



// ==== [TEST/DEBUG] registerForPeriodicCall @ 0xfffffe00097ff2c0 ====
// Size: 904 bytes

/* AppleMemCacheControllerV2::registerForPeriodicCall(void (MCPolicyMgr::*)(void*), MCPolicyMgr*,
   void*, void**) */

undefined8
AppleMemCacheControllerV2::registerForPeriodicCall
          (_func_void_void_ptr *param_1,MCPolicyMgr *param_2,void *param_3,void **param_4)

{
  int iVar1;
  long *plVar2;
  char *pcVar3;
  long *plVar4;
  long *in_x5;
  undefined8 uVar5;
  undefined *local_90;
  undefined8 local_88;
  code *local_80;
  undefined *local_78;
  void **ppvStack_70;
  MCPolicyMgr *local_68;
  void *pvStack_60;
  
  if (((in_x5 == (long *)0x0) || (param_4 == (void **)0x0)) ||
     ((param_3 == (void *)0x0 || ((ulong)param_3 & 1) == 0 && param_2 == (MCPolicyMgr *)0x0) &&
      param_2 == (MCPolicyMgr *)0x0)) {
    uVar5 = 0xe00002c2;
    if (_gMccDebug == 0) {
      return 0xe00002c2;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
               "Invalid arguments to registerForPeriodicCall()\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0xe00002c2;
    }
    pcVar3 = "%s:%d: Invalid arguments to registerForPeriodicCall()\n\n";
LAB_fffffe00097ff41c:
    func_0xfffffe000bb86ffc(pcVar3);
  }
  else {
    plVar2 = (long *)func_0xfffffe000bb10a08(*in_x5,*(undefined8 *)PTR_DAT_fffffe00081414d0);
    if (plVar2 == (long *)0x0) {
      local_90 = PTR_DAT_fffffe00081414b0;
      local_88 = 0x40000000;
      local_80 = 
      ____ZN25AppleMemCacheControllerV223registerForPeriodicCallEM11MCPolicyMgrFvPvEPS0_S1_PS1__block_invoke
      ;
      local_78 = &__block_descriptor_tmp_108;
      ppvStack_70 = param_4;
      local_68 = param_2;
      pvStack_60 = param_3;
      plVar2 = (long *)func_0xfffffe000bbf06d0(&local_78,0,param_1,&local_90);
      if (plVar2 == (long *)0x0) {
        uVar5 = 0xe00002c9;
        if (_gMccDebug == 0) {
          return 0xe00002c9;
        }
        func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to create timer\n");
        if (DAT_fffffe000c445029 == '\0') {
          return 0xe00002c9;
        }
        pcVar3 = "%s:%d: Failed to create timer\n\n";
        goto LAB_fffffe00097ff41c;
      }
      plVar4 = (long *)(**(code **)(*(long *)param_1 + 0x6b8))(param_1);
      iVar1 = (**(code **)(*plVar4 + 0x160))(plVar4,plVar2);
      if (iVar1 != 0) {
        if ((_gMccDebug != 0) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to add timer event source\n")
           , DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc("%s:%d: Failed to add timer event source\n\n");
        }
        (**(code **)(*plVar2 + 0x28))(plVar2);
        return 0xe00002c9;
      }
      *in_x5 = (long)plVar2;
      if (((_gMccDebug & 0xfc) != 0) &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"registerForPeriodicCall registered\n")
         , DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: registerForPeriodicCall registered\n\n");
      }
    }
    else {
      if (((_gMccDebug & 0xfc) != 0) &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "registerForPeriodicCall: timer already registered\n"),
         DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: registerForPeriodicCall: timer already registered\n\n");
      }
      (**(code **)(*plVar2 + 0x238))(plVar2);
    }
    uVar5 = 0;
  }
  return uVar5;
}



// ==== [TEST/DEBUG] setPeriodicCallInterval @ 0xfffffe00097ff6c0 ====
// Size: 332 bytes

/* AppleMemCacheControllerV2::setPeriodicCallInterval(void*, unsigned int) */

undefined8 __thiscall
AppleMemCacheControllerV2::setPeriodicCallInterval
          (AppleMemCacheControllerV2 *this,void *param_1,uint param_2)

{
  long *plVar1;
  undefined8 uVar2;
  
  plVar1 = (long *)func_0xfffffe000bb10a08(param_1,*(undefined8 *)PTR_DAT_fffffe00081414d0);
  if (plVar1 == (long *)0x0) {
    uVar2 = 0xe00002c2;
    if ((_gMccDebug != 0) &&
       (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Invalid timer argument\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Invalid timer argument\n\n");
    }
  }
  else {
    if (4 < _gMccDebug) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "registerForPeriodicCall timer set to %d us. _timerInterval:%d ms\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc
                  ("%s:%d: registerForPeriodicCall timer set to %d us. _timerInterval:%d ms\n\n");
      }
    }
    (**(code **)(*plVar1 + 0x1f8))(plVar1,param_2);
    uVar2 = 0;
  }
  return uVar2;
}



// ==== [TEST/DEBUG] deRegisterPeriodicCall @ 0xfffffe00097ff80c ====
// Size: 400 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe00097ff8b0) */
/* AppleMemCacheControllerV2::deRegisterPeriodicCall(void*) */

undefined8 __thiscall
AppleMemCacheControllerV2::deRegisterPeriodicCall(AppleMemCacheControllerV2 *this,void *param_1)

{
  long *plVar1;
  long *plVar2;
  undefined8 uVar3;
  
  plVar1 = (long *)func_0xfffffe000bb10a08(param_1,*(undefined8 *)PTR_DAT_fffffe00081414d0);
  if (plVar1 == (long *)0x0) {
    uVar3 = 0xe00002c2;
    if ((_gMccDebug != 0) &&
       (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Invalid timer argument\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Invalid timer argument\n\n");
    }
  }
  else {
    (**(code **)(*plVar1 + 0x238))();
    plVar2 = (long *)(**(code **)(*(long *)this + 0x6b8))(this);
    (**(code **)(*plVar2 + 0x168))(*plVar2 + 0x168,plVar2,plVar1);
    if (((_gMccDebug & 0xfc) != 0) &&
       (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"deRegisterPeriodicCall\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: deRegisterPeriodicCall\n\n");
    }
    uVar3 = 0;
  }
  return uVar3;
}



// ==== [TEST/DEBUG] ____ZN25AppleMemCacheControllerV217setSRAMBufferSizeEj_block_invoke @ 0xfffffe00097ffd78 ====
// Size: 260 bytes

undefined8 ____ZN25AppleMemCacheControllerV217setSRAMBufferSizeEj_block_invoke(long param_1)

{
  long lVar1;
  int iVar2;
  long *plVar3;
  
  plVar3 = *(long **)(param_1 + 0x20);
  if ((((*(int *)(param_1 + 0x28) != 0) && (lVar1 = plVar3[0x6e], (int)lVar1 != -1)) &&
      (iVar2 = (**(code **)(*plVar3 + 0x900))(plVar3), (int)lVar1 != iVar2)) && (_gMccDebug != '\0')
     ) {
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
               "SRAM buffer allocated when part of the cache is disabled. clamped way count:%d\n");
    if (DAT_fffffe000c445029 != '\0') {
      func_0xfffffe000bb86ffc
                (
                "%s:%d: SRAM buffer allocated when part of the cache is disabled. clamped way count:%d\n\n"
                );
    }
  }
  (**(code **)(*(long *)plVar3[0x12] + 0xa0))((long *)plVar3[0x12],*(undefined4 *)(param_1 + 0x28));
  return 0;
}



// ==== [TEST/DEBUG] ackCommand @ 0xfffffe00097ffea4 ====
// Size: 208 bytes

/* WARNING: Control flow encountered bad instruction data */
/* MemCacheCommandQueue::ackCommand(unsigned int) */

void __thiscall MemCacheCommandQueue::ackCommand(MemCacheCommandQueue *this,uint param_1)

{
  code *pcVar1;
  ulong unaff_x30;
  
  if (4 < _gMccDebug) {
    func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Received ack for cmd id:%d\n");
    if (DAT_fffffe000c445029 != '\0') {
      func_0xfffffe000bb86ffc("%s:%d: Received ack for cmd id:%d\n\n");
    }
  }
  if ((*(long *)(this + 0x48) != 0) &&
     ((*(uint *)(*(long *)(this + 0x48) + 0x28) & 0xfff) <= param_1)) {
    if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
      pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe00097fff70);
      (*pcVar1)();
    }
                    /* WARNING: Bad instruction - Truncating control flow here */
    halt_baddata();
  }
  return;
}



// ==== [TEST/DEBUG] checkForWork @ 0xfffffe000980072c ====
// Size: 764 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe0009800774) */
/* MemCacheCommandQueue::checkForWork() */

uint __thiscall MemCacheCommandQueue::checkForWork(MemCacheCommandQueue *this)

{
  MemCacheCommandQueue *pMVar1;
  MemCacheCommandQueue *pMVar2;
  MemCacheCommandQueue *pMVar3;
  MemCacheCommandQueue *pMVar4;
  undefined *puVar5;
  uint uVar6;
  code *pcVar7;
  MemCacheCommandQueue *pMVar8;
  MemCacheCommandQueue *pMVar9;
  uint uVar10;
  int iVar11;
  
  pcVar7 = *(code **)(this + 0x20);
  if (pcVar7 == (code *)0x0) {
    pcVar7 = (code *)0x0;
  }
  func_0xfffffe000b417230(*(undefined8 *)(this + 0x68));
  puVar5 = PTR_DAT_fffffe0008141520;
  pMVar8 = this + 0x58;
  pMVar9 = *(MemCacheCommandQueue **)pMVar8;
  if (pMVar8 == pMVar9) {
    uVar10 = 0;
  }
  else {
    uVar10 = 0;
    iVar11 = 0x21;
    do {
      iVar11 = iVar11 + -1;
      if (iVar11 == 0) {
        uVar10 = 1;
        break;
      }
      pMVar3 = *(MemCacheCommandQueue **)(pMVar9 + 0x10);
      pMVar4 = *(MemCacheCommandQueue **)(pMVar9 + 0x18);
      pMVar1 = this + 0x60;
      if (pMVar3 != pMVar8) {
        pMVar1 = pMVar3 + 0x18;
      }
      pMVar2 = pMVar8;
      if (pMVar4 != pMVar8) {
        pMVar2 = pMVar4 + 0x10;
      }
      if (*(MemCacheCommandQueue **)pMVar1 != pMVar9 || *(MemCacheCommandQueue **)pMVar2 != pMVar9)
      {
                    /* WARNING: Does not return */
        pcVar7 = (code *)SoftwareBreakpoint(0xbffd,0xfffffe0009800a24);
        (*pcVar7)();
      }
      if (pMVar3 == pMVar8) {
        *(MemCacheCommandQueue **)(this + 0x60) = pMVar4;
      }
      else {
        *(MemCacheCommandQueue **)(pMVar3 + 0x18) = pMVar4;
      }
      if (pMVar4 == pMVar8) {
        *(MemCacheCommandQueue **)pMVar8 = pMVar3;
      }
      else {
        *(MemCacheCommandQueue **)(pMVar4 + 0x10) = pMVar3;
      }
      *(long *)(pMVar9 + 0x10) = 0;
      *(long *)(pMVar9 + 0x18) = 0;
      if (((byte)pMVar9[0x29] & 0xf0) == 0) {
        this[0x50] = (MemCacheCommandQueue)0x0;
      }
      func_0xfffffe000b41862c(*(undefined8 *)(this + 0x68));
      if (*(long *)(this + 0x70) == 0) {
                    /* WARNING: Subroutine does not return */
        checkForWork();
      }
      if ((4 < _gMccDebug) &&
         (func_0xfffffe000bb5d0b4(&MACH_HEADER,puVar5,0,"DeQueued event\n"),
         DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: DeQueued event\n\n");
      }
      uVar6 = (*pcVar7)(*(undefined8 *)(this + 0x70),pMVar9,this);
      *(MemCacheCommandQueue **)(this + 0x48) = pMVar9;
      if ((4 < _gMccDebug) &&
         (func_0xfffffe000bb5d0b4(&MACH_HEADER,puVar5,0,"Sleeping on event cmdId %d\n"),
         DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: Sleeping on event cmdId %d\n\n");
      }
      func_0xfffffe000bbe86b0(this,pMVar9 + 0x28,2);
      if ((4 < _gMccDebug) &&
         (func_0xfffffe000bb5d0b4(&MACH_HEADER,puVar5,0,"Wokeup on on event cmdId %d\n"),
         DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: Wokeup on on event cmdId %d\n\n");
      }
      uVar10 = uVar10 | uVar6;
      *(undefined8 *)(this + 0x48) = 0;
      (**(code **)(*(long *)pMVar9 + 0x28))(pMVar9);
      func_0xfffffe000b417230(*(undefined8 *)(this + 0x68));
      pMVar9 = *(MemCacheCommandQueue **)(this + 0x58);
    } while (pMVar8 != pMVar9);
  }
  func_0xfffffe000b41862c(*(undefined8 *)(this + 0x68));
  return uVar10 & 1;
}



// ==== [TEST/DEBUG] callFunction @ 0xfffffe0009800c64 ====
// Size: 664 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe0009800d7c) */
/* AppleMemCacheDataSetsFunctionV2::callFunction(void*, void*, void*) */

undefined8 __thiscall
AppleMemCacheDataSetsFunctionV2::callFunction
          (AppleMemCacheDataSetsFunctionV2 *this,void *param_1,void *param_2,void *param_3)

{
  undefined8 *puVar1;
  code *pcVar2;
  undefined8 uVar3;
  long *plVar4;
  void *pvVar5;
  long lVar6;
  ulong unaff_x30;
  undefined1 auVar7 [16];
  
  auVar7._8_8_ = param_1;
  auVar7._0_8_ = this;
  pvVar5 = param_2;
  if (4 < _gMccDebug) {
    pvVar5 = (void *)0x0;
    auVar7 = func_0xfffffe000bb5d0b4
                       (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                        "AppleMemCacheDataSetsFunctionV2::callFunction action:%ld\n");
    if (DAT_fffffe000c445029 != '\0') {
      auVar7 = func_0xfffffe000bb86ffc
                         ("%s:%d: AppleMemCacheDataSetsFunctionV2::callFunction action:%ld\n\n");
    }
  }
  if ((long)param_1 < 3) {
    if (param_1 == (void *)0x1) {
      puVar1 = (undefined8 *)(**(long **)(this + 0x28) + 0x880);
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar2 = (code *)SoftwareBreakpoint(0xc471,0xfffffe0009800eec);
        (*pcVar2)();
      }
                    /* WARNING: Could not recover jumptable at 0xfffffe0009800ef4. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      uVar3 = (*(code *)*puVar1)(*(long **)(this + 0x28),param_2,param_3,puVar1);
      return uVar3;
    }
    if (param_1 == (void *)0x2) {
      plVar4 = (long *)func_0xfffffe0008992c0c
                                 (*(undefined4 *)param_2,*(undefined4 *)((long)param_2 + 4));
      lVar6 = **(long **)(this + 0x28);
      uVar3 = (**(code **)(lVar6 + 0x888))(lVar6 + 0x888,*(long **)(this + 0x28),plVar4,param_3);
      (**(code **)(*plVar4 + 0x28))(plVar4);
      return uVar3;
    }
  }
  else {
    if (param_1 == (void *)0x3) {
      puVar1 = (undefined8 *)(**(long **)(this + 0x28) + 0x890);
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar2 = (code *)SoftwareBreakpoint(0xc471,0xfffffe0009800e14);
        (*pcVar2)();
      }
                    /* WARNING: Could not recover jumptable at 0xfffffe0009800e1c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      uVar3 = (*(code *)*puVar1)(*(long **)(this + 0x28),param_2,puVar1);
      return uVar3;
    }
    if (param_1 == (void *)0x4) {
      if (param_2 != (void *)0x0) {
        puVar1 = (undefined8 *)(**(long **)(this + 0x28) + 0x888);
        if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
          pcVar2 = (code *)SoftwareBreakpoint(0xc471,0xfffffe0009800e74);
          (*pcVar2)();
        }
                    /* WARNING: Could not recover jumptable at 0xfffffe0009800e7c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
        uVar3 = (*(code *)*puVar1)(*(long **)(this + 0x28),param_2,param_3,puVar1);
        return uVar3;
      }
    }
    else if (param_1 == (void *)0x10) {
      if (param_2 == (void *)0x0) {
                    /* WARNING: Subroutine does not return */
        callFunction(auVar7._0_8_,auVar7._8_8_,pvVar5);
      }
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar2 = (code *)SoftwareBreakpoint(0xc471,0xfffffe0009800d38);
        (*pcVar2)();
      }
      uVar3 = AppleMemCacheControllerV2::setSRAMBufferSize
                        (*(AppleMemCacheControllerV2 **)(this + 0x28),*(uint *)param_2);
      return uVar3;
    }
  }
  return 0xe00002c2;
}



// ==== [TEST/DEBUG] getDataCollectionHeaderSize @ 0xfffffe0009800f94 ====
// Size: 12 bytes

/* AppleMemCacheControllerV2::getDataCollectionHeaderSize() */

undefined8 AppleMemCacheControllerV2::getDataCollectionHeaderSize(void)

{
  return 0;
}



// ==== [TEST/DEBUG] getDataCollectionHeader @ 0xfffffe0009800fa0 ====
// Size: 16 bytes

/* AppleMemCacheControllerV2::getDataCollectionHeader(char*, unsigned int*) */

undefined8 AppleMemCacheControllerV2::getDataCollectionHeader(char *param_1,uint *param_2)

{
  return 0xe00002c7;
}



// ==== [TEST/DEBUG] updateQuota @ 0xfffffe000980102c ====
// Size: 16 bytes

/* AppleMemCacheControllerV2::updateQuota(MCDataStream*, unsigned int, bool) */

undefined1  [16]
AppleMemCacheControllerV2::updateQuota(MCDataStream *param_1,uint param_2,bool param_3)

{
  undefined1 auVar1 [16];
  
  auVar1._8_4_ = param_2;
  auVar1._0_8_ = 0xe00002c7;
  auVar1._12_4_ = 0;
  return auVar1;
}



// ==== [TEST/DEBUG] start @ 0xfffffe0009801524 ====
// Size: 268 bytes

/* AppleT8140MemCacheController::start(IOService*) */

ulong __thiscall
AppleT8140MemCacheController::start(AppleT8140MemCacheController *this,IOService *param_1)

{
  ulong uVar1;
  
  MemCacheCIP::setCounterConfigArray((MemCacheCIP *)this,0,&_bwCounters,0x18);
  MemCacheCIP::setCounterConfigArray((MemCacheCIP *)this,2,&_dcsPerfCounters,0x27);
  MemCacheCIP::setCounterConfigArray((MemCacheCIP *)this,3,&_dsid0Stats,2);
  MemCacheCIP::setCounterConfigArray((MemCacheCIP *)this,1,&_socniBwCounters,0x66);
  uVar1 = (*(code *)&SUB_80113c68028011b8)(this,param_1);
  if ((((uVar1 & 1) == 0) && (_gMccDebug != '\0')) &&
     (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"super start failed"),
     DAT_fffffe000c445029 != '\0')) {
    func_0xfffffe000bb86ffc("%s:%d: super start failed\n");
  }
  return uVar1;
}



// ==== [TEST/DEBUG] memProtectedWriteReg32 @ 0xfffffe000980170c ====
// Size: 272 bytes

/* WARNING: Control flow encountered bad instruction data */
/* AppleT8140MemCacheController::memProtectedWriteReg32(MemCacheCIP::mem_aperture_t const*, unsigned
   int, unsigned int, unsigned int) */

void AppleT8140MemCacheController::memProtectedWriteReg32
               (mem_aperture_t *param_1,uint param_2,uint param_3,uint param_4)

{
  code *pcVar1;
  ulong unaff_x30;
  
  if ((((ulong)param_2 == 0) || (0x13 < param_3)) ||
     (*(ulong *)((ulong)param_2 + 0x10) <= (ulong)param_4)) {
    memProtectedWriteReg32(param_1,param_2,param_3,param_4);
                    /* WARNING: Bad instruction - Truncating control flow here */
    halt_baddata();
  }
  if ((4 < _gMccDebug) &&
     (func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Instance %u offset %#x @ %p <- %#x"),
     DAT_fffffe000c445029 != '\0')) {
    func_0xfffffe000bb86ffc("%s:%d: Instance %u offset %#x @ %p <- %#x\n");
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe0009801814);
    (*pcVar1)();
  }
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getDataCollectionHeaderSize @ 0xfffffe0009801824 ====
// Size: 12 bytes

/* AppleMemCacheControllerV2::getDataCollectionHeaderSize() */

undefined8 AppleMemCacheControllerV2::getDataCollectionHeaderSize(void)

{
  return 0;
}



// ==== [TEST/DEBUG] getDataCollectionHeader @ 0xfffffe0009801830 ====
// Size: 16 bytes

/* AppleMemCacheControllerV2::getDataCollectionHeader(char*, unsigned int*) */

undefined8 AppleMemCacheControllerV2::getDataCollectionHeader(char *param_1,uint *param_2)

{
  return 0xe00002c7;
}



// ==== [TEST/DEBUG] setPTDAccess @ 0xfffffe00098018c8 ====
// Size: 624 bytes

/* WARNING: Type propagation algorithm not settling */
/* MCPolicyMgr::setPTDAccess() */

undefined8 __thiscall MCPolicyMgr::setPTDAccess(MCPolicyMgr *this)

{
  int iVar1;
  uint local_28;
  uint uStack_24;
  
  _local_28 = 0;
  iVar1 = AppleMemCacheControllerV2::getPMPProperty
                    (*(AppleMemCacheControllerV2 **)(this + 0x38),"mc_quota_req_ptd_count",
                     (uint *)(this + 0x1c));
  if ((((iVar1 != 0) ||
       (iVar1 = AppleMemCacheControllerV2::getPMPProperty
                          (*(AppleMemCacheControllerV2 **)(this + 0x38),"mc_quota_rsp_ptd_count",
                           (uint *)(this + 0x20)), iVar1 != 0)) ||
      (iVar1 = AppleMemCacheControllerV2::getPMPProperty
                         (*(AppleMemCacheControllerV2 **)(this + 0x38),"mc_cmd_ptd_count",
                          (uint *)(this + 0x24)), iVar1 != 0)) ||
     (iVar1 = AppleMemCacheControllerV2::getPMPProperty
                        (*(AppleMemCacheControllerV2 **)(this + 0x38),"mc_cmd_ack_ptd_count",
                         (uint *)(this + 0x28)), iVar1 != 0)) {
    if ((_gMccDebug != 0) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to read required PMP properties")
       , DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Failed to read required PMP properties\n");
    }
    return 0;
  }
  if ((*(uint *)(this + 0x1c) & 0x1ffffffe) == 0) {
    setPTDAccess(this + 0x1c);
LAB_fffffe0009801b20:
    setPTDAccess();
LAB_fffffe0009801b24:
    setPTDAccess();
  }
  else {
    if ((2 < _gMccDebug) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "_quotaReqPtdEntryCount: %d _quotaRspPtdEntryCount:%d _cmdPtdEntryCount:%d _cmdAckPtdEntryCount:%d\n"
                  ), DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc
                (
                "%s:%d: _quotaReqPtdEntryCount: %d _quotaRspPtdEntryCount:%d _cmdPtdEntryCount:%d _cmdAckPtdEntryCount:%d\n\n"
                );
    }
    iVar1 = AppleMemCacheControllerV2::getPTDIdx
                      (*(AppleMemCacheControllerV2 **)(this + 0x38),"ptd-range-drv2ctrl",
                       (uint *)(this + 0xc),&uStack_24);
    if (iVar1 != 0) goto LAB_fffffe0009801b20;
    iVar1 = AppleMemCacheControllerV2::getPTDIdx
                      (*(AppleMemCacheControllerV2 **)(this + 0x38),"ptd-range-ctrl2drv",
                       (uint *)(this + 0x10),&local_28);
    if (iVar1 != 0) goto LAB_fffffe0009801b24;
    if ((uint)(*(int *)(this + 0x24) + *(int *)(this + 0x1c)) <= uStack_24) {
      if ((uint)(*(int *)(this + 0x28) + *(int *)(this + 0x20)) <= local_28) {
        *(int *)(this + 0x14) = *(int *)(this + 0xc) + *(int *)(this + 0x1c);
        *(int *)(this + 0x18) = *(int *)(this + 0x10) + *(int *)(this + 0x20);
        if ((2 < _gMccDebug) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "_quotaReqPtdIdx:0x%x _quotaRspPtdIdx:0x%x _cmdPtdIdx:0x%x _cmdAckPtdIdx:0x%x\n"
                      ), DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc
                    (
                    "%s:%d: _quotaReqPtdIdx:0x%x _quotaRspPtdIdx:0x%x _cmdPtdIdx:0x%x _cmdAckPtdIdx:0x%x\n\n"
                    );
        }
        return 1;
      }
      goto LAB_fffffe0009801b30;
    }
  }
  setPTDAccess((MCPolicyMgr *)&uStack_24);
LAB_fffffe0009801b30:
                    /* WARNING: Subroutine does not return */
  setPTDAccess((MCPolicyMgr *)&local_28);
}



// ==== [TEST/DEBUG] printDSConfigArray @ 0xfffffe0009801b38 ====
// Size: 276 bytes

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* MCPolicyMgr::printDSConfigArray() const */

void __thiscall MCPolicyMgr::printDSConfigArray(MCPolicyMgr *this)

{
  undefined *puVar1;
  uint uVar2;
  ulong uVar3;
  
  puVar1 = PTR_DAT_fffffe0008141520;
  if (*(int *)(this + 0x40) != 0) {
    uVar3 = 0;
    uVar2 = __gMccDebug;
    do {
      if (((uVar2 & 0xfc) != 0) &&
         (func_0xfffffe000bb5d0b4(&MACH_HEADER,puVar1,0,"StreamID: %x, ClientID: %x, Size: %x\n"),
         uVar2 = __gMccDebug, (__gMccDebug & 0xff00) != 0)) {
        func_0xfffffe000bb86ffc("%s:%d: StreamID: %x, ClientID: %x, Size: %x\n\n");
        uVar2 = __gMccDebug;
      }
      uVar3 = uVar3 + 1;
    } while (uVar3 < *(uint *)(this + 0x40));
  }
  return;
}



// ==== [TEST/DEBUG] setInitialQuotaConfig @ 0xfffffe0009801c4c ====
// Size: 556 bytes

/* MCPolicyMgr::setInitialQuotaConfig() */

ulong __thiscall MCPolicyMgr::setInitialQuotaConfig(MCPolicyMgr *this)

{
  undefined4 uVar1;
  uint uVar2;
  bool bVar3;
  int iVar4;
  int iVar5;
  ulong uVar6;
  uint uVar7;
  ulong uVar8;
  ulong uVar9;
  undefined8 local_48;
  
  iVar4 = AppleMemCacheControllerV2::copyMCStreams
                    (*(AppleMemCacheControllerV2 **)(this + 0x38),
                     (MCDataStreamConfig **)(this + 0x48),(uint *)(this + 0x40));
  if (iVar4 == 0) {
    uVar7 = *(uint *)(this + 0x40);
    if (uVar7 != 0) {
      uVar8 = 0;
      uVar6 = *(ulong *)(this + 0x48);
      do {
        uVar9 = uVar6 + uVar8 * 0x30;
        if (((uVar6 ^ uVar9) & 0xffc0000000000000) != 0) {
          uVar9 = uVar9 & 0xffffffffffff | 0xc8a2000000000000;
        }
        uVar2 = *(uint *)(uVar9 + 0xc);
        if (*(uint *)(uVar9 + 0x10) < uVar2) {
          uVar6 = func_0xfffffe000bcf8114
                            (
                            "\"Starting Quota group is greater than Ending Quota Group. configEntryCount: %d, startingQuotaGroup: %d, endingQuotaGroup: %d\\n\" @%s:%d"
                            );
          return uVar6;
        }
        if (uVar2 < 0x20) {
          do {
            local_48 = 0;
            iVar5 = (**(code **)(**(long **)(this + 0x38) + 0x8d0))
                              (*(long **)(this + 0x38),uVar2,&local_48);
            if (iVar5 != 0) {
              uVar6 = func_0xfffffe000bcf8114
                                ("\"%s: \" \"Failed to get quota for the group %d\" @%s:%d");
              return uVar6;
            }
            uVar6 = *(ulong *)(this + 0x48);
            uVar9 = uVar6 + uVar8 * 0x30;
            if (((uVar6 ^ uVar9) & 0xffc0000000000000) != 0) {
              uVar9 = uVar9 & 0xffffffffffff | 0xc8a2000000000000;
            }
            uVar1 = (undefined4)local_48;
            if (*(int *)(uVar9 + 0x1c) != 1) {
              uVar1 = 0;
            }
            *(undefined4 *)(uVar9 + 0x20) = (undefined4)local_48;
            *(undefined4 *)(uVar9 + 0x24) = uVar1;
          } while ((uVar2 < 0x1f) &&
                  (bVar3 = uVar2 < *(uint *)(uVar9 + 0x10), uVar2 = uVar2 + 1, bVar3));
          uVar7 = *(uint *)(this + 0x40);
        }
        uVar2 = (int)uVar8 + 1;
        uVar8 = (ulong)uVar2;
      } while (uVar2 < uVar7);
    }
    printDSConfigArray(this);
    *(undefined2 *)(this + 8) = 1;
    (**(code **)(*(long *)this + 0x48))(this);
  }
  else if ((_gMccDebug != '\0') &&
          (func_0xfffffe000bb5d0b4
                     (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to copy mcache streams data"),
          DAT_fffffe000c445029 != '\0')) {
    func_0xfffffe000bb86ffc("%s:%d: Failed to copy mcache streams data\n");
  }
  return (ulong)(iVar4 == 0);
}



// ==== [TEST/DEBUG] MCPolicyMgr @ 0xfffffe0009801e78 ====
// Size: 404 bytes

/* MCPolicyMgr::MCPolicyMgr(IOService*, unsigned int) */

MCPolicyMgr * __thiscall MCPolicyMgr::MCPolicyMgr(MCPolicyMgr *this,IOService *param_1,uint param_2)

{
  int iVar1;
  AppleMemCacheControllerV2 *this_00;
  ulong uVar2;
  char *pcVar3;
  uint uVar4;
  undefined1 auVar5 [16];
  uint local_34;
  
  *(undefined **)this = &DAT_fffffe0008143980;
  local_34 = 1;
  uVar4 = param_2;
  func_0xfffffe000b380da0(this + 0x68,0x210);
  *(uint *)(this + 0x60) = param_2;
  *(uint *)(this + 0x54) = param_2;
  auVar5 = func_0xfffffe000bb10a08(param_1,0x10000005448e48);
  this_00 = auVar5._0_8_;
  *(AppleMemCacheControllerV2 **)(this + 0x38) = this_00;
  if (this_00 == (AppleMemCacheControllerV2 *)0x0) {
                    /* WARNING: Subroutine does not return */
    MCPolicyMgr((MCPolicyMgr *)0x0,auVar5._8_8_,uVar4);
  }
  iVar1 = AppleMemCacheControllerV2::getMCCProperty(this_00,"dsid_mgmt","dsid_mgmt",&local_34);
  if (iVar1 == 0 && local_34 == 1) {
    uVar2 = setInitialQuotaConfig(this);
    if ((uVar2 & 1) == 0) {
      if ((_gMccDebug == '\0') ||
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to setup initial quota config")
         , DAT_fffffe000c445029 == '\0')) goto LAB_fffffe0009801fd0;
      pcVar3 = "%s:%d: Failed to setup initial quota config\n";
    }
    else {
      uVar2 = setPTDAccess(this);
      if ((uVar2 & 1) != 0) {
        return this;
      }
      if ((_gMccDebug == '\0') ||
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to setup PTD access"),
         DAT_fffffe000c445029 == '\0')) goto LAB_fffffe0009801fd0;
      pcVar3 = "%s:%d: Failed to setup PTD access\n";
    }
    func_0xfffffe000bb86ffc(pcVar3);
  }
LAB_fffffe0009801fd0:
  (**(code **)(*(long *)this + 0x38))(this);
  return this;
}



// ==== [TEST/DEBUG] ~MCPolicyMgr @ 0xfffffe0009802014 ====
// Size: 140 bytes

/* MCPolicyMgr::~MCPolicyMgr() */

MCPolicyMgr * __thiscall MCPolicyMgr::~MCPolicyMgr(MCPolicyMgr *this)

{
  MCDataStream *this_00;
  long lVar1;
  
  *(undefined **)this = &DAT_fffffe0008143980;
  lVar1 = 0x68;
  do {
    this_00 = *(MCDataStream **)(this + lVar1);
    if (this_00 != (MCDataStream *)0x0) {
      MCDataStream::~MCDataStream(this_00);
      func_0xfffffe000bb867c8(MCDataStream::operator_delete,this_00);
    }
    *(undefined8 *)(this + lVar1) = 0;
    lVar1 = lVar1 + 8;
  } while (lVar1 != 0x278);
  return this;
}



// ==== [TEST/DEBUG] ~MCPolicyMgr @ 0xfffffe00098020a0 ====
// Size: 140 bytes

/* MCPolicyMgr::~MCPolicyMgr() */

MCPolicyMgr * __thiscall MCPolicyMgr::~MCPolicyMgr(MCPolicyMgr *this)

{
  MCDataStream *this_00;
  long lVar1;
  
  *(undefined **)this = &DAT_fffffe0008143980;
  lVar1 = 0x68;
  do {
    this_00 = *(MCDataStream **)(this + lVar1);
    if (this_00 != (MCDataStream *)0x0) {
      MCDataStream::~MCDataStream(this_00);
      func_0xfffffe000bb867c8(MCDataStream::operator_delete,this_00);
    }
    *(undefined8 *)(this + lVar1) = 0;
    lVar1 = lVar1 + 8;
  } while (lVar1 != 0x278);
  return this;
}



// ==== [TEST/DEBUG] disablePolicyManagement @ 0xfffffe000980216c ====
// Size: 128 bytes

/* MCPolicyMgr::disablePolicyManagement() */

void __thiscall MCPolicyMgr::disablePolicyManagement(MCPolicyMgr *this)

{
  this[0x50] = (MCPolicyMgr)0x1;
  if ((_gMccDebug != '\0') &&
     (func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"DSID management is disabled\n"),
     DAT_fffffe000c445029 != '\0')) {
    func_0xfffffe000bb86ffc("%s:%d: DSID management is disabled\n\n");
  }
  return;
}



// ==== [TEST/DEBUG] getDataStreamConfigEntry @ 0xfffffe0009802200 ====
// Size: 296 bytes

/* MCPolicyMgr::getDataStreamConfigEntry(unsigned int) */

ulong __thiscall MCPolicyMgr::getDataStreamConfigEntry(MCPolicyMgr *this,uint param_1)

{
  char *pcVar1;
  long lVar2;
  
  if (*(uint *)(this + 0x40) == 0) {
    if (_gMccDebug == '\0') {
      return 0;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Datastreams are not configured yet\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0;
    }
    pcVar1 = "%s:%d: Datastreams are not configured yet\n\n";
  }
  else {
    if (param_1 < *(uint *)(this + 0x40)) {
      lVar2 = (ulong)param_1 * 0x30;
      if (lVar2 - (int)lVar2 != 0) {
        return *(long *)(this + 0x48) + lVar2 & 0xffffffffffffU | 0x2bad000000000000;
      }
      return *(long *)(this + 0x48) + (long)(int)lVar2;
    }
    if (_gMccDebug == '\0') {
      return 0;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
               "Invalid index %d into config array(max index: %d)\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0;
    }
    pcVar1 = "%s:%d: Invalid index %d into config array(max index: %d)\n\n";
  }
  func_0xfffffe000bb86ffc(pcVar1);
  return 0;
}



// ==== [TEST/DEBUG] getDataStreamConfigEntry @ 0xfffffe0009802328 ====
// Size: 48 bytes

/* MCPolicyMgr::getDataStreamConfigEntry(MCDataStream*) */

void __thiscall MCPolicyMgr::getDataStreamConfigEntry(MCPolicyMgr *this,MCDataStream *param_1)

{
                    /* WARNING: Could not recover jumptable at 0xfffffe0009802354. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  (**(code **)(*(long *)this + 0x80))
            (this,*(undefined4 *)(param_1 + 0x34),(undefined8 *)(*(long *)this + 0x80));
  return;
}



// ==== [TEST/DEBUG] getStreamDefaultSize @ 0xfffffe0009802358 ====
// Size: 164 bytes

/* MCPolicyMgr::getStreamDefaultSize(MCDataStream*) */

undefined4 MCPolicyMgr::getStreamDefaultSize(MCDataStream *param_1)

{
  undefined4 uVar1;
  long lVar2;
  
  lVar2 = (**(code **)(*(long *)param_1 + 0x78))();
  if (lVar2 == 0) {
    if ((_gMccDebug != '\0') &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Datastreams are not configured yet\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Datastreams are not configured yet\n\n");
    }
    uVar1 = 0;
  }
  else {
    uVar1 = *(undefined4 *)(lVar2 + 0x20);
  }
  return uVar1;
}



// ==== [TEST/DEBUG] setAvailableCacheSize @ 0xfffffe000980249c ====
// Size: 184 bytes

/* MCPolicyMgr::setAvailableCacheSize(unsigned int) */

void __thiscall MCPolicyMgr::setAvailableCacheSize(MCPolicyMgr *this,uint param_1)

{
  undefined8 local_30;
  ulong uStack_28;
  
  *(uint *)(this + 0x60) = param_1;
  if ((_gMccDebug & 0xfe) != 0) {
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Available cache size changed to %d bytes\n")
    ;
    param_1 = *(uint *)(this + 0x60);
    if (DAT_fffffe000c445029 != '\0') {
      func_0xfffffe000bb86ffc("%s:%d: Available cache size changed to %d bytes\n\n");
      param_1 = *(uint *)(this + 0x60);
    }
  }
  local_30 = 0x1000;
  uStack_28 = (ulong)param_1;
  MemCacheCommandQueue::queueEvent
            (*(MemCacheCommandQueue **)(*(long *)(this + 0x38) + 0x3f8),
             (memcache_cmd_entry *)&local_30);
  return;
}



// ==== [TEST/DEBUG] setSRAMBufferSize @ 0xfffffe0009802560 ====
// Size: 324 bytes

/* MCPolicyMgr::setSRAMBufferSize(unsigned int) */

void __thiscall MCPolicyMgr::setSRAMBufferSize(MCPolicyMgr *this,uint param_1)

{
  code *pcVar1;
  uint uVar2;
  uint uVar3;
  ulong unaff_x30;
  
  if (*(uint *)(this + 0x54) < param_1) {
    func_0xfffffe000bcf8114
              ("\"%s: \" \"SRAM buffer size(%u) is greater than total cache size(%u)\" @%s:%d");
    return;
  }
  uVar2 = (**(code **)(**(long **)(this + 0x38) + 0x8f8))();
  uVar3 = 0;
  if (uVar2 != 0) {
    uVar3 = param_1 / uVar2;
  }
  *(uint *)(this + 0x58) = uVar3;
  if ((_gMccDebug & 0xfe) != 0) {
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"SRAM Buffer size changed to %d bytes\n");
    uVar3 = *(uint *)(this + 0x58);
    if (DAT_fffffe000c445029 != '\0') {
      func_0xfffffe000bb86ffc("%s:%d: SRAM Buffer size changed to %d bytes\n\n");
      uVar3 = *(uint *)(this + 0x58);
    }
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe0009802668);
    (*pcVar1)();
  }
                    /* WARNING: Could not recover jumptable at 0xfffffe0009802670. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  (**(code **)(*(long *)this + 0x98))
            (this,*(int *)(this + 0x54) - uVar3,(undefined8 *)(*(long *)this + 0x98));
  return;
}



// ==== [TEST/DEBUG] getDataStreamConfigEntryCount @ 0xfffffe00098026a4 ====
// Size: 136 bytes

/* MCPolicyMgr::getDataStreamConfigEntryCount() */

int __thiscall MCPolicyMgr::getDataStreamConfigEntryCount(MCPolicyMgr *this)

{
  int iVar1;
  
  iVar1 = *(int *)(this + 0x40);
  if (((iVar1 == 0) && (_gMccDebug != '\0')) &&
     (func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Datastreams are not configured yet\n"),
     DAT_fffffe000c445029 != '\0')) {
    func_0xfffffe000bb86ffc("%s:%d: Datastreams are not configured yet\n\n");
  }
  return iVar1;
}



// ==== [TEST/DEBUG] setDataStreamConfig @ 0xfffffe000980272c ====
// Size: 992 bytes

/* MCPolicyMgr::setDataStreamConfig() */

long __thiscall MCPolicyMgr::setDataStreamConfig(MCPolicyMgr *this)

{
  long *plVar1;
  uint uVar2;
  uint uVar3;
  int iVar4;
  MCDataStream *this_00;
  long *plVar5;
  char *pcVar6;
  uint *puVar7;
  long lVar8;
  uint uVar9;
  long lVar10;
  byte *pbVar11;
  ulong uVar12;
  uint uVar13;
  ulong uVar14;
  undefined1 auVar15 [16];
  byte local_110 [32];
  uint local_f0 [32];
  long local_70;
  
  local_70 = *(long *)PTR_DAT_fffffe0008141518;
  if (((byte)this[0x50] & 1) == 0) {
    if ((*(long *)(this + 0x48) == 0) || (*(int *)(this + 0x40) == 0)) {
LAB_fffffe0009802b00:
      setDataStreamConfig();
      goto LAB_fffffe0009802b08;
    }
    lVar8 = 0;
    local_f0[0x1a] = 0;
    local_f0[0x1b] = 0;
    local_f0[0x18] = 0;
    local_f0[0x19] = 0;
    local_f0[0x1e] = 0;
    local_f0[0x1f] = 0;
    local_f0[0x1c] = 0;
    local_f0[0x1d] = 0;
    local_f0[0x12] = 0;
    local_f0[0x13] = 0;
    local_f0[0x10] = 0;
    local_f0[0x11] = 0;
    local_f0[0x16] = 0;
    local_f0[0x17] = 0;
    local_f0[0x14] = 0;
    local_f0[0x15] = 0;
    local_f0[10] = 0;
    local_f0[0xb] = 0;
    local_f0[8] = 0;
    local_f0[9] = 0;
    local_f0[0xe] = 0;
    local_f0[0xf] = 0;
    local_f0[0xc] = 0;
    local_f0[0xd] = 0;
    local_f0[2] = 0;
    local_f0[3] = 0;
    local_f0[0] = 0;
    local_f0[1] = 0;
    local_f0[6] = 0;
    local_f0[7] = 0;
    local_f0[4] = 0;
    local_f0[5] = 0;
    local_110[8] = 0;
    local_110[9] = 0;
    local_110[10] = 0;
    local_110[0xb] = 0;
    local_110[0xc] = 0;
    local_110[0xd] = 0;
    local_110[0xe] = 0;
    local_110[0xf] = 0;
    local_110[0] = 0;
    local_110[1] = 0;
    local_110[2] = 0;
    local_110[3] = 0;
    local_110[4] = 0;
    local_110[5] = 0;
    local_110[6] = 0;
    local_110[7] = 0;
    local_110[0x18] = 0;
    local_110[0x19] = 0;
    local_110[0x1a] = 0;
    local_110[0x1b] = 0;
    local_110[0x1c] = 0;
    local_110[0x1d] = 0;
    local_110[0x1e] = 0;
    local_110[0x1f] = 0;
    local_110[0x10] = 0;
    local_110[0x11] = 0;
    local_110[0x12] = 0;
    local_110[0x13] = 0;
    local_110[0x14] = 0;
    local_110[0x15] = 0;
    local_110[0x16] = 0;
    local_110[0x17] = 0;
    puVar7 = local_f0;
    pbVar11 = local_110;
    do {
      *puVar7 = 0;
      *pbVar11 = 0;
      *(undefined8 *)(this + lVar8 + 0x2a0) = 0x4200000042;
      *(undefined8 *)(this + lVar8 + 0x298) = 0x4200000042;
      *(undefined8 *)(this + lVar8 + 0x2b0) = 0x4200000042;
      *(undefined8 *)(this + lVar8 + 0x2a8) = 0x4200000042;
      lVar8 = lVar8 + 0x20;
      puVar7 = puVar7 + 1;
      pbVar11 = pbVar11 + 1;
    } while (lVar8 != 0x400);
    uVar13 = 0;
    do {
      puVar7 = (uint *)(**(code **)(*(long *)this + 0x80))(this,uVar13);
      uVar3 = *puVar7;
      if (uVar3 < 0x42) {
        uVar2 = puVar7[3];
        uVar9 = puVar7[4];
        MCDataStream::getStreamName(uVar3);
        if (0x1e < uVar9) {
          uVar9 = 0x1f;
        }
        if (uVar2 <= uVar9) {
          iVar4 = (uVar9 - uVar2) + 1;
          uVar12 = (ulong)uVar2;
          do {
            if ((local_110[uVar12] & 1) == 0) {
              local_f0[uVar12] = puVar7[7];
              local_110[uVar12] = 1;
            }
            else if (local_f0[uVar12] != puVar7[7]) goto LAB_fffffe0009802ad4;
            uVar12 = uVar12 + 1;
            iVar4 = iVar4 + -1;
          } while (iVar4 != 0);
        }
        if (((_gMccDebug & 0xfc) != 0) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "Stream:%s startingQuotaGroup:%d endingQuotaGroup:%d priority:%d DSID:[%d-%d] Policy:%d Size:%d Persistence:%d\n"
                      ), DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc
                    (
                    "%s:%d: Stream:%s startingQuotaGroup:%d endingQuotaGroup:%d priority:%d DSID:[%d-%d] Policy:%d Size:%d Persistence:%d\n\n"
                    );
        }
        this_00 = (MCDataStream *)(**(code **)(*(long *)this + 0x50))(this,uVar3);
        if (this_00 == (MCDataStream *)0x0) {
          setDataStreamConfig();
          goto LAB_fffffe0009802b00;
        }
        MCDataStream::setInstanceRequestedSize(this_00,0,puVar7[9]);
        iVar4 = MCDataStream::getRequestedSize(this_00);
        if (iVar4 != 0) {
          (**(code **)(*(long *)this + 0x20))(this,this_00);
        }
        if (uVar2 < 0x20) {
          lVar8 = 0;
          while (*(uint *)(this + lVar8 + (ulong)uVar2 * 0x20 + 0x298) != 0x42) {
            lVar8 = lVar8 + 4;
            if (lVar8 == 0x20) {
              setDataStreamConfig();
LAB_fffffe0009802ad4:
              lVar8 = func_0xfffffe000bcf8114
                                (
                                "\"Quota Group %d allocation policy conflict: stream \'%s\' has policy %d, but quota group already assigned policy %d\\n\" @%s:%d"
                                );
              return lVar8;
            }
          }
          *(uint *)(this + lVar8 + (ulong)uVar2 * 0x20 + 0x298) = uVar3;
        }
      }
      else if ((_gMccDebug != 0) &&
              (func_0xfffffe000bb5d0b4
                         (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Ignoring invalid stream id %d\n")
              , DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: Ignoring invalid stream id %d\n\n");
      }
      uVar13 = uVar13 + 1;
    } while (uVar13 < *(uint *)(this + 0x40));
  }
  else if (((_gMccDebug & 0xfc) != 0) &&
          (func_0xfffffe000bb5d0b4
                     (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                      "MemCache Policy Management is disabled\n"), DAT_fffffe000c445029 != '\0')) {
    func_0xfffffe000bb86ffc("%s:%d: MemCache Policy Management is disabled\n\n");
  }
  if (*(long *)PTR_DAT_fffffe0008141518 == local_70) {
    return 0;
  }
LAB_fffffe0009802b08:
  auVar15 = func_0xfffffe000bcf7524();
  uVar12 = auVar15._8_8_;
  plVar5 = auVar15._0_8_;
  if ((int)plVar5[8] == 0) {
    if (_gMccDebug == 0) {
      return 0;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Datastreams are not configured yet\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0;
    }
    pcVar6 = "%s:%d: Datastreams are not configured yet\n\n";
  }
  else if (auVar15._8_4_ < 0x42) {
    lVar8 = (uVar12 & 0xffffffff) * 8;
    iVar4 = (int)lVar8;
    plVar1 = (long *)((long)plVar5 + (long)iVar4 + 0x68);
    if (lVar8 != iVar4) {
      plVar1 = (long *)((ulong)(plVar5 + (uVar12 & 0xffffffff) + 0xd) & 0xffffffffffff |
                       0x2bad000000000000);
    }
    if (*plVar1 != 0) {
      return *plVar1;
    }
    uVar14 = 0;
    do {
      puVar7 = (uint *)(**(code **)(*plVar5 + 0x80))(plVar5,uVar14);
      if (*puVar7 == auVar15._8_4_) break;
      uVar13 = (int)uVar14 + 1;
      uVar14 = (ulong)uVar13;
    } while (uVar13 < *(uint *)(plVar5 + 8));
    if (*(uint *)(plVar5 + 8) <= (uint)uVar14) {
      return 0;
    }
    lVar8 = MCDataStream::initWithInfo(uVar12,uVar14);
    if (lVar8 != 0) {
      lVar10 = (uVar12 & 0xffffffff) * 8;
      iVar4 = (int)lVar10;
      plVar1 = (long *)((long)plVar5 + (long)iVar4 + 0x68);
      if (lVar10 - iVar4 != 0) {
        plVar1 = (long *)((ulong)(plVar5 + (uVar12 & 0xffffffff) + 0xd) & 0xffffffffffff |
                         0x2bad000000000000);
      }
      *plVar1 = lVar8;
      *(uint *)(lVar8 + 4) = puVar7[5];
      uVar12 = plVar5[9] + uVar14 * 0x30;
      if (((plVar5[9] ^ uVar12) & 0xffc0000000000000) != 0) {
        uVar12 = uVar12 & 0xffffffffffff | 0xc8a2000000000000;
      }
      *(undefined4 *)(lVar8 + 8) = *(undefined4 *)(uVar12 + 0x18);
      return lVar8;
    }
    if (_gMccDebug == 0) {
      return 0;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to alloc DataStream object\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0;
    }
    pcVar6 = "%s:%d: Failed to alloc DataStream object\n\n";
  }
  else {
    if (_gMccDebug == 0) {
      return 0;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Unsupported streamId value %u\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0;
    }
    pcVar6 = "%s:%d: Unsupported streamId value %u\n\n";
  }
  func_0xfffffe000bb86ffc(pcVar6);
  return 0;
}



// ==== [TEST/DEBUG] getDataStreamObject @ 0xfffffe0009802b0c ====
// Size: 572 bytes

/* MCPolicyMgr::getDataStreamObject(MCDataStreamId) */

long __thiscall MCPolicyMgr::getDataStreamObject(MCPolicyMgr *this,ulong param_2)

{
  uint uVar1;
  MCPolicyMgr *pMVar2;
  char *pcVar3;
  uint *puVar4;
  long lVar5;
  long lVar6;
  ulong uVar7;
  
  if (*(int *)(this + 0x40) == 0) {
    if (_gMccDebug == '\0') {
      return 0;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Datastreams are not configured yet\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0;
    }
    pcVar3 = "%s:%d: Datastreams are not configured yet\n\n";
  }
  else if ((uint)param_2 < 0x42) {
    lVar5 = (param_2 & 0xffffffff) * 8;
    pMVar2 = this + (long)(int)lVar5 + 0x68;
    if (lVar5 != (int)lVar5) {
      pMVar2 = (MCPolicyMgr *)((ulong)(this + lVar5 + 0x68) & 0xffffffffffff | 0x2bad000000000000);
    }
    if (*(long *)pMVar2 != 0) {
      return *(long *)pMVar2;
    }
    uVar7 = 0;
    do {
      puVar4 = (uint *)(**(code **)(*(long *)this + 0x80))(this,uVar7);
      if (*puVar4 == (uint)param_2) break;
      uVar1 = (int)uVar7 + 1;
      uVar7 = (ulong)uVar1;
    } while (uVar1 < *(uint *)(this + 0x40));
    if (*(uint *)(this + 0x40) <= (uint)uVar7) {
      return 0;
    }
    lVar5 = MCDataStream::initWithInfo(param_2,uVar7);
    if (lVar5 != 0) {
      lVar6 = (param_2 & 0xffffffff) * 8;
      pMVar2 = this + (long)(int)lVar6 + 0x68;
      if (lVar6 - (int)lVar6 != 0) {
        pMVar2 = (MCPolicyMgr *)((ulong)(this + lVar6 + 0x68) & 0xffffffffffff | 0x2bad000000000000)
        ;
      }
      *(long *)pMVar2 = lVar5;
      *(uint *)(lVar5 + 4) = puVar4[5];
      uVar7 = *(ulong *)(this + 0x48) + uVar7 * 0x30;
      if (((*(ulong *)(this + 0x48) ^ uVar7) & 0xffc0000000000000) != 0) {
        uVar7 = uVar7 & 0xffffffffffff | 0xc8a2000000000000;
      }
      *(undefined4 *)(lVar5 + 8) = *(undefined4 *)(uVar7 + 0x18);
      return lVar5;
    }
    if (_gMccDebug == '\0') {
      return 0;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to alloc DataStream object\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0;
    }
    pcVar3 = "%s:%d: Failed to alloc DataStream object\n\n";
  }
  else {
    if (_gMccDebug == '\0') {
      return 0;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Unsupported streamId value %u\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0;
    }
    pcVar3 = "%s:%d: Unsupported streamId value %u\n\n";
  }
  func_0xfffffe000bb86ffc(pcVar3);
  return 0;
}



// ==== [TEST/DEBUG] enableDataStream @ 0xfffffe0009802d48 ====
// Size: 1252 bytes

/* MCPolicyMgr::enableDataStream(MCDataStreamInfoObject*, MCDataStream**) */

undefined8 __thiscall
MCPolicyMgr::enableDataStream
          (MCPolicyMgr *this,MCDataStreamInfoObject *param_1,MCDataStream **param_2)

{
  undefined *puVar1;
  uint uVar2;
  uint uVar3;
  int iVar4;
  char *pcVar5;
  undefined8 uVar6;
  MCDataStream *pMVar7;
  ulong uVar8;
  long *plVar9;
  MCDataStream **extraout_x1;
  MCDataStream **extraout_x1_00;
  MCDataStream **extraout_x1_01;
  MCDataStream **ppMVar10;
  undefined1 auVar11 [16];
  
  if ((param_1 == (MCDataStreamInfoObject *)0x0) || (param_2 == (MCDataStream **)0x0)) {
    if (_gMccDebug == 0) {
      return 0xe00002c2;
    }
    func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Invalid arguments.\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0xe00002c2;
    }
    pcVar5 = "%s:%d: Invalid arguments.\n\n";
  }
  else {
    uVar2 = func_0xfffffe0008992d5c(param_1);
    if (uVar2 < 0x42) {
      if (*(int *)(this + 0x40) == 0) {
        if (_gMccDebug == 0) {
          return 0xe00002d8;
        }
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Datastreams are not configured yet\n");
        if (DAT_fffffe000c445029 == '\0') {
          return 0xe00002d8;
        }
        func_0xfffffe000bb86ffc("%s:%d: Datastreams are not configured yet\n\n");
        return 0xe00002d8;
      }
      if (((byte)this[0x278] & 1) != 0) {
        if ((2 < _gMccDebug) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "enableDataStream: Ignoring request from non-user client\n"),
           DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc
                    ("%s:%d: enableDataStream: Ignoring request from non-user client\n\n");
        }
        func_0xfffffe0008992d7c(param_1,1);
        return 0;
      }
      uVar6 = func_0xfffffe0008992d5c(param_1);
      pMVar7 = (MCDataStream *)(**(code **)(*(long *)this + 0x50))(this,uVar6);
      if (pMVar7 != (MCDataStream *)0x0) {
        uVar2 = func_0xfffffe0008992d50(param_1);
        if (uVar2 == 0xffffffff) {
          uVar2 = (**(code **)(*(long *)this + 0x18))(this,pMVar7);
        }
        uVar3 = func_0xfffffe0008992d5c(param_1);
        if (uVar3 < 0x41) {
          iVar4 = func_0xfffffe0008992d5c(param_1);
          puVar1 = PTR_DAT_fffffe0008141568;
          if ((*(uint *)PTR_DAT_fffffe0008141568 & 0xfffffff7) != 0) {
            func_0xfffffe000b946590(iVar4 * 4 + 0x80U & 0xfffc | 0x61d0001,uVar2,0,0,0,0);
          }
          if ((_gMccDebug & 0xfc) != 0) {
            func_0xfffffe0008992d5c(param_1);
            MCDataStream::getStreamName();
            func_0xfffffe0008992d44(param_1);
            func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "enableDataStream for stream %s size %d from driverInstance %d\n");
            if (DAT_fffffe000c445029 != '\0') {
              func_0xfffffe0008992d5c(param_1);
              MCDataStream::getStreamName();
              func_0xfffffe0008992d44(param_1);
              func_0xfffffe000bb86ffc
                        ("%s:%d: enableDataStream for stream %s size %d from driverInstance %d\n\n")
              ;
            }
          }
          uVar3 = func_0xfffffe0008992d44(param_1);
          uVar6 = MCDataStream::setInstanceRequestedSize(pMVar7,uVar3,uVar2);
          if ((int)uVar6 == 0) {
            uVar8 = func_0xfffffe0008992d90(param_1);
            if ((uVar8 & 1) != 0) {
              MCDataStream::setDataStreamFlags(pMVar7,1);
              func_0xfffffe0008992d7c(param_1,1);
            }
            uVar6 = (**(code **)(*(long *)this + 0x20))(this,pMVar7);
            if ((int)uVar6 == 0) {
              *param_2 = pMVar7;
            }
          }
          uVar3 = func_0xfffffe0008992d5c(param_1);
          ppMVar10 = extraout_x1_00;
          if (uVar3 < 0x41) {
            iVar4 = func_0xfffffe0008992d5c(param_1);
            if ((*(uint *)puVar1 & 0xfffffff7) == 0) {
              return uVar6;
            }
            func_0xfffffe000b946590((iVar4 * 4 + 0x80U & 0xfffc) + 0x61d0002,uVar2,0,0,0,0);
            return uVar6;
          }
        }
        else {
          enableDataStream(param_1,extraout_x1);
          ppMVar10 = extraout_x1_01;
        }
        auVar11 = enableDataStream(param_1,ppMVar10);
        pMVar7 = auVar11._8_8_;
        plVar9 = auVar11._0_8_;
        if (pMVar7 == (MCDataStream *)0x0) {
          uVar6 = 0xe00002c2;
          if ((_gMccDebug != 0) &&
             (func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                         "disableDataStream: Invalid arguments\n"), DAT_fffffe000c445029 != '\0')) {
            func_0xfffffe000bb86ffc("%s:%d: disableDataStream: Invalid arguments\n\n");
          }
        }
        else if ((int)plVar9[8] == 0) {
          uVar6 = 0xe00002d8;
          if ((_gMccDebug != 0) &&
             (func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                         "Datastreams are not configured yet\n"), DAT_fffffe000c445029 != '\0')) {
            func_0xfffffe000bb86ffc("%s:%d: Datastreams are not configured yet\n\n");
            uVar6 = 0xe00002d8;
          }
        }
        else {
          if ((*(byte *)(plVar9 + 0x4f) & 1) == 0) {
            uVar2 = MCDataStream::getStreamId(pMVar7);
            if (uVar2 < 0x41) {
              iVar4 = MCDataStream::getStreamId(pMVar7);
              puVar1 = PTR_DAT_fffffe0008141568;
              if ((*(uint *)PTR_DAT_fffffe0008141568 & 0xfffffff7) != 0) {
                func_0xfffffe000b946590(iVar4 * 4 + 0x180U & 0xfffc | 0x61d0001,0,0,0,0,0);
              }
              if ((_gMccDebug & 0xfc) != 0) {
                MCDataStream::getStreamName(pMVar7);
                func_0xfffffe000bb5d0b4
                          (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                           "disableDataStream for stream %s\n");
                if (DAT_fffffe000c445029 != '\0') {
                  MCDataStream::getStreamName(pMVar7);
                  func_0xfffffe000bb86ffc("%s:%d: disableDataStream for stream %s\n\n");
                }
              }
              MCDataStream::setInstanceRequestedSize(pMVar7,0,0);
              uVar6 = (**(code **)(*plVar9 + 0x20))(plVar9,pMVar7);
              uVar2 = MCDataStream::getStreamId(pMVar7);
              if (uVar2 < 0x41) {
                iVar4 = MCDataStream::getStreamId(pMVar7);
                if ((*(uint *)puVar1 & 0xfffffff7) == 0) {
                  return uVar6;
                }
                func_0xfffffe000b946590((iVar4 * 4 + 0x180U & 0xfffc) + 0x61d0002,0,0,0,0,0);
                return uVar6;
              }
            }
            else {
              disableDataStream(pMVar7);
            }
                    /* WARNING: Subroutine does not return */
            disableDataStream(pMVar7);
          }
          uVar6 = 0;
        }
        return uVar6;
      }
      if (_gMccDebug == 0) {
        return 0xe00002c2;
      }
      func_0xfffffe0008992d5c(param_1);
      MCDataStream::getStreamName();
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "enableDataStream: Failed to allocate DataStream object for stream %s\n");
      if (DAT_fffffe000c445029 == '\0') {
        return 0xe00002c2;
      }
      func_0xfffffe0008992d5c(param_1);
      MCDataStream::getStreamName();
      pcVar5 = "%s:%d: enableDataStream: Failed to allocate DataStream object for stream %s\n\n";
    }
    else {
      if (_gMccDebug == 0) {
        return 0xe00002c2;
      }
      func_0xfffffe0008992d5c(param_1);
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "enableDataStream: Invalid data stream id: %d\n");
      if (DAT_fffffe000c445029 == '\0') {
        return 0xe00002c2;
      }
      func_0xfffffe0008992d5c(param_1);
      pcVar5 = "%s:%d: enableDataStream: Invalid data stream id: %d\n\n";
    }
  }
  func_0xfffffe000bb86ffc(pcVar5);
  return 0xe00002c2;
}



// ==== [TEST/DEBUG] disableDataStream @ 0xfffffe000980322c ====
// Size: 648 bytes

/* MCPolicyMgr::disableDataStream(MCDataStream*) */

undefined8 __thiscall MCPolicyMgr::disableDataStream(MCPolicyMgr *this,MCDataStream *param_1)

{
  undefined *puVar1;
  uint uVar2;
  int iVar3;
  undefined8 uVar4;
  
  if (param_1 == (MCDataStream *)0x0) {
    uVar4 = 0xe00002c2;
    if ((_gMccDebug != 0) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"disableDataStream: Invalid arguments\n")
       , DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: disableDataStream: Invalid arguments\n\n");
    }
  }
  else if (*(int *)(this + 0x40) == 0) {
    uVar4 = 0xe00002d8;
    if ((_gMccDebug != 0) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Datastreams are not configured yet\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Datastreams are not configured yet\n\n");
      uVar4 = 0xe00002d8;
    }
  }
  else {
    if (((byte)this[0x278] & 1) == 0) {
      uVar2 = MCDataStream::getStreamId(param_1);
      if (uVar2 < 0x41) {
        iVar3 = MCDataStream::getStreamId(param_1);
        puVar1 = PTR_DAT_fffffe0008141568;
        if ((*(uint *)PTR_DAT_fffffe0008141568 & 0xfffffff7) != 0) {
          func_0xfffffe000b946590(iVar3 * 4 + 0x180U & 0xfffc | 0x61d0001,0,0,0,0,0);
        }
        if ((_gMccDebug & 0xfc) != 0) {
          MCDataStream::getStreamName(param_1);
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"disableDataStream for stream %s\n");
          if (DAT_fffffe000c445029 != '\0') {
            MCDataStream::getStreamName(param_1);
            func_0xfffffe000bb86ffc("%s:%d: disableDataStream for stream %s\n\n");
          }
        }
        MCDataStream::setInstanceRequestedSize(param_1,0,0);
        uVar4 = (**(code **)(*(long *)this + 0x20))(this,param_1);
        uVar2 = MCDataStream::getStreamId(param_1);
        if (uVar2 < 0x41) {
          iVar3 = MCDataStream::getStreamId(param_1);
          if ((*(uint *)puVar1 & 0xfffffff7) == 0) {
            return uVar4;
          }
          func_0xfffffe000b946590((iVar3 * 4 + 0x180U & 0xfffc) + 0x61d0002,0,0,0,0,0);
          return uVar4;
        }
      }
      else {
        disableDataStream(param_1);
      }
                    /* WARNING: Subroutine does not return */
      disableDataStream(param_1);
    }
    uVar4 = 0;
  }
  return uVar4;
}



// ==== [TEST/DEBUG] disableAllDataStreams @ 0xfffffe00098034b4 ====
// Size: 324 bytes

/* MCPolicyMgr::disableAllDataStreams() */

undefined8 __thiscall MCPolicyMgr::disableAllDataStreams(MCPolicyMgr *this)

{
  undefined8 uVar1;
  MCDataStream *this_00;
  long lVar2;
  
  if ((2 < _gMccDebug) &&
     (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Disable all data streams\n"),
     DAT_fffffe000c445029 != '\0')) {
    func_0xfffffe000bb86ffc("%s:%d: Disable all data streams\n\n");
  }
  if (*(int *)(this + 0x40) == 0) {
    uVar1 = 0xe00002d8;
    if ((_gMccDebug != 0) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Datastreams are not configured yet\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Datastreams are not configured yet\n\n");
    }
  }
  else {
    lVar2 = 0x68;
    do {
      this_00 = *(MCDataStream **)(this + lVar2);
      if (this_00 != (MCDataStream *)0x0) {
        MCDataStream::clearTotalRequestedSize(this_00);
        uVar1 = (**(code **)(*(long *)this + 0x20))(this,this_00);
        if ((int)uVar1 != 0) {
          return uVar1;
        }
      }
      lVar2 = lVar2 + 8;
    } while (lVar2 != 0x278);
    uVar1 = 0;
  }
  return uVar1;
}



// ==== [TEST/DEBUG] registerForStreamUpdates @ 0xfffffe00098035f8 ====
// Size: 24 bytes

/* MCPolicyMgr::registerForStreamUpdates(void (*)(void*, void*, MCDataStreamId, unsigned int),
   void*, void*) */

undefined8 __thiscall
MCPolicyMgr::registerForStreamUpdates
          (MCPolicyMgr *this,_func_void_void_ptr_void_ptr_MCDataStreamId_uint *param_1,void *param_2
          ,void *param_3)

{
  *(_func_void_void_ptr_void_ptr_MCDataStreamId_uint **)(this + 0x280) = param_1;
  *(void **)(this + 0x288) = param_2;
  *(void **)(this + 0x290) = param_3;
  return 0;
}



// ==== [TEST/DEBUG] getQuotaGrpRequestedSize @ 0xfffffe0009803610 ====
// Size: 216 bytes

/* MCPolicyMgr::getQuotaGrpRequestedSize(unsigned int) */

ulong __thiscall MCPolicyMgr::getQuotaGrpRequestedSize(MCPolicyMgr *this,uint param_1)

{
  int iVar1;
  MCDataStream *this_00;
  ulong uVar2;
  long lVar3;
  
  if (param_1 < 0x20) {
    lVar3 = 0;
    uVar2 = 0;
    do {
      if (*(int *)(this + lVar3 * 4 + (ulong)param_1 * 0x20 + 0x298) == 0x42) {
        return uVar2;
      }
      this_00 = (MCDataStream *)(**(code **)(*(long *)this + 0x50))(this);
      if (this_00 == (MCDataStream *)0x0) {
        uVar2 = func_0xfffffe000bcf8114
                          (
                          "\"%s: \" \"Failed to get the data stream for grp %d streamId %d\" @%s:%d"
                          );
        return uVar2;
      }
      iVar1 = MCDataStream::getRequestedSize(this_00);
      uVar2 = (ulong)(uint)(iVar1 + (int)uVar2);
      lVar3 = lVar3 + 1;
    } while (lVar3 != 8);
  }
  else {
    uVar2 = 0;
  }
  return uVar2;
}



// ==== [TEST/DEBUG] getDataStreamCacheUsage @ 0xfffffe00098036e8 ====
// Size: 336 bytes

/* MCPolicyMgr::getDataStreamCacheUsage(MCDataStream*, unsigned long long*) */

undefined8 __thiscall
MCPolicyMgr::getDataStreamCacheUsage(MCPolicyMgr *this,MCDataStream *param_1,ulonglong *param_2)

{
  MCPolicyMgr *pMVar1;
  uint uVar2;
  uint uVar3;
  undefined4 uVar4;
  long *plVar5;
  MCDataStream *pMVar6;
  long lVar7;
  ulonglong *puVar8;
  undefined8 uVar9;
  undefined1 auVar10 [16];
  long local_48;
  
  local_48 = 0;
  puVar8 = param_2;
  auVar10 = (**(code **)(*(long *)this + 0x78))();
  pMVar6 = auVar10._0_8_;
  if (*(long *)(this + 0x38) == 0) {
    plVar5 = (long *)getDataStreamCacheUsage(pMVar6,auVar10._8_8_);
    uVar9 = 0xe00002d8;
    if ((int)plVar5[8] == 0) {
      if ((_gMccDebug != '\0') &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Datastreams are not configured yet\n")
         , DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: Datastreams are not configured yet\n\n");
      }
    }
    else {
      pMVar6 = (MCDataStream *)(**(code **)(*plVar5 + 0x50))();
      if (pMVar6 == (MCDataStream *)0x0) {
        uVar9 = 0xe00002f0;
      }
      else {
        lVar7 = (**(code **)(*plVar5 + 0x78))(plVar5,pMVar6);
        uVar9 = MCDataStream::getStreamName(pMVar6);
        func_0xfffffe000b5409b4(puVar8,uVar9,0x20);
        *(undefined4 *)(puVar8 + 8) = *(undefined4 *)(lVar7 + 4);
        uVar4 = MCDataStream::getRequestedSize(pMVar6);
        *(undefined4 *)(puVar8 + 4) = uVar4;
        uVar4 = MCDataStream::getAssignedSize(pMVar6);
        *(undefined4 *)((long)puVar8 + 0x24) = uVar4;
        uVar4 = MCDataStream::getStartingDSID(pMVar6);
        *(undefined4 *)(puVar8 + 5) = uVar4;
        uVar4 = MCDataStream::getEndingDSID(pMVar6);
        *(undefined4 *)((long)puVar8 + 0x2c) = uVar4;
        uVar4 = MCDataStream::getStreamId(pMVar6);
        *(undefined4 *)((long)puVar8 + 100) = *(undefined4 *)(lVar7 + 8);
        *(undefined4 *)(puVar8 + 0xd) = uVar4;
        puVar8[6] = *(ulonglong *)(lVar7 + 0xc);
        (**(code **)(*plVar5 + 0xc0))(plVar5,pMVar6,puVar8 + 7);
        uVar9 = 0;
      }
    }
    return uVar9;
  }
  *param_2 = 0;
  uVar2 = *(uint *)(pMVar6 + 0xc);
  if (uVar2 <= *(uint *)(pMVar6 + 0x10)) {
    do {
      if (uVar2 < 0x20) {
        lVar7 = (ulong)uVar2 * 0x20;
        pMVar1 = this + (long)(int)lVar7 + 0x29c;
        if (lVar7 != (int)lVar7) {
          pMVar1 = (MCPolicyMgr *)
                   ((ulong)(this + lVar7 + 0x29c) & 0xffffffffffff | 0x2bad000000000000);
        }
        if (*(int *)pMVar1 != 0x42) goto LAB_fffffe00098037d8;
        (**(code **)(**(long **)(this + 0x38) + 0x8e0))
                  (*(long **)(this + 0x38),(ulong)uVar2,param_2);
      }
      else {
LAB_fffffe00098037d8:
        for (uVar3 = *(uint *)(pMVar6 + 0x14); uVar3 <= *(uint *)(pMVar6 + 0x18); uVar3 = uVar3 + 1)
        {
          local_48 = 0;
          (**(code **)(**(long **)(this + 0x38) + 0x8d8))(*(long **)(this + 0x38),uVar3,&local_48);
          *param_2 = *param_2 + local_48;
        }
      }
      uVar2 = uVar2 + 1;
    } while (uVar2 <= *(uint *)(pMVar6 + 0x10));
  }
  return 0;
}



// ==== [TEST/DEBUG] copyDataStreamInfo @ 0xfffffe0009803838 ====
// Size: 392 bytes

/* MCPolicyMgr::copyDataStreamInfo(MCDataStreamId, dataStreamInfo*) */

undefined8 __thiscall
MCPolicyMgr::copyDataStreamInfo(MCPolicyMgr *this,undefined8 param_2,long param_3)

{
  undefined4 uVar1;
  MCDataStream *this_00;
  long lVar2;
  undefined8 uVar3;
  
  uVar3 = 0xe00002d8;
  if (*(int *)(this + 0x40) == 0) {
    if ((_gMccDebug != '\0') &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Datastreams are not configured yet\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Datastreams are not configured yet\n\n");
    }
  }
  else {
    this_00 = (MCDataStream *)(**(code **)(*(long *)this + 0x50))();
    if (this_00 == (MCDataStream *)0x0) {
      uVar3 = 0xe00002f0;
    }
    else {
      lVar2 = (**(code **)(*(long *)this + 0x78))(this,this_00);
      uVar3 = MCDataStream::getStreamName(this_00);
      func_0xfffffe000b5409b4(param_3,uVar3,0x20);
      *(undefined4 *)(param_3 + 0x40) = *(undefined4 *)(lVar2 + 4);
      uVar1 = MCDataStream::getRequestedSize(this_00);
      *(undefined4 *)(param_3 + 0x20) = uVar1;
      uVar1 = MCDataStream::getAssignedSize(this_00);
      *(undefined4 *)(param_3 + 0x24) = uVar1;
      uVar1 = MCDataStream::getStartingDSID(this_00);
      *(undefined4 *)(param_3 + 0x28) = uVar1;
      uVar1 = MCDataStream::getEndingDSID(this_00);
      *(undefined4 *)(param_3 + 0x2c) = uVar1;
      uVar1 = MCDataStream::getStreamId(this_00);
      *(undefined4 *)(param_3 + 100) = *(undefined4 *)(lVar2 + 8);
      *(undefined4 *)(param_3 + 0x68) = uVar1;
      *(undefined8 *)(param_3 + 0x30) = *(undefined8 *)(lVar2 + 0xc);
      (**(code **)(*(long *)this + 0xc0))(this,this_00,param_3 + 0x38);
      uVar3 = 0;
    }
  }
  return uVar3;
}



// ==== [TEST/DEBUG] enableDataStreamForTest @ 0xfffffe00098039c0 ====
// Size: 1156 bytes

/* MCPolicyMgr::enableDataStreamForTest(MCDataStreamUCReq*) */

undefined8 __thiscall
MCPolicyMgr::enableDataStreamForTest(MCPolicyMgr *this,MCDataStreamUCReq *param_1)

{
  uint uVar1;
  code *pcVar2;
  char *pcVar3;
  MCDataStream *this_00;
  long lVar4;
  undefined8 uVar5;
  ulong unaff_x30;
  
  if (param_1 == (MCDataStreamUCReq *)0x0) {
    if (_gMccDebug == 0) {
      return 0xe00002c2;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Invalid arguments. Request ptr is null\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0xe00002c2;
    }
    pcVar3 = "%s:%d: Invalid arguments. Request ptr is null\n\n";
  }
  else if (*(uint *)param_1 < 0x42) {
    if (*(int *)(this + 0x40) == 0) {
      if (_gMccDebug == 0) {
        return 0xe00002d8;
      }
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Datastreams are not configured yet\n");
      if (DAT_fffffe000c445029 == '\0') {
        return 0xe00002d8;
      }
      func_0xfffffe000bb86ffc("%s:%d: Datastreams are not configured yet\n\n");
      return 0xe00002d8;
    }
    this_00 = (MCDataStream *)(**(code **)(*(long *)this + 0x50))(this);
    if (this_00 == (MCDataStream *)0x0) {
      if (_gMccDebug == 0) {
        return 0xe00002c9;
      }
      MCDataStream::getStreamName(*(undefined4 *)param_1);
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "Failed to allocate DataStream object for stream %s\n");
      if (DAT_fffffe000c445029 == '\0') {
        return 0xe00002c9;
      }
      MCDataStream::getStreamName(*(undefined4 *)param_1);
      func_0xfffffe000bb86ffc("%s:%d: Failed to allocate DataStream object for stream %s\n\n");
      return 0xe00002c9;
    }
    lVar4 = (**(code **)(*(long *)this + 0x80))(this,*(undefined4 *)(this_00 + 0x34));
    if ((lVar4 != 0) && (*(int *)(lVar4 + 0xc) != 0xffff)) {
      if ((((byte)param_1[8] & 1) != 0) && (((byte)this[0x278] & 1) != 0)) {
        if (2 < _gMccDebug) {
          MCDataStream::getStreamName(*(undefined4 *)param_1);
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Force updating ds %s to size %d\n");
          if (DAT_fffffe000c445029 != '\0') {
            MCDataStream::getStreamName(*(undefined4 *)param_1);
            func_0xfffffe000bb86ffc("%s:%d: Force updating ds %s to size %d\n\n");
          }
        }
        for (uVar1 = *(uint *)(lVar4 + 0xc); uVar1 <= *(uint *)(lVar4 + 0x10); uVar1 = uVar1 + 1) {
          sendQuotaRequestToPMP(this,uVar1,*(uint *)(param_1 + 4),2);
        }
        return 0;
      }
      if ((_gMccDebug & 0xfc) != 0) {
        MCDataStream::getStreamName(*(undefined4 *)param_1);
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "enableDataStreamForTest for stream %s size %d from driverInstance %d\n");
        if (DAT_fffffe000c445029 != '\0') {
          MCDataStream::getStreamName(*(undefined4 *)param_1);
          func_0xfffffe000bb86ffc
                    (
                    "%s:%d: enableDataStreamForTest for stream %s size %d from driverInstance %d\n\n"
                    );
        }
      }
      uVar5 = MCDataStream::setInstanceRequestedSize
                        (this_00,*(uint *)(param_1 + 0xc),*(uint *)(param_1 + 4));
      if ((int)uVar5 != 0) {
        return uVar5;
      }
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) == 0) {
                    /* WARNING: Could not recover jumptable at 0xfffffe0009803e38. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
        uVar5 = (**(code **)(*(long *)this + 0x20))
                          (this,this_00,(undefined8 *)(*(long *)this + 0x20));
        return uVar5;
      }
                    /* WARNING: Does not return */
      pcVar2 = (code *)SoftwareBreakpoint(0xc471,0xfffffe0009803e30);
      (*pcVar2)();
    }
    if (_gMccDebug == 0) {
      return 0xe00002c2;
    }
    MCDataStream::getStreamName(*(undefined4 *)param_1);
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
               "Failed to find config entry for DataStream %s\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0xe00002c2;
    }
    MCDataStream::getStreamName(*(undefined4 *)param_1);
    pcVar3 = "%s:%d: Failed to find config entry for DataStream %s\n\n";
  }
  else {
    if (_gMccDebug == 0) {
      return 0xe00002c2;
    }
    func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Invalid data stream id: %d\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0xe00002c2;
    }
    pcVar3 = "%s:%d: Invalid data stream id: %d\n\n";
  }
  func_0xfffffe000bb86ffc(pcVar3);
  return 0xe00002c2;
}



// ==== [TEST/DEBUG] sendQuotaRequestToPMP @ 0xfffffe0009803e44 ====
// Size: 624 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe0009803f9c) */
/* WARNING: Removing unreachable block (ram,0xfffffe0009803f50) */
/* MCPolicyMgr::sendQuotaRequestToPMP(unsigned int, unsigned int, unsigned int) */

undefined8 __thiscall
MCPolicyMgr::sendQuotaRequestToPMP(MCPolicyMgr *this,uint param_1,uint param_2,uint param_3)

{
  long lVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  ulong uVar5;
  undefined8 uVar6;
  
  if (((byte)this[0x50] & 1) == 0) {
    if (((_gMccDebug & 0xfc) != 0) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "enableDataStream Writing to MCache-PMP for quota group %d, Requested Size :%d, Flags: 0x%x\n"
                  ), DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc
                (
                "%s:%d: enableDataStream Writing to MCache-PMP for quota group %d, Requested Size :%d, Flags: 0x%x\n\n"
                );
    }
    if ((uint)(*(int *)(this + 0x1c) << 2) <= param_1) {
      uVar6 = func_0xfffffe000bcf8114("\"QuotaGroup %d is not supported\\n\" @%s:%d");
      return uVar6;
    }
    iVar3 = (**(code **)(**(long **)(this + 0x38) + 0x8f8))();
    uVar4 = (**(code **)(**(long **)(this + 0x38) + 0x8f8))(**(long **)(this + 0x38) + 0x8f8);
    uVar2 = 0;
    if (uVar4 != 0) {
      uVar2 = ((param_2 + iVar3) - 1) / uVar4;
    }
    uVar5 = (**(code **)(**(long **)(this + 0x38) + 0x980))
                      (*(long **)(this + 0x38),*(int *)(this + 0xc) + (param_1 >> 2),0);
    lVar1 = ((ulong)param_1 & 3) << 4;
    if ((4 < _gMccDebug) &&
       (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"M$PMP %x, %x, %llx \n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: M$PMP %x, %x, %llx \n\n");
    }
    (**(code **)(**(long **)(this + 0x38) + 0x978))
              (*(long **)(this + 0x38),*(int *)(this + 0xc) + (param_1 >> 2),
               uVar5 & (0xffffL << lVar1 ^ 0xffffffffffffffffU) |
               ((ulong)(uVar2 + 0x1ffff >> 0x11 & 0xfff) | ((ulong)param_3 & 3) << 0xc) << lVar1);
  }
  return 0;
}



// ==== [TEST/DEBUG] restoreDefaultQuotas @ 0xfffffe00098040b4 ====
// Size: 432 bytes

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* MCPolicyMgr::restoreDefaultQuotas() */

undefined8 __thiscall MCPolicyMgr::restoreDefaultQuotas(MCPolicyMgr *this)

{
  int iVar1;
  undefined *puVar2;
  uint uVar3;
  undefined4 uVar4;
  undefined4 *puVar5;
  char *pcVar6;
  MCDataStream *pMVar7;
  MCPolicyMgr *pMVar8;
  long lVar9;
  ulong uVar10;
  uint uVar11;
  undefined8 uVar12;
  undefined1 auVar13 [16];
  undefined8 uStack_100;
  undefined8 uStack_f8;
  undefined1 *puStack_f0;
  char *pcStack_e8;
  undefined *puStack_e0;
  undefined8 uStack_d8;
  ulong uStack_d0;
  MCPolicyMgr *pMStack_c8;
  undefined1 *puStack_c0;
  code *pcStack_b8;
  char *local_b0;
  ulong local_a8;
  char *pcStack_a0;
  ulong local_98;
  ulong uStack_90;
  ulong local_88;
  ulong uStack_80;
  ulong local_78;
  ulong uStack_70;
  
  puVar2 = PTR_DAT_fffffe0008141520;
  if (*(int *)(this + 0x40) != 0) {
    uVar10 = 0;
    do {
      puVar5 = (undefined4 *)(**(code **)(*(long *)this + 0x80))(this,uVar10);
      uVar4 = *puVar5;
      pcVar6 = (char *)MCDataStream::getStreamName(uVar4);
      if (puVar5[3] != 0xffff) {
        if ((__gMccDebug & 0xfc) != 0) {
          local_a8 = (ulong)(uint)puVar5[2];
          pcStack_a0 = (char *)(ulong)(uint)puVar5[5];
          local_98 = (ulong)(uint)puVar5[6];
          uStack_90 = (ulong)(uint)puVar5[7];
          local_88 = (ulong)(uint)puVar5[8];
          uStack_80 = (ulong)(uint)puVar5[10];
          local_b0 = pcVar6;
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,puVar2,0,
                     "Stream:%s priority:%d DSID:[%d-%d] Policy:%d Size:%d Persistence:%d\n");
          if (DAT_fffffe000c445029 != '\0') {
            local_98 = (ulong)(uint)puVar5[2];
            uStack_90 = (ulong)(uint)puVar5[5];
            local_88 = (ulong)(uint)puVar5[6];
            uStack_80 = (ulong)(uint)puVar5[7];
            local_78 = (ulong)(uint)puVar5[8];
            uStack_70 = (ulong)(uint)puVar5[10];
            local_a8 = 0x2d0;
            local_b0 = "restoreDefaultQuotas";
            pcStack_a0 = pcVar6;
            func_0xfffffe000bb86ffc
                      (
                      "%s:%d: Stream:%s priority:%d DSID:[%d-%d] Policy:%d Size:%d Persistence:%d\n\n"
                      );
          }
        }
        pMVar7 = (MCDataStream *)(**(code **)(*(long *)this + 0x50))(this,uVar4);
        if (pMVar7 == (MCDataStream *)0x0) {
          auVar13 = restoreDefaultQuotas();
          pMVar7 = auVar13._8_8_;
          pMVar8 = auVar13._0_8_;
          puStack_f0 = &_gMccDebug;
          pcStack_e8 = "Stream:%s priority:%d DSID:[%d-%d] Policy:%d Size:%d Persistence:%d\n";
          puStack_e0 = puVar2;
          uStack_d8 = 0xffff;
          pcStack_b8 = evaluateDataStream;
          uStack_d0 = uVar10;
          pMStack_c8 = this;
          puStack_c0 = &stack0xfffffffffffffff0;
          lVar9 = (**(code **)(*(long *)pMVar8 + 0x80))(pMVar8,*(undefined4 *)(pMVar7 + 0x34));
          if (lVar9 == 0) {
            uVar12 = 0xe00002c9;
            if (_gMccDebug != '\0') {
              func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to get DS configuration\n")
              ;
              if (DAT_fffffe000c445029 != '\0') {
                func_0xfffffe000bb86ffc("%s:%d: Failed to get DS configuration\n\n");
              }
            }
          }
          else {
            uStack_100 = 0;
            uStack_f8 = 0;
            iVar1 = *(int *)(lVar9 + 0x1c);
            if (iVar1 - 2U < 2) {
              if (((byte)pMVar8[0x50] & 1) == 0) {
                if ((__gMccDebug & 0xfc) != 0) {
                  MCDataStream::getStreamName(pMVar7);
                  MCDataStream::getRequestedSize(pMVar7);
                  MCDataStream::getAssignedSize(pMVar7);
                  func_0xfffffe000bb5d0b4
                            (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                             "Request on stream %s for size 0x%x bytes. Current stream size: 0x%x\n"
                            );
                  if (DAT_fffffe000c445029 != '\0') {
                    MCDataStream::getStreamName(pMVar7);
                    MCDataStream::getRequestedSize(pMVar7);
                    MCDataStream::getAssignedSize(pMVar7);
                    func_0xfffffe000bb86ffc
                              (
                              "%s:%d: Request on stream %s for size 0x%x bytes. Current stream size: 0x%x\n\n"
                              );
                  }
                }
                uVar11 = *(uint *)(lVar9 + 0xc);
                if (*(uint *)(lVar9 + 0x10) < uVar11) {
                  uVar12 = 0xe00002e6;
                }
                else {
                  do {
                    uVar3 = getQuotaGrpRequestedSize(pMVar8,uVar11);
                    sendQuotaRequestToPMP(pMVar8,uVar11,uVar3,0);
                    uVar11 = uVar11 + 1;
                  } while (uVar11 <= *(uint *)(lVar9 + 0x10));
                  uVar12 = 0;
                }
                uStack_100 = 0;
                MemCacheCommandQueue::queueEvent
                          (*(MemCacheCommandQueue **)(*(long *)(pMVar8 + 0x38) + 0x3f8),
                           (memcache_cmd_entry *)&uStack_100);
                uVar4 = MCDataStream::getRequestedSize(pMVar7);
                *(undefined4 *)(pMVar7 + 0x30) = uVar4;
              }
              else {
                if ((__gMccDebug & 0xfc) != 0) {
                  func_0xfffffe000bb5d0b4
                            (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                             "MemCache Policy management is disabled\n");
                  if (DAT_fffffe000c445029 != '\0') {
                    func_0xfffffe000bb86ffc("%s:%d: MemCache Policy management is disabled\n\n");
                  }
                }
                uVar12 = 0;
              }
            }
            else {
              if (iVar1 != 1) {
                auVar13 = evaluateDataStream((MCDataStream *)(lVar9 + 0x1c));
                pMVar8 = auVar13._0_8_;
                if (2 < _gMccDebug) {
                  func_0xfffffe000bb5d0b4
                            (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"User Client only mode: %d\n");
                  if (DAT_fffffe000c445029 != '\0') {
                    func_0xfffffe000bb86ffc("%s:%d: User Client only mode: %d\n\n");
                  }
                }
                if (*(int *)(pMVar8 + 0x40) == 0) {
                  uVar12 = 0xe00002d8;
                  if (_gMccDebug != '\0') {
                    func_0xfffffe000bb5d0b4
                              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                               "Datastreams are not configured yet\n");
                    if (DAT_fffffe000c445029 != '\0') {
                      func_0xfffffe000bb86ffc("%s:%d: Datastreams are not configured yet\n\n");
                    }
                  }
                }
                else {
                  if (((auVar13._8_8_ & 1) == 0) && (((byte)pMVar8[0x278] & 1) != 0)) {
                    (**(code **)(*(long *)pMVar8 + 0x68))(pMVar8);
                    restoreDefaultQuotas(pMVar8);
                  }
                  uVar12 = 0;
                  pMVar8[0x278] = auVar13[8];
                }
                return uVar12;
              }
              uVar12 = 0;
              *(undefined4 *)(pMVar7 + 0x30) = *(undefined4 *)(lVar9 + 0x20);
            }
            uVar10 = MCDataStream::getDataStreamFlags(pMVar7);
            if ((uVar10 & 1) != 0) {
              MCDataStream::clearDataStreamFlags(pMVar7,1);
              if (2 < _gMccDebug) {
                MCDataStream::getStreamName(pMVar7);
                func_0xfffffe000bb5d0b4
                          (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                           "Deprioritize on stream %s on request from client\n");
                if (DAT_fffffe000c445029 != '\0') {
                  MCDataStream::getStreamName(pMVar7);
                  func_0xfffffe000bb86ffc
                            ("%s:%d: Deprioritize on stream %s on request from client\n\n");
                }
              }
              uVar11 = *(uint *)(lVar9 + 0x14);
              if (uVar11 <= *(uint *)(lVar9 + 0x18)) {
                do {
                  uVar12 = (**(code **)(**(long **)(pMVar8 + 0x38) + 0x968))
                                     (*(long **)(pMVar8 + 0x38),uVar11);
                  uVar11 = uVar11 + 1;
                } while (uVar11 <= *(uint *)(lVar9 + 0x18));
              }
            }
          }
          return uVar12;
        }
        MCDataStream::setInstanceRequestedSize(pMVar7,0,puVar5[9]);
        for (uVar11 = puVar5[3]; uVar11 <= (uint)puVar5[4]; uVar11 = uVar11 + 1) {
          sendQuotaRequestToPMP(this,uVar11,puVar5[8],2);
        }
      }
      uVar11 = (int)uVar10 + 1;
      uVar10 = (ulong)uVar11;
    } while (uVar11 < *(uint *)(this + 0x40));
  }
  return 0;
}



// ==== [TEST/DEBUG] evaluateDataStream @ 0xfffffe0009804264 ====
// Size: 820 bytes

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* MCPolicyMgr::evaluateDataStream(MCDataStream*) */

undefined8 __thiscall MCPolicyMgr::evaluateDataStream(MCPolicyMgr *this,MCDataStream *param_1)

{
  int iVar1;
  uint uVar2;
  undefined4 uVar3;
  long lVar4;
  ulong uVar5;
  MCPolicyMgr *this_00;
  uint uVar6;
  undefined8 uVar7;
  undefined1 auVar8 [16];
  undefined8 local_50;
  undefined8 uStack_48;
  
  lVar4 = (**(code **)(*(long *)this + 0x80))(this,*(undefined4 *)(param_1 + 0x34));
  if (lVar4 == 0) {
    uVar7 = 0xe00002c9;
    if (_gMccDebug != '\0') {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Failed to get DS configuration\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: Failed to get DS configuration\n\n");
      }
    }
  }
  else {
    local_50 = 0;
    uStack_48 = 0;
    iVar1 = *(int *)(lVar4 + 0x1c);
    if (iVar1 - 2U < 2) {
      if (((byte)this[0x50] & 1) == 0) {
        if ((__gMccDebug & 0xfc) != 0) {
          MCDataStream::getStreamName(param_1);
          MCDataStream::getRequestedSize(param_1);
          MCDataStream::getAssignedSize(param_1);
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "Request on stream %s for size 0x%x bytes. Current stream size: 0x%x\n");
          if (DAT_fffffe000c445029 != '\0') {
            MCDataStream::getStreamName(param_1);
            MCDataStream::getRequestedSize(param_1);
            MCDataStream::getAssignedSize(param_1);
            func_0xfffffe000bb86ffc
                      (
                      "%s:%d: Request on stream %s for size 0x%x bytes. Current stream size: 0x%x\n\n"
                      );
          }
        }
        uVar6 = *(uint *)(lVar4 + 0xc);
        if (*(uint *)(lVar4 + 0x10) < uVar6) {
          uVar7 = 0xe00002e6;
        }
        else {
          do {
            uVar2 = getQuotaGrpRequestedSize(this,uVar6);
            sendQuotaRequestToPMP(this,uVar6,uVar2,0);
            uVar6 = uVar6 + 1;
          } while (uVar6 <= *(uint *)(lVar4 + 0x10));
          uVar7 = 0;
        }
        local_50 = 0;
        MemCacheCommandQueue::queueEvent
                  (*(MemCacheCommandQueue **)(*(long *)(this + 0x38) + 0x3f8),
                   (memcache_cmd_entry *)&local_50);
        uVar3 = MCDataStream::getRequestedSize(param_1);
        *(undefined4 *)(param_1 + 0x30) = uVar3;
      }
      else {
        if ((__gMccDebug & 0xfc) != 0) {
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "MemCache Policy management is disabled\n");
          if (DAT_fffffe000c445029 != '\0') {
            func_0xfffffe000bb86ffc("%s:%d: MemCache Policy management is disabled\n\n");
          }
        }
        uVar7 = 0;
      }
    }
    else {
      if (iVar1 != 1) {
        auVar8 = evaluateDataStream((MCDataStream *)(lVar4 + 0x1c));
        this_00 = auVar8._0_8_;
        if (2 < _gMccDebug) {
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"User Client only mode: %d\n");
          if (DAT_fffffe000c445029 != '\0') {
            func_0xfffffe000bb86ffc("%s:%d: User Client only mode: %d\n\n");
          }
        }
        if (*(int *)(this_00 + 0x40) == 0) {
          uVar7 = 0xe00002d8;
          if (_gMccDebug != '\0') {
            func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "Datastreams are not configured yet\n");
            if (DAT_fffffe000c445029 != '\0') {
              func_0xfffffe000bb86ffc("%s:%d: Datastreams are not configured yet\n\n");
            }
          }
        }
        else {
          if (((auVar8._8_8_ & 1) == 0) && (((byte)this_00[0x278] & 1) != 0)) {
            (**(code **)(*(long *)this_00 + 0x68))(this_00);
            restoreDefaultQuotas(this_00);
          }
          uVar7 = 0;
          this_00[0x278] = auVar8[8];
        }
        return uVar7;
      }
      uVar7 = 0;
      *(undefined4 *)(param_1 + 0x30) = *(undefined4 *)(lVar4 + 0x20);
    }
    uVar5 = MCDataStream::getDataStreamFlags(param_1);
    if ((uVar5 & 1) != 0) {
      MCDataStream::clearDataStreamFlags(param_1,1);
      if (2 < _gMccDebug) {
        MCDataStream::getStreamName(param_1);
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "Deprioritize on stream %s on request from client\n");
        if (DAT_fffffe000c445029 != '\0') {
          MCDataStream::getStreamName(param_1);
          func_0xfffffe000bb86ffc("%s:%d: Deprioritize on stream %s on request from client\n\n");
        }
      }
      uVar6 = *(uint *)(lVar4 + 0x14);
      if (uVar6 <= *(uint *)(lVar4 + 0x18)) {
        do {
          uVar7 = (**(code **)(**(long **)(this + 0x38) + 0x968))(*(long **)(this + 0x38),uVar6);
          uVar6 = uVar6 + 1;
        } while (uVar6 <= *(uint *)(lVar4 + 0x18));
      }
    }
  }
  return uVar7;
}



// ==== [TEST/DEBUG] testMode @ 0xfffffe0009804598 ====
// Size: 312 bytes

/* MCPolicyMgr::testMode(bool) */

undefined8 __thiscall MCPolicyMgr::testMode(MCPolicyMgr *this,bool param_1)

{
  undefined8 uVar1;
  
  if (2 < _gMccDebug) {
    func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"User Client only mode: %d\n");
    if (DAT_fffffe000c445029 != '\0') {
      func_0xfffffe000bb86ffc("%s:%d: User Client only mode: %d\n\n");
    }
  }
  if (*(int *)(this + 0x40) == 0) {
    uVar1 = 0xe00002d8;
    if ((_gMccDebug != 0) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Datastreams are not configured yet\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Datastreams are not configured yet\n\n");
    }
  }
  else {
    if ((!param_1) && (((byte)this[0x278] & 1) != 0)) {
      (**(code **)(*(long *)this + 0x68))(this);
      restoreDefaultQuotas(this);
    }
    uVar1 = 0;
    this[0x278] = (MCPolicyMgr)param_1;
  }
  return uVar1;
}



// ==== [TEST/DEBUG] sendCommandToPMP @ 0xfffffe00098046d0 ====
// Size: 412 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe00098047f4) */
/* MCPolicyMgr::sendCommandToPMP(memcache_cmd_entry*) */

byte __thiscall MCPolicyMgr::sendCommandToPMP(MCPolicyMgr *this,memcache_cmd_entry *param_1)

{
  MCPolicyMgr MVar1;
  void *pvVar2;
  uint uVar3;
  long lVar4;
  
  MVar1 = this[0x50];
  if (((byte)MVar1 & 1) == 0) {
    uVar3 = 1;
    if ((*(ushort *)(this + 8) + 1 & 0xfff) != 0) {
      uVar3 = *(ushort *)(this + 8) + 1;
    }
    *(short *)(this + 8) = (short)uVar3;
    *(ulong *)param_1 = *(ulong *)param_1 & 0xfffffffffffff000 | (ulong)(uVar3 & 0xfff);
    if ((4 < _gMccDebug) &&
       (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"M$PMP CMD %x, %d \n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: M$PMP CMD %x, %d \n\n");
    }
    (**(code **)(**(long **)(this + 0x38) + 0x978))
              (*(long **)(this + 0x38),*(int *)(this + 0x14) + 1,*(undefined8 *)(param_1 + 8));
    lVar4 = **(long **)(this + 0x38);
    (**(code **)(lVar4 + 0x978))
              (lVar4 + 0x978,*(long **)(this + 0x38),*(undefined4 *)(this + 0x14),
               *(undefined8 *)param_1);
    pvVar2 = *(void **)(this + 0x30);
    if (pvVar2 == (void *)0x0) {
      AppleMemCacheControllerV2::registerForPeriodicCall
                (*(_func_void_void_ptr **)(this + 0x38),(MCPolicyMgr *)updateDataStreamSize,
                 (void *)0x0,(void **)this);
      pvVar2 = *(void **)(this + 0x30);
    }
    AppleMemCacheControllerV2::setPeriodicCallInterval
              (*(AppleMemCacheControllerV2 **)(this + 0x38),pvVar2,300);
  }
  return ((byte)MVar1 ^ 0xff) & 1;
}



// ==== [TEST/DEBUG] updateDataStreamSize @ 0xfffffe000980486c ====
// Size: 448 bytes

/* MCPolicyMgr::updateDataStreamSize(void*) */

ulong MCPolicyMgr::updateDataStreamSize(void *param_1)

{
  ushort uVar1;
  uint uVar2;
  int iVar3;
  ulong uVar4;
  uint uVar5;
  byte *pbVar6;
  uint uVar7;
  undefined8 in_x3;
  uint uVar8;
  undefined8 in_x4;
  long lVar9;
  long *plVar10;
  ushort *puVar11;
  undefined1 auVar12 [16];
  byte local_81;
  ushort local_80 [20];
  long local_58;
  
  local_58 = *(long *)PTR_DAT_fffffe0008141518;
  local_81 = 0;
  uVar5 = 0;
  uVar2 = (**(code **)(**(long **)((long)param_1 + 0x38) + 0x980))
                    (*(long **)((long)param_1 + 0x38),*(undefined4 *)((long)param_1 + 0x18));
  uVar7 = (uint)in_x3;
  uVar8 = (uint)in_x4;
  uVar2 = uVar2 & 0xfff;
  *(short *)((long)param_1 + 10) = (short)uVar2;
  if (*(int *)((long)param_1 + 0x20) != 0) {
    uVar2 = 0;
    do {
      local_80[4] = 0;
      local_80[5] = 0;
      local_80[6] = 0;
      local_80[7] = 0;
      local_80[0] = 0;
      local_80[1] = 0;
      local_80[2] = 0;
      local_80[3] = 0;
      local_80[0xc] = 0;
      local_80[0xd] = 0;
      local_80[0xe] = 0;
      local_80[0xf] = 0;
      local_80[8] = 0;
      local_80[9] = 0;
      local_80[10] = 0;
      local_80[0xb] = 0;
      pbVar6 = &local_81;
      uVar4 = (**(code **)(**(long **)((long)param_1 + 0x38) + 0x980))
                        (*(long **)((long)param_1 + 0x38),*(int *)((long)param_1 + 0x10) + uVar2);
      lVar9 = 0;
      puVar11 = local_80 + 3;
      do {
        puVar11[-1] = (ushort)uVar4;
        *puVar11 = 0;
        puVar11[-3] = (short)uVar2 * 4 + (short)lVar9;
        lVar9 = lVar9 + 1;
        uVar4 = uVar4 >> 0x10;
        puVar11 = puVar11 + 4;
      } while (lVar9 != 4);
      lVar9 = 0;
      do {
        if ((local_81 & 1) != 0) {
          uVar1 = *(ushort *)((long)local_80 + lVar9 + 4);
          iVar3 = (**(code **)(**(long **)((long)param_1 + 0x38) + 0x8f8))();
          uVar5 = (uVar1 & 0xfff) * iVar3 * 0x20000;
          pbVar6 = (byte *)(ulong)uVar5;
          updateStreamEntry(param_1,(uint)*(ushort *)((long)local_80 + lVar9),uVar5);
        }
        uVar7 = (uint)in_x3;
        uVar8 = (uint)in_x4;
        uVar5 = (uint)pbVar6;
        lVar9 = lVar9 + 8;
      } while (lVar9 != 0x20);
      uVar2 = uVar2 + 1;
    } while (uVar2 < *(uint *)((long)param_1 + 0x20));
    uVar2 = (uint)*(ushort *)((long)param_1 + 10);
  }
  uVar4 = AppleMemCacheControllerV2::ackCommand
                    (*(AppleMemCacheControllerV2 **)((long)param_1 + 0x38),uVar2);
  if (*(short *)((long)param_1 + 10) != *(short *)((long)param_1 + 8)) {
    uVar5 = 300;
    uVar4 = AppleMemCacheControllerV2::setPeriodicCallInterval
                      (*(AppleMemCacheControllerV2 **)((long)param_1 + 0x38),
                       *(void **)((long)param_1 + 0x30),300);
  }
  if (*(long *)PTR_DAT_fffffe0008141518 == local_58) {
    return uVar4;
  }
  auVar12 = func_0xfffffe000bcf7524();
  plVar10 = *(long **)(auVar12._0_8_ + 0x38);
  uVar4 = (**(code **)(*plVar10 + 0x980))(plVar10,*(int *)(auVar12._0_8_ + 0xc) + (uVar5 >> 2),0);
  *auVar12._8_8_ = (short)uVar5;
  uVar2 = uVar8 & 0xfff | (uVar7 & 3) << 0xc;
  auVar12._8_8_[2] = (short)uVar2;
  iVar3 = (uVar5 & 3) << 4;
  return uVar4 & (0xffffL << iVar3 ^ 0xffffffffffffffffU) | (ulong)uVar2 << iVar3;
}



// ==== [TEST/DEBUG] updateStreamEntry @ 0xfffffe0009804ac0 ====
// Size: 432 bytes

/* MCPolicyMgr::updateStreamEntry(unsigned int, unsigned int) */

void __thiscall MCPolicyMgr::updateStreamEntry(MCPolicyMgr *this,uint param_1,uint param_2)

{
  uint uVar1;
  MCDataStream *this_00;
  undefined8 uVar2;
  ulong uVar3;
  uint *puVar4;
  code *UNRECOVERED_JUMPTABLE;
  undefined8 uVar5;
  undefined8 uVar6;
  ulong unaff_x30;
  
  uVar3 = (ulong)*(uint *)(this + 0x40);
  if (*(uint *)(this + 0x40) != 0) {
    puVar4 = (uint *)(*(long *)(this + 0x48) + 0x10);
    do {
      if (((puVar4[-1] <= param_1) && (param_1 <= *puVar4)) &&
         ((puVar4[-1] == param_1 && param_1 != 0) && puVar4[3] != 1)) {
        this_00 = (MCDataStream *)(**(code **)(*(long *)this + 0x50))(this,puVar4[-4]);
        if ((_gMccDebug & 0xfc) != 0) {
          MCDataStream::getStreamName(this_00);
          MCDataStream::getAssignedSize(this_00);
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "Updating assigned size for stream %s to 0x%x -> 0x%x bytes");
          if (DAT_fffffe000c445029 != '\0') {
            MCDataStream::getStreamName(this_00);
            MCDataStream::getAssignedSize(this_00);
            func_0xfffffe000bb86ffc
                      ("%s:%d: Updating assigned size for stream %s to 0x%x -> 0x%x bytes\n");
          }
        }
        uVar1 = MCDataStream::getAssignedSize(this_00);
        if (uVar1 == param_2) {
          return;
        }
        *(uint *)(this_00 + 0x30) = param_2;
        UNRECOVERED_JUMPTABLE = *(code **)(this + 0x280);
        if (UNRECOVERED_JUMPTABLE == (code *)0x0) {
          return;
        }
        uVar6 = *(undefined8 *)(this + 0x288);
        uVar5 = *(undefined8 *)(this + 0x290);
        uVar2 = MCDataStream::getStreamId(this_00);
        if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) == 0) {
                    /* WARNING: Could not recover jumptable at 0xfffffe0009804c6c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
          (*UNRECOVERED_JUMPTABLE)(uVar6,uVar5,uVar2,param_2);
          return;
        }
                    /* WARNING: Does not return */
        UNRECOVERED_JUMPTABLE = (code *)SoftwareBreakpoint(0xc471,0xfffffe0009804c68);
        (*UNRECOVERED_JUMPTABLE)();
      }
      puVar4 = puVar4 + 0xc;
      uVar3 = uVar3 - 1;
    } while (uVar3 != 0);
  }
  return;
}



// ==== [TEST/DEBUG] start @ 0xfffffe00098051b8 ====
// Size: 4736 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe000980625c) */
/* WARNING: Removing unreachable block (ram,0xfffffe00098061a4) */
/* WARNING: Removing unreachable block (ram,0xfffffe0009806100) */
/* WARNING: Removing unreachable block (ram,0xfffffe0009805e98) */
/* WARNING: Removing unreachable block (ram,0xfffffe0009805e50) */
/* WARNING: Removing unreachable block (ram,0xfffffe0009805ed8) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980616c) */
/* WARNING: Removing unreachable block (ram,0xfffffe00098061dc) */
/* WARNING: Removing unreachable block (ram,0xfffffe0009806298) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980535c) */
/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* MemCacheCIP::start(IOService*) */

undefined8 __thiscall MemCacheCIP::start(MemCacheCIP *this,IOService *param_1)

{
  MemCacheCIP *pMVar1;
  IOService *pIVar2;
  MemCacheCIP *pMVar3;
  undefined4 uVar4;
  uint uVar5;
  undefined1 auVar6 [16];
  undefined1 auVar7 [16];
  undefined1 auVar8 [16];
  undefined *puVar9;
  uint uVar10;
  int iVar11;
  int iVar12;
  long *plVar13;
  undefined8 uVar14;
  long *plVar15;
  undefined4 *puVar16;
  uint *puVar17;
  IOService *pIVar18;
  ulong uVar19;
  long lVar20;
  MemCacheCIP *pMVar21;
  MemCacheCIP *pMVar22;
  uint uVar23;
  uint uVar24;
  char *pcVar25;
  uint uVar26;
  ulong uVar27;
  uint extraout_w11;
  undefined8 uVar28;
  uint uVar29;
  char cVar34;
  char cVar35;
  char cVar36;
  undefined1 auVar30 [16];
  undefined1 auVar31 [16];
  undefined1 auVar32 [16];
  undefined1 auVar33 [16];
  undefined1 auVar37 [16];
  uint uVar38;
  uint uVar39;
  uint uVar40;
  uint uVar41;
  uint uVar42;
  undefined1 auStack_b8 [12];
  int iStack_ac;
  ulong uStack_a8;
  ulong uStack_a0;
  undefined8 uStack_98;
  undefined1 *puStack_90;
  code *pcStack_88;
  char *local_80;
  ulong local_78;
  ulong local_70;
  char *pcStack_68;
  ulong local_60;
  ulong uStack_58;
  
  *(IOService **)(this + 0x88) = param_1;
  AppleMemCacheControllerV2::getMCCProperty
            ((AppleMemCacheControllerV2 *)this,(char *)0x0,"mcc_debug",(uint *)&_gMccDebug);
  iVar12 = 0;
  plVar13 = (long *)func_0xfffffe000bb8f038("IODeviceTree:/chosen",0,0,0);
  puVar9 = PTR_DAT_fffffe00081414d8;
  if (plVar13 == (long *)0x0) {
    uVar28 = *(undefined8 *)PTR_DAT_fffffe00081414d8;
  }
  else {
    uVar14 = (**(code **)(*plVar13 + 0x2d8))(plVar13,"chip-id");
    uVar28 = *(undefined8 *)puVar9;
    plVar15 = (long *)func_0xfffffe000bb10a08(uVar14,uVar28);
    if ((plVar15 != (long *)0x0) && (iVar11 = (**(code **)(*plVar15 + 0x160))(), iVar11 == 4)) {
      puVar16 = (undefined4 *)(**(code **)(*plVar15 + 0x198))(plVar15);
      *(undefined4 *)(this + 0x410) = *puVar16;
    }
    (**(code **)(*plVar13 + 0x28))(plVar13);
  }
  plVar13 = (long *)(**(code **)(*(long *)param_1 + 0x6b0))(param_1);
  plVar13 = (long *)(**(code **)(*plVar13 + 0x6b0))();
  uVar14 = (**(code **)(*plVar13 + 0x2d8))(*plVar13 + 0x2d8,plVar13,"chip-revision");
  plVar13 = (long *)func_0xfffffe000bb10a08(uVar14,uVar28);
  if (plVar13 == (long *)0x0) {
    uVar27 = 0;
  }
  else {
    puVar17 = (uint *)(**(code **)(*plVar13 + 0x198))();
    uVar27 = (ulong)*puVar17;
  }
  *(int *)(this + 0x414) = (int)uVar27;
  uVar23 = __gMccDebug & 0xff;
  if (2 < _gMccDebug) {
    local_80 = (char *)(ulong)*(uint *)(this + 0x410);
    local_78 = uVar27;
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"_chipId = 0x%x _chipRevision = 0x%x");
    uVar23 = __gMccDebug;
    if ((__gMccDebug & 0xff00) != 0) {
      local_70 = (ulong)*(uint *)(this + 0x410);
      pcStack_68 = (char *)(ulong)*(uint *)(this + 0x414);
      local_80 = "start";
      local_78 = 0xab;
      func_0xfffffe000bb86ffc("%s:%d: _chipId = 0x%x _chipRevision = 0x%x\n");
      uVar23 = __gMccDebug & 0xff;
    }
  }
  if (2 < (uVar23 & 0xff)) {
    local_80 = (char *)0x40000;
    func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"AMCCPlaneStride = %x");
    uVar23 = __gMccDebug;
    if ((__gMccDebug & 0xff00) != 0) {
      local_70 = 0x40000;
      local_80 = "start";
      local_78 = 0xac;
      func_0xfffffe000bb86ffc("%s:%d: AMCCPlaneStride = %x\n");
      uVar23 = __gMccDebug & 0xff;
    }
  }
  if (2 < (uVar23 & 0xff)) {
    local_80 = (char *)0x0;
    func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"AMCCPlaneOffset = %x");
    uVar23 = __gMccDebug;
    if ((__gMccDebug & 0xff00) != 0) {
      local_78 = 0xad;
      local_70 = 0;
      local_80 = "start";
      func_0xfffffe000bb86ffc("%s:%d: AMCCPlaneOffset = %x\n");
      uVar23 = __gMccDebug & 0xff;
    }
  }
  if (2 < (uVar23 & 0xff)) {
    local_80 = (char *)0x200000;
    func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"AMCCDCSStride = %x");
    uVar23 = __gMccDebug;
    if ((__gMccDebug & 0xff00) != 0) {
      local_70 = 0x200000;
      local_80 = "start";
      local_78 = 0xae;
      func_0xfffffe000bb86ffc("%s:%d: AMCCDCSStride = %x\n");
      uVar23 = __gMccDebug & 0xff;
    }
  }
  if (2 < (uVar23 & 0xff)) {
    local_80 = (char *)0x400000;
    func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"AMCCDCSOffset = %x");
    if (DAT_fffffe000c445029 != '\0') {
      local_70 = 0x400000;
      local_80 = "start";
      local_78 = 0xaf;
      func_0xfffffe000bb86ffc("%s:%d: AMCCDCSOffset = %x\n");
    }
  }
  pMVar1 = this + 0x440;
  iVar11 = AppleMemCacheControllerV2::getMCCProperty
                     ((AppleMemCacheControllerV2 *)this,"die-enable-mask",(char *)0x0,(uint *)pMVar1
                     );
  if (iVar11 == 0) {
    if (2 < _gMccDebug) {
      local_80 = (char *)(ulong)*(uint *)pMVar1;
      func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"die-enable-mask: 0x%x\n");
      if (DAT_fffffe000c445029 != '\0') {
        uVar23 = *(uint *)pMVar1;
        local_78 = 0xb7;
        pcVar25 = "%s:%d: die-enable-mask: 0x%x\n\n";
        goto LAB_fffffe000980569c;
      }
    }
  }
  else {
    *(uint *)pMVar1 = 1;
    if (2 < _gMccDebug) {
      local_80 = (char *)0x1;
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "die-enable-mask is not set in EDT. Setting it to 0x%x\n");
      if (DAT_fffffe000c445029 != '\0') {
        uVar23 = *(uint *)pMVar1;
        local_78 = 0xb4;
        pcVar25 = "%s:%d: die-enable-mask is not set in EDT. Setting it to 0x%x\n\n";
LAB_fffffe000980569c:
        local_70 = (ulong)uVar23;
        local_80 = "start";
        func_0xfffffe000bb86ffc(pcVar25);
      }
    }
  }
  uVar4 = *(undefined4 *)(this + 0x440);
  cVar34 = POPCOUNT((char)((uint)uVar4 >> 8));
  cVar35 = POPCOUNT((char)((uint)uVar4 >> 0x10));
  cVar36 = POPCOUNT((char)((uint)uVar4 >> 0x18));
  *(int *)(this + 0x43c) =
       (int)CONCAT41(CONCAT13(cVar36,CONCAT12(cVar35,CONCAT11(cVar34,POPCOUNT((char)uVar4)))) >> 8,
                     POPCOUNT((char)uVar4) + cVar34 + cVar35 + cVar36);
  pMVar1 = this + 0x434;
  pIVar18 = (IOService *)
            AppleMemCacheControllerV2::getMCCProperty
                      ((AppleMemCacheControllerV2 *)this,"amcc-count",(char *)0x0,(uint *)pMVar1);
  if ((int)pIVar18 == 0) {
    if (*(uint *)pMVar1 == 0) goto LAB_fffffe00098063b8;
    pIVar2 = (IOService *)(this + 0x448);
    pIVar18 = (IOService *)
              AppleMemCacheControllerV2::getMCCProperty
                        ((AppleMemCacheControllerV2 *)this,"socni-count",(char *)0x0,(uint *)pIVar2)
    ;
    if ((int)pIVar18 == 0) {
      pMVar22 = this + 0x438;
      iVar11 = AppleMemCacheControllerV2::getMCCProperty
                         ((AppleMemCacheControllerV2 *)this,"amcc-enable-mask",(char *)0x0,
                          (uint *)pMVar22);
      if (iVar11 == 0) {
        if (2 < _gMccDebug) {
          local_80 = (char *)(ulong)*(uint *)pMVar22;
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"amcc-enable-mask: 0x%x\n");
          if (DAT_fffffe000c445029 != '\0') {
            uVar23 = *(uint *)pMVar22;
            local_78 = 0xca;
            pcVar25 = "%s:%d: amcc-enable-mask: 0x%x\n\n";
            goto LAB_fffffe0009805848;
          }
        }
      }
      else {
        *(uint *)pMVar22 = 0;
        uVar23 = *(uint *)pMVar1;
        if (uVar23 == 0) {
          pcVar25 = (char *)0x0;
        }
        else {
          uVar29 = uVar23 + 3 & 0xfffffffc;
          uVar23 = uVar23 - 1;
          auVar31 = ZEXT816(0);
          uVar24 = 0;
          uVar26 = 1;
          uVar5 = 2;
          uVar10 = 3;
          do {
            uVar41 = uVar10;
            uVar40 = uVar5;
            uVar39 = uVar26;
            uVar38 = uVar24;
            auVar33 = auVar31;
            auVar37._8_4_ = 1;
            auVar37._0_8_ = 0x100000001;
            auVar37._12_4_ = 1;
            auVar7._4_4_ = uVar39;
            auVar7._0_4_ = uVar38;
            auVar7._8_4_ = uVar40;
            auVar7._12_4_ = uVar41;
            auVar37 = NEON_ushl(auVar37,auVar7,4);
            auVar31[0] = auVar33[0] | auVar37[0];
            auVar31[1] = auVar33[1] | auVar37[1];
            auVar31[2] = auVar33[2] | auVar37[2];
            auVar31[3] = auVar33[3] | auVar37[3];
            auVar31[4] = auVar33[4] | auVar37[4];
            auVar31[5] = auVar33[5] | auVar37[5];
            auVar31[6] = auVar33[6] | auVar37[6];
            auVar31[7] = auVar33[7] | auVar37[7];
            auVar31[8] = auVar33[8] | auVar37[8];
            auVar31[9] = auVar33[9] | auVar37[9];
            auVar31[10] = auVar33[10] | auVar37[10];
            auVar31[0xb] = auVar33[0xb] | auVar37[0xb];
            auVar31[0xc] = auVar33[0xc] | auVar37[0xc];
            auVar31[0xd] = auVar33[0xd] | auVar37[0xd];
            auVar31[0xe] = auVar33[0xe] | auVar37[0xe];
            auVar31[0xf] = auVar33[0xf] | auVar37[0xf];
            uVar29 = uVar29 - 4;
            uVar24 = uVar38 + 4;
            uVar26 = uVar39 + 4;
            uVar5 = uVar40 + 4;
            uVar10 = uVar41 + 4;
          } while (uVar29 != 0);
          auVar30._0_4_ = -(uint)(uVar23 < uVar38);
          auVar30._4_4_ = -(uint)(uVar23 < uVar39);
          auVar30._8_4_ = -(uint)(uVar23 < uVar40);
          auVar30._12_4_ = -(uint)(uVar23 < uVar41);
          auVar31 = auVar31 ^ (auVar31 ^ auVar33) & auVar30;
          auVar37 = NEON_ext(auVar31,auVar31,8,1);
          uVar23 = CONCAT13(auVar31[3] | auVar37[3],
                            CONCAT12(auVar31[2] | auVar37[2],
                                     CONCAT11(auVar31[1] | auVar37[1],auVar31[0] | auVar37[0])));
          uVar23 = uVar23 | (uint)(CONCAT17(auVar31[7] | auVar37[7],
                                            CONCAT16(auVar31[6] | auVar37[6],
                                                     CONCAT15(auVar31[5] | auVar37[5],
                                                              CONCAT14(auVar31[4] | auVar37[4],
                                                                       uVar23)))) >> 0x20);
          pcVar25 = (char *)(ulong)uVar23;
          *(uint *)pMVar22 = uVar23;
        }
        if (2 < _gMccDebug) {
          local_80 = pcVar25;
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "amcc-enable-mask is not set in EDT. Setting it to 0x%x\n");
          if (DAT_fffffe000c445029 != '\0') {
            uVar23 = *(uint *)pMVar22;
            local_78 = 199;
            pcVar25 = "%s:%d: amcc-enable-mask is not set in EDT. Setting it to 0x%x\n\n";
LAB_fffffe0009805848:
            local_70 = (ulong)uVar23;
            local_80 = "start";
            func_0xfffffe000bb86ffc(pcVar25);
          }
        }
      }
      pMVar3 = this + 0x44c;
      uVar27 = 0;
      pMVar21 = pMVar3;
      iVar11 = AppleMemCacheControllerV2::getMCCProperty
                         ((AppleMemCacheControllerV2 *)this,"socni-enable-mask",(char *)0x0,
                          (uint *)pMVar3);
      uVar23 = (uint)pMVar21;
      if (iVar11 == 0) {
        if (2 < _gMccDebug) {
          local_80 = (char *)(ulong)*(uint *)pMVar3;
          uVar23 = 0x762a888;
          uVar27 = 0;
          func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520);
          if (DAT_fffffe000c445029 != '\0') {
            uVar29 = *(uint *)pMVar3;
            local_78 = 0xd6;
            pcVar25 = "%s:%d: socni-enable-mask: 0x%x\n\n";
            goto LAB_fffffe000980599c;
          }
        }
      }
      else {
        *(uint *)pMVar3 = 0;
        iVar11 = *(int *)pIVar2;
        if (iVar11 == 0) {
          pcVar25 = (char *)0x0;
        }
        else {
          uVar29 = iVar11 + 3U & 0xfffffffc;
          uVar24 = iVar11 - 1;
          auVar33 = ZEXT816(0);
          uVar26 = 0;
          uVar5 = 1;
          uVar10 = 2;
          uVar38 = 3;
          do {
            uVar42 = uVar38;
            uVar41 = uVar10;
            uVar40 = uVar5;
            uVar39 = uVar26;
            auVar31 = auVar33;
            auVar6._8_4_ = 1;
            auVar6._0_8_ = 0x100000001;
            auVar6._12_4_ = 1;
            auVar8._4_4_ = uVar40;
            auVar8._0_4_ = uVar39;
            auVar8._8_4_ = uVar41;
            auVar8._12_4_ = uVar42;
            auVar37 = NEON_ushl(auVar6,auVar8,4);
            auVar33[0] = auVar31[0] | auVar37[0];
            auVar33[1] = auVar31[1] | auVar37[1];
            auVar33[2] = auVar31[2] | auVar37[2];
            auVar33[3] = auVar31[3] | auVar37[3];
            auVar33[4] = auVar31[4] | auVar37[4];
            auVar33[5] = auVar31[5] | auVar37[5];
            auVar33[6] = auVar31[6] | auVar37[6];
            auVar33[7] = auVar31[7] | auVar37[7];
            auVar33[8] = auVar31[8] | auVar37[8];
            auVar33[9] = auVar31[9] | auVar37[9];
            auVar33[10] = auVar31[10] | auVar37[10];
            auVar33[0xb] = auVar31[0xb] | auVar37[0xb];
            auVar33[0xc] = auVar31[0xc] | auVar37[0xc];
            auVar33[0xd] = auVar31[0xd] | auVar37[0xd];
            auVar33[0xe] = auVar31[0xe] | auVar37[0xe];
            auVar33[0xf] = auVar31[0xf] | auVar37[0xf];
            uVar29 = uVar29 - 4;
            uVar26 = uVar39 + 4;
            uVar5 = uVar40 + 4;
            uVar10 = uVar41 + 4;
            uVar38 = uVar42 + 4;
          } while (uVar29 != 0);
          auVar32._0_4_ = -(uint)(uVar24 < uVar39);
          auVar32._4_4_ = -(uint)(uVar24 < uVar40);
          auVar32._8_4_ = -(uint)(uVar24 < uVar41);
          auVar32._12_4_ = -(uint)(uVar24 < uVar42);
          auVar33 = auVar33 ^ (auVar33 ^ auVar31) & auVar32;
          auVar31 = NEON_ext(auVar33,auVar33,8,1);
          uVar29 = CONCAT13(auVar33[3] | auVar31[3],
                            CONCAT12(auVar33[2] | auVar31[2],
                                     CONCAT11(auVar33[1] | auVar31[1],auVar33[0] | auVar31[0])));
          uVar29 = uVar29 | (uint)(CONCAT17(auVar33[7] | auVar31[7],
                                            CONCAT16(auVar33[6] | auVar31[6],
                                                     CONCAT15(auVar33[5] | auVar31[5],
                                                              CONCAT14(auVar33[4] | auVar31[4],
                                                                       uVar29)))) >> 0x20);
          pcVar25 = (char *)(ulong)uVar29;
          *(uint *)pMVar3 = uVar29;
        }
        if (2 < _gMccDebug) {
          uVar23 = 0x762a84f;
          uVar27 = 0;
          local_80 = pcVar25;
          func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520);
          if (DAT_fffffe000c445029 != '\0') {
            uVar29 = *(uint *)pMVar3;
            local_78 = 0xd3;
            pcVar25 = "%s:%d: socni-enable-mask is not set in EDT. Setting it to 0x%x\n\n";
LAB_fffffe000980599c:
            local_70 = (ulong)uVar29;
            local_80 = "start";
            func_0xfffffe000bb86ffc(pcVar25);
          }
        }
      }
      uVar29 = *(uint *)(this + 0x43c);
      uVar24 = *(uint *)pMVar22;
      if (uVar29 < 2) {
LAB_fffffe0009805a0c:
        uVar26 = *(uint *)pMVar1;
LAB_fffffe0009805a14:
        cVar34 = POPCOUNT((char)(uVar24 >> 8));
        cVar35 = POPCOUNT((char)(uVar24 >> 0x10));
        cVar36 = POPCOUNT((char)(uVar24 >> 0x18));
        uVar23 = (uint)CONCAT41(CONCAT13(cVar36,CONCAT12(cVar35,CONCAT11(cVar34,POPCOUNT((char)
                                                  uVar24)))) >> 8,
                                POPCOUNT((char)uVar24) + cVar34 + cVar35 + cVar36);
        *(uint *)(this + 0x430) = uVar23;
        if (uVar26 < uVar23) goto LAB_fffffe00098063c0;
        uVar4 = *(undefined4 *)(this + 0x44c);
        cVar34 = POPCOUNT((char)((uint)uVar4 >> 8));
        cVar35 = POPCOUNT((char)((uint)uVar4 >> 0x10));
        cVar36 = POPCOUNT((char)((uint)uVar4 >> 0x18));
        uVar23 = (uint)CONCAT41(CONCAT13(cVar36,CONCAT12(cVar35,CONCAT11(cVar34,POPCOUNT((char)uVar4
                                                                                        )))) >> 8,
                                POPCOUNT((char)uVar4) + cVar34 + cVar35 + cVar36);
        *(uint *)(this + 0x444) = uVar23;
        if (*(uint *)(this + 0x448) < uVar23) {
          local_78 = (ulong)*(uint *)(this + 0x444);
          local_70 = (ulong)*(uint *)(this + 0x448);
          local_60 = 0xea;
          pcStack_68 = "MemCacheCIP.cpp";
          local_80 = "start";
          uVar28 = func_0xfffffe000bcf8114
                             (
                             "\"%s: \" \"SoCNI count %d is greater than number of SoCNI apertures(%d)\" @%s:%d"
                             );
          return uVar28;
        }
        pMVar1 = this + 0x420;
        iVar11 = AppleMemCacheControllerV2::getMCCProperty
                           ((AppleMemCacheControllerV2 *)this,"amcc-plane-enable-mask",(char *)0x0,
                            (uint *)pMVar1);
        if (iVar11 == 0) {
          if (2 < _gMccDebug) {
            local_80 = (char *)(ulong)*(uint *)pMVar1;
            func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"amcc-plane-enable-mask: 0x%x\n");
            if (DAT_fffffe000c445029 != '\0') {
              local_70 = (ulong)*(uint *)pMVar1;
              local_78 = 0xf2;
              pcVar25 = "%s:%d: amcc-plane-enable-mask: 0x%x\n\n";
              goto LAB_fffffe0009805b38;
            }
          }
        }
        else {
          *(uint *)pMVar1 = 0xf;
          if (2 < _gMccDebug) {
            local_80 = (char *)0xf;
            func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "amcc-plane-enable-mask is not set in EDT. Setting default mask 0x%x");
            if (DAT_fffffe000c445029 != '\0') {
              local_70 = 0xf;
              local_78 = 0xef;
              pcVar25 = 
              "%s:%d: amcc-plane-enable-mask is not set in EDT. Setting default mask 0x%x\n";
LAB_fffffe0009805b38:
              local_80 = "start";
              func_0xfffffe000bb86ffc(pcVar25);
            }
          }
        }
        uVar4 = *(undefined4 *)(this + 0x420);
        cVar34 = POPCOUNT((char)((uint)uVar4 >> 8));
        cVar35 = POPCOUNT((char)((uint)uVar4 >> 0x10));
        cVar36 = POPCOUNT((char)((uint)uVar4 >> 0x18));
        *(int *)(this + 0x41c) =
             (int)CONCAT41(CONCAT13(cVar36,CONCAT12(cVar35,CONCAT11(cVar34,POPCOUNT((char)uVar4))))
                           >> 8,POPCOUNT((char)uVar4) + cVar34 + cVar35 + cVar36);
        pMVar22 = this + 0x42c;
        uVar27 = 0;
        pIVar18 = (IOService *)
                  AppleMemCacheControllerV2::getMCCProperty
                            ((AppleMemCacheControllerV2 *)this,"dcs-count-per-amcc",(char *)0x0,
                             (uint *)pMVar22);
        uVar23 = (uint)pMVar22;
        if ((int)pIVar18 == 0) {
          pMVar22 = this + 0x428;
          iVar12 = AppleMemCacheControllerV2::getMCCProperty
                             ((AppleMemCacheControllerV2 *)this,"dcs-channel-enable-mask",
                              (char *)0x0,(uint *)pMVar22);
          if (iVar12 == 0) {
            if (2 < _gMccDebug) {
              local_80 = (char *)(ulong)*(uint *)pMVar22;
              func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"dcs-channel-enable-mask: 0x%x\n");
              if (DAT_fffffe000c445029 != '\0') {
                uVar23 = *(uint *)pMVar22;
                local_78 = 0xff;
                pcVar25 = "%s:%d: dcs-channel-enable-mask: 0x%x\n\n";
                goto LAB_fffffe0009805c4c;
              }
            }
          }
          else {
            *(uint *)pMVar22 = *(uint *)pMVar1;
            if (2 < _gMccDebug) {
              local_80 = (char *)(ulong)*(uint *)pMVar1;
              func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                         "dcs-channel-enable-mask is not set in EDT. Setting dcs channel mask to 0x%x"
                        );
              if (DAT_fffffe000c445029 != '\0') {
                uVar23 = *(uint *)pMVar22;
                local_78 = 0xfc;
                pcVar25 = 
                "%s:%d: dcs-channel-enable-mask is not set in EDT. Setting dcs channel mask to 0x%x\n"
                ;
LAB_fffffe0009805c4c:
                local_70 = (ulong)uVar23;
                local_80 = "start";
                func_0xfffffe000bb86ffc(pcVar25);
              }
            }
          }
          uVar4 = *(undefined4 *)(this + 0x428);
          cVar34 = POPCOUNT((char)((uint)uVar4 >> 8));
          cVar35 = POPCOUNT((char)((uint)uVar4 >> 0x10));
          cVar36 = POPCOUNT((char)((uint)uVar4 >> 0x18));
          *(int *)(this + 0x424) =
               (int)CONCAT41(CONCAT13(cVar36,CONCAT12(cVar35,CONCAT11(cVar34,POPCOUNT((char)uVar4)))
                                     ) >> 8,POPCOUNT((char)uVar4) + cVar34 + cVar35 + cVar36);
          iVar12 = AppleMemCacheControllerV2::getMCCProperty
                             ((AppleMemCacheControllerV2 *)this,"max-way-count",(char *)0x0,
                              (uint *)(this + 0x468));
          if (iVar12 != 0) {
            *(uint *)(this + 0x468) = 0xc;
          }
          uVar23 = __gMccDebug & 0xff;
          if (2 < _gMccDebug) {
            local_80 = (char *)(ulong)*(uint *)(this + 0x43c);
            local_78 = (ulong)*(uint *)(this + 0x430);
            local_70 = (ulong)*(uint *)(this + 0x41c);
            pcStack_68 = (char *)(ulong)*(uint *)(this + 0x468);
            func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "_dieNum = %d _amccNum = %d _planeNumPerAMCC = %d _maxWayCount = %d");
            uVar23 = __gMccDebug;
            if ((__gMccDebug & 0xff00) != 0) {
              local_70 = (ulong)*(uint *)(this + 0x43c);
              pcStack_68 = (char *)(ulong)*(uint *)(this + 0x430);
              local_60 = (ulong)*(uint *)(this + 0x41c);
              uStack_58 = (ulong)*(uint *)(this + 0x468);
              local_80 = "start";
              local_78 = 0x107;
              func_0xfffffe000bb86ffc
                        (
                        "%s:%d: _dieNum = %d _amccNum = %d _planeNumPerAMCC = %d _maxWayCount = %d\n"
                        );
              uVar23 = __gMccDebug & 0xff;
            }
          }
          if (2 < (uVar23 & 0xff)) {
            local_80 = (char *)(ulong)*(uint *)(this + 0x424);
            local_78 = (ulong)*(uint *)(this + 0x428);
            func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "_dcsNumChannels = %d _dcsEnableMask = 0x%x");
            uVar23 = __gMccDebug;
            if ((__gMccDebug & 0xff00) != 0) {
              local_70 = (ulong)*(uint *)(this + 0x424);
              pcStack_68 = (char *)(ulong)*(uint *)(this + 0x428);
              local_80 = "start";
              local_78 = 0x108;
              func_0xfffffe000bb86ffc("%s:%d: _dcsNumChannels = %d _dcsEnableMask = 0x%x\n");
              uVar23 = __gMccDebug & 0xff;
            }
          }
          if (2 < (uVar23 & 0xff)) {
            local_80 = (char *)(ulong)*(uint *)(this + 0x444);
            local_78 = (ulong)*(uint *)(this + 0x44c);
            func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "_socniNum = %d _socniEnableMask = 0x%x");
            if (DAT_fffffe000c445029 != '\0') {
              local_70 = (ulong)*(uint *)(this + 0x444);
              pcStack_68 = (char *)(ulong)*(uint *)(this + 0x44c);
              local_80 = "start";
              local_78 = 0x109;
              func_0xfffffe000bb86ffc("%s:%d: _socniNum = %d _socniEnableMask = 0x%x\n");
            }
          }
          (**(code **)(*(long *)this + 0x9c8))
                    (this,"amcc-reg-idx",*(undefined4 *)(this + 0x434),*(undefined4 *)(this + 0x438)
                     ,this + 0x4e0);
          uVar27 = (ulong)*(uint *)(this + 0x448);
          uVar23 = *(uint *)(this + 0x44c);
          iVar12 = (int)this + 0x6c0;
          (**(code **)(*(long *)this + 0x9c8))(*(long *)this + 0x9c8,this,"socni-reg-idx");
          (**(code **)(*(long *)this + 0x8f0))(*(long *)this + 0x8f0,this,this + 0x418);
          (**(code **)(*(long *)this + 0x9d0))(*(long *)this + 0x9d0,this);
          uVar19 = (*(code *)&SUB_80113c68027f72b8)(this,param_1);
          if ((uVar19 & 1) == 0) {
            if (_gMccDebug == '\0') {
              return 0;
            }
            func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"super start failed");
            if (DAT_fffffe000c445029 == '\0') {
              return 0;
            }
            local_78 = 0x111;
            pcVar25 = "%s:%d: super start failed\n";
LAB_fffffe0009806070:
            local_80 = "start";
            func_0xfffffe000bb86ffc(pcVar25);
            return 0;
          }
          lVar20 = AppleMemCacheControllerV2::getPolicyMgr((AppleMemCacheControllerV2 *)this);
          pIVar18 = (IOService *)0x0;
          if (lVar20 != 0) {
            lVar20 = func_0xfffffe000bbeb1d8(this,0);
            *(long *)(this + 0x470) = lVar20;
            if (lVar20 == 0) {
              if (_gMccDebug == '\0') {
                return 0;
              }
              func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"failed to create commandgate");
              if (DAT_fffffe000c445029 == '\0') {
                return 0;
              }
              local_78 = 0x117;
              pcVar25 = "%s:%d: failed to create commandgate\n";
            }
            else {
              plVar13 = (long *)(**(code **)(*(long *)this + 0x6b8))(this);
              iVar12 = (**(code **)(*plVar13 + 0x160))(plVar13,*(undefined8 *)(this + 0x470));
              if (iVar12 == 0) {
                (**(code **)(*(long *)this + 0x9d8))(this);
                (**(code **)(*(long *)this + 0x8e8))
                          (this,"panic-save-reg-idx",this + 0x4b0,this + 0x4b8);
                (**(code **)(*(long *)this + 0x8e8))
                          (*(long *)this + 0x8e8,this,"mcw-reg-idx",this + 0x4c0,this + 0x4c8);
                *(undefined4 *)(this + 0x458) = 1;
                AppleMemCacheControllerV2::getMCCProperty
                          ((AppleMemCacheControllerV2 *)this,"mcc-cntr-cfg","mcc_cntr_cfg",
                           (uint *)(this + 0x458));
                (**(code **)(*(long *)this + 0xa10))(*(long *)this + 0xa10,this);
                (**(code **)(*(long *)this + 0xa28))(*(long *)this + 0xa28,this);
                (**(code **)(*(long *)this + 0x8a8))(*(long *)this + 0x8a8,this,1);
                *(undefined4 *)(this + 0x464) = 0;
                AppleMemCacheControllerV2::getMCCProperty
                          ((AppleMemCacheControllerV2 *)this,"skip-mcc-off-to-s2r",(char *)0x0,
                           (uint *)(this + 0x464));
                *(undefined4 *)(this + 0x460) = 1;
                AppleMemCacheControllerV2::getMCCProperty
                          ((AppleMemCacheControllerV2 *)this,"flush-cache-on-panic",(char *)0x0,
                           (uint *)(this + 0x460));
                func_0xfffffe000895f0ac(param_1,this);
                (**(code **)(*(long *)this + 0x5e0))(*(long *)this + 0x5e0,this,2);
                iVar12 = (**(code **)(*(long *)this + 0xac8))(*(long *)this + 0xac8,this);
                if (iVar12 != 0) {
                  if (2 < _gMccDebug) {
                    func_0xfffffe000bb5d0b4
                              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                               "DRAMECC: register error injection for ecc");
                    if (DAT_fffffe000c445029 != '\0') {
                      local_80 = "start";
                      local_78 = 0x136;
                      func_0xfffffe000bb86ffc("%s:%d: DRAMECC: register error injection for ecc\n");
                    }
                  }
                  func_0xfffffe000b5843b4(ml_mcache_flush_callback,this);
                  func_0xfffffe000b584458(this,amcc_error_inject);
                  func_0xfffffe000b584464(this,dcs_error_inject);
                }
                if (2 < _gMccDebug) {
                  func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"finished");
                  if (DAT_fffffe000c445029 != '\0') {
                    local_80 = "start";
                    local_78 = 0x13c;
                    func_0xfffffe000bb86ffc("%s:%d: finished\n");
                  }
                }
                return 1;
              }
              if (_gMccDebug == '\0') {
                return 0;
              }
              func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                         "failed to add commandgate to workloop event source");
              if (DAT_fffffe000c445029 == '\0') {
                return 0;
              }
              local_78 = 0x11c;
              pcVar25 = "%s:%d: failed to add commandgate to workloop event source\n";
            }
            goto LAB_fffffe0009806070;
          }
          goto LAB_fffffe0009806434;
        }
        start(pIVar18);
      }
      else {
        uVar24 = 0;
        uVar26 = uVar29;
        do {
          uVar24 = *(uint *)pMVar22 | uVar24 << 8;
          uVar26 = uVar26 - 1;
        } while (uVar26 != 0);
        *(uint *)pMVar22 = uVar24;
        uVar26 = *(uint *)pMVar1 * uVar29;
        *(uint *)pMVar1 = uVar26;
        uVar5 = *(int *)pIVar2 * uVar29;
        *(uint *)pIVar2 = uVar5;
        *(int *)pMVar3 = ~(-1 << (ulong)(uVar5 & 0x1f));
        if (uVar29 << 3 < 0x21) {
          if (0x20 < uVar5) {
            start(pIVar2);
            uVar24 = extraout_w11;
            goto LAB_fffffe0009805a0c;
          }
          goto LAB_fffffe0009805a14;
        }
      }
      pIVar18 = (IOService *)start((IOService *)(this + 0x43c));
LAB_fffffe0009806434:
      auVar31 = start(pIVar18);
      uStack_98 = auVar31._8_8_;
      plVar13 = auVar31._0_8_;
      pcStack_88 = amcc_error_inject;
      uStack_a8 = (ulong)uVar23;
      if (plVar13 == (long *)0x0) {
        uVar28 = 5;
      }
      else {
        iStack_ac = iVar12;
        uStack_a0 = uVar27;
        puStack_90 = &stack0xfffffffffffffff0;
        uVar28 = (**(code **)(*plVar13 + 0x9a0))(plVar13,auStack_b8);
      }
      return uVar28;
    }
  }
  else {
    pIVar18 = (IOService *)start(pIVar18);
LAB_fffffe00098063b8:
    pIVar18 = (IOService *)start(pIVar18);
  }
  start(pIVar18);
LAB_fffffe00098063c0:
  local_78 = (ulong)*(uint *)(this + 0x430);
  local_70 = (ulong)*(uint *)(this + 0x434);
  local_60 = 0xe7;
  pcStack_68 = "MemCacheCIP.cpp";
  local_80 = "start";
  uVar28 = func_0xfffffe000bcf8114
                     (
                     "\"%s: \" \"AMCC count %d is greater than number of AMCC apertures(%d)\" @%s:%d"
                     );
  return uVar28;
}



// ==== [TEST/DEBUG] dcs_error_inject @ 0xfffffe000980649c ====
// Size: 224 bytes

/* dcs_error_inject(void*, unsigned long, unsigned long long, unsigned int) */

undefined8 dcs_error_inject(void *param_1,ulong param_2,ulonglong param_3,uint param_4)

{
  undefined8 uVar1;
  long local_58 [4];
  ulong local_38;
  
  local_58[0] = (ulong)param_4 << 0x20;
  local_58[1] = 0;
  local_58[2] = 0;
  local_58[3] = param_3;
  local_38 = param_2;
  if (2 < _gMccDebug) {
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"DRAMECC: PA received is 0x%lx\n");
    if (DAT_fffffe000c445029 != '\0') {
      func_0xfffffe000bb86ffc("%s:%d: DRAMECC: PA received is 0x%lx\n\n");
    }
  }
  if (param_1 == (void *)0x0) {
    uVar1 = 5;
  }
  else {
    uVar1 = (**(code **)(*(long *)param_1 + 0x9a8))(param_1,local_58);
  }
  return uVar1;
}



// ==== [TEST/DEBUG] readCacheSize @ 0xfffffe000980657c ====
// Size: 260 bytes

/* MemCacheCIP::readCacheSize(unsigned int*) */

undefined8 __thiscall MemCacheCIP::readCacheSize(MemCacheCIP *this,uint *param_1)

{
  uint uVar1;
  uint uVar2;
  
  uVar2 = *(uint *)(this + 0x438);
  if (uVar2 == 0) {
    this = (MemCacheCIP *)readCacheSize((uint *)this);
  }
  else {
    uVar1 = *(uint *)(this + 0x420);
    if (uVar1 != 0) {
      uVar2 = (uVar2 & 0xaaaaaaaa) >> 1 | (uVar2 & 0x55555555) << 1;
      uVar2 = (uVar2 & 0xcccccccc) >> 2 | (uVar2 & 0x33333333) << 2;
      uVar2 = (uVar2 & 0xf0f0f0f0) >> 4 | (uVar2 & 0xf0f0f0f) << 4;
      uVar2 = (uVar2 & 0xff00ff00) >> 8 | (uVar2 & 0xff00ff) << 8;
      uVar1 = (uVar1 & 0xaaaaaaaa) >> 1 | (uVar1 & 0x55555555) << 1;
      uVar1 = (uVar1 & 0xcccccccc) >> 2 | (uVar1 & 0x33333333) << 2;
      uVar1 = (uVar1 & 0xf0f0f0f0) >> 4 | (uVar1 & 0xf0f0f0f) << 4;
      uVar1 = (uVar1 & 0xff00ff00) >> 8 | (uVar1 & 0xff00ff) << 8;
      uVar2 = (**(code **)(*(long *)this + 0xa90))
                        (this,this + 0x4e0,LZCOUNT(uVar2 >> 0x10 | uVar2 << 0x10),
                         (int)LZCOUNT(uVar1 >> 0x10 | uVar1 << 0x10) << 0x12 | 0x2c);
      *param_1 = (uVar2 & 0xffff00) * 4 * *(int *)(this + 0x41c);
      if ((_gMccDebug & 0xfc) != 0) {
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Each AMCC cache size: %d bytes\n");
        if (DAT_fffffe000c445029 != '\0') {
          func_0xfffffe000bb86ffc("%s:%d: Each AMCC cache size: %d bytes\n\n");
        }
      }
      return 0;
    }
  }
                    /* WARNING: Subroutine does not return */
  readCacheSize((uint *)this);
}



// ==== [TEST/DEBUG] callPlatformFunction @ 0xfffffe0009806698 ====
// Size: 1504 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe0009806928) */
/* MemCacheCIP::callPlatformFunction(OSSymbol const*, bool, void*, void*, void*, void*) */

undefined8 __thiscall
MemCacheCIP::callPlatformFunction
          (MemCacheCIP *this,OSSymbol *param_1,bool param_2,void *param_3,void *param_4,
          void *param_5,void *param_6)

{
  int iVar1;
  long *plVar2;
  long lVar3;
  undefined8 *puVar4;
  undefined *puVar5;
  undefined1 *puVar6;
  undefined8 uVar7;
  undefined *local_a0;
  undefined8 local_98;
  code *local_90;
  undefined *local_88;
  MemCacheCIP *pMStack_80;
  undefined *local_78;
  undefined8 local_70;
  code *local_68;
  undefined *local_60;
  MemCacheCIP *pMStack_58;
  
  if (param_1 == *(OSSymbol **)PTR_DAT_fffffe0008141530) {
    plVar2 = (long *)func_0xfffffe000bb10a08(param_5,*(undefined8 *)PTR_DAT_fffffe00081414d8);
    if (plVar2 == (long *)0x0) {
      return 0xe00002c2;
    }
    lVar3 = (**(code **)(*plVar2 + 0x198))();
    iVar1 = *(int *)(lVar3 + 4);
    if (iVar1 == 0x4d656d21) {
      puVar4 = (undefined8 *)func_0xfffffe000bb14298(&AppleMemCachePanicFunction_ktv,0x30);
      puVar6 = &AppleMemCachePanicFunction::gMetaClass;
      func_0xfffffe000895ee54(puVar4,&AppleMemCachePanicFunction::gMetaClass);
      puVar5 = &DAT_fffffe0008144b50;
LAB_fffffe0009806ab4:
      *puVar4 = puVar5;
      func_0xfffffe000bb11e90(puVar6);
      *(undefined8 **)param_6 = puVar4;
      return 0;
    }
    if (iVar1 == 0x4d656d40) {
      puVar4 = (undefined8 *)func_0xfffffe000bb14298(&AppleMemCacheFlushFunction_ktv,0x30);
      puVar6 = &AppleMemCacheFlushFunction::gMetaClass;
      func_0xfffffe000895ee54(puVar4,&AppleMemCacheFlushFunction::gMetaClass);
      puVar5 = &DAT_fffffe0008144dc8;
      goto LAB_fffffe0009806ab4;
    }
    if (iVar1 == 0x4d656d24) {
      puVar4 = (undefined8 *)func_0xfffffe000bb14298(&AppleMemCacheModeFunction_ktv,0x30);
      puVar6 = &AppleMemCacheModeFunction::gMetaClass;
      func_0xfffffe000895ee54(puVar4,&AppleMemCacheModeFunction::gMetaClass);
      puVar5 = &DAT_fffffe00081448d8;
      goto LAB_fffffe0009806ab4;
    }
LAB_fffffe0009806bac:
    uVar7 = (*(code *)&SUB_80110988027f94c8)(this,param_1,param_2,param_3,param_4,param_5,param_6);
  }
  else {
    if (param_1 == *(OSSymbol **)PTR_DAT_fffffe0008141528) {
      return 0xe00002bc;
    }
    if (*(OSSymbol **)PTR_DAT_fffffe0008141538 == param_1) {
      if (((_gMccDebug & 0xfc) != 0) &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"gIOPlatformActiveActionKey"),
         DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: gIOPlatformActiveActionKey\n");
      }
      (**(code **)(*(long *)this + 0x8a8))(this,1);
      (**(code **)(*(long *)this + 0xa18))(this);
      (**(code **)(*(long *)this + 0xa28))(*(long *)this + 0xa28,this);
    }
    else {
      if (*(OSSymbol **)PTR_DAT_fffffe0008141550 == param_1) {
        if ((2 < _gMccDebug) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"gIOPlatformSleepActionKey"),
           DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc("%s:%d: gIOPlatformSleepActionKey\n");
        }
        uVar7 = (**(code **)(*(long *)this + 0x6b8))(this);
        local_78 = PTR_DAT_fffffe00081414b0;
        local_70 = 0x40000000;
        local_68 = ____ZN11MemCacheCIP20callPlatformFunctionEPK8OSSymbolbPvS3_S3_S3__block_invoke;
        local_60 = &___block_descriptor_tmp;
        pMStack_58 = this;
        uVar7 = func_0xfffffe000bbe7968(&local_60,uVar7,&local_78);
        return uVar7;
      }
      if (*(OSSymbol **)PTR_DAT_fffffe0008141558 == param_1) {
        if (((_gMccDebug & 0xfc) != 0) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"gIOPlatformWakeActionKey"),
           DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc("%s:%d: gIOPlatformWakeActionKey\n");
        }
        uVar7 = (**(code **)(*(long *)this + 0x6b8))(this);
        local_a0 = PTR_DAT_fffffe00081414b0;
        local_98 = 0x40000000;
        local_90 = ____ZN11MemCacheCIP20callPlatformFunctionEPK8OSSymbolbPvS3_S3_S3__block_invoke_2;
        local_88 = &__block_descriptor_tmp_66;
        pMStack_80 = this;
        func_0xfffffe000bbe7968(&local_88,uVar7,&local_a0);
        goto LAB_fffffe0009806bac;
      }
      if (*(OSSymbol **)PTR_DAT_fffffe0008141548 == param_1) {
        if (*(int *)(this + 0x464) == 0) {
          (**(code **)(*(long *)this + 0x8a8))(this,0);
        }
        (**(code **)(*(long *)this + 0xa30))(this,1);
      }
      else {
        if (*(OSSymbol **)PTR_DAT_fffffe0008141540 != param_1) goto LAB_fffffe0009806bac;
        this[0x4a8] = (MemCacheCIP)0x1;
        if (*(int *)(this + 0x460) == 1) {
          (**(code **)(*(long *)this + 0x8a8))(this,0);
        }
      }
    }
    uVar7 = 0;
  }
  return uVar7;
}



// ==== [TEST/DEBUG] mapApertures @ 0xfffffe0009806e5c ====
// Size: 720 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe0009806fcc) */
/* MemCacheCIP::mapApertures(char const*, unsigned int, unsigned int, MemCacheCIP::mem_aperture_t*)
    */

void __thiscall
MemCacheCIP::mapApertures
          (MemCacheCIP *this,char *param_1,uint param_2,uint param_3,mem_aperture_t *param_4)

{
  int iVar1;
  long *plVar2;
  undefined8 uVar3;
  mem_aperture_t *pmVar4;
  ulong uVar5;
  uint local_64;
  
  local_64 = 0;
  if (param_2 != 0) {
    if (0x14 < param_2) {
      func_0xfffffe000bcf8114
                ("\"%s: \" \"Unexpected number of apertures(%d) for property %s\" @%s:%d");
      return;
    }
    iVar1 = AppleMemCacheControllerV2::getMCCProperty
                      ((AppleMemCacheControllerV2 *)this,param_1,(char *)0x0,&local_64);
    if (iVar1 != 0) {
      func_0xfffffe000bcf8114("\"%s: \" \"Failed to read %s property\" @%s:%d");
      return;
    }
    if (2 < _gMccDebug) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "regIdx = %d _apertureNum = %d _apertureEnableMask = 0x%x");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: regIdx = %d _apertureNum = %d _apertureEnableMask = 0x%x\n")
        ;
      }
    }
    uVar5 = 0;
    pmVar4 = param_4 + 8;
    do {
      if ((param_3 >> (ulong)((uint)uVar5 & 0x1f) & 1) != 0) {
        plVar2 = (long *)(**(code **)(**(long **)(this + 0x88) + 0x710))
                                   (*(long **)(this + 0x88),(uint)uVar5 + local_64,0);
        *(long **)(pmVar4 + -8) = plVar2;
        if (plVar2 == (long *)0x0) {
          func_0xfffffe000bcf8114("\"%s: \" \"Failed to map amcc aperture %u\" @%s:%d");
          return;
        }
        uVar3 = (**(code **)(*plVar2 + 0x138))();
        *(undefined8 *)pmVar4 = uVar3;
        uVar3 = (**(code **)(**(long **)(pmVar4 + -8) + 0x148))(**(long **)(pmVar4 + -8) + 0x148);
        *(undefined8 *)(pmVar4 + 8) = uVar3;
        if ((_gMccDebug & 0xfc) != 0) {
          func_0xfffffe000bc07af4(*(undefined8 *)(pmVar4 + -8));
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "%s aperture %u map %p base %p length %p physical address %p");
          if (DAT_fffffe000c445029 != '\0') {
            func_0xfffffe000bc07af4(*(undefined8 *)(pmVar4 + -8));
            func_0xfffffe000bb86ffc
                      ("%s:%d: %s aperture %u map %p base %p length %p physical address %p\n");
          }
        }
      }
      uVar5 = uVar5 + 1;
      pmVar4 = pmVar4 + 0x18;
    } while (param_2 != uVar5);
  }
  return;
}



// ==== [TEST/DEBUG] mapByRegIdxProperty @ 0xfffffe000980712c ====
// Size: 432 bytes

/* MemCacheCIP::mapByRegIdxProperty(char const*, IOMemoryMap**, unsigned long long*) */

undefined8 __thiscall
MemCacheCIP::mapByRegIdxProperty
          (MemCacheCIP *this,char *param_1,IOMemoryMap **param_2,ulonglong *param_3)

{
  int iVar1;
  IOMemoryMap *pIVar2;
  ulonglong uVar3;
  undefined8 uVar4;
  uint local_34;
  
  local_34 = 0;
  *param_3 = 0;
  iVar1 = AppleMemCacheControllerV2::getMCCProperty
                    ((AppleMemCacheControllerV2 *)this,param_1,(char *)0x0,&local_34);
  if (iVar1 == 0) {
    pIVar2 = (IOMemoryMap *)
             (**(code **)(**(long **)(this + 0x88) + 0x710))(*(long **)(this + 0x88),local_34,0);
    *param_2 = pIVar2;
    if (pIVar2 == (IOMemoryMap *)0x0) {
      uVar4 = func_0xfffffe000bcf8114
                        ("\"%s: \" \"Failed to get register map for property %s\\n\" @%s:%d");
      return uVar4;
    }
    uVar3 = (**(code **)(*(long *)pIVar2 + 0x138))();
    *param_3 = uVar3;
    if ((_gMccDebug & 0xfc) != 0) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Mapped address space for property %s\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: Mapped address space for property %s\n\n");
      }
    }
    uVar4 = 0;
  }
  else {
    uVar4 = 0xe00002f0;
    if (2 < _gMccDebug) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"No EDT entry for property %s\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: No EDT entry for property %s\n\n");
      }
    }
  }
  return uVar4;
}



// ==== [TEST/DEBUG] getMCCConfigData @ 0xfffffe00098072dc ====
// Size: 336 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe0009807388) */
/* MemCacheCIP::getMCCConfigData() */

void __thiscall MemCacheCIP::getMCCConfigData(MemCacheCIP *this)

{
  undefined8 uVar1;
  long *plVar2;
  ulong uVar3;
  
  uVar1 = (**(code **)(**(long **)(this + 0x88) + 0x2d8))(*(long **)(this + 0x88),"config-data");
  plVar2 = (long *)func_0xfffffe000bb10a08(uVar1,*(undefined8 *)PTR_DAT_fffffe00081414d8);
  if (plVar2 == (long *)0x0) {
    *(undefined8 *)(this + 0x478) = 0;
    *(undefined4 *)(this + 0x450) = 0;
  }
  else {
    uVar3 = (**(code **)(*plVar2 + 0x160))();
    *(uint *)(this + 0x450) = (uint)(uVar3 >> 2) & 0x3fffffff;
    uVar1 = (**(code **)(*plVar2 + 0x198))(*plVar2 + 0x198,plVar2);
    *(undefined8 *)(this + 0x478) = uVar1;
    if (((_gMccDebug & 0xfc) != 0) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"getMCCConfigData:MCC max configs = %u"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: getMCCConfigData:MCC max configs = %u\n");
    }
  }
  return;
}



// ==== [TEST/DEBUG] mccWaitForWaysPwrOn @ 0xfffffe0009807628 ====
// Size: 288 bytes

/* MemCacheCIP::mccWaitForWaysPwrOn(unsigned int) */

void __thiscall MemCacheCIP::mccWaitForWaysPwrOn(MemCacheCIP *this,uint param_1)

{
  undefined *local_60;
  undefined8 local_58;
  code *local_50;
  undefined *local_48;
  MemCacheCIP *pMStack_40;
  uint local_38;
  
  if ((_gMccDebug & 0xfc) != 0) {
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
               "mccWaitForWaysPwrOn() called with tgt_way_cnt = %d");
    if (DAT_fffffe000c445029 != '\0') {
      func_0xfffffe000bb86ffc("%s:%d: mccWaitForWaysPwrOn() called with tgt_way_cnt = %d\n");
    }
  }
  local_60 = PTR_DAT_fffffe00081414b0;
  local_58 = 0x40000000;
  local_50 = ____ZN11MemCacheCIP19mccWaitForWaysPwrOnEj_block_invoke;
  local_48 = &__block_descriptor_tmp_86;
  pMStack_40 = this;
  local_38 = param_1;
  (**(code **)(*(long *)this + 0x9b8))(this,&local_60);
  return;
}



// ==== [TEST/DEBUG] ____ZN11MemCacheCIP19mccWaitForWaysPwrOnEj_block_invoke @ 0xfffffe0009807748 ====
// Size: 576 bytes

void ____ZN11MemCacheCIP19mccWaitForWaysPwrOnEj_block_invoke
               (long param_1,undefined8 param_2,int param_3)

{
  uint uVar1;
  undefined *puVar2;
  undefined *puVar3;
  uint uVar4;
  long *plVar5;
  
  plVar5 = *(long **)(param_1 + 0x20);
  if (((_gMccDebug & 0xfc) != 0) &&
     (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"amcc %d plane %d"),
     DAT_fffffe000c445029 != '\0')) {
    func_0xfffffe000bb86ffc("%s:%d: amcc %d plane %d\n");
  }
  puVar2 = PTR_DAT_fffffe0008141520;
  uVar1 = param_3 << 0x12 | 0x2804;
  do {
    uVar4 = (**(code **)(*plVar5 + 0xa90))(plVar5,plVar5 + 0x9c,param_2,uVar1);
    if ((4 < _gMccDebug) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,puVar2,0,
                   "Waiting for Data Ways:   target = %d cur_data_way_count = %d     reg = %x"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc
                (
                "%s:%d: Waiting for Data Ways:   target = %d cur_data_way_count = %d     reg = %x\n"
                );
    }
    puVar3 = PTR_DAT_fffffe0008141520;
  } while ((uVar4 >> 0x18 & 0x7f) != *(uint *)(param_1 + 0x28));
  do {
    uVar4 = (**(code **)(*plVar5 + 0xa90))(plVar5,plVar5 + 0x9c,param_2,uVar1);
    if ((4 < _gMccDebug) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,puVar3,0,"Waiting for Tag Ways:  cur_tag_way_count = %d"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Waiting for Tag Ways:  cur_tag_way_count = %d\n");
    }
  } while ((uVar4 >> 8 & 0x7f) != *(uint *)(param_1 + 0x28));
  return;
}



// ==== [TEST/DEBUG] mccEnableCacheMode @ 0xfffffe0009807988 ====
// Size: 1196 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe0009807c58) */
/* WARNING: Removing unreachable block (ram,0xfffffe0009807cec) */
/* MemCacheCIP::mccEnableCacheMode(bool) */

undefined8 __thiscall MemCacheCIP::mccEnableCacheMode(MemCacheCIP *this,bool param_1)

{
  uint *puVar1;
  int iVar2;
  uint uVar3;
  uint uVar4;
  uint uVar5;
  undefined8 uVar6;
  long lVar7;
  long lVar8;
  long *plVar9;
  undefined1 auVar10 [16];
  undefined *local_b0;
  undefined8 local_a8;
  code *local_a0;
  undefined *local_98;
  MemCacheCIP *pMStack_90;
  undefined4 local_88;
  undefined *local_80;
  undefined8 local_78;
  code *local_70;
  undefined *local_68;
  MemCacheCIP *pMStack_60;
  undefined4 local_58;
  
  if ((param_1) && (uVar3 = *(uint *)(this + 0x370), uVar3 != 0)) {
    if ((int)uVar3 < 0) {
      lVar7 = *(long *)(this + 0x478);
      if (lVar7 == 0) {
        uVar3 = (**(code **)(*(long *)this + 0x900))(this);
      }
      else {
        lVar8 = (ulong)*(uint *)(this + 0x454) * 4;
        puVar1 = (uint *)(lVar7 + (int)lVar8);
        if (lVar8 - (int)lVar8 != 0) {
          puVar1 = (uint *)(lVar7 + lVar8 & 0xffffffffffffU | 0x2bad000000000000);
        }
        uVar3 = *puVar1;
      }
    }
    else if (2 < _gMccDebug) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Way count clamped to %d ways\n");
      uVar3 = *(uint *)(this + 0x370);
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: Way count clamped to %d ways\n\n");
        uVar3 = *(uint *)(this + 0x370);
      }
    }
    *(uint *)(this + 0x45c) = uVar3;
    uVar4 = (**(code **)(*(long *)this + 0x900))(this);
    if (uVar4 < uVar3) {
      auVar10 = mccEnableCacheMode(this + 0x45c,SUB81(this,0));
      plVar9 = *(long **)(auVar10._0_8_ + 0x20);
                    /* WARNING: Could not recover jumptable at 0xfffffe0009807e7c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      uVar6 = (**(code **)(*plVar9 + 0xaa0))
                        (plVar9,plVar9 + 0x9c,auVar10._8_8_,*(undefined4 *)(auVar10._0_8_ + 0x28),
                         *(undefined4 *)((long)plVar9 + 0x45c),(undefined8 *)(*plVar9 + 0xaa0));
      return uVar6;
    }
    if ((2 < _gMccDebug) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Changing way count to %d\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Changing way count to %d\n\n");
    }
    local_80 = PTR_DAT_fffffe00081414b0;
    local_78 = 0x40000000;
    local_70 = ____ZN11MemCacheCIP18mccEnableCacheModeEb_block_invoke;
    local_68 = &__block_descriptor_tmp_91;
    local_58 = 0x102800;
    pMStack_60 = this;
    (**(code **)(*(long *)this + 0x9b0))(this,&local_80);
    (**(code **)(*(long *)this + 0x9e0))(*(long *)this + 0x9e0,this,*(undefined4 *)(this + 0x45c));
    local_b0 = PTR_DAT_fffffe00081414b0;
    local_a8 = 0x40000000;
    local_a0 = ____ZN11MemCacheCIP18mccEnableCacheModeEb_block_invoke_2;
    local_98 = &__block_descriptor_tmp_92;
    local_88 = 0x10082c;
    pMStack_90 = this;
    (**(code **)(*(long *)this + 0x9b0))(*(long *)this + 0x9b0,this,&local_b0);
  }
  else {
    *(undefined4 *)(this + 0x45c) = 0;
    if ((2 < _gMccDebug) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Changing way count to %d\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Changing way count to %d\n\n");
    }
    (**(code **)(*(long *)this + 0x9e8))(this);
  }
  if (((byte)this[0x4a8] & 1) == 0) {
    plVar9 = *(long **)(this + 0x90);
    iVar2 = *(int *)(this + 0x45c);
    uVar3 = *(uint *)(this + 0x418);
    uVar5 = (**(code **)(*(long *)this + 0x900))(this);
    uVar4 = 0;
    if (uVar5 != 0) {
      uVar4 = uVar3 / uVar5;
    }
    (**(code **)(*plVar9 + 0x98))(plVar9,uVar4 * iVar2);
  }
  if ((*(uint *)PTR_DAT_fffffe0008141568 & 0xfffffff7) != 0) {
    func_0xfffffe000b946590(0x61d0010,*(undefined4 *)(this + 0x45c),0,0,0,0);
  }
  if ((2 < _gMccDebug) &&
     (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Way count changed to %d\n"),
     DAT_fffffe000c445029 != '\0')) {
    func_0xfffffe000bb86ffc("%s:%d: Way count changed to %d\n\n");
  }
  return 0;
}



// ==== [TEST/DEBUG] ____ZN11MemCacheCIP10cacheFlushEv_block_invoke @ 0xfffffe0009807f6c ====
// Size: 536 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe0009807ff8) */

void ____ZN11MemCacheCIP10cacheFlushEv_block_invoke(long param_1,undefined8 param_2)

{
  undefined *puVar1;
  bool bVar2;
  uint uVar3;
  long *plVar4;
  int iVar5;
  uint uVar6;
  
  plVar4 = *(long **)(param_1 + 0x20);
  (**(code **)(*plVar4 + 0xaa0))(plVar4,plVar4 + 0x9c,param_2,0x10082c,1);
  (**(code **)(*plVar4 + 0xaa0))(*plVar4 + 0xaa0,plVar4,plVar4 + 0x9c,param_2,0x102844,1);
  puVar1 = PTR_DAT_fffffe0008141520;
  uVar6 = *(uint *)(plVar4 + 0x84);
  if (uVar6 != 0) {
    iVar5 = 0;
    do {
      if ((uVar6 & 1) != 0) {
        if (((_gMccDebug & 0xfc) != 0) &&
           (func_0xfffffe000bb5d0b4(&MACH_HEADER,puVar1,0,"amcc %d plane %d"),
           DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc("%s:%d: amcc %d plane %d\n");
        }
        do {
          uVar3 = (**(code **)(*plVar4 + 0xa90))
                            (plVar4,plVar4 + 0x9c,param_2,iVar5 << 0x12 | 0x2844);
          if ((4 < _gMccDebug) &&
             (func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,puVar1,0,
                         "cacheFlush: Waiting for plane %d cache flush to complete\n"),
             DAT_fffffe000c445029 != '\0')) {
            func_0xfffffe000bb86ffc
                      ("%s:%d: cacheFlush: Waiting for plane %d cache flush to complete\n\n");
          }
        } while ((uVar3 & 1) != 0);
      }
      iVar5 = iVar5 + 1;
      bVar2 = 1 < uVar6;
      uVar6 = uVar6 >> 1;
    } while (bVar2);
  }
  return;
}



// ==== [TEST/DEBUG] ____ZN11MemCacheCIP25mccSelectDynamicCacheModeEj_block_invoke @ 0xfffffe0009808238 ====
// Size: 504 bytes

undefined8 ____ZN11MemCacheCIP25mccSelectDynamicCacheModeEj_block_invoke(long param_1)

{
  char *pcVar1;
  undefined8 uVar2;
  long *plVar3;
  
  plVar3 = *(long **)(param_1 + 0x20);
  if (plVar3[0x8f] == 0) {
    return 0xe00002c7;
  }
  if ((int)plVar3[0x8a] == 0) {
    return 0xe00002c7;
  }
  if ((*(byte *)(plVar3 + 0x95) & 1) == 0) {
    if (((_gMccDebug & 0xfc) != 0) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "mccSelectDynamicCacheMode() called with mode=%d\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: mccSelectDynamicCacheMode() called with mode=%d\n\n");
    }
    if (*(uint *)(plVar3 + 0x8a) <= *(uint *)(param_1 + 0x28)) {
      uVar2 = func_0xfffffe000bcf8114
                        (
                        "\"%s: \" \"mccSelectDynamicCacheMode:requested mode %u but max config count is %u!\" @%s:%d"
                        );
      return uVar2;
    }
    *(uint *)((long)plVar3 + 0x454) = *(uint *)(param_1 + 0x28);
    if ((int)plVar3[0x6e] < 0) {
      (**(code **)(*plVar3 + 0x8a8))(plVar3,1);
      return 0;
    }
    if (_gMccDebug < 3) {
      return 0xe00002e2;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
               "mccSelectDynamicCacheMode: Ignoring request. MCC Way count is clamped to %d ways\n")
    ;
    if (DAT_fffffe000c445029 == '\0') {
      return 0xe00002e2;
    }
    pcVar1 = 
    "%s:%d: mccSelectDynamicCacheMode: Ignoring request. MCC Way count is clamped to %d ways\n\n";
  }
  else {
    if (_gMccDebug < 3) {
      return 0xe00002e2;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
               "Cache way count change not permitted when device is going to sleep or not completed wake\n"
              );
    if (DAT_fffffe000c445029 == '\0') {
      return 0xe00002e2;
    }
    pcVar1 = 
    "%s:%d: Cache way count change not permitted when device is going to sleep or not completed wake\n\n"
    ;
  }
  func_0xfffffe000bb86ffc(pcVar1);
  return 0xe00002e2;
}



// ==== [TEST/DEBUG] mccSelectDynamicDRAMCFGMode @ 0xfffffe0009808430 ====
// Size: 540 bytes

/* MemCacheCIP::mccSelectDynamicDRAMCFGMode(unsigned int) */

undefined8 __thiscall MemCacheCIP::mccSelectDynamicDRAMCFGMode(MemCacheCIP *this,uint param_1)

{
  undefined **ppuVar1;
  code *pcVar2;
  undefined8 uVar3;
  undefined *local_80;
  undefined8 local_78;
  code *local_70;
  undefined *local_68;
  MemCacheCIP *pMStack_60;
  undefined *local_58;
  undefined8 local_50;
  code *local_48;
  undefined *local_40;
  MemCacheCIP *pMStack_38;
  
  uVar3 = 0xe00002c2;
  if (param_1 < 2) {
    if (4 < _gMccDebug) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "mccSelectDynamicDRAMCFGMode() called with mode=%d\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: mccSelectDynamicDRAMCFGMode() called with mode=%d\n\n");
      }
    }
    if (*(long *)(this + 0x408) == 0) {
      if ((param_1 & 1) == 0) {
        local_58 = PTR_DAT_fffffe00081414b0;
        local_50 = 0x40000000;
        local_48 = ____ZN11MemCacheCIP27mccSelectDynamicDRAMCFGModeEj_block_invoke;
        local_40 = &__block_descriptor_tmp_103;
        pcVar2 = *(code **)(*(long *)this + 0x9c0);
        ppuVar1 = &local_58;
        pMStack_38 = this;
      }
      else {
        local_80 = PTR_DAT_fffffe00081414b0;
        local_78 = 0x40000000;
        local_70 = ____ZN11MemCacheCIP27mccSelectDynamicDRAMCFGModeEj_block_invoke_2;
        local_68 = &__block_descriptor_tmp_104;
        pcVar2 = *(code **)(*(long *)this + 0x9c0);
        ppuVar1 = &local_80;
        pMStack_60 = this;
      }
      (*pcVar2)(this,ppuVar1);
      uVar3 = 0;
    }
    else {
      uVar3 = 0xe00002c7;
    }
  }
  else if (_gMccDebug != 0) {
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
               "mccSelectDynamicDRAMCFGMode requested mode %u\n");
    if (DAT_fffffe000c445029 != '\0') {
      func_0xfffffe000bb86ffc("%s:%d: mccSelectDynamicDRAMCFGMode requested mode %u\n\n");
    }
  }
  return uVar3;
}



// ==== [TEST/DEBUG] mccSelectDCSDynamicClockGateMode @ 0xfffffe000980871c ====
// Size: 400 bytes

/* MemCacheCIP::mccSelectDCSDynamicClockGateMode(unsigned int) */

undefined8 __thiscall MemCacheCIP::mccSelectDCSDynamicClockGateMode(MemCacheCIP *this,uint param_1)

{
  undefined8 uVar1;
  undefined *local_60;
  undefined8 local_58;
  code *local_50;
  undefined *local_48;
  MemCacheCIP *pMStack_40;
  uint local_38;
  
  if (param_1 < 2) {
    if (2 < _gMccDebug) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Setting DCS clock gate mode to %d\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: Setting DCS clock gate mode to %d\n\n");
      }
    }
    local_60 = PTR_DAT_fffffe00081414b0;
    local_58 = 0x40000000;
    local_50 = ____ZN11MemCacheCIP32mccSelectDCSDynamicClockGateModeEj_block_invoke;
    local_48 = &__block_descriptor_tmp_107;
    pMStack_40 = this;
    local_38 = param_1;
    (**(code **)(*(long *)this + 0x9c0))(this,&local_60);
    uVar1 = 0;
  }
  else {
    uVar1 = 0xe00002c2;
    if (_gMccDebug != 0) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "mccSelectDCSDynamicClockGateMode: unsupported mode %u\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: mccSelectDCSDynamicClockGateMode: unsupported mode %u\n\n");
      }
    }
  }
  return uVar1;
}



// ==== [TEST/DEBUG] mccSelectMCCDynamicClockGateMode @ 0xfffffe0009808914 ====
// Size: 532 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe0009808ae0) */
/* MemCacheCIP::mccSelectMCCDynamicClockGateMode(unsigned int) */

undefined8 __thiscall MemCacheCIP::mccSelectMCCDynamicClockGateMode(MemCacheCIP *this,uint param_1)

{
  uint uVar1;
  uint uVar2;
  long *plVar3;
  undefined8 uVar4;
  undefined1 auVar5 [16];
  undefined *local_70;
  undefined8 local_68;
  code *local_60;
  undefined *local_58;
  MemCacheCIP *pMStack_50;
  uint local_48;
  
  uVar2 = *(uint *)(this + 0x438);
  if (uVar2 == 0) {
    this = (MemCacheCIP *)mccSelectMCCDynamicClockGateMode((uint)this);
  }
  else {
    uVar1 = *(uint *)(this + 0x420);
    if (uVar1 != 0) {
      if (param_1 < 2) {
        uVar2 = (uVar2 & 0xaaaaaaaa) >> 1 | (uVar2 & 0x55555555) << 1;
        uVar2 = (uVar2 & 0xcccccccc) >> 2 | (uVar2 & 0x33333333) << 2;
        uVar2 = (uVar2 & 0xf0f0f0f0) >> 4 | (uVar2 & 0xf0f0f0f) << 4;
        uVar2 = (uVar2 & 0xff00ff00) >> 8 | (uVar2 & 0xff00ff) << 8;
        uVar1 = (uVar1 & 0xaaaaaaaa) >> 1 | (uVar1 & 0x55555555) << 1;
        uVar1 = (uVar1 & 0xcccccccc) >> 2 | (uVar1 & 0x33333333) << 2;
        uVar1 = (uVar1 & 0xf0f0f0f0) >> 4 | (uVar1 & 0xf0f0f0f) << 4;
        uVar1 = (uVar1 & 0xff00ff00) >> 8 | (uVar1 & 0xff00ff) << 8;
        if ((2 < _gMccDebug) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Setting MCC clock gate mode to %d\n"
                      ), DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc("%s:%d: Setting MCC clock gate mode to %d\n\n");
        }
        uVar2 = (**(code **)(*(long *)this + 0xa90))
                          (this,this + 0x4e0,LZCOUNT(uVar2 >> 0x10 | uVar2 << 0x10),
                           (int)LZCOUNT(uVar1 >> 0x10 | uVar1 << 0x10) << 0x12);
        local_48 = uVar2 & 0xcfffffff | param_1 * 0x30000000;
        local_70 = PTR_DAT_fffffe00081414b0;
        local_68 = 0x40000000;
        local_60 = ____ZN11MemCacheCIP32mccSelectMCCDynamicClockGateModeEj_block_invoke;
        local_58 = &__block_descriptor_tmp_110;
        pMStack_50 = this;
        (**(code **)(*(long *)this + 0x9b0))(*(long *)this + 0x9b0,this,&local_70);
        uVar4 = 0;
      }
      else {
        uVar4 = 0xe00002c2;
        if ((_gMccDebug != 0) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "mccSelectMCCDynamicClockGateMode: unsupported mode %u\n"),
           DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc
                    ("%s:%d: mccSelectMCCDynamicClockGateMode: unsupported mode %u\n\n");
        }
      }
      return uVar4;
    }
  }
  auVar5 = mccSelectMCCDynamicClockGateMode((uint)this);
  plVar3 = *(long **)(auVar5._0_8_ + 0x20);
                    /* WARNING: Could not recover jumptable at 0xfffffe0009808b70. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  uVar4 = (**(code **)(*plVar3 + 0xa98))
                    (plVar3,plVar3 + 0x9c,auVar5._8_8_,0x100000,*(undefined4 *)(auVar5._0_8_ + 0x28)
                     ,(undefined8 *)(*plVar3 + 0xa98));
  return uVar4;
}



// ==== [TEST/DEBUG] mccSelectMCCDynamicPowerGateMode @ 0xfffffe0009808b74 ====
// Size: 532 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe0009808d40) */
/* MemCacheCIP::mccSelectMCCDynamicPowerGateMode(unsigned int) */

undefined8 __thiscall MemCacheCIP::mccSelectMCCDynamicPowerGateMode(MemCacheCIP *this,uint param_1)

{
  uint uVar1;
  uint uVar2;
  long *plVar3;
  undefined8 uVar4;
  undefined1 auVar5 [16];
  undefined *local_70;
  undefined8 local_68;
  code *local_60;
  undefined *local_58;
  MemCacheCIP *pMStack_50;
  uint local_48;
  
  uVar2 = *(uint *)(this + 0x438);
  if (uVar2 == 0) {
    this = (MemCacheCIP *)mccSelectMCCDynamicPowerGateMode((uint)this);
  }
  else {
    uVar1 = *(uint *)(this + 0x420);
    if (uVar1 != 0) {
      if (param_1 < 2) {
        uVar2 = (uVar2 & 0xaaaaaaaa) >> 1 | (uVar2 & 0x55555555) << 1;
        uVar2 = (uVar2 & 0xcccccccc) >> 2 | (uVar2 & 0x33333333) << 2;
        uVar2 = (uVar2 & 0xf0f0f0f0) >> 4 | (uVar2 & 0xf0f0f0f) << 4;
        uVar2 = (uVar2 & 0xff00ff00) >> 8 | (uVar2 & 0xff00ff) << 8;
        uVar1 = (uVar1 & 0xaaaaaaaa) >> 1 | (uVar1 & 0x55555555) << 1;
        uVar1 = (uVar1 & 0xcccccccc) >> 2 | (uVar1 & 0x33333333) << 2;
        uVar1 = (uVar1 & 0xf0f0f0f0) >> 4 | (uVar1 & 0xf0f0f0f) << 4;
        uVar1 = (uVar1 & 0xff00ff00) >> 8 | (uVar1 & 0xff00ff) << 8;
        if ((2 < _gMccDebug) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Setting MCC power gate mode to %d\n"
                      ), DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc("%s:%d: Setting MCC power gate mode to %d\n\n");
        }
        uVar2 = (**(code **)(*(long *)this + 0xa90))
                          (this,this + 0x4e0,LZCOUNT(uVar2 >> 0x10 | uVar2 << 0x10),
                           (int)LZCOUNT(uVar1 >> 0x10 | uVar1 << 0x10) << 0x12);
        local_48 = uVar2 & 0xcfffffff | param_1 << 0x1d | 0x10000000;
        local_70 = PTR_DAT_fffffe00081414b0;
        local_68 = 0x40000000;
        local_60 = ____ZN11MemCacheCIP32mccSelectMCCDynamicPowerGateModeEj_block_invoke;
        local_58 = &__block_descriptor_tmp_113;
        pMStack_50 = this;
        (**(code **)(*(long *)this + 0x9b0))(*(long *)this + 0x9b0,this,&local_70);
        uVar4 = 0;
      }
      else {
        uVar4 = 0xe00002c2;
        if ((_gMccDebug != 0) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "mccSelectMCCDynamicPowerGateMode: unsupported mode %u\n"),
           DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc
                    ("%s:%d: mccSelectMCCDynamicPowerGateMode: unsupported mode %u\n\n");
        }
      }
      return uVar4;
    }
  }
  auVar5 = mccSelectMCCDynamicPowerGateMode((uint)this);
  plVar3 = *(long **)(auVar5._0_8_ + 0x20);
                    /* WARNING: Could not recover jumptable at 0xfffffe0009808dd0. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  uVar4 = (**(code **)(*plVar3 + 0xa98))
                    (plVar3,plVar3 + 0x9c,auVar5._8_8_,0x100000,*(undefined4 *)(auVar5._0_8_ + 0x28)
                     ,(undefined8 *)(*plVar3 + 0xa98));
  return uVar4;
}



// ==== [TEST/DEBUG] mccSelectDCSDynamicPowerGateMode @ 0xfffffe0009808dd4 ====
// Size: 400 bytes

/* MemCacheCIP::mccSelectDCSDynamicPowerGateMode(unsigned int) */

undefined8 __thiscall MemCacheCIP::mccSelectDCSDynamicPowerGateMode(MemCacheCIP *this,uint param_1)

{
  undefined8 uVar1;
  undefined *local_60;
  undefined8 local_58;
  code *local_50;
  undefined *local_48;
  MemCacheCIP *pMStack_40;
  uint local_38;
  
  if (param_1 < 2) {
    if (2 < _gMccDebug) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Setting DCS power gate mode to %d\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: Setting DCS power gate mode to %d\n\n");
      }
    }
    local_60 = PTR_DAT_fffffe00081414b0;
    local_58 = 0x40000000;
    local_50 = ____ZN11MemCacheCIP32mccSelectDCSDynamicPowerGateModeEj_block_invoke;
    local_48 = &__block_descriptor_tmp_116;
    pMStack_40 = this;
    local_38 = param_1;
    (**(code **)(*(long *)this + 0x9c0))(this,&local_60);
    uVar1 = 0;
  }
  else {
    uVar1 = 0xe00002c2;
    if (_gMccDebug != 0) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "mccSelectDCSDynamicPowerGateMode: unsupported mode %u\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: mccSelectDCSDynamicPowerGateMode: unsupported mode %u\n\n");
      }
    }
  }
  return uVar1;
}



// ==== [TEST/DEBUG] mccFlush @ 0xfffffe0009808fc8 ====
// Size: 356 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe00098090f4) */
/* MemCacheCIP::mccFlush() */

void __thiscall MemCacheCIP::mccFlush(MemCacheCIP *this)

{
  undefined *local_50;
  undefined8 local_48;
  code *local_40;
  undefined *local_38;
  MemCacheCIP *pMStack_30;
  undefined4 local_28;
  
  if (*(int *)(this + 0x370) != 0) {
    if (((_gMccDebug & 0xfc) != 0) &&
       (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Flushing Mem Cache ..."),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Flushing Mem Cache ...\n");
    }
    func_0xfffffe000b582d24();
    (**(code **)(*(long *)this + 0x9e8))(this);
    local_50 = PTR_DAT_fffffe00081414b0;
    local_48 = 0x40000000;
    local_40 = ____ZN11MemCacheCIP8mccFlushEv_block_invoke;
    local_38 = &__block_descriptor_tmp_118;
    local_28 = 0x10082c;
    pMStack_30 = this;
    (**(code **)(*(long *)this + 0x9b0))(*(long *)this + 0x9b0,this,&local_50);
    func_0xfffffe000b582d24();
  }
  return;
}



// ==== [TEST/DEBUG] mccDramAccessDisable @ 0xfffffe0009809178 ====
// Size: 288 bytes

/* MemCacheCIP::mccDramAccessDisable() */

void __thiscall MemCacheCIP::mccDramAccessDisable(MemCacheCIP *this)

{
  undefined *local_48;
  undefined8 local_40;
  code *local_38;
  undefined *local_30;
  MemCacheCIP *pMStack_28;
  
  if (((_gMccDebug & 0xfc) != 0) &&
     (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Disabling DRAM access...\n"),
     DAT_fffffe000c445029 != '\0')) {
    func_0xfffffe000bb86ffc("%s:%d: Disabling DRAM access...\n\n");
  }
  func_0xfffffe000b582d24();
  if (*(long *)(this + 0x4b8) == 0) {
    local_48 = PTR_DAT_fffffe00081414b0;
    local_40 = 0x40000000;
    local_38 = ____ZN11MemCacheCIP20mccDramAccessDisableEv_block_invoke;
    local_30 = &__block_descriptor_tmp_120;
    pMStack_28 = this;
    (**(code **)(*(long *)this + 0x9b0))(this,&local_48);
  }
  else {
    *(undefined4 *)(*(long *)(this + 0x4b8) + 0x14) = 1;
  }
  func_0xfffffe000b582d24();
  return;
}



// ==== [TEST/DEBUG] memReadReg32 @ 0xfffffe00098094c4 ====
// Size: 328 bytes

/* MemCacheCIP::memReadReg32(MemCacheCIP::mem_aperture_t const*, unsigned int, unsigned int) */

ulong __thiscall
MemCacheCIP::memReadReg32(MemCacheCIP *this,mem_aperture_t *param_1,uint param_2,uint param_3)

{
  mem_aperture_t *pmVar1;
  uint uVar2;
  ulong uVar3;
  long lVar4;
  
  if (param_1 == (mem_aperture_t *)0x0) {
    memReadReg32((mem_aperture_t *)this,0,param_2);
  }
  else if (param_2 < 0x14) {
    lVar4 = (ulong)param_2 * 0x18;
    pmVar1 = param_1 + (int)lVar4;
    if (lVar4 - (int)lVar4 != 0) {
      pmVar1 = (mem_aperture_t *)((ulong)(param_1 + lVar4) & 0xffffffffffff | 0x2bad000000000000);
    }
    if ((ulong)param_3 < *(ulong *)(pmVar1 + 0x10)) {
      uVar2 = *(uint *)(*(long *)(pmVar1 + 8) + (ulong)param_3);
      if (4 < _gMccDebug) {
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "ReadReg Instance %u offset %#x @ %p -> %#x\n");
        if (DAT_fffffe000c445029 != '\0') {
          func_0xfffffe000bb86ffc("%s:%d: ReadReg Instance %u offset %#x @ %p -> %#x\n\n");
        }
      }
      return (ulong)uVar2;
    }
    uVar3 = func_0xfffffe000bcf8114
                      (
                      "\"%s: \" \"Register read failure. offset:0x%x aperture length:0x%llx\\n\" @%s:%d"
                      );
    return uVar3;
  }
  uVar3 = func_0xfffffe000bcf8114
                    ("\"%s: \" \"Register read failure. Requested instance:%d\\n\" @%s:%d");
  return uVar3;
}



// ==== [TEST/DEBUG] memReadReg64 @ 0xfffffe000980960c ====
// Size: 328 bytes

/* MemCacheCIP::memReadReg64(MemCacheCIP::mem_aperture_t const*, unsigned int, unsigned int) */

undefined8 __thiscall
MemCacheCIP::memReadReg64(MemCacheCIP *this,mem_aperture_t *param_1,uint param_2,uint param_3)

{
  mem_aperture_t *pmVar1;
  long lVar2;
  undefined8 uVar3;
  
  if (param_1 == (mem_aperture_t *)0x0) {
    memReadReg64((mem_aperture_t *)this,0,param_2);
  }
  else if (param_2 < 0x14) {
    lVar2 = (ulong)param_2 * 0x18;
    pmVar1 = param_1 + (int)lVar2;
    if (lVar2 - (int)lVar2 != 0) {
      pmVar1 = (mem_aperture_t *)((ulong)(param_1 + lVar2) & 0xffffffffffff | 0x2bad000000000000);
    }
    if ((ulong)param_3 < *(ulong *)(pmVar1 + 0x10)) {
      uVar3 = *(undefined8 *)(*(long *)(pmVar1 + 8) + (ulong)param_3);
      if (4 < _gMccDebug) {
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "ReadReg64 Instance %u offset %#x @ %p -> %#llx\n");
        if (DAT_fffffe000c445029 != '\0') {
          func_0xfffffe000bb86ffc("%s:%d: ReadReg64 Instance %u offset %#x @ %p -> %#llx\n\n");
        }
      }
      return uVar3;
    }
    uVar3 = func_0xfffffe000bcf8114
                      (
                      "\"%s: \" \"Register read failure. offset:0x%x aperture length:0x%llx\\n\" @%s:%d"
                      );
    return uVar3;
  }
  uVar3 = func_0xfffffe000bcf8114
                    ("\"%s: \" \"Register read failure. Requested instance:%d\\n\" @%s:%d");
  return uVar3;
}



// ==== [TEST/DEBUG] memWriteReg32 @ 0xfffffe0009809754 ====
// Size: 332 bytes

/* MemCacheCIP::memWriteReg32(MemCacheCIP::mem_aperture_t const*, unsigned int, unsigned int,
   unsigned int) */

void __thiscall
MemCacheCIP::memWriteReg32
          (MemCacheCIP *this,mem_aperture_t *param_1,uint param_2,uint param_3,uint param_4)

{
  mem_aperture_t *pmVar1;
  long lVar2;
  
  if (param_1 == (mem_aperture_t *)0x0) {
    memWriteReg32((mem_aperture_t *)this,0,param_2,param_3);
  }
  else if (param_2 < 0x14) {
    lVar2 = (ulong)param_2 * 0x18;
    pmVar1 = param_1 + (int)lVar2;
    if (lVar2 - (int)lVar2 != 0) {
      pmVar1 = (mem_aperture_t *)((ulong)(param_1 + lVar2) & 0xffffffffffff | 0x2bad000000000000);
    }
    if ((ulong)param_3 < *(ulong *)(pmVar1 + 0x10)) {
      lVar2 = *(long *)(pmVar1 + 8);
      if (4 < _gMccDebug) {
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "WriteReg32 Instance %u offset %#x @ %p <- %#x\n");
        if (DAT_fffffe000c445029 != '\0') {
          func_0xfffffe000bb86ffc("%s:%d: WriteReg32 Instance %u offset %#x @ %p <- %#x\n\n");
        }
      }
      *(uint *)(lVar2 + (ulong)param_3) = param_4;
      return;
    }
    func_0xfffffe000bcf8114
              ("\"%s: \" \"Register write failure. offset:0x%x aperture length:0x%llx\\n\" @%s:%d");
    return;
  }
  func_0xfffffe000bcf8114("\"%s: \" \"Register write failure. Requested instance:%d\\n\" @%s:%d");
  return;
}



// ==== [TEST/DEBUG] memWriteReg64 @ 0xfffffe00098098d4 ====
// Size: 328 bytes

/* MemCacheCIP::memWriteReg64(MemCacheCIP::mem_aperture_t const*, unsigned int, unsigned int,
   unsigned long long) */

void __thiscall
MemCacheCIP::memWriteReg64
          (MemCacheCIP *this,mem_aperture_t *param_1,uint param_2,uint param_3,ulonglong param_4)

{
  mem_aperture_t *pmVar1;
  ulong uVar2;
  long lVar3;
  
  uVar2 = (ulong)param_3;
  if (param_1 == (mem_aperture_t *)0x0) {
    memWriteReg64((mem_aperture_t *)this,0,param_2,uVar2);
  }
  else if (param_2 < 0x14) {
    lVar3 = (ulong)param_2 * 0x18;
    pmVar1 = param_1 + (int)lVar3;
    if (lVar3 - (int)lVar3 != 0) {
      pmVar1 = (mem_aperture_t *)((ulong)(param_1 + lVar3) & 0xffffffffffff | 0x2bad000000000000);
    }
    if (uVar2 < *(ulong *)(pmVar1 + 0x10)) {
      lVar3 = *(long *)(pmVar1 + 8);
      if (4 < _gMccDebug) {
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "WriteReg64 Instance %u offset %#x @ %p <- %#llx\n");
        if (DAT_fffffe000c445029 != '\0') {
          func_0xfffffe000bb86ffc("%s:%d: WriteReg64 Instance %u offset %#x @ %p <- %#llx\n\n");
        }
      }
      *(ulonglong *)(lVar3 + uVar2) = param_4;
      return;
    }
    func_0xfffffe000bcf8114
              ("\"%s: \" \"Register write failure. offset:0x%x aperture length:0x%llx\\n\" @%s:%d");
    return;
  }
  func_0xfffffe000bcf8114("\"%s: \" \"Register write failure. Requested instance:%d\\n\" @%s:%d");
  return;
}



// ==== [TEST/DEBUG] getDSIDGroupQuota @ 0xfffffe0009809ba4 ====
// Size: 408 bytes

/* MemCacheCIP::getDSIDGroupQuota(unsigned int, unsigned long long*) */

undefined8 __thiscall
MemCacheCIP::getDSIDGroupQuota(MemCacheCIP *this,uint param_1,ulonglong *param_2)

{
  uint uVar1;
  uint uVar2;
  long *plVar3;
  ulonglong *puVar4;
  undefined8 uVar5;
  undefined1 auVar6 [16];
  
  puVar4 = (ulonglong *)(ulong)param_1;
  uVar2 = *(uint *)(this + 0x438);
  if (uVar2 == 0) {
    auVar6 = getDSIDGroupQuota((uint)this,puVar4);
    puVar4 = auVar6._8_8_;
    this = auVar6._0_8_;
  }
  else {
    uVar1 = *(uint *)(this + 0x420);
    if (uVar1 != 0) {
      if ((param_1 < 0x21) && (param_2 != (ulonglong *)0x0)) {
        uVar2 = (uVar2 & 0xaaaaaaaa) >> 1 | (uVar2 & 0x55555555) << 1;
        uVar2 = (uVar2 & 0xcccccccc) >> 2 | (uVar2 & 0x33333333) << 2;
        uVar2 = (uVar2 & 0xf0f0f0f0) >> 4 | (uVar2 & 0xf0f0f0f) << 4;
        uVar2 = (uVar2 & 0xff00ff00) >> 8 | (uVar2 & 0xff00ff) << 8;
        uVar1 = (uVar1 & 0xaaaaaaaa) >> 1 | (uVar1 & 0x55555555) << 1;
        uVar1 = (uVar1 & 0xcccccccc) >> 2 | (uVar1 & 0x33333333) << 2;
        uVar1 = (uVar1 & 0xf0f0f0f0) >> 4 | (uVar1 & 0xf0f0f0f) << 4;
        uVar1 = (uVar1 & 0xff00ff00) >> 8 | (uVar1 & 0xff00ff) << 8;
        uVar2 = (**(code **)(*(long *)this + 0xa90))
                          (this,this + 0x4e0,LZCOUNT(uVar2 >> 0x10 | uVar2 << 0x10),
                           param_1 << 2 | (int)LZCOUNT(uVar1 >> 0x10 | uVar1 << 0x10) << 0x12 |
                           0xa000);
        *param_2 = (ulong)((uVar2 & 0x3f) * 0x20000 * *(int *)(this + 0x41c) *
                          *(int *)(this + 0x430));
        if (4 < _gMccDebug) {
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "DSID group %d(offset:0x%x) quota is 0x%llx\n");
          if (DAT_fffffe000c445029 != '\0') {
            func_0xfffffe000bb86ffc("%s:%d: DSID group %d(offset:0x%x) quota is 0x%llx\n\n");
          }
        }
        uVar5 = 0;
      }
      else {
        uVar5 = 0xe00002c2;
        if ((_gMccDebug != 0) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "Error in arguments to getAllDSIDQuota\n"), DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc("%s:%d: Error in arguments to getAllDSIDQuota\n\n");
        }
      }
      return uVar5;
    }
  }
  auVar6 = getDSIDGroupQuota((uint)this,puVar4);
  plVar3 = auVar6._0_8_;
  uVar2 = *(uint *)(plVar3 + 0x87);
  if (uVar2 == 0) {
    auVar6 = getDSIDGroupQuotaUseCount(auVar6._0_4_,auVar6._8_8_);
  }
  else if ((int)plVar3[0x84] != 0) {
    if ((auVar6._8_4_ < 0x21) && (param_2 != (ulonglong *)0x0)) {
      uVar2 = (uVar2 & 0xaaaaaaaa) >> 1 | (uVar2 & 0x55555555) << 1;
      uVar2 = (uVar2 & 0xcccccccc) >> 2 | (uVar2 & 0x33333333) << 2;
      uVar2 = (uVar2 & 0xf0f0f0f0) >> 4 | (uVar2 & 0xf0f0f0f) << 4;
      uVar2 = (uVar2 & 0xff00ff00) >> 8 | (uVar2 & 0xff00ff) << 8;
      uVar2 = (**(code **)(*plVar3 + 0xa90))
                        (plVar3,plVar3 + 0x9c,LZCOUNT(uVar2 >> 0x10 | uVar2 << 0x10),
                         auVar6._8_4_ << 2 | 0x10a400);
      *param_2 = (ulong)((uVar2 & 0x3ffff) * 0x80 * (int)plVar3[0x86]);
      if (4 < _gMccDebug) {
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "DSID group %d(offset:0x%x) quota use count is 0x%llx\n");
        if (DAT_fffffe000c445029 != '\0') {
          func_0xfffffe000bb86ffc("%s:%d: DSID group %d(offset:0x%x) quota use count is 0x%llx\n\n")
          ;
        }
      }
      uVar5 = 0;
    }
    else {
      uVar5 = 0xe00002c2;
      if ((_gMccDebug != 0) &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "Error in arguments to getDSIDGroupQuotaUseCount\n"),
         DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: Error in arguments to getDSIDGroupQuotaUseCount\n\n");
      }
    }
    return uVar5;
  }
                    /* WARNING: Subroutine does not return */
  getDSIDGroupQuotaUseCount(auVar6._0_4_,auVar6._8_8_);
}



// ==== [TEST/DEBUG] getDSIDGroupQuotaUseCount @ 0xfffffe0009809d3c ====
// Size: 388 bytes

/* MemCacheCIP::getDSIDGroupQuotaUseCount(unsigned int, unsigned long long*) */

undefined8 __thiscall
MemCacheCIP::getDSIDGroupQuotaUseCount(MemCacheCIP *this,uint param_1,ulonglong *param_2)

{
  uint uVar1;
  ulonglong *puVar2;
  undefined8 uVar3;
  undefined1 auVar4 [16];
  
  puVar2 = (ulonglong *)(ulong)param_1;
  uVar1 = *(uint *)(this + 0x438);
  if (uVar1 == 0) {
    auVar4 = getDSIDGroupQuotaUseCount((uint)this,puVar2);
    puVar2 = auVar4._8_8_;
    this = auVar4._0_8_;
  }
  else if (*(int *)(this + 0x420) != 0) {
    if ((param_1 < 0x21) && (param_2 != (ulonglong *)0x0)) {
      uVar1 = (uVar1 & 0xaaaaaaaa) >> 1 | (uVar1 & 0x55555555) << 1;
      uVar1 = (uVar1 & 0xcccccccc) >> 2 | (uVar1 & 0x33333333) << 2;
      uVar1 = (uVar1 & 0xf0f0f0f0) >> 4 | (uVar1 & 0xf0f0f0f) << 4;
      uVar1 = (uVar1 & 0xff00ff00) >> 8 | (uVar1 & 0xff00ff) << 8;
      uVar1 = (**(code **)(*(long *)this + 0xa90))
                        (this,this + 0x4e0,LZCOUNT(uVar1 >> 0x10 | uVar1 << 0x10),
                         param_1 << 2 | 0x10a400);
      *param_2 = (ulong)((uVar1 & 0x3ffff) * 0x80 * *(int *)(this + 0x430));
      if (4 < _gMccDebug) {
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "DSID group %d(offset:0x%x) quota use count is 0x%llx\n");
        if (DAT_fffffe000c445029 != '\0') {
          func_0xfffffe000bb86ffc("%s:%d: DSID group %d(offset:0x%x) quota use count is 0x%llx\n\n")
          ;
        }
      }
      uVar3 = 0;
    }
    else {
      uVar3 = 0xe00002c2;
      if ((_gMccDebug != 0) &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "Error in arguments to getDSIDGroupQuotaUseCount\n"),
         DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: Error in arguments to getDSIDGroupQuotaUseCount\n\n");
      }
    }
    return uVar3;
  }
                    /* WARNING: Subroutine does not return */
  getDSIDGroupQuotaUseCount((uint)this,puVar2);
}



// ==== [TEST/DEBUG] getAllDSIDQuota @ 0xfffffe0009809ec0 ====
// Size: 376 bytes

/* MemCacheCIP::getAllDSIDQuota(unsigned int*, unsigned long long*) */

undefined8 __thiscall
MemCacheCIP::getAllDSIDQuota(MemCacheCIP *this,uint *param_1,ulonglong *param_2)

{
  undefined8 uVar1;
  char *pcVar2;
  ulong uVar3;
  
  if (((param_1 == (uint *)0x0) || (param_2 == (ulonglong *)0x0)) || (*param_1 == 0)) {
    uVar1 = 0xe00002c2;
    if ((_gMccDebug != '\0') &&
       (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Unexpected arguments\n"),
       DAT_fffffe000c445029 != '\0')) {
      pcVar2 = "%s:%d: Unexpected arguments\n\n";
LAB_fffffe0009809fb4:
      func_0xfffffe000bb86ffc(pcVar2);
    }
  }
  else {
    if (0x20 < *param_1) {
      *param_1 = 0x20;
    }
    uVar3 = 0;
    do {
      uVar1 = (**(code **)(*(long *)this + 0x8d0))(this,uVar3,param_2);
      if ((int)uVar1 != 0) {
        if (_gMccDebug == '\0') {
          return uVar1;
        }
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "Failed to get quota for group %d. rc:0x%x\n");
        if (DAT_fffffe000c445029 == '\0') {
          return uVar1;
        }
        pcVar2 = "%s:%d: Failed to get quota for group %d. rc:0x%x\n\n";
        goto LAB_fffffe0009809fb4;
      }
      uVar3 = uVar3 + 1;
      param_2 = param_2 + 1;
    } while (uVar3 < *param_1);
    uVar1 = 0;
  }
  return uVar1;
}



// ==== [TEST/DEBUG] getDSIDQuotaUseCount @ 0xfffffe000980a038 ====
// Size: 372 bytes

/* MemCacheCIP::getDSIDQuotaUseCount(unsigned int, unsigned long long*) */

undefined8 __thiscall
MemCacheCIP::getDSIDQuotaUseCount(MemCacheCIP *this,uint param_1,ulonglong *param_2)

{
  uint uVar1;
  undefined8 uVar2;
  
  uVar1 = *(uint *)(this + 0x438);
  if (uVar1 != 0) {
    if ((param_1 < 0xc0) && (param_2 != (ulonglong *)0x0)) {
      uVar1 = (uVar1 & 0xaaaaaaaa) >> 1 | (uVar1 & 0x55555555) << 1;
      uVar1 = (uVar1 & 0xcccccccc) >> 2 | (uVar1 & 0x33333333) << 2;
      uVar1 = (uVar1 & 0xf0f0f0f0) >> 4 | (uVar1 & 0xf0f0f0f) << 4;
      uVar1 = (uVar1 & 0xff00ff00) >> 8 | (uVar1 & 0xff00ff) << 8;
      uVar1 = (**(code **)(*(long *)this + 0xa90))
                        (this,this + 0x4e0,LZCOUNT(uVar1 >> 0x10 | uVar1 << 0x10),
                         param_1 << 2 | 0x10c000);
      *param_2 = (ulong)*(uint *)(this + 0x430) * (ulong)((uVar1 & 0x3ffff) << 7);
      if (4 < _gMccDebug) {
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "Quota usage for DSID group %d(offset:0x%x) is 0x%llx\n");
        if (DAT_fffffe000c445029 != '\0') {
          func_0xfffffe000bb86ffc("%s:%d: Quota usage for DSID group %d(offset:0x%x) is 0x%llx\n\n")
          ;
        }
      }
      uVar2 = 0;
    }
    else {
      uVar2 = 0xe00002c2;
      if ((_gMccDebug != 0) &&
         (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Unexpected arguments\n"),
         DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: Unexpected arguments\n\n");
      }
    }
    return uVar2;
  }
                    /* WARNING: Subroutine does not return */
  getDSIDQuotaUseCount((uint)this,(ulonglong *)(ulong)param_1);
}



// ==== [TEST/DEBUG] getAllDSIDQuotaUseCount @ 0xfffffe000980a1ac ====
// Size: 372 bytes

/* MemCacheCIP::getAllDSIDQuotaUseCount(unsigned int*, unsigned long long*) */

undefined8 __thiscall
MemCacheCIP::getAllDSIDQuotaUseCount(MemCacheCIP *this,uint *param_1,ulonglong *param_2)

{
  undefined8 uVar1;
  char *pcVar2;
  ulong uVar3;
  
  if (((param_1 == (uint *)0x0) || (param_2 == (ulonglong *)0x0)) || (*param_1 == 0)) {
    uVar1 = 0xe00002c2;
    if ((_gMccDebug != '\0') &&
       (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Unexpected arguments\n"),
       DAT_fffffe000c445029 != '\0')) {
      pcVar2 = "%s:%d: Unexpected arguments\n\n";
LAB_fffffe000980a2a0:
      func_0xfffffe000bb86ffc(pcVar2);
    }
  }
  else {
    if (0xc0 < *param_1) {
      *param_1 = 0xc0;
    }
    uVar3 = 0;
    do {
      uVar1 = (**(code **)(*(long *)this + 0x8d8))(this,uVar3,param_2);
      if ((int)uVar1 != 0) {
        if (_gMccDebug == '\0') {
          return uVar1;
        }
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "Failed to usage count for DSID group %d\n");
        if (DAT_fffffe000c445029 == '\0') {
          return uVar1;
        }
        pcVar2 = "%s:%d: Failed to usage count for DSID group %d\n\n";
        goto LAB_fffffe000980a2a0;
      }
      uVar3 = uVar3 + 1;
      param_2 = param_2 + 1;
    } while (uVar3 < *param_1);
    uVar1 = 0;
  }
  return uVar1;
}



// ==== [TEST/DEBUG] setPersistenceLevel @ 0xfffffe000980a320 ====
// Size: 816 bytes

/* MemCacheCIP::setPersistenceLevel(unsigned int, unsigned int, MCPersistence) */

undefined8 __thiscall
MemCacheCIP::setPersistenceLevel(MemCacheCIP *this,uint param_1,uint param_2,int param_4)

{
  int iVar1;
  char *pcVar2;
  uint uVar3;
  undefined4 uVar4;
  undefined *local_a0;
  undefined8 local_98;
  code *local_90;
  undefined *local_88;
  MemCacheCIP *pMStack_80;
  int local_78;
  undefined4 uStack_74;
  
  if (param_2 < param_1) {
    if (_gMccDebug == 0) {
      return 0xe00002c2;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
               "StaringDSIDGroup(%d) is greater than EndingDSIDGroup(%d)\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0xe00002c2;
    }
    pcVar2 = "%s:%d: StaringDSIDGroup(%d) is greater than EndingDSIDGroup(%d)\n\n";
  }
  else {
    if (param_2 < 0x20) {
      if (param_4 == 4) {
        uVar4 = 0;
      }
      else {
        if (param_4 != 5) {
          if (_gMccDebug == 0) {
            return 0xe00002c2;
          }
          func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "Invalid persistence value %d. Only \'Replaceable\' and \'NonReplaceable\' are supported\n"
                    );
          if (DAT_fffffe000c445029 == '\0') {
            return 0xe00002c2;
          }
          pcVar2 = 
          "%s:%d: Invalid persistence value %d. Only \'Replaceable\' and \'NonReplaceable\' are supported\n\n"
          ;
          goto LAB_fffffe000980a624;
        }
        uVar4 = 1;
      }
      iVar1 = param_1 * 4 + 0x109ffc;
      uVar3 = param_1;
      do {
        if ((4 < _gMccDebug) &&
           (func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                       "Setting persistence level of DSID Group %d(Offset:0x%x) to %d\n"),
           DAT_fffffe000c445029 != '\0')) {
          func_0xfffffe000bb86ffc
                    ("%s:%d: Setting persistence level of DSID Group %d(Offset:0x%x) to %d\n\n");
        }
        local_a0 = PTR_DAT_fffffe00081414b0;
        local_98 = 0x40000000;
        local_90 = ____ZN11MemCacheCIP19setPersistenceLevelEjj13MCPersistence_block_invoke;
        local_88 = &__block_descriptor_tmp_144;
        pMStack_80 = this;
        local_78 = iVar1;
        uStack_74 = uVar4;
        (**(code **)(*(long *)this + 0x9b0))(this,&local_a0);
        uVar3 = uVar3 + 1;
        iVar1 = iVar1 + 4;
      } while (param_2 + 1 != uVar3);
      if ((*(uint *)PTR_DAT_fffffe0008141568 & 0xfffffff7) != 0) {
        func_0xfffffe000b946590(0x61d0008,param_1,param_2,uVar4,0,0);
      }
      return 0;
    }
    if (_gMccDebug == 0) {
      return 0xe00002c2;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"EndingDSIDGroup value %d are invalid\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0xe00002c2;
    }
    pcVar2 = "%s:%d: EndingDSIDGroup value %d are invalid\n\n";
  }
LAB_fffffe000980a624:
  func_0xfffffe000bb86ffc(pcVar2);
  return 0xe00002c2;
}



// ==== [TEST/DEBUG] setDSIDGroupQuota @ 0xfffffe000980a69c ====
// Size: 548 bytes

/* MemCacheCIP::setDSIDGroupQuota(unsigned int, unsigned long long) */

undefined8 __thiscall
MemCacheCIP::setDSIDGroupQuota(MemCacheCIP *this,uint param_1,ulonglong param_2)

{
  uint uVar1;
  ulong uVar2;
  ulong uVar3;
  undefined8 uVar4;
  undefined *local_70;
  undefined8 local_68;
  code *local_60;
  undefined *local_58;
  MemCacheCIP *pMStack_50;
  uint local_48;
  uint uStack_44;
  
  if (param_1 < 0x20) {
    uVar2 = (ulong)(uint)(*(int *)(this + 0x430) * *(int *)(this + 0x41c));
    uVar3 = (ulong)(uint)(*(int *)(this + 0x418) * *(int *)(this + 0x430));
    if (uVar3 <= param_2) {
      param_2 = uVar3;
    }
    uVar1 = param_1 << 2 | 0x10a000;
    uVar3 = 0;
    if (uVar2 != 0) {
      uVar3 = ((uVar2 + param_2) - 1) / uVar2;
    }
    if ((_gMccDebug & 0xfc) != 0) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "Setting quota for DSID group %d(offset:0x%x) to 0x%llx\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: Setting quota for DSID group %d(offset:0x%x) to 0x%llx\n\n")
        ;
      }
    }
    local_70 = PTR_DAT_fffffe00081414b0;
    local_68 = 0x40000000;
    local_60 = ____ZN11MemCacheCIP17setDSIDGroupQuotaEjy_block_invoke;
    local_58 = &__block_descriptor_tmp_147;
    pMStack_50 = this;
    local_48 = uVar1;
    uStack_44 = (uint)(uVar3 + 0x1ffff >> 0x11) & 0x3f;
    (**(code **)(*(long *)this + 0x9b0))(this,&local_70);
    if ((*(uint *)PTR_DAT_fffffe0008141568 & 0xfffffff7) != 0) {
      func_0xfffffe000b946590(0x61d0004,param_1,uVar1,uVar3 + 0x1ffff >> 0x11,0,0);
    }
    uVar4 = 0;
  }
  else {
    uVar4 = 0xe00002c2;
    if (_gMccDebug != 0) {
      func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Invalid DSID group %d\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: Invalid DSID group %d\n\n");
      }
    }
  }
  return uVar4;
}



// ==== [TEST/DEBUG] deprioritizeDSID @ 0xfffffe000980a908 ====
// Size: 644 bytes

/* MemCacheCIP::deprioritizeDSID(unsigned int) */

undefined8 __thiscall MemCacheCIP::deprioritizeDSID(MemCacheCIP *this,uint param_1)

{
  uint *puVar1;
  undefined8 uVar2;
  undefined *local_70;
  undefined8 local_68;
  code *local_60;
  undefined *local_58;
  MemCacheCIP *pMStack_50;
  int local_48;
  undefined4 uStack_44;
  
  if (param_1 - 0xc0 < 0xffffff41) {
    uVar2 = 0xe00002c2;
    if (_gMccDebug != 0) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "De-prioritize request on dsid %u is invalid");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: De-prioritize request on dsid %u is invalid\n");
      }
    }
  }
  else {
    if ((*(int *)(this + 0x430) == 1) || (*(long *)(this + 0x4c8) == 0)) {
      local_48 = param_1 * 4 + 0x113ffc;
      local_70 = PTR_DAT_fffffe00081414b0;
      local_68 = 0x40000000;
      local_60 = ____ZN11MemCacheCIP16deprioritizeDSIDEj_block_invoke;
      local_58 = &__block_descriptor_tmp_149;
      uStack_44 = 2;
      pMStack_50 = this;
      (**(code **)(*(long *)this + 0x9b0))(this,&local_70);
    }
    else {
      puVar1 = (uint *)(*(long *)(this + 0x4c8) + ((ulong)(param_1 << 2) | 0x400));
      if (((*puVar1 & 0xd00) != 0) && (_gMccDebug != 0)) {
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "Previous deprioritize request on dsid %d failed. status:0x%x\n");
        if (DAT_fffffe000c445029 != '\0') {
          func_0xfffffe000bb86ffc
                    ("%s:%d: Previous deprioritize request on dsid %d failed. status:0x%x\n\n");
        }
      }
      *puVar1 = 0xf0d;
    }
    if ((*(uint *)PTR_DAT_fffffe0008141568 & 0xfffffff7) != 0) {
      func_0xfffffe000b946590(0x61d000c,param_1,0,0,0,0);
    }
    if (2 < _gMccDebug) {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "Deprioritize on dsid %u. Offset(0x%x) <-- Value(0x%x)");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: Deprioritize on dsid %u. Offset(0x%x) <-- Value(0x%x)\n");
      }
    }
    uVar2 = 0;
  }
  return uVar2;
}



// ==== [TEST/DEBUG] updateQuota @ 0xfffffe000980abd4 ====
// Size: 292 bytes

/* MemCacheCIP::updateQuota(MCDataStream*, unsigned int, bool) */

undefined8 MemCacheCIP::updateQuota(MCDataStream *param_1,uint param_2,bool param_3)

{
  uint uVar1;
  long *plVar2;
  long lVar3;
  undefined8 uVar4;
  
  if (param_2 == 0) {
    uVar4 = 0xe00002c2;
    if ((_gMccDebug != '\0') &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Unexpected data stream argument\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Unexpected data stream argument\n\n");
    }
  }
  else {
    plVar2 = (long *)AppleMemCacheControllerV2::getPolicyMgr((AppleMemCacheControllerV2 *)param_1);
    lVar3 = (**(code **)(*plVar2 + 0x78))(plVar2,param_2);
    uVar1 = *(uint *)(lVar3 + 0xc);
    if (uVar1 <= *(uint *)(lVar3 + 0x10)) {
      do {
        (**(code **)(*(long *)param_1 + 0x8b8))(param_1,uVar1,param_3);
        uVar1 = uVar1 + 1;
      } while (uVar1 <= *(uint *)(lVar3 + 0x10));
    }
    uVar4 = 0;
  }
  return uVar4;
}



// ==== [TEST/DEBUG] getDataCollectionHeaderSize @ 0xfffffe000980b6e8 ====
// Size: 12 bytes

/* AppleMemCacheControllerV2::getDataCollectionHeaderSize() */

undefined8 AppleMemCacheControllerV2::getDataCollectionHeaderSize(void)

{
  return 0;
}



// ==== [TEST/DEBUG] getDataCollectionHeader @ 0xfffffe000980b6f4 ====
// Size: 16 bytes

/* AppleMemCacheControllerV2::getDataCollectionHeader(char*, unsigned int*) */

undefined8 AppleMemCacheControllerV2::getDataCollectionHeader(char *param_1,uint *param_2)

{
  return 0xe00002c7;
}



// ==== [TEST/DEBUG] initDsidProfileConfig @ 0xfffffe000980b9ac ====
// Size: 684 bytes

/* MemCacheCIP::initDsidProfileConfig() */

void __thiscall MemCacheCIP::initDsidProfileConfig(MemCacheCIP *this)

{
  uint uVar1;
  code *pcVar2;
  long *plVar3;
  undefined8 uVar4;
  MemCacheCIP *this_00;
  ulong uVar5;
  long lVar6;
  uint uVar7;
  undefined4 uVar8;
  int iVar9;
  int *piVar10;
  ulong unaff_x30;
  
  uVar1 = *(int *)(this + 0x430) * *(int *)(this + 0x41c);
  plVar3 = (long *)func_0xfffffe000bb8f038("IODeviceTree:/arm-io/pmp/iop-pmp-nub",0,0,0,0);
  if (plVar3 != (long *)0x0) {
    uVar4 = (**(code **)(*plVar3 + 0x2d8))(plVar3,"mc-dsid-ptd-config");
    this_00 = (MemCacheCIP *)func_0xfffffe000bb10a08(uVar4,*(undefined8 *)PTR_DAT_fffffe00081414d8);
    if (this_00 == (MemCacheCIP *)0x0) goto LAB_fffffe000980bb04;
    uVar5 = (**(code **)(*(long *)this_00 + 0x160))();
    uVar7 = (uint)(uVar5 >> 3) & 0x1fffffff;
    *(uint *)(this + 0x4d8) = uVar7;
    if (uVar1 < uVar7) {
LAB_fffffe000980bc3c:
      initDsidProfileConfig(this_00);
    }
    else {
      uVar1 = (uint)uVar5 & 0xfffffff8;
      lVar6 = func_0xfffffe000bb86a70(uVar1);
      *(long *)(this + 0x4d0) = lVar6;
      if (lVar6 != 0) {
        uVar4 = (**(code **)(*(long *)this_00 + 0x198))(this_00);
        uVar7 = (**(code **)(*(long *)this_00 + 0x160))(this_00);
        if (uVar1 < uVar7) goto LAB_fffffe000980bc54;
        func_0xfffffe000b380bf0(lVar6,uVar4,uVar7);
        goto LAB_fffffe000980bb74;
      }
    }
    initDsidProfileConfig(this + 0x4d8);
LAB_fffffe000980bc54:
                    /* WARNING: Does not return */
    pcVar2 = (code *)SoftwareBreakpoint(0xbffe,0xfffffe000980bc58);
    (*pcVar2)();
  }
LAB_fffffe000980bb04:
  if ((uVar1 & 0x7ffffff0) == 0) {
    if (uVar1 == 4) {
      this_00 = (MemCacheCIP *)0x3;
      uVar8 = 4;
      uVar4 = 0x20;
      goto LAB_fffffe000980bb30;
    }
    if ((_gMccDebug != '\0') &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "DSID Profile counters are not enabled for this config"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: DSID Profile counters are not enabled for this config\n");
    }
  }
  else {
    this_00 = (MemCacheCIP *)0x0;
    uVar8 = 0x10;
    uVar4 = 0x80;
LAB_fffffe000980bb30:
    *(undefined4 *)(this + 0x4d8) = uVar8;
    lVar6 = func_0xfffffe000bb86a70(uVar4);
    *(long *)(this + 0x4d0) = lVar6;
    if (lVar6 == 0) {
      initDsidProfileConfig(this + 0x4d8);
      goto LAB_fffffe000980bc3c;
    }
    uVar1 = *(uint *)(this + 0x4d8);
    uVar5 = (ulong)uVar1;
    if (uVar1 != 0) {
      iVar9 = 0;
      piVar10 = (int *)(lVar6 + 4);
      do {
        piVar10[-1] = iVar9;
        *piVar10 = (int)this_00;
        piVar10 = piVar10 + 2;
        iVar9 = iVar9 + (int)this_00 * 2 + 2;
        uVar5 = uVar5 - 1;
      } while (uVar5 != 0);
    }
  }
  if (plVar3 == (long *)0x0) {
    return;
  }
LAB_fffffe000980bb74:
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar2 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980bbb4);
    (*pcVar2)();
  }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980bbbc. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  (**(code **)(*plVar3 + 0x28))(plVar3,(undefined8 *)(*plVar3 + 0x28));
  return;
}



// ==== [TEST/DEBUG] enableDsidProfileCounters @ 0xfffffe000980bc58 ====
// Size: 312 bytes

/* MemCacheCIP::enableDsidProfileCounters() */

void __thiscall MemCacheCIP::enableDsidProfileCounters(MemCacheCIP *this)

{
  undefined *local_70;
  undefined8 local_68;
  code *local_60;
  undefined *local_58;
  undefined8 *local_50;
  MemCacheCIP *pMStack_48;
  undefined8 local_40;
  undefined8 *puStack_38;
  undefined8 local_30;
  undefined1 local_28;
  
  puStack_38 = &local_40;
  local_40 = 0;
  local_30 = 0x2000000000;
  local_28 = 0;
  if (*(int *)(this + 0x458) != 0) {
    if (*(int *)(this + 0x4d8) == 0) {
      if ((_gMccDebug != '\0') &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "DSID Profile counters are not enabled for this config"),
         DAT_fffffe000c445029 != '\0')) {
        func_0xfffffe000bb86ffc("%s:%d: DSID Profile counters are not enabled for this config\n");
      }
    }
    else {
      local_70 = PTR_DAT_fffffe00081414b0;
      local_68 = 0x42000000;
      local_60 = ____ZN11MemCacheCIP25enableDsidProfileCountersEv_block_invoke;
      local_50 = &local_40;
      local_58 = &___block_descriptor_tmp;
      pMStack_48 = this;
      (**(code **)(*(long *)this + 0x9b8))(this,&local_70);
    }
  }
  func_0xfffffe000bb6c130(&local_40,8);
  return;
}



// ==== [TEST/DEBUG] ____ZN11MemCacheCIP25enableDsidProfileCountersEv_block_invoke @ 0xfffffe000980bd90 ====
// Size: 808 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe000980bf40) */

void ____ZN11MemCacheCIP25enableDsidProfileCountersEv_block_invoke
               (long param_1,undefined8 param_2,int param_3)

{
  uint *puVar1;
  uint uVar2;
  uint uVar3;
  uint uVar4;
  long lVar5;
  long *plVar6;
  undefined8 uVar7;
  
  plVar6 = *(long **)(param_1 + 0x28);
  uVar4 = param_3 + *(int *)((long)plVar6 + 0x41c) * (int)param_2;
  if (uVar4 < *(uint *)(plVar6 + 0x9b)) {
    lVar5 = (ulong)uVar4 * 8;
    puVar1 = (uint *)(plVar6[0x9a] + (long)(int)lVar5);
    if (lVar5 != (int)lVar5) {
      puVar1 = (uint *)(plVar6[0x9a] + lVar5 & 0xffffffffffffU | 0x2bad000000000000);
    }
    uVar4 = *puVar1;
    uVar2 = puVar1[1];
    uVar3 = param_3 * 0x40000;
    if ((*(byte *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18) & 1) == 0) {
      (**(code **)(*plVar6 + 0xab8))(plVar6,plVar6 + 0x9c,param_2,uVar3 + 0x2a010,0x10000000);
    }
    if (((_gMccDebug & 0xfc) != 0) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "AMCC %d vDSID Profile counter(offset: 0x%x) sampling interval set to 0x%x\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc
                (
                "%s:%d: AMCC %d vDSID Profile counter(offset: 0x%x) sampling interval set to 0x%x\n\n"
                );
    }
    (**(code **)(*plVar6 + 0xa98))(plVar6,plVar6 + 0x9c,param_2,uVar3 + 0x2e000,0x100);
    (**(code **)(*plVar6 + 0xab8))
              (*plVar6 + 0xab8,plVar6,plVar6 + 0x9c,param_2,uVar3 + 0x2a008,
               uVar4 & 0x1f | (uVar2 & 7) << 8);
    if (((_gMccDebug & 0xfc) != 0) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "AMCC %d Plane %d vDSID Profile counter(offset: 0x%x) set to 0x%llx\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc
                ("%s:%d: AMCC %d Plane %d vDSID Profile counter(offset: 0x%x) set to 0x%llx\n\n");
    }
    lVar5 = *(long *)(*(long *)(param_1 + 0x20) + 8);
    uVar7 = 1;
    if ((*(byte *)(lVar5 + 0x18) & 1) == 0) {
      *(undefined1 *)(lVar5 + 0x18) = 1;
      uVar7 = 0x11;
    }
    (**(code **)(*plVar6 + 0xab8))(plVar6,plVar6 + 0x9c,param_2,uVar3 | 0x2a000,uVar7);
    if (((_gMccDebug & 0xfc) != 0) &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "AMCC %d Plane %d vDSID Profile counter Enable(offset: 0x%x) set to 0x%llx\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc
                (
                "%s:%d: AMCC %d Plane %d vDSID Profile counter Enable(offset: 0x%x) set to 0x%llx\n\n"
                );
    }
  }
  return;
}



// ==== [TEST/DEBUG] setDcsCntrCtrlParameters @ 0xfffffe000980c25c ====
// Size: 428 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe000980c4b8) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c924) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c850) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c8cc) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c5f0) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c65c) */
/* MemCacheCIP::setDcsCntrCtrlParameters(MemCacheCIP::AMCCCounterConfig*) */

void MemCacheCIP::setDcsCntrCtrlParameters(AMCCCounterConfig *param_1)

{
  long *plVar1;
  uint uVar2;
  undefined4 uVar3;
  undefined8 *puVar4;
  uint uVar5;
  unkbyte9 Var6;
  undefined *puVar7;
  uint uVar8;
  long *plVar9;
  bool extraout_w1;
  byte *in_x1;
  undefined1 uVar11;
  ulong in_x2;
  ulong in_x3;
  long lVar12;
  int iVar13;
  int iVar14;
  ulong uVar15;
  ulong uVar16;
  MemCacheCIP *pMVar17;
  MemCacheCIP *this;
  undefined1 auVar18 [16];
  undefined1 auVar19 [12];
  AMCCCounterConfig *pAVar10;
  
  iVar13 = *(int *)(in_x1 + 4);
  if (iVar13 < 5) {
    if (iVar13 == 3) {
      *in_x1 = *in_x1 & 0xfb | 2;
      *(int *)(in_x1 + 0x58) = *(int *)(param_1 + 0x424) << 5;
      in_x1[100] = 6;
      in_x1[0x65] = 0;
      in_x1[0x66] = 0;
      in_x1[0x67] = 0;
      iVar13 = *(int *)(in_x1 + 0x18);
      uVar8 = *(uint *)(in_x1 + 0x1c);
      *(int *)(in_x1 + 0x20) = iVar13 * 0x200000 + 0x400584;
      *(long *)(in_x1 + 0x28) = (long)(1 << (ulong)(uVar8 & 0x1f));
      *(int *)(in_x1 + 0x34) = iVar13 * 0x200000 + 0x400580;
LAB_fffffe000980c3e4:
      *(ulong *)(in_x1 + 0x50) =
           CONCAT44(iVar13 * 0x200000 + uVar8 * 8 + 0x404000,
                    iVar13 * 0x200000 + uVar8 * 0x18 + 0x400590);
      return;
    }
    if (iVar13 == 4) {
      *in_x1 = *in_x1 & 0xf9 | 4;
      in_x1[100] = 6;
      in_x1[0x65] = 0;
      in_x1[0x66] = 0;
      in_x1[0x67] = 0;
      iVar13 = *(int *)(in_x1 + 0x18);
      uVar8 = *(uint *)(in_x1 + 0x1c);
      *(int *)(in_x1 + 0x20) = iVar13 * 0x200000 + 0x400584;
      in_x1[0x58] = 1;
      in_x1[0x59] = 0;
      in_x1[0x5a] = 0;
      in_x1[0x5b] = 0;
      *(long *)(in_x1 + 0x28) = (long)(1 << (ulong)(uVar8 & 0x1f));
      *(int *)(in_x1 + 0x34) = iVar13 * 0x200000 + 0x400580;
      goto LAB_fffffe000980c3e4;
    }
  }
  else {
    if (iVar13 == 5) {
      *in_x1 = *in_x1 & 0xf9 | 4;
      in_x1[0x58] = 1;
      in_x1[0x59] = 0;
      in_x1[0x5a] = 0;
      in_x1[0x5b] = 0;
      in_x1[100] = 1;
      in_x1[0x65] = 0;
      in_x1[0x66] = 0;
      in_x1[0x67] = 0;
      iVar13 = *(int *)(in_x1 + 0x18);
      iVar14 = *(int *)(in_x1 + 0x1c);
      uVar8 = iVar13 * 0x200000 + 0x400588;
      *(uint *)(in_x1 + 0x40) = uVar8 | 4;
LAB_fffffe000980c36c:
      *(uint *)(in_x1 + 0x50) = uVar8;
      *(int *)(in_x1 + 0x54) = iVar13 * 0x200000 + iVar14 * 8 + 0x404050;
      return;
    }
    if ((iVar13 == 6) || (iVar13 == 7)) {
      *in_x1 = *in_x1 & 0xf9 | 4;
      in_x1[0x58] = 1;
      in_x1[0x59] = 0;
      in_x1[0x5a] = 0;
      in_x1[0x5b] = 0;
      in_x1[100] = 1;
      in_x1[0x65] = 0;
      in_x1[0x66] = 0;
      in_x1[0x67] = 0;
      iVar13 = *(int *)(in_x1 + 0x18);
      iVar14 = *(int *)(in_x1 + 0x1c);
      *(int *)(in_x1 + 0x40) = *(int *)(in_x1 + 0x4c) + iVar13 * 0x200000 + 0x400000;
      uVar8 = iVar13 * 0x200000 + 0x400588;
      goto LAB_fffffe000980c36c;
    }
  }
  auVar18 = setDcsCntrCtrlParameters((AMCCCounterConfig *)(in_x1 + 4));
  pAVar10 = auVar18._8_8_;
  plVar9 = auVar18._0_8_;
  auVar18._8_8_ = pAVar10;
  auVar18._0_8_ = pAVar10 + 4;
  Var6 = auVar18._0_9_;
  iVar13 = *(int *)(pAVar10 + 4);
  iVar14 = (int)in_x2;
  if (iVar13 - 5U < 3) {
    (**(code **)(*plVar9 + 0xaa8))
              (plVar9,plVar9 + 0x9c,*(undefined4 *)(pAVar10 + 0x14),*(undefined4 *)(pAVar10 + 0x40),
               *(undefined4 *)(pAVar10 + 0x44),*(undefined4 *)(pAVar10 + 0x48));
    (**(code **)(*plVar9 + 0xaa8))
              (*plVar9 + 0xaa8,plVar9,plVar9 + 0x9c,*(undefined4 *)(pAVar10 + 0x14),
               *(undefined4 *)(pAVar10 + 0x50),*(undefined4 *)(pAVar10 + 0x30),
               *(undefined4 *)(pAVar10 + 0x30));
    iVar13 = 10;
    do {
      func_0xfffffe000bb86fe4(2);
      in_x2 = (ulong)*(uint *)(pAVar10 + 0x14);
      in_x3 = (ulong)*(uint *)(pAVar10 + 0x50);
      uVar8 = (**(code **)(*plVar9 + 0xa90))(plVar9,plVar9 + 0x9c);
      iVar13 = iVar13 + -1;
      if (iVar13 == 0) {
        if ((*(uint *)(pAVar10 + 0x30) & uVar8) != 0) {
          auVar18 = enableDcsCntr(pAVar10,extraout_w1);
          Var6 = auVar18._0_9_;
          goto LAB_fffffe000980c674;
        }
        break;
      }
    } while ((*(uint *)(pAVar10 + 0x30) & uVar8) != 0);
    uVar5 = *(uint *)(pAVar10 + 0x28);
    uVar2 = uVar5 ^ 0xffffffff;
    if (iVar14 == 0) {
      uVar5 = 0;
    }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c5fc. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    (**(code **)(*plVar9 + 0xa98))
              (plVar9,plVar9 + 0x9c,*(undefined4 *)(pAVar10 + 0x14),*(undefined4 *)(pAVar10 + 0x50),
               uVar5 | uVar8 & uVar2,(undefined8 *)(*plVar9 + 0xa98));
    return;
  }
  if (iVar13 - 3U < 2) {
    if ((iVar14 != 0) && (*(int *)(pAVar10 + 0x34) != -1)) {
      (**(code **)(*plVar9 + 0xaa8))
                (plVar9,plVar9 + 0x9c,*(undefined4 *)(pAVar10 + 0x14),*(int *)(pAVar10 + 0x34),
                 *(undefined4 *)(pAVar10 + 0x38),*(undefined4 *)(pAVar10 + 0x38));
    }
    uVar3 = *(undefined4 *)(pAVar10 + 0x28);
    if (iVar14 == 0) {
      uVar3 = 0;
    }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c668. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    (**(code **)(*plVar9 + 0xaa8))
              (plVar9,plVar9 + 0x9c,*(undefined4 *)(pAVar10 + 0x14),*(undefined4 *)(pAVar10 + 0x20),
               *(undefined4 *)(pAVar10 + 0x28),uVar3,(undefined8 *)(*plVar9 + 0xaa8));
    return;
  }
LAB_fffffe000980c674:
  auVar18 = enableDcsCntr((AMCCCounterConfig *)Var6,SUB91((unkuint9)Var6 >> 0x40,0));
  lVar12 = auVar18._8_8_;
  plVar9 = auVar18._0_8_;
  if (*(int *)(lVar12 + 4) - 3U < 2) {
    iVar13 = 0;
    uVar15 = 0;
    do {
      if (*(uint *)(lVar12 + 100) <= uVar15) {
        return;
      }
      (**(code **)(*plVar9 + 0xa98))
                (plVar9,plVar9 + 0x9c,*(undefined4 *)(lVar12 + 0x14),
                 iVar13 + *(int *)(lVar12 + 0x50),*(undefined8 *)(lVar12 + 0x68 + uVar15 * 8));
      uVar15 = uVar15 + 1;
      iVar13 = iVar13 + 4;
    } while (uVar15 != 6);
    return;
  }
  auVar18 = writeDcsCntrCtrl((AMCCCounterConfig *)(lVar12 + 4));
  plVar9 = auVar18._0_8_;
  lVar12 = (in_x2 & 0xffffffff) * 0xc0;
  uVar15 = auVar18._8_8_ + (long)(int)lVar12;
  if (lVar12 - (int)lVar12 != 0) {
    uVar15 = auVar18._8_8_ + lVar12 & 0xffffffffffffU | 0x2bad000000000000;
  }
  if ((int)in_x3 == 0) {
    auVar19 = (**(code **)(*plVar9 + 0xa80))(plVar9);
    uVar11 = (undefined1)in_x2;
    lVar12 = 0xb0;
  }
  else {
    uVar16 = *(ulong *)(uVar15 + 0xb0);
    auVar19 = (**(code **)(*plVar9 + 0xa80))(plVar9);
    uVar8 = auVar19._8_4_;
    uVar11 = (undefined1)in_x2;
    if (uVar16 <= auVar19._0_8_) goto LAB_fffffe000980c7ec;
    auVar19._8_4_ = uVar8;
    auVar19._0_8_ = *(undefined8 *)(uVar15 + 0xb0);
    lVar12 = 0xa8;
  }
  uVar8 = auVar19._8_4_;
  puVar4 = (undefined8 *)(uVar15 + (long)(int)lVar12);
  if (lVar12 != (int)lVar12) {
    puVar4 = (undefined8 *)(uVar15 + lVar12 & 0xffffffffffff | 0x2bad000000000000);
  }
  *puVar4 = auVar19._0_8_;
LAB_fffffe000980c7ec:
  iVar13 = *(int *)(uVar15 + 4);
  if (iVar13 < 3) {
    if (iVar13 == 0) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c8d8. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      (**(code **)(*plVar9 + 0xa68))(plVar9,uVar15,in_x3,(undefined8 *)(*plVar9 + 0xa68));
      return;
    }
    if (iVar13 == 1) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c930. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      (**(code **)(*plVar9 + 0xa60))(plVar9,uVar15,in_x3,(undefined8 *)(*plVar9 + 0xa60));
      return;
    }
    if (iVar13 == 2) {
      return;
    }
  }
  else if (iVar13 - 3U < 5) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c85c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    (**(code **)(*plVar9 + 0xa70))(plVar9,uVar15,in_x3,(undefined8 *)(*plVar9 + 0xa70));
    return;
  }
  plVar9 = (long *)enablePerfCtrl((AMCCCounterConfig *)(uVar15 + 4),uVar8,(bool)uVar11);
  puVar7 = PTR_DAT_fffffe0008141520;
  if ((int)plVar9[0x8b] != 0) {
    lVar12 = 0;
    do {
      plVar1 = plVar9 + lVar12 * 2 + 0x114;
      if ((int)plVar1[1] != 0) {
        uVar15 = 0;
        pMVar17 = (MemCacheCIP *)*plVar1;
        this = pMVar17;
        do {
          if ((2 < _gMccDebug) &&
             (func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,puVar7,0,"Configuring cntr %d in array %d. Name:%s\n"),
             DAT_fffffe000c445029 != '\0')) {
            func_0xfffffe000bb86ffc("%s:%d: Configuring cntr %d in array %d. Name:%s\n\n");
          }
          if (((byte)*this & 1) != 0) {
            if (7 < *(uint *)(this + 4)) {
                    /* WARNING: Subroutine does not return */
              mccRestoreAMCPerfCounterConfig(this);
            }
            if ((1 << (ulong)(*(uint *)(this + 4) & 0x1f) & 0xe7U) == 0) {
              (**(code **)(*plVar9 + 0xa58))(plVar9,this);
            }
            if ((2 < _gMccDebug) &&
               (func_0xfffffe000bb5d0b4
                          (&MACH_HEADER,puVar7,0,"Enabling cntr %d in array %d. Name:%s\n"),
               DAT_fffffe000c445029 != '\0')) {
              func_0xfffffe000bb86ffc("%s:%d: Enabling cntr %d in array %d. Name:%s\n\n");
            }
            (**(code **)(*plVar9 + 0xa88))(plVar9,pMVar17,uVar15,1);
          }
          uVar15 = uVar15 + 1;
          this = this + 0xc0;
        } while (uVar15 < *(uint *)(plVar1 + 1));
      }
      lVar12 = lVar12 + 1;
    } while (lVar12 != 4);
  }
  return;
}



// ==== [TEST/DEBUG] FUN_fffffe000980c408 @ 0xfffffe000980c408 ====
// Size: 12 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe000980c4b8) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c924) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c850) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c8cc) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c5f0) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c65c) */

void FUN_fffffe000980c408(AMCCCounterConfig *param_1,undefined8 param_2,ulong param_3,ulong param_4)

{
  long *plVar1;
  uint uVar2;
  undefined4 uVar3;
  undefined8 *puVar4;
  uint uVar5;
  unkbyte9 Var6;
  undefined *puVar7;
  uint uVar8;
  long *plVar9;
  bool extraout_w1;
  undefined1 uVar11;
  long lVar12;
  int iVar13;
  int iVar14;
  ulong uVar15;
  ulong uVar16;
  MemCacheCIP *pMVar17;
  MemCacheCIP *this;
  undefined1 auVar18 [16];
  undefined1 auVar19 [12];
  AMCCCounterConfig *pAVar10;
  
  auVar18 = MemCacheCIP::setDcsCntrCtrlParameters(param_1);
  pAVar10 = auVar18._8_8_;
  plVar9 = auVar18._0_8_;
  auVar18._8_8_ = pAVar10;
  auVar18._0_8_ = pAVar10 + 4;
  Var6 = auVar18._0_9_;
  iVar14 = *(int *)(pAVar10 + 4);
  iVar13 = (int)param_3;
  if (iVar14 - 5U < 3) {
    (**(code **)(*plVar9 + 0xaa8))
              (plVar9,plVar9 + 0x9c,*(undefined4 *)(pAVar10 + 0x14),*(undefined4 *)(pAVar10 + 0x40),
               *(undefined4 *)(pAVar10 + 0x44),*(undefined4 *)(pAVar10 + 0x48));
    (**(code **)(*plVar9 + 0xaa8))
              (*plVar9 + 0xaa8,plVar9,plVar9 + 0x9c,*(undefined4 *)(pAVar10 + 0x14),
               *(undefined4 *)(pAVar10 + 0x50),*(undefined4 *)(pAVar10 + 0x30),
               *(undefined4 *)(pAVar10 + 0x30));
    iVar14 = 10;
    do {
      func_0xfffffe000bb86fe4(2);
      param_3 = (ulong)*(uint *)(pAVar10 + 0x14);
      param_4 = (ulong)*(uint *)(pAVar10 + 0x50);
      uVar8 = (**(code **)(*plVar9 + 0xa90))(plVar9,plVar9 + 0x9c);
      iVar14 = iVar14 + -1;
      if (iVar14 == 0) {
        if ((*(uint *)(pAVar10 + 0x30) & uVar8) != 0) {
          auVar18 = MemCacheCIP::enableDcsCntr(pAVar10,extraout_w1);
          Var6 = auVar18._0_9_;
          goto LAB_fffffe000980c674;
        }
        break;
      }
    } while ((*(uint *)(pAVar10 + 0x30) & uVar8) != 0);
    uVar5 = *(uint *)(pAVar10 + 0x28);
    uVar2 = uVar5 ^ 0xffffffff;
    if (iVar13 == 0) {
      uVar5 = 0;
    }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c5fc. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    (**(code **)(*plVar9 + 0xa98))
              (plVar9,plVar9 + 0x9c,*(undefined4 *)(pAVar10 + 0x14),*(undefined4 *)(pAVar10 + 0x50),
               uVar5 | uVar8 & uVar2,(undefined8 *)(*plVar9 + 0xa98));
    return;
  }
  if (iVar14 - 3U < 2) {
    if ((iVar13 != 0) && (*(int *)(pAVar10 + 0x34) != -1)) {
      (**(code **)(*plVar9 + 0xaa8))
                (plVar9,plVar9 + 0x9c,*(undefined4 *)(pAVar10 + 0x14),*(int *)(pAVar10 + 0x34),
                 *(undefined4 *)(pAVar10 + 0x38),*(undefined4 *)(pAVar10 + 0x38));
    }
    uVar3 = *(undefined4 *)(pAVar10 + 0x28);
    if (iVar13 == 0) {
      uVar3 = 0;
    }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c668. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    (**(code **)(*plVar9 + 0xaa8))
              (plVar9,plVar9 + 0x9c,*(undefined4 *)(pAVar10 + 0x14),*(undefined4 *)(pAVar10 + 0x20),
               *(undefined4 *)(pAVar10 + 0x28),uVar3,(undefined8 *)(*plVar9 + 0xaa8));
    return;
  }
LAB_fffffe000980c674:
  auVar18 = MemCacheCIP::enableDcsCntr((AMCCCounterConfig *)Var6,SUB91((unkuint9)Var6 >> 0x40,0));
  lVar12 = auVar18._8_8_;
  plVar9 = auVar18._0_8_;
  if (*(int *)(lVar12 + 4) - 3U < 2) {
    iVar14 = 0;
    uVar15 = 0;
    do {
      if (*(uint *)(lVar12 + 100) <= uVar15) {
        return;
      }
      (**(code **)(*plVar9 + 0xa98))
                (plVar9,plVar9 + 0x9c,*(undefined4 *)(lVar12 + 0x14),
                 iVar14 + *(int *)(lVar12 + 0x50),*(undefined8 *)(lVar12 + 0x68 + uVar15 * 8));
      uVar15 = uVar15 + 1;
      iVar14 = iVar14 + 4;
    } while (uVar15 != 6);
    return;
  }
  auVar18 = MemCacheCIP::writeDcsCntrCtrl((AMCCCounterConfig *)(lVar12 + 4));
  plVar9 = auVar18._0_8_;
  lVar12 = (param_3 & 0xffffffff) * 0xc0;
  uVar15 = auVar18._8_8_ + (long)(int)lVar12;
  if (lVar12 - (int)lVar12 != 0) {
    uVar15 = auVar18._8_8_ + lVar12 & 0xffffffffffffU | 0x2bad000000000000;
  }
  if ((int)param_4 == 0) {
    auVar19 = (**(code **)(*plVar9 + 0xa80))(plVar9);
    uVar11 = (undefined1)param_3;
    lVar12 = 0xb0;
  }
  else {
    uVar16 = *(ulong *)(uVar15 + 0xb0);
    auVar19 = (**(code **)(*plVar9 + 0xa80))(plVar9);
    uVar8 = auVar19._8_4_;
    uVar11 = (undefined1)param_3;
    if (uVar16 <= auVar19._0_8_) goto LAB_fffffe000980c7ec;
    auVar19._8_4_ = uVar8;
    auVar19._0_8_ = *(undefined8 *)(uVar15 + 0xb0);
    lVar12 = 0xa8;
  }
  uVar8 = auVar19._8_4_;
  puVar4 = (undefined8 *)(uVar15 + (long)(int)lVar12);
  if (lVar12 != (int)lVar12) {
    puVar4 = (undefined8 *)(uVar15 + lVar12 & 0xffffffffffff | 0x2bad000000000000);
  }
  *puVar4 = auVar19._0_8_;
LAB_fffffe000980c7ec:
  iVar14 = *(int *)(uVar15 + 4);
  if (iVar14 < 3) {
    if (iVar14 == 0) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c8d8. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      (**(code **)(*plVar9 + 0xa68))(plVar9,uVar15,param_4,(undefined8 *)(*plVar9 + 0xa68));
      return;
    }
    if (iVar14 == 1) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c930. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      (**(code **)(*plVar9 + 0xa60))(plVar9,uVar15,param_4,(undefined8 *)(*plVar9 + 0xa60));
      return;
    }
    if (iVar14 == 2) {
      return;
    }
  }
  else if (iVar14 - 3U < 5) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c85c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    (**(code **)(*plVar9 + 0xa70))(plVar9,uVar15,param_4,(undefined8 *)(*plVar9 + 0xa70));
    return;
  }
  plVar9 = (long *)MemCacheCIP::enablePerfCtrl((AMCCCounterConfig *)(uVar15 + 4),uVar8,(bool)uVar11)
  ;
  puVar7 = PTR_DAT_fffffe0008141520;
  if ((int)plVar9[0x8b] != 0) {
    lVar12 = 0;
    do {
      plVar1 = plVar9 + lVar12 * 2 + 0x114;
      if ((int)plVar1[1] != 0) {
        uVar15 = 0;
        pMVar17 = (MemCacheCIP *)*plVar1;
        this = pMVar17;
        do {
          if ((2 < _gMccDebug) &&
             (func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,puVar7,0,"Configuring cntr %d in array %d. Name:%s\n"),
             DAT_fffffe000c445029 != '\0')) {
            func_0xfffffe000bb86ffc("%s:%d: Configuring cntr %d in array %d. Name:%s\n\n");
          }
          if (((byte)*this & 1) != 0) {
            if (7 < *(uint *)(this + 4)) {
                    /* WARNING: Subroutine does not return */
              MemCacheCIP::mccRestoreAMCPerfCounterConfig(this);
            }
            if ((1 << (ulong)(*(uint *)(this + 4) & 0x1f) & 0xe7U) == 0) {
              (**(code **)(*plVar9 + 0xa58))(plVar9,this);
            }
            if ((2 < _gMccDebug) &&
               (func_0xfffffe000bb5d0b4
                          (&MACH_HEADER,puVar7,0,"Enabling cntr %d in array %d. Name:%s\n"),
               DAT_fffffe000c445029 != '\0')) {
              func_0xfffffe000bb86ffc("%s:%d: Enabling cntr %d in array %d. Name:%s\n\n");
            }
            (**(code **)(*plVar9 + 0xa88))(plVar9,pMVar17,uVar15,1);
          }
          uVar15 = uVar15 + 1;
          this = this + 0xc0;
        } while (uVar15 < *(uint *)(plVar1 + 1));
      }
      lVar12 = lVar12 + 1;
    } while (lVar12 != 4);
  }
  return;
}



// ==== [TEST/DEBUG] enableDcsCntr @ 0xfffffe000980c414 ====
// Size: 612 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe000980c4b8) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c924) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c850) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c8cc) */
/* MemCacheCIP::enableDcsCntr(MemCacheCIP::AMCCCounterConfig*, bool) */

void MemCacheCIP::enableDcsCntr(AMCCCounterConfig *param_1,bool param_2)

{
  long *plVar1;
  uint uVar2;
  undefined4 uVar3;
  undefined8 *puVar4;
  uint uVar5;
  undefined *puVar6;
  code *pcVar7;
  uint uVar8;
  AMCCCounterConfig *pAVar9;
  long *plVar10;
  bool extraout_w1;
  undefined1 extraout_w1_00;
  AMCCCounterConfig *pAVar11;
  undefined1 uVar12;
  ulong in_x2;
  ulong in_x3;
  long lVar13;
  int iVar14;
  ulong uVar15;
  ulong uVar16;
  int iVar17;
  MemCacheCIP *pMVar18;
  MemCacheCIP *this;
  ulong unaff_x30;
  undefined1 auVar19 [16];
  undefined1 auVar20 [12];
  
  pAVar11 = (AMCCCounterConfig *)(ulong)param_2;
  pAVar9 = pAVar11 + 4;
  iVar14 = (int)in_x2;
  if (*(int *)pAVar9 - 5U < 3) {
    (**(code **)(*(long *)param_1 + 0xaa8))
              (param_1,param_1 + 0x4e0,*(undefined4 *)(pAVar11 + 0x14),
               *(undefined4 *)(pAVar11 + 0x40),*(undefined4 *)(pAVar11 + 0x44),
               *(undefined4 *)(pAVar11 + 0x48));
    (**(code **)(*(long *)param_1 + 0xaa8))
              (*(long *)param_1 + 0xaa8,param_1,param_1 + 0x4e0,*(undefined4 *)(pAVar11 + 0x14),
               *(undefined4 *)(pAVar11 + 0x50),*(undefined4 *)(pAVar11 + 0x30),
               *(undefined4 *)(pAVar11 + 0x30));
    iVar17 = 10;
    do {
      func_0xfffffe000bb86fe4(2);
      in_x2 = (ulong)*(uint *)(pAVar11 + 0x14);
      in_x3 = (ulong)*(uint *)(pAVar11 + 0x50);
      uVar8 = (**(code **)(*(long *)param_1 + 0xa90))(param_1,param_1 + 0x4e0);
      iVar17 = iVar17 + -1;
      if (iVar17 == 0) {
        if ((*(uint *)(pAVar11 + 0x30) & uVar8) != 0) {
          pAVar9 = (AMCCCounterConfig *)enableDcsCntr(pAVar11,extraout_w1);
          param_2 = (bool)extraout_w1_00;
          goto LAB_fffffe000980c674;
        }
        break;
      }
    } while ((*(uint *)(pAVar11 + 0x30) & uVar8) != 0);
    uVar5 = *(uint *)(pAVar11 + 0x28);
    uVar2 = uVar5 ^ 0xffffffff;
    if (iVar14 == 0) {
      uVar5 = 0;
    }
    if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
      pcVar7 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980c5f4);
      (*pcVar7)();
    }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c5fc. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    (**(code **)(*(long *)param_1 + 0xa98))
              (param_1,param_1 + 0x4e0,*(undefined4 *)(pAVar11 + 0x14),
               *(undefined4 *)(pAVar11 + 0x50),uVar5 | uVar8 & uVar2,
               (undefined8 *)(*(long *)param_1 + 0xa98));
    return;
  }
  if (*(int *)pAVar9 - 3U < 2) {
    if ((iVar14 != 0) && (*(int *)(pAVar11 + 0x34) != -1)) {
      (**(code **)(*(long *)param_1 + 0xaa8))
                (param_1,param_1 + 0x4e0,*(undefined4 *)(pAVar11 + 0x14),*(int *)(pAVar11 + 0x34),
                 *(undefined4 *)(pAVar11 + 0x38),*(undefined4 *)(pAVar11 + 0x38));
    }
    uVar3 = *(undefined4 *)(pAVar11 + 0x28);
    if (iVar14 == 0) {
      uVar3 = 0;
    }
    if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
      pcVar7 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980c660);
      (*pcVar7)();
    }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c668. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    (**(code **)(*(long *)param_1 + 0xaa8))
              (param_1,param_1 + 0x4e0,*(undefined4 *)(pAVar11 + 0x14),
               *(undefined4 *)(pAVar11 + 0x20),*(undefined4 *)(pAVar11 + 0x28),uVar3,
               (undefined8 *)(*(long *)param_1 + 0xaa8));
    return;
  }
LAB_fffffe000980c674:
  auVar19 = enableDcsCntr(pAVar9,param_2);
  lVar13 = auVar19._8_8_;
  plVar10 = auVar19._0_8_;
  if (*(int *)(lVar13 + 4) - 3U < 2) {
    iVar14 = 0;
    uVar15 = 0;
    do {
      if (*(uint *)(lVar13 + 100) <= uVar15) {
        return;
      }
      (**(code **)(*plVar10 + 0xa98))
                (plVar10,plVar10 + 0x9c,*(undefined4 *)(lVar13 + 0x14),
                 iVar14 + *(int *)(lVar13 + 0x50),*(undefined8 *)(lVar13 + 0x68 + uVar15 * 8));
      uVar15 = uVar15 + 1;
      iVar14 = iVar14 + 4;
    } while (uVar15 != 6);
    return;
  }
  auVar19 = writeDcsCntrCtrl((AMCCCounterConfig *)(lVar13 + 4));
  plVar10 = auVar19._0_8_;
  lVar13 = (in_x2 & 0xffffffff) * 0xc0;
  uVar15 = auVar19._8_8_ + (long)(int)lVar13;
  if (lVar13 - (int)lVar13 != 0) {
    uVar15 = auVar19._8_8_ + lVar13 & 0xffffffffffffU | 0x2bad000000000000;
  }
  if ((int)in_x3 == 0) {
    auVar20 = (**(code **)(*plVar10 + 0xa80))(plVar10);
    uVar12 = (undefined1)in_x2;
    lVar13 = 0xb0;
  }
  else {
    uVar16 = *(ulong *)(uVar15 + 0xb0);
    auVar20 = (**(code **)(*plVar10 + 0xa80))(plVar10);
    uVar8 = auVar20._8_4_;
    uVar12 = (undefined1)in_x2;
    if (uVar16 <= auVar20._0_8_) goto LAB_fffffe000980c7ec;
    auVar20._8_4_ = uVar8;
    auVar20._0_8_ = *(undefined8 *)(uVar15 + 0xb0);
    lVar13 = 0xa8;
  }
  uVar8 = auVar20._8_4_;
  puVar4 = (undefined8 *)(uVar15 + (long)(int)lVar13);
  if (lVar13 != (int)lVar13) {
    puVar4 = (undefined8 *)(uVar15 + lVar13 & 0xffffffffffff | 0x2bad000000000000);
  }
  *puVar4 = auVar20._0_8_;
LAB_fffffe000980c7ec:
  iVar14 = *(int *)(uVar15 + 4);
  if (iVar14 < 3) {
    if (iVar14 == 0) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c8d8. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      (**(code **)(*plVar10 + 0xa68))(plVar10,uVar15,in_x3,(undefined8 *)(*plVar10 + 0xa68));
      return;
    }
    if (iVar14 == 1) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c930. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      (**(code **)(*plVar10 + 0xa60))(plVar10,uVar15,in_x3,(undefined8 *)(*plVar10 + 0xa60));
      return;
    }
    if (iVar14 == 2) {
      return;
    }
  }
  else if (iVar14 - 3U < 5) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c85c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    (**(code **)(*plVar10 + 0xa70))(plVar10,uVar15,in_x3,(undefined8 *)(*plVar10 + 0xa70));
    return;
  }
  plVar10 = (long *)enablePerfCtrl((AMCCCounterConfig *)(uVar15 + 4),uVar8,(bool)uVar12);
  puVar6 = PTR_DAT_fffffe0008141520;
  if ((int)plVar10[0x8b] != 0) {
    lVar13 = 0;
    do {
      plVar1 = plVar10 + lVar13 * 2 + 0x114;
      if ((int)plVar1[1] != 0) {
        uVar15 = 0;
        pMVar18 = (MemCacheCIP *)*plVar1;
        this = pMVar18;
        do {
          if ((2 < _gMccDebug) &&
             (func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,puVar6,0,"Configuring cntr %d in array %d. Name:%s\n"),
             DAT_fffffe000c445029 != '\0')) {
            func_0xfffffe000bb86ffc("%s:%d: Configuring cntr %d in array %d. Name:%s\n\n");
          }
          if (((byte)*this & 1) != 0) {
            if (7 < *(uint *)(this + 4)) {
                    /* WARNING: Subroutine does not return */
              mccRestoreAMCPerfCounterConfig(this);
            }
            if ((1 << (ulong)(*(uint *)(this + 4) & 0x1f) & 0xe7U) == 0) {
              (**(code **)(*plVar10 + 0xa58))(plVar10,this);
            }
            if ((2 < _gMccDebug) &&
               (func_0xfffffe000bb5d0b4
                          (&MACH_HEADER,puVar6,0,"Enabling cntr %d in array %d. Name:%s\n"),
               DAT_fffffe000c445029 != '\0')) {
              func_0xfffffe000bb86ffc("%s:%d: Enabling cntr %d in array %d. Name:%s\n\n");
            }
            (**(code **)(*plVar10 + 0xa88))(plVar10,pMVar18,uVar15,1);
          }
          uVar15 = uVar15 + 1;
          this = this + 0xc0;
        } while (uVar15 < *(uint *)(plVar1 + 1));
      }
      lVar13 = lVar13 + 1;
    } while (lVar13 != 4);
  }
  return;
}



// ==== [TEST/DEBUG] writeDcsCntrCtrl @ 0xfffffe000980c678 ====
// Size: 180 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe000980c924) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c850) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980c8cc) */
/* MemCacheCIP::writeDcsCntrCtrl(MemCacheCIP::AMCCCounterConfig*) */

void MemCacheCIP::writeDcsCntrCtrl(AMCCCounterConfig *param_1)

{
  long *plVar1;
  undefined8 *puVar2;
  undefined *puVar3;
  long *plVar4;
  uint uVar5;
  long in_x1;
  undefined1 uVar6;
  ulong in_x2;
  undefined8 in_x3;
  long lVar7;
  int iVar8;
  ulong uVar9;
  ulong uVar10;
  MemCacheCIP *pMVar11;
  MemCacheCIP *this;
  undefined1 auVar12 [16];
  undefined1 auVar13 [12];
  
  if (*(int *)(in_x1 + 4) - 3U < 2) {
    iVar8 = 0;
    uVar9 = 0;
    do {
      if (*(uint *)(in_x1 + 100) <= uVar9) {
        return;
      }
      (**(code **)(*(long *)param_1 + 0xa98))
                (param_1,param_1 + 0x4e0,*(undefined4 *)(in_x1 + 0x14),
                 iVar8 + *(int *)(in_x1 + 0x50),*(undefined8 *)(in_x1 + 0x68 + uVar9 * 8));
      uVar9 = uVar9 + 1;
      iVar8 = iVar8 + 4;
    } while (uVar9 != 6);
    return;
  }
  auVar12 = writeDcsCntrCtrl((AMCCCounterConfig *)(in_x1 + 4));
  plVar4 = auVar12._0_8_;
  lVar7 = (in_x2 & 0xffffffff) * 0xc0;
  uVar9 = auVar12._8_8_ + (long)(int)lVar7;
  if (lVar7 - (int)lVar7 != 0) {
    uVar9 = auVar12._8_8_ + lVar7 & 0xffffffffffffU | 0x2bad000000000000;
  }
  if ((int)in_x3 == 0) {
    auVar13 = (**(code **)(*plVar4 + 0xa80))(plVar4);
    uVar6 = (undefined1)in_x2;
    lVar7 = 0xb0;
  }
  else {
    uVar10 = *(ulong *)(uVar9 + 0xb0);
    auVar13 = (**(code **)(*plVar4 + 0xa80))(plVar4);
    uVar5 = auVar13._8_4_;
    uVar6 = (undefined1)in_x2;
    if (uVar10 <= auVar13._0_8_) goto LAB_fffffe000980c7ec;
    auVar13._8_4_ = uVar5;
    auVar13._0_8_ = *(undefined8 *)(uVar9 + 0xb0);
    lVar7 = 0xa8;
  }
  uVar5 = auVar13._8_4_;
  puVar2 = (undefined8 *)(uVar9 + (long)(int)lVar7);
  if (lVar7 != (int)lVar7) {
    puVar2 = (undefined8 *)(uVar9 + lVar7 & 0xffffffffffff | 0x2bad000000000000);
  }
  *puVar2 = auVar13._0_8_;
LAB_fffffe000980c7ec:
  iVar8 = *(int *)(uVar9 + 4);
  if (iVar8 < 3) {
    if (iVar8 == 0) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c8d8. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      (**(code **)(*plVar4 + 0xa68))(plVar4,uVar9,in_x3,(undefined8 *)(*plVar4 + 0xa68));
      return;
    }
    if (iVar8 == 1) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c930. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      (**(code **)(*plVar4 + 0xa60))(plVar4,uVar9,in_x3,(undefined8 *)(*plVar4 + 0xa60));
      return;
    }
    if (iVar8 == 2) {
      return;
    }
  }
  else if (iVar8 - 3U < 5) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c85c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    (**(code **)(*plVar4 + 0xa70))(plVar4,uVar9,in_x3,(undefined8 *)(*plVar4 + 0xa70));
    return;
  }
  plVar4 = (long *)enablePerfCtrl((AMCCCounterConfig *)(uVar9 + 4),uVar5,(bool)uVar6);
  puVar3 = PTR_DAT_fffffe0008141520;
  if ((int)plVar4[0x8b] != 0) {
    lVar7 = 0;
    do {
      plVar1 = plVar4 + lVar7 * 2 + 0x114;
      if ((int)plVar1[1] != 0) {
        uVar9 = 0;
        pMVar11 = (MemCacheCIP *)*plVar1;
        this = pMVar11;
        do {
          if ((2 < _gMccDebug) &&
             (func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,puVar3,0,"Configuring cntr %d in array %d. Name:%s\n"),
             DAT_fffffe000c445029 != '\0')) {
            func_0xfffffe000bb86ffc("%s:%d: Configuring cntr %d in array %d. Name:%s\n\n");
          }
          if (((byte)*this & 1) != 0) {
            if (7 < *(uint *)(this + 4)) {
                    /* WARNING: Subroutine does not return */
              mccRestoreAMCPerfCounterConfig(this);
            }
            if ((1 << (ulong)(*(uint *)(this + 4) & 0x1f) & 0xe7U) == 0) {
              (**(code **)(*plVar4 + 0xa58))(plVar4,this);
            }
            if ((2 < _gMccDebug) &&
               (func_0xfffffe000bb5d0b4
                          (&MACH_HEADER,puVar3,0,"Enabling cntr %d in array %d. Name:%s\n"),
               DAT_fffffe000c445029 != '\0')) {
              func_0xfffffe000bb86ffc("%s:%d: Enabling cntr %d in array %d. Name:%s\n\n");
            }
            (**(code **)(*plVar4 + 0xa88))(plVar4,pMVar11,uVar9,1);
          }
          uVar9 = uVar9 + 1;
          this = this + 0xc0;
        } while (uVar9 < *(uint *)(plVar1 + 1));
      }
      lVar7 = lVar7 + 1;
    } while (lVar7 != 4);
  }
  return;
}



// ==== [TEST/DEBUG] enablePerfCtrl @ 0xfffffe000980c72c ====
// Size: 524 bytes

/* MemCacheCIP::enablePerfCtrl(MemCacheCIP::AMCCCounterConfig*, unsigned int, bool) */

void __thiscall
MemCacheCIP::enablePerfCtrl(MemCacheCIP *this,AMCCCounterConfig *param_1,uint param_2,bool param_3)

{
  long *plVar1;
  AMCCCounterConfig *pAVar2;
  AMCCCounterConfig *pAVar3;
  int iVar4;
  undefined *puVar5;
  code *pcVar6;
  long *plVar7;
  uint uVar8;
  undefined1 uVar9;
  long lVar10;
  ulong uVar11;
  ulong uVar12;
  MemCacheCIP *pMVar13;
  MemCacheCIP *this_00;
  ulong unaff_x30;
  undefined1 auVar14 [12];
  
  uVar12 = (ulong)param_2;
  lVar10 = uVar12 * 0xc0;
  pAVar2 = param_1 + (int)lVar10;
  if (lVar10 - (int)lVar10 != 0) {
    pAVar2 = (AMCCCounterConfig *)((ulong)(param_1 + lVar10) & 0xffffffffffff | 0x2bad000000000000);
  }
  if (param_3) {
    uVar11 = *(ulong *)(pAVar2 + 0xb0);
    auVar14 = (**(code **)(*(long *)this + 0xa80))(this);
    uVar8 = auVar14._8_4_;
    uVar9 = (undefined1)uVar12;
    if (uVar11 <= auVar14._0_8_) goto LAB_fffffe000980c7ec;
    auVar14._8_4_ = uVar8;
    auVar14._0_8_ = *(undefined8 *)(pAVar2 + 0xb0);
    lVar10 = 0xa8;
  }
  else {
    auVar14 = (**(code **)(*(long *)this + 0xa80))(this);
    uVar9 = (undefined1)uVar12;
    lVar10 = 0xb0;
  }
  uVar8 = auVar14._8_4_;
  pAVar3 = pAVar2 + (int)lVar10;
  if (lVar10 != (int)lVar10) {
    pAVar3 = (AMCCCounterConfig *)((ulong)(pAVar2 + lVar10) & 0xffffffffffff | 0x2bad000000000000);
  }
  *(long *)pAVar3 = auVar14._0_8_;
LAB_fffffe000980c7ec:
  iVar4 = *(int *)(pAVar2 + 4);
  if (iVar4 < 3) {
    if (iVar4 == 0) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar6 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980c8d0);
        (*pcVar6)();
      }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c8d8. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      (**(code **)(*(long *)this + 0xa68))
                (this,pAVar2,param_3,(undefined8 *)(*(long *)this + 0xa68));
      return;
    }
    if (iVar4 == 1) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar6 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980c928);
        (*pcVar6)();
      }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c930. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      (**(code **)(*(long *)this + 0xa60))
                (this,pAVar2,param_3,(undefined8 *)(*(long *)this + 0xa60));
      return;
    }
    if (iVar4 == 2) {
      return;
    }
  }
  else if (iVar4 - 3U < 5) {
    if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
      pcVar6 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980c854);
      (*pcVar6)();
    }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980c85c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    (**(code **)(*(long *)this + 0xa70))(this,pAVar2,param_3,(undefined8 *)(*(long *)this + 0xa70));
    return;
  }
  plVar7 = (long *)enablePerfCtrl(pAVar2 + 4,uVar8,(bool)uVar9);
  puVar5 = PTR_DAT_fffffe0008141520;
  if ((int)plVar7[0x8b] != 0) {
    lVar10 = 0;
    do {
      plVar1 = plVar7 + lVar10 * 2 + 0x114;
      if ((int)plVar1[1] != 0) {
        uVar12 = 0;
        pMVar13 = (MemCacheCIP *)*plVar1;
        this_00 = pMVar13;
        do {
          if (2 < _gMccDebug) {
            func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,puVar5,0,"Configuring cntr %d in array %d. Name:%s\n");
            if (DAT_fffffe000c445029 != '\0') {
              func_0xfffffe000bb86ffc("%s:%d: Configuring cntr %d in array %d. Name:%s\n\n");
            }
          }
          if (((byte)*this_00 & 1) != 0) {
            if (7 < *(uint *)(this_00 + 4)) {
                    /* WARNING: Subroutine does not return */
              mccRestoreAMCPerfCounterConfig(this_00);
            }
            if ((1 << (ulong)(*(uint *)(this_00 + 4) & 0x1f) & 0xe7U) == 0) {
              (**(code **)(*plVar7 + 0xa58))(plVar7,this_00);
            }
            if (2 < _gMccDebug) {
              func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,puVar5,0,"Enabling cntr %d in array %d. Name:%s\n");
              if (DAT_fffffe000c445029 != '\0') {
                func_0xfffffe000bb86ffc("%s:%d: Enabling cntr %d in array %d. Name:%s\n\n");
              }
            }
            (**(code **)(*plVar7 + 0xa88))(plVar7,pMVar13,uVar12,1);
          }
          uVar12 = uVar12 + 1;
          this_00 = this_00 + 0xc0;
        } while (uVar12 < *(uint *)(plVar1 + 1));
      }
      lVar10 = lVar10 + 1;
    } while (lVar10 != 4);
  }
  return;
}



// ==== [TEST/DEBUG] mccRestoreAMCPerfCounterConfig @ 0xfffffe000980c938 ====
// Size: 536 bytes

/* MemCacheCIP::mccRestoreAMCPerfCounterConfig() */

void __thiscall MemCacheCIP::mccRestoreAMCPerfCounterConfig(MemCacheCIP *this)

{
  MemCacheCIP *pMVar1;
  undefined *puVar2;
  long lVar3;
  ulong uVar4;
  MemCacheCIP *pMVar5;
  MemCacheCIP *this_00;
  
  puVar2 = PTR_DAT_fffffe0008141520;
  if (*(int *)(this + 0x458) != 0) {
    lVar3 = 0;
    do {
      pMVar1 = this + lVar3 * 0x10 + 0x8a0;
      if (*(int *)(pMVar1 + 8) != 0) {
        uVar4 = 0;
        pMVar5 = *(MemCacheCIP **)pMVar1;
        this_00 = pMVar5;
        do {
          if (2 < _gMccDebug) {
            func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,puVar2,0,"Configuring cntr %d in array %d. Name:%s\n");
            if (DAT_fffffe000c445029 != '\0') {
              func_0xfffffe000bb86ffc("%s:%d: Configuring cntr %d in array %d. Name:%s\n\n");
            }
          }
          if (((byte)*this_00 & 1) != 0) {
            if (7 < *(uint *)(this_00 + 4)) {
                    /* WARNING: Subroutine does not return */
              mccRestoreAMCPerfCounterConfig(this_00);
            }
            if ((1 << (ulong)(*(uint *)(this_00 + 4) & 0x1f) & 0xe7U) == 0) {
              (**(code **)(*(long *)this + 0xa58))(this,this_00);
            }
            if (2 < _gMccDebug) {
              func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,puVar2,0,"Enabling cntr %d in array %d. Name:%s\n");
              if (DAT_fffffe000c445029 != '\0') {
                func_0xfffffe000bb86ffc("%s:%d: Enabling cntr %d in array %d. Name:%s\n\n");
              }
            }
            (**(code **)(*(long *)this + 0xa88))(this,pMVar5,uVar4,1);
          }
          uVar4 = uVar4 + 1;
          this_00 = this_00 + 0xc0;
        } while (uVar4 < *(uint *)(pMVar1 + 8));
      }
      lVar3 = lVar3 + 1;
    } while (lVar3 != 4);
  }
  return;
}



// ==== [TEST/DEBUG] readPerfValue @ 0xfffffe000980cc44 ====
// Size: 432 bytes

/* MemCacheCIP::readPerfValue(MemCacheCIP::AMCCCounterConfig*, unsigned int) */

long __thiscall
MemCacheCIP::readPerfValue(MemCacheCIP *this,AMCCCounterConfig *param_1,uint param_2)

{
  AMCCCounterConfig *pAVar1;
  undefined4 uVar2;
  undefined4 uVar3;
  uint uVar4;
  MemCacheCIP *pMVar5;
  long lVar6;
  AMCCCounterConfig *pAVar7;
  AMCCCounterConfig *extraout_x8;
  code *pcVar8;
  ulong uVar9;
  ulong extraout_x9;
  undefined1 auVar10 [16];
  
  auVar10._8_8_ = param_1;
  auVar10._0_8_ = this;
  lVar6 = (ulong)param_2 * 0xc0;
  pAVar1 = param_1 + (int)lVar6;
  if (lVar6 - (int)lVar6 != 0) {
    pAVar1 = (AMCCCounterConfig *)((ulong)(param_1 + lVar6) & 0xffffffffffff | 0x2bad000000000000);
  }
  pAVar7 = pAVar1 + 4;
  uVar4 = *(uint *)pAVar7;
  uVar9 = (ulong)uVar4;
  if ((int)uVar4 < 3) {
    if (uVar4 == 0) goto LAB_fffffe000980cd78;
    if (uVar4 != 1) {
      if (uVar4 != 2) goto LAB_fffffe000980cd64;
      goto LAB_fffffe000980cd78;
    }
    uVar2 = *(undefined4 *)(pAVar1 + 0x14);
    uVar3 = *(undefined4 *)(pAVar1 + 0x54);
    pcVar8 = *(code **)(*(long *)this + 0xab0);
    pMVar5 = this + 0x6c0;
  }
  else {
    if (uVar4 - 5 < 3) {
      uVar9 = (**(code **)(*(long *)this + 0xab0))
                        (this,this + 0x4e0,*(undefined4 *)(pAVar1 + 0x14),
                         *(undefined4 *)(pAVar1 + 0x54));
      uVar9 = uVar9 / 0x18;
      if (2 < _gMccDebug) {
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "Cntr: \'%s\' RegValue: %lld  RetValue:%lld");
        if (DAT_fffffe000c445029 != '\0') {
          func_0xfffffe000bb86ffc("%s:%d: Cntr: \'%s\' RegValue: %lld  RetValue:%lld\n");
        }
      }
      goto LAB_fffffe000980cdac;
    }
    while (param_1 = auVar10._8_8_, this = auVar10._0_8_, 1 < (int)uVar9 - 3U) {
LAB_fffffe000980cd64:
      auVar10 = readPerfValue(pAVar7,(uint)param_1);
      pAVar7 = extraout_x8;
      uVar9 = extraout_x9;
    }
LAB_fffffe000980cd78:
    uVar2 = *(undefined4 *)(pAVar1 + 0x14);
    uVar3 = *(undefined4 *)(pAVar1 + 0x54);
    pcVar8 = *(code **)(*(long *)this + 0xab0);
    pMVar5 = this + 0x4e0;
  }
  uVar9 = (*pcVar8)(this,pMVar5,uVar2,uVar3);
LAB_fffffe000980cdac:
  return *(long *)(pAVar1 + 0xa8) + uVar9;
}



// ==== [TEST/DEBUG] mccInitPerfCounters @ 0xfffffe000980cec4 ====
// Size: 1424 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe000980d290) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980d33c) */
/* WARNING: Removing unreachable block (ram,0xfffffe000980d2e4) */
/* MemCacheCIP::mccInitPerfCounters() */

void __thiscall MemCacheCIP::mccInitPerfCounters(MemCacheCIP *this)

{
  MemCacheCIP *pMVar1;
  int iVar2;
  code *pcVar3;
  long lVar4;
  undefined8 uVar5;
  char *pcVar6;
  undefined8 uVar7;
  long lVar8;
  ulong uVar9;
  MemCacheCIP *unaff_x24;
  ulong unaff_x30;
  
  if (*(int *)(this + 0x458) != 0) {
    lVar4 = func_0xfffffe000bb4ed1c(3);
    *(long *)(this + 0x4a0) = lVar4;
    if (lVar4 == 0) {
      if (_gMccDebug == 0) {
        return;
      }
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Could not allocation reporter set");
      if (DAT_fffffe000c445029 == '\0') {
        return;
      }
      pcVar6 = "%s:%d: Could not allocation reporter set\n";
    }
    else {
      lVar4 = func_0xfffffe000bb87bf0();
      *(long *)(this + 0x480) = lVar4;
      if (lVar4 != 0) {
        (**(code **)(*(long *)this + 0xa20))(this);
        uVar5 = func_0xfffffe000bc4b184(this,2,0x900820000000000);
        *(undefined8 *)(this + 0x488) = uVar5;
        uVar5 = func_0xfffffe000bc4b184(this,2,0);
        *(undefined8 *)(this + 0x490) = uVar5;
        lVar4 = func_0xfffffe000bc4b184(this,2,0);
        *(long *)(this + 0x498) = lVar4;
        if (((*(long *)(this + 0x488) != 0) && (*(long *)(this + 0x490) != 0)) && (lVar4 != 0)) {
          lVar4 = 0;
          do {
            pMVar1 = this + lVar4 * 0x10 + 0x8a0;
            if (*(int *)(pMVar1 + 8) != 0) {
              uVar9 = 0;
              unaff_x24 = *(MemCacheCIP **)pMVar1;
              do {
                mccInitPerfCounters()::channelId = mccInitPerfCounters()::channelId + 1;
                *(ulong *)(unaff_x24 + 0x98) = (ulong)mccInitPerfCounters()::channelId;
                if ((2 < _gMccDebug) &&
                   (func_0xfffffe000bb5d0b4
                              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                               "Setting config params for cntr %d in array %d. Name:%s\n"),
                   DAT_fffffe000c445029 != '\0')) {
                  func_0xfffffe000bb86ffc
                            ("%s:%d: Setting config params for cntr %d in array %d. Name:%s\n\n");
                }
                iVar2 = *(int *)(unaff_x24 + 4);
                if (iVar2 < 3) {
                  if (iVar2 == 0) {
                    if (((*(uint *)(this + 0x438) >> (ulong)(*(uint *)(unaff_x24 + 0x14) & 0x1f) & 1
                         ) != 0) &&
                       ((*(uint *)(this + 0x420) >> (ulong)(*(uint *)(unaff_x24 + 0x18) & 0x1f) & 1)
                        != 0)) {
                      (**(code **)(*(long *)this + 0xa40))(this,unaff_x24);
LAB_fffffe000980d1d8:
                      lVar8 = *(long *)(unaff_x24 + 0xa0);
                      if ((lVar8 != 0) && (*(int *)(unaff_x24 + 8) != 3)) {
                        uVar5 = *(undefined8 *)(this + 0x488);
                        uVar7 = *(undefined8 *)(unaff_x24 + 0x98);
                        goto LAB_fffffe000980d1f4;
                      }
LAB_fffffe000980d1f8:
                      *unaff_x24 = (MemCacheCIP)((byte)*unaff_x24 | 1);
                    }
                  }
                  else if (iVar2 == 1) {
                    if ((*(uint *)(this + 0x44c) >> (ulong)(*(uint *)(unaff_x24 + 0x14) & 0x1f) & 1)
                        != 0) {
                      (**(code **)(*(long *)this + 0xa38))(this,unaff_x24);
                      goto LAB_fffffe000980d1d8;
                    }
                  }
                  else {
                    if (iVar2 != 2) goto LAB_fffffe000980d44c;
                    if (((*(uint *)(this + 0x438) >> (ulong)(*(uint *)(unaff_x24 + 0x14) & 0x1f) & 1
                         ) != 0) &&
                       ((*(uint *)(this + 0x420) >> (ulong)(*(uint *)(unaff_x24 + 0x18) & 0x1f) & 1)
                        != 0)) {
                      (**(code **)(*(long *)this + 0xa48))(this,unaff_x24);
                      uVar5 = *(undefined8 *)(this + 0x498);
                      goto LAB_fffffe000980d104;
                    }
                  }
                }
                else if (iVar2 - 4U < 4) {
                  if (((*(uint *)(this + 0x438) >> (ulong)(*(uint *)(unaff_x24 + 0x14) & 0x1f) & 1)
                       != 0) &&
                     ((*(uint *)(this + 0x428) >> (ulong)(*(uint *)(unaff_x24 + 0x18) & 0x1f) & 1)
                      != 0)) {
                    (**(code **)(*(long *)this + 0xa50))(this,unaff_x24);
                    uVar5 = *(undefined8 *)(this + 0x490);
LAB_fffffe000980d104:
                    uVar7 = *(undefined8 *)(unaff_x24 + 0x98);
                    lVar8 = *(long *)(unaff_x24 + 0xa0);
LAB_fffffe000980d1f4:
                    func_0xfffffe000bc49e04(uVar5,uVar7,lVar8);
                    goto LAB_fffffe000980d1f8;
                  }
                }
                else {
                  if (iVar2 != 3) goto LAB_fffffe000980d44c;
                  if (((*(uint *)(this + 0x438) >> (ulong)(*(uint *)(unaff_x24 + 0x14) & 0x1f) & 1)
                       != 0) &&
                     ((*(uint *)(this + 0x428) >> (ulong)(*(uint *)(unaff_x24 + 0x18) & 0x1f) & 1)
                      != 0)) {
                    (**(code **)(*(long *)this + 0xa50))(this,unaff_x24);
                    goto LAB_fffffe000980d1d8;
                  }
                }
                uVar9 = uVar9 + 1;
                unaff_x24 = unaff_x24 + 0xc0;
              } while (uVar9 < *(uint *)(pMVar1 + 8));
            }
            lVar4 = lVar4 + 1;
            if (lVar4 == 4) {
              (**(code **)(*(long *)this + 0xa18))(this);
              func_0xfffffe000bc5005c
                        (this,*(undefined8 *)(this + 0x488),"AMC Stats","Perf Counters");
              lVar4 = **(long **)(this + 0x4a0);
              (**(code **)(lVar4 + 0x1f0))
                        (lVar4 + 0x1f0,*(long **)(this + 0x4a0),*(undefined8 *)(this + 0x488));
              func_0xfffffe000bc5005c
                        (this,*(undefined8 *)(this + 0x490),"AMC Stats","Perf Counters");
              lVar4 = **(long **)(this + 0x4a0);
              (**(code **)(lVar4 + 0x1f0))
                        (lVar4 + 0x1f0,*(long **)(this + 0x4a0),*(undefined8 *)(this + 0x490));
              func_0xfffffe000bc5005c
                        (this,*(undefined8 *)(this + 0x498),"AMC Stats","DSID Group Stats");
              lVar4 = **(long **)(this + 0x4a0);
              if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) == 0) {
                    /* WARNING: Could not recover jumptable at 0xfffffe000980d37c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
                (**(code **)(lVar4 + 0x1f0))
                          (*(long **)(this + 0x4a0),*(undefined8 *)(this + 0x498),lVar4 + 0x1f0);
                return;
              }
                    /* WARNING: Does not return */
              pcVar3 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980d374);
              (*pcVar3)();
            }
          } while( true );
        }
        mccInitPerfCounters();
LAB_fffffe000980d44c:
                    /* WARNING: Subroutine does not return */
        mccInitPerfCounters(unaff_x24);
      }
      if (_gMccDebug == 0) {
        return;
      }
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Could not alloc _mccPerfCountersLock");
      if (DAT_fffffe000c445029 == '\0') {
        return;
      }
      pcVar6 = "%s:%d: Could not alloc _mccPerfCountersLock\n";
    }
    func_0xfffffe000bb86ffc(pcVar6);
  }
  return;
}



// ==== [TEST/DEBUG] initWithInfo @ 0xfffffe000980d4ac ====
// Size: 224 bytes

/* MCDataStream::initWithInfo(MCDataStreamId, unsigned int) */

undefined4 * MCDataStream::initWithInfo(undefined8 param_1,undefined4 param_2)

{
  undefined4 *puVar1;
  undefined8 uVar2;
  undefined4 *puVar3;
  
  puVar1 = (undefined4 *)func_0xfffffe000bb865b4(operator_new);
  if (puVar1 != (undefined4 *)0x0) {
    *puVar1 = (int)param_1;
    puVar1[0xd] = param_2;
    if ((_gMccDebug & 0xfc) != 0) {
      if (*(long *)(puVar1 + 0xe) == 0) {
        uVar2 = getStreamName(param_1);
        *(undefined8 *)(puVar1 + 0xe) = uVar2;
      }
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "Initialized data stream object. Stream: %s, dsConfigIndex: %d\n");
      if (DAT_fffffe000c445029 != '\0') {
        if (*(long *)(puVar1 + 0xe) == 0) {
          uVar2 = getStreamName(*puVar1);
          *(undefined8 *)(puVar1 + 0xe) = uVar2;
        }
        func_0xfffffe000bb86ffc
                  ("%s:%d: Initialized data stream object. Stream: %s, dsConfigIndex: %d\n\n");
      }
    }
    return puVar1;
  }
  puVar1 = (undefined4 *)initWithInfo();
  puVar3 = *(undefined4 **)(puVar1 + 0xe);
  if (puVar3 == (undefined4 *)0x0) {
    puVar3 = (undefined4 *)getStreamName(*puVar1);
    *(undefined4 **)(puVar1 + 0xe) = puVar3;
  }
  return puVar3;
}



// ==== [TEST/DEBUG] getStreamName @ 0xfffffe000980d58c ====
// Size: 52 bytes

/* MCDataStream::getStreamName() */

void __thiscall MCDataStream::getStreamName(MCDataStream *this)

{
  undefined8 uVar1;
  
  if (*(long *)(this + 0x38) == 0) {
    uVar1 = getStreamName(*(undefined4 *)this);
    *(undefined8 *)(this + 0x38) = uVar1;
  }
  return;
}



// ==== [TEST/DEBUG] ~MCDataStream @ 0xfffffe000980d5c0 ====
// Size: 64 bytes

/* MCDataStream::~MCDataStream() */

MCDataStream * __thiscall MCDataStream::~MCDataStream(MCDataStream *this)

{
  if (this != (MCDataStream *)0x0) {
    ~MCDataStream(this);
    func_0xfffffe000bb867c8(operator_delete,this);
  }
  return this;
}



// ==== [TEST/DEBUG] ~MCDataStream @ 0xfffffe000980d600 ====
// Size: 64 bytes

/* MCDataStream::~MCDataStream() */

MCDataStream * __thiscall MCDataStream::~MCDataStream(MCDataStream *this)

{
  if (this != (MCDataStream *)0x0) {
    ~MCDataStream(this);
    func_0xfffffe000bb867c8(operator_delete,this);
  }
  return this;
}



// ==== [TEST/DEBUG] setInstanceRequestedSize @ 0xfffffe000980d640 ====
// Size: 280 bytes

/* MCDataStream::setInstanceRequestedSize(unsigned int, unsigned int) */

undefined8 __thiscall
MCDataStream::setInstanceRequestedSize(MCDataStream *this,uint param_1,uint param_2)

{
  MCDataStream *pMVar1;
  int iVar2;
  int iVar3;
  long lVar4;
  undefined8 uVar5;
  undefined8 uVar6;
  
  if (param_1 < 8) {
    uVar6 = 0;
    lVar4 = (ulong)param_1 * 4;
    pMVar1 = this + (long)(int)lVar4 + 0x10;
    if (lVar4 != (int)lVar4) {
      pMVar1 = (MCDataStream *)((ulong)(this + lVar4 + 0x10) & 0xffffffffffff | 0x2bad000000000000);
    }
    iVar2 = *(int *)pMVar1;
    iVar3 = *(int *)(this + 0xc);
    *(uint *)pMVar1 = param_2;
    *(uint *)(this + 0xc) = (iVar3 - iVar2) + param_2;
  }
  else {
    uVar6 = 0xe00002c2;
    if (_gMccDebug != '\0') {
      if (*(long *)(this + 0x38) == 0) {
        uVar5 = getStreamName(*(undefined4 *)this);
        *(undefined8 *)(this + 0x38) = uVar5;
      }
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "Stream %s instance %d is greater than max supported instances(%d)\n");
      if (DAT_fffffe000c445029 != '\0') {
        if (*(long *)(this + 0x38) == 0) {
          uVar5 = getStreamName(*(undefined4 *)this);
          *(undefined8 *)(this + 0x38) = uVar5;
        }
        func_0xfffffe000bb86ffc
                  ("%s:%d: Stream %s instance %d is greater than max supported instances(%d)\n\n");
      }
    }
  }
  return uVar6;
}



// ==== [TEST/DEBUG] clearTotalRequestedSize @ 0xfffffe000980d758 ====
// Size: 24 bytes

/* MCDataStream::clearTotalRequestedSize() */

undefined8 __thiscall MCDataStream::clearTotalRequestedSize(MCDataStream *this)

{
  *(undefined8 *)(this + 0x18) = 0;
  *(undefined8 *)(this + 0x10) = 0;
  *(undefined8 *)(this + 0x28) = 0;
  *(undefined8 *)(this + 0x20) = 0;
  *(undefined4 *)(this + 0xc) = 0;
  return 0;
}



// ==== [TEST/DEBUG] getStartingDSID @ 0xfffffe000980d770 ====
// Size: 12 bytes

/* MCDataStream::getStartingDSID() */

undefined4 __thiscall MCDataStream::getStartingDSID(MCDataStream *this)

{
  return *(undefined4 *)(this + 4);
}



// ==== [TEST/DEBUG] getEndingDSID @ 0xfffffe000980d77c ====
// Size: 12 bytes

/* MCDataStream::getEndingDSID() */

undefined4 __thiscall MCDataStream::getEndingDSID(MCDataStream *this)

{
  return *(undefined4 *)(this + 8);
}



// ==== [TEST/DEBUG] getRequestedSize @ 0xfffffe000980d788 ====
// Size: 12 bytes

/* MCDataStream::getRequestedSize() */

undefined4 __thiscall MCDataStream::getRequestedSize(MCDataStream *this)

{
  return *(undefined4 *)(this + 0xc);
}



// ==== [TEST/DEBUG] getRequestedSize @ 0xfffffe000980d794 ====
// Size: 232 bytes

/* MCDataStream::getRequestedSize(unsigned int) */

undefined4 __thiscall MCDataStream::getRequestedSize(MCDataStream *this,uint param_1)

{
  MCDataStream *pMVar1;
  long lVar2;
  undefined4 uVar3;
  undefined8 uVar4;
  
  if (param_1 < 8) {
    lVar2 = (ulong)param_1 * 4;
    pMVar1 = this + (long)(int)lVar2 + 0x10;
    if (lVar2 != (int)lVar2) {
      pMVar1 = (MCDataStream *)((ulong)(this + lVar2 + 0x10) & 0xffffffffffff | 0x2bad000000000000);
    }
    uVar3 = *(undefined4 *)pMVar1;
  }
  else {
    if (_gMccDebug != '\0') {
      if (*(long *)(this + 0x38) == 0) {
        uVar4 = getStreamName(*(undefined4 *)this);
        *(undefined8 *)(this + 0x38) = uVar4;
      }
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                 "Request for size on stream %s instance %d is invalid");
      if (DAT_fffffe000c445029 != '\0') {
        if (*(long *)(this + 0x38) == 0) {
          uVar4 = getStreamName(*(undefined4 *)this);
          *(undefined8 *)(this + 0x38) = uVar4;
        }
        func_0xfffffe000bb86ffc("%s:%d: Request for size on stream %s instance %d is invalid\n");
      }
    }
    uVar3 = 0;
  }
  return uVar3;
}



// ==== [TEST/DEBUG] getAssignedSize @ 0xfffffe000980d87c ====
// Size: 12 bytes

/* MCDataStream::getAssignedSize() */

undefined4 __thiscall MCDataStream::getAssignedSize(MCDataStream *this)

{
  return *(undefined4 *)(this + 0x30);
}



// ==== [TEST/DEBUG] getStreamId @ 0xfffffe000980d888 ====
// Size: 12 bytes

/* MCDataStream::getStreamId() */

undefined4 __thiscall MCDataStream::getStreamId(MCDataStream *this)

{
  return *(undefined4 *)this;
}



// ==== [TEST/DEBUG] getStreamName @ 0xfffffe000980d894 ====
// Size: 124 bytes

/* MCDataStream::getStreamName(MCDataStreamId) */

char * MCDataStream::getStreamName(int param_1)

{
  int *piVar1;
  undefined8 *puVar2;
  char *pcVar3;
  
  if (param_1 == 0) {
    pcVar3 = "kISP_PyramidFusion";
  }
  else {
    puVar2 = &DAT_fffffe0008145068;
    do {
      pcVar3 = (char *)*puVar2;
      if (pcVar3 == (char *)0x0) {
        func_0xfffffe000b9d88cc(&noValue,0x50,"0x%x (UNDEFINED)");
        return &noValue;
      }
      piVar1 = (int *)(puVar2 + -1);
      puVar2 = puVar2 + 2;
    } while (*piVar1 != param_1);
  }
  return pcVar3;
}



// ==== [TEST/DEBUG] getDSIDCount @ 0xfffffe000980d910 ====
// Size: 20 bytes

/* MCDataStream::getDSIDCount() */

int __thiscall MCDataStream::getDSIDCount(MCDataStream *this)

{
  return (*(int *)(this + 8) - *(int *)(this + 4)) + 1;
}



// ==== [TEST/DEBUG] copyDSIDs @ 0xfffffe000980d924 ====
// Size: 88 bytes

/* MCDataStream::copyDSIDs(unsigned int*, unsigned int) */

undefined8 __thiscall MCDataStream::copyDSIDs(MCDataStream *this,uint *param_1,uint param_2)

{
  int iVar1;
  undefined8 uVar2;
  ulong uVar3;
  
  uVar2 = 0xe00002c2;
  if ((param_1 != (uint *)0x0) && (param_2 != 0)) {
    uVar3 = 0;
    iVar1 = *(int *)(this + 4);
    do {
      if ((*(int *)(this + 8) - *(int *)(this + 4)) + 1 <= uVar3) break;
      param_1[uVar3] = iVar1 + (int)uVar3;
      uVar3 = uVar3 + 1;
    } while (param_2 != uVar3);
    uVar2 = 0;
  }
  return uVar2;
}



// ==== [TEST/DEBUG] setDataStreamFlags @ 0xfffffe000980d97c ====
// Size: 20 bytes

/* MCDataStream::setDataStreamFlags(unsigned int) */

void __thiscall MCDataStream::setDataStreamFlags(MCDataStream *this,uint param_1)

{
  *(uint *)(this + 0x40) = *(uint *)(this + 0x40) | param_1;
  return;
}



// ==== [TEST/DEBUG] clearDataStreamFlags @ 0xfffffe000980d990 ====
// Size: 20 bytes

/* MCDataStream::clearDataStreamFlags(unsigned int) */

void __thiscall MCDataStream::clearDataStreamFlags(MCDataStream *this,uint param_1)

{
  *(uint *)(this + 0x40) = *(uint *)(this + 0x40) & (param_1 ^ 0xffffffff);
  return;
}



// ==== [TEST/DEBUG] getDataStreamFlags @ 0xfffffe000980d9a4 ====
// Size: 12 bytes

/* MCDataStream::getDataStreamFlags() */

undefined4 __thiscall MCDataStream::getDataStreamFlags(MCDataStream *this)

{
  return *(undefined4 *)(this + 0x40);
}



// ==== [TEST/DEBUG] MetaClass @ 0xfffffe000980d9b0 ====
// Size: 72 bytes

/* AppleMCCUserClientV2::MetaClass::MetaClass() */

void __thiscall AppleMCCUserClientV2::MetaClass::MetaClass(MetaClass *this)

{
  undefined8 *puVar1;
  
  puVar1 = (undefined8 *)
           func_0xfffffe000bb10848(this,"AppleMCCUserClientV2",PTR_DAT_fffffe00081414b8,0xe0);
  *puVar1 = &DAT_fffffe0008145e38;
  return;
}



// ==== [TEST/DEBUG] ~MetaClass @ 0xfffffe000980d9f8 ====
// Size: 8 bytes

/* WARNING: Control flow encountered bad instruction data */
/* AppleMCCUserClientV2::MetaClass::~MetaClass() */

void __thiscall AppleMCCUserClientV2::MetaClass::~MetaClass(MetaClass *this)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] AppleMCCUserClientV2 @ 0xfffffe000980da00 ====
// Size: 52 bytes

/* AppleMCCUserClientV2::AppleMCCUserClientV2(OSMetaClass const*) */

void __thiscall
AppleMCCUserClientV2::AppleMCCUserClientV2(AppleMCCUserClientV2 *this,OSMetaClass *param_1)

{
  undefined8 *puVar1;
  
  puVar1 = (undefined8 *)func_0xfffffe000bc33004();
  *puVar1 = &DAT_fffffe0008145490;
  return;
}



// ==== [TEST/DEBUG] AppleMCCUserClientV2 @ 0xfffffe000980da34 ====
// Size: 52 bytes

/* AppleMCCUserClientV2::AppleMCCUserClientV2(OSMetaClass const*) */

void __thiscall
AppleMCCUserClientV2::AppleMCCUserClientV2(AppleMCCUserClientV2 *this,OSMetaClass *param_1)

{
  undefined8 *puVar1;
  
  puVar1 = (undefined8 *)func_0xfffffe000bc33004();
  *puVar1 = &DAT_fffffe0008145490;
  return;
}



// ==== [TEST/DEBUG] ~AppleMCCUserClientV2 @ 0xfffffe000980da68 ====
// Size: 8 bytes

/* WARNING: Control flow encountered bad instruction data */
/* AppleMCCUserClientV2::~AppleMCCUserClientV2() */

void __thiscall AppleMCCUserClientV2::~AppleMCCUserClientV2(AppleMCCUserClientV2 *this)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] ~AppleMCCUserClientV2 @ 0xfffffe000980da70 ====
// Size: 8 bytes

/* WARNING: Control flow encountered bad instruction data */
/* AppleMCCUserClientV2::~AppleMCCUserClientV2() */

void __thiscall AppleMCCUserClientV2::~AppleMCCUserClientV2(AppleMCCUserClientV2 *this)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] ~AppleMCCUserClientV2 @ 0xfffffe000980da78 ====
// Size: 68 bytes

/* WARNING: Control flow encountered bad instruction data */
/* AppleMCCUserClientV2::~AppleMCCUserClientV2() */

void __thiscall AppleMCCUserClientV2::~AppleMCCUserClientV2(AppleMCCUserClientV2 *this)

{
  code *pcVar1;
  ulong unaff_x30;
  
  func_0xfffffe000bc3305c();
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980dab8);
    (*pcVar1)();
  }
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] operator.delete @ 0xfffffe000980dabc ====
// Size: 24 bytes

/* WARNING: Control flow encountered bad instruction data */
/* AppleMCCUserClientV2::operator delete(void*, unsigned long) */

void AppleMCCUserClientV2::operator_delete(void *param_1,ulong param_2)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getMetaClass @ 0xfffffe000980dad4 ====
// Size: 16 bytes

/* AppleMCCUserClientV2::getMetaClass() const */

undefined1 * AppleMCCUserClientV2::getMetaClass(void)

{
  return &gMetaClass;
}



// ==== [TEST/DEBUG] MetaClass @ 0xfffffe000980dae4 ====
// Size: 72 bytes

/* AppleMCCUserClientV2::MetaClass::MetaClass() */

void __thiscall AppleMCCUserClientV2::MetaClass::MetaClass(MetaClass *this)

{
  undefined8 *puVar1;
  
  puVar1 = (undefined8 *)
           func_0xfffffe000bb10848(this,"AppleMCCUserClientV2",PTR_DAT_fffffe00081414b8,0xe0);
  *puVar1 = &DAT_fffffe0008145e38;
  return;
}



// ==== [TEST/DEBUG] alloc @ 0xfffffe000980db2c ====
// Size: 104 bytes

/* AppleMCCUserClientV2::MetaClass::alloc() const */

undefined8 AppleMCCUserClientV2::MetaClass::alloc(void)

{
  undefined8 uVar1;
  undefined8 *puVar2;
  
  uVar1 = func_0xfffffe000bb14298(&AppleMCCUserClientV2_ktv,0xe0);
  puVar2 = (undefined8 *)func_0xfffffe000bc33004(uVar1,&AppleMCCUserClientV2::gMetaClass);
  *puVar2 = &DAT_fffffe0008145490;
  func_0xfffffe000bb11e90(&AppleMCCUserClientV2::gMetaClass);
  return uVar1;
}



// ==== [TEST/DEBUG] operator.new @ 0xfffffe000980db94 ====
// Size: 20 bytes

/* WARNING: Control flow encountered bad instruction data */
/* AppleMCCUserClientV2::operator new(unsigned long) */

void * __thiscall AppleMCCUserClientV2::operator_new(AppleMCCUserClientV2 *this,ulong param_1)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] AppleMCCUserClientV2 @ 0xfffffe000980dba8 ====
// Size: 88 bytes

/* AppleMCCUserClientV2::AppleMCCUserClientV2() */

AppleMCCUserClientV2 * __thiscall
AppleMCCUserClientV2::AppleMCCUserClientV2(AppleMCCUserClientV2 *this)

{
  undefined8 *puVar1;
  
  puVar1 = (undefined8 *)func_0xfffffe000bc33004(this,&gMetaClass);
  *puVar1 = &DAT_fffffe0008145490;
  func_0xfffffe000bb11e90(&gMetaClass);
  return this;
}



// ==== [TEST/DEBUG] AppleMCCUserClientV2 @ 0xfffffe000980dc00 ====
// Size: 88 bytes

/* AppleMCCUserClientV2::AppleMCCUserClientV2() */

AppleMCCUserClientV2 * __thiscall
AppleMCCUserClientV2::AppleMCCUserClientV2(AppleMCCUserClientV2 *this)

{
  undefined8 *puVar1;
  
  puVar1 = (undefined8 *)func_0xfffffe000bc33004(this,&gMetaClass);
  *puVar1 = &DAT_fffffe0008145490;
  func_0xfffffe000bb11e90(&gMetaClass);
  return this;
}



// ==== [TEST/DEBUG] initWithTask @ 0xfffffe000980dc58 ====
// Size: 268 bytes

/* AppleMCCUserClientV2::initWithTask(task*, void*, unsigned int, OSDictionary*) */

undefined8 __thiscall
AppleMCCUserClientV2::initWithTask
          (AppleMCCUserClientV2 *this,task *param_1,void *param_2,uint param_3,OSDictionary *param_4
          )

{
  code *pcVar1;
  int iVar2;
  undefined8 uVar3;
  long *plVar4;
  ulong unaff_x30;
  
  uVar3 = func_0xfffffe000b450d44();
  plVar4 = (long *)func_0xfffffe000bc33a5c(uVar3,"com.apple.private.mcc.datacollection-access");
  if (plVar4 == (long *)**(long **)PTR_DAT_fffffe0008141560) {
    this[0xd9] = (AppleMCCUserClientV2)0x1;
  }
  if (plVar4 != (long *)0x0) {
    (**(code **)(*plVar4 + 0x28))();
  }
  iVar2 = func_0xfffffe000bc332a4(param_2,"root");
  if (((iVar2 != 0) || (iVar2 = func_0xfffffe000bcb3cb0(0), iVar2 == 0)) &&
     (((byte)this[0xd9] & 1) == 0)) {
    return 0;
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980dd58);
    (*pcVar1)();
  }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980dd60. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
  uVar3 = (**(code **)(PTR_DAT_fffffe00081414f0 + 0x920))
                    (this,param_1,param_2,param_3,param_4,PTR_DAT_fffffe00081414f0 + 0x920);
  return uVar3;
}



// ==== [TEST/DEBUG] clientClose @ 0xfffffe000980dd64 ====
// Size: 184 bytes

/* AppleMCCUserClientV2::clientClose() */

undefined8 __thiscall AppleMCCUserClientV2::clientClose(AppleMCCUserClientV2 *this)

{
  undefined8 uVar1;
  long *plVar2;
  
  uVar1 = (**(code **)(*(long *)this + 0x6b0))();
  plVar2 = (long *)func_0xfffffe000bb10a08(uVar1,0x10000005448e48);
  if ((((byte)this[0xd8] & 1) != 0) && (plVar2 != (long *)0x0)) {
    (**(code **)(*plVar2 + 0x918))();
    this[0xd8] = (AppleMCCUserClientV2)0x0;
  }
  (**(code **)(*(long *)this + 0x630))(this,0);
  return 0;
}



// ==== [TEST/DEBUG] dumpDataStream @ 0xfffffe000980de1c ====
// Size: 352 bytes

/* AppleMCCUserClientV2::dumpDataStream(MCDataStreamId, dataStreamInfo*) */

undefined8 __thiscall
AppleMCCUserClientV2::dumpDataStream
          (AppleMCCUserClientV2 *this,undefined8 param_2,undefined8 param_3)

{
  undefined8 uVar1;
  AppleMemCacheControllerV2 *pAVar2;
  char *pcVar3;
  
  uVar1 = (**(code **)(*(long *)this + 0x6b0))();
  pAVar2 = (AppleMemCacheControllerV2 *)func_0xfffffe000bb10a08(uVar1,0x10000005448e48);
  if ((uint)param_2 < 0x42) {
    uVar1 = AppleMemCacheControllerV2::copyDataStreamInfo(pAVar2,param_2,param_3);
    if ((int)uVar1 == -0x1ffffd10 || (int)uVar1 == 0) {
      return uVar1;
    }
    if (_gMccDebug == '\0') {
      return uVar1;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
               "Failed to get info about streamId %d. rc:0x%x\n");
    if (DAT_fffffe000c445029 == '\0') {
      return uVar1;
    }
    pcVar3 = "%s:%d: Failed to get info about streamId %d. rc:0x%x\n\n";
  }
  else {
    uVar1 = 0xe00002c2;
    if (_gMccDebug == '\0') {
      return 0xe00002c2;
    }
    func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Unsupported streamId %u.\n");
    if (DAT_fffffe000c445029 == '\0') {
      return 0xe00002c2;
    }
    pcVar3 = "%s:%d: Unsupported streamId %u.\n\n";
  }
  func_0xfffffe000bb86ffc(pcVar3);
  return uVar1;
}



// ==== [TEST/DEBUG] dumpDataStreams @ 0xfffffe000980df7c ====
// Size: 128 bytes

/* AppleMCCUserClientV2::dumpDataStreams(dataStreamInfo*, unsigned int*) */

undefined8 __thiscall
AppleMCCUserClientV2::dumpDataStreams
          (AppleMCCUserClientV2 *this,dataStreamInfo *param_1,uint *param_2)

{
  int iVar1;
  ulong uVar2;
  
  uVar2 = 0;
  do {
    if (*param_2 <= uVar2) break;
    iVar1 = dumpDataStream(this,uVar2,param_1);
    if (iVar1 != 0) {
      *(undefined8 *)(param_1 + 0x58) = 0;
      *(undefined8 *)(param_1 + 0x50) = 0;
      *(undefined8 *)(param_1 + 0x68) = 0;
      *(undefined8 *)(param_1 + 0x60) = 0;
      *(undefined8 *)(param_1 + 0x38) = 0;
      *(undefined8 *)(param_1 + 0x30) = 0;
      *(undefined8 *)(param_1 + 0x48) = 0;
      *(undefined8 *)(param_1 + 0x40) = 0;
      *(undefined8 *)(param_1 + 0x18) = 0;
      *(undefined8 *)(param_1 + 0x10) = 0;
      *(undefined8 *)(param_1 + 0x28) = 0;
      *(undefined8 *)(param_1 + 0x20) = 0;
      *(undefined8 *)(param_1 + 8) = 0;
      *(undefined8 *)param_1 = 0;
    }
    uVar2 = uVar2 + 1;
    param_1 = param_1 + 0x70;
  } while (uVar2 != 0x42);
  *param_2 = (uint)uVar2;
  return 0;
}



// ==== [TEST/DEBUG] externalMethod @ 0xfffffe000980dffc ====
// Size: 404 bytes

/* WARNING: Removing unreachable block (ram,0xfffffe000980eb04) */
/* AppleMCCUserClientV2::externalMethod(unsigned int, IOExternalMethodArguments*,
   IOExternalMethodDispatch*, OSObject*, void*) */

undefined8
AppleMCCUserClientV2::externalMethod
          (uint param_1,IOExternalMethodArguments *param_2,IOExternalMethodDispatch *param_3,
          OSObject *param_4,void *param_5)

{
  code *pcVar1;
  uint uVar2;
  AppleMCCUserClientV2 *this;
  undefined8 uVar3;
  long *plVar4;
  long *plVar5;
  dataStreamInfo *pdVar6;
  undefined4 uVar7;
  undefined4 uVar8;
  IOExternalMethodDispatch *pIVar9;
  uint uVar10;
  int iVar11;
  ulong unaff_x30;
  undefined *local_68;
  IOExternalMethodArguments *local_60;
  undefined8 uStack_58;
  
  this = (AppleMCCUserClientV2 *)(ulong)param_1;
  uVar3 = (**(code **)(*(long *)this + 0x6b0))();
  plVar4 = (long *)func_0xfffffe000bb10a08(uVar3,0x10000005448e48);
  if (plVar4 == (long *)0x0) {
    return 0xe00002c0;
  }
  if ((4 < _gMccDebug) &&
     (func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Received request with selector %d\n"),
     DAT_fffffe000c445029 != '\0')) {
    local_68 = (undefined *)0x8d;
    local_60 = param_2;
    func_0xfffffe000bb86ffc("%s:%d: Received request with selector %d\n\n");
  }
  if (0x15 < (int)param_2 - 1U) {
    if (_gMccDebug == 0) {
      return 0xe00002c7;
    }
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Received unsupported selector %d\n");
    if (DAT_fffffe000c445029 != '\0') {
      local_68 = (undefined *)0x157;
      local_60 = param_2;
      func_0xfffffe000bb86ffc("%s:%d: Received unsupported selector %d\n\n");
      return 0xe00002c7;
    }
    return 0xe00002c7;
  }
  switch((int)param_2) {
  default:
    if ((*(int *)(param_3 + 0x28) == 1) && (*(int *)(param_3 + 0x50) == 1)) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e174);
        (*pcVar1)();
      }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980e17c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      uVar3 = (**(code **)(*plVar4 + 0x8d0))
                        (plVar4,**(undefined4 **)(param_3 + 0x20),*(undefined8 *)(param_3 + 0x48),
                         (undefined8 *)(*plVar4 + 0x8d0));
      return uVar3;
    }
    break;
  case 2:
    if (*(uint *)(param_3 + 0x60) < 8) {
      return 0xe0000001;
    }
    uStack_58 = (code *)CONCAT44(*(uint *)(param_3 + 0x60) >> 3,(undefined4)uStack_58);
    uVar3 = (**(code **)(*plVar4 + 0x8c0))
                      (plVar4,(long)&uStack_58 + 4,*(undefined8 *)(param_3 + 0x58));
    goto code_r0xfffffe000980e54c;
  case 3:
    if ((*(int *)(param_3 + 0x28) == 1) && (*(int *)(param_3 + 0x50) == 1)) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e3d4);
        (*pcVar1)();
      }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980e3dc. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      uVar3 = (**(code **)(*plVar4 + 0x8d8))
                        (plVar4,**(undefined4 **)(param_3 + 0x20),*(undefined8 *)(param_3 + 0x48),
                         (undefined8 *)(*plVar4 + 0x8d8));
      return uVar3;
    }
    break;
  case 4:
    if (*(uint *)(param_3 + 0x60) < 8) {
      return 0xe0000001;
    }
    uStack_58 = (code *)CONCAT44(*(uint *)(param_3 + 0x60) >> 3,(undefined4)uStack_58);
    uVar3 = (**(code **)(*plVar4 + 0x8c8))
                      (plVar4,(long)&uStack_58 + 4,*(undefined8 *)(param_3 + 0x58));
code_r0xfffffe000980e54c:
    iVar11 = uStack_58._4_4_ << 3;
code_r0xfffffe000980e558:
    *(int *)(param_3 + 0x60) = iVar11;
    return uVar3;
  case 5:
    if ((*(int *)(param_3 + 0x28) == 1) && (0x6f < *(uint *)(param_3 + 0x60))) {
      uVar3 = dumpDataStream(this,**(undefined4 **)(param_3 + 0x20),*(undefined8 *)(param_3 + 0x58))
      ;
      *(undefined4 *)(param_3 + 0x60) = 0x70;
      return uVar3;
    }
    break;
  case 6:
    plVar4 = *(long **)(param_3 + 0x68);
    if (plVar4 != (long *)0x0) {
      uStack_58._4_4_ = *(uint *)(param_3 + 0x70) / 0x70;
      uVar3 = (**(code **)(*plVar4 + 0x218))(plVar4,0);
      if ((int)uVar3 == 0) {
        plVar5 = (long *)(**(code **)(*plVar4 + 0x228))(plVar4,0);
        if (plVar5 == (long *)0x0) {
          if ((_gMccDebug != 0) &&
             (func_0xfffffe000bb5d0b4
                        (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                         "Failed to map memory descriptor to copy data stream info\n"),
             DAT_fffffe000c445029 != '\0')) {
            local_68 = (undefined *)0xd0;
            func_0xfffffe000bb86ffc
                      ("%s:%d: Failed to map memory descriptor to copy data stream info\n\n");
          }
        }
        else {
          pdVar6 = (dataStreamInfo *)(**(code **)(*plVar5 + 0x138))();
          dumpDataStreams(this,pdVar6,(uint *)((long)&uStack_58 + 4));
          *(uint *)(param_3 + 0x70) = uStack_58._4_4_ * 0x70;
          (**(code **)(*plVar5 + 0x168))(*plVar5 + 0x168,plVar5);
          (**(code **)(*plVar5 + 0x28))(plVar5);
        }
        (**(code **)(*plVar4 + 0x220))(plVar4,0);
        return uVar3;
      }
      if (_gMccDebug != 0) {
        func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                   "Memory descriptor prepare failure. rc:0x%x\n");
        if (DAT_fffffe000c445029 != '\0') {
          local_68 = (undefined *)0xd5;
          local_60 = (IOExternalMethodArguments *)uVar3;
          func_0xfffffe000bb86ffc("%s:%d: Memory descriptor prepare failure. rc:0x%x\n\n");
          return uVar3;
        }
        return uVar3;
      }
      return uVar3;
    }
    if (*(uint *)(param_3 + 0x60) < 0x70) {
      return 0xe0000001;
    }
    uStack_58._4_4_ = *(uint *)(param_3 + 0x60) / 0x70;
    dumpDataStreams(this,*(dataStreamInfo **)(param_3 + 0x58),(uint *)((long)&uStack_58 + 4));
    uVar3 = 0;
    iVar11 = uStack_58._4_4_ * 0x70;
    goto code_r0xfffffe000980e558;
  case 7:
    if (*(uint *)(param_3 + 0x38) < 0x10) {
      return 0xe00002c2;
    }
    if (0x41 < **(uint **)(param_3 + 0x30)) {
      return 0xe00002c2;
    }
    goto code_r0xfffffe000980e7a0;
  case 8:
    if (*(uint *)(param_3 + 0x38) < 0x10) {
      return 0xe00002c2;
    }
    if (0x41 < **(uint **)(param_3 + 0x30)) {
      return 0xe00002c2;
    }
    (*(uint **)(param_3 + 0x30))[1] = 0;
code_r0xfffffe000980e7a0:
    if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
      pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e7cc);
      (*pcVar1)();
    }
    uVar3 = (**(code **)(*plVar4 + 0x6b8))();
    uVar3 = func_0xfffffe000bbe7968(&stack0xffffffffffffffc8,uVar3,&stack0xffffffffffffffb0);
    return uVar3;
  case 9:
    if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
      pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e914);
      (*pcVar1)();
    }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980e91c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
    uVar3 = (**(code **)(*plVar4 + 0x898))(plVar4,(undefined8 *)(*plVar4 + 0x898));
    return uVar3;
  case 10:
    if (*(int *)(param_3 + 0x28) == 2) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e350);
        (*pcVar1)();
      }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980e358. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      uVar3 = (**(code **)(*plVar4 + 0x8b8))
                        (plVar4,**(undefined4 **)(param_3 + 0x20),
                         *(undefined8 *)(*(undefined4 **)(param_3 + 0x20) + 2),
                         (undefined8 *)(*plVar4 + 0x8b8));
      return uVar3;
    }
    break;
  case 0xb:
    if (*(int *)(param_3 + 0x28) == 2) {
      uVar7 = **(undefined4 **)(param_3 + 0x20);
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e8b4);
        (*pcVar1)();
      }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980e8bc. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      uVar3 = (**(code **)(*plVar4 + 0x8b0))
                        (plVar4,uVar7,uVar7,(*(undefined4 **)(param_3 + 0x20))[2],
                         (undefined8 *)(*plVar4 + 0x8b0));
      return uVar3;
    }
    break;
  case 0xc:
    if (*(int *)(param_3 + 0x28) == 2) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e254);
        (*pcVar1)();
      }
      uVar3 = (**(code **)(*plVar4 + 0x6b8))
                        (plVar4,**(undefined4 **)(param_3 + 0x20),
                         (*(undefined4 **)(param_3 + 0x20))[2]);
      uVar3 = func_0xfffffe000bbe7968(&stack0xffffffffffffffc8,uVar3,&stack0xffffffffffffffb0);
      return uVar3;
    }
    break;
  case 0xd:
    if (*(int *)(param_3 + 0x28) == 1) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e2e0);
        (*pcVar1)();
      }
      uVar3 = (**(code **)(*plVar4 + 0x6b8))();
      uVar3 = func_0xfffffe000bbe7968(&stack0xffffffffffffffc8,uVar3,&stack0xffffffffffffffb0);
      return uVar3;
    }
    break;
  case 0xe:
    if (((byte)this[0xd9] & 1) == 0) {
      return 0xe00002e2;
    }
    if (*(int *)(param_3 + 0x28) == 0) {
      uVar7 = 0;
    }
    else {
      uVar7 = **(undefined4 **)(param_3 + 0x20);
      if (*(int *)(param_3 + 0x28) != 1) {
        uVar8 = (*(undefined4 **)(param_3 + 0x20))[2];
        goto code_r0xfffffe000980eb70;
      }
    }
    uVar8 = 0;
code_r0xfffffe000980eb70:
    uVar3 = (**(code **)(*plVar4 + 0x910))(plVar4,uVar7,uVar8);
    if ((int)uVar3 == 0) {
      this[0xd8] = (AppleMCCUserClientV2)0x1;
      return uVar3;
    }
    return uVar3;
  case 0xf:
    if (((byte)this[0xd8] & 1) == 0) {
      return 0xe00002e2;
    }
    uVar3 = (**(code **)(*plVar4 + 0x918))(plVar4);
    this[0xd8] = (AppleMCCUserClientV2)0x0;
    return uVar3;
  case 0x10:
    if (((byte)this[0xd9] & 1) != 0) {
      uVar2 = (**(code **)(*plVar4 + 0x920))(plVar4);
      pIVar9 = param_3 + 0x60;
      uVar10 = *(uint *)pIVar9;
      if (uVar2 < *(uint *)pIVar9) {
        *(uint *)pIVar9 = uVar2;
        uVar10 = uVar2;
      }
      if (uVar10 != 0) {
        if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
          pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e484);
          (*pcVar1)();
        }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980e48c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
        uVar3 = (**(code **)(*plVar4 + 0x928))
                          (plVar4,*(undefined8 *)(param_3 + 0x58),pIVar9,
                           (undefined8 *)(*plVar4 + 0x928));
        return uVar3;
      }
    }
    return 0xe00002e2;
  case 0x11:
    if (*(int *)(param_3 + 0x50) == 2) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e1cc);
        (*pcVar1)();
      }
      uVar3 = (**(code **)(*plVar4 + 0x6b8))();
      local_68 = PTR_DAT_fffffe00081414b0;
      local_60 = (IOExternalMethodArguments *)0x40000000;
      uStack_58 = ____ZN25AppleMemCacheControllerV212getCacheSizeEPjS0__block_invoke;
      uVar3 = func_0xfffffe000bbe7968(&stack0xffffffffffffffb0,uVar3,&local_68);
      return uVar3;
    }
    break;
  case 0x12:
    if (*(int *)(param_3 + 0x28) == 1) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e5a8);
        (*pcVar1)();
      }
      uVar3 = (**(code **)(*plVar4 + 0x6b8))(plVar4,**(undefined4 **)(param_3 + 0x20),1);
      uVar3 = func_0xfffffe000bbe7968(&stack0xffffffffffffffc8,uVar3,&stack0xffffffffffffffb0);
      return uVar3;
    }
    break;
  case 0x13:
    if (*(int *)(param_3 + 0x28) == 1) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e838);
        (*pcVar1)();
      }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980e840. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      uVar3 = (**(code **)(*plVar4 + 0x940))
                        (plVar4,**(undefined4 **)(param_3 + 0x20),(undefined8 *)(*plVar4 + 0x940));
      return uVar3;
    }
    break;
  case 0x14:
    if (*(int *)(param_3 + 0x28) == 1) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e9ec);
        (*pcVar1)();
      }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980e9f4. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      uVar3 = (**(code **)(*plVar4 + 0x948))
                        (plVar4,**(undefined4 **)(param_3 + 0x20),(undefined8 *)(*plVar4 + 0x948));
      return uVar3;
    }
    break;
  case 0x15:
    if (*(int *)(param_3 + 0x28) == 1) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e614);
        (*pcVar1)();
      }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980e61c. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      uVar3 = (**(code **)(*plVar4 + 0x960))
                        (plVar4,**(undefined4 **)(param_3 + 0x20),(undefined8 *)(*plVar4 + 0x960));
      return uVar3;
    }
    break;
  case 0x16:
    if (*(int *)(param_3 + 0x28) == 1) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0xfffffe000980e740);
        (*pcVar1)();
      }
                    /* WARNING: Could not recover jumptable at 0xfffffe000980e748. Too many branches
                        */
                    /* WARNING: Treating indirect jump as call */
      uVar3 = (**(code **)(*plVar4 + 0x958))
                        (plVar4,**(undefined4 **)(param_3 + 0x20),(undefined8 *)(*plVar4 + 0x958));
      return uVar3;
    }
  }
  return 0xe0000001;
}



// ==== [TEST/DEBUG] clientMemoryForType @ 0xfffffe000980ec54 ====
// Size: 596 bytes

/* AppleMCCUserClientV2::clientMemoryForType(unsigned int, unsigned int*, IOMemoryDescriptor**) */

undefined8 __thiscall
AppleMCCUserClientV2::clientMemoryForType
          (AppleMCCUserClientV2 *this,uint param_1,uint *param_2,IOMemoryDescriptor **param_3)

{
  undefined8 uVar1;
  long *plVar2;
  IOMemoryDescriptor *pIVar3;
  
  uVar1 = (**(code **)(*(long *)this + 0x6b0))();
  plVar2 = (long *)func_0xfffffe000bb10a08(uVar1,0x10000005448e48);
  if (param_3 == (IOMemoryDescriptor **)0x0) {
    uVar1 = 0xe00002c2;
    if ((_gMccDebug != '\0') &&
       (func_0xfffffe000bb5d0b4
                  (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Mem descriptor pointer is null\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: Mem descriptor pointer is null\n\n");
      uVar1 = 0xe00002c2;
    }
  }
  else if (plVar2 == (long *)0x0) {
    uVar1 = 0xe00002c0;
    if ((_gMccDebug != '\0') &&
       (func_0xfffffe000bb5d0b4(&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"No device\n"),
       DAT_fffffe000c445029 != '\0')) {
      func_0xfffffe000bb86ffc("%s:%d: No device\n\n");
      uVar1 = 0xe00002c0;
    }
  }
  else if (param_1 == 1) {
    if (((byte)this[0xd8] & 1) == 0) {
      uVar1 = 0xe00002e2;
      if ((_gMccDebug != '\0') &&
         (func_0xfffffe000bb5d0b4
                    (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,
                     "This process didn\'t enable data collection\n"), DAT_fffffe000c445029 != '\0')
         ) {
        func_0xfffffe000bb86ffc("%s:%d: This process didn\'t enable data collection\n\n");
        uVar1 = 0xe00002e2;
      }
    }
    else {
      pIVar3 = (IOMemoryDescriptor *)(**(code **)(*plVar2 + 0x908))();
      uVar1 = 0;
      *param_3 = pIVar3;
    }
  }
  else {
    uVar1 = 0xe00002bd;
    if (_gMccDebug != '\0') {
      func_0xfffffe000bb5d0b4
                (&MACH_HEADER,PTR_DAT_fffffe0008141520,0,"Received unsupported type %d\n");
      if (DAT_fffffe000c445029 != '\0') {
        func_0xfffffe000bb86ffc("%s:%d: Received unsupported type %d\n\n");
      }
    }
  }
  return uVar1;
}



// ==== [TEST/DEBUG] ~MetaClass @ 0xfffffe000980eea8 ====
// Size: 8 bytes

/* WARNING: Control flow encountered bad instruction data */
/* AppleMCCUserClientV2::MetaClass::~MetaClass() */

void __thiscall AppleMCCUserClientV2::MetaClass::~MetaClass(MetaClass *this)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _GLOBAL__sub_I_AppleMCCUserClient.cpp @ 0xfffffe000980eeb0 ====
// Size: 4 bytes

void _GLOBAL__sub_I_AppleMCCUserClient_cpp(void)

{
  undefined8 *puVar1;
  
  puVar1 = (undefined8 *)
           func_0xfffffe000bb10848
                     (&AppleMCCUserClientV2::gMetaClass,"AppleMCCUserClientV2",
                      PTR_DAT_fffffe00081414b8,0xe0);
  *puVar1 = &DAT_fffffe0008145e38;
  return;
}



// ==== [TEST/DEBUG] FUN_fffffe000980eeb4 @ 0xfffffe000980eeb4 ====
// Size: 76 bytes

void FUN_fffffe000980eeb4(void)

{
  undefined8 *puVar1;
  
  puVar1 = (undefined8 *)
           func_0xfffffe000bb10848
                     (&AppleMCCUserClientV2::gMetaClass,"AppleMCCUserClientV2",
                      PTR_DAT_fffffe00081414b8,0xe0);
  *puVar1 = &DAT_fffffe0008145e38;
  return;
}



// ==== [TEST/DEBUG] create @ 0xfffffe000980ef68 ====
// Size: 40 bytes

/* MemCacheEvent::create(MCClient*, MCDataStreamId, unsigned int) [clone .cold.1] */

void MemCacheEvent::create(void)

{
                    /* WARNING: Subroutine does not return */
  _OUTLINED_FUNCTION_0(0x4f);
}



// ==== [TEST/DEBUG] notifyClients @ 0xfffffe000980f0f8 ====
// Size: 40 bytes

/* AppleMemCacheControllerV2::notifyClients(void*, MCDataStreamId, unsigned int) [clone .cold.1] */

void AppleMemCacheControllerV2::notifyClients(void)

{
                    /* WARNING: Subroutine does not return */
  _OUTLINED_FUNCTION_0(0x274);
}



// ==== [TEST/DEBUG] notifyClients @ 0xfffffe000980f120 ====
// Size: 40 bytes

/* AppleMemCacheControllerV2::notifyClients(void*, MCDataStreamId, unsigned int) [clone .cold.2] */

void AppleMemCacheControllerV2::notifyClients(void)

{
                    /* WARNING: Subroutine does not return */
  _OUTLINED_FUNCTION_0(0x27a);
}



// ==== [TEST/DEBUG] copyMCStreams @ 0xfffffe000980f308 ====
// Size: 56 bytes

/* AppleMemCacheControllerV2::copyMCStreams(MCDataStreamConfig**, unsigned int*) [clone .cold.1] */

void AppleMemCacheControllerV2::copyMCStreams(MCDataStreamConfig **param_1,uint *param_2)

{
  func_0xfffffe000bcf8114("\"%s: \" \"Unexpected input parameters\" @%s:%d");
  return;
}



// ==== [TEST/DEBUG] ___ZN25AppleMemCacheControllerV218copyDataStreamInfoE14MCDataStreamIdP14dataStreamInfo_block_invoke.cold.1 @ 0xfffffe000980f340 ====
// Size: 56 bytes

void ___ZN25AppleMemCacheControllerV218copyDataStreamInfoE14MCDataStreamIdP14dataStreamInfo_block_invoke_cold_1
               (void)

{
  func_0xfffffe000bcf8114("\"%s: \" \"Failed to create Cmd object\" @%s:%d");
  return;
}



// ==== [TEST/DEBUG] setDataStreamConfig @ 0xfffffe000980f5f8 ====
// Size: 44 bytes

/* MCPolicyMgr::setDataStreamConfig() [clone .cold.1] */

void MCPolicyMgr::setDataStreamConfig(void)

{
  func_0xfffffe000bcf8114("\"Data streams per group exceeded the limit\\n\" @%s:%d");
  return;
}



// ==== [TEST/DEBUG] setDataStreamConfig @ 0xfffffe000980f624 ====
// Size: 24 bytes

/* MCPolicyMgr::setDataStreamConfig() [clone .cold.2] */

void MCPolicyMgr::setDataStreamConfig(void)

{
  _OUTLINED_FUNCTION_1(0x15e);
  func_0xfffffe000bcf8114
            (
            "\"Invalid datastream configuration parameters. _dsConfigArray:%s configEntryCount%d\\n\" @%s:%d"
            );
  return;
}



// ==== [TEST/DEBUG] setDataStreamConfig @ 0xfffffe000980f63c ====
// Size: 80 bytes

/* MCPolicyMgr::setDataStreamConfig() [clone .cold.3] */

void MCPolicyMgr::setDataStreamConfig(void)

{
  func_0xfffffe000bcf8114
            (
            "\"Invalid datastream configuration parameters. _dsConfigArray:%s configEntryCount%d\\n\" @%s:%d"
            );
  return;
}



// ==== [TEST/DEBUG] enableDataStream @ 0xfffffe000980f68c ====
// Size: 28 bytes

/* MCPolicyMgr::enableDataStream(MCDataStreamInfoObject*, MCDataStream**) [clone .cold.1] */

void MCPolicyMgr::enableDataStream(MCDataStreamInfoObject *param_1,MCDataStream **param_2)

{
  func_0xfffffe0008992d5c();
                    /* WARNING: Subroutine does not return */
  _OUTLINED_FUNCTION_0(0x1cf);
}



// ==== [TEST/DEBUG] enableDataStream @ 0xfffffe000980f6a8 ====
// Size: 28 bytes

/* MCPolicyMgr::enableDataStream(MCDataStreamInfoObject*, MCDataStream**) [clone .cold.2] */

void MCPolicyMgr::enableDataStream(MCDataStreamInfoObject *param_1,MCDataStream **param_2)

{
  func_0xfffffe0008992d5c();
                    /* WARNING: Subroutine does not return */
  _OUTLINED_FUNCTION_0(0x1e1);
}



// ==== [TEST/DEBUG] disableDataStream @ 0xfffffe000980f6c4 ====
// Size: 28 bytes

/* MCPolicyMgr::disableDataStream(MCDataStream*) [clone .cold.1] */

void MCPolicyMgr::disableDataStream(MCDataStream *param_1)

{
  MCDataStream::getStreamId(param_1);
                    /* WARNING: Subroutine does not return */
  _OUTLINED_FUNCTION_0(0x1fb);
}



// ==== [TEST/DEBUG] disableDataStream @ 0xfffffe000980f6e0 ====
// Size: 28 bytes

/* MCPolicyMgr::disableDataStream(MCDataStream*) [clone .cold.2] */

void MCPolicyMgr::disableDataStream(MCDataStream *param_1)

{
  MCDataStream::getStreamId(param_1);
                    /* WARNING: Subroutine does not return */
  _OUTLINED_FUNCTION_0(0x201);
}



// ==== [TEST/DEBUG] getDataStreamCacheUsage @ 0xfffffe000980f6fc ====
// Size: 56 bytes

/* MCPolicyMgr::getDataStreamCacheUsage(MCDataStream*, unsigned long long*) [clone .cold.1] */

void MCPolicyMgr::getDataStreamCacheUsage(MCDataStream *param_1,ulonglong *param_2)

{
  func_0xfffffe000bcf8114("\"%s: \" \"Missing pointer to controller\" @%s:%d");
  return;
}



// ==== [TEST/DEBUG] evaluateDataStream @ 0xfffffe000980f74c ====
// Size: 52 bytes

/* MCPolicyMgr::evaluateDataStream(MCDataStream*) [clone .cold.1] */

void MCPolicyMgr::evaluateDataStream(MCDataStream *param_1)

{
  func_0xfffffe000bcf8114("\"Unexpected allocation policy(%d)\\n\" @%s:%d");
  return;
}



// ==== [TEST/DEBUG] initWithInfo @ 0xfffffe000980fdb0 ====
// Size: 56 bytes

/* MCDataStream::initWithInfo(MCDataStreamId, unsigned int) [clone .cold.1] */

void MCDataStream::initWithInfo(void)

{
  func_0xfffffe000bcf8114("\"Assert failed: %s\" @%s:%d");
  return;
}



// ==== [TEST/DEBUG] clientDied @ 0xfffffe000c65d138 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::clientDied() */

void IOUserClient::clientDied(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getService @ 0xfffffe000c65d148 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::getService() */

void IOUserClient::getService(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] initWithTask @ 0xfffffe000c65d150 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::initWithTask(task*, void*, unsigned int) */

void IOUserClient::initWithTask(task *param_1,void *param_2,uint param_3)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] connectClient @ 0xfffffe000c65d158 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::connectClient(IOUserClient*) */

void IOUserClient::connectClient(IOUserClient *param_1)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] clientHasPrivilege @ 0xfffffe000c65d160 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::clientHasPrivilege(void*, char const*) */

void IOUserClient::clientHasPrivilege(void *param_1,char *param_2)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] exportObjectToClient @ 0xfffffe000c65d168 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::exportObjectToClient(task*, OSObject*, OSObject**) */

void IOUserClient::exportObjectToClient(task *param_1,OSObject *param_2,OSObject **param_3)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] copyClientEntitlement @ 0xfffffe000c65d170 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::copyClientEntitlement(task*, char const*) */

void IOUserClient::copyClientEntitlement(task *param_1,char *param_2)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient0 @ 0xfffffe000c65d178 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient0() */

void IOUserClient::_RESERVEDIOUserClient0(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient1 @ 0xfffffe000c65d180 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient1() */

void IOUserClient::_RESERVEDIOUserClient1(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient2 @ 0xfffffe000c65d188 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient2() */

void IOUserClient::_RESERVEDIOUserClient2(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient3 @ 0xfffffe000c65d190 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient3() */

void IOUserClient::_RESERVEDIOUserClient3(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient4 @ 0xfffffe000c65d198 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient4() */

void IOUserClient::_RESERVEDIOUserClient4(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient5 @ 0xfffffe000c65d1a0 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient5() */

void IOUserClient::_RESERVEDIOUserClient5(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient6 @ 0xfffffe000c65d1a8 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient6() */

void IOUserClient::_RESERVEDIOUserClient6(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient7 @ 0xfffffe000c65d1b0 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient7() */

void IOUserClient::_RESERVEDIOUserClient7(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient8 @ 0xfffffe000c65d1b8 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient8() */

void IOUserClient::_RESERVEDIOUserClient8(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient9 @ 0xfffffe000c65d1c0 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient9() */

void IOUserClient::_RESERVEDIOUserClient9(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient10 @ 0xfffffe000c65d1c8 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient10() */

void IOUserClient::_RESERVEDIOUserClient10(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient11 @ 0xfffffe000c65d1d0 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient11() */

void IOUserClient::_RESERVEDIOUserClient11(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient12 @ 0xfffffe000c65d1d8 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient12() */

void IOUserClient::_RESERVEDIOUserClient12(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient13 @ 0xfffffe000c65d1e0 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient13() */

void IOUserClient::_RESERVEDIOUserClient13(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient14 @ 0xfffffe000c65d1e8 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient14() */

void IOUserClient::_RESERVEDIOUserClient14(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] _RESERVEDIOUserClient15 @ 0xfffffe000c65d1f0 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::_RESERVEDIOUserClient15() */

void IOUserClient::_RESERVEDIOUserClient15(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getExternalTrapForIndex @ 0xfffffe000c65d1f8 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::getExternalTrapForIndex(unsigned int) */

void IOUserClient::getExternalTrapForIndex(uint param_1)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getNotificationSemaphore @ 0xfffffe000c65d200 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::getNotificationSemaphore(unsigned int, semaphore**) */

void IOUserClient::getNotificationSemaphore(uint param_1,semaphore **param_2)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getTargetAndTrapForIndex @ 0xfffffe000c65d208 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::getTargetAndTrapForIndex(IOService**, unsigned int) */

void IOUserClient::getTargetAndTrapForIndex(IOService **param_1,uint param_2)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] registerNotificationPort @ 0xfffffe000c65d210 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::registerNotificationPort(ipc_port*, unsigned int, unsigned int) */

void IOUserClient::registerNotificationPort(ipc_port *param_1,uint param_2,uint param_3)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] registerNotificationPort @ 0xfffffe000c65d218 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::registerNotificationPort(ipc_port*, unsigned int, unsigned long long) */

void IOUserClient::registerNotificationPort(ipc_port *param_1,uint param_2,ulonglong param_3)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getExternalMethodForIndex @ 0xfffffe000c65d220 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::getExternalMethodForIndex(unsigned int) */

void IOUserClient::getExternalMethodForIndex(uint param_1)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getTargetAndMethodForIndex @ 0xfffffe000c65d228 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::getTargetAndMethodForIndex(IOService**, unsigned int) */

void IOUserClient::getTargetAndMethodForIndex(IOService **param_1,uint param_2)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getExternalAsyncMethodForIndex @ 0xfffffe000c65d230 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::getExternalAsyncMethodForIndex(unsigned int) */

void IOUserClient::getExternalAsyncMethodForIndex(uint param_1)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getAsyncTargetAndMethodForIndex @ 0xfffffe000c65d238 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::getAsyncTargetAndMethodForIndex(IOService**, unsigned int) */

void IOUserClient::getAsyncTargetAndMethodForIndex(IOService **param_1,uint param_2)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] free @ 0xfffffe000c65d240 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::free() */

void IOUserClient::free(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] init @ 0xfffffe000c65d248 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::init(OSDictionary*) */

void IOUserClient::init(OSDictionary *param_1)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] init @ 0xfffffe000c65d250 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient::init() */

void IOUserClient::init(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] Dispatch @ 0xfffffe000c65d258 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* IOUserClient::Dispatch(IORPC) */

void IOUserClient::Dispatch(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] IOUserClient @ 0xfffffe000c65d260 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* IOUserClient::IOUserClient(OSMetaClass const*) */

void __thiscall IOUserClient::IOUserClient(IOUserClient *this,OSMetaClass *param_1)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] ~IOUserClient @ 0xfffffe000c65d268 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* IOUserClient::~IOUserClient() */

void __thiscall IOUserClient::~IOUserClient(IOUserClient *this)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getStreamId @ 0xfffffe000c65d5b0 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* MCDataStreamInfoObject::getStreamId() */

void MCDataStreamInfoObject::getStreamId(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getExpectedSize @ 0xfffffe000c65d5b8 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* MCDataStreamInfoObject::getExpectedSize() */

void MCDataStreamInfoObject::getExpectedSize(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getDriverInstance @ 0xfffffe000c65d5c0 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* MCDataStreamInfoObject::getDriverInstance() */

void MCDataStreamInfoObject::getDriverInstance(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] getDataStreamFlags @ 0xfffffe000c65d5c8 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* MCDataStreamInfoObject::getDataStreamFlags() */

void MCDataStreamInfoObject::getDataStreamFlags(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] clearDataStreamFlags @ 0xfffffe000c65d5d0 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* MCDataStreamInfoObject::clearDataStreamFlags(unsigned int) */

void MCDataStreamInfoObject::clearDataStreamFlags(uint param_1)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] initWith @ 0xfffffe000c65d5d8 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* MCDataStreamInfoObject::initWith(MCDataStreamId, unsigned int) */

void MCDataStreamInfoObject::initWith(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] updateClient @ 0xfffffe000c65d600 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* MCClient::updateClient(MCDataStreamId, unsigned int) */

void MCClient::updateClient(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] newUserClient @ 0xfffffe000c65d758 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOService::newUserClient(task*, void*, unsigned int, OSDictionary*, IOUserClient**) */

void IOService::newUserClient
               (task *param_1,void *param_2,uint param_3,OSDictionary *param_4,
               IOUserClient **param_5)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ==== [TEST/DEBUG] newUserClient @ 0xfffffe000c65d760 ====
// Size: 1 bytes

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOService::newUserClient(task*, void*, unsigned int, IOUserClient**) */

void IOService::newUserClient(task *param_1,void *param_2,uint param_3,IOUserClient **param_4)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}




// ============================================
// String Cross-Reference Analysis
// ============================================

// String: "enableDataStreamForTest"
//   Found at: 0xfffffe0007626bda
//   Referenced by: enableDataStreamForTest @ 0xfffffe0009803a48
//   Referenced by: enableDataStreamForTest @ 0xfffffe0009803ba4
//   Referenced by: enableDataStreamForTest @ 0xfffffe0009803d14
//   Referenced by: enableDataStreamForTest @ 0xfffffe0009803dc8
//   Referenced by: enableDataStreamForTest @ 0xfffffe0009803c84
//   Referenced by: enableDataStreamForTest @ 0xfffffe0009803c04
//   Referenced by: enableDataStreamForTest @ 0xfffffe0009803aa4

// String: "testMode"
//   Found at: 0xfffffe0007626ea3
//   Referenced by: testMode @ 0xfffffe00098046bc
//   Referenced by: testMode @ 0xfffffe000980460c

// String: "mcc_debug"
//   Found at: 0xfffffe0007625603
//   Referenced by: start @ 0xfffffe00098051e8

// String: "enableDataStream"
//   Found at: 0xfffffe0007626935
//   Referenced by: enableDataStream @ 0xfffffe0009802df4
//   Referenced by: enableDataStream @ 0xfffffe0009802ebc
//   Referenced by: enableDataStream @ 0xfffffe00098030a4
//   Referenced by: enableDataStream @ 0xfffffe0009803144
//   Referenced by: enableDataStream @ 0xfffffe0009802f30
//   Referenced by: enableDataStream @ 0xfffffe0009802e50

// String: "externalMethod"
//   Found at: 0xfffffe00076295d3
//   Referenced by: externalMethod @ 0xfffffe000980e96c
//   Referenced by: externalMethod @ 0xfffffe000980e0c0

// String: "AppleMCCUserClientV2"
//   Found at: 0xfffffe0007624486
//   Referenced by: MetaClass @ 0xfffffe000980d9c0
//   Referenced by: start @ 0xfffffe00097fb310
//   Referenced by: MetaClass @ 0xfffffe000980daf4
//   Referenced by: FUN_fffffe000980eeb4 @ 0xfffffe000980eec8

// String: "disable-mcc"
//   Found at: 0xfffffe000762462c
//   Referenced by: start @ 0xfffffe00097fb5f8

// String: "-disable_mcc"
//   Found at: 0xfffffe0007624638
//   Referenced by: start @ 0xfffffe00097fb650

// String: "mcc_clampwaycount"
//   Found at: 0xfffffe0007624698
//   Referenced by: start @ 0xfffffe00097fb6c4

// String: "boot-args"
//   Found at: 0xfffffe0007624662

// String: "dcs-enable-thermal-loop"
//   Found at: 0xfffffe0007624791
//   Referenced by: start @ 0xfffffe00097fb90c


// Summary: 939 total functions, 939 decompiled, 232 test/debug related
