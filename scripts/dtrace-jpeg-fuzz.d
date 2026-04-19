#!/usr/sbin/dtrace -s
/*
 * dtrace-jpeg-fuzz.d — trace AppleJPEGDriver activity leading up to panic
 *
 * Usage on Neo #2:
 *   sudo dtrace -s dtrace-jpeg-fuzz.d -o /tmp/jpeg-trace.log
 *   (in another window: run jpeg_fuzz)
 *
 * After panic reboot, pull /tmp/jpeg-trace.log.
 *
 * Goal: identify which IOKit external-method selector + which internal
 * driver function were active when the UAF fires. The panic tail will
 * be the last thing in this log.
 */

#pragma D option quiet
#pragma D option bufsize=64m
#pragma D option switchrate=10hz
#pragma D option destructive
#pragma D option flowindent

BEGIN
{
    printf("=== jpeg-fuzz trace started at %Y ===\n", walltimestamp);
    printf("Watching: AppleJPEGDriver entries, IOKit externalMethod, kalloc.6144\n\n");
}

/*
 * (1) Every IOUserClient::externalMethod dispatch.
 * This is the kernel entry point for IOConnectCallMethod / IOConnectCallStructMethod.
 * arg2 is the selector number — the first thing we want to minimize around.
 */
fbt::*IOUserClient*externalMethod*:entry
/execname == "jpeg_fuzz"/
{
    printf("[%Y] EXT_METHOD pid=%d selector=%d this=%p args=%p\n",
        walltimestamp, pid, arg2, arg0, arg3);
}

/*
 * (2) Every AppleJPEGDriver function entry.
 * Aggregate counts so we can rank which functions fired before panic.
 */
fbt:com.apple.driver.AppleJPEGDriver::entry
{
    @func_count[probefunc] = count();
    self->last_jpeg_func = probefunc;
}

/*
 * (3) Log every JPEG function entry from jpeg_fuzz with timestamp.
 * More verbose — generates a lot of output but lets us reconstruct the
 * exact call sequence leading to the panic.
 */
fbt:com.apple.driver.AppleJPEGDriver::entry
/execname == "jpeg_fuzz"/
{
    printf("[%Y] JPEG %s (arg0=%p arg1=%p arg2=%p)\n",
        walltimestamp, probefunc, arg0, arg1, arg2);
}

/*
 * (4) Special focus on set_pointers — a strong UAF candidate based on name.
 */
fbt:com.apple.driver.AppleJPEGDriver:*set_pointers*:entry
{
    printf("[%Y] *** SET_POINTERS this=%p setup_t=%p ***\n",
        walltimestamp, arg0, arg1);
    stack(8);
    ustack(8);
}

/*
 * (5) Track IOMemoryDescriptor alloc/free — 6144-byte zone implicated by panic
 */
fbt::IOMemoryDescriptor_withOptions:entry,
fbt::IOMemoryDescriptor_free:entry
/execname == "jpeg_fuzz"/
{
    printf("[%Y] IOMD %s this=%p\n", walltimestamp, probefunc, arg0);
}

/*
 * (6) kalloc_ext_6144 — where the UAF happened
 * zalloc, zfree with the 6144 zone
 */
fbt::zalloc*:entry, fbt::zfree*:entry
/execname == "jpeg_fuzz"/
{
    @zone_ops[probefunc] = count();
}

/*
 * (7) Panic path — log immediately before system dies
 */
fbt::panic:entry
{
    printf("\n\n=== PANIC ENTRY at %Y ===\n", walltimestamp);
    printf("last_jpeg_func=%s\n", self->last_jpeg_func);
    printf("panicstring=%s\n", stringof(arg0));
    stack(20);
    ustack(10);
}

fbt::panic_with_options:entry
{
    printf("\n\n=== PANIC_WITH_OPTIONS at %Y ===\n", walltimestamp);
    stack(20);
}

/*
 * (8) Kernel data abort (this is what fires for V-047b — ESR 0x96000007)
 */
fbt::sleh_synchronous:entry
{
    printf("[%Y] SLEH_SYNC (abort/fault handler)\n", walltimestamp);
    stack(15);
}

/*
 * Cleanup summary — only reached if the fuzzer stops cleanly (no panic)
 */
END
{
    printf("\n\n=== jpeg-fuzz trace ended at %Y ===\n", walltimestamp);
    printf("\nTOP JPEG FUNCTIONS BY CALL COUNT:\n");
    printa(@func_count);
    printf("\nZONE OPERATIONS:\n");
    printa(@zone_ops);
}
