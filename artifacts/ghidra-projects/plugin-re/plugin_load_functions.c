// PlugInLibraryService - Plugin Loading & Code Signing Functions
// Binary: /Users/dmaynor/code/apple-vuln-research/artifacts/ghidra-projects/plugin-re/PlugInLibraryService
// Filter keywords: load, plugin, SecStaticCode, SecCode, anchor, apple, sign, etc.
// ========================================

// ========================================
// MATCH: listener:shouldAcceptNewConnection:
// Address:  0x100000ee8
// ========================================

/* Function Stack Size: 0x20 bytes */

bool ServiceDelegate::listener_shouldAcceptNewConnection_
               (ID param_1,SEL param_2,ID param_3,ID param_4)

{
  int iVar1;
  undefined8 extraout_x1;
  undefined8 extraout_x1_00;
  undefined8 uVar2;
  undefined1 auVar3 [16];
  undefined8 local_50;
  undefined8 uStack_48;
  undefined8 uStack_40;
  undefined8 uStack_38;
  
  _objc_retain(param_4);
  FUN_10000e480(PTR__OBJC_CLASS___NSXPCInterface_1000145c0,extraout_x1,
                PTR_PlugInLibraryServiceProtocol_100014cc0);
  auVar3 = _objc_retainAutoreleasedReturnValue();
  FUN_10000e5e0(param_4,auVar3._8_8_,auVar3._0_8_);
  _objc_release(auVar3._0_8_);
  auVar3 = _objc_alloc(&objc::class_t::PlugInLibraryService);
  uVar2 = auVar3._8_8_;
  if (param_4 == 0) {
    uStack_48 = 0;
    local_50 = 0;
    uStack_38 = 0;
    uStack_40 = 0;
  }
  else {
    FUN_10000e2c0(&local_50,param_4);
    uVar2 = extraout_x1_00;
  }
  auVar3 = FUN_10000e440(auVar3._0_8_,uVar2,&local_50);
  FUN_10000e600(param_4,auVar3._8_8_,auVar3._0_8_);
  FUN_10000e560(param_4);
  uVar2 = _logger;
  iVar1 = _os_log_type_enabled(_logger,2);
  if (iVar1 != 0) {
    FUN_10000c704(uVar2,param_4);
  }
  _objc_release(auVar3._0_8_);
  _objc_release(param_4);
  return 1;
}



// ========================================
// MATCH: entry
// Address:  0x100000fe0
// ========================================

undefined8 entry(void)

{
  undefined8 uVar1;
  int iVar2;
  undefined8 uVar3;
  undefined8 uVar4;
  undefined1 auVar5 [16];
  
  uVar3 = _os_log_create("com.apple.netfsframework","PlugInLibraryService");
  uVar1 = _logger;
  _logger = uVar3;
  _objc_release(uVar1);
  uVar1 = _logger;
  iVar2 = _os_log_type_enabled(_logger,2);
  if (iVar2 != 0) {
    FUN_10000c7a4(uVar1);
  }
  _Set3rdPartyLibraryLoadToBeInProcess();
  _SetSystemLibraryLoadToBeInProcess();
  uVar1 = _logger;
  iVar2 = _os_log_type_enabled(_logger,2);
  if (iVar2 != 0) {
    FUN_10000c7d0(uVar1);
  }
  uVar3 = _objc_opt_new(&objc::class_t::ServiceDelegate);
  FUN_10000e5a0(PTR__OBJC_CLASS___NSXPCListener_1000145c8);
  auVar5 = _objc_retainAutoreleasedReturnValue();
  uVar4 = auVar5._0_8_;
  FUN_10000e5c0(uVar4,auVar5._8_8_,uVar3);
  uVar1 = _logger;
  iVar2 = _os_log_type_enabled(_logger,2);
  if (iVar2 != 0) {
    FUN_10000c7fc(uVar1);
  }
  FUN_10000e560(uVar4);
  _objc_release(uVar4);
  _objc_release(uVar3);
  return 0;
}



// ========================================
// MATCH: init
// Address:  0x100001110
// ========================================

/* Function Stack Size: 0x10 bytes */

ID PlugInLibraryService::init(ID param_1,SEL param_2)

{
  ID IVar1;
  undefined8 uVar2;
  undefined8 uVar3;
  ID local_30;
  undefined *puStack_28;
  
  puStack_28 = PTR_PlugInLibraryService_100014cc8;
  local_30 = param_1;
  IVar1 = _objc_msgSendSuper2(&local_30,PTR_s_init_100018720);
  if (IVar1 != 0) {
    uVar2 = _objc_alloc_init(PTR__OBJC_CLASS___NSMutableDictionary_1000145f8);
    uVar3 = *(undefined8 *)(IVar1 + 0x10);
    *(undefined8 *)(IVar1 + 0x10) = uVar2;
    _objc_release(uVar3);
  }
  return IVar1;
}



// ========================================
// MATCH: initWithToken:
// Address:  0x100001178
// ========================================

/* Function Stack Size: 0x30 bytes */

ID PlugInLibraryService::initWithToken_(ID param_1,SEL param_2,AnonymousStructure0 *param_3)

{
  ID IVar1;
  undefined8 uVar2;
  undefined8 uVar3;
  undefined8 uVar4;
  
  IVar1 = FUN_10000e3e0();
  if (IVar1 != 0) {
    uVar3 = *(undefined8 *)(param_3->field0_0x0 + 2);
    uVar2 = *(undefined8 *)param_3->field0_0x0;
    uVar4 = *(undefined8 *)(param_3->field0_0x0 + 4);
    *(undefined8 *)(IVar1 + 0x30) = *(undefined8 *)(param_3->field0_0x0 + 6);
    *(undefined8 *)(IVar1 + 0x28) = uVar4;
    *(undefined8 *)(IVar1 + 0x20) = uVar3;
    *(undefined8 *)(IVar1 + 0x18) = uVar2;
  }
  return IVar1;
}



// ========================================
// MATCH: startUp:withReply:
// Address:  0x1000011ac
// ========================================

/* Function Stack Size: 0x20 bytes */

void PlugInLibraryService::startUp_withReply_
               (ID param_1,SEL param_2,ID param_3,ID param_4,undefined4 param_5)

{
  code *pcVar1;
  undefined8 uVar2;
  undefined8 uVar3;
  ulong unaff_x30;
  
  _objc_retain(param_4);
  uVar2 = _NetFSGetSupportedSchemes();
  uVar3 = *(undefined8 *)(param_1 + 8);
  *(undefined8 *)(param_1 + 8) = uVar2;
  _objc_release(uVar3);
  (**(code **)(param_4 + 0x10))(param_4,0,*(undefined8 *)(param_1 + 8));
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100001214);
    (*pcVar1)();
  }
  _objc_release(param_4);
  return;
}



// ========================================
// MATCH: getLibraryEntryInfo:withReply:
// Address:  0x100001218
// ========================================

/* Function Stack Size: 0x20 bytes */

void PlugInLibraryService::getLibraryEntryInfo_withReply_
               (ID param_1,SEL param_2,ID param_3,ID param_4,undefined4 param_5)

{
  code *pcVar1;
  long lVar2;
  undefined8 uVar3;
  undefined8 extraout_x1;
  undefined8 extraout_x1_00;
  undefined8 extraout_x1_01;
  undefined8 extraout_x1_02;
  undefined8 extraout_x1_03;
  undefined8 uVar4;
  undefined8 uVar5;
  ulong uVar6;
  undefined8 uVar7;
  ulong unaff_x30;
  undefined1 auVar8 [16];
  
  _objc_retain(param_4);
  auVar8 = _FindPluginByScheme(param_3);
  lVar2 = auVar8._0_8_;
  if (lVar2 == 0) {
    FUN_10000e380(PTR__OBJC_CLASS___NSError_100014590,auVar8._8_8_,
                  *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588,2,0);
    uVar5 = _objc_retainAutoreleasedReturnValue();
    uVar4 = 0;
  }
  else {
    auVar8 = _objc_alloc(PTR__OBJC_CLASS___NSMutableArray_1000145f0);
    uVar3 = FUN_10000e400(auVar8._0_8_,auVar8._8_8_,*(undefined4 *)(lVar2 + 0x84));
    auVar8 = _objc_alloc_init(PTR__OBJC_CLASS___NSMutableDictionary_1000145f8);
    uVar4 = auVar8._0_8_;
    FUN_10000e720(PTR__OBJC_CLASS___NSString_100014598,auVar8._8_8_,&cf__s);
    auVar8 = _objc_retainAutoreleasedReturnValue();
    FUN_10000e660(uVar4,auVar8._8_8_,auVar8._0_8_,&cf_plugin_path);
    _objc_release(auVar8._0_8_);
    FUN_10000e720(PTR__OBJC_CLASS___NSString_100014598,extraout_x1,&cf__s);
    auVar8 = _objc_retainAutoreleasedReturnValue();
    FUN_10000e660(uVar4,auVar8._8_8_,auVar8._0_8_,&cf_fstypename);
    _objc_release(auVar8._0_8_);
    FUN_10000e720(PTR__OBJC_CLASS___NSString_100014598,extraout_x1_00,&cf__s);
    auVar8 = _objc_retainAutoreleasedReturnValue();
    FUN_10000e660(uVar4,auVar8._8_8_,auVar8._0_8_,&cf_prefix);
    _objc_release(auVar8._0_8_);
    FUN_10000e720(PTR__OBJC_CLASS___NSString_100014598,extraout_x1_01,&cf__d);
    auVar8 = _objc_retainAutoreleasedReturnValue();
    FUN_10000e660(uVar4,auVar8._8_8_,auVar8._0_8_,&cf_nschemes);
    _objc_release(auVar8._0_8_);
    uVar5 = extraout_x1_02;
    if (*(int *)(lVar2 + 0x84) != 0) {
      uVar6 = 0;
      do {
        uVar7 = *(undefined8 *)(lVar2 + 0x88 + uVar6 * 8);
        FUN_10000e640(uVar3,uVar5,uVar7,uVar6);
        _objc_release(uVar7);
        uVar6 = uVar6 + 1;
        uVar5 = extraout_x1_03;
      } while (uVar6 < *(uint *)(lVar2 + 0x84));
    }
    FUN_10000e660(uVar4,uVar5,uVar3,&cf_schemes);
    _objc_release(uVar3);
    uVar5 = 0;
  }
  (**(code **)(param_4 + 0x10))(param_4,uVar5,uVar4);
  _objc_release(uVar4);
  _objc_release(uVar5);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100001464);
    (*pcVar1)();
  }
  _objc_release(param_4);
  return;
}



// ========================================
// MATCH: createURL:withReply:
// Address:  0x100001468
// ========================================

/* Function Stack Size: 0x20 bytes */

void PlugInLibraryService::createURL_withReply_
               (ID param_1,SEL param_2,ID param_3,ID param_4,undefined4 param_5)

{
  int iVar1;
  undefined8 uVar2;
  undefined8 extraout_x1;
  undefined8 uVar3;
  undefined8 local_38;
  
  _objc_retain(param_4);
  local_38 = 0;
  iVar1 = _netfs_CreateURL(param_3,&local_38);
  if (iVar1 == 0) {
    uVar2 = 0;
    uVar3 = local_38;
  }
  else {
    FUN_10000e380(PTR__OBJC_CLASS___NSError_100014590,extraout_x1,
                  *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588,(long)iVar1,0);
    uVar2 = _objc_retainAutoreleasedReturnValue();
    uVar3 = 0;
  }
  (**(code **)(param_4 + 0x10))(param_4,uVar2,uVar3);
  _objc_release(uVar3);
  _objc_release(uVar2);
  _objc_release(param_4);
  return;
}



// ========================================
// MATCH: parseURL:withReply:
// Address:  0x100001528
// ========================================

/* Function Stack Size: 0x20 bytes */

void PlugInLibraryService::parseURL_withReply_
               (ID param_1,SEL param_2,ID param_3,ID param_4,undefined4 param_5)

{
  int iVar1;
  undefined8 uVar2;
  undefined8 extraout_x1;
  undefined8 uVar3;
  undefined8 local_38;
  
  _objc_retain(param_4);
  local_38 = 0;
  iVar1 = _netfs_ParseURL(param_3,&local_38);
  if (iVar1 == 0) {
    uVar2 = 0;
    uVar3 = local_38;
  }
  else {
    FUN_10000e380(PTR__OBJC_CLASS___NSError_100014590,extraout_x1,
                  *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588,(long)iVar1,0);
    uVar2 = _objc_retainAutoreleasedReturnValue();
    uVar3 = 0;
  }
  (**(code **)(param_4 + 0x10))(param_4,uVar2,uVar3);
  _objc_release(uVar2);
  _objc_release(uVar3);
  _objc_release(param_4);
  return;
}



// ========================================
// MATCH: getMountInfo:withReply:
// Address:  0x1000015e8
// ========================================

/* Function Stack Size: 0x20 bytes */

void PlugInLibraryService::getMountInfo_withReply_
               (ID param_1,SEL param_2,ID param_3,ID param_4,undefined4 param_5)

{
  int iVar1;
  undefined8 uVar2;
  undefined8 extraout_x1;
  undefined8 uVar3;
  undefined8 local_38;
  
  _objc_retain(param_4);
  local_38 = 0;
  iVar1 = _NetFSGetMountInfo(param_3,&local_38);
  if (iVar1 == 0) {
    uVar2 = 0;
    uVar3 = local_38;
  }
  else {
    FUN_10000e380(PTR__OBJC_CLASS___NSError_100014590,extraout_x1,
                  *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588,(long)iVar1,0);
    uVar2 = _objc_retainAutoreleasedReturnValue();
    uVar3 = 0;
  }
  (**(code **)(param_4 + 0x10))(param_4,uVar2,uVar3);
  _objc_release(uVar2);
  _objc_release(uVar3);
  _objc_release(param_4);
  return;
}



// ========================================
// MATCH: createSessionRef:withReply:
// Address:  0x1000016a8
// ========================================

/* Function Stack Size: 0x20 bytes */

void PlugInLibraryService::createSessionRef_withReply_
               (ID param_1,SEL param_2,ID param_3,ID param_4,undefined4 param_5)

{
  int iVar1;
  undefined8 uVar2;
  undefined8 extraout_x1;
  undefined8 extraout_x1_00;
  undefined8 uVar3;
  long lVar4;
  undefined8 uVar5;
  undefined1 auVar6 [16];
  long local_38;
  
  local_38 = 0;
  _objc_retain(param_4);
  auVar6 = _FindPluginByScheme(param_3);
  uVar2 = auVar6._8_8_;
  if (auVar6._0_8_ == 0) {
    uVar3 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    lVar4 = 2;
  }
  else {
    iVar1 = _netfs_CreateSessionRefForEntry(auVar6._0_8_,&local_38);
    uVar2 = extraout_x1;
    if (iVar1 == 0) {
      if (local_38 != 0) {
        FUN_10000e260(PTR__OBJC_CLASS___NSUUID_1000145a8);
        uVar2 = _objc_retainAutoreleasedReturnValue();
        FUN_10000e280();
        uVar3 = _objc_retainAutoreleasedReturnValue();
        _objc_release(uVar2);
        FUN_10000e760(PTR__OBJC_CLASS___NSValue_1000145b0,extraout_x1_00,local_38);
        auVar6 = _objc_retainAutoreleasedReturnValue();
        uVar5 = auVar6._0_8_;
        FUN_10000e660(*(undefined8 *)(param_1 + 0x10),auVar6._8_8_,uVar5,uVar3);
        uVar2 = 0;
        goto LAB_100001744;
      }
      uVar3 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
      lVar4 = 0x16;
    }
    else {
      uVar3 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
      lVar4 = (long)iVar1;
    }
  }
  FUN_10000e380(PTR__OBJC_CLASS___NSError_100014590,uVar2,uVar3,lVar4,0);
  uVar2 = _objc_retainAutoreleasedReturnValue();
  uVar3 = 0;
  uVar5 = 0;
LAB_100001744:
  (**(code **)(param_4 + 0x10))(param_4,uVar2,uVar3);
  _objc_release(param_4);
  _objc_release(uVar5);
  _objc_release(uVar3);
  _objc_release(uVar2);
  return;
}



// ========================================
// MATCH: openSession:handle:sessionOptions:withReply:
// Address:  0x100001818
// ========================================

/* Function Stack Size: 0x30 bytes */

void PlugInLibraryService::openSession_handle_sessionOptions_withReply_
               (ID param_1,SEL param_2,ID param_3,ID param_4,ID param_5,ID param_6,
               undefined4 param_7)

{
  int iVar1;
  undefined8 uVar2;
  long lVar3;
  undefined8 extraout_x1;
  undefined8 extraout_x1_00;
  undefined8 extraout_x1_01;
  undefined8 uVar4;
  undefined8 local_48;
  
  _objc_retain(param_3);
  _objc_retain(param_5);
  _objc_retain(param_6);
  local_48 = 0;
  FUN_10000e4a0(*(undefined8 *)(param_1 + 0x10),extraout_x1,param_4);
  uVar2 = _objc_retainAutoreleasedReturnValue();
  lVar3 = FUN_10000e4e0();
  _objc_release(uVar2);
  if (lVar3 == 0) {
    uVar4 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    lVar3 = 2;
    uVar2 = extraout_x1_00;
  }
  else {
    iVar1 = _netfs_OpenSession(param_3,lVar3,param_5,&local_48);
    if (iVar1 == 0) {
      uVar4 = 0;
      uVar2 = local_48;
      goto LAB_100001904;
    }
    uVar4 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    lVar3 = (long)iVar1;
    uVar2 = extraout_x1_01;
  }
  FUN_10000e380(PTR__OBJC_CLASS___NSError_100014590,uVar2,uVar4,lVar3,0);
  uVar4 = _objc_retainAutoreleasedReturnValue();
  uVar2 = 0;
LAB_100001904:
  (**(code **)(param_6 + 0x10))(param_6,uVar4,uVar2);
  _objc_release(uVar2);
  _objc_release(uVar4);
  _objc_release(param_6);
  _objc_release(param_5);
  _objc_release(param_3);
  return;
}



// ========================================
// MATCH: cancel:withReply:
// Address:  0x10000195c
// ========================================

/* Function Stack Size: 0x20 bytes */

void PlugInLibraryService::cancel_withReply_
               (ID param_1,SEL param_2,ID param_3,ID param_4,undefined4 param_5)

{
  code *pcVar1;
  int iVar2;
  undefined8 uVar3;
  long lVar4;
  undefined8 extraout_x1;
  undefined8 extraout_x1_00;
  undefined8 extraout_x1_01;
  undefined8 uVar5;
  ulong unaff_x30;
  
  _objc_retain(param_4);
  FUN_10000e4a0(*(undefined8 *)(param_1 + 0x10),extraout_x1,param_3);
  uVar3 = _objc_retainAutoreleasedReturnValue();
  lVar4 = FUN_10000e4e0();
  _objc_release(uVar3);
  if (lVar4 == 0) {
    uVar5 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    lVar4 = 2;
    uVar3 = extraout_x1_00;
  }
  else {
    iVar2 = _netfs_Cancel(lVar4);
    if (iVar2 == 0) {
      uVar3 = 0;
      goto LAB_100001a10;
    }
    uVar5 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    lVar4 = (long)iVar2;
    uVar3 = extraout_x1_01;
  }
  FUN_10000e380(PTR__OBJC_CLASS___NSError_100014590,uVar3,uVar5,lVar4,0);
  uVar3 = _objc_retainAutoreleasedReturnValue();
LAB_100001a10:
  (**(code **)(param_4 + 0x10))(param_4,uVar3);
  _objc_release(uVar3);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100001a4c);
    (*pcVar1)();
  }
  _objc_release(param_4);
  return;
}



// ========================================
// MATCH: closeSession:withReply:
// Address:  0x100001a50
// ========================================

/* Function Stack Size: 0x20 bytes */

void PlugInLibraryService::closeSession_withReply_
               (ID param_1,SEL param_2,ID param_3,ID param_4,undefined4 param_5)

{
  code *pcVar1;
  int iVar2;
  long lVar3;
  undefined8 extraout_x1;
  undefined8 extraout_x1_00;
  undefined8 extraout_x1_01;
  undefined8 uVar4;
  undefined8 uVar5;
  ulong unaff_x30;
  
  _objc_retain(param_3);
  uVar5 = *(undefined8 *)(param_1 + 0x10);
  _objc_retain(param_4);
  FUN_10000e4a0(uVar5,extraout_x1,param_3);
  uVar5 = _objc_retainAutoreleasedReturnValue();
  lVar3 = FUN_10000e4e0();
  _objc_release(uVar5);
  if (lVar3 == 0) {
    uVar4 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    lVar3 = 2;
    uVar5 = extraout_x1_00;
  }
  else {
    iVar2 = _netfs_CloseSession(lVar3);
    if (iVar2 == 0) {
      FUN_10000e540(*(undefined8 *)(param_1 + 0x10),extraout_x1_01,param_3);
      uVar5 = 0;
      goto LAB_100001b20;
    }
    uVar4 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    lVar3 = (long)iVar2;
    uVar5 = extraout_x1_01;
  }
  FUN_10000e380(PTR__OBJC_CLASS___NSError_100014590,uVar5,uVar4,lVar3,0);
  uVar5 = _objc_retainAutoreleasedReturnValue();
LAB_100001b20:
  (**(code **)(param_4 + 0x10))(param_4,uVar5);
  _objc_release(param_4);
  _objc_release(uVar5);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100001b68);
    (*pcVar1)();
  }
  _objc_release(param_3);
  return;
}



// ========================================
// MATCH: enumarateShares:options:withReply:
// Address:  0x100001b6c
// ========================================

/* Function Stack Size: 0x28 bytes */

void PlugInLibraryService::enumarateShares_options_withReply_
               (ID param_1,SEL param_2,ID param_3,ID param_4,ID param_5,undefined4 param_6)

{
  int iVar1;
  undefined8 uVar2;
  long lVar3;
  undefined8 extraout_x1;
  undefined8 extraout_x1_00;
  undefined8 extraout_x1_01;
  undefined8 uVar4;
  undefined8 local_38;
  
  _objc_retain(param_4);
  _objc_retain(param_5);
  local_38 = 0;
  FUN_10000e4a0(*(undefined8 *)(param_1 + 0x10),extraout_x1,param_3);
  uVar2 = _objc_retainAutoreleasedReturnValue();
  lVar3 = FUN_10000e4e0();
  _objc_release(uVar2);
  if (lVar3 == 0) {
    uVar4 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    lVar3 = 2;
    uVar2 = extraout_x1_00;
  }
  else {
    iVar1 = _netfs_EnumerateShares(lVar3,param_4,&local_38);
    if (iVar1 == 0) {
      uVar4 = 0;
      uVar2 = local_38;
      goto LAB_100001c44;
    }
    uVar4 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    lVar3 = (long)iVar1;
    uVar2 = extraout_x1_01;
  }
  FUN_10000e380(PTR__OBJC_CLASS___NSError_100014590,uVar2,uVar4,lVar3,0);
  uVar4 = _objc_retainAutoreleasedReturnValue();
  uVar2 = 0;
LAB_100001c44:
  (**(code **)(param_5 + 0x10))(param_5,uVar4,uVar2);
  _objc_release(uVar2);
  _objc_release(uVar4);
  _objc_release(param_5);
  _objc_release(param_4);
  return;
}



// ========================================
// MATCH: getServerInfo:handle:options:withReply:
// Address:  0x100001c90
// ========================================

/* Function Stack Size: 0x30 bytes */

void PlugInLibraryService::getServerInfo_handle_options_withReply_
               (ID param_1,SEL param_2,ID param_3,ID param_4,ID param_5,ID param_6,
               undefined4 param_7)

{
  int iVar1;
  undefined8 uVar2;
  long lVar3;
  undefined8 extraout_x1;
  undefined8 extraout_x1_00;
  undefined8 extraout_x1_01;
  undefined8 uVar4;
  undefined8 local_48;
  
  _objc_retain(param_3);
  _objc_retain(param_5);
  _objc_retain(param_6);
  local_48 = 0;
  FUN_10000e4a0(*(undefined8 *)(param_1 + 0x10),extraout_x1,param_4);
  uVar2 = _objc_retainAutoreleasedReturnValue();
  lVar3 = FUN_10000e4e0();
  _objc_release(uVar2);
  if (lVar3 == 0) {
    uVar4 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    lVar3 = 2;
    uVar2 = extraout_x1_00;
  }
  else {
    iVar1 = _netfs_GetServerInfo(param_3,lVar3,param_5,&local_48);
    if (iVar1 == 0) {
      uVar4 = 0;
      uVar2 = local_48;
      goto LAB_100001d7c;
    }
    uVar4 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    lVar3 = (long)iVar1;
    uVar2 = extraout_x1_01;
  }
  FUN_10000e380(PTR__OBJC_CLASS___NSError_100014590,uVar2,uVar4,lVar3,0);
  uVar4 = _objc_retainAutoreleasedReturnValue();
  uVar2 = 0;
LAB_100001d7c:
  (**(code **)(param_6 + 0x10))(param_6,uVar4,uVar2);
  _objc_release(uVar2);
  _objc_release(uVar4);
  _objc_release(param_6);
  _objc_release(param_5);
  _objc_release(param_3);
  return;
}



// ========================================
// MATCH: mount:shareURL:mountOnPath:mountOptions:withReply:
// Address:  0x100001dd4
// ========================================

/* Function Stack Size: 0x38 bytes */

void PlugInLibraryService::mount_shareURL_mountOnPath_mountOptions_withReply_
               (ID param_1,SEL param_2,ID param_3,ID param_4,ID param_5,ID param_6,ID param_7,
               undefined4 param_8)

{
  int iVar1;
  undefined8 uVar2;
  long lVar3;
  undefined8 extraout_x1;
  undefined8 extraout_x1_00;
  undefined8 extraout_x1_01;
  undefined8 uVar4;
  undefined8 uVar5;
  undefined1 auVar6 [16];
  undefined1 auStack_78 [32];
  undefined8 local_58;
  
  _objc_retain(param_3);
  _objc_retain(param_4);
  _objc_retain(param_5);
  _objc_retain(param_6);
  _objc_retain(param_7);
  local_58 = 0;
  _objc_retainAutorelease(param_5);
  auVar6 = FUN_10000e240();
  uVar2 = auVar6._8_8_;
  if (auVar6._0_8_ == 0) {
    uVar4 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    uVar5 = 0x16;
  }
  else {
    FUN_10000e780(auStack_78,param_1);
    iVar1 = _sandbox_check_by_audit_token
                      (auStack_78,"file-mount",
                       *(uint *)PTR__SANDBOX_CHECK_ALLOW_APPROVAL_1000145d0 | 1);
    if (iVar1 == 0) {
      FUN_10000e4a0(*(undefined8 *)(param_1 + 0x10),extraout_x1,param_3);
      uVar2 = _objc_retainAutoreleasedReturnValue();
      lVar3 = FUN_10000e4e0();
      _objc_release(uVar2);
      if (lVar3 == 0) {
        uVar4 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
        lVar3 = 2;
        uVar2 = extraout_x1_00;
LAB_100001f64:
        FUN_10000e380(PTR__OBJC_CLASS___NSError_100014590,uVar2,uVar4,lVar3,0);
        uVar4 = _objc_retainAutoreleasedReturnValue();
        uVar2 = 0;
      }
      else {
        iVar1 = _netfs_Mount(lVar3,param_4,param_5,param_6,&local_58);
        if (iVar1 != 0) {
          uVar4 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
          lVar3 = (long)iVar1;
          uVar2 = extraout_x1_01;
          goto LAB_100001f64;
        }
        uVar4 = 0;
        uVar2 = local_58;
      }
      (**(code **)(param_7 + 0x10))(param_7,uVar4,uVar2);
      _objc_release(uVar2);
      goto LAB_100001fa8;
    }
    uVar4 = *(undefined8 *)PTR__NSPOSIXErrorDomain_100014588;
    uVar5 = 1;
    uVar2 = extraout_x1;
  }
  FUN_10000e380(PTR__OBJC_CLASS___NSError_100014590,uVar2,uVar4,uVar5,0);
  uVar4 = _objc_retainAutoreleasedReturnValue();
  (**(code **)(param_7 + 0x10))(param_7,uVar4,0);
LAB_100001fa8:
  _objc_release(uVar4);
  _objc_release(param_7);
  _objc_release(param_6);
  _objc_release(param_5);
  _objc_release(param_4);
  _objc_release(param_3);
  return;
}



// ========================================
// MATCH: supportedSchemes
// Address:  0x100001ff4
// ========================================

/* Function Stack Size: 0x10 bytes */

ID PlugInLibraryService::supportedSchemes(ID param_1,SEL param_2)

{
  ID IVar1;
  
  IVar1 = _objc_getProperty(param_1,param_2,8,1);
  return IVar1;
}



// ========================================
// MATCH: setSupportedSchemes:
// Address:  0x100002000
// ========================================

/* Function Stack Size: 0x18 bytes */

void PlugInLibraryService::setSupportedSchemes_(ID param_1,SEL param_2,ID param_3)

{
  _objc_setProperty_atomic();
  return;
}



// ========================================
// MATCH: sessionRefs
// Address:  0x100002008
// ========================================

/* Function Stack Size: 0x10 bytes */

ID PlugInLibraryService::sessionRefs(ID param_1,SEL param_2)

{
  ID IVar1;
  
  IVar1 = _objc_getProperty(param_1,param_2,0x10,1);
  return IVar1;
}



// ========================================
// MATCH: setSessionRefs:
// Address:  0x100002014
// ========================================

/* Function Stack Size: 0x18 bytes */

void PlugInLibraryService::setSessionRefs_(ID param_1,SEL param_2,ID param_3)

{
  _objc_setProperty_atomic();
  return;
}



// ========================================
// MATCH: xpcConnectionAuditToken
// Address:  0x10000201c
// ========================================

/* Function Stack Size: 0x10 bytes */

void PlugInLibraryService::xpcConnectionAuditToken
               (AnonymousStructure0 *__return_storage_ptr__,ID param_1,SEL param_2)

{
  _objc_copyStruct(__return_storage_ptr__,param_1 + 0x18,0x20,1,0);
  return;
}



// ========================================
// MATCH: .cxx_destruct
// Address:  0x100002034
// ========================================

/* Function Stack Size: 0x10 bytes */

void PlugInLibraryService::_cxx_destruct(ID param_1,SEL param_2)

{
  code *pcVar1;
  ulong unaff_x30;
  
  _objc_storeStrong(param_1 + 0x10,0);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100002074);
    (*pcVar1)();
  }
  _objc_storeStrong(param_1 + 8,0);
  return;
}



// ========================================
// MATCH: _FindPluginByScheme
// Address:  0x100002078
// ========================================

void _FindPluginByScheme(undefined8 param_1)

{
  code *pcVar1;
  long lVar2;
  ulong unaff_x30;
  
  lVar2 = FUN_1000020d0(param_1,&PTR_s__Library_Filesystems_NetFSPlugin_100018b00);
  if (lVar2 != 0) {
    return;
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x1000020cc);
    (*pcVar1)();
  }
  FUN_1000020d0(param_1,&PTR_s__System_Library_Filesystems_NetF_100018b28);
  return;
}



// ========================================
// MATCH: FUN_1000020d0
// Address:  0x1000020d0
// ========================================

long * FUN_1000020d0(undefined8 param_1,long param_2)

{
  long *plVar1;
  int iVar2;
  int iVar3;
  void *pvVar4;
  char *pcVar5;
  long *plVar6;
  char acStack_448 [1024];
  long local_48;
  
  local_48 = *(long *)PTR____stack_chk_guard_1000145e0;
  plVar1 = (long *)(param_2 + 0x18);
  plVar6 = plVar1;
  do {
    plVar6 = (long *)*plVar6;
    if (plVar6 == (long *)0x0) {
      pvVar4 = (void *)_NetFSCFStringtoCString(param_1);
      plVar6 = (long *)0x0;
      if (pvVar4 != (void *)0x0) {
        _snprintf(acStack_448,0x400,"%s/%s.%s");
        _free(pvVar4);
        iVar2 = _pthread_mutex_lock((pthread_mutex_t *)&DAT_100018b50);
        if (iVar2 == 0) {
          if ((*(byte *)(param_2 + 0x20) & 3) == 0) {
            iVar2 = FUN_100007bcc(acStack_448,param_2);
            pcVar5 = _getenv("NetFSPluginDebug");
            if (pcVar5 != (char *)0x0) {
              _syslog_DARWIN_EXTSN(7,"%s: [%d]LoadPlugin(%s)");
            }
          }
          else {
            iVar2 = -1;
          }
          iVar3 = _pthread_mutex_unlock((pthread_mutex_t *)&DAT_100018b50);
          if (iVar3 != 0) {
            _strerror(iVar3);
            _syslog_DARWIN_EXTSN
                      (3,"FindPluginBySchemeInLibrary: can\'t unlock plugin list mutex: %s");
          }
          plVar6 = plVar1;
          if (iVar2 == 0) goto LAB_100002278;
          goto LAB_10000224c;
        }
        _strerror(iVar2);
        _syslog_DARWIN_EXTSN(3,"FindPluginBySchemeInLibrary: can\'t lock plugin list mutex: %s");
        plVar6 = (long *)0x0;
      }
      break;
    }
    iVar2 = FUN_1000068b0(plVar6,param_1);
  } while (iVar2 == 0);
  goto LAB_100002194;
  while (iVar2 = FUN_1000068b0(plVar6,param_1), iVar2 == 0) {
LAB_100002278:
    plVar6 = (long *)*plVar6;
    if (plVar6 == (long *)0x0) goto LAB_10000224c;
  }
  goto LAB_100002194;
LAB_10000224c:
  FUN_100002528(param_2);
  plVar6 = plVar1;
  do {
    plVar6 = (long *)*plVar6;
    if (plVar6 == (long *)0x0) break;
    iVar2 = FUN_1000068b0(plVar6,param_1);
  } while (iVar2 == 0);
LAB_100002194:
  if (*(long *)PTR____stack_chk_guard_1000145e0 != local_48) {
                    /* WARNING: Subroutine does not return */
    ___stack_chk_fail();
  }
  return plVar6;
}



// ========================================
// MATCH: _Set3rdPartyLibraryLoadToBeInProcess
// Address:  0x100002298
// ========================================

void _Set3rdPartyLibraryLoadToBeInProcess(void)

{
  DAT_100018b20 = DAT_100018b20 & 0xfffffffffffffffe;
  return;
}



// ========================================
// MATCH: _SetSystemLibraryLoadToBeInProcess
// Address:  0x1000022ac
// ========================================

void _SetSystemLibraryLoadToBeInProcess(void)

{
  DAT_100018b48 = DAT_100018b48 & 0xfffffffffffffffc | 2;
  return;
}



// ========================================
// MATCH: _NetFSGetSupportedSchemes
// Address:  0x1000022c4
// ========================================

undefined8 _NetFSGetSupportedSchemes(void)

{
  long lVar1;
  long *plVar2;
  undefined8 *puVar3;
  long lVar4;
  undefined8 uVar5;
  long *plVar6;
  ulong uVar7;
  ulong uVar8;
  size_t sVar9;
  undefined8 *puVar10;
  long lVar11;
  undefined8 *puVar12;
  long lVar13;
  
  FUN_100002528(&PTR_s__Library_Filesystems_NetFSPlugin_100018b00);
  FUN_100002528(&PTR_s__System_Library_Filesystems_NetF_100018b28);
  plVar2 = DAT_100018b40;
  if (DAT_100018b18 == (long *)0x0) {
    sVar9 = 0;
  }
  else {
    sVar9 = 0;
    plVar6 = DAT_100018b18;
    do {
      sVar9 = sVar9 + *(uint *)((long)plVar6 + 0x84);
      plVar6 = (long *)*plVar6;
    } while (plVar6 != (long *)0x0);
  }
  for (; plVar2 != (long *)0x0; plVar2 = (long *)*plVar2) {
    sVar9 = sVar9 + *(uint *)((long)plVar2 + 0x84);
  }
  puVar3 = (undefined8 *)_malloc_type_malloc(sVar9 << 3,0x6004044c4a2df);
  if (puVar3 == (undefined8 *)0x0) {
    return 0;
  }
  if (DAT_100018b18 == (long *)0x0) {
    lVar11 = 0;
    plVar2 = DAT_100018b40;
  }
  else {
    lVar11 = 0;
    plVar6 = DAT_100018b18;
    do {
      uVar7 = (ulong)*(uint *)((long)plVar6 + 0x84);
      if (*(uint *)((long)plVar6 + 0x84) != 0) {
        lVar13 = lVar11 << 3;
        puVar10 = puVar3;
        lVar4 = 0x11;
        do {
          puVar3 = puVar10;
          if ((long)sVar9 <= lVar11 + lVar4 + -0x11) {
            puVar3 = (undefined8 *)_malloc_type_realloc(puVar10,lVar13 + 8,0x6004044c4a2df);
            if (puVar3 == (undefined8 *)0x0) goto LAB_1000024fc;
            sVar9 = (lVar11 + lVar4) - 0x10;
            uVar7 = (ulong)*(uint *)((long)plVar6 + 0x84);
          }
          *(long *)((long)puVar3 + lVar13) = plVar6[lVar4];
          lVar1 = lVar4 + 1;
          uVar8 = lVar4 - 0x10;
          lVar13 = lVar13 + 8;
          puVar10 = puVar3;
          lVar4 = lVar1;
        } while (uVar8 < uVar7);
        lVar11 = lVar11 + lVar1 + -0x11;
      }
      plVar6 = (long *)*plVar6;
      plVar2 = DAT_100018b40;
    } while (plVar6 != (long *)0x0);
  }
  for (; puVar10 = puVar3, plVar2 != (long *)0x0; plVar2 = (long *)*plVar2) {
    uVar7 = (ulong)*(uint *)((long)plVar2 + 0x84);
    if (*(uint *)((long)plVar2 + 0x84) != 0) {
      lVar13 = lVar11 << 3;
      lVar4 = 0x11;
      do {
        puVar3 = puVar10;
        if ((long)sVar9 <= lVar11 + lVar4 + -0x11) {
          puVar3 = (undefined8 *)_malloc_type_realloc(puVar10,lVar13 + 8,0x6004044c4a2df);
          if (puVar3 == (undefined8 *)0x0) goto LAB_1000024fc;
          sVar9 = (lVar11 + lVar4) - 0x10;
          uVar7 = (ulong)*(uint *)((long)plVar2 + 0x84);
        }
        *(long *)((long)puVar3 + lVar13) = plVar2[lVar4];
        lVar1 = lVar4 + 1;
        uVar8 = lVar4 - 0x10;
        lVar13 = lVar13 + 8;
        puVar10 = puVar3;
        lVar4 = lVar1;
      } while (uVar8 < uVar7);
      lVar11 = lVar11 + lVar1 + -0x11;
    }
  }
  _qsort(puVar3,sVar9,8,(int *)FUN_100002b38);
  if (1 < (long)sVar9) {
    lVar11 = 0;
    lVar13 = sVar9 - 1;
    puVar12 = puVar3;
    do {
      puVar12 = puVar12 + 1;
      lVar4 = _CFStringCompare(puVar3[lVar11],*puVar12,1);
      if (lVar4 == 0) {
        sVar9 = sVar9 - 1;
      }
      else {
        lVar11 = lVar11 + 1;
        puVar3[lVar11] = *puVar12;
      }
      lVar13 = lVar13 + -1;
    } while (lVar13 != 0);
  }
  uVar5 = _CFArrayCreate(*(undefined8 *)PTR__kCFAllocatorDefault_100014600,puVar3,sVar9,
                         PTR__kCFTypeArrayCallBacks_100014638);
LAB_100002500:
  _free(puVar10);
  return uVar5;
LAB_1000024fc:
  uVar5 = 0;
  goto LAB_100002500;
}



// ========================================
// MATCH: FUN_100002528
// Address:  0x100002528
// ========================================

void FUN_100002528(undefined8 *param_1)

{
  undefined8 *puVar1;
  bool bVar2;
  bool bVar3;
  int iVar4;
  char *pcVar5;
  undefined8 uVar6;
  undefined8 uVar7;
  long lVar8;
  long *plVar9;
  long lVar10;
  long lVar11;
  long lVar12;
  long lVar13;
  ulong uVar14;
  undefined8 uVar15;
  undefined8 *puVar16;
  long lVar17;
  code *pcVar18;
  undefined8 *puVar19;
  long *plVar20;
  undefined1 auVar21 [16];
  timeval local_510;
  undefined8 *local_500;
  __darwin_ino64_t _Stack_4f8;
  undefined8 local_4f0;
  undefined8 uStack_4e8;
  __darwin_time_t _Stack_4e0;
  long lStack_4d8;
  long local_4d0;
  long lStack_4c8;
  long local_4c0;
  long local_4b8;
  __darwin_time_t local_4b0;
  long lStack_4a8;
  off_t oStack_4a0;
  blkcnt_t bStack_498;
  undefined8 local_490;
  undefined8 uStack_488;
  __int64_t _Stack_480;
  __int64_t _Stack_478;
  char acStack_470 [1024];
  long local_70;
  
  local_70 = *(long *)PTR____stack_chk_guard_1000145e0;
  uVar14 = param_1[4];
  if ((uVar14 & 1) == 0) {
    pcVar5 = _getenv("NetFSPluginDebug");
    if (((uint)uVar14 >> 1 & 1) != 0) {
      if (pcVar5 == (char *)0x0) goto LAB_100002abc;
      pcVar5 = "%s: skip library [%s]";
      goto LAB_100002ab4;
    }
    if (pcVar5 != (char *)0x0) {
      _syslog_DARWIN_EXTSN(7,"%s: load Library [%s]");
    }
    uStack_488._0_4_ = 0;
    uStack_488._4_4_ = 0;
    local_490._0_4_ = 0;
    local_490._4_4_ = 0;
    _Stack_478 = 0;
    _Stack_480 = 0;
    lStack_4a8 = 0;
    local_4b0 = 0;
    bStack_498 = 0;
    oStack_4a0 = 0;
    lStack_4c8 = 0;
    local_4d0 = 0;
    local_4b8 = 0;
    local_4c0 = 0;
    uStack_4e8._0_4_ = 0;
    uStack_4e8._4_4_ = 0;
    local_4f0._0_4_ = 0;
    local_4f0._4_4_ = 0;
    lStack_4d8 = 0;
    _Stack_4e0 = 0;
    _Stack_4f8 = 0;
    local_500 = (undefined8 *)0x0;
    iVar4 = _pthread_mutex_lock((pthread_mutex_t *)&DAT_100018b50);
    if (iVar4 == 0) {
      lVar10 = _opendir(*param_1);
      if (lVar10 == 0) {
LAB_100002af4:
        ___error();
      }
      else {
        iVar4 = _dirfd(lVar10);
        iVar4 = _fstat(iVar4,(stat *)&local_500);
        if (iVar4 == -1) goto LAB_100002af4;
        lVar12 = param_1[1];
        bVar2 = SBORROW8(local_4d0,lVar12);
        lVar11 = local_4d0 - lVar12;
        bVar3 = false;
        if (local_4d0 == lVar12) {
          lVar13 = param_1[2];
          bVar2 = SBORROW8(lStack_4c8,lVar13);
          lVar11 = lStack_4c8 - lVar13;
          bVar3 = lStack_4c8 == lVar13;
        }
        if (bVar3 || lVar11 < 0 != bVar2) {
          bVar2 = SBORROW8(local_4c0,lVar12);
          lVar11 = local_4c0 - lVar12;
          bVar3 = false;
          if (local_4c0 == lVar12) {
            lVar12 = param_1[2];
            bVar2 = SBORROW8(local_4b8,lVar12);
            lVar11 = local_4b8 - lVar12;
            bVar3 = local_4b8 == lVar12;
          }
          if (!bVar3 && lVar11 < 0 == bVar2) goto LAB_1000029e0;
        }
        else {
LAB_1000029e0:
          local_510.tv_sec = 0;
          local_510.tv_usec = 0;
          local_510._12_4_ = 0;
          _gettimeofday(&local_510,(void *)0x0);
          param_1[1] = local_510.tv_sec;
          param_1[2] = (long)local_510.tv_usec * 1000;
          lVar11 = _readdir(lVar10);
          while (lVar11 != 0) {
            pcVar5 = _strrchr((char *)(lVar11 + 0x15),0x2e);
            if (((pcVar5 != (char *)0x0) && (iVar4 = _strcmp(pcVar5 + 1,"bundle"), iVar4 == 0)) &&
               (iVar4 = _strcmp((char *)(lVar11 + 0x15),"xpc.bundle"), iVar4 != 0)) {
              _snprintf(acStack_470,0x400,"%s/%s");
              FUN_100007bcc(acStack_470,param_1);
            }
            lVar11 = _readdir(lVar10);
          }
        }
      }
      iVar4 = _pthread_mutex_unlock((pthread_mutex_t *)&DAT_100018b50);
      if (iVar4 != 0) {
        _strerror(iVar4);
        _syslog_DARWIN_EXTSN(3,"ScanAllPluginsInLibrary: can\'t unlock plugin list mutex: %s");
      }
      if (lVar10 != 0) {
        _closedir(lVar10);
      }
      goto LAB_100002abc;
    }
    _strerror(iVar4);
    pcVar5 = "ScanAllPluginsInLibrary: can\'t lock plugin list mutex: %s";
    uVar6 = 3;
  }
  else {
    local_510.tv_sec = 0;
    iVar4 = _netfs_startUpXPCLibrary(*param_1,&local_510);
    if (iVar4 != 0) goto LAB_100002abc;
    if (local_510.tv_sec != 0) {
      lVar10 = _CFArrayGetCount();
      if (0 < lVar10) {
        lVar11 = 0;
        puVar1 = param_1 + 3;
        uVar15 = *(undefined8 *)PTR__kCFAllocatorDefault_100014600;
        uVar6 = *(undefined8 *)PTR__kCFAllocatorSystemDefault_100014610;
LAB_10000263c:
        lVar12 = _CFArrayGetValueAtIndex(local_510.tv_sec,lVar11);
        local_500 = (undefined8 *)0x0;
        if (((lVar12 != 0) && ((*(byte *)(param_1 + 4) & 1) != 0)) &&
           (iVar4 = _netfs_getLibraryEntryOverXPC(lVar12,&local_500), puVar19 = local_500,
           puVar16 = puVar1, iVar4 == 0)) {
          do {
            puVar16 = (undefined8 *)*puVar16;
            if (puVar16 == (undefined8 *)0x0) {
              if (puVar19 != (undefined8 *)0x0) {
                _snprintf(acStack_470,0x400,"%s/%s.%s");
                lVar12 = _CFStringCreateWithCString(uVar15,acStack_470,0x8000100);
                if (lVar12 != 0) {
                  lVar13 = _CFURLCreateWithFileSystemPath(uVar15,lVar12,0,0);
                  _CFRelease(lVar12);
                  if (lVar13 != 0) {
                    lVar12 = _CFPlugInCreate(0,lVar13);
                    _CFRelease(lVar13);
                    if (lVar12 != 0) {
                      plVar20 = puVar19 + 0xd;
                      lVar13 = *plVar20;
                      puVar19[2] = lVar12;
                      puVar19[0xb] = 0;
                      puVar19[0xc] = 0;
                      if (lVar13 != 0) goto LAB_100002900;
                      iVar4 = _pthread_mutex_lock((pthread_mutex_t *)(puVar19 + 3));
                      if (iVar4 != 0) {
                        _strerror(iVar4);
                        pcVar5 = "GetSetXPCPlugInStateInterface: can\'t lock interface mutex: %s";
                        goto LAB_1000028f8;
                      }
                      uVar7 = _CFUUIDGetConstantUUIDWithBytes
                                        (uVar6,0xf9,0xfb,0x60,0x4a,0x7a,0xab,0x41,0xecdd26e919558c37
                                         ,0x38);
                      lVar12 = _CFPlugInFindFactoriesForPlugInTypeInPlugIn(uVar7,puVar19[2]);
                      if (lVar12 == 0) goto LAB_1000028d8;
                      lVar13 = _CFArrayGetCount();
                      if (lVar13 < 1) goto LAB_1000028d0;
                      lVar17 = 0;
                      goto LAB_1000027cc;
                    }
                  }
                }
              }
              puVar19 = local_500;
              if (local_500 == (undefined8 *)0x0) goto LAB_100002754;
              break;
            }
            iVar4 = _strcmp((char *)puVar16[1],(char *)puVar19[1]);
          } while (iVar4 != 0);
          goto LAB_10000274c;
        }
        goto LAB_100002754;
      }
      goto LAB_100002abc;
    }
    pcVar5 = _getenv("NetFSPluginDebug");
    if (pcVar5 == (char *)0x0) goto LAB_100002abc;
    pcVar5 = "%s: no XPC plugins in library";
LAB_100002ab4:
    uVar6 = 7;
  }
  _syslog_DARWIN_EXTSN(uVar6,pcVar5);
LAB_100002abc:
  if (*(long *)PTR____stack_chk_guard_1000145e0 == local_70) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
LAB_1000027cc:
  do {
    lVar8 = _CFArrayGetValueAtIndex(lVar12,lVar17);
    if (lVar8 != 0) {
      uVar7 = _CFUUIDGetConstantUUIDWithBytes
                        (uVar6,0xf9,0xfb,0x60,0x4a,0x7a,0xab,0x41,0xecdd26e919558c37,0x38);
      plVar9 = (long *)_CFPlugInInstanceCreate(0,lVar8,uVar7);
      if (plVar9 != (long *)0x0) {
        pcVar18 = *(code **)(*plVar9 + 8);
        _CFUUIDGetConstantUUIDWithBytes
                  (uVar6,0x60,0x86,0xde,0x3c,0xed,0xbc,0x45,0xc2e2c73ced498150,0x10);
        auVar21 = _CFUUIDGetUUIDBytes();
        (*pcVar18)(plVar9,auVar21._0_8_,auVar21._8_8_,plVar20);
        (**(code **)(*plVar9 + 0x18))(plVar9);
        if (*plVar20 != 0) {
          _CFRelease(lVar12);
          iVar4 = _pthread_mutex_unlock((pthread_mutex_t *)(puVar19 + 3));
          if (iVar4 != 0) {
            auVar21 = FUN_10000c828();
            _CFStringCompare(*auVar21._0_8_,*auVar21._8_8_,1);
            return;
          }
          lVar13 = *plVar20;
          goto LAB_100002900;
        }
      }
    }
    lVar17 = lVar17 + 1;
  } while (lVar13 != lVar17);
LAB_1000028d0:
  _CFRelease(lVar12);
LAB_1000028d8:
  iVar4 = _pthread_mutex_unlock((pthread_mutex_t *)(puVar19 + 3));
  if (iVar4 != 0) {
    _strerror(iVar4);
    pcVar5 = "GetSetXPCPlugInStateInterface: can\'t unlock interface mutex: %s";
LAB_1000028f8:
    _syslog_DARWIN_EXTSN(3,pcVar5);
  }
  lVar13 = 0;
LAB_100002900:
  *plVar20 = lVar13;
  iVar4 = _netfs_setXPCPlugInState(local_500);
  if (iVar4 == 0) {
    *local_500 = *puVar1;
    *puVar1 = local_500;
  }
  else {
    puVar19 = local_500;
    if (local_500 != (undefined8 *)0x0) {
LAB_10000274c:
      _free(puVar19);
    }
  }
LAB_100002754:
  lVar11 = lVar11 + 1;
  if (lVar11 == lVar10) goto LAB_100002abc;
  goto LAB_10000263c;
}



// ========================================
// MATCH: _MountServerURL
// Address:  0x100002b80
// ========================================

undefined8
_MountServerURL(char *param_1,long param_2,size_t param_3,char *param_4,undefined8 param_5)

{
  size_t sVar1;
  long lVar2;
  long lVar3;
  char *pcVar4;
  undefined8 uVar5;
  long local_48;
  
  uVar5 = *(undefined8 *)PTR__kCFAllocatorDefault_100014600;
  sVar1 = _strlen(param_1);
  lVar2 = _CFURLCreateWithBytes(uVar5,param_1,sVar1,0x8000100,0);
  if (lVar2 == 0) {
    return 0xc;
  }
  local_48 = 0;
  if (param_2 == 0) {
    uVar5 = _netfs_MountURLWithAuthenticationSync(lVar2,0,0,0,param_5,&local_48);
  }
  else {
    lVar3 = _CFStringCreateWithCString(uVar5,param_2,0x8000100);
    if (lVar3 == 0) {
      uVar5 = 0xc;
      goto LAB_100002ccc;
    }
    uVar5 = _netfs_MountURLWithAuthenticationSync(lVar2,0,0,lVar3,param_5,&local_48);
    _CFRelease(lVar3);
  }
  _CFRelease(lVar2);
  lVar2 = local_48;
  if ((int)uVar5 != 0) {
    return uVar5;
  }
  lVar3 = _CFArrayGetCount(local_48);
  if (lVar3 < 1) {
    if (param_3 != 0) {
      uVar5 = 0;
      *param_4 = '\0';
      goto LAB_100002ccc;
    }
  }
  else {
    _CFArrayGetValueAtIndex(lVar2,0);
    pcVar4 = (char *)_NetFSCFStringtoCString();
    _strncpy(param_4,pcVar4,param_3);
    param_4[param_3 - 1] = '\0';
    _free(pcVar4);
  }
  uVar5 = 0;
LAB_100002ccc:
  _CFRelease(lVar2);
  return uVar5;
}



// ========================================
// MATCH: _netfs_ConnectToServerSync
// Address:  0x100002cf0
// ========================================

void _netfs_ConnectToServerSync
               (undefined8 param_1,undefined8 param_2,undefined8 param_3,undefined8 param_4)

{
  _netfs_MountURLWithAuthenticationSync(param_1,0,0,param_2,param_3,param_4);
  return;
}



// ========================================
// MATCH: _MountCompleteURL
// Address:  0x100002d08
// ========================================

void _MountCompleteURL(void)

{
  _MountURLWithAuthentication();
  return;
}



// ========================================
// MATCH: _MountURLWithAuthentication
// Address:  0x100002d38
// ========================================

undefined8
_MountURLWithAuthentication
          (char *param_1,long param_2,size_t param_3,char *param_4,undefined8 param_5,long param_6,
          long param_7,char *param_8,size_t param_9,undefined8 param_10)

{
  size_t sVar1;
  long lVar2;
  long lVar3;
  long lVar4;
  long lVar5;
  char *pcVar6;
  undefined8 uVar7;
  long local_58;
  
  if (param_7 != 0) {
    return 0x2d;
  }
  if ((param_8 != (char *)0x0) && (sVar1 = _strlen(param_8), param_9 != sVar1)) {
    return 0x16;
  }
  uVar7 = *(undefined8 *)PTR__kCFAllocatorDefault_100014600;
  sVar1 = _strlen(param_1);
  lVar2 = _CFURLCreateWithBytes(uVar7,param_1,sVar1,0x8000100,0);
  if (lVar2 == 0) {
    return 0xc;
  }
  lVar3 = 0;
  if ((param_2 == 0) || (lVar3 = _CFStringCreateWithCString(uVar7,param_2,0x8000100), lVar3 != 0)) {
    lVar4 = 0;
    if ((param_6 == 0) || (lVar4 = _CFStringCreateWithCString(uVar7,param_6,0x8000100), lVar4 != 0))
    {
      local_58 = 0;
      if (param_8 == (char *)0x0) {
        uVar7 = _netfs_MountURLWithAuthenticationSync(lVar2,lVar4,0,lVar3,param_10,&local_58);
      }
      else {
        lVar5 = _CFStringCreateWithCString(uVar7,param_8,0x8000100);
        if (lVar5 == 0) {
          if (lVar4 != 0) {
            _CFRelease(lVar4);
          }
          goto LAB_100002f2c;
        }
        uVar7 = _netfs_MountURLWithAuthenticationSync(lVar2,lVar4,lVar5,lVar3,param_10,&local_58);
        _CFRelease(lVar5);
      }
      if (lVar4 != 0) {
        _CFRelease(lVar4);
      }
      if (lVar3 != 0) {
        _CFRelease(lVar3);
      }
      _CFRelease(lVar2);
      lVar2 = local_58;
      if ((int)uVar7 != 0) {
        return uVar7;
      }
      lVar3 = _CFArrayGetCount(local_58);
      if (lVar3 < 1) {
        if (param_3 != 0) {
          uVar7 = 0;
          *param_4 = '\0';
          goto LAB_100002f3c;
        }
      }
      else {
        _CFArrayGetValueAtIndex(lVar2,0);
        pcVar6 = (char *)_NetFSCFStringtoCString();
        _strncpy(param_4,pcVar6,param_3);
        param_4[param_3 - 1] = '\0';
        _free(pcVar6);
      }
      uVar7 = 0;
      goto LAB_100002f3c;
    }
LAB_100002f2c:
    if (lVar3 != 0) {
      _CFRelease(lVar3);
    }
  }
  uVar7 = 0xc;
LAB_100002f3c:
  _CFRelease(lVar2);
  return uVar7;
}



// ========================================
// MATCH: _netfs_MountURLWithAuthenticationSync
// Address:  0x100002f58
// ========================================

undefined8
_netfs_MountURLWithAuthenticationSync
          (undefined8 param_1,undefined8 param_2,undefined8 param_3,undefined8 param_4,
          undefined8 param_5,undefined8 param_6)

{
  long lVar1;
  long lVar2;
  undefined8 uVar3;
  
  lVar1 = FUN_1000059c4(param_5,&DAT_100018c00,2);
  if (lVar1 == 0) {
    uVar3 = 0xc;
  }
  else {
    lVar2 = FUN_1000059c4(param_5,&DAT_100018c20,7);
    if (lVar2 == 0) {
      uVar3 = 0xc;
    }
    else {
      uVar3 = _NetFSMountURLWithAuthenticationSync
                        (param_1,param_2,param_3,param_4,lVar1,lVar2,param_6);
      _CFRelease(lVar2);
    }
    _CFRelease(lVar1);
  }
  return uVar3;
}



// ========================================
// MATCH: _netfs_log_message_tracer
// Address:  0x100003024
// ========================================

void _netfs_log_message_tracer(void)

{
  return;
}



// ========================================
// MATCH: _netfs_log_message_tracer_executable_name
// Address:  0x100003028
// ========================================

void _netfs_log_message_tracer_executable_name(void)

{
  return;
}



// ========================================
// MATCH: _netfs_log_message_tracer_scheme
// Address:  0x10000302c
// ========================================

void _netfs_log_message_tracer_scheme(void)

{
  return;
}



// ========================================
// MATCH: _netfs_log_message_tracer_result_on_fail
// Address:  0x100003030
// ========================================

void _netfs_log_message_tracer_result_on_fail(void)

{
  return;
}



// ========================================
// MATCH: _netfs_log_message_tracer_result
// Address:  0x100003034
// ========================================

void _netfs_log_message_tracer_result(void)

{
  return;
}



// ========================================
// MATCH: _netfs_log_message_tracer_auth_type
// Address:  0x100003038
// ========================================

void _netfs_log_message_tracer_auth_type(void)

{
  return;
}



// ========================================
// MATCH: _netfs_log_message_tracer_automounted
// Address:  0x10000303c
// ========================================

void _netfs_log_message_tracer_automounted(void)

{
  return;
}



// ========================================
// MATCH: _NetFSLogToMessageTracer
// Address:  0x100003040
// ========================================

void _NetFSLogToMessageTracer(void)

{
  return;
}



// ========================================
// MATCH: _PremountHomeDirectoryWithAuthentication
// Address:  0x100003044
// ========================================

undefined8
_PremountHomeDirectoryWithAuthentication
          (undefined8 param_1,undefined8 param_2,undefined8 param_3,undefined8 param_4,
          undefined8 param_5,undefined8 param_6,undefined8 param_7,undefined8 param_8,long param_9,
          char *param_10,size_t param_11)

{
  code *pcVar1;
  undefined8 uVar2;
  size_t sVar3;
  ulong unaff_x30;
  
  if (param_9 == 0) {
    if ((param_10 == (char *)0x0) || (sVar3 = _strlen(param_10), param_11 == sVar3)) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100003118);
        (*pcVar1)();
      }
      uVar2 = _NetFSMountHomeDirectoryWithAuthentication
                        (param_1,param_3,param_2,param_4,param_5,param_6,param_8,param_10);
      return uVar2;
    }
    uVar2 = 0x16;
  }
  else {
    uVar2 = 0x2d;
  }
  return uVar2;
}



// ========================================
// MATCH: _NetFSMountHomeDirectoryWithAuthentication
// Address:  0x100003124
// ========================================

ulong _NetFSMountHomeDirectoryWithAuthentication
                (undefined8 param_1,undefined8 param_2,undefined8 param_3,undefined8 param_4,
                size_t param_5,char *param_6,undefined8 param_7,undefined8 param_8,uint param_9,
                undefined4 *param_10)

{
  uid_t uVar1;
  uid_t uVar2;
  int iVar3;
  uint uVar5;
  int iVar6;
  int iVar7;
  uint uVar8;
  int iVar9;
  char *pcVar10;
  ulong uVar11;
  long lVar12;
  long lVar13;
  long lVar14;
  long lVar15;
  long lVar16;
  long lVar17;
  long lVar18;
  long lVar19;
  char *pcVar20;
  int *piVar21;
  uint *puVar22;
  gid_t gVar23;
  undefined4 uVar24;
  undefined8 uVar25;
  undefined8 uVar26;
  undefined8 uVar27;
  size_t sVar28;
  undefined1 auVar29 [16];
  long local_1620;
  undefined4 local_1614;
  stat local_1610;
  undefined2 local_157a;
  uint local_1578;
  uid_t local_1574;
  statfs local_1570;
  char acStack_cf1 [1025];
  statfs local_8f0;
  long local_70;
  uid_t uVar4;
  
  auVar29 = (*(code *)PTR____chkstk_darwin_100014660)();
  pcVar20 = auVar29._0_8_;
  local_70 = *(long *)PTR____stack_chk_guard_1000145e0;
  local_157a = 0;
  local_1570.f_mntonname[400] = '\0';
  local_1570.f_mntonname[0x191] = '\0';
  local_1570.f_mntonname[0x192] = '\0';
  local_1570.f_mntonname[0x193] = '\0';
  local_1570.f_mntonname[0x194] = '\0';
  local_1570.f_mntonname[0x195] = '\0';
  local_1570.f_mntonname[0x196] = '\0';
  local_1570.f_mntonname[0x197] = '\0';
  local_1570.f_mntonname[0x188] = '\0';
  local_1570.f_mntonname[0x189] = '\0';
  local_1570.f_mntonname[0x18a] = '\0';
  local_1570.f_mntonname[0x18b] = '\0';
  local_1570.f_mntonname[0x18c] = '\0';
  local_1570.f_mntonname[0x18d] = '\0';
  local_1570.f_mntonname[0x18e] = '\0';
  local_1570.f_mntonname[399] = '\0';
  local_1570.f_mntonname[0x1a0] = '\0';
  local_1570.f_mntonname[0x1a1] = '\0';
  local_1570.f_mntonname[0x1a2] = '\0';
  local_1570.f_mntonname[0x1a3] = '\0';
  local_1570.f_mntonname[0x1a4] = '\0';
  local_1570.f_mntonname[0x1a5] = '\0';
  local_1570.f_mntonname[0x1a6] = '\0';
  local_1570.f_mntonname[0x1a7] = '\0';
  local_1570.f_mntonname[0x198] = '\0';
  local_1570.f_mntonname[0x199] = '\0';
  local_1570.f_mntonname[0x19a] = '\0';
  local_1570.f_mntonname[0x19b] = '\0';
  local_1570.f_mntonname[0x19c] = '\0';
  local_1570.f_mntonname[0x19d] = '\0';
  local_1570.f_mntonname[0x19e] = '\0';
  local_1570.f_mntonname[0x19f] = '\0';
  local_1570.f_mntonname[0x170] = '\0';
  local_1570.f_mntonname[0x171] = '\0';
  local_1570.f_mntonname[0x172] = '\0';
  local_1570.f_mntonname[0x173] = '\0';
  local_1570.f_mntonname[0x174] = '\0';
  local_1570.f_mntonname[0x175] = '\0';
  local_1570.f_mntonname[0x176] = '\0';
  local_1570.f_mntonname[0x177] = '\0';
  local_1570.f_mntonname[0x168] = '\0';
  local_1570.f_mntonname[0x169] = '\0';
  local_1570.f_mntonname[0x16a] = '\0';
  local_1570.f_mntonname[0x16b] = '\0';
  local_1570.f_mntonname[0x16c] = '\0';
  local_1570.f_mntonname[0x16d] = '\0';
  local_1570.f_mntonname[0x16e] = '\0';
  local_1570.f_mntonname[0x16f] = '\0';
  local_1570.f_mntonname[0x180] = '\0';
  local_1570.f_mntonname[0x181] = '\0';
  local_1570.f_mntonname[0x182] = '\0';
  local_1570.f_mntonname[0x183] = '\0';
  local_1570.f_mntonname[0x184] = '\0';
  local_1570.f_mntonname[0x185] = '\0';
  local_1570.f_mntonname[0x186] = '\0';
  local_1570.f_mntonname[0x187] = '\0';
  local_1570.f_mntonname[0x178] = '\0';
  local_1570.f_mntonname[0x179] = '\0';
  local_1570.f_mntonname[0x17a] = '\0';
  local_1570.f_mntonname[0x17b] = '\0';
  local_1570.f_mntonname[0x17c] = '\0';
  local_1570.f_mntonname[0x17d] = '\0';
  local_1570.f_mntonname[0x17e] = '\0';
  local_1570.f_mntonname[0x17f] = '\0';
  local_1570.f_mntonname[0x150] = '\0';
  local_1570.f_mntonname[0x151] = '\0';
  local_1570.f_mntonname[0x152] = '\0';
  local_1570.f_mntonname[0x153] = '\0';
  local_1570.f_mntonname[0x154] = '\0';
  local_1570.f_mntonname[0x155] = '\0';
  local_1570.f_mntonname[0x156] = '\0';
  local_1570.f_mntonname[0x157] = '\0';
  local_1570.f_mntonname[0x148] = '\0';
  local_1570.f_mntonname[0x149] = '\0';
  local_1570.f_mntonname[0x14a] = '\0';
  local_1570.f_mntonname[0x14b] = '\0';
  local_1570.f_mntonname[0x14c] = '\0';
  local_1570.f_mntonname[0x14d] = '\0';
  local_1570.f_mntonname[0x14e] = '\0';
  local_1570.f_mntonname[0x14f] = '\0';
  local_1570.f_mntonname[0x160] = '\0';
  local_1570.f_mntonname[0x161] = '\0';
  local_1570.f_mntonname[0x162] = '\0';
  local_1570.f_mntonname[0x163] = '\0';
  local_1570.f_mntonname[0x164] = '\0';
  local_1570.f_mntonname[0x165] = '\0';
  local_1570.f_mntonname[0x166] = '\0';
  local_1570.f_mntonname[0x167] = '\0';
  local_1570.f_mntonname[0x158] = '\0';
  local_1570.f_mntonname[0x159] = '\0';
  local_1570.f_mntonname[0x15a] = '\0';
  local_1570.f_mntonname[0x15b] = '\0';
  local_1570.f_mntonname[0x15c] = '\0';
  local_1570.f_mntonname[0x15d] = '\0';
  local_1570.f_mntonname[0x15e] = '\0';
  local_1570.f_mntonname[0x15f] = '\0';
  local_1570.f_mntonname[0x130] = '\0';
  local_1570.f_mntonname[0x131] = '\0';
  local_1570.f_mntonname[0x132] = '\0';
  local_1570.f_mntonname[0x133] = '\0';
  local_1570.f_mntonname[0x134] = '\0';
  local_1570.f_mntonname[0x135] = '\0';
  local_1570.f_mntonname[0x136] = '\0';
  local_1570.f_mntonname[0x137] = '\0';
  local_1570.f_mntonname[0x128] = '\0';
  local_1570.f_mntonname[0x129] = '\0';
  local_1570.f_mntonname[0x12a] = '\0';
  local_1570.f_mntonname[299] = '\0';
  local_1570.f_mntonname[300] = '\0';
  local_1570.f_mntonname[0x12d] = '\0';
  local_1570.f_mntonname[0x12e] = '\0';
  local_1570.f_mntonname[0x12f] = '\0';
  local_1570.f_mntonname[0x140] = '\0';
  local_1570.f_mntonname[0x141] = '\0';
  local_1570.f_mntonname[0x142] = '\0';
  local_1570.f_mntonname[0x143] = '\0';
  local_1570.f_mntonname[0x144] = '\0';
  local_1570.f_mntonname[0x145] = '\0';
  local_1570.f_mntonname[0x146] = '\0';
  local_1570.f_mntonname[0x147] = '\0';
  local_1570.f_mntonname[0x138] = '\0';
  local_1570.f_mntonname[0x139] = '\0';
  local_1570.f_mntonname[0x13a] = '\0';
  local_1570.f_mntonname[0x13b] = '\0';
  local_1570.f_mntonname[0x13c] = '\0';
  local_1570.f_mntonname[0x13d] = '\0';
  local_1570.f_mntonname[0x13e] = '\0';
  local_1570.f_mntonname[0x13f] = '\0';
  local_1570.f_mntonname[0x110] = '\0';
  local_1570.f_mntonname[0x111] = '\0';
  local_1570.f_mntonname[0x112] = '\0';
  local_1570.f_mntonname[0x113] = '\0';
  local_1570.f_mntonname[0x114] = '\0';
  local_1570.f_mntonname[0x115] = '\0';
  local_1570.f_mntonname[0x116] = '\0';
  local_1570.f_mntonname[0x117] = '\0';
  local_1570.f_mntonname[0x108] = '\0';
  local_1570.f_mntonname[0x109] = '\0';
  local_1570.f_mntonname[0x10a] = '\0';
  local_1570.f_mntonname[0x10b] = '\0';
  local_1570.f_mntonname[0x10c] = '\0';
  local_1570.f_mntonname[0x10d] = '\0';
  local_1570.f_mntonname[0x10e] = '\0';
  local_1570.f_mntonname[0x10f] = '\0';
  local_1570.f_mntonname[0x120] = '\0';
  local_1570.f_mntonname[0x121] = '\0';
  local_1570.f_mntonname[0x122] = '\0';
  local_1570.f_mntonname[0x123] = '\0';
  local_1570.f_mntonname[0x124] = '\0';
  local_1570.f_mntonname[0x125] = '\0';
  local_1570.f_mntonname[0x126] = '\0';
  local_1570.f_mntonname[0x127] = '\0';
  local_1570.f_mntonname[0x118] = '\0';
  local_1570.f_mntonname[0x119] = '\0';
  local_1570.f_mntonname[0x11a] = '\0';
  local_1570.f_mntonname[0x11b] = '\0';
  local_1570.f_mntonname[0x11c] = '\0';
  local_1570.f_mntonname[0x11d] = '\0';
  local_1570.f_mntonname[0x11e] = '\0';
  local_1570.f_mntonname[0x11f] = '\0';
  local_1570.f_mntonname[0xf0] = '\0';
  local_1570.f_mntonname[0xf1] = '\0';
  local_1570.f_mntonname[0xf2] = '\0';
  local_1570.f_mntonname[0xf3] = '\0';
  local_1570.f_mntonname[0xf4] = '\0';
  local_1570.f_mntonname[0xf5] = '\0';
  local_1570.f_mntonname[0xf6] = '\0';
  local_1570.f_mntonname[0xf7] = '\0';
  local_1570.f_mntonname[0xe8] = '\0';
  local_1570.f_mntonname[0xe9] = '\0';
  local_1570.f_mntonname[0xea] = '\0';
  local_1570.f_mntonname[0xeb] = '\0';
  local_1570.f_mntonname[0xec] = '\0';
  local_1570.f_mntonname[0xed] = '\0';
  local_1570.f_mntonname[0xee] = '\0';
  local_1570.f_mntonname[0xef] = '\0';
  local_1570.f_mntonname[0x100] = '\0';
  local_1570.f_mntonname[0x101] = '\0';
  local_1570.f_mntonname[0x102] = '\0';
  local_1570.f_mntonname[0x103] = '\0';
  local_1570.f_mntonname[0x104] = '\0';
  local_1570.f_mntonname[0x105] = '\0';
  local_1570.f_mntonname[0x106] = '\0';
  local_1570.f_mntonname[0x107] = '\0';
  local_1570.f_mntonname[0xf8] = '\0';
  local_1570.f_mntonname[0xf9] = '\0';
  local_1570.f_mntonname[0xfa] = '\0';
  local_1570.f_mntonname[0xfb] = '\0';
  local_1570.f_mntonname[0xfc] = '\0';
  local_1570.f_mntonname[0xfd] = '\0';
  local_1570.f_mntonname[0xfe] = '\0';
  local_1570.f_mntonname[0xff] = '\0';
  local_1570.f_mntonname[0xd0] = '\0';
  local_1570.f_mntonname[0xd1] = '\0';
  local_1570.f_mntonname[0xd2] = '\0';
  local_1570.f_mntonname[0xd3] = '\0';
  local_1570.f_mntonname[0xd4] = '\0';
  local_1570.f_mntonname[0xd5] = '\0';
  local_1570.f_mntonname[0xd6] = '\0';
  local_1570.f_mntonname[0xd7] = '\0';
  local_1570.f_mntonname[200] = '\0';
  local_1570.f_mntonname[0xc9] = '\0';
  local_1570.f_mntonname[0xca] = '\0';
  local_1570.f_mntonname[0xcb] = '\0';
  local_1570.f_mntonname[0xcc] = '\0';
  local_1570.f_mntonname[0xcd] = '\0';
  local_1570.f_mntonname[0xce] = '\0';
  local_1570.f_mntonname[0xcf] = '\0';
  local_1570.f_mntonname[0xe0] = '\0';
  local_1570.f_mntonname[0xe1] = '\0';
  local_1570.f_mntonname[0xe2] = '\0';
  local_1570.f_mntonname[0xe3] = '\0';
  local_1570.f_mntonname[0xe4] = '\0';
  local_1570.f_mntonname[0xe5] = '\0';
  local_1570.f_mntonname[0xe6] = '\0';
  local_1570.f_mntonname[0xe7] = '\0';
  local_1570.f_mntonname[0xd8] = '\0';
  local_1570.f_mntonname[0xd9] = '\0';
  local_1570.f_mntonname[0xda] = '\0';
  local_1570.f_mntonname[0xdb] = '\0';
  local_1570.f_mntonname[0xdc] = '\0';
  local_1570.f_mntonname[0xdd] = '\0';
  local_1570.f_mntonname[0xde] = '\0';
  local_1570.f_mntonname[0xdf] = '\0';
  local_1570.f_mntonname[0xb0] = '\0';
  local_1570.f_mntonname[0xb1] = '\0';
  local_1570.f_mntonname[0xb2] = '\0';
  local_1570.f_mntonname[0xb3] = '\0';
  local_1570.f_mntonname[0xb4] = '\0';
  local_1570.f_mntonname[0xb5] = '\0';
  local_1570.f_mntonname[0xb6] = '\0';
  local_1570.f_mntonname[0xb7] = '\0';
  local_1570.f_mntonname[0xa8] = '\0';
  local_1570.f_mntonname[0xa9] = '\0';
  local_1570.f_mntonname[0xaa] = '\0';
  local_1570.f_mntonname[0xab] = '\0';
  local_1570.f_mntonname[0xac] = '\0';
  local_1570.f_mntonname[0xad] = '\0';
  local_1570.f_mntonname[0xae] = '\0';
  local_1570.f_mntonname[0xaf] = '\0';
  local_1570.f_mntonname[0xc0] = '\0';
  local_1570.f_mntonname[0xc1] = '\0';
  local_1570.f_mntonname[0xc2] = '\0';
  local_1570.f_mntonname[0xc3] = '\0';
  local_1570.f_mntonname[0xc4] = '\0';
  local_1570.f_mntonname[0xc5] = '\0';
  local_1570.f_mntonname[0xc6] = '\0';
  local_1570.f_mntonname[199] = '\0';
  local_1570.f_mntonname[0xb8] = '\0';
  local_1570.f_mntonname[0xb9] = '\0';
  local_1570.f_mntonname[0xba] = '\0';
  local_1570.f_mntonname[0xbb] = '\0';
  local_1570.f_mntonname[0xbc] = '\0';
  local_1570.f_mntonname[0xbd] = '\0';
  local_1570.f_mntonname[0xbe] = '\0';
  local_1570.f_mntonname[0xbf] = '\0';
  local_1570.f_mntonname[0x90] = '\0';
  local_1570.f_mntonname[0x91] = '\0';
  local_1570.f_mntonname[0x92] = '\0';
  local_1570.f_mntonname[0x93] = '\0';
  local_1570.f_mntonname[0x94] = '\0';
  local_1570.f_mntonname[0x95] = '\0';
  local_1570.f_mntonname[0x96] = '\0';
  local_1570.f_mntonname[0x97] = '\0';
  local_1570.f_mntonname[0x88] = '\0';
  local_1570.f_mntonname[0x89] = '\0';
  local_1570.f_mntonname[0x8a] = '\0';
  local_1570.f_mntonname[0x8b] = '\0';
  local_1570.f_mntonname[0x8c] = '\0';
  local_1570.f_mntonname[0x8d] = '\0';
  local_1570.f_mntonname[0x8e] = '\0';
  local_1570.f_mntonname[0x8f] = '\0';
  local_1570.f_mntonname[0xa0] = '\0';
  local_1570.f_mntonname[0xa1] = '\0';
  local_1570.f_mntonname[0xa2] = '\0';
  local_1570.f_mntonname[0xa3] = '\0';
  local_1570.f_mntonname[0xa4] = '\0';
  local_1570.f_mntonname[0xa5] = '\0';
  local_1570.f_mntonname[0xa6] = '\0';
  local_1570.f_mntonname[0xa7] = '\0';
  local_1570.f_mntonname[0x98] = '\0';
  local_1570.f_mntonname[0x99] = '\0';
  local_1570.f_mntonname[0x9a] = '\0';
  local_1570.f_mntonname[0x9b] = '\0';
  local_1570.f_mntonname[0x9c] = '\0';
  local_1570.f_mntonname[0x9d] = '\0';
  local_1570.f_mntonname[0x9e] = '\0';
  local_1570.f_mntonname[0x9f] = '\0';
  local_1570.f_mntonname[0x70] = '\0';
  local_1570.f_mntonname[0x71] = '\0';
  local_1570.f_mntonname[0x72] = '\0';
  local_1570.f_mntonname[0x73] = '\0';
  local_1570.f_mntonname[0x74] = '\0';
  local_1570.f_mntonname[0x75] = '\0';
  local_1570.f_mntonname[0x76] = '\0';
  local_1570.f_mntonname[0x77] = '\0';
  local_1570.f_mntonname[0x68] = '\0';
  local_1570.f_mntonname[0x69] = '\0';
  local_1570.f_mntonname[0x6a] = '\0';
  local_1570.f_mntonname[0x6b] = '\0';
  local_1570.f_mntonname[0x6c] = '\0';
  local_1570.f_mntonname[0x6d] = '\0';
  local_1570.f_mntonname[0x6e] = '\0';
  local_1570.f_mntonname[0x6f] = '\0';
  local_1570.f_mntonname[0x80] = '\0';
  local_1570.f_mntonname[0x81] = '\0';
  local_1570.f_mntonname[0x82] = '\0';
  local_1570.f_mntonname[0x83] = '\0';
  local_1570.f_mntonname[0x84] = '\0';
  local_1570.f_mntonname[0x85] = '\0';
  local_1570.f_mntonname[0x86] = '\0';
  local_1570.f_mntonname[0x87] = '\0';
  local_1570.f_mntonname[0x78] = '\0';
  local_1570.f_mntonname[0x79] = '\0';
  local_1570.f_mntonname[0x7a] = '\0';
  local_1570.f_mntonname[0x7b] = '\0';
  local_1570.f_mntonname[0x7c] = '\0';
  local_1570.f_mntonname[0x7d] = '\0';
  local_1570.f_mntonname[0x7e] = '\0';
  local_1570.f_mntonname[0x7f] = '\0';
  local_1570.f_mntonname[0x50] = '\0';
  local_1570.f_mntonname[0x51] = '\0';
  local_1570.f_mntonname[0x52] = '\0';
  local_1570.f_mntonname[0x53] = '\0';
  local_1570.f_mntonname[0x54] = '\0';
  local_1570.f_mntonname[0x55] = '\0';
  local_1570.f_mntonname[0x56] = '\0';
  local_1570.f_mntonname[0x57] = '\0';
  local_1570.f_mntonname[0x48] = '\0';
  local_1570.f_mntonname[0x49] = '\0';
  local_1570.f_mntonname[0x4a] = '\0';
  local_1570.f_mntonname[0x4b] = '\0';
  local_1570.f_mntonname[0x4c] = '\0';
  local_1570.f_mntonname[0x4d] = '\0';
  local_1570.f_mntonname[0x4e] = '\0';
  local_1570.f_mntonname[0x4f] = '\0';
  local_1570.f_mntonname[0x60] = '\0';
  local_1570.f_mntonname[0x61] = '\0';
  local_1570.f_mntonname[0x62] = '\0';
  local_1570.f_mntonname[99] = '\0';
  local_1570.f_mntonname[100] = '\0';
  local_1570.f_mntonname[0x65] = '\0';
  local_1570.f_mntonname[0x66] = '\0';
  local_1570.f_mntonname[0x67] = '\0';
  local_1570.f_mntonname[0x58] = '\0';
  local_1570.f_mntonname[0x59] = '\0';
  local_1570.f_mntonname[0x5a] = '\0';
  local_1570.f_mntonname[0x5b] = '\0';
  local_1570.f_mntonname[0x5c] = '\0';
  local_1570.f_mntonname[0x5d] = '\0';
  local_1570.f_mntonname[0x5e] = '\0';
  local_1570.f_mntonname[0x5f] = '\0';
  local_1570.f_mntonname[0x30] = '\0';
  local_1570.f_mntonname[0x31] = '\0';
  local_1570.f_mntonname[0x32] = '\0';
  local_1570.f_mntonname[0x33] = '\0';
  local_1570.f_mntonname[0x34] = '\0';
  local_1570.f_mntonname[0x35] = '\0';
  local_1570.f_mntonname[0x36] = '\0';
  local_1570.f_mntonname[0x37] = '\0';
  local_1570.f_mntonname[0x28] = '\0';
  local_1570.f_mntonname[0x29] = '\0';
  local_1570.f_mntonname[0x2a] = '\0';
  local_1570.f_mntonname[0x2b] = '\0';
  local_1570.f_mntonname[0x2c] = '\0';
  local_1570.f_mntonname[0x2d] = '\0';
  local_1570.f_mntonname[0x2e] = '\0';
  local_1570.f_mntonname[0x2f] = '\0';
  local_1570.f_mntonname[0x40] = '\0';
  local_1570.f_mntonname[0x41] = '\0';
  local_1570.f_mntonname[0x42] = '\0';
  local_1570.f_mntonname[0x43] = '\0';
  local_1570.f_mntonname[0x44] = '\0';
  local_1570.f_mntonname[0x45] = '\0';
  local_1570.f_mntonname[0x46] = '\0';
  local_1570.f_mntonname[0x47] = '\0';
  local_1570.f_mntonname[0x38] = '\0';
  local_1570.f_mntonname[0x39] = '\0';
  local_1570.f_mntonname[0x3a] = '\0';
  local_1570.f_mntonname[0x3b] = '\0';
  local_1570.f_mntonname[0x3c] = '\0';
  local_1570.f_mntonname[0x3d] = '\0';
  local_1570.f_mntonname[0x3e] = '\0';
  local_1570.f_mntonname[0x3f] = '\0';
  local_1570.f_mntonname[0x10] = '\0';
  local_1570.f_mntonname[0x11] = '\0';
  local_1570.f_mntonname[0x12] = '\0';
  local_1570.f_mntonname[0x13] = '\0';
  local_1570.f_mntonname[0x14] = '\0';
  local_1570.f_mntonname[0x15] = '\0';
  local_1570.f_mntonname[0x16] = '\0';
  local_1570.f_mntonname[0x17] = '\0';
  local_1570.f_mntonname[8] = '\0';
  local_1570.f_mntonname[9] = '\0';
  local_1570.f_mntonname[10] = '\0';
  local_1570.f_mntonname[0xb] = '\0';
  local_1570.f_mntonname[0xc] = '\0';
  local_1570.f_mntonname[0xd] = '\0';
  local_1570.f_mntonname[0xe] = '\0';
  local_1570.f_mntonname[0xf] = '\0';
  local_1570.f_mntonname[0x20] = '\0';
  local_1570.f_mntonname[0x21] = '\0';
  local_1570.f_mntonname[0x22] = '\0';
  local_1570.f_mntonname[0x23] = '\0';
  local_1570.f_mntonname[0x24] = '\0';
  local_1570.f_mntonname[0x25] = '\0';
  local_1570.f_mntonname[0x26] = '\0';
  local_1570.f_mntonname[0x27] = '\0';
  local_1570.f_mntonname[0x18] = '\0';
  local_1570.f_mntonname[0x19] = '\0';
  local_1570.f_mntonname[0x1a] = '\0';
  local_1570.f_mntonname[0x1b] = '\0';
  local_1570.f_mntonname[0x1c] = '\0';
  local_1570.f_mntonname[0x1d] = '\0';
  local_1570.f_mntonname[0x1e] = '\0';
  local_1570.f_mntonname[0x1f] = '\0';
  local_1570.f_fstypename[0] = '\0';
  local_1570.f_fstypename[1] = '\0';
  local_1570.f_fstypename[2] = '\0';
  local_1570.f_fstypename[3] = '\0';
  local_1570.f_fstypename[4] = '\0';
  local_1570.f_fstypename[5] = '\0';
  local_1570.f_fstypename[6] = '\0';
  local_1570.f_fstypename[7] = '\0';
  local_1570.f_flags = 0;
  local_1570.f_fssubtype = 0;
  local_1570.f_mntonname[0] = '\0';
  local_1570.f_mntonname[1] = '\0';
  local_1570.f_mntonname[2] = '\0';
  local_1570.f_mntonname[3] = '\0';
  local_1570.f_mntonname[4] = '\0';
  local_1570.f_mntonname[5] = '\0';
  local_1570.f_mntonname[6] = '\0';
  local_1570.f_mntonname[7] = '\0';
  local_1570.f_fstypename[8] = '\0';
  local_1570.f_fstypename[9] = '\0';
  local_1570.f_fstypename[10] = '\0';
  local_1570.f_fstypename[0xb] = '\0';
  local_1570.f_fstypename[0xc] = '\0';
  local_1570.f_fstypename[0xd] = '\0';
  local_1570.f_fstypename[0xe] = '\0';
  local_1570.f_fstypename[0xf] = '\0';
  local_1570.f_ffree = 0;
  local_1570.f_files = 0;
  local_1570.f_owner = 0;
  local_1570.f_type = 0;
  local_1570.f_fsid.val[0] = 0;
  local_1570.f_fsid.val[1] = 0;
  local_1570.f_blocks = 0;
  local_1570.f_bsize = 0;
  local_1570.f_iosize = 0;
  local_1570.f_bavail = 0;
  local_1570.f_bfree = 0;
  local_1610.st_gen = 0;
  local_1610.st_lspare = 0;
  local_1610.st_blksize = 0;
  local_1610.st_flags = 0;
  local_1610.st_qspare[1] = 0;
  local_1610.st_qspare[0] = 0;
  local_1610.st_birthtimespec.tv_nsec = 0;
  local_1610.st_birthtimespec.tv_sec = 0;
  local_1610.st_blocks = 0;
  local_1610.st_size = 0;
  local_1610.st_mtimespec.tv_nsec = 0;
  local_1610.st_mtimespec.tv_sec = 0;
  local_1610.st_ctimespec.tv_nsec = 0;
  local_1610.st_ctimespec.tv_sec = 0;
  local_1610.st_rdev = 0;
  local_1610._28_4_ = 0;
  local_1610.st_uid = 0;
  local_1610.st_gid = 0;
  local_1610.st_atimespec.tv_nsec = 0;
  local_1610.st_atimespec.tv_sec = 0;
  local_1610.st_ino = 0;
  local_1610.st_dev = 0;
  local_1610.st_mode = 0;
  local_1610.st_nlink = 0;
  local_1614 = 0;
  local_1620 = 0;
  uVar2 = _geteuid();
  pcVar10 = _strchr(pcVar20,0x3a);
  if (pcVar10 == (char *)0x0) {
    pcVar10 = _strdup("unknown scheme");
    if (pcVar10 == (char *)0x0) {
      uVar11 = 0xc;
      goto LAB_1000032b4;
    }
  }
  else {
    sVar28 = (long)pcVar10 - (long)pcVar20;
    pcVar10 = (char *)_malloc_type_malloc(sVar28 + 1,0x196a5843);
    _memcpy(pcVar10,pcVar20,sVar28);
    pcVar10[sVar28] = '\0';
  }
  uVar4 = (uid_t)param_4;
  iVar3 = _seteuid(uVar4);
  if (iVar3 != 0) {
    _syslog_DARWIN_EXTSN(4,"seteuid failed with \'%d\'\n");
  }
  uVar11 = FUN_100003bc0(auVar29._8_8_,param_3,acStack_cf1,(long)&local_157a + 1,&local_157a);
  iVar3 = _seteuid(uVar2);
  if (iVar3 != 0) {
    _syslog_DARWIN_EXTSN(4,"seteuid failed with \'%d\'\n");
  }
  if ((int)uVar11 != 0) goto LAB_1000032ac;
  if (param_6 != (char *)0x0) {
    _strncpy(param_6,acStack_cf1,param_5 - 1);
    param_6[param_5 - 1] = '\0';
  }
  if ((char)local_157a == '\x01') {
    _free(pcVar10);
    if (param_10 != (undefined4 *)0x0) {
      uVar11 = 0;
      *param_10 = 0;
      goto LAB_1000032b4;
    }
  }
  else {
    local_1578 = 0;
    uVar5 = FUN_100004300(acStack_cf1,param_4,&local_1578);
    uVar8 = local_1578;
    if (uVar5 < 2) {
LAB_100003a08:
      if (param_10 != (undefined4 *)0x0) {
        uVar24 = 0;
LAB_100003a10:
        *param_10 = uVar24;
      }
    }
    else {
      if (uVar5 == 2) {
        local_8f0.f_mntonname[0x1a0] = '\0';
        local_8f0.f_mntonname[0x1a1] = '\0';
        local_8f0.f_mntonname[0x1a2] = '\0';
        local_8f0.f_mntonname[0x1a3] = '\0';
        local_8f0.f_mntonname[0x1a4] = '\0';
        local_8f0.f_mntonname[0x1a5] = '\0';
        local_8f0.f_mntonname[0x1a6] = '\0';
        local_8f0.f_mntonname[0x1a7] = '\0';
        local_8f0.f_mntonname[0x198] = '\0';
        local_8f0.f_mntonname[0x199] = '\0';
        local_8f0.f_mntonname[0x19a] = '\0';
        local_8f0.f_mntonname[0x19b] = '\0';
        local_8f0.f_mntonname[0x19c] = '\0';
        local_8f0.f_mntonname[0x19d] = '\0';
        local_8f0.f_mntonname[0x19e] = '\0';
        local_8f0.f_mntonname[0x19f] = '\0';
        local_8f0.f_mntonname[400] = '\0';
        local_8f0.f_mntonname[0x191] = '\0';
        local_8f0.f_mntonname[0x192] = '\0';
        local_8f0.f_mntonname[0x193] = '\0';
        local_8f0.f_mntonname[0x194] = '\0';
        local_8f0.f_mntonname[0x195] = '\0';
        local_8f0.f_mntonname[0x196] = '\0';
        local_8f0.f_mntonname[0x197] = '\0';
        local_8f0.f_mntonname[0x188] = '\0';
        local_8f0.f_mntonname[0x189] = '\0';
        local_8f0.f_mntonname[0x18a] = '\0';
        local_8f0.f_mntonname[0x18b] = '\0';
        local_8f0.f_mntonname[0x18c] = '\0';
        local_8f0.f_mntonname[0x18d] = '\0';
        local_8f0.f_mntonname[0x18e] = '\0';
        local_8f0.f_mntonname[399] = '\0';
        local_8f0.f_mntonname[0x180] = '\0';
        local_8f0.f_mntonname[0x181] = '\0';
        local_8f0.f_mntonname[0x182] = '\0';
        local_8f0.f_mntonname[0x183] = '\0';
        local_8f0.f_mntonname[0x184] = '\0';
        local_8f0.f_mntonname[0x185] = '\0';
        local_8f0.f_mntonname[0x186] = '\0';
        local_8f0.f_mntonname[0x187] = '\0';
        local_8f0.f_mntonname[0x178] = '\0';
        local_8f0.f_mntonname[0x179] = '\0';
        local_8f0.f_mntonname[0x17a] = '\0';
        local_8f0.f_mntonname[0x17b] = '\0';
        local_8f0.f_mntonname[0x17c] = '\0';
        local_8f0.f_mntonname[0x17d] = '\0';
        local_8f0.f_mntonname[0x17e] = '\0';
        local_8f0.f_mntonname[0x17f] = '\0';
        local_8f0.f_mntonname[0x170] = '\0';
        local_8f0.f_mntonname[0x171] = '\0';
        local_8f0.f_mntonname[0x172] = '\0';
        local_8f0.f_mntonname[0x173] = '\0';
        local_8f0.f_mntonname[0x174] = '\0';
        local_8f0.f_mntonname[0x175] = '\0';
        local_8f0.f_mntonname[0x176] = '\0';
        local_8f0.f_mntonname[0x177] = '\0';
        local_8f0.f_mntonname[0x168] = '\0';
        local_8f0.f_mntonname[0x169] = '\0';
        local_8f0.f_mntonname[0x16a] = '\0';
        local_8f0.f_mntonname[0x16b] = '\0';
        local_8f0.f_mntonname[0x16c] = '\0';
        local_8f0.f_mntonname[0x16d] = '\0';
        local_8f0.f_mntonname[0x16e] = '\0';
        local_8f0.f_mntonname[0x16f] = '\0';
        local_8f0.f_mntonname[0x160] = '\0';
        local_8f0.f_mntonname[0x161] = '\0';
        local_8f0.f_mntonname[0x162] = '\0';
        local_8f0.f_mntonname[0x163] = '\0';
        local_8f0.f_mntonname[0x164] = '\0';
        local_8f0.f_mntonname[0x165] = '\0';
        local_8f0.f_mntonname[0x166] = '\0';
        local_8f0.f_mntonname[0x167] = '\0';
        local_8f0.f_mntonname[0x158] = '\0';
        local_8f0.f_mntonname[0x159] = '\0';
        local_8f0.f_mntonname[0x15a] = '\0';
        local_8f0.f_mntonname[0x15b] = '\0';
        local_8f0.f_mntonname[0x15c] = '\0';
        local_8f0.f_mntonname[0x15d] = '\0';
        local_8f0.f_mntonname[0x15e] = '\0';
        local_8f0.f_mntonname[0x15f] = '\0';
        local_8f0.f_mntonname[0x150] = '\0';
        local_8f0.f_mntonname[0x151] = '\0';
        local_8f0.f_mntonname[0x152] = '\0';
        local_8f0.f_mntonname[0x153] = '\0';
        local_8f0.f_mntonname[0x154] = '\0';
        local_8f0.f_mntonname[0x155] = '\0';
        local_8f0.f_mntonname[0x156] = '\0';
        local_8f0.f_mntonname[0x157] = '\0';
        local_8f0.f_mntonname[0x148] = '\0';
        local_8f0.f_mntonname[0x149] = '\0';
        local_8f0.f_mntonname[0x14a] = '\0';
        local_8f0.f_mntonname[0x14b] = '\0';
        local_8f0.f_mntonname[0x14c] = '\0';
        local_8f0.f_mntonname[0x14d] = '\0';
        local_8f0.f_mntonname[0x14e] = '\0';
        local_8f0.f_mntonname[0x14f] = '\0';
        local_8f0.f_mntonname[0x140] = '\0';
        local_8f0.f_mntonname[0x141] = '\0';
        local_8f0.f_mntonname[0x142] = '\0';
        local_8f0.f_mntonname[0x143] = '\0';
        local_8f0.f_mntonname[0x144] = '\0';
        local_8f0.f_mntonname[0x145] = '\0';
        local_8f0.f_mntonname[0x146] = '\0';
        local_8f0.f_mntonname[0x147] = '\0';
        local_8f0.f_mntonname[0x138] = '\0';
        local_8f0.f_mntonname[0x139] = '\0';
        local_8f0.f_mntonname[0x13a] = '\0';
        local_8f0.f_mntonname[0x13b] = '\0';
        local_8f0.f_mntonname[0x13c] = '\0';
        local_8f0.f_mntonname[0x13d] = '\0';
        local_8f0.f_mntonname[0x13e] = '\0';
        local_8f0.f_mntonname[0x13f] = '\0';
        local_8f0.f_mntonname[0x130] = '\0';
        local_8f0.f_mntonname[0x131] = '\0';
        local_8f0.f_mntonname[0x132] = '\0';
        local_8f0.f_mntonname[0x133] = '\0';
        local_8f0.f_mntonname[0x134] = '\0';
        local_8f0.f_mntonname[0x135] = '\0';
        local_8f0.f_mntonname[0x136] = '\0';
        local_8f0.f_mntonname[0x137] = '\0';
        local_8f0.f_mntonname[0x128] = '\0';
        local_8f0.f_mntonname[0x129] = '\0';
        local_8f0.f_mntonname[0x12a] = '\0';
        local_8f0.f_mntonname[299] = '\0';
        local_8f0.f_mntonname[300] = '\0';
        local_8f0.f_mntonname[0x12d] = '\0';
        local_8f0.f_mntonname[0x12e] = '\0';
        local_8f0.f_mntonname[0x12f] = '\0';
        local_8f0.f_mntonname[0x120] = '\0';
        local_8f0.f_mntonname[0x121] = '\0';
        local_8f0.f_mntonname[0x122] = '\0';
        local_8f0.f_mntonname[0x123] = '\0';
        local_8f0.f_mntonname[0x124] = '\0';
        local_8f0.f_mntonname[0x125] = '\0';
        local_8f0.f_mntonname[0x126] = '\0';
        local_8f0.f_mntonname[0x127] = '\0';
        local_8f0.f_mntonname[0x118] = '\0';
        local_8f0.f_mntonname[0x119] = '\0';
        local_8f0.f_mntonname[0x11a] = '\0';
        local_8f0.f_mntonname[0x11b] = '\0';
        local_8f0.f_mntonname[0x11c] = '\0';
        local_8f0.f_mntonname[0x11d] = '\0';
        local_8f0.f_mntonname[0x11e] = '\0';
        local_8f0.f_mntonname[0x11f] = '\0';
        local_8f0.f_mntonname[0x110] = '\0';
        local_8f0.f_mntonname[0x111] = '\0';
        local_8f0.f_mntonname[0x112] = '\0';
        local_8f0.f_mntonname[0x113] = '\0';
        local_8f0.f_mntonname[0x114] = '\0';
        local_8f0.f_mntonname[0x115] = '\0';
        local_8f0.f_mntonname[0x116] = '\0';
        local_8f0.f_mntonname[0x117] = '\0';
        local_8f0.f_mntonname[0x108] = '\0';
        local_8f0.f_mntonname[0x109] = '\0';
        local_8f0.f_mntonname[0x10a] = '\0';
        local_8f0.f_mntonname[0x10b] = '\0';
        local_8f0.f_mntonname[0x10c] = '\0';
        local_8f0.f_mntonname[0x10d] = '\0';
        local_8f0.f_mntonname[0x10e] = '\0';
        local_8f0.f_mntonname[0x10f] = '\0';
        local_8f0.f_mntonname[0x100] = '\0';
        local_8f0.f_mntonname[0x101] = '\0';
        local_8f0.f_mntonname[0x102] = '\0';
        local_8f0.f_mntonname[0x103] = '\0';
        local_8f0.f_mntonname[0x104] = '\0';
        local_8f0.f_mntonname[0x105] = '\0';
        local_8f0.f_mntonname[0x106] = '\0';
        local_8f0.f_mntonname[0x107] = '\0';
        local_8f0.f_mntonname[0xf8] = '\0';
        local_8f0.f_mntonname[0xf9] = '\0';
        local_8f0.f_mntonname[0xfa] = '\0';
        local_8f0.f_mntonname[0xfb] = '\0';
        local_8f0.f_mntonname[0xfc] = '\0';
        local_8f0.f_mntonname[0xfd] = '\0';
        local_8f0.f_mntonname[0xfe] = '\0';
        local_8f0.f_mntonname[0xff] = '\0';
        local_8f0.f_mntonname[0xf0] = '\0';
        local_8f0.f_mntonname[0xf1] = '\0';
        local_8f0.f_mntonname[0xf2] = '\0';
        local_8f0.f_mntonname[0xf3] = '\0';
        local_8f0.f_mntonname[0xf4] = '\0';
        local_8f0.f_mntonname[0xf5] = '\0';
        local_8f0.f_mntonname[0xf6] = '\0';
        local_8f0.f_mntonname[0xf7] = '\0';
        local_8f0.f_mntonname[0xe8] = '\0';
        local_8f0.f_mntonname[0xe9] = '\0';
        local_8f0.f_mntonname[0xea] = '\0';
        local_8f0.f_mntonname[0xeb] = '\0';
        local_8f0.f_mntonname[0xec] = '\0';
        local_8f0.f_mntonname[0xed] = '\0';
        local_8f0.f_mntonname[0xee] = '\0';
        local_8f0.f_mntonname[0xef] = '\0';
        local_8f0.f_mntonname[0xe0] = '\0';
        local_8f0.f_mntonname[0xe1] = '\0';
        local_8f0.f_mntonname[0xe2] = '\0';
        local_8f0.f_mntonname[0xe3] = '\0';
        local_8f0.f_mntonname[0xe4] = '\0';
        local_8f0.f_mntonname[0xe5] = '\0';
        local_8f0.f_mntonname[0xe6] = '\0';
        local_8f0.f_mntonname[0xe7] = '\0';
        local_8f0.f_mntonname[0xd8] = '\0';
        local_8f0.f_mntonname[0xd9] = '\0';
        local_8f0.f_mntonname[0xda] = '\0';
        local_8f0.f_mntonname[0xdb] = '\0';
        local_8f0.f_mntonname[0xdc] = '\0';
        local_8f0.f_mntonname[0xdd] = '\0';
        local_8f0.f_mntonname[0xde] = '\0';
        local_8f0.f_mntonname[0xdf] = '\0';
        local_8f0.f_mntonname[0xd0] = '\0';
        local_8f0.f_mntonname[0xd1] = '\0';
        local_8f0.f_mntonname[0xd2] = '\0';
        local_8f0.f_mntonname[0xd3] = '\0';
        local_8f0.f_mntonname[0xd4] = '\0';
        local_8f0.f_mntonname[0xd5] = '\0';
        local_8f0.f_mntonname[0xd6] = '\0';
        local_8f0.f_mntonname[0xd7] = '\0';
        local_8f0.f_mntonname[200] = '\0';
        local_8f0.f_mntonname[0xc9] = '\0';
        local_8f0.f_mntonname[0xca] = '\0';
        local_8f0.f_mntonname[0xcb] = '\0';
        local_8f0.f_mntonname[0xcc] = '\0';
        local_8f0.f_mntonname[0xcd] = '\0';
        local_8f0.f_mntonname[0xce] = '\0';
        local_8f0.f_mntonname[0xcf] = '\0';
        local_8f0.f_mntonname[0xc0] = '\0';
        local_8f0.f_mntonname[0xc1] = '\0';
        local_8f0.f_mntonname[0xc2] = '\0';
        local_8f0.f_mntonname[0xc3] = '\0';
        local_8f0.f_mntonname[0xc4] = '\0';
        local_8f0.f_mntonname[0xc5] = '\0';
        local_8f0.f_mntonname[0xc6] = '\0';
        local_8f0.f_mntonname[199] = '\0';
        local_8f0.f_mntonname[0xb8] = '\0';
        local_8f0.f_mntonname[0xb9] = '\0';
        local_8f0.f_mntonname[0xba] = '\0';
        local_8f0.f_mntonname[0xbb] = '\0';
        local_8f0.f_mntonname[0xbc] = '\0';
        local_8f0.f_mntonname[0xbd] = '\0';
        local_8f0.f_mntonname[0xbe] = '\0';
        local_8f0.f_mntonname[0xbf] = '\0';
        local_8f0.f_mntonname[0xb0] = '\0';
        local_8f0.f_mntonname[0xb1] = '\0';
        local_8f0.f_mntonname[0xb2] = '\0';
        local_8f0.f_mntonname[0xb3] = '\0';
        local_8f0.f_mntonname[0xb4] = '\0';
        local_8f0.f_mntonname[0xb5] = '\0';
        local_8f0.f_mntonname[0xb6] = '\0';
        local_8f0.f_mntonname[0xb7] = '\0';
        local_8f0.f_mntonname[0xa8] = '\0';
        local_8f0.f_mntonname[0xa9] = '\0';
        local_8f0.f_mntonname[0xaa] = '\0';
        local_8f0.f_mntonname[0xab] = '\0';
        local_8f0.f_mntonname[0xac] = '\0';
        local_8f0.f_mntonname[0xad] = '\0';
        local_8f0.f_mntonname[0xae] = '\0';
        local_8f0.f_mntonname[0xaf] = '\0';
        local_8f0.f_mntonname[0xa0] = '\0';
        local_8f0.f_mntonname[0xa1] = '\0';
        local_8f0.f_mntonname[0xa2] = '\0';
        local_8f0.f_mntonname[0xa3] = '\0';
        local_8f0.f_mntonname[0xa4] = '\0';
        local_8f0.f_mntonname[0xa5] = '\0';
        local_8f0.f_mntonname[0xa6] = '\0';
        local_8f0.f_mntonname[0xa7] = '\0';
        local_8f0.f_mntonname[0x98] = '\0';
        local_8f0.f_mntonname[0x99] = '\0';
        local_8f0.f_mntonname[0x9a] = '\0';
        local_8f0.f_mntonname[0x9b] = '\0';
        local_8f0.f_mntonname[0x9c] = '\0';
        local_8f0.f_mntonname[0x9d] = '\0';
        local_8f0.f_mntonname[0x9e] = '\0';
        local_8f0.f_mntonname[0x9f] = '\0';
        local_8f0.f_mntonname[0x90] = '\0';
        local_8f0.f_mntonname[0x91] = '\0';
        local_8f0.f_mntonname[0x92] = '\0';
        local_8f0.f_mntonname[0x93] = '\0';
        local_8f0.f_mntonname[0x94] = '\0';
        local_8f0.f_mntonname[0x95] = '\0';
        local_8f0.f_mntonname[0x96] = '\0';
        local_8f0.f_mntonname[0x97] = '\0';
        local_8f0.f_mntonname[0x88] = '\0';
        local_8f0.f_mntonname[0x89] = '\0';
        local_8f0.f_mntonname[0x8a] = '\0';
        local_8f0.f_mntonname[0x8b] = '\0';
        local_8f0.f_mntonname[0x8c] = '\0';
        local_8f0.f_mntonname[0x8d] = '\0';
        local_8f0.f_mntonname[0x8e] = '\0';
        local_8f0.f_mntonname[0x8f] = '\0';
        local_8f0.f_mntonname[0x80] = '\0';
        local_8f0.f_mntonname[0x81] = '\0';
        local_8f0.f_mntonname[0x82] = '\0';
        local_8f0.f_mntonname[0x83] = '\0';
        local_8f0.f_mntonname[0x84] = '\0';
        local_8f0.f_mntonname[0x85] = '\0';
        local_8f0.f_mntonname[0x86] = '\0';
        local_8f0.f_mntonname[0x87] = '\0';
        local_8f0.f_mntonname[0x78] = '\0';
        local_8f0.f_mntonname[0x79] = '\0';
        local_8f0.f_mntonname[0x7a] = '\0';
        local_8f0.f_mntonname[0x7b] = '\0';
        local_8f0.f_mntonname[0x7c] = '\0';
        local_8f0.f_mntonname[0x7d] = '\0';
        local_8f0.f_mntonname[0x7e] = '\0';
        local_8f0.f_mntonname[0x7f] = '\0';
        local_8f0.f_mntonname[0x70] = '\0';
        local_8f0.f_mntonname[0x71] = '\0';
        local_8f0.f_mntonname[0x72] = '\0';
        local_8f0.f_mntonname[0x73] = '\0';
        local_8f0.f_mntonname[0x74] = '\0';
        local_8f0.f_mntonname[0x75] = '\0';
        local_8f0.f_mntonname[0x76] = '\0';
        local_8f0.f_mntonname[0x77] = '\0';
        local_8f0.f_mntonname[0x68] = '\0';
        local_8f0.f_mntonname[0x69] = '\0';
        local_8f0.f_mntonname[0x6a] = '\0';
        local_8f0.f_mntonname[0x6b] = '\0';
        local_8f0.f_mntonname[0x6c] = '\0';
        local_8f0.f_mntonname[0x6d] = '\0';
        local_8f0.f_mntonname[0x6e] = '\0';
        local_8f0.f_mntonname[0x6f] = '\0';
        local_8f0.f_mntonname[0x60] = '\0';
        local_8f0.f_mntonname[0x61] = '\0';
        local_8f0.f_mntonname[0x62] = '\0';
        local_8f0.f_mntonname[99] = '\0';
        local_8f0.f_mntonname[100] = '\0';
        local_8f0.f_mntonname[0x65] = '\0';
        local_8f0.f_mntonname[0x66] = '\0';
        local_8f0.f_mntonname[0x67] = '\0';
        local_8f0.f_mntonname[0x58] = '\0';
        local_8f0.f_mntonname[0x59] = '\0';
        local_8f0.f_mntonname[0x5a] = '\0';
        local_8f0.f_mntonname[0x5b] = '\0';
        local_8f0.f_mntonname[0x5c] = '\0';
        local_8f0.f_mntonname[0x5d] = '\0';
        local_8f0.f_mntonname[0x5e] = '\0';
        local_8f0.f_mntonname[0x5f] = '\0';
        local_8f0.f_mntonname[0x50] = '\0';
        local_8f0.f_mntonname[0x51] = '\0';
        local_8f0.f_mntonname[0x52] = '\0';
        local_8f0.f_mntonname[0x53] = '\0';
        local_8f0.f_mntonname[0x54] = '\0';
        local_8f0.f_mntonname[0x55] = '\0';
        local_8f0.f_mntonname[0x56] = '\0';
        local_8f0.f_mntonname[0x57] = '\0';
        local_8f0.f_mntonname[0x48] = '\0';
        local_8f0.f_mntonname[0x49] = '\0';
        local_8f0.f_mntonname[0x4a] = '\0';
        local_8f0.f_mntonname[0x4b] = '\0';
        local_8f0.f_mntonname[0x4c] = '\0';
        local_8f0.f_mntonname[0x4d] = '\0';
        local_8f0.f_mntonname[0x4e] = '\0';
        local_8f0.f_mntonname[0x4f] = '\0';
        local_8f0.f_mntonname[0x40] = '\0';
        local_8f0.f_mntonname[0x41] = '\0';
        local_8f0.f_mntonname[0x42] = '\0';
        local_8f0.f_mntonname[0x43] = '\0';
        local_8f0.f_mntonname[0x44] = '\0';
        local_8f0.f_mntonname[0x45] = '\0';
        local_8f0.f_mntonname[0x46] = '\0';
        local_8f0.f_mntonname[0x47] = '\0';
        local_8f0.f_mntonname[0x38] = '\0';
        local_8f0.f_mntonname[0x39] = '\0';
        local_8f0.f_mntonname[0x3a] = '\0';
        local_8f0.f_mntonname[0x3b] = '\0';
        local_8f0.f_mntonname[0x3c] = '\0';
        local_8f0.f_mntonname[0x3d] = '\0';
        local_8f0.f_mntonname[0x3e] = '\0';
        local_8f0.f_mntonname[0x3f] = '\0';
        local_8f0.f_mntonname[0x30] = '\0';
        local_8f0.f_mntonname[0x31] = '\0';
        local_8f0.f_mntonname[0x32] = '\0';
        local_8f0.f_mntonname[0x33] = '\0';
        local_8f0.f_mntonname[0x34] = '\0';
        local_8f0.f_mntonname[0x35] = '\0';
        local_8f0.f_mntonname[0x36] = '\0';
        local_8f0.f_mntonname[0x37] = '\0';
        local_8f0.f_mntonname[0x28] = '\0';
        local_8f0.f_mntonname[0x29] = '\0';
        local_8f0.f_mntonname[0x2a] = '\0';
        local_8f0.f_mntonname[0x2b] = '\0';
        local_8f0.f_mntonname[0x2c] = '\0';
        local_8f0.f_mntonname[0x2d] = '\0';
        local_8f0.f_mntonname[0x2e] = '\0';
        local_8f0.f_mntonname[0x2f] = '\0';
        local_8f0.f_mntonname[0x20] = '\0';
        local_8f0.f_mntonname[0x21] = '\0';
        local_8f0.f_mntonname[0x22] = '\0';
        local_8f0.f_mntonname[0x23] = '\0';
        local_8f0.f_mntonname[0x24] = '\0';
        local_8f0.f_mntonname[0x25] = '\0';
        local_8f0.f_mntonname[0x26] = '\0';
        local_8f0.f_mntonname[0x27] = '\0';
        local_8f0.f_mntonname[0x18] = '\0';
        local_8f0.f_mntonname[0x19] = '\0';
        local_8f0.f_mntonname[0x1a] = '\0';
        local_8f0.f_mntonname[0x1b] = '\0';
        local_8f0.f_mntonname[0x1c] = '\0';
        local_8f0.f_mntonname[0x1d] = '\0';
        local_8f0.f_mntonname[0x1e] = '\0';
        local_8f0.f_mntonname[0x1f] = '\0';
        local_8f0.f_mntonname[0x10] = '\0';
        local_8f0.f_mntonname[0x11] = '\0';
        local_8f0.f_mntonname[0x12] = '\0';
        local_8f0.f_mntonname[0x13] = '\0';
        local_8f0.f_mntonname[0x14] = '\0';
        local_8f0.f_mntonname[0x15] = '\0';
        local_8f0.f_mntonname[0x16] = '\0';
        local_8f0.f_mntonname[0x17] = '\0';
        local_8f0.f_mntonname[8] = '\0';
        local_8f0.f_mntonname[9] = '\0';
        local_8f0.f_mntonname[10] = '\0';
        local_8f0.f_mntonname[0xb] = '\0';
        local_8f0.f_mntonname[0xc] = '\0';
        local_8f0.f_mntonname[0xd] = '\0';
        local_8f0.f_mntonname[0xe] = '\0';
        local_8f0.f_mntonname[0xf] = '\0';
        local_8f0.f_mntonname[0] = '\0';
        local_8f0.f_mntonname[1] = '\0';
        local_8f0.f_mntonname[2] = '\0';
        local_8f0.f_mntonname[3] = '\0';
        local_8f0.f_mntonname[4] = '\0';
        local_8f0.f_mntonname[5] = '\0';
        local_8f0.f_mntonname[6] = '\0';
        local_8f0.f_mntonname[7] = '\0';
        local_8f0.f_fstypename[8] = '\0';
        local_8f0.f_fstypename[9] = '\0';
        local_8f0.f_fstypename[10] = '\0';
        local_8f0.f_fstypename[0xb] = '\0';
        local_8f0.f_fstypename[0xc] = '\0';
        local_8f0.f_fstypename[0xd] = '\0';
        local_8f0.f_fstypename[0xe] = '\0';
        local_8f0.f_fstypename[0xf] = '\0';
        local_8f0.f_fstypename[0] = '\0';
        local_8f0.f_fstypename[1] = '\0';
        local_8f0.f_fstypename[2] = '\0';
        local_8f0.f_fstypename[3] = '\0';
        local_8f0.f_fstypename[4] = '\0';
        local_8f0.f_fstypename[5] = '\0';
        local_8f0.f_fstypename[6] = '\0';
        local_8f0.f_fstypename[7] = '\0';
        local_8f0.f_flags = 0;
        local_8f0.f_fssubtype = 0;
        local_8f0.f_owner = 0;
        local_8f0.f_type = 0;
        local_8f0.f_fsid.val[0] = 0;
        local_8f0.f_fsid.val[1] = 0;
        local_8f0.f_ffree = 0;
        local_8f0.f_files = 0;
        local_8f0.f_bavail = 0;
        local_8f0.f_bfree = 0;
        local_8f0.f_blocks = 0;
        local_8f0.f_bsize = 0;
        local_8f0.f_iosize = 0;
        iVar3 = _statfs(acStack_cf1,&local_8f0);
        if (((iVar3 == 0) && (uVar1 = local_8f0.f_owner, local_8f0.f_owner != 0)) &&
           (local_8f0.f_owner != uVar4)) {
          lVar12 = _SCDynamicStoreCopyConsoleInformation(0);
          if (lVar12 == 0) {
            _syslog_DARWIN_EXTSN(3,"[%s:%d]: SCDynamicStoreCopyConsoleInformation returned NULL.");
          }
          else {
            lVar13 = _CFArrayGetCount();
            if (0 < lVar13) {
              lVar14 = 0;
              uVar25 = *(undefined8 *)PTR__kSCConsoleSessionUID_100014658;
              do {
                uVar26 = _CFArrayGetValueAtIndex(lVar12,lVar14);
                lVar15 = _CFDictionaryGetValue(uVar26,uVar25);
                local_1574 = 0;
                if (lVar15 != 0) {
                  lVar16 = _CFGetTypeID();
                  lVar17 = _CFNumberGetTypeID();
                  if ((lVar16 == lVar17) &&
                     (_CFNumberGetValue(lVar15,9,&local_1574), uVar1 == local_1574)) {
                    _CFRelease(lVar12);
                    goto LAB_100003530;
                  }
                }
                lVar14 = lVar14 + 1;
              } while (lVar13 != lVar14);
            }
            _CFRelease(lVar12);
          }
        }
        if ((param_9 >> 1 & 1) != 0) goto LAB_100003540;
LAB_100003530:
        _free(pcVar10);
        uVar11 = 0x10;
LAB_100003b48:
        if (local_157a._1_1_ == '\x01') {
          _rmdir(acStack_cf1);
        }
        goto LAB_1000032b4;
      }
      if (uVar5 != 5) {
LAB_100003540:
        iVar3 = _open("/dev/autofs_homedirmounter",0);
        if (iVar3 == -1) {
          puVar22 = (uint *)___error();
          uVar11 = (ulong)*puVar22;
        }
        else {
          iVar6 = _seteuid(uVar4);
          if (iVar6 != 0) {
            _syslog_DARWIN_EXTSN(4,"seteuid failed with \'%d\'\n");
          }
          iVar6 = _unmount(acStack_cf1,0x80000);
          iVar7 = _seteuid(uVar2);
          if (iVar7 != 0) {
            _syslog_DARWIN_EXTSN(4,"seteuid failed with \'%d\'\n");
          }
          if ((iVar6 != 0) && (uVar8 = _unmount(acStack_cf1,0x80000), (uVar8 & 0xfffffffd) != 0)) {
            iVar6 = _seteuid(uVar4);
            if (iVar6 != 0) {
              _syslog_DARWIN_EXTSN(4,"seteuid failed with \'%d\'\n");
            }
            iVar6 = _statfs(acStack_cf1,&local_1570);
            iVar7 = _seteuid(uVar2);
            if (iVar7 != 0) {
              _syslog_DARWIN_EXTSN(4,"seteuid failed with \'%d\'\n");
            }
            if (((iVar6 == 0) && (local_1570.f_mntonname._0_2_ != 0x2f)) &&
               (local_1570.f_owner == uVar4)) goto LAB_100003a08;
          }
          uVar11 = FUN_1000045f0(acStack_cf1,0x1ed);
          if ((int)uVar11 == 0) {
            _fsctl(acStack_cf1,0x2000639a,(void *)0x0,0);
            iVar6 = 3;
            uVar25 = *(undefined8 *)PTR__kCFAllocatorDefault_100014600;
            uVar26 = *(undefined8 *)PTR__kCFBooleanTrue_100014620;
            uVar27 = *(undefined8 *)PTR__kCFBooleanFalse_100014618;
            do {
              _seteuid(uVar4);
              iVar7 = _lstat(acStack_cf1,&local_1610);
              uVar1 = local_1610.st_uid;
              iVar9 = _seteuid(uVar2);
              if ((iVar7 == 0) && (uVar1 != uVar4)) {
                if (iVar9 != 0) {
                  _syslog_DARWIN_EXTSN(4,"seteuid failed with \'%d\'\n");
                }
                lVar12 = _getgrnam("nobody");
                if (lVar12 == 0) {
                  gVar23 = 0;
                }
                else {
                  gVar23 = *(gid_t *)(lVar12 + 0x10);
                }
                iVar7 = _chown(acStack_cf1,uVar4,gVar23);
                if (iVar7 != 0) {
                  piVar21 = ___error();
                  if (*piVar21 == 0) {
                    _close(iVar3);
                    uVar11 = 0x16;
                  }
                  else {
                    puVar22 = (uint *)___error();
                    uVar8 = *puVar22;
                    uVar11 = (ulong)uVar8;
                    _close(iVar3);
                    if (uVar8 == 0) goto LAB_100003a14;
                  }
                  _free(pcVar10);
                  goto LAB_100003b48;
                }
              }
              sVar28 = _strlen(pcVar20);
              lVar12 = _CFURLCreateWithBytes(uVar25,pcVar20,sVar28,0x8000100,0);
              if (lVar12 == 0) {
                _close(iVar3);
LAB_100003acc:
                _free(pcVar10);
                uVar11 = 0xc;
                goto LAB_100003b48;
              }
              lVar13 = _CFStringCreateWithCString(uVar25,acStack_cf1,0x8000100);
              if (lVar13 == 0) {
                _close(iVar3);
LAB_100003ac4:
                _CFRelease(lVar12);
                goto LAB_100003acc;
              }
              lVar14 = _CFStringCreateWithCString(uVar25,param_7,0x8000100);
              if (lVar14 == 0) {
                _close(iVar3);
LAB_100003abc:
                _CFRelease(lVar13);
                goto LAB_100003ac4;
              }
              lVar15 = _CFStringCreateWithCString(uVar25,param_8,0x8000100);
              if (lVar15 == 0) {
                _close(iVar3);
LAB_100003ab4:
                _CFRelease(lVar14);
                goto LAB_100003abc;
              }
              lVar16 = _CFStringCreateWithCString(uVar25,pcVar10,0x8000100);
              if (lVar16 == 0) {
                _close(iVar3);
LAB_100003aac:
                _CFRelease(lVar15);
                goto LAB_100003ab4;
              }
              lVar17 = _CFDictionaryCreateMutable
                                 (uVar25,0,PTR__kCFTypeDictionaryKeyCallBacks_100014640,
                                  PTR__kCFTypeDictionaryValueCallBacks_100014648);
              if (lVar17 == 0) {
                _close(iVar3);
LAB_100003aa4:
                _CFRelease(lVar16);
                goto LAB_100003aac;
              }
              _CFDictionarySetValue(lVar17,&cf_ForceNewSession,uVar26);
              _CFDictionarySetValue(lVar17,&cf_NoUserPreferences,uVar26);
              if ((param_9 & 1) == 0) {
                _CFDictionarySetValue(lVar17,&cf_Kerberos,uVar27);
              }
              _CFDictionarySetValue(lVar17,&cf_TraceMessageSchemeKey,lVar16);
              local_1614 = 0x500000;
              lVar18 = _CFNumberCreate(uVar25,3,&local_1614);
              lVar19 = _CFDictionaryCreateMutable
                                 (uVar25,0,PTR__kCFTypeDictionaryKeyCallBacks_100014640,
                                  PTR__kCFTypeDictionaryValueCallBacks_100014648);
              if ((lVar19 == 0) || (lVar18 == 0)) {
                if (lVar19 != 0) {
                  _CFRelease(lVar19);
                }
                if (lVar18 != 0) {
                  _CFRelease(lVar18);
                }
                _close(iVar3);
                _CFRelease(lVar17);
                goto LAB_100003aa4;
              }
              _CFDictionarySetValue(lVar19,&cf_MountAtMountDir,uVar26);
              _CFDictionarySetValue(lVar19,&cf_ForceNewSession,uVar26);
              _CFDictionarySetValue(lVar19,&cf_NoUserPreferences,uVar26);
              _CFDictionarySetValue(lVar19,&cf_AllowSubMounts,uVar26);
              _CFDictionarySetValue(lVar19,&cf_MountFlags,lVar18);
              _CFRelease(lVar18);
              _CFDictionarySetValue(lVar19,&cf_TraceMessageSchemeKey,lVar16);
              _CFRelease(lVar16);
              iVar7 = _seteuid(uVar4);
              if (iVar7 != 0) {
                _syslog_DARWIN_EXTSN(4,"seteuid failed with \'%d\'\n");
              }
              uVar11 = _NetFSMountURLWithAuthenticationSync
                                 (lVar12,lVar14,lVar15,lVar13,lVar17,lVar19,&local_1620);
              iVar7 = _seteuid(uVar2);
              if (iVar7 != 0) {
                _syslog_DARWIN_EXTSN(4,"seteuid failed with \'%d\'\n");
              }
              _CFRelease(lVar12);
              _CFRelease(lVar14);
              _CFRelease(lVar15);
              _CFRelease(lVar13);
              _CFRelease(lVar17);
              _CFRelease(lVar19);
              iVar7 = (int)uVar11;
              if (iVar7 == 0) {
                _close(iVar3);
                lVar12 = local_1620;
                if (param_6 != (char *)0x0) {
                  lVar13 = _CFArrayGetCount(local_1620);
                  if (lVar13 < 1) {
                    if (param_5 != 0) {
                      *param_6 = '\0';
                    }
                  }
                  else {
                    _CFArrayGetValueAtIndex(lVar12,0);
                    pcVar20 = (char *)_NetFSCFStringtoCString();
                    _strncpy(param_6,pcVar20,param_5);
                    param_6[param_5 - 1] = '\0';
                    _free(pcVar20);
                  }
                  _CFRelease(lVar12);
                }
                if (param_10 == (undefined4 *)0x0) goto LAB_100003a14;
                uVar24 = 1;
                goto LAB_100003a10;
              }
              if ((iVar7 == 0x11) && (local_1620 != 0)) {
                _CFRelease();
                goto LAB_100003b38;
              }
              if (iVar7 != 1) goto LAB_100003b38;
              iVar6 = iVar6 + -1;
            } while (iVar6 != 0);
            _syslog_DARWIN_EXTSN(3,"%s: Mount on \'%s\' unsuccessful after %u attempts.\n");
LAB_100003b38:
            _free(pcVar10);
            _close(iVar3);
            goto LAB_100003b48;
          }
        }
LAB_1000032ac:
        _free(pcVar10);
        goto LAB_1000032b4;
      }
      uVar11 = (ulong)local_1578;
      _strerror(local_1578);
      _syslog_DARWIN_EXTSN
                (3,
                 "NetFSMountHomeDirectoryWithAuthentication: Checking accessiblility of \'%s\' failed: %s."
                );
      _free(pcVar10);
      if (uVar8 != 0) goto LAB_100003b48;
    }
LAB_100003a14:
    _free(pcVar10);
  }
  uVar11 = 0;
LAB_1000032b4:
  if (*(long *)PTR____stack_chk_guard_1000145e0 != local_70) {
                    /* WARNING: Subroutine does not return */
    ___stack_chk_fail();
  }
  return uVar11;
}



// ========================================
// MATCH: FUN_100003bc0
// Address:  0x100003bc0
// ========================================

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int FUN_100003bc0(undefined8 param_1,undefined8 param_2,char *param_3,undefined1 *param_4,
                 undefined1 *param_5)

{
  size_t sVar1;
  ulong uVar2;
  bool bVar3;
  int iVar4;
  int iVar5;
  int kq;
  uint uVar6;
  int *piVar7;
  int *piVar8;
  size_t sVar9;
  ulong uVar10;
  char *pcVar11;
  ulong uVar12;
  size_t sVar13;
  char *pcVar14;
  char *pcVar15;
  undefined1 auVar16 [16];
  undefined8 local_14f8;
  undefined4 local_14f0;
  undefined8 local_14e8;
  undefined8 uStack_14e0;
  undefined8 local_14d8;
  kevent local_14d0;
  timespec local_14b0;
  char acStack_1498 [1024];
  char acStack_1098 [2051];
  char local_895 [1025];
  kevent kStack_494;
  char acStack_472 [1026];
  long local_70;
  
  auVar16 = (*(code *)PTR____chkstk_darwin_100014660)();
  pcVar14 = auVar16._8_8_;
  pcVar15 = auVar16._0_8_;
  local_70 = *(long *)PTR____stack_chk_guard_1000145e0;
  _bzero(local_895,0x401);
  _bzero(acStack_1098 + 0x402,0x401);
  local_14e8 = 0;
  uStack_14e0 = 0;
  local_14d8 = 0;
  local_14f0 = 0;
  local_14f8 = 0;
  _bzero(acStack_1098 + 1,0x401);
  _bzero(acStack_1498,0x401);
  piVar7 = (int *)_strlen(pcVar15);
  if (piVar7 != (int *)0x0) {
    do {
      if ((pcVar15 + -1)[(long)piVar7] != '/') break;
      piVar7 = (int *)((long)piVar7 - 1);
    } while (piVar7 != (int *)0x0);
  }
  if (pcVar14 == (char *)0x0) {
    piVar8 = (int *)0x0;
  }
  else {
    piVar8 = (int *)_strlen(pcVar14);
    if (piVar8 != (int *)0x0) {
      do {
        if ((pcVar14 + -1)[(long)piVar8] != '/') break;
        piVar8 = (int *)((long)piVar8 - 1);
      } while (piVar8 != (int *)0x0);
    }
  }
  uVar10 = (long)piVar7 - (long)piVar8;
  if (piVar7 < piVar8) {
    iVar4 = 0x16;
  }
  else {
    if (uVar10 < 0x401) {
      ___strncpy_chk(local_895,pcVar15,uVar10,0x401);
      local_895[uVar10] = '\0';
      local_14b0.tv_sec = 0;
      local_14b0.tv_nsec = 0;
      local_14d0.filter = 0;
      local_14d0.flags = 0;
      local_14d0.fflags = 0;
      local_14d0.ident = 0;
      local_14d0.udata = (void *)0x0;
      local_14d0.data = 0;
      piVar8 = (int *)___strlcpy_chk(acStack_472 + 1,s__var_run_100018bf1,0x401,0x401);
      if ((piVar8 < (int *)0x401) &&
         (((sVar9 = _strlen(acStack_472 + 1), acStack_472[sVar9] == '/' ||
           (piVar8 = (int *)___strlcat_chk(acStack_472 + 1,"/",0x401,0x401), piVar8 < (int *)0x401))
          && (piVar8 = (int *)___strlcat_chk(acStack_472 + 1,s_automount_initialized_100018bdb,0x401
                                             ,0x401), piVar8 < (int *)0x401)))) {
        iVar4 = FUN_10000874c(acStack_472 + 1);
        if (iVar4 != 0) {
          iVar5 = _open(s__var_run_100018bf1,0x8000);
          if (iVar5 == -1) {
            piVar8 = ___error();
            if (*piVar8 == 0) {
              iVar4 = 0x14;
              goto LAB_100003d8c;
            }
            piVar8 = ___error();
            iVar4 = *piVar8;
          }
          else {
            kq = _kqueue();
            if (kq == -1) {
              piVar7 = ___error();
              if (*piVar7 == 0) {
                iVar4 = 5;
              }
              else {
                piVar7 = ___error();
                iVar4 = *piVar7;
              }
            }
            else {
              local_14d0.ident = (uintptr_t)iVar5;
              local_14d0.filter = -4;
              local_14d0.flags = 0x21;
              local_14d0.fflags = 2;
              local_14d0.data = 0;
              local_14d0.udata = (void *)0x0;
              _kevent(kq,&local_14d0,1,(kevent *)0x0,0,(timespec *)0x0);
              local_14b0.tv_nsec = _UNK_10000ea88;
              local_14b0.tv_sec = _DAT_10000ea80;
              do {
                iVar4 = FUN_10000874c(acStack_472 + 1);
                if (iVar4 == 0) {
                  iVar4 = 0;
                  goto LAB_100003ec4;
                }
                iVar4 = _kevent(kq,(kevent *)0x0,0,&kStack_494,1,&local_14b0);
              } while ((-1 < iVar4) || (piVar7 = ___error(), *piVar7 == 4));
              piVar7 = ___error();
              if (*piVar7 == 0) {
                iVar4 = 5;
              }
              else {
                piVar7 = ___error();
                iVar4 = *piVar7;
              }
LAB_100003ec4:
              _close(kq);
            }
            uVar6 = _close(iVar5);
            piVar8 = (int *)(ulong)uVar6;
          }
          if (iVar4 != 0) goto LAB_100003d8c;
        }
        *param_3 = '\0';
        *param_4 = 0;
        *param_5 = 0;
        sVar9 = _strlen(local_895);
        acStack_1098[0x402] = 0;
        if (sVar9 != 0) {
          sVar13 = 0;
          pcVar15 = local_895;
          pcVar14 = acStack_1098 + 0x402;
          do {
            pcVar11 = pcVar15;
            if (1 < sVar9) {
              pcVar11 = pcVar15 + (sVar9 - 1);
              bVar3 = *pcVar15 == '/';
              do {
                if ((!bVar3) || (pcVar15[1] != '/')) goto LAB_100003f80;
                sVar9 = sVar9 - 1;
                bVar3 = true;
                pcVar15 = pcVar15 + 1;
              } while (1 < sVar9);
            }
            sVar9 = 1;
            pcVar15 = pcVar11;
LAB_100003f80:
            if (sVar13 != 0) {
              if (acStack_1098[sVar13 + 0x401] == '/') {
                if (*pcVar15 == '/') {
                  pcVar15 = pcVar15 + 1;
                  sVar9 = sVar9 - 1;
                }
                goto LAB_100003fd8;
              }
              if (*pcVar15 != '/') {
                if (sVar13 < 0x400) {
                  pcVar14[0] = '/';
                  pcVar14[1] = '\0';
                  sVar13 = sVar13 + 1;
                  pcVar14 = pcVar14 + 1;
                  goto LAB_100003fd8;
                }
                goto LAB_100004284;
              }
              if (sVar9 != 1) goto LAB_100003fd8;
LAB_100004274:
              if (0x400 - sVar13 < sVar9) {
LAB_100004284:
                piVar8 = (int *)_strncpy(param_3,local_895,7);
                iVar4 = 0;
                param_3[7] = '\0';
                goto LAB_100003d8c;
              }
              _strncpy(pcVar14,pcVar15,sVar9);
              pcVar14 = pcVar14 + sVar9;
              *pcVar14 = '\0';
              break;
            }
LAB_100003fd8:
            pcVar11 = _strchr(pcVar15 + 1,0x2f);
            sVar1 = sVar9;
            if (pcVar11 != (char *)0x0) {
              sVar1 = (long)pcVar11 - (long)pcVar15;
            }
            if (sVar1 == 0) {
LAB_100004060:
              local_14d8 = 0;
              local_14e8 = 0x800000005;
              uStack_14e0 = 0x400000000;
              iVar4 = _getattrlist(acStack_1098 + 0x402,&local_14e8,&local_14f8,0xc,1);
              if (iVar4 != 0) {
                if (iVar4 == -1) {
                  piVar7 = ___error();
                  if (*piVar7 == 0) goto LAB_100004284;
                  piVar7 = ___error();
                  iVar4 = *piVar7;
                }
                if (iVar4 != 2) {
                  if (iVar4 != 0) goto LAB_100004284;
LAB_100004244:
                  piVar8 = (int *)0x0;
                  iVar4 = 0;
                  goto LAB_100003d8c;
                }
LAB_100004270:
                if (sVar9 != 0) goto LAB_100004274;
                break;
              }
              if (local_14f8._4_4_ == 5) {
                uVar10 = _readlink(acStack_1098 + 0x402,acStack_1098 + 1,0x400);
                if (uVar10 == 0xffffffffffffffff) {
                  piVar7 = ___error();
                  if ((*piVar7 != 0) && (piVar7 = ___error(), *piVar7 == 0)) goto LAB_100004244;
                  goto LAB_100004284;
                }
                uVar12 = uVar10;
                if (0x3ff < uVar10) {
                  uVar12 = 0x400;
                }
                acStack_1098[uVar12 + 1] = '\0';
                uVar2 = uVar10;
                while (1 < uVar2) {
                  if (acStack_1098[uVar12] != '/') goto LAB_100004120;
                  acStack_1098[uVar12] = '\0';
                  uVar12 = uVar12 - 1;
                  uVar2 = uVar12;
                }
                if (uVar12 != 0) {
LAB_100004120:
                  if (acStack_1098[1] == '/') {
                    acStack_1098[0x402] = 0;
                    *param_4 = 0;
                    if (uVar10 == 1) {
                      *param_5 = 1;
                    }
                    sVar13 = 0;
                    pcVar14 = acStack_1098 + 0x402;
                  }
                  else {
                    sVar13 = FUN_100008600(acStack_1098 + 0x402);
                    pcVar14 = acStack_1098 + sVar13 + 0x402;
                  }
                  if ((0x400 - uVar12 < sVar9) || (0x400 - sVar13 < uVar12)) goto LAB_100004284;
                  ___strncat_chk(acStack_1098 + 1,pcVar15,0x400 - uVar12,0x401);
                  pcVar15 = acStack_1498;
                  ___strlcpy_chk(acStack_1498,acStack_1098 + 1,0x401,0x401);
                  sVar9 = _strlen(acStack_1498);
                }
              }
              else if ((local_14f8._4_4_ == 2) && (((byte)local_14f0 >> 1 & 1) != 0)) {
                *param_4 = 1;
                goto LAB_100004270;
              }
            }
            else {
              if ((((sVar1 != 2) && ((sVar1 != 3 || (*pcVar15 != '/')))) ||
                  (pcVar11 = pcVar15 + sVar1, pcVar11[-1] != '.')) || (pcVar11[-2] != '.')) {
                _strncpy(pcVar14,pcVar15,sVar1);
                pcVar14 = pcVar14 + sVar1;
                *pcVar14 = '\0';
                sVar13 = sVar1 + sVar13;
                pcVar15 = pcVar15 + sVar1;
                sVar9 = sVar9 - sVar1;
                goto LAB_100004060;
              }
              if (sVar13 == 0) {
                pcVar14 = "/";
                if (*pcVar15 != '/') {
                  pcVar14 = "..";
                }
                ___strlcpy_chk(acStack_1098 + 0x402,pcVar14,0x401,0x401);
                sVar13 = _strlen(acStack_1098 + 0x402);
              }
              else {
                sVar13 = FUN_100008600(acStack_1098 + 0x402);
              }
              pcVar14 = acStack_1098 + sVar13 + 0x402;
              sVar9 = sVar9 - sVar1;
              pcVar15 = pcVar11;
            }
          } while (sVar9 != 0);
          while ((acStack_1098 + 0x402 < pcVar14 && (pcVar14 = pcVar14 + -1, *pcVar14 == '/'))) {
            *pcVar14 = '\0';
          }
        }
        piVar8 = (int *)_strncpy(param_3,acStack_1098 + 0x402,0x400);
        iVar4 = 0;
        param_3[0x400] = '\0';
        goto LAB_100003d8c;
      }
    }
    iVar4 = 0x3f;
  }
LAB_100003d8c:
  if (*(long *)PTR____stack_chk_guard_1000145e0 != local_70) {
                    /* WARNING: Subroutine does not return */
    ___stack_chk_fail(piVar8);
  }
  return iVar4;
}



// ========================================
// MATCH: FUN_100004300
// Address:  0x100004300
// ========================================

void FUN_100004300(undefined8 param_1,undefined8 param_2,int *param_3)

{
  uid_t uVar1;
  int iVar2;
  long lVar3;
  char *pcVar4;
  int *piVar5;
  long lVar6;
  long *plVar7;
  undefined4 uVar8;
  undefined1 auVar9 [12];
  long local_1148;
  statfs local_1140;
  statfs local_8c0;
  long local_48;
  
  auVar9 = (*(code *)PTR____chkstk_darwin_100014660)();
  local_48 = *(long *)PTR____stack_chk_guard_1000145e0;
  local_1148 = 0;
  local_1140.f_mntonname[400] = '\0';
  local_1140.f_mntonname[0x191] = '\0';
  local_1140.f_mntonname[0x192] = '\0';
  local_1140.f_mntonname[0x193] = '\0';
  local_1140.f_mntonname[0x194] = '\0';
  local_1140.f_mntonname[0x195] = '\0';
  local_1140.f_mntonname[0x196] = '\0';
  local_1140.f_mntonname[0x197] = '\0';
  local_1140.f_mntonname[0x188] = '\0';
  local_1140.f_mntonname[0x189] = '\0';
  local_1140.f_mntonname[0x18a] = '\0';
  local_1140.f_mntonname[0x18b] = '\0';
  local_1140.f_mntonname[0x18c] = '\0';
  local_1140.f_mntonname[0x18d] = '\0';
  local_1140.f_mntonname[0x18e] = '\0';
  local_1140.f_mntonname[399] = '\0';
  local_1140.f_mntonname[0x1a0] = '\0';
  local_1140.f_mntonname[0x1a1] = '\0';
  local_1140.f_mntonname[0x1a2] = '\0';
  local_1140.f_mntonname[0x1a3] = '\0';
  local_1140.f_mntonname[0x1a4] = '\0';
  local_1140.f_mntonname[0x1a5] = '\0';
  local_1140.f_mntonname[0x1a6] = '\0';
  local_1140.f_mntonname[0x1a7] = '\0';
  local_1140.f_mntonname[0x198] = '\0';
  local_1140.f_mntonname[0x199] = '\0';
  local_1140.f_mntonname[0x19a] = '\0';
  local_1140.f_mntonname[0x19b] = '\0';
  local_1140.f_mntonname[0x19c] = '\0';
  local_1140.f_mntonname[0x19d] = '\0';
  local_1140.f_mntonname[0x19e] = '\0';
  local_1140.f_mntonname[0x19f] = '\0';
  local_1140.f_mntonname[0x170] = '\0';
  local_1140.f_mntonname[0x171] = '\0';
  local_1140.f_mntonname[0x172] = '\0';
  local_1140.f_mntonname[0x173] = '\0';
  local_1140.f_mntonname[0x174] = '\0';
  local_1140.f_mntonname[0x175] = '\0';
  local_1140.f_mntonname[0x176] = '\0';
  local_1140.f_mntonname[0x177] = '\0';
  local_1140.f_mntonname[0x168] = '\0';
  local_1140.f_mntonname[0x169] = '\0';
  local_1140.f_mntonname[0x16a] = '\0';
  local_1140.f_mntonname[0x16b] = '\0';
  local_1140.f_mntonname[0x16c] = '\0';
  local_1140.f_mntonname[0x16d] = '\0';
  local_1140.f_mntonname[0x16e] = '\0';
  local_1140.f_mntonname[0x16f] = '\0';
  local_1140.f_mntonname[0x180] = '\0';
  local_1140.f_mntonname[0x181] = '\0';
  local_1140.f_mntonname[0x182] = '\0';
  local_1140.f_mntonname[0x183] = '\0';
  local_1140.f_mntonname[0x184] = '\0';
  local_1140.f_mntonname[0x185] = '\0';
  local_1140.f_mntonname[0x186] = '\0';
  local_1140.f_mntonname[0x187] = '\0';
  local_1140.f_mntonname[0x178] = '\0';
  local_1140.f_mntonname[0x179] = '\0';
  local_1140.f_mntonname[0x17a] = '\0';
  local_1140.f_mntonname[0x17b] = '\0';
  local_1140.f_mntonname[0x17c] = '\0';
  local_1140.f_mntonname[0x17d] = '\0';
  local_1140.f_mntonname[0x17e] = '\0';
  local_1140.f_mntonname[0x17f] = '\0';
  local_1140.f_mntonname[0x150] = '\0';
  local_1140.f_mntonname[0x151] = '\0';
  local_1140.f_mntonname[0x152] = '\0';
  local_1140.f_mntonname[0x153] = '\0';
  local_1140.f_mntonname[0x154] = '\0';
  local_1140.f_mntonname[0x155] = '\0';
  local_1140.f_mntonname[0x156] = '\0';
  local_1140.f_mntonname[0x157] = '\0';
  local_1140.f_mntonname[0x148] = '\0';
  local_1140.f_mntonname[0x149] = '\0';
  local_1140.f_mntonname[0x14a] = '\0';
  local_1140.f_mntonname[0x14b] = '\0';
  local_1140.f_mntonname[0x14c] = '\0';
  local_1140.f_mntonname[0x14d] = '\0';
  local_1140.f_mntonname[0x14e] = '\0';
  local_1140.f_mntonname[0x14f] = '\0';
  local_1140.f_mntonname[0x160] = '\0';
  local_1140.f_mntonname[0x161] = '\0';
  local_1140.f_mntonname[0x162] = '\0';
  local_1140.f_mntonname[0x163] = '\0';
  local_1140.f_mntonname[0x164] = '\0';
  local_1140.f_mntonname[0x165] = '\0';
  local_1140.f_mntonname[0x166] = '\0';
  local_1140.f_mntonname[0x167] = '\0';
  local_1140.f_mntonname[0x158] = '\0';
  local_1140.f_mntonname[0x159] = '\0';
  local_1140.f_mntonname[0x15a] = '\0';
  local_1140.f_mntonname[0x15b] = '\0';
  local_1140.f_mntonname[0x15c] = '\0';
  local_1140.f_mntonname[0x15d] = '\0';
  local_1140.f_mntonname[0x15e] = '\0';
  local_1140.f_mntonname[0x15f] = '\0';
  local_1140.f_mntonname[0x130] = '\0';
  local_1140.f_mntonname[0x131] = '\0';
  local_1140.f_mntonname[0x132] = '\0';
  local_1140.f_mntonname[0x133] = '\0';
  local_1140.f_mntonname[0x134] = '\0';
  local_1140.f_mntonname[0x135] = '\0';
  local_1140.f_mntonname[0x136] = '\0';
  local_1140.f_mntonname[0x137] = '\0';
  local_1140.f_mntonname[0x128] = '\0';
  local_1140.f_mntonname[0x129] = '\0';
  local_1140.f_mntonname[0x12a] = '\0';
  local_1140.f_mntonname[299] = '\0';
  local_1140.f_mntonname[300] = '\0';
  local_1140.f_mntonname[0x12d] = '\0';
  local_1140.f_mntonname[0x12e] = '\0';
  local_1140.f_mntonname[0x12f] = '\0';
  local_1140.f_mntonname[0x140] = '\0';
  local_1140.f_mntonname[0x141] = '\0';
  local_1140.f_mntonname[0x142] = '\0';
  local_1140.f_mntonname[0x143] = '\0';
  local_1140.f_mntonname[0x144] = '\0';
  local_1140.f_mntonname[0x145] = '\0';
  local_1140.f_mntonname[0x146] = '\0';
  local_1140.f_mntonname[0x147] = '\0';
  local_1140.f_mntonname[0x138] = '\0';
  local_1140.f_mntonname[0x139] = '\0';
  local_1140.f_mntonname[0x13a] = '\0';
  local_1140.f_mntonname[0x13b] = '\0';
  local_1140.f_mntonname[0x13c] = '\0';
  local_1140.f_mntonname[0x13d] = '\0';
  local_1140.f_mntonname[0x13e] = '\0';
  local_1140.f_mntonname[0x13f] = '\0';
  local_1140.f_mntonname[0x110] = '\0';
  local_1140.f_mntonname[0x111] = '\0';
  local_1140.f_mntonname[0x112] = '\0';
  local_1140.f_mntonname[0x113] = '\0';
  local_1140.f_mntonname[0x114] = '\0';
  local_1140.f_mntonname[0x115] = '\0';
  local_1140.f_mntonname[0x116] = '\0';
  local_1140.f_mntonname[0x117] = '\0';
  local_1140.f_mntonname[0x108] = '\0';
  local_1140.f_mntonname[0x109] = '\0';
  local_1140.f_mntonname[0x10a] = '\0';
  local_1140.f_mntonname[0x10b] = '\0';
  local_1140.f_mntonname[0x10c] = '\0';
  local_1140.f_mntonname[0x10d] = '\0';
  local_1140.f_mntonname[0x10e] = '\0';
  local_1140.f_mntonname[0x10f] = '\0';
  local_1140.f_mntonname[0x120] = '\0';
  local_1140.f_mntonname[0x121] = '\0';
  local_1140.f_mntonname[0x122] = '\0';
  local_1140.f_mntonname[0x123] = '\0';
  local_1140.f_mntonname[0x124] = '\0';
  local_1140.f_mntonname[0x125] = '\0';
  local_1140.f_mntonname[0x126] = '\0';
  local_1140.f_mntonname[0x127] = '\0';
  local_1140.f_mntonname[0x118] = '\0';
  local_1140.f_mntonname[0x119] = '\0';
  local_1140.f_mntonname[0x11a] = '\0';
  local_1140.f_mntonname[0x11b] = '\0';
  local_1140.f_mntonname[0x11c] = '\0';
  local_1140.f_mntonname[0x11d] = '\0';
  local_1140.f_mntonname[0x11e] = '\0';
  local_1140.f_mntonname[0x11f] = '\0';
  local_1140.f_mntonname[0xf0] = '\0';
  local_1140.f_mntonname[0xf1] = '\0';
  local_1140.f_mntonname[0xf2] = '\0';
  local_1140.f_mntonname[0xf3] = '\0';
  local_1140.f_mntonname[0xf4] = '\0';
  local_1140.f_mntonname[0xf5] = '\0';
  local_1140.f_mntonname[0xf6] = '\0';
  local_1140.f_mntonname[0xf7] = '\0';
  local_1140.f_mntonname[0xe8] = '\0';
  local_1140.f_mntonname[0xe9] = '\0';
  local_1140.f_mntonname[0xea] = '\0';
  local_1140.f_mntonname[0xeb] = '\0';
  local_1140.f_mntonname[0xec] = '\0';
  local_1140.f_mntonname[0xed] = '\0';
  local_1140.f_mntonname[0xee] = '\0';
  local_1140.f_mntonname[0xef] = '\0';
  local_1140.f_mntonname[0x100] = '\0';
  local_1140.f_mntonname[0x101] = '\0';
  local_1140.f_mntonname[0x102] = '\0';
  local_1140.f_mntonname[0x103] = '\0';
  local_1140.f_mntonname[0x104] = '\0';
  local_1140.f_mntonname[0x105] = '\0';
  local_1140.f_mntonname[0x106] = '\0';
  local_1140.f_mntonname[0x107] = '\0';
  local_1140.f_mntonname[0xf8] = '\0';
  local_1140.f_mntonname[0xf9] = '\0';
  local_1140.f_mntonname[0xfa] = '\0';
  local_1140.f_mntonname[0xfb] = '\0';
  local_1140.f_mntonname[0xfc] = '\0';
  local_1140.f_mntonname[0xfd] = '\0';
  local_1140.f_mntonname[0xfe] = '\0';
  local_1140.f_mntonname[0xff] = '\0';
  local_1140.f_mntonname[0xd0] = '\0';
  local_1140.f_mntonname[0xd1] = '\0';
  local_1140.f_mntonname[0xd2] = '\0';
  local_1140.f_mntonname[0xd3] = '\0';
  local_1140.f_mntonname[0xd4] = '\0';
  local_1140.f_mntonname[0xd5] = '\0';
  local_1140.f_mntonname[0xd6] = '\0';
  local_1140.f_mntonname[0xd7] = '\0';
  local_1140.f_mntonname[200] = '\0';
  local_1140.f_mntonname[0xc9] = '\0';
  local_1140.f_mntonname[0xca] = '\0';
  local_1140.f_mntonname[0xcb] = '\0';
  local_1140.f_mntonname[0xcc] = '\0';
  local_1140.f_mntonname[0xcd] = '\0';
  local_1140.f_mntonname[0xce] = '\0';
  local_1140.f_mntonname[0xcf] = '\0';
  local_1140.f_mntonname[0xe0] = '\0';
  local_1140.f_mntonname[0xe1] = '\0';
  local_1140.f_mntonname[0xe2] = '\0';
  local_1140.f_mntonname[0xe3] = '\0';
  local_1140.f_mntonname[0xe4] = '\0';
  local_1140.f_mntonname[0xe5] = '\0';
  local_1140.f_mntonname[0xe6] = '\0';
  local_1140.f_mntonname[0xe7] = '\0';
  local_1140.f_mntonname[0xd8] = '\0';
  local_1140.f_mntonname[0xd9] = '\0';
  local_1140.f_mntonname[0xda] = '\0';
  local_1140.f_mntonname[0xdb] = '\0';
  local_1140.f_mntonname[0xdc] = '\0';
  local_1140.f_mntonname[0xdd] = '\0';
  local_1140.f_mntonname[0xde] = '\0';
  local_1140.f_mntonname[0xdf] = '\0';
  local_1140.f_mntonname[0xb0] = '\0';
  local_1140.f_mntonname[0xb1] = '\0';
  local_1140.f_mntonname[0xb2] = '\0';
  local_1140.f_mntonname[0xb3] = '\0';
  local_1140.f_mntonname[0xb4] = '\0';
  local_1140.f_mntonname[0xb5] = '\0';
  local_1140.f_mntonname[0xb6] = '\0';
  local_1140.f_mntonname[0xb7] = '\0';
  local_1140.f_mntonname[0xa8] = '\0';
  local_1140.f_mntonname[0xa9] = '\0';
  local_1140.f_mntonname[0xaa] = '\0';
  local_1140.f_mntonname[0xab] = '\0';
  local_1140.f_mntonname[0xac] = '\0';
  local_1140.f_mntonname[0xad] = '\0';
  local_1140.f_mntonname[0xae] = '\0';
  local_1140.f_mntonname[0xaf] = '\0';
  local_1140.f_mntonname[0xc0] = '\0';
  local_1140.f_mntonname[0xc1] = '\0';
  local_1140.f_mntonname[0xc2] = '\0';
  local_1140.f_mntonname[0xc3] = '\0';
  local_1140.f_mntonname[0xc4] = '\0';
  local_1140.f_mntonname[0xc5] = '\0';
  local_1140.f_mntonname[0xc6] = '\0';
  local_1140.f_mntonname[199] = '\0';
  local_1140.f_mntonname[0xb8] = '\0';
  local_1140.f_mntonname[0xb9] = '\0';
  local_1140.f_mntonname[0xba] = '\0';
  local_1140.f_mntonname[0xbb] = '\0';
  local_1140.f_mntonname[0xbc] = '\0';
  local_1140.f_mntonname[0xbd] = '\0';
  local_1140.f_mntonname[0xbe] = '\0';
  local_1140.f_mntonname[0xbf] = '\0';
  local_1140.f_mntonname[0x90] = '\0';
  local_1140.f_mntonname[0x91] = '\0';
  local_1140.f_mntonname[0x92] = '\0';
  local_1140.f_mntonname[0x93] = '\0';
  local_1140.f_mntonname[0x94] = '\0';
  local_1140.f_mntonname[0x95] = '\0';
  local_1140.f_mntonname[0x96] = '\0';
  local_1140.f_mntonname[0x97] = '\0';
  local_1140.f_mntonname[0x88] = '\0';
  local_1140.f_mntonname[0x89] = '\0';
  local_1140.f_mntonname[0x8a] = '\0';
  local_1140.f_mntonname[0x8b] = '\0';
  local_1140.f_mntonname[0x8c] = '\0';
  local_1140.f_mntonname[0x8d] = '\0';
  local_1140.f_mntonname[0x8e] = '\0';
  local_1140.f_mntonname[0x8f] = '\0';
  local_1140.f_mntonname[0xa0] = '\0';
  local_1140.f_mntonname[0xa1] = '\0';
  local_1140.f_mntonname[0xa2] = '\0';
  local_1140.f_mntonname[0xa3] = '\0';
  local_1140.f_mntonname[0xa4] = '\0';
  local_1140.f_mntonname[0xa5] = '\0';
  local_1140.f_mntonname[0xa6] = '\0';
  local_1140.f_mntonname[0xa7] = '\0';
  local_1140.f_mntonname[0x98] = '\0';
  local_1140.f_mntonname[0x99] = '\0';
  local_1140.f_mntonname[0x9a] = '\0';
  local_1140.f_mntonname[0x9b] = '\0';
  local_1140.f_mntonname[0x9c] = '\0';
  local_1140.f_mntonname[0x9d] = '\0';
  local_1140.f_mntonname[0x9e] = '\0';
  local_1140.f_mntonname[0x9f] = '\0';
  local_1140.f_mntonname[0x70] = '\0';
  local_1140.f_mntonname[0x71] = '\0';
  local_1140.f_mntonname[0x72] = '\0';
  local_1140.f_mntonname[0x73] = '\0';
  local_1140.f_mntonname[0x74] = '\0';
  local_1140.f_mntonname[0x75] = '\0';
  local_1140.f_mntonname[0x76] = '\0';
  local_1140.f_mntonname[0x77] = '\0';
  local_1140.f_mntonname[0x68] = '\0';
  local_1140.f_mntonname[0x69] = '\0';
  local_1140.f_mntonname[0x6a] = '\0';
  local_1140.f_mntonname[0x6b] = '\0';
  local_1140.f_mntonname[0x6c] = '\0';
  local_1140.f_mntonname[0x6d] = '\0';
  local_1140.f_mntonname[0x6e] = '\0';
  local_1140.f_mntonname[0x6f] = '\0';
  local_1140.f_mntonname[0x80] = '\0';
  local_1140.f_mntonname[0x81] = '\0';
  local_1140.f_mntonname[0x82] = '\0';
  local_1140.f_mntonname[0x83] = '\0';
  local_1140.f_mntonname[0x84] = '\0';
  local_1140.f_mntonname[0x85] = '\0';
  local_1140.f_mntonname[0x86] = '\0';
  local_1140.f_mntonname[0x87] = '\0';
  local_1140.f_mntonname[0x78] = '\0';
  local_1140.f_mntonname[0x79] = '\0';
  local_1140.f_mntonname[0x7a] = '\0';
  local_1140.f_mntonname[0x7b] = '\0';
  local_1140.f_mntonname[0x7c] = '\0';
  local_1140.f_mntonname[0x7d] = '\0';
  local_1140.f_mntonname[0x7e] = '\0';
  local_1140.f_mntonname[0x7f] = '\0';
  local_1140.f_mntonname[0x50] = '\0';
  local_1140.f_mntonname[0x51] = '\0';
  local_1140.f_mntonname[0x52] = '\0';
  local_1140.f_mntonname[0x53] = '\0';
  local_1140.f_mntonname[0x54] = '\0';
  local_1140.f_mntonname[0x55] = '\0';
  local_1140.f_mntonname[0x56] = '\0';
  local_1140.f_mntonname[0x57] = '\0';
  local_1140.f_mntonname[0x48] = '\0';
  local_1140.f_mntonname[0x49] = '\0';
  local_1140.f_mntonname[0x4a] = '\0';
  local_1140.f_mntonname[0x4b] = '\0';
  local_1140.f_mntonname[0x4c] = '\0';
  local_1140.f_mntonname[0x4d] = '\0';
  local_1140.f_mntonname[0x4e] = '\0';
  local_1140.f_mntonname[0x4f] = '\0';
  local_1140.f_mntonname[0x60] = '\0';
  local_1140.f_mntonname[0x61] = '\0';
  local_1140.f_mntonname[0x62] = '\0';
  local_1140.f_mntonname[99] = '\0';
  local_1140.f_mntonname[100] = '\0';
  local_1140.f_mntonname[0x65] = '\0';
  local_1140.f_mntonname[0x66] = '\0';
  local_1140.f_mntonname[0x67] = '\0';
  local_1140.f_mntonname[0x58] = '\0';
  local_1140.f_mntonname[0x59] = '\0';
  local_1140.f_mntonname[0x5a] = '\0';
  local_1140.f_mntonname[0x5b] = '\0';
  local_1140.f_mntonname[0x5c] = '\0';
  local_1140.f_mntonname[0x5d] = '\0';
  local_1140.f_mntonname[0x5e] = '\0';
  local_1140.f_mntonname[0x5f] = '\0';
  local_1140.f_mntonname[0x30] = '\0';
  local_1140.f_mntonname[0x31] = '\0';
  local_1140.f_mntonname[0x32] = '\0';
  local_1140.f_mntonname[0x33] = '\0';
  local_1140.f_mntonname[0x34] = '\0';
  local_1140.f_mntonname[0x35] = '\0';
  local_1140.f_mntonname[0x36] = '\0';
  local_1140.f_mntonname[0x37] = '\0';
  local_1140.f_mntonname[0x28] = '\0';
  local_1140.f_mntonname[0x29] = '\0';
  local_1140.f_mntonname[0x2a] = '\0';
  local_1140.f_mntonname[0x2b] = '\0';
  local_1140.f_mntonname[0x2c] = '\0';
  local_1140.f_mntonname[0x2d] = '\0';
  local_1140.f_mntonname[0x2e] = '\0';
  local_1140.f_mntonname[0x2f] = '\0';
  local_1140.f_mntonname[0x40] = '\0';
  local_1140.f_mntonname[0x41] = '\0';
  local_1140.f_mntonname[0x42] = '\0';
  local_1140.f_mntonname[0x43] = '\0';
  local_1140.f_mntonname[0x44] = '\0';
  local_1140.f_mntonname[0x45] = '\0';
  local_1140.f_mntonname[0x46] = '\0';
  local_1140.f_mntonname[0x47] = '\0';
  local_1140.f_mntonname[0x38] = '\0';
  local_1140.f_mntonname[0x39] = '\0';
  local_1140.f_mntonname[0x3a] = '\0';
  local_1140.f_mntonname[0x3b] = '\0';
  local_1140.f_mntonname[0x3c] = '\0';
  local_1140.f_mntonname[0x3d] = '\0';
  local_1140.f_mntonname[0x3e] = '\0';
  local_1140.f_mntonname[0x3f] = '\0';
  local_1140.f_mntonname[0x10] = '\0';
  local_1140.f_mntonname[0x11] = '\0';
  local_1140.f_mntonname[0x12] = '\0';
  local_1140.f_mntonname[0x13] = '\0';
  local_1140.f_mntonname[0x14] = '\0';
  local_1140.f_mntonname[0x15] = '\0';
  local_1140.f_mntonname[0x16] = '\0';
  local_1140.f_mntonname[0x17] = '\0';
  local_1140.f_mntonname[8] = '\0';
  local_1140.f_mntonname[9] = '\0';
  local_1140.f_mntonname[10] = '\0';
  local_1140.f_mntonname[0xb] = '\0';
  local_1140.f_mntonname[0xc] = '\0';
  local_1140.f_mntonname[0xd] = '\0';
  local_1140.f_mntonname[0xe] = '\0';
  local_1140.f_mntonname[0xf] = '\0';
  local_1140.f_mntonname[0x20] = '\0';
  local_1140.f_mntonname[0x21] = '\0';
  local_1140.f_mntonname[0x22] = '\0';
  local_1140.f_mntonname[0x23] = '\0';
  local_1140.f_mntonname[0x24] = '\0';
  local_1140.f_mntonname[0x25] = '\0';
  local_1140.f_mntonname[0x26] = '\0';
  local_1140.f_mntonname[0x27] = '\0';
  local_1140.f_mntonname[0x18] = '\0';
  local_1140.f_mntonname[0x19] = '\0';
  local_1140.f_mntonname[0x1a] = '\0';
  local_1140.f_mntonname[0x1b] = '\0';
  local_1140.f_mntonname[0x1c] = '\0';
  local_1140.f_mntonname[0x1d] = '\0';
  local_1140.f_mntonname[0x1e] = '\0';
  local_1140.f_mntonname[0x1f] = '\0';
  local_1140.f_fstypename[0] = '\0';
  local_1140.f_fstypename[1] = '\0';
  local_1140.f_fstypename[2] = '\0';
  local_1140.f_fstypename[3] = '\0';
  local_1140.f_fstypename[4] = '\0';
  local_1140.f_fstypename[5] = '\0';
  local_1140.f_fstypename[6] = '\0';
  local_1140.f_fstypename[7] = '\0';
  local_1140.f_flags = 0;
  local_1140.f_fssubtype = 0;
  local_1140.f_mntonname[0] = '\0';
  local_1140.f_mntonname[1] = '\0';
  local_1140.f_mntonname[2] = '\0';
  local_1140.f_mntonname[3] = '\0';
  local_1140.f_mntonname[4] = '\0';
  local_1140.f_mntonname[5] = '\0';
  local_1140.f_mntonname[6] = '\0';
  local_1140.f_mntonname[7] = '\0';
  local_1140.f_fstypename[8] = '\0';
  local_1140.f_fstypename[9] = '\0';
  local_1140.f_fstypename[10] = '\0';
  local_1140.f_fstypename[0xb] = '\0';
  local_1140.f_fstypename[0xc] = '\0';
  local_1140.f_fstypename[0xd] = '\0';
  local_1140.f_fstypename[0xe] = '\0';
  local_1140.f_fstypename[0xf] = '\0';
  local_1140.f_ffree = 0;
  local_1140.f_files = 0;
  local_1140.f_owner = 0;
  local_1140.f_type = 0;
  local_1140.f_fsid.val[0] = 0;
  local_1140.f_fsid.val[1] = 0;
  local_1140.f_blocks = 0;
  local_1140.f_bsize = 0;
  local_1140.f_iosize = 0;
  local_1140.f_bavail = 0;
  local_1140.f_bfree = 0;
  iVar2 = _statfs(auVar9._0_8_,&local_1140);
  if ((-1 < iVar2) && ((local_1140.f_flags._1_1_ >> 4 & 1) == 0)) {
    uVar8 = local_1140.f_fstypename._0_4_;
    if (uVar8 != 0x6f747561 || local_1140.f_fstypename._3_4_ != 0x73666f) {
      lVar3 = _CFStringCreateWithCString
                        (*(undefined8 *)PTR__kCFAllocatorDefault_100014600,auVar9._0_8_,0x8000100);
      if (lVar3 == 0) {
LAB_100004578:
        *param_3 = 0x16;
      }
      else {
        pcVar4 = (char *)_NetFSCFStringtoCString();
        if (pcVar4 != (char *)0x0) {
          local_8c0.f_mntonname[0x1a0] = '\0';
          local_8c0.f_mntonname[0x1a1] = '\0';
          local_8c0.f_mntonname[0x1a2] = '\0';
          local_8c0.f_mntonname[0x1a3] = '\0';
          local_8c0.f_mntonname[0x1a4] = '\0';
          local_8c0.f_mntonname[0x1a5] = '\0';
          local_8c0.f_mntonname[0x1a6] = '\0';
          local_8c0.f_mntonname[0x1a7] = '\0';
          local_8c0.f_mntonname[0x198] = '\0';
          local_8c0.f_mntonname[0x199] = '\0';
          local_8c0.f_mntonname[0x19a] = '\0';
          local_8c0.f_mntonname[0x19b] = '\0';
          local_8c0.f_mntonname[0x19c] = '\0';
          local_8c0.f_mntonname[0x19d] = '\0';
          local_8c0.f_mntonname[0x19e] = '\0';
          local_8c0.f_mntonname[0x19f] = '\0';
          local_8c0.f_mntonname[400] = '\0';
          local_8c0.f_mntonname[0x191] = '\0';
          local_8c0.f_mntonname[0x192] = '\0';
          local_8c0.f_mntonname[0x193] = '\0';
          local_8c0.f_mntonname[0x194] = '\0';
          local_8c0.f_mntonname[0x195] = '\0';
          local_8c0.f_mntonname[0x196] = '\0';
          local_8c0.f_mntonname[0x197] = '\0';
          local_8c0.f_mntonname[0x188] = '\0';
          local_8c0.f_mntonname[0x189] = '\0';
          local_8c0.f_mntonname[0x18a] = '\0';
          local_8c0.f_mntonname[0x18b] = '\0';
          local_8c0.f_mntonname[0x18c] = '\0';
          local_8c0.f_mntonname[0x18d] = '\0';
          local_8c0.f_mntonname[0x18e] = '\0';
          local_8c0.f_mntonname[399] = '\0';
          local_8c0.f_mntonname[0x180] = '\0';
          local_8c0.f_mntonname[0x181] = '\0';
          local_8c0.f_mntonname[0x182] = '\0';
          local_8c0.f_mntonname[0x183] = '\0';
          local_8c0.f_mntonname[0x184] = '\0';
          local_8c0.f_mntonname[0x185] = '\0';
          local_8c0.f_mntonname[0x186] = '\0';
          local_8c0.f_mntonname[0x187] = '\0';
          local_8c0.f_mntonname[0x178] = '\0';
          local_8c0.f_mntonname[0x179] = '\0';
          local_8c0.f_mntonname[0x17a] = '\0';
          local_8c0.f_mntonname[0x17b] = '\0';
          local_8c0.f_mntonname[0x17c] = '\0';
          local_8c0.f_mntonname[0x17d] = '\0';
          local_8c0.f_mntonname[0x17e] = '\0';
          local_8c0.f_mntonname[0x17f] = '\0';
          local_8c0.f_mntonname[0x170] = '\0';
          local_8c0.f_mntonname[0x171] = '\0';
          local_8c0.f_mntonname[0x172] = '\0';
          local_8c0.f_mntonname[0x173] = '\0';
          local_8c0.f_mntonname[0x174] = '\0';
          local_8c0.f_mntonname[0x175] = '\0';
          local_8c0.f_mntonname[0x176] = '\0';
          local_8c0.f_mntonname[0x177] = '\0';
          local_8c0.f_mntonname[0x168] = '\0';
          local_8c0.f_mntonname[0x169] = '\0';
          local_8c0.f_mntonname[0x16a] = '\0';
          local_8c0.f_mntonname[0x16b] = '\0';
          local_8c0.f_mntonname[0x16c] = '\0';
          local_8c0.f_mntonname[0x16d] = '\0';
          local_8c0.f_mntonname[0x16e] = '\0';
          local_8c0.f_mntonname[0x16f] = '\0';
          local_8c0.f_mntonname[0x160] = '\0';
          local_8c0.f_mntonname[0x161] = '\0';
          local_8c0.f_mntonname[0x162] = '\0';
          local_8c0.f_mntonname[0x163] = '\0';
          local_8c0.f_mntonname[0x164] = '\0';
          local_8c0.f_mntonname[0x165] = '\0';
          local_8c0.f_mntonname[0x166] = '\0';
          local_8c0.f_mntonname[0x167] = '\0';
          local_8c0.f_mntonname[0x158] = '\0';
          local_8c0.f_mntonname[0x159] = '\0';
          local_8c0.f_mntonname[0x15a] = '\0';
          local_8c0.f_mntonname[0x15b] = '\0';
          local_8c0.f_mntonname[0x15c] = '\0';
          local_8c0.f_mntonname[0x15d] = '\0';
          local_8c0.f_mntonname[0x15e] = '\0';
          local_8c0.f_mntonname[0x15f] = '\0';
          local_8c0.f_mntonname[0x150] = '\0';
          local_8c0.f_mntonname[0x151] = '\0';
          local_8c0.f_mntonname[0x152] = '\0';
          local_8c0.f_mntonname[0x153] = '\0';
          local_8c0.f_mntonname[0x154] = '\0';
          local_8c0.f_mntonname[0x155] = '\0';
          local_8c0.f_mntonname[0x156] = '\0';
          local_8c0.f_mntonname[0x157] = '\0';
          local_8c0.f_mntonname[0x148] = '\0';
          local_8c0.f_mntonname[0x149] = '\0';
          local_8c0.f_mntonname[0x14a] = '\0';
          local_8c0.f_mntonname[0x14b] = '\0';
          local_8c0.f_mntonname[0x14c] = '\0';
          local_8c0.f_mntonname[0x14d] = '\0';
          local_8c0.f_mntonname[0x14e] = '\0';
          local_8c0.f_mntonname[0x14f] = '\0';
          local_8c0.f_mntonname[0x140] = '\0';
          local_8c0.f_mntonname[0x141] = '\0';
          local_8c0.f_mntonname[0x142] = '\0';
          local_8c0.f_mntonname[0x143] = '\0';
          local_8c0.f_mntonname[0x144] = '\0';
          local_8c0.f_mntonname[0x145] = '\0';
          local_8c0.f_mntonname[0x146] = '\0';
          local_8c0.f_mntonname[0x147] = '\0';
          local_8c0.f_mntonname[0x138] = '\0';
          local_8c0.f_mntonname[0x139] = '\0';
          local_8c0.f_mntonname[0x13a] = '\0';
          local_8c0.f_mntonname[0x13b] = '\0';
          local_8c0.f_mntonname[0x13c] = '\0';
          local_8c0.f_mntonname[0x13d] = '\0';
          local_8c0.f_mntonname[0x13e] = '\0';
          local_8c0.f_mntonname[0x13f] = '\0';
          local_8c0.f_mntonname[0x130] = '\0';
          local_8c0.f_mntonname[0x131] = '\0';
          local_8c0.f_mntonname[0x132] = '\0';
          local_8c0.f_mntonname[0x133] = '\0';
          local_8c0.f_mntonname[0x134] = '\0';
          local_8c0.f_mntonname[0x135] = '\0';
          local_8c0.f_mntonname[0x136] = '\0';
          local_8c0.f_mntonname[0x137] = '\0';
          local_8c0.f_mntonname[0x128] = '\0';
          local_8c0.f_mntonname[0x129] = '\0';
          local_8c0.f_mntonname[0x12a] = '\0';
          local_8c0.f_mntonname[299] = '\0';
          local_8c0.f_mntonname[300] = '\0';
          local_8c0.f_mntonname[0x12d] = '\0';
          local_8c0.f_mntonname[0x12e] = '\0';
          local_8c0.f_mntonname[0x12f] = '\0';
          local_8c0.f_mntonname[0x120] = '\0';
          local_8c0.f_mntonname[0x121] = '\0';
          local_8c0.f_mntonname[0x122] = '\0';
          local_8c0.f_mntonname[0x123] = '\0';
          local_8c0.f_mntonname[0x124] = '\0';
          local_8c0.f_mntonname[0x125] = '\0';
          local_8c0.f_mntonname[0x126] = '\0';
          local_8c0.f_mntonname[0x127] = '\0';
          local_8c0.f_mntonname[0x118] = '\0';
          local_8c0.f_mntonname[0x119] = '\0';
          local_8c0.f_mntonname[0x11a] = '\0';
          local_8c0.f_mntonname[0x11b] = '\0';
          local_8c0.f_mntonname[0x11c] = '\0';
          local_8c0.f_mntonname[0x11d] = '\0';
          local_8c0.f_mntonname[0x11e] = '\0';
          local_8c0.f_mntonname[0x11f] = '\0';
          local_8c0.f_mntonname[0x110] = '\0';
          local_8c0.f_mntonname[0x111] = '\0';
          local_8c0.f_mntonname[0x112] = '\0';
          local_8c0.f_mntonname[0x113] = '\0';
          local_8c0.f_mntonname[0x114] = '\0';
          local_8c0.f_mntonname[0x115] = '\0';
          local_8c0.f_mntonname[0x116] = '\0';
          local_8c0.f_mntonname[0x117] = '\0';
          local_8c0.f_mntonname[0x108] = '\0';
          local_8c0.f_mntonname[0x109] = '\0';
          local_8c0.f_mntonname[0x10a] = '\0';
          local_8c0.f_mntonname[0x10b] = '\0';
          local_8c0.f_mntonname[0x10c] = '\0';
          local_8c0.f_mntonname[0x10d] = '\0';
          local_8c0.f_mntonname[0x10e] = '\0';
          local_8c0.f_mntonname[0x10f] = '\0';
          local_8c0.f_mntonname[0x100] = '\0';
          local_8c0.f_mntonname[0x101] = '\0';
          local_8c0.f_mntonname[0x102] = '\0';
          local_8c0.f_mntonname[0x103] = '\0';
          local_8c0.f_mntonname[0x104] = '\0';
          local_8c0.f_mntonname[0x105] = '\0';
          local_8c0.f_mntonname[0x106] = '\0';
          local_8c0.f_mntonname[0x107] = '\0';
          local_8c0.f_mntonname[0xf8] = '\0';
          local_8c0.f_mntonname[0xf9] = '\0';
          local_8c0.f_mntonname[0xfa] = '\0';
          local_8c0.f_mntonname[0xfb] = '\0';
          local_8c0.f_mntonname[0xfc] = '\0';
          local_8c0.f_mntonname[0xfd] = '\0';
          local_8c0.f_mntonname[0xfe] = '\0';
          local_8c0.f_mntonname[0xff] = '\0';
          local_8c0.f_mntonname[0xf0] = '\0';
          local_8c0.f_mntonname[0xf1] = '\0';
          local_8c0.f_mntonname[0xf2] = '\0';
          local_8c0.f_mntonname[0xf3] = '\0';
          local_8c0.f_mntonname[0xf4] = '\0';
          local_8c0.f_mntonname[0xf5] = '\0';
          local_8c0.f_mntonname[0xf6] = '\0';
          local_8c0.f_mntonname[0xf7] = '\0';
          local_8c0.f_mntonname[0xe8] = '\0';
          local_8c0.f_mntonname[0xe9] = '\0';
          local_8c0.f_mntonname[0xea] = '\0';
          local_8c0.f_mntonname[0xeb] = '\0';
          local_8c0.f_mntonname[0xec] = '\0';
          local_8c0.f_mntonname[0xed] = '\0';
          local_8c0.f_mntonname[0xee] = '\0';
          local_8c0.f_mntonname[0xef] = '\0';
          local_8c0.f_mntonname[0xe0] = '\0';
          local_8c0.f_mntonname[0xe1] = '\0';
          local_8c0.f_mntonname[0xe2] = '\0';
          local_8c0.f_mntonname[0xe3] = '\0';
          local_8c0.f_mntonname[0xe4] = '\0';
          local_8c0.f_mntonname[0xe5] = '\0';
          local_8c0.f_mntonname[0xe6] = '\0';
          local_8c0.f_mntonname[0xe7] = '\0';
          local_8c0.f_mntonname[0xd8] = '\0';
          local_8c0.f_mntonname[0xd9] = '\0';
          local_8c0.f_mntonname[0xda] = '\0';
          local_8c0.f_mntonname[0xdb] = '\0';
          local_8c0.f_mntonname[0xdc] = '\0';
          local_8c0.f_mntonname[0xdd] = '\0';
          local_8c0.f_mntonname[0xde] = '\0';
          local_8c0.f_mntonname[0xdf] = '\0';
          local_8c0.f_mntonname[0xd0] = '\0';
          local_8c0.f_mntonname[0xd1] = '\0';
          local_8c0.f_mntonname[0xd2] = '\0';
          local_8c0.f_mntonname[0xd3] = '\0';
          local_8c0.f_mntonname[0xd4] = '\0';
          local_8c0.f_mntonname[0xd5] = '\0';
          local_8c0.f_mntonname[0xd6] = '\0';
          local_8c0.f_mntonname[0xd7] = '\0';
          local_8c0.f_mntonname[200] = '\0';
          local_8c0.f_mntonname[0xc9] = '\0';
          local_8c0.f_mntonname[0xca] = '\0';
          local_8c0.f_mntonname[0xcb] = '\0';
          local_8c0.f_mntonname[0xcc] = '\0';
          local_8c0.f_mntonname[0xcd] = '\0';
          local_8c0.f_mntonname[0xce] = '\0';
          local_8c0.f_mntonname[0xcf] = '\0';
          local_8c0.f_mntonname[0xc0] = '\0';
          local_8c0.f_mntonname[0xc1] = '\0';
          local_8c0.f_mntonname[0xc2] = '\0';
          local_8c0.f_mntonname[0xc3] = '\0';
          local_8c0.f_mntonname[0xc4] = '\0';
          local_8c0.f_mntonname[0xc5] = '\0';
          local_8c0.f_mntonname[0xc6] = '\0';
          local_8c0.f_mntonname[199] = '\0';
          local_8c0.f_mntonname[0xb8] = '\0';
          local_8c0.f_mntonname[0xb9] = '\0';
          local_8c0.f_mntonname[0xba] = '\0';
          local_8c0.f_mntonname[0xbb] = '\0';
          local_8c0.f_mntonname[0xbc] = '\0';
          local_8c0.f_mntonname[0xbd] = '\0';
          local_8c0.f_mntonname[0xbe] = '\0';
          local_8c0.f_mntonname[0xbf] = '\0';
          local_8c0.f_mntonname[0xb0] = '\0';
          local_8c0.f_mntonname[0xb1] = '\0';
          local_8c0.f_mntonname[0xb2] = '\0';
          local_8c0.f_mntonname[0xb3] = '\0';
          local_8c0.f_mntonname[0xb4] = '\0';
          local_8c0.f_mntonname[0xb5] = '\0';
          local_8c0.f_mntonname[0xb6] = '\0';
          local_8c0.f_mntonname[0xb7] = '\0';
          local_8c0.f_mntonname[0xa8] = '\0';
          local_8c0.f_mntonname[0xa9] = '\0';
          local_8c0.f_mntonname[0xaa] = '\0';
          local_8c0.f_mntonname[0xab] = '\0';
          local_8c0.f_mntonname[0xac] = '\0';
          local_8c0.f_mntonname[0xad] = '\0';
          local_8c0.f_mntonname[0xae] = '\0';
          local_8c0.f_mntonname[0xaf] = '\0';
          local_8c0.f_mntonname[0xa0] = '\0';
          local_8c0.f_mntonname[0xa1] = '\0';
          local_8c0.f_mntonname[0xa2] = '\0';
          local_8c0.f_mntonname[0xa3] = '\0';
          local_8c0.f_mntonname[0xa4] = '\0';
          local_8c0.f_mntonname[0xa5] = '\0';
          local_8c0.f_mntonname[0xa6] = '\0';
          local_8c0.f_mntonname[0xa7] = '\0';
          local_8c0.f_mntonname[0x98] = '\0';
          local_8c0.f_mntonname[0x99] = '\0';
          local_8c0.f_mntonname[0x9a] = '\0';
          local_8c0.f_mntonname[0x9b] = '\0';
          local_8c0.f_mntonname[0x9c] = '\0';
          local_8c0.f_mntonname[0x9d] = '\0';
          local_8c0.f_mntonname[0x9e] = '\0';
          local_8c0.f_mntonname[0x9f] = '\0';
          local_8c0.f_mntonname[0x90] = '\0';
          local_8c0.f_mntonname[0x91] = '\0';
          local_8c0.f_mntonname[0x92] = '\0';
          local_8c0.f_mntonname[0x93] = '\0';
          local_8c0.f_mntonname[0x94] = '\0';
          local_8c0.f_mntonname[0x95] = '\0';
          local_8c0.f_mntonname[0x96] = '\0';
          local_8c0.f_mntonname[0x97] = '\0';
          local_8c0.f_mntonname[0x88] = '\0';
          local_8c0.f_mntonname[0x89] = '\0';
          local_8c0.f_mntonname[0x8a] = '\0';
          local_8c0.f_mntonname[0x8b] = '\0';
          local_8c0.f_mntonname[0x8c] = '\0';
          local_8c0.f_mntonname[0x8d] = '\0';
          local_8c0.f_mntonname[0x8e] = '\0';
          local_8c0.f_mntonname[0x8f] = '\0';
          local_8c0.f_mntonname[0x80] = '\0';
          local_8c0.f_mntonname[0x81] = '\0';
          local_8c0.f_mntonname[0x82] = '\0';
          local_8c0.f_mntonname[0x83] = '\0';
          local_8c0.f_mntonname[0x84] = '\0';
          local_8c0.f_mntonname[0x85] = '\0';
          local_8c0.f_mntonname[0x86] = '\0';
          local_8c0.f_mntonname[0x87] = '\0';
          local_8c0.f_mntonname[0x78] = '\0';
          local_8c0.f_mntonname[0x79] = '\0';
          local_8c0.f_mntonname[0x7a] = '\0';
          local_8c0.f_mntonname[0x7b] = '\0';
          local_8c0.f_mntonname[0x7c] = '\0';
          local_8c0.f_mntonname[0x7d] = '\0';
          local_8c0.f_mntonname[0x7e] = '\0';
          local_8c0.f_mntonname[0x7f] = '\0';
          local_8c0.f_mntonname[0x70] = '\0';
          local_8c0.f_mntonname[0x71] = '\0';
          local_8c0.f_mntonname[0x72] = '\0';
          local_8c0.f_mntonname[0x73] = '\0';
          local_8c0.f_mntonname[0x74] = '\0';
          local_8c0.f_mntonname[0x75] = '\0';
          local_8c0.f_mntonname[0x76] = '\0';
          local_8c0.f_mntonname[0x77] = '\0';
          local_8c0.f_mntonname[0x68] = '\0';
          local_8c0.f_mntonname[0x69] = '\0';
          local_8c0.f_mntonname[0x6a] = '\0';
          local_8c0.f_mntonname[0x6b] = '\0';
          local_8c0.f_mntonname[0x6c] = '\0';
          local_8c0.f_mntonname[0x6d] = '\0';
          local_8c0.f_mntonname[0x6e] = '\0';
          local_8c0.f_mntonname[0x6f] = '\0';
          local_8c0.f_mntonname[0x60] = '\0';
          local_8c0.f_mntonname[0x61] = '\0';
          local_8c0.f_mntonname[0x62] = '\0';
          local_8c0.f_mntonname[99] = '\0';
          local_8c0.f_mntonname[100] = '\0';
          local_8c0.f_mntonname[0x65] = '\0';
          local_8c0.f_mntonname[0x66] = '\0';
          local_8c0.f_mntonname[0x67] = '\0';
          local_8c0.f_mntonname[0x58] = '\0';
          local_8c0.f_mntonname[0x59] = '\0';
          local_8c0.f_mntonname[0x5a] = '\0';
          local_8c0.f_mntonname[0x5b] = '\0';
          local_8c0.f_mntonname[0x5c] = '\0';
          local_8c0.f_mntonname[0x5d] = '\0';
          local_8c0.f_mntonname[0x5e] = '\0';
          local_8c0.f_mntonname[0x5f] = '\0';
          local_8c0.f_mntonname[0x50] = '\0';
          local_8c0.f_mntonname[0x51] = '\0';
          local_8c0.f_mntonname[0x52] = '\0';
          local_8c0.f_mntonname[0x53] = '\0';
          local_8c0.f_mntonname[0x54] = '\0';
          local_8c0.f_mntonname[0x55] = '\0';
          local_8c0.f_mntonname[0x56] = '\0';
          local_8c0.f_mntonname[0x57] = '\0';
          local_8c0.f_mntonname[0x48] = '\0';
          local_8c0.f_mntonname[0x49] = '\0';
          local_8c0.f_mntonname[0x4a] = '\0';
          local_8c0.f_mntonname[0x4b] = '\0';
          local_8c0.f_mntonname[0x4c] = '\0';
          local_8c0.f_mntonname[0x4d] = '\0';
          local_8c0.f_mntonname[0x4e] = '\0';
          local_8c0.f_mntonname[0x4f] = '\0';
          local_8c0.f_mntonname[0x40] = '\0';
          local_8c0.f_mntonname[0x41] = '\0';
          local_8c0.f_mntonname[0x42] = '\0';
          local_8c0.f_mntonname[0x43] = '\0';
          local_8c0.f_mntonname[0x44] = '\0';
          local_8c0.f_mntonname[0x45] = '\0';
          local_8c0.f_mntonname[0x46] = '\0';
          local_8c0.f_mntonname[0x47] = '\0';
          local_8c0.f_mntonname[0x38] = '\0';
          local_8c0.f_mntonname[0x39] = '\0';
          local_8c0.f_mntonname[0x3a] = '\0';
          local_8c0.f_mntonname[0x3b] = '\0';
          local_8c0.f_mntonname[0x3c] = '\0';
          local_8c0.f_mntonname[0x3d] = '\0';
          local_8c0.f_mntonname[0x3e] = '\0';
          local_8c0.f_mntonname[0x3f] = '\0';
          local_8c0.f_mntonname[0x30] = '\0';
          local_8c0.f_mntonname[0x31] = '\0';
          local_8c0.f_mntonname[0x32] = '\0';
          local_8c0.f_mntonname[0x33] = '\0';
          local_8c0.f_mntonname[0x34] = '\0';
          local_8c0.f_mntonname[0x35] = '\0';
          local_8c0.f_mntonname[0x36] = '\0';
          local_8c0.f_mntonname[0x37] = '\0';
          local_8c0.f_mntonname[0x28] = '\0';
          local_8c0.f_mntonname[0x29] = '\0';
          local_8c0.f_mntonname[0x2a] = '\0';
          local_8c0.f_mntonname[0x2b] = '\0';
          local_8c0.f_mntonname[0x2c] = '\0';
          local_8c0.f_mntonname[0x2d] = '\0';
          local_8c0.f_mntonname[0x2e] = '\0';
          local_8c0.f_mntonname[0x2f] = '\0';
          local_8c0.f_mntonname[0x20] = '\0';
          local_8c0.f_mntonname[0x21] = '\0';
          local_8c0.f_mntonname[0x22] = '\0';
          local_8c0.f_mntonname[0x23] = '\0';
          local_8c0.f_mntonname[0x24] = '\0';
          local_8c0.f_mntonname[0x25] = '\0';
          local_8c0.f_mntonname[0x26] = '\0';
          local_8c0.f_mntonname[0x27] = '\0';
          local_8c0.f_mntonname[0x18] = '\0';
          local_8c0.f_mntonname[0x19] = '\0';
          local_8c0.f_mntonname[0x1a] = '\0';
          local_8c0.f_mntonname[0x1b] = '\0';
          local_8c0.f_mntonname[0x1c] = '\0';
          local_8c0.f_mntonname[0x1d] = '\0';
          local_8c0.f_mntonname[0x1e] = '\0';
          local_8c0.f_mntonname[0x1f] = '\0';
          local_8c0.f_mntonname[0x10] = '\0';
          local_8c0.f_mntonname[0x11] = '\0';
          local_8c0.f_mntonname[0x12] = '\0';
          local_8c0.f_mntonname[0x13] = '\0';
          local_8c0.f_mntonname[0x14] = '\0';
          local_8c0.f_mntonname[0x15] = '\0';
          local_8c0.f_mntonname[0x16] = '\0';
          local_8c0.f_mntonname[0x17] = '\0';
          local_8c0.f_mntonname[8] = '\0';
          local_8c0.f_mntonname[9] = '\0';
          local_8c0.f_mntonname[10] = '\0';
          local_8c0.f_mntonname[0xb] = '\0';
          local_8c0.f_mntonname[0xc] = '\0';
          local_8c0.f_mntonname[0xd] = '\0';
          local_8c0.f_mntonname[0xe] = '\0';
          local_8c0.f_mntonname[0xf] = '\0';
          local_8c0.f_mntonname[0] = '\0';
          local_8c0.f_mntonname[1] = '\0';
          local_8c0.f_mntonname[2] = '\0';
          local_8c0.f_mntonname[3] = '\0';
          local_8c0.f_mntonname[4] = '\0';
          local_8c0.f_mntonname[5] = '\0';
          local_8c0.f_mntonname[6] = '\0';
          local_8c0.f_mntonname[7] = '\0';
          local_8c0.f_fstypename[8] = '\0';
          local_8c0.f_fstypename[9] = '\0';
          local_8c0.f_fstypename[10] = '\0';
          local_8c0.f_fstypename[0xb] = '\0';
          local_8c0.f_fstypename[0xc] = '\0';
          local_8c0.f_fstypename[0xd] = '\0';
          local_8c0.f_fstypename[0xe] = '\0';
          local_8c0.f_fstypename[0xf] = '\0';
          local_8c0.f_fstypename[0] = '\0';
          local_8c0.f_fstypename[1] = '\0';
          local_8c0.f_fstypename[2] = '\0';
          local_8c0.f_fstypename[3] = '\0';
          local_8c0.f_fstypename[4] = '\0';
          local_8c0.f_fstypename[5] = '\0';
          local_8c0.f_fstypename[6] = '\0';
          local_8c0.f_fstypename[7] = '\0';
          local_8c0.f_flags = 0;
          local_8c0.f_fssubtype = 0;
          local_8c0.f_owner = 0;
          local_8c0.f_type = 0;
          local_8c0.f_fsid.val[0] = 0;
          local_8c0.f_fsid.val[1] = 0;
          local_8c0.f_ffree = 0;
          local_8c0.f_files = 0;
          local_8c0.f_bavail = 0;
          local_8c0.f_bfree = 0;
          local_8c0.f_blocks = 0;
          local_8c0.f_bsize = 0;
          local_8c0.f_iosize = 0;
          iVar2 = _statfs(pcVar4,&local_8c0);
          if (iVar2 == 0) {
            _free(pcVar4);
            lVar6 = FUN_100005000(local_8c0.f_fstypename,local_8c0.f_mntfromname);
            if ((lVar6 != 0) && (plVar7 = (long *)FUN_10000527c(), plVar7 != (long *)0x0)) {
              iVar2 = (**(code **)(*plVar7 + 0x68))(lVar3,&local_1148);
              goto LAB_1000044a8;
            }
            _CFRelease(lVar3);
          }
          else {
            piVar5 = ___error();
            iVar2 = *piVar5;
            _free(pcVar4);
LAB_1000044a8:
            _CFRelease(lVar3);
            if (iVar2 == 0) {
              if (local_1148 != 0) {
                lVar3 = _CFDictionaryGetValue(local_1148,&cf_MountedMultiUser);
                if ((lVar3 == 0) || (iVar2 = _CFBooleanGetValue(), iVar2 == 0)) {
                  lVar3 = _CFDictionaryGetValue(local_1148,&cf_MountedByGuest);
                  if ((lVar3 == 0) || (iVar2 = _CFBooleanGetValue(), iVar2 == 0)) {
                    uVar1 = local_1140.f_owner;
                    _CFRelease(local_1148);
                    uVar8 = 0;
                    if (uVar1 != auVar9._8_4_) {
                      uVar8 = 2;
                    }
                  }
                  else {
                    _CFRelease(local_1148);
                    uVar8 = 3;
                  }
                }
                else {
                  _CFRelease(local_1148);
                  uVar8 = 1;
                }
                goto LAB_1000044c4;
              }
              goto LAB_100004578;
            }
            if (iVar2 != 0x2d) goto LAB_100004504;
          }
          uVar8 = 0;
          if (local_1140.f_owner != auVar9._8_4_) {
            uVar8 = 2;
          }
          goto LAB_1000044c4;
        }
        _CFRelease(lVar3);
        iVar2 = 0xc;
LAB_100004504:
        *param_3 = iVar2;
      }
      uVar8 = 5;
      goto LAB_1000044c4;
    }
  }
  uVar8 = 4;
LAB_1000044c4:
  if (*(long *)PTR____stack_chk_guard_1000145e0 == local_48) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail(uVar8);
}



// ========================================
// MATCH: _NetFSMountURLWithAuthenticationSync
// Address:  0x100004754
// ========================================

ulong _NetFSMountURLWithAuthenticationSync
                (undefined8 param_1,long param_2,long param_3,undefined8 param_4,undefined8 param_5,
                undefined8 param_6,long *param_7)

{
  ulong uVar1;
  long lVar2;
  uint uVar3;
  undefined8 local_50;
  undefined8 local_48;
  
  local_50 = 0;
  local_48 = 0;
  if (param_2 == 0 && param_3 == 0) {
    uVar1 = _NAConnectToServerSync(param_1,param_4,param_5,param_6,&local_50);
  }
  else {
    uVar1 = FUN_100005be8();
    if ((int)uVar1 != 0) {
      return uVar1;
    }
    uVar1 = _NAConnectToServerSync(local_48,param_4,param_5,param_6,&local_50);
    _CFRelease(local_48);
  }
  if (((int)uVar1 == 0x11) || ((int)uVar1 == 0)) {
    lVar2 = FUN_100005d44(local_50);
    *param_7 = lVar2;
    _CFRelease(local_50);
    uVar3 = 0xc;
    if (*param_7 != 0) {
      uVar3 = 0;
    }
    uVar1 = (ulong)uVar3;
  }
  return uVar1;
}



// ========================================
// MATCH: _NetFSUnmountHomeDirectory
// Address:  0x100004828
// ========================================

ulong _NetFSUnmountHomeDirectory
                (undefined8 param_1,undefined8 param_2,undefined8 param_3,uint param_4)

{
  int iVar1;
  ulong uVar2;
  size_t sVar3;
  long lVar4;
  long lVar5;
  int *piVar6;
  long lVar7;
  uint *puVar8;
  undefined8 uVar9;
  undefined1 uStack_452;
  undefined1 uStack_451;
  uint local_450;
  char acStack_449 [1025];
  long local_48;
  
  local_48 = *(long *)PTR____stack_chk_guard_1000145e0;
  uVar2 = FUN_100003bc0(param_1,param_2,acStack_449,&uStack_451,&uStack_452);
  local_450 = (uint)uVar2;
  if (local_450 != 0) goto LAB_100004878;
  iVar1 = FUN_100004300(acStack_449,param_3,&local_450);
  if (iVar1 < 3) {
    if (iVar1 == 1) goto LAB_100004878;
    if (iVar1 == 2) {
      uVar2 = 1;
      goto LAB_100004878;
    }
  }
  else {
    if (iVar1 == 3) goto LAB_100004878;
    if (iVar1 == 4) {
      uVar2 = 2;
      goto LAB_100004878;
    }
    if (iVar1 == 5) {
      uVar2 = (ulong)local_450;
      _strerror(local_450);
      _syslog_DARWIN_EXTSN
                (3,"NetFSUnmountHomeDirectory: Checking accessiblility of \'%s\' failed: %s.");
      goto LAB_100004878;
    }
  }
  uVar9 = *(undefined8 *)PTR__kCFAllocatorDefault_100014600;
  sVar3 = _strlen(acStack_449);
  lVar4 = _CFURLCreateFromFileSystemRepresentation(uVar9,acStack_449,sVar3,1);
  if (lVar4 != 0) {
    lVar5 = _DASessionCreate(uVar9);
    if (lVar5 != 0) {
      piVar6 = ___error();
      *piVar6 = 0x16;
      lVar7 = _DADiskCreateFromVolumePath(uVar9,lVar5,lVar4);
      if (lVar7 == 0) {
        _CFRelease(lVar5);
        _CFRelease(lVar4);
        puVar8 = (uint *)___error();
        uVar2 = (ulong)*puVar8;
      }
      else {
        _CFRelease(lVar4);
        _DADiskUnmount(lVar7,(param_4 & 0x800) << 8,0,0);
        _CFRelease(lVar7);
        _CFRelease(lVar5);
        uVar2 = 0;
      }
      goto LAB_100004878;
    }
    _CFRelease(lVar4);
  }
  uVar2 = 0xc;
LAB_100004878:
  if (*(long *)PTR____stack_chk_guard_1000145e0 == local_48) {
    return uVar2;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ========================================
// MATCH: _UnmountServerURL
// Address:  0x1000049f0
// ========================================

int _UnmountServerURL(char *param_1)

{
  int iVar1;
  
  iVar1 = _unmount(param_1,0);
  return iVar1;
}



// ========================================
// MATCH: _NetFSCopyURLForRemountingVolumeURL
// Address:  0x1000049f8
// ========================================

undefined8 _NetFSCopyURLForRemountingVolumeURL(undefined8 param_1)

{
  int iVar1;
  long lVar2;
  long lVar3;
  undefined8 uVar4;
  long local_28;
  
  local_28 = 0;
  lVar2 = _CFURLCopyFileSystemPath(param_1,0);
  if (lVar2 == 0) {
    uVar4 = 0;
  }
  else {
    iVar1 = _NetFSGetMountInfo(lVar2,&local_28);
    uVar4 = 0;
    if ((iVar1 == 0) && (local_28 != 0)) {
      lVar3 = _CFDictionaryGetValue(local_28,&cf_MountedURL);
      if (lVar3 == 0) {
        uVar4 = 0;
      }
      else {
        uVar4 = _CFURLCreateWithString(0,lVar3,0);
      }
      _CFRelease(local_28);
    }
    _CFRelease(lVar2);
  }
  return uVar4;
}



// ========================================
// MATCH: _NetFSGetMountInfo
// Address:  0x100004a90
// ========================================

ulong _NetFSGetMountInfo(undefined8 param_1,undefined8 param_2)

{
  code *pcVar1;
  int iVar2;
  void *pvVar3;
  uint *puVar4;
  long lVar5;
  long *plVar6;
  ulong uVar7;
  ulong unaff_x30;
  undefined8 local_8c0;
  undefined8 uStack_8b8;
  undefined8 uStack_8b0;
  undefined8 uStack_8a8;
  undefined8 local_8a0;
  undefined8 uStack_898;
  undefined8 uStack_890;
  undefined8 uStack_888;
  undefined8 local_880;
  undefined8 uStack_878;
  undefined8 uStack_870;
  undefined8 uStack_868;
  undefined8 local_860;
  undefined8 uStack_858;
  undefined8 uStack_850;
  undefined8 uStack_848;
  undefined8 local_840;
  undefined8 uStack_838;
  undefined8 uStack_830;
  undefined8 uStack_828;
  undefined8 local_820;
  undefined8 uStack_818;
  undefined8 uStack_810;
  undefined8 uStack_808;
  undefined8 local_800;
  undefined8 uStack_7f8;
  undefined8 uStack_7f0;
  undefined8 uStack_7e8;
  undefined8 local_7e0;
  undefined8 uStack_7d8;
  undefined8 uStack_7d0;
  undefined8 uStack_7c8;
  undefined8 local_7c0;
  undefined8 uStack_7b8;
  undefined8 uStack_7b0;
  undefined8 uStack_7a8;
  undefined8 local_7a0;
  undefined8 uStack_798;
  undefined8 uStack_790;
  undefined8 uStack_788;
  undefined8 local_780;
  undefined8 uStack_778;
  undefined8 uStack_770;
  undefined8 uStack_768;
  undefined8 local_760;
  undefined8 uStack_758;
  undefined8 uStack_750;
  undefined8 uStack_748;
  undefined8 local_740;
  undefined8 uStack_738;
  undefined8 uStack_730;
  undefined8 uStack_728;
  undefined8 local_720;
  undefined8 uStack_718;
  undefined8 uStack_710;
  undefined8 uStack_708;
  undefined8 local_700;
  undefined8 uStack_6f8;
  undefined8 uStack_6f0;
  undefined8 uStack_6e8;
  undefined8 local_6e0;
  undefined8 uStack_6d8;
  undefined8 uStack_6d0;
  undefined8 uStack_6c8;
  undefined1 auStack_468 [1056];
  long local_48;
  
  local_48 = *(long *)PTR____stack_chk_guard_1000145e0;
  pvVar3 = (void *)_NetFSCFStringtoCString();
  if (pvVar3 == (void *)0x0) {
    uVar7 = 0xc;
  }
  else {
    uStack_6d8 = 0;
    local_6e0 = 0;
    uStack_6c8 = 0;
    uStack_6d0 = 0;
    uStack_6f8 = 0;
    local_700 = 0;
    uStack_6e8 = 0;
    uStack_6f0 = 0;
    uStack_718 = 0;
    local_720 = 0;
    uStack_708 = 0;
    uStack_710 = 0;
    uStack_738 = 0;
    local_740 = 0;
    uStack_728 = 0;
    uStack_730 = 0;
    uStack_758 = 0;
    local_760 = 0;
    uStack_748 = 0;
    uStack_750 = 0;
    uStack_778 = 0;
    local_780 = 0;
    uStack_768 = 0;
    uStack_770 = 0;
    uStack_798 = 0;
    local_7a0 = 0;
    uStack_788 = 0;
    uStack_790 = 0;
    uStack_7b8 = 0;
    local_7c0 = 0;
    uStack_7a8 = 0;
    uStack_7b0 = 0;
    uStack_7d8 = 0;
    local_7e0 = 0;
    uStack_7c8 = 0;
    uStack_7d0 = 0;
    uStack_7f8 = 0;
    local_800 = 0;
    uStack_7e8 = 0;
    uStack_7f0 = 0;
    uStack_818 = 0;
    local_820 = 0;
    uStack_808 = 0;
    uStack_810 = 0;
    uStack_838 = 0;
    local_840 = 0;
    uStack_828 = 0;
    uStack_830 = 0;
    uStack_858 = 0;
    local_860 = 0;
    uStack_848 = 0;
    uStack_850 = 0;
    uStack_878 = 0;
    local_880 = 0;
    uStack_868 = 0;
    uStack_870 = 0;
    uStack_898 = 0;
    local_8a0 = 0;
    uStack_888 = 0;
    uStack_890 = 0;
    uStack_8b8 = 0;
    local_8c0 = 0;
    uStack_8a8 = 0;
    uStack_8b0 = 0;
    iVar2 = FUN_100004f14(pvVar3,&local_8c0);
    if (iVar2 == 0) {
      _free(pvVar3);
      lVar5 = FUN_100005000(&uStack_878,auStack_468);
      if ((lVar5 != 0) && (plVar6 = (long *)FUN_10000527c(), plVar6 != (long *)0x0)) {
        if (*(long *)PTR____stack_chk_guard_1000145e0 == local_48) {
          if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
            pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100004bac);
            (*pcVar1)();
          }
                    /* WARNING: Could not recover jumptable at 0x000100004bac. Too many branches */
                    /* WARNING: Treating indirect jump as call */
          uVar7 = (**(code **)(*plVar6 + 0x68))(param_1,param_2);
          return uVar7;
        }
        goto LAB_100004be8;
      }
      uVar7 = 0x2d;
    }
    else {
      puVar4 = (uint *)___error();
      uVar7 = (ulong)*puVar4;
      _free(pvVar3);
    }
  }
  if (*(long *)PTR____stack_chk_guard_1000145e0 == local_48) {
    return uVar7;
  }
LAB_100004be8:
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ========================================
// MATCH: _NetFSCopyURLForRemountingVolume
// Address:  0x100004bec
// ========================================

undefined8 _NetFSCopyURLForRemountingVolume(undefined8 param_1)

{
  int iVar1;
  undefined8 uVar2;
  long local_28;
  
  local_28 = 0;
  iVar1 = _CFURLCopyResourcePropertyForKey
                    (param_1,*(undefined8 *)PTR__kCFURLVolumeURLKey_100014650,&local_28,0);
  uVar2 = 0;
  if (iVar1 != 0 && local_28 != 0) {
    uVar2 = _NetFSCopyURLForRemountingVolumeURL();
    _CFRelease(local_28);
  }
  return uVar2;
}



// ========================================
// MATCH: _GetCompleteMountURL
// Address:  0x100004c58
// ========================================

ulong _GetCompleteMountURL(undefined8 param_1,undefined8 param_2,undefined8 param_3)

{
  int iVar1;
  void *pvVar2;
  long lVar3;
  ulong uVar4;
  long lVar5;
  uint uVar6;
  long local_48;
  
  local_48 = 0;
  pvVar2 = (void *)_realpath_DARWIN_EXTSN(param_1,0);
  if (pvVar2 == (void *)0x0) {
    return 0x16;
  }
  lVar3 = _CFStringCreateWithCString
                    (*(undefined8 *)PTR__kCFAllocatorDefault_100014600,pvVar2,0x8000100);
  if (lVar3 == 0) {
    uVar4 = 0xc;
LAB_100004d10:
    if (local_48 != 0) {
      _CFRelease();
    }
    if (lVar3 == 0) goto LAB_100004d28;
  }
  else {
    uVar4 = _NetFSGetMountInfo(lVar3,&local_48);
    if ((int)uVar4 != 0) goto LAB_100004d10;
    if (local_48 != 0) {
      lVar5 = _CFDictionaryGetValue(local_48,&cf_MountedURL);
      if (lVar5 == 0) {
        uVar4 = 0x2d;
      }
      else {
        iVar1 = _CFStringGetCString(lVar5,param_3,param_2,0x8000100);
        uVar6 = 0x16;
        if (iVar1 != 0) {
          uVar6 = 0;
        }
        uVar4 = (ulong)uVar6;
      }
      goto LAB_100004d10;
    }
    uVar4 = 0x16;
  }
  _CFRelease(lVar3);
LAB_100004d28:
  _free(pvVar2);
  return uVar4;
}



// ========================================
// MATCH: _GetURLRemountInfoSize
// Address:  0x100004d5c
// ========================================

ulong _GetURLRemountInfoSize(undefined8 param_1,long *param_2,undefined8 param_3)

{
  int iVar1;
  void *pvVar2;
  uint *puVar3;
  long lVar4;
  long *plVar5;
  char *pcVar6;
  size_t sVar7;
  ulong uVar8;
  long local_8c8;
  undefined1 auStack_8c0 [72];
  undefined1 auStack_878 [1040];
  undefined1 auStack_468 [1056];
  long local_48;
  
  local_48 = *(long *)PTR____stack_chk_guard_1000145e0;
  _bzero(auStack_8c0,0x878);
  pvVar2 = (void *)_realpath_DARWIN_EXTSN(param_1,0);
  if (pvVar2 == (void *)0x0) {
    uVar8 = 0x16;
    goto LAB_100004edc;
  }
  local_8c8 = 0;
  iVar1 = FUN_100004f14(pvVar2,auStack_8c0);
  if (iVar1 == 0) {
    lVar4 = FUN_100005000(auStack_878,auStack_468);
    if (lVar4 == 0) {
LAB_100004ed0:
      uVar8 = 0x2d;
    }
    else {
      plVar5 = (long *)FUN_100005060();
      if (plVar5 == (long *)0x0) {
        plVar5 = (long *)FUN_10000527c(lVar4);
        if (plVar5 == (long *)0x0) goto LAB_100004ed0;
        lVar4 = _CFStringCreateWithCString
                          (*(undefined8 *)PTR__kCFAllocatorDefault_100014600,pvVar2,0x8000100);
        if (lVar4 == 0) {
LAB_100004eb8:
          uVar8 = 0xc;
        }
        else {
          uVar8 = (**(code **)(*plVar5 + 0x68))(lVar4,&local_8c8);
          _CFRelease(lVar4);
          if ((int)uVar8 == 0) {
            if (local_8c8 == 0) {
              uVar8 = 0x16;
            }
            else {
              lVar4 = _CFDictionaryGetValue(local_8c8,&cf_MountedURL);
              if (lVar4 == 0) {
                _CFRelease(local_8c8);
                goto LAB_100004ed0;
              }
              pcVar6 = (char *)_NetFSCFStringtoCString();
              _CFRelease(local_8c8);
              if (pcVar6 == (char *)0x0) goto LAB_100004eb8;
              sVar7 = _strlen(pcVar6);
              *param_2 = sVar7 + 0xd;
              _free(pcVar6);
              uVar8 = 0;
            }
          }
        }
      }
      else {
        uVar8 = (**(code **)(*plVar5 + 0x20))(pvVar2,param_2,param_3);
      }
    }
  }
  else {
    puVar3 = (uint *)___error();
    uVar8 = (ulong)*puVar3;
  }
  _free(pvVar2);
LAB_100004edc:
  if (*(long *)PTR____stack_chk_guard_1000145e0 == local_48) {
    return uVar8;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ========================================
// MATCH: FUN_100005000
// Address:  0x100005000
// ========================================

void FUN_100005000(undefined8 param_1,undefined8 param_2)

{
  code *pcVar1;
  long lVar2;
  ulong unaff_x30;
  
  lVar2 = FUN_100008494(param_1,param_2,&PTR_s__Library_Filesystems_NetFSPlugin_100018b00);
  if (lVar2 != 0) {
    return;
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x10000505c);
    (*pcVar1)();
  }
  FUN_100008494(param_1,param_2,&PTR_s__System_Library_Filesystems_NetF_100018b28);
  return;
}



// ========================================
// MATCH: FUN_100005060
// Address:  0x100005060
// ========================================

long FUN_100005060(long param_1)

{
  int iVar1;
  undefined8 uVar2;
  long lVar3;
  long lVar4;
  long lVar5;
  long *plVar6;
  char *pcVar7;
  long *plVar8;
  undefined8 uVar9;
  long lVar10;
  code *pcVar11;
  undefined1 auVar12 [16];
  
  plVar8 = (long *)(param_1 + 0x60);
  if (*plVar8 != 0) {
    return *plVar8;
  }
  iVar1 = _pthread_mutex_lock((pthread_mutex_t *)(param_1 + 0x18));
  if (iVar1 == 0) {
    uVar9 = *(undefined8 *)PTR__kCFAllocatorSystemDefault_100014610;
    uVar2 = _CFUUIDGetConstantUUIDWithBytes
                      (uVar9,0x17,0xee,0x7f,0xf4,0xc1,0x97,0x49,0xaf4f7c473c56adbc,0x8e);
    lVar3 = _CFPlugInFindFactoriesForPlugInTypeInPlugIn(uVar2,*(undefined8 *)(param_1 + 0x10));
    if (lVar3 != 0) {
      lVar4 = _CFArrayGetCount();
      if (0 < lVar4) {
        lVar10 = 0;
        do {
          lVar5 = _CFArrayGetValueAtIndex(lVar3,lVar10);
          if (lVar5 != 0) {
            uVar2 = _CFUUIDGetConstantUUIDWithBytes
                              (uVar9,0x17,0xee,0x7f,0xf4,0xc1,0x97,0x49,0xaf4f7c473c56adbc,0x8e);
            plVar6 = (long *)_CFPlugInInstanceCreate(0,lVar5,uVar2);
            if (plVar6 != (long *)0x0) {
              pcVar11 = *(code **)(*plVar6 + 8);
              _CFUUIDGetConstantUUIDWithBytes
                        (uVar9,0x13,0xc5,0x39,0x62,0x45,9,0x48,0x3f5a76853952883f,0x92);
              auVar12 = _CFUUIDGetUUIDBytes();
              (*pcVar11)(plVar6,auVar12._0_8_,auVar12._8_8_,plVar8);
              (**(code **)(*plVar6 + 0x18))(plVar6);
              if (*plVar8 != 0) {
                _CFRelease(lVar3);
                iVar1 = _pthread_mutex_unlock((pthread_mutex_t *)(param_1 + 0x18));
                if (iVar1 != 0) {
                    /* WARNING: Subroutine does not return */
                  FUN_10000c854();
                }
                return *plVar8;
              }
            }
          }
          lVar10 = lVar10 + 1;
        } while (lVar4 != lVar10);
      }
      _CFRelease(lVar3);
    }
    iVar1 = _pthread_mutex_unlock((pthread_mutex_t *)(param_1 + 0x18));
    if (iVar1 == 0) {
      return 0;
    }
    _strerror(iVar1);
    pcVar7 = "GetRemountInfoInterfaceForMounter: can\'t unlock interface mutex: %s";
  }
  else {
    _strerror(iVar1);
    pcVar7 = "GetRemountInfoInterfaceForMounter: can\'t lock interface mutex: %s";
  }
  _syslog_DARWIN_EXTSN(3,pcVar7);
  return 0;
}



// ========================================
// MATCH: FUN_10000527c
// Address:  0x10000527c
// ========================================

ulong FUN_10000527c(long param_1)

{
  int iVar1;
  undefined8 uVar2;
  long lVar3;
  long lVar4;
  long lVar5;
  long *plVar6;
  void *pvVar7;
  uint *puVar8;
  char *pcVar9;
  size_t sVar10;
  undefined2 *puVar11;
  ulong *puVar12;
  ulong *puVar13;
  long lVar14;
  ulong uVar15;
  code *pcVar16;
  undefined1 auVar17 [16];
  long lStack_948;
  undefined1 auStack_940 [72];
  undefined1 auStack_8f8 [1040];
  undefined1 auStack_4e8 [1056];
  long lStack_c8;
  undefined8 uStack_c0;
  code *pcStack_b8;
  long *plStack_b0;
  long lStack_a8;
  long lStack_a0;
  long lStack_98;
  long lStack_90;
  ulong *puStack_88;
  undefined1 *puStack_80;
  code *pcStack_78;
  char *local_70;
  undefined1 local_68;
  
  puVar13 = (ulong *)(param_1 + 0x58);
  if (*puVar13 != 0) {
    return *puVar13;
  }
  iVar1 = _pthread_mutex_lock((pthread_mutex_t *)(param_1 + 0x18));
  if (iVar1 == 0) {
    if (*puVar13 != 0) {
      iVar1 = _pthread_mutex_unlock((pthread_mutex_t *)(param_1 + 0x18));
      if (iVar1 != 0) {
        local_70 = _strerror(iVar1);
        _syslog_DARWIN_EXTSN
                  (3,"GetNetFSMountInterface_V1ForMounter: can\'t unlock interface mutex: %s");
      }
LAB_100005308:
      return *puVar13;
    }
    local_68 = 0xc0;
    local_70 = (char *)0x8c793c23ce6c941e;
    uVar2 = _CFUUIDGetConstantUUIDWithBytes(0,2,0xfe,0x7d,0x14,0x4e,0x91,0x48);
    lVar3 = _CFPlugInFindFactoriesForPlugInTypeInPlugIn(uVar2,*(undefined8 *)(param_1 + 0x10));
    if (lVar3 != 0) {
      lVar4 = _CFArrayGetCount();
      if (0 < lVar4) {
        lVar14 = 0;
        do {
          lVar5 = _CFArrayGetValueAtIndex(lVar3,lVar14);
          if (lVar5 != 0) {
            local_68 = 0xc0;
            local_70 = (char *)0x8c793c23ce6c941e;
            uVar2 = _CFUUIDGetConstantUUIDWithBytes(0,2,0xfe,0x7d,0x14,0x4e,0x91,0x48);
            plVar6 = (long *)_CFPlugInInstanceCreate(0,lVar5,uVar2);
            if (plVar6 != (long *)0x0) {
              pcVar16 = *(code **)(*plVar6 + 8);
              local_68 = 0x37;
              local_70 = (char *)0xde115866e52586cd;
              _CFUUIDGetConstantUUIDWithBytes(0,0x8f,0x34,0xb6,0xc4,0xf2,0xe4,0x4e);
              auVar17 = _CFUUIDGetUUIDBytes();
              puVar11 = auVar17._8_8_;
              puVar12 = puVar13;
              (*pcVar16)(plVar6,auVar17._0_8_,puVar11,puVar13);
              (**(code **)(*plVar6 + 0x18))(plVar6);
              if (*puVar13 != 0) {
                _CFRelease(lVar3);
                iVar1 = _pthread_mutex_unlock((pthread_mutex_t *)(param_1 + 0x18));
                if (iVar1 != 0) {
                  auVar17 = FUN_10000c880();
                  uStack_c0 = 0xde115866e52586cd;
                  pcStack_78 = _GetURLRemountInfo;
                  lStack_c8 = *(long *)PTR____stack_chk_guard_1000145e0;
                  pcStack_b8 = pcVar16;
                  plStack_b0 = plVar6;
                  lStack_a8 = lVar14;
                  lStack_a0 = lVar4;
                  lStack_98 = lVar3;
                  lStack_90 = param_1;
                  puStack_88 = puVar13;
                  puStack_80 = &stack0xfffffffffffffff0;
                  _bzero(auStack_940,0x878);
                  pvVar7 = (void *)_realpath_DARWIN_EXTSN(auVar17._0_8_,0);
                  if (pvVar7 == (void *)0x0) {
                    uVar15 = 0x16;
                    goto LAB_100005648;
                  }
                  lStack_948 = 0;
                  iVar1 = FUN_100004f14(pvVar7,auStack_940);
                  if (iVar1 == 0) {
                    lVar3 = FUN_100005000(auStack_8f8,auStack_4e8);
                    if (lVar3 == 0) {
LAB_10000563c:
                      uVar15 = 0x2d;
                    }
                    else {
                      plVar6 = (long *)FUN_100005060();
                      if (plVar6 == (long *)0x0) {
                        plVar6 = (long *)FUN_10000527c(lVar3);
                        if (plVar6 == (long *)0x0) goto LAB_10000563c;
                        lVar4 = _CFStringCreateWithCString
                                          (*(undefined8 *)PTR__kCFAllocatorDefault_100014600,pvVar7,
                                           0x8000100);
                        if (lVar4 == 0) {
LAB_100005624:
                          uVar15 = 0xc;
                        }
                        else {
                          uVar15 = (**(code **)(*plVar6 + 0x68))(lVar4,&lStack_948);
                          _CFRelease(lVar4);
                          if ((int)uVar15 == 0) {
                            if (lStack_948 == 0) {
                              uVar15 = 0x16;
                            }
                            else {
                              lVar4 = _CFDictionaryGetValue(lStack_948,&cf_MountedURL);
                              if (lVar4 == 0) {
                                _CFRelease(lStack_948);
                                goto LAB_10000563c;
                              }
                              pcVar9 = (char *)_NetFSCFStringtoCString();
                              _CFRelease(lStack_948);
                              if (pcVar9 == (char *)0x0) goto LAB_100005624;
                              sVar10 = _strlen(pcVar9);
                              if (auVar17._8_8_ < sVar10 + 0xd) {
                                _free(pcVar9);
                                uVar15 = 0x54;
                              }
                              else {
                                *puVar11 = (short)(sVar10 + 0xd);
                                *(undefined4 *)(puVar11 + 1) = *(undefined4 *)(lVar3 + 0x80);
                                puVar11[3] = 0;
                                *(undefined4 *)(puVar11 + 4) = 1;
                                sVar10 = _strlen(pcVar9);
                                _memcpy(puVar11 + 6,pcVar9,sVar10 + 1);
                                _free(pcVar9);
                                uVar15 = 0;
                              }
                            }
                          }
                        }
                      }
                      else {
                        uVar15 = (**(code **)(*plVar6 + 0x28))(pvVar7,auVar17._8_8_,puVar11,puVar12)
                        ;
                      }
                    }
                  }
                  else {
                    puVar8 = (uint *)___error();
                    uVar15 = (ulong)*puVar8;
                  }
                  _free(pvVar7);
LAB_100005648:
                  if (*(long *)PTR____stack_chk_guard_1000145e0 == lStack_c8) {
                    return uVar15;
                  }
                    /* WARNING: Subroutine does not return */
                  ___stack_chk_fail();
                }
                goto LAB_100005308;
              }
            }
          }
          lVar14 = lVar14 + 1;
        } while (lVar4 != lVar14);
      }
      _CFRelease(lVar3);
    }
    iVar1 = _pthread_mutex_unlock((pthread_mutex_t *)(param_1 + 0x18));
    if (iVar1 == 0) {
      return 0;
    }
    local_70 = _strerror(iVar1);
    pcVar9 = "GetNetFSMountInterface_V1ForMounter: can\'t unlock interface mutex: %s";
  }
  else {
    local_70 = _strerror(iVar1);
    pcVar9 = "GetNetFSMountInterface_V1ForMounter: can\'t lock interface mutex: %s";
  }
  _syslog_DARWIN_EXTSN(3,pcVar9);
  return 0;
}



// ========================================
// MATCH: _GetURLRemountInfo
// Address:  0x1000054b8
// ========================================

ulong _GetURLRemountInfo(undefined8 param_1,ulong param_2,undefined2 *param_3,undefined8 param_4)

{
  int iVar1;
  void *pvVar2;
  uint *puVar3;
  long lVar4;
  long *plVar5;
  long lVar6;
  char *pcVar7;
  size_t sVar8;
  ulong uVar9;
  long local_8d8;
  undefined1 auStack_8d0 [72];
  undefined1 auStack_888 [1040];
  undefined1 auStack_478 [1056];
  long local_58;
  
  local_58 = *(long *)PTR____stack_chk_guard_1000145e0;
  _bzero(auStack_8d0,0x878);
  pvVar2 = (void *)_realpath_DARWIN_EXTSN(param_1,0);
  if (pvVar2 == (void *)0x0) {
    uVar9 = 0x16;
    goto LAB_100005648;
  }
  local_8d8 = 0;
  iVar1 = FUN_100004f14(pvVar2,auStack_8d0);
  if (iVar1 == 0) {
    lVar4 = FUN_100005000(auStack_888,auStack_478);
    if (lVar4 == 0) {
LAB_10000563c:
      uVar9 = 0x2d;
    }
    else {
      plVar5 = (long *)FUN_100005060();
      if (plVar5 == (long *)0x0) {
        plVar5 = (long *)FUN_10000527c(lVar4);
        if (plVar5 == (long *)0x0) goto LAB_10000563c;
        lVar6 = _CFStringCreateWithCString
                          (*(undefined8 *)PTR__kCFAllocatorDefault_100014600,pvVar2,0x8000100);
        if (lVar6 == 0) {
LAB_100005624:
          uVar9 = 0xc;
        }
        else {
          uVar9 = (**(code **)(*plVar5 + 0x68))(lVar6,&local_8d8);
          _CFRelease(lVar6);
          if ((int)uVar9 == 0) {
            if (local_8d8 == 0) {
              uVar9 = 0x16;
            }
            else {
              lVar6 = _CFDictionaryGetValue(local_8d8,&cf_MountedURL);
              if (lVar6 == 0) {
                _CFRelease(local_8d8);
                goto LAB_10000563c;
              }
              pcVar7 = (char *)_NetFSCFStringtoCString();
              _CFRelease(local_8d8);
              if (pcVar7 == (char *)0x0) goto LAB_100005624;
              sVar8 = _strlen(pcVar7);
              if (param_2 < sVar8 + 0xd) {
                _free(pcVar7);
                uVar9 = 0x54;
              }
              else {
                *param_3 = (short)(sVar8 + 0xd);
                *(undefined4 *)(param_3 + 1) = *(undefined4 *)(lVar4 + 0x80);
                param_3[3] = 0;
                *(undefined4 *)(param_3 + 4) = 1;
                sVar8 = _strlen(pcVar7);
                _memcpy(param_3 + 6,pcVar7,sVar8 + 1);
                _free(pcVar7);
                uVar9 = 0;
              }
            }
          }
        }
      }
      else {
        uVar9 = (**(code **)(*plVar5 + 0x28))(pvVar2,param_2,param_3,param_4);
      }
    }
  }
  else {
    puVar3 = (uint *)___error();
    uVar9 = (ulong)*puVar3;
  }
  _free(pvVar2);
LAB_100005648:
  if (*(long *)PTR____stack_chk_guard_1000145e0 == local_58) {
    return uVar9;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ========================================
// MATCH: _GetURLFromURLRemountInfo
// Address:  0x1000056c8
// ========================================

ulong _GetURLFromURLRemountInfo(long param_1,ulong param_2,char *param_3,undefined8 param_4)

{
  undefined4 uVar1;
  code *pcVar2;
  long lVar3;
  long *plVar4;
  ulong uVar5;
  size_t sVar6;
  uint uVar7;
  ulong unaff_x30;
  
  uVar1 = *(undefined4 *)(param_1 + 2);
  lVar3 = FUN_1000085a0(uVar1,&PTR_s__Library_Filesystems_NetFSPlugin_100018b00);
  if ((lVar3 == 0) &&
     (lVar3 = FUN_1000085a0(uVar1,&PTR_s__System_Library_Filesystems_NetF_100018b28), lVar3 == 0)) {
    uVar5 = 0x2d;
  }
  else {
    plVar4 = (long *)FUN_100005060();
    if (plVar4 != (long *)0x0) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar2 = (code *)SoftwareBreakpoint(0xc471,0x10000575c);
        (*pcVar2)();
      }
                    /* WARNING: Could not recover jumptable at 0x00010000575c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
      uVar5 = (**(code **)(*plVar4 + 0x30))(param_1,param_2,param_3,param_4);
      return uVar5;
    }
    if ((*(byte *)(param_1 + 8) < 2) && (*(char *)(param_1 + 10) == '\0')) {
      sVar6 = _strlcpy(param_3,(char *)(param_1 + 0xc),param_2);
      uVar7 = 0;
      if (param_2 <= sVar6) {
        uVar7 = 0x3f;
      }
      uVar5 = (ulong)uVar7;
    }
    else {
      uVar5 = 0x16;
    }
  }
  return uVar5;
}



// ========================================
// MATCH: _netfs_ConnectToServerAsync
// Address:  0x1000057b4
// ========================================

void _netfs_ConnectToServerAsync
               (undefined8 param_1,undefined8 param_2,undefined8 param_3,undefined8 param_4,
               undefined8 param_5,undefined8 param_6,undefined8 param_7,undefined8 param_8)

{
  _netfs_MountURLWithAuthenticationAsync
            (param_1,0,0,param_2,param_3,param_4,param_5,param_6,param_7,param_8);
  return;
}



// ========================================
// MATCH: _netfs_MountURLWithAuthenticationAsync
// Address:  0x1000057fc
// ========================================

undefined8
_netfs_MountURLWithAuthenticationAsync
          (undefined8 param_1,long param_2,long param_3,undefined8 param_4,undefined8 param_5,
          undefined8 param_6,undefined8 param_7,undefined8 param_8,undefined8 param_9,
          undefined8 *param_10)

{
  long lVar1;
  long lVar2;
  void *pvVar3;
  undefined8 uVar4;
  undefined8 local_68;
  
  lVar1 = FUN_1000059c4(param_5,&DAT_100018c00,2);
  if (lVar1 != 0) {
    lVar2 = FUN_1000059c4(param_5,&DAT_100018c20,7);
    if (lVar2 != 0) {
      pvVar3 = (void *)_malloc_type_malloc(0x18,0x80040d6874129);
      if (pvVar3 != (void *)0x0) {
        local_68 = 0;
        *(undefined8 *)((long)pvVar3 + 8) = param_8;
        *(undefined8 *)((long)pvVar3 + 0x10) = param_9;
        if (param_2 == 0 && param_3 == 0) {
          uVar4 = _NAConnectToServerAsync
                            (param_6,param_7,param_1,param_4,lVar1,lVar2,FUN_100005cb0,pvVar3,pvVar3
                            );
        }
        else {
          uVar4 = FUN_100005be8(param_1,param_2,param_3,&local_68);
          if ((int)uVar4 != 0) {
            _free(pvVar3);
            _CFRelease(lVar2);
            _CFRelease(lVar1);
            return uVar4;
          }
          uVar4 = _NAConnectToServerAsync
                            (param_6,param_7,local_68,param_4,lVar1,lVar2,FUN_100005cb0,pvVar3,
                             pvVar3);
          _CFRelease(local_68);
        }
        _CFRelease(lVar2);
        _CFRelease(lVar1);
        if ((int)uVar4 != 0) {
          _free(pvVar3);
          return uVar4;
        }
        *param_10 = pvVar3;
        return uVar4;
      }
      _CFRelease(lVar2);
    }
    _CFRelease(lVar1);
  }
  return 0xc;
}



// ========================================
// MATCH: FUN_1000059c4
// Address:  0x1000059c4
// ========================================

/* WARNING: Type propagation algorithm not settling */

undefined8 FUN_1000059c4(uint param_1,long param_2,long param_3)

{
  long lVar1;
  int iVar2;
  void *pvVar3;
  void *pvVar4;
  undefined8 uVar5;
  long lVar6;
  long lVar7;
  long lVar8;
  long lVar9;
  long lVar10;
  undefined8 *puVar11;
  uint local_64;
  
  local_64 = 0;
  lVar1 = param_3;
  if ((param_1 & 0x300) != 0) {
    lVar1 = param_3 + 1;
  }
  pvVar3 = (void *)_malloc_type_malloc(lVar1 << 3,0x80040b8603338);
  if (pvVar3 != (void *)0x0) {
    pvVar4 = (void *)_malloc_type_malloc(lVar1 << 3,0x80040b8603338);
    if (pvVar4 != (void *)0x0) {
      lVar10 = 0;
      lVar8 = 0;
      lVar7 = *(long *)PTR__kCFBooleanTrue_100014620;
      lVar9 = *(long *)PTR__kCFBooleanFalse_100014618;
      puVar11 = (undefined8 *)(param_2 + 8);
      do {
        uVar5 = *puVar11;
        *(undefined8 *)((long)pvVar3 + lVar10) = uVar5;
        iVar2 = _CFEqual(uVar5,&cf_MountFlags);
        if (iVar2 == 0) {
          lVar6 = lVar9;
          if ((*(uint *)(puVar11 + -1) & param_1) != 0) {
            lVar6 = lVar7;
          }
        }
        else {
          if ((param_1 >> 6 & 1) != 0) {
            local_64 = local_64 | 0x100000;
          }
          if ((param_1 >> 4 & 1) != 0) {
            local_64 = local_64 | 0x400000;
          }
          if ((param_1 >> 0xc & 1) != 0) {
            local_64 = local_64 | 8;
          }
          if ((param_1 >> 0xd & 1) != 0) {
            local_64 = local_64 | 0x10;
          }
          if ((param_1 >> 0xe & 1) != 0) {
            local_64 = local_64 | 1;
          }
          if ((param_1 >> 0xf & 1) != 0) {
            local_64 = local_64 | 0x400;
          }
          lVar8 = _CFNumberCreate(0,3,&local_64);
          lVar6 = lVar8;
        }
        *(long *)((long)pvVar4 + lVar10) = lVar6;
        lVar10 = lVar10 + 8;
        puVar11 = puVar11 + 2;
      } while (param_3 * 8 - lVar10 != 0);
      if ((param_1 & 0x300) != 0) {
        *(cfstringStruct **)((long)pvVar3 + param_3 * 8) = &cf_UIOption;
        *(cfstringStruct **)((long)pvVar4 + param_3 * 8) = &cf_NoUI;
      }
      uVar5 = _CFDictionaryCreate(0,pvVar3,pvVar4,lVar1,PTR__kCFTypeDictionaryKeyCallBacks_100014640
                                  ,PTR__kCFTypeDictionaryValueCallBacks_100014648);
      if (lVar8 != 0) {
        _CFRelease(lVar8);
      }
      _free(pvVar4);
      _free(pvVar3);
      return uVar5;
    }
    _free(pvVar3);
  }
  return 0;
}



// ========================================
// MATCH: FUN_100005be8
// Address:  0x100005be8
// ========================================

undefined8 FUN_100005be8(undefined8 param_1,long param_2,long param_3,undefined8 param_4)

{
  undefined8 uVar1;
  long lVar2;
  undefined8 local_48;
  
  local_48 = 0;
  uVar1 = _netfs_ParseURL(param_1,&local_48);
  if ((int)uVar1 == 0) {
    lVar2 = _CFDictionaryCreateMutableCopy(0,0,local_48);
    _CFRelease(local_48);
    if (lVar2 == 0) {
      uVar1 = 0xc;
    }
    else {
      if (param_2 != 0) {
        _CFDictionarySetValue(lVar2,&cf_UserName,param_2);
      }
      if (param_3 != 0) {
        _CFDictionarySetValue(lVar2,&cf_Password,param_3);
      }
      uVar1 = _netfs_CreateURL(lVar2,param_4);
      _CFRelease(lVar2);
    }
  }
  return uVar1;
}



// ========================================
// MATCH: FUN_100005d44
// Address:  0x100005d44
// ========================================

undefined8 FUN_100005d44(undefined8 param_1)

{
  long lVar1;
  void *pvVar2;
  void *pvVar3;
  void *pvVar4;
  long lVar5;
  undefined8 uVar6;
  long lVar7;
  
  lVar1 = _CFDictionaryGetCount();
  pvVar2 = (void *)_malloc_type_malloc(lVar1 << 3,0x80040b8603338);
  if (pvVar2 == (void *)0x0) {
    return 0;
  }
  pvVar3 = (void *)_malloc_type_malloc(lVar1 << 3,0x80040b8603338);
  if (pvVar3 != (void *)0x0) {
    pvVar4 = (void *)_malloc_type_calloc(lVar1,8,0x6004044c4a2df);
    if (pvVar4 != (void *)0x0) {
      _CFDictionaryGetKeysAndValues(param_1,pvVar2,pvVar3);
      if (0 < lVar1) {
        lVar7 = 0;
        do {
          lVar5 = _CFDictionaryGetValue(*(undefined8 *)((long)pvVar3 + lVar7 * 8),&cf_MountPath);
          *(long *)((long)pvVar4 + lVar7 * 8) = lVar5;
          if (lVar5 == 0) {
            _free(pvVar4);
            goto LAB_100005e4c;
          }
          lVar7 = lVar7 + 1;
        } while (lVar1 != lVar7);
      }
      _free(pvVar3);
      _free(pvVar2);
      uVar6 = _CFArrayCreate(0,pvVar4,lVar1,PTR__kCFTypeArrayCallBacks_100014638);
      pvVar2 = pvVar4;
      goto LAB_100005e5c;
    }
LAB_100005e4c:
    _free(pvVar3);
  }
  uVar6 = 0;
LAB_100005e5c:
  _free(pvVar2);
  return uVar6;
}



// ========================================
// MATCH: _netfs_CancelAsyncMount
// Address:  0x100005e7c
// ========================================

undefined8 _netfs_CancelAsyncMount(undefined8 *param_1)

{
  undefined8 uVar1;
  
  uVar1 = _NACancelConnectToServerAsync(*param_1);
  if ((int)uVar1 == 0) {
    (*(code *)param_1[1])(param_1[2],0,0x59);
    _free(param_1);
  }
  return uVar1;
}



// ========================================
// MATCH: _netfs_CreateSessionRefForEntry
// Address:  0x100005ec8
// ========================================

undefined8 _netfs_CreateSessionRefForEntry(long param_1,undefined8 *param_2)

{
  long *plVar1;
  long *plVar2;
  undefined8 uVar3;
  
  uVar3 = 0x16;
  if ((param_1 != 0) && (param_2 != (undefined8 *)0x0)) {
    plVar1 = (long *)FUN_10000527c();
    if (plVar1 == (long *)0x0) {
      uVar3 = 0x2d;
    }
    else {
      plVar2 = (long *)_malloc_type_malloc(0x10,0xa0040aff93c70);
      if (plVar2 == (long *)0x0) {
        uVar3 = 0xc;
      }
      else {
        *plVar2 = param_1;
        uVar3 = (**(code **)(*plVar1 + 0x20))(plVar2 + 1);
        if ((int)uVar3 == 0) {
          *param_2 = plVar2;
        }
        else {
          _free(plVar2);
        }
      }
    }
  }
  return uVar3;
}



// ========================================
// MATCH: _netfs_CreateSessionRef
// Address:  0x100005f68
// ========================================

void _netfs_CreateSessionRef(undefined8 param_1,undefined8 param_2)

{
  code *pcVar1;
  int iVar2;
  ulong unaff_x30;
  undefined8 local_28;
  
  local_28 = 0;
  iVar2 = FUN_100005fc8(param_1,&local_28);
  if (iVar2 != 0) {
    return;
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100005fc4);
    (*pcVar1)();
  }
  _netfs_CreateSessionRefForEntry(local_28,param_2);
  return;
}



// ========================================
// MATCH: FUN_100005fc8
// Address:  0x100005fc8
// ========================================

undefined8 FUN_100005fc8(undefined8 param_1,long *param_2)

{
  long lVar1;
  long lVar2;
  undefined8 uVar3;
  
  lVar1 = _CFURLCopyScheme();
  if (lVar1 == 0) {
    uVar3 = 0xc;
  }
  else {
    lVar2 = _FindPluginByScheme();
    _CFRelease(lVar1);
    if (lVar2 == 0) {
      uVar3 = 0x2d;
    }
    else {
      uVar3 = 0;
      *param_2 = lVar2;
    }
  }
  return uVar3;
}



// ========================================
// MATCH: _netfs_GetServerInfo
// Address:  0x100006028
// ========================================

undefined8
_netfs_GetServerInfo(undefined8 param_1,undefined8 *param_2,undefined8 param_3,undefined8 param_4)

{
  code *pcVar1;
  undefined8 uVar2;
  long *plVar3;
  ulong unaff_x30;
  
  uVar2 = FUN_1000060b8(*param_2,param_1);
  if ((int)uVar2 == 0) {
    plVar3 = (long *)FUN_10000527c(*param_2);
    if (plVar3 != (long *)0x0) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x1000060ac);
        (*pcVar1)();
      }
                    /* WARNING: Could not recover jumptable at 0x0001000060ac. Too many branches */
                    /* WARNING: Treating indirect jump as call */
      uVar2 = (**(code **)(*plVar3 + 0x28))(param_1,param_2[1],param_3,param_4);
      return uVar2;
    }
    uVar2 = 0x2d;
  }
  return uVar2;
}



// ========================================
// MATCH: FUN_1000060b8
// Address:  0x1000060b8
// ========================================

undefined4 FUN_1000060b8(undefined8 param_1,undefined8 param_2)

{
  int iVar1;
  long lVar2;
  undefined4 uVar3;
  
  lVar2 = _CFURLCopyScheme(param_2);
  if (lVar2 == 0) {
    uVar3 = 0xc;
  }
  else {
    iVar1 = FUN_1000068b0(param_1,lVar2);
    _CFRelease(lVar2);
    uVar3 = 0x16;
    if (iVar1 != 0) {
      uVar3 = 0;
    }
  }
  return uVar3;
}



// ========================================
// MATCH: _netfs_ParseURL
// Address:  0x100006114
// ========================================

undefined8 _netfs_ParseURL(undefined8 param_1,undefined8 param_2)

{
  code *pcVar1;
  undefined8 uVar2;
  long *plVar3;
  ulong unaff_x30;
  undefined8 local_28;
  
  local_28 = 0;
  uVar2 = FUN_100005fc8(param_1,&local_28);
  if ((int)uVar2 == 0) {
    plVar3 = (long *)FUN_10000527c(local_28);
    if (plVar3 != (long *)0x0) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100006188);
        (*pcVar1)();
      }
                    /* WARNING: Could not recover jumptable at 0x000100006188. Too many branches */
                    /* WARNING: Treating indirect jump as call */
      uVar2 = (**(code **)(*plVar3 + 0x30))(param_1,param_2);
      return uVar2;
    }
    uVar2 = 0x2d;
  }
  return uVar2;
}



// ========================================
// MATCH: _netfs_CreateURL
// Address:  0x100006194
// ========================================

undefined8 _netfs_CreateURL(undefined8 param_1,undefined8 param_2)

{
  code *pcVar1;
  long lVar2;
  long *plVar3;
  undefined8 uVar4;
  ulong unaff_x30;
  
  lVar2 = _CFDictionaryGetValue(param_1,&cf_Scheme);
  if (lVar2 == 0) {
    uVar4 = 0x16;
  }
  else {
    lVar2 = _FindPluginByScheme();
    if ((lVar2 != 0) && (plVar3 = (long *)FUN_10000527c(), plVar3 != (long *)0x0)) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x1000061f4);
        (*pcVar1)();
      }
                    /* WARNING: Could not recover jumptable at 0x0001000061f4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
      uVar4 = (**(code **)(*plVar3 + 0x38))(param_1,param_2);
      return uVar4;
    }
    uVar4 = 0x2d;
  }
  return uVar4;
}



// ========================================
// MATCH: _netfs_OpenSession
// Address:  0x100006210
// ========================================

undefined8
_netfs_OpenSession(undefined8 param_1,undefined8 *param_2,undefined8 param_3,undefined8 param_4)

{
  code *pcVar1;
  undefined8 uVar2;
  long *plVar3;
  ulong unaff_x30;
  
  uVar2 = FUN_1000060b8(*param_2,param_1);
  if ((int)uVar2 == 0) {
    plVar3 = (long *)FUN_10000527c(*param_2);
    if (plVar3 != (long *)0x0) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100006294);
        (*pcVar1)();
      }
                    /* WARNING: Could not recover jumptable at 0x000100006294. Too many branches */
                    /* WARNING: Treating indirect jump as call */
      uVar2 = (**(code **)(*plVar3 + 0x40))(param_1,param_2[1],param_3,param_4);
      return uVar2;
    }
    uVar2 = 0x2d;
  }
  return uVar2;
}



// ========================================
// MATCH: _netfs_EnumerateShares
// Address:  0x1000062a0
// ========================================

undefined8 _netfs_EnumerateShares(undefined8 *param_1,undefined8 param_2,undefined8 param_3)

{
  code *pcVar1;
  long *plVar2;
  undefined8 uVar3;
  ulong unaff_x30;
  
  plVar2 = (long *)FUN_10000527c(*param_1);
  if (plVar2 == (long *)0x0) {
    return 0x2d;
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x1000062fc);
    (*pcVar1)();
  }
                    /* WARNING: Could not recover jumptable at 0x0001000062fc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  uVar3 = (**(code **)(*plVar2 + 0x48))(param_1[1],param_2,param_3);
  return uVar3;
}



// ========================================
// MATCH: _netfs_Mount
// Address:  0x100006314
// ========================================

ulong _netfs_Mount(undefined8 *param_1,undefined8 param_2,long param_3,long param_4,long *param_5)

{
  bool bVar1;
  bool bVar2;
  bool bVar3;
  bool bVar4;
  int iVar5;
  ulong uVar6;
  long *plVar7;
  long lVar8;
  char *pcVar9;
  long lVar10;
  uint *puVar11;
  void *pvVar12;
  long lVar13;
  undefined1 *puVar14;
  uint uVar15;
  undefined8 uVar16;
  undefined1 local_991;
  void *local_990;
  undefined4 local_988;
  undefined1 auStack_982 [1025];
  undefined1 auStack_581 [1025];
  undefined8 local_180;
  undefined8 uStack_178;
  undefined8 uStack_170;
  undefined8 uStack_168;
  undefined8 local_160;
  undefined8 uStack_158;
  undefined8 uStack_150;
  undefined8 uStack_148;
  undefined8 local_140;
  undefined8 uStack_138;
  undefined8 uStack_130;
  undefined8 uStack_128;
  undefined8 local_120;
  undefined8 uStack_118;
  undefined8 uStack_110;
  undefined8 uStack_108;
  undefined8 local_100;
  undefined8 uStack_f8;
  undefined8 uStack_f0;
  undefined8 uStack_e8;
  undefined8 local_e0;
  undefined8 uStack_d8;
  undefined8 uStack_d0;
  undefined8 uStack_c8;
  undefined8 local_c0;
  undefined8 uStack_b8;
  undefined8 uStack_b0;
  undefined8 uStack_a8;
  undefined8 local_a0;
  undefined8 uStack_98;
  undefined8 uStack_90;
  undefined8 uStack_88;
  long local_78;
  
  local_78 = *(long *)PTR____stack_chk_guard_1000145e0;
  uStack_98 = 0;
  local_a0 = 0;
  uStack_88 = 0;
  uStack_90 = 0;
  uStack_b8 = 0;
  local_c0 = 0;
  uStack_a8 = 0;
  uStack_b0 = 0;
  uStack_d8 = 0;
  local_e0 = 0;
  uStack_c8 = 0;
  uStack_d0 = 0;
  uStack_f8 = 0;
  local_100 = 0;
  uStack_e8 = 0;
  uStack_f0 = 0;
  uStack_118 = 0;
  local_120 = 0;
  uStack_108 = 0;
  uStack_110 = 0;
  uStack_138 = 0;
  local_140 = 0;
  uStack_128 = 0;
  uStack_130 = 0;
  uStack_158 = 0;
  local_160 = 0;
  uStack_148 = 0;
  uStack_150 = 0;
  uStack_178 = 0;
  local_180 = 0;
  uStack_168 = 0;
  uStack_170 = 0;
  _bzero(auStack_581,0x401);
  _bzero(auStack_982,0x401);
  local_988 = 0;
  uVar6 = FUN_1000060b8(*param_1,param_2);
  if ((int)uVar6 != 0) goto LAB_1000063b4;
  plVar7 = (long *)FUN_10000527c(*param_1);
  if (plVar7 == (long *)0x0) {
    uVar6 = 0x2d;
    goto LAB_1000063b4;
  }
  uVar16 = *(undefined8 *)PTR__kCFAllocatorDefault_100014600;
  if (param_4 == 0) {
    lVar8 = _CFDictionaryCreateMutable
                      (uVar16,0,PTR__kCFTypeDictionaryKeyCallBacks_100014640,
                       PTR__kCFTypeDictionaryValueCallBacks_100014648);
  }
  else {
    lVar8 = _CFDictionaryCreateMutableCopy(uVar16,0,param_4);
  }
  if (lVar8 == 0) {
    uVar6 = 0xc;
    goto LAB_1000063b4;
  }
  if (param_3 == 0) {
    uVar6 = FUN_1000045f0(s__Volumes_100018c90,0x1ff);
    if ((int)uVar6 == 0) {
      pcVar9 = _strdup(s__Volumes__100018c99);
      goto LAB_10000645c;
    }
  }
  else {
    pcVar9 = (char *)_NetFSCFStringtoCString(param_3);
LAB_10000645c:
    if (pcVar9 == (char *)0x0) {
LAB_100006860:
      uVar6 = 0xc;
    }
    else {
      lVar10 = _CFDictionaryGetValue(lVar8,&cf_MountFlags);
      if (lVar10 == 0) {
LAB_10000648c:
        lVar10 = _realpath_DARWIN_EXTSN(pcVar9,auStack_581);
        if (lVar10 == 0) {
          puVar11 = (uint *)___error();
          uVar15 = *puVar11;
          uVar6 = (ulong)uVar15;
          _free(pcVar9);
          if (uVar15 != 0) goto LAB_1000068a0;
        }
        else {
LAB_10000650c:
          _free(pcVar9);
        }
        lVar10 = _CFDictionaryGetValue(lVar8,&cf_MountAtMountDir);
        if (lVar10 == 0) {
          bVar2 = false;
        }
        else {
          iVar5 = _CFBooleanGetValue();
          bVar2 = iVar5 != 0;
        }
        lVar10 = _CFDictionaryGetValue(lVar8,&cf_AllowSubMounts);
        if (lVar10 == 0) {
          bVar3 = false;
          bVar1 = true;
        }
        else {
          iVar5 = _CFBooleanGetValue();
          bVar3 = iVar5 == 0;
          bVar1 = !bVar3;
        }
        lVar10 = _CFDictionaryGetValue(lVar8,&cf_SoftMount);
        if (lVar10 == 0) {
          _CFDictionarySetValue(lVar8,&cf_SoftMount,*(undefined8 *)PTR__kCFBooleanTrue_100014620);
        }
        lVar10 = _CFDictionaryGetValue(lVar8,&cf_NoUserPreferences);
        if ((lVar10 == 0) || (iVar5 = _CFBooleanGetValue(), iVar5 == 0)) {
          lVar10 = _CFDictionaryGetValue(lVar8,&cf_OpenURLMount);
          if (lVar10 == 0) {
            bVar4 = false;
          }
          else {
            iVar5 = _CFBooleanGetValue();
            bVar4 = iVar5 != 0;
          }
          iVar5 = _NetFSGetURLApprovalState(param_2);
          if ((iVar5 != 1) && ((iVar5 == 2 || (bVar4)))) {
            lVar10 = _CFDictionaryGetValue(lVar8,&cf_MountFlags);
            local_990 = (void *)((ulong)local_990 & 0xffffffff00000000);
            if (lVar10 == 0) {
              uVar15 = 0x400;
            }
            else {
              _CFNumberGetValue(lVar10,3,&local_990);
              uVar15 = (uint)local_990 | 0x400;
            }
            local_990 = (void *)CONCAT44(local_990._4_4_,uVar15);
            lVar10 = _CFNumberCreate(uVar16,3,&local_990);
            if (lVar10 == 0) goto LAB_100006860;
            _CFDictionarySetValue(lVar8,&cf_MountFlags,lVar10);
            _CFRelease(lVar10);
          }
        }
        if (bVar2) {
          puVar14 = auStack_581;
        }
        else {
          local_990 = (void *)0x0;
          local_991 = 0;
          lVar10 = _CFURLCopyFileSystemPath(param_2,0);
          if (lVar10 == 0) {
LAB_1000067ac:
            lVar10 = _CFURLCopyHostName(param_2);
            if (lVar10 == 0) goto LAB_10000689c;
            pvVar12 = (void *)_NetFSCFStringtoCString();
            local_990 = pvVar12;
            _CFRelease(lVar10);
            if (pvVar12 == (void *)0x0) goto LAB_100006860;
          }
          else {
            iVar5 = FUN_1000068b0(*param_1,&cf_afp);
            if (iVar5 == 0) {
              iVar5 = FUN_1000068b0(*param_1,&cf_smb);
              if (iVar5 == 0) {
                bVar1 = true;
              }
              if (bVar1) goto LAB_100006770;
LAB_100006714:
              _CFRelease(lVar10);
              lVar10 = _CFURLCopyStrictPath(param_2,&local_991);
              if (lVar10 == 0) goto LAB_1000067ac;
              pvVar12 = (void *)_NetFSCFStringtoCString();
              _CFRelease(lVar10);
              if (pvVar12 == (void *)0x0) goto LAB_100006860;
              uVar6 = FUN_100006924(pvVar12,&local_990);
            }
            else {
              if (bVar3) goto LAB_100006714;
LAB_100006770:
              pvVar12 = (void *)_NetFSCFStringtoCString(lVar10);
              _CFRelease(lVar10);
              if (pvVar12 == (void *)0x0) goto LAB_100006860;
              uVar6 = FUN_1000069b8(pvVar12,&local_990);
            }
            _free(pvVar12);
            if ((int)uVar6 != 0) goto LAB_1000068a0;
            pvVar12 = local_990;
            if (local_990 == (void *)0x0) goto LAB_1000067ac;
          }
          lVar10 = _CFStringCreateWithCString(0,pvVar12,0x8000100);
          if (lVar10 != 0) {
            lVar13 = _CFURLCreateStringByReplacingPercentEscapes(uVar16,lVar10,&cf__);
            _CFRelease(lVar10);
            if (lVar13 != 0) {
              _free(pvVar12);
              pvVar12 = (void *)_NetFSCFStringtoCString(lVar13);
              local_990 = pvVar12;
              _CFRelease(lVar13);
            }
          }
          uVar6 = FUN_100006a64(auStack_581,pvVar12,&local_180,auStack_982);
          _free(pvVar12);
          if ((int)uVar6 != 0) goto LAB_1000068a0;
          puVar14 = auStack_982;
        }
        lVar10 = _CFStringCreateWithCString(uVar16,puVar14,0x8000100);
        if (lVar10 == 0) goto LAB_100006860;
        uVar6 = (**(code **)(*plVar7 + 0x50))(param_1[1],param_2,lVar10,lVar8,param_5);
        _CFRelease(lVar10);
        iVar5 = (int)uVar6;
        if (((iVar5 != 0x11) && (iVar5 != 0)) || (*param_5 != 0)) {
          if (iVar5 == 0) {
            bVar2 = true;
          }
          if (!bVar2) {
            FUN_100006cdc(auStack_982);
          }
          goto LAB_1000068a0;
        }
        _syslog_DARWIN_EXTSN
                  (3,
                   "Mount routine for plugin at %s returned %s but didn\'t return a mount info dictionary"
                  );
      }
      else {
        _CFNumberGetValue(lVar10,3,&local_988);
        if ((local_988._3_1_ >> 3 & 1) == 0) goto LAB_10000648c;
        uVar6 = ___strlcpy_chk(auStack_581,pcVar9,0x400,0x401);
        if (uVar6 < 0x400) goto LAB_10000650c;
        _free(pcVar9);
      }
LAB_10000689c:
      uVar6 = 0x16;
    }
  }
LAB_1000068a0:
  _CFRelease(lVar8);
LAB_1000063b4:
  if (*(long *)PTR____stack_chk_guard_1000145e0 == local_78) {
    return uVar6;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ========================================
// MATCH: FUN_100006a64
// Address:  0x100006a64
// ========================================

int FUN_100006a64(char *param_1,char *param_2,char *param_3,char *param_4)

{
  long lVar1;
  int iVar2;
  size_t sVar3;
  size_t sVar4;
  char *pcVar5;
  size_t sVar6;
  size_t sVar7;
  long lVar8;
  int *piVar9;
  char *pcVar10;
  char local_471 [1025];
  long local_70;
  
  local_70 = *(long *)PTR____stack_chk_guard_1000145e0;
  sVar3 = _strlen(param_1);
  sVar4 = _strlen(param_2);
  lVar1 = sVar3 + sVar4;
  pcVar5 = (char *)_malloc_type_malloc(lVar1 + 0x1f,0x7127cba2);
  if (pcVar5 == (char *)0x0) {
    iVar2 = 0xc;
  }
  else {
    _strlcpy(pcVar5,param_1,lVar1 + 0x1f);
    sVar6 = _strlen(pcVar5);
    if (pcVar5[sVar6 - 1] != '/') {
      _strlcat(pcVar5,"/",lVar1 + 0x1f);
    }
    sVar6 = _strlen(pcVar5);
    _strlcat(pcVar5,param_2,lVar1 + 0x1f);
    sVar7 = _strlen(pcVar5);
    if (sVar7 < 0x401) {
      pcVar10 = pcVar5 + sVar6;
      do {
        sVar6 = _strlen(pcVar10);
        if (0xff < sVar6) break;
        _bzero(local_471,0x401);
        lVar8 = _realpath_DARWIN_EXTSN(pcVar5,local_471);
        if (lVar8 == 0) {
          if (local_471[0] == '\0') {
            pcVar10 = "CreateUniqueMountpoint: realpath failed to convert <%s>";
          }
          else {
            iVar2 = _strncmp(param_1,local_471,sVar3);
            if (iVar2 == 0) {
              iVar2 = __DAmkdir(pcVar5,0x1ff);
              if (iVar2 != 0) {
                piVar9 = ___error();
                iVar2 = *piVar9;
                if (iVar2 == 0x11) goto LAB_100006bb8;
                goto LAB_100006c58;
              }
              sVar3 = _strlcpy(param_3,pcVar10,0x100);
              if ((sVar3 < 0x100) && (sVar3 = _strlcpy(param_4,pcVar5,0x401), sVar3 < 0x401)) {
                _strlcat(pcVar5,s___autodiskmounted_100018ca3,lVar1 + 0x1f);
                iVar2 = _open(pcVar5,0x200);
                if (0 < iVar2) {
                  _close(iVar2);
                }
                iVar2 = 0;
                goto LAB_100006c58;
              }
              _rmdir(pcVar5);
              break;
            }
            pcVar10 = "CreateUniqueMountpoint: strncmp failed on <%s> <%s>";
          }
          _syslog_DARWIN_EXTSN(3,pcVar10);
          iVar2 = 0x16;
          goto LAB_100006c58;
        }
LAB_100006bb8:
        _snprintf(pcVar10 + sVar4,0xc,"-%d");
        sVar6 = _strlen(pcVar5);
      } while (sVar6 < 0x401);
    }
    iVar2 = 0x3f;
LAB_100006c58:
    _free(pcVar5);
  }
  if (*(long *)PTR____stack_chk_guard_1000145e0 != local_70) {
                    /* WARNING: Subroutine does not return */
    ___stack_chk_fail();
  }
  return iVar2;
}



// ========================================
// MATCH: FUN_100006cdc
// Address:  0x100006cdc
// ========================================

void FUN_100006cdc(char *param_1)

{
  code *pcVar1;
  size_t sVar2;
  char *pcVar3;
  ulong unaff_x30;
  
  sVar2 = _strlen(param_1);
  pcVar3 = (char *)_malloc_type_malloc(sVar2 + 0x13,0x7d701448);
  if (pcVar3 == (char *)0x0) {
    return;
  }
  _strlcpy(pcVar3,param_1,sVar2 + 0x13);
  _strlcat(pcVar3,s___autodiskmounted_100018ca3,sVar2 + 0x13);
  _remove(pcVar3);
  __DArmdir(param_1);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100006d64);
    (*pcVar1)();
  }
  _free(pcVar3);
  return;
}



// ========================================
// MATCH: _netfs_Cancel
// Address:  0x100006d78
// ========================================

undefined8 _netfs_Cancel(undefined8 *param_1)

{
  code *pcVar1;
  long *plVar2;
  undefined8 uVar3;
  ulong unaff_x30;
  
  plVar2 = (long *)FUN_10000527c(*param_1);
  if (plVar2 == (long *)0x0) {
    return 0x2d;
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100006dbc);
    (*pcVar1)();
  }
                    /* WARNING: Could not recover jumptable at 0x000100006dbc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  uVar3 = (**(code **)(*plVar2 + 0x58))(param_1[1]);
  return uVar3;
}



// ========================================
// MATCH: _netfs_CloseSession
// Address:  0x100006dd0
// ========================================

undefined8 _netfs_CloseSession(undefined8 *param_1)

{
  long *plVar1;
  undefined8 uVar2;
  
  plVar1 = (long *)FUN_10000527c(*param_1);
  if (plVar1 == (long *)0x0) {
    uVar2 = 0x2d;
  }
  else {
    uVar2 = (**(code **)(*plVar1 + 0x60))(param_1[1]);
    if ((int)uVar2 == 0) {
      _free(param_1);
      uVar2 = 0;
    }
  }
  return uVar2;
}



// ========================================
// MATCH: _NetFSMountURLSync
// Address:  0x100006e24
// ========================================

ulong _NetFSMountURLSync(long param_1,long param_2,long param_3,long param_4,undefined8 param_5,
                        long param_6,long *param_7)

{
  long lVar1;
  ulong uVar2;
  long lVar3;
  uint uVar4;
  long local_60;
  long local_58;
  
  local_60 = 0;
  local_58 = param_1;
  if (param_2 == 0) {
    lVar1 = 0;
  }
  else {
    lVar1 = _CFURLCopyFileSystemPath(param_2,0);
  }
  if (param_6 == 0) {
    param_6 = _CFDictionaryCreateMutable
                        (*(undefined8 *)PTR__kCFAllocatorDefault_100014600,0,
                         PTR__kCFTypeDictionaryKeyCallBacks_100014640,
                         PTR__kCFTypeDictionaryValueCallBacks_100014648);
  }
  else {
    _CFRetain(param_6);
  }
  if ((param_3 == 0 && param_4 == 0) ||
     (uVar2 = FUN_100005be8(param_1,param_3,param_4,&local_58), (int)uVar2 == 0)) {
    lVar3 = _CFDictionaryGetValue(param_6,&cf_SoftMount);
    if (lVar3 == 0) {
      _CFDictionarySetValue(param_6,&cf_SoftMount,*(undefined8 *)PTR__kCFBooleanTrue_100014620);
    }
    uVar2 = _NAConnectToServerSync(local_58,lVar1,param_5,param_6,&local_60);
    if ((((int)uVar2 == 0) && (param_7 != (long *)0x0)) && (local_60 != 0)) {
      lVar3 = FUN_100005d44();
      *param_7 = lVar3;
      uVar4 = 0xc;
      if (lVar3 != 0) {
        uVar4 = 0;
      }
      uVar2 = (ulong)uVar4;
      _CFRelease(local_60);
    }
  }
  if ((local_58 != 0) && (local_58 != param_1)) {
    _CFRelease();
  }
  if (lVar1 != 0) {
    _CFRelease(lVar1);
  }
  if (param_6 != 0) {
    _CFRelease(param_6);
  }
  return uVar2;
}



// ========================================
// MATCH: _NetFSMountURLAsync
// Address:  0x100006fa0
// ========================================

undefined8
_NetFSMountURLAsync(long param_1,long param_2,long param_3,long param_4,undefined8 param_5,
                   long param_6,long param_7,long param_8,void *param_9)

{
  long lVar1;
  long lVar2;
  undefined8 uVar3;
  undefined *local_90;
  undefined8 local_88;
  code *local_80;
  undefined *puStack_78;
  void *local_70;
  long local_68;
  
  uVar3 = 0xffffffff;
  if ((((param_1 != 0) && (param_7 != 0)) && (param_8 != 0)) &&
     ((param_9 != (void *)0x0 &&
      (local_68 = param_1, local_70 = __Block_copy(param_9), local_70 != (void *)0x0)))) {
    local_90 = PTR___NSConcreteStackBlock_1000145d8;
    local_88 = DAT_10000ea90;
    local_80 = FUN_100007164;
    puStack_78 = &DAT_100014668;
    lVar1 = 0;
    if (param_2 != 0) {
      lVar1 = _CFURLCopyFileSystemPath(param_2,0);
    }
    if (param_6 == 0) {
      param_6 = _CFDictionaryCreateMutable
                          (*(undefined8 *)PTR__kCFAllocatorDefault_100014600,0,
                           PTR__kCFTypeDictionaryKeyCallBacks_100014640,
                           PTR__kCFTypeDictionaryValueCallBacks_100014648);
    }
    else {
      _CFRetain(param_6);
    }
    if ((param_3 == 0 && param_4 == 0) ||
       (uVar3 = FUN_100005be8(param_1,param_3,param_4,&local_68), (int)uVar3 == 0)) {
      lVar2 = _CFDictionaryGetValue(param_6,&cf_SoftMount);
      if (lVar2 == 0) {
        _CFDictionarySetValue(param_6,&cf_SoftMount,*(undefined8 *)PTR__kCFBooleanTrue_100014620);
      }
      uVar3 = _NAConnectToServerStart(local_68,lVar1,param_5,param_6,param_7,param_8,&local_90);
    }
    if ((local_68 != 0) && (local_68 != param_1)) {
      _CFRelease();
    }
    if (lVar1 != 0) {
      _CFRelease(lVar1);
    }
    if (param_6 != 0) {
      _CFRelease(param_6);
    }
  }
  return uVar3;
}



// ========================================
// MATCH: FUN_1000071f8
// Address:  0x1000071f8
// ========================================

void FUN_1000071f8(long param_1,long param_2)

{
  __Block_object_assign((void *)(param_1 + 0x20),*(void **)(param_2 + 0x20),7);
  return;
}



// ========================================
// MATCH: _NetFSMountURLCancel
// Address:  0x100007214
// ========================================

void _NetFSMountURLCancel(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000dafc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__NAConnectToServerCancel_100014010)();
  return;
}



// ========================================
// MATCH: _NetFSMountURLProbe
// Address:  0x100007218
// ========================================

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void _NetFSMountURLProbe(undefined8 param_1)

{
  uint uVar1;
  uint uVar2;
  bool bVar3;
  addrinfo *paVar4;
  int iVar5;
  uint uVar6;
  int iVar7;
  undefined8 uVar8;
  long lVar9;
  int *piVar10;
  char *pcVar11;
  ulong uVar12;
  long lVar13;
  uint *puVar14;
  char *pcVar15;
  ulong uVar16;
  undefined **ppuVar17;
  ulong uVar18;
  uint local_524;
  char *local_520;
  int local_518;
  undefined4 local_514;
  timeval local_510;
  undefined8 local_500;
  undefined8 uStack_4f8;
  undefined8 local_4f0;
  undefined8 uStack_4e8;
  undefined8 local_4e0;
  undefined8 uStack_4d8;
  undefined8 local_4d0;
  undefined8 uStack_4c8;
  undefined8 local_4c0;
  undefined8 uStack_4b8;
  undefined8 local_4b0;
  undefined8 uStack_4a8;
  undefined8 local_4a0;
  undefined8 uStack_498;
  undefined8 local_490;
  undefined8 uStack_488;
  undefined8 local_480;
  undefined8 uStack_478;
  undefined8 uStack_470;
  undefined8 uStack_468;
  undefined8 local_460;
  undefined8 uStack_458;
  undefined8 uStack_450;
  undefined8 uStack_448;
  undefined8 local_440;
  undefined8 uStack_438;
  undefined8 uStack_430;
  undefined8 uStack_428;
  undefined8 local_420;
  undefined8 uStack_418;
  undefined8 uStack_410;
  undefined8 uStack_408;
  socklen_t local_400;
  int local_3fc;
  addrinfo *local_3f8;
  addrinfo local_3f0;
  undefined *local_3c0 [4];
  undefined *local_3a0;
  undefined8 uStack_398;
  undefined8 uStack_390;
  undefined *puStack_388;
  undefined8 local_380;
  int local_378 [64];
  uint local_278 [64];
  char acStack_178 [256];
  long local_78;
  
  local_78 = *(long *)PTR____stack_chk_guard_1000145e0;
  local_3f8 = (addrinfo *)0x0;
  local_400 = 0;
  uStack_488 = 0;
  local_490 = 0;
  uStack_4a8 = 0;
  local_4b0 = 0;
  uStack_498 = 0;
  local_4a0 = 0;
  uStack_4c8 = 0;
  local_4d0 = 0;
  uStack_4b8 = 0;
  local_4c0 = 0;
  uStack_4e8 = 0;
  local_4f0 = 0;
  uStack_4d8 = 0;
  local_4e0 = 0;
  uStack_4f8 = 0;
  local_500 = 0;
  local_510.tv_sec = 0;
  local_510.tv_usec = 0;
  local_510._12_4_ = 0;
  uStack_398 = _UNK_1000146c0;
  local_3a0 = PTR_s_548_1000146b8;
  puStack_388 = PTR_s__1000146d0;
  uStack_390 = _DAT_1000146c8;
  local_380 = DAT_1000146d8;
  local_3c0[1] = PTR_s_445_1000146a0;
  local_3c0[0] = PTR_s_smb_100014698;
  local_3c0[3] = PTR_s_afp_1000146b0;
  local_3c0[2] = (undefined *)_DAT_1000146a8;
  iVar5 = _CFStringGetCString(param_1,acStack_178,0x100,0x8000100);
  if (iVar5 == 0) {
    pcVar15 = "CFStringGetCString failed";
LAB_100007318:
    _syslog_DARWIN_EXTSN(3,pcVar15);
  }
  else {
    _syslog_DARWIN_EXTSN(6,"%s: host (%s)");
    local_3f0.ai_canonname = (char *)0x0;
    local_3f0.ai_addrlen = 0;
    local_3f0._20_4_ = 0;
    local_3f0.ai_next = (addrinfo *)0x0;
    local_3f0.ai_addr = (sockaddr *)0x0;
    local_3f0.ai_socktype = 1;
    local_3f0.ai_protocol = 0;
    local_3f0.ai_flags = 0x1000;
    local_3f0.ai_family = 0;
    uStack_478 = 0;
    local_480 = 0;
    uStack_468 = 0;
    uStack_470 = 0;
    uStack_458 = 0;
    local_460 = 0;
    uStack_448 = 0;
    uStack_450 = 0;
    uStack_438 = 0;
    local_440 = 0;
    uStack_428 = 0;
    uStack_430 = 0;
    uStack_418 = 0;
    local_420 = 0;
    uStack_408 = 0;
    uStack_410 = 0;
    iVar5 = _piston_init();
    if (iVar5 != 0) {
      pcVar15 = "Couldn\'t initialize piston, error: %d\n";
      goto LAB_100007318;
    }
    lVar9 = _piston_alloc_desciptor(0,1);
    if (lVar9 == 0) {
      pcVar15 = "piston_alloc_desciptor returned failed\n";
      goto LAB_100007318;
    }
    iVar5 = _piston_set_server(lVar9,acStack_178);
    if (iVar5 != 0) {
      pcVar15 = "piston_set_hostname error: %d\n";
      goto LAB_100007318;
    }
    lVar13 = 0;
    bVar3 = false;
    local_518 = 0;
    uVar12 = 0;
    local_524 = 0;
    pcVar15 = "smb";
    ppuVar17 = local_3c0;
    local_520 = "smb";
    do {
      uVar6 = (uint)uVar12;
      local_3fc = _getaddrinfo(acStack_178,ppuVar17[1],&local_3f0,&local_3f8);
      if (local_3fc != 0) {
        _gai_strerror(local_3fc);
        _syslog_DARWIN_EXTSN(3,"getaddrinfo: %s port %s: %s");
        goto LAB_100007784;
      }
      uVar1 = local_524;
      paVar4 = local_3f8;
      if (local_3f8 != (addrinfo *)0x0) {
        while (local_524 = uVar1, (int)uVar6 < 0x40) {
          uVar6 = _socket(paVar4->ai_family,paVar4->ai_socktype,paVar4->ai_protocol);
          if ((int)uVar6 < 0) {
            uVar8 = 3;
            pcVar11 = "socket: %m";
LAB_100007540:
            _syslog_DARWIN_EXTSN(uVar8,pcVar11);
          }
          else {
            iVar5 = (int)uVar12;
            local_278[iVar5] = uVar6;
            local_378[iVar5] = (int)lVar13;
            uVar12 = (ulong)(iVar5 + 1);
            iVar5 = _fcntl(uVar6,3);
            if (iVar5 < 0) {
              uVar8 = 3;
              pcVar11 = "fcntl: F_GETFL: %m";
              goto LAB_100007540;
            }
            iVar5 = _fcntl(uVar6,4);
            if (iVar5 < 0) {
              uVar8 = 3;
              pcVar11 = "fcntl: F_SETFL: %m";
              goto LAB_100007540;
            }
            iVar5 = _connect(uVar6,paVar4->ai_addr,paVar4->ai_addrlen);
            if (iVar5 < 0) {
              piVar10 = ___error();
              if (*piVar10 != 0x24) {
                uVar8 = 3;
                pcVar11 = "connect: F_SETFL: %m";
                goto LAB_100007540;
              }
              iVar5 = ___darwin_check_fd_set_overflow(uVar6,&local_480,0);
              if (iVar5 != 0) {
                *(uint *)((long)&local_480 + (ulong)(uVar6 >> 5) * 4) =
                     *(uint *)((long)&local_480 + (ulong)(uVar6 >> 5) * 4) |
                     1 << (ulong)(uVar6 & 0x1f);
              }
              *(uint *)(ppuVar17 + 2) = uVar6;
              local_524 = uVar6;
              if ((int)uVar6 <= (int)uVar1) {
                local_524 = uVar1;
              }
            }
            else {
              *(uint *)(ppuVar17 + 2) = uVar6;
              local_518 = local_518 + 1;
              iVar5 = _strcmp(local_520,"smb");
              if (iVar5 == 0) {
                *(uint *)(lVar9 + 8) = uVar6;
                local_514 = 0;
                iVar5 = _piston_smb2_negotiate_easy(lVar9,&local_514);
                if (iVar5 != 0) {
                  uVar8 = 6;
                  pcVar11 = "piston_smb2_negotiate_easy error: %d\n";
                  goto LAB_100007540;
                }
                bVar3 = true;
                local_520 = pcVar15;
              }
            }
          }
          if (paVar4->ai_next == (addrinfo *)0x0) break;
          uVar1 = local_524;
          paVar4 = paVar4->ai_next;
          uVar6 = (uint)uVar12;
        }
      }
      lVar13 = lVar13 + 1;
      _freeaddrinfo(local_3f8);
      ppuVar17 = local_3c0 + lVar13 * 3;
      pcVar15 = *ppuVar17;
    } while (pcVar15 != (char *)0x0);
    uVar6 = (uint)uVar12;
    if (local_524 != 0) {
      local_510.tv_sec = 0;
      local_510.tv_usec = 500000;
      if ((int)lVar13 != 0) {
        iVar5 = 0;
        do {
          uStack_4b8 = uStack_438;
          local_4c0 = local_440;
          uStack_4a8 = uStack_428;
          local_4b0 = uStack_430;
          uStack_498 = uStack_418;
          local_4a0 = local_420;
          uStack_488 = uStack_408;
          local_490 = uStack_410;
          uStack_4f8 = uStack_478;
          local_500 = local_480;
          uStack_4e8 = uStack_468;
          local_4f0 = uStack_470;
          uStack_4d8 = uStack_458;
          local_4e0 = local_460;
          uStack_4c8 = uStack_448;
          local_4d0 = uStack_450;
          iVar7 = _select(local_524 + 1,(fd_set *)0x0,(fd_set *)&local_500,(fd_set *)0x0,&local_510)
          ;
          if ((iVar7 != 0) && (0 < (int)uVar6)) {
            uVar16 = 0;
            do {
              uVar1 = local_278[uVar16];
              iVar7 = ___darwin_check_fd_set_overflow(uVar1,&local_500,0);
              if (iVar7 != 0) {
                uVar18 = (ulong)(long)(int)uVar1 >> 5;
                uVar2 = 1 << (ulong)(uVar1 & 0x1f);
                if ((*(uint *)((long)&local_500 + uVar18 * 4) & uVar2) != 0) {
                  local_400 = 4;
                  iVar7 = _getsockopt(uVar1,0xffff,0x1007,&local_3fc,&local_400);
                  if (iVar7 == 0) {
                    if (local_3fc == 0) {
                      if (local_378[uVar16] <= iVar5) {
                        local_518 = local_518 + 1;
                        pcVar15 = local_3c0[(long)local_378[uVar16] * 3];
                        iVar7 = _strcmp(pcVar15,"smb");
                        if (iVar7 != 0) {
                          _syslog_DARWIN_EXTSN(6,"%s:  protocol (%s)");
                          local_520 = pcVar15;
                          goto LAB_100007784;
                        }
                        if (!bVar3) {
                          _syslog_DARWIN_EXTSN(6,"%s: smb protocol selected index(%d)");
                          local_514 = 0;
                          *(uint *)(lVar9 + 8) = uVar1;
                          iVar7 = _piston_smb2_negotiate_easy(lVar9,&local_514);
                          local_520 = pcVar15;
                          if (iVar7 == 0) goto LAB_100007784;
                          _syslog_DARWIN_EXTSN(3,"piston_smb2_negotiate_easy error: %d\n");
                        }
                      }
                    }
                    else if ((local_3fc != 0x24) &&
                            (iVar7 = ___darwin_check_fd_set_overflow(uVar1,&local_480,0), iVar7 != 0
                            )) {
                      *(uint *)((long)&local_480 + uVar18 * 4) =
                           *(uint *)((long)&local_480 + uVar18 * 4) & (uVar2 ^ 0xffffffff);
                    }
                  }
                  else {
                    _syslog_DARWIN_EXTSN(3,"getsockopt: SO_ERROR: %m");
                  }
                }
              }
              uVar16 = uVar16 + 1;
            } while (uVar12 != uVar16);
          }
          iVar5 = iVar5 + 1;
        } while (iVar5 != (int)lVar13);
      }
    }
LAB_100007784:
    if (0 < (int)uVar6) {
      uVar12 = (ulong)uVar6;
      puVar14 = local_278;
      do {
        _close(*puVar14);
        uVar12 = uVar12 - 1;
        puVar14 = puVar14 + 1;
      } while (uVar12 != 0);
    }
    if (local_518 != 0) {
      uVar8 = _CFStringCreateWithCStringNoCopy
                        (0,local_520,0x8000100,*(undefined8 *)PTR__kCFAllocatorNull_100014608);
      goto LAB_100007324;
    }
  }
  uVar8 = 0;
LAB_100007324:
  if (*(long *)PTR____stack_chk_guard_1000145e0 != local_78) {
                    /* WARNING: Subroutine does not return */
    ___stack_chk_fail(uVar8);
  }
  return;
}



// ========================================
// MATCH: _NetFSGetMountInfoByFSID
// Address:  0x1000077fc
// ========================================

int _NetFSGetMountInfoByFSID(undefined8 param_1,void *param_2)

{
  uint uVar1;
  int iVar2;
  statfs *psVar3;
  int32_t *piVar4;
  ulong uVar5;
  
  uVar1 = _getfsstat((statfs *)0x0,0,2);
  if (0 < (int)uVar1) {
    psVar3 = (statfs *)_malloc_type_malloc(uVar1 * 0x878,0xb47c8f1d);
    if (psVar3 != (statfs *)0x0) {
      iVar2 = _getfsstat(psVar3,uVar1 * 0x878,2);
      if (0 < iVar2) {
        piVar4 = (psVar3->f_fsid).val + 1;
        uVar5 = (ulong)uVar1;
        do {
          if ((((fsid_t *)(piVar4 + -1))->val[0] == (int)param_1) &&
             (*piVar4 == (int)((ulong)param_1 >> 0x20))) {
            _memcpy(param_2,piVar4 + -0xd,0x878);
            iVar2 = 0;
            goto LAB_1000078c8;
          }
          piVar4 = piVar4 + 0x21e;
          uVar5 = uVar5 - 1;
        } while (uVar5 != 0);
        iVar2 = -1;
      }
LAB_1000078c8:
      _free(psVar3);
      return iVar2;
    }
  }
  return -1;
}



// ========================================
// MATCH: _NetFSGetURLApprovalState
// Address:  0x1000078e8
// ========================================

undefined4 _NetFSGetURLApprovalState(void)

{
  int iVar1;
  long lVar2;
  long lVar3;
  long lVar4;
  long lVar5;
  undefined4 uVar6;
  undefined8 uVar7;
  undefined8 uVar8;
  
  lVar2 = _NetFSCopyNormalizedURLString();
  if (lVar2 == 0) {
    uVar6 = 0;
  }
  else {
    uVar7 = *(undefined8 *)PTR__kCFPreferencesCurrentUser_100014630;
    uVar8 = *(undefined8 *)PTR__kCFPreferencesAnyHost_100014628;
    _CFPreferencesSynchronize(&cf_com_apple_netfs_urlapprovals,uVar7,uVar8);
    lVar3 = _CFPreferencesCopyValue(lVar2,&cf_com_apple_netfs_urlapprovals,uVar7,uVar8);
    if (lVar3 == 0) {
      uVar6 = 0;
    }
    else {
      lVar4 = _CFGetTypeID();
      lVar5 = _CFBooleanGetTypeID();
      if (lVar4 == lVar5) {
        iVar1 = _CFBooleanGetValue(lVar3);
        uVar6 = 1;
        if (iVar1 == 0) {
          uVar6 = 2;
        }
      }
      else {
        uVar6 = 0;
      }
      _CFRelease(lVar3);
    }
    _CFRelease(lVar2);
  }
  return uVar6;
}



// ========================================
// MATCH: _NetFSSetURLApprovalState
// Address:  0x1000079b8
// ========================================

void _NetFSSetURLApprovalState(undefined8 param_1,int param_2)

{
  code *pcVar1;
  long lVar2;
  undefined8 uVar3;
  undefined8 *puVar4;
  undefined8 uVar5;
  undefined8 uVar6;
  ulong unaff_x30;
  
  lVar2 = _NetFSCopyNormalizedURLString();
  if (lVar2 == 0) {
    return;
  }
  if (param_2 == 0) {
    uVar3 = 0;
  }
  else {
    puVar4 = (undefined8 *)PTR__kCFBooleanFalse_100014618;
    if ((param_2 != 2) && (puVar4 = (undefined8 *)PTR__kCFBooleanTrue_100014620, param_2 != 1))
    goto LAB_100007a64;
    uVar3 = *puVar4;
  }
  uVar5 = *(undefined8 *)PTR__kCFPreferencesCurrentUser_100014630;
  uVar6 = *(undefined8 *)PTR__kCFPreferencesAnyHost_100014628;
  _CFPreferencesSetValue(lVar2,uVar3,&cf_com_apple_netfs_urlapprovals,uVar5,uVar6);
  _CFPreferencesSynchronize(&cf_com_apple_netfs_urlapprovals,uVar5,uVar6);
LAB_100007a64:
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) == 0) {
    _CFRelease(lVar2);
    return;
  }
                    /* WARNING: Does not return */
  pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100007a84);
  (*pcVar1)();
}



// ========================================
// MATCH: _NetFSClearAllURLApprovals
// Address:  0x100007a88
// ========================================

void _NetFSClearAllURLApprovals(void)

{
  code *pcVar1;
  long lVar2;
  undefined8 uVar3;
  undefined8 uVar4;
  undefined8 uVar5;
  ulong unaff_x30;
  
  uVar4 = *(undefined8 *)PTR__kCFPreferencesCurrentUser_100014630;
  uVar5 = *(undefined8 *)PTR__kCFPreferencesAnyHost_100014628;
  _CFPreferencesSynchronize(&cf_com_apple_netfs_urlapprovals,uVar4,uVar5);
  lVar2 = _CFPreferencesCopyKeyList(&cf_com_apple_netfs_urlapprovals,uVar4,uVar5);
  if (lVar2 == 0) {
    return;
  }
  uVar3 = _CFArrayGetCount();
  _CFArrayApplyFunction(lVar2,0,uVar3,FUN_100007b54,0);
  _CFRelease(lVar2);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100007b40);
    (*pcVar1)();
  }
  _CFPreferencesSynchronize(&cf_com_apple_netfs_urlapprovals,uVar4,uVar5);
  return;
}



// ========================================
// MATCH: FUN_100007b54
// Address:  0x100007b54
// ========================================

void FUN_100007b54(undefined8 param_1)

{
  code *pcVar1;
  long lVar2;
  long lVar3;
  ulong unaff_x30;
  
  lVar2 = _CFGetTypeID();
  lVar3 = _CFStringGetTypeID();
  if (lVar2 != lVar3) {
    return;
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100007bbc);
    (*pcVar1)();
  }
  _CFPreferencesSetValue
            (param_1,0,&cf_com_apple_netfs_urlapprovals,
             *(undefined8 *)PTR__kCFPreferencesCurrentUser_100014630,
             *(undefined8 *)PTR__kCFPreferencesAnyHost_100014628);
  return;
}



// ========================================
// MATCH: FUN_100007bcc
// Address:  0x100007bcc
// ========================================

int FUN_100007bcc(char *param_1,long param_2)

{
  bool bVar1;
  long *plVar2;
  uint uVar3;
  int iVar4;
  uid_t uVar5;
  long lVar6;
  long lVar7;
  long lVar8;
  void *pvVar9;
  void *pvVar10;
  byte *pbVar11;
  size_t sVar12;
  ulong uVar13;
  long lVar14;
  long lVar15;
  char *pcVar16;
  int *piVar17;
  long *plVar18;
  undefined8 uVar19;
  ulong uVar20;
  uint uVar21;
  ulong uVar22;
  stat local_110;
  long local_78;
  long local_70 [2];
  
  local_110.st_gen = 0;
  local_110.st_lspare = 0;
  local_110.st_blksize = 0;
  local_110.st_flags = 0;
  local_110.st_qspare[1] = 0;
  local_110.st_qspare[0] = 0;
  local_110.st_birthtimespec.tv_nsec = 0;
  local_110.st_birthtimespec.tv_sec = 0;
  local_110.st_blocks = 0;
  local_110.st_size = 0;
  local_110.st_mtimespec.tv_nsec = 0;
  local_110.st_mtimespec.tv_sec = 0;
  local_110.st_ctimespec.tv_nsec = 0;
  local_110.st_ctimespec.tv_sec = 0;
  local_110.st_rdev = 0;
  local_110._28_4_ = 0;
  local_110.st_uid = 0;
  local_110.st_gid = 0;
  local_110.st_atimespec.tv_nsec = 0;
  local_110.st_atimespec.tv_sec = 0;
  plVar2 = (long *)(param_2 + 0x18);
  local_110.st_ino = 0;
  local_110.st_dev = 0;
  local_110.st_mode = 0;
  local_110.st_nlink = 0;
  plVar18 = plVar2;
  while (plVar18 = (long *)*plVar18, plVar18 != (long *)0x0) {
    iVar4 = _strcmp((char *)plVar18[1],param_1);
    if (iVar4 == 0) {
      return 0;
    }
  }
  uVar5 = _getuid();
  if (((uVar5 == 0) || (uVar5 = _geteuid(), uVar5 == 0)) || (iVar4 = _issetugid(), iVar4 != 0)) {
    iVar4 = FUN_100008128(param_1,param_1,1);
    if (iVar4 == 0) {
      return 0x16;
    }
  }
  else {
    iVar4 = _lstat(param_1,&local_110);
    if (iVar4 != 0) {
      return 0x16;
    }
    if ((local_110.st_mode & 0xf000) != 0x4000) {
      return 0x16;
    }
  }
  uVar19 = *(undefined8 *)PTR__kCFAllocatorDefault_100014600;
  lVar6 = _CFStringCreateWithCString(uVar19,param_1,0x8000100);
  if (lVar6 == 0) {
    return 0x16;
  }
  lVar7 = _CFURLCreateWithFileSystemPath(uVar19,lVar6,0,0);
  _CFRelease(lVar6);
  if (lVar7 == 0) {
    return 0x16;
  }
  iVar4 = _strncmp(s__Library_Filesystems_NetFSPlugin_100018b90,param_1,0x21);
  if (iVar4 == 0) {
    local_78 = 0;
    local_70[0] = 0;
    iVar4 = _SecStaticCodeCreateWithPath(lVar7,0,local_70);
    if (iVar4 == 0 && local_70[0] != 0) {
      iVar4 = _SecRequirementCreateWithString
                        (&
                         cf_anchorapplegenericandcertificate1_field_1_2_840_113635_100_6_2_6_andcertificateleaf_field_1_2_840_113635_100_6_1_13_andcertificateleaf_field_1_2_840_113635_100_6_1_18_
                         ,0,&local_78);
      if ((iVar4 == 0) && (local_78 != 0)) {
        iVar4 = _SecStaticCodeCheckValidityWithErrors(local_70[0],0x19,local_78,0);
        if (iVar4 == 0) {
          iVar4 = 0;
        }
        else {
          _syslog_DARWIN_EXTSN(3,"SecStaticCodeCheckValidityWithErrors failed with error %d");
          iVar4 = 1;
        }
      }
      else {
        _syslog_DARWIN_EXTSN(3,"SecRequirementCreateWithString failed with error %d");
      }
    }
    else {
      _syslog_DARWIN_EXTSN(3,"SecStaticCodeCreateWithPath failed with error %d");
    }
    if (local_70[0] != 0) {
      _CFRelease();
    }
    if (local_78 != 0) {
      _CFRelease();
    }
    if (iVar4 != 0) {
      iVar4 = 0x16;
      goto LAB_1000080d4;
    }
  }
  lVar6 = _CFPlugInCreate(0,lVar7);
  _CFRelease(lVar7);
  if (lVar6 == 0) {
    return 0x16;
  }
  _CFPlugInGetBundle(lVar6);
  lVar8 = _CFBundleGetInfoDictionary();
  lVar7 = lVar6;
  if (lVar8 == 0) {
    pcVar16 = "Can\'t get info dictionary for plugin %s";
  }
  else {
    pvVar9 = (void *)FUN_100008440(lVar8,&cf_NetFSFsType,"NetFSFsType",param_1);
    if (pvVar9 != (void *)0x0) {
      pvVar10 = (void *)FUN_100008440(lVar8,&cf_NetFSMountFromPrefix,"NetFSMountFromPrefix",param_1)
      ;
      pbVar11 = (byte *)FUN_100008440(lVar8,&cf_NetFSMediaType,"NetFSMediaType",param_1);
      if (pbVar11 == (byte *)0x0) {
        pcVar16 = "Plugin %s has no NetFSMediaType property";
LAB_100008068:
        _syslog_DARWIN_EXTSN(3,pcVar16);
LAB_100008090:
        iVar4 = 0x16;
      }
      else {
        sVar12 = _strlen((char *)pbVar11);
        if (sVar12 != 4) {
          _syslog_DARWIN_EXTSN(3,"NetFSMediaType for plugin %s isn\'t 4 characters long");
          _free(pbVar11);
          goto LAB_100008090;
        }
        uVar3 = (int)(char)pbVar11[1] << 0x10 | (uint)*pbVar11 << 0x18 | (int)(char)pbVar11[2] << 8
                | (int)(char)pbVar11[3];
        _free(pbVar11);
        if (uVar3 == 0) goto LAB_100008090;
        lVar8 = _CFDictionaryGetValue(lVar8,&cf_CFBundleURLTypes);
        if (lVar8 == 0) {
          pcVar16 = "Plugin %s has no CFBundleURLTypes property";
          goto LAB_100008068;
        }
        uVar13 = _CFArrayGetCount();
        if ((long)uVar13 < 1) {
LAB_1000080e0:
          pcVar16 = "Plugin %s has no URL schemes that it supports";
          goto LAB_100008068;
        }
        uVar22 = 0;
        do {
          lVar14 = _CFArrayGetValueAtIndex(lVar8,uVar13 - 1);
          if (((lVar14 != 0) &&
              (lVar14 = _CFDictionaryGetValue(lVar14,&cf_CFBundleURLSchemes), lVar14 != 0)) &&
             (lVar15 = _CFArrayGetCount(), 0 < lVar15)) {
            uVar20 = lVar15 + 1;
            do {
              lVar15 = _CFArrayGetValueAtIndex(lVar14,uVar20 - 2);
              uVar21 = (uint)uVar22;
              if (lVar15 != 0) {
                uVar21 = uVar21 + 1;
              }
              uVar22 = (ulong)uVar21;
              uVar20 = uVar20 - 1;
            } while (1 < uVar20);
          }
          bVar1 = 1 < uVar13;
          uVar13 = uVar13 - 1;
        } while (bVar1);
        if ((int)uVar22 == 0) goto LAB_1000080e0;
        plVar18 = (long *)_malloc_type_malloc(uVar22 * 8 + 0x88,0x10b0040b5096cf7);
        if (plVar18 != (long *)0x0) {
          pcVar16 = _strdup(param_1);
          plVar18[1] = (long)pcVar16;
          _CFRetain(lVar6);
          plVar18[2] = lVar6;
          iVar4 = _pthread_mutex_init((pthread_mutex_t *)(plVar18 + 3),(pthread_mutexattr_t *)0x0);
          if (iVar4 != 0) {
                    /* WARNING: Subroutine does not return */
            FUN_10000c8ac();
          }
          plVar18[0xb] = 0;
          plVar18[0xc] = 0;
          plVar18[0xd] = 0;
          plVar18[0xe] = (long)pvVar9;
          plVar18[0xf] = (long)pvVar10;
          *(uint *)(plVar18 + 0x10) = uVar3;
          *(int *)((long)plVar18 + 0x84) = (int)uVar22;
          lVar6 = _CFArrayGetCount(lVar8);
          if (0 < lVar6) {
            uVar13 = 0;
            do {
              lVar14 = _CFArrayGetValueAtIndex(lVar8,lVar6 + -1);
              if (((lVar14 != 0) &&
                  (lVar14 = _CFDictionaryGetValue(lVar14,&cf_CFBundleURLSchemes), lVar14 != 0)) &&
                 (lVar15 = _CFArrayGetCount(), 0 < lVar15)) {
                uVar22 = lVar15 + 1;
                do {
                  lVar15 = _CFArrayGetValueAtIndex(lVar14,uVar22 - 2);
                  if (lVar15 != 0) {
                    _CFRetain();
                    plVar18[uVar13 + 0x11] = lVar15;
                    uVar13 = (ulong)((int)uVar13 + 1);
                  }
                  uVar22 = uVar22 - 1;
                } while (1 < uVar22);
              }
              bVar1 = 1 < lVar6;
              lVar6 = lVar6 + -1;
            } while (bVar1);
          }
          iVar4 = 0;
          *plVar18 = *plVar2;
          *plVar2 = (long)plVar18;
          goto LAB_1000080d4;
        }
        piVar17 = ___error();
        iVar4 = *piVar17;
        _syslog_DARWIN_EXTSN(3,"Can\'t allocate entry for plugin %s");
      }
      if (pvVar10 != (void *)0x0) {
        _free(pvVar10);
      }
      _free(pvVar9);
      goto LAB_1000080d4;
    }
    pcVar16 = "Plugin %s has no NetFSFsType property";
  }
  _syslog_DARWIN_EXTSN(3,pcVar16);
  iVar4 = 0x16;
LAB_1000080d4:
  _CFRelease(lVar7);
  return iVar4;
}



// ========================================
// MATCH: FUN_100008128
// Address:  0x100008128
// ========================================

void FUN_100008128(char *param_1,char *param_2,int param_3)

{
  ushort uVar1;
  int iVar2;
  int *piVar3;
  long lVar4;
  size_t sVar5;
  undefined8 uVar6;
  ulong uVar7;
  char *pcVar8;
  long local_918;
  stat local_910;
  undefined8 local_880;
  undefined8 uStack_878;
  undefined8 uStack_870;
  undefined8 uStack_868;
  undefined8 local_860;
  undefined8 uStack_858;
  undefined8 uStack_850;
  undefined8 uStack_848;
  undefined8 local_840;
  undefined8 uStack_838;
  undefined8 uStack_830;
  undefined8 uStack_828;
  undefined8 local_820;
  undefined8 uStack_818;
  undefined8 uStack_810;
  undefined8 uStack_808;
  undefined8 local_800;
  undefined8 uStack_7f8;
  undefined8 uStack_7f0;
  undefined8 uStack_7e8;
  undefined8 local_7e0;
  undefined8 uStack_7d8;
  undefined8 uStack_7d0;
  undefined8 uStack_7c8;
  undefined8 local_7c0;
  undefined8 uStack_7b8;
  undefined8 uStack_7b0;
  undefined8 uStack_7a8;
  undefined8 local_7a0;
  undefined8 uStack_798;
  undefined8 uStack_790;
  undefined8 uStack_788;
  undefined8 local_780;
  undefined8 uStack_778;
  undefined8 uStack_770;
  undefined8 uStack_768;
  undefined8 local_760;
  undefined8 uStack_758;
  undefined8 uStack_750;
  undefined8 uStack_748;
  undefined8 local_740;
  undefined8 uStack_738;
  undefined8 uStack_730;
  undefined8 uStack_728;
  undefined8 local_720;
  undefined8 uStack_718;
  undefined8 uStack_710;
  undefined8 uStack_708;
  undefined8 local_700;
  undefined8 uStack_6f8;
  undefined8 uStack_6f0;
  undefined8 uStack_6e8;
  undefined8 local_6e0;
  undefined8 uStack_6d8;
  undefined8 uStack_6d0;
  undefined8 uStack_6c8;
  undefined8 local_6c0;
  undefined8 uStack_6b8;
  undefined8 uStack_6b0;
  undefined8 uStack_6a8;
  undefined8 local_6a0;
  undefined8 uStack_698;
  undefined8 uStack_690;
  undefined8 uStack_688;
  char acStack_459 [1025];
  long local_58;
  
  local_58 = *(long *)PTR____stack_chk_guard_1000145e0;
  local_910.st_blocks = 0;
  local_910.st_size = 0;
  local_910.st_gen = 0;
  local_910.st_lspare = 0;
  local_910.st_blksize = 0;
  local_910.st_flags = 0;
  local_910.st_ctimespec.tv_nsec = 0;
  local_910.st_ctimespec.tv_sec = 0;
  local_910.st_birthtimespec.tv_nsec = 0;
  local_910.st_birthtimespec.tv_sec = 0;
  local_910.st_atimespec.tv_nsec = 0;
  local_910.st_atimespec.tv_sec = 0;
  local_910.st_mtimespec.tv_nsec = 0;
  local_910.st_mtimespec.tv_sec = 0;
  local_910.st_ino = 0;
  local_910.st_dev = 0;
  local_910.st_mode = 0;
  local_910.st_nlink = 0;
  local_910.st_rdev = 0;
  local_910._28_4_ = 0;
  local_910.st_uid = 0;
  local_910.st_gid = 0;
  uStack_698 = 0;
  local_6a0 = 0;
  uStack_688 = 0;
  uStack_690 = 0;
  uStack_6b8 = 0;
  local_6c0 = 0;
  uStack_6a8 = 0;
  uStack_6b0 = 0;
  uStack_6d8 = 0;
  local_6e0 = 0;
  uStack_6c8 = 0;
  uStack_6d0 = 0;
  uStack_6f8 = 0;
  local_700 = 0;
  uStack_6e8 = 0;
  uStack_6f0 = 0;
  uStack_718 = 0;
  local_720 = 0;
  uStack_708 = 0;
  uStack_710 = 0;
  uStack_738 = 0;
  local_740 = 0;
  uStack_728 = 0;
  uStack_730 = 0;
  uStack_758 = 0;
  local_760 = 0;
  uStack_748 = 0;
  uStack_750 = 0;
  uStack_778 = 0;
  local_780 = 0;
  uStack_768 = 0;
  uStack_770 = 0;
  uStack_798 = 0;
  local_7a0 = 0;
  uStack_788 = 0;
  uStack_790 = 0;
  uStack_7b8 = 0;
  local_7c0 = 0;
  uStack_7a8 = 0;
  uStack_7b0 = 0;
  uStack_7d8 = 0;
  local_7e0 = 0;
  uStack_7c8 = 0;
  uStack_7d0 = 0;
  uStack_7f8 = 0;
  local_800 = 0;
  uStack_7e8 = 0;
  uStack_7f0 = 0;
  uStack_818 = 0;
  local_820 = 0;
  uStack_808 = 0;
  uStack_810 = 0;
  uStack_838 = 0;
  local_840 = 0;
  uStack_828 = 0;
  uStack_830 = 0;
  uStack_858 = 0;
  local_860 = 0;
  uStack_848 = 0;
  uStack_850 = 0;
  uStack_878 = 0;
  local_880 = 0;
  uStack_868 = 0;
  uStack_870 = 0;
  local_910.st_qspare[1] = 0;
  local_910.st_qspare[0] = 0;
  local_918 = 0;
  iVar2 = _lstat(param_2,&local_910);
  if (iVar2 == 0) {
    uVar1 = local_910.st_mode & 0xf000;
    if (uVar1 == 0xa000) {
      if (param_3 != 0) goto LAB_1000082a8;
      lVar4 = _realpath_DARWIN_EXTSN(param_2,acStack_459);
      if (lVar4 == 0) {
        pcVar8 = "Target of symbolic link %s in plugin %s cannot be resolved";
      }
      else {
        sVar5 = _strlen(param_1);
        iVar2 = _strncmp(param_1,acStack_459,sVar5);
        if (iVar2 == 0) {
LAB_100008434:
          uVar6 = 1;
          goto LAB_1000082ac;
        }
        pcVar8 = "Symbolic link %s in plugin %s points outside the plugin";
      }
    }
    else if (local_910.st_uid == 0) {
      if (local_910.st_gid == 0) {
        if ((local_910._0_8_ & 0x1200000000) == 0) {
          if (uVar1 == 0x4000) {
            lVar4 = _opendir(param_2);
            if (lVar4 == 0) {
              piVar3 = ___error();
              _strerror(*piVar3);
              pcVar8 = "Can\'t open directory %s in plugin %s: %s";
            }
            else {
              iVar2 = _readdir_r(lVar4,&local_880,&local_918);
              if (iVar2 == 0) {
                do {
                  if (local_918 == 0) {
                    _closedir(lVar4);
                    goto LAB_100008434;
                  }
                  if ((uStack_870._5_2_ != 0x2e) &&
                     (uStack_870._5_2_ != 0x2e2e || uStack_870._7_1_ != '\0')) {
                    uVar7 = ___strlcpy_chk(acStack_459,param_2,0x401,0x401);
                    if ((0x400 < uVar7) ||
                       ((uVar7 = ___strlcat_chk(acStack_459,"/",0x401,0x401), 0x400 < uVar7 ||
                        (uVar7 = ___strlcat_chk(acStack_459,(long)&uStack_870 + 5,0x401,0x401),
                        0x400 < uVar7)))) {
                      pcVar8 = "Item %s in directory %s in plugin %s has a path that\'s too deep";
                      goto LAB_1000082a0;
                    }
                    uVar6 = FUN_100008128(param_1,acStack_459,0);
                    if ((int)uVar6 == 0) goto LAB_1000082ac;
                  }
                  iVar2 = _readdir_r(lVar4,&local_880,&local_918);
                } while (iVar2 == 0);
              }
              _strerror(iVar2);
              pcVar8 = "Error reading directory %s in plugin %s: %s";
            }
          }
          else {
            if (param_3 != 0) goto LAB_1000082a8;
            if (uVar1 == 0x8000) goto LAB_100008434;
            pcVar8 = 
            "Item %s in plugin %s is neither a plain file, a directory, nor a symbolic link";
          }
        }
        else {
          pcVar8 = "Item %s in plugin %s is writable by somebody other than root";
        }
      }
      else {
        pcVar8 = "Item %s in plugin %s is not owned by group wheel";
      }
    }
    else {
      pcVar8 = "Item %s in plugin %s is not owned by root";
    }
LAB_1000082a0:
    _syslog_DARWIN_EXTSN(3,pcVar8);
  }
  else if (param_3 == 0) {
    piVar3 = ___error();
    _strerror(*piVar3);
    pcVar8 = "Can\'t lstat %s in plugin %s: %s";
    goto LAB_1000082a0;
  }
LAB_1000082a8:
  uVar6 = 0;
LAB_1000082ac:
  if (*(long *)PTR____stack_chk_guard_1000145e0 != local_58) {
                    /* WARNING: Subroutine does not return */
    ___stack_chk_fail(uVar6);
  }
  return;
}



// ========================================
// MATCH: FUN_100008440
// Address:  0x100008440
// ========================================

long FUN_100008440(void)

{
  long lVar1;
  long lVar2;
  
  lVar1 = _CFDictionaryGetValue();
  lVar2 = 0;
  if ((lVar1 != 0) && (lVar2 = _NetFSCFStringtoCString(), lVar2 == 0)) {
    _syslog_DARWIN_EXTSN(3,"Can\'t convert property %s for URLMount plugin %s to C string");
    lVar2 = 0;
  }
  return lVar2;
}



// ========================================
// MATCH: _NetFSCopyNormalizedURLString
// Address:  0x1000087a8
// ========================================

undefined8 _NetFSCopyNormalizedURLString(undefined8 param_1)

{
  long lVar1;
  long lVar2;
  undefined8 uVar3;
  undefined8 uVar4;
  undefined1 auVar5 [16];
  undefined1 auVar6 [16];
  
  auVar5 = _objc_autoreleasePoolPush();
  FUN_10000e300(PTR__OBJC_CLASS___NSURLComponents_1000145a0,auVar5._8_8_,param_1,1);
  lVar1 = _objc_retainAutoreleasedReturnValue();
  lVar2 = _objc_alloc_init(PTR__OBJC_CLASS___NSURLComponents_1000145a0);
  if (lVar1 == 0 || lVar2 == 0) {
    uVar4 = 0;
  }
  else {
    FUN_10000e580(lVar1);
    auVar6 = _objc_retainAutoreleasedReturnValue();
    FUN_10000e6e0(lVar2,auVar6._8_8_,auVar6._0_8_);
    _objc_release(auVar6._0_8_);
    FUN_10000e3c0(lVar1);
    auVar6 = _objc_retainAutoreleasedReturnValue();
    FUN_10000e620(lVar2,auVar6._8_8_,auVar6._0_8_);
    _objc_release(auVar6._0_8_);
    FUN_10000e500(lVar1);
    auVar6 = _objc_retainAutoreleasedReturnValue();
    FUN_10000e6a0(lVar2,auVar6._8_8_,auVar6._0_8_);
    _objc_release(auVar6._0_8_);
    FUN_10000e4c0(lVar1);
    auVar6 = _objc_retainAutoreleasedReturnValue();
    FUN_10000e680(lVar2,auVar6._8_8_,auVar6._0_8_);
    _objc_release(auVar6._0_8_);
    FUN_10000e220(lVar2);
    uVar3 = _objc_retainAutoreleasedReturnValue();
    FUN_10000e2a0();
    uVar4 = _objc_retainAutoreleasedReturnValue();
    _objc_release(uVar3);
  }
  _objc_release(lVar2);
  _objc_release(lVar1);
  _objc_autoreleasePoolPop(auVar5._0_8_);
  return uVar4;
}



// ========================================
// MATCH: _netfs_startUpXPCLibrary
// Address:  0x100008908
// ========================================

undefined8 _netfs_startUpXPCLibrary(long param_1,long *param_2)

{
  long lVar1;
  undefined8 uVar2;
  undefined8 uVar3;
  undefined8 uVar4;
  long lVar5;
  undefined1 auVar6 [16];
  undefined *local_138;
  undefined8 local_130;
  code *local_128;
  undefined *puStack_120;
  undefined8 *local_118;
  undefined8 *puStack_110;
  undefined *local_108;
  undefined8 local_100;
  code *local_f8;
  undefined *puStack_f0;
  undefined8 *local_e8;
  undefined8 local_e0;
  undefined8 *local_d8;
  undefined8 local_d0;
  code *local_c8;
  code *local_c0;
  undefined8 local_b8;
  undefined8 local_b0;
  undefined8 *local_a8;
  undefined8 local_a0;
  code *local_98;
  code *local_90;
  undefined8 local_88;
  undefined8 local_80;
  undefined8 *local_78;
  undefined8 local_70;
  code *local_68;
  code *local_60;
  undefined8 local_58;
  
  uVar3 = 0;
  local_78 = &local_80;
  local_80 = 0;
  local_70 = DAT_10000eaa0;
  local_68 = FUN_100008c88;
  local_60 = FUN_100008c98;
  local_58 = 0;
  local_a8 = &local_b0;
  local_b0 = 0;
  local_a0 = DAT_10000eaa0;
  local_98 = FUN_100008c88;
  local_90 = FUN_100008c98;
  local_88 = 0;
  local_d8 = &local_e0;
  local_e0 = 0;
  local_d0 = DAT_10000eaa0;
  local_c8 = FUN_100008c88;
  local_c0 = FUN_100008c98;
  local_b8 = 0;
  uVar4 = 0x16;
  if (param_1 == 0) {
    uVar2 = 0;
  }
  else {
    uVar2 = 0;
    if (param_2 != (long *)0x0) {
      FUN_10000e360(PTR__OBJC_CLASS___NSMutableDictionary_1000145f8);
      auVar6 = _objc_retainAutoreleasedReturnValue();
      uVar2 = auVar6._0_8_;
      FUN_10000e720(PTR__OBJC_CLASS___NSString_100014598,auVar6._8_8_,&cf__s);
      auVar6 = _objc_retainAutoreleasedReturnValue();
      FUN_10000e660(uVar2,auVar6._8_8_,auVar6._0_8_,&cf_path);
      _objc_release(auVar6._0_8_);
      _pthread_mutex_lock((pthread_mutex_t *)&DAT_100018cb8);
      if (DAT_100018d60 == 0) {
        auVar6 = _objc_alloc(PTR__OBJC_CLASS___NSXPCConnection_1000145b8);
        auVar6 = FUN_10000e420(auVar6._0_8_,auVar6._8_8_,
                               &cf_com_apple_filesystems_netfs_PlugInLibraryService);
        lVar1 = auVar6._0_8_;
        FUN_10000e480(PTR__OBJC_CLASS___NSXPCInterface_1000145c0,auVar6._8_8_,
                      PTR_PlugInLibraryServiceProtocol_100014cc0);
        auVar6 = _objc_retainAutoreleasedReturnValue();
        FUN_10000e6c0(lVar1,auVar6._8_8_,auVar6._0_8_);
        _objc_release(auVar6._0_8_);
        FUN_10000e560(lVar1);
        lVar5 = DAT_100018d60;
        DAT_100018d60 = lVar1;
        _objc_release(lVar5);
      }
      _pthread_mutex_unlock((pthread_mutex_t *)&DAT_100018cb8);
      uVar4 = DAT_10000eaa8;
      local_108 = PTR___NSConcreteStackBlock_1000145d8;
      local_100 = DAT_10000eaa8;
      local_f8 = FUN_100008ca0;
      puStack_f0 = &DAT_1000146e0;
      local_e8 = &local_80;
      FUN_10000e740(DAT_100018d60);
      auVar6 = _objc_retainAutoreleasedReturnValue();
      uVar3 = auVar6._0_8_;
      local_138 = PTR___NSConcreteStackBlock_1000145d8;
      local_130 = uVar4;
      local_128 = FUN_100008d08;
      puStack_120 = &DAT_100014710;
      local_118 = &local_b0;
      puStack_110 = &local_e0;
      FUN_10000e700(uVar3,auVar6._8_8_,uVar2,&local_138);
      if (local_78[5] == 0) {
        if (local_a8[5] == 0) {
          lVar5 = local_d8[5];
          if (lVar5 == 0) {
            _syslog_DARWIN_EXTSN(7,"supportedSchemes == nil");
            uVar4 = 0;
          }
          else {
            _objc_retain(lVar5);
            uVar4 = 0;
            *param_2 = lVar5;
          }
        }
        else {
          uVar4 = FUN_10000e2e0();
        }
      }
      else {
        uVar4 = 0x39;
      }
    }
  }
  __Block_object_dispose(&local_e0,8);
  _objc_release(local_b8);
  __Block_object_dispose(&local_b0,8);
  _objc_release(local_88);
  __Block_object_dispose(&local_80,8);
  _objc_release(local_58);
  _objc_release(uVar2);
  _objc_release(uVar3);
  return uVar4;
}



// ========================================
// MATCH: FUN_100008cec
// Address:  0x100008cec
// ========================================

void FUN_100008cec(long param_1,long param_2)

{
  __Block_object_assign((void *)(param_1 + 0x20),*(void **)(param_2 + 0x20),8);
  return;
}



// ========================================
// MATCH: FUN_100008da4
// Address:  0x100008da4
// ========================================

void FUN_100008da4(long param_1,long param_2)

{
  code *pcVar1;
  ulong unaff_x30;
  
  __Block_object_assign((void *)(param_1 + 0x20),*(void **)(param_2 + 0x20),8);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100008df0);
    (*pcVar1)();
  }
  __Block_object_assign((void *)(param_1 + 0x28),*(void **)(param_2 + 0x28),8);
  return;
}



// ========================================
// MATCH: _netfs_getLibraryEntryOverXPC
// Address:  0x100008e38
// ========================================

undefined8 _netfs_getLibraryEntryOverXPC(long param_1,long *param_2)

{
  uint uVar1;
  undefined4 uVar2;
  long lVar3;
  char *pcVar4;
  long lVar5;
  undefined8 extraout_x1;
  undefined8 extraout_x1_00;
  undefined8 extraout_x1_01;
  undefined8 extraout_x1_02;
  undefined8 extraout_x1_03;
  undefined8 uVar6;
  undefined8 uVar7;
  undefined8 uVar8;
  long lVar9;
  long lVar10;
  long lVar11;
  undefined1 auVar12 [16];
  undefined8 local_230;
  long lStack_228;
  long *local_220;
  undefined8 uStack_218;
  undefined8 local_210;
  undefined8 uStack_208;
  undefined8 uStack_200;
  undefined8 uStack_1f8;
  undefined *local_1e8;
  undefined8 local_1e0;
  code *local_1d8;
  undefined *puStack_1d0;
  undefined8 *local_1c8;
  undefined8 *puStack_1c0;
  undefined *local_1b8;
  undefined8 local_1b0;
  code *local_1a8;
  undefined *puStack_1a0;
  undefined8 *local_198;
  undefined8 local_190;
  undefined8 *local_188;
  undefined8 local_180;
  code *local_178;
  code *local_170;
  undefined8 local_168;
  undefined8 local_160;
  undefined8 *local_158;
  undefined8 local_150;
  code *local_148;
  code *local_140;
  undefined8 local_138;
  undefined8 local_130;
  undefined8 *puStack_128;
  undefined8 local_120;
  code *local_118;
  code *local_110;
  undefined8 local_108;
  undefined1 auStack_100 [128];
  long local_80;
  
  local_80 = *(long *)PTR____stack_chk_guard_1000145e0;
  puStack_128 = &local_130;
  local_130 = 0;
  local_120 = DAT_10000eaa0;
  local_118 = FUN_100008c88;
  local_110 = FUN_100008c98;
  local_108 = 0;
  local_158 = &local_160;
  local_160 = 0;
  local_150 = DAT_10000eaa0;
  local_148 = FUN_100008c88;
  local_140 = FUN_100008c98;
  local_138 = 0;
  local_188 = &local_190;
  local_190 = 0;
  local_180 = DAT_10000eaa0;
  local_178 = FUN_100008c88;
  local_170 = FUN_100008c98;
  local_168 = 0;
  _pthread_mutex_lock((pthread_mutex_t *)&DAT_100018cb8);
  if (((param_1 == 0) || (param_2 == (long *)0x0)) || (DAT_100018d60 == 0)) {
    _pthread_mutex_unlock((pthread_mutex_t *)&DAT_100018cb8);
    uVar6 = 0;
    uVar7 = 0x16;
  }
  else {
    _pthread_mutex_unlock((pthread_mutex_t *)&DAT_100018cb8);
    uVar7 = DAT_10000eaa8;
    local_1b8 = PTR___NSConcreteStackBlock_1000145d8;
    local_1b0 = DAT_10000eaa8;
    local_1a8 = FUN_100009318;
    puStack_1a0 = &DAT_1000146e0;
    local_198 = &local_130;
    FUN_10000e740(DAT_100018d60);
    auVar12 = _objc_retainAutoreleasedReturnValue();
    uVar6 = auVar12._0_8_;
    local_1e8 = PTR___NSConcreteStackBlock_1000145d8;
    local_1e0 = uVar7;
    local_1d8 = FUN_100009364;
    puStack_1d0 = &DAT_100014740;
    local_1c8 = &local_160;
    puStack_1c0 = &local_190;
    FUN_10000e3a0(uVar6,auVar12._8_8_,param_1,&local_1e8);
    if (local_158[5] == 0) {
      FUN_10000e4a0(local_188[5],extraout_x1,&cf_nschemes);
      uVar7 = _objc_retainAutoreleasedReturnValue();
      uVar1 = FUN_10000e460();
      _objc_release(uVar7);
      auVar12 = _malloc_type_malloc((ulong)uVar1 * 8 + 0x88,0x10b0040b5096cf7);
      lVar3 = auVar12._0_8_;
      if (lVar3 != 0) {
        FUN_10000e4a0(local_188[5],auVar12._8_8_,&cf_plugin_path);
        uVar7 = _objc_retainAutoreleasedReturnValue();
        _objc_retainAutorelease();
        pcVar4 = (char *)FUN_10000e240(uVar7);
        pcVar4 = _strdup(pcVar4);
        *(char **)(lVar3 + 8) = pcVar4;
        _objc_release(uVar7);
        *(undefined8 *)(lVar3 + 0x10) = 0;
        _pthread_mutex_init((pthread_mutex_t *)(lVar3 + 0x18),(pthread_mutexattr_t *)0x0);
        *(undefined8 *)(lVar3 + 0x58) = 0;
        *(undefined8 *)(lVar3 + 0x60) = 0;
        *(undefined8 *)(lVar3 + 0x68) = 0;
        FUN_10000e4a0(local_188[5]);
        uVar7 = _objc_retainAutoreleasedReturnValue();
        _objc_retainAutorelease();
        pcVar4 = (char *)FUN_10000e240(uVar7);
        pcVar4 = _strdup(pcVar4);
        *(char **)(lVar3 + 0x70) = pcVar4;
        _objc_release(uVar7);
        FUN_10000e4a0(local_188[5],extraout_x1_00,&cf_prefix);
        uVar7 = _objc_retainAutoreleasedReturnValue();
        _objc_retainAutorelease();
        pcVar4 = (char *)FUN_10000e240(uVar7);
        pcVar4 = _strdup(pcVar4);
        *(char **)(lVar3 + 0x78) = pcVar4;
        _objc_release(uVar7);
        FUN_10000e4a0(local_188[5],extraout_x1_01,&cf_media_type);
        uVar7 = _objc_retainAutoreleasedReturnValue();
        uVar2 = FUN_10000e460();
        *(undefined4 *)(lVar3 + 0x80) = uVar2;
        _objc_release(uVar7);
        *(uint *)(lVar3 + 0x84) = uVar1;
        uStack_208 = 0;
        local_210 = 0;
        uStack_1f8 = 0;
        uStack_200 = 0;
        lStack_228 = 0;
        local_230 = 0;
        uStack_218 = 0;
        local_220 = (long *)0x0;
        FUN_10000e4a0(local_188[5],extraout_x1_02,&cf_schemes);
        auVar12 = _objc_retainAutoreleasedReturnValue();
        uVar7 = auVar12._0_8_;
        lVar5 = FUN_10000e340(uVar7,auVar12._8_8_,&local_230,auStack_100,0x10);
        if (lVar5 != 0) {
          lVar9 = 0;
          lVar10 = *local_220;
          do {
            lVar11 = 0;
            lVar9 = (long)(int)lVar9;
            do {
              if (*local_220 != lVar10) {
                _objc_enumerationMutation(uVar7);
              }
              uVar8 = *(undefined8 *)(lStack_228 + lVar11 * 8);
              _objc_retain(uVar8);
              *(undefined8 *)(lVar3 + 0x88 + lVar9 * 8) = uVar8;
              lVar9 = lVar9 + 1;
              lVar11 = lVar11 + 1;
            } while (lVar5 != lVar11);
            lVar5 = FUN_10000e340(uVar7,extraout_x1_03,&local_230,auStack_100,0x10);
          } while (lVar5 != 0);
        }
        _objc_release(uVar7);
        uVar7 = 0;
        *param_2 = lVar3;
        goto LAB_100009028;
      }
    }
    uVar7 = 0;
  }
LAB_100009028:
  __Block_object_dispose(&local_190,8);
  _objc_release(local_168);
  __Block_object_dispose(&local_160,8);
  _objc_release(local_138);
  __Block_object_dispose(&local_130,8);
  _objc_release(local_108);
  _objc_release(uVar6);
  if (*(long *)PTR____stack_chk_guard_1000145e0 == local_80) {
    return uVar7;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ========================================
// MATCH: _netfs_setXPCPlugInState
// Address:  0x100009400
// ========================================

undefined8 _netfs_setXPCPlugInState(long param_1)

{
  code *pcVar1;
  undefined8 uVar2;
  ulong unaff_x30;
  
  _pthread_mutex_lock((pthread_mutex_t *)&DAT_100018cb8);
  if ((param_1 != 0) && (*(long *)(param_1 + 0x68) != 0 && DAT_100018d60 != 0)) {
    _pthread_mutex_unlock((pthread_mutex_t *)&DAT_100018cb8);
    if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
      pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100009490);
      (*pcVar1)();
    }
                    /* WARNING: Could not recover jumptable at 0x000100009490. Too many branches */
                    /* WARNING: Treating indirect jump as call */
    uVar2 = (**(code **)(**(long **)(param_1 + 0x68) + 0x20))
                      (DAT_100018d60,*(undefined8 *)(param_1 + 0x88));
    return uVar2;
  }
  _pthread_mutex_unlock((pthread_mutex_t *)&DAT_100018cb8);
  return 0x16;
}



// ========================================
// MATCH: _NetFSInterface_AddRef
// Address:  0x100009494
// ========================================

int _NetFSInterface_AddRef(long param_1)

{
  int iVar1;
  
  iVar1 = *(int *)(param_1 + 0x10) + 1;
  *(int *)(param_1 + 0x10) = iVar1;
  return iVar1;
}



// ========================================
// MATCH: _NetFSInterface_Release
// Address:  0x1000094a8
// ========================================

int _NetFSInterface_Release(void *param_1)

{
  int iVar1;
  long lVar2;
  
  iVar1 = *(int *)((long)param_1 + 0x10) + -1;
  *(int *)((long)param_1 + 0x10) = iVar1;
  if (iVar1 == 0) {
    lVar2 = *(long *)((long)param_1 + 8);
    _free(param_1);
    if (lVar2 != 0) {
      _CFPlugInRemoveInstanceForFactory(lVar2);
      _CFRelease(lVar2);
    }
  }
  return iVar1;
}



// ========================================
// MATCH: _NetFS_CreateInterface
// Address:  0x1000094f4
// ========================================

undefined8 * _NetFS_CreateInterface(long param_1,undefined8 param_2)

{
  undefined8 *puVar1;
  undefined8 uVar2;
  
  puVar1 = (undefined8 *)_malloc_type_calloc(1,0x18,0x10e0040191be475);
  if (puVar1 != (undefined8 *)0x0) {
    *puVar1 = param_2;
    if (param_1 != 0) {
      uVar2 = _CFRetain(param_1);
      puVar1[1] = uVar2;
      _CFPlugInAddInstanceForFactory(param_1);
    }
    *(undefined4 *)(puVar1 + 2) = 1;
  }
  return puVar1;
}



// ========================================
// MATCH: _NetFSQueryInterface
// Address:  0x10000956c
// ========================================

undefined8
_NetFSQueryInterface(long *param_1,undefined8 param_2,undefined8 param_3,undefined8 *param_4)

{
  int iVar1;
  long lVar2;
  undefined8 uVar3;
  
  lVar2 = _CFUUIDCreateFromUUIDBytes(0);
  if (lVar2 == 0) {
    *param_4 = 0;
    uVar3 = 0x8000ffff;
  }
  else {
    uVar3 = _CFUUIDGetConstantUUIDWithBytes
                      (0,0x8f,0x34,0xb6,0xc4,0xf2,0xe4,0x4e,0xde115866e52586cd,0x37);
    iVar1 = _CFEqual(lVar2,uVar3);
    if (iVar1 == 0) {
      uVar3 = _CFUUIDGetConstantUUIDWithBytes
                        (*(undefined8 *)PTR__kCFAllocatorSystemDefault_100014610,0,0,0,0,0,0,0,
                         0xc000,0x46);
      iVar1 = _CFEqual(lVar2,uVar3);
      if (iVar1 == 0) {
        *param_4 = 0;
        _CFRelease(lVar2);
        return 0x80000004;
      }
    }
    (**(code **)(*param_1 + 0x10))(param_1);
    *param_4 = param_1;
    _CFRelease(lVar2);
    uVar3 = 0;
  }
  return uVar3;
}



// ========================================
// MATCH: _RemountInfoQueryInterface
// Address:  0x100009690
// ========================================

undefined8
_RemountInfoQueryInterface(long *param_1,undefined8 param_2,undefined8 param_3,undefined8 *param_4)

{
  int iVar1;
  long lVar2;
  undefined8 uVar3;
  undefined8 uVar4;
  
  lVar2 = _CFUUIDCreateFromUUIDBytes(0);
  if (lVar2 == 0) {
    *param_4 = 0;
    uVar3 = 0x8000ffff;
  }
  else {
    uVar4 = *(undefined8 *)PTR__kCFAllocatorSystemDefault_100014610;
    uVar3 = _CFUUIDGetConstantUUIDWithBytes
                      (uVar4,0x13,0xc5,0x39,0x62,0x45,9,0x48,0x3f5a76853952883f,0x92);
    iVar1 = _CFEqual(lVar2,uVar3);
    if (iVar1 == 0) {
      uVar3 = _CFUUIDGetConstantUUIDWithBytes(uVar4,0,0,0,0,0,0,0,0xc000,0x46);
      iVar1 = _CFEqual(lVar2,uVar3);
      if (iVar1 == 0) {
        *param_4 = 0;
        _CFRelease(lVar2);
        return 0x80000004;
      }
    }
    (**(code **)(*param_1 + 0x10))(param_1);
    *param_4 = param_1;
    _CFRelease(lVar2);
    uVar3 = 0;
  }
  return uVar3;
}



// ========================================
// MATCH: _XPCSetPlugInStateQueryInterface
// Address:  0x1000097b8
// ========================================

undefined8
_XPCSetPlugInStateQueryInterface
          (long *param_1,undefined8 param_2,undefined8 param_3,undefined8 *param_4)

{
  int iVar1;
  long lVar2;
  undefined8 uVar3;
  undefined8 uVar4;
  
  lVar2 = _CFUUIDCreateFromUUIDBytes(0);
  if (lVar2 == 0) {
    *param_4 = 0;
    uVar3 = 0x8000ffff;
  }
  else {
    uVar4 = *(undefined8 *)PTR__kCFAllocatorSystemDefault_100014610;
    uVar3 = _CFUUIDGetConstantUUIDWithBytes
                      (uVar4,0x60,0x86,0xde,0x3c,0xed,0xbc,0x45,0xc2e2c73ced498150,0x10);
    iVar1 = _CFEqual(lVar2,uVar3);
    if (iVar1 == 0) {
      uVar3 = _CFUUIDGetConstantUUIDWithBytes(uVar4,0,0,0,0,0,0,0,0xc000,0x46);
      iVar1 = _CFEqual(lVar2,uVar3);
      if (iVar1 == 0) {
        *param_4 = 0;
        _CFRelease(lVar2);
        return 0x80000004;
      }
    }
    (**(code **)(*param_1 + 0x10))(param_1);
    *param_4 = param_1;
    _CFRelease(lVar2);
    uVar3 = 0;
  }
  return uVar3;
}



// ========================================
// MATCH: _NetFSCFStringtoCString
// Address:  0x1000098e0
// ========================================

void * _NetFSCFStringtoCString(undefined8 param_1)

{
  int iVar1;
  undefined8 uVar2;
  long lVar3;
  void *pvVar4;
  
  uVar2 = _CFStringGetLength();
  lVar3 = _CFStringGetMaximumSizeForEncoding(uVar2,0x8000100);
  pvVar4 = (void *)_malloc_type_malloc(lVar3 + 1,0x20126a84);
  if ((pvVar4 != (void *)0x0) &&
     (iVar1 = _CFStringGetCString(param_1,pvVar4,lVar3 + 1,0x8000100), iVar1 == 0)) {
    _free(pvVar4);
    pvVar4 = (void *)0x0;
  }
  return pvVar4;
}



// ========================================
// MATCH: _NetFSCopyHostAndPort
// Address:  0x100009960
// ========================================

undefined8 _NetFSCopyHostAndPort(undefined8 param_1,long *param_2,long *param_3)

{
  int iVar1;
  long lVar2;
  long lVar3;
  char *pcVar4;
  int *piVar5;
  undefined8 uVar6;
  undefined8 uStack_58;
  undefined8 local_50;
  undefined4 local_48;
  
  if (param_2 != (long *)0x0) {
    *param_2 = 0;
  }
  if (param_3 != (long *)0x0) {
    *param_3 = 0;
  }
  lVar2 = _CFURLCopyHostName(param_1);
  if (lVar2 == 0) {
    return 0x16;
  }
  lVar3 = _CFStringCreateMutableCopy(0,0,lVar2);
  _CFRelease(lVar2);
  if (lVar3 == 0) {
    return 0xc;
  }
  uStack_58 = 0;
  local_48 = 0;
  local_50 = 0;
  pcVar4 = (char *)_NetFSCFStringtoCString(lVar3);
  if (pcVar4 == (char *)0x0) {
    _syslog_DARWIN_EXTSN(3,"IsIPv6Address: Can\'t convert host string to C string");
  }
  else {
    iVar1 = _inet_pton(0x1e,pcVar4,&uStack_58);
    if (iVar1 != -1) {
      _free(pcVar4);
      if (iVar1 == 1) {
        _CFStringInsert(lVar3,0,&cf__);
        _CFStringAppend(lVar3,&cf__);
      }
      iVar1 = _CFURLGetPortNumber(param_1);
      if (iVar1 == -1) {
        lVar2 = 0;
LAB_100009b08:
        if (param_2 == (long *)0x0) {
          _CFRelease(lVar3);
        }
        else {
          *param_2 = lVar3;
        }
        if ((param_3 != (long *)0x0) && (iVar1 != -1)) {
          *param_3 = lVar2;
          return 0;
        }
        if (iVar1 != -1) {
          _CFRelease(lVar2);
        }
        return 0;
      }
      lVar2 = _CFStringCreateWithFormat(0,0,&cf__d);
      if (lVar2 != 0) {
        if (param_3 == (long *)0x0) {
          _CFStringAppend(lVar3,&cf__);
          _CFStringAppend(lVar3,lVar2);
        }
        goto LAB_100009b08;
      }
      uVar6 = 0xc;
      goto LAB_100009ae0;
    }
    piVar5 = ___error();
    _strerror(*piVar5);
    _syslog_DARWIN_EXTSN(3,"IsIPv6Address: inet_pton fails on %s: %s");
    _free(pcVar4);
  }
  uVar6 = 0x16;
LAB_100009ae0:
  _CFRelease(lVar3);
  return uVar6;
}



// ========================================
// MATCH: _piston_dump_smb1_header
// Address:  0x10000c21c
// ========================================

void _piston_dump_smb1_header(byte *param_1)

{
  int iVar1;
  uint local_70;
  uint local_6c;
  undefined2 local_68;
  uint local_66;
  undefined2 local_62;
  uint local_60;
  undefined2 local_5c;
  uint local_5a;
  undefined2 local_56;
  uint local_54;
  undefined2 local_50;
  uint local_4e;
  undefined2 local_4a;
  uint local_48;
  undefined2 local_44;
  uint local_42;
  long local_38;
  
  local_38 = *(long *)PTR____stack_chk_guard_1000145e0;
  iVar1 = _os_log_type_enabled(PTR___os_log_default_1000145e8,1);
  if (iVar1 != 0) {
    local_70 = local_70 & 0xffff0000;
    __os_log_impl(0x100000000,PTR___os_log_default_1000145e8,1,"\n*** SMB1 HEADER ***\n",&local_70,2
                 );
  }
  iVar1 = _os_log_type_enabled(PTR___os_log_default_1000145e8,1);
  if (iVar1 != 0) {
    local_70 = 0x4000400;
    local_6c = (uint)*param_1;
    local_68 = 0x400;
    local_66 = (uint)param_1[1];
    local_62 = 0x400;
    local_60 = (uint)param_1[2];
    local_5c = 0x400;
    local_5a = (uint)param_1[3];
    __os_log_impl(0x100000000,PTR___os_log_default_1000145e8,1,"Protocol: 0x%02x %c%c%c\n",&local_70
                  ,0x1a);
  }
  iVar1 = _os_log_type_enabled(PTR___os_log_default_1000145e8,1);
  if (iVar1 != 0) {
    local_70 = (uint)DAT_10000eaf8;
    local_6c = (uint)param_1[4];
    local_68 = 0x400;
    local_66 = local_6c;
    __os_log_impl(0x100000000,PTR___os_log_default_1000145e8,1,"Command: %u (0x%02x)\n",&local_70,
                  0xe);
  }
  iVar1 = _os_log_type_enabled(PTR___os_log_default_1000145e8,1);
  if (iVar1 != 0) {
    local_6c = *(uint *)(param_1 + 5);
    local_70 = (uint)DAT_10000ea70;
    __os_log_impl(0x100000000,PTR___os_log_default_1000145e8,1,"Status: 0x%08x\n",&local_70,8);
  }
  iVar1 = _os_log_type_enabled(PTR___os_log_default_1000145e8,1);
  if (iVar1 != 0) {
    local_70 = (uint)DAT_10000ea70;
    local_6c = (uint)param_1[9];
    __os_log_impl(0x100000000,PTR___os_log_default_1000145e8,1,"Flags: 0x%02x\n",&local_70,8);
  }
  iVar1 = _os_log_type_enabled(PTR___os_log_default_1000145e8,1);
  if (iVar1 != 0) {
    local_70 = (uint)DAT_10000ea70;
    local_6c = (uint)*(ushort *)(param_1 + 10);
    __os_log_impl(0x100000000,PTR___os_log_default_1000145e8,1,"Flags2: 0x%04x\n",&local_70,8);
  }
  iVar1 = _os_log_type_enabled(PTR___os_log_default_1000145e8,1);
  if (iVar1 != 0) {
    local_70 = (uint)DAT_10000eaf8;
    local_6c = (uint)*(ushort *)(param_1 + 0xc);
    local_68 = 0x400;
    local_66 = local_6c;
    __os_log_impl(0x100000000,PTR___os_log_default_1000145e8,1,"PID High: %u (0x%04x)\n",&local_70,
                  0xe);
  }
  iVar1 = _os_log_type_enabled(PTR___os_log_default_1000145e8,1);
  if (iVar1 != 0) {
    local_70 = (uint)DAT_10000eb00;
    local_6c = (uint)param_1[0xe];
    local_68 = 0x400;
    local_66 = (uint)param_1[0xf];
    local_62 = 0x400;
    local_60 = (uint)param_1[0x10];
    local_5c = 0x400;
    local_5a = (uint)param_1[0x11];
    local_56 = 0x400;
    local_54 = (uint)param_1[0x12];
    local_50 = 0x400;
    local_4e = (uint)param_1[0x13];
    local_4a = 0x400;
    local_48 = (uint)param_1[0x14];
    local_44 = 0x400;
    local_42 = (uint)param_1[0x15];
    __os_log_impl(0x100000000,PTR___os_log_default_1000145e8,1,
                  "Signature: %02x %02x %02x %02x %02x %02x %02x %02x\n",&local_70,0x32);
  }
  iVar1 = _os_log_type_enabled(PTR___os_log_default_1000145e8,1);
  if (iVar1 != 0) {
    local_70 = (uint)DAT_10000eaf8;
    local_6c = (uint)*(ushort *)(param_1 + 0x18);
    local_68 = 0x400;
    local_66 = local_6c;
    __os_log_impl(0x100000000,PTR___os_log_default_1000145e8,1,"TID: %u (0x%04x)\n",&local_70,0xe);
  }
  iVar1 = _os_log_type_enabled(PTR___os_log_default_1000145e8,1);
  if (iVar1 != 0) {
    local_70 = (uint)DAT_10000eaf8;
    local_6c = (uint)*(ushort *)(param_1 + 0x1a);
    local_68 = 0x400;
    local_66 = local_6c;
    __os_log_impl(0x100000000,PTR___os_log_default_1000145e8,1,"PID Low: %u (0x%04x)\n",&local_70,
                  0xe);
  }
  iVar1 = _os_log_type_enabled(PTR___os_log_default_1000145e8,1);
  if (iVar1 != 0) {
    local_70 = (uint)DAT_10000eaf8;
    local_6c = (uint)*(ushort *)(param_1 + 0x1c);
    local_68 = 0x400;
    local_66 = local_6c;
    __os_log_impl(0x100000000,PTR___os_log_default_1000145e8,1,"UID: %u (0x%04x)\n",&local_70,0xe);
  }
  iVar1 = _os_log_type_enabled(PTR___os_log_default_1000145e8,1);
  if (iVar1 != 0) {
    local_70 = (uint)DAT_10000eaf8;
    local_6c = (uint)*(ushort *)(param_1 + 0x1e);
    local_68 = 0x400;
    local_66 = local_6c;
    __os_log_impl(0x100000000,PTR___os_log_default_1000145e8,1,"MID: %u (0x%04x)\n",&local_70,0xe);
  }
  if (*(long *)PTR____stack_chk_guard_1000145e0 == local_38) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ========================================
// MATCH: FUN_10000c828
// Address:  0x10000c828
// ========================================

void FUN_10000c828(void)

{
                    /* WARNING: Subroutine does not return */
  ___assert_rtn("GetSetXPCPlugInStateInterface","URLMount.c",0x2ba,"mtxerror == 0");
}



// ========================================
// MATCH: FUN_10000c854
// Address:  0x10000c854
// ========================================

void FUN_10000c854(void)

{
                    /* WARNING: Subroutine does not return */
  ___assert_rtn("GetRemountInfoInterfaceForMounter","URLMount.c",0x6a1,"mtxerror == 0");
}



// ========================================
// MATCH: FUN_10000c880
// Address:  0x10000c880
// ========================================

void FUN_10000c880(void)

{
                    /* WARNING: Subroutine does not return */
  ___assert_rtn("GetNetFSMountInterface_V1ForMounter","URLMount.c",0x658,"mtxerror == 0");
}



// ========================================
// MATCH: FUN_10000c8ac
// Address:  0x10000c8ac
// ========================================

void FUN_10000c8ac(void)

{
                    /* WARNING: Subroutine does not return */
  ___assert_rtn("LoadPlugin","URLMount.c",0x25b,"result == 0");
}



// ========================================
// MATCH: FUN_10000ce5c
// Address:  0x10000ce5c
// ========================================

void FUN_10000ce5c(void)

{
  undefined1 in_ZR;
  undefined8 *puVar1;
  undefined4 extraout_w1;
  undefined1 auVar2 [12];
  undefined1 auStack_40 [12];
  undefined2 local_34;
  undefined2 local_2a;
  undefined4 local_28;
  
  puVar1 = (undefined8 *)FUN_10000a7cc();
  FUN_10000ae24(*puVar1,DAT_10000ead0);
  local_34 = 0x800;
  local_2a = 0x400;
  local_28 = extraout_w1;
  auVar2 = FUN_10000a7e0();
  __os_log_error_impl(auVar2._0_8_,auVar2._8_4_,0x10,
                      "%s: Failed to read payload of %lu bytes, error: %d\n",auStack_40,0x1c);
  FUN_10000a7b4();
  if ((bool)in_ZR) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ========================================
// MATCH: FUN_10000d014
// Address:  0x10000d014
// ========================================

void FUN_10000d014(void)

{
  undefined1 in_ZR;
  undefined8 *puVar1;
  undefined4 extraout_w1;
  undefined1 auVar2 [12];
  undefined1 auStack_40 [12];
  undefined2 local_34;
  undefined2 local_2a;
  undefined4 local_28;
  
  puVar1 = (undefined8 *)FUN_10000a7cc();
  FUN_10000ae10(*puVar1,DAT_10000ead0);
  local_34 = 0x800;
  local_2a = 0x400;
  local_28 = extraout_w1;
  auVar2 = FUN_10000a7e0();
  __os_log_error_impl(auVar2._0_8_,auVar2._8_4_,0x10,
                      "%s: Failed to read payload of %lu bytes, error: %d\n",auStack_40,0x1c);
  FUN_10000a7b4();
  if ((bool)in_ZR) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ========================================
// MATCH: _CFBundleGetInfoDictionary
// Address:  0x10000d780
// ========================================

void _CFBundleGetInfoDictionary(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000d78c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFBundleGetInfoDictionary_1000143d8)();
  return;
}



// ========================================
// MATCH: _CFPlugInAddInstanceForFactory
// Address:  0x10000d850
// ========================================

void _CFPlugInAddInstanceForFactory(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000d85c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFPlugInAddInstanceForFactory_100014440)();
  return;
}



// ========================================
// MATCH: _CFPlugInCreate
// Address:  0x10000d860
// ========================================

void _CFPlugInCreate(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000d86c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFPlugInCreate_100014448)();
  return;
}



// ========================================
// MATCH: _CFPlugInFindFactoriesForPlugInTypeInPlugIn
// Address:  0x10000d870
// ========================================

void _CFPlugInFindFactoriesForPlugInTypeInPlugIn(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000d87c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFPlugInFindFactoriesForPlugInTypeInPlugIn_100014450)();
  return;
}



// ========================================
// MATCH: _CFPlugInGetBundle
// Address:  0x10000d880
// ========================================

void _CFPlugInGetBundle(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000d88c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFPlugInGetBundle_100014458)();
  return;
}



// ========================================
// MATCH: _CFPlugInInstanceCreate
// Address:  0x10000d890
// ========================================

void _CFPlugInInstanceCreate(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000d89c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFPlugInInstanceCreate_100014460)();
  return;
}



// ========================================
// MATCH: _CFPlugInRemoveInstanceForFactory
// Address:  0x10000d8a0
// ========================================

void _CFPlugInRemoveInstanceForFactory(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000d8ac. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFPlugInRemoveInstanceForFactory_100014468)();
  return;
}



// ========================================
// MATCH: _CFURLCopyFileSystemPath
// Address:  0x10000d9c0
// ========================================

void _CFURLCopyFileSystemPath(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000d9cc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFURLCopyFileSystemPath_1000144f8)();
  return;
}



// ========================================
// MATCH: _CFURLCopyHostName
// Address:  0x10000d9d0
// ========================================

void _CFURLCopyHostName(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000d9dc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFURLCopyHostName_100014500)();
  return;
}



// ========================================
// MATCH: _CFURLCopyResourcePropertyForKey
// Address:  0x10000d9e0
// ========================================

void _CFURLCopyResourcePropertyForKey(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000d9ec. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFURLCopyResourcePropertyForKey_100014508)();
  return;
}



// ========================================
// MATCH: _CFURLCopyScheme
// Address:  0x10000d9f0
// ========================================

void _CFURLCopyScheme(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000d9fc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFURLCopyScheme_100014510)();
  return;
}



// ========================================
// MATCH: _CFURLCopyStrictPath
// Address:  0x10000da00
// ========================================

void _CFURLCopyStrictPath(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000da0c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFURLCopyStrictPath_100014518)();
  return;
}



// ========================================
// MATCH: _CFURLCreateFromFileSystemRepresentation
// Address:  0x10000da10
// ========================================

void _CFURLCreateFromFileSystemRepresentation(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000da1c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFURLCreateFromFileSystemRepresentation_100014520)();
  return;
}



// ========================================
// MATCH: _CFURLCreateStringByReplacingPercentEscapes
// Address:  0x10000da20
// ========================================

void _CFURLCreateStringByReplacingPercentEscapes(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000da2c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFURLCreateStringByReplacingPercentEscapes_100014528)();
  return;
}



// ========================================
// MATCH: _CFURLCreateWithBytes
// Address:  0x10000da30
// ========================================

void _CFURLCreateWithBytes(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000da3c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFURLCreateWithBytes_100014530)();
  return;
}



// ========================================
// MATCH: _CFURLCreateWithFileSystemPath
// Address:  0x10000da40
// ========================================

void _CFURLCreateWithFileSystemPath(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000da4c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFURLCreateWithFileSystemPath_100014538)();
  return;
}



// ========================================
// MATCH: _CFURLCreateWithString
// Address:  0x10000da50
// ========================================

void _CFURLCreateWithString(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000da5c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFURLCreateWithString_100014540)();
  return;
}



// ========================================
// MATCH: _CFURLGetPortNumber
// Address:  0x10000da60
// ========================================

void _CFURLGetPortNumber(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000da6c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__CFURLGetPortNumber_100014548)();
  return;
}



// ========================================
// MATCH: _DADiskCreateFromVolumePath
// Address:  0x10000daa0
// ========================================

void _DADiskCreateFromVolumePath(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000daac. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__DADiskCreateFromVolumePath_100014028)();
  return;
}



// ========================================
// MATCH: _DADiskUnmount
// Address:  0x10000dab0
// ========================================

void _DADiskUnmount(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000dabc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__DADiskUnmount_100014030)();
  return;
}



// ========================================
// MATCH: _SecRequirementCreateWithString
// Address:  0x10000db30
// ========================================

void _SecRequirementCreateWithString(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000db3c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__SecRequirementCreateWithString_100014568)();
  return;
}



// ========================================
// MATCH: _SecStaticCodeCheckValidityWithErrors
// Address:  0x10000db40
// ========================================

void _SecStaticCodeCheckValidityWithErrors(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000db4c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__SecStaticCodeCheckValidityWithErrors_100014570)();
  return;
}



// ========================================
// MATCH: _SecStaticCodeCreateWithPath
// Address:  0x10000db50
// ========================================

void _SecStaticCodeCreateWithPath(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000db5c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__SecStaticCodeCreateWithPath_100014578)();
  return;
}



// ========================================
// MATCH: __Block_object_assign
// Address:  0x10000db70
// ========================================

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

void __Block_object_assign(void *param_1,void *param_2,int param_3)

{
                    /* WARNING: Could not recover jumptable at 0x00010000db7c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR___Block_object_assign_1000140e0)(param_1,param_2,param_3);
  return;
}



// ========================================
// MATCH: _realpath$DARWIN_EXTSN
// Address:  0x10000e040
// ========================================

void _realpath_DARWIN_EXTSN(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000e04c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__realpath_DARWIN_EXTSN_1000142c0)();
  return;
}



// ========================================
// MATCH: _unmount
// Address:  0x10000e1e0
// ========================================

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

int _unmount(char *param_1,int param_2)

{
  int iVar1;
  
                    /* WARNING: Could not recover jumptable at 0x00010000e1ec. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  iVar1 = (*(code *)PTR__unmount_100014390)((int)param_1,param_2);
  return iVar1;
}



// ========================================
// MATCH: FUN_10000e220
// Address:  0x10000e220
// ========================================

void FUN_10000e220(undefined8 param_1)

{
  (*(code *)PTR__objc_msgSend_100014090)(param_1,PTR_s_URL_1000186b0);
  return;
}



// ========================================
// MATCH: FUN_10000e300
// Address:  0x10000e300
// ========================================

void FUN_10000e300(undefined8 param_1)

{
  (*(code *)PTR__objc_msgSend_100014090)(param_1,PTR_s_componentsWithURL_resolvingAgain_1000186e8);
  return;
}



// ========================================
// MATCH: FUN_10000e3a0
// Address:  0x10000e3a0
// ========================================

void FUN_10000e3a0(undefined8 param_1)

{
  (*(code *)PTR__objc_msgSend_100014090)(param_1,PTR_s_getLibraryEntryInfo_withReply__100018710);
  return;
}



// ========================================
// MATCH: FUN_10000e4c0
// Address:  0x10000e4c0
// ========================================

void FUN_10000e4c0(undefined8 param_1)

{
  (*(code *)PTR__objc_msgSend_100014090)(param_1,PTR_s_path_100018758);
  return;
}



// ========================================
// MATCH: FUN_10000e520
// Address:  0x10000e520
// ========================================

void FUN_10000e520(undefined8 param_1)

{
  (*(code *)PTR__objc_msgSend_100014090)(param_1,PTR_s_processIdentifier_100018770);
  return;
}



// ========================================
// MATCH: FUN_10000e580
// Address:  0x10000e580
// ========================================

void FUN_10000e580(undefined8 param_1)

{
  (*(code *)PTR__objc_msgSend_100014090)(param_1,PTR_s_scheme_100018788);
  return;
}



// ========================================
// MATCH: FUN_10000e680
// Address:  0x10000e680
// ========================================

void FUN_10000e680(undefined8 param_1)

{
  (*(code *)PTR__objc_msgSend_100014090)(param_1,PTR_s_setPath__1000187c8);
  return;
}



// ========================================
// MATCH: FUN_10000e6e0
// Address:  0x10000e6e0
// ========================================

void FUN_10000e6e0(undefined8 param_1)

{
  (*(code *)PTR__objc_msgSend_100014090)(param_1,PTR_s_setScheme__1000187e0);
  return;
}




// Total matching functions: 146 out of 453
