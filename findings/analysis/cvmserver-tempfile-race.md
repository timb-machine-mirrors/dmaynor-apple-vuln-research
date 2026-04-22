# CVMServer Temp File Race Condition Analysis

## Summary

CVMServer (`/System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/CVMServer`) contains a TOCTOU race between writing compiled GPU shader code to a temp file and computing its code signature hash for AMFI registration. The race window exists but exploitation is blocked by SIP directory protection.

## Code Flow (from decompiled `_cvmsCodeSignObjectFileImageFromElem`)

```
1. mktemp("/private/var/db/CVMS/cvmsCodeSignObjXXXXXXXXXXXXXXXX")
2. open(tempfile, O_WRONLY | O_CREAT | O_EXCL)    // flags = 0xa01
3. pwrite(fd, compiled_code, size, 0)
4. close(fd)
   ---- RACE WINDOW STARTS ----
5. CFStringCreateWithCString(tempfile_path)
6. CFURLCreateWithString(url)
7. SecStaticCodeCreateWithPath(url, 0, &staticCode)
8. SecCodeCopySigningInformation(staticCode, 0, &sigInfo)
9. CFDictionaryGetValue(sigInfo, kSecCodeInfoUnique)  // extracts cdhash
10. IOServiceOpen("AppleMobileFileIntegrity", ...)
11. IOConnectCallMethod(amfi_connection, 3, cdhash)   // registers hash
   ---- RACE WINDOW ENDS ----
12. SecCodeMapMemory(staticCode, 0)
```

## Key Observations

### What the code does right
- **O_EXCL flag (0x0800)**: The `open()` call includes `O_EXCL`, preventing opening an existing file. This means a symlink attack at create time would fail since O_EXCL + O_CREAT refuses to follow symlinks to existing files.

### What the code does wrong
- **Uses `mktemp()` not `mkstemp()`**: `mktemp()` generates the filename but does NOT atomically create/open the file. There is a gap between `mktemp()` returning the name and `open()` creating it. However, O_EXCL on the subsequent open mitigates the classic mktemp race for file creation.
- **No fsync/barrier between pwrite and close**: No `fsync()` call between `pwrite()` and `close()`. The data may not be flushed to disk before `close()` returns, though on macOS `close()` typically ensures writeback.
- **File closed before hash computation**: The critical issue. After `close(fd)` at step 4, the file is fully written and the fd is released. Steps 5-11 then reopen and read the file by path via `SecStaticCodeCreateWithPath`. Between close and SecStaticCodeCreateWithPath, an attacker who can write to the directory could replace the file contents.
- **No file descriptor reuse**: Instead of passing the already-open fd to the signing API, the code closes the file and reopens it by path string. This is the textbook TOCTOU pattern.

### The Race Window

The window between `close(fd)` (step 4) and `SecStaticCodeCreateWithPath` reading the file (step 7) includes:
- CFStringCreateWithCString allocation
- CFURLCreateWithString allocation
- SecStaticCodeCreateWithPath opening and reading the file

This is likely tens of microseconds to low milliseconds -- a viable race window for a local attacker with directory write access.

**Attack**: If an attacker can replace the file content between steps 4 and 7:
1. AMFI registers the cdhash of the attacker's code (step 11)
2. `SecCodeMapMemory` maps the attacker's code as validated (step 12)
3. The attacker's arbitrary code is now AMFI-blessed as JIT-compiled GPU shader output

## Mitigation: SIP Directory Protection

### /private/var/db/CVMS/ permissions
```
drwxr-xr-x@ root wheel restricted
```

The `restricted` flag means this directory is protected by System Integrity Protection (SIP). Even root cannot write to it without the `com.apple.rootless.storage.cvms` entitlement.

### CVMServer entitlements
```
com.apple.rootless.storage.cvms = true
com.apple.security.cs.allow-jit = true
jit-codesigning = true
```

CVMServer has the `com.apple.rootless.storage.cvms` entitlement, granting it write access to the SIP-restricted CVMS directory. No other standard process has this entitlement.

### SIP status
SIP is enabled on this system. The `restricted` flag on `/private/var/db/CVMS/` means:
- Root without the entitlement: **CANNOT** write, rename, or unlink files
- Non-root processes: **CANNOT** write
- Only processes with `com.apple.rootless.storage.cvms`: **CAN** write

## Exploitation Assessment

### With SIP enabled (production default)
**Not exploitable.** The SIP `restricted` flag on `/private/var/db/CVMS/` prevents any process without `com.apple.rootless.storage.cvms` from modifying files in the directory. The race window exists in the code logic but is gated behind a permission boundary that requires kernel-level compromise or SIP bypass to cross.

### With SIP disabled (developer/jailbreak scenario)
**Exploitable.** Root can write to the directory. The race is:
1. Monitor for new `cvmsCodeSignObj*` files appearing (inotify/kqueue on the directory)
2. When detected, immediately overwrite file content with attacker's Mach-O
3. If the overwrite lands between `close()` and `SecStaticCodeCreateWithPath`, the attacker's cdhash gets registered with AMFI
4. The attacker's code is now trusted for JIT execution

### Chained with SIP bypass
If a separate SIP bypass vulnerability exists that grants write access to `/private/var/db/CVMS/`, this race becomes a code signing bypass primitive. The chain would be:
1. SIP bypass grants write to restricted directory
2. Win the race to replace temp file
3. Attacker code gets AMFI-blessed cdhash
4. Execute arbitrary code with JIT code signing trust

### Hardened runtime / library validation
These are orthogonal. The AMFI hash registration (IOConnectCallMethod selector 3) operates at a lower level. If an attacker's hash is registered, hardened runtime does not re-validate it -- the hash IS the validation. Library validation checks the team ID, but JIT-signed code is an exception to normal validation rules (that's the point of the `jit-codesigning` entitlement).

## Severity

| Factor | Rating |
|--------|--------|
| Code quality bug | Yes -- textbook TOCTOU with mktemp+close+reopen-by-path |
| Exploitable standalone | No -- SIP blocks directory access |
| Exploitable with chain | Yes -- SIP bypass + race = code signing bypass |
| Race window size | ~microseconds to low milliseconds (viable if directory writable) |
| Impact if exploited | AMFI registers attacker-controlled cdhash; arbitrary JIT code trust |

## Recommendations for Further Research

1. **Enumerate other processes with `com.apple.rootless.storage.cvms`** -- any of these could be used as a confused deputy to write to the directory
2. **Check if CVMCompiler agents have the entitlement** -- they run as user-level LaunchAgents, potentially more attackable
3. **Monitor whether Apple has switched to `mkstemp()` in newer versions** -- the fix would be to use `mkstemp()` and pass the fd directly, or use `fstat` on the open fd rather than reopening by path
4. **Investigate whether SecStaticCodeCreateWithPath can accept an fd** -- if not, the TOCTOU is architectural to the Security.framework API
