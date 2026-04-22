// V-047 CRASH FUNCTION — AppleJPEGDriver OOB write site
// Entry: 0xfffffe000921093c
// Crash LR: 0xfffffe0009210ae0 (offset +0x1a4 from entry)


/* AppleJPEGDriver::startDecoderExt(_AppleJPEGDriverIOStructExt*, _AppleJPEGDriverIOStructExt*,
   ipc_port*, IOUserClient*, task*) */

undefined8
AppleJPEGDriver::startDecoderExt
          (_AppleJPEGDriverIOStructExt *param_1,_AppleJPEGDriverIOStructExt *param_2,
          ipc_port *param_3,IOUserClient *param_4,task *param_5)

{
  JpegRequest *pJVar1;
  undefined8 *puVar2;
  undefined4 uVar3;
  uint uVar4;
  int iVar5;
  _AppleJPEGDriverIOStructExt _Var6;
  code *pcVar7;
  JpegRequest *this;
  undefined4 uVar8;
  long lVar9;
  undefined8 uVar10;
  ulong uVar11;
  long lVar12;
  
  uVar10 = 0xe00002bc;
  if (param_2 == (_AppleJPEGDriverIOStructExt *)0x0) {
    func_0xfffffe000bb5d0b4
              (&MACH_HEADER,PTR_DAT_fffffe0007fdfc70,0,
               "AppleJPEGDriver: ** AppleJPEGDriver[%p]::startDecoder :  inputJPEGStruct %p, outputJPEGStruct %p\n"
              );
  }
  else {
    func_0xfffffe000b946590
              (0x2bc70448,0,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
               (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
    this = (JpegRequest *)func_0xfffffe000bb865b4(&newRequest()::kalloc_type_view_1720);
    if (this == (JpegRequest *)0x0) {
      uVar10 = 0xe00002bd;
    }
    else {
      pJVar1 = this + 0x344;
      JpegRequest::init(this);
      func_0xfffffe000b946590(0x6c70805,0,*(undefined4 *)(param_2 + 0x48),0,0,0);
      func_0xfffffe000b3d02e8(this + 0xf8);
      *(task **)this = param_5;
      *(IOUserClient **)(this + 8) = param_4;
      uVar10 = *(undefined8 *)(param_2 + 0x30);
      lVar9 = *(long *)(param_2 + 0x30);
      *(undefined8 *)(this + 0x18) = *(undefined8 *)(param_2 + 0x38);
      *(undefined8 *)(this + 0x10) = uVar10;
      *(undefined8 *)(this + 0x20) = *(undefined8 *)(param_2 + 0x40);
      uVar8 = *(undefined4 *)(param_2 + 4);
      *(undefined4 *)(this + 0x2ac) = *(undefined4 *)param_2;
      uVar3 = *(undefined4 *)(param_2 + 0xc);
      *(undefined4 *)(this + 0x2b0) = *(undefined4 *)(param_2 + 8);
      _Var6 = param_2[0x20];
      this[0x310] = (JpegRequest)((byte)_Var6 & 1);
      this[0x312] = (JpegRequest)((byte)_Var6 >> 1 & 1);
      this[0x314] = (JpegRequest)((byte)_Var6 >> 2 & 1);
      *(undefined4 *)(this + 0x2a8) = 0;
      *(undefined4 *)(this + 800) = uVar8;
      *(undefined4 *)(this + 0x324) = uVar3;
      *(undefined8 *)(this + 0x328) = *(undefined8 *)(param_2 + 0x14);
      *(undefined8 *)(this + 0x37c) = *(undefined8 *)(param_2 + 0x4c);
      *(undefined8 *)(this + 0x350) = *(undefined8 *)(param_2 + 0x24);
      *(undefined4 *)(this + 0x438) = *(undefined4 *)(param_2 + 0x48);
      *(undefined4 *)(this + 0x398) = *(undefined4 *)(param_2 + 0x70);
      *(undefined4 *)(this + 0x39c) = *(undefined4 *)(param_2 + 0x74);
      uVar4 = *(uint *)(param_2 + 0x7c);
      *(uint *)(this + 0x3a0) = uVar4;
      *(undefined4 *)(this + 0x3a4) = *(undefined4 *)(param_2 + 0x80);
      *(undefined4 *)(this + 0x3a8) = *(undefined4 *)(param_2 + 0x78);
      *(undefined4 *)(this + 0x3ac) = *(undefined4 *)(param_2 + 0x54);
      *(undefined4 *)(this + 0x3b0) = *(undefined4 *)(param_2 + 0x58);
      if (lVar9 == 0) {
        *(_AppleJPEGDriverIOStructExt **)(this + 0x3c8) = param_2 + 0x84;
        *(undefined8 *)(this + 0x3d0) = 0x3df;
      }
      else {
        std::vector<unsigned_int,std::allocator<unsigned_int>>::resize
                  ((vector<unsigned_int,std::allocator<unsigned_int>> *)(this + 0x3d8),
                   (ulong)(uVar4 >> 2));
        lVar9 = *(long *)(this + 0x3d8);
        lVar12 = *(long *)(this + 1000);
        uVar11 = (ulong)*(uint *)(this + 0x3a0) & 0xfffffffc;
        if (3 < *(uint *)(this + 0x3a0)) {
          func_0xfffffe000b380bf0(lVar9,param_2 + 0x84,uVar11);
        }
        if (lVar12 - lVar9 < (long)uVar11) {
                    /* WARNING: Does not return */
          pcVar7 = (code *)SoftwareBreakpoint(0x800,0xfffffe0009210af0);
          (*pcVar7)();
        }
      }
      *(undefined4 *)(this + 0x3b4) = *(undefined4 *)(param_2 + 0x5c);
      *(undefined4 *)(this + 0x3b8) = *(undefined4 *)(param_2 + 0x60);
      *(undefined4 *)(this + 0x3bc) = *(undefined4 *)(param_2 + 100);
      *(undefined4 *)(this + 0x3c0) = *(undefined4 *)(param_2 + 0x68);
      *(undefined4 *)(this + 0x3c4) = *(undefined4 *)(param_2 + 0x6c);
      iVar5 = *(int *)(param_2 + 0x2c);
      if (iVar5 < 2) {
        if (iVar5 == 0) {
          *(undefined8 *)pJVar1 = DAT_fffffe0007476c70;
LAB_fffffe0009210c50:
          *(undefined4 *)(this + 0x338) = 0x10;
          *(undefined4 *)(this + 0x33c) = 0x10;
          uVar8 = 4;
        }
        else {
          if (iVar5 != 1) {
LAB_fffffe0009210dc4:
            *(undefined8 *)pJVar1 = DAT_fffffe0007476c70;
            func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0007fdfc70,0,
                       "AppleJPEGDriver: %s unknown subsampling mode %d\n");
            iVar5 = *(int *)(param_2 + 0x2c);
            if (iVar5 < 2) {
              if (iVar5 == 0) goto LAB_fffffe0009210c50;
              if (iVar5 == 1) goto LAB_fffffe0009210bc4;
            }
            else {
              if (iVar5 == 4) goto LAB_fffffe0009210bf8;
              if (iVar5 == 3) goto LAB_fffffe0009210c20;
              if (iVar5 == 2) goto LAB_fffffe0009210b90;
            }
            func_0xfffffe000bb5d0b4
                      (&MACH_HEADER,PTR_DAT_fffffe0007fdfc70,0,
                       "AppleJPEGDriver: %s unknown subsampling mode %d\n");
            goto LAB_fffffe0009210c64;
          }
          *(undefined8 *)pJVar1 = 0x100000001;
LAB_fffffe0009210bc4:
          *(undefined4 *)(this + 0x338) = 0x10;
          *(undefined4 *)(this + 0x33c) = 8;
          uVar8 = 6;
        }
LAB_fffffe0009210c60:
        *(undefined4 *)(this + 0x340) = uVar8;
      }
      else {
        if (iVar5 == 4) {
          *(undefined8 *)(this + 0x344) = 0x300000004;
LAB_fffffe0009210bf8:
          *(undefined4 *)(this + 0x338) = 8;
          *(undefined4 *)(this + 0x33c) = 8;
LAB_fffffe0009210c30:
          uVar8 = 0x18;
          goto LAB_fffffe0009210c60;
        }
        if (iVar5 == 3) {
          *(undefined8 *)pJVar1 = DAT_fffffe0007476c68;
LAB_fffffe0009210c20:
          *(undefined4 *)(this + 0x338) = 0x20;
          *(undefined4 *)(this + 0x33c) = 8;
          goto LAB_fffffe0009210c30;
        }
        if (iVar5 != 2) goto LAB_fffffe0009210dc4;
        *(undefined8 *)pJVar1 = 0;
LAB_fffffe0009210b90:
        *(undefined4 *)(this + 0x338) = 8;
        *(undefined4 *)(this + 0x33c) = 8;
        *(undefined4 *)(this + 0x340) = 8;
      }
LAB_fffffe0009210c64:
      puVar2 = (undefined8 *)(**(long **)(param_1 + 200) + 0x1e8);
      uVar10 = (*(code *)*puVar2)(puVar2,*(long **)(param_1 + 200),queue_io_gated,this,0,0,0);
      if (*(long *)(param_2 + 0x30) == 0) {
        if (param_3 != (ipc_port *)0x0) {
          *(undefined8 *)(param_3 + 0x4c) = *(undefined8 *)(this + 0x330);
        }
        uVar8 = *(undefined4 *)(this + 0x36c);
        func_0xfffffe000bb867c8
                  (&startDecoderExt(_AppleJPEGDriverIOStructExt*,_AppleJPEGDriverIOStructExt*,ipc_port*,IOUserClient*,task*)
                    ::kalloc_type_view_2322,this);
        func_0xfffffe000b946590(0x6c70842,uVar8,*(undefined4 *)(param_2 + 0x48),0,0,0);
        if ((int)uVar10 == 0) goto LAB_fffffe0009210d74;
      }
      else {
        if ((int)uVar10 == 0) goto LAB_fffffe0009210d74;
        uVar8 = *(undefined4 *)(this + 0x36c);
        func_0xfffffe000bb867c8
                  (&startDecoderExt(_AppleJPEGDriverIOStructExt*,_AppleJPEGDriverIOStructExt*,ipc_port*,IOUserClient*,task*)
                    ::kalloc_type_view_2330,this);
        func_0xfffffe000b946590(0x6c70842,uVar8,*(undefined4 *)(param_2 + 0x48),0,0,0);
      }
    }
  }
  func_0xfffffe000bb5d0b4
            (&MACH_HEADER,PTR_DAT_fffffe0007fdfc70,0,
             "AppleJPEGDriver: ** %s : failed, returns %x\n\n");
  if (param_2 == (_AppleJPEGDriverIOStructExt *)0x0) {
    return uVar10;
  }
LAB_fffffe0009210d74:
  func_0xfffffe000b946590
            (0x2bc7044c,0,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
             (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
  return uVar10;
}


