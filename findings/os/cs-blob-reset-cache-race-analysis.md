# Code Signing Validation Cache Race Analysis — cs_blob_reset_cache()

**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26.3.2 Tahoe (25D2140)
**Date:** 2026-03-13
**Type:** Static analysis only — no AMFI tools executed, no IOServiceOpen calls
**Scope:** TOCTOU race feasibility in XNU code signing revalidation after cache flush

---

## Executive Summary

**Verdict: The TOCTOU race in cs_blob_reset_cache() is NOT practically exploitable on this system.**

Multiple independent defense layers make the race infeasible:

1. **SSV (Sealed System Volume)** — system volume is cryptographically sealed and read-only; no system binary can be modified
2. **TXM hardware enforcement** — code signing validation runs in GL0 (Guarded Level 0), outside XNU's control; XNU cannot bypass or race against it
3. **Permanent invalidation** — `csblob_invalidate_flags()` is a one-way operation; the kernel string `"CODESIGNING: can not re-validate a previously invalidated blob, reboot or create a new file."` proves blobs cannot be "un-invalidated"
4. **MAC framework write tracking** — `mac_vnode_check_write` hook fires on every write, and `proc_notify_cs_invalidated` notifies AMFI immediately
5. **Page-level validation** — `cs_validate_page()` checks each page's hash on fault, not just at exec time

---

## 1. Exec Path Timing: ubc_cs_generation_check() to ubc_cs_blob_revalidate()

### The Generation Count Mechanism

The kernel maintains a global generation counter for code signing blobs. When `cs_blob_reset_cache()` is called, it:

1. Walks **all vnodes** and invalidates cached cs_blob validation state
2. Increments the global generation count
3. Kernel string: `"Reseting cs_blob cache from all vnodes."`

On the next exec of any binary, `ubc_cs_generation_check()` compares the vnode's blob generation against the global counter. If stale (returns ENEEDAUTH), revalidation is required.

### What Happens During the Revalidation Window

Based on kernel symbol analysis:

```
_cs_blob_create_validated    — creates a new validated blob
_cs_blob_reset_cache         — flushes all cached validations
_cs_blob_free                — frees a blob
_ubc_cs_blob_get             — retrieves blob for a vnode
_csvnode_invalidate_flags    — invalidates CS flags on a vnode
_csblob_invalidate_flags     — invalidates flags on a blob directly
```

The revalidation path (from kernel strings):
1. `load_code_signature` is called
2. Signature is checked — `"revalidate: check_signature[pid: %d], error = %d"`
3. If the signature was reconstituted: `"CODESIGNING: revalidate: not inline revalidating reconstituted signature."`
4. On failure: `"load_code_signature: revalidation failed: %d"`

### Locks During Revalidation

The vnode lock (`v_lock`) is held during blob operations. Key evidence:
- `vnode_rele_ext` checks `v_flag`, `v_type` for consistency
- `cs_blob vnode backref mismatch: blob=%p, vp=%p, blob->csb_vnode=%p` shows blob-to-vnode backreference checking
- There is a dedicated `txm_code_signing_lck_grp` lock group for TXM code signing operations

### Can the File Be Modified During This Window?

**No**, for multiple reasons — see sections below.

---

## 2. File Modification During Revalidation

### csvnode_invalidate_flags() Behavior

When a code-signed file is opened for writing, `csvnode_invalidate_flags()` (symbol at `0xfffffe00078ac89c`) is called. Evidence from kernel strings:

```
"Invalidated flags, old %x new %x"
```

This sets the `cs_tainted` flag on the vnode's UBC info. The kernel tracks three per-page states visible in debug output:
- `cs_validated` — page hash has been checked
- `cs_tainted` — page content doesn't match signature
- `cs_nx` — page should not be executable

### Permanent Invalidation — The One-Way Gate

The critical kernel string:
```
"CODESIGNING: can not re-validate a previously invalidated blob, reboot or create a new file."
```

This means: once `csblob_invalidate_flags()` (symbol at `0xfffffe00078ac7f0`) marks a blob as invalid, it **cannot be restored to valid**. The only remedies are:
1. Reboot (re-read from disk)
2. Create a new file (new vnode, new blob)

This is an anti-race mechanism. Even if an attacker could modify a binary and restore its original content before revalidation, the **invalidation flag is already set and permanent**.

### Vnode Write Tracking

The kernel has explicit write tracking:
- `_vnode_writecount` (symbol at `0xfffffe0007589e28`) — tracks active writers
- `_vnode_writedone` (symbol at `0xfffffe000757fd6c`) — decrements write count
- `mac__call__vnode_check_write` / `mac__rslt__vnode_check_write` — MAC framework hook that fires on every write operation

AMFI registers for write notifications. When a code-signed binary is written to:
1. `mac_vnode_check_write` fires — AMFI can deny the write
2. `csvnode_invalidate_flags()` is called — blob permanently invalidated
3. `mac_proc_notify_cs_invalidated` fires — AMFI notified of the invalidation
4. If `CS_KILL` is set (and `forced_cs_kill=1` on this system), the process is killed:
   `"CODE SIGNING: marked invalid by pid %d: p=%d[%s] honoring CS_KILL, final status 0x%x"`

---

## 3. Practical Race Feasibility

### Does Flush Force Revalidation on Next Exec?

**Yes.** After `cs_blob_reset_cache()` increments the generation counter, the next `exec()` of any binary triggers `ubc_cs_generation_check()` which finds the stale generation and forces full revalidation through `load_code_signature` / `mac_vnode_check_signature`.

### Does Flush Affect Already-Running Processes?

**Partially.** For a running process:
- Already-validated pages remain mapped and executable (no immediate effect)
- New page faults will trigger `cs_validate_page()` which checks page hashes:
  - `"CODE SIGNING: cs_validate_page: mobj %p off 0x%llx: no hash to validate !?"`
  - `"CODE SIGNING: cs_validate_page: mobj %p off 0x%llx size 0x%lx: actual [...] != expected [...]"`
- If CS_HARD is set: invalid pages are not loaded
- If CS_KILL is set: process is killed on first invalid page
- The flush does NOT unmap already-resident pages

### Does Flush Force dyld to Revalidate Shared Libraries?

**Not directly.** dyld validates libraries at load time. Key evidence from dyld strings:
```
"code signature in <%s> '%s' not valid for use in process: %s"
"code signing blocked mmap() of '%s'"
"found '%s' which invalidates PrebuiltLoader for '%s'"
"PrebuiltLoader %p not used because cdHash does not match"
"PrebuiltLoader %p not used because file '%s' cdHash changed"
```

dyld uses PrebuiltLoaders with cached cdHash values. If the cdHash changes (binary modified), dyld detects it and refuses to load. But already-loaded libraries are not re-checked post-flush — they are already mapped into memory.

### Can a Binary Be Modified Between Flush and Next Exec?

This is the core race question. Answer depends on volume:

| Volume | Modifiable? | Reason |
|--------|-------------|--------|
| System volume (/) | **NO** | Sealed (SSV), read-only, cryptographic verification |
| Cryptexes (/System/Cryptexes/) | **NO** | Mounted from sealed preboot volume |
| Data volume (/System/Volumes/Data) | Theoretically yes | Writable, but CS tracking applies |
| Homebrew (/opt/homebrew) | Theoretically yes | Lives on data volume |
| /Applications | Theoretically yes | Lives on data volume (firmlinked) |

---

## 4. SSV (Sealed System Volume) Impact

### System Volume Status (Confirmed)

```
Authenticated Root status: enabled
System Integrity Protection status: enabled.
```

Mount output:
```
/dev/disk3s1s1 on / (apfs, sealed, local, read-only, journaled)
```

APFS details:
```
Sealed: Yes
Snapshot Sealed: Yes
```

### What Cannot Be Modified

The entire system volume is:
1. Mounted **read-only**
2. **Sealed** with a cryptographic hash tree (Merkle tree) rooted in a per-volume seal stored in the APFS container
3. Mounted from a **sealed snapshot** (`disk3s1s1` — note the `s1` suffix indicating snapshot)
4. Any modification would break the seal, which is verified at mount time

This means **every binary in**: `/System`, `/usr/bin`, `/usr/sbin`, `/usr/lib`, `/sbin`, `/bin` is immutable.

### What CAN Be Modified (Data Volume)

The data volume (`/dev/disk3s5` on `/System/Volumes/Data`) is:
- **Not sealed** (`Sealed: No`)
- **Writable**
- **FileVault encrypted** but unlocked at runtime

Binaries on the data volume include:
- `/opt/homebrew/bin/*` — Homebrew installations
- `/Applications/*.app` — user-installed applications (firmlinked from data volume)
- `/usr/local/bin/*` — (empty on this system)
- Any developer-built tools

---

## 5. dyld Shared Cache

### Cache Files

Location: `/System/Cryptexes/OS/System/Library/dyld/`

```
dyld_shared_cache_arm64e      — 2.68 GB (primary)
dyld_shared_cache_arm64e.01   — 2.68 GB
dyld_shared_cache_arm64e.02   — 270 MB
dyld_shared_cache_x86_64      — 882 MB (Rosetta 2)
+ 6 additional x86_64 subcaches
+ 7 AOT (ahead-of-time translation) caches
```

### Is the Shared Cache Sealed?

**Yes.** The shared cache lives under `/System/Cryptexes/OS/` which is a symlink to:
```
/System/Volumes/Preboot/Cryptexes/OS
```

The Preboot volume (`/dev/disk3s2`) is APFS but the cryptex contents are loaded from signed disk images with trust caches:
```
"libignition: %d: %12s: loaded trust cache: cryptex = %s"
"app hyper dmg trust cache"
"app.dmg.trustcache"
```

Individual dylibs within the shared cache **cannot** be modified:
1. The shared cache is a single monolithic file, not individual dylib files
2. It resides on the sealed Preboot/Cryptexes volume
3. dyld verifies the cache code signature at load: `"shared cache code signature size is invalid"` / `"code signature registration for shared cache failed"`
4. Any modification would invalidate the code signature

---

## 6. Practical Attack Scenario Assessment

### What Class of Binary COULD Be Modified Between Flush and Re-exec?

**Only data-volume binaries**: Homebrew tools, third-party .apps, and user-built binaries.

But even for these, the attack faces obstacles:

| Protection | Mechanism | Effect on Race |
|-----------|-----------|----------------|
| CS_VALID flag | Tracked per-process | Already set before flush; modification clears it permanently |
| CS_KILL enforcement | `forced_cs_kill=1` | Process killed on first invalid page |
| CS_HARD enforcement | Per-binary flag | Invalid pages refuse to load |
| csvnode_invalidate_flags() | One-way invalidation | Once invalidated, cannot be restored without reboot or new file |
| mac_vnode_check_write | MAC hook | AMFI is notified of every write to a code-signed file |
| mac_proc_notify_cs_invalidated | MAC notification | AMFI notified when any process's CS status is invalidated |
| TXM hardware validation | GL0 privilege level | Signature validation runs in hardware-isolated monitor; XNU cannot interfere |
| vnode_writecount | Kernel tracking | Tracks number of active writers to a vnode |
| Page-level hashing | cs_validate_page() | Each page is hash-verified on fault, not just at exec |
| Trust cache | cdHash lookup | Platform binaries are validated via trust cache, not just embedded signature |

### The Race Window Analysis

The theoretical attack flow would be:

1. Attacker triggers `cs_blob_reset_cache()` (requires root or AMFI access — already game over)
2. Attacker modifies a data-volume binary on disk
3. Attacker hopes the binary is exec'd before revalidation detects the modification

**Why this fails:**

1. **Trigger requires privilege**: `cs_blob_reset_cache()` is not callable from userspace. It is an internal kernel function. Even the `csops()` system call does not expose cache reset.

2. **Modification is tracked independently**: Even if the cache is flushed, the act of modifying the binary triggers `csvnode_invalidate_flags()` which permanently marks the blob invalid. The invalidation happens at write time, not at validation check time.

3. **TXM re-validates from scratch**: On A18 Pro (SPTM/TXM architecture), code signing validation is delegated to TXM running at GL0. When revalidation occurs after a flush, TXM reads the signature fresh from disk and validates it independently. XNU cannot influence this process. The kernel string `"reconstitution required when code signing monitor is enabled"` confirms that the code signing monitor (TXM) requires full signature reconstitution — it does not trust cached state.

4. **Page hashes still checked**: Even if the blob somehow passed initial validation, every page fault triggers `cs_validate_page()` which computes the page hash and compares it against the CodeDirectory. A modified binary would fail page validation immediately.

5. **CS_KILL + forced_cs_kill**: On this system, `security.mac.amfi.forced_cs_kill=1`. Any process that becomes code-signing-invalid is killed. There is no grace period.

### Remaining Theoretical Vectors

The only scenario where this race could matter:

1. **Ad-hoc signed binary on data volume** — Ad-hoc signatures (`CS_ADHOC`, 0x2) are self-signed. If an attacker has write access to a binary that will be exec'd and can replace it with a new ad-hoc signed binary, the new binary would need to pass AMFI's `mac_vnode_check_signature` and Gatekeeper (`spctl`). This is essentially the same as "attacker can install arbitrary software" — not a CS race issue.

2. **Developer-signed binary replacement** — Similar to above; requires the attacker already has developer signing capability and write access to the target directory.

**In both cases, the attacker already has sufficient privilege to install malware directly; the cs_blob_reset_cache race adds no additional capability.**

---

## 7. Key Evidence Summary

### Kernel Strings (from `kernel.release.t8140`)

| String | Significance |
|--------|-------------|
| `"Reseting cs_blob cache from all vnodes."` | Confirms cs_blob_reset_cache walks all vnodes |
| `"CODESIGNING: can not re-validate a previously invalidated blob, reboot or create a new file."` | Proves permanent invalidation — no race to "un-invalidate" |
| `"Invalidated flags, old %x new %x"` | csvnode_invalidate_flags logs the transition |
| `"reconstitution required when code signing monitor is enabled"` | TXM requires full re-verification, not cached trust |
| `"CODESIGNING: revalidate: not inline revalidating reconstituted signature."` | Reconstituted signatures get full (not inline) revalidation |
| `"CODE SIGNING: marked invalid by pid %d: p=%d[%s] honoring CS_KILL, final status 0x%x"` | CS_KILL enforcement is active |

### Kernel Symbols

| Symbol | Address | Role |
|--------|---------|------|
| `_cs_blob_reset_cache` | `0xfffffe000794bd64` | Global cache flush |
| `_cs_blob_create_validated` | `0xfffffe00079488e4` | Create new validated blob |
| `_csblob_invalidate_flags` | `0xfffffe00078ac7f0` | Invalidate blob flags (permanent) |
| `_csvnode_invalidate_flags` | `0xfffffe00078ac89c` | Invalidate vnode CS flags (permanent) |
| `_cs_valid` | `0xfffffe00078ac698` | Check if blob is valid |
| `_vnode_writecount` | `0xfffffe0007589e28` | Track active writers |
| `_code_signing_configuration` | `0xfffffe0007924518` | CS configuration |
| `_pmap_cs_configuration` | `0xfffffe00074c24dc` | Hardware CS enforcement config |

### System Configuration

| Setting | Value | Impact |
|---------|-------|--------|
| SSV (Authenticated Root) | Enabled | System volume immutable |
| SIP | Enabled | Kernel/system protection active |
| `forced_cs_kill` | 1 | Invalid CS = process death |
| `launch_constraints_enforced` | 1 | Launch constraints active |
| TXM/SPTM | Active (GL0/GL2) | Hardware code signing enforcement |
| Developer mode | Enabled (macOS default) | Does not weaken CS enforcement |

---

## 8. Conclusion

The cs_blob_reset_cache() TOCTOU race is a theoretical concern that is rendered **infeasible** on this A18 Pro macOS 26 system by at least five independent protection layers:

1. **SSV** makes system binaries immutable
2. **TXM** performs hardware-isolated validation that XNU cannot race against
3. **Permanent invalidation** means write-then-restore attacks fail
4. **Page-level hashing** catches modifications even if blob validation is bypassed
5. **CS_KILL enforcement** kills any process that becomes invalid

The only binaries vulnerable to modification (data volume) require the attacker to already have sufficient privilege to install malware directly, making the race moot.

**Research recommendation:** Focus effort on TXM selector interface (see amfi-txm-kernel-panic.md) and trust cache manipulation rather than cs_blob cache races.
