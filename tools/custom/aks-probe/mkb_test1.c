#include <dlfcn.h>
#include <stdio.h>
#include <stdint.h>

int main(void) {
    printf("Loading MobileKeyBag...\n");
    void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_NOW);
    if (!mkb) { printf("FAIL: %s\n", dlerror()); return 1; }
    printf("Loaded.\n");
    
    typedef int32_t (*fn_t)(void);
    fn_t f = (fn_t)dlsym(mkb, "MKBGetDeviceLockState");
    if (!f) { printf("Symbol not found\n"); return 1; }
    printf("Symbol found at %p, calling...\n", f);
    int32_t r = f();
    printf("Result: %d\n", r);
    return 0;
}
