#!/usr/sbin/dtrace -s
/*
 * dtrace-jpeg-minimal.d — lightweight trace for V-047b UAF
 * Only traces the crash-path functions to minimize overhead.
 */

#pragma D option quiet
#pragma D option bufsize=16m
#pragma D option switchrate=100hz

BEGIN
{
    printf("=== minimal jpeg trace started at %Y ===\n", walltimestamp);
}

/* startDecoderExt — the selector 4 handler where UAF lives */
fbt:com.apple.driver.AppleJPEGDriver:_ZN15AppleJPEGDriver15startDecoderExtEP27_AppleJPEGDriverIOStructExtS1_P8ipc_portP12IOUserClientP4task:entry
{
    printf("[%Y] startDecoderExt in=%p out=%p\n", walltimestamp, arg1, arg2);
}

fbt:com.apple.driver.AppleJPEGDriver:_ZN15AppleJPEGDriver15startDecoderExtEP27_AppleJPEGDriverIOStructExtS1_P8ipc_portP12IOUserClientP4task:return
{
    printf("[%Y] startDecoderExt ret=%d\n", walltimestamp, arg1);
}

/* startDecoder — selector 2 */
fbt:com.apple.driver.AppleJPEGDriver:_ZN15AppleJPEGDriver12startDecoderEP24_AppleJPEGDriverIOStructS1_P8ipc_portP12IOUserClientP4task:entry
{
    printf("[%Y] startDecoder in=%p out=%p\n", walltimestamp, arg1, arg2);
}

/* set_pointers — UAF candidate */
fbt:com.apple.driver.AppleJPEGDriver:_ZN26AppleJPEGWrapperControlV1422ajpeg_drv_set_pointersEP13ajpeg_setup_t:entry
{
    printf("[%Y] set_pointers setup=%p\n", walltimestamp, arg1);
}

/* turnOnJPEGHW — called on connection setup */
fbt:com.apple.driver.AppleJPEGDriver:_ZN15AppleJPEGDriver18turnOnJPEGHW_gatedEP25AppleJPEGDriverUserClientPj:entry
{
    printf("[%Y] turnOnJPEGHW_gated client=%p\n", walltimestamp, arg1);
}

END
{
    printf("\n=== trace ended at %Y ===\n", walltimestamp);
}
