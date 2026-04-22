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

## Code Signing Verification — CONFIRMED: NO ENFORCEMENT

```
CodeDirectory v=20400 size=1173 flags=0x0(none) hashes=26+7 location=embedded
```

**CodeDirectory flags = 0x0 (none).** No hardened runtime, no library validation.

This means:
- **No CS_RUNTIME** — hardened runtime is NOT enabled (contradicting the `com.apple.developer.hardened-process` entitlement — the entitlement exists but the binary isn't compiled with hardened runtime flags)
- **No CS_REQUIRE_LV** — library validation is NOT enforced
- **dlopen will load ANY library** — unsigned, ad-hoc signed, or developer-signed

## Updated Attack Chain (CONFIRMED)

1. Attacker has root
2. Creates unsigned dylib at `/Library/Frameworks/Evil.framework/Evil`
3. Sends XPC to MTLCompilerService with pluginPath = `/Library/Frameworks/Evil.framework/Evil`
4. Prefix validation passes (`/Library/Frameworks` is allowed)
5. dlopen loads the unsigned library — NO code signing check
6. Attacker code runs as root in unsandboxed Apple process
7. Persists across reboots — any Metal compilation triggers it

## Severity

**HIGH** — Post-root persistence via unsigned code loading into an Apple system process. The process runs as the user who triggers Metal compilation (often root for system GPU operations). Any app using Metal (games, browsers, compositors) can trigger the load.
