// Total XPC/security-relevant functions: 146 / 239

// MTLCompilerService — XPC/Security-Relevant Functions
// Filtered for: xpc, message, handler, compile, dispatch, shader,
//   receive, connection, sandbox, token, validate, check, fd, descriptor,
//   dlopen, data, main, event, service, metal, mtl, gpu, plugin, load, macho

// ===== MTLConnectionCtx @ 0x100000900 =====

/* WARNING: Heritage AFTER dead removal. Example location: x0 : 0x00010000095c */
/* WARNING: Restarted to delay deadcode elimination for space: register */
/* MTLConnectionCtx::MTLConnectionCtx(int, std::string const&) */

MTLConnectionCtx * __thiscall
MTLConnectionCtx::MTLConnectionCtx(MTLConnectionCtx *this,int param_1,string *param_2)

{
  CompilerPluginInterface *this_00;
  undefined8 uVar1;
  
  *(undefined8 *)this = 0x32aaaba7;
  *(undefined8 *)(this + 0x10) = 0;
  *(undefined8 *)(this + 8) = 0;
  *(undefined8 *)(this + 0x20) = 0;
  *(undefined8 *)(this + 0x18) = 0;
  *(undefined8 *)(this + 0x30) = 0;
  *(undefined8 *)(this + 0x28) = 0;
  *(undefined8 *)(this + 0x40) = 0;
  *(undefined8 *)(this + 0x38) = 0;
  *(undefined8 *)(this + 0x48) = 0;
  *(int *)(this + 0x50) = param_1;
  this_00 = operator_new(this,0x1080c407d05813f);
  CompilerPluginInterface::CompilerPluginInterface(this_00,param_1);
  *(CompilerPluginInterface **)(this + 0x40) = this_00;
  uVar1 = (**(code **)(this_00 + 8))(param_2);
  *(undefined8 *)(this + 0x48) = uVar1;
  return this;
}



// ===== MTLConnectionCtx @ 0x1000009c8 =====

/* WARNING: Heritage AFTER dead removal. Example location: x0 : 0x00010000095c */
/* WARNING: Restarted to delay deadcode elimination for space: register */
/* MTLConnectionCtx::MTLConnectionCtx(int, std::string const&) */

MTLConnectionCtx * __thiscall
MTLConnectionCtx::MTLConnectionCtx(MTLConnectionCtx *this,int param_1,string *param_2)

{
  CompilerPluginInterface *this_00;
  undefined8 uVar1;
  
  *(undefined8 *)this = 0x32aaaba7;
  *(undefined8 *)(this + 0x10) = 0;
  *(undefined8 *)(this + 8) = 0;
  *(undefined8 *)(this + 0x20) = 0;
  *(undefined8 *)(this + 0x18) = 0;
  *(undefined8 *)(this + 0x30) = 0;
  *(undefined8 *)(this + 0x28) = 0;
  *(undefined8 *)(this + 0x40) = 0;
  *(undefined8 *)(this + 0x38) = 0;
  *(undefined8 *)(this + 0x48) = 0;
  *(int *)(this + 0x50) = param_1;
  this_00 = operator_new(this,0x1080c407d05813f);
  CompilerPluginInterface::CompilerPluginInterface(this_00,param_1);
  *(CompilerPluginInterface **)(this + 0x40) = this_00;
  uVar1 = (**(code **)(this_00 + 8))(param_2);
  *(undefined8 *)(this + 0x48) = uVar1;
  return this;
}



// ===== ~MTLConnectionCtx @ 0x1000009cc =====

/* MTLConnectionCtx::~MTLConnectionCtx() */

void __thiscall MTLConnectionCtx::~MTLConnectionCtx(MTLConnectionCtx *this)

{
  code *pcVar1;
  undefined8 uVar2;
  ulong unaff_x30;
  
  (**(code **)(*(long *)(this + 0x40) + 0x10))(*(undefined8 *)(this + 0x48));
  if (*(CompilerPluginInterface **)(this + 0x40) != (CompilerPluginInterface *)0x0) {
    uVar2 = CompilerPluginInterface::~CompilerPluginInterface
                      (*(CompilerPluginInterface **)(this + 0x40));
    operator_delete(uVar2,0x1080c407d05813f);
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100000a28);
    (*pcVar1)();
  }
  std::mutex::~mutex((mutex *)this);
  return;
}



// ===== ___clang_call_terminate @ 0x100000a30 =====

void ___clang_call_terminate(void)

{
  MTLConnectionCtx *this;
  
  ___cxa_begin_catch();
  this = (MTLConnectionCtx *)std::terminate();
  MTLConnectionCtx::~MTLConnectionCtx(this);
  return;
}



// ===== ~MTLConnectionCtx @ 0x100000a44 =====

/* MTLConnectionCtx::~MTLConnectionCtx() */

void __thiscall MTLConnectionCtx::~MTLConnectionCtx(MTLConnectionCtx *this)

{
  ~MTLConnectionCtx(this);
  return;
}



// ===== getLLVMVersion @ 0x100000a48 =====

/* MTLConnectionCtx::getLLVMVersion() */

undefined4 __thiscall MTLConnectionCtx::getLLVMVersion(MTLConnectionCtx *this)

{
  undefined4 uVar1;
  
  std::mutex::lock();
  uVar1 = *(undefined4 *)(this + 0x50);
  std::mutex::unlock();
  return uVar1;
}



// ===== getService @ 0x100000a7c =====

/* MTLConnectionCtx::getService() */

undefined8 __thiscall MTLConnectionCtx::getService(MTLConnectionCtx *this)

{
  undefined8 uVar1;
  
  std::mutex::lock();
  uVar1 = *(undefined8 *)(this + 0x48);
  std::mutex::unlock();
  return uVar1;
}



// ===== getDispatch @ 0x100000ab0 =====

/* MTLConnectionCtx::getDispatch() */

undefined8 __thiscall MTLConnectionCtx::getDispatch(MTLConnectionCtx *this)

{
  undefined8 uVar1;
  
  std::mutex::lock();
  uVar1 = *(undefined8 *)(this + 0x40);
  std::mutex::unlock();
  return uVar1;
}



// ===== setInUse @ 0x100000ae4 =====

/* MTLConnectionCtx::setInUse(bool) */

void __thiscall MTLConnectionCtx::setInUse(MTLConnectionCtx *this,bool param_1)

{
  code *pcVar1;
  ulong unaff_x30;
  
  std::mutex::lock();
  this[0x54] = (MTLConnectionCtx)param_1;
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100000b20);
    (*pcVar1)();
  }
  std::mutex::unlock();
  return;
}



// ===== isInUse @ 0x100000b24 =====

/* MTLConnectionCtx::isInUse() const */

MTLConnectionCtx __thiscall MTLConnectionCtx::isInUse(MTLConnectionCtx *this)

{
  return this[0x54];
}



// ===== CompilerPluginInterface @ 0x100000b2c =====

/* CompilerPluginInterface::CompilerPluginInterface(int) */

CompilerPluginInterface * __thiscall
CompilerPluginInterface::CompilerPluginInterface(CompilerPluginInterface *this,int param_1)

{
  char *pcVar1;
  char *pcVar2;
  int iVar3;
  long lVar4;
  undefined8 uVar5;
  CompilerPluginInterface *this_00;
  int extraout_w1;
  
  *(int *)(this + 0x28) = param_1;
  pcVar1 = "/System/Library/PrivateFrameworks/MTLCompiler.framework/Versions/32023/MTLCompiler";
  if (param_1 != 0x7d17) {
    pcVar1 = (char *)0x0;
  }
  pcVar2 = "/System/Library/PrivateFrameworks/MTLCompiler.framework/Versions/32024/MTLCompiler";
  if (param_1 != 0x7d18) {
    pcVar2 = pcVar1;
  }
  lVar4 = _dlopen(pcVar2,5);
  *(long *)this = lVar4;
  if (lVar4 == 0) {
    this_00 = (CompilerPluginInterface *)_dlerror();
    iVar3 = _os_log_type_enabled(PTR___os_log_default_100008380,0x11);
    if (iVar3 != 0) {
      CompilerPluginInterface(this_00,extraout_w1);
    }
    *(undefined8 *)(this + 0x20) = 0;
    *(undefined8 *)(this + 0x18) = 0;
    *(undefined8 *)(this + 0x10) = 0;
    *(undefined8 *)(this + 8) = 0;
  }
  else {
    uVar5 = _dlsym(lVar4,"MTLCodeGenServiceCreate");
    *(undefined8 *)(this + 8) = uVar5;
    uVar5 = _dlsym(*(undefined8 *)this,"MTLCodeGenServiceDestroy");
    *(undefined8 *)(this + 0x10) = uVar5;
    uVar5 = _dlsym(*(undefined8 *)this,"MTLCodeGenServiceBuildRequest");
    *(undefined8 *)(this + 0x18) = uVar5;
    uVar5 = _dlsym(*(undefined8 *)this,"MTLCodeGenServiceSetPluginPath");
    *(undefined8 *)(this + 0x20) = uVar5;
  }
  return this;
}



// ===== ~CompilerPluginInterface @ 0x100000c10 =====

/* CompilerPluginInterface::~CompilerPluginInterface() */

CompilerPluginInterface * __thiscall
CompilerPluginInterface::~CompilerPluginInterface(CompilerPluginInterface *this)

{
  if (*(long *)this != 0) {
    _dlclose();
  }
  return this;
}



// ===== MTLCompilerServiceTimer @ 0x100000c44 =====

/* MTLCompilerServiceTimer::MTLCompilerServiceTimer(unsigned int, bool, std::string const&, NSObject
   objcproto17OS_dispatch_queue* const&, void ( block_pointer)()) */

MTLCompilerServiceTimer * __thiscall
MTLCompilerServiceTimer::MTLCompilerServiceTimer
          (MTLCompilerServiceTimer *this,uint param_1,bool param_2,string *param_3,
          NSObject **param_4,_func_void *param_5)

{
  int iVar1;
  dispatch_source_t source;
  dispatch_time_t start;
  uint extraout_w1;
  undefined1 uVar2;
  string *queue;
  _func_void *p_Var3;
  
  *(undefined8 *)this = 0;
  *(uint *)(this + 8) = param_1;
  this[0xc] = (MTLCompilerServiceTimer)0x0;
  if (param_1 != 0) {
    queue = (string *)*param_4;
    uVar2 = 0;
    p_Var3 = param_5;
    source = _dispatch_source_create
                       ((dispatch_source_type_t)PTR___dispatch_source_type_timer_100008378,0,0,
                        (dispatch_queue_t)queue);
    *(dispatch_source_t *)this = source;
    if (source == (dispatch_source_t)0x0) {
      iVar1 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
      if (iVar1 != 0) {
        MTLCompilerServiceTimer
                  ((MTLCompilerServiceTimer *)param_3,extraout_w1,(bool)uVar2,queue,param_4,p_Var3);
      }
                    /* WARNING: Subroutine does not return */
      _abort();
    }
    start = _dispatch_time(0,(ulong)*(uint *)(this + 8) * 1000000000);
    _dispatch_source_set_timer(source,start,0xffffffffffffffff,0);
    _dispatch_source_set_event_handler(*(undefined8 *)this,param_5);
    _dispatch_activate(*(undefined8 *)this);
    this[0xc] = (MTLCompilerServiceTimer)0x1;
    if (!param_2) {
      _dispatch_suspend(*(dispatch_object_t *)this);
      this[0xc] = (MTLCompilerServiceTimer)0x0;
    }
  }
  return this;
}



// ===== MTLCompilerServiceTimer @ 0x100000d30 =====

/* MTLCompilerServiceTimer::MTLCompilerServiceTimer(unsigned int, bool, std::string const&, NSObject
   objcproto17OS_dispatch_queue* const&, void ( block_pointer)()) */

MTLCompilerServiceTimer * __thiscall
MTLCompilerServiceTimer::MTLCompilerServiceTimer
          (MTLCompilerServiceTimer *this,uint param_1,bool param_2,string *param_3,
          NSObject **param_4,_func_void *param_5)

{
  int iVar1;
  dispatch_source_t source;
  dispatch_time_t start;
  uint extraout_w1;
  undefined1 uVar2;
  string *queue;
  _func_void *p_Var3;
  
  *(undefined8 *)this = 0;
  *(uint *)(this + 8) = param_1;
  this[0xc] = (MTLCompilerServiceTimer)0x0;
  if (param_1 != 0) {
    queue = (string *)*param_4;
    uVar2 = 0;
    p_Var3 = param_5;
    source = _dispatch_source_create
                       ((dispatch_source_type_t)PTR___dispatch_source_type_timer_100008378,0,0,
                        (dispatch_queue_t)queue);
    *(dispatch_source_t *)this = source;
    if (source == (dispatch_source_t)0x0) {
      iVar1 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
      if (iVar1 != 0) {
        MTLCompilerServiceTimer
                  ((MTLCompilerServiceTimer *)param_3,extraout_w1,(bool)uVar2,queue,param_4,p_Var3);
      }
                    /* WARNING: Subroutine does not return */
      _abort();
    }
    start = _dispatch_time(0,(ulong)*(uint *)(this + 8) * 1000000000);
    _dispatch_source_set_timer(source,start,0xffffffffffffffff,0);
    _dispatch_source_set_event_handler(*(undefined8 *)this,param_5);
    _dispatch_activate(*(undefined8 *)this);
    this[0xc] = (MTLCompilerServiceTimer)0x1;
    if (!param_2) {
      _dispatch_suspend(*(dispatch_object_t *)this);
      this[0xc] = (MTLCompilerServiceTimer)0x0;
    }
  }
  return this;
}



// ===== ~MTLCompilerServiceTimer @ 0x100000d34 =====

/* MTLCompilerServiceTimer::~MTLCompilerServiceTimer() */

MTLCompilerServiceTimer * __thiscall
MTLCompilerServiceTimer::~MTLCompilerServiceTimer(MTLCompilerServiceTimer *this)

{
  dispatch_object_t object;
  
  object = *(dispatch_object_t *)this;
  if (object._os_obj != (_os_object_s *)0x0) {
    if (this[0xc] == (MTLCompilerServiceTimer)0x1) {
      _dispatch_source_cancel((dispatch_source_t)object._os_obj);
      object = *(dispatch_object_t *)this;
    }
    _dispatch_release(object);
    *(undefined8 *)this = 0;
  }
  return this;
}



// ===== ~MTLCompilerServiceTimer @ 0x100000d7c =====

/* MTLCompilerServiceTimer::~MTLCompilerServiceTimer() */

MTLCompilerServiceTimer * __thiscall
MTLCompilerServiceTimer::~MTLCompilerServiceTimer(MTLCompilerServiceTimer *this)

{
  dispatch_object_t object;
  
  object = *(dispatch_object_t *)this;
  if (object._os_obj != (_os_object_s *)0x0) {
    if (this[0xc] == (MTLCompilerServiceTimer)0x1) {
      _dispatch_source_cancel((dispatch_source_t)object._os_obj);
      object = *(dispatch_object_t *)this;
    }
    _dispatch_release(object);
    *(undefined8 *)this = 0;
  }
  return this;
}



// ===== start @ 0x100000d80 =====

/* MTLCompilerServiceTimer::start() */

void __thiscall MTLCompilerServiceTimer::start(MTLCompilerServiceTimer *this)

{
  dispatch_time_t start;
  dispatch_source_t source;
  
  source = *(dispatch_source_t *)this;
  start = _dispatch_time(0,(ulong)*(uint *)(this + 8) * 1000000000);
  _dispatch_source_set_timer(source,start,0xffffffffffffffff,0);
  if (((byte)this[0xc] & 1) == 0) {
    _dispatch_resume(*(dispatch_object_t *)this);
    this[0xc] = (MTLCompilerServiceTimer)0x1;
  }
  return;
}



// ===== stop @ 0x100000de8 =====

/* MTLCompilerServiceTimer::stop() */

void __thiscall MTLCompilerServiceTimer::stop(MTLCompilerServiceTimer *this)

{
  if (this[0xc] == (MTLCompilerServiceTimer)0x1) {
    _dispatch_suspend(*(dispatch_object_t *)this);
    this[0xc] = (MTLCompilerServiceTimer)0x0;
  }
  return;
}



// ===== TimeoutTypeToString @ 0x100000e24 =====

/* MTLCompilerServiceTimer::TimeoutTypeToString(MTLCompilerServiceTimer::MTLCompilerServiceTimerTimeoutType)
    */

void __thiscall MTLCompilerServiceTimer::TimeoutTypeToString(undefined8 param_1,uint param_2)

{
  if (param_2 < 3) {
    __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
              (param_1,(&PTR_s_Default_100008420)[param_2]);
    return;
  }
  __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
            (param_1,"Unknown");
  return;
}



// ===== __MTLIsInternalBuild @ 0x100000fb4 =====

void __MTLIsInternalBuild(void)

{
  _os_variant_has_internal_diagnostics("com.apple.Metal");
  return;
}



// ===== _compileRequestMain @ 0x100000fc0 =====

undefined8 _compileRequestMain(undefined4 *param_1)

{
  long lVar1;
  undefined8 uVar2;
  code *pcVar3;
  undefined *local_48;
  undefined8 local_40;
  code *local_38;
  undefined *puStack_30;
  undefined4 *local_28;
  
  local_48 = PTR___NSConcreteStackBlock_100008368;
  local_40 = 0xc0000000;
  local_38 = ___compileRequestMain_block_invoke;
  puStack_30 = &___block_descriptor_40_e20_v36__0I8r_v12Q20r_28l;
  *(undefined ***)(param_1 + 0xc) = &local_48;
  local_28 = param_1;
  lVar1 = MTLConnectionCtx::getDispatch(*(MTLConnectionCtx **)(param_1 + 0xe));
  pcVar3 = *(code **)(lVar1 + 0x18);
  uVar2 = MTLConnectionCtx::getService(*(MTLConnectionCtx **)(param_1 + 0xe));
  (*pcVar3)(uVar2,*param_1,param_1[1],*(undefined8 *)(param_1 + 6),*(undefined8 *)(param_1 + 2),
            *(undefined8 *)(param_1 + 0xc));
  return 0;
}



// ===== ___compileRequestMain_block_invoke @ 0x100001060 =====

void ___compileRequestMain_block_invoke
               (long param_1,uint param_2,void *param_3,ulong param_4,char *param_5)

{
  MTLCompilerService::sendReply
            ((NSObject **)(*(long *)(param_1 + 0x20) + 0x28),
             (NSObject **)(*(long *)(param_1 + 0x20) + 0x20),param_2,param_3,param_4,param_5);
  return;
}



// ===== sendReply @ 0x100001080 =====

/* MTLCompilerService::sendReply(NSObject objcproto13OS_xpc_object* const&, NSObject
   objcproto13OS_xpc_object* const&, unsigned int, void const*, unsigned long, char const*) */

void MTLCompilerService::sendReply
               (NSObject **param_1,NSObject **param_2,uint param_3,void *param_4,ulong param_5,
               char *param_6)

{
  code *pcVar1;
  undefined8 uVar2;
  ulong unaff_x30;
  
  if (*param_1 == (NSObject *)0x0) {
    return;
  }
  if (param_3 == 0) {
    uVar2 = _xpc_data_create(param_4,param_5);
    _xpc_dictionary_set_uint64(*param_1,"error",0);
    _xpc_dictionary_set_value(*param_1,"reply",uVar2);
    _xpc_release(uVar2);
  }
  else {
    _xpc_dictionary_set_uint64(*param_1,"error",param_3);
    if (param_6 != (char *)0x0) {
      _xpc_dictionary_set_string(*param_1,"errorMessage",param_6);
    }
  }
  uVar2 = _xpc_dictionary_get_remote_connection(*param_2);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100001150);
    (*pcVar1)();
  }
  _xpc_connection_send_message(uVar2,*param_1);
  return;
}



// ===== getInstance @ 0x100001154 =====

/* MTLCompilerService::getInstance() */

undefined1 * MTLCompilerService::getInstance(void)

{
  int iVar1;
  
  if (((getInstance()::instance & 1) == 0) &&
     (iVar1 = ___cxa_guard_acquire(&getInstance()::instance), iVar1 != 0)) {
    MTLCompilerService((MTLCompilerService *)&getInstance()::instance);
    ___cxa_atexit(~MTLCompilerService,&getInstance()::instance,0x100000000);
    ___cxa_guard_release(&getInstance()::instance);
  }
  return &getInstance()::instance;
}



// ===== MTLCompilerService @ 0x1000011f0 =====

/* MTLCompilerService::MTLCompilerService() */

void __thiscall MTLCompilerService::MTLCompilerService(MTLCompilerService *this)

{
  MTLCompilerService(this);
  return;
}



// ===== ~MTLCompilerService @ 0x1000011f4 =====

/* MTLCompilerService::~MTLCompilerService() */

void __thiscall MTLCompilerService::~MTLCompilerService(MTLCompilerService *this)

{
  ~MTLCompilerService(this);
  return;
}



// ===== isProbGuardMallocEnabled @ 0x1000011f8 =====

/* MTLCompilerService::isProbGuardMallocEnabled() */

undefined1 __thiscall MTLCompilerService::isProbGuardMallocEnabled(MTLCompilerService *this)

{
  if (isProbGuardMallocEnabled()::onceToken != -1) {
    messageHandler((NSObject *)this);
  }
  return isProbGuardMallocEnabled()::result;
}



// ===== FUN_100001218 @ 0x100001218 =====

undefined1 FUN_100001218(NSObject *param_1)

{
  MTLCompilerService::messageHandler(param_1);
  return MTLCompilerService::isProbGuardMallocEnabled()::result;
}



// ===== ____ZN18MTLCompilerService24isProbGuardMallocEnabledEv_block_invoke @ 0x100001230 =====

void ____ZN18MTLCompilerService24isProbGuardMallocEnabledEv_block_invoke(void)

{
  undefined *puVar1;
  undefined *puVar2;
  int iVar3;
  char *pcVar4;
  long lVar5;
  
  puVar2 = PTR__malloc_zones_1000083d8;
  puVar1 = PTR__malloc_num_zones_1000083d0;
  if (0 < *(int *)PTR__malloc_num_zones_1000083d0) {
    lVar5 = 0;
    do {
      pcVar4 = (char *)_malloc_get_zone_name(*(undefined8 *)(*(long *)puVar2 + lVar5 * 8));
      iVar3 = _strncmp(pcVar4,"ProbGuardMallocZone",0x14);
      if (iVar3 == 0) {
        MTLCompilerService::isProbGuardMallocEnabled()::result = 1;
        return;
      }
      lVar5 = lVar5 + 1;
    } while (lVar5 < *(int *)puVar1);
  }
  return;
}



// ===== spinWait @ 0x1000012b8 =====

/* MTLCompilerService::spinWait(unsigned int) */

void MTLCompilerService::spinWait(uint param_1)

{
  long lVar1;
  long lVar2;
  
  lVar1 = std::chrono::steady_clock::now();
  while (lVar2 = std::chrono::steady_clock::now(), lVar2 < (long)(lVar1 + (ulong)param_1 * 1000000))
  {
    _sched_yield();
  }
  return;
}



// ===== MTLCompilerService @ 0x100001300 =====

/* MTLCompilerService::MTLCompilerService() */

MTLCompilerService * __thiscall MTLCompilerService::MTLCompilerService(MTLCompilerService *this)

{
  long lVar1;
  dispatch_queue_t pdVar2;
  
  lVar1 = __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
                    (this,"");
  *(undefined8 *)(lVar1 + 0x18) = 0x32aaaba7;
  *(undefined8 *)(lVar1 + 0x60) = 0;
  *(undefined8 *)(lVar1 + 0x28) = 0;
  *(undefined8 *)(lVar1 + 0x20) = 0;
  *(undefined8 *)(lVar1 + 0x38) = 0;
  *(undefined8 *)(lVar1 + 0x30) = 0;
  *(undefined8 *)(lVar1 + 0x48) = 0;
  *(undefined8 *)(lVar1 + 0x40) = 0;
  *(undefined8 *)(lVar1 + 0x58) = 0;
  *(undefined8 *)(lVar1 + 0x50) = 0;
  pdVar2 = _dispatch_queue_create((char *)0x0,(dispatch_queue_attr_t)0x0);
  *(dispatch_queue_t *)(lVar1 + 0x68) = pdVar2;
  _bzero((void *)(lVar1 + 0x70),0x428);
  *(undefined4 *)(lVar1 + 0x498) = 0x3f800000;
  *(undefined1 *)(lVar1 + 0x4a0) = 0;
  *(undefined4 *)(lVar1 + 0x4a4) = 0;
  *(undefined8 *)(lVar1 + 0x520) = 0;
  *(undefined8 *)(lVar1 + 0x518) = 0;
  _pthread_mutex_init((pthread_mutex_t *)(lVar1 + 0x4a8),(pthread_mutexattr_t *)0x0);
  _pthread_cond_init((pthread_cond_t *)(this + 0x4e8),(pthread_condattr_t *)0x0);
  return this;
}



// ===== ~MTLCompilerService @ 0x100001418 =====

/* MTLCompilerService::~MTLCompilerService() */

MTLCompilerService * __thiscall MTLCompilerService::~MTLCompilerService(MTLCompilerService *this)

{
  long lVar1;
  
  if ((*(dispatch_object_t *)(this + 0x68))._os_obj != (_os_object_s *)0x0) {
    _dispatch_release(*(dispatch_object_t *)(this + 0x68));
    *(undefined8 *)(this + 0x68) = 0;
  }
  _pthread_cond_destroy((pthread_cond_t *)(this + 0x4e8));
  _pthread_mutex_destroy((pthread_mutex_t *)(this + 0x4a8));
  std::
  __hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
  ::~__hash_table((__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
                   *)(this + 0x478));
  lVar1 = 0x470;
  do {
    if (*(__shared_weak_count **)(this + lVar1) != (__shared_weak_count *)0x0) {
      std::__shared_weak_count::__release_shared_abi_nqe210106_
                (*(__shared_weak_count **)(this + lVar1));
    }
    lVar1 = lVar1 + -0x10;
  } while (lVar1 != 0x70);
  std::unique_ptr<MTLCompilerServiceTimer,std::default_delete<MTLCompilerServiceTimer>>::
  reset_abi_nqe210106_
            ((unique_ptr<MTLCompilerServiceTimer,std::default_delete<MTLCompilerServiceTimer>> *)
             (this + 0x60),(MTLCompilerServiceTimer *)0x0);
  std::unique_ptr<MTLCompilerServiceTimer,std::default_delete<MTLCompilerServiceTimer>>::
  reset_abi_nqe210106_
            ((unique_ptr<MTLCompilerServiceTimer,std::default_delete<MTLCompilerServiceTimer>> *)
             (this + 0x58),(MTLCompilerServiceTimer *)0x0);
  std::mutex::~mutex((mutex *)(this + 0x18));
  if ((char)this[0x17] < '\0') {
    operator_delete(*(void **)this);
  }
  return this;
}



// ===== initializeSandbox @ 0x1000014b4 =====

/* MTLCompilerService::initializeSandbox() */

bool MTLCompilerService::initializeSandbox(void)

{
  bool bVar1;
  int iVar2;
  char *pcVar3;
  size_t sVar4;
  int *piVar5;
  void *pvVar6;
  undefined8 local_458;
  char *local_450;
  void *pvStack_448;
  undefined8 local_440;
  char acStack_438 [1024];
  long local_38;
  
  local_38 = *(long *)PTR____stack_chk_guard_100008370;
  pcVar3 = _getenv("TMPDIR");
  if (pcVar3 != (char *)0x0) {
    _unsetenv("TMPDIR");
  }
  _bzero(acStack_438,0x400);
  iVar2 = __set_user_dir_suffix("com.apple.MTLCompilerService");
  if (((iVar2 == 0) || (sVar4 = _confstr(0x10001,acStack_438,0x400), sVar4 == 0)) ||
     ((iVar2 = _mkdir(acStack_438,0x1c0), iVar2 != 0 && (piVar5 = ___error(), *piVar5 != 0x11)))) {
    iVar2 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
    if (iVar2 != 0) {
      initializeSandbox();
    }
  }
  else {
    pvVar6 = (void *)_realpath_DARWIN_EXTSN(acStack_438,0);
    if (pvVar6 != (void *)0x0) {
      local_450 = "_TMPDIR";
      local_440 = 0;
      local_458 = 0;
      pvStack_448 = pvVar6;
      iVar2 = _sandbox_init_with_parameters("com.apple.MTLCompilerService",1,&local_450,&local_458);
      bVar1 = iVar2 == 0;
      if (iVar2 == 0) {
        _free(pvVar6);
      }
      else {
        iVar2 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
        if (iVar2 != 0) {
          initializeSandbox();
        }
      }
      goto LAB_1000015cc;
    }
    iVar2 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
    if (iVar2 != 0) {
      initializeSandbox();
    }
  }
  bVar1 = false;
LAB_1000015cc:
  if (*(long *)PTR____stack_chk_guard_100008370 == local_38) {
    return bVar1;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ===== createIdleTimer @ 0x100001630 =====

/* MTLCompilerService::createIdleTimer(NSObject objcproto17OS_dispatch_queue* const&) */

void __thiscall MTLCompilerService::createIdleTimer(MTLCompilerService *this,NSObject **param_1)

{
  MTLCompilerService *local_30;
  NSObject **ppNStack_28;
  undefined1 **local_20;
  undefined1 *local_18;
  
  local_18 = (undefined1 *)&local_30;
  if (*(ulong *)(this + 0x518) != 0xffffffffffffffff) {
    local_20 = &local_18;
    local_30 = this;
    ppNStack_28 = param_1;
    std::__call_once((ulong *)(this + 0x518),&local_20,
                     std::
                     __call_once_proxy_abi_nqe210106_<std::tuple<MTLCompilerService::createIdleTimer(NSObject_objcproto17OS_dispatch_queue*const&)::__0&&>>
                    );
  }
  return;
}



// ===== createHangTimer @ 0x10000168c =====

/* MTLCompilerService::createHangTimer(NSObject objcproto13OS_xpc_object* const&, NSObject
   objcproto17OS_dispatch_queue* const&) */

void MTLCompilerService::createHangTimer(NSObject **param_1,NSObject **param_2)

{
  NSObject **local_30;
  NSObject **ppNStack_28;
  undefined1 **local_20;
  undefined1 *local_18;
  
  local_18 = (undefined1 *)&local_30;
  if (param_1[0xa4] != (NSObject *)0xffffffffffffffff) {
    local_20 = &local_18;
    local_30 = param_2;
    ppNStack_28 = param_1;
    std::__call_once((ulong *)(param_1 + 0xa4),&local_20,
                     std::
                     __call_once_proxy_abi_nqe210106_<std::tuple<MTLCompilerService::createHangTimer(NSObject_objcproto13OS_xpc_object*const&,NSObject_objcproto17OS_dispatch_queue*const&)::__0&&>>
                    );
  }
  return;
}



// ===== waitForAllActiveContextsToComplete @ 0x1000016e8 =====

/* MTLCompilerService::waitForAllActiveContextsToComplete(std::string const&) */

void __thiscall
MTLCompilerService::waitForAllActiveContextsToComplete(MTLCompilerService *this,string *param_1)

{
  int iVar1;
  long lVar2;
  string *psVar3;
  undefined4 local_50;
  string *local_4c;
  undefined2 local_44;
  string *local_42;
  long local_38;
  
  local_38 = *(long *)PTR____stack_chk_guard_100008370;
  _pthread_mutex_lock((pthread_mutex_t *)(this + 0x4a8));
  psVar3 = *(string **)(this + 0x70);
  if (0 < (long)psVar3) {
    iVar1 = _os_log_type_enabled(PTR___os_log_default_100008380,0);
    if (iVar1 == 0) goto LAB_1000017a0;
    local_42 = *(string **)param_1;
    if (-1 < (char)param_1[0x17]) {
      local_42 = param_1;
    }
    local_50 = 0x8000202;
    local_44 = 0x820;
    local_4c = psVar3;
    __os_log_impl(0x100000000,PTR___os_log_default_100008380,0,
                  "MTLCompilerService: Waiting for %lld active compilations to complete. Reason: %s"
                  ,&local_50,0x16);
    lVar2 = *(long *)(this + 0x70);
    while (0 < lVar2) {
LAB_1000017a0:
      _pthread_cond_wait((pthread_cond_t *)(this + 0x4e8),(pthread_mutex_t *)(this + 0x4a8));
      lVar2 = *(long *)(this + 0x70);
    }
    iVar1 = _os_log_type_enabled(PTR___os_log_default_100008380,0);
    if (iVar1 != 0) {
      local_4c = *(string **)param_1;
      if (-1 < (char)param_1[0x17]) {
        local_4c = param_1;
      }
      local_50 = 0x8200102;
      __os_log_impl(0x100000000,PTR___os_log_default_100008380,0,
                    "MTLCompilerService: All active compilations have completed. Reason: %s",
                    &local_50,0xc);
    }
  }
  iVar1 = _pthread_mutex_unlock((pthread_mutex_t *)(this + 0x4a8));
  if (*(long *)PTR____stack_chk_guard_100008370 != local_38) {
                    /* WARNING: Subroutine does not return */
    ___stack_chk_fail(iVar1);
  }
  return;
}



// ===== errorHandler @ 0x10000184c =====

/* WARNING: Removing unreachable block (ram,0x000100001bec) */
/* MTLCompilerService::errorHandler(NSObject objcproto13OS_xpc_object*) */

void __thiscall MTLCompilerService::errorHandler(MTLCompilerService *this,NSObject *param_1)

{
  undefined8 *****pppppuVar1;
  int iVar2;
  void *pvVar3;
  undefined8 *puVar4;
  void *local_98 [2];
  char local_81;
  void *local_80;
  undefined8 uStack_78;
  long local_70;
  void *local_60;
  undefined8 uStack_58;
  long local_50;
  undefined8 ****local_40;
  undefined8 uStack_38;
  long local_30;
  
  if ((char)this[0x17] < '\0') {
    if (*(ulong *)(this + 8) != 0) {
      std::string::__init_copy_ctor_external
                ((string *)&local_40,*(char **)this,*(ulong *)(this + 8));
      goto LAB_1000018b0;
    }
  }
  else if (this[0x17] != (MTLCompilerService)0x0) {
    uStack_38 = *(undefined8 *)(this + 8);
    local_40 = *(undefined8 *****)this;
    local_30 = *(long *)(this + 0x10);
    goto LAB_1000018b0;
  }
  __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
            (&local_40,"(unknown client)");
LAB_1000018b0:
  if (param_1 == (NSObject *)PTR___xpc_error_connection_invalid_100008390) {
    iVar2 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
    if (iVar2 != 0) {
      errorHandler((NSObject *)&local_40);
    }
    __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
              (local_98,"XPC_ERROR_CONNECTION_INVALID - Connection to host app \'");
    pppppuVar1 = (undefined8 *****)local_40;
    if (-1 < local_30) {
      pppppuVar1 = &local_40;
    }
    puVar4 = (undefined8 *)std::string::append((char *)local_98,(ulong)pppppuVar1);
    uStack_78 = puVar4[1];
    local_80 = (void *)*puVar4;
    local_70 = puVar4[2];
    puVar4[1] = 0;
    puVar4[2] = 0;
    *puVar4 = 0;
    puVar4 = (undefined8 *)std::string::append((char *)&local_80);
    uStack_58 = puVar4[1];
    local_60 = (void *)*puVar4;
    local_50 = puVar4[2];
    puVar4[1] = 0;
    puVar4[2] = 0;
    *puVar4 = 0;
    if (local_70 < 0) {
      operator_delete(local_80);
    }
    if (local_81 < '\0') {
      operator_delete(local_98[0]);
    }
    waitForAllActiveContextsToComplete(this,(string *)&local_60);
  }
  else if (param_1 == (NSObject *)PTR___xpc_error_connection_interrupted_100008388) {
    iVar2 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
    if (iVar2 != 0) {
      errorHandler((NSObject *)&local_40);
    }
    __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
              (local_98,"XPC_ERROR_CONNECTION_INTERRUPTED - Host app \'");
    pppppuVar1 = (undefined8 *****)local_40;
    if (-1 < local_30) {
      pppppuVar1 = &local_40;
    }
    puVar4 = (undefined8 *)std::string::append((char *)local_98,(ulong)pppppuVar1);
    uStack_78 = puVar4[1];
    local_80 = (void *)*puVar4;
    local_70 = puVar4[2];
    puVar4[1] = 0;
    puVar4[2] = 0;
    *puVar4 = 0;
    puVar4 = (undefined8 *)std::string::append((char *)&local_80);
    uStack_58 = puVar4[1];
    local_60 = (void *)*puVar4;
    local_50 = puVar4[2];
    puVar4[1] = 0;
    puVar4[2] = 0;
    *puVar4 = 0;
    if (local_70 < 0) {
      operator_delete(local_80);
    }
    if (local_81 < '\0') {
      operator_delete(local_98[0]);
    }
    waitForAllActiveContextsToComplete(this,(string *)&local_60);
  }
  else if (param_1 == (NSObject *)PTR___xpc_error_termination_imminent_100008398) {
    iVar2 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
    if (iVar2 != 0) {
      errorHandler((NSObject *)&local_40);
    }
    __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
              (local_98,"XPC_ERROR_TERMINATION_IMMINENT - Compiler service for client \'");
    pppppuVar1 = (undefined8 *****)local_40;
    if (-1 < local_30) {
      pppppuVar1 = &local_40;
    }
    puVar4 = (undefined8 *)std::string::append((char *)local_98,(ulong)pppppuVar1);
    uStack_78 = puVar4[1];
    local_80 = (void *)*puVar4;
    local_70 = puVar4[2];
    puVar4[1] = 0;
    puVar4[2] = 0;
    *puVar4 = 0;
    puVar4 = (undefined8 *)std::string::append((char *)&local_80);
    uStack_58 = puVar4[1];
    local_60 = (void *)*puVar4;
    local_50 = puVar4[2];
    puVar4[1] = 0;
    puVar4[2] = 0;
    *puVar4 = 0;
    if (local_70 < 0) {
      operator_delete(local_80);
    }
    if (local_81 < '\0') {
      operator_delete(local_98[0]);
    }
    waitForAllActiveContextsToComplete(this,(string *)&local_60);
  }
  else {
    pvVar3 = (void *)_xpc_copy_description(param_1);
    iVar2 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
    if (iVar2 != 0) {
      errorHandler((NSObject *)&local_40);
    }
    if (pvVar3 != (void *)0x0) {
      _free(pvVar3);
    }
    __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
              (local_98,"Unknown XPC error from client \'");
    pppppuVar1 = (undefined8 *****)local_40;
    if (-1 < local_30) {
      pppppuVar1 = &local_40;
    }
    puVar4 = (undefined8 *)std::string::append((char *)local_98,(ulong)pppppuVar1);
    uStack_78 = puVar4[1];
    local_80 = (void *)*puVar4;
    local_70 = puVar4[2];
    puVar4[1] = 0;
    puVar4[2] = 0;
    *puVar4 = 0;
    puVar4 = (undefined8 *)std::string::append((char *)&local_80);
    uStack_58 = puVar4[1];
    local_60 = (void *)*puVar4;
    local_50 = puVar4[2];
    puVar4[1] = 0;
    puVar4[2] = 0;
    *puVar4 = 0;
    if (local_70 < 0) {
      operator_delete(local_80);
    }
    if (local_81 < '\0') {
      operator_delete(local_98[0]);
    }
    waitForAllActiveContextsToComplete(this,(string *)&local_60);
  }
  if (local_50 < 0) {
    operator_delete(local_60);
  }
  return;
}



// ===== eventHandler @ 0x100001cd0 =====

/* MTLCompilerService::eventHandler(NSObject objcproto13OS_xpc_object*) */

void __thiscall MTLCompilerService::eventHandler(MTLCompilerService *this,NSObject *param_1)

{
  undefined *local_48;
  undefined8 local_40;
  code *local_38;
  undefined *puStack_30;
  MTLCompilerService *local_28;
  
  if (this[0x4a0] == (MTLCompilerService)0x1) {
    _xpc_connection_set_target_queue(param_1,*(undefined8 *)(this + 0x68));
  }
  local_48 = PTR___NSConcreteStackBlock_100008368;
  local_40 = 0xc0000000;
  local_38 = 
  ____ZN18MTLCompilerService12eventHandlerEPU24objcproto13OS_xpc_object8NSObject_block_invoke;
  puStack_30 = &___block_descriptor_40_e33_v16__0__NSObject<OS_xpc_object>_8l;
  local_28 = this;
  _xpc_connection_set_event_handler(param_1,&local_48);
  _xpc_connection_resume(param_1);
  return;
}



// ===== ____ZN18MTLCompilerService12eventHandlerEPU24objcproto13OS_xpc_object8NSObject_block_invoke @ 0x100001d70 =====

void ____ZN18MTLCompilerService12eventHandlerEPU24objcproto13OS_xpc_object8NSObject_block_invoke
               (long param_1,NSObject *param_2)

{
  code *pcVar1;
  int iVar2;
  undefined *puVar3;
  MTLCompilerService *this;
  ulong unaff_x30;
  
  this = *(MTLCompilerService **)(param_1 + 0x20);
  puVar3 = (undefined *)_xpc_get_type(param_2);
  if (puVar3 == PTR___xpc_type_error_1000083b8) {
    if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
      pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100001e00);
      (*pcVar1)();
    }
    MTLCompilerService::errorHandler(this,param_2);
    return;
  }
  if (puVar3 != PTR___xpc_type_dictionary_1000083b0) {
    iVar2 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
    if (iVar2 != 0) {
      ____ZN18MTLCompilerService12eventHandlerEPU24objcproto13OS_xpc_object8NSObject_block_invoke_cold_1
                (puVar3);
    }
    return;
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100001e28);
    (*pcVar1)();
  }
  MTLCompilerService::messageHandler(this,param_2);
  return;
}



// ===== messageHandler @ 0x100001e38 =====

/* WARNING: Heritage AFTER dead removal. Example location: x0 : 0x000100002130 */
/* WARNING: Restarted to delay deadcode elimination for space: register */
/* MTLCompilerService::messageHandler(NSObject objcproto13OS_xpc_object*) */

void __thiscall MTLCompilerService::messageHandler(MTLCompilerService *this,NSObject *param_1)

{
  code *pcVar1;
  ulonglong uVar2;
  NSObject *pNVar3;
  NSObject *pNVar4;
  undefined8 uVar5;
  ulonglong uVar6;
  long lVar7;
  MTLSandboxExtensionContainer *this_00;
  MTLConnectionCtx *this_01;
  long lVar8;
  undefined8 uVar9;
  undefined8 uVar10;
  undefined *puVar11;
  __shared_weak_count *this_02;
  __shared_weak_count *this_03;
  __shared_weak_count *p_Var12;
  int iVar13;
  int iVar14;
  ulong unaff_x30;
  __shared_weak_count *local_b0;
  __shared_weak_count *p_Stack_a8;
  undefined *local_a0;
  undefined8 local_98;
  code *local_90;
  undefined *puStack_88;
  NSObject *local_80;
  MTLCompilerService *pMStack_78;
  NSObject *local_70;
  NSObject *local_68;
  
  local_68 = param_1;
  uVar2 = _xpc_dictionary_get_uint64(param_1,"connectionId");
  pNVar3 = (NSObject *)_xpc_dictionary_create_reply(param_1);
  local_70 = pNVar3;
  pNVar4 = (NSObject *)_xpc_dictionary_get_uint64(param_1,"requestType");
  iVar13 = (int)pNVar4;
  if (iVar13 != 9) {
    pNVar4 = (NSObject *)_xpc_dictionary_get_value(param_1,"sandboxTokens");
    uVar6 = _xpc_dictionary_get_uint64(param_1,"llvmVersion");
    lVar7 = _xpc_dictionary_get_string(param_1,"pluginPath");
    this_00 = (MTLSandboxExtensionContainer *)
              MTLSandboxExtensionContainer::MTLCompilerSandboxExtensions();
    local_a0 = PTR___NSConcreteStackBlock_100008368;
    local_98 = 0xc2000000;
    local_90 = 
    ____ZN18MTLCompilerService14messageHandlerEPU24objcproto13OS_xpc_object8NSObject_block_invoke;
    puStack_88 = &___block_descriptor_48_e8_32o_e5_v8__0l;
    local_80 = param_1;
    pMStack_78 = this;
    if (messageHandler(NSObject*)::onceToken != -1) {
      _dispatch_once(&messageHandler(NSObject*)::onceToken,&local_a0);
    }
    createIdleTimer(this,(NSObject **)(this + 0x68));
    createHangTimer((NSObject **)this,&local_68);
    this_01 = (MTLConnectionCtx *)getConnectionCtxInstance(this,uVar6,uVar2);
    if (lVar7 == 0) {
      iVar14 = -1;
    }
    else {
      lVar8 = _xpc_dictionary_get_value(local_68,"targetData");
      if (lVar8 == 0) {
        uVar9 = 0;
        uVar5 = 0;
      }
      else {
        uVar9 = _xpc_data_get_bytes_ptr(lVar8);
        uVar5 = _xpc_data_get_length(lVar8);
      }
      _pthread_mutex_lock((pthread_mutex_t *)(this + 0x4a8));
      lVar8 = MTLConnectionCtx::getDispatch(this_01);
      pcVar1 = *(code **)(lVar8 + 0x20);
      uVar10 = MTLConnectionCtx::getService(this_01);
      (*pcVar1)(uVar10,lVar7,uVar9,uVar5);
      _pthread_mutex_unlock((pthread_mutex_t *)(this + 0x4a8));
      iVar14 = (int)uVar10;
      if ((int)uVar10 == -1) {
        local_b0 = (__shared_weak_count *)0x0;
        _asprintf_l(&local_b0,0,"- Could not load compiler plugin at %s");
        sendReply(&local_70,&local_68,2,(void *)0x0,0,(char *)local_b0);
        _xpc_release(pNVar3);
        _free(local_b0);
        return;
      }
    }
    uVar5 = _xpc_dictionary_get_value(local_68,"data");
    puVar11 = (undefined *)_xpc_get_type();
    if (puVar11 == PTR___xpc_type_data_1000083a8) {
      lVar7 = _xpc_data_get_bytes_ptr(uVar5);
      uVar5 = _xpc_data_get_length(uVar5);
    }
    else {
      lVar7 = 0;
      uVar5 = 0;
    }
    if (iVar13 == 0x10) {
      uVar9 = _xpc_dictionary_get_value(local_68,"machOFD");
      puVar11 = (undefined *)_xpc_get_type();
      if (puVar11 == PTR___xpc_type_fd_1000083c0) {
        _xpc_fd_dup(uVar9);
        *(long *)(lVar7 + 0x18) = (long)(int)puVar11;
        *(undefined1 *)(lVar7 + 0x81) = 0;
      }
    }
    lVar8 = _xpc_dictionary_get_uint64(local_68,"setRelaxedMath");
    this_02 = operator_new(lVar8,0x1081c00db2a50d6);
    *(undefined8 *)(this_02 + 8) = 0;
    *(undefined8 *)(this_02 + 0x10) = 0;
    p_Var12 = this_02 + 0x18;
    *(int *)p_Var12 = iVar14;
    *(undefined ***)this_02 = &PTR____shared_ptr_emplace_100008548;
    *(int *)(this_02 + 0x1c) = iVar13;
    *(long *)(this_02 + 0x30) = lVar7;
    *(NSObject **)(this_02 + 0x38) = local_68;
    *(undefined8 *)(this_02 + 0x20) = uVar5;
    *(ulonglong *)(this_02 + 0x28) = uVar2;
    *(NSObject **)(this_02 + 0x40) = pNVar3;
    *(undefined8 *)(this_02 + 0x48) = 0;
    *(MTLConnectionCtx **)(this_02 + 0x50) = this_01;
    local_b0 = p_Var12;
    p_Stack_a8 = this_02;
    _pthread_mutex_lock((pthread_mutex_t *)(this + 0x4a8));
    lVar7 = *(long *)(this_02 + 0x28);
    *(long *)(this_02 + 8) = *(long *)(this_02 + 8) + 1;
    this_03 = *(__shared_weak_count **)(this + lVar7 * 0x10 + 0x80);
    *(__shared_weak_count **)(this + lVar7 * 0x10 + 0x78) = p_Var12;
    *(__shared_weak_count **)(this + lVar7 * 0x10 + 0x80) = this_02;
    if (this_03 != (__shared_weak_count *)0x0) {
      std::__shared_weak_count::__release_shared_abi_nqe210106_(this_03);
    }
    MTLSandboxExtensionContainer::setSandbox(this_00,pNVar4);
    beginCompilation(this,lVar8 != 0);
    _pthread_mutex_unlock((pthread_mutex_t *)(this + 0x4a8));
    _compileRequestMain(p_Var12);
    _pthread_mutex_lock((pthread_mutex_t *)(this + 0x4a8));
    removeContextFromArray(this,(shared_ptr *)&local_b0);
    endCompilation(this,lVar8 != 0);
    MTLSandboxExtensionContainer::resetSandbox(this_00,pNVar4);
    _pthread_mutex_unlock((pthread_mutex_t *)(this + 0x4a8));
    std::__shared_weak_count::__release_shared_abi_nqe210106_(this_02);
    return;
  }
  if (isProbGuardMallocEnabled()::onceToken != -1) {
    messageHandler(pNVar4);
  }
  if (isProbGuardMallocEnabled()::result == '\x01') {
    _xpc_dictionary_set_bool(pNVar3,"ProbGuardMalloc",1);
  }
  uVar5 = _xpc_dictionary_get_remote_connection(param_1);
  _xpc_connection_send_message(uVar5,pNVar3);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) == 0) {
    _xpc_release(pNVar3);
    return;
  }
                    /* WARNING: Does not return */
  pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100001f1c);
  (*pcVar1)();
}



// ===== ____ZN18MTLCompilerService14messageHandlerEPU24objcproto13OS_xpc_object8NSObject_block_invoke @ 0x1000022bc =====

void ____ZN18MTLCompilerService14messageHandlerEPU24objcproto13OS_xpc_object8NSObject_block_invoke
               (long param_1)

{
  char *pcVar1;
  undefined8 *puVar2;
  char *pcVar3;
  undefined8 local_38;
  undefined8 uStack_30;
  undefined8 local_28;
  
  puVar2 = *(undefined8 **)(param_1 + 0x28);
  pcVar3 = (char *)_xpc_dictionary_get_string(*(undefined8 *)(param_1 + 0x20),"client_name");
  pcVar1 = "(unknown client)";
  if (pcVar3 != (char *)0x0) {
    pcVar1 = pcVar3;
  }
  __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
            (&local_38,pcVar1);
  if (*(char *)((long)puVar2 + 0x17) < '\0') {
    operator_delete((void *)*puVar2);
  }
  puVar2[2] = local_28;
  puVar2[1] = uStack_30;
  *puVar2 = local_38;
  return;
}



// ===== getConnectionCtxInstance @ 0x100002344 =====

/* WARNING: Heritage AFTER dead removal. Example location: x0 : 0x0001000023c8 */
/* WARNING: Restarted to delay deadcode elimination for space: register */
/* MTLCompilerService::getConnectionCtxInstance(unsigned long long, unsigned long long) */

long __thiscall
MTLCompilerService::getConnectionCtxInstance
          (MTLCompilerService *this,ulonglong param_1,ulonglong param_2)

{
  long lVar1;
  MTLConnectionCtx *this_00;
  unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>> *this_01;
  ulonglong local_58 [2];
  ulonglong *local_48;
  
  _pthread_mutex_lock((pthread_mutex_t *)(this + 0x4a8));
  local_48 = local_58;
  local_58[0] = param_1;
  lVar1 = std::
          __hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
          ::
          __emplace_unique_key_args<long_long,std::piecewise_construct_t_const&,std::tuple<long_long&&>,std::tuple<>>
                    ((longlong *)(this + 0x478),(piecewise_construct_t *)local_58,
                     (tuple *)&std::piecewise_construct,(tuple *)&local_48);
  _pthread_mutex_unlock((pthread_mutex_t *)(this + 0x4a8));
  this_01 = (unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>> *)
            (lVar1 + param_2 * 8 + 0x18);
  lVar1 = *(long *)this_01;
  if (lVar1 == 0) {
    this_00 = operator_new(0,0x10a0c408e0e2187);
    MTLConnectionCtx::MTLConnectionCtx(this_00,(int)param_1,(string *)this);
    std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>::reset_abi_nqe210106_
              (this_01,this_00);
    lVar1 = *(long *)this_01;
  }
  return lVar1;
}



// ===== assignContextToArray @ 0x10000241c =====

/* MTLCompilerService::assignContextToArray(std::shared_ptr<MTLCompilationContext> const&) */

void __thiscall
MTLCompilerService::assignContextToArray(MTLCompilerService *this,shared_ptr *param_1)

{
  long *plVar1;
  __shared_weak_count *this_00;
  long lVar2;
  long lVar3;
  undefined8 uVar4;
  
  uVar4 = *(undefined8 *)(param_1 + 8);
  lVar3 = *(long *)param_1;
  lVar2 = *(long *)(lVar3 + 0x10);
  if (*(long *)(param_1 + 8) != 0) {
    plVar1 = (long *)(*(long *)(param_1 + 8) + 8);
    *plVar1 = *plVar1 + 1;
  }
  this_00 = *(__shared_weak_count **)(this + lVar2 * 0x10 + 0x80);
  *(undefined8 *)(this + lVar2 * 0x10 + 0x80) = uVar4;
  *(long *)(this + lVar2 * 0x10 + 0x78) = lVar3;
  if (this_00 != (__shared_weak_count *)0x0) {
    std::__shared_weak_count::__release_shared_abi_nqe210106_(this_00);
    return;
  }
  return;
}



// ===== beginCompilation @ 0x100002454 =====

/* MTLCompilerService::beginCompilation(bool) */

MTLCompilerService * __thiscall
MTLCompilerService::beginCompilation(MTLCompilerService *this,bool param_1)

{
  MTLCompilerService *pMVar1;
  uint uVar2;
  MTLCompilerService *pMVar3;
  
  pMVar3 = this;
  if (*(long *)(this + 0x70) == 0) {
    if (*(MTLCompilerServiceTimer **)(this + 0x58) != (MTLCompilerServiceTimer *)0x0) {
      MTLCompilerServiceTimer::stop(*(MTLCompilerServiceTimer **)(this + 0x58));
    }
    pMVar3 = (MTLCompilerService *)0x0;
    if (*(MTLCompilerServiceTimer **)(this + 0x60) != (MTLCompilerServiceTimer *)0x0) {
      pMVar3 = (MTLCompilerService *)
               MTLCompilerServiceTimer::start(*(MTLCompilerServiceTimer **)(this + 0x60));
    }
  }
  if (param_1) {
    pMVar1 = this + 0x4a4;
    if (*(int *)pMVar1 == 0) {
      uVar2 = _setenv("MTL_REPLACE_FAST_MATH_WITH_RELAXED_MATH","1",1);
      pMVar3 = (MTLCompilerService *)(ulong)uVar2;
    }
    LOAcquire();
    *(int *)pMVar1 = *(int *)pMVar1 + 1;
    LORelease();
  }
  *(long *)(this + 0x70) = *(long *)(this + 0x70) + 1;
  return pMVar3;
}



// ===== removeContextFromArray @ 0x1000024d4 =====

/* MTLCompilerService::removeContextFromArray(std::shared_ptr<MTLCompilationContext> const&) */

void __thiscall
MTLCompilerService::removeContextFromArray(MTLCompilerService *this,shared_ptr *param_1)

{
  MTLCompilerService *pMVar1;
  code *pcVar2;
  __shared_weak_count *p_Var3;
  ulong unaff_x30;
  
  pMVar1 = this + *(long *)(*(long *)param_1 + 0x10) * 0x10 + 0x78;
  p_Var3 = *(__shared_weak_count **)(pMVar1 + 8);
  *(undefined8 *)pMVar1 = 0;
  *(undefined8 *)(pMVar1 + 8) = 0;
  if (p_Var3 != (__shared_weak_count *)0x0) {
    std::__shared_weak_count::__release_shared_abi_nqe210106_(p_Var3);
  }
  pMVar1 = this + *(long *)(*(long *)param_1 + 0x10) * 0x10 + 0x78;
  p_Var3 = *(__shared_weak_count **)(pMVar1 + 8);
  *(undefined8 *)pMVar1 = 0;
  *(undefined8 *)(pMVar1 + 8) = 0;
  if (p_Var3 != (__shared_weak_count *)0x0) {
    if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
      pcVar2 = (code *)SoftwareBreakpoint(0xc471,0x100002538);
      (*pcVar2)();
    }
    std::__shared_weak_count::__release_shared_abi_nqe210106_(p_Var3);
    return;
  }
  return;
}



// ===== endCompilation @ 0x100002548 =====

/* MTLCompilerService::endCompilation(bool) */

MTLCompilerService * __thiscall
MTLCompilerService::endCompilation(MTLCompilerService *this,bool param_1)

{
  MTLCompilerService *pMVar1;
  MTLCompilerService *pMVar2;
  code *pcVar3;
  uint uVar4;
  long lVar5;
  ulong unaff_x30;
  
  lVar5 = *(long *)(this + 0x70);
  *(long *)(this + 0x70) = lVar5 + -1;
  pMVar2 = this;
  if (lVar5 + -1 == 0) {
    if (*(MTLCompilerServiceTimer **)(this + 0x60) != (MTLCompilerServiceTimer *)0x0) {
      MTLCompilerServiceTimer::stop(*(MTLCompilerServiceTimer **)(this + 0x60));
    }
    if (*(MTLCompilerServiceTimer **)(this + 0x58) != (MTLCompilerServiceTimer *)0x0) {
      MTLCompilerServiceTimer::start(*(MTLCompilerServiceTimer **)(this + 0x58));
    }
    uVar4 = _pthread_cond_broadcast((pthread_cond_t *)(this + 0x4e8));
    pMVar2 = (MTLCompilerService *)(ulong)uVar4;
  }
  if (param_1) {
    pMVar1 = this + 0x4a4;
    LOAcquire();
    *(int *)pMVar1 = *(int *)pMVar1 + -1;
    LORelease();
    if (*(int *)pMVar1 == 0) {
      if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) == 0) {
        uVar4 = _setenv("MTL_REPLACE_FAST_MATH_WITH_RELAXED_MATH","0",0);
        return (MTLCompilerService *)(ulong)uVar4;
      }
                    /* WARNING: Does not return */
      pcVar3 = (code *)SoftwareBreakpoint(0xc471,0x1000025e8);
      (*pcVar3)();
    }
  }
  return pMVar2;
}



// ===== __release_shared[abi:nqe210106] @ 0x100002620 =====

/* std::__shared_weak_count::__release_shared[abi:nqe210106]() */

void __thiscall std::__shared_weak_count::__release_shared_abi_nqe210106_(__shared_weak_count *this)

{
  code *pcVar1;
  long lVar2;
  ulong unaff_x30;
  
  LOAcquire();
  lVar2 = *(long *)(this + 8);
  *(long *)(this + 8) = lVar2 + -1;
  LORelease();
  if (lVar2 != 0) {
    return;
  }
  (**(code **)(*(long *)this + 0x10))();
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100002680);
    (*pcVar1)();
  }
  std::__shared_weak_count::__release_weak();
  return;
}



// ===== reset[abi:nqe210106] @ 0x100002684 =====

/* std::unique_ptr<MTLCompilerServiceTimer, std::default_delete<MTLCompilerServiceTimer>
   >::reset[abi:nqe210106](MTLCompilerServiceTimer*) */

void __thiscall
std::unique_ptr<MTLCompilerServiceTimer,std::default_delete<MTLCompilerServiceTimer>>::
reset_abi_nqe210106_
          (unique_ptr<MTLCompilerServiceTimer,std::default_delete<MTLCompilerServiceTimer>> *this,
          MTLCompilerServiceTimer *param_1)

{
  code *pcVar1;
  MTLCompilerServiceTimer *this_00;
  undefined8 uVar2;
  ulong unaff_x30;
  
  this_00 = *(MTLCompilerServiceTimer **)this;
  *(MTLCompilerServiceTimer **)this = param_1;
  if (this_00 == (MTLCompilerServiceTimer *)0x0) {
    return;
  }
  uVar2 = MTLCompilerServiceTimer::~MTLCompilerServiceTimer(this_00);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x1000026c8);
    (*pcVar1)();
  }
  operator_delete(uVar2,0x1080c4020793f04);
  return;
}



// ===== ~__hash_table @ 0x1000026d0 =====

/* std::__hash_table<std::__hash_value_type<long long, std::array<std::unique_ptr<MTLConnectionCtx,
   std::default_delete<MTLConnectionCtx> >, 64ul> >, std::__unordered_map_hasher<long long,
   std::pair<long long const, std::array<std::unique_ptr<MTLConnectionCtx,
   std::default_delete<MTLConnectionCtx> >, 64ul> >, std::hash<long long>, std::equal_to<long long>,
   true>, std::__unordered_map_equal<long long, std::pair<long long const,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> >,
   std::equal_to<long long>, std::hash<long long>, true>, std::allocator<std::pair<long long const,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> > >
   >::~__hash_table() */

__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
* __thiscall
std::
__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
::~__hash_table(__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
                *this)

{
  void *pvVar1;
  
  __deallocate_node(this,*(__hash_node_base **)(this + 0x10));
  pvVar1 = *(void **)this;
  *(undefined8 *)this = 0;
  if (pvVar1 != (void *)0x0) {
    operator_delete(pvVar1);
  }
  return this;
}



// ===== __deallocate_node @ 0x10000270c =====

/* std::__hash_table<std::__hash_value_type<long long, std::array<std::unique_ptr<MTLConnectionCtx,
   std::default_delete<MTLConnectionCtx> >, 64ul> >, std::__unordered_map_hasher<long long,
   std::pair<long long const, std::array<std::unique_ptr<MTLConnectionCtx,
   std::default_delete<MTLConnectionCtx> >, 64ul> >, std::hash<long long>, std::equal_to<long long>,
   true>, std::__unordered_map_equal<long long, std::pair<long long const,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> >,
   std::equal_to<long long>, std::hash<long long>, true>, std::allocator<std::pair<long long const,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> > >
   >::__deallocate_node(std::__hash_node_base<std::__hash_node<std::__hash_value_type<long long,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> >,
   void*>*>*) */

void __thiscall
std::
__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
::__deallocate_node(__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
                    *this,__hash_node_base *param_1)

{
  __hash_node_base *p_Var1;
  long lVar2;
  
  while (param_1 != (__hash_node_base *)0x0) {
    p_Var1 = *(__hash_node_base **)param_1;
    lVar2 = 0x210;
    do {
      unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>::reset_abi_nqe210106_
                ((unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>> *)
                 (param_1 + lVar2),(MTLConnectionCtx *)0x0);
      lVar2 = lVar2 + -8;
    } while (lVar2 != 0x10);
    operator_delete(param_1);
    param_1 = p_Var1;
  }
  return;
}



// ===== __init_copy_ctor_external @ 0x10000276c =====

/* WARNING: Heritage AFTER dead removal. Example location: x0 : 0x0001000027d0 */
/* WARNING: Restarted to delay deadcode elimination for space: register */
/* std::string::__init_copy_ctor_external(char const*, unsigned long) */

void __thiscall std::string::__init_copy_ctor_external(string *this,char *param_1,ulong param_2)

{
  ulong uVar1;
  code *pcVar2;
  string *psVar3;
  ulong unaff_x30;
  
  if (param_2 < 0x17) {
    this[0x17] = SUB81(param_2,0);
    psVar3 = this;
  }
  else {
    if (0x7ffffffffffffff6 < param_2) {
                    /* WARNING: Subroutine does not return */
      __throw_length_error_abi_nqe210106_();
    }
    uVar1 = 0x19;
    if ((param_2 | 7) != 0x17) {
      uVar1 = (param_2 | 7) + 1;
    }
    psVar3 = operator_new(this,0x1000c0077774924);
    *(ulong *)(this + 8) = param_2;
    *(ulong *)(this + 0x10) = uVar1 | 0x8000000000000000;
    *(string **)this = psVar3;
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar2 = (code *)SoftwareBreakpoint(0xc471,0x10000280c);
    (*pcVar2)();
  }
  _memmove(psVar3,param_1,param_2 + 1);
  return;
}



// ===== __call_once_proxy[abi:nqe210106]<std::tuple<MTLCompilerService::createIdleTimer(NSObject_objcproto17OS_dispatch_queue*const&)::$_0&&>> @ 0x100002814 =====

/* WARNING: Removing unreachable block (ram,0x0001000028d0) */
/* WARNING: Removing unreachable block (ram,0x000100002934) */
/* WARNING: Heritage AFTER dead removal. Example location: x0 : 0x0001000028f0 */
/* WARNING: Restarted to delay deadcode elimination for space: register */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* void 
   std::__call_once_proxy[abi:nqe210106]<std::tuple<MTLCompilerService::createIdleTimer(NSObject
   objcproto17OS_dispatch_queue* const&)::$_0&&> >(void*) */

void std::
     __call_once_proxy_abi_nqe210106_<std::tuple<MTLCompilerService::createIdleTimer(NSObject_objcproto17OS_dispatch_queue*const&)::__0&&>>
               (void *param_1)

{
  uint extraout_w0;
  MTLCompilerServiceTimer *this;
  long *plVar1;
  NSObject **ppNVar2;
  long lVar3;
  undefined *local_98;
  undefined8 local_90;
  code *local_88;
  undefined *puStack_80;
  long local_78;
  long lStack_70;
  void *local_68;
  undefined8 uStack_60;
  char cStack_51;
  undefined4 local_50;
  void *local_48;
  undefined8 uStack_40;
  char cStack_31;
  
  plVar1 = (long *)**(long **)param_1;
  lVar3 = *plVar1;
  __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
            (&local_48,"Idle");
  MTLEnvVarAggregator::GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS(false,0);
  extraout_w0 = (uint)&local_48;
  if (extraout_w0 != 0) {
    lStack_70 = (long)(int)extraout_w0;
    ppNVar2 = (NSObject **)plVar1[1];
    local_98 = PTR___NSConcreteStackBlock_100008368;
    local_90 = 0xc6000000;
    local_88 = 
    ____ZZN18MTLCompilerService15createIdleTimerERKPU28objcproto17OS_dispatch_queue8NSObjectENK3__0clEv_block_invoke
    ;
    puStack_80 = &
                 ___block_descriptor_76_e8_48c66_ZTSNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEE_e5_v8__0l
    ;
    local_50 = 2;
    uStack_60 = uStack_40;
    local_68 = local_48;
    cStack_51 = cStack_31;
    local_78 = lVar3;
    this = operator_new(&local_48,0x1080c4020793f04);
    MTLCompilerServiceTimer::MTLCompilerServiceTimer
              (this,extraout_w0,true,(string *)&local_48,ppNVar2,(_func_void *)&local_98);
    unique_ptr<MTLCompilerServiceTimer,std::default_delete<MTLCompilerServiceTimer>>::
    reset_abi_nqe210106_
              ((unique_ptr<MTLCompilerServiceTimer,std::default_delete<MTLCompilerServiceTimer>> *)
               (lVar3 + 0x58),this);
    if (cStack_51 < '\0') {
      operator_delete(local_68);
    }
  }
  return;
}



// ===== GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS @ 0x1000029a8 =====

/* MTLEnvVarAggregator::GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS(bool, int) */

ulong MTLEnvVarAggregator::GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS(bool param_1,int param_2)

{
  int iVar1;
  ulong uVar2;
  int extraout_w1;
  
  uVar2 = (ulong)(uint)param_2;
  iVar1 = isInternalBuild(param_1);
  if (iVar1 == 0) {
    uVar2 = 0;
  }
  else {
    if ((GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS(bool,int)::ev & 1) == 0) {
      GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS(SUB41(iVar1,0),extraout_w1);
    }
    if (GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS(bool,int)::ev != (char *)0x0) {
      uVar2 = _strtol(GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS(bool,int)::ev,(char **)0x0,0);
    }
  }
  return uVar2;
}



// ===== ____ZZN18MTLCompilerService15createIdleTimerERKPU28objcproto17OS_dispatch_queue8NSObjectENK3$_0clEv_block_invoke @ 0x100002a10 =====

/* WARNING: Removing unreachable block (ram,0x000100002c00) */
/* WARNING: Removing unreachable block (ram,0x000100002c10) */
/* WARNING: Removing unreachable block (ram,0x000100002c20) */

void ____ZZN18MTLCompilerService15createIdleTimerERKPU28objcproto17OS_dispatch_queue8NSObjectENK3__0clEv_block_invoke
               (long param_1)

{
  undefined8 ***pppuVar1;
  ulong *puVar2;
  code *pcVar3;
  int iVar4;
  undefined8 *puVar5;
  undefined8 *puVar6;
  undefined8 **local_178 [2];
  char local_161;
  undefined8 **local_160 [2];
  char local_149;
  void *local_148 [2];
  char local_131;
  void *local_130;
  undefined8 uStack_128;
  long local_120;
  void *local_110;
  undefined8 uStack_108;
  long local_100;
  void *local_f0;
  undefined8 uStack_e8;
  long local_e0;
  void *local_d0;
  undefined8 uStack_c8;
  long local_c0;
  undefined8 local_b0;
  undefined8 uStack_a8;
  undefined8 local_a0;
  undefined8 local_90;
  undefined8 uStack_88;
  undefined8 local_80;
  undefined8 local_70;
  undefined8 uStack_68;
  undefined8 local_60;
  undefined4 local_50;
  undefined8 uStack_4c;
  undefined4 uStack_44;
  undefined8 local_40;
  undefined8 local_38;
  
  local_38 = *(undefined8 *)PTR____stack_chk_guard_100008370;
  puVar6 = *(undefined8 **)(param_1 + 0x20);
  __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
            (local_148,"Compiler service for client ");
  puVar5 = (undefined8 *)*puVar6;
  if (-1 < *(char *)((long)puVar6 + 0x17)) {
    puVar5 = puVar6;
  }
  puVar5 = (undefined8 *)std::string::append((char *)local_148,(ulong)puVar5);
  uStack_128 = puVar5[1];
  local_130 = (void *)*puVar5;
  local_120 = puVar5[2];
  puVar5[1] = 0;
  puVar5[2] = 0;
  *puVar5 = 0;
  puVar5 = (undefined8 *)std::string::append((char *)&local_130);
  uStack_108 = puVar5[1];
  local_110 = (void *)*puVar5;
  local_100 = puVar5[2];
  puVar5[1] = 0;
  puVar5[2] = 0;
  *puVar5 = 0;
  std::to_string(*(longlong *)(param_1 + 0x28));
  pppuVar1 = (undefined8 ***)local_160[0];
  if (-1 < local_149) {
    pppuVar1 = local_160;
  }
  puVar5 = (undefined8 *)std::string::append((char *)&local_110,(ulong)pppuVar1);
  uStack_e8 = puVar5[1];
  local_f0 = (void *)*puVar5;
  local_e0 = puVar5[2];
  puVar5[1] = 0;
  puVar5[2] = 0;
  *puVar5 = 0;
  puVar5 = (undefined8 *)std::string::append((char *)&local_f0);
  uStack_c8 = puVar5[1];
  local_d0 = (void *)*puVar5;
  local_c0 = puVar5[2];
  puVar5[1] = 0;
  puVar5[2] = 0;
  *puVar5 = 0;
  MTLCompilerServiceTimer::TimeoutTypeToString
            ((MTLCompilerServiceTimer *)local_178,*(undefined4 *)(param_1 + 0x48));
  pppuVar1 = (undefined8 ***)local_178[0];
  if (-1 < local_161) {
    pppuVar1 = local_178;
  }
  puVar5 = (undefined8 *)std::string::append((char *)&local_d0,(ulong)pppuVar1);
  uStack_a8 = puVar5[1];
  local_b0 = *puVar5;
  local_a0 = puVar5[2];
  puVar5[1] = 0;
  puVar5[2] = 0;
  *puVar5 = 0;
  puVar5 = (undefined8 *)std::string::append((char *)&local_b0);
  uStack_88 = puVar5[1];
  local_90 = *puVar5;
  local_80 = puVar5[2];
  puVar5[1] = 0;
  puVar5[2] = 0;
  *puVar5 = 0;
  puVar2 = (ulong *)*(ulong *)(param_1 + 0x30);
  if (-1 < *(char *)(param_1 + 0x47)) {
    puVar2 = (ulong *)(param_1 + 0x30);
  }
  puVar5 = (undefined8 *)std::string::append((char *)&local_90,(ulong)puVar2);
  local_40 = puVar5[2];
  uStack_4c._4_4_ = (undefined4)puVar5[1];
  uStack_44 = (undefined4)((ulong)puVar5[1] >> 0x20);
  local_50 = (undefined4)*puVar5;
  uStack_4c._0_4_ = (undefined4)((ulong)*puVar5 >> 0x20);
  puVar5[1] = 0;
  puVar5[2] = 0;
  *puVar5 = 0;
  puVar5 = (undefined8 *)std::string::append((char *)&local_50);
  uStack_68 = puVar5[1];
  local_70 = *puVar5;
  local_60 = puVar5[2];
  puVar5[1] = 0;
  puVar5[2] = 0;
  *puVar5 = 0;
  if (local_161 < '\0') {
    operator_delete(local_178[0]);
  }
  if (local_c0 < 0) {
    operator_delete(local_d0);
  }
  if (local_e0 < 0) {
    operator_delete(local_f0);
  }
  if (local_149 < '\0') {
    operator_delete(local_160[0]);
  }
  if (local_100 < 0) {
    operator_delete(local_110);
  }
  if (local_120 < 0) {
    operator_delete(local_130);
  }
  if (local_131 < '\0') {
    operator_delete(local_148[0]);
  }
  iVar4 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
  if (iVar4 != 0) {
    uStack_4c = &local_70;
    local_50 = 0x8220102;
    __os_log_error_impl(0x100000000,PTR___os_log_default_100008380,0x10,"%{public}s",&local_50,0xc);
  }
  __Exit(0);
                    /* WARNING: Does not return */
  pcVar3 = (code *)SoftwareBreakpoint(1,0x100002d04);
  (*pcVar3)();
}



// ===== ___copy_helper_block_e8_48c66_ZTSNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEE @ 0x100002e14 =====

void ___copy_helper_block_e8_48c66_ZTSNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEE
               (long param_1,long param_2)

{
  undefined8 uVar1;
  undefined8 uVar2;
  
  if (-1 < *(char *)(param_2 + 0x47)) {
    uVar2 = *(undefined8 *)(param_2 + 0x38);
    uVar1 = *(undefined8 *)(param_2 + 0x30);
    *(undefined8 *)(param_1 + 0x40) = *(undefined8 *)(param_2 + 0x40);
    *(undefined8 *)(param_1 + 0x38) = uVar2;
    *(undefined8 *)(param_1 + 0x30) = uVar1;
    return;
  }
  std::string::__init_copy_ctor_external
            ((string *)(param_1 + 0x30),*(char **)(param_2 + 0x30),*(ulong *)(param_2 + 0x38));
  return;
}



// ===== isInternalBuild @ 0x100002e54 =====

/* MTLEnvVarAggregator::isInternalBuild(bool) */

byte MTLEnvVarAggregator::isInternalBuild(bool param_1)

{
  int iVar1;
  byte bVar2;
  
  if (param_1) {
    bVar2 = 1;
  }
  else {
    bVar2 = isInternalBuild(bool)::isInternalBuild;
    if (((isInternalBuild(bool)::isInternalBuild & 1) == 0) &&
       (iVar1 = ___cxa_guard_acquire(&isInternalBuild(bool)::isInternalBuild),
       bVar2 = isInternalBuild(bool)::isInternalBuild, iVar1 != 0)) {
      isInternalBuild(bool)::isInternalBuild =
           _os_variant_has_internal_diagnostics("com.apple.Metal");
      ___cxa_guard_release(&isInternalBuild(bool)::isInternalBuild);
      bVar2 = isInternalBuild(bool)::isInternalBuild;
    }
  }
  return bVar2 & 1;
}



// ===== __call_once_proxy[abi:nqe210106]<std::tuple<MTLCompilerService::createHangTimer(NSObject_objcproto13OS_xpc_object*const&,NSObject_objcproto17OS_dispatch_queue*const&)::$_0&&>> @ 0x100002ee0 =====

/* WARNING: Heritage AFTER dead removal. Example location: x0 : 0x000100002f9c */
/* WARNING: Restarted to delay deadcode elimination for space: register */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* void 
   std::__call_once_proxy[abi:nqe210106]<std::tuple<MTLCompilerService::createHangTimer(NSObject
   objcproto13OS_xpc_object* const&, NSObject objcproto17OS_dispatch_queue* const&)::$_0&&> >(void*)
    */

void std::
     __call_once_proxy_abi_nqe210106_<std::tuple<MTLCompilerService::createHangTimer(NSObject_objcproto13OS_xpc_object*const&,NSObject_objcproto17OS_dispatch_queue*const&)::__0&&>>
               (void *param_1)

{
  long lVar1;
  long lVar2;
  MTLCompilerServiceTimer *this;
  uint uVar3;
  undefined *local_78;
  undefined8 local_70;
  code *local_68;
  undefined *puStack_60;
  long local_58;
  undefined4 local_50;
  void *local_48 [2];
  char local_31;
  
  lVar1 = ((undefined8 *)**(undefined8 **)param_1)[1];
  lVar2 = _xpc_dictionary_get_uint64
                    (**(undefined8 **)**(undefined8 **)param_1,"APISpecifiedTimeoutInSeconds");
  uVar3 = (uint)lVar2;
  MTLEnvVarAggregator::GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS(false,uVar3);
  if (uVar3 != 0) {
    local_50 = 1;
    if (lVar2 != (int)uVar3) {
      local_50 = 2;
    }
    local_78 = PTR___NSConcreteStackBlock_100008368;
    local_70 = 0xc0000000;
    local_68 = 
    ____ZZN18MTLCompilerService15createHangTimerERKPU24objcproto13OS_xpc_object8NSObjectRKPU28objcproto17OS_dispatch_queueS0_ENK3__0clEv_block_invoke
    ;
    puStack_60 = &___block_descriptor_44_e5_v8__0l;
    local_58 = lVar1;
    this = operator_new(lVar2,0x1080c4020793f04);
    __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
              (local_48,"Hang Timer");
    MTLCompilerServiceTimer::MTLCompilerServiceTimer
              (this,uVar3,false,(string *)local_48,(NSObject **)(lVar1 + 0x68),
               (_func_void *)&local_78);
    if (local_31 < '\0') {
      operator_delete(local_48[0]);
    }
    unique_ptr<MTLCompilerServiceTimer,std::default_delete<MTLCompilerServiceTimer>>::
    reset_abi_nqe210106_
              ((unique_ptr<MTLCompilerServiceTimer,std::default_delete<MTLCompilerServiceTimer>> *)
               (lVar1 + 0x60),this);
  }
  return;
}



// ===== GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS @ 0x100003030 =====

/* MTLEnvVarAggregator::GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS(bool, int) */

ulong MTLEnvVarAggregator::GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS(bool param_1,int param_2)

{
  int iVar1;
  ulong uVar2;
  int extraout_w1;
  
  uVar2 = (ulong)(uint)param_2;
  iVar1 = isInternalBuild(param_1);
  if (iVar1 == 0) {
    uVar2 = 0;
  }
  else {
    if ((GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS(bool,int)::ev & 1) == 0) {
      GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS(SUB41(iVar1,0),extraout_w1);
    }
    if (GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS(bool,int)::ev != (char *)0x0) {
      uVar2 = _strtol(GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS(bool,int)::ev,(char **)0x0,0);
    }
  }
  return uVar2;
}



// ===== ____ZZN18MTLCompilerService15createHangTimerERKPU24objcproto13OS_xpc_object8NSObjectRKPU28objcproto17OS_dispatch_queueS0_ENK3$_0clEv_block_invoke @ 0x100003098 =====

/* WARNING: Removing unreachable block (ram,0x00010000320c) */

void ____ZZN18MTLCompilerService15createHangTimerERKPU24objcproto13OS_xpc_object8NSObjectRKPU28objcproto17OS_dispatch_queueS0_ENK3__0clEv_block_invoke
               (long param_1)

{
  undefined8 ***pppuVar1;
  void **ppvVar2;
  code *pcVar3;
  int iVar4;
  undefined8 *puVar5;
  long *plVar6;
  long lVar7;
  undefined8 *puVar8;
  long lVar9;
  void *local_d0 [2];
  char local_b9;
  void *local_b8 [2];
  char local_a1;
  void *local_a0;
  undefined8 uStack_98;
  long local_90;
  undefined8 **local_80;
  long lStack_78;
  long local_70;
  undefined4 local_60;
  undefined4 uStack_5c;
  undefined4 uStack_58;
  undefined4 uStack_54;
  undefined8 local_50;
  undefined8 local_48;
  
  local_48 = *(undefined8 *)PTR____stack_chk_guard_100008370;
  puVar8 = *(undefined8 **)(param_1 + 0x20);
  _pthread_mutex_lock((pthread_mutex_t *)(puVar8 + 0x95));
  MTLCompilerService::getInstance();
  lVar9 = 0;
  do {
    lVar7 = *(long *)((long)&DAT_10000c0a8 + lVar9);
    if (((lVar7 != 0) && (*(NSObject **)(lVar7 + 0x20) != (NSObject *)0x0)) &&
       (*(long *)(lVar7 + 0x28) != 0)) {
      MTLCompilerService::sendReply
                ((NSObject **)(lVar7 + 0x28),(NSObject **)(lVar7 + 0x20),3,(void *)0x0,0,
                 "Compiler service hung");
      _xpc_release(*(undefined8 *)(lVar7 + 0x28));
      *(undefined8 *)(lVar7 + 0x28) = 0;
    }
    lVar9 = lVar9 + 0x10;
  } while (lVar9 != 0x400);
  __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1B9nqe210106ILi0EEEPKc
            (local_b8,"Compiler service plugin hung while serving ");
  puVar5 = (undefined8 *)*puVar8;
  if (-1 < *(char *)((long)puVar8 + 0x17)) {
    puVar5 = puVar8;
  }
  puVar5 = (undefined8 *)std::string::append((char *)local_b8,(ulong)puVar5);
  uStack_98 = puVar5[1];
  local_a0 = (void *)*puVar5;
  local_90 = puVar5[2];
  puVar5[1] = 0;
  puVar5[2] = 0;
  *puVar5 = 0;
  puVar5 = (undefined8 *)std::string::append((char *)&local_a0);
  local_50 = puVar5[2];
  uStack_58 = (undefined4)puVar5[1];
  uStack_54 = (undefined4)((ulong)puVar5[1] >> 0x20);
  local_60 = (undefined4)*puVar5;
  uStack_5c = (undefined4)((ulong)*puVar5 >> 0x20);
  puVar5[1] = 0;
  puVar5[2] = 0;
  *puVar5 = 0;
  MTLCompilerServiceTimer::TimeoutTypeToString
            ((MTLCompilerServiceTimer *)local_d0,*(undefined4 *)(param_1 + 0x28));
  ppvVar2 = local_d0[0];
  if (-1 < local_b9) {
    ppvVar2 = local_d0;
  }
  plVar6 = (long *)std::string::append((char *)&local_60,(ulong)ppvVar2);
  lStack_78 = plVar6[1];
  local_80 = (undefined8 **)*plVar6;
  local_70 = plVar6[2];
  plVar6[1] = 0;
  plVar6[2] = 0;
  *plVar6 = 0;
  if (local_b9 < '\0') {
    operator_delete(local_d0[0]);
  }
  if (local_90 < 0) {
    operator_delete(local_a0);
  }
  if (local_a1 < '\0') {
    operator_delete(local_b8[0]);
  }
  iVar4 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
  if (iVar4 != 0) {
    pppuVar1 = (undefined8 ***)local_80;
    if (-1 < local_70) {
      pppuVar1 = &local_80;
    }
    local_60 = 0x8220102;
    uStack_5c = SUB84(pppuVar1,0);
    uStack_58 = (undefined4)((ulong)pppuVar1 >> 0x20);
    __os_log_error_impl(0x100000000,PTR___os_log_default_100008380,0x10,"%{public}s",&local_60,0xc);
  }
  _pthread_mutex_unlock((pthread_mutex_t *)(puVar8 + 0x95));
  pppuVar1 = (undefined8 ***)local_80;
  if (-1 < local_70) {
    pppuVar1 = &local_80;
  }
  _abort_with_reason(0x15,2,pppuVar1,0);
                    /* WARNING: Does not return */
  pcVar3 = (code *)SoftwareBreakpoint(1,0x1000032c4);
  (*pcVar3)();
}



// ===== ~__shared_ptr_emplace @ 0x100003344 =====

/* std::__shared_ptr_emplace<MTLCompilationContext, std::allocator<MTLCompilationContext>
   >::~__shared_ptr_emplace() */

void __thiscall
std::__shared_ptr_emplace<MTLCompilationContext,std::allocator<MTLCompilationContext>>::
~__shared_ptr_emplace
          (__shared_ptr_emplace<MTLCompilationContext,std::allocator<MTLCompilationContext>> *this)

{
  *(undefined ***)this = &PTR____shared_ptr_emplace_100008548;
  std::__shared_weak_count::~__shared_weak_count((__shared_weak_count *)this);
  return;
}



// ===== ~__shared_ptr_emplace @ 0x100003364 =====

/* std::__shared_ptr_emplace<MTLCompilationContext, std::allocator<MTLCompilationContext>
   >::~__shared_ptr_emplace() */

void __thiscall
std::__shared_ptr_emplace<MTLCompilationContext,std::allocator<MTLCompilationContext>>::
~__shared_ptr_emplace
          (__shared_ptr_emplace<MTLCompilationContext,std::allocator<MTLCompilationContext>> *this)

{
  code *pcVar1;
  undefined8 uVar2;
  ulong unaff_x30;
  
  *(undefined ***)this = &PTR____shared_ptr_emplace_100008548;
  uVar2 = std::__shared_weak_count::~__shared_weak_count((__shared_weak_count *)this);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x1000033b4);
    (*pcVar1)();
  }
  operator_delete(uVar2,0x1081c40db2a50d6);
  return;
}



// ===== __on_zero_shared @ 0x1000033b8 =====

/* std::__shared_ptr_emplace<MTLCompilationContext, std::allocator<MTLCompilationContext>
   >::__on_zero_shared() */

void __thiscall
std::__shared_ptr_emplace<MTLCompilationContext,std::allocator<MTLCompilationContext>>::
__on_zero_shared(__shared_ptr_emplace<MTLCompilationContext,std::allocator<MTLCompilationContext>>
                 *this)

{
  MTLCompilationContext::~MTLCompilationContext((MTLCompilationContext *)(this + 0x18));
  return;
}



// ===== __on_zero_shared_weak @ 0x1000033c0 =====

/* std::__shared_ptr_emplace<MTLCompilationContext, std::allocator<MTLCompilationContext>
   >::__on_zero_shared_weak() */

void __thiscall
std::__shared_ptr_emplace<MTLCompilationContext,std::allocator<MTLCompilationContext>>::
__on_zero_shared_weak
          (__shared_ptr_emplace<MTLCompilationContext,std::allocator<MTLCompilationContext>> *this)

{
  operator_delete(this);
  return;
}



// ===== ~MTLCompilationContext @ 0x1000033c4 =====

/* MTLCompilationContext::~MTLCompilationContext() */

MTLCompilationContext * __thiscall
MTLCompilationContext::~MTLCompilationContext(MTLCompilationContext *this)

{
  if (*(long *)(this + 0x28) != 0) {
    _xpc_release();
    *(undefined8 *)(this + 0x28) = 0;
  }
  return this;
}



// ===== __emplace_unique_key_args<long_long,std::piecewise_construct_t_const&,std::tuple<long_long&&>,std::tuple<>> @ 0x1000033fc =====

/* WARNING: Heritage AFTER dead removal. Example location: x0 : 0x0001000034d4 */
/* WARNING: Restarted to delay deadcode elimination for space: register */
/* std::pair<std::__hash_iterator<std::__hash_node<std::__hash_value_type<long long,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> >,
   void*>*>, bool> std::__hash_table<std::__hash_value_type<long long,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> >,
   std::__unordered_map_hasher<long long, std::pair<long long const,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> >,
   std::hash<long long>, std::equal_to<long long>, true>, std::__unordered_map_equal<long long,
   std::pair<long long const, std::array<std::unique_ptr<MTLConnectionCtx,
   std::default_delete<MTLConnectionCtx> >, 64ul> >, std::equal_to<long long>, std::hash<long long>,
   true>, std::allocator<std::pair<long long const, std::array<std::unique_ptr<MTLConnectionCtx,
   std::default_delete<MTLConnectionCtx> >, 64ul> > > >::__emplace_unique_key_args<long long,
   std::piecewise_construct_t const&, std::tuple<long long&&>, std::tuple<> >(long long const&,
   std::piecewise_construct_t const&, std::tuple<long long&&>&&, std::tuple<>&&) */

undefined1  [16]
std::
__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
::
__emplace_unique_key_args<long_long,std::piecewise_construct_t_const&,std::tuple<long_long&&>,std::tuple<>>
          (longlong *param_1,piecewise_construct_t *param_2,tuple *param_3,tuple *param_4)

{
  longlong *plVar1;
  ulong uVar2;
  undefined8 uVar3;
  ulong uVar4;
  long lVar5;
  undefined8 *puVar6;
  ulong uVar7;
  longlong *plVar8;
  longlong *plVar9;
  ulong uVar10;
  ulong uVar11;
  ulong unaff_x24;
  undefined1 auVar12 [16];
  
  uVar11 = *(ulong *)param_2;
  uVar10 = param_1[1];
  if (uVar10 != 0) {
    uVar4 = uVar10 - 1;
    if ((uVar10 & uVar4) == 0) {
      unaff_x24 = uVar4 & uVar11;
    }
    else {
      unaff_x24 = uVar11;
      if (uVar10 <= uVar11) {
        uVar7 = 0;
        if (uVar10 != 0) {
          uVar7 = uVar11 / uVar10;
        }
        unaff_x24 = uVar11 - uVar7 * uVar10;
      }
    }
    puVar6 = *(undefined8 **)(*param_1 + unaff_x24 * 8);
    if (puVar6 != (undefined8 *)0x0) {
      for (plVar9 = (longlong *)*puVar6; plVar9 != (longlong *)0x0; plVar9 = (longlong *)*plVar9) {
        uVar7 = plVar9[1];
        if (uVar7 == uVar11) {
          if (plVar9[2] == uVar11) {
            uVar3 = 0;
            goto LAB_10000365c;
          }
        }
        else {
          if ((uVar10 & uVar4) == 0) {
            uVar7 = uVar7 & uVar4;
          }
          else if (uVar10 <= uVar7) {
            uVar2 = 0;
            if (uVar10 != 0) {
              uVar2 = uVar7 / uVar10;
            }
            uVar7 = uVar7 - uVar2 * uVar10;
          }
          if (uVar7 != unaff_x24) break;
        }
      }
    }
  }
  plVar1 = param_1 + 2;
  plVar9 = operator_new(param_1,0x1020c00b9cdba2b);
  *plVar9 = 0;
  plVar9[1] = uVar11;
  plVar9[2] = **(longlong **)param_4;
  plVar9[0x20] = 0;
  plVar9[0x1f] = 0;
  plVar9[0x1e] = 0;
  plVar9[0x1d] = 0;
  plVar9[0x1c] = 0;
  plVar9[0x1b] = 0;
  plVar9[0x1a] = 0;
  plVar9[0x19] = 0;
  plVar9[0x18] = 0;
  plVar9[0x17] = 0;
  plVar9[0x16] = 0;
  plVar9[0x15] = 0;
  plVar9[0x14] = 0;
  plVar9[0x13] = 0;
  plVar9[0x12] = 0;
  plVar9[0x11] = 0;
  plVar9[0x10] = 0;
  plVar9[0xf] = 0;
  plVar9[0xe] = 0;
  plVar9[0xd] = 0;
  plVar9[0xc] = 0;
  plVar9[0xb] = 0;
  plVar9[10] = 0;
  plVar9[9] = 0;
  plVar9[8] = 0;
  plVar9[7] = 0;
  plVar9[6] = 0;
  plVar9[5] = 0;
  plVar9[4] = 0;
  plVar9[3] = 0;
  plVar9[0x40] = 0;
  plVar9[0x3f] = 0;
  plVar9[0x42] = 0;
  plVar9[0x41] = 0;
  plVar9[0x3c] = 0;
  plVar9[0x3b] = 0;
  plVar9[0x3e] = 0;
  plVar9[0x3d] = 0;
  plVar9[0x38] = 0;
  plVar9[0x37] = 0;
  plVar9[0x3a] = 0;
  plVar9[0x39] = 0;
  plVar9[0x34] = 0;
  plVar9[0x33] = 0;
  plVar9[0x36] = 0;
  plVar9[0x35] = 0;
  plVar9[0x30] = 0;
  plVar9[0x2f] = 0;
  plVar9[0x32] = 0;
  plVar9[0x31] = 0;
  plVar9[0x2c] = 0;
  plVar9[0x2b] = 0;
  plVar9[0x2e] = 0;
  plVar9[0x2d] = 0;
  plVar9[0x28] = 0;
  plVar9[0x27] = 0;
  plVar9[0x2a] = 0;
  plVar9[0x29] = 0;
  plVar9[0x24] = 0;
  plVar9[0x23] = 0;
  plVar9[0x26] = 0;
  plVar9[0x25] = 0;
  plVar9[0x22] = 0;
  plVar9[0x21] = 0;
  if ((uVar10 == 0) || (*(float *)(param_1 + 4) * (float)uVar10 < (float)(param_1[3] + 1))) {
    uVar4 = 1;
    if (2 < uVar10) {
      uVar4 = (ulong)((uVar10 & uVar10 - 1) != 0);
    }
    uVar4 = uVar4 | uVar10 << 1;
    uVar10 = (ulong)((float)(param_1[3] + 1) / *(float *)(param_1 + 4));
    if (uVar4 <= uVar10) {
      uVar4 = uVar10;
    }
    __rehash<true>((__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
                    *)param_1,uVar4);
    uVar10 = param_1[1];
    if ((uVar10 & uVar10 - 1) == 0) {
      unaff_x24 = uVar10 - 1 & uVar11;
    }
    else {
      unaff_x24 = uVar11;
      if (uVar10 <= uVar11) {
        uVar4 = 0;
        if (uVar10 != 0) {
          uVar4 = uVar11 / uVar10;
        }
        unaff_x24 = uVar11 - uVar4 * uVar10;
      }
    }
  }
  lVar5 = *param_1;
  plVar8 = *(longlong **)(lVar5 + unaff_x24 * 8);
  if (plVar8 == (longlong *)0x0) {
    *plVar9 = *plVar1;
    *plVar1 = (longlong)plVar9;
    *(longlong **)(lVar5 + unaff_x24 * 8) = plVar1;
    if (*plVar9 != 0) {
      uVar11 = *(ulong *)(*plVar9 + 8);
      if ((uVar10 & uVar10 - 1) == 0) {
        uVar11 = uVar11 & uVar10 - 1;
      }
      else if (uVar10 <= uVar11) {
        uVar4 = 0;
        if (uVar10 != 0) {
          uVar4 = uVar11 / uVar10;
        }
        uVar11 = uVar11 - uVar4 * uVar10;
      }
      *(longlong **)(lVar5 + uVar11 * 8) = plVar9;
    }
  }
  else {
    *plVar9 = *plVar8;
    *plVar8 = (longlong)plVar9;
  }
  param_1[3] = param_1[3] + 1;
  uVar3 = 1;
LAB_10000365c:
  auVar12._8_8_ = uVar3;
  auVar12._0_8_ = plVar9;
  return auVar12;
}



// ===== __rehash<true> @ 0x1000036a0 =====

/* void std::__hash_table<std::__hash_value_type<long long,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> >,
   std::__unordered_map_hasher<long long, std::pair<long long const,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> >,
   std::hash<long long>, std::equal_to<long long>, true>, std::__unordered_map_equal<long long,
   std::pair<long long const, std::array<std::unique_ptr<MTLConnectionCtx,
   std::default_delete<MTLConnectionCtx> >, 64ul> >, std::equal_to<long long>, std::hash<long long>,
   true>, std::allocator<std::pair<long long const, std::array<std::unique_ptr<MTLConnectionCtx,
   std::default_delete<MTLConnectionCtx> >, 64ul> > > >::__rehash<true>(unsigned long) */

void __thiscall
std::
__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
::__rehash<true>(__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
                 *this,ulong param_1)

{
  code *pcVar1;
  ulong uVar2;
  ulong uVar3;
  ulong unaff_x30;
  
  if (param_1 - 1 == 0) {
    param_1 = 2;
  }
  else if ((param_1 & param_1 - 1) != 0) {
    param_1 = std::__next_prime(param_1);
  }
  uVar3 = *(ulong *)(this + 8);
  if (param_1 <= uVar3) {
    if (param_1 < uVar3) {
      uVar2 = (ulong)((float)*(ulong *)(this + 0x18) / *(float *)(this + 0x20));
      if ((uVar3 < 3) || ((uVar3 & uVar3 - 1) != 0)) {
        uVar2 = std::__next_prime(uVar2);
      }
      else if (1 < uVar2) {
        uVar2 = 1L << (-LZCOUNT(uVar2 - 1) & 0x3fU);
      }
      if (param_1 <= uVar2) {
        param_1 = uVar2;
      }
      if (param_1 < uVar3) goto LAB_1000036ec;
    }
    return;
  }
LAB_1000036ec:
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) == 0) {
    __do_rehash<true>(this,param_1);
    return;
  }
                    /* WARNING: Does not return */
  pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100003710);
  (*pcVar1)();
}



// ===== __do_rehash<true> @ 0x100003784 =====

/* WARNING: Heritage AFTER dead removal. Example location: x0 : 0x0001000037c4 */
/* WARNING: Restarted to delay deadcode elimination for space: register */
/* void std::__hash_table<std::__hash_value_type<long long,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> >,
   std::__unordered_map_hasher<long long, std::pair<long long const,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> >,
   std::hash<long long>, std::equal_to<long long>, true>, std::__unordered_map_equal<long long,
   std::pair<long long const, std::array<std::unique_ptr<MTLConnectionCtx,
   std::default_delete<MTLConnectionCtx> >, 64ul> >, std::equal_to<long long>, std::hash<long long>,
   true>, std::allocator<std::pair<long long const, std::array<std::unique_ptr<MTLConnectionCtx,
   std::default_delete<MTLConnectionCtx> >, 64ul> > > >::__do_rehash<true>(unsigned long) */

void __thiscall
std::
__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
::__do_rehash<true>(__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
                    *this,ulong param_1)

{
  ulong uVar1;
  void *pvVar2;
  void *pvVar3;
  ulong uVar4;
  long *plVar5;
  ulong uVar6;
  long *plVar7;
  long *plVar8;
  ulong uVar9;
  
  if (param_1 == 0) {
    pvVar2 = *(void **)this;
    *(undefined8 *)this = 0;
    if (pvVar2 != (void *)0x0) {
      operator_delete(pvVar2);
    }
    *(undefined8 *)(this + 8) = 0;
  }
  else {
    if (param_1 >> 0x3d != 0) {
                    /* WARNING: Subroutine does not return */
      __throw_bad_array_new_length_abi_nqe210106_();
    }
    pvVar2 = operator_new(this,0x20c0093837f09);
    pvVar3 = *(void **)this;
    *(void **)this = pvVar2;
    if (pvVar3 != (void *)0x0) {
      operator_delete(pvVar3);
      pvVar2 = *(void **)this;
    }
    *(ulong *)(this + 8) = param_1;
    _bzero(pvVar2,param_1 << 3);
    plVar5 = *(long **)(this + 0x10);
    if (plVar5 != (long *)0x0) {
      uVar6 = plVar5[1];
      uVar4 = param_1 - 1;
      if ((param_1 & uVar4) == 0) {
        uVar6 = uVar6 & uVar4;
      }
      else if (param_1 <= uVar6) {
        uVar9 = 0;
        if (param_1 != 0) {
          uVar9 = uVar6 / param_1;
        }
        uVar6 = uVar6 - uVar9 * param_1;
      }
      *(__hash_table<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::__unordered_map_hasher<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::hash<long_long>,std::equal_to<long_long>,true>,std::__unordered_map_equal<long_long,std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,std::equal_to<long_long>,std::hash<long_long>,true>,std::allocator<std::pair<long_long_const,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>>>
        **)((long)pvVar2 + uVar6 * 8) = this + 0x10;
      plVar7 = (long *)*plVar5;
      while (plVar7 != (long *)0x0) {
        uVar9 = plVar7[1];
        if ((param_1 & uVar4) == 0) {
          uVar9 = uVar9 & uVar4;
        }
        else if (param_1 <= uVar9) {
          uVar1 = 0;
          if (param_1 != 0) {
            uVar1 = uVar9 / param_1;
          }
          uVar9 = uVar9 - uVar1 * param_1;
        }
        plVar8 = plVar7;
        if (uVar9 != uVar6) {
          if (*(long *)((long)pvVar2 + uVar9 * 8) == 0) {
            *(long **)((long)pvVar2 + uVar9 * 8) = plVar5;
            uVar6 = uVar9;
          }
          else {
            *plVar5 = *plVar7;
            *plVar7 = **(undefined8 **)((long)pvVar2 + uVar9 * 8);
            **(long **)((long)pvVar2 + uVar9 * 8) = (long)plVar7;
            plVar8 = plVar5;
          }
        }
        plVar5 = plVar8;
        plVar7 = (long *)*plVar8;
      }
    }
  }
  return;
}



// ===== operator()[abi:nqe210106] @ 0x1000038cc =====

/* std::__hash_node_destructor<std::allocator<std::__hash_node<std::__hash_value_type<long long,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> >,
   void*> > >::operator()[abi:nqe210106](std::__hash_node<std::__hash_value_type<long long,
   std::array<std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx> >, 64ul> >,
   void*>*) */

void __thiscall
std::
__hash_node_destructor<std::allocator<std::__hash_node<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,void*>>>
::operator()[abi_nqe210106_
          (__hash_node_destructor<std::allocator<std::__hash_node<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,void*>>>
           *this,__hash_node *param_1)

{
  code *pcVar1;
  __hash_node *this_00;
  long lVar2;
  ulong unaff_x30;
  
  if (this[8] ==
      (__hash_node_destructor<std::allocator<std::__hash_node<std::__hash_value_type<long_long,std::array<std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>,64ul>>,void*>>>
       )0x1) {
    this_00 = param_1 + 0x210;
    lVar2 = -0x200;
    do {
      unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>::reset_abi_nqe210106_
                ((unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>> *)this_00,
                 (MTLConnectionCtx *)0x0);
      this_00 = this_00 + -8;
      lVar2 = lVar2 + 8;
    } while (lVar2 != 0);
  }
  else if (param_1 == (__hash_node *)0x0) {
    return;
  }
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) == 0) {
    operator_delete(param_1);
    return;
  }
                    /* WARNING: Does not return */
  pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100003938);
  (*pcVar1)();
}



// ===== reset[abi:nqe210106] @ 0x10000394c =====

/* std::unique_ptr<MTLConnectionCtx, std::default_delete<MTLConnectionCtx>
   >::reset[abi:nqe210106](MTLConnectionCtx*) */

void __thiscall
std::unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>>::reset_abi_nqe210106_
          (unique_ptr<MTLConnectionCtx,std::default_delete<MTLConnectionCtx>> *this,
          MTLConnectionCtx *param_1)

{
  code *pcVar1;
  MTLConnectionCtx *this_00;
  undefined8 uVar2;
  ulong unaff_x30;
  
  this_00 = *(MTLConnectionCtx **)this;
  *(MTLConnectionCtx **)this = param_1;
  if (this_00 == (MTLConnectionCtx *)0x0) {
    return;
  }
  uVar2 = MTLConnectionCtx::~MTLConnectionCtx(this_00);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100003990);
    (*pcVar1)();
  }
  operator_delete(uVar2,0x10a0c408e0e2187);
  return;
}



// ===== _OUTLINED_FUNCTION_5 @ 0x100003a10 =====

void _OUTLINED_FUNCTION_5(void)

{
  _dispatch_once(&MTLCompilerService::isProbGuardMallocEnabled()::onceToken,&___block_literal_global
                );
  return;
}



// ===== MTLCompilerSandboxExtensions @ 0x100003a5c =====

/* MTLSandboxExtensionContainer::MTLCompilerSandboxExtensions() */

undefined * MTLSandboxExtensionContainer::MTLCompilerSandboxExtensions(void)

{
  if ((__MergedGlobals & 1) == 0) {
    MTLCompilerSandboxExtensions();
  }
  return &DAT_10000c580;
}



// ===== ~MTLSandboxExtensionContainer @ 0x100003a94 =====

/* MTLSandboxExtensionContainer::~MTLSandboxExtensionContainer() */

void __thiscall
MTLSandboxExtensionContainer::~MTLSandboxExtensionContainer(MTLSandboxExtensionContainer *this)

{
  ~MTLSandboxExtensionContainer(this);
  return;
}



// ===== ~MTLSandboxExtensionContainer @ 0x100003a98 =====

/* MTLSandboxExtensionContainer::~MTLSandboxExtensionContainer() */

MTLSandboxExtensionContainer * __thiscall
MTLSandboxExtensionContainer::~MTLSandboxExtensionContainer(MTLSandboxExtensionContainer *this)

{
  void *pvVar1;
  MTLSandboxExtensionContainer *local_28;
  
  pvVar1 = *(void **)(this + 0x30);
  if (pvVar1 != (void *)0x0) {
    *(void **)(this + 0x38) = pvVar1;
    operator_delete(pvVar1);
  }
  pvVar1 = *(void **)(this + 0x18);
  if (pvVar1 != (void *)0x0) {
    *(void **)(this + 0x20) = pvVar1;
    operator_delete(pvVar1);
  }
  local_28 = this;
  std::vector<std::string,std::allocator<std::string>>::__destroy_vector::operator()[abi_nqe210106_
            ((__destroy_vector *)&local_28);
  return this;
}



// ===== setSandbox @ 0x100003af0 =====

/* MTLSandboxExtensionContainer::setSandbox(NSObject objcproto13OS_xpc_object*) */

byte __thiscall
MTLSandboxExtensionContainer::setSandbox(MTLSandboxExtensionContainer *this,NSObject *param_1)

{
  undefined *puVar1;
  NSObject *pNVar2;
  byte bVar3;
  undefined *local_70;
  undefined8 local_68;
  code *local_60;
  undefined *puStack_58;
  undefined8 *local_50;
  MTLSandboxExtensionContainer *pMStack_48;
  undefined8 local_40;
  undefined8 *local_38;
  undefined8 local_30;
  undefined1 local_28;
  
  if (param_1 == (NSObject *)0x0) {
    bVar3 = 1;
  }
  else {
    puVar1 = (undefined *)_xpc_get_type(param_1);
    if (puVar1 == PTR___xpc_type_array_1000083a0) {
      local_50 = &local_40;
      local_40 = 0;
      local_30 = 0x2020000000;
      local_28 = 1;
      local_70 = PTR___NSConcreteStackBlock_100008368;
      local_68 = 0xc2000000;
      local_60 = 
      ____ZN28MTLSandboxExtensionContainer10setSandboxEPU24objcproto13OS_xpc_object8NSObject_block_invoke
      ;
      puStack_58 = &___block_descriptor_48_e8_32r_e36_B24__0Q8__NSObject<OS_xpc_object>_16l;
      pMStack_48 = this;
      local_38 = local_50;
      _xpc_array_apply(param_1,&local_70);
      bVar3 = *(byte *)(local_38 + 3);
      __Block_object_dispose(&local_40,8);
    }
    else {
      pNVar2 = (NSObject *)_os_log_type_enabled(PTR___os_log_default_100008380,0x10);
      if ((int)pNVar2 != 0) {
        resetSandbox(pNVar2);
      }
      bVar3 = 0;
    }
  }
  return bVar3 & 1;
}



// ===== ____ZN28MTLSandboxExtensionContainer10setSandboxEPU24objcproto13OS_xpc_object8NSObject_block_invoke @ 0x100003c04 =====

undefined8
____ZN28MTLSandboxExtensionContainer10setSandboxEPU24objcproto13OS_xpc_object8NSObject_block_invoke
          (long param_1,undefined8 param_2,undefined8 param_3)

{
  int iVar1;
  undefined *puVar2;
  char *pcVar3;
  ulong uVar4;
  MTLSandboxExtensionContainer *this;
  
  this = *(MTLSandboxExtensionContainer **)(param_1 + 0x28);
  puVar2 = (undefined *)_xpc_get_type(param_3);
  if (puVar2 == PTR___xpc_type_string_1000083c8) {
    pcVar3 = (char *)_xpc_string_get_string_ptr(param_3);
    if ((pcVar3 != (char *)0x0) &&
       (uVar4 = MTLSandboxExtensionContainer::extendSandbox(this,pcVar3), (uVar4 & 1) != 0)) {
      return 1;
    }
  }
  else {
    iVar1 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
    if (iVar1 != 0) {
      ____ZN28MTLSandboxExtensionContainer12resetSandboxEPU24objcproto13OS_xpc_object8NSObject_block_invoke_cold_1
                (param_2);
    }
  }
  *(undefined1 *)(*(long *)(*(long *)(param_1 + 0x20) + 8) + 0x18) = 0;
  return 1;
}



// ===== extendSandbox @ 0x100003ca0 =====

/* MTLSandboxExtensionContainer::extendSandbox(char const*) */

undefined8 __thiscall
MTLSandboxExtensionContainer::extendSandbox(MTLSandboxExtensionContainer *this,char *param_1)

{
  ulong uVar1;
  code *pcVar2;
  int iVar3;
  size_t sVar4;
  long lVar5;
  void *pvVar6;
  undefined8 uVar7;
  _Unwind_Exception *exception_object;
  long *plVar8;
  ulong uVar9;
  undefined8 *puVar10;
  ulong uVar11;
  string *psVar12;
  void *pvVar13;
  undefined8 *puVar14;
  undefined8 *puVar15;
  long *plVar16;
  long *plVar17;
  long lVar18;
  undefined1 auVar19 [16];
  char *local_48;
  
  puVar10 = *(undefined8 **)this;
  lVar5 = *(long *)(this + 8) - (long)puVar10;
  local_48 = param_1;
  if (lVar5 != 0) {
    sVar4 = _strlen(param_1);
    lVar18 = 0;
    do {
      if ((long)*(char *)((long)puVar10 + 0x17) < 0) {
        if (sVar4 == puVar10[1]) {
          if (sVar4 == 0xffffffffffffffff) {
            std::string::__throw_out_of_range_abi_nqe210106_();
                    /* WARNING: Does not return */
            pcVar2 = (code *)SoftwareBreakpoint(1,0x100003f10);
            (*pcVar2)();
          }
          puVar14 = (undefined8 *)*puVar10;
          goto LAB_100003d24;
        }
      }
      else {
        puVar14 = puVar10;
        if (sVar4 == (long)*(char *)((long)puVar10 + 0x17)) {
LAB_100003d24:
          iVar3 = _memcmp(puVar14,param_1,sVar4);
          if (iVar3 == 0) {
            *(long *)(*(long *)(this + 0x18) + lVar18 * 8) =
                 *(long *)(*(long *)(this + 0x18) + lVar18 * 8) + 1;
            goto LAB_100003eec;
          }
        }
      }
      lVar18 = lVar18 + 1;
      puVar10 = puVar10 + 3;
    } while ((lVar5 >> 3) * -0x5555555555555555 - lVar18 != 0);
  }
  lVar5 = _sandbox_extension_consume(param_1);
  if (lVar5 == -1) {
    _NSLog(&cf_Failedtoconsumeextension__s);
    uVar7 = 0;
  }
  else {
    plVar8 = *(long **)(this + 0x40);
    plVar16 = *(long **)(this + 0x38);
    if (plVar16 < plVar8) {
      plVar17 = plVar16 + 1;
      *plVar16 = lVar5;
    }
    else {
      lVar18 = (long)plVar16 - *(long *)(this + 0x30);
      uVar1 = (lVar18 >> 3) + 1;
      if (uVar1 >> 0x3d != 0) {
        std::vector<std::string,std::allocator<std::string>>::__throw_length_error_abi_nqe210106_();
        goto LAB_100003f14;
      }
      uVar9 = (long)plVar8 - *(long *)(this + 0x30);
      uVar11 = (long)uVar9 >> 2;
      if (uVar11 <= uVar1) {
        uVar11 = uVar1;
      }
      if (0x7ffffffffffffff7 < uVar9) {
        uVar11 = 0x1fffffffffffffff;
      }
      auVar19 = std::__allocate_at_least_abi_nqe210106_<std::allocator<unsigned_long_long>>
                          ((allocator *)(this + 0x40),uVar11);
      plVar8 = (long *)(auVar19._0_8_ + lVar18);
      pvVar6 = *(void **)(this + 0x30);
      sVar4 = *(long *)(this + 0x38) - (long)pvVar6;
      pvVar13 = (void *)((long)plVar8 - sVar4);
      plVar17 = plVar8 + 1;
      *plVar8 = lVar5;
      _memcpy(pvVar13,pvVar6,sVar4);
      pvVar6 = *(void **)(this + 0x30);
      *(void **)(this + 0x30) = pvVar13;
      *(long **)(this + 0x38) = plVar17;
      *(long *)(this + 0x40) = auVar19._0_8_ + auVar19._8_8_ * 8;
      if (pvVar6 != (void *)0x0) {
        operator_delete(pvVar6);
      }
    }
    *(long **)(this + 0x38) = plVar17;
    psVar12 = *(string **)(this + 8);
    if (psVar12 < *(string **)(this + 0x10)) {
      std::allocator_traits<std::allocator<std::string>>::
      construct_abi_nqe210106_<std::string,char_const*&,0>
                ((allocator *)(this + 0x10),psVar12,&local_48);
      psVar12 = psVar12 + 0x18;
      *(string **)(this + 8) = psVar12;
    }
    else {
      psVar12 = std::vector<std::string,std::allocator<std::string>>::
                __emplace_back_slow_path<char_const*&>((char **)this);
    }
    puVar10 = *(undefined8 **)(this + 0x28);
    *(string **)(this + 8) = psVar12;
    puVar14 = *(undefined8 **)(this + 0x20);
    if (puVar14 < puVar10) {
      puVar15 = puVar14 + 1;
      *puVar14 = 1;
    }
    else {
      lVar18 = (long)puVar14 - *(long *)(this + 0x18);
      uVar1 = (lVar18 >> 3) + 1;
      if (uVar1 >> 0x3d != 0) {
LAB_100003f14:
        exception_object =
             (_Unwind_Exception *)
             std::vector<std::string,std::allocator<std::string>>::
             __throw_length_error_abi_nqe210106_();
        *(long *)(this + 8) = lVar18;
        __Unwind_Resume(exception_object);
                    /* WARNING: Subroutine does not return */
        ___clang_call_terminate();
      }
      uVar9 = (long)puVar10 - *(long *)(this + 0x18);
      uVar11 = (long)uVar9 >> 2;
      if (uVar11 <= uVar1) {
        uVar11 = uVar1;
      }
      if (0x7ffffffffffffff7 < uVar9) {
        uVar11 = 0x1fffffffffffffff;
      }
      auVar19 = std::__allocate_at_least_abi_nqe210106_<std::allocator<unsigned_long_long>>
                          ((allocator *)(this + 0x28),uVar11);
      puVar10 = (undefined8 *)(auVar19._0_8_ + lVar18);
      pvVar6 = *(void **)(this + 0x18);
      sVar4 = *(long *)(this + 0x20) - (long)pvVar6;
      pvVar13 = (void *)((long)puVar10 - sVar4);
      puVar15 = puVar10 + 1;
      *puVar10 = 1;
      _memcpy(pvVar13,pvVar6,sVar4);
      pvVar6 = *(void **)(this + 0x18);
      *(void **)(this + 0x18) = pvVar13;
      *(undefined8 **)(this + 0x20) = puVar15;
      *(long *)(this + 0x28) = auVar19._0_8_ + auVar19._8_8_ * 8;
      if (pvVar6 != (void *)0x0) {
        operator_delete(pvVar6);
      }
    }
    *(undefined8 **)(this + 0x20) = puVar15;
LAB_100003eec:
    uVar7 = 1;
  }
  return uVar7;
}



// ===== resetSandbox @ 0x100003f40 =====

/* MTLSandboxExtensionContainer::resetSandbox(NSObject objcproto13OS_xpc_object*) */

void __thiscall
MTLSandboxExtensionContainer::resetSandbox(MTLSandboxExtensionContainer *this,NSObject *param_1)

{
  undefined *puVar1;
  NSObject *pNVar2;
  undefined *local_48;
  undefined8 local_40;
  code *local_38;
  undefined *puStack_30;
  MTLSandboxExtensionContainer *local_28;
  
  if (param_1 != (NSObject *)0x0) {
    puVar1 = (undefined *)_xpc_get_type(param_1);
    if (puVar1 == PTR___xpc_type_array_1000083a0) {
      local_48 = PTR___NSConcreteStackBlock_100008368;
      local_40 = 0xc0000000;
      local_38 = 
      ____ZN28MTLSandboxExtensionContainer12resetSandboxEPU24objcproto13OS_xpc_object8NSObject_block_invoke
      ;
      puStack_30 = &___block_descriptor_40_e36_B24__0Q8__NSObject<OS_xpc_object>_16l;
      local_28 = this;
      _xpc_array_apply(param_1,&local_48);
    }
    else {
      pNVar2 = (NSObject *)_os_log_type_enabled(PTR___os_log_default_100008380,0x10);
      if ((int)pNVar2 != 0) {
        resetSandbox(pNVar2);
      }
    }
  }
  return;
}



// ===== ____ZN28MTLSandboxExtensionContainer12resetSandboxEPU24objcproto13OS_xpc_object8NSObject_block_invoke @ 0x100003ffc =====

/* WARNING: Removing unreachable block (ram,0x000100004198) */

undefined8
____ZN28MTLSandboxExtensionContainer12resetSandboxEPU24objcproto13OS_xpc_object8NSObject_block_invoke
          (long param_1,undefined8 param_2,undefined8 param_3)

{
  long lVar1;
  code *pcVar2;
  int iVar3;
  undefined *puVar4;
  char *pcVar5;
  size_t sVar6;
  undefined8 *puVar7;
  long lVar8;
  long *plVar9;
  ulong uVar10;
  long lVar11;
  undefined8 uVar12;
  undefined8 uVar13;
  
  plVar9 = *(long **)(param_1 + 0x20);
  puVar4 = (undefined *)_xpc_get_type(param_3);
  if (puVar4 == PTR___xpc_type_string_1000083c8) {
    pcVar5 = (char *)_xpc_string_get_string_ptr(param_3);
    if (pcVar5 != (char *)0x0) {
      lVar8 = *plVar9;
      lVar1 = plVar9[1] - lVar8;
      if (lVar1 != 0) {
        sVar6 = _strlen(pcVar5);
        lVar11 = 0;
        uVar10 = 0;
        do {
          puVar7 = (undefined8 *)(lVar8 + lVar11);
          if ((long)*(char *)((long)puVar7 + 0x17) < 0) {
            if (sVar6 == puVar7[1]) {
              if (sVar6 == 0xffffffffffffffff) {
                std::string::__throw_out_of_range_abi_nqe210106_();
                    /* WARNING: Does not return */
                pcVar2 = (code *)SoftwareBreakpoint(1,0x1000041d4);
                (*pcVar2)();
              }
              puVar7 = (undefined8 *)*puVar7;
              goto LAB_1000040d8;
            }
          }
          else if (sVar6 == (long)*(char *)((long)puVar7 + 0x17)) {
LAB_1000040d8:
            iVar3 = _memcmp(puVar7,pcVar5,sVar6);
            if (iVar3 == 0) {
              lVar8 = *(long *)(plVar9[3] + uVar10 * 8) + -1;
              *(long *)(plVar9[3] + uVar10 * 8) = lVar8;
              if (lVar8 != 0) {
                return 1;
              }
              _sandbox_extension_release(*(undefined8 *)(plVar9[6] + uVar10 * 8));
              lVar8 = plVar9[1];
              if (uVar10 < (lVar8 - *plVar9 >> 3) * -0x5555555555555555 - 1U) {
                puVar7 = (undefined8 *)(*plVar9 + lVar11);
                if (*(char *)((long)puVar7 + 0x17) < '\0') {
                  operator_delete((void *)*puVar7);
                }
                uVar13 = *(undefined8 *)(lVar8 + -0x10);
                uVar12 = *(undefined8 *)(lVar8 + -0x18);
                puVar7[2] = *(undefined8 *)(lVar8 + -8);
                puVar7[1] = uVar13;
                *puVar7 = uVar12;
                *(undefined1 *)(lVar8 + -1) = 0;
                *(undefined1 *)(lVar8 + -0x18) = 0;
                *(undefined8 *)(plVar9[3] + uVar10 * 8) = *(undefined8 *)(plVar9[4] + -8);
                *(undefined8 *)(plVar9[6] + uVar10 * 8) = *(undefined8 *)(plVar9[7] + -8);
                lVar8 = plVar9[1];
              }
              plVar9[1] = lVar8 + -0x18;
              plVar9[4] = plVar9[4] + -8;
              plVar9[7] = plVar9[7] + -8;
              return 1;
            }
          }
          uVar10 = uVar10 + 1;
          lVar11 = lVar11 + 0x18;
        } while ((lVar1 >> 3) * -0x5555555555555555 - uVar10 != 0);
      }
    }
  }
  else {
    iVar3 = _os_log_type_enabled(PTR___os_log_default_100008380,0x10);
    if (iVar3 != 0) {
      ____ZN28MTLSandboxExtensionContainer12resetSandboxEPU24objcproto13OS_xpc_object8NSObject_block_invoke_cold_1
                (param_2);
    }
  }
  return 1;
}



// ===== entry @ 0x100004648 =====

/* WARNING: Removing unreachable block (ram,0x0001000046b0) */

undefined8 entry(void)

{
  ulong uVar1;
  NSObject *pNVar2;
  MTLCompilerService *this;
  undefined8 uVar3;
  
  MTLCompilerService::getInstance();
  uVar1 = MTLCompilerService::initializeSandbox();
  if ((uVar1 & 1) != 0) {
    pNVar2 = (NSObject *)_xpc_main(main::$_0::__invoke);
    this = (MTLCompilerService *)MTLCompilerService::getInstance();
    uVar3 = MTLCompilerService::eventHandler(this,pNVar2);
    return uVar3;
  }
  return 1;
}



// ===== __invoke @ 0x100004680 =====

/* __invoke(NSObject objcproto13OS_xpc_object*) */

void main::$_0::__invoke(NSObject *param_1)

{
  code *pcVar1;
  MTLCompilerService *this;
  ulong unaff_x30;
  
  this = (MTLCompilerService *)MTLCompilerService::getInstance();
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x1000046b4);
    (*pcVar1)();
  }
  MTLCompilerService::eventHandler(this,param_1);
  return;
}



// ===== CompilerPluginInterface @ 0x1000046b8 =====

/* CompilerPluginInterface::CompilerPluginInterface(int) [clone .cold.1] */

void __thiscall
CompilerPluginInterface::CompilerPluginInterface(CompilerPluginInterface *this,int param_1)

{
  undefined4 local_30;
  CompilerPluginInterface *local_2c;
  long local_18;
  
  local_18 = *(long *)PTR____stack_chk_guard_100008370;
  local_30 = 0x8200102;
  local_2c = this;
  __os_log_fault_impl(0x100000000,PTR___os_log_default_100008380,0x11,
                      "Failed to dlopen MTLCompiler framework with error: %s",&local_30,0xc);
  if (*(long *)PTR____stack_chk_guard_100008370 == local_18) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ===== MTLCompilerServiceTimer @ 0x100004738 =====

/* MTLCompilerServiceTimer::MTLCompilerServiceTimer(unsigned int, bool, std::string const&, NSObject
   objcproto17OS_dispatch_queue* const&, void ( block_pointer)()) [clone .cold.1] */

void __thiscall
MTLCompilerServiceTimer::MTLCompilerServiceTimer
          (MTLCompilerServiceTimer *this,uint param_1,bool param_2,string *param_3,
          NSObject **param_4,_func_void *param_5)

{
  undefined4 local_30;
  MTLCompilerServiceTimer *local_2c;
  long local_18;
  
  local_18 = *(long *)PTR____stack_chk_guard_100008370;
  local_2c = *(MTLCompilerServiceTimer **)this;
  if (-1 < (char)this[0x17]) {
    local_2c = this;
  }
  local_30 = 0x8220102;
  __os_log_error_impl(0x100000000,PTR___os_log_default_100008380,0x10,
                      "Unable to create timer, exit %{public}s is disabled.",&local_30,0xc);
  if (*(long *)PTR____stack_chk_guard_100008370 == local_18) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ===== messageHandler @ 0x1000047c8 =====

/* MTLCompilerService::messageHandler(NSObject objcproto13OS_xpc_object*) [clone .cold.1] */

void MTLCompilerService::messageHandler(NSObject *param_1)

{
  _dispatch_once(&isProbGuardMallocEnabled()::onceToken,&___block_literal_global);
  return;
}



// ===== initializeSandbox @ 0x1000047cc =====

/* MTLCompilerService::initializeSandbox() [clone .cold.1] */

void MTLCompilerService::initializeSandbox(void)

{
  undefined1 in_ZR;
  undefined8 *puVar1;
  
  puVar1 = (undefined8 *)_OUTLINED_FUNCTION_2();
  _OUTLINED_FUNCTION_7(*puVar1,0x8220102);
  _OUTLINED_FUNCTION_0();
  _OUTLINED_FUNCTION_3();
  __os_log_error_impl();
  _OUTLINED_FUNCTION_1();
  if ((bool)in_ZR) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ===== initializeSandbox @ 0x100004820 =====

/* MTLCompilerService::initializeSandbox() [clone .cold.2] */

void MTLCompilerService::initializeSandbox(void)

{
  undefined1 in_ZR;
  int *piVar1;
  undefined8 local_28;
  
  _OUTLINED_FUNCTION_8();
  piVar1 = ___error();
  _strerror(*piVar1);
  _OUTLINED_FUNCTION_0();
  _OUTLINED_FUNCTION_3();
  __os_log_error_impl();
  _OUTLINED_FUNCTION_3(local_28);
  if ((bool)in_ZR) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ===== initializeSandbox @ 0x10000489c =====

/* MTLCompilerService::initializeSandbox() [clone .cold.3] */

void MTLCompilerService::initializeSandbox(void)

{
  undefined1 in_ZR;
  int *piVar1;
  undefined8 local_28;
  
  _OUTLINED_FUNCTION_8();
  piVar1 = ___error();
  _strerror(*piVar1);
  _OUTLINED_FUNCTION_0();
  _OUTLINED_FUNCTION_3();
  __os_log_error_impl();
  _OUTLINED_FUNCTION_3(local_28);
  if ((bool)in_ZR) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ===== errorHandler @ 0x100004918 =====

/* MTLCompilerService::errorHandler(NSObject objcproto13OS_xpc_object*) [clone .cold.1] */

void MTLCompilerService::errorHandler(NSObject *param_1)

{
  undefined1 uVar1;
  long extraout_x1;
  
  _OUTLINED_FUNCTION_2();
  uVar1 = extraout_x1 == 0;
  _OUTLINED_FUNCTION_7(0x8220202);
  _OUTLINED_FUNCTION_0();
  _OUTLINED_FUNCTION_3();
  __os_log_error_impl();
  _OUTLINED_FUNCTION_1();
  if ((bool)uVar1) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ===== errorHandler @ 0x100004984 =====

/* MTLCompilerService::errorHandler(NSObject objcproto13OS_xpc_object*) [clone .cold.2] */

void MTLCompilerService::errorHandler(NSObject *param_1)

{
  undefined1 in_ZR;
  
  _OUTLINED_FUNCTION_2();
  _OUTLINED_FUNCTION_7(0x8220102);
  _OUTLINED_FUNCTION_0();
  _OUTLINED_FUNCTION_3();
  __os_log_error_impl();
  _OUTLINED_FUNCTION_1();
  if ((bool)in_ZR) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ===== errorHandler @ 0x1000049d4 =====

/* MTLCompilerService::errorHandler(NSObject objcproto13OS_xpc_object*) [clone .cold.3] */

void MTLCompilerService::errorHandler(NSObject *param_1)

{
  undefined1 in_ZR;
  
  _OUTLINED_FUNCTION_2();
  _OUTLINED_FUNCTION_7(0x8220102);
  _OUTLINED_FUNCTION_0();
  _OUTLINED_FUNCTION_3();
  __os_log_error_impl();
  _OUTLINED_FUNCTION_1();
  if ((bool)in_ZR) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ===== errorHandler @ 0x100004a24 =====

/* MTLCompilerService::errorHandler(NSObject objcproto13OS_xpc_object*) [clone .cold.4] */

void MTLCompilerService::errorHandler(NSObject *param_1)

{
  undefined1 in_ZR;
  
  _OUTLINED_FUNCTION_2();
  _OUTLINED_FUNCTION_7(0x8200102);
  _OUTLINED_FUNCTION_0();
  _OUTLINED_FUNCTION_3();
  __os_log_error_impl();
  _OUTLINED_FUNCTION_1();
  if ((bool)in_ZR) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ===== ____ZN18MTLCompilerService12eventHandlerEPU24objcproto13OS_xpc_object8NSObject_block_invoke.cold.1 @ 0x100004a74 =====

void ____ZN18MTLCompilerService12eventHandlerEPU24objcproto13OS_xpc_object8NSObject_block_invoke_cold_1
               (void)

{
  undefined1 in_ZR;
  
  _OUTLINED_FUNCTION_2();
  _xpc_type_get_name();
  _OUTLINED_FUNCTION_0();
  _OUTLINED_FUNCTION_3();
  __os_log_error_impl();
  _OUTLINED_FUNCTION_1();
  if ((bool)in_ZR) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ===== GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS @ 0x100004acc =====

/* MTLEnvVarAggregator::GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS(bool, int) [clone .cold.1] */

void MTLEnvVarAggregator::GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS(bool param_1,int param_2)

{
  code *pcVar1;
  int iVar2;
  ulong unaff_x30;
  
  iVar2 = ___cxa_guard_acquire(&GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS(bool,int)::ev,param_2);
  if (iVar2 == 0) {
    return;
  }
  GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS(bool,int)::ev = _getenv("MTL_IDLE_EXIT_TIMEOUT_SECONDS");
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100004b18);
    (*pcVar1)();
  }
  ___cxa_guard_release(&GET_MTL_IDLE_EXIT_TIMEOUT_SECONDS(bool,int)::ev);
  return;
}



// ===== GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS @ 0x100004b24 =====

/* MTLEnvVarAggregator::GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS(bool, int) [clone .cold.1] */

void MTLEnvVarAggregator::GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS(bool param_1,int param_2)

{
  code *pcVar1;
  int iVar2;
  ulong unaff_x30;
  
  iVar2 = ___cxa_guard_acquire(&GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS(bool,int)::ev,param_2);
  if (iVar2 == 0) {
    return;
  }
  GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS(bool,int)::ev = _getenv("MTL_HANG_TIMER_LENGTH_IN_SECONDS");
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100004b70);
    (*pcVar1)();
  }
  ___cxa_guard_release(&GET_MTL_HANG_TIMER_LENGTH_IN_SECONDS(bool,int)::ev);
  return;
}



// ===== MTLCompilerSandboxExtensions @ 0x100004b7c =====

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* MTLSandboxExtensionContainer::MTLCompilerSandboxExtensions() [clone .cold.1] */

void MTLSandboxExtensionContainer::MTLCompilerSandboxExtensions(void)

{
  code *pcVar1;
  int iVar2;
  ulong unaff_x30;
  
  iVar2 = ___cxa_guard_acquire(&__MergedGlobals);
  if (iVar2 == 0) {
    return;
  }
  DAT_10000c5c0 = 0;
  uRam000000010000c5b8 = 0;
  _DAT_10000c5b0 = 0;
  uRam000000010000c5a8 = 0;
  _DAT_10000c5a0 = 0;
  uRam000000010000c598 = 0;
  _DAT_10000c590 = 0;
  uRam000000010000c588 = 0;
  _DAT_10000c580 = 0;
  ___cxa_atexit(~MTLSandboxExtensionContainer,&DAT_10000c580,0x100000000);
  if (((unaff_x30 ^ unaff_x30 << 1) >> 0x3e & 1) != 0) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0xc471,0x100004bf4);
    (*pcVar1)();
  }
  ___cxa_guard_release(&__MergedGlobals);
  return;
}



// ===== resetSandbox @ 0x100004c04 =====

/* MTLSandboxExtensionContainer::resetSandbox(NSObject objcproto13OS_xpc_object*) [clone .cold.1] */

void MTLSandboxExtensionContainer::resetSandbox(NSObject *param_1)

{
  _OUTLINED_FUNCTION_0();
  _OUTLINED_FUNCTION_3();
  __os_log_error_impl();
  return;
}



// ===== ____ZN28MTLSandboxExtensionContainer12resetSandboxEPU24objcproto13OS_xpc_object8NSObject_block_invoke.cold.1 @ 0x100004c3c =====

void ____ZN28MTLSandboxExtensionContainer12resetSandboxEPU24objcproto13OS_xpc_object8NSObject_block_invoke_cold_1
               (void)

{
  undefined1 in_ZR;
  
  _OUTLINED_FUNCTION_2();
  _OUTLINED_FUNCTION_0();
  _OUTLINED_FUNCTION_3();
  __os_log_error_impl();
  _OUTLINED_FUNCTION_1();
  if ((bool)in_ZR) {
    return;
  }
                    /* WARNING: Subroutine does not return */
  ___stack_chk_fail();
}



// ===== __release_weak @ 0x100004d40 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* std::__shared_weak_count::__release_weak() */

void std::__shared_weak_count::__release_weak(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100004d4c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR___release_weak_1000082d0)();
  return;
}



// ===== operator.delete @ 0x100004dd0 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* operator delete(void*, std::__type_descriptor_t) */

void operator_delete(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100004ddc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR_operator_delete_100008358)();
  return;
}



// ===== operator.new @ 0x100004de0 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* operator new(unsigned long, std::__type_descriptor_t) */

void * operator_new(void)

{
  void *pvVar1;
  
                    /* WARNING: Could not recover jumptable at 0x000100004dec. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  pvVar1 = (void *)(*(code *)PTR_operator_new_100008360)();
  return pvVar1;
}



// ===== ___cxa_guard_release @ 0x100004e50 =====

void ___cxa_guard_release(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100004e5c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR____cxa_guard_release_100008338)();
  return;
}



// ===== _dispatch_activate @ 0x100004f20 =====

void _dispatch_activate(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100004f2c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__dispatch_activate_100008080)();
  return;
}



// ===== _dispatch_once @ 0x100004f30 =====

void _dispatch_once(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100004f3c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__dispatch_once_100008088)();
  return;
}



// ===== _dispatch_queue_create @ 0x100004f40 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

dispatch_queue_t _dispatch_queue_create(char *label,dispatch_queue_attr_t attr)

{
  dispatch_queue_t pdVar1;
  
                    /* WARNING: Could not recover jumptable at 0x000100004f4c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  pdVar1 = (dispatch_queue_t)(*(code *)PTR__dispatch_queue_create_100008090)();
  return pdVar1;
}



// ===== _dispatch_release @ 0x100004f50 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

void _dispatch_release(dispatch_object_t object)

{
                    /* WARNING: Could not recover jumptable at 0x000100004f5c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__dispatch_release_100008098)();
  return;
}



// ===== _dispatch_resume @ 0x100004f60 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

void _dispatch_resume(dispatch_object_t object)

{
                    /* WARNING: Could not recover jumptable at 0x000100004f6c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__dispatch_resume_1000080a0)();
  return;
}



// ===== _dispatch_source_cancel @ 0x100004f70 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

void _dispatch_source_cancel(dispatch_source_t source)

{
                    /* WARNING: Could not recover jumptable at 0x000100004f7c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__dispatch_source_cancel_1000080a8)();
  return;
}



// ===== _dispatch_source_create @ 0x100004f80 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

dispatch_source_t
_dispatch_source_create
          (dispatch_source_type_t type,uintptr_t handle,ulong mask,dispatch_queue_t queue)

{
  dispatch_source_t pdVar1;
  
                    /* WARNING: Could not recover jumptable at 0x000100004f8c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  pdVar1 = (dispatch_source_t)(*(code *)PTR__dispatch_source_create_1000080b0)();
  return pdVar1;
}



// ===== _dispatch_source_set_event_handler @ 0x100004f90 =====

void _dispatch_source_set_event_handler(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100004f9c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__dispatch_source_set_event_handler_1000080b8)();
  return;
}



// ===== _dispatch_source_set_timer @ 0x100004fa0 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

void _dispatch_source_set_timer
               (dispatch_source_t source,dispatch_time_t start,uint64_t interval,uint64_t leeway)

{
                    /* WARNING: Could not recover jumptable at 0x000100004fac. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__dispatch_source_set_timer_1000080c0)();
  return;
}



// ===== _dispatch_suspend @ 0x100004fb0 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

void _dispatch_suspend(dispatch_object_t object)

{
                    /* WARNING: Could not recover jumptable at 0x000100004fbc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__dispatch_suspend_1000080c8)();
  return;
}



// ===== _dispatch_time @ 0x100004fc0 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

dispatch_time_t _dispatch_time(dispatch_time_t when,int64_t delta)

{
  dispatch_time_t dVar1;
  
                    /* WARNING: Could not recover jumptable at 0x000100004fcc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  dVar1 = (*(code *)PTR__dispatch_time_1000080d0)();
  return dVar1;
}



// ===== _dlclose @ 0x100004fd0 =====

void _dlclose(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100004fdc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__dlclose_1000080d8)();
  return;
}



// ===== _dlopen @ 0x100004ff0 =====

void _dlopen(void)

{
                    /* WARNING: Could not recover jumptable at 0x000100004ffc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__dlopen_1000080e8)();
  return;
}



// ===== _pthread_cond_init @ 0x1000050c0 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

int _pthread_cond_init(pthread_cond_t *param_1,pthread_condattr_t *param_2)

{
  int iVar1;
  
                    /* WARNING: Could not recover jumptable at 0x0001000050cc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  iVar1 = (*(code *)PTR__pthread_cond_init_100008150)((int)param_1);
  return iVar1;
}



// ===== _pthread_mutex_init @ 0x1000050f0 =====

/* WARNING: Unknown calling convention -- yet parameter storage is locked */

int _pthread_mutex_init(pthread_mutex_t *param_1,pthread_mutexattr_t *param_2)

{
  int iVar1;
  
                    /* WARNING: Could not recover jumptable at 0x0001000050fc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  iVar1 = (*(code *)PTR__pthread_mutex_init_100008168)((int)param_1);
  return iVar1;
}



// ===== _sandbox_extension_consume @ 0x100005130 =====

void _sandbox_extension_consume(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000513c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__sandbox_extension_consume_100008188)();
  return;
}



// ===== _sandbox_extension_release @ 0x100005140 =====

void _sandbox_extension_release(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000514c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__sandbox_extension_release_100008190)();
  return;
}



// ===== _sandbox_init_with_parameters @ 0x100005150 =====

void _sandbox_init_with_parameters(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000515c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__sandbox_init_with_parameters_100008198)();
  return;
}



// ===== _xpc_array_apply @ 0x1000051d0 =====

void _xpc_array_apply(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000051dc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_array_apply_1000081d8)();
  return;
}



// ===== _xpc_connection_resume @ 0x1000051e0 =====

void _xpc_connection_resume(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000051ec. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_resume_1000081e0)();
  return;
}



// ===== _xpc_connection_send_message @ 0x1000051f0 =====

void _xpc_connection_send_message(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000051fc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_send_message_1000081e8)();
  return;
}



// ===== _xpc_connection_set_event_handler @ 0x100005200 =====

void _xpc_connection_set_event_handler(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000520c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_set_event_handler_1000081f0)();
  return;
}



// ===== _xpc_connection_set_target_queue @ 0x100005210 =====

void _xpc_connection_set_target_queue(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000521c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_connection_set_target_queue_1000081f8)();
  return;
}



// ===== _xpc_copy_description @ 0x100005220 =====

void _xpc_copy_description(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000522c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_copy_description_100008200)();
  return;
}



// ===== _xpc_data_create @ 0x100005230 =====

void _xpc_data_create(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000523c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_data_create_100008208)();
  return;
}



// ===== _xpc_data_get_bytes_ptr @ 0x100005240 =====

void _xpc_data_get_bytes_ptr(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000524c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_data_get_bytes_ptr_100008210)();
  return;
}



// ===== _xpc_data_get_length @ 0x100005250 =====

void _xpc_data_get_length(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000525c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_data_get_length_100008218)();
  return;
}



// ===== _xpc_dictionary_create_reply @ 0x100005260 =====

void _xpc_dictionary_create_reply(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000526c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_create_reply_100008220)();
  return;
}



// ===== _xpc_dictionary_get_remote_connection @ 0x100005270 =====

void _xpc_dictionary_get_remote_connection(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000527c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_get_remote_connection_100008228)();
  return;
}



// ===== _xpc_dictionary_get_string @ 0x100005280 =====

void _xpc_dictionary_get_string(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000528c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_get_string_100008230)();
  return;
}



// ===== _xpc_dictionary_get_uint64 @ 0x100005290 =====

void _xpc_dictionary_get_uint64(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000529c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_get_uint64_100008238)();
  return;
}



// ===== _xpc_dictionary_get_value @ 0x1000052a0 =====

void _xpc_dictionary_get_value(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000052ac. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_get_value_100008240)();
  return;
}



// ===== _xpc_dictionary_set_bool @ 0x1000052b0 =====

void _xpc_dictionary_set_bool(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000052bc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_set_bool_100008248)();
  return;
}



// ===== _xpc_dictionary_set_string @ 0x1000052c0 =====

void _xpc_dictionary_set_string(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000052cc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_set_string_100008250)();
  return;
}



// ===== _xpc_dictionary_set_uint64 @ 0x1000052d0 =====

void _xpc_dictionary_set_uint64(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000052dc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_set_uint64_100008258)();
  return;
}



// ===== _xpc_dictionary_set_value @ 0x1000052e0 =====

void _xpc_dictionary_set_value(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000052ec. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_dictionary_set_value_100008260)();
  return;
}



// ===== _xpc_fd_dup @ 0x1000052f0 =====

void _xpc_fd_dup(void)

{
                    /* WARNING: Could not recover jumptable at 0x0001000052fc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_fd_dup_100008268)();
  return;
}



// ===== _xpc_get_type @ 0x100005300 =====

void _xpc_get_type(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000530c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_get_type_100008270)();
  return;
}



// ===== _xpc_main @ 0x100005310 =====

void _xpc_main(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000531c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_main_100008278)();
  return;
}



// ===== _xpc_release @ 0x100005320 =====

void _xpc_release(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000532c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_release_100008280)();
  return;
}



// ===== _xpc_string_get_string_ptr @ 0x100005330 =====

void _xpc_string_get_string_ptr(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000533c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_string_get_string_ptr_100008288)();
  return;
}



// ===== _xpc_type_get_name @ 0x100005340 =====

void _xpc_type_get_name(void)

{
                    /* WARNING: Could not recover jumptable at 0x00010000534c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*(code *)PTR__xpc_type_get_name_100008290)();
  return;
}



// ===== __get_deleter @ 0x100020010 =====

/* WARNING: Control flow encountered bad instruction data */
/* WARNING: Unknown calling convention -- yet parameter storage is locked */
/* std::__shared_weak_count::__get_deleter(std::type_info const&) const */

void std::__shared_weak_count::__get_deleter(type_info *param_1)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ===== ~length_error @ 0x100020018 =====

/* WARNING: Control flow encountered bad instruction data */
/* std::length_error::~length_error() */

void __thiscall std::length_error::~length_error(length_error *this)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ===== ~out_of_range @ 0x100020020 =====

/* WARNING: Control flow encountered bad instruction data */
/* std::out_of_range::~out_of_range() */

void __thiscall std::out_of_range::~out_of_range(out_of_range *this)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// ===== ~bad_array_new_length @ 0x100020028 =====

/* WARNING: Control flow encountered bad instruction data */
/* std::bad_array_new_length::~bad_array_new_length() */

void __thiscall std::bad_array_new_length::~bad_array_new_length(bad_array_new_length *this)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



