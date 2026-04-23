// Decompiled output from libGPUCompilerImpl.dylib
// Functions matching: guessDescriptor, GPUArchiver, addDescriptor, MTLGPUArchiver

// Function: metalfe::GPUArchiverTool::operator.cast.to.string
// Address: 242442fd0


/* metalfe::GPUArchiverTool::operator std::string() const */

void __thiscall metalfe::GPUArchiverTool::operator_cast_to_string(GPUArchiverTool *this)

{
  undefined1 auStack_98 [120];
  
  FUN_242443130(auStack_98,*(undefined4 *)this);
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(auStack_98,0,"<");
}



================================================================================

// Function: metalfe::GPUArchiver::create
// Address: 242456658


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::create(llvm::StringRef, llvm::raw_ostream&) */

void __thiscall
metalfe::GPUArchiver::create(GPUArchiver *this,undefined8 param_2,undefined8 param_3)

{
  undefined1 auStack_140 [32];
  undefined2 local_120;
  undefined1 auStack_118 [32];
  undefined2 local_f8;
  char *local_f0 [4];
  undefined2 local_d0;
  GPUArchiver *local_c8;
  undefined8 uStack_c0;
  undefined2 local_a8;
  undefined1 *local_a0;
  undefined8 local_98;
  undefined8 uStack_90;
  undefined1 auStack_88 [64];
  undefined8 local_48;
  
  local_48 = *_DAT_28f2b47d0;
  FUN_242456870(param_3);
  local_a0 = auStack_88;
  uStack_90 = _UNK_2428983a8;
  local_98 = _DAT_2428983a0;
  local_a8 = 0x105;
  local_f0[0] = "PersistentState";
  local_d0 = 0x103;
  local_f8 = 0x101;
  local_120 = 0x101;
  local_c8 = this;
  uStack_c0 = param_2;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default
            (&local_a0,&local_c8,local_f0,auStack_118,auStack_140);
}



================================================================================

// Function: metalfe::GPUArchiver::createWriter
// Address: 24245720c


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::createWriter(metalfe::GPUArchiverProductKind, llvm::StringRef,
   llvm::raw_ostream&, unsigned long, bool) */

void metalfe::GPUArchiver::createWriter
               (undefined8 param_1,undefined8 param_2,undefined8 param_3,undefined8 param_4)

{
  undefined1 auStack_200 [32];
  undefined2 local_1e0;
  undefined1 auStack_1d8 [32];
  undefined2 local_1b8;
  undefined8 local_180;
  undefined8 uStack_178;
  undefined2 local_160;
  char *local_120 [4];
  undefined2 local_100;
  undefined1 *local_c8;
  undefined8 local_c0;
  undefined8 uStack_b8;
  undefined1 auStack_b0 [64];
  undefined8 local_70;
  
  local_70 = *_DAT_28f2b47d0;
  FUN_242456870(param_4);
  local_c8 = auStack_b0;
  uStack_b8 = _UNK_2428983a8;
  local_c0 = _DAT_2428983a0;
  local_160 = 0x105;
  local_120[0] = "gpuarchiver";
  local_100 = 0x103;
  local_1b8 = 0x101;
  local_1e0 = 0x101;
  local_180 = param_2;
  uStack_178 = param_3;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default
            (&local_c8,&local_180,local_120,auStack_1d8,auStack_200);
}



================================================================================

// Function: metalfe::GPUArchiverErrHandler
// Address: 242457568


/* TLS wrapper function for metalfe::GPUArchiverErrHandler */

void metalfe::GPUArchiverErrHandler(void)

{
  char *pcVar1;
  undefined1 *puVar2;
  undefined8 uVar3;
  code *extraout_x9;
  undefined8 extraout_x15;
  
  pcVar1 = (char *)(*DAT_2994ec510)(&DAT_2994ec510);
  if (*pcVar1 != '\0') {
    (*DAT_2994ec4f8)(&DAT_2994ec4f8);
    return;
  }
  puVar2 = (undefined1 *)(*extraout_x9)(extraout_x15);
  *puVar2 = 1;
  uVar3 = (*DAT_2994ec4f8)(&DAT_2994ec4f8);
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(FUN_2424565f4,uVar3,&MACH_HEADER);
}



================================================================================

// Function: metalfe::GPUArchiver::createWriterImpl
// Address: 24245769c


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::createWriterImpl(metalfe::GPUArchiverProductKind, llvm::StringRef, unsigned
   long, bool) */

void metalfe::GPUArchiver::createWriterImpl
               (undefined8 param_1,undefined8 param_2,undefined8 param_3)

{
  undefined1 auStack_1b0 [32];
  undefined2 local_190;
  undefined1 auStack_188 [32];
  undefined2 local_168;
  char *local_160 [4];
  undefined2 local_140;
  undefined8 local_e8;
  undefined8 uStack_e0;
  undefined2 local_c8;
  undefined1 *local_c0;
  undefined8 local_b8;
  undefined8 uStack_b0;
  undefined1 auStack_a8 [64];
  undefined8 local_68;
  
  local_68 = *_DAT_28f2b47d0;
  local_c0 = auStack_a8;
  uStack_b0 = _UNK_2428983a8;
  local_b8 = _DAT_2428983a0;
  local_c8 = 0x105;
  local_160[0] = "PersistentState";
  local_140 = 0x103;
  local_168 = 0x101;
  local_190 = 0x101;
  local_e8 = param_2;
  uStack_e0 = param_3;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default
            (&local_c0,&local_e8,local_160,auStack_188,auStack_1b0);
}



================================================================================

// Function: metalfe::GPUArchiver::createWriterWithId
// Address: 242458e20


/* metalfe::GPUArchiver::createWriterWithId(metalfe::GPUArchiverProductKind, llvm::StringRef,
   llvm::raw_ostream&, unsigned long, bool) */

void metalfe::GPUArchiver::createWriterWithId
               (undefined8 param_1,undefined8 param_2,undefined8 param_3,undefined8 param_4)

{
  undefined8 local_78;
  undefined8 uStack_70;
  undefined2 local_58;
  
  FUN_242456870(param_4);
  local_58 = 0x105;
  local_78 = param_2;
  uStack_70 = param_3;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(&local_78,0,0x1f8);
}



================================================================================

// Function: metalfe::GPUArchiver::deleteWithId
// Address: 24245900c


/* metalfe::GPUArchiver::deleteWithId(llvm::StringRef, llvm::raw_ostream&) */

void __thiscall
metalfe::GPUArchiver::deleteWithId(GPUArchiver *this,undefined8 param_2,undefined8 param_3)

{
  GPUArchiver *local_48;
  undefined8 uStack_40;
  undefined2 local_28;
  
  FUN_242456870(param_3);
  local_28 = 0x105;
  local_48 = this;
  uStack_40 = param_2;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(&local_48,1);
}



================================================================================

// Function: metalfe::GPUArchiver::~GPUArchiver
// Address: 2424590d0


/* metalfe::GPUArchiver::~GPUArchiver() */

void __thiscall metalfe::GPUArchiver::~GPUArchiver(GPUArchiver *this)

{
  if (DAT_2954199c0 == 0) {
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default(&DAT_2954199c0,FUN_242477e18,FUN_242477e74);
  }
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(DAT_2954199c0);
}



================================================================================

// Function: metalfe::GPUArchiver::~GPUArchiver
// Address: 242459218


/* metalfe::GPUArchiver::~GPUArchiver() */

void __thiscall metalfe::GPUArchiver::~GPUArchiver(GPUArchiver *this)

{
  if (DAT_2954199c0 == 0) {
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default(&DAT_2954199c0,FUN_242477e18,FUN_242477e74);
  }
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(DAT_2954199c0);
}



================================================================================

// Function: metalfe::GPUArchiver::addUnit
// Address: 24245921c


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::addUnit(llvm::MachO::Architecture, llvm::MemoryBuffer const*,
   llvm::MemoryBuffer const*, llvm::MemoryBuffer const*, llvm::raw_ostream&) */

undefined8 __thiscall
metalfe::GPUArchiver::addUnit
          (GPUArchiver *this,undefined8 param_2,long param_3,long param_4,long param_5,
          undefined8 param_6)

{
  char *pcVar1;
  undefined1 *puVar2;
  undefined8 uVar3;
  code *extraout_x8;
  undefined8 local_220 [53];
  long local_78;
  
  local_78 = *_DAT_28f2b47d0;
  FUN_242456870(param_6);
  if (((param_3 != 0) || (param_4 != 0)) || (param_5 != 0)) {
    local_220[0] = 0;
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,local_220);
  }
  pcVar1 = (char *)(*DAT_2994ec510)(&DAT_2994ec510);
  if (*pcVar1 == '\0') {
    puVar2 = (undefined1 *)(*extraout_x8)(&DAT_2994ec510);
    *puVar2 = 1;
    uVar3 = (*DAT_2994ec4f8)(&DAT_2994ec4f8);
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default(FUN_2424565f4,uVar3,&MACH_HEADER);
  }
  (*DAT_2994ec4f8)(&DAT_2994ec4f8);
  FUN_242472d00();
  if (*_DAT_28f2b47d0 == local_78) {
    return 0;
  }
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default();
}



================================================================================

// Function: metalfe::GPUArchiver::canAddUnit
// Address: 24245a6c8


/* metalfe::GPUArchiver::canAddUnit(MDB_txn*, llvm::MachO::Architecture) */

undefined8 __thiscall
metalfe::GPUArchiver::canAddUnit(undefined8 param_1_00,undefined8 param_1,ulong param_3)

{
  undefined8 uVar1;
  char *pcVar2;
  undefined1 *puVar3;
  undefined8 extraout_x8;
  undefined8 extraout_x8_00;
  code *extraout_x9;
  code *extraout_x9_00;
  undefined1 auVar4 [16];
  undefined1 local_149 [9];
  undefined1 local_140 [16] [12];
  undefined1 auStack_78 [8];
  undefined1 *local_70;
  
  local_140[0] = FUN_24245c908(param_1);
  uVar1 = 0;
  if ((local_140[0]._0_8_ != 0) && (auVar4 = FUN_24245a1d0(param_1), uVar1 = 0, auVar4._0_8_ != 0))
  {
    uVar1 = FUN_242444b94(local_140);
    if ((int)uVar1 - 2U < 2) {
      auVar4 = FUN_24245a594(param_1);
      uVar1 = 0;
      if (auVar4._0_8_ != 0) {
        local_149[0] = 0;
        local_70 = local_149;
                    /* WARNING: Subroutine does not return */
        ::_AIRNTAddLegalizationPasses_Legalizer_Default(auVar4._0_8_,auVar4._8_8_,auStack_78);
      }
    }
    else if ((int)uVar1 != 0) {
      auVar4 = FUN_24245a304(auVar4._0_8_,auVar4._8_8_,param_3 & 0xffffffff);
      if ((auVar4._8_8_ & 1) == 0) {
        uVar1 = 0;
      }
      else {
        if (auVar4._0_8_ == (char *)0x0) {
          pcVar2 = (char *)(*DAT_2994ec510)(&DAT_2994ec510);
          if (*pcVar2 != '\0') {
            (*DAT_2994ec4f8)();
                    /* WARNING: Subroutine does not return */
            ::_AIRNTAddLegalizationPasses_Legalizer_Default(param_3);
          }
          puVar3 = (undefined1 *)(*extraout_x9_00)(extraout_x8_00);
          *puVar3 = 1;
          uVar1 = (*DAT_2994ec4f8)();
                    /* WARNING: Subroutine does not return */
          ::_AIRNTAddLegalizationPasses_Legalizer_Default(FUN_2424565f4,uVar1,&MACH_HEADER);
        }
        if (*auVar4._0_8_ != '\0') {
          pcVar2 = (char *)(*DAT_2994ec510)(&DAT_2994ec510);
          if (*pcVar2 != '\0') {
            (*DAT_2994ec4f8)(&DAT_2994ec4f8);
                    /* WARNING: Subroutine does not return */
            ::_AIRNTAddLegalizationPasses_Legalizer_Default(param_3);
          }
          puVar3 = (undefined1 *)(*extraout_x9)(extraout_x8);
          *puVar3 = 1;
          uVar1 = (*DAT_2994ec4f8)(&DAT_2994ec4f8);
                    /* WARNING: Subroutine does not return */
          ::_AIRNTAddLegalizationPasses_Legalizer_Default(FUN_2424565f4,uVar1,&MACH_HEADER);
        }
        uVar1 = 1;
      }
    }
  }
  return uVar1;
}



================================================================================

// Function: metalfe::GPUArchiver::dumpBuffer
// Address: 24245b850


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::dumpBuffer(llvm::StringRef, llvm::StringRef, llvm::MemoryBuffer const*) */

void metalfe::GPUArchiver::dumpBuffer(undefined8 *param_1,undefined8 param_2,undefined8 param_3)

{
  undefined8 local_230;
  undefined8 uStack_228;
  undefined2 local_210;
  undefined1 auStack_1a0 [32];
  undefined2 local_180;
  undefined1 auStack_178 [32];
  undefined2 local_158;
  undefined8 local_120;
  undefined8 uStack_118;
  undefined2 local_100;
  undefined1 *local_c8;
  undefined8 local_c0;
  undefined8 uStack_b8;
  undefined1 auStack_b0 [64];
  undefined8 local_70;
  
  local_70 = *_DAT_28f2b47d0;
  local_c8 = auStack_b0;
  uStack_b8 = _UNK_2428983a8;
  local_c0 = _DAT_2428983a0;
  local_210 = 0x105;
  local_230 = *param_1;
  uStack_228 = param_1[1];
  local_100 = 0x105;
  local_158 = 0x101;
  local_180 = 0x101;
  local_120 = param_2;
  uStack_118 = param_3;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default
            (&local_c8,&local_230,&local_120,auStack_178,auStack_1a0);
}



================================================================================

// Function: metalfe::GPUArchiver::guessDescriptorExtension
// Address: 24245bf1c


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::guessDescriptorExtension(llvm::MemoryBuffer const*) */

void metalfe::GPUArchiver::guessDescriptorExtension(MemoryBuffer *param_1)

{
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(0x1f8,0x1012c00ec159624);
}



================================================================================

// Function: metalfe::GPUArchiver::addUnitWithReference
// Address: 24245cda4


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::addUnitWithReference(llvm::MachO::Architecture, metalfe::GPUArchiverUnitRef
   const*, metalfe::GPUArchiverUnitRef const*, metalfe::GPUArchiverUnitRef const*,
   llvm::raw_ostream&) */

undefined8 __thiscall
metalfe::GPUArchiver::addUnitWithReference
          (GPUArchiver *this,undefined8 param_2,long param_3,long param_4,undefined8 param_5,
          undefined8 param_6)

{
  char *pcVar1;
  undefined1 *puVar2;
  undefined8 uVar3;
  code *extraout_x8;
  undefined8 local_230 [55];
  long local_78;
  
  local_78 = *_DAT_28f2b47d0;
  FUN_242456870(param_6);
  if (param_3 != 0 || param_4 != 0) {
    local_230[0] = 0;
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,local_230);
  }
  pcVar1 = (char *)(*DAT_2994ec510)(&DAT_2994ec510);
  if (*pcVar1 != '\0') {
    (*DAT_2994ec4f8)(&DAT_2994ec4f8);
    FUN_242472d00();
    if (*_DAT_28f2b47d0 == local_78) {
      return 0;
    }
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default();
  }
  puVar2 = (undefined1 *)(*extraout_x8)(&DAT_2994ec510);
  *puVar2 = 1;
  uVar3 = (*DAT_2994ec4f8)(&DAT_2994ec4f8);
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(FUN_2424565f4,uVar3,&MACH_HEADER);
}



================================================================================

// Function: metalfe::GPUArchiver::addLinkedModules
// Address: 24245e5ac


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::addLinkedModules(metalfe::GPUArchiverIndex,
   llvm::ArrayRef<llvm::MemoryBuffer*>, llvm::raw_ostream&) */

void metalfe::GPUArchiver::addLinkedModules
               (long param_1,long param_2,undefined8 param_3,undefined8 param_4,undefined8 param_5)

{
  char *pcVar1;
  undefined1 *puVar2;
  undefined8 uVar3;
  code *extraout_x8;
  undefined8 local_168 [12];
  char *local_108;
  undefined2 local_e8;
  undefined8 local_70;
  
  local_70 = *_DAT_28f2b47d0;
  FUN_242456870(param_5);
  if (param_2 != 0) {
    local_168[0] = 0;
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(param_1 + 0xb0),0,0,local_168);
  }
  pcVar1 = (char *)(*DAT_2994ec510)(&DAT_2994ec510);
  if (*pcVar1 != '\0') {
    (*DAT_2994ec4f8)(&DAT_2994ec4f8);
    local_108 = "invalid unit id";
    local_e8 = 0x103;
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default();
  }
  puVar2 = (undefined1 *)(*extraout_x8)(&DAT_2994ec510);
  *puVar2 = 1;
  uVar3 = (*DAT_2994ec4f8)(&DAT_2994ec4f8);
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(FUN_2424565f4,uVar3,&MACH_HEADER);
}



================================================================================

// Function: metalfe::GPUArchiver::addLinkedModulesWithReferences
// Address: 24245f840


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::addLinkedModulesWithReferences(metalfe::GPUArchiverIndex,
   llvm::ArrayRef<metalfe::GPUArchiverUnitRef const*>, llvm::raw_ostream&) */

void metalfe::GPUArchiver::addLinkedModulesWithReferences
               (long param_1,long param_2,undefined8 param_3,undefined8 param_4,undefined8 param_5)

{
  char *pcVar1;
  undefined1 *puVar2;
  undefined8 uVar3;
  code *extraout_x8;
  undefined8 local_188 [13];
  char *local_120;
  undefined2 local_100;
  undefined8 local_78;
  
  local_78 = *_DAT_28f2b47d0;
  FUN_242456870(param_5);
  if (param_2 != 0) {
    local_188[0] = 0;
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(param_1 + 0xb0),0,0,local_188);
  }
  pcVar1 = (char *)(*DAT_2994ec510)(&DAT_2994ec510);
  if (*pcVar1 != '\0') {
    (*DAT_2994ec4f8)(&DAT_2994ec4f8);
    local_120 = "invalid unit id";
    local_100 = 0x103;
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default();
  }
  puVar2 = (undefined1 *)(*extraout_x8)(&DAT_2994ec510);
  *puVar2 = 1;
  uVar3 = (*DAT_2994ec4f8)(&DAT_2994ec4f8);
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(FUN_2424565f4,uVar3,&MACH_HEADER);
}



================================================================================

// Function: metalfe::GPUArchiver::addPipeline
// Address: 242460a88


/* metalfe::GPUArchiver::addPipeline(unsigned int, llvm::ArrayRef<metalfe::GPUArchiverIndex>,
   llvm::StringRef, llvm::raw_ostream&) */

void metalfe::GPUArchiver::addPipeline(long param_1)

{
  undefined8 in_x6;
  undefined8 local_d8 [15];
  
  FUN_242456870(in_x6);
  local_d8[0] = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(param_1 + 0xb0),0,0,local_d8);
}



================================================================================

// Function: metalfe::GPUArchiver::addDescriptor
// Address: 242461880


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::addDescriptor(llvm::MachO::Architecture, llvm::MemoryBuffer const*,
   llvm::raw_ostream&) */

void __thiscall
metalfe::GPUArchiver::addDescriptor
          (undefined8 param_1,undefined8 param_2,undefined8 param_3,undefined8 param_4)

{
  FUN_242456870(param_4);
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(param_2);
}



================================================================================

// Function: metalfe::GPUArchiver::setUnitReflection
// Address: 242462f34


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::setUnitReflection(metalfe::GPUArchiverIndex, llvm::MemoryBuffer const*,
   llvm::MemoryBuffer const*, llvm::raw_ostream&) */

void __thiscall
metalfe::GPUArchiver::setUnitReflection
          (GPUArchiver *this,long param_2,undefined8 param_3,undefined8 param_4,undefined8 param_5)

{
  char *pcVar1;
  undefined1 *puVar2;
  undefined8 uVar3;
  code *extraout_x8;
  undefined8 local_110;
  char *local_108;
  undefined2 local_e8;
  undefined8 local_78;
  
  local_78 = *_DAT_28f2b47d0;
  FUN_242456870(param_5);
  if (param_2 != 0) {
    local_110 = 0;
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,&local_110);
  }
  pcVar1 = (char *)(*DAT_2994ec510)(&DAT_2994ec510);
  if (*pcVar1 != '\0') {
    (*DAT_2994ec4f8)(&DAT_2994ec4f8);
    local_108 = "invalid unit id";
    local_e8 = 0x103;
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default();
  }
  puVar2 = (undefined1 *)(*extraout_x8)(&DAT_2994ec510);
  *puVar2 = 1;
  uVar3 = (*DAT_2994ec4f8)(&DAT_2994ec4f8);
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(FUN_2424565f4,uVar3,&MACH_HEADER);
}



================================================================================

// Function: metalfe::GPUArchiver::setUnitReflectionWithReference
// Address: 242463dcc


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::setUnitReflectionWithReference(metalfe::GPUArchiverIndex,
   metalfe::GPUArchiverUnitRef const*, metalfe::GPUArchiverUnitRef const*, llvm::raw_ostream&) */

void __thiscall
metalfe::GPUArchiver::setUnitReflectionWithReference
          (GPUArchiver *this,long param_2,undefined8 param_3,undefined8 param_4,undefined8 param_5)

{
  char *pcVar1;
  undefined1 *puVar2;
  undefined8 uVar3;
  code *extraout_x8;
  undefined8 local_110;
  char *local_108;
  undefined2 local_e8;
  undefined8 local_78;
  
  local_78 = *_DAT_28f2b47d0;
  FUN_242456870(param_5);
  if (param_2 != 0) {
    local_110 = 0;
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,&local_110);
  }
  pcVar1 = (char *)(*DAT_2994ec510)(&DAT_2994ec510);
  if (*pcVar1 != '\0') {
    (*DAT_2994ec4f8)(&DAT_2994ec4f8);
    local_108 = "invalid unit id";
    local_e8 = 0x103;
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default();
  }
  puVar2 = (undefined1 *)(*extraout_x8)(&DAT_2994ec510);
  *puVar2 = 1;
  uVar3 = (*DAT_2994ec4f8)(&DAT_2994ec4f8);
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(FUN_2424565f4,uVar3,&MACH_HEADER);
}



================================================================================

// Function: metalfe::GPUArchiver::setUnitHash
// Address: 242464b9c


/* metalfe::GPUArchiver::setUnitHash(metalfe::GPUArchiverIndex, llvm::ArrayRef<unsigned int>,
   llvm::ArrayRef<unsigned char [32]>, llvm::raw_ostream&) */

void metalfe::GPUArchiver::setUnitHash(long param_1,long param_2)

{
  char *pcVar1;
  undefined1 *puVar2;
  undefined8 uVar3;
  undefined8 in_x6;
  code *extraout_x8;
  undefined8 local_98;
  char *local_90;
  undefined2 local_70;
  
  FUN_242456870(in_x6);
  if (param_2 != 0) {
    local_98 = 0;
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(param_1 + 0xb0),0,0,&local_98);
  }
  pcVar1 = (char *)(*DAT_2994ec510)(&DAT_2994ec510);
  if (*pcVar1 != '\0') {
    (*DAT_2994ec4f8)(&DAT_2994ec4f8);
    local_90 = "invalid unit id";
    local_70 = 0x103;
                    /* WARNING: Subroutine does not return */
    ::_AIRNTAddLegalizationPasses_Legalizer_Default();
  }
  puVar2 = (undefined1 *)(*extraout_x8)(&DAT_2994ec510);
  *puVar2 = 1;
  uVar3 = (*DAT_2994ec4f8)(&DAT_2994ec4f8);
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(FUN_2424565f4,uVar3,&MACH_HEADER);
}



================================================================================

// Function: metalfe::GPUArchiver::setInstallName
// Address: 2424656e4


/* metalfe::GPUArchiver::setInstallName(llvm::StringRef, llvm::raw_ostream&) */

void metalfe::GPUArchiver::setInstallName
               (long param_1,undefined8 param_2,undefined8 param_3,undefined8 param_4)

{
  undefined8 local_98 [7];
  
  FUN_242456870(param_4);
  local_98[0] = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(param_1 + 0xb0),0,0,local_98);
}



================================================================================

// Function: metalfe::GPUArchiver::setTarget
// Address: 242465d94


/* metalfe::GPUArchiver::setTarget(llvm::MachO::PlatformType, llvm::VersionTuple const&,
   llvm::raw_ostream&) */

void __thiscall
metalfe::GPUArchiver::setTarget
          (GPUArchiver *this,undefined8 param_2,undefined8 param_3,undefined8 param_4)

{
  undefined8 local_98 [7];
  
  FUN_242456870(param_4);
  local_98[0] = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,local_98);
}



================================================================================

// Function: metalfe::GPUArchiver::setActivePlatform
// Address: 242466418


/* metalfe::GPUArchiver::setActivePlatform(metalfe::GPUArchiverActivePlatform, llvm::raw_ostream&)
    */

void __thiscall
metalfe::GPUArchiver::setActivePlatform(GPUArchiver *this,undefined8 param_2,undefined8 param_3)

{
  undefined8 local_98 [7];
  
  FUN_242456870(param_3);
  local_98[0] = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,local_98);
}



================================================================================

// Function: metalfe::GPUArchiver::compressModules
// Address: 242466a70


/* metalfe::GPUArchiver::compressModules(llvm::raw_ostream&) */

void __thiscall metalfe::GPUArchiver::compressModules(GPUArchiver *this,raw_ostream *param_1)

{
  undefined8 local_48;
  
  FUN_242456870(param_1);
  local_48 = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,&local_48);
}



================================================================================

// Function: metalfe::GPUArchiver::compressSources
// Address: 242466fbc


/* metalfe::GPUArchiver::compressSources(llvm::raw_ostream&) */

void __thiscall metalfe::GPUArchiver::compressSources(GPUArchiver *this,raw_ostream *param_1)

{
  undefined8 local_48;
  
  FUN_242456870(param_1);
  local_48 = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,&local_48);
}



================================================================================

// Function: metalfe::GPUArchiver::compressDescriptors
// Address: 242467508


/* metalfe::GPUArchiver::compressDescriptors(llvm::raw_ostream&) */

void __thiscall metalfe::GPUArchiver::compressDescriptors(GPUArchiver *this,raw_ostream *param_1)

{
  undefined8 local_48;
  
  FUN_242456870(param_1);
  local_48 = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,&local_48);
}



================================================================================

// Function: metalfe::GPUArchiver::compressReflections
// Address: 242467a54


/* metalfe::GPUArchiver::compressReflections(llvm::raw_ostream&) */

void __thiscall metalfe::GPUArchiver::compressReflections(GPUArchiver *this,raw_ostream *param_1)

{
  undefined8 local_48;
  
  FUN_242456870(param_1);
  local_48 = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,&local_48);
}



================================================================================

// Function: metalfe::GPUArchiver::compressAll
// Address: 242467fa0


/* metalfe::GPUArchiver::compressAll(llvm::raw_ostream&) */

void __thiscall metalfe::GPUArchiver::compressAll(GPUArchiver *this,raw_ostream *param_1)

{
  undefined8 local_58;
  
  FUN_242456870(param_1);
  local_58 = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,&local_58);
}



================================================================================

// Function: metalfe::GPUArchiver::compressNone
// Address: 2424683e0


/* metalfe::GPUArchiver::compressNone(llvm::raw_ostream&) */

void __thiscall metalfe::GPUArchiver::compressNone(GPUArchiver *this,raw_ostream *param_1)

{
  undefined8 local_58;
  
  FUN_242456870(param_1);
  local_58 = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,&local_58);
}



================================================================================

// Function: metalfe::GPUArchiver::keepPackingSymbols
// Address: 242468834


/* metalfe::GPUArchiver::keepPackingSymbols(llvm::raw_ostream&) */

void __thiscall metalfe::GPUArchiver::keepPackingSymbols(GPUArchiver *this,raw_ostream *param_1)

{
  undefined8 local_98 [7];
  
  FUN_242456870(param_1);
  local_98[0] = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,local_98);
}



================================================================================

// Function: metalfe::GPUArchiver::addTool
// Address: 242468e8c


/* metalfe::GPUArchiver::addTool(llvm::MachO::Architecture, unsigned int, llvm::VersionTuple const&,
   llvm::raw_ostream&) */

void metalfe::GPUArchiver::addTool(long param_1)

{
  undefined8 in_x4;
  undefined8 local_98 [7];
  
  FUN_242456870(in_x4);
  local_98[0] = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(param_1 + 0xb0),0,0,local_98);
}



================================================================================

// Function: metalfe::GPUArchiver::packUnits
// Address: 242469840


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::packUnits(llvm::raw_ostream&) */

void __thiscall metalfe::GPUArchiver::packUnits(GPUArchiver *this,raw_ostream *param_1)

{
  undefined8 local_118 [20];
  undefined8 local_78;
  
  local_78 = *_DAT_28f2b47d0;
  FUN_242456870(param_1);
  local_118[0] = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(this + 0xb0),0,0,local_118);
}



================================================================================

// Function: metalfe::GPUArchiver::emitMetalLib
// Address: 24246a43c


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::emitMetalLib(MDB_txn*, llvm::MachO::Architecture,
   std::vector<llvm::SmallString<64u>, std::allocator<llvm::SmallString<64u> > >&) */

void metalfe::GPUArchiver::emitMetalLib(undefined8 param_1,undefined8 param_2,undefined8 param_3)

{
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(param_3);
}



================================================================================

// Function: metalfe::GPUArchiver::emitImage
// Address: 24246d720


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::emitImage(MDB_txn*, llvm::MachO::Architecture,
   std::vector<llvm::SmallString<64u>, std::allocator<llvm::SmallString<64u> > >&) */

void metalfe::GPUArchiver::emitImage(undefined8 param_1,undefined8 param_2,undefined8 param_3)

{
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(param_3);
}



================================================================================

// Function: metalfe::GPUArchiver::buildToBuffer
// Address: 2424703b4


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::buildToBuffer(llvm::raw_ostream&) */

void metalfe::GPUArchiver::buildToBuffer(raw_ostream *param_1)

{
  long local_90;
  undefined4 local_88;
  undefined8 local_80;
  undefined8 local_78;
  undefined8 uStack_70;
  undefined1 local_68;
  undefined8 local_60;
  undefined4 local_58;
  undefined1 **local_50;
  undefined1 *local_48;
  undefined8 local_40;
  undefined8 uStack_38;
  
  local_40 = 0;
  uStack_38 = 0;
  local_50 = &local_48;
  local_48 = &stack0xffffffffffffffd0;
  local_88 = 0;
  local_68 = 0;
  local_60 = 0;
  local_58 = 1;
  local_90 = _DAT_28f2574d8 + 0x10;
  local_78 = 0;
  uStack_70 = 0;
  local_80 = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(&local_90,0,0,0);
}



================================================================================

// Function: metalfe::GPUArchiver::buildToFile
// Address: 2424704ac


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::buildToFile(llvm::raw_ostream&, llvm::raw_pwrite_stream&) */

void metalfe::GPUArchiver::buildToFile(raw_ostream *param_1,raw_pwrite_stream *param_2)

{
  undefined8 local_420 [117];
  undefined8 local_78;
  
  local_78 = *_DAT_28f2b47d0;
  FUN_242456870(param_2);
  local_420[0] = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(*(undefined8 *)(param_1 + 0xb0),0,0,local_420);
}



================================================================================

// Function: metalfe::GPUArchiver::dumpToBuffer
// Address: 2424711e8


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* metalfe::GPUArchiver::dumpToBuffer(llvm::raw_ostream&) */

void metalfe::GPUArchiver::dumpToBuffer(raw_ostream *param_1)

{
  long local_90;
  undefined4 local_88;
  undefined8 local_80;
  undefined8 local_78;
  undefined8 uStack_70;
  undefined1 local_68;
  undefined8 local_60;
  undefined4 local_58;
  undefined1 **local_50;
  undefined1 *local_48;
  undefined8 local_40;
  undefined8 uStack_38;
  
  local_40 = 0;
  uStack_38 = 0;
  local_50 = &local_48;
  local_48 = &stack0xffffffffffffffd0;
  local_88 = 0;
  local_68 = 0;
  local_60 = 0;
  local_58 = 1;
  local_90 = _DAT_28f2574d8 + 0x10;
  local_78 = 0;
  uStack_70 = 0;
  local_80 = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(&local_90,0,0,0);
}



================================================================================

// Function: metalfe::GPUArchiver::dumpToFile
// Address: 2424712e0


/* metalfe::GPUArchiver::dumpToFile(llvm::raw_ostream&, llvm::raw_ostream&) */

void metalfe::GPUArchiver::dumpToFile(raw_ostream *param_1,raw_ostream *param_2)

{
  undefined8 local_58;
  
  FUN_242456870(param_2);
  local_58 = 0;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default
            (*(undefined8 *)(param_1 + 0xb0),0,0x20000,&local_58);
}



================================================================================

// Function: metalfe::GPUArchiver::flush
// Address: 242471a3c


/* metalfe::GPUArchiver::flush(llvm::raw_ostream&) */

undefined8 metalfe::GPUArchiver::flush(raw_ostream *param_1)

{
  return 1;
}



================================================================================

// Function: metalfe::GPUArchiver::guessReflectionExtension
// Address: 242471aa4


/* metalfe::GPUArchiver::guessReflectionExtension(llvm::MemoryBuffer const*) */

void __thiscall
metalfe::GPUArchiver::guessReflectionExtension(GPUArchiver *this,MemoryBuffer *param_1)

{
  undefined1 auVar1 [16];
  
  auVar1 = (**(code **)(*(long *)param_1 + 0x10))(param_1);
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(auVar1._0_8_,auVar1._8_8_,0);
}



================================================================================

// Function: llvm::air::MachOBuilder::addDescriptor
// Address: 2424f672c


/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* llvm::air::MachOBuilder::addDescriptor(llvm::air::ResourceEncoder const&) */

void __thiscall llvm::air::MachOBuilder::addDescriptor(MachOBuilder *this,ResourceEncoder *param_1)

{
  ResourceEncoder RVar1;
  ResourceEncoder *local_2b0;
  long lStack_2a8;
  undefined2 local_290;
  undefined8 local_248;
  undefined8 uStack_240;
  undefined2 local_228;
  undefined1 auStack_120 [32];
  undefined2 local_100;
  undefined1 auStack_f8 [32];
  undefined2 local_d8;
  undefined1 *local_d0;
  undefined8 local_c8;
  undefined8 uStack_c0;
  undefined1 auStack_b8 [64];
  undefined8 local_78;
  
  local_78 = *_DAT_28f2b47d0;
  local_d0 = auStack_b8;
  uStack_c0 = _UNK_2428983a8;
  local_c8 = _DAT_2428983a0;
  local_228 = 0x105;
  local_248 = *(undefined8 *)(this + 0x38);
  uStack_240 = *(undefined8 *)(this + 0x40);
  RVar1 = param_1[0x17];
  local_2b0 = *(ResourceEncoder **)param_1;
  if (-1 < (long)(char)RVar1) {
    local_2b0 = param_1;
  }
  lStack_2a8 = *(long *)(param_1 + 8);
  if (-1 < (char)RVar1) {
    lStack_2a8 = (long)(char)RVar1;
  }
  local_290 = 0x105;
  local_d8 = 0x101;
  local_100 = 0x101;
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default
            (&local_d0,&local_248,&local_2b0,auStack_f8,auStack_120);
}



================================================================================

// Function: metalfe::GPUArchiverToolHash::operator.cast.to.string
// Address: 2427bc4c0


/* metalfe::GPUArchiverToolHash::operator std::string() const */

void __thiscall metalfe::GPUArchiverToolHash::operator_cast_to_string(GPUArchiverToolHash *this)

{
  undefined4 local_a8;
  undefined2 local_a4;
  undefined1 local_a2;
  undefined1 local_91;
  
  if (*(int *)this == 0) {
    local_91 = 6;
    local_a8 = 0x75646f6d;
    local_a4 = 0x656c;
    local_a2 = 0;
  }
  else {
    FUN_242443130(&local_a8);
  }
                    /* WARNING: Subroutine does not return */
  ::_AIRNTAddLegalizationPasses_Legalizer_Default(&local_a8,0,"<");
}



================================================================================

