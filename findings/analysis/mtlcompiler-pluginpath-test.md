# MTLCompilerService pluginPath Analysis

## Date: 2026-04-22
## Priority: HIGH — root code execution path identified

## Summary

The MTLCompilerService `pluginPath` XPC key is processed by the root service through `MTLCompilerPluginInterface::init`, which validates the path against a `validPathPrefixes` array before attempting dlopen. Invalid paths cause abort() — the service crashes rather than gracefully rejecting.

## Valid Path Prefixes (from strings analysis)

| Prefix | Protection | Writable By |
|--------|-----------|-------------|
| `/Library/Frameworks` | root:wheel, sunlnk, NOT SIP | root |
| `/System/Library/Frameworks` | SSV (Signed System Volume) | nobody (sealed) |
| `/usr/lib/gcc` | does not exist | N/A |

## Attack Chain

1. Attacker has root access (via any root escalation primitive)
2. Creates a framework bundle at `/Library/Frameworks/Evil.framework/Evil`
3. Sends XPC message to `com.apple.MTLCompilerService` with `pluginPath` set to `/Library/Frameworks/Evil.framework/Evil`
4. MTLCompilerPluginInterface::init validates prefix → passes (matches `/Library/Frameworks`)
5. Service calls dlopen on the attacker's library
6. Attacker code executes in the context of MTLCompilerService (root, unsandboxed, hardened-process only)

## Significance

- **Post-root persistence**: planted framework survives reboots, loaded on demand by any Metal compilation
- **NOT exploitable from unprivileged**: requires root to write to `/Library/Frameworks/`
- **Code signing**: unknown whether dlopen checks code signature on the loaded library. The service has `hardened-process` but NOT `library-validation`. Needs testing.
- **Cross-platform**: same binary on Neo and Air

## Crash Reports

5 MTLCompilerService crashes captured in `artifacts/mtl-crashes/` from probe testing:
- 3 from initial XPC protocol testing (PAC_FAIL, SIGABRT, SIGSEGV)
- 2 from pluginPath testing (abort in MTLCompilerPluginInterface::init)

## Next Steps

- [ ] Verify: does the dlopen check code signature? If not, unsigned dylib loads as root
- [ ] Test with a signed framework in /Library/Frameworks/ — does it load?
- [ ] RE MTLCompilerPluginInterface::init to understand the full validation sequence
- [ ] Check if hardened-process WITHOUT library-validation allows unsigned dlopen
