// aks_hook.c - Dylib that interposes IOConnectCall* to log selectors
#include <stdio.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>

kern_return_t hooked_IOConnectCallMethod(
    mach_port_t conn, uint32_t sel,
    const uint64_t *si, uint32_t sic,
    const void *sti, size_t stic,
    uint64_t *so, uint32_t *soc,
    void *sto, size_t *stoc) {
    
    fprintf(stderr, "[HOOK] IOConnectCallMethod sel=%u inCnt=%u inStructSz=%zu\n",
            sel, sic, stic);
    if (si && sic > 0) {
        fprintf(stderr, "[HOOK]   scalars_in: ");
        for (uint32_t i = 0; i < sic && i < 8; i++)
            fprintf(stderr, "%llu ", si[i]);
        fprintf(stderr, "\n");
    }
    
    return IOConnectCallMethod(conn, sel, si, sic, sti, stic, so, soc, sto, stoc);
}

kern_return_t hooked_IOConnectCallStructMethod(
    mach_port_t conn, uint32_t sel,
    const void *sti, size_t stic,
    void *sto, size_t *stoc) {
    
    fprintf(stderr, "[HOOK] IOConnectCallStructMethod sel=%u inStructSz=%zu outStructSz=%zu\n",
            sel, stic, stoc ? *stoc : 0);
    
    return IOConnectCallStructMethod(conn, sel, sti, stic, sto, stoc);
}

__attribute__((used)) static struct {
    const void *r; const void *o;
} _interpose[] __attribute__((section("__DATA,__interpose"))) = {
    { hooked_IOConnectCallMethod, IOConnectCallMethod },
    { hooked_IOConnectCallStructMethod, IOConnectCallStructMethod },
};
