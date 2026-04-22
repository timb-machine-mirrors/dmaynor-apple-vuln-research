// CVMServer JIT/Signing/Compilation Functions
// Filtered for security-relevant code paths

// ============================================
// SECURITY-RELEVANT: _cvmsServerTerminate @ 0x100000b1c
// Size: 108 bytes, Params: 0
// ============================================

int _cvmsServerTerminate(void)

{
  code *pcVar1;
  int iVar2;
  long lVar3;
  ulong unaff_x30;
  
  _pthread_mutex_lock((pthread_mutex_t *)&DAT_100010010);
  for (lVar3 = DAT_100010060; lVar3 != 0; lVar3 = *(long *)(lVar3 + 0x10)) {
    if (((*(byte *)(lVar3 + 0x289) & 1) != 0) && (*(char *)(lVar3 + 0x2ba) != '\0')) {
      _cvmsWriteServiceCache(lVar3);
    }
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) == 0) {
    iVar2 = _pthread_mutex_unlock((pthread_mutex_t *)&DAT_100010010);
    return iVar2;
  }
                    /* WARNING: Does not return */
  pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100000b84);
  (*pcVar1)();
}



// ============================================
// SECURITY-RELEVANT: _cvmsWriteServiceCache @ 0x100000b88
// Size: 1280 bytes, Params: 0
// ============================================

void _cvmsWriteServiceCache(long *param_1)

{
  long *plVar1;
  int iVar2;
  int iVar3;
  void *pvVar4;
  FILE *pFVar5;
  size_t sVar6;
  FILE *pFVar7;
  size_t sVar8;
  size_t sVar9;
  undefined8 *puVar10;
  ulong uVar11;
  undefined8 *puVar12;
  long lVar13;
  long lVar14;
  long lVar15;
  long *plVar16;
  long *plVar17;
  long lVar18;
  undefined8 *puVar19;
  long local_4d8;
  long local_4d0;
  long lStack_4c8;
  long local_4c0;
  long local_4b8;
  size_t local_4b0;
  long lStack_4a8;
  undefined8 local_4a0;
  undefined8 uStack_498;
  undefined8 uStack_490;
  undefined8 uStack_488;
  undefined8 local_480;
  undefined4 uStack_474;
  char acStack_470 [1024];
  long local_70;
  
  local_70 = *(long *)PTR____stack_chk_guard_10000c4a8;
  if (((*(long *)param_1[4] != -1) && (*param_1 != -1)) && (param_1[1] != -1)) {
    lVar13 = param_1[7];
    _mkdir("/System/Library/Caches/com.apple.CVMS",0x1ed);
    _cvmsArchTypeString(*(undefined4 *)((long)param_1 + 0x28c));
    _snprintf(acStack_470,0x400,"/System/Library/Caches/com.apple.CVMS/%s.%s.%u.maps");
    if (*(char *)(param_1[4] + 0x77) == '\0') {
      lVar15 = *(long *)(lVar13 + 0x30);
      pvVar4 = (void *)_malloc_type_calloc(1,lVar15,0x100004077774924);
      if (lVar15 != 0) {
        lVar18 = 0;
        lVar14 = 0;
        do {
          if ((*(long *)(*(long *)(lVar13 + 0x28) + lVar18) != 0) &&
             (iVar2 = _cvmsRetainHeap(lVar13,lVar14), iVar2 != 0)) {
            *(undefined1 *)((long)pvVar4 + lVar14) = 1;
          }
          lVar14 = lVar14 + 1;
          lVar18 = lVar18 + 0x18;
        } while (lVar15 != lVar14);
      }
      pFVar5 = (FILE *)_openServiceCacheFile(acStack_470,1);
      if (pFVar5 != (FILE *)0x0) {
        sVar6 = _strlen(acStack_470);
        *(undefined4 *)((long)&uStack_474 + sVar6) = 0x61746164;
        acStack_470[sVar6] = '\0';
        pFVar7 = _fopen(acStack_470,"w");
        if (pFVar7 == (FILE *)0x0) {
          _fclose(pFVar5);
        }
        else {
          sVar8 = _strnlen((char *)param_1[0x53],0x400);
          sVar9 = _strnlen((char *)param_1[0x54],0x400);
          uVar11 = sVar9 + sVar8 + 1 & 0xfffffffffffffff8;
          sVar6 = uVar11 + 8;
          puVar10 = (undefined8 *)_malloc_type_malloc(uVar11 + 0x58,0x1000040d9c97d19);
          lVar14 = param_1[0x51];
          *(undefined4 *)(puVar10 + 7) = 0x13303bb;
          *(int *)((long)puVar10 + 0x3c) = (int)lVar14;
          *puVar10 = *(undefined8 *)param_1[4];
          lVar14 = *param_1;
          puVar10[2] = param_1[1];
          puVar10[1] = lVar14;
          puVar19 = puVar10 + 8;
          *puVar19 = 0x50000100000000;
          *(short *)(puVar10 + 9) = (short)sVar8 + 0x51;
          *(short *)((long)puVar10 + 0x4a) = (short)sVar6 + 0x50;
          puVar12 = puVar10 + 3;
          puVar10[4] = 0;
          *puVar12 = 0;
          puVar10[6] = 0;
          puVar10[5] = 0;
          _bzero(puVar10 + 10,sVar6);
          _strncpy((char *)(puVar10 + 10),(char *)param_1[0x53],sVar8 + 1);
          _strncpy((char *)((long)puVar10 + (ulong)*(ushort *)(puVar10 + 9)),(char *)param_1[0x54],
                   sVar9 + 1);
          _fseek(pFVar5,0x40,0);
          _fwrite(puVar19,4,1,pFVar5);
          _fflush(pFVar5);
          iVar2 = _fileno(pFVar5);
          _fcntl(iVar2,0x33);
          _fseek(pFVar5,0,0);
          _fwrite(puVar10,(ulong)*(ushort *)((long)puVar10 + 0x4a),1,pFVar5);
          lVar14 = 0;
          iVar2 = 0;
          lVar18 = 0;
          do {
            plVar16 = (long *)param_1[lVar14 + 9];
            plVar1 = param_1 + lVar14 + 9;
            while (plVar16 != (long *)0x0) {
              plVar17 = plVar16;
              if ((*(byte *)((long)plVar16 + 0x9d) | 2) != 3) {
                local_480 = 0;
                uStack_498 = 0;
                local_4a0 = 0;
                uStack_488 = 0;
                uStack_490 = 0;
                lStack_4a8 = 0;
                local_4b0 = 0;
                plVar17 = plVar1;
                if (*(char *)((long)pvVar4 + plVar16[8]) != '\0') {
                  lStack_4c8 = 0;
                  local_4d0 = 0;
                  local_4b8 = 0;
                  local_4c0 = 0;
                  local_4d8 = plVar16[7];
                  _cvmsHashDigestForData(&local_4d0,0,&local_4d8,plVar16 + 10,1);
                  plVar17 = plVar16;
                  if (((plVar16[0xb] == local_4d0) && (plVar16[0xc] == lStack_4c8)) &&
                     ((plVar16[0xd] == local_4c0 && (plVar16[0xe] == local_4b8)))) {
                    iVar2 = iVar2 + 1;
                    uStack_498 = plVar16[0x10];
                    local_4a0 = plVar16[0xf];
                    uStack_488 = plVar16[0x12];
                    uStack_490 = plVar16[0x11];
                    local_480 = CONCAT44(local_480._4_4_,*(undefined4 *)((long)plVar16 + 0xa4));
                    local_4b0 = plVar16[10];
                    plVar16[9] = lVar18;
                    lStack_4a8 = lVar18;
                    _fwrite(&local_4b0,0x38,1,pFVar5);
                    if (local_4b0 != 0) {
                      lVar18 = local_4b0 + lVar18;
                      _fwrite((void *)plVar16[7],local_4b0,1,pFVar7);
                    }
                  }
                }
              }
              plVar1 = plVar17;
              plVar16 = (long *)*plVar17;
            }
            lVar14 = lVar14 + 1;
          } while (lVar14 != 0x40);
          if (lVar15 != 0) {
            lVar14 = 0;
            do {
              if (*(char *)((long)pvVar4 + lVar14) != '\0') {
                _cvmsReleaseHeap(lVar13,lVar14);
              }
              lVar14 = lVar14 + 1;
            } while (lVar15 != lVar14);
          }
          _free(pvVar4);
          _fflush(pFVar7);
          iVar3 = _fileno(pFVar7);
          _fcntl(iVar3,0x33);
          _fclose(pFVar7);
          _cvmsFileCheckSum(acStack_470,puVar12);
          _fseek(pFVar5,0x18,0);
          _fwrite(puVar12,0x20,1,pFVar5);
          _fflush(pFVar5);
          iVar3 = _fileno(pFVar5);
          _fcntl(iVar3,0x33);
          *(int *)(puVar10 + 8) = iVar2;
          _fseek(pFVar5,0x40,0);
          _fwrite(puVar19,4,1,pFVar5);
          _fclose(pFVar5);
          *(undefined1 *)((long)param_1 + 0x2ba) = 0;
          _free(puVar10);
        }
      }
    }
  }
  if (*(long *)PTR____stack_chk_guard_10000c4a8 == local_70) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ============================================
// SECURITY-RELEVANT: _cvmsServerExit @ 0x100001088
// Size: 60 bytes, Params: 0
// ============================================

void _cvmsServerExit(void)

{
  long *plVar1;
  
  for (plVar1 = (long *)DAT_100010058; plVar1 != (long *)0x0; plVar1 = (long *)*plVar1) {
    if (*(char *)((long)plVar1 + 0xb2) != '\0') {
      _cvmsKillCompiler(plVar1);
    }
  }
                    /* WARNING: Subroutine does not return */
  _exit(0);
}



// ============================================
// SECURITY-RELEVANT: _cvmsKillCompiler @ 0x1000010c4
// Size: 156 bytes, Params: 0
// ============================================

void _cvmsKillCompiler(long param_1)

{
  undefined8 uVar1;
  undefined8 uVar2;
  long *plVar3;
  
  if (*(char *)(param_1 + 0xb2) != '\0') {
    uVar1 = _xpc_dictionary_create(0,0,0);
    _xpc_dictionary_set_int64(uVar1,"message",1);
    uVar2 = _my_xpc_connection_send_message_with_reply_sync(*(undefined8 *)(param_1 + 0x30),uVar1);
    _xpc_release(uVar1);
    _xpc_release(uVar2);
    *(undefined1 *)(param_1 + 0xb2) = 0;
  }
  if (*(char *)(param_1 + 0xb0) == '\0') {
    for (plVar3 = *(long **)(param_1 + 0x18); plVar3 != (long *)0x0; plVar3 = (long *)*plVar3) {
      *(undefined1 *)((long)plVar3 + 0xa6) = 0;
    }
    *(undefined1 *)(param_1 + 0xb0) = 1;
  }
  return;
}



// ============================================
// SECURITY-RELEVANT: _cvmsServerConnectionControl @ 0x1000011b8
// Size: 1984 bytes, Params: 0
// ============================================

undefined8 _cvmsServerConnectionControl(undefined8 param_1,int param_2,long param_3)

{
  int iVar1;
  FILE *pFVar2;
  long lVar3;
  short sVar4;
  short sVar5;
  long *plVar6;
  long lVar7;
  long *plVar8;
  undefined8 uVar9;
  long *plVar10;
  ulong uVar11;
  
  _pthread_mutex_lock((pthread_mutex_t *)&DAT_100010010);
  uVar9 = 0x212;
  if (param_2 < 4) {
    if (param_2 != 2) {
      if (param_2 == 3) {
        uVar9 = 0;
        DAT_100010075 = param_3 != 0;
      }
      goto LAB_100001948;
    }
    if (param_3 != 0) {
      pFVar2 = _fopen("/var/log/cvms.log","w");
      uVar9 = 0;
      if (pFVar2 == (FILE *)0x0) goto LAB_100001948;
      _fprintf_l(pFVar2,0,"CVMS Base Log, verbose = %s:\n");
      if (DAT_100010060 != 0) {
        sVar4 = 0;
        sVar5 = 0;
        lVar3 = DAT_100010060;
        do {
          *(short *)(lVar3 + 0x2b8) = sVar5;
          for (lVar7 = *(long *)(lVar3 + 0x40); lVar7 != 0; lVar7 = *(long *)(lVar7 + 0x18)) {
            *(short *)(lVar7 + 0xa4) = sVar4;
            sVar4 = sVar4 + 1;
          }
          sVar5 = sVar5 + 1;
          lVar3 = *(long *)(lVar3 + 0x10);
        } while (lVar3 != 0);
      }
      if (DAT_100010068 != (long *)0x0) {
        sVar4 = 0;
        plVar10 = DAT_100010068;
        do {
          *(short *)((long)plVar10 + 0x44) = sVar4;
          for (lVar3 = plVar10[3]; lVar3 != 0; lVar3 = *(long *)(lVar3 + 0x28)) {
          }
          _fprintf_l(pFVar2,0,
                     "[Pool %d]: Sig={type=%s, euid=%u}, heap_count=%lu, service_count=%d\n");
          _fprintf_l(pFVar2,0,"idx            address     size ref_count\n");
          if (plVar10[6] != 0) {
            uVar11 = 0;
            do {
              _fprintf_l(pFVar2,0,"%3lu 0x%016lX %8lu %9u\n");
              uVar11 = uVar11 + 1;
            } while (uVar11 < (ulong)plVar10[6]);
          }
          sVar4 = sVar4 + 1;
          plVar10 = (long *)*plVar10;
        } while (plVar10 != (long *)0x0);
      }
      if (DAT_100010058 != (long *)0x0) {
        sVar4 = 0;
        plVar10 = DAT_100010058;
        do {
          *(short *)((long)plVar10 + 0xb4) = sVar4;
          for (plVar6 = (long *)plVar10[3]; plVar6 != (long *)0x0; plVar6 = (long *)*plVar6) {
            plVar8 = plVar6 + 6;
            do {
              plVar8 = (long *)*plVar8;
            } while (plVar8 != (long *)0x0);
          }
          _fprintf_l(pFVar2,0,
                     "[Compiler %d]: Sig={type=%s, euid=%u}, thread_count=%d, connection_count=%d, instance=%d, %s\n"
                    );
          for (plVar6 = (long *)plVar10[3]; plVar6 != (long *)0x0; plVar6 = (long *)*plVar6) {
            plVar8 = plVar6 + 6;
            do {
              plVar8 = (long *)*plVar8;
            } while (plVar8 != (long *)0x0);
            _fprintf_l(pFVar2,0," [Thread %d, Compiler %d, Service %d]: connection_count=%d\n");
          }
          sVar4 = sVar4 + 1;
          plVar10 = (long *)*plVar10;
        } while (plVar10 != (long *)0x0);
      }
      if (DAT_100010060 != 0) {
        sVar4 = 0;
        lVar3 = DAT_100010060;
        do {
          *(short *)(lVar3 + 0x2b8) = sVar4;
          for (lVar7 = *(long *)(lVar3 + 0x40); lVar7 != 0; lVar7 = *(long *)(lVar7 + 0x18)) {
            plVar10 = (long *)(lVar7 + 0x30);
            do {
              plVar10 = (long *)*plVar10;
            } while (plVar10 != (long *)0x0);
          }
          _cvmsArchTypeString(*(undefined4 *)(lVar3 + 0x28c));
          _fprintf_l(pFVar2,0,
                     "[Service %d, Pool %d]: Sig={fw=%s, arch=%s, euid=%u}, thread_count=%d, connection_count=%d\n"
                    );
          for (lVar7 = *(long *)(lVar3 + 0x40); lVar7 != 0; lVar7 = *(long *)(lVar7 + 0x18)) {
            plVar10 = (long *)(lVar7 + 0x30);
            do {
              plVar10 = (long *)*plVar10;
            } while (plVar10 != (long *)0x0);
            _fprintf_l(pFVar2,0," [Thread %d, Compiler %d, Service %d]: connection_count=%d\n");
          }
          if (*(int *)(lVar3 + 0x278) != 0) {
            _fprintf_l(pFVar2,0,"Cached elements:\n");
            _fprintf_l(pFVar2,0,
                       "index ref_count cache_hits code_bytes bucket state %66s heap_index %18s\n");
            lVar7 = 0;
            do {
              for (plVar10 = *(long **)(lVar3 + 0x48 + lVar7 * 8); plVar10 != (long *)0x0;
                  plVar10 = (long *)*plVar10) {
                _fprintf_l(pFVar2,0,"%5d %9u %10u %10lu %6d %5s");
                _fprintf_l(pFVar2,0," 0x%016llX%016llX%016llX%016llX");
                _fprintf_l(pFVar2,0,"%11ld 0x%016lX");
                _fprintf_l(pFVar2,0,"\n");
              }
              lVar7 = lVar7 + 1;
            } while (lVar7 != 0x40);
            _fprintf_l(pFVar2,0,"Sums: %9u %10u %10lu\n");
          }
          if (*(long *)(lVar3 + 0x248) != 0) {
            _fprintf_l(pFVar2,0,"Uncached elements:\n");
            _fprintf_l(pFVar2,0,"index ref_count code_bytes\n");
            for (plVar10 = *(long **)(lVar3 + 0x248); plVar10 != (long *)0x0;
                plVar10 = (long *)*plVar10) {
              _fprintf_l(pFVar2,0,"%5d %9u %10lu\n");
            }
            _fprintf_l(pFVar2,0,"Sums: %9u %10lu\n");
          }
          if (*(long *)(lVar3 + 0x270) != 0) {
            _fprintf_l(pFVar2,0,"Logged elements:\n");
            _fprintf_l(pFVar2,0,"index code_bytes    state\n");
            for (plVar10 = *(long **)(lVar3 + 0x270); plVar10 != (long *)0x0;
                plVar10 = (long *)*plVar10) {
              _fprintf_l(pFVar2,0,"%5d %10lu %8s\n");
            }
            _fprintf_l(pFVar2,0,"Sums: %10lu\n");
          }
          sVar4 = sVar4 + 1;
          lVar3 = *(long *)(lVar3 + 0x10);
        } while (lVar3 != 0);
      }
      _fclose(pFVar2);
    }
  }
  else if (param_2 == 4) {
    uVar9 = 0;
    if ((param_3 == 0) || (lVar3 = DAT_100010060, DAT_100010060 == 0)) goto LAB_100001948;
    do {
      _cvmsClearServiceLog(lVar3);
      lVar3 = *(long *)(lVar3 + 0x10);
    } while (lVar3 != 0);
  }
  else {
    if (((param_2 != 5) || (uVar9 = 0, param_3 == 0)) ||
       (plVar10 = DAT_100010068, DAT_100010068 == (long *)0x0)) goto LAB_100001948;
    do {
      if (plVar10[6] != 0) {
        lVar3 = 0;
        uVar11 = 0;
        do {
          if ((*(long *)(plVar10[5] + lVar3) != 0) &&
             (iVar1 = _cvmsRetainHeap(plVar10,uVar11), iVar1 != 0)) {
            _cvmsReleaseHeap(plVar10,uVar11);
          }
          uVar11 = uVar11 + 1;
          lVar3 = lVar3 + 0x18;
        } while (uVar11 < (ulong)plVar10[6]);
      }
      plVar10 = (long *)*plVar10;
    } while (plVar10 != (long *)0x0);
  }
  uVar9 = 0;
LAB_100001948:
  _pthread_mutex_unlock((pthread_mutex_t *)&DAT_100010010);
  return uVar9;
}



// ============================================
// SECURITY-RELEVANT: _cvmsServerServiceAttach @ 0x100001978
// Size: 3484 bytes, Params: 0
// ============================================

/* WARNING: Type propagation algorithm not settling */

ulong _cvmsServerServiceAttach
                (long *param_1,char *param_2,char *param_3,char *param_4,long *param_5,
                undefined4 *param_6)

{
  undefined8 *puVar1;
  off_t *poVar2;
  undefined8 *puVar3;
  undefined1 uVar4;
  bool bVar5;
  long *plVar6;
  int iVar7;
  int iVar8;
  uint uVar9;
  uint uVar10;
  undefined8 uVar11;
  long lVar12;
  long lVar13;
  long lVar14;
  size_t sVar15;
  char *pcVar16;
  time_t tVar17;
  char *pcVar18;
  bool bVar19;
  long *plVar20;
  int iVar21;
  int iVar22;
  ulong uVar23;
  undefined8 uVar24;
  undefined8 *puVar25;
  off_t *poVar26;
  ulong uVar27;
  long *plVar28;
  char *local_928;
  stat local_920;
  long *local_888;
  undefined8 *local_880;
  char local_878 [1024];
  ulong local_478 [128];
  long local_78;
  
  local_78 = *(long *)PTR____stack_chk_guard_10000c4a8;
  local_888 = (long *)0x0;
  local_880 = (undefined8 *)0x0;
  if (param_1[2] != 0) {
    uVar27 = 0x208;
    goto LAB_1000024b0;
  }
  uVar9 = *(uint *)((long)param_5 + 0xc);
  _pthread_mutex_lock((pthread_mutex_t *)&DAT_100010010);
  iVar22 = (int)param_5[1];
  if (iVar22 < 4) {
    if (iVar22 == 2) {
      uVar27 = 0;
      bVar19 = true;
      iVar22 = 2;
    }
    else {
      if (iVar22 != 3) goto LAB_100001a44;
      uVar27 = 0;
      iVar22 = 1;
      bVar19 = true;
    }
  }
  else if ((iVar22 == 4 || iVar22 == 0xc) || iVar22 == 10) {
    uVar27 = 0;
    bVar19 = true;
    iVar22 = 3;
  }
  else {
LAB_100001a44:
    iVar22 = 0;
    bVar19 = false;
    uVar27 = 0x214;
  }
  iVar21 = 0xd61;
  if ((uVar9 & 0x1000) != 0) {
    iVar21 = 0xd5a;
  }
  iVar7 = 0xd62;
  if ((uVar9 & 0x4000) == 0) {
    iVar7 = iVar21;
  }
  iVar21 = 0xe10;
  if ((uVar9 & 0x2000) == 0) {
    iVar21 = iVar7;
  }
  if (bVar19) {
    uVar24 = *(undefined8 *)PTR__kCFAllocatorDefault_10000c488;
    if (DAT_100010050 == 0) {
      lVar12 = _CFURLCreateFromFileSystemRepresentation
                         (uVar24,
                          "/System/Library/Frameworks/OpenGL.framework/Resources/cvmsConfig.plist",
                          0x46,0);
      if (lVar12 == 0) {
LAB_1000020bc:
        DAT_100010050 = 0;
      }
      else {
        lVar13 = _CFReadStreamCreateWithFile(uVar24,lVar12);
        if (lVar13 == 0) {
LAB_1000020b4:
          _CFRelease(lVar12);
          goto LAB_1000020bc;
        }
        iVar7 = _CFReadStreamOpen();
        if (iVar7 == 0) {
          _CFRelease(lVar13);
          goto LAB_1000020b4;
        }
        local_478[0] = 100;
        lVar14 = _CFPropertyListCreateWithStream(uVar24,lVar13,0,0,local_478,0);
        _CFReadStreamClose(lVar13);
        _CFRelease(lVar13);
        _CFRelease(lVar12);
        DAT_100010050 = lVar14;
        if (lVar14 != 0) goto LAB_100001aa0;
      }
      uVar27 = 0x200;
    }
    else {
LAB_100001aa0:
      uVar11 = _CFStringCreateWithCString(uVar24,param_2,0x8000100);
      lVar12 = _CFDictionaryGetValue(DAT_100010050,uVar11);
      _CFRelease(uVar11);
      if (lVar12 != 0) {
        local_928 = (char *)((ulong)local_928 & 0xffffffff00000000);
        local_920._0_8_ = (char *)0x0;
        uVar11 = _CFStringCreateWithCString(uVar24,"bytecode",0x8000100);
        lVar13 = _CFDictionaryGetValue(lVar12,uVar11);
        _CFRelease(uVar11);
        if (((lVar13 != 0) &&
            (iVar7 = _CFStringGetCString(lVar13,local_478,0x400,0x8000100), iVar7 != 0)) &&
           ((*param_3 == '\0' || (iVar7 = _strcmp((char *)local_478,param_3), iVar7 == 0)))) {
          uVar11 = _CFStringCreateWithCString(uVar24,"plugin",0x8000100);
          lVar13 = _CFDictionaryGetValue(lVar12,uVar11);
          _CFRelease(uVar11);
          if (((lVar13 != 0) &&
              (iVar7 = _CFStringGetCString(lVar13,local_878,0x400,0x8000100), iVar7 != 0)) &&
             ((*param_4 == '\0' || (iVar7 = _strcmp(local_878,param_4), iVar7 == 0)))) {
            uVar11 = _CFStringCreateWithCString(uVar24,"options",0x8000100);
            lVar13 = _CFDictionaryGetValue(lVar12,uVar11);
            _CFRelease(uVar11);
            if (((lVar13 != 0) && (iVar7 = _CFNumberGetValue(lVar13,3,&local_928), iVar7 != 0)) &&
               ((uVar9 & 0x80000fff) == (uint)local_928)) {
              uVar24 = _CFStringCreateWithCString(uVar24,"cache_size",0x8000100);
              lVar13 = _CFDictionaryGetValue(lVar12,uVar24);
              _CFRelease(uVar24);
              if (((lVar13 != 0) && (iVar7 = _CFNumberGetValue(lVar13,4,&local_920), iVar7 != 0)) &&
                 ((char *)*param_5 == (char *)local_920._0_8_)) goto LAB_100001c6c;
            }
          }
        }
LAB_1000024a0:
        uVar27 = 0x201;
        goto LAB_1000024a4;
      }
LAB_100001c6c:
      if ((uVar9 >> 7 & 1) == 0) {
        iVar7 = (int)param_1[3];
      }
      else {
        iVar7 = 0xc9;
      }
      uVar27 = (ulong)((int)*param_5 + 0xfff) & 0xfffff000;
      if (0x7ffffffe < *param_5 - 1U) {
        uVar27 = 0x80000000;
      }
      if (DAT_100010060 != (off_t *)0x0) {
        lVar13 = param_5[1];
        poVar26 = DAT_100010060;
        do {
          if (((*(int *)((long)poVar26 + 0x28c) == (int)lVar13) &&
              (puVar25 = (undefined8 *)poVar26[7], *(int *)(puVar25 + 7) == iVar7)) &&
             (iVar8 = _strcmp((char *)poVar26[0x52],param_2), iVar8 == 0)) {
            if ((lVar12 == 0) &&
               ((((iVar8 = _strcmp((char *)poVar26[0x53],param_3), iVar8 != 0 ||
                  (iVar8 = _strcmp((char *)poVar26[0x54],param_4), iVar8 != 0)) ||
                 (*(uint *)(poVar26 + 0x51) != uVar9)) || (poVar26[0x4d] != uVar27))))
            goto LAB_1000024a0;
            bVar5 = false;
            bVar19 = true;
            goto LAB_100002230;
          }
          poVar26 = (off_t *)poVar26[2];
        } while (poVar26 != (off_t *)0x0);
      }
      uVar10 = uVar9 >> 2 & 1;
      puVar25 = DAT_100010068;
      if ((uVar9 >> 3 & 1) == 0) {
        for (; puVar25 != (undefined8 *)0x0; puVar25 = (undefined8 *)*puVar25) {
          if ((*(uint *)(puVar25 + 8) == uVar10) && (*(int *)(puVar25 + 7) == iVar7)) {
            bVar5 = false;
            goto LAB_100001e40;
          }
        }
      }
      else {
        uVar10 = uVar10 | 2;
      }
      puVar25 = (undefined8 *)_malloc_type_calloc(1,0x48,0x10200400ede07fd);
      puVar25[1] = 0;
      puVar25[2] = 0;
      *puVar25 = 0;
      *(uint *)(puVar25 + 8) = uVar10;
      uVar24 = _cvmsNewPool(puVar25,_heap_alloc,_heap_free);
      puVar25[4] = uVar24;
      iVar8 = DAT_100010070;
      DAT_100010070 = DAT_100010070 + 1;
      *(int *)(puVar25 + 7) = iVar7;
      *(int *)((long)puVar25 + 0x3c) = iVar8;
      puVar25[2] = &_server_globals;
      *puVar25 = DAT_100010068;
      if (DAT_100010068 != (undefined8 *)0x0) {
        DAT_100010068[1] = puVar25;
      }
      bVar5 = true;
      DAT_100010068 = puVar25;
LAB_100001e40:
      poVar26 = (off_t *)_malloc_type_calloc(1,0x2c0,0x103004002186b26);
      poVar26[3] = 0;
      poVar26[2] = 0;
      poVar26[5] = 0;
      poVar26[4] = 0;
      poVar26[7] = 0;
      poVar26[6] = 0;
      poVar26[0x50] = 0x78;
      *(uint *)(poVar26 + 0x51) = uVar9;
      *(int *)((long)poVar26 + 0x28c) = (int)param_5[1];
      poVar26[0x4d] = uVar27;
      sVar15 = _strlen(param_2);
      pcVar16 = (char *)_malloc_type_malloc(sVar15 + 1,0x100004077774924);
      poVar26[0x52] = (off_t)pcVar16;
      _strcpy(pcVar16,param_2);
      sVar15 = _strlen(param_3);
      pcVar16 = (char *)_malloc_type_malloc(sVar15 + 1,0x100004077774924);
      poVar26[0x53] = (off_t)pcVar16;
      _strcpy(pcVar16,param_3);
      sVar15 = _strlen(param_4);
      pcVar16 = (char *)_malloc_type_malloc(sVar15 + 1,0x100004077774924);
      poVar26[0x54] = (off_t)pcVar16;
      _strcpy(pcVar16,param_4);
      *(undefined1 *)((long)poVar26 + 0x2ba) = 0;
      iVar8 = (int)param_5[1];
      if (iVar8 == 2) {
        pcVar16 = "x86_64";
      }
      else if (iVar8 == 10) {
        pcVar16 = "egpu";
      }
      else if (iVar8 == 4) {
        pcVar16 = "arm64";
      }
      else {
        pcVar16 = "armv7";
      }
      pcVar18 = (char *)poVar26[0x53];
      if (*pcVar18 == '\0') {
        uVar27 = 0;
        local_478[0] = local_478[0] & 0xffffffffffffff00;
LAB_100001ff8:
        pcVar16 = (char *)poVar26[0x54];
        if (*pcVar16 != '\0') {
          if (*pcVar16 == '/') {
            uVar23 = 0;
LAB_100002010:
            sVar15 = _strlcpy(local_878 + uVar23,pcVar16,0x400 - uVar23);
            if (sVar15 + uVar23 < 0x400) goto LAB_1000020e0;
          }
          else {
            uVar23 = ___strlcpy_chk(local_878,"/System/Library/Frameworks/",0x400,0x400);
            if (uVar23 < 0x400) {
              sVar15 = _strlcpy(local_878 + uVar23,(char *)poVar26[0x52],0x400 - uVar23);
              uVar23 = sVar15 + uVar23;
              if (uVar23 < 0x400) {
                sVar15 = _strlcpy(local_878 + uVar23,".framework/Resources/",0x400 - uVar23);
                uVar23 = sVar15 + uVar23;
                if (uVar23 < 0x400) {
                  pcVar16 = (char *)poVar26[0x54];
                  goto LAB_100002010;
                }
              }
            }
          }
          uVar27 = 0x203;
          goto LAB_10000233c;
        }
        local_878[0] = '\0';
LAB_1000020e0:
        local_920._0_8_ = local_878;
        iVar8 = _cvmsServerFindDriverBundleResource(local_878,&local_920);
        if (iVar8 == 0) {
          uVar27 = 0x203;
        }
        else {
          pcVar16 = (char *)_malloc_type_malloc(uVar27 + 1,0x100004077774924);
          poVar26[0x55] = (off_t)pcVar16;
          _strcpy(pcVar16,(char *)local_478);
          uVar24 = local_920._0_8_;
          sVar15 = _strlen((char *)local_920._0_8_);
          pcVar16 = (char *)_malloc_type_malloc(sVar15 + 1,0x100004077774924);
          poVar26[0x56] = (off_t)pcVar16;
          _strcpy(pcVar16,(char *)uVar24);
          _free((void *)uVar24);
          if ((uVar9 >> 8 & 1) != 0) {
            if (*(char *)poVar26[0x55] != '\0') {
              local_920.st_qspare[1] = 0;
              local_920.st_qspare[0] = 0;
              local_920.st_blocks = 0;
              local_920.st_size = 0;
              local_920.st_gen = 0;
              local_920.st_lspare = 0;
              local_920.st_blksize = 0;
              local_920.st_flags = 0;
              local_920.st_ctimespec.tv_nsec = 0;
              local_920.st_ctimespec.tv_sec = 0;
              local_920.st_birthtimespec.tv_nsec = 0;
              local_920.st_birthtimespec.tv_sec = 0;
              local_920.st_atimespec.tv_nsec = 0;
              local_920.st_atimespec.tv_sec = 0;
              local_920.st_mtimespec.tv_nsec = 0;
              local_920.st_mtimespec.tv_sec = 0;
              local_920.st_ino = 0;
              local_920._0_8_ = (char *)0x0;
              local_920.st_rdev = 0;
              local_920._28_4_ = 0;
              local_920.st_uid = 0;
              local_920.st_gid = 0;
              *poVar26 = -1;
              iVar8 = _stat((char *)poVar26[0x55],&local_920);
              if (iVar8 == 0) {
                *poVar26 = local_920.st_size;
              }
            }
            if (*(char *)poVar26[0x56] != '\0') {
              local_920.st_qspare[1] = 0;
              local_920.st_qspare[0] = 0;
              local_920.st_blocks = 0;
              local_920.st_size = 0;
              local_920.st_gen = 0;
              local_920.st_lspare = 0;
              local_920.st_blksize = 0;
              local_920.st_flags = 0;
              local_920.st_ctimespec.tv_nsec = 0;
              local_920.st_ctimespec.tv_sec = 0;
              local_920.st_birthtimespec.tv_nsec = 0;
              local_920.st_birthtimespec.tv_sec = 0;
              local_920.st_atimespec.tv_nsec = 0;
              local_920.st_atimespec.tv_sec = 0;
              local_920.st_mtimespec.tv_nsec = 0;
              local_920.st_mtimespec.tv_sec = 0;
              local_920.st_ino = 0;
              local_920._0_8_ = (char *)0x0;
              local_920.st_rdev = 0;
              local_920._28_4_ = 0;
              local_920.st_uid = 0;
              local_920.st_gid = 0;
              poVar26[1] = -1;
              local_928 = (char *)0x0;
              iVar8 = _cvmsServerFindDriverBundleResource((char *)poVar26[0x56],&local_928);
              pcVar16 = local_928;
              if (iVar8 != 0) {
                iVar8 = _stat(local_928,&local_920);
                _free(pcVar16);
                if (iVar8 == 0) {
                  poVar26[1] = local_920.st_size;
                }
              }
            }
          }
          poVar26[4] = (off_t)&_server_globals;
          poVar26[2] = (off_t)DAT_100010060;
          if (DAT_100010060 != (off_t *)0x0) {
            DAT_100010060[3] = (off_t)poVar26;
          }
          DAT_100010060 = poVar26;
          poVar26[7] = (off_t)puVar25;
          lVar12 = puVar25[3];
          poVar26[5] = lVar12;
          if (lVar12 != 0) {
            *(off_t **)(lVar12 + 0x30) = poVar26;
          }
          bVar19 = false;
          puVar25[3] = poVar26;
LAB_100002230:
          plVar28 = (long *)poVar26[8];
          puVar1 = DAT_100010058;
          local_888 = plVar28;
          if (plVar28 == (long *)0x0) {
            for (; puVar1 != (undefined8 *)0x0; puVar1 = (undefined8 *)*puVar1) {
              if (((*(int *)((long)puVar1 + 0xa4) == iVar22) && (*(int *)(puVar1 + 0x15) == iVar21))
                 && (*(int *)(puVar1 + 0x14) == iVar7)) {
                uVar4 = false;
                local_880 = puVar1;
                goto LAB_10000240c;
              }
            }
            _cvmsAllocInitServerCompiler(&_server_globals,&local_880,iVar22,iVar21,iVar7,0);
            local_880[2] = &_server_globals;
            *local_880 = DAT_100010058;
            if (DAT_100010058 != (undefined8 *)0x0) {
              DAT_100010058[1] = local_880;
            }
            DAT_100010058 = local_880;
            uVar4 = true;
LAB_10000240c:
            puVar1 = local_880;
            uVar27 = _cvmsAllocInitServerThread(local_880,&local_888);
            if ((int)uVar27 == 0) {
              local_888[5] = (long)poVar26;
              lVar12 = poVar26[8];
              local_888[3] = lVar12;
              if (lVar12 != 0) {
                *(long **)(lVar12 + 0x20) = local_888;
              }
              poVar26[8] = (off_t)local_888;
              local_888[2] = (long)puVar1;
              lVar12 = puVar1[3];
              *local_888 = lVar12;
              if (lVar12 != 0) {
                *(long **)(lVar12 + 8) = local_888;
              }
              puVar1[3] = local_888;
              goto LAB_10000224c;
            }
          }
          else {
            uVar4 = false;
            local_880 = (undefined8 *)plVar28[2];
LAB_10000224c:
            plVar6 = local_888;
            param_1[2] = (long)local_888;
            lVar12 = local_888[6];
            *param_1 = lVar12;
            if (lVar12 != 0) {
              *(long **)(lVar12 + 8) = param_1;
            }
            local_888[6] = (long)param_1;
            tVar17 = _time((time_t *)0x0);
            puVar1 = local_880;
            local_880[5] = tVar17;
            if (((uVar9 >> 0xb & 1) == 0) ||
               (((*(char *)poVar26[0x54] == '\0' && (*(char *)poVar26[0x53] == '\0')) ||
                (*(char *)((long)plVar6 + 0xa6) != '\0')))) {
LAB_10000229c:
              if ((uVar9 & 0x100) == 0) {
                bVar19 = true;
              }
              if (!bVar19) {
                _cvmsReadServiceCache(poVar26);
              }
              uVar27 = 0;
              *param_6 = *(undefined4 *)((long)puVar25 + 0x3c);
              goto LAB_1000024a4;
            }
            uVar27 = _cvmsCheckCompiler(local_880);
            if ((int)uVar27 == 0) {
              _pthread_mutex_unlock((pthread_mutex_t *)&DAT_100010010);
              _pthread_mutex_lock((pthread_mutex_t *)(plVar6 + 7));
              uVar10 = _cvmsCreateCompilerService(plVar6);
              _pthread_mutex_lock((pthread_mutex_t *)&DAT_100010010);
              _pthread_mutex_unlock((pthread_mutex_t *)(plVar6 + 7));
              if (uVar10 == 0) {
                *(undefined1 *)(puVar1 + 0x16) = 0;
                *(undefined1 *)((long)plVar6 + 0xa6) = 1;
                goto LAB_10000229c;
              }
              if (uVar10 == 0x221) {
                *(undefined1 *)((long)puVar1 + 0xb2) = 0;
                if (*(char *)(puVar1 + 0x16) == '\0') {
                  for (plVar20 = (long *)puVar1[3]; plVar20 != (long *)0x0;
                      plVar20 = (long *)*plVar20) {
                    *(undefined1 *)((long)plVar20 + 0xa6) = 0;
                  }
                  *(undefined1 *)(puVar1 + 0x16) = 1;
                }
                uVar27 = 0x206;
              }
              else {
                uVar9 = 0x206;
                if ((int)uVar10 < 0x220) {
                  uVar9 = uVar10;
                }
                uVar27 = (ulong)uVar9;
              }
              lVar12 = *param_1;
              plVar20 = (long *)param_1[1];
              if (lVar12 != 0) {
                *(long **)(lVar12 + 8) = plVar20;
              }
              if (plVar20 == (long *)0x0) {
                plVar6[6] = lVar12;
              }
              else {
                *plVar20 = lVar12;
              }
              *param_1 = 0;
              param_1[1] = 0;
              param_1[2] = 0;
              if ((int)uVar27 == 0) goto LAB_1000024a4;
            }
            else {
              lVar12 = *param_1;
              plVar20 = (long *)param_1[1];
              if (lVar12 != 0) {
                *(long **)(lVar12 + 8) = plVar20;
              }
              if (plVar20 == (long *)0x0) {
                plVar6[6] = lVar12;
              }
              else {
                *plVar20 = lVar12;
              }
              *param_1 = 0;
              param_1[1] = 0;
              param_1[2] = 0;
            }
            if (plVar28 == (long *)0x0) {
              lVar12 = local_888[3];
              lVar13 = local_888[4];
              if (lVar12 != 0) {
                *(long *)(lVar12 + 0x20) = lVar13;
              }
              if (lVar13 == 0) {
                poVar26[8] = lVar12;
              }
              else {
                *(long *)(lVar13 + 0x18) = lVar12;
              }
              local_888[3] = 0;
              local_888[4] = 0;
              local_888[5] = 0;
              lVar12 = *local_888;
              plVar28 = (long *)local_888[1];
              if (lVar12 != 0) {
                *(long **)(lVar12 + 8) = plVar28;
              }
              if (plVar28 == (long *)0x0) {
                local_880[3] = lVar12;
              }
              else {
                *plVar28 = lVar12;
              }
              *local_888 = 0;
              local_888[1] = 0;
              local_888[2] = 0;
              _cvmsTermFreeServerThread();
            }
          }
          if (!bVar19) {
            _free((void *)poVar26[0x54]);
            _free((void *)poVar26[0x53]);
            _free((void *)poVar26[0x52]);
            lVar12 = poVar26[5];
            lVar13 = poVar26[6];
            if (lVar12 != 0) {
              *(long *)(lVar12 + 0x30) = lVar13;
            }
            if (lVar13 == 0) {
              puVar25[3] = lVar12;
            }
            else {
              *(long *)(lVar13 + 0x28) = lVar12;
            }
            poVar2 = (off_t *)poVar26[2];
            lVar12 = poVar26[3];
            if (poVar2 != (off_t *)0x0) {
              poVar2[3] = lVar12;
            }
            if (lVar12 != 0) {
              *(off_t **)(lVar12 + 0x10) = poVar2;
              poVar2 = DAT_100010060;
            }
            DAT_100010060 = poVar2;
            _free(poVar26);
          }
          if (((bool)uVar4) && (*(char *)((long)local_880 + 0xb2) == '\0')) {
            puVar1 = (undefined8 *)*local_880;
            puVar3 = (undefined8 *)local_880[1];
            if (puVar1 != (undefined8 *)0x0) {
              puVar1[1] = puVar3;
            }
            if (puVar3 != (undefined8 *)0x0) {
              *puVar3 = puVar1;
              puVar1 = DAT_100010058;
            }
            DAT_100010058 = puVar1;
            *local_880 = 0;
            local_880[1] = 0;
            local_880[2] = 0;
            _cvmsTermFreeServerCompiler();
          }
        }
      }
      else {
        if (*pcVar18 == '/') {
          uVar27 = 0;
LAB_100001f60:
          sVar15 = _strlcpy((char *)((long)local_478 + uVar27),pcVar18,0x400 - uVar27);
          uVar27 = sVar15 + uVar27;
          if (uVar27 < 0x400) {
            sVar15 = _strlcpy((char *)((long)local_478 + uVar27),".",0x400 - uVar27);
            uVar27 = sVar15 + uVar27;
            if (uVar27 < 0x400) {
              sVar15 = _strlcpy((char *)((long)local_478 + uVar27),pcVar16,0x400 - uVar27);
              uVar27 = sVar15 + uVar27;
              if (uVar27 < 0x400) {
                sVar15 = _strlcpy((char *)((long)local_478 + uVar27),".bc",0x400 - uVar27);
                uVar27 = sVar15 + uVar27;
                if (uVar27 < 0x400) goto LAB_100001ff8;
              }
            }
          }
        }
        else {
          uVar27 = ___strlcpy_chk(local_478,"/System/Library/Frameworks/",0x400,0x400);
          if (uVar27 < 0x400) {
            sVar15 = _strlcpy((char *)((long)local_478 + uVar27),(char *)poVar26[0x52],
                              0x400 - uVar27);
            uVar27 = sVar15 + uVar27;
            if (uVar27 < 0x400) {
              sVar15 = _strlcpy((char *)((long)local_478 + uVar27),".framework/Resources/",
                                0x400 - uVar27);
              uVar27 = sVar15 + uVar27;
              if (uVar27 < 0x400) {
                pcVar18 = (char *)poVar26[0x53];
                goto LAB_100001f60;
              }
            }
          }
        }
        uVar27 = 0x202;
LAB_10000233c:
        _free((void *)poVar26[0x52]);
        _free((void *)poVar26[0x53]);
        _free((void *)poVar26[0x54]);
        _free(poVar26);
      }
      if (bVar5) {
        puVar1 = (undefined8 *)*puVar25;
        puVar3 = (undefined8 *)puVar25[1];
        if (puVar1 != (undefined8 *)0x0) {
          puVar1[1] = puVar3;
        }
        if (puVar3 != (undefined8 *)0x0) {
          *puVar3 = puVar1;
          puVar1 = DAT_100010068;
        }
        DAT_100010068 = puVar1;
        _free(puVar25);
      }
    }
  }
LAB_1000024a4:
  uVar9 = _pthread_mutex_unlock((pthread_mutex_t *)&DAT_100010010);
  param_1 = (long *)(ulong)uVar9;
LAB_1000024b0:
  if (*(long *)PTR____stack_chk_guard_10000c4a8 == local_78) {
    return uVar27;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail(param_1);
}



// ============================================
// SECURITY-RELEVANT: _heap_alloc @ 0x100002714
// Size: 496 bytes, Params: 0
// ============================================

vm_address_t _heap_alloc(long param_1,vm_size_t param_2,ulong param_3)

{
  undefined *puVar1;
  code *pcVar2;
  kern_return_t kVar3;
  long lVar4;
  vm_address_t offset;
  undefined8 *puVar5;
  uint uVar6;
  vm_address_t *pvVar7;
  vm_size_t local_50;
  mach_port_t local_44;
  
  if (*(ulong *)(param_1 + 0x30) <= param_3) {
    lVar4 = *(ulong *)(param_1 + 0x30) + 1;
    *(long *)(param_1 + 0x30) = lVar4;
    lVar4 = _malloc_type_realloc(*(undefined8 *)(param_1 + 0x28),lVar4 * 0x18,0x1000040504ffac1);
    *(long *)(param_1 + 0x28) = lVar4;
    puVar5 = (undefined8 *)(lVar4 + param_3 * 0x18);
    *puVar5 = 0;
    puVar5[1] = 0;
    puVar5[2] = 0;
  }
  uVar6 = 3;
  if ((*(uint *)(param_1 + 0x40) & 1) != 0) {
    uVar6 = 7;
  }
  offset = _mmap(0,param_2,uVar6,0x1802,*(uint *)(param_1 + 0x40) >> 1 & 2,0);
  puVar1 = PTR__mach_task_self__10000c4f8;
  if (offset == 0xffffffffffffffff) {
    local_44 = 0;
    offset = 0;
  }
  else {
    local_44 = 0;
    local_50 = param_2;
    kVar3 = _mach_make_memory_entry_64
                      (*(vm_map_t *)PTR__mach_task_self__10000c4f8,&local_50,offset,
                       uVar6 & 0xfffffffd | 0x400000,&local_44,0);
    if (kVar3 == 0) {
      if (((*(byte *)(param_1 + 0x40) & 1) != 0) && (DAT_fffffc10c != 0)) {
        if (DAT_fffffc10c != 0) {
          DataMemoryBarrier(2,2);
          if (DAT_fffffc10c - 2 < 2) {
            UnkSytemRegWrite(3,6,0xf,1,5,lRam0000000fffffc110);
            InstructionSynchronizationBarrier();
            lVar4 = UnkSytemRegRead(3,6,0xf,1,5);
          }
          else {
            if (DAT_fffffc10c != 1) goto LAB_100002900;
            UnkSytemRegWrite(3,4,0xf,2,7,lRam0000000fffffc110);
            InstructionSynchronizationBarrier();
            lVar4 = UnkSytemRegRead(3,4,0xf,2,7);
          }
          if (lRam0000000fffffc110 == lVar4) goto LAB_1000028d0;
        }
LAB_100002900:
                    /* WARNING: Does not return */
        pcVar2 = (code *)SoftwareBreakpoint(1,0x100002904);
        (*pcVar2)();
      }
    }
    else {
      _vm_deallocate(*(vm_map_t *)puVar1,offset,param_2);
      offset = 0;
    }
  }
LAB_1000028d0:
  pvVar7 = (vm_address_t *)(*(long *)(param_1 + 0x28) + param_3 * 0x18);
  *pvVar7 = offset;
  pvVar7[1] = param_2;
  *(mach_port_t *)(pvVar7 + 2) = local_44;
  return offset;
}



// ============================================
// SECURITY-RELEVANT: _cvmsServerFindDriverBundleResource @ 0x100002970
// Size: 724 bytes, Params: 0
// ============================================

void _cvmsServerFindDriverBundleResource(char *param_1,undefined8 *param_2)

{
  char *pcVar1;
  bool bVar2;
  int iVar3;
  size_t sVar4;
  long lVar5;
  char *pcVar6;
  long extraout_x12;
  char *pcVar7;
  char *pcVar8;
  char *pcVar9;
  long lStack_490;
  char acStack_488 [8];
  char acStack_480 [8];
  char *local_478;
  undefined1 auStack_470 [1024];
  long local_70;
  
  local_70 = *(long *)PTR____stack_chk_guard_10000c4a8;
  sVar4 = _strlen(param_1);
  lVar5 = (*(code *)PTR____chkstk_darwin_10000c508)();
  pcVar8 = acStack_480 + -(lVar5 + 0x10U & 0xfffffffffffffff0);
  (*(code *)PTR____chkstk_darwin_10000c508)();
  pcVar7 = pcVar8 + -extraout_x12;
  iVar3 = _strncmp("/Library/GPUBundles/",param_1,0x14);
  if (iVar3 == 0) {
    pcVar1 = param_1 + 0x14;
    pcVar6 = _strnstr(pcVar1,".bundle/",sVar4 - 0x14);
    if (((pcVar6 < pcVar1) || (pcVar6 == (char *)0x0)) ||
       (pcVar9 = param_1 + sVar4, pcVar9 <= pcVar6)) goto LAB_100002a18;
    _strncpy(pcVar8,pcVar1,(long)pcVar6 - (long)pcVar1);
    pcVar8[(long)pcVar6 - (long)pcVar1] = '\0';
    pcVar6 = pcVar6 + 8;
    if (pcVar9 <= pcVar6) goto LAB_100002a18;
LAB_100002b88:
    _strncpy(pcVar7,pcVar6,(long)pcVar9 - (long)pcVar6);
    pcVar7[(long)pcVar9 - (long)pcVar6] = '\0';
    iVar3 = _gpu_bundle_find_trusted(pcVar8,auStack_470,0x400);
    bVar2 = false;
    if (iVar3 == 0) {
      local_478 = (char *)0x0;
      *(undefined1 **)(pcVar7 + -0x10) = auStack_470;
      *(char **)(pcVar7 + -8) = pcVar7;
      _asprintf(&local_478,"%s%s");
      bVar2 = false;
      if (local_478 != (char *)0x0) {
        iVar3 = _gpu_bundle_is_path_trusted();
        if (iVar3 == 0) {
          *param_2 = local_478;
          bVar2 = true;
        }
        else {
          _free(local_478);
          bVar2 = false;
        }
      }
    }
  }
  else {
LAB_100002a18:
    iVar3 = _strncmp("/System/Library/Extensions/",param_1,0x1b);
    if (iVar3 == 0) {
      sVar4 = _strlen(param_1);
      pcVar1 = param_1 + 0x1b;
      pcVar6 = _strnstr(pcVar1,".bundle/",sVar4 - 0x1b);
      if (((pcVar1 <= pcVar6) && (pcVar6 != (char *)0x0)) &&
         (pcVar9 = param_1 + sVar4, pcVar6 < pcVar9)) {
        _strncpy(pcVar8,pcVar1,(long)pcVar6 - (long)pcVar1);
        pcVar8[(long)pcVar6 - (long)pcVar1] = '\0';
        pcVar6 = pcVar6 + 8;
        if (pcVar6 < pcVar9) goto LAB_100002b88;
      }
    }
    iVar3 = _strncmp("/System/Library/GPUBundles/",param_1,0x1b);
    if (iVar3 == 0) {
      sVar4 = _strlen(param_1);
      pcVar1 = param_1 + 0x1b;
      pcVar6 = _strnstr(pcVar1,".bundle/",sVar4 - 0x1b);
      if (((pcVar1 <= pcVar6) && (pcVar6 != (char *)0x0)) &&
         (pcVar9 = param_1 + sVar4, pcVar6 < pcVar9)) {
        _strncpy(pcVar8,pcVar1,(long)pcVar6 - (long)pcVar1);
        pcVar8[(long)pcVar6 - (long)pcVar1] = '\0';
        pcVar6 = pcVar6 + 8;
        if (pcVar6 < pcVar9) goto LAB_100002b88;
      }
    }
    pcVar7 = _strdup(param_1);
    *param_2 = pcVar7;
    bVar2 = false;
    if (pcVar7 != (char *)0x0) {
      iVar3 = _gpu_bundle_is_path_trusted(param_1);
      bVar2 = iVar3 == 0;
    }
  }
  if (*(long *)PTR____stack_chk_guard_10000c4a8 != local_70) {
                    /* WARNING: Subroutine does not return */
    ___stack_chk_fail(bVar2);
  }
  return;
}



// ============================================
// SECURITY-RELEVANT: _cvmsAllocInitServerCompiler @ 0x100002c44
// Size: 712 bytes, Params: 0
// ============================================

void _cvmsAllocInitServerCompiler
               (long param_1,undefined8 *param_2,int param_3,int param_4,undefined4 param_5,
               int param_6)

{
  undefined4 uVar1;
  undefined8 *puVar2;
  char *pcVar3;
  undefined8 *puVar4;
  void *pvVar5;
  undefined *local_78;
  undefined8 local_70;
  code *local_68;
  undefined *puStack_60;
  undefined8 *local_58;
  
  puVar2 = (undefined8 *)_malloc_type_calloc(1,0xb8,0x10700401915ca0f);
  puVar2[1] = 0;
  puVar2[2] = 0;
  *puVar2 = 0;
  *(undefined4 *)(puVar2 + 0x14) = param_5;
  *(int *)((long)puVar2 + 0xa4) = param_3;
  *(int *)(puVar2 + 0x15) = param_4;
  *(char *)((long)puVar2 + 0xb1) = (char)param_6;
  _pthread_cond_init((pthread_cond_t *)(puVar2 + 7),(pthread_condattr_t *)0x0);
  _pthread_cond_init((pthread_cond_t *)(puVar2 + 0xd),(pthread_condattr_t *)0x0);
  *(undefined1 *)(puVar2 + 0x16) = 1;
  if ((param_3 != 2 || param_4 != 0xd61) || (param_6 != 0)) {
    if ((param_3 != 2 || param_4 != 0xe10) || (param_6 != 0)) {
      if ((param_3 != 3 || param_4 != 0xe10) || (param_6 != 0)) {
        if ((param_3 != 2 || param_4 != 0xd5a) || (param_6 != 0)) {
          if ((param_3 != 2 || param_4 != 0xd62) || (param_6 != 0)) {
            if (param_6 != 1 || (param_3 != 2 || param_4 != 0xd61)) {
              if (param_6 != 1 || (param_3 != 2 || param_4 != 0xe10)) {
                if (param_6 != 1 || (param_3 != 3 || param_4 != 0xe10)) {
                  if (param_6 != 1 || (param_3 != 2 || param_4 != 0xd5a)) {
                    if (param_6 != 1 || (param_3 != 2 || param_4 != 0xd62)) {
                      if (((param_3 == 3) && (param_4 == 0xd61)) && (param_6 == 0)) {
                        pcVar3 = "com.apple.cvmsCompAgent_arm64";
                      }
                      else {
                        if (((param_3 != 1) || (param_4 != 0xd61)) || (param_6 != 0)) {
                          pcVar3 = (char *)puVar2[4];
                          goto LAB_100002e44;
                        }
                        pcVar3 = "com.apple.cvmsCompAgent_armv7";
                      }
                    }
                    else {
                      pcVar3 = "com.apple.cvmsCompAgent3425AMD_x86_64_1";
                    }
                  }
                  else {
                    pcVar3 = "com.apple.cvmsCompAgentLegacy_x86_64_1";
                  }
                }
                else {
                  pcVar3 = "com.apple.cvmsCompAgent3600_arm64_1";
                }
              }
              else {
                pcVar3 = "com.apple.cvmsCompAgent3600_x86_64_1";
              }
            }
            else {
              pcVar3 = "com.apple.cvmsCompAgent_x86_64_1";
            }
          }
          else {
            pcVar3 = "com.apple.cvmsCompAgent3425AMD_x86_64";
          }
        }
        else {
          pcVar3 = "com.apple.cvmsCompAgentLegacy_x86_64";
        }
      }
      else {
        pcVar3 = "com.apple.cvmsCompAgent3600_arm64";
      }
    }
    else {
      pcVar3 = "com.apple.cvmsCompAgent3600_x86_64";
    }
  }
  else {
    pcVar3 = "com.apple.cvmsCompAgent_x86_64";
  }
  puVar2[4] = pcVar3;
LAB_100002e44:
  puVar4 = (undefined8 *)_my_xpc_connection_create_mach_service(pcVar3);
  puVar2[6] = puVar4;
  local_78 = PTR___NSConcreteStackBlock_10000c4a0;
  local_70 = 0x40000000;
  local_68 = ___cvmsAllocInitServerCompiler_block_invoke;
  puStack_60 = &___block_descriptor_tmp;
  *(undefined1 *)(puVar4 + 4) = 1;
  local_58 = puVar2;
  pvVar5 = __Block_copy(&local_78);
  puVar4[5] = pvVar5;
  _xpc_connection_set_event_handler(*puVar4,pvVar5);
  if (*(char *)(param_1 + 0x76) == '\0') {
    puVar4 = (undefined8 *)puVar2[6];
    uVar1 = *(undefined4 *)(puVar2 + 0x14);
    *(undefined1 *)(puVar4 + 6) = 1;
    *(undefined4 *)((long)puVar4 + 0x34) = uVar1;
    _xpc_connection_set_target_uid(*puVar4);
  }
  _xpc_connection_resume(*(undefined8 *)puVar2[6]);
  *param_2 = puVar2;
  return;
}



// ============================================
// SECURITY-RELEVANT: _cvmsAllocInitServerThread @ 0x100002f0c
// Size: 684 bytes, Params: 0
// ============================================

undefined8 _cvmsAllocInitServerThread(long param_1,undefined8 *param_2)

{
  undefined4 uVar1;
  undefined *puVar2;
  code *pcVar3;
  kern_return_t kVar4;
  int iVar5;
  undefined8 *puVar6;
  undefined8 *puVar7;
  void *pvVar8;
  long lVar9;
  undefined8 uVar10;
  undefined *local_70;
  undefined8 local_68;
  code *local_60;
  undefined *puStack_58;
  long local_50;
  memory_object_size_t local_48;
  
  puVar6 = (undefined8 *)_malloc_type_calloc(1,0xa8,0x10200401ddd0776);
  puVar6[0x11] = 0x7fffffffffffffff;
  puVar6[1] = 0;
  *puVar6 = 0;
  puVar6[3] = 0;
  puVar6[2] = 0;
  puVar6[5] = 0;
  puVar6[4] = 0;
  _pthread_mutex_init((pthread_mutex_t *)(puVar6 + 7),(pthread_mutexattr_t *)0x0);
  *(mach_port_t *)(puVar6 + 0x10) = 0;
  puVar2 = PTR__mach_task_self__10000c4f8;
  kVar4 = _vm_allocate(*(vm_map_t *)PTR__mach_task_self__10000c4f8,puVar6 + 0x13,0x800000,3);
  if (kVar4 == 0) {
    local_48 = CONCAT44(local_48._4_4_,0x21);
    kVar4 = _vm_purgable_control(*(vm_map_t *)puVar2,puVar6[0x13],0,(int *)&local_48);
    if ((kVar4 != 0) &&
       (iVar5 = _os_log_type_enabled(PTR___os_log_default_10000c4b0,0x10), iVar5 != 0)) {
      _cvmsAllocInitServerThread_cold_1(kVar4);
    }
    local_48 = 0x800000;
    kVar4 = _mach_make_memory_entry_64
                      (*(vm_map_t *)puVar2,&local_48,puVar6[0x13],3,(mach_port_t *)(puVar6 + 0x10),0
                      );
    if (DAT_fffffc10c != 0) {
      if (DAT_fffffc10c == 0) {
LAB_1000031b4:
                    /* WARNING: Does not return */
        pcVar3 = (code *)SoftwareBreakpoint(1,0x1000031b8);
        (*pcVar3)();
      }
      DataMemoryBarrier(2,2);
      if (DAT_fffffc10c - 2 < 2) {
        UnkSytemRegWrite(3,6,0xf,1,5,lRam0000000fffffc110);
        InstructionSynchronizationBarrier();
        lVar9 = UnkSytemRegRead(3,6,0xf,1,5);
      }
      else {
        if (DAT_fffffc10c != 1) goto LAB_1000031b4;
        UnkSytemRegWrite(3,4,0xf,2,7,lRam0000000fffffc110);
        InstructionSynchronizationBarrier();
        lVar9 = UnkSytemRegRead(3,4,0xf,2,7);
      }
      if (lRam0000000fffffc110 != lVar9) goto LAB_1000031b4;
    }
    if (kVar4 == 0) {
      uVar10 = 0;
    }
    else {
      _vm_deallocate(*(vm_map_t *)puVar2,puVar6[0x13],0x800000);
      _free(puVar6);
      puVar6 = (undefined8 *)0x0;
      uVar10 = 0x209;
    }
    puVar7 = (undefined8 *)_my_xpc_connection_create_mach_service(*(undefined8 *)(param_1 + 0x20));
    puVar6[0xf] = puVar7;
    local_70 = PTR___NSConcreteStackBlock_10000c4a0;
    local_68 = 0x40000000;
    local_60 = ___cvmsAllocInitServerThread_block_invoke;
    puStack_58 = &___block_descriptor_tmp_37;
    *(undefined1 *)(puVar7 + 4) = 1;
    local_50 = param_1;
    pvVar8 = __Block_copy(&local_70);
    puVar7[5] = pvVar8;
    _xpc_connection_set_event_handler(*puVar7,pvVar8);
    if (*(char *)(*(long *)(param_1 + 0x10) + 0x76) == '\0') {
      puVar7 = (undefined8 *)puVar6[0xf];
      uVar1 = *(undefined4 *)(param_1 + 0xa0);
      *(undefined1 *)(puVar7 + 6) = 1;
      *(undefined4 *)((long)puVar7 + 0x34) = uVar1;
      _xpc_connection_set_target_uid(*puVar7);
    }
    _xpc_connection_resume(*(undefined8 *)puVar6[0xf]);
  }
  else {
    _free(puVar6);
    puVar6 = (undefined8 *)0x0;
    uVar10 = 0x209;
  }
  *param_2 = puVar6;
  return uVar10;
}



// ============================================
// SECURITY-RELEVANT: _cvmsCheckCompiler @ 0x1000031b8
// Size: 400 bytes, Params: 0
// ============================================

ulong _cvmsCheckCompiler(long param_1)

{
  dispatch_time_t when;
  undefined8 uVar1;
  undefined *puVar2;
  undefined *puVar3;
  uint uVar4;
  long *plVar5;
  void *context;
  ulong uVar6;
  
  context = *(void **)(param_1 + 0x10);
  if (*(char *)((long)context + 0x74) == '\0') {
    when = _dispatch_time(0,20000000000);
    _dispatch_after_f(when,*(dispatch_queue_t *)((long)context + 8),context,_cvmsRunTimer);
    *(undefined1 *)((long)context + 0x74) = 1;
  }
  uVar1 = _xpc_dictionary_create(0,0,0);
  _xpc_dictionary_set_int64(uVar1,"message",0);
  puVar2 = (undefined *)
           _my_xpc_connection_send_message_with_reply_sync(*(undefined8 *)(param_1 + 0x30),uVar1);
  _xpc_release(uVar1);
  puVar3 = (undefined *)_xpc_get_type(puVar2);
  if (puVar3 == PTR___xpc_type_dictionary_10000c4e0) {
    uVar6 = _xpc_dictionary_get_int64(puVar2,"error");
    _xpc_release(puVar2);
    *(undefined1 *)(param_1 + 0xb2) = 1;
    if ((int)uVar6 == 0) {
      return uVar6;
    }
    if ((int)uVar6 == 0x221) {
LAB_100003308:
      *(undefined1 *)(param_1 + 0xb2) = 0;
      if (*(char *)(param_1 + 0xb0) == '\0') {
        for (plVar5 = *(long **)(param_1 + 0x18); plVar5 != (long *)0x0; plVar5 = (long *)*plVar5) {
          *(undefined1 *)((long)plVar5 + 0xa6) = 0;
        }
        *(undefined1 *)(param_1 + 0xb0) = 1;
      }
      return 0x206;
    }
  }
  else {
    puVar3 = (undefined *)_xpc_get_type(puVar2);
    if (puVar3 == PTR___xpc_type_error_10000c4e8) {
      if (puVar2 == PTR___xpc_error_connection_interrupted_10000c4b8) {
        _xpc_release(puVar2);
        goto LAB_100003308;
      }
      uVar4 = 0x223;
      if (puVar2 != PTR___xpc_error_connection_invalid_10000c4c0) {
        uVar4 = 0x224;
      }
      uVar6 = (ulong)uVar4;
    }
    else {
      uVar6 = 0x210;
    }
    _xpc_release(puVar2);
    *(undefined1 *)(param_1 + 0xb2) = 1;
  }
  uVar4 = 0x206;
  if ((int)(uint)uVar6 < 0x220) {
    uVar4 = (uint)uVar6;
  }
  return (ulong)uVar4;
}



// ============================================
// SECURITY-RELEVANT: _cvmsCreateCompilerService @ 0x100003348
// Size: 360 bytes, Params: 0
// ============================================

ulong _cvmsCreateCompilerService(long param_1)

{
  uint uVar1;
  undefined8 uVar2;
  undefined *puVar3;
  undefined *puVar4;
  uint uVar5;
  long lVar6;
  ulong uVar7;
  
  lVar6 = *(long *)(param_1 + 0x28);
  uVar2 = _xpc_dictionary_create(0,0,0);
  _xpc_dictionary_set_int64(uVar2,"message",2);
  _xpc_dictionary_set_string(uVar2,"bitcode_name",*(undefined8 *)(lVar6 + 0x2a8));
  _xpc_dictionary_set_string(uVar2,"plugin_name",*(undefined8 *)(lVar6 + 0x2b0));
  _xpc_dictionary_set_uint64(uVar2,"options",*(undefined4 *)(lVar6 + 0x288));
  _xpc_dictionary_set_int64(uVar2,"arch_type",*(undefined4 *)(lVar6 + 0x28c));
  _xpc_dictionary_set_mach_send(uVar2,"base_port",*(undefined4 *)(param_1 + 0x80));
  _xpc_dictionary_set_uint64(uVar2,"base_size",0x800000);
  puVar3 = (undefined *)
           _my_xpc_connection_send_message_with_reply_sync(*(undefined8 *)(param_1 + 0x78),uVar2);
  puVar4 = (undefined *)_xpc_get_type();
  if (puVar4 == PTR___xpc_type_dictionary_10000c4e0) {
    uVar7 = _xpc_dictionary_get_int64(puVar3,"error");
  }
  else {
    puVar4 = (undefined *)_xpc_get_type(puVar3);
    uVar5 = 0x223;
    if (puVar3 != PTR___xpc_error_connection_invalid_10000c4c0) {
      uVar5 = 0x224;
    }
    uVar1 = 0x221;
    if (puVar3 != PTR___xpc_error_connection_interrupted_10000c4b8) {
      uVar1 = uVar5;
    }
    uVar5 = 0x210;
    if (puVar4 == PTR___xpc_type_error_10000c4e8) {
      uVar5 = uVar1;
    }
    uVar7 = (ulong)uVar5;
  }
  _xpc_release(puVar3);
  _xpc_release(uVar2);
  *(undefined1 *)(*(long *)(param_1 + 0x10) + 0xb2) = 1;
  return uVar7;
}



// ============================================
// SECURITY-RELEVANT: _cvmsReadServiceCache @ 0x1000034b0
// Size: 1232 bytes, Params: 0
// ============================================

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void _cvmsReadServiceCache(long *param_1)

{
  byte bVar1;
  ushort uVar2;
  uint uVar3;
  int iVar4;
  size_t sVar5;
  FILE *pFVar6;
  FILE *pFVar7;
  long *plVar8;
  void *pvVar9;
  long *plVar10;
  long lVar11;
  long lVar12;
  undefined1 (*pauVar13) [16];
  ulong uVar14;
  ulong uVar15;
  long lVar16;
  long lVar18;
  undefined1 auVar17 [16];
  long local_498;
  long local_490;
  long lStack_488;
  long local_480;
  undefined8 local_478;
  char acStack_470 [1024];
  long local_70;
  
  local_70 = *(long *)PTR____stack_chk_guard_10000c4a8;
  lStack_488 = 0;
  local_490 = 0;
  local_478 = 0;
  local_480 = 0;
  plVar8 = param_1;
  if (((*(long *)param_1[4] != -1) && (*param_1 != -1)) && (param_1[1] != -1)) {
    _cvmsArchTypeString(*(undefined4 *)((long)param_1 + 0x28c));
    _snprintf(acStack_470,0x400,"/System/Library/Caches/com.apple.CVMS/%s.%s.%u.maps");
    if (*(char *)(param_1[4] + 0x77) == '\0') {
      pFVar6 = (FILE *)_openServiceCacheFile(acStack_470,0);
      plVar8 = (long *)0x0;
      if (pFVar6 != (FILE *)0x0) {
        sVar5 = _strlen(acStack_470);
        builtin_strncpy(acStack_470 + sVar5 + -4,"data",5);
        _cvmsFileCheckSum(acStack_470,&local_490);
        pFVar7 = _fopen(acStack_470,"r");
        if (pFVar7 != (FILE *)0x0) {
          plVar8 = (long *)_malloc_type_malloc(0x50,0x1000040d9c97d19);
          _fread(plVar8,0x50,1,pFVar6);
          if (((plVar8[3] == local_490) && (plVar8[4] == lStack_488)) &&
             ((plVar8[5] == local_480 && (plVar8[6] == local_478)))) {
            if ((((int)plVar8[7] == 0x13303bb) && (*plVar8 == *(long *)param_1[4])) &&
               ((plVar8[1] == *param_1 &&
                (((plVar8[2] == param_1[1] && (*(short *)((long)plVar8 + 0x44) != 0)) &&
                 (*(int *)((long)plVar8 + 0x3c) == (int)param_1[0x51])))))) {
              lVar11 = param_1[7];
              uVar3 = *(uint *)(plVar8 + 8);
              uVar14 = (ulong)*(ushort *)((long)plVar8 + 0x4a) + (ulong)uVar3 * 0x38;
              plVar8 = (long *)_malloc_type_realloc(plVar8,uVar14,0x1000040d9c97d19);
              if (0x4f < uVar14) {
                uVar2 = *(ushort *)((long)plVar8 + 0x4a);
                _fread(plVar8 + 10,uVar14 - 0x50,1,pFVar6);
                iVar4 = _strncmp((char *)((long)plVar8 + (ulong)*(ushort *)((long)plVar8 + 0x46)),
                                 (char *)param_1[0x53],0x400);
                if ((iVar4 == 0) &&
                   (iVar4 = _strncmp((char *)((long)plVar8 + (ulong)*(ushort *)(plVar8 + 9)),
                                     (char *)param_1[0x54],0x400), iVar4 == 0)) {
                  uVar14 = *(ulong *)(lVar11 + 0x30);
                  pvVar9 = (void *)_malloc_type_calloc(1,uVar14,0x100004077774924);
                  if (uVar3 != 0) {
                    pauVar13 = (undefined1 (*) [16])((long)plVar8 + (ulong)uVar2);
                    lVar18 = DAT_100008c40._8_8_;
                    lVar16 = (long)DAT_100008c40;
                    do {
                      plVar10 = (long *)_malloc_type_calloc(1,0xb0,0x10a004075bf40be);
                      plVar10[5] = 0;
                      plVar10[8] = lVar18;
                      plVar10[7] = lVar16;
                      plVar10[6] = 0;
                      *(undefined2 *)((long)plVar10 + 0x9c) = 0;
                      auVar17 = pauVar13[1];
                      lVar12 = *(long *)pauVar13[2];
                      plVar10[0x12] = *(long *)(pauVar13[2] + 8);
                      plVar10[0x11] = lVar12;
                      plVar10[0x10] = auVar17._8_8_;
                      plVar10[0xf] = auVar17._0_8_;
                      *(undefined1 *)((long)plVar10 + 0x9e) = 1;
                      *(undefined4 *)((long)plVar10 + 0xa4) = *(undefined4 *)pauVar13[3];
                      bVar1 = *(byte *)(plVar10 + 0xf);
                      *(int *)(param_1 + 0x4f) = (int)param_1[0x4f] + 1;
                      *plVar10 = param_1[((ulong)bVar1 & 0x3f) + 9];
                      param_1[((ulong)bVar1 & 0x3f) + 9] = (long)plVar10;
                      if (*plVar10 != 0) {
                        *(long **)(*plVar10 + 8) = plVar10;
                      }
                      _cvmsPoolAlloc(*(undefined8 *)(lVar11 + 0x20),*(undefined8 *)*pauVar13);
                      uVar15 = plVar10[8];
                      if (uVar15 < uVar14) {
                        if (*(char *)((long)pvVar9 + uVar15) == '\0') goto LAB_100003838;
                      }
                      else {
                        uVar14 = uVar14 + 1;
                        pvVar9 = (void *)_malloc_type_realloc(pvVar9,uVar14,0x24325bc6);
                        *(undefined1 *)((long)pvVar9 + uVar15) = 0;
LAB_100003838:
                        _cvmsRetainHeap(lVar11,uVar15);
                        *(undefined1 *)((long)pvVar9 + uVar15) = 1;
                      }
                      _fread((void *)plVar10[7],*(size_t *)*pauVar13,1,pFVar7);
                      auVar17 = NEON_ext(*pauVar13,*pauVar13,8,1);
                      plVar10[10] = auVar17._8_8_;
                      plVar10[9] = auVar17._0_8_;
                      local_498 = plVar10[7];
                      _cvmsHashDigestForData(plVar10 + 0xb,0,&local_498,plVar10 + 10,1);
                      *(undefined1 *)((long)plVar10 + 0x9d) = 2;
                      lVar12 = param_1[0x4a];
                      plVar10[3] = lVar12;
                      param_1[0x4a] = (long)plVar10;
                      if (lVar12 != 0) {
                        *(long **)(lVar12 + 0x20) = plVar10;
                      }
                      if (param_1[0x4b] == 0) {
                        param_1[0x4b] = (long)plVar10;
                      }
                      param_1[0x4c] = param_1[0x4c] + plVar10[10];
                      pauVar13 = (undefined1 (*) [16])(pauVar13[3] + 8);
                      uVar3 = uVar3 - 1;
                    } while (uVar3 != 0);
                  }
                  if (uVar14 != 0) {
                    uVar15 = 0;
                    do {
                      if (*(char *)((long)pvVar9 + uVar15) != '\0') {
                        _cvmsReleaseHeap(lVar11,uVar15);
                      }
                      uVar15 = uVar15 + 1;
                    } while (uVar14 != uVar15);
                  }
                  _free(pvVar9);
                  _cvmsAddToCacheSize(param_1,0);
                }
              }
            }
          }
          else {
            iVar4 = _os_log_type_enabled(PTR___os_log_default_10000c4b0,0x10);
            if (iVar4 != 0) {
              _cvmsReadServiceCache_cold_1();
            }
          }
          _free(plVar8);
          _fclose(pFVar7);
        }
        uVar3 = _fclose(pFVar6);
        plVar8 = (long *)(ulong)uVar3;
      }
    }
    else {
      _unlink(acStack_470);
      sVar5 = _strlen(acStack_470);
      builtin_strncpy(acStack_470 + sVar5 + -4,"data",5);
      uVar3 = _unlink(acStack_470);
      plVar8 = (long *)(ulong)uVar3;
    }
  }
  if (*(long *)PTR____stack_chk_guard_10000c4a8 != local_70) {
                    /* WARNING: Subroutine does not return */
    ___stack_chk_fail(plVar8);
  }
  return;
}



// ============================================
// SECURITY-RELEVANT: _cvmsTermFreeServerThread @ 0x100003980
// Size: 120 bytes, Params: 0
// ============================================

void _cvmsTermFreeServerThread(void *param_1)

{
  undefined *puVar1;
  code *pcVar2;
  ulong unaff_x30;
  
  _xpc_connection_cancel(**(undefined8 **)((long)param_1 + 0x78));
  _my_xpc_connection_release(*(undefined8 *)((long)param_1 + 0x78));
  puVar1 = PTR__mach_task_self__10000c4f8;
  _mach_port_deallocate
            (*(ipc_space_t *)PTR__mach_task_self__10000c4f8,
             *(mach_port_name_t *)((long)param_1 + 0x80));
  *(undefined4 *)((long)param_1 + 0x80) = 0;
  _vm_deallocate(*(vm_map_t *)puVar1,*(vm_address_t *)((long)param_1 + 0x98),0x800000);
  _pthread_mutex_destroy((pthread_mutex_t *)((long)param_1 + 0x38));
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar2 = (code *)SoftwareBreakpoint(0xc471,0x1000039f4);
    (*pcVar2)();
  }
  _free(param_1);
  return;
}



// ============================================
// SECURITY-RELEVANT: _cvmsTermFreeServerCompiler @ 0x1000039f8
// Size: 88 bytes, Params: 0
// ============================================

void _cvmsTermFreeServerCompiler(void *param_1)

{
  code *pcVar1;
  ulong unaff_x30;
  
  _pthread_cond_destroy((pthread_cond_t *)((long)param_1 + 0x38));
  _pthread_cond_destroy((pthread_cond_t *)((long)param_1 + 0x68));
  _xpc_connection_cancel(**(undefined8 **)((long)param_1 + 0x30));
  _my_xpc_connection_release(*(undefined8 *)((long)param_1 + 0x30));
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100003a4c);
    (*pcVar1)();
  }
  _free(param_1);
  return;
}



// ============================================
// SECURITY-RELEVANT: _cvmsServerServiceDetach @ 0x100003a50
// Size: 1024 bytes, Params: 0
// ============================================

ulong _cvmsServerServiceDetach(long *param_1)

{
  uint uVar1;
  long *plVar2;
  undefined *puVar3;
  undefined *puVar4;
  undefined8 uVar5;
  undefined *puVar6;
  undefined *puVar7;
  long lVar8;
  long *plVar9;
  void *pvVar10;
  uint uVar11;
  ulong uVar12;
  long lVar13;
  long *plVar14;
  long *plVar15;
  long lVar16;
  
  lVar13 = param_1[2];
  pvVar10 = *(void **)(lVar13 + 0x28);
  lVar16 = *(long *)((long)pvVar10 + 0x20);
  _pthread_mutex_lock((pthread_mutex_t *)(lVar16 + 0x10));
  lVar8 = *param_1;
  plVar9 = (long *)param_1[1];
  if (lVar8 != 0) {
    *(long **)(lVar8 + 8) = plVar9;
  }
  if (plVar9 == (long *)0x0) {
    *(long *)(lVar13 + 0x30) = lVar8;
  }
  else {
    *plVar9 = lVar8;
  }
  *param_1 = 0;
  param_1[1] = 0;
  param_1[2] = 0;
  if ((*(uint *)((long)pvVar10 + 0x288) >> 1 & 1) == 0) {
LAB_100003ab4:
    uVar12 = 0;
  }
  else {
    for (lVar8 = *(long *)((long)pvVar10 + 0x40); lVar8 != 0; lVar8 = *(long *)(lVar8 + 0x18)) {
      if (*(long *)(lVar8 + 0x30) != 0) goto LAB_100003ab4;
    }
    if (((*(uint *)((long)pvVar10 + 0x288) >> 8 & 1) != 0) &&
       (*(char *)((long)pvVar10 + 0x2ba) != '\0')) {
      _cvmsWriteServiceCache(pvVar10);
    }
    **(undefined1 **)((long)pvVar10 + 0x290) = 0;
    puVar4 = PTR___xpc_type_dictionary_10000c4e0;
    puVar3 = PTR___xpc_error_connection_invalid_10000c4c0;
    lVar8 = *(long *)((long)pvVar10 + 0x40);
    if (lVar8 == 0) {
      uVar12 = 0;
    }
    else {
      uVar12 = 0;
      do {
        if (*(char *)(lVar8 + 0xa6) != '\0') {
          _pthread_mutex_unlock((pthread_mutex_t *)(lVar16 + 0x10));
          _pthread_mutex_lock((pthread_mutex_t *)(lVar8 + 0x38));
          uVar5 = _xpc_dictionary_create(0,0,0);
          _xpc_dictionary_set_int64(uVar5,"message",3);
          puVar6 = (undefined *)
                   _my_xpc_connection_send_message_with_reply_sync
                             (*(undefined8 *)(lVar8 + 0x78),uVar5);
          _xpc_release(uVar5);
          puVar7 = (undefined *)_xpc_get_type(puVar6);
          if (puVar7 == puVar4) {
            uVar12 = _xpc_dictionary_get_int64(puVar6,"error");
          }
          else {
            puVar7 = (undefined *)_xpc_get_type(puVar6);
            uVar11 = 0x223;
            if (puVar6 != puVar3) {
              uVar11 = 0x224;
            }
            uVar1 = 0x221;
            if (puVar6 != PTR___xpc_error_connection_interrupted_10000c4b8) {
              uVar1 = uVar11;
            }
            uVar11 = 0x210;
            if (puVar7 == PTR___xpc_type_error_10000c4e8) {
              uVar11 = uVar1;
            }
            uVar12 = (ulong)uVar11;
          }
          _xpc_release(puVar6);
          *(undefined1 *)(*(long *)(lVar8 + 0x10) + 0xb2) = 1;
          _pthread_mutex_lock((pthread_mutex_t *)(lVar16 + 0x10));
          _pthread_mutex_unlock((pthread_mutex_t *)(lVar8 + 0x38));
          *(undefined1 *)(lVar8 + 0xa6) = 0;
          uVar11 = (uint)uVar12;
          if (uVar11 != 0) {
            if (uVar11 == 0x222) {
              lVar13 = *(long *)(lVar8 + 0x10);
              if (*(char *)(lVar13 + 0xb0) == '\0') {
                for (plVar9 = *(long **)(lVar13 + 0x18); plVar9 != (long *)0x0;
                    plVar9 = (long *)*plVar9) {
                  *(undefined1 *)((long)plVar9 + 0xa6) = 0;
                }
                uVar12 = 0;
                *(undefined1 *)(lVar13 + 0xb0) = 1;
              }
              else {
                uVar12 = 0;
              }
            }
            else if (uVar11 == 0x221) {
              lVar13 = *(long *)(lVar8 + 0x10);
              *(undefined1 *)(lVar13 + 0xb2) = 0;
              if (*(char *)(lVar13 + 0xb0) == '\0') {
                for (plVar9 = *(long **)(lVar13 + 0x18); plVar9 != (long *)0x0;
                    plVar9 = (long *)*plVar9) {
                  *(undefined1 *)((long)plVar9 + 0xa6) = 0;
                }
                *(undefined1 *)(lVar13 + 0xb0) = 1;
              }
              uVar12 = 0x206;
            }
            else {
              uVar1 = 0x206;
              if ((int)uVar11 < 0x220) {
                uVar1 = uVar11;
              }
              uVar12 = (ulong)uVar1;
            }
          }
        }
        lVar8 = *(long *)(lVar8 + 0x18);
      } while (lVar8 != 0);
    }
    _cvmsClearServiceHash(pvVar10);
    _cvmsClearServiceLog(pvVar10);
    lVar8 = *(long *)((long)pvVar10 + 0x10);
    plVar9 = *(long **)((long)pvVar10 + 0x38);
    lVar13 = *(long *)((long)pvVar10 + 0x18);
    if (lVar8 != 0) {
      *(long *)(lVar8 + 0x18) = lVar13;
    }
    if (lVar13 == 0) {
      *(long *)(lVar16 + 0x60) = lVar8;
    }
    else {
      *(long *)(lVar13 + 0x10) = lVar8;
    }
    *(long *)((long)pvVar10 + 0x10) = 0;
    *(undefined8 *)((long)pvVar10 + 0x18) = 0;
    *(undefined8 *)((long)pvVar10 + 0x20) = 0;
    lVar8 = *(long *)((long)pvVar10 + 0x28);
    lVar13 = *(long *)((long)pvVar10 + 0x30);
    if (lVar8 != 0) {
      *(long *)(lVar8 + 0x30) = lVar13;
    }
    if (lVar13 == 0) {
      plVar9[3] = lVar8;
    }
    else {
      *(long *)(lVar13 + 0x28) = lVar8;
      lVar8 = plVar9[3];
    }
    *(long *)((long)pvVar10 + 0x28) = 0;
    *(undefined8 *)((long)pvVar10 + 0x30) = 0;
    *(undefined8 *)((long)pvVar10 + 0x38) = 0;
    if (lVar8 == 0) {
      lVar8 = *plVar9;
      plVar14 = (long *)plVar9[1];
      if (lVar8 != 0) {
        *(long **)(lVar8 + 8) = plVar14;
      }
      if (plVar14 == (long *)0x0) {
        *(long *)(lVar16 + 0x68) = lVar8;
      }
      else {
        *plVar14 = lVar8;
      }
      *plVar9 = 0;
      plVar9[1] = 0;
      plVar9[2] = 0;
      _cvmsDeletePool(plVar9[4]);
      _free((void *)plVar9[5]);
      _free(plVar9);
    }
    plVar9 = *(long **)((long)pvVar10 + 0x40);
    while (plVar9 != (long *)0x0) {
      while( true ) {
        plVar15 = (long *)plVar9[3];
        plVar14 = (long *)plVar9[2];
        lVar8 = plVar9[4];
        if (plVar15 != (long *)0x0) {
          plVar15[4] = lVar8;
        }
        if (lVar8 == 0) {
          *(long **)((long)pvVar10 + 0x40) = plVar15;
        }
        else {
          *(long **)(lVar8 + 0x18) = plVar15;
        }
        plVar9[3] = 0;
        plVar9[4] = 0;
        plVar9[5] = 0;
        lVar8 = *plVar9;
        plVar2 = (long *)plVar9[1];
        if (lVar8 != 0) {
          *(long **)(lVar8 + 8) = plVar2;
        }
        if (plVar2 == (long *)0x0) {
          plVar14[3] = lVar8;
        }
        else {
          *plVar2 = lVar8;
        }
        *plVar9 = 0;
        plVar9[1] = 0;
        plVar9[2] = 0;
        _cvmsTermFreeServerThread();
        plVar9 = plVar15;
        if ((plVar14[3] == 0) &&
           (*(undefined1 *)(plVar14 + 0x16) = 1, *(char *)((long)plVar14 + 0xb2) == '\0')) break;
        if (plVar15 == (long *)0x0) goto LAB_100003de4;
      }
      lVar8 = *plVar14;
      plVar15 = (long *)plVar14[1];
      if (lVar8 != 0) {
        *(long **)(lVar8 + 8) = plVar15;
      }
      if (plVar15 == (long *)0x0) {
        *(long *)(lVar16 + 0x58) = lVar8;
      }
      else {
        *plVar15 = lVar8;
      }
      *plVar14 = 0;
      plVar14[1] = 0;
      plVar14[2] = 0;
      _cvmsTermFreeServerCompiler(plVar14);
    }
LAB_100003de4:
    _free(*(void **)((long)pvVar10 + 0x290));
    _free(*(void **)((long)pvVar10 + 0x298));
    _free(*(void **)((long)pvVar10 + 0x2a0));
    _free(*(void **)((long)pvVar10 + 0x2a8));
    _free(*(void **)((long)pvVar10 + 0x2b0));
    _free(pvVar10);
    if (*(long *)(lVar16 + 0x60) == 0) {
      _CFRelease(*(undefined8 *)(lVar16 + 0x50));
      *(undefined8 *)(lVar16 + 0x50) = 0;
    }
  }
  _pthread_mutex_unlock((pthread_mutex_t *)(lVar16 + 0x10));
  return uVar12;
}



// ============================================
// SECURITY-RELEVANT: _cvmsClearServiceHash @ 0x100003e50
// Size: 244 bytes, Params: 0
// ============================================

void _cvmsClearServiceHash(long param_1)

{
  long lVar1;
  char cVar2;
  long lVar3;
  long lVar4;
  undefined4 uVar5;
  long *plVar6;
  long *plVar7;
  
  lVar4 = 0;
  do {
    plVar6 = *(long **)(param_1 + 0x48 + lVar4 * 8);
    while (plVar7 = plVar6, plVar6 != (long *)0x0) {
      while( true ) {
        plVar6 = (long *)*plVar7;
        *(undefined1 *)((long)plVar7 + 0x9e) = 0;
        plVar7[0x10] = 0;
        plVar7[0xf] = 0;
        plVar7[0x12] = 0;
        plVar7[0x11] = 0;
        *plVar7 = 0;
        plVar7[1] = 0;
        if ((int)plVar7[0x14] == 0) break;
        lVar3 = *(long *)(param_1 + 0x248);
        *plVar7 = lVar3;
        *(long **)(param_1 + 0x248) = plVar7;
        if (lVar3 != 0) {
          *(long **)(lVar3 + 8) = plVar7;
        }
        plVar7 = plVar6;
        if (plVar6 == (long *)0x0) goto LAB_100003f14;
      }
      cVar2 = *(char *)((long)plVar7 + 0x9d);
      if (cVar2 == '\x02') {
        lVar3 = plVar7[3];
        lVar1 = plVar7[4];
        if (lVar3 == 0) {
          *(long *)(param_1 + 600) = lVar1;
          if (lVar1 == 0) goto LAB_100003ef4;
LAB_100003ee4:
          *(long *)(lVar1 + 0x18) = lVar3;
        }
        else {
          *(long *)(lVar3 + 0x20) = lVar1;
          if (lVar1 != 0) goto LAB_100003ee4;
LAB_100003ef4:
          *(long *)(param_1 + 0x250) = lVar3;
        }
        plVar7[3] = 0;
        plVar7[4] = 0;
      }
      uVar5 = 5;
      if (cVar2 == '\x03') {
        uVar5 = 6;
      }
      _cvmsTermFreeServerElement(param_1,plVar7,uVar5);
    }
LAB_100003f14:
    *(undefined8 *)(param_1 + 0x48 + lVar4 * 8) = 0;
    lVar4 = lVar4 + 1;
    if (lVar4 == 0x40) {
      *(undefined4 *)(param_1 + 0x278) = 0;
      *(undefined8 *)(param_1 + 600) = 0;
      *(undefined8 *)(param_1 + 0x260) = 0;
      *(long *)(param_1 + 0x250) = 0;
      return;
    }
  } while( true );
}



// ============================================
// SECURITY-RELEVANT: _cvmsClearServiceLog @ 0x100003f44
// Size: 72 bytes, Params: 0
// ============================================

void _cvmsClearServiceLog(long param_1)

{
  undefined8 *puVar1;
  undefined8 *puVar2;
  
  puVar1 = *(undefined8 **)(param_1 + 0x270);
  while (puVar1 != (undefined8 *)0x0) {
    puVar2 = (undefined8 *)*puVar1;
    *puVar1 = 0;
    _cvmsTermFreeServerElement(param_1,puVar1,0);
    puVar1 = puVar2;
  }
  *(undefined8 *)(param_1 + 0x270) = 0;
  return;
}



// ============================================
// SECURITY-RELEVANT: _cvmsServerServiceControl @ 0x100003f8c
// Size: 204 bytes, Params: 0
// ============================================

undefined4 _cvmsServerServiceControl(long param_1,int param_2,ulong param_3)

{
  undefined4 uVar1;
  long lVar2;
  long lVar3;
  
  lVar2 = *(long *)(*(long *)(param_1 + 0x10) + 0x28);
  lVar3 = *(long *)(lVar2 + 0x20);
  _pthread_mutex_lock((pthread_mutex_t *)(lVar3 + 0x10));
  if (param_2 == 2) {
    if (param_3 < 0x14) {
      uVar1 = 0;
      *(undefined8 *)(lVar2 + 0x280) = 0x14;
    }
    else {
      uVar1 = 0;
      *(ulong *)(lVar2 + 0x280) = param_3;
    }
  }
  else if (param_2 == 1) {
    uVar1 = 0x213;
    if ((*(byte *)(lVar2 + 0x289) & 1) != 0) {
      uVar1 = 0;
    }
    if (param_3 != 0) {
      _cvmsWriteServiceCache(lVar2);
    }
  }
  else if (param_2 == 0) {
    if (param_3 != 0) {
      if ((*(byte *)(lVar2 + 0x289) >> 2 & 1) == 0) {
        uVar1 = 0x20d;
        goto LAB_10000403c;
      }
      _cvmsClearServiceHash(lVar2);
    }
    uVar1 = 0;
  }
  else {
    uVar1 = 0x212;
  }
LAB_10000403c:
  _pthread_mutex_unlock((pthread_mutex_t *)(lVar3 + 0x10));
  return uVar1;
}



// ============================================
// SECURITY-RELEVANT: _cvmsServerServiceGetMemory @ 0x100004058
// Size: 144 bytes, Params: 0
// ============================================

undefined8
_cvmsServerServiceGetMemory(long param_1,ulong param_2,undefined4 *param_3,undefined8 *param_4)

{
  long lVar1;
  undefined8 uVar2;
  
  _pthread_mutex_lock((pthread_mutex_t *)&DAT_100010010);
  lVar1 = *(long *)(*(long *)(*(long *)(param_1 + 0x10) + 0x28) + 0x38);
  if (param_2 < *(ulong *)(lVar1 + 0x30)) {
    uVar2 = 0;
    lVar1 = *(long *)(lVar1 + 0x28) + param_2 * 0x18;
    *param_3 = *(undefined4 *)(lVar1 + 0x10);
    *param_4 = *(undefined8 *)(lVar1 + 8);
  }
  else {
    uVar2 = 0x209;
  }
  _pthread_mutex_unlock((pthread_mutex_t *)&DAT_100010010);
  return uVar2;
}



// ============================================
// SECURITY-RELEVANT: _cvmsServerElementBuild @ 0x1000040e8
// Size: 2728 bytes, Params: 0
// ============================================

/* WARNING: Removing unreachable block (ram,0x00010000489c) */

ulong _cvmsServerElementBuild
                (ulong param_1,ulong *param_2,ulong *param_3,long param_4,ulong param_5,
                undefined8 *param_6)

{
  ulong *puVar1;
  uint uVar2;
  byte bVar3;
  ulong *puVar4;
  code *pcVar5;
  bool bVar6;
  kern_return_t kVar7;
  int iVar8;
  uint uVar9;
  long *plVar10;
  time_t tVar11;
  undefined8 uVar12;
  ulong uVar13;
  undefined8 uVar14;
  undefined8 uVar15;
  undefined *puVar16;
  undefined *puVar17;
  char cVar18;
  long lVar19;
  long *plVar20;
  int iVar21;
  long lVar22;
  long lVar23;
  char *pcVar24;
  ulong uVar25;
  long lVar26;
  long lVar27;
  ulong uVar28;
  bool bVar29;
  ulong uVar30;
  bool bVar31;
  ulong local_d0;
  long local_a8;
  ulong local_90;
  ulong uStack_88;
  ulong local_80;
  long lStack_78;
  long local_70;
  
  local_70 = *(long *)PTR____stack_chk_guard_10000c4a8;
  if ((((param_1 == 0) || (local_a8 = *(long *)(param_1 + 0x10), local_a8 == 0)) ||
      (lVar23 = *(long *)(local_a8 + 0x28), lVar23 == 0)) ||
     (lVar22 = *(long *)(lVar23 + 0x20), lVar22 == 0)) {
    uVar25 = 0x207;
    goto LAB_1000041d4;
  }
  lVar26 = *(long *)(local_a8 + 0x10);
  _pthread_mutex_lock((pthread_mutex_t *)(lVar22 + 0x10));
  if (**(char **)(lVar23 + 0x2a0) == '\0') {
    uVar9 = _pthread_mutex_unlock((pthread_mutex_t *)(lVar22 + 0x10));
    param_1 = (ulong)uVar9;
    uVar25 = 0x20a;
    goto LAB_1000041d4;
  }
  uStack_88 = 0;
  local_90 = 0;
  lStack_78 = 0;
  local_80 = 0;
  uVar9 = (uint)param_5;
  if ((uVar9 >> 3 & 1) == 0) {
    _cvmsHashDigestForData(&local_90,param_5,param_2,param_3,param_4);
    plVar10 = (long *)_cvmsHashFindFunc(lVar23,&local_90);
    if (plVar10 == (long *)0x0) goto LAB_100004258;
    pcVar24 = (char *)((long)plVar10 + 0x9d);
    cVar18 = *pcVar24;
    *(int *)(plVar10 + 0x15) = (int)plVar10[0x15] + 1;
    if (cVar18 == '\x03') {
      uVar25 = (ulong)*(uint *)(plVar10 + 0x13);
      if (*(uint *)(plVar10 + 0x13) == 0) goto LAB_100004258;
LAB_100004944:
      uVar9 = _pthread_mutex_unlock((pthread_mutex_t *)(lVar22 + 0x10));
      param_1 = (ulong)uVar9;
      goto LAB_1000041d4;
    }
    if ((int)plVar10[0x14] == 0) {
      iVar8 = _cvmsRetainHeap(*(undefined8 *)(lVar23 + 0x38),plVar10[8]);
      if (iVar8 == 0) goto LAB_100004258;
      lVar19 = plVar10[3];
      lVar27 = plVar10[4];
      if (lVar19 == 0) {
        *(long *)(lVar23 + 600) = lVar27;
      }
      else {
        *(long *)(lVar19 + 0x20) = lVar27;
      }
      if (lVar27 == 0) {
        *(long *)(lVar23 + 0x250) = lVar19;
      }
      else {
        *(long *)(lVar27 + 0x18) = lVar19;
      }
      plVar10[3] = 0;
      plVar10[4] = 0;
      *(undefined4 *)(plVar10 + 0x14) = 1;
      cVar18 = *(char *)((long)plVar10 + 0x9d);
    }
    else {
      *(int *)(plVar10 + 0x14) = (int)plVar10[0x14] + 1;
    }
    if ('\x01' < cVar18) {
      *param_6 = plVar10;
      if ((*(byte *)((long)plVar10 + 0xa5) & 1) == 0) {
        uVar25 = 0;
      }
      else {
        uVar25 = _cvmsCodeSignObjectFileImageFromElem(lVar23);
      }
      goto LAB_100004944;
    }
    if (cVar18 == '\0') goto LAB_1000042ac;
    lVar19 = plVar10[2];
    if (local_a8 != lVar19) {
      _cvmsSetConnectionThread(param_1,lVar19);
      lVar26 = *(long *)(lVar19 + 0x10);
      local_a8 = lVar19;
    }
  }
  else {
LAB_100004258:
    plVar10 = (long *)_malloc_type_calloc(1,0xb0,0x10a004075bf40be);
    plVar10[8] = -1;
    plVar10[7] = 0;
    plVar10[5] = 0;
    plVar10[6] = 0;
    pcVar24 = (char *)((long)plVar10 + 0x9d);
    *(undefined2 *)((long)plVar10 + 0x9c) = 0;
    if ((uVar9 >> 3 & 1) == 0) {
      plVar10[0x10] = uStack_88;
      plVar10[0xf] = local_90;
      plVar10[0x12] = lStack_78;
      plVar10[0x11] = local_80;
    }
    *(bool *)((long)plVar10 + 0x9e) = (param_5 & 8) == 0;
    *(undefined4 *)(plVar10 + 0x14) = 1;
    *(uint *)((long)plVar10 + 0xa4) = uVar9;
LAB_1000042ac:
    *(undefined1 *)((long)plVar10 + 0x9d) = 1;
    if (*(char *)((long)plVar10 + 0x9e) == '\0') {
      lVar19 = *(long *)(lVar23 + 0x248);
      *plVar10 = lVar19;
      *(long **)(lVar23 + 0x248) = plVar10;
    }
    else {
      bVar3 = *(byte *)(plVar10 + 0xf);
      *(int *)(lVar23 + 0x278) = *(int *)(lVar23 + 0x278) + 1;
      lVar19 = lVar23 + ((ulong)bVar3 & 0x3f) * 8;
      *plVar10 = *(long *)(lVar19 + 0x48);
      *(long **)(lVar19 + 0x48) = plVar10;
      lVar19 = *plVar10;
    }
    if (lVar19 != 0) {
      *(long **)(lVar19 + 8) = plVar10;
    }
    if (*(int *)(lVar26 + 0xac) == 0) {
      iVar8 = 1;
    }
    else {
      local_a8 = _cvmsSetIdleConnectionThread(param_1);
      lVar26 = *(long *)(local_a8 + 0x10);
      iVar8 = *(int *)(lVar26 + 0xac) + 1;
    }
    plVar10[2] = local_a8;
    *(int *)(lVar26 + 0xac) = iVar8;
    *(int *)(local_a8 + 0xa0) = *(int *)(local_a8 + 0xa0) + 1;
  }
  while (*(int *)(lVar26 + 0x98) != 0) {
    _pthread_cond_wait((pthread_cond_t *)(lVar26 + 0x38),(pthread_mutex_t *)(lVar22 + 0x10));
  }
  _pthread_mutex_unlock((pthread_mutex_t *)(lVar22 + 0x10));
  lVar22 = *(long *)(local_a8 + 0x28);
  lVar26 = *(long *)(local_a8 + 0x10);
  lVar19 = *(long *)(lVar26 + 0x10);
  _pthread_mutex_lock((pthread_mutex_t *)(local_a8 + 0x38));
  if (DAT_fffffc10c != 0) {
    if (DAT_fffffc10c == 0) {
LAB_100004b8c:
                    /* WARNING: Does not return */
      pcVar5 = (code *)SoftwareBreakpoint(1,0x100004b90);
      (*pcVar5)();
    }
    DataMemoryBarrier(2,2);
    if (DAT_fffffc10c - 2 < 2) {
      UnkSytemRegWrite(3,6,0xf,1,5,lRam0000000fffffc110);
      InstructionSynchronizationBarrier();
      lVar27 = UnkSytemRegRead(3,6,0xf,1,5);
    }
    else {
      if (DAT_fffffc10c != 1) goto LAB_100004b8c;
      UnkSytemRegWrite(3,4,0xf,2,7,lRam0000000fffffc110);
      InstructionSynchronizationBarrier();
      lVar27 = UnkSytemRegRead(3,4,0xf,2,7);
    }
    if (lRam0000000fffffc110 != lVar27) goto LAB_100004b8c;
  }
  if (*pcVar24 < '\x02') {
    if (*(char *)(local_a8 + 0xa6) == '\0') {
      _pthread_mutex_lock((pthread_mutex_t *)(lVar19 + 0x10));
      if (*(char *)(local_a8 + 0xa6) == '\0') {
        uVar9 = _cvmsCheckCompiler(lVar26);
        bVar6 = uVar9 == 0;
      }
      else {
        bVar6 = false;
        uVar9 = 0;
      }
      _pthread_mutex_unlock((pthread_mutex_t *)(lVar19 + 0x10));
    }
    else {
      bVar6 = false;
      uVar9 = 0;
    }
    tVar11 = _time((time_t *)0x0);
    *(long *)(local_a8 + 0x88) = *(long *)(lVar22 + 0x280) + tVar11;
    local_90 = local_90 & 0xffffffff00000000;
    kVar7 = _vm_purgable_control
                      (*(vm_map_t *)PTR__mach_task_self__10000c4f8,
                       *(vm_address_t *)(local_a8 + 0x98),0,(int *)&local_90);
    if ((kVar7 != 0) &&
       (iVar8 = _os_log_type_enabled(PTR___os_log_default_10000c4b0,0x10), iVar8 != 0)) {
      _cvmsServerElementBuild_cold_1(kVar7);
    }
    bVar29 = false;
    local_d0 = 0;
    bVar31 = true;
    if (!bVar6) goto LAB_100004584;
LAB_100004578:
    uVar9 = _cvmsCreateCompilerService(local_a8);
LAB_100004584:
    if (uVar9 == 0) {
      uVar12 = _xpc_array_create(0,0);
      puVar4 = param_3;
      puVar1 = param_2;
      for (lVar27 = param_4; lVar27 != 0; lVar27 = lVar27 + -1) {
        uVar25 = *puVar4;
        if (uVar25 < 0x1000) {
          if (uVar25 == 0) {
            uVar14 = _xpc_null_create();
          }
          else {
            uVar14 = _xpc_data_create(*puVar1,uVar25);
          }
        }
        else {
          uVar30 = *puVar1;
          uVar13 = _xpc_null_create();
          uVar28 = uVar30 & 0xfff;
          local_90 = uVar13;
          uStack_88 = uVar13;
          local_80 = uVar13;
          uVar14 = _xpc_array_create(&local_90,3);
          _xpc_release(uVar13);
          uVar15 = _xpc_shmem_create(uVar30 & 0xfffffffffffff000,
                                     uVar25 + uVar28 + 0xfff & 0xfffffffffffff000);
          _xpc_array_set_value(uVar14,0,uVar15);
          _xpc_release(uVar15);
          _xpc_array_set_uint64(uVar14,1,uVar28);
          _xpc_array_set_uint64(uVar14,2,uVar25);
        }
        _xpc_array_append_value(uVar12,uVar14);
        _xpc_release(uVar14);
        puVar1 = puVar1 + 1;
        puVar4 = puVar4 + 1;
      }
      uVar14 = _xpc_dictionary_create(0,0,0);
      _xpc_dictionary_set_int64(uVar14,"message",4);
      _xpc_dictionary_set_uint64(uVar14,"options",*(undefined4 *)((long)plVar10 + 0xa4));
      _xpc_dictionary_set_value(uVar14,"source",uVar12);
      _xpc_release(uVar12);
      puVar16 = (undefined *)
                _my_xpc_connection_send_message_with_reply_sync
                          (*(undefined8 *)(local_a8 + 0x78),uVar14);
      _xpc_release(uVar14);
      puVar17 = (undefined *)_xpc_get_type(puVar16);
      if (puVar17 == PTR___xpc_type_dictionary_10000c4e0) {
        uVar9 = _xpc_dictionary_get_int64(puVar16,"error");
      }
      else {
        puVar17 = (undefined *)_xpc_get_type(puVar16);
        if (puVar17 == PTR___xpc_type_error_10000c4e8) {
          if (puVar16 == PTR___xpc_error_connection_interrupted_10000c4b8) {
            uVar9 = 0x221;
          }
          else {
            uVar9 = 0x223;
            if (puVar16 != PTR___xpc_error_connection_invalid_10000c4c0) {
              uVar9 = 0x224;
            }
          }
        }
        else {
          uVar9 = 0x210;
        }
      }
      local_d0 = _xpc_dictionary_get_uint64(puVar16,"result_size");
      _xpc_release(puVar16);
      *(undefined1 *)(lVar26 + 0xb2) = 1;
    }
    _pthread_mutex_lock((pthread_mutex_t *)(lVar19 + 0x10));
    if (uVar9 != 0x221) {
      if (uVar9 != 0x222) goto LAB_1000048b4;
      if (*(char *)(lVar26 + 0xb0) == '\0') {
        for (plVar20 = *(long **)(lVar26 + 0x18); plVar20 != (long *)0x0; plVar20 = (long *)*plVar20
            ) {
          *(undefined1 *)((long)plVar20 + 0xa6) = 0;
        }
        *(undefined1 *)(lVar26 + 0xb0) = 1;
      }
LAB_100004834:
      if (bVar29) {
        uVar9 = 0x222;
        goto LAB_1000048b4;
      }
      iVar21 = *(int *)(local_a8 + 0x90);
      iVar8 = *(int *)(lVar26 + 0x9c) + iVar21;
      *(int *)(lVar26 + 0x9c) = iVar8;
      if (iVar8 < *(int *)(lVar26 + 0x98)) {
        do {
          _pthread_cond_wait((pthread_cond_t *)(lVar26 + 0x68),(pthread_mutex_t *)(lVar19 + 0x10));
          iVar8 = *(int *)(lVar26 + 0x9c);
        } while (iVar8 < *(int *)(lVar26 + 0x98));
        iVar21 = *(int *)(local_a8 + 0x90);
      }
      *(int *)(lVar26 + 0x9c) = iVar8 - iVar21;
      uVar9 = _cvmsCheckCompiler(lVar26);
      if (uVar9 != 0) goto LAB_1000048b4;
      _pthread_mutex_unlock((pthread_mutex_t *)(lVar19 + 0x10));
      bVar31 = false;
      bVar29 = true;
      goto LAB_100004578;
    }
    *(undefined1 *)(lVar26 + 0xb2) = 0;
    if (*(char *)(lVar26 + 0xb0) == '\0') {
      for (plVar20 = *(long **)(lVar26 + 0x18); plVar20 != (long *)0x0; plVar20 = (long *)*plVar20)
      {
        *(undefined1 *)((long)plVar20 + 0xa6) = 0;
      }
      *(undefined1 *)(lVar26 + 0xb0) = 1;
    }
    if (bVar31) {
      if (*(int *)(lVar26 + 0x98) == 0) {
        for (plVar20 = *(long **)(lVar26 + 0x18); plVar20 != (long *)0x0; plVar20 = (long *)*plVar20
            ) {
          *(undefined4 *)(plVar20 + 0x12) = *(undefined4 *)(plVar20 + 0x14);
        }
        *(undefined4 *)(lVar26 + 0x98) = *(undefined4 *)(lVar26 + 0xac);
      }
      goto LAB_100004834;
    }
    uVar9 = 0x221;
LAB_1000048b4:
    plVar10[2] = 0;
    *(int *)(local_a8 + 0xa0) = *(int *)(local_a8 + 0xa0) + -1;
    *(int *)(lVar26 + 0xac) = *(int *)(lVar26 + 0xac) + -1;
    if (uVar9 == 0) {
      if (0x800000 < local_d0) {
        uVar25 = 0x21d;
        goto LAB_100004a30;
      }
      if (local_d0 == 0) {
        iVar8 = _os_log_type_enabled(PTR___os_log_default_10000c4b0,0x10);
        if (iVar8 != 0) {
          _cvmsServerElementBuild_cold_2();
        }
        uVar25 = 0x20f;
        goto LAB_100004a30;
      }
      lVar27 = *(long *)(lVar22 + 0x38);
      uVar25 = _cvmsPoolAlloc(*(undefined8 *)(lVar27 + 0x20),local_d0,plVar10 + 5);
      iVar8 = (int)uVar25;
      if (iVar8 == 0) {
        bVar6 = true;
      }
      else if (iVar8 == 1) {
        bVar6 = false;
        uVar25 = 0x211;
      }
      else if (iVar8 == 2) {
        bVar6 = false;
        uVar25 = 0x209;
      }
      else {
        bVar6 = false;
        uVar25 = 0x212;
      }
      if (plVar10[8] != -1) {
        *(undefined1 *)(lVar26 + 0xb0) = 0;
        *(undefined1 *)(local_a8 + 0xa6) = 1;
        _cvmsRetainHeap(lVar27);
        _memcpy((void *)plVar10[7],*(void **)(local_a8 + 0x98),local_d0);
        plVar10[10] = local_d0;
        plVar10[9] = -1;
        local_90 = plVar10[7];
        _cvmsHashDigestForData(plVar10 + 0xb,0,&local_90,plVar10 + 10,1);
        *pcVar24 = '\x02';
        if (*(char *)((long)plVar10 + 0x9e) != '\0') {
          _cvmsAddToCacheSize(lVar22,local_d0);
        }
      }
      if (!bVar6) goto LAB_100004a30;
      uVar25 = 0;
    }
    else {
      uVar2 = 0x205;
      if ((int)uVar9 < 0x220) {
        uVar2 = uVar9;
      }
      uVar25 = (ulong)uVar2;
LAB_100004a30:
      *(int *)(plVar10 + 0x13) = (int)uVar25;
      *pcVar24 = '\x03';
    }
    local_90 = CONCAT44(local_90._4_4_,0x21);
    kVar7 = _vm_purgable_control
                      (*(vm_map_t *)PTR__mach_task_self__10000c4f8,
                       *(vm_address_t *)(local_a8 + 0x98),0,(int *)&local_90);
    if ((kVar7 != 0) &&
       (iVar8 = _os_log_type_enabled(PTR___os_log_default_10000c4b0,0x10), iVar8 != 0)) {
      _cvmsServerElementBuild_cold_3(kVar7);
    }
    *(undefined8 *)(local_a8 + 0x88) = 0x7fffffffffffffff;
    if (*(int *)(lVar26 + 0x98) != 0) {
      iVar8 = *(int *)(lVar26 + 0x98) + -1;
      *(int *)(lVar26 + 0x98) = iVar8;
      iVar21 = *(int *)(local_a8 + 0x90) + -1;
      *(int *)(local_a8 + 0x90) = iVar21;
      if (iVar8 == 0) {
        _pthread_cond_broadcast((pthread_cond_t *)(lVar26 + 0x38));
      }
      else if (iVar21 == 0) {
        _pthread_cond_signal((pthread_cond_t *)(lVar26 + 0x68));
      }
    }
    tVar11 = _time((time_t *)0x0);
    *(time_t *)(lVar26 + 0x28) = tVar11;
  }
  else {
    _pthread_mutex_lock((pthread_mutex_t *)(lVar19 + 0x10));
    uVar25 = (ulong)*(uint *)(plVar10 + 0x13);
  }
  _pthread_mutex_unlock((pthread_mutex_t *)(local_a8 + 0x38));
  if ((int)uVar25 == 0) {
    uVar9 = _pthread_mutex_unlock((pthread_mutex_t *)(lVar19 + 0x10));
    param_1 = (ulong)uVar9;
    *param_6 = plVar10;
    if ((*(byte *)((long)plVar10 + 0xa5) & 1) == 0) {
      uVar25 = 0;
    }
    else {
      param_1 = _cvmsCodeSignObjectFileImageFromElem(lVar23);
      plVar10 = (long *)*param_6;
      uVar25 = param_1;
    }
  }
  else {
    *(int *)(plVar10 + 0x14) = (int)plVar10[0x14] + -1;
    if (*(char *)((long)plVar10 + 0x9e) == '\0') {
      lVar26 = *plVar10;
      plVar20 = (long *)plVar10[1];
      if (lVar26 != 0) {
        *(long **)(lVar26 + 8) = plVar20;
      }
      if (plVar20 == (long *)0x0) {
        *(long *)(lVar22 + 0x248) = lVar26;
      }
      else {
        *plVar20 = lVar26;
      }
      *plVar10 = 0;
      plVar10[1] = 0;
      _cvmsTermFreeServerElement(lVar22,plVar10,6);
    }
    uVar9 = _pthread_mutex_unlock((pthread_mutex_t *)(lVar19 + 0x10));
    param_1 = (ulong)uVar9;
  }
  if ((*(byte *)((long)plVar10 + 0xa4) >> 3 & 1) == 0) {
    *(undefined1 *)(lVar23 + 0x2ba) = 1;
  }
LAB_1000041d4:
  if (*(long *)PTR____stack_chk_guard_10000c4a8 == local_70) {
    return uVar25;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail(param_1);
}



// ============================================
// SECURITY-RELEVANT: _cvmsCodeSignObjectFileImageFromElem @ 0x100004b90
// Size: 868 bytes, Params: 0
// ============================================

undefined8 _cvmsCodeSignObjectFileImageFromElem(ulong param_1,long *param_2)

{
  void *pvVar1;
  uint uVar2;
  undefined4 uVar3;
  bool bVar4;
  uint uVar5;
  uint uVar6;
  int iVar7;
  char *pcVar8;
  size_t sVar9;
  long lVar10;
  long lVar11;
  ulong uVar12;
  long lVar13;
  undefined8 uVar14;
  int *piVar15;
  undefined8 *puVar16;
  undefined8 uVar17;
  size_t sVar18;
  undefined8 uVar19;
  int local_4a4;
  long local_4a0;
  long local_498;
  char acStack_490 [1024];
  char local_90 [56];
  long local_58;
  
  local_58 = *(long *)PTR____stack_chk_guard_10000c4a8;
  piVar15 = *(int **)(*param_2 + 0x38);
  if (*piVar15 != 0) {
    uVar17 = 0;
    uVar12 = param_1;
    goto LAB_100004df4;
  }
  uVar6 = piVar15[1];
  uVar2 = piVar15[2];
  pvVar1 = (void *)((long)piVar15 + (ulong)uVar6 + 0x10);
  builtin_strncpy(local_90,"/private/var/db/CVMS/cvmsCodeSignObjXXXXXXXXXXXXXXXX",0x35);
  ___strlcpy_chk(acStack_490,local_90,0x400,0x400);
  if (pvVar1 != (void *)0x0) {
    pcVar8 = _mktemp(acStack_490);
    uVar12 = 0;
    if (pcVar8 != (char *)0x0) {
      uVar5 = _open(acStack_490,0xa01);
      uVar12 = (ulong)uVar5;
      if (uVar5 != 0xffffffff) {
        sVar18 = (ulong)uVar2 - (ulong)uVar6;
        sVar9 = _pwrite(uVar5,pvVar1,sVar18,0);
        uVar6 = _close(uVar5);
        uVar12 = (ulong)uVar6;
        if (sVar9 == sVar18) goto LAB_100004c7c;
      }
    }
    uVar17 = 0x219;
    goto LAB_100004df4;
  }
LAB_100004c7c:
  local_4a0 = 0;
  local_498 = 0;
  local_4a4 = 0;
  uVar17 = *(undefined8 *)PTR__kCFAllocatorDefault_10000c488;
  lVar10 = _CFStringCreateWithCString(uVar17,acStack_490,0x8000100);
  lVar11 = _CFURLCreateWithString(uVar17,lVar10,0);
  iVar7 = _SecStaticCodeCreateWithPath(lVar11,0,&local_498);
  if ((iVar7 == 0) && (iVar7 = _SecCodeCopySigningInformation(local_498,0,&local_4a0), iVar7 == 0))
  {
    lVar13 = _CFDictionaryGetValue(local_4a0,*(undefined8 *)PTR__kSecCodeInfoUnique_10000c498);
    uVar19 = 0;
    if (lVar13 == 0) goto LAB_100004ce4;
    uVar17 = _CFDataGetBytePtr(lVar13);
    uVar14 = _CFDataGetLength(lVar13);
    uVar3 = *(undefined4 *)PTR__kIOMasterPortDefault_10000c490;
    uVar19 = _IOServiceMatching("AppleMobileFileIntegrity");
    uVar19 = _IOServiceGetMatchingService(uVar3,uVar19);
    if (((int)uVar19 == 0) ||
       (iVar7 = _IOServiceOpen(uVar19,*(undefined4 *)PTR__mach_task_self__10000c4f8,0,&local_4a4),
       iVar7 != 0)) goto LAB_100004ce4;
    iVar7 = _IOConnectCallMethod(local_4a4,3,0,0,uVar17,uVar14,0,0,0,0);
    if (iVar7 != 0) goto LAB_100004ce4;
    _SecCodeMapMemory(local_498,0);
    uVar17 = 0;
    bVar4 = true;
  }
  else {
    uVar19 = 0;
LAB_100004ce4:
    bVar4 = false;
    uVar17 = 0x21f;
  }
  if (local_4a4 != 0) {
    _IOServiceClose();
  }
  if ((int)uVar19 != 0) {
    _IOObjectRelease(uVar19);
  }
  if (lVar10 != 0) {
    _CFRelease(lVar10);
  }
  if (lVar11 != 0) {
    _CFRelease(lVar11);
  }
  if (local_498 != 0) {
    _CFRelease();
  }
  uVar12 = 0;
  if (local_4a0 != 0) {
    uVar12 = _CFRelease();
  }
  if (bVar4) {
    sVar9 = _strlen(acStack_490);
    lVar10 = _malloc_type_calloc(1,0xb0,0x10a004075bf40be);
    *(undefined8 *)(lVar10 + 0x40) = 0xffffffffffffffff;
    *(undefined8 *)(lVar10 + 0x38) = 0;
    *(undefined8 *)(lVar10 + 0x30) = 0;
    *(undefined8 *)(lVar10 + 0x28) = 0;
    *(undefined2 *)(lVar10 + 0x9c) = 0;
    *(undefined1 *)(lVar10 + 0x9e) = 0;
    *(undefined8 *)(lVar10 + 0xa0) = 0x800000001;
    lVar11 = *(long *)(param_1 + 0x38);
    _cvmsPoolAlloc(*(undefined8 *)(lVar11 + 0x20),sVar9 + 0x12);
    _cvmsRetainHeap(lVar11,*(undefined8 *)(lVar10 + 0x40));
    puVar16 = *(undefined8 **)(lVar10 + 0x38);
    *puVar16 = &__mh_execute_header;
    iVar7 = (int)sVar9 + 2;
    *(int *)(puVar16 + 1) = iVar7;
    *(int *)((long)puVar16 + 0xc) = iVar7;
    *(undefined1 *)(puVar16 + 2) = 0;
    uVar12 = _strlcpy((char *)((long)(puVar16 + 2) + (ulong)*(uint *)((long)puVar16 + 4)),
                      acStack_490,sVar9 + 1);
    uVar17 = 0;
    *(undefined1 *)(lVar10 + 0x9d) = 2;
    *param_2 = lVar10;
  }
LAB_100004df4:
  if (*(long *)PTR____stack_chk_guard_10000c4a8 == local_58) {
    return uVar17;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail(uVar12);
}



// ============================================
// SECURITY-RELEVANT: _cvmsSetIdleConnectionThread @ 0x100004ef4
// Size: 476 bytes, Params: 0
// ============================================

long * _cvmsSetIdleConnectionThread(long param_1)

{
  long *plVar1;
  int iVar2;
  uint uVar3;
  long lVar4;
  uint uVar5;
  long *plVar6;
  long *plVar7;
  long lVar8;
  long *plVar9;
  long lVar10;
  long *local_50;
  long *local_48;
  
  plVar7 = *(long **)(param_1 + 0x10);
  lVar4 = plVar7[2];
  lVar10 = plVar7[5];
  lVar8 = *(long *)(lVar4 + 0x10);
  plVar6 = *(long **)(lVar10 + 0x40);
  plVar9 = plVar6;
  if (plVar6 == (long *)0x0) {
    uVar5 = 0;
  }
  else {
    do {
      if ((plVar9[2] != lVar4) && (*(int *)(plVar9[2] + 0xac) == 0)) {
        _cvmsSetConnectionThread(param_1,plVar9);
        return plVar9;
      }
      plVar1 = plVar9 + 3;
      plVar9 = (long *)*plVar1;
    } while ((long *)*plVar1 != (long *)0x0);
    uVar5 = 0;
    iVar2 = 2;
    do {
      plVar9 = plVar6 + 2;
      plVar6 = (long *)plVar6[3];
      uVar5 = 1 << (ulong)(*(byte *)(*plVar9 + 0xb1) & 0x1f) | uVar5;
      iVar2 = iVar2 + -1;
    } while (plVar6 != (long *)0x0);
    if (iVar2 == 0) {
      return plVar7;
    }
  }
  local_48 = (long *)0x0;
  uVar3 = 0xffffffff;
  do {
    uVar3 = uVar3 + 1;
  } while ((uVar5 >> (ulong)(uVar3 & 0x1f) & 1) != 0);
  plVar6 = *(long **)(lVar8 + 0x58);
  do {
    if (plVar6 == (long *)0x0) {
      _cvmsAllocInitServerCompiler
                (lVar8,&local_50,*(int *)(lVar4 + 0xa4),*(undefined4 *)(lVar4 + 0xa8),
                 *(undefined4 *)(lVar4 + 0xa0));
      local_50[2] = lVar8;
      lVar4 = *(long *)(lVar8 + 0x58);
      *local_50 = lVar4;
      if (lVar4 != 0) {
        *(long **)(lVar4 + 8) = local_50;
      }
      *(long **)(lVar8 + 0x58) = local_50;
      iVar2 = _cvmsAllocInitServerThread(local_50,&local_48);
      plVar6 = local_50;
      if (iVar2 == 0) {
LAB_100005074:
        plVar7 = local_48;
        local_48[5] = lVar10;
        lVar4 = *(long *)(lVar10 + 0x40);
        local_48[3] = lVar4;
        if (lVar4 != 0) {
          *(long **)(lVar4 + 0x20) = local_48;
        }
        *(long **)(lVar10 + 0x40) = local_48;
        local_48[2] = (long)plVar6;
        lVar4 = plVar6[3];
        *local_48 = lVar4;
        if (lVar4 != 0) {
          *(long **)(lVar4 + 8) = local_48;
        }
        plVar6[3] = (long)local_48;
        _cvmsSetConnectionThread(param_1,local_48);
      }
      else {
        lVar4 = *local_50;
        plVar6 = (long *)local_50[1];
        if (lVar4 != 0) {
          *(long **)(lVar4 + 8) = plVar6;
        }
        if (plVar6 == (long *)0x0) {
          *(long *)(lVar8 + 0x58) = lVar4;
        }
        else {
          *plVar6 = lVar4;
        }
        *local_50 = 0;
        local_50[1] = 0;
        local_50[2] = 0;
        _cvmsTermFreeServerCompiler(local_50);
      }
      return plVar7;
    }
    if ((((*(int *)((long)plVar6 + 0xa4) == *(int *)(lVar4 + 0xa4)) &&
         ((int)plVar6[0x15] == *(int *)(lVar4 + 0xa8))) &&
        ((int)plVar6[0x14] == *(int *)(lVar4 + 0xa0))) &&
       ((int)*(char *)((long)plVar6 + 0xb1) == uVar3)) {
      iVar2 = _cvmsAllocInitServerThread(plVar6,&local_48);
      if (iVar2 != 0) {
        return plVar7;
      }
      goto LAB_100005074;
    }
    plVar6 = (long *)*plVar6;
  } while( true );
}



// ============================================
// SECURITY-RELEVANT: _cvmsRetainHeap @ 0x100005548
// Size: 1008 bytes, Params: 0
// ============================================

void _cvmsRetainHeap(long param_1,long param_2)

{
  byte bVar1;
  long *plVar2;
  undefined *puVar3;
  kern_return_t kVar4;
  int iVar5;
  size_t sVar6;
  undefined8 uVar7;
  long lVar8;
  long lVar9;
  long *plVar10;
  byte *pbVar11;
  long *plVar12;
  long *plVar13;
  long lVar14;
  long *plVar15;
  FILE *pFVar16;
  undefined8 local_4a8;
  long local_4a0;
  long lStack_498;
  long local_490;
  long local_488;
  int local_474;
  undefined4 local_470;
  char *local_46c;
  undefined2 local_464;
  undefined4 local_462;
  undefined2 local_45e;
  undefined8 local_45c;
  undefined2 local_454;
  undefined8 local_452;
  long local_70;
  
  local_70 = *(long *)PTR____stack_chk_guard_10000c4a8;
  lVar9 = *(long *)(param_1 + 0x28);
  iVar5 = *(int *)(lVar9 + param_2 * 0x18 + 0x14);
  if (iVar5 == 0) {
    if ((*(byte *)(param_1 + 0x40) >> 2 & 1) == 0) {
      iVar5 = 0;
    }
    else {
      local_474 = 0;
      kVar4 = _vm_purgable_control
                        (*(vm_map_t *)PTR__mach_task_self__10000c4f8,
                         *(vm_address_t *)(lVar9 + param_2 * 0x18),0,&local_474);
      if ((kVar4 != 0) &&
         (iVar5 = _os_log_type_enabled(PTR___os_log_default_10000c4b0,0x10), iVar5 != 0)) {
        _cvmsRetainHeap_cold_1(kVar4);
      }
      puVar3 = PTR___os_log_default_10000c4b0;
      if (local_474 == 2) {
        plVar13 = *(long **)(param_1 + 0x18);
joined_r0x0001000055fc:
        if (plVar13 != (long *)0x0) {
          if (plVar13[0x4a] != 0) {
            pFVar16 = (FILE *)0x0;
            lVar9 = plVar13[0x4a];
            do {
              lVar14 = *(long *)(lVar9 + 0x18);
              if (*(long *)(lVar9 + 0x40) == param_2) {
                lVar8 = *(long *)(lVar9 + 0x48);
                if ((lVar8 != -1) && (*(long *)(lVar9 + 0x50) != 0)) {
                  if (pFVar16 == (FILE *)0x0) {
                    if (((*(long *)plVar13[4] == -1) || (*plVar13 == -1)) || (plVar13[1] == -1)) {
                      pFVar16 = (FILE *)0x0;
                    }
                    else {
                      _cvmsArchTypeString(*(undefined4 *)((long)plVar13 + 0x28c));
                      _snprintf((char *)&local_470,0x400,
                                "/System/Library/Caches/com.apple.CVMS/%s.%s.%u.data");
                      pFVar16 = (FILE *)_openServiceCacheFile(&local_470,0);
                      if (pFVar16 != (FILE *)0x0) {
                        lVar8 = *(long *)(lVar9 + 0x48);
                        goto LAB_1000056c8;
                      }
                    }
                  }
                  else {
LAB_1000056c8:
                    iVar5 = _fseek(pFVar16,lVar8,0);
                    if ((iVar5 == 0) &&
                       (sVar6 = _fread(*(void **)(lVar9 + 0x38),*(size_t *)(lVar9 + 0x50),1,pFVar16)
                       , sVar6 == 1)) {
                      lStack_498 = 0;
                      local_4a0 = 0;
                      local_488 = 0;
                      local_490 = 0;
                      local_4a8 = *(undefined8 *)(lVar9 + 0x38);
                      _cvmsHashDigestForData(&local_4a0,0,&local_4a8,(long *)(lVar9 + 0x50),1);
                      if (((*(long *)(lVar9 + 0x58) == local_4a0) &&
                          ((*(long *)(lVar9 + 0x60) == lStack_498 &&
                           (*(long *)(lVar9 + 0x68) == local_490)))) &&
                         (*(long *)(lVar9 + 0x70) == local_488)) goto LAB_10000575c;
                      iVar5 = _os_log_type_enabled(puVar3,0x10);
                      if (iVar5 != 0) {
                        local_452 = *(undefined8 *)(lVar9 + 0x48);
                        local_45c = *(undefined8 *)(lVar9 + 0x50);
                        local_470 = 0x8200402;
                        local_46c = "cvmsRetainHeap";
                        local_464 = 0x400;
                        local_462 = 0x8ec;
                        local_45e = 0x800;
                        local_454 = 0x800;
                        __os_log_error_impl(0x100000000,puVar3,0x10,
                                            "%s:%d: Reload failed to checksum mismatch of size: %lu addr:%lu \n"
                                            ,&local_470,0x26);
                      }
                    }
                  }
                }
                plVar15 = (long *)plVar13[0x4a];
                goto joined_r0x0001000057e4;
              }
LAB_10000575c:
              lVar9 = lVar14;
            } while (lVar14 != 0);
            goto LAB_10000589c;
          }
          goto LAB_1000058a8;
        }
        lVar9 = *(long *)(param_1 + 0x28);
        if (*(long *)(lVar9 + param_2 * 0x18) == 0) {
          uVar7 = 0;
          goto LAB_1000058f0;
        }
      }
      else {
        lVar9 = *(long *)(param_1 + 0x28);
      }
      iVar5 = *(int *)(lVar9 + param_2 * 0x18 + 0x14);
    }
  }
  *(int *)(lVar9 + param_2 * 0x18 + 0x14) = iVar5 + 1;
  uVar7 = 1;
LAB_1000058f0:
  if (*(long *)PTR____stack_chk_guard_10000c4a8 != local_70) {
                    /* WARNING: Subroutine does not return */
    ___stack_chk_fail(uVar7);
  }
  return;
joined_r0x0001000057e4:
  plVar2 = plVar15;
  if (plVar2 != (long *)0x0) {
    plVar10 = plVar2 + 3;
    plVar15 = (long *)*plVar10;
    if (plVar2[8] == param_2) {
      pbVar11 = (byte *)(plVar2 + 0xf);
      bVar1 = *pbVar11;
      *(undefined1 *)((long)plVar2 + 0x9e) = 0;
      *(int *)(plVar13 + 0x4f) = (int)plVar13[0x4f] + -1;
      lVar9 = *plVar2;
      plVar12 = (long *)plVar2[1];
      if (lVar9 != 0) {
        *(long **)(lVar9 + 8) = plVar12;
      }
      if (plVar12 == (long *)0x0) {
        plVar13[((ulong)bVar1 & 0x3f) + 9] = lVar9;
        plVar12 = (long *)*plVar10;
      }
      else {
        *plVar12 = lVar9;
        plVar12 = plVar15;
      }
      *plVar2 = 0;
      plVar2[1] = 0;
      plVar2[0x10] = 0;
      pbVar11[0] = 0;
      pbVar11[1] = 0;
      pbVar11[2] = 0;
      pbVar11[3] = 0;
      pbVar11[4] = 0;
      pbVar11[5] = 0;
      pbVar11[6] = 0;
      pbVar11[7] = 0;
      plVar2[0x12] = 0;
      plVar2[0x11] = 0;
      plVar2[9] = -1;
      plVar13[0x4c] = plVar13[0x4c] - plVar2[10];
      lVar9 = plVar2[4];
      if (plVar12 == (long *)0x0) {
        plVar13[0x4b] = lVar9;
        if (lVar9 != 0) goto LAB_100005870;
LAB_100005880:
        plVar13[0x4a] = (long)plVar12;
      }
      else {
        plVar12[4] = lVar9;
        if (lVar9 == 0) goto LAB_100005880;
LAB_100005870:
        *(long **)(lVar9 + 0x18) = plVar12;
      }
      *plVar10 = 0;
      plVar2[4] = 0;
      _cvmsTermFreeServerElement(plVar13,plVar2,2);
    }
    goto joined_r0x0001000057e4;
  }
LAB_10000589c:
  if (pFVar16 != (FILE *)0x0) {
    _fclose(pFVar16);
  }
LAB_1000058a8:
  plVar13 = (long *)plVar13[5];
  goto joined_r0x0001000055fc;
}



// ============================================
// SECURITY-RELEVANT: _my_xpc_connection_send_message_with_reply_sync @ 0x100006088
// Size: 172 bytes, Params: 0
// ============================================

void _my_xpc_connection_send_message_with_reply_sync(undefined8 *param_1,undefined8 param_2)

{
  code *pcVar1;
  undefined *puVar2;
  undefined8 uVar3;
  ulong unaff_x30;
  
  puVar2 = (undefined *)_xpc_connection_send_message_with_reply_sync(*param_1);
  if (puVar2 != PTR___xpc_error_connection_invalid_10000c4c0) {
    return;
  }
  _xpc_release(*param_1);
  uVar3 = _xpc_connection_create_mach_service(param_1[1],param_1[2],param_1[3]);
  *param_1 = uVar3;
  if (*(char *)(param_1 + 4) == '\x01') {
    _xpc_connection_set_event_handler(uVar3,param_1[5]);
    uVar3 = *param_1;
  }
  if (*(char *)(param_1 + 6) == '\x01') {
    _xpc_connection_set_target_uid(uVar3,*(undefined4 *)((long)param_1 + 0x34));
    uVar3 = *param_1;
  }
  _xpc_connection_resume(uVar3);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100006130);
    (*pcVar1)();
  }
  _xpc_connection_send_message_with_reply_sync(*param_1,param_2);
  return;
}



// ============================================
// SECURITY-RELEVANT: _my_xpc_connection_create_mach_service @ 0x100006134
// Size: 100 bytes, Params: 0
// ============================================

undefined8 * _my_xpc_connection_create_mach_service(char *param_1)

{
  undefined8 *puVar1;
  char *pcVar2;
  undefined8 uVar3;
  
  puVar1 = (undefined8 *)_malloc_type_calloc(1,0x38,0x10b0040e9848389);
  pcVar2 = _strdup(param_1);
  puVar1[2] = 0;
  puVar1[3] = 0;
  puVar1[1] = pcVar2;
  uVar3 = _xpc_connection_create_mach_service(pcVar2,0,0);
  *puVar1 = uVar3;
  return puVar1;
}



// ============================================
// SECURITY-RELEVANT: ___cvmsAllocInitServerCompiler_block_invoke @ 0x100006198
// Size: 32 bytes, Params: 0
// ============================================

void ___cvmsAllocInitServerCompiler_block_invoke(long param_1,undefined *param_2)

{
  if (param_2 != PTR___xpc_error_connection_interrupted_10000c4b8) {
    return;
  }
  *(undefined1 *)(*(long *)(param_1 + 0x20) + 0xb2) = 0;
  return;
}



// ============================================
// SECURITY-RELEVANT: ___cvmsAllocInitServerThread_block_invoke @ 0x1000061b8
// Size: 32 bytes, Params: 0
// ============================================

void ___cvmsAllocInitServerThread_block_invoke(long param_1,undefined *param_2)

{
  if (param_2 != PTR___xpc_error_connection_interrupted_10000c4b8) {
    return;
  }
  *(undefined1 *)(*(long *)(param_1 + 0x20) + 0xb2) = 0;
  return;
}



// ============================================
// SECURITY-RELEVANT: _cvmsRunTimer @ 0x1000061d8
// Size: 520 bytes, Params: 0
// ============================================

int _cvmsRunTimer(void *param_1)

{
  code *pcVar1;
  int iVar2;
  time_t tVar3;
  dispatch_time_t when;
  long *plVar4;
  long *plVar5;
  undefined8 *puVar6;
  long lVar7;
  long lVar8;
  long lVar9;
  long *plVar10;
  long *plVar11;
  ulong unaff_x30;
  
  _pthread_mutex_lock((pthread_mutex_t *)((long)param_1 + 0x10));
  tVar3 = _time((time_t *)0x0);
  if (*(long **)((long)param_1 + 0x58) != (long *)0x0) {
    lVar9 = 0x7fffffffffffffff;
    plVar10 = *(long **)((long)param_1 + 0x58);
    do {
      while (plVar11 = (long *)*plVar10, *(char *)((long)plVar10 + 0xb2) != '\0') {
        if (*(int *)((long)plVar10 + 0xac) != 0) {
          plVar4 = (long *)plVar10[3];
          if (plVar4 != (long *)0x0) {
            lVar7 = 0;
            do {
              lVar8 = lVar7;
              if (((int)plVar4[0x14] != 0) &&
                 (lVar8 = plVar4[0x11] - tVar3, plVar4[0x11] - tVar3 <= lVar7)) {
                lVar8 = lVar7;
              }
              plVar4 = (long *)*plVar4;
              lVar7 = lVar8;
            } while (plVar4 != (long *)0x0);
            if (lVar8 != 0) {
              if (lVar8 + 1 <= lVar9) {
                lVar9 = lVar8 + 1;
              }
              goto joined_r0x000100006308;
            }
          }
          _cvmsKillCompiler(plVar10);
          goto LAB_10000633c;
        }
        if (tVar3 - plVar10[5] < 0x12d) {
          lVar7 = 0x12d - (tVar3 - plVar10[5]);
          if (lVar7 <= lVar9) {
            lVar9 = lVar7;
          }
        }
        else {
          _cvmsKillCompiler(plVar10);
          if (plVar10[3] == 0) {
            lVar7 = *plVar10;
            plVar4 = (long *)plVar10[1];
            if (lVar7 != 0) {
              *(long **)(lVar7 + 8) = plVar4;
            }
            if (plVar4 == (long *)0x0) {
              *(long *)((long)param_1 + 0x58) = lVar7;
            }
            else {
              *plVar4 = lVar7;
            }
            goto LAB_10000631c;
          }
        }
joined_r0x000100006308:
        plVar10 = plVar11;
        if (plVar11 == (long *)0x0) goto LAB_10000633c;
      }
      plVar5 = (long *)plVar10[3];
      plVar4 = plVar5;
      if ((char)plVar10[0x16] == '\0') {
        for (; plVar4 != (long *)0x0; plVar4 = (long *)*plVar4) {
          *(undefined1 *)((long)plVar4 + 0xa6) = 0;
        }
        *(undefined1 *)(plVar10 + 0x16) = 1;
      }
      if (plVar5 != (long *)0x0) goto joined_r0x000100006308;
      puVar6 = (undefined8 *)plVar10[1];
      if (plVar11 != (long *)0x0) {
        plVar11[1] = (long)puVar6;
      }
      if (puVar6 == (undefined8 *)0x0) {
        *(long **)((long)param_1 + 0x58) = plVar11;
      }
      else {
        *puVar6 = plVar11;
      }
LAB_10000631c:
      *plVar10 = 0;
      plVar10[1] = 0;
      plVar10[2] = 0;
      _cvmsTermFreeServerCompiler(plVar10);
      plVar10 = plVar11;
    } while (plVar11 != (long *)0x0);
LAB_10000633c:
    if (lVar9 != 0x7fffffffffffffff) {
      if (0x14 < lVar9) {
        lVar9 = 0x15;
      }
      when = _dispatch_time(0,lVar9 * 1000000000);
      _dispatch_after_f(when,*(dispatch_queue_t *)((long)param_1 + 8),param_1,_cvmsRunTimer);
      goto LAB_1000063b4;
    }
  }
  *(undefined1 *)((long)param_1 + 0x74) = 0;
  for (lVar9 = *(long *)((long)param_1 + 0x60); lVar9 != 0; lVar9 = *(long *)(lVar9 + 0x10)) {
    if (((*(byte *)(lVar9 + 0x289) & 1) != 0) && (*(char *)(lVar9 + 0x2ba) != '\0')) {
      _cvmsWriteServiceCache(lVar9);
    }
  }
LAB_1000063b4:
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x1000063dc);
    (*pcVar1)();
  }
  iVar2 = _pthread_mutex_unlock((pthread_mutex_t *)((long)param_1 + 0x10));
  return iVar2;
}



// ============================================
// SECURITY-RELEVANT: _my_xpc_connection_release @ 0x1000063e0
// Size: 88 bytes, Params: 0
// ============================================

void _my_xpc_connection_release(undefined8 *param_1)

{
  code *pcVar1;
  ulong unaff_x30;
  
  _free((void *)param_1[1]);
  if (*(char *)(param_1 + 4) == '\x01') {
    __Block_release((void *)param_1[5]);
  }
  _xpc_release(*param_1);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100006434);
    (*pcVar1)();
  }
  _free(param_1);
  return;
}



// ============================================
// SECURITY-RELEVANT: _openServiceCacheFile @ 0x100006460
// Size: 232 bytes, Params: 0
// ============================================

void _openServiceCacheFile(char *param_1,int param_2)

{
  char *pcVar1;
  int iVar2;
  long lVar3;
  size_t sVar4;
  size_t sVar5;
  FILE *pFVar6;
  int *piVar7;
  char acStack_438 [1024];
  long local_38;
  
  local_38 = *(long *)PTR____stack_chk_guard_10000c4a8;
  lVar3 = _realpath_DARWIN_EXTSN(param_1,acStack_438);
  if ((lVar3 != 0) || ((param_2 != 0 && (piVar7 = ___error(), *piVar7 == 2)))) {
    sVar4 = _strlen(acStack_438);
    iVar2 = _strncmp(acStack_438,param_1,sVar4);
    if (iVar2 == 0) {
      sVar4 = _strnlen(acStack_438,0x400);
      sVar5 = _strnlen(param_1,0x400);
      if (sVar4 == sVar5) {
        pcVar1 = "r";
        if (param_2 != 0) {
          pcVar1 = "w";
        }
        pFVar6 = _fopen(param_1,pcVar1);
        goto LAB_100006518;
      }
    }
  }
  pFVar6 = (FILE *)0x0;
LAB_100006518:
  if (*(long *)PTR____stack_chk_guard_10000c4a8 == local_38) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail(pFVar6);
}



// ============================================
// SECURITY-RELEVANT: entry @ 0x100006720
// Size: 264 bytes, Params: 0
// ============================================

/* WARNING: Removing unreachable block (ram,0x000100006880) */

undefined8 entry(void)

{
  bool bVar1;
  int iVar2;
  dispatch_queue_attr_t attr;
  dispatch_queue_t pdVar3;
  undefined8 uVar4;
  undefined8 extraout_x0;
  undefined8 extraout_x0_00;
  char *local_58;
  undefined8 uStack_50;
  code *local_48;
  undefined *puStack_40;
  dispatch_queue_t local_38;
  
  local_58 = (char *)0x0;
  iVar2 = _sandbox_init("cvmsServer",1,&local_58);
  if (iVar2 != 0) {
    _sandbox_free_error(local_58);
    return 1;
  }
  _signal(0xf);
  DAT_100010088 = 1;
  attr = (dispatch_queue_attr_t)_dispatch_queue_attr_make_with_qos_class(0,9,0);
  pdVar3 = _dispatch_queue_create((char *)0x0,attr);
  _cvmsServerInitialize();
  uVar4 = _xpc_connection_create_mach_service("com.apple.cvmsServ",pdVar3,1);
  local_58 = PTR___NSConcreteStackBlock_10000c4a0;
  uStack_50 = 0x40000000;
  local_48 = ___runCVMSServer_block_invoke;
  puStack_40 = &___block_descriptor_tmp;
  local_38 = pdVar3;
  _xpc_connection_set_event_handler(uVar4,&local_58);
  _xpc_connection_resume(uVar4);
  _dispatch_main();
  uVar4 = extraout_x0;
  if (((int)extraout_x0 == 0xf) &&
     (uVar4 = _cvmsServerTerminate(), DAT_100010080 != (vproc_transaction_t)0x0)) {
    _vproc_transaction_end((vproc_t)0x0,DAT_100010080);
    DAT_100010080 = (vproc_transaction_t)0x0;
    iVar2 = DAT_100010088 + -1;
    bVar1 = DAT_100010088 == 1;
    uVar4 = extraout_x0_00;
    DAT_100010088 = iVar2;
    if (bVar1) {
      uVar4 = _cvmsServerExit();
      return uVar4;
    }
  }
  return uVar4;
}



// ============================================
// SECURITY-RELEVANT: ___runCVMSServer_block_invoke @ 0x100006890
// Size: 288 bytes, Params: 0
// ============================================

void ___runCVMSServer_block_invoke(long param_1,undefined8 param_2)

{
  int *piVar1;
  int iVar2;
  undefined *puVar3;
  long *plVar4;
  vproc_transaction_t pvVar5;
  long lVar6;
  undefined *local_58;
  undefined8 local_50;
  code *local_48;
  undefined *puStack_40;
  undefined8 local_38;
  
  puVar3 = (undefined *)_xpc_get_type(param_2);
  if (puVar3 == PTR___xpc_type_connection_10000c4d0) {
    _xpc_connection_set_target_queue(param_2,*(undefined8 *)(param_1 + 0x20));
    local_58 = PTR___NSConcreteStackBlock_10000c4a0;
    local_50 = 0x40000000;
    local_48 = ___cvmsServInitializeConnection_block_invoke;
    puStack_40 = &___block_descriptor_tmp_4;
    local_38 = param_2;
    _xpc_connection_set_event_handler(param_2,&local_58);
    plVar4 = (long *)_malloc_type_calloc(1,0x220,0x10a004041de5016);
    *plVar4 = (long)&_gCVMS;
    pvVar5 = _vproc_transaction_begin((vproc_t)0x0);
    plVar4[1] = (long)pvVar5;
    lVar6 = *plVar4;
    if (*(long *)(lVar6 + 8) == 0) {
      pvVar5 = _vproc_transaction_begin((vproc_t)0x0);
      lVar6 = *plVar4;
      *(vproc_transaction_t *)(lVar6 + 8) = pvVar5;
    }
    piVar1 = (int *)(lVar6 + 0x10);
    iVar2 = *piVar1;
    *piVar1 = iVar2 + 1;
    _xpc_connection_set_context(CONCAT44((int)((ulong)piVar1 >> 0x20),iVar2),param_2,plVar4);
    _xpc_connection_resume(param_2);
  }
  return;
}



// ============================================
// SECURITY-RELEVANT: ___cvmsServInitializeConnection_block_invoke @ 0x1000069b0
// Size: 488 bytes, Params: 0
// ============================================

void ___cvmsServInitializeConnection_block_invoke(long param_1,undefined8 param_2)

{
  vm_address_t *pvVar1;
  ulong uVar2;
  uint uVar3;
  code *pcVar4;
  bool bVar5;
  int iVar6;
  uint uVar7;
  int iVar8;
  undefined *puVar9;
  long *plVar10;
  void *pvVar11;
  long lVar12;
  long lVar13;
  long lVar14;
  undefined8 uVar15;
  void *pvVar16;
  long lVar17;
  vm_size_t vVar18;
  ulong uVar19;
  ulong uVar20;
  char *pcVar21;
  vm_size_t *pvVar22;
  undefined8 uVar23;
  undefined8 uVar24;
  long lVar25;
  undefined8 uVar26;
  undefined8 uVar27;
  undefined8 uVar28;
  vm_address_t *pvVar29;
  long lVar30;
  vm_size_t *pvVar31;
  long lVar32;
  ulong unaff_x30;
  undefined8 uStack_80;
  undefined8 uStack_78;
  undefined8 uStack_70;
  long lStack_68;
  
  puVar9 = (undefined *)_xpc_get_type(param_2);
  if (puVar9 != PTR___xpc_type_dictionary_10000c4e0) {
    uVar24 = *(undefined8 *)(param_1 + 0x20);
    plVar10 = (long *)_xpc_connection_get_context(uVar24);
    _xpc_connection_set_context(uVar24,0);
    iVar6 = *(int *)(*plVar10 + 0x10);
    *(int *)(*plVar10 + 0x10) = iVar6 + -1;
    if (iVar6 == 1) {
      _cvmsServerExit();
    }
    pvVar11 = (void *)plVar10[0x42];
    if (pvVar11 != (void *)0x0) {
      if ((char)plVar10[0x43] != '\0') {
        _cvmsServCloseService(plVar10);
        _cvmsServerServiceDetach(plVar10[0x42]);
        pvVar11 = (void *)plVar10[0x42];
      }
      _cvmsServerConnectionDestroy(pvVar11);
      plVar10[0x42] = 0;
    }
    _vproc_transaction_end((vproc_t)0x0,(vproc_transaction_t)plVar10[1]);
    if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) == 0) {
      _free(plVar10);
      return;
    }
                    /* WARNING: Does not return */
    pcVar4 = (code *)SoftwareBreakpoint(0xc471,0x100006a94);
    (*pcVar4)();
  }
  uVar24 = _xpc_dictionary_get_remote_connection(param_2);
  lVar12 = _xpc_dictionary_create_reply(param_2);
  bVar5 = lVar12 != 0;
  lVar13 = _xpc_connection_get_context(uVar24);
  if (lVar13 == 0) {
LAB_100006b74:
    lVar13 = 0x210;
    if (!bVar5) {
      return;
    }
    goto LAB_100006b7c;
  }
  iVar6 = _xpc_dictionary_get_int64(param_2,"message");
  pvVar11 = *(void **)(lVar13 + 0x210);
  uVar3 = iVar6 - 1;
  if ((pvVar11 == (void *)0x0) == (uVar3 != 0)) goto LAB_100006b74;
  if (0x12 < uVar3) {
    iVar8 = 0x210;
    goto LAB_1000075dc;
  }
  iVar8 = 0x207;
  switch(uVar3) {
  default:
    _xpc_connection_get_euid(uVar24);
    uVar15 = _cvmsServerConnectionCreate();
    iVar8 = 0;
    *(undefined8 *)(lVar13 + 0x210) = uVar15;
    break;
  case 1:
    if (*(char *)(lVar13 + 0x218) == '\0') {
      iVar8 = 0;
    }
    else {
      _cvmsServCloseService(lVar13);
      iVar8 = _cvmsServerServiceDetach(*(undefined8 *)(lVar13 + 0x210));
      pvVar11 = *(void **)(lVar13 + 0x210);
    }
    _cvmsServerConnectionDestroy(pvVar11);
    *(undefined8 *)(lVar13 + 0x210) = 0;
    break;
  case 2:
    uVar15 = _xpc_dictionary_get_uint64(param_2,"control");
    uVar23 = _xpc_dictionary_get_uint64(param_2,"value");
    iVar8 = _cvmsServerConnectionControl(pvVar11,uVar15,uVar23);
    break;
  case 3:
    lStack_68 = 0;
    uStack_70 = (ulong)uStack_70._4_4_ << 0x20;
    uVar15 = _xpc_dictionary_get_data(param_2,"args",&lStack_68);
    if (lStack_68 == 0x10) {
      uVar28 = *(undefined8 *)(lVar13 + 0x210);
      uVar23 = _xpc_dictionary_get_string(param_2,"framework_name");
      uVar26 = _xpc_dictionary_get_string(param_2,"bitcode_name");
      uVar27 = _xpc_dictionary_get_string(param_2,"plugin_name");
      iVar8 = _cvmsServerServiceAttach(uVar28,uVar23,uVar26,uVar27,uVar15,&uStack_70);
      if (iVar8 == 0) {
        *(undefined1 *)(lVar13 + 0x218) = 1;
        _xpc_dictionary_set_int64(lVar12,"pool_index",(long)(int)uStack_70);
      }
    }
    else {
      iVar8 = 0x215;
    }
    break;
  case 4:
    if (*(char *)(lVar13 + 0x218) == '\0') goto code_r0x00010000706c;
    _cvmsServCloseService(lVar13);
    iVar8 = _cvmsServerServiceDetach(*(undefined8 *)(lVar13 + 0x210));
    break;
  case 5:
    uVar15 = _xpc_dictionary_get_uint64(param_2,"control");
    uVar23 = _xpc_dictionary_get_uint64(param_2,"value");
    iVar8 = _cvmsServerServiceControl(pvVar11,uVar15,uVar23);
    break;
  case 6:
    if (*(char *)(lVar13 + 0x218) == '\0') goto code_r0x00010000706c;
    lStack_68 = 0;
    uStack_70 = (ulong)uStack_70._4_4_ << 0x20;
    uVar15 = _xpc_dictionary_get_uint64(param_2,"heap_index");
    iVar8 = _cvmsServerServiceGetMemory
                      (*(undefined8 *)(lVar13 + 0x210),uVar15,&uStack_70,&lStack_68);
    if (iVar8 == 0) {
      _xpc_dictionary_set_mach_send(lVar12,"vm_port",uStack_70 & 0xffffffff);
      pcVar21 = "vm_size";
      lVar13 = lStack_68;
code_r0x000100006f34:
      _xpc_dictionary_set_uint64(lVar12,pcVar21,lVar13);
    }
    break;
  case 7:
  case 0x11:
    if (*(char *)(lVar13 + 0x218) == '\0') goto code_r0x00010000706c;
    lStack_68 = 0;
    lVar14 = _xpc_dictionary_get_value(param_2,"source");
    if ((lVar14 == 0) ||
       (puVar9 = (undefined *)_xpc_get_type(lVar14), puVar9 != PTR___xpc_type_array_10000c4c8)) {
      lVar25 = 0;
    }
    else {
      lVar25 = _xpc_array_get_count(lVar14);
    }
    pvVar16 = (void *)_malloc_type_calloc(1,lVar25 << 5,0x80040b8603338);
    pvVar11 = (void *)((long)pvVar16 + lVar25 * 8);
    pvVar1 = (vm_address_t *)((long)pvVar16 + lVar25 * 0x10);
    pvVar22 = (vm_size_t *)((long)pvVar16 + lVar25 * 0x18);
    if (lVar25 != 0) {
      lVar32 = 0;
      pvVar29 = pvVar1;
      lVar30 = lVar25;
      pvVar31 = pvVar22;
      do {
        uVar15 = _xpc_array_get_value(lVar14,lVar32);
        *(undefined8 *)((long)pvVar16 + lVar32 * 8) = 0;
        *(undefined8 *)((long)pvVar11 + lVar32 * 8) = 0;
        *pvVar29 = 0;
        *pvVar31 = 0;
        puVar9 = (undefined *)_xpc_get_type();
        if (puVar9 == PTR___xpc_type_data_10000c4d8) {
          uVar23 = _xpc_data_get_bytes_ptr(uVar15);
          *(undefined8 *)((long)pvVar16 + lVar32 * 8) = uVar23;
          uVar15 = _xpc_data_get_length(uVar15);
          *(undefined8 *)((long)pvVar11 + lVar32 * 8) = uVar15;
        }
        else {
          puVar9 = (undefined *)_xpc_get_type(uVar15);
          if ((puVar9 != PTR___xpc_type_null_10000c4f0) &&
             (lVar17 = _xpc_array_get_value(uVar15,0), lVar17 != 0)) {
            vVar18 = _xpc_shmem_map(lVar17,pvVar29);
            *pvVar31 = vVar18;
            uVar19 = _xpc_array_get_uint64(uVar15,1);
            uVar20 = _xpc_array_get_uint64(uVar15,2);
            *(ulong *)((long)pvVar11 + lVar32 * 8) = uVar20;
            uVar2 = 0;
            if (uVar19 < 0x1000) {
              uVar2 = uVar19;
            }
            uVar19 = *pvVar31 - uVar2;
            if (*pvVar31 < uVar2) {
              iVar8 = 0x215;
              goto joined_r0x000100007298;
            }
            *(vm_address_t *)((long)pvVar16 + lVar32 * 8) = *pvVar29 + uVar2;
            if (uVar19 < uVar20) {
              *(ulong *)((long)pvVar11 + lVar32 * 8) = uVar19;
            }
            if (*pvVar29 != 0) {
              _vm_protect(*(vm_map_t *)PTR__mach_task_self__10000c4f8,*pvVar29,*pvVar31,1,1);
            }
          }
        }
        lVar32 = lVar32 + 1;
        pvVar31 = pvVar31 + 1;
        pvVar29 = pvVar29 + 1;
        lVar30 = lVar30 + -1;
      } while (lVar30 != 0);
    }
    uVar23 = *(undefined8 *)(lVar13 + 0x210);
    uVar15 = _xpc_dictionary_get_uint64(param_2,"options");
    iVar8 = _cvmsServerElementBuild(uVar23,pvVar16,pvVar11,lVar25,uVar15,&lStack_68);
joined_r0x000100007298:
    for (; lVar25 != 0; lVar25 = lVar25 + -1) {
      if (*pvVar22 != 0) {
        _munmap(*pvVar1);
      }
      pvVar1 = pvVar1 + 1;
      pvVar22 = pvVar22 + 1;
    }
    if (iVar8 == 0) {
      lVar14 = _cvmsServNewHashElem(lVar13);
      *(long *)(lVar14 + 0x10) = lStack_68;
      _xpc_dictionary_set_uint64(lVar12,"fhandle",*(undefined4 *)(lVar14 + 0x18));
      if (iVar6 == 0x12) {
        uStack_78 = 0;
        uStack_70 = 0;
        uStack_80 = 0;
        _cvmsServerElementGetContent
                  (*(undefined8 *)(lVar13 + 0x210),*(undefined8 *)(lVar14 + 0x10),&uStack_80,
                   &uStack_70,&uStack_78);
        _xpc_dictionary_set_uint64(lVar12,"heap_index",uStack_80);
        _xpc_dictionary_set_uint64(lVar12,"base_offset",uStack_70);
        _xpc_dictionary_set_uint64(lVar12,"base_size",uStack_78);
      }
    }
code_r0x0001000075d8:
    _free(pvVar16);
    break;
  case 8:
    break;
  case 9:
    if (*(char *)(lVar13 + 0x218) != '\0') {
      lStack_68 = 0;
      uStack_70 = 0;
      lVar14 = _xpc_dictionary_get_value(param_2,"content");
      if ((lVar14 == 0) ||
         (puVar9 = (undefined *)_xpc_get_type(lVar14), puVar9 != PTR___xpc_type_array_10000c4c8)) {
        lVar25 = 0;
      }
      else {
        lVar25 = _xpc_array_get_count(lVar14);
      }
      pvVar16 = (void *)_malloc_type_calloc(1,lVar25 << 5,0x80040b8603338);
      pvVar11 = (void *)((long)pvVar16 + lVar25 * 8);
      pvVar1 = (vm_address_t *)((long)pvVar16 + lVar25 * 0x10);
      pvVar22 = (vm_size_t *)((long)pvVar16 + lVar25 * 0x18);
      if (lVar25 != 0) {
        lVar32 = 0;
        lVar30 = lVar25;
        pvVar31 = pvVar22;
        pvVar29 = pvVar1;
        do {
          uVar15 = _xpc_array_get_value(lVar14,lVar32);
          *(undefined8 *)((long)pvVar16 + lVar32 * 8) = 0;
          *(undefined8 *)((long)pvVar11 + lVar32 * 8) = 0;
          *pvVar29 = 0;
          *pvVar31 = 0;
          puVar9 = (undefined *)_xpc_get_type();
          if (puVar9 == PTR___xpc_type_data_10000c4d8) {
            uVar23 = _xpc_data_get_bytes_ptr(uVar15);
            *(undefined8 *)((long)pvVar16 + lVar32 * 8) = uVar23;
            uVar15 = _xpc_data_get_length(uVar15);
            *(undefined8 *)((long)pvVar11 + lVar32 * 8) = uVar15;
          }
          else {
            puVar9 = (undefined *)_xpc_get_type(uVar15);
            if ((puVar9 != PTR___xpc_type_null_10000c4f0) &&
               (lVar17 = _xpc_array_get_value(uVar15,0), lVar17 != 0)) {
              vVar18 = _xpc_shmem_map(lVar17,pvVar29);
              *pvVar31 = vVar18;
              uVar19 = _xpc_array_get_uint64(uVar15,1);
              uVar20 = _xpc_array_get_uint64(uVar15,2);
              *(ulong *)((long)pvVar11 + lVar32 * 8) = uVar20;
              uVar2 = 0;
              if (uVar19 < 0x1000) {
                uVar2 = uVar19;
              }
              uVar19 = *pvVar31 - uVar2;
              if (*pvVar31 < uVar2) {
                _xpc_dictionary_get_data(param_2,"key",&lStack_68);
                iVar8 = 0x215;
                goto joined_r0x00010000756c;
              }
              *(vm_address_t *)((long)pvVar16 + lVar32 * 8) = *pvVar29 + uVar2;
              if (uVar19 < uVar20) {
                *(ulong *)((long)pvVar11 + lVar32 * 8) = uVar19;
              }
              if (*pvVar29 != 0) {
                _vm_protect(*(vm_map_t *)PTR__mach_task_self__10000c4f8,*pvVar29,*pvVar31,1,1);
              }
            }
          }
          lVar32 = lVar32 + 1;
          pvVar31 = pvVar31 + 1;
          pvVar29 = pvVar29 + 1;
          lVar30 = lVar30 + -1;
        } while (lVar30 != 0);
      }
      lVar14 = _xpc_dictionary_get_data(param_2,"key",&lStack_68);
      if ((lVar14 == 0) || (lStack_68 == 0x20)) {
        uVar23 = *(undefined8 *)(lVar13 + 0x210);
        uVar15 = _xpc_dictionary_get_uint64(param_2,"options");
        iVar8 = _cvmsServerElementCreate(uVar23,lVar14,pvVar16,pvVar11,lVar25,uVar15,&uStack_70);
      }
      else {
        iVar8 = 0x216;
      }
joined_r0x00010000756c:
      for (; lVar25 != 0; lVar25 = lVar25 + -1) {
        if (*pvVar22 != 0) {
          _munmap(*pvVar1);
        }
        pvVar1 = pvVar1 + 1;
        pvVar22 = pvVar22 + 1;
      }
      if (iVar8 == 0) {
        lVar13 = _cvmsServNewHashElem(lVar13);
        *(ulong *)(lVar13 + 0x10) = uStack_70;
        uVar15 = _cvmsServerElementGetHeapIndex();
        _xpc_dictionary_set_uint64(lVar12,"fhandle",*(undefined4 *)(lVar13 + 0x18));
        _xpc_dictionary_set_uint64(lVar12,"heap_index",uVar15);
      }
      goto code_r0x0001000075d8;
    }
code_r0x00010000706c:
    iVar8 = 0x207;
    break;
  case 10:
    if (*(char *)(lVar13 + 0x218) == '\0') goto code_r0x00010000706c;
    lStack_68 = 0;
    uStack_70 = 0;
    uVar15 = _xpc_dictionary_get_data(param_2,"key",&lStack_68);
    if (lStack_68 == 0x20) {
      iVar8 = _cvmsServerElementFind(*(undefined8 *)(lVar13 + 0x210),uVar15,&uStack_70);
      if (uStack_70 != 0) {
        lVar14 = _cvmsServNewHashElem(lVar13);
        *(ulong *)(lVar14 + 0x10) = uStack_70;
        lVar13 = _cvmsServerElementGetHeapIndex();
        _xpc_dictionary_set_uint64(lVar12,"fhandle",*(undefined4 *)(lVar14 + 0x18));
        pcVar21 = "heap_index";
        goto code_r0x000100006f34;
      }
    }
    else {
      iVar8 = 0x216;
    }
    break;
  case 0xb:
    uVar15 = _xpc_dictionary_get_uint64(param_2,"fhandle");
    lVar14 = _cvmsServPortFuncForHandle(lVar13,uVar15);
    if (lVar14 == 0) goto code_r0x000100006ff4;
    iVar8 = _cvmsServerElementRemove(*(undefined8 *)(lVar13 + 0x210),*(undefined8 *)(lVar14 + 0x10))
    ;
    break;
  case 0xd:
    uVar15 = _xpc_dictionary_get_uint64(param_2,"fhandle");
    lVar14 = _cvmsServPortFuncForHandle(lVar13,uVar15);
    if (lVar14 == 0) goto code_r0x000100006ff4;
    uVar15 = _cvmsServerElementGetKey
                       (*(undefined8 *)(lVar13 + 0x210),*(undefined8 *)(lVar14 + 0x10));
    _xpc_dictionary_set_data(lVar12,"key",uVar15,0x20);
code_r0x000100006e94:
    iVar8 = 0;
    break;
  case 0xe:
    lStack_68 = 0;
    uStack_78 = 0;
    uStack_70 = 0;
    uVar15 = _xpc_dictionary_get_uint64(param_2,"fhandle");
    lVar14 = _cvmsServPortFuncForHandle(lVar13,uVar15);
    if (lVar14 != 0) {
      _cvmsServerElementGetContent
                (*(undefined8 *)(lVar13 + 0x210),*(undefined8 *)(lVar14 + 0x10),&uStack_78,
                 &lStack_68,&uStack_70);
      _xpc_dictionary_set_uint64(lVar12,"heap_index",uStack_78);
      _xpc_dictionary_set_uint64(lVar12,"base_offset",lStack_68);
      _xpc_dictionary_set_uint64(lVar12,"base_size",uStack_70);
      goto code_r0x000100006e94;
    }
code_r0x000100006ff4:
    iVar8 = 0x211;
    break;
  case 0xf:
    uVar15 = _xpc_dictionary_dup_fd(param_2,"fd");
    if ((int)uVar15 < 0) {
      iVar8 = 0x219;
    }
    else {
      uVar23 = _xpc_dictionary_get_uint64(param_2,"fhandle");
      lVar14 = _cvmsServPortFuncForHandle(lVar13,uVar23);
      if (lVar14 == 0) goto code_r0x000100006ff4;
      uVar26 = *(undefined8 *)(lVar13 + 0x210);
      uVar27 = *(undefined8 *)(lVar14 + 0x10);
      uVar23 = _xpc_dictionary_get_uint64(param_2,"idx");
      iVar8 = _cvmsServerElementWriteContentToFile(uVar26,uVar27,uVar23,uVar15);
      _close((int)uVar15);
    }
    break;
  case 0x10:
    bVar5 = false;
  case 0xc:
    uVar7 = _xpc_dictionary_get_uint64(param_2,"fhandle");
    uVar3 = uVar7 + (uVar7 >> 6);
    uVar3 = uVar3 + (uVar3 >> 0xc);
    uVar3 = uVar3 + (uVar3 >> 0x12);
    uVar3 = uVar3 + (uVar3 >> 0x18);
    plVar10 = (long *)(lVar13 + (ulong)(uVar3 + (uVar3 >> 0x1e) & 0x3f) * 8 + 0x10);
    do {
      plVar10 = (long *)*plVar10;
      if (plVar10 == (long *)0x0) goto code_r0x000100006ff4;
    } while (*(uint *)(plVar10 + 3) != uVar7);
    iVar8 = _cvmsServerElementRelease(*(undefined8 *)(lVar13 + 0x210),plVar10[2]);
code_r0x000100006fdc:
    *(undefined8 *)((long)plVar10 + 0x10) = 0;
    _cvmsServDeleteHashElem(lVar13,plVar10);
    break;
  case 0x12:
    uVar15 = _xpc_dictionary_get_uint64(param_2,"fhandle");
    plVar10 = (long *)_cvmsServPortFuncForHandle(lVar13,uVar15);
    if (plVar10 == (long *)0x0) goto code_r0x000100006ff4;
    iVar8 = _cvmsServerElementReleaseDylib
                      (*(undefined8 *)(lVar13 + 0x210),*(undefined8 *)((long)plVar10 + 0x10));
    goto code_r0x000100006fdc;
  }
LAB_1000075dc:
  lVar13 = (long)iVar8;
  if (bVar5) {
LAB_100006b7c:
    _xpc_dictionary_set_int64(lVar12,"error",lVar13);
    _xpc_connection_send_message(uVar24,lVar12);
    _xpc_release(lVar12);
  }
  return;
}



// ============================================
// SECURITY-RELEVANT: _cvmsServCloseService @ 0x100007634
// Size: 116 bytes, Params: 0
// ============================================

void _cvmsServCloseService(long param_1)

{
  undefined8 *puVar1;
  long lVar2;
  void *pvVar3;
  
  lVar2 = 0;
  do {
    puVar1 = *(void **)(param_1 + 0x10 + lVar2 * 8);
    while (puVar1 != (void *)0x0) {
      pvVar3 = (void *)*puVar1;
      _cvmsServerElementRelease(*(undefined8 *)(param_1 + 0x210),puVar1[2]);
      _free(puVar1);
      puVar1 = pvVar3;
    }
    *(undefined8 *)(param_1 + 0x10 + lVar2 * 8) = 0;
    lVar2 = lVar2 + 1;
  } while (lVar2 != 0x40);
  *(undefined1 *)(param_1 + 0x218) = 0;
  return;
}



// ============================================
// SECURITY-RELEVANT: _cvmsPoolValidate @ 0x100008060
// Size: 4 bytes, Params: 0
// ============================================

void _cvmsPoolValidate(void)

{
  return;
}



// ============================================
// SECURITY-RELEVANT: _cvmsReadServiceCache.cold.1 @ 0x1000080c0
// Size: 100 bytes, Params: 0
// ============================================

void _cvmsReadServiceCache_cold_1(void)

{
  undefined1 in_ZR;
  undefined1 auVar1 [16];
  undefined1 auStack_30 [14];
  undefined4 local_22;
  
  _OUTLINED_FUNCTION_2();
  _OUTLINED_FUNCTION_6("cvmsReadServiceCache",0x8200202);
  local_22 = 0x1892;
  auVar1 = _OUTLINED_FUNCTION_3();
  __os_log_error_impl(auVar1._0_8_,auVar1._8_8_,0x10,"%s:%d: Data file checksum mismatch!\n",
                      auStack_30,0x12);
  _OUTLINED_FUNCTION_1();
  if ((bool)in_ZR) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ============================================
// SECURITY-RELEVANT: _cvmsServerElementBuild.cold.2 @ 0x100008180
// Size: 100 bytes, Params: 0
// ============================================

void _cvmsServerElementBuild_cold_2(void)

{
  undefined1 in_ZR;
  undefined1 auVar1 [16];
  undefined1 auStack_30 [14];
  undefined4 local_22;
  
  _OUTLINED_FUNCTION_2();
  _OUTLINED_FUNCTION_6("cvmsBuildOrWaitForElement",0x8200202);
  local_22 = 0x1217;
  auVar1 = _OUTLINED_FUNCTION_3();
  __os_log_error_impl(auVar1._0_8_,auVar1._8_8_,0x10,
                      "%s:%d: Impossible zero result from CVMCompiler!\n",auStack_30,0x12);
  _OUTLINED_FUNCTION_1();
  if ((bool)in_ZR) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ============================================
// SECURITY-RELEVANT: _IOServiceClose @ 0x100008418
// Size: 16 bytes, Params: 0
// ============================================

void _IOServiceClose(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008424. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__IOServiceClose_10000c078)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _IOServiceGetMatchingService @ 0x100008428
// Size: 16 bytes, Params: 0
// ============================================

void _IOServiceGetMatchingService(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008434. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__IOServiceGetMatchingService_10000c080)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _IOServiceMatching @ 0x100008438
// Size: 16 bytes, Params: 0
// ============================================

void _IOServiceMatching(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008444. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__IOServiceMatching_10000c088)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _IOServiceOpen @ 0x100008448
// Size: 16 bytes, Params: 0
// ============================================

void _IOServiceOpen(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008454. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__IOServiceOpen_10000c090)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _SecCodeCopySigningInformation @ 0x100008458
// Size: 16 bytes, Params: 0
// ============================================

void _SecCodeCopySigningInformation(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008464. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__SecCodeCopySigningInformation_10000c098)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _SecCodeMapMemory @ 0x100008468
// Size: 16 bytes, Params: 0
// ============================================

void _SecCodeMapMemory(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008474. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__SecCodeMapMemory_10000c0a0)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _SecStaticCodeCreateWithPath @ 0x100008478
// Size: 16 bytes, Params: 0
// ============================================

void _SecStaticCodeCreateWithPath(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008484. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__SecStaticCodeCreateWithPath_10000c0a8)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _gpu_bundle_find_trusted @ 0x100008648
// Size: 16 bytes, Params: 0
// ============================================

void _gpu_bundle_find_trusted(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008654. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__gpu_bundle_find_trusted_10000c1a8)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _gpu_bundle_is_path_trusted @ 0x100008658
// Size: 16 bytes, Params: 0
// ============================================

void _gpu_bundle_is_path_trusted(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008664. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__gpu_bundle_is_path_trusted_10000c1b0)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _mach_make_memory_entry_64 @ 0x100008678
// Size: 16 bytes, Params: 6
// ============================================

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

kern_return_t
_mach_make_memory_entry_64
          (vm_map_t target_task,memory_object_size_t *size,memory_object_offset_t offset,
          vm_prot_t permission,mach_port_t *object_handle,mem_entry_name_port_t parent_entry)

{
  kern_return_t kVar1;
  
                    /* WARNING: Could not recover jumptable at 0x000100008684. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  kVar1 = (*(code *)PTR__mach_make_memory_entry_64_10000c1c0)
                    (target_task,size,offset,permission,object_handle,parent_entry);
  return kVar1;
}



// ============================================
// SECURITY-RELEVANT: _mmap @ 0x100008708
// Size: 16 bytes, Params: 0
// ============================================

void _mmap(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008714. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__mmap_10000c208)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _pthread_cond_signal @ 0x100008778
// Size: 16 bytes, Params: 1
// ============================================

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

int _pthread_cond_signal(pthread_cond_t *param_1)

{
  int iVar1;
  
                    /* WARNING: Could not recover jumptable at 0x000100008784. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  iVar1 = (*(code *)PTR__pthread_cond_signal_10000c240)((int)param_1);
  return iVar1;
}



// ============================================
// SECURITY-RELEVANT: _sandbox_free_error @ 0x1000087f8
// Size: 16 bytes, Params: 1
// ============================================

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

void _sandbox_free_error(char *errorbuf)

{
                    /* WARNING: Could not recover jumptable at 0x000100008804. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__sandbox_free_error_10000c280)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _sandbox_init @ 0x100008808
// Size: 16 bytes, Params: 3
// ============================================

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

int _sandbox_init(char *profile,uint64_t flags,char **errorbuf)

{
  int iVar1;
  
                    /* WARNING: Could not recover jumptable at 0x000100008814. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  iVar1 = (*(code *)PTR__sandbox_init_10000c288)((int)profile);
  return iVar1;
}



// ============================================
// SECURITY-RELEVANT: _signal @ 0x100008818
// Size: 16 bytes, Params: 1
// ============================================

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

void _signal(int param_1)

{
                    /* WARNING: Could not recover jumptable at 0x000100008824. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__signal_10000c290)(param_1);
  return;
}



// ============================================
// SECURITY-RELEVANT: _vm_allocate @ 0x100008908
// Size: 16 bytes, Params: 4
// ============================================

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

kern_return_t _vm_allocate(vm_map_t target_task,vm_address_t *address,vm_size_t size,int flags)

{
  kern_return_t kVar1;
  
                    /* WARNING: Could not recover jumptable at 0x000100008914. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  kVar1 = (*(code *)PTR__vm_allocate_10000c308)(target_task,address,size,flags);
  return kVar1;
}



// ============================================
// SECURITY-RELEVANT: _vm_protect @ 0x100008928
// Size: 16 bytes, Params: 5
// ============================================

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

kern_return_t
_vm_protect(vm_map_t target_task,vm_address_t address,vm_size_t size,boolean_t set_maximum,
           vm_prot_t new_protection)

{
  kern_return_t kVar1;
  
                    /* WARNING: Could not recover jumptable at 0x000100008934. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  kVar1 = (*(code *)PTR__vm_protect_10000c318)(target_task,address,size,set_maximum,new_protection);
  return kVar1;
}



// ============================================
// SECURITY-RELEVANT: _xpc_array_append_value @ 0x100008978
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_array_append_value(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008984. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_array_append_value_10000c340)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_array_create @ 0x100008988
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_array_create(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008994. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_array_create_10000c348)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_array_get_count @ 0x100008998
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_array_get_count(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000089a4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_array_get_count_10000c350)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_array_get_uint64 @ 0x1000089a8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_array_get_uint64(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000089b4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_array_get_uint64_10000c358)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_array_get_value @ 0x1000089b8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_array_get_value(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000089c4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_array_get_value_10000c360)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_array_set_uint64 @ 0x1000089c8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_array_set_uint64(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000089d4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_array_set_uint64_10000c368)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_array_set_value @ 0x1000089d8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_array_set_value(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000089e4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_array_set_value_10000c370)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_connection_cancel @ 0x1000089e8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_connection_cancel(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000089f4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_cancel_10000c378)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_connection_create_mach_service @ 0x1000089f8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_connection_create_mach_service(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008a04. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_create_mach_service_10000c380)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_connection_get_context @ 0x100008a08
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_connection_get_context(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008a14. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_get_context_10000c388)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_connection_get_euid @ 0x100008a18
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_connection_get_euid(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008a24. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_get_euid_10000c390)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_connection_resume @ 0x100008a28
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_connection_resume(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008a34. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_resume_10000c398)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_connection_send_message @ 0x100008a38
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_connection_send_message(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008a44. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_send_message_10000c3a0)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_connection_send_message_with_reply_sync @ 0x100008a48
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_connection_send_message_with_reply_sync(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008a54. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_send_message_with_reply_sync_10000c3a8)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_connection_set_context @ 0x100008a58
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_connection_set_context(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008a64. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_set_context_10000c3b0)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_connection_set_event_handler @ 0x100008a68
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_connection_set_event_handler(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008a74. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_set_event_handler_10000c3b8)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_connection_set_target_queue @ 0x100008a78
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_connection_set_target_queue(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008a84. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_set_target_queue_10000c3c0)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_connection_set_target_uid @ 0x100008a88
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_connection_set_target_uid(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008a94. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_set_target_uid_10000c3c8)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_data_create @ 0x100008a98
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_data_create(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008aa4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_data_create_10000c3d0)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_data_get_bytes_ptr @ 0x100008aa8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_data_get_bytes_ptr(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008ab4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_data_get_bytes_ptr_10000c3d8)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_data_get_length @ 0x100008ab8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_data_get_length(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008ac4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_data_get_length_10000c3e0)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_create @ 0x100008ac8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_create(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008ad4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_create_10000c3e8)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_create_reply @ 0x100008ad8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_create_reply(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008ae4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_create_reply_10000c3f0)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_dup_fd @ 0x100008ae8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_dup_fd(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008af4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_dup_fd_10000c3f8)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_get_data @ 0x100008af8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_get_data(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008b04. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_get_data_10000c400)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_get_int64 @ 0x100008b08
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_get_int64(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008b14. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_get_int64_10000c408)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_get_remote_connection @ 0x100008b18
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_get_remote_connection(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008b24. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_get_remote_connection_10000c410)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_get_string @ 0x100008b28
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_get_string(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008b34. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_get_string_10000c418)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_get_uint64 @ 0x100008b38
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_get_uint64(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008b44. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_get_uint64_10000c420)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_get_value @ 0x100008b48
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_get_value(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008b54. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_get_value_10000c428)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_set_data @ 0x100008b58
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_set_data(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008b64. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_set_data_10000c430)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_set_int64 @ 0x100008b68
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_set_int64(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008b74. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_set_int64_10000c438)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_set_mach_send @ 0x100008b78
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_set_mach_send(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008b84. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_set_mach_send_10000c440)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_set_string @ 0x100008b88
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_set_string(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008b94. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_set_string_10000c448)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_set_uint64 @ 0x100008b98
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_set_uint64(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008ba4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_set_uint64_10000c450)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_dictionary_set_value @ 0x100008ba8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_dictionary_set_value(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008bb4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_set_value_10000c458)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_get_type @ 0x100008bb8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_get_type(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008bc4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_get_type_10000c460)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_null_create @ 0x100008bc8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_null_create(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008bd4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_null_create_10000c468)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_release @ 0x100008bd8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_release(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008be4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_release_10000c470)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_shmem_create @ 0x100008be8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_shmem_create(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008bf4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_shmem_create_10000c478)();
  return;
}



// ============================================
// SECURITY-RELEVANT: _xpc_shmem_map @ 0x100008bf8
// Size: 16 bytes, Params: 0
// ============================================

void _xpc_shmem_map(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100008c04. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_shmem_map_10000c480)();
  return;
}




// ============================================
// EXTERNAL SYMBOL REFERENCES
// ============================================
// EXTERN: _CC_SHA256_Final @ EXTERNAL:00000001
// EXTERN: _CC_SHA256_Init @ EXTERNAL:00000002
// EXTERN: _CC_SHA256_Update @ EXTERNAL:00000003
// EXTERN: _CFDataGetBytePtr @ EXTERNAL:00000004
// EXTERN: _CFDataGetLength @ EXTERNAL:00000005
// EXTERN: _CFDictionaryGetValue @ EXTERNAL:00000006
// EXTERN: _CFNumberGetValue @ EXTERNAL:00000007
// EXTERN: _CFPropertyListCreateWithStream @ EXTERNAL:00000008
// EXTERN: _CFReadStreamClose @ EXTERNAL:00000009
// EXTERN: _CFReadStreamCreateWithFile @ EXTERNAL:0000000a
// EXTERN: _CFReadStreamOpen @ EXTERNAL:0000000b
// EXTERN: _CFRelease @ EXTERNAL:0000000c
// EXTERN: _CFStringCreateWithCString @ EXTERNAL:0000000d
// EXTERN: _CFStringGetCString @ EXTERNAL:0000000e
// EXTERN: _CFURLCreateFromFileSystemRepresentation @ EXTERNAL:0000000f
// EXTERN: _CFURLCreateWithString @ EXTERNAL:00000010
// EXTERN: _IOConnectCallMethod @ EXTERNAL:00000011
// EXTERN: _IOObjectRelease @ EXTERNAL:00000012
// EXTERN: _IOServiceClose @ EXTERNAL:00000013
// EXTERN: _IOServiceGetMatchingService @ EXTERNAL:00000014
// EXTERN: _IOServiceMatching @ EXTERNAL:00000015
// EXTERN: _IOServiceOpen @ EXTERNAL:00000016
// EXTERN: _SecCodeCopySigningInformation @ EXTERNAL:00000017
// EXTERN: _SecCodeMapMemory @ EXTERNAL:00000018
// EXTERN: _SecStaticCodeCreateWithPath @ EXTERNAL:00000019
// EXTERN: __Block_copy @ EXTERNAL:0000001a
// EXTERN: __Block_release @ EXTERNAL:0000001b
// EXTERN: ___error @ EXTERNAL:0000001c
// EXTERN: ___stack_chk_fail @ EXTERNAL:0000001d
// EXTERN: ___strlcpy_chk @ EXTERNAL:0000001e
// EXTERN: __os_log_error_impl @ EXTERNAL:0000001f
// EXTERN: _asprintf @ EXTERNAL:00000020
// EXTERN: _bzero @ EXTERNAL:00000021
// EXTERN: _close @ EXTERNAL:00000022
// EXTERN: _dispatch_after_f @ EXTERNAL:00000023
// EXTERN: _dispatch_main @ EXTERNAL:00000024
// EXTERN: _dispatch_queue_attr_make_with_qos_class @ EXTERNAL:00000025
// EXTERN: _dispatch_queue_create @ EXTERNAL:00000026
// EXTERN: _dispatch_retain @ EXTERNAL:00000027
// EXTERN: _dispatch_time @ EXTERNAL:00000028
// EXTERN: _exit @ EXTERNAL:00000029
// EXTERN: _fclose @ EXTERNAL:0000002a
// EXTERN: _fcntl @ EXTERNAL:0000002b
// EXTERN: _fflush @ EXTERNAL:0000002c
// EXTERN: _fileno @ EXTERNAL:0000002d
// EXTERN: _fopen @ EXTERNAL:0000002e
// EXTERN: _fprintf_l @ EXTERNAL:0000002f
// EXTERN: _fread @ EXTERNAL:00000030
// EXTERN: _free @ EXTERNAL:00000031
// EXTERN: _fseek @ EXTERNAL:00000032
// EXTERN: _fstatfs @ EXTERNAL:00000033
// EXTERN: _fwrite @ EXTERNAL:00000034
// EXTERN: _getenv @ EXTERNAL:00000035
// EXTERN: _gpu_bundle_find_trusted @ EXTERNAL:00000036
// EXTERN: _gpu_bundle_is_path_trusted @ EXTERNAL:00000037
// EXTERN: _mach_error_string @ EXTERNAL:00000038
// EXTERN: _mach_make_memory_entry_64 @ EXTERNAL:00000039
// EXTERN: _mach_port_deallocate @ EXTERNAL:0000003a
// EXTERN: _malloc_type_calloc @ EXTERNAL:0000003b
// EXTERN: _malloc_type_malloc @ EXTERNAL:0000003c
// EXTERN: _malloc_type_realloc @ EXTERNAL:0000003d
// EXTERN: _memcpy @ EXTERNAL:0000003e
// EXTERN: _memmove @ EXTERNAL:0000003f
// EXTERN: _mkdir @ EXTERNAL:00000040
// EXTERN: _mktemp @ EXTERNAL:00000041
// EXTERN: _mmap @ EXTERNAL:00000042
// EXTERN: _munmap @ EXTERNAL:00000043
// EXTERN: _open @ EXTERNAL:00000044
// EXTERN: _os_log_type_enabled @ EXTERNAL:00000045
// EXTERN: _pthread_cond_broadcast @ EXTERNAL:00000046
// EXTERN: _pthread_cond_destroy @ EXTERNAL:00000047
// EXTERN: _pthread_cond_init @ EXTERNAL:00000048
// EXTERN: _pthread_cond_signal @ EXTERNAL:00000049
// EXTERN: _pthread_cond_wait @ EXTERNAL:0000004a
// EXTERN: _pthread_mutex_destroy @ EXTERNAL:0000004b
// EXTERN: _pthread_mutex_init @ EXTERNAL:0000004c
// EXTERN: _pthread_mutex_lock @ EXTERNAL:0000004d
// EXTERN: _pthread_mutex_unlock @ EXTERNAL:0000004e
// EXTERN: _pwrite @ EXTERNAL:0000004f
// EXTERN: _realpath$DARWIN_EXTSN @ EXTERNAL:00000050
// EXTERN: _sandbox_free_error @ EXTERNAL:00000051
// EXTERN: _sandbox_init @ EXTERNAL:00000052
// EXTERN: _signal @ EXTERNAL:00000053
// EXTERN: _snprintf @ EXTERNAL:00000054
// EXTERN: _stat @ EXTERNAL:00000055
// EXTERN: _strcmp @ EXTERNAL:00000056
// EXTERN: _strcpy @ EXTERNAL:00000057
// EXTERN: _strdup @ EXTERNAL:00000058
// EXTERN: _strlcpy @ EXTERNAL:00000059
// EXTERN: _strlen @ EXTERNAL:0000005a
// EXTERN: _strncmp @ EXTERNAL:0000005b
// EXTERN: _strncpy @ EXTERNAL:0000005c
// EXTERN: _strnlen @ EXTERNAL:0000005d
// EXTERN: _strnstr @ EXTERNAL:0000005e
// EXTERN: _sysctl @ EXTERNAL:0000005f
// EXTERN: _time @ EXTERNAL:00000060
// EXTERN: _unlink @ EXTERNAL:00000061
// EXTERN: _vm_allocate @ EXTERNAL:00000062
// EXTERN: _vm_deallocate @ EXTERNAL:00000063
// EXTERN: _vm_protect @ EXTERNAL:00000064
// EXTERN: _vm_purgable_control @ EXTERNAL:00000065
// EXTERN: _vproc_transaction_begin @ EXTERNAL:00000066
// EXTERN: _vproc_transaction_end @ EXTERNAL:00000067
// EXTERN: _write @ EXTERNAL:00000068
// EXTERN: _xpc_array_append_value @ EXTERNAL:00000069
// EXTERN: _xpc_array_create @ EXTERNAL:0000006a
// EXTERN: _xpc_array_get_count @ EXTERNAL:0000006b
// EXTERN: _xpc_array_get_uint64 @ EXTERNAL:0000006c
// EXTERN: _xpc_array_get_value @ EXTERNAL:0000006d
// EXTERN: _xpc_array_set_uint64 @ EXTERNAL:0000006e
// EXTERN: _xpc_array_set_value @ EXTERNAL:0000006f
// EXTERN: _xpc_connection_cancel @ EXTERNAL:00000070
// EXTERN: _xpc_connection_create_mach_service @ EXTERNAL:00000071
// EXTERN: _xpc_connection_get_context @ EXTERNAL:00000072
// EXTERN: _xpc_connection_get_euid @ EXTERNAL:00000073
// EXTERN: _xpc_connection_resume @ EXTERNAL:00000074
// EXTERN: _xpc_connection_send_message @ EXTERNAL:00000075
// EXTERN: _xpc_connection_send_message_with_reply_sync @ EXTERNAL:00000076
// EXTERN: _xpc_connection_set_context @ EXTERNAL:00000077
// EXTERN: _xpc_connection_set_event_handler @ EXTERNAL:00000078
// EXTERN: _xpc_connection_set_target_queue @ EXTERNAL:00000079
// EXTERN: _xpc_connection_set_target_uid @ EXTERNAL:0000007a
// EXTERN: _xpc_data_create @ EXTERNAL:0000007b
// EXTERN: _xpc_data_get_bytes_ptr @ EXTERNAL:0000007c
// EXTERN: _xpc_data_get_length @ EXTERNAL:0000007d
// EXTERN: _xpc_dictionary_create @ EXTERNAL:0000007e
// EXTERN: _xpc_dictionary_create_reply @ EXTERNAL:0000007f
// EXTERN: _xpc_dictionary_dup_fd @ EXTERNAL:00000080
// EXTERN: _xpc_dictionary_get_data @ EXTERNAL:00000081
// EXTERN: _xpc_dictionary_get_int64 @ EXTERNAL:00000082
// EXTERN: _xpc_dictionary_get_remote_connection @ EXTERNAL:00000083
// EXTERN: _xpc_dictionary_get_string @ EXTERNAL:00000084
// EXTERN: _xpc_dictionary_get_uint64 @ EXTERNAL:00000085
// EXTERN: _xpc_dictionary_get_value @ EXTERNAL:00000086
// EXTERN: _xpc_dictionary_set_data @ EXTERNAL:00000087
// EXTERN: _xpc_dictionary_set_int64 @ EXTERNAL:00000088
// EXTERN: _xpc_dictionary_set_mach_send @ EXTERNAL:00000089
// EXTERN: _xpc_dictionary_set_string @ EXTERNAL:0000008a
// EXTERN: _xpc_dictionary_set_uint64 @ EXTERNAL:0000008b
// EXTERN: _xpc_dictionary_set_value @ EXTERNAL:0000008c
// EXTERN: _xpc_get_type @ EXTERNAL:0000008d
// EXTERN: _xpc_null_create @ EXTERNAL:0000008e
// EXTERN: _xpc_release @ EXTERNAL:0000008f
// EXTERN: _xpc_shmem_create @ EXTERNAL:00000090
// EXTERN: _xpc_shmem_map @ EXTERNAL:00000091
// EXTERN: __NSConcreteStackBlock @ EXTERNAL:00000092
// EXTERN: ___chkstk_darwin @ EXTERNAL:00000093
// EXTERN: ___stack_chk_guard @ EXTERNAL:00000094
// EXTERN: __os_log_default @ EXTERNAL:00000095
// EXTERN: __xpc_error_connection_interrupted @ EXTERNAL:00000096
// EXTERN: __xpc_error_connection_invalid @ EXTERNAL:00000097
// EXTERN: __xpc_type_array @ EXTERNAL:00000098
// EXTERN: __xpc_type_connection @ EXTERNAL:00000099
// EXTERN: __xpc_type_data @ EXTERNAL:0000009a
// EXTERN: __xpc_type_dictionary @ EXTERNAL:0000009b
// EXTERN: __xpc_type_error @ EXTERNAL:0000009c
// EXTERN: __xpc_type_null @ EXTERNAL:0000009d
// EXTERN: _kCFAllocatorDefault @ EXTERNAL:0000009e
// EXTERN: _kIOMasterPortDefault @ EXTERNAL:0000009f
// EXTERN: _kSecCodeInfoUnique @ EXTERNAL:000000a0
// EXTERN: _mach_task_self_ @ EXTERNAL:000000a1
// EXTERN: _vm_page_size @ EXTERNAL:000000a2
