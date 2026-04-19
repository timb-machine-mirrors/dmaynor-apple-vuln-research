// ========== ajpeg_driver_check_setup_decode at fffffe00095bb038 ==========

/* AppleJPEGWrapperControlV14::ajpeg_driver_check_setup_decode(ajpeg_setup_t*) */

undefined8 __thiscall
AppleJPEGWrapperControlV14::ajpeg_driver_check_setup_decode
          (AppleJPEGWrapperControlV14 *this,ajpeg_setup_t *param_1)

{
  int iVar1;
  uint uVar2;
  int iVar3;
  undefined8 uVar4;
  
  iVar1 = *(int *)(param_1 + 0xd8);
  if (4 < iVar1) {
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: decode codec=%d\n");
    return 0xe00002bc;
  }
  uVar2 = *(uint *)(param_1 + 0xd0);
  if (uVar2 < 0x1a) {
    iVar3 = *(int *)(param_1 + 0xd4);
    switch(uVar2) {
    default:
      if (0 < iVar3) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Decode Submode %d at line %d\n"
                  );
        return 0xe00002bc;
      }
      if (iVar1 == 1 && uVar2 == 0) {
        if (*(int *)(param_1 + 0x154) == 0) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle CMP_YUV_422 to IMG_YUV_444_2P\n"
                    );
          return 0xe00002bc;
        }
      }
      else if ((iVar1 == 3) && (uVar2 == 0)) {
        if (*(int *)(param_1 + 0x154) == 0) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle CMP_YUV_420 to IMG_YUV_444_2P\n"
                    );
          return 0xe00002bc;
        }
      }
      else if ((iVar1 == 2) && ((uVar2 == 0 && (*(int *)(param_1 + 0x154) == 0)))) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle CMP_YUV_411 to IMG_YUV_444_2P\n"
                  );
        return 0xe00002bc;
      }
      break;
    case 3:
    case 5:
    case 7:
    case 8:
    case 0xf:
    case 0x19:
      if (1 < iVar3) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Decode Submode %d at line %d\n"
                  );
        return 0xe00002bc;
      }
      break;
    case 6:
      if (iVar3 != 0) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Decode Submode %d at line %d\n"
                  );
        return 0xe00002bc;
      }
      break;
    case 0x10:
    case 0x11:
    case 0x12:
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle any IMG_pYUV12_4XX_2P modes!\n"
                );
      return 0xe00002bc;
    case 0x16:
    case 0x17:
    case 0x18:
      goto code_r0xfffffe00095bb2b4;
    }
    if ((*(int *)(param_1 + 0xcc) == 0) &&
       (8 < *(uint *)(param_1 + 0x138) ||
        (1 << (ulong)(*(uint *)(param_1 + 0x138) & 0x1f) & 0x116U) == 0)) {
      uVar4 = 0xe00002bc;
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal scale factor %d\n");
    }
    else {
      if ((*(int *)(param_1 + 300) != 0) || (*(int *)(param_1 + 0x1b4) != 0)) {
        if ((*(uint *)(param_1 + 0xe8) & 0x7f) != 0) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p0 address at compress mode %d\n"
                    );
          return 0xe00002bc;
        }
        if ((*(uint *)(param_1 + 0xf0) & 0x7f) != 0) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p1 address at compress mode %d\n"
                    );
          return 0xe00002bc;
        }
        if ((*(uint *)(param_1 + 0x1d0) & 0x7f) != 0) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p0 metadata base address at compress mode %d\n"
                    );
          return 0xe00002bc;
        }
        if ((*(uint *)(param_1 + 0x1d8) & 0x7f) != 0) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p1 metadata base address address at compress mode %d\n"
                    );
          return 0xe00002bc;
        }
      }
      uVar4 = 0;
    }
  }
  else {
code_r0xfffffe00095bb2b4:
    uVar4 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : BAD IMAGE Decode MODE %x at line %d\n");
  }
  return uVar4;
}



// ========== ajpeg_driver_check_setup_decode at fffffe00095bb478 ==========

/* non-virtual thunk to AppleJPEGWrapperControlV14::ajpeg_driver_check_setup_decode(ajpeg_setup_t*)
    */

void __thiscall
AppleJPEGWrapperControlV14::ajpeg_driver_check_setup_decode
          (AppleJPEGWrapperControlV14 *this,ajpeg_setup_t *param_1)

{
  ajpeg_driver_check_setup_decode(this,param_1);
  return;
}



// ========== ajpeg_driver_check_setup_encode at fffffe00095bb480 ==========

/* AppleJPEGWrapperControlV14::ajpeg_driver_check_setup_encode(ajpeg_setup_t*) */

undefined8 __thiscall
AppleJPEGWrapperControlV14::ajpeg_driver_check_setup_encode
          (AppleJPEGWrapperControlV14 *this,ajpeg_setup_t *param_1)

{
  uint uVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  undefined8 uVar5;
  
  uVar1 = *(uint *)(param_1 + 0xd8);
  if (4 < (int)uVar1) {
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: encode codec=%d\n");
    return 0xe00002bc;
  }
  uVar2 = *(uint *)(param_1 + 0xd0);
  if (0x19 < uVar2) {
LAB_fffffe00095bb70c:
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : BAD IMAGE Encode MODE %x at line %d\n");
    return 0xe00002bc;
  }
  iVar3 = *(int *)(param_1 + 0xd4);
  uVar4 = 1 << (ulong)(uVar2 & 0x1f);
  if ((uVar4 & 0x3f7e07) == 0) {
    if ((uVar4 & 0x20081a8) == 0) {
      if ((1 << (ulong)(uVar2 & 0x1f) & 0x50U) == 0) goto LAB_fffffe00095bb70c;
      if (iVar3 != 0) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Encode Submode %d at line %d\n"
                  );
        return 0xe00002bc;
      }
      goto LAB_fffffe00095bb62c;
    }
    if (1 < iVar3) {
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Encode Submode %d at line %d\n"
                );
      return 0xe00002bc;
    }
  }
  else if (1 < iVar3) {
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Encode Submode %d at line %d\n")
    ;
    return 0xe00002bc;
  }
  if (((uVar2 == 9) && ((uVar1 & 0xfffffffd) == 1 && *(int *)(param_1 + 0x134) != 0)) &&
     (((int)*(uint *)(param_1 + 0xe0) < 2 || ((*(uint *)(param_1 + 0xe0) & 1) != 0)))) {
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : PACKED IMG_pYUV10_444_2P on chroma AVG sub-sample must have even width %x at line %d\n"
              );
  }
LAB_fffffe00095bb62c:
  if (uVar1 == 2) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle any CMP_YUV_411\n")
    ;
  }
  else if ((uVar1 == 0) && (uVar2 == 10)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_pYUV10_422_2P to CMP_YUV_444\n"
              );
  }
  else if ((uVar1 == 3) && (uVar2 == 10)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_pYUV10_422_2P to CMP_YUV_420\n"
              );
  }
  else if ((uVar1 == 0) && (uVar2 == 0xb)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_pYUV10_420_2P to CMP_YUV_444\n"
              );
  }
  else if ((uVar1 == 0) && (uVar2 == 1)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_422_2P to CMP_YUV_444\n"
              );
  }
  else if ((uVar1 == 0) && (uVar2 == 2)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_420_2P to CMP_YUV_444\n"
              );
  }
  else if ((uVar1 == 0) && (uVar2 == 3)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_422_1P to CMP_YUV_444\n"
              );
  }
  else if ((uVar1 == 1) && (uVar2 == 2)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_420_2P to CMP_YUV_422\n"
              );
  }
  else if ((uVar1 == 3) && (uVar2 == 0xd)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV10_422_2P to CMP_YUV_420\n"
              );
  }
  else if ((uVar1 == 0) && (uVar2 == 0xe)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV10_420_2P to CMP_YUV_444\n"
              );
  }
  else if ((uVar1 == 0) && (uVar2 == 0x14)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV12_422_2P to CMP_YUV_444\n"
              );
  }
  else if ((uVar1 == 3) && (uVar2 == 0x14)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV12_422_2P to CMP_YUV_420\n"
              );
  }
  else if ((uVar1 == 0) && (uVar2 == 0x15)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV12_420_2P to CMP_YUV_444\n"
              );
  }
  else if ((uVar1 == 0) && (uVar2 == 0x11)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_pYUV12_422_2P to CMP_YUV_444\n"
              );
  }
  else if ((uVar1 == 3) && (uVar2 == 0x11)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_pYUV12_422_2P to CMP_YUV_420\n"
              );
  }
  else if ((uVar1 == 0) && (uVar2 == 0x12)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_pYUV12_420_2P to CMP_YUV_444\n"
              );
  }
  else if ((uVar1 == 1) && (uVar2 == 0xb)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_pYUV10_420_2P to CMP_YUV_422\n"
              );
  }
  else if ((uVar1 == 1) && (uVar2 == 0xe)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV10_420_2P to CMP_YUV_422\n"
              );
  }
  else if ((uVar1 == 1) && (uVar2 == 0x15)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV12_420_2P to CMP_YUV_422\n"
              );
  }
  else if ((uVar1 == 1) && (uVar2 == 0x12)) {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_pYUV12_420_2P to CMP_YUV_422\n"
              );
  }
  else if (*(int *)(param_1 + 0x138) == 1) {
    if ((*(int *)(param_1 + 300) != 0) || (*(int *)(param_1 + 0x1b4) != 0)) {
      if ((*(uint *)(param_1 + 0xe8) & 0x7f) != 0) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p0 address at compress mode %d\n"
                  );
        return 0xe00002bc;
      }
      if ((*(uint *)(param_1 + 0xf0) & 0x7f) != 0) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p1 address at compress mode %d\n"
                  );
        return 0xe00002bc;
      }
      if ((*(uint *)(param_1 + 0x1d0) & 0x7f) != 0) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p0 metadata base address at compress mode %d\n"
                  );
        return 0xe00002bc;
      }
      if ((*(uint *)(param_1 + 0x1d8) & 0x7f) != 0) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p1 metadata base address address at compress mode %d\n"
                  );
        return 0xe00002bc;
      }
    }
    if (((*(uint *)(param_1 + 0xe0) & 0xffff0000) == 0) && (*(uint *)(param_1 + 0xe4) < 0x10000)) {
      uVar5 = 0;
    }
    else {
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal width and height setting, pixel_width_x: %d, pixel_height_y: %d\n"
                );
      uVar5 = 0;
    }
  }
  else {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal scale factor %d\n");
  }
  return uVar5;
}



// ========== ajpeg_driver_check_setup_encode at fffffe00095bbc78 ==========

/* non-virtual thunk to AppleJPEGWrapperControlV14::ajpeg_driver_check_setup_encode(ajpeg_setup_t*)
    */

void __thiscall
AppleJPEGWrapperControlV14::ajpeg_driver_check_setup_encode
          (AppleJPEGWrapperControlV14 *this,ajpeg_setup_t *param_1)

{
  ajpeg_driver_check_setup_encode(this,param_1);
  return;
}



// ========== ajpeg_drv_set_pointers at fffffe00095bbeb0 ==========

/* AppleJPEGWrapperControlV14::ajpeg_drv_set_pointers(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlV14::ajpeg_drv_set_pointers
          (AppleJPEGWrapperControlV14 *this,ajpeg_setup_t *param_1)

{
  uint uVar1;
  long lVar2;
  
  uVar1 = *(uint *)(param_1 + 0xd0);
  if (*(int *)(param_1 + 0xcc) == 1) {
    if (uVar1 < 9 && (1 << (ulong)(uVar1 & 0x1f) & 0x1b8U) != 0) {
      if ((*(uint *)(param_1 + 0x118) & 3) != 0) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : setup->stride_p0 = 0x%x. MUST BE 4B MULTIPLE FOR MODE 0x%x!\n"
                  );
      }
      if ((*(uint *)(param_1 + 0xe8) & 3) != 0) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : setup->rddma_base_adr_p0 = 0x%x. MUST BE 4B ALIGNED FOR MODE 0x%x!\n"
                  );
      }
    }
    else if (uVar1 - 9 < 3) {
      if ((*(uint *)(param_1 + 0x118) & 3) != 0) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : setup->stride_p0 = 0x%x. MUST BE 4B MULTIPLE FOR MODE 0x%x!\n"
                  );
      }
      if (((*(uint *)(param_1 + 0x11c) & 7) != 0) && (*(int *)(param_1 + 0x154) == 0)) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : setup->stride_p1 = 0x%x. MUST BE 8B MULTIPLE FOR MODE 0x%x!\n"
                  );
      }
    }
  }
  else if (uVar1 < 9 && (1 << (ulong)(uVar1 & 0x1f) & 0x1b8U) != 0) {
    if ((*(uint *)(param_1 + 0x118) & 3) != 0) {
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : setup->stride_p0 = 0x%x. MUST BE 4B MULTIPLE FOR MODE 0x%x!\n"
                );
    }
    if ((*(uint *)(param_1 + 0x100) & 3) != 0) {
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : setup->wrdma_base_adr_p0 = 0x%x. MUST BE 4B ALIGNED FOR MODE 0x%x!\n"
                );
    }
  }
  else if (uVar1 - 9 < 3) {
    if ((*(uint *)(param_1 + 0x118) & 3) != 0) {
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : setup->stride_p0 = 0x%x. MUST BE 4B MULTIPLE FOR MODE 0x%x!\n"
                );
    }
    if ((*(uint *)(param_1 + 0x100) & 3) != 0) {
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : setup->wrdma_base_adr_p0 = 0x%x. MUST BE 4B ALIGNED FOR MODE 0x%x!\n"
                );
    }
    if (((*(uint *)(param_1 + 0x11c) & 7) != 0) && (*(int *)(param_1 + 0x154) == 0)) {
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : setup->stride_p1 = 0x%x. MUST BE 8B MULTIPLE FOR MODE 0x%x!\n"
                );
    }
    if (((*(uint *)(param_1 + 0x108) & 7) != 0) && (*(int *)(param_1 + 0x154) == 0)) {
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : setup->wrdma_base_adr_p1 = 0x%x. MUST BE 8B ALIGNED FOR MODE 0x%x!\n"
                );
    }
  }
  lVar2 = *(long *)(this + 0x18);
  *(undefined4 *)(lVar2 + 0x90) = *(undefined4 *)(param_1 + 0xe8);
  *(undefined4 *)(lVar2 + 0xa0) = *(undefined4 *)(param_1 + 0xf0);
  uVar1 = *(uint *)(param_1 + 0xf8);
  if (*(int *)(param_1 + 0xcc) != 0) {
    uVar1 = *(uint *)(param_1 + 0xf8) | 7;
  }
  *(uint *)(lVar2 + 0xb0) = uVar1;
  *(undefined4 *)(lVar2 + 0xc0) = *(undefined4 *)(param_1 + 0x100);
  *(undefined4 *)(lVar2 + 0xd0) = *(undefined4 *)(param_1 + 0x108);
  *(undefined4 *)(lVar2 + 0xe0) = *(undefined4 *)(param_1 + 0x110);
  *(undefined4 *)(lVar2 + 0x94) = *(undefined4 *)(param_1 + 0xec);
  *(undefined4 *)(lVar2 + 0xa4) = *(undefined4 *)(param_1 + 0xf4);
  *(undefined4 *)(lVar2 + 0xb4) = *(undefined4 *)(param_1 + 0xfc);
  *(undefined4 *)(lVar2 + 0xc4) = *(undefined4 *)(param_1 + 0x104);
  *(undefined4 *)(lVar2 + 0xd4) = *(undefined4 *)(param_1 + 0x10c);
  *(undefined4 *)(lVar2 + 0xe4) = *(undefined4 *)(param_1 + 0x114);
  *(undefined4 *)(lVar2 + 0x74) = *(undefined4 *)(param_1 + 0x118);
  *(undefined4 *)(lVar2 + 0x88) = *(undefined4 *)(param_1 + 0x11c);
  return;
}



// ========== ajpeg_drv_set_pointers at fffffe00095bc1c4 ==========

/* non-virtual thunk to AppleJPEGWrapperControlV14::ajpeg_drv_set_pointers(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlV14::ajpeg_drv_set_pointers
          (AppleJPEGWrapperControlV14 *this,ajpeg_setup_t *param_1)

{
  ajpeg_drv_set_pointers(this + -0x10,param_1);
  return;
}



// ========== ajpeg_drv_set_image_boundary at fffffe00095bc2d8 ==========

/* AppleJPEGWrapperControlV14::ajpeg_drv_set_image_boundary(ajpeg_setup_t*) */

undefined8 __thiscall
AppleJPEGWrapperControlV14::ajpeg_drv_set_image_boundary
          (AppleJPEGWrapperControlV14 *this,ajpeg_setup_t *param_1)

{
  long lVar1;
  int iVar2;
  uint uVar3;
  int iVar4;
  uint uVar5;
  long lVar6;
  uint uVar7;
  uint uVar8;
  uint uVar9;
  undefined4 uVar10;
  uint uVar11;
  undefined4 uVar12;
  undefined8 uVar13;
  uint uVar14;
  uint uVar15;
  
  iVar2 = *(int *)(param_1 + 0xe0);
  uVar7 = *(uint *)(param_1 + 0x138);
  uVar3 = *(uint *)(param_1 + 0xd0);
  uVar11 = 600;
  if (*(int *)(param_1 + 0xcc) != 1) {
    uVar11 = 0x360;
  }
  lVar1 = 0x25c;
  if (*(int *)(param_1 + 0xcc) != 1) {
    lVar1 = 0x364;
  }
  uVar14 = 0;
  if (uVar7 != 0) {
    uVar14 = ((uVar7 - 1) + iVar2) / uVar7;
  }
  uVar5 = 0;
  if (uVar7 != 0) {
    uVar5 = ((uVar7 - 1) + *(int *)(param_1 + 0xe4)) / uVar7;
  }
  if (uVar3 == 3) {
    uVar7 = 0;
    lVar6 = *(long *)(this + 0x18);
    *(uint *)(lVar6 + (ulong)uVar11) = uVar14 + 1 & 0xfffffffe;
    *(uint *)(lVar6 + lVar1) = uVar5;
    uVar11 = 0;
    uVar14 = uVar14 * 2 + 2 & 0xfffffffc;
    goto code_r0xfffffe00095bc368;
  }
  uVar12 = 0;
  lVar6 = *(long *)(this + 0x18);
  *(uint *)(lVar6 + (ulong)uVar11) = uVar14;
  *(uint *)(lVar6 + lVar1) = uVar5;
  iVar4 = *(int *)(param_1 + 0xcc);
  uVar8 = 0x404;
  if (iVar4 != 1) {
    uVar8 = 0x40c;
  }
  uVar9 = 1;
  uVar11 = 1;
  uVar15 = uVar14;
  if (0x19 < uVar3) goto code_r0xfffffe00095bc370;
  uVar10 = 1;
  switch(uVar3) {
  default:
    uVar12 = 0;
    uVar14 = uVar14 << 1;
    break;
  case 1:
    uVar7 = uVar14 + 1 & 0xfffffffe;
    uVar11 = uVar9;
    goto code_r0xfffffe00095bc368;
  case 2:
    uVar14 = uVar14 + 1 & 0xfffffffe;
    goto code_r0xfffffe00095bc674;
  case 3:
  case 0x16:
  case 0x17:
  case 0x18:
    break;
  case 4:
  case 5:
  case 7:
    uVar15 = uVar14 << 2;
    if (*(int *)(param_1 + 0x140) == 0) {
      *(uint *)(lVar6 + (ulong)uVar8) = (uint)(uVar3 != 5);
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: %s rdcnv_bitdepth_out(%d)\n");
      uVar11 = 0;
      uVar12 = 0;
      lVar6 = *(long *)(this + 0x18);
      uVar14 = 0;
      break;
    }
    goto code_r0xfffffe00095bc5e4;
  case 6:
    uVar11 = 0;
    uVar12 = 0;
    uVar15 = uVar14 << 1;
    uVar14 = 0;
    break;
  case 8:
    uVar15 = uVar14 << 2;
    if (iVar4 != 0) {
      uVar14 = 0;
    }
    uVar11 = (uint)(iVar4 == 0);
    if (*(int *)(param_1 + 0x140) == 0) {
      *(undefined4 *)(lVar6 + (ulong)uVar8) = 1;
      uVar12 = 0;
    }
    else {
      uVar12 = 0;
    }
    break;
  case 9:
    iVar2 = (iVar2 + 2) / 3;
    uVar15 = iVar2 * 4 | 3;
    uVar14 = iVar2 * 8 | 7;
    if (*(int *)(param_1 + 0x140) == 0) {
      uVar10 = 0;
      goto code_r0xfffffe00095bc760;
    }
    goto code_r0xfffffe00095bc5ec;
  case 10:
    iVar4 = (iVar2 + 2) / 3;
    iVar2 = iVar4 + 1;
    uVar14 = iVar4 * 4 | 3;
    uVar7 = (iVar2 - (iVar2 >> 0x1f)) * 4 | 7;
    uVar11 = 1;
    if (*(int *)(param_1 + 0x140) == 0) {
      *(undefined4 *)(lVar6 + (ulong)uVar8) = 1;
    }
    goto code_r0xfffffe00095bc368;
  case 0xb:
    iVar4 = (iVar2 + 2) / 3;
    iVar2 = iVar4 + 1;
    uVar12 = 3;
    uVar15 = iVar4 * 4 | 3;
    uVar14 = (iVar2 - (iVar2 >> 0x1f)) * 4 | 7;
    uVar10 = 3;
    if (*(int *)(param_1 + 0x140) != 0) break;
code_r0xfffffe00095bc760:
    uVar12 = uVar10;
    *(undefined4 *)(lVar6 + (ulong)uVar8) = 1;
    break;
  case 0xc:
  case 0x10:
  case 0x13:
    uVar15 = uVar14 << 1;
    if (*(int *)(param_1 + 0x140) == 0) {
      if (uVar3 != 0xc) {
        uVar10 = 2;
      }
      *(undefined4 *)(lVar6 + (ulong)uVar8) = uVar10;
    }
    uVar12 = 0;
    uVar14 = uVar14 << 2;
    break;
  case 0xd:
  case 0x14:
    uVar14 = uVar14 * 2;
    uVar7 = uVar14 + 2 & 0xfffffffc;
    uVar11 = uVar9;
    if (*(int *)(param_1 + 0x140) == 0) {
      if (uVar3 != 0xd) {
        uVar10 = 2;
      }
      *(undefined4 *)(lVar6 + (ulong)uVar8) = uVar10;
    }
    goto code_r0xfffffe00095bc368;
  case 0xe:
  case 0x15:
    uVar15 = uVar14 * 2;
    uVar14 = uVar15 + 2 & 0xfffffffc;
    if (*(int *)(param_1 + 0x140) == 0) {
      if (uVar3 != 0xe) {
        uVar10 = 2;
      }
      *(undefined4 *)(lVar6 + (ulong)uVar8) = uVar10;
    }
code_r0xfffffe00095bc674:
    uVar12 = 3;
    break;
  case 0xf:
    uVar15 = uVar14 << 3;
    goto code_r0xfffffe00095bc5dc;
  case 0x11:
    uVar7 = uVar14 * 4 + 4 & 0xfffffff8;
    if (*(int *)(param_1 + 0x140) == 0) {
      *(undefined4 *)(lVar6 + (ulong)uVar8) = 2;
    }
    uVar11 = 1;
    uVar14 = uVar14 << 1;
code_r0xfffffe00095bc368:
    uVar12 = 1;
    uVar15 = uVar14;
    uVar14 = uVar7;
    break;
  case 0x12:
    uVar15 = uVar14 << 1;
    uVar14 = uVar14 << 2;
    if (*(int *)(param_1 + 0x140) == 0) {
      *(undefined4 *)(lVar6 + (ulong)uVar8) = 2;
    }
    uVar12 = 3;
    uVar11 = 1;
    break;
  case 0x19:
    uVar15 = ((iVar2 + 2) / 3) * 4 | 3;
code_r0xfffffe00095bc5dc:
    if (*(int *)(param_1 + 0x140) == 0) {
      uVar11 = 0;
      uVar12 = 0;
      *(undefined4 *)(lVar6 + (ulong)uVar8) = 1;
      uVar14 = 0;
    }
    else {
code_r0xfffffe00095bc5e4:
      uVar14 = 0;
      uVar9 = 0;
code_r0xfffffe00095bc5ec:
      uVar11 = uVar9;
      uVar12 = 0;
    }
  }
code_r0xfffffe00095bc370:
  uVar11 = *(int *)(param_1 + 0x154) == 0 & uVar11;
  *(undefined4 *)(lVar6 + 0x8c) = uVar12;
  *(uint *)(lVar6 + 0x58) = uVar11;
  uVar3 = uVar5 * uVar15 * 3;
  if (uVar3 < 0x3000001) {
    uVar3 = 0x3000000;
  }
  if (0x7ed6b3ff < uVar3) {
    uVar3 = 0x7ed6b400;
  }
  *(uint *)(lVar6 + 0x1c0) = uVar3;
  if (*(uint *)(param_1 + 0x118) < uVar15) {
    uVar13 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: %s: ERROR: Width larger than stride, P0: %x > %x, is packed format %d \n"
              );
  }
  else if ((uVar11 == 0) || (uVar14 <= *(uint *)(param_1 + 0x11c))) {
    uVar13 = 0;
  }
  else {
    uVar13 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: %s: ERROR: Width larger than stride, P1: %x > %x\n is packed format %d "
              );
  }
  return uVar13;
}



// ========== ajpeg_drv_set_image_boundary at fffffe00095bc820 ==========

/* non-virtual thunk to AppleJPEGWrapperControlV14::ajpeg_drv_set_image_boundary(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlV14::ajpeg_drv_set_image_boundary
          (AppleJPEGWrapperControlV14 *this,ajpeg_setup_t *param_1)

{
  ajpeg_drv_set_image_boundary(this + -0x10,param_1);
  return;
}



// ========== newUserClient at fffffe00095c2844 ==========

/* WARNING: Removing unreachable block (ram,0xfffffe00095c2a08) */
/* AppleJPEGDriver::newUserClient(task*, void*, unsigned int, OSDictionary*, IOUserClient**) */

undefined8
AppleJPEGDriver::newUserClient
          (task *param_1,void *param_2,uint param_3,OSDictionary *param_4,IOUserClient **param_5)

{
  ulong uVar1;
  undefined8 *in_x5;
  undefined8 in_x6;
  undefined8 in_x7;
  IOUserClient **ppIVar2;
  undefined8 uVar3;
  AppleJPEGDriverUserClient *this;
  char *pcVar4;
  task *ptVar5;
  IOUserClient **ppIVar6;
  void *pvVar7;
  void *pvVar8;
  OSDictionary *pOVar9;
  OSDictionary *pOVar10;
  IOUserClient **ppIVar11;
  
  uVar3 = 0xe00002bc;
  pcVar4 = 
  "virtual IOReturn AppleJPEGDriver::newUserClient(task_t, void *, UInt32, OSDictionary *, IOUserClient **)"
  ;
  ptVar5 = param_1;
  ppIVar6 = param_2;
  pvVar7 = (void *)(ulong)param_3;
  pOVar9 = param_4;
  ppIVar11 = param_5;
  func_0xfffffe000bf41cc4
            (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
             "AppleJPEGDriver: + %s [%p] :  task 0x%p, securityID %p, type %u, properties %p, handler %p"
            );
  pvVar8 = *(void **)(param_1 + 0x148);
  pOVar10 = *(OSDictionary **)(param_1 + 0x150);
  ppIVar2 = (IOUserClient **)((long)pvVar8 - (long)pOVar10);
  if ((long)ppIVar2 < 0x3e9) {
    this = (AppleJPEGDriverUserClient *)
           AppleJPEGDriverUserClient::withDriver
                     ((AppleJPEGDriver *)param_1,param_2,(void *)(ulong)param_3,(uint)param_4,
                      (OSDictionary *)param_5);
    if (this == (AppleJPEGDriverUserClient *)0x0) {
      uVar3 = 0xe00002bd;
    }
    else {
      uVar1 = (**(code **)(*(long *)this + 0x6a0))(this,param_1);
      if ((uVar1 & 1) == 0) {
        pcVar4 = 
        "virtual IOReturn AppleJPEGDriver::newUserClient(task_t, void *, UInt32, OSDictionary *, IOUserClient **)"
        ;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: ** %s [%p] : user client failed to attach to driver\'s IORegistry!!!\n"
                  );
      }
      else {
        uVar1 = (**(code **)(*(long *)this + 0x5f0))(this,param_1);
        if ((uVar1 & 1) != 0) {
          func_0xfffffe000bef47a4(1,param_1 + 0x148);
          uVar3 = 0;
          goto LAB_fffffe00095c2a4c;
        }
        pcVar4 = 
        "virtual IOReturn AppleJPEGDriver::newUserClient(task_t, void *, UInt32, OSDictionary *, IOUserClient **)"
        ;
        ptVar5 = param_1;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: ** %s [%p] user client failed to start!!!\n");
        (**(code **)(*(long *)this + 0x6a8))(*(long *)this + 0x6a8,this,param_1);
        param_1 = ptVar5;
      }
      AppleJPEGDriverUserClient::cleanup(this);
      (**(code **)(*(long *)this + 0x28))(this);
      this = (AppleJPEGDriverUserClient *)0x0;
      ptVar5 = param_1;
    }
  }
  else {
    pcVar4 = 
    "virtual IOReturn AppleJPEGDriver::newUserClient(task_t, void *, UInt32, OSDictionary *, IOUserClient **)"
    ;
    ppIVar11 = ppIVar2;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: ** %s [%p] : %lld clients in queue, Open=%lld, Close=%lld, Open-Close=%lld\n"
              );
    this = (AppleJPEGDriverUserClient *)0x0;
    uVar3 = 0xe00002be;
    ptVar5 = param_1;
    ppIVar6 = ppIVar2;
    pvVar7 = pvVar8;
    pOVar9 = pOVar10;
  }
LAB_fffffe00095c2a4c:
  *in_x5 = this;
  func_0xfffffe000bd298dc
            (0x6c70418,0,param_2,0,0,0,in_x6,in_x7,pcVar4,ptVar5,ppIVar6,pvVar7,pOVar9,ppIVar11);
  func_0xfffffe000bd298dc(0x2bc70450,0,param_2,0,0,0);
  return uVar3;
}



// ========== startDecoder at fffffe00095c4fcc ==========

/* AppleJPEGDriver::startDecoder(_AppleJPEGDriverIOStruct*, _AppleJPEGDriverIOStruct*, ipc_port*,
   IOUserClient*, task*) */

undefined8
AppleJPEGDriver::startDecoder
          (_AppleJPEGDriverIOStruct *param_1,_AppleJPEGDriverIOStruct *param_2,ipc_port *param_3,
          IOUserClient *param_4,task *param_5)

{
  undefined8 *puVar1;
  undefined4 uVar2;
  undefined4 uVar3;
  int iVar4;
  _AppleJPEGDriverIOStruct _Var5;
  JpegRequest *this;
  undefined1 *puVar6;
  undefined8 uVar7;
  
  if (param_2 == (_AppleJPEGDriverIOStruct *)0x0) {
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: ** %s :  inputJPEGStruct %p, outputJPEGStruct %p\n");
    return 0xe00002bc;
  }
  func_0xfffffe000bd298dc
            (0x2bc70448,0,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
             (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
  this = (JpegRequest *)func_0xfffffe000bf6ac1c(&newRequest()::kalloc_type_view_1720);
  if (this == (JpegRequest *)0x0) {
    uVar7 = 0xe00002bd;
    goto LAB_fffffe00095c5294;
  }
  JpegRequest::init(this);
  func_0xfffffe000bd298dc(0x6c70805,0,*(undefined4 *)(param_2 + 0x48),0,0,0);
  *(task **)this = param_5;
  *(IOUserClient **)(this + 8) = param_4;
  uVar7 = *(undefined8 *)(param_2 + 0x30);
  *(undefined8 *)(this + 0x18) = *(undefined8 *)(param_2 + 0x38);
  *(undefined8 *)(this + 0x10) = uVar7;
  *(undefined8 *)(this + 0x20) = *(undefined8 *)(param_2 + 0x40);
  uVar2 = *(undefined4 *)(param_2 + 4);
  *(undefined4 *)(this + 0x2ac) = *(undefined4 *)param_2;
  uVar3 = *(undefined4 *)(param_2 + 0xc);
  *(undefined4 *)(this + 0x2b0) = *(undefined4 *)(param_2 + 8);
  _Var5 = param_2[0x20];
  this[0x310] = (JpegRequest)((byte)_Var5 & 1);
  this[0x312] = (JpegRequest)((byte)_Var5 >> 1 & 1);
  this[0x314] = (JpegRequest)((byte)_Var5 >> 2 & 1);
  *(undefined4 *)(this + 0x2a8) = 0;
  *(undefined4 *)(this + 800) = uVar2;
  *(undefined4 *)(this + 0x324) = uVar3;
  *(undefined8 *)(this + 0x37c) = *(undefined8 *)(param_2 + 0x4c);
  *(undefined8 *)(this + 0x350) = *(undefined8 *)(param_2 + 0x24);
  *(undefined4 *)(this + 0x438) = *(undefined4 *)(param_2 + 0x48);
  uVar7 = *(undefined8 *)(param_2 + 0x14);
  *(undefined8 *)(this + 0x330) = uVar7;
  *(undefined8 *)(this + 0x328) = uVar7;
  iVar4 = *(int *)(param_2 + 0x2c);
  if (iVar4 < 2) {
    uVar7 = DAT_fffffe00075185b0;
    if (iVar4 != 0) {
      if (iVar4 != 1) {
LAB_fffffe00095c51a8:
        *(undefined8 *)(this + 0x344) = DAT_fffffe00075185b0;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: %s unknown subsampling mode %d\n");
        goto LAB_fffffe00095c51e0;
      }
      uVar7 = 0x100000001;
    }
LAB_fffffe00095c51a0:
    *(undefined8 *)(this + 0x344) = uVar7;
  }
  else if (iVar4 == 4) {
    *(undefined8 *)(this + 0x344) = 0x300000004;
  }
  else {
    uVar7 = DAT_fffffe00075185a8;
    if (iVar4 == 3) goto LAB_fffffe00095c51a0;
    if (iVar4 != 2) goto LAB_fffffe00095c51a8;
    *(undefined4 *)(this + 0x344) = 0;
    *(undefined4 *)(this + 0x348) = 0;
  }
LAB_fffffe00095c51e0:
  puVar1 = (undefined8 *)(**(long **)(param_1 + 200) + 0x1e8);
  uVar7 = (*(code *)*puVar1)(puVar1,*(long **)(param_1 + 200),queue_io_gated,this,0,0,0);
  if (*(long *)(param_2 + 0x30) == 0) {
    if (param_3 != (ipc_port *)0x0) {
      *(undefined8 *)(param_3 + 0x4c) = *(undefined8 *)(this + 0x37c);
      *(undefined4 *)(param_3 + 0x54) = *(undefined4 *)(this + 900);
    }
    puVar6 = &startDecoder(_AppleJPEGDriverIOStruct*,_AppleJPEGDriverIOStruct*,ipc_port*,IOUserClient*,task*)
              ::kalloc_type_view_2194;
  }
  else {
    if ((int)uVar7 == 0) goto LAB_fffffe00095c5294;
    puVar6 = &startDecoder(_AppleJPEGDriverIOStruct*,_AppleJPEGDriverIOStruct*,ipc_port*,IOUserClient*,task*)
              ::kalloc_type_view_2202;
  }
  uVar2 = *(undefined4 *)(this + 0x36c);
  func_0xfffffe000bf6ae30(puVar6,this);
  func_0xfffffe000bd298dc(0x6c70842,uVar2,*(undefined4 *)(param_2 + 0x48),0,0,0);
LAB_fffffe00095c5294:
  func_0xfffffe000bd298dc
            (0x2bc7044c,0,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
             (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
  return uVar7;
}



// ========== startDecoderExt at fffffe00095c5bfc ==========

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
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: ** AppleJPEGDriver[%p]::startDecoder :  inputJPEGStruct %p, outputJPEGStruct %p\n"
              );
  }
  else {
    func_0xfffffe000bd298dc
              (0x2bc70448,0,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
               (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
    this = (JpegRequest *)func_0xfffffe000bf6ac1c(&newRequest()::kalloc_type_view_1720);
    if (this == (JpegRequest *)0x0) {
      uVar10 = 0xe00002bd;
    }
    else {
      pJVar1 = this + 0x344;
      JpegRequest::init(this);
      func_0xfffffe000bd298dc(0x6c70805,0,*(undefined4 *)(param_2 + 0x48),0,0,0);
      func_0xfffffe000b7a4fe8(this + 0xf8);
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
          func_0xfffffe000b754bd0(lVar9,param_2 + 0x84,uVar11);
        }
        if (lVar12 - lVar9 < (long)uVar11) {
                    /* WARNING: Does not return */
          pcVar7 = (code *)SoftwareBreakpoint(0x800,0xfffffe00095c5db0);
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
          *(undefined8 *)pJVar1 = DAT_fffffe00075185b0;
LAB_fffffe00095c5f10:
          *(undefined4 *)(this + 0x338) = 0x10;
          *(undefined4 *)(this + 0x33c) = 0x10;
          uVar8 = 4;
        }
        else {
          if (iVar5 != 1) {
LAB_fffffe00095c6084:
            *(undefined8 *)pJVar1 = DAT_fffffe00075185b0;
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: %s unknown subsampling mode %d\n");
            iVar5 = *(int *)(param_2 + 0x2c);
            if (iVar5 < 2) {
              if (iVar5 == 0) goto LAB_fffffe00095c5f10;
              if (iVar5 == 1) goto LAB_fffffe00095c5e84;
            }
            else {
              if (iVar5 == 4) goto LAB_fffffe00095c5eb8;
              if (iVar5 == 3) goto LAB_fffffe00095c5ee0;
              if (iVar5 == 2) goto LAB_fffffe00095c5e50;
            }
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: %s unknown subsampling mode %d\n");
            goto LAB_fffffe00095c5f24;
          }
          *(undefined8 *)pJVar1 = 0x100000001;
LAB_fffffe00095c5e84:
          *(undefined4 *)(this + 0x338) = 0x10;
          *(undefined4 *)(this + 0x33c) = 8;
          uVar8 = 6;
        }
LAB_fffffe00095c5f20:
        *(undefined4 *)(this + 0x340) = uVar8;
      }
      else {
        if (iVar5 == 4) {
          *(undefined8 *)(this + 0x344) = 0x300000004;
LAB_fffffe00095c5eb8:
          *(undefined4 *)(this + 0x338) = 8;
          *(undefined4 *)(this + 0x33c) = 8;
LAB_fffffe00095c5ef0:
          uVar8 = 0x18;
          goto LAB_fffffe00095c5f20;
        }
        if (iVar5 == 3) {
          *(undefined8 *)pJVar1 = DAT_fffffe00075185a8;
LAB_fffffe00095c5ee0:
          *(undefined4 *)(this + 0x338) = 0x20;
          *(undefined4 *)(this + 0x33c) = 8;
          goto LAB_fffffe00095c5ef0;
        }
        if (iVar5 != 2) goto LAB_fffffe00095c6084;
        *(undefined8 *)pJVar1 = 0;
LAB_fffffe00095c5e50:
        *(undefined4 *)(this + 0x338) = 8;
        *(undefined4 *)(this + 0x33c) = 8;
        *(undefined4 *)(this + 0x340) = 8;
      }
LAB_fffffe00095c5f24:
      puVar2 = (undefined8 *)(**(long **)(param_1 + 200) + 0x1e8);
      uVar10 = (*(code *)*puVar2)(puVar2,*(long **)(param_1 + 200),queue_io_gated,this,0,0,0);
      if (*(long *)(param_2 + 0x30) == 0) {
        if (param_3 != (ipc_port *)0x0) {
          *(undefined8 *)(param_3 + 0x4c) = *(undefined8 *)(this + 0x330);
        }
        uVar8 = *(undefined4 *)(this + 0x36c);
        func_0xfffffe000bf6ae30
                  (&startDecoderExt(_AppleJPEGDriverIOStructExt*,_AppleJPEGDriverIOStructExt*,ipc_port*,IOUserClient*,task*)
                    ::kalloc_type_view_2322,this);
        func_0xfffffe000bd298dc(0x6c70842,uVar8,*(undefined4 *)(param_2 + 0x48),0,0,0);
        if ((int)uVar10 == 0) goto LAB_fffffe00095c6034;
      }
      else {
        if ((int)uVar10 == 0) goto LAB_fffffe00095c6034;
        uVar8 = *(undefined4 *)(this + 0x36c);
        func_0xfffffe000bf6ae30
                  (&startDecoderExt(_AppleJPEGDriverIOStructExt*,_AppleJPEGDriverIOStructExt*,ipc_port*,IOUserClient*,task*)
                    ::kalloc_type_view_2330,this);
        func_0xfffffe000bd298dc(0x6c70842,uVar8,*(undefined4 *)(param_2 + 0x48),0,0,0);
      }
    }
  }
  func_0xfffffe000bf41cc4
            (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
             "AppleJPEGDriver: ** %s : failed, returns %x\n\n");
  if (param_2 == (_AppleJPEGDriverIOStructExt *)0x0) {
    return uVar10;
  }
LAB_fffffe00095c6034:
  func_0xfffffe000bd298dc
            (0x2bc7044c,0,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
             (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
  return uVar10;
}



// ========== startEncoder at fffffe00095c62ac ==========

/* AppleJPEGDriver::startEncoder(_AppleJPEGDriverIOStruct*, _AppleJPEGDriverIOStruct*, ipc_port*,
   IOUserClient*, task*) */

undefined8
AppleJPEGDriver::startEncoder
          (_AppleJPEGDriverIOStruct *param_1,_AppleJPEGDriverIOStruct *param_2,ipc_port *param_3,
          IOUserClient *param_4,task *param_5)

{
  JpegRequest *pJVar1;
  undefined8 *puVar2;
  undefined4 uVar3;
  undefined4 uVar4;
  undefined4 uVar5;
  uint uVar6;
  int iVar7;
  JpegRequest *this;
  AppleJPEGDriver *pAVar8;
  undefined8 uVar9;
  undefined4 local_64;
  
  uVar9 = 0xe00002bc;
  if (param_2 == (_AppleJPEGDriverIOStruct *)0x0) {
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: ** %s :  inputJPEGStruct %p, outputJPEGStruct %p\n");
  }
  else {
    func_0xfffffe000bd298dc
              (0x2bc70448,1,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
               (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
    if ((*(uint *)(param_2 + 0x1c) & 0xfffe) < 10) {
      this = (JpegRequest *)func_0xfffffe000bf6ac1c(&newRequest()::kalloc_type_view_1720);
      if (this == (JpegRequest *)0x0) {
        uVar9 = 0xe00002bd;
      }
      else {
        JpegRequest::init(this);
        pAVar8 = (AppleJPEGDriver *)
                 func_0xfffffe000bd298dc(0x6c70c05,0,*(undefined4 *)(param_2 + 0x48),0,0,0);
        *(task **)this = param_5;
        *(IOUserClient **)(this + 8) = param_4;
        uVar9 = *(undefined8 *)(param_2 + 0x30);
        *(undefined8 *)(this + 0x18) = *(undefined8 *)(param_2 + 0x38);
        *(undefined8 *)(this + 0x10) = uVar9;
        *(undefined8 *)(this + 0x20) = *(undefined8 *)(param_2 + 0x40);
        *(undefined4 *)(this + 0x2a8) = 1;
        uVar4 = *(undefined4 *)(param_2 + 4);
        *(undefined4 *)(this + 0x2ac) = *(undefined4 *)param_2;
        uVar5 = *(undefined4 *)(param_2 + 0xc);
        *(undefined4 *)(this + 0x2b0) = *(undefined4 *)(param_2 + 8);
        uVar3 = *(undefined4 *)(param_2 + 0x1c);
        uVar6 = *(uint *)(param_2 + 0x20);
        this[0x310] = (JpegRequest)((byte)uVar6 & 1);
        *(uint *)(this + 0x318) = uVar6 >> 4 & 1;
        *(undefined4 *)(this + 800) = uVar4;
        *(undefined4 *)(this + 0x324) = uVar5;
        uVar4 = *(undefined4 *)(param_2 + 0x14);
        uVar5 = *(undefined4 *)(param_2 + 0x18);
        *(undefined4 *)(this + 0x328) = uVar4;
        *(undefined4 *)(this + 0x32c) = uVar5;
        *(undefined4 *)(this + 0x34c) = uVar3;
        *(undefined8 *)(this + 0x350) = *(undefined8 *)(param_2 + 0x24);
        *(undefined4 *)(this + 0x438) = *(undefined4 *)(param_2 + 0x48);
        local_64 = *(undefined4 *)(param_2 + 0x54);
        *(undefined4 *)(this + 0x358) = local_64;
        getMCUInfo(pAVar8,*(undefined4 *)(param_2 + 0x2c),uVar4,uVar5,&local_64,this + 0x364);
        iVar7 = *(int *)(param_2 + 0x2c);
        pJVar1 = this + 0x344;
        if (iVar7 < 2) {
          uVar9 = DAT_fffffe00075185b0;
          if (iVar7 != 0) {
            if (iVar7 != 1) {
LAB_fffffe00095c64d4:
              *(undefined8 *)pJVar1 = DAT_fffffe00075185b0;
              func_0xfffffe000bf41cc4
                        (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                         "AppleJPEGDriver: %s unknown subsampling mode %d\n");
              goto LAB_fffffe00095c650c;
            }
            uVar9 = 0x100000001;
          }
LAB_fffffe00095c64cc:
          *(undefined8 *)pJVar1 = uVar9;
        }
        else if (iVar7 == 4) {
          *(undefined8 *)(this + 0x344) = 0x300000004;
        }
        else {
          uVar9 = DAT_fffffe00075185a8;
          if (iVar7 == 3) goto LAB_fffffe00095c64cc;
          if (iVar7 != 2) goto LAB_fffffe00095c64d4;
          *(undefined8 *)pJVar1 = 0;
        }
LAB_fffffe00095c650c:
        puVar2 = (undefined8 *)(**(long **)(param_1 + 200) + 0x1e8);
        uVar9 = (*(code *)*puVar2)(puVar2,*(long **)(param_1 + 200),queue_io_gated,this,0,0,0);
        if (*(long *)(param_2 + 0x30) == 0) {
          if (param_3 != (ipc_port *)0x0) {
            *(undefined4 *)(param_3 + 0x10) = *(undefined4 *)(this + 0x324);
            *(undefined4 *)(param_3 + 0x4c) = *(undefined4 *)(this + 0x440);
            *(undefined4 *)(param_3 + 0x50) = *(undefined4 *)(this + 0x444);
            *(undefined8 *)(param_3 + 0x14) = *(undefined8 *)(this + 0x328);
            *(undefined4 *)(param_3 + 0x54) = *(undefined4 *)(this + 0x448);
          }
          uVar3 = *(undefined4 *)(this + 0x36c);
          func_0xfffffe000bf6ae30
                    (&startEncoder(_AppleJPEGDriverIOStruct*,_AppleJPEGDriverIOStruct*,ipc_port*,IOUserClient*,task*)
                      ::kalloc_type_view_2445,this);
          func_0xfffffe000bd298dc(0x2bc70c40,uVar3,*(undefined4 *)(param_2 + 0x48),0,0,0);
          func_0xfffffe000bd298dc(0x6c70c42,uVar3,*(undefined4 *)(param_2 + 0x48),0,0,0);
          if ((int)uVar9 == 0) goto LAB_fffffe00095c6674;
        }
        else {
          if ((int)uVar9 == 0) goto LAB_fffffe00095c6674;
          uVar3 = *(undefined4 *)(this + 0x36c);
          func_0xfffffe000bf6ae30
                    (&startEncoder(_AppleJPEGDriverIOStruct*,_AppleJPEGDriverIOStruct*,ipc_port*,IOUserClient*,task*)
                      ::kalloc_type_view_2456,this);
          func_0xfffffe000bd298dc(0x2bc70c40,uVar3,*(undefined4 *)(param_2 + 0x48),0,0,0);
          func_0xfffffe000bd298dc(0x6c70c42,uVar3,*(undefined4 *)(param_2 + 0x48),0,0,0);
        }
      }
    }
    else {
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: ** %s : unsupported encoding quality %d detcted, quality limit is %d \n"
                );
    }
  }
  func_0xfffffe000bf41cc4
            (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
             "AppleJPEGDriver: ** %s : failed, returns %x\n\n");
  if (param_2 == (_AppleJPEGDriverIOStruct *)0x0) {
    return uVar9;
  }
LAB_fffffe00095c6674:
  func_0xfffffe000bd298dc
            (0x2bc7044c,1,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
             (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
  return uVar9;
}



// ========== startEncoderExt at fffffe00095c66c4 ==========

/* AppleJPEGDriver::startEncoderExt(_AppleJPEGDriverIOStructExt*, _AppleJPEGDriverIOStructExt*,
   ipc_port*, IOUserClient*, task*) */

undefined8
AppleJPEGDriver::startEncoderExt
          (_AppleJPEGDriverIOStructExt *param_1,_AppleJPEGDriverIOStructExt *param_2,
          ipc_port *param_3,IOUserClient *param_4,task *param_5)

{
  undefined8 *puVar1;
  undefined4 uVar2;
  undefined4 uVar3;
  undefined4 uVar4;
  uint uVar5;
  uint uVar6;
  byte bVar7;
  int iVar8;
  undefined8 *puVar9;
  AppleJPEGDriver *pAVar10;
  long lVar11;
  _AppleJPEGDriverIOStructExt *p_Var12;
  int iVar13;
  uint uVar14;
  undefined8 uVar15;
  undefined8 uVar16;
  ulong local_170 [33];
  undefined4 local_64;
  
  local_170[0x1d] = 0;
  local_170[0x1c] = 0;
  local_170[0x1f] = 0;
  local_170[0x1e] = 0;
  uVar15 = 0xe00002bc;
  local_170[0x19] = 0;
  local_170[0x18] = 0;
  local_170[0x1b] = 0;
  local_170[0x1a] = 0;
  local_170[0x15] = 0;
  local_170[0x14] = 0;
  local_170[0x17] = 0;
  local_170[0x16] = 0;
  local_170[0x11] = 0;
  local_170[0x10] = 0;
  local_170[0x13] = 0;
  local_170[0x12] = 0;
  local_170[0xd] = 0;
  local_170[0xc] = 0;
  local_170[0xf] = 0;
  local_170[0xe] = 0;
  local_170[9] = 0;
  local_170[8] = 0;
  local_170[0xb] = 0;
  local_170[10] = 0;
  local_170[5] = 0;
  local_170[4] = 0;
  local_170[7] = 0;
  local_170[6] = 0;
  local_170[1] = 0;
  local_170[0] = 0;
  local_170[3] = 0;
  local_170[2] = 0;
  if (param_2 == (_AppleJPEGDriverIOStructExt *)0x0) {
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: ** %s :  inputJPEGStruct %p, outputJPEGStruct %p\n");
  }
  else {
    func_0xfffffe000bd298dc
              (0x2bc70448,1,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
               (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
    if ((*(uint *)(param_2 + 0x1c) & 0xfffe) < 10) {
      if ((((*(uint *)(param_2 + 4) < 0x100) || (*(uint *)(param_2 + 0xc) < 7)) ||
          (*(uint *)(param_2 + 0x14) < 4)) ||
         ((*(uint *)(param_2 + 0x14) >> 0x10 != 0 ||
          (*(int *)(param_2 + 0x18) - 0x10000U < 0xffff0002)))) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: ** %s : i/o sizes are illegal (inputSize %d, req->outputSize %d)! or Horz (%d) and Vert (%d) Resolutions are not set\n"
                  );
      }
      else {
        puVar9 = (undefined8 *)newRequest();
        if (puVar9 == (undefined8 *)0x0) {
          uVar15 = 0xe00002bd;
        }
        else {
          func_0xfffffe000bd298dc(0x6c70c05,0,*(undefined4 *)(param_2 + 0x48),0,0,0);
          pAVar10 = (AppleJPEGDriver *)func_0xfffffe000b7a4fe8(puVar9 + 0x1f);
          *puVar9 = param_5;
          puVar9[1] = param_4;
          uVar15 = *(undefined8 *)(param_2 + 0x30);
          puVar9[3] = *(undefined8 *)(param_2 + 0x38);
          puVar9[2] = uVar15;
          puVar9[4] = *(undefined8 *)(param_2 + 0x40);
          *(undefined4 *)(puVar9 + 0x55) = 1;
          uVar3 = *(undefined4 *)(param_2 + 4);
          *(undefined4 *)((long)puVar9 + 0x2ac) = *(undefined4 *)param_2;
          uVar4 = *(undefined4 *)(param_2 + 0xc);
          *(undefined4 *)(puVar9 + 0x56) = *(undefined4 *)(param_2 + 8);
          uVar2 = *(undefined4 *)(param_2 + 0x1c);
          uVar5 = *(uint *)(param_2 + 0x20);
          *(byte *)(puVar9 + 0x62) = (byte)uVar5 & 1;
          bVar7 = (byte)(uVar5 >> 3) & 1;
          *(byte *)((long)puVar9 + 0x8d) = bVar7;
          *(byte *)((long)puVar9 + 0x31c) = bVar7;
          *(uint *)(puVar9 + 99) = uVar5 >> 4 & 1;
          *(undefined4 *)(puVar9 + 100) = uVar3;
          *(undefined4 *)((long)puVar9 + 0x324) = uVar4;
          uVar3 = *(undefined4 *)(param_2 + 0x14);
          uVar4 = *(undefined4 *)(param_2 + 0x18);
          *(undefined4 *)(puVar9 + 0x65) = uVar3;
          *(undefined4 *)((long)puVar9 + 0x32c) = uVar4;
          *(undefined4 *)((long)puVar9 + 0x34c) = uVar2;
          puVar9[0x6a] = *(undefined8 *)(param_2 + 0x24);
          *(byte *)(puVar9 + 0x80) = (byte)param_2[0xdc] & 1;
          *(undefined4 *)(puVar9 + 0x87) = *(undefined4 *)(param_2 + 0x48);
          local_64 = *(undefined4 *)(param_2 + 0x54);
          *(undefined4 *)(puVar9 + 0x6b) = local_64;
          getMCUInfo(pAVar10,*(undefined4 *)(param_2 + 0x2c),uVar3,uVar4,&local_64,
                     (long)puVar9 + 0x364);
          if (*(int *)(param_2 + 0x58) == 0) {
            iVar8 = *(int *)(param_2 + 0x2c);
          }
          else {
            uVar5 = *(uint *)(param_2 + 0x54);
            iVar8 = *(int *)(param_2 + 0x2c);
            if (uVar5 != 0) {
              iVar13 = 0x10;
              if (iVar8 != 0) {
                iVar13 = 8;
              }
              uVar14 = 3;
              if (iVar8 == 0) {
                uVar14 = 4;
              }
              uVar6 = 0;
              if (uVar5 != 0) {
                uVar6 = ((uVar5 + ((*(int *)(param_2 + 0x18) + iVar13) - 1U >> (ulong)uVar14)) - 1)
                        / uVar5;
              }
              if (uVar6 < 3) {
                uVar6 = 2;
              }
              *(undefined4 *)(puVar9 + 0x7e) = 1;
              *(uint *)((long)puVar9 + 0x3f4) = uVar6 - 1;
              *(uint *)(puVar9 + 0x7f) = (uVar6 - 1) * 4 + 0x1f & 0xfffffff0;
            }
          }
          convertToRequestSubSampleMode(iVar8,puVar9);
          if ((*(byte *)((long)puVar9 + 0x31c) & 1) != 0) {
            lVar11 = 0;
            p_Var12 = param_2 + 0x9c;
            do {
              uVar16 = *(undefined8 *)(p_Var12 + -0x38);
              uVar15 = *(undefined8 *)(p_Var12 + -0x40);
              *(ulong *)((long)local_170 + lVar11 + 0x88) =
                   (ulong)CONCAT16((char)((ulong)uVar15 >> 0x38),
                                   (uint6)CONCAT14((char)((ulong)uVar15 >> 0x30),
                                                   (uint)CONCAT12((char)((ulong)uVar15 >> 0x28),
                                                                  (ushort)(byte)((ulong)uVar15 >>
                                                                                0x20))));
              *(ulong *)((long)local_170 + lVar11 + 0x80) =
                   (ulong)CONCAT16((char)((ulong)uVar15 >> 0x18),
                                   (uint6)CONCAT14((char)((ulong)uVar15 >> 0x10),
                                                   (uint)CONCAT12((char)((ulong)uVar15 >> 8),
                                                                  (ushort)(byte)uVar15)));
              *(ulong *)((long)local_170 + lVar11 + 0x98) =
                   (ulong)CONCAT16((char)((ulong)uVar16 >> 0x38),
                                   (uint6)CONCAT14((char)((ulong)uVar16 >> 0x30),
                                                   (uint)CONCAT12((char)((ulong)uVar16 >> 0x28),
                                                                  (ushort)(byte)((ulong)uVar16 >>
                                                                                0x20))));
              *(ulong *)((long)local_170 + lVar11 + 0x90) =
                   (ulong)CONCAT16((char)((ulong)uVar16 >> 0x18),
                                   (uint6)CONCAT14((char)((ulong)uVar16 >> 0x10),
                                                   (uint)(CONCAT12((char)((ulong)uVar16 >> 8),
                                                                   (short)uVar16) & 0xff00ff)));
              uVar16 = *(undefined8 *)(p_Var12 + 8);
              uVar15 = *(undefined8 *)p_Var12;
              *(ulong *)((long)local_170 + lVar11 + 8) =
                   (ulong)CONCAT16((char)((ulong)uVar15 >> 0x38),
                                   (uint6)CONCAT14((char)((ulong)uVar15 >> 0x30),
                                                   (uint)CONCAT12((char)((ulong)uVar15 >> 0x28),
                                                                  (ushort)(byte)((ulong)uVar15 >>
                                                                                0x20))));
              *(ulong *)((long)local_170 + lVar11) =
                   (ulong)CONCAT16((char)((ulong)uVar15 >> 0x18),
                                   (uint6)CONCAT14((char)((ulong)uVar15 >> 0x10),
                                                   (uint)CONCAT12((char)((ulong)uVar15 >> 8),
                                                                  (ushort)(byte)uVar15)));
              *(ulong *)((long)local_170 + lVar11 + 0x18) =
                   (ulong)CONCAT16((char)((ulong)uVar16 >> 0x38),
                                   (uint6)CONCAT14((char)((ulong)uVar16 >> 0x30),
                                                   (uint)CONCAT12((char)((ulong)uVar16 >> 0x28),
                                                                  (ushort)(byte)((ulong)uVar16 >>
                                                                                0x20))));
              *(ulong *)((long)local_170 + lVar11 + 0x10) =
                   (ulong)CONCAT16((char)((ulong)uVar16 >> 0x18),
                                   (uint6)CONCAT14((char)((ulong)uVar16 >> 0x10),
                                                   (uint)(CONCAT12((char)((ulong)uVar16 >> 8),
                                                                   (short)uVar16) & 0xff00ff)));
              lVar11 = lVar11 + 0x20;
              p_Var12 = p_Var12 + 0x10;
            } while (lVar11 != 0x80);
            puVar9[0x12] = local_170 + 0x10;
            puVar9[0x13] = local_170;
          }
          puVar1 = (undefined8 *)(**(long **)(param_1 + 200) + 0x1e8);
          uVar15 = (*(code *)*puVar1)(puVar1,*(long **)(param_1 + 200),queue_io_gated,puVar9,0,0,0);
          if (*(long *)(param_2 + 0x30) == 0) {
            if (param_3 != (ipc_port *)0x0) {
              *(undefined4 *)(param_3 + 0x10) = *(undefined4 *)(puVar9 + 0x17);
              *(undefined8 *)(param_3 + 0x14) = puVar9[0x65];
            }
            uVar2 = *(undefined4 *)((long)puVar9 + 0x36c);
            func_0xfffffe000bf6ae30
                      (&startEncoderExt(_AppleJPEGDriverIOStructExt*,_AppleJPEGDriverIOStructExt*,ipc_port*,IOUserClient*,task*)
                        ::kalloc_type_view_2618,puVar9);
            func_0xfffffe000bd298dc(0x6c70c42,uVar2,*(undefined4 *)(param_2 + 0x48),0,0,0);
            if ((int)uVar15 == 0) goto LAB_fffffe00095c6844;
          }
          else {
            if ((int)uVar15 == 0) goto LAB_fffffe00095c6844;
            uVar2 = *(undefined4 *)((long)puVar9 + 0x36c);
            func_0xfffffe000bf6ae30
                      (&startEncoderExt(_AppleJPEGDriverIOStructExt*,_AppleJPEGDriverIOStructExt*,ipc_port*,IOUserClient*,task*)
                        ::kalloc_type_view_2626,puVar9);
            func_0xfffffe000bd298dc(0x6c70c42,uVar2,*(undefined4 *)(param_2 + 0x48),0,0,0);
          }
        }
      }
    }
    else {
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: ** %s : unsupported encoding quality %d detcted, quality limit is %d \n"
                );
    }
  }
  func_0xfffffe000bf41cc4
            (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
             "AppleJPEGDriver: ** %s : failed, returns %x\n\n");
  if (param_2 == (_AppleJPEGDriverIOStructExt *)0x0) {
    return uVar15;
  }
LAB_fffffe00095c6844:
  func_0xfffffe000bd298dc
            (0x2bc7044c,1,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
             (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
  return uVar15;
}



// ========== startDecoder2024 at fffffe00095c6b68 ==========

/* AppleJPEGDriver::startDecoder2024(_AppleJPEGDriverIOStruct2024*, _AppleJPEGDriverIOStruct2024*,
   ipc_port*, IOUserClient*, task*) */

undefined8
AppleJPEGDriver::startDecoder2024
          (_AppleJPEGDriverIOStruct2024 *param_1,_AppleJPEGDriverIOStruct2024 *param_2,
          ipc_port *param_3,IOUserClient *param_4,task *param_5)

{
  JpegRequest *pJVar1;
  undefined8 *puVar2;
  undefined4 uVar3;
  uint uVar4;
  int iVar5;
  _AppleJPEGDriverIOStruct2024 _Var6;
  code *pcVar7;
  JpegRequest *this;
  undefined4 uVar8;
  long lVar9;
  undefined8 uVar10;
  ulong uVar11;
  long lVar12;
  
  uVar10 = 0xe00002bc;
  if (param_2 == (_AppleJPEGDriverIOStruct2024 *)0x0) {
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: ** AppleJPEGDriver[%p]::startDecoder :  inputJPEGStruct %p, outputJPEGStruct %p\n"
              );
  }
  else {
    func_0xfffffe000bd298dc
              (0x2bc70448,0,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
               (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
    this = (JpegRequest *)func_0xfffffe000bf6ac1c(&newRequest()::kalloc_type_view_1720);
    if (this == (JpegRequest *)0x0) {
      uVar10 = 0xe00002bd;
    }
    else {
      pJVar1 = this + 0x344;
      JpegRequest::init(this);
      func_0xfffffe000bd298dc(0x6c70805,0,*(undefined4 *)(param_2 + 0x48),0,0,0);
      func_0xfffffe000b7a4fe8(this + 0xf8);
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
        *(_AppleJPEGDriverIOStruct2024 **)(this + 0x3c8) = param_2 + 0x84;
        *(undefined8 *)(this + 0x3d0) = 0x300;
      }
      else {
        std::vector<unsigned_int,std::allocator<unsigned_int>>::resize
                  ((vector<unsigned_int,std::allocator<unsigned_int>> *)(this + 0x3d8),
                   (ulong)(uVar4 >> 2));
        lVar9 = *(long *)(this + 0x3d8);
        lVar12 = *(long *)(this + 1000);
        uVar11 = (ulong)*(uint *)(this + 0x3a0) & 0xfffffffc;
        if (3 < *(uint *)(this + 0x3a0)) {
          func_0xfffffe000b754bd0(lVar9,param_2 + 0x84,uVar11);
        }
        if (lVar12 - lVar9 < (long)uVar11) {
                    /* WARNING: Does not return */
          pcVar7 = (code *)SoftwareBreakpoint(0x800,0xfffffe00095c6d1c);
          (*pcVar7)();
        }
      }
      *(undefined4 *)(this + 0x3b4) = *(undefined4 *)(param_2 + 0x5c);
      *(undefined4 *)(this + 0x3b8) = *(undefined4 *)(param_2 + 0x60);
      *(undefined4 *)(this + 0x3bc) = *(undefined4 *)(param_2 + 100);
      *(undefined4 *)(this + 0x3c0) = *(undefined4 *)(param_2 + 0x68);
      *(undefined4 *)(this + 0x3c4) = *(undefined4 *)(param_2 + 0x6c);
      *(undefined4 *)(this + 0xc4) = *(undefined4 *)(param_2 + 0xcac);
      this[200] = (JpegRequest)((byte)param_5[0x109] & 1);
      *(undefined4 *)(this + 0x368) = *(undefined4 *)(param_2 + 0xc84);
      iVar5 = *(int *)(param_2 + 0x2c);
      if (iVar5 < 2) {
        if (iVar5 == 0) {
          *(undefined8 *)pJVar1 = DAT_fffffe00075185b0;
LAB_fffffe00095c6e98:
          *(undefined4 *)(this + 0x338) = 0x10;
          *(undefined4 *)(this + 0x33c) = 0x10;
          uVar8 = 4;
        }
        else {
          if (iVar5 != 1) {
LAB_fffffe00095c7068:
            *(undefined8 *)pJVar1 = DAT_fffffe00075185b0;
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: %s unknown subsampling mode %d\n");
            iVar5 = *(int *)(param_2 + 0x2c);
            if (iVar5 < 2) {
              if (iVar5 == 0) goto LAB_fffffe00095c6e98;
              if (iVar5 == 1) goto LAB_fffffe00095c6e0c;
            }
            else {
              if (iVar5 == 4) goto LAB_fffffe00095c6e40;
              if (iVar5 == 3) goto LAB_fffffe00095c6e68;
              if (iVar5 == 2) goto LAB_fffffe00095c6dd8;
            }
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: %s unknown subsampling mode %d\n");
            goto LAB_fffffe00095c6eac;
          }
          *(undefined8 *)pJVar1 = 0x100000001;
LAB_fffffe00095c6e0c:
          *(undefined4 *)(this + 0x338) = 0x10;
          *(undefined4 *)(this + 0x33c) = 8;
          uVar8 = 6;
        }
LAB_fffffe00095c6ea8:
        *(undefined4 *)(this + 0x340) = uVar8;
      }
      else {
        if (iVar5 == 4) {
          *(undefined8 *)(this + 0x344) = 0x300000004;
LAB_fffffe00095c6e40:
          *(undefined4 *)(this + 0x338) = 8;
          *(undefined4 *)(this + 0x33c) = 8;
LAB_fffffe00095c6e78:
          uVar8 = 0x18;
          goto LAB_fffffe00095c6ea8;
        }
        if (iVar5 == 3) {
          *(undefined8 *)pJVar1 = DAT_fffffe00075185a8;
LAB_fffffe00095c6e68:
          *(undefined4 *)(this + 0x338) = 0x20;
          *(undefined4 *)(this + 0x33c) = 8;
          goto LAB_fffffe00095c6e78;
        }
        if (iVar5 != 2) goto LAB_fffffe00095c7068;
        *(undefined8 *)pJVar1 = 0;
LAB_fffffe00095c6dd8:
        *(undefined4 *)(this + 0x338) = 8;
        *(undefined4 *)(this + 0x33c) = 8;
        *(undefined4 *)(this + 0x340) = 8;
      }
LAB_fffffe00095c6eac:
      puVar2 = (undefined8 *)(**(long **)(param_1 + 200) + 0x1e8);
      uVar10 = (*(code *)*puVar2)(puVar2,*(long **)(param_1 + 200),queue_io_gated,this,0,0,0);
      if (*(long *)(param_2 + 0x30) == 0) {
        if (param_3 != (ipc_port *)0x0) {
          *(undefined8 *)(param_3 + 0x4c) = *(undefined8 *)(this + 0x330);
          *(undefined4 *)(param_3 + 0xc88) = *(undefined4 *)(this + 0xa0);
          *(undefined4 *)(param_3 + 0xc8c) = *(undefined4 *)(this + 0xa4);
          *(undefined4 *)(param_3 + 0xc90) = *(undefined4 *)(this + 0xa8);
          *(int *)(param_3 + 0xc94) = (int)(*(ulong *)(this + 0x410) / 1000);
          *(undefined4 *)(param_3 + 0xc98) = *(undefined4 *)(this + 0xac);
          *(undefined4 *)(param_3 + 0xca0) = *(undefined4 *)(this + 0x404);
          *(undefined4 *)(param_3 + 0xca4) = *(undefined4 *)(this + 0x408);
          *(undefined4 *)(param_3 + 0xca8) = *(undefined4 *)(this + 0x40c);
        }
        uVar8 = *(undefined4 *)(this + 0x36c);
        func_0xfffffe000bf6ae30
                  (&startDecoder2024(_AppleJPEGDriverIOStruct2024*,_AppleJPEGDriverIOStruct2024*,ipc_port*,IOUserClient*,task*)
                    ::kalloc_type_view_2757,this);
        func_0xfffffe000bd298dc(0x6c70842,uVar8,*(undefined4 *)(param_2 + 0x48),0,0,0);
        if ((int)uVar10 == 0) goto LAB_fffffe00095c7018;
      }
      else {
        if ((int)uVar10 == 0) goto LAB_fffffe00095c7018;
        uVar8 = *(undefined4 *)(this + 0x36c);
        func_0xfffffe000bf6ae30
                  (&startDecoder2024(_AppleJPEGDriverIOStruct2024*,_AppleJPEGDriverIOStruct2024*,ipc_port*,IOUserClient*,task*)
                    ::kalloc_type_view_2765,this);
        func_0xfffffe000bd298dc(0x6c70842,uVar8,*(undefined4 *)(param_2 + 0x48),0,0,0);
      }
    }
  }
  func_0xfffffe000bf41cc4
            (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
             "AppleJPEGDriver: ** %s : failed, returns %x\n\n");
  if (param_2 == (_AppleJPEGDriverIOStruct2024 *)0x0) {
    return uVar10;
  }
LAB_fffffe00095c7018:
  func_0xfffffe000bd298dc
            (0x2bc7044c,0,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
             (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
  return uVar10;
}



// ========== startEncoder2024 at fffffe00095c7110 ==========

/* AppleJPEGDriver::startEncoder2024(_AppleJPEGDriverIOStruct2024*, _AppleJPEGDriverIOStruct2024*,
   ipc_port*, IOUserClient*, task*) */

undefined8
AppleJPEGDriver::startEncoder2024
          (_AppleJPEGDriverIOStruct2024 *param_1,_AppleJPEGDriverIOStruct2024 *param_2,
          ipc_port *param_3,IOUserClient *param_4,task *param_5)

{
  undefined8 *puVar1;
  undefined4 uVar2;
  undefined4 uVar3;
  undefined4 uVar4;
  uint uVar5;
  uint uVar6;
  byte bVar7;
  int iVar8;
  undefined8 *puVar9;
  AppleJPEGDriver *pAVar10;
  int iVar11;
  uint uVar12;
  undefined8 uVar13;
  undefined4 local_64;
  
  uVar13 = 0xe00002bc;
  if (param_2 == (_AppleJPEGDriverIOStruct2024 *)0x0) {
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: ** %s :  inputJPEGStruct %p, outputJPEGStruct %p\n");
  }
  else {
    func_0xfffffe000bd298dc
              (0x2bc70448,1,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
               (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
    if ((*(uint *)(param_2 + 0x1c) & 0xfffe) < 10) {
      if ((((*(uint *)(param_2 + 4) < 0x100) || (*(uint *)(param_2 + 0xc) < 7)) ||
          (*(uint *)(param_2 + 0x14) < 4)) ||
         ((*(uint *)(param_2 + 0x14) >> 0x10 != 0 ||
          (*(int *)(param_2 + 0x18) - 0x10000U < 0xffff0002)))) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: ** %s : i/o sizes are illegal (inputSize %d, req->outputSize %d)! or Horz (%d) and Vert (%d) Resolutions are not set\n"
                  );
      }
      else {
        puVar9 = (undefined8 *)newRequest();
        if (puVar9 == (undefined8 *)0x0) {
          uVar13 = 0xe00002bd;
        }
        else {
          func_0xfffffe000bd298dc(0x6c70c05,0,*(undefined4 *)(param_2 + 0x48),0,0,0);
          pAVar10 = (AppleJPEGDriver *)func_0xfffffe000b7a4fe8(puVar9 + 0x1f);
          *puVar9 = param_5;
          puVar9[1] = param_4;
          uVar13 = *(undefined8 *)(param_2 + 0x30);
          puVar9[3] = *(undefined8 *)(param_2 + 0x38);
          puVar9[2] = uVar13;
          puVar9[4] = *(undefined8 *)(param_2 + 0x40);
          *(undefined4 *)(puVar9 + 0x55) = 1;
          uVar3 = *(undefined4 *)(param_2 + 4);
          *(undefined4 *)((long)puVar9 + 0x2ac) = *(undefined4 *)param_2;
          uVar4 = *(undefined4 *)(param_2 + 0xc);
          *(undefined4 *)(puVar9 + 0x56) = *(undefined4 *)(param_2 + 8);
          uVar2 = *(undefined4 *)(param_2 + 0x1c);
          uVar5 = *(uint *)(param_2 + 0x20);
          *(byte *)(puVar9 + 0x62) = (byte)uVar5 & 1;
          bVar7 = (byte)(uVar5 >> 3) & 1;
          *(byte *)((long)puVar9 + 0x8d) = bVar7;
          *(byte *)((long)puVar9 + 0x31c) = bVar7;
          *(uint *)(puVar9 + 99) = uVar5 >> 4 & 1;
          *(undefined4 *)(puVar9 + 100) = uVar3;
          *(undefined4 *)((long)puVar9 + 0x324) = uVar4;
          uVar3 = *(undefined4 *)(param_2 + 0x14);
          uVar4 = *(undefined4 *)(param_2 + 0x18);
          *(undefined4 *)(puVar9 + 0x65) = uVar3;
          *(undefined4 *)((long)puVar9 + 0x32c) = uVar4;
          *(undefined4 *)((long)puVar9 + 0x34c) = uVar2;
          puVar9[0x6a] = *(undefined8 *)(param_2 + 0x24);
          *(byte *)(puVar9 + 0x80) = (byte)param_2[0x15c] & 1;
          *(undefined4 *)(puVar9 + 0x87) = *(undefined4 *)(param_2 + 0x48);
          local_64 = *(undefined4 *)(param_2 + 0x54);
          *(undefined4 *)(puVar9 + 0x6b) = local_64;
          *(undefined4 *)((long)puVar9 + 0xc4) = *(undefined4 *)(param_2 + 0xcac);
          *(byte *)(puVar9 + 0x19) = (byte)param_5[0x109] & 1;
          *(undefined4 *)(puVar9 + 0x6d) = *(undefined4 *)(param_2 + 0xc84);
          getMCUInfo(pAVar10,*(undefined4 *)(param_2 + 0x2c),uVar3,uVar4,&local_64,
                     (long)puVar9 + 0x364);
          if (*(int *)(param_2 + 0x58) == 0) {
            iVar8 = *(int *)(param_2 + 0x2c);
          }
          else {
            uVar5 = *(uint *)(param_2 + 0x54);
            iVar8 = *(int *)(param_2 + 0x2c);
            if (uVar5 != 0) {
              iVar11 = 0x10;
              if (iVar8 != 0) {
                iVar11 = 8;
              }
              uVar12 = 3;
              if (iVar8 == 0) {
                uVar12 = 4;
              }
              uVar6 = 0;
              if (uVar5 != 0) {
                uVar6 = ((uVar5 + ((*(int *)(param_2 + 0x18) + iVar11) - 1U >> (ulong)uVar12)) - 1)
                        / uVar5;
              }
              if (uVar6 < 3) {
                uVar6 = 2;
              }
              *(undefined4 *)(puVar9 + 0x7e) = 1;
              *(uint *)((long)puVar9 + 0x3f4) = uVar6 - 1;
              *(uint *)(puVar9 + 0x7f) = (uVar6 - 1) * 4 + 0x1f & 0xfffffff0;
            }
          }
          convertToRequestSubSampleMode(iVar8,puVar9);
          if ((*(byte *)((long)puVar9 + 0x31c) & 1) != 0) {
            puVar9[0x12] = param_2 + 0x5c;
            puVar9[0x13] = param_2 + 0xdc;
          }
          puVar1 = (undefined8 *)(**(long **)(param_1 + 200) + 0x1e8);
          uVar13 = (*(code *)*puVar1)(puVar1,*(long **)(param_1 + 200),queue_io_gated,puVar9,0,0,0);
          if (*(long *)(param_2 + 0x30) == 0) {
            if (param_3 != (ipc_port *)0x0) {
              *(undefined4 *)(param_3 + 0x10) = *(undefined4 *)(puVar9 + 0x17);
              *(undefined8 *)(param_3 + 0x14) = puVar9[0x65];
              *(undefined4 *)(param_3 + 0xc88) = *(undefined4 *)(puVar9 + 0x14);
              *(undefined4 *)(param_3 + 0xc8c) = *(undefined4 *)((long)puVar9 + 0xa4);
              *(undefined4 *)(param_3 + 0xc90) = *(undefined4 *)(puVar9 + 0x15);
              *(int *)(param_3 + 0xc94) = (int)((ulong)puVar9[0x82] / 1000);
              *(undefined4 *)(param_3 + 0xc98) = *(undefined4 *)((long)puVar9 + 0xac);
              *(undefined4 *)(param_3 + 0xca0) = *(undefined4 *)((long)puVar9 + 0x404);
              *(undefined4 *)(param_3 + 0xca4) = *(undefined4 *)(puVar9 + 0x81);
              *(undefined4 *)(param_3 + 0xca8) = *(undefined4 *)((long)puVar9 + 0x40c);
            }
            uVar2 = *(undefined4 *)((long)puVar9 + 0x36c);
            func_0xfffffe000bf6ae30
                      (&startEncoder2024(_AppleJPEGDriverIOStruct2024*,_AppleJPEGDriverIOStruct2024*,ipc_port*,IOUserClient*,task*)
                        ::kalloc_type_view_2924,puVar9);
            func_0xfffffe000bd298dc(0x6c70c42,uVar2,*(undefined4 *)(param_2 + 0x48),0,0,0);
            if ((int)uVar13 == 0) goto LAB_fffffe00095c726c;
          }
          else {
            if ((int)uVar13 == 0) goto LAB_fffffe00095c726c;
            uVar2 = *(undefined4 *)((long)puVar9 + 0x36c);
            func_0xfffffe000bf6ae30
                      (&startEncoder2024(_AppleJPEGDriverIOStruct2024*,_AppleJPEGDriverIOStruct2024*,ipc_port*,IOUserClient*,task*)
                        ::kalloc_type_view_2932,puVar9);
            func_0xfffffe000bd298dc(0x6c70c42,uVar2,*(undefined4 *)(param_2 + 0x48),0,0,0);
          }
        }
      }
    }
    else {
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: ** %s : unsupported encoding quality %d detcted, quality limit is %d \n"
                );
    }
  }
  func_0xfffffe000bf41cc4
            (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
             "AppleJPEGDriver: ** %s : failed, returns %x\n\n");
  if (param_2 == (_AppleJPEGDriverIOStruct2024 *)0x0) {
    return uVar13;
  }
LAB_fffffe00095c726c:
  func_0xfffffe000bd298dc
            (0x2bc7044c,1,*(undefined4 *)(param_2 + 0x48),*(long *)(param_2 + 0x30) != 0,
             (uint)*(ushort *)(param_2 + 0x18) | *(int *)(param_2 + 0x14) << 0x10,0);
  return uVar13;
}



// ========== startDecoder at fffffe00095cdf6c ==========

/* AppleJPEGDriverUserClient::startDecoder(OSObject*, void*, IOExternalMethodArguments*) */

undefined8
AppleJPEGDriverUserClient::startDecoder
          (OSObject *param_1,void *param_2,IOExternalMethodArguments *param_3)

{
  undefined8 uVar1;
  
  if (*(_AppleJPEGDriverIOStruct **)(param_1 + 0xe0) != (_AppleJPEGDriverIOStruct *)0x0) {
    uVar1 = AppleJPEGDriver::startDecoder
                      (*(_AppleJPEGDriverIOStruct **)(param_1 + 0xe0),
                       *(_AppleJPEGDriverIOStruct **)(param_3 + 0x30),*(ipc_port **)(param_3 + 0x58)
                       ,*(IOUserClient **)(param_1 + 0xf0),(task *)param_1);
    return uVar1;
  }
  return 0xe00002bc;
}



// ========== startEncoder at fffffe00095cdfac ==========

/* AppleJPEGDriverUserClient::startEncoder(OSObject*, void*, IOExternalMethodArguments*) */

undefined8
AppleJPEGDriverUserClient::startEncoder
          (OSObject *param_1,void *param_2,IOExternalMethodArguments *param_3)

{
  undefined8 uVar1;
  
  if (*(_AppleJPEGDriverIOStruct **)(param_1 + 0xe0) != (_AppleJPEGDriverIOStruct *)0x0) {
    uVar1 = AppleJPEGDriver::startEncoder
                      (*(_AppleJPEGDriverIOStruct **)(param_1 + 0xe0),
                       *(_AppleJPEGDriverIOStruct **)(param_3 + 0x30),*(ipc_port **)(param_3 + 0x58)
                       ,*(IOUserClient **)(param_1 + 0xf0),(task *)param_1);
    return uVar1;
  }
  return 0xe00002bc;
}



// ========== startEncoderExt at fffffe00095cdfe0 ==========

/* AppleJPEGDriverUserClient::startEncoderExt(OSObject*, void*, IOExternalMethodArguments*) */

undefined8
AppleJPEGDriverUserClient::startEncoderExt
          (OSObject *param_1,void *param_2,IOExternalMethodArguments *param_3)

{
  undefined8 uVar1;
  
  if (*(_AppleJPEGDriverIOStructExt **)(param_1 + 0xe0) != (_AppleJPEGDriverIOStructExt *)0x0) {
    uVar1 = AppleJPEGDriver::startEncoderExt
                      (*(_AppleJPEGDriverIOStructExt **)(param_1 + 0xe0),
                       *(_AppleJPEGDriverIOStructExt **)(param_3 + 0x30),
                       *(ipc_port **)(param_3 + 0x58),*(IOUserClient **)(param_1 + 0xf0),
                       (task *)param_1);
    return uVar1;
  }
  return 0xe00002bc;
}



// ========== startDecoderExt at fffffe00095ce014 ==========

/* AppleJPEGDriverUserClient::startDecoderExt(OSObject*, void*, IOExternalMethodArguments*) */

undefined8
AppleJPEGDriverUserClient::startDecoderExt
          (OSObject *param_1,void *param_2,IOExternalMethodArguments *param_3)

{
  undefined8 uVar1;
  
  if (*(_AppleJPEGDriverIOStructExt **)(param_1 + 0xe0) != (_AppleJPEGDriverIOStructExt *)0x0) {
    uVar1 = AppleJPEGDriver::startDecoderExt
                      (*(_AppleJPEGDriverIOStructExt **)(param_1 + 0xe0),
                       *(_AppleJPEGDriverIOStructExt **)(param_3 + 0x30),
                       *(ipc_port **)(param_3 + 0x58),*(IOUserClient **)(param_1 + 0xf0),
                       (task *)param_1);
    return uVar1;
  }
  return 0xe00002bc;
}



// ========== startEncoder2024 at fffffe00095ce048 ==========

/* AppleJPEGDriverUserClient::startEncoder2024(OSObject*, void*, IOExternalMethodArguments*) */

undefined8
AppleJPEGDriverUserClient::startEncoder2024
          (OSObject *param_1,void *param_2,IOExternalMethodArguments *param_3)

{
  undefined8 uVar1;
  
  if (*(_AppleJPEGDriverIOStruct2024 **)(param_1 + 0xe0) != (_AppleJPEGDriverIOStruct2024 *)0x0) {
    uVar1 = AppleJPEGDriver::startEncoder2024
                      (*(_AppleJPEGDriverIOStruct2024 **)(param_1 + 0xe0),
                       *(_AppleJPEGDriverIOStruct2024 **)(param_3 + 0x30),
                       *(ipc_port **)(param_3 + 0x58),*(IOUserClient **)(param_1 + 0xf0),
                       (task *)param_1);
    return uVar1;
  }
  return 0xe00002bc;
}



// ========== startDecoder2024 at fffffe00095ce07c ==========

/* AppleJPEGDriverUserClient::startDecoder2024(OSObject*, void*, IOExternalMethodArguments*) */

undefined8
AppleJPEGDriverUserClient::startDecoder2024
          (OSObject *param_1,void *param_2,IOExternalMethodArguments *param_3)

{
  undefined8 uVar1;
  
  if (*(_AppleJPEGDriverIOStruct2024 **)(param_1 + 0xe0) != (_AppleJPEGDriverIOStruct2024 *)0x0) {
    uVar1 = AppleJPEGDriver::startDecoder2024
                      (*(_AppleJPEGDriverIOStruct2024 **)(param_1 + 0xe0),
                       *(_AppleJPEGDriverIOStruct2024 **)(param_3 + 0x30),
                       *(ipc_port **)(param_3 + 0x58),*(IOUserClient **)(param_1 + 0xf0),
                       (task *)param_1);
    return uVar1;
  }
  return 0xe00002bc;
}



// ========== externalMethod at fffffe00095ce108 ==========

/* WARNING: Control flow encountered bad instruction data */
/* AppleJPEGDriverUserClient::externalMethod(unsigned int, IOExternalMethodArgumentsOpaque*) */

void AppleJPEGDriverUserClient::externalMethod
               (uint param_1,IOExternalMethodArgumentsOpaque *param_2)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ========== _startDecoder at fffffe00095ce208 ==========

/* AppleJPEGDriverUserClient::_startDecoder(_AppleJPEGDriverIOStruct*, _AppleJPEGDriverIOStruct*) */

undefined8 __thiscall
AppleJPEGDriverUserClient::_startDecoder
          (AppleJPEGDriverUserClient *this,_AppleJPEGDriverIOStruct *param_1,
          _AppleJPEGDriverIOStruct *param_2)

{
  undefined8 uVar1;
  
  if (*(_AppleJPEGDriverIOStruct **)(this + 0xe0) != (_AppleJPEGDriverIOStruct *)0x0) {
    uVar1 = AppleJPEGDriver::startDecoder
                      (*(_AppleJPEGDriverIOStruct **)(this + 0xe0),param_1,(ipc_port *)param_2,
                       *(IOUserClient **)(this + 0xf0),(task *)this);
    return uVar1;
  }
  return 0xe00002bc;
}



// ========== _startEncoder at fffffe00095ce230 ==========

/* AppleJPEGDriverUserClient::_startEncoder(_AppleJPEGDriverIOStruct*, _AppleJPEGDriverIOStruct*) */

undefined8 __thiscall
AppleJPEGDriverUserClient::_startEncoder
          (AppleJPEGDriverUserClient *this,_AppleJPEGDriverIOStruct *param_1,
          _AppleJPEGDriverIOStruct *param_2)

{
  undefined8 uVar1;
  
  if (*(_AppleJPEGDriverIOStruct **)(this + 0xe0) != (_AppleJPEGDriverIOStruct *)0x0) {
    uVar1 = AppleJPEGDriver::startEncoder
                      (*(_AppleJPEGDriverIOStruct **)(this + 0xe0),param_1,(ipc_port *)param_2,
                       *(IOUserClient **)(this + 0xf0),(task *)this);
    return uVar1;
  }
  return 0xe00002bc;
}



// ========== _startEncoderExt at fffffe00095ce258 ==========

/* AppleJPEGDriverUserClient::_startEncoderExt(_AppleJPEGDriverIOStructExt*,
   _AppleJPEGDriverIOStructExt*) */

undefined8 __thiscall
AppleJPEGDriverUserClient::_startEncoderExt
          (AppleJPEGDriverUserClient *this,_AppleJPEGDriverIOStructExt *param_1,
          _AppleJPEGDriverIOStructExt *param_2)

{
  undefined8 uVar1;
  
  if (*(_AppleJPEGDriverIOStructExt **)(this + 0xe0) != (_AppleJPEGDriverIOStructExt *)0x0) {
    uVar1 = AppleJPEGDriver::startEncoderExt
                      (*(_AppleJPEGDriverIOStructExt **)(this + 0xe0),param_1,(ipc_port *)param_2,
                       *(IOUserClient **)(this + 0xf0),(task *)this);
    return uVar1;
  }
  return 0xe00002bc;
}



// ========== _startDecoderExt at fffffe00095ce280 ==========

/* AppleJPEGDriverUserClient::_startDecoderExt(_AppleJPEGDriverIOStructExt*,
   _AppleJPEGDriverIOStructExt*) */

undefined8 __thiscall
AppleJPEGDriverUserClient::_startDecoderExt
          (AppleJPEGDriverUserClient *this,_AppleJPEGDriverIOStructExt *param_1,
          _AppleJPEGDriverIOStructExt *param_2)

{
  undefined8 uVar1;
  
  if (*(_AppleJPEGDriverIOStructExt **)(this + 0xe0) != (_AppleJPEGDriverIOStructExt *)0x0) {
    uVar1 = AppleJPEGDriver::startDecoderExt
                      (*(_AppleJPEGDriverIOStructExt **)(this + 0xe0),param_1,(ipc_port *)param_2,
                       *(IOUserClient **)(this + 0xf0),(task *)this);
    return uVar1;
  }
  return 0xe00002bc;
}



// ========== _startEncoder2024 at fffffe00095ce2a8 ==========

/* AppleJPEGDriverUserClient::_startEncoder2024(_AppleJPEGDriverIOStruct2024*,
   _AppleJPEGDriverIOStruct2024*) */

undefined8 __thiscall
AppleJPEGDriverUserClient::_startEncoder2024
          (AppleJPEGDriverUserClient *this,_AppleJPEGDriverIOStruct2024 *param_1,
          _AppleJPEGDriverIOStruct2024 *param_2)

{
  undefined8 uVar1;
  
  if (*(_AppleJPEGDriverIOStruct2024 **)(this + 0xe0) != (_AppleJPEGDriverIOStruct2024 *)0x0) {
    uVar1 = AppleJPEGDriver::startEncoder2024
                      (*(_AppleJPEGDriverIOStruct2024 **)(this + 0xe0),param_1,(ipc_port *)param_2,
                       *(IOUserClient **)(this + 0xf0),(task *)this);
    return uVar1;
  }
  return 0xe00002bc;
}



// ========== _startDecoder2024 at fffffe00095ce2d0 ==========

/* AppleJPEGDriverUserClient::_startDecoder2024(_AppleJPEGDriverIOStruct2024*,
   _AppleJPEGDriverIOStruct2024*) */

undefined8 __thiscall
AppleJPEGDriverUserClient::_startDecoder2024
          (AppleJPEGDriverUserClient *this,_AppleJPEGDriverIOStruct2024 *param_1,
          _AppleJPEGDriverIOStruct2024 *param_2)

{
  undefined8 uVar1;
  
  if (*(_AppleJPEGDriverIOStruct2024 **)(this + 0xe0) != (_AppleJPEGDriverIOStruct2024 *)0x0) {
    uVar1 = AppleJPEGDriver::startDecoder2024
                      (*(_AppleJPEGDriverIOStruct2024 **)(this + 0xe0),param_1,(ipc_port *)param_2,
                       *(IOUserClient **)(this + 0xf0),(task *)this);
    return uVar1;
  }
  return 0xe00002bc;
}



// ========== startDecoderGated at fffffe00095d10b4 ==========

/* AppleJPEGHal::startDecoderGated(ajpeg_setup_t*) */

undefined8 __thiscall AppleJPEGHal::startDecoderGated(AppleJPEGHal *this,ajpeg_setup_t *param_1)

{
  undefined8 uVar1;
  
  func_0xfffffe000b963288();
  *(undefined2 *)(this + 0xd1) = 0;
  *(undefined4 *)(this + 0x104) = 0;
  *(undefined8 *)(this + 0xf8) = 0;
  this[0xe8] = (AppleJPEGHal)0x0;
  this[0x100] = (AppleJPEGHal)0x0;
  *(undefined8 *)(this + 0xec) = 0xbabefacebabeface;
  func_0xfffffe000bd298dc
            (0x2bc70808,*(undefined4 *)(this + 0x88),*(undefined4 *)(param_1 + 0x10),0,0,0);
  func_0xfffffe000bd298dc
            (0x6c70808,*(undefined4 *)(this + 0x88),*(undefined4 *)(param_1 + 0x10),0,0,0);
  uVar1 = AppleJPEGWrapperControl::decoderHWSetup
                    (*(AppleJPEGWrapperControl **)(this + 0x90),param_1);
  if ((int)uVar1 == 0) {
    *(undefined4 *)(param_1 + 0x6c) = 0;
    func_0xfffffe000bd298dc
              (0x2bc70828,*(undefined4 *)(this + 0x88),*(undefined4 *)(param_1 + 0x10),0,0,0);
    func_0xfffffe000bd298dc
              (0x6c70828,*(undefined4 *)(this + 0x88),*(undefined4 *)(param_1 + 0x10),0,0,0);
    func_0xfffffe000b7a4fe8(param_1 + 0xa8);
    (**(code **)(**(long **)(this + 0x90) + 0x20))(*(long **)(this + 0x90),1);
    (**(code **)(**(long **)(this + 0x90) + 0x30))(*(long **)(this + 0x90),1);
  }
  else {
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: * %s : codec %d failed in decoderHWSetup return 0x%x");
  }
  return uVar1;
}



// ========== startEncoderGated at fffffe00095d1248 ==========

/* AppleJPEGHal::startEncoderGated(ajpeg_setup_t*) */

undefined8 __thiscall AppleJPEGHal::startEncoderGated(AppleJPEGHal *this,ajpeg_setup_t *param_1)

{
  undefined8 uVar1;
  
  func_0xfffffe000b963288();
  *(undefined2 *)(this + 0xd1) = 0;
  *(undefined4 *)(this + 0x104) = 0;
  *(undefined8 *)(this + 0xf8) = 0;
  this[0xe8] = (AppleJPEGHal)0x0;
  this[0x100] = (AppleJPEGHal)0x0;
  *(undefined8 *)(this + 0xec) = 0xbabefacebabeface;
  uVar1 = AppleJPEGWrapperControl::encoderHWSetup
                    (*(AppleJPEGWrapperControl **)(this + 0x90),param_1);
  if ((int)uVar1 == 0) {
    func_0xfffffe000bd298dc
              (0x6c70c08,*(undefined4 *)(this + 0x88),*(undefined4 *)(param_1 + 0x10),0,0,0);
    func_0xfffffe000bd298dc
              (0x2bc70c08,*(undefined4 *)(this + 0x88),*(undefined4 *)(param_1 + 0x10),0,0,0);
    *(undefined4 *)(param_1 + 0x6c) = 0;
    func_0xfffffe000bd298dc
              (0x6c70c28,*(undefined4 *)(this + 0x88),*(undefined4 *)(param_1 + 0x10),0,0,0);
    func_0xfffffe000bd298dc
              (0x2bc70c28,*(undefined4 *)(this + 0x88),*(undefined4 *)(param_1 + 0x10),0,0,0);
    func_0xfffffe000b7a4fe8(param_1 + 0xa8);
    (**(code **)(**(long **)(this + 0x90) + 0x20))(*(long **)(this + 0x90),1);
    (**(code **)(**(long **)(this + 0x90) + 0x30))(*(long **)(this + 0x90),1);
  }
  else {
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: * %s : codec %d failed in decoderHWSetup return 0x%x");
  }
  return uVar1;
}



// ========== ajpeg_driver_check_setup_decode at fffffe00095d49c8 ==========

/* AppleJPEGWrapperControlV11::ajpeg_driver_check_setup_decode(ajpeg_setup_t*) */

undefined8 __thiscall
AppleJPEGWrapperControlV11::ajpeg_driver_check_setup_decode
          (AppleJPEGWrapperControlV11 *this,ajpeg_setup_t *param_1)

{
  int iVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  undefined8 uVar5;
  
  iVar1 = *(int *)(param_1 + 0xd8);
  if (iVar1 < 5) {
    uVar2 = *(uint *)(param_1 + 0xd0);
    if (uVar2 < 8) {
      iVar3 = *(int *)(param_1 + 0xd4);
      uVar4 = 1 << (ulong)(uVar2 & 0x1f);
      if ((uVar4 & 7) == 0) {
        if ((uVar4 & 0xd0) == 0) {
          if (1 < iVar3) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Decode Submode %d at line %d\n"
                      );
            return 0xe00002bc;
          }
        }
        else if (iVar3 != 0) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Decode Submode %d at line %d\n"
                    );
          return 0xe00002bc;
        }
      }
      else if (0 < iVar3) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Decode Submode %d at line %d\n"
                  );
        return 0xe00002bc;
      }
      if (uVar2 == 4) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle any IMG_YUV10_444_1P\n"
                  );
      }
      else if (uVar2 == 7) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle any IMG_RGB101010_1P\n"
                  );
      }
      else if ((iVar1 == 1) && (uVar2 == 0)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle CMP_YUV_422 to IMG_YUV_444_2P\n"
                  );
      }
      else if ((iVar1 == 3) && (uVar2 == 0)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle CMP_YUV_420 to IMG_YUV_444_2P\n"
                  );
      }
      else if ((iVar1 == 2) && (uVar2 == 0)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle CMP_YUV_411 to IMG_YUV_444_2P\n"
                  );
      }
      else {
        if ((*(int *)(param_1 + 0xcc) == 0) &&
           ((8 < *(uint *)(param_1 + 0x138) ||
            ((1 << (ulong)(*(uint *)(param_1 + 0x138) & 0x1f) & 0x116U) == 0)))) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal scale factor %d\n");
          return 0xe00002bc;
        }
        if ((*(int *)(param_1 + 300) != 0) || (*(int *)(param_1 + 0x1b4) != 0)) {
          if ((*(uint *)(param_1 + 0xe8) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p0 address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
          if ((*(uint *)(param_1 + 0xf0) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p1 address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
          if ((*(uint *)(param_1 + 0x1d0) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p0 metadata base address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
          if ((*(uint *)(param_1 + 0x1d8) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p1 metadata base address address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
        }
        uVar5 = 0;
      }
    }
    else {
      uVar5 = 0xe00002bc;
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : BAD IMAGE Decode MODE %x at line %d\n"
                );
    }
  }
  else {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: decode codec=%d\n");
  }
  return uVar5;
}



// ========== ajpeg_driver_check_setup_decode at fffffe00095d4da8 ==========

/* non-virtual thunk to AppleJPEGWrapperControlV11::ajpeg_driver_check_setup_decode(ajpeg_setup_t*)
    */

void __thiscall
AppleJPEGWrapperControlV11::ajpeg_driver_check_setup_decode
          (AppleJPEGWrapperControlV11 *this,ajpeg_setup_t *param_1)

{
  ajpeg_driver_check_setup_decode(this,param_1);
  return;
}



// ========== ajpeg_driver_check_setup_encode at fffffe00095d4db0 ==========

/* AppleJPEGWrapperControlV11::ajpeg_driver_check_setup_encode(ajpeg_setup_t*) */

undefined8 __thiscall
AppleJPEGWrapperControlV11::ajpeg_driver_check_setup_encode
          (AppleJPEGWrapperControlV11 *this,ajpeg_setup_t *param_1)

{
  int iVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  undefined8 uVar5;
  
  iVar1 = *(int *)(param_1 + 0xd8);
  if (iVar1 < 5) {
    uVar2 = *(uint *)(param_1 + 0xd0);
    if (uVar2 < 8) {
      iVar3 = *(int *)(param_1 + 0xd4);
      uVar4 = 1 << (ulong)(uVar2 & 0x1f);
      if ((uVar4 & 7) == 0) {
        if ((uVar4 & 0xd0) == 0) {
          if (1 < iVar3) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Encode Submode %d at line %d\n"
                      );
            return 0xe00002bc;
          }
        }
        else if (iVar3 != 0) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Encode Submode %d at line %d\n"
                    );
          return 0xe00002bc;
        }
      }
      else if (1 < iVar3) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Encode Submode %d at line %d\n"
                  );
        return 0xe00002bc;
      }
      if (iVar1 == 2) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle any CMP_YUV_411\n"
                  );
      }
      else if ((iVar1 == 0) && (uVar2 == 1)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_422_2P to CMP_YUV_444\n"
                  );
      }
      else if ((iVar1 == 0) && (uVar2 == 2)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_420_2P to CMP_YUV_444\n"
                  );
      }
      else if ((iVar1 == 0) && (uVar2 == 3)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_422_1P to CMP_YUV_444\n"
                  );
      }
      else if ((iVar1 == 1) && (uVar2 == 2)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_420_2P to CMP_YUV_422\n"
                  );
      }
      else if (*(int *)(param_1 + 0x138) == 1) {
        if ((*(int *)(param_1 + 300) != 0) || (*(int *)(param_1 + 0x1b4) != 0)) {
          if ((*(uint *)(param_1 + 0xe8) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p0 address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
          if ((*(uint *)(param_1 + 0xf0) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p1 address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
          if ((*(uint *)(param_1 + 0x1d0) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p0 metadata base address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
          if ((*(uint *)(param_1 + 0x1d8) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p1 metadata base address address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
        }
        if (((*(uint *)(param_1 + 0xe0) & 0xffff0000) == 0) && (*(uint *)(param_1 + 0xe4) < 0x10000)
           ) {
          uVar5 = 0;
        }
        else {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal width and height setting, pixel_width_x: %d, pixel_height_y: %d\n"
                    );
          uVar5 = 0;
        }
      }
      else {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal scale factor %d\n");
      }
    }
    else {
      uVar5 = 0xe00002bc;
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : BAD IMAGE Encode MODE %x at line %d\n"
                );
    }
  }
  else {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: encode codec=%d\n");
  }
  return uVar5;
}



// ========== ajpeg_driver_check_setup_encode at fffffe00095d51bc ==========

/* non-virtual thunk to AppleJPEGWrapperControlV11::ajpeg_driver_check_setup_encode(ajpeg_setup_t*)
    */

void __thiscall
AppleJPEGWrapperControlV11::ajpeg_driver_check_setup_encode
          (AppleJPEGWrapperControlV11 *this,ajpeg_setup_t *param_1)

{
  ajpeg_driver_check_setup_encode(this,param_1);
  return;
}



// ========== ajpeg_drv_set_pointers at fffffe00095d53d8 ==========

/* AppleJPEGWrapperControlV11::ajpeg_drv_set_pointers(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlV11::ajpeg_drv_set_pointers
          (AppleJPEGWrapperControlV11 *this,ajpeg_setup_t *param_1)

{
  uint uVar1;
  long lVar2;
  
  lVar2 = *(long *)(this + 0x18);
  *(undefined4 *)(lVar2 + 0x90) = *(undefined4 *)(param_1 + 0xe8);
  *(undefined4 *)(lVar2 + 0xa0) = *(undefined4 *)(param_1 + 0xf0);
  uVar1 = *(uint *)(param_1 + 0xf8);
  if (*(int *)(param_1 + 0xcc) != 0) {
    uVar1 = *(uint *)(param_1 + 0xf8) | 7;
  }
  *(uint *)(lVar2 + 0xb0) = uVar1;
  *(undefined4 *)(lVar2 + 0xc0) = *(undefined4 *)(param_1 + 0x100);
  *(undefined4 *)(lVar2 + 0xd0) = *(undefined4 *)(param_1 + 0x108);
  *(undefined4 *)(lVar2 + 0xe0) = *(undefined4 *)(param_1 + 0x110);
  *(undefined4 *)(lVar2 + 0x94) = *(undefined4 *)(param_1 + 0xec);
  *(undefined4 *)(lVar2 + 0xa4) = *(undefined4 *)(param_1 + 0xf4);
  *(undefined4 *)(lVar2 + 0xb4) = *(undefined4 *)(param_1 + 0xfc);
  *(undefined4 *)(lVar2 + 0xc4) = *(undefined4 *)(param_1 + 0x104);
  *(undefined4 *)(lVar2 + 0xd4) = *(undefined4 *)(param_1 + 0x10c);
  *(undefined4 *)(lVar2 + 0xe4) = *(undefined4 *)(param_1 + 0x114);
  *(undefined4 *)(lVar2 + 0x74) = *(undefined4 *)(param_1 + 0x118);
  *(undefined4 *)(lVar2 + 0x88) = *(undefined4 *)(param_1 + 0x11c);
  return;
}



// ========== ajpeg_drv_set_pointers at fffffe00095d5464 ==========

/* non-virtual thunk to AppleJPEGWrapperControlV11::ajpeg_drv_set_pointers(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlV11::ajpeg_drv_set_pointers
          (AppleJPEGWrapperControlV11 *this,ajpeg_setup_t *param_1)

{
  ajpeg_drv_set_pointers(this + -0x10,param_1);
  return;
}



// ========== ajpeg_drv_set_image_boundary at fffffe00095d5580 ==========

/* AppleJPEGWrapperControlV11::ajpeg_drv_set_image_boundary(ajpeg_setup_t*) */

undefined8 __thiscall
AppleJPEGWrapperControlV11::ajpeg_drv_set_image_boundary
          (AppleJPEGWrapperControlV11 *this,ajpeg_setup_t *param_1)

{
  uint uVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  uint uVar5;
  bool bVar6;
  uint uVar7;
  uint uVar8;
  uint uVar9;
  uint uVar10;
  long lVar11;
  undefined8 uVar12;
  
  iVar3 = *(int *)(param_1 + 0xd0);
  uVar4 = *(uint *)(param_1 + 0x138);
  uVar7 = 0;
  if (uVar4 != 0) {
    uVar7 = ((uVar4 - 1) + *(int *)(param_1 + 0xe0)) / uVar4;
  }
  uVar8 = 1;
  uVar5 = 0;
  if (uVar4 != 0) {
    uVar5 = ((uVar4 - 1) + *(int *)(param_1 + 0xe4)) / uVar4;
  }
  if (iVar3 < 4) {
    uVar4 = uVar7 + 1 & 0xfffffffe;
    bVar6 = iVar3 != 3;
    uVar8 = 0;
    if (bVar6) {
      uVar8 = uVar7;
    }
    uVar2 = 0;
    if (bVar6) {
      uVar2 = uVar5;
    }
    uVar1 = uVar7 * 2 + 2 & 0xfffffffc;
    if (bVar6) {
      uVar1 = uVar7;
    }
    uVar10 = uVar5 + 1 >> 1;
    uVar9 = uVar4;
    if (iVar3 != 2) {
      uVar10 = uVar2;
      uVar9 = uVar8;
    }
    uVar2 = uVar7;
    uVar8 = 1;
    if (iVar3 != 2) {
      uVar2 = uVar1;
      uVar8 = (uint)bVar6;
    }
    if (iVar3 != 1) {
      uVar4 = uVar7;
    }
    uVar1 = uVar7 * 2;
    if (iVar3 != 0) {
      uVar1 = uVar4;
    }
    if (iVar3 < 2) {
      uVar8 = 1;
      uVar2 = uVar7;
      uVar10 = uVar5;
      uVar9 = uVar1;
    }
    bVar6 = iVar3 == 3;
    uVar7 = uVar2;
    goto code_r0xfffffe00095d5690;
  }
  if (iVar3 - 4U < 2) {
LAB_fffffe00095d5664:
    uVar7 = uVar7 << 2;
  }
  else {
    if (iVar3 != 6) {
      if (iVar3 != 7) {
        bVar6 = false;
        uVar10 = uVar5;
        uVar9 = uVar7;
        goto code_r0xfffffe00095d5690;
      }
      goto LAB_fffffe00095d5664;
    }
    uVar7 = uVar7 << 1;
  }
  uVar8 = 0;
  bVar6 = true;
  uVar10 = 0;
  uVar9 = 0;
code_r0xfffffe00095d5690:
  lVar11 = *(long *)(this + 0x18);
  *(uint *)(lVar11 + 0x58) = uVar8;
  *(uint *)(lVar11 + 100) = uVar7 - 1;
  *(uint *)(lVar11 + 0x68) = uVar5 - 1;
  *(uint *)(lVar11 + 0x78) = uVar9 - 1;
  *(uint *)(lVar11 + 0x7c) = uVar10 - 1;
  uVar4 = uVar5 * uVar7 * 3;
  if (uVar4 < 0x3000001) {
    uVar4 = 0x3000000;
  }
  if (0x7ed6b3ff < uVar4) {
    uVar4 = 0x7ed6b400;
  }
  *(uint *)(lVar11 + 0x1c0) = uVar4;
  if (*(uint *)(param_1 + 0x118) < uVar7) {
    uVar12 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: %s: ERROR: Width larger than stride, P0: %x > %x\n");
  }
  else if ((bVar6) || (uVar9 <= *(uint *)(param_1 + 0x11c))) {
    uVar12 = 0;
  }
  else {
    uVar12 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: %s: ERROR: Width larger than stride, P1: %x > %x\n");
  }
  return uVar12;
}



// ========== ajpeg_drv_set_image_boundary at fffffe00095d57ac ==========

/* non-virtual thunk to AppleJPEGWrapperControlV11::ajpeg_drv_set_image_boundary(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlV11::ajpeg_drv_set_image_boundary
          (AppleJPEGWrapperControlV11 *this,ajpeg_setup_t *param_1)

{
  ajpeg_drv_set_image_boundary(this + -0x10,param_1);
  return;
}



// ========== ajpeg_driver_check_setup_decode at fffffe00095d7d50 ==========

/* AppleJPEGWrapperControlV8::ajpeg_driver_check_setup_decode(ajpeg_setup_t*) */

undefined8 __thiscall
AppleJPEGWrapperControlV8::ajpeg_driver_check_setup_decode
          (AppleJPEGWrapperControlV8 *this,ajpeg_setup_t *param_1)

{
  int iVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  undefined8 uVar5;
  
  iVar1 = *(int *)(param_1 + 0xd8);
  if (iVar1 < 5) {
    uVar2 = *(uint *)(param_1 + 0xd0);
    if (uVar2 < 8) {
      iVar3 = *(int *)(param_1 + 0xd4);
      uVar4 = 1 << (ulong)(uVar2 & 0x1f);
      if ((uVar4 & 7) == 0) {
        if ((uVar4 & 0xd0) == 0) {
          if (1 < iVar3) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Decode Submode %d at line %d\n"
                      );
            return 0xe00002bc;
          }
        }
        else if (iVar3 != 0) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Decode Submode %d at line %d\n"
                    );
          return 0xe00002bc;
        }
      }
      else if (0 < iVar3) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Decode Submode %d at line %d\n"
                  );
        return 0xe00002bc;
      }
      if (uVar2 == 4) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle any IMG_YUV10_444_1P\n"
                  );
      }
      else if (uVar2 == 7) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle any IMG_RGB101010_1P\n"
                  );
      }
      else if ((iVar1 == 1) && (uVar2 == 0)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle CMP_YUV_422 to IMG_YUV_444_2P\n"
                  );
      }
      else if ((iVar1 == 3) && (uVar2 == 0)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle CMP_YUV_420 to IMG_YUV_444_2P\n"
                  );
      }
      else if ((iVar1 == 2) && (uVar2 == 0)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle CMP_YUV_411 to IMG_YUV_444_2P\n"
                  );
      }
      else {
        if ((*(int *)(param_1 + 0xcc) == 0) &&
           ((8 < *(uint *)(param_1 + 0x138) ||
            ((1 << (ulong)(*(uint *)(param_1 + 0x138) & 0x1f) & 0x116U) == 0)))) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal scale factor %d\n");
          return 0xe00002bc;
        }
        if ((*(int *)(param_1 + 300) != 0) || (*(int *)(param_1 + 0x1b4) != 0)) {
          if ((*(uint *)(param_1 + 0xe8) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p0 address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
          if ((*(uint *)(param_1 + 0xf0) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p1 address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
          if ((*(uint *)(param_1 + 0x1d0) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p0 metadata base address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
          if ((*(uint *)(param_1 + 0x1d8) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p1 metadata base address address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
        }
        uVar5 = 0;
      }
    }
    else {
      uVar5 = 0xe00002bc;
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : BAD IMAGE Decode MODE %x at line %d\n"
                );
    }
  }
  else {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: decode codec=%d\n");
  }
  return uVar5;
}



// ========== ajpeg_driver_check_setup_decode at fffffe00095d8130 ==========

/* non-virtual thunk to AppleJPEGWrapperControlV8::ajpeg_driver_check_setup_decode(ajpeg_setup_t*)
    */

void __thiscall
AppleJPEGWrapperControlV8::ajpeg_driver_check_setup_decode
          (AppleJPEGWrapperControlV8 *this,ajpeg_setup_t *param_1)

{
  ajpeg_driver_check_setup_decode(this,param_1);
  return;
}



// ========== ajpeg_driver_check_setup_encode at fffffe00095d8138 ==========

/* AppleJPEGWrapperControlV8::ajpeg_driver_check_setup_encode(ajpeg_setup_t*) */

undefined8 __thiscall
AppleJPEGWrapperControlV8::ajpeg_driver_check_setup_encode
          (AppleJPEGWrapperControlV8 *this,ajpeg_setup_t *param_1)

{
  int iVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  undefined8 uVar5;
  
  iVar1 = *(int *)(param_1 + 0xd8);
  if (iVar1 < 5) {
    uVar2 = *(uint *)(param_1 + 0xd0);
    if (uVar2 < 8) {
      iVar3 = *(int *)(param_1 + 0xd4);
      uVar4 = 1 << (ulong)(uVar2 & 0x1f);
      if ((uVar4 & 7) == 0) {
        if ((uVar4 & 0xd0) == 0) {
          if (1 < iVar3) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Encode Submode %d at line %d\n"
                      );
            return 0xe00002bc;
          }
        }
        else if (iVar3 != 0) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Encode Submode %d at line %d\n"
                    );
          return 0xe00002bc;
        }
      }
      else if (1 < iVar3) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Encode Submode %d at line %d\n"
                  );
        return 0xe00002bc;
      }
      if (iVar1 == 2) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle any CMP_YUV_411\n"
                  );
      }
      else if ((iVar1 == 0) && (uVar2 == 1)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_422_2P to CMP_YUV_444\n"
                  );
      }
      else if ((iVar1 == 0) && (uVar2 == 2)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_420_2P to CMP_YUV_444\n"
                  );
      }
      else if ((iVar1 == 0) && (uVar2 == 3)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_422_1P to CMP_YUV_444\n"
                  );
      }
      else if ((iVar1 == 1) && (uVar2 == 2)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_420_2P to CMP_YUV_422\n"
                  );
      }
      else if (*(int *)(param_1 + 0x138) == 1) {
        if ((*(int *)(param_1 + 300) != 0) || (*(int *)(param_1 + 0x1b4) != 0)) {
          if ((*(uint *)(param_1 + 0xe8) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p0 address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
          if ((*(uint *)(param_1 + 0xf0) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p1 address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
          if ((*(uint *)(param_1 + 0x1d0) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p0 metadata base address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
          if ((*(uint *)(param_1 + 0x1d8) & 0x7f) != 0) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal rddma p1 metadata base address address at compress mode %d\n"
                      );
            return 0xe00002bc;
          }
        }
        if (((*(uint *)(param_1 + 0xe0) & 0xffff0000) == 0) && (*(uint *)(param_1 + 0xe4) < 0x10000)
           ) {
          uVar5 = 0;
        }
        else {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal width and height setting, pixel_width_x: %d, pixel_height_y: %d\n"
                    );
          uVar5 = 0;
        }
      }
      else {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal scale factor %d\n");
      }
    }
    else {
      uVar5 = 0xe00002bc;
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : BAD IMAGE Encode MODE %x at line %d\n"
                );
    }
  }
  else {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: encode codec=%d\n");
  }
  return uVar5;
}



// ========== ajpeg_driver_check_setup_encode at fffffe00095d8544 ==========

/* non-virtual thunk to AppleJPEGWrapperControlV8::ajpeg_driver_check_setup_encode(ajpeg_setup_t*)
    */

void __thiscall
AppleJPEGWrapperControlV8::ajpeg_driver_check_setup_encode
          (AppleJPEGWrapperControlV8 *this,ajpeg_setup_t *param_1)

{
  ajpeg_driver_check_setup_encode(this,param_1);
  return;
}



// ========== ajpeg_drv_set_pointers at fffffe00095d8760 ==========

/* AppleJPEGWrapperControlV8::ajpeg_drv_set_pointers(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlV8::ajpeg_drv_set_pointers
          (AppleJPEGWrapperControlV8 *this,ajpeg_setup_t *param_1)

{
  uint uVar1;
  long lVar2;
  
  lVar2 = *(long *)(this + 0x18);
  *(undefined4 *)(lVar2 + 0x90) = *(undefined4 *)(param_1 + 0xe8);
  *(undefined4 *)(lVar2 + 0xa0) = *(undefined4 *)(param_1 + 0xf0);
  uVar1 = *(uint *)(param_1 + 0xf8);
  if (*(int *)(param_1 + 0xcc) != 0) {
    uVar1 = *(uint *)(param_1 + 0xf8) | 7;
  }
  *(uint *)(lVar2 + 0xb0) = uVar1;
  *(undefined4 *)(lVar2 + 0xc0) = *(undefined4 *)(param_1 + 0x100);
  *(undefined4 *)(lVar2 + 0xd0) = *(undefined4 *)(param_1 + 0x108);
  *(undefined4 *)(lVar2 + 0xe0) = *(undefined4 *)(param_1 + 0x110);
  *(undefined4 *)(lVar2 + 0x94) = *(undefined4 *)(param_1 + 0xec);
  *(undefined4 *)(lVar2 + 0xa4) = *(undefined4 *)(param_1 + 0xf4);
  *(undefined4 *)(lVar2 + 0xb4) = *(undefined4 *)(param_1 + 0xfc);
  *(undefined4 *)(lVar2 + 0xc4) = *(undefined4 *)(param_1 + 0x104);
  *(undefined4 *)(lVar2 + 0xd4) = *(undefined4 *)(param_1 + 0x10c);
  *(undefined4 *)(lVar2 + 0xe4) = *(undefined4 *)(param_1 + 0x114);
  *(undefined4 *)(lVar2 + 0x74) = *(undefined4 *)(param_1 + 0x118);
  *(undefined4 *)(lVar2 + 0x88) = *(undefined4 *)(param_1 + 0x11c);
  return;
}



// ========== ajpeg_drv_set_pointers at fffffe00095d87ec ==========

/* non-virtual thunk to AppleJPEGWrapperControlV8::ajpeg_drv_set_pointers(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlV8::ajpeg_drv_set_pointers
          (AppleJPEGWrapperControlV8 *this,ajpeg_setup_t *param_1)

{
  ajpeg_drv_set_pointers(this + -0x10,param_1);
  return;
}



// ========== ajpeg_drv_set_image_boundary at fffffe00095d8908 ==========

/* AppleJPEGWrapperControlV8::ajpeg_drv_set_image_boundary(ajpeg_setup_t*) */

undefined8 __thiscall
AppleJPEGWrapperControlV8::ajpeg_drv_set_image_boundary
          (AppleJPEGWrapperControlV8 *this,ajpeg_setup_t *param_1)

{
  uint uVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  uint uVar5;
  bool bVar6;
  uint uVar7;
  uint uVar8;
  uint uVar9;
  uint uVar10;
  long lVar11;
  undefined8 uVar12;
  
  iVar3 = *(int *)(param_1 + 0xd0);
  uVar4 = *(uint *)(param_1 + 0x138);
  uVar7 = 0;
  if (uVar4 != 0) {
    uVar7 = ((uVar4 - 1) + *(int *)(param_1 + 0xe0)) / uVar4;
  }
  uVar8 = 1;
  uVar5 = 0;
  if (uVar4 != 0) {
    uVar5 = ((uVar4 - 1) + *(int *)(param_1 + 0xe4)) / uVar4;
  }
  if (iVar3 < 4) {
    uVar4 = uVar7 + 1 & 0xfffffffe;
    bVar6 = iVar3 != 3;
    uVar8 = 0;
    if (bVar6) {
      uVar8 = uVar7;
    }
    uVar2 = 0;
    if (bVar6) {
      uVar2 = uVar5;
    }
    uVar1 = uVar7 * 2 + 2 & 0xfffffffc;
    if (bVar6) {
      uVar1 = uVar7;
    }
    uVar10 = uVar5 + 1 >> 1;
    uVar9 = uVar4;
    if (iVar3 != 2) {
      uVar10 = uVar2;
      uVar9 = uVar8;
    }
    uVar2 = uVar7;
    uVar8 = 1;
    if (iVar3 != 2) {
      uVar2 = uVar1;
      uVar8 = (uint)bVar6;
    }
    if (iVar3 != 1) {
      uVar4 = uVar7;
    }
    uVar1 = uVar7 * 2;
    if (iVar3 != 0) {
      uVar1 = uVar4;
    }
    if (iVar3 < 2) {
      uVar8 = 1;
      uVar2 = uVar7;
      uVar10 = uVar5;
      uVar9 = uVar1;
    }
    bVar6 = iVar3 == 3;
    uVar7 = uVar2;
    goto code_r0xfffffe00095d8a18;
  }
  if (iVar3 - 4U < 2) {
LAB_fffffe00095d89ec:
    uVar7 = uVar7 << 2;
  }
  else {
    if (iVar3 != 6) {
      if (iVar3 != 7) {
        bVar6 = false;
        uVar10 = uVar5;
        uVar9 = uVar7;
        goto code_r0xfffffe00095d8a18;
      }
      goto LAB_fffffe00095d89ec;
    }
    uVar7 = uVar7 << 1;
  }
  uVar8 = 0;
  bVar6 = true;
  uVar10 = 0;
  uVar9 = 0;
code_r0xfffffe00095d8a18:
  lVar11 = *(long *)(this + 0x18);
  *(uint *)(lVar11 + 0x58) = uVar8;
  *(uint *)(lVar11 + 100) = uVar7 - 1;
  *(uint *)(lVar11 + 0x68) = uVar5 - 1;
  *(uint *)(lVar11 + 0x78) = uVar9 - 1;
  *(uint *)(lVar11 + 0x7c) = uVar10 - 1;
  uVar4 = uVar5 * uVar7 * 3;
  if (uVar4 < 0x3000001) {
    uVar4 = 0x3000000;
  }
  if (0x7ed6b3ff < uVar4) {
    uVar4 = 0x7ed6b400;
  }
  *(uint *)(lVar11 + 0x1c0) = uVar4;
  if (*(uint *)(param_1 + 0x118) < uVar7) {
    uVar12 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: %s: ERROR: Width larger than stride, P0: %x > %x\n");
  }
  else if ((bVar6) || (uVar9 <= *(uint *)(param_1 + 0x11c))) {
    uVar12 = 0;
  }
  else {
    uVar12 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: %s: ERROR: Width larger than stride, P1: %x > %x\n");
  }
  return uVar12;
}



// ========== ajpeg_drv_set_image_boundary at fffffe00095d8b34 ==========

/* non-virtual thunk to AppleJPEGWrapperControlV8::ajpeg_drv_set_image_boundary(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlV8::ajpeg_drv_set_image_boundary
          (AppleJPEGWrapperControlV8 *this,ajpeg_setup_t *param_1)

{
  ajpeg_drv_set_image_boundary(this + -0x10,param_1);
  return;
}



// ========== ajpeg_driver_check_setup_decode at fffffe00095dcc6c ==========

/* AppleJPEGWrapperControlLegacy::ajpeg_driver_check_setup_decode(ajpeg_setup_t*) */

undefined8 __thiscall
AppleJPEGWrapperControlLegacy::ajpeg_driver_check_setup_decode
          (AppleJPEGWrapperControlLegacy *this,ajpeg_setup_t *param_1)

{
  int iVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  undefined8 uVar5;
  
  iVar1 = *(int *)(param_1 + 0xd8);
  if (iVar1 < 5) {
    uVar2 = *(uint *)(param_1 + 0xd0);
    if (uVar2 < 8) {
      iVar3 = *(int *)(param_1 + 0xd4);
      uVar4 = 1 << (ulong)(uVar2 & 0x1f);
      if ((uVar4 & 7) == 0) {
        if ((uVar4 & 0xd0) == 0) {
          if (1 < iVar3) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Decode Submode %d at line %d\n"
                      );
            return 0xe00002bc;
          }
        }
        else if (iVar3 != 0) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Decode Submode %d at line %d\n"
                    );
          return 0xe00002bc;
        }
      }
      else if (0 < iVar3) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Decode Submode %d at line %d\n"
                  );
        return 0xe00002bc;
      }
      if (uVar2 == 4) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle any IMG_YUV10_444_1P\n"
                  );
      }
      else if (uVar2 == 7) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle any IMG_RGB101010_1P\n"
                  );
      }
      else if ((iVar1 == 1) && (uVar2 == 0)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle CMP_YUV_422 to IMG_YUV_444_2P\n"
                  );
      }
      else if ((iVar1 == 3) && (uVar2 == 0)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle CMP_YUV_420 to IMG_YUV_444_2P\n"
                  );
      }
      else if ((iVar1 == 2) && (uVar2 == 0)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Decode cannot handle CMP_YUV_411 to IMG_YUV_444_2P\n"
                  );
      }
      else {
        if ((*(int *)(param_1 + 0xcc) == 0) &&
           ((7 < *(int *)(param_1 + 0x138) - 1U ||
            ((0x8bU >> (ulong)(*(int *)(param_1 + 0x138) - 1U & 0x1f) & 1) == 0)))) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal scale factor %d\n");
          return 0xe00002bc;
        }
        uVar5 = 0;
      }
    }
    else {
      uVar5 = 0xe00002bc;
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : BAD IMAGE Decode MODE %x at line %d\n"
                );
    }
  }
  else {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: decode codec=%d\n");
  }
  return uVar5;
}



// ========== ajpeg_driver_check_setup_decode at fffffe00095dcf48 ==========

/* non-virtual thunk to
   AppleJPEGWrapperControlLegacy::ajpeg_driver_check_setup_decode(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlLegacy::ajpeg_driver_check_setup_decode
          (AppleJPEGWrapperControlLegacy *this,ajpeg_setup_t *param_1)

{
  ajpeg_driver_check_setup_decode(this,param_1);
  return;
}



// ========== ajpeg_driver_check_setup_encode at fffffe00095dcf50 ==========

/* AppleJPEGWrapperControlLegacy::ajpeg_driver_check_setup_encode(ajpeg_setup_t*) */

undefined8 __thiscall
AppleJPEGWrapperControlLegacy::ajpeg_driver_check_setup_encode
          (AppleJPEGWrapperControlLegacy *this,ajpeg_setup_t *param_1)

{
  int iVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  undefined8 uVar5;
  
  iVar1 = *(int *)(param_1 + 0xd8);
  if (iVar1 < 5) {
    uVar2 = *(uint *)(param_1 + 0xd0);
    if (uVar2 < 8) {
      iVar3 = *(int *)(param_1 + 0xd4);
      uVar4 = 1 << (ulong)(uVar2 & 0x1f);
      if ((uVar4 & 7) == 0) {
        if ((uVar4 & 0xd0) == 0) {
          if (1 < iVar3) {
            func_0xfffffe000bf41cc4
                      (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                       "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Encode Submode %d at line %d\n"
                      );
            return 0xe00002bc;
          }
        }
        else if (iVar3 != 0) {
          func_0xfffffe000bf41cc4
                    (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                     "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Encode Submode %d at line %d\n"
                    );
          return 0xe00002bc;
        }
      }
      else if (1 < iVar3) {
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal Encode Submode %d at line %d\n"
                  );
        return 0xe00002bc;
      }
      if (iVar1 == 2) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle any CMP_YUV_411\n"
                  );
      }
      else if ((iVar1 == 0) && (uVar2 == 1)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_422_2P to CMP_YUV_444\n"
                  );
      }
      else if ((iVar1 == 0) && (uVar2 == 2)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_420_2P to CMP_YUV_444\n"
                  );
      }
      else if ((iVar1 == 0) && (uVar2 == 3)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_422_1P to CMP_YUV_444\n"
                  );
      }
      else if ((iVar1 == 1) && (uVar2 == 2)) {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Encode cannot handle IMG_YUV_420_2P to CMP_YUV_422\n"
                  );
      }
      else if (*(int *)(param_1 + 0x138) == 1) {
        uVar5 = 0;
      }
      else {
        uVar5 = 0xe00002bc;
        func_0xfffffe000bf41cc4
                  (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                   "AppleJPEGDriver: FATAL ERROR: Check setup : Illegal scale factor %d\n");
      }
    }
    else {
      uVar5 = 0xe00002bc;
      func_0xfffffe000bf41cc4
                (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
                 "AppleJPEGDriver: FATAL ERROR: Check setup : BAD IMAGE Encode MODE %x at line %d\n"
                );
    }
  }
  else {
    uVar5 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: FATAL ERROR: encode codec=%d\n");
  }
  return uVar5;
}



// ========== ajpeg_driver_check_setup_encode at fffffe00095dd21c ==========

/* non-virtual thunk to
   AppleJPEGWrapperControlLegacy::ajpeg_driver_check_setup_encode(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlLegacy::ajpeg_driver_check_setup_encode
          (AppleJPEGWrapperControlLegacy *this,ajpeg_setup_t *param_1)

{
  ajpeg_driver_check_setup_encode(this,param_1);
  return;
}



// ========== ajpeg_drv_set_pointers at fffffe00095dd438 ==========

/* AppleJPEGWrapperControlLegacy::ajpeg_drv_set_pointers(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlLegacy::ajpeg_drv_set_pointers
          (AppleJPEGWrapperControlLegacy *this,ajpeg_setup_t *param_1)

{
  uint uVar1;
  long lVar2;
  
  lVar2 = *(long *)(this + 0x18);
  *(undefined4 *)(lVar2 + 0x8c) = *(undefined4 *)(param_1 + 0xe8);
  *(undefined4 *)(lVar2 + 0x90) = *(undefined4 *)(param_1 + 0xf0);
  uVar1 = *(uint *)(param_1 + 0xf8);
  if (*(int *)(param_1 + 0xcc) != 0) {
    uVar1 = *(uint *)(param_1 + 0xf8) | 7;
  }
  *(uint *)(lVar2 + 0x9c) = uVar1;
  *(undefined4 *)(lVar2 + 0xa0) = *(undefined4 *)(param_1 + 0x100);
  *(undefined4 *)(lVar2 + 0xa4) = *(undefined4 *)(param_1 + 0x108);
  *(undefined4 *)(lVar2 + 0xa8) = *(undefined4 *)(param_1 + 0x110);
  *(undefined4 *)(lVar2 + 0x74) = *(undefined4 *)(param_1 + 0x118);
  *(undefined4 *)(lVar2 + 0x88) = *(undefined4 *)(param_1 + 0x11c);
  return;
}



// ========== ajpeg_drv_set_pointers at fffffe00095dd494 ==========

/* non-virtual thunk to AppleJPEGWrapperControlLegacy::ajpeg_drv_set_pointers(ajpeg_setup_t*) */

void __thiscall
AppleJPEGWrapperControlLegacy::ajpeg_drv_set_pointers
          (AppleJPEGWrapperControlLegacy *this,ajpeg_setup_t *param_1)

{
  ajpeg_drv_set_pointers(this + -0x10,param_1);
  return;
}



// ========== ajpeg_drv_set_image_boundary at fffffe00095dd578 ==========

/* AppleJPEGWrapperControlLegacy::ajpeg_drv_set_image_boundary(ajpeg_setup_t*) */

undefined8 __thiscall
AppleJPEGWrapperControlLegacy::ajpeg_drv_set_image_boundary
          (AppleJPEGWrapperControlLegacy *this,ajpeg_setup_t *param_1)

{
  uint uVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  uint uVar5;
  bool bVar6;
  uint uVar7;
  uint uVar8;
  uint uVar9;
  uint uVar10;
  long lVar11;
  undefined8 uVar12;
  
  iVar3 = *(int *)(param_1 + 0xd0);
  uVar4 = *(uint *)(param_1 + 0x138);
  uVar7 = 0;
  if (uVar4 != 0) {
    uVar7 = ((uVar4 - 1) + *(int *)(param_1 + 0xe0)) / uVar4;
  }
  uVar8 = 1;
  uVar5 = 0;
  if (uVar4 != 0) {
    uVar5 = ((uVar4 - 1) + *(int *)(param_1 + 0xe4)) / uVar4;
  }
  if (iVar3 < 4) {
    uVar4 = uVar7 + 1 & 0xfffffffe;
    bVar6 = iVar3 != 3;
    uVar8 = 0;
    if (bVar6) {
      uVar8 = uVar7;
    }
    uVar2 = 0;
    if (bVar6) {
      uVar2 = uVar5;
    }
    uVar1 = uVar7 * 2 + 2 & 0xfffffffc;
    if (bVar6) {
      uVar1 = uVar7;
    }
    uVar10 = uVar5 + 1 >> 1;
    uVar9 = uVar4;
    if (iVar3 != 2) {
      uVar10 = uVar2;
      uVar9 = uVar8;
    }
    uVar2 = uVar7;
    uVar8 = 1;
    if (iVar3 != 2) {
      uVar2 = uVar1;
      uVar8 = (uint)bVar6;
    }
    if (iVar3 != 1) {
      uVar4 = uVar7;
    }
    uVar1 = uVar7 * 2;
    if (iVar3 != 0) {
      uVar1 = uVar4;
    }
    if (iVar3 < 2) {
      uVar8 = 1;
      uVar2 = uVar7;
      uVar10 = uVar5;
      uVar9 = uVar1;
    }
    bVar6 = iVar3 == 3;
    uVar7 = uVar2;
    goto code_r0xfffffe00095dd688;
  }
  if (iVar3 - 4U < 2) {
LAB_fffffe00095dd65c:
    uVar7 = uVar7 << 2;
  }
  else {
    if (iVar3 != 6) {
      if (iVar3 != 7) {
        bVar6 = false;
        uVar10 = uVar5;
        uVar9 = uVar7;
        goto code_r0xfffffe00095dd688;
      }
      goto LAB_fffffe00095dd65c;
    }
    uVar7 = uVar7 << 1;
  }
  uVar8 = 0;
  bVar6 = true;
  uVar10 = 0;
  uVar9 = 0;
code_r0xfffffe00095dd688:
  lVar11 = *(long *)(this + 0x18);
  *(uint *)(lVar11 + 0x58) = uVar8;
  *(uint *)(lVar11 + 100) = uVar7 - 1;
  *(uint *)(lVar11 + 0x68) = uVar5 - 1;
  *(uint *)(lVar11 + 0x78) = uVar9 - 1;
  *(uint *)(lVar11 + 0x7c) = uVar10 - 1;
  uVar4 = uVar5 * uVar7 * 3;
  if (uVar4 < 0x3000001) {
    uVar4 = 0x3000000;
  }
  if (0x7ed6b3ff < uVar4) {
    uVar4 = 0x7ed6b400;
  }
  *(uint *)(lVar11 + 0x184) = uVar4;
  if (*(uint *)(param_1 + 0x118) < uVar7) {
    uVar12 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: %s: ERROR: Width larger than stride, P0: %x > %x\n");
  }
  else if ((bVar6) || (uVar9 <= *(uint *)(param_1 + 0x11c))) {
    uVar12 = 0;
  }
  else {
    uVar12 = 0xe00002bc;
    func_0xfffffe000bf41cc4
              (&MACH_HEADER,PTR_DAT_fffffe00080eafd0,0,
               "AppleJPEGDriver: %s: ERROR: Width larger than stride, P1: %x > %x\n");
  }
  return uVar12;
}



// ========== ajpeg_drv_set_image_boundary at fffffe00095dd7a4 ==========

/* non-virtual thunk to AppleJPEGWrapperControlLegacy::ajpeg_drv_set_image_boundary(ajpeg_setup_t*)
    */

void __thiscall
AppleJPEGWrapperControlLegacy::ajpeg_drv_set_image_boundary
          (AppleJPEGWrapperControlLegacy *this,ajpeg_setup_t *param_1)

{
  ajpeg_drv_set_image_boundary(this + -0x10,param_1);
  return;
}



// ========== externalMethod at fffffe000cabd488 ==========

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOUserClient2022::externalMethod(unsigned int, IOExternalMethodArguments*,
   IOExternalMethodDispatch*, OSObject*, void*) */

void IOUserClient2022::externalMethod
               (uint param_1,IOExternalMethodArguments *param_2,IOExternalMethodDispatch *param_3,
               OSObject *param_4,void *param_5)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ========== newUserClient at fffffe000cabd630 ==========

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



// ========== newUserClient at fffffe000cabd638 ==========

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* IOService::newUserClient(task*, void*, unsigned int, IOUserClient**) */

void IOService::newUserClient(task *param_1,void *param_2,uint param_3,IOUserClient **param_4)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ========== externalMethod at fffffe000cabf488 ==========

/* WARNING: Control flow encountered bad instruction data */
/* IOUserClient2022::externalMethod(unsigned int, IOExternalMethodArguments*,
   IOExternalMethodDispatch*, OSObject*, void*) */

void IOUserClient2022::externalMethod
               (uint param_1,IOExternalMethodArguments *param_2,IOExternalMethodDispatch *param_3,
               OSObject *param_4,void *param_5)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ========== newUserClient at fffffe000cabf630 ==========

/* WARNING: Control flow encountered bad instruction data */
/* IOService::newUserClient(task*, void*, unsigned int, OSDictionary*, IOUserClient**) */

void IOService::newUserClient
               (task *param_1,void *param_2,uint param_3,OSDictionary *param_4,
               IOUserClient **param_5)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ========== newUserClient at fffffe000cabf638 ==========

/* WARNING: Control flow encountered bad instruction data */
/* IOService::newUserClient(task*, void*, unsigned int, IOUserClient**) */

void IOService::newUserClient(task *param_1,void *param_2,uint param_3,IOUserClient **param_4)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// Total functions decompiled: 60
