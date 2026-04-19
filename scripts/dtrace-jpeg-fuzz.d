#!/usr/sbin/dtrace -s
/*
 * dtrace-jpeg-fuzz.d — trace AppleJPEGDriver activity leading up to panic
 *
 * Usage on Neo #2:
 *   sudo dtrace -s dtrace-jpeg-fuzz.d -o ~/jpeg-trace.log
 *   (in another window: run jpeg_fuzz_neo2)
 *
 * After panic reboot, pull ~/jpeg-trace.log.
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
    printf("Watching: AppleJPEGDriver entries, IOKit externalMethod, zalloc/zfree\n\n");
}

/*
 * (1) Every AppleJPEGDriver function entry.
 * Uses the kext module name which matches fbt probe listing.
 */
fbt:com.apple.driver.AppleJPEGDriver::entry
{
    @func_count[probefunc] = count();
    self->last_jpeg_func = probefunc;
}

/*
 * (2) Log every JPEG function entry from jpeg_fuzz with timestamp.
 */
fbt:com.apple.driver.AppleJPEGDriver::entry
/execname == "jpeg_fuzz_neo2" || execname == "jpeg_fuzz"/
{
    printf("[%Y] JPEG %s (arg0=%p arg1=%p arg2=%p)\n",
        walltimestamp, probefunc, arg0, arg1, arg2);
}

/*
 * (3) startDecoderExt — the selector 4 handler where the UAF lives
 */
fbt:com.apple.driver.AppleJPEGDriver:_ZN15AppleJPEGDriver15startDecoderExtEP27_AppleJPEGDriverIOStructExtS1_P8ipc_portP12IOUserClientP4task:entry
{
    printf("[%Y] *** startDecoderExt this=%p in_struct=%p out_struct=%p port=%p ***\n",
        walltimestamp, arg0, arg1, arg2, arg3);
    stack(8);
}

/*
 * (4) set_pointers — UAF candidate
 */
fbt:com.apple.driver.AppleJPEGDriver:_ZN26AppleJPEGWrapperControlV1422ajpeg_drv_set_pointersEP13ajpeg_setup_t:entry
{
    printf("[%Y] *** SET_POINTERS this=%p setup_t=%p ***\n",
        walltimestamp, arg0, arg1);
    stack(8);
}

/*
 * (5) Track zalloc/zfree from jpeg_fuzz — kalloc.6144 implicated by panic
 */
fbt::*zalloc*:entry, fbt::*zfree*:entry
/execname == "jpeg_fuzz_neo2" || execname == "jpeg_fuzz"/
{
    @zone_ops[probefunc] = count();
}

/*
 * (6) newUserClient and clientClosed — connection lifecycle
 */
fbt:com.apple.driver.AppleJPEGDriver:_ZN15AppleJPEGDriver13newUserClientEP4taskPvjP12OSDictionaryPP12IOUserClient:entry
{
    printf("[%Y] newUserClient task=%p type=%d\n", walltimestamp, arg0, arg2);
}

fbt:com.apple.driver.AppleJPEGDriver:_ZN15AppleJPEGDriver12clientClosedEP25AppleJPEGDriverUserClient:entry
{
    printf("[%Y] clientClosed client=%p\n", walltimestamp, arg1);
}

/*
 * (7) Panic path — panic() is in the kernel fileset, not visible to fbt
 * on Apple Silicon. Use the trapping policy trap as a proxy for fatal paths.
 */
fbt::*panic_trapping_policy*trap*:entry
{
    printf("\n\n=== TRAPPING POLICY TRAP at %Y ===\n", walltimestamp);
    printf("last_jpeg_func=%s\n", self->last_jpeg_func);
    stack(20);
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
