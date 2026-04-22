# Root Daemon Enumeration: cupsd, avbdeviced, uncd (kuncd)

Date: 2026-04-22
Platform: macOS 26.4.x (Apple Silicon)

---

## 1. cupsd - CUPS Print Daemon

### Binary
- **Path:** `/usr/sbin/cupsd`
- **Note:** Binary is permission-denied to `strings` and `codesign` from unprivileged context
- **CUPS Version:** 2.3.4 (via `cups-config --version`)

### Fork Status
- Apple-forked CUPS. Apple dropped upstream OpenPrinting CUPS after the 2.x series.
- CUPS 2.3.4 is the final Apple-maintained version before OpenPrinting forked to 2.4.x+
- Apple ships their own patches; upstream CVEs may or may not apply depending on Apple backports

### LaunchDaemon
- **Plist:** `/System/Library/LaunchDaemons/org.cups.cupsd.plist`
- Launched with `-l` flag (on-demand via launchd)
- Socket-activated via `/private/var/run/cupsd` (Unix domain socket)
- Also: `org.cups.cups-lpd.plist` (LPD legacy printing)

### Sandbox Profile
- **NONE** - No sandbox profile found. cupsd runs as root with no sandbox.

### Entitlements
- Could not read (permission denied on binary) - likely has none or minimal

### Network Exposure
- **Listens on localhost:631** (IPP/HTTP) per cupsd.conf
- **Listens on Unix socket** `/private/var/run/cupsd`
- `WebInterface No` - web admin disabled by default
- `Browsing On` with `BrowseLocalProtocols dnssd` - advertises printers via mDNS
- Default config restricts admin operations to `@SYSTEM` users
- `Create-Job`, `Print-Job`, `Print-URI`, `Validate-Job` are **open to any local user** (Order deny,allow with no auth requirement in default policy)

### Reachability from Unprivileged
- **YES - HIGH.** Any local user can:
  - Connect to localhost:631 via HTTP/IPP
  - Connect to `/private/var/run/cupsd` Unix socket
  - Submit print jobs without authentication
  - Query printer info, job status
  - IPP protocol parsing is directly exposed to unprivileged users

### CVE Relevance
- CUPS 2.3.4 is old. Known CVEs in the 2.3.x series include:
  - CVE-2023-4504 (PPD file heap overflow)
  - CVE-2023-32324 (heap buffer overflow in cupsd)
  - CVE-2023-34241 (use-after-free in scheduler)
  - CVE-2024-47076, CVE-2024-47175, CVE-2024-47176, CVE-2024-47177 (cups-browsed RCE chain - September 2024)
  - Apple may have patched some of these independently
- The cups-browsed RCE chain (Simone Margaritelli) is particularly relevant: it uses mDNS/DNS-SD to inject malicious printer definitions

### Attack Surface Assessment
- **ROOT + NO SANDBOX + NETWORK LISTENER + COMPLEX PARSER (IPP/HTTP) = HIGH VALUE TARGET**
- IPP is a complex protocol with lots of parsing surface
- PPD file handling is historically buggy
- Filter execution pipeline (converting document formats) runs helper processes
- cups-lpd adds legacy LPD protocol parsing surface

---

## 2. avbdeviced - Audio Video Bridging Device Daemon

### Binary
- **Path:** `/usr/sbin/avbdeviced`
- **Source:** `IOAVBFamily_executables` (Apple internal build paths visible in strings)

### What It Does
- Manages IEEE 802.1 Audio Video Bridging (AVB) network protocol
- Handles AVDECC (AVB Discovery, Enumeration, Connection management, and Control) entities
- Creates virtual audio devices for AVB streams
- Manages stream connections between AVB entities on Ethernet
- Uses IOKit matching for `IOAVB17221RemoteEntity` (IEEE 1722.1 protocol entities)

### LaunchDaemon
- **Plist:** `/System/Library/LaunchDaemons/com.apple.avbdeviced.plist`
- **MachServices exposed:**
  - `com.apple.avb.audio.driver`
  - `com.apple.avb.audio.configuration`
  - `com.apple.avb.acquiremode`
  - `com.apple.avb.daemonconfig`
  - `com.apple.avb.audio.driver2`
- IOKit launch event matching on `IOAVB17221RemoteEntity`
- KeepAlive on PathState: `/Library/Application Support/Apple/com.apple.avbdeviced.devices` and `.virtual`
- `EnablePressuredExit` = true (can be killed under memory pressure)

### Sandbox Profile
- **NONE** - No sandbox profile found. Runs as root with no sandbox.

### Entitlements
- **NONE** - No entitlements on the binary.

### Service Status
- **Not running** (state = not running, ran once, exited cleanly)
- Only activates when AVB hardware/entities are detected via IOKit matching

### Network Interfaces
- Works with Ethernet interfaces supporting AVB (802.1Qav, 802.1AS)
- Creates link layer ports on network interfaces
- Manages AECM (Audio Ethernet Channel Mapping) and ACMP (Audio Connection Management Protocol) messages
- Processes IEEE 17221 protocol messages directly from the network

### Reachability from Unprivileged
- **MEDIUM.** Five Mach services are registered, accessible via XPC:
  - `com.apple.avb.audio.driver` / `driver2`
  - `com.apple.avb.audio.configuration`
  - `com.apple.avb.acquiremode`
  - `com.apple.avb.daemonconfig`
- No entitlement checks visible in strings (no entitlement requirements found)
- IOKit user client `IOAVBStreamCaptureUserClient` exists in kernel
- The daemon processes network protocol messages (IEEE 1722.1) - if on a network with AVB traffic, the parsing surface is exposed

### Attack Surface Assessment
- **ROOT + NO SANDBOX + NO ENTITLEMENTS ON MACH SERVICES + NETWORK PROTOCOL PARSER**
- Five XPC endpoints with no visible entitlement gating
- Processes complex IEEE 1722.1/AVDECC protocol messages from network
- IOKit driver interaction (potential for confused deputy)
- Virtual entity management with persistent state files in `/Library/Application Support/`
- Low-profile target: rarely audited, complex protocol, root with no sandbox

---

## 3. uncd (kuncd) - Kernel User Notification Center Daemon

### Binary
- **Path:** `/usr/libexec/kuncd` (LaunchDaemon binary)
- **Also at:** `/System/Library/CoreServices/uncd` (slightly different size: 171648 vs 174208)
- UNC = **User Notification Center** (not "Universal" or "Unified naming")

### What It Does
- Bridges kernel-originated notifications to user-space UI
- Receives Mach messages from the kernel via a **host special port** (port 10)
- Forwards notification messages to the appropriate user session (loginwindow or user agent)
- Handles TCC (Transparency, Consent, and Control) UI forwarding
- Manages loginwindow agent communication for displaying kernel notifications
- Essentially: when the kernel needs to show the user a dialog box, this daemon routes it

### LaunchDaemon
- **Plist:** `/System/Library/LaunchDaemons/com.apple.kuncd.plist`
- **MachServices:**
  - `com.apple.system.Kernel[UNC]Notifications` with `HostSpecialPort = 10`
- The HostSpecialPort binding means it receives messages from the kernel's host port

### Sandbox Profile
- **NONE** - No sandbox profile found. Runs as root with no sandbox.

### Entitlements
- **NONE** - No entitlements on the binary.

### Service Status
- **Not running** (runs = 0, never exited) - activated on demand when kernel sends notification

### Message Processing
- Checks `msgh_id` to identify message types
- Validates entitlements on incoming messages:
  - Checks for `UserNotificationCenterAgent` entitlement
  - Checks for `kCFUserNotificationUseTCCUI` entitlement
- Routes messages to loginwindow agent or per-user agent based on session
- Allocates mach_msg copies and forwards to user agents

### Reachability from Unprivileged
- **LOW-MEDIUM.** The primary message source is the kernel (host special port 10).
  - Normal unprivileged processes cannot send to host special ports
  - However, it does check entitlements on incoming messages, implying non-kernel senders are possible
  - The loginwindow agent check-in path accepts Mach port registrations
  - If you can impersonate or race the loginwindow agent check-in, you could inject a port
  - `CFUserNotification` APIs may trigger messages through this path from user space

### Attack Surface Assessment
- **ROOT + NO SANDBOX + MACH MESSAGE PARSER + KERNEL TRUST BOUNDARY**
- Parses Mach messages and forwards them between trust domains (kernel -> user)
- Entitlement checking logic is in the daemon itself (not kernel-enforced) - potential bypass
- Dead name notification handling (port lifecycle) could have race conditions
- loginwindow agent port registration is a trust establishment that could be raced
- The `mach_msg` copy/forward pattern is historically prone to TOCTOU and use-after-free bugs
- Message forwarding between sessions = confused deputy potential

---

## Summary Comparison

| Property | cupsd | avbdeviced | uncd (kuncd) |
|---|---|---|---|
| **Binary** | /usr/sbin/cupsd | /usr/sbin/avbdeviced | /usr/libexec/kuncd |
| **Runs as** | root | root | root |
| **Sandbox** | NONE | NONE | NONE |
| **Entitlements** | Unknown (perm denied) | NONE | NONE |
| **IPC** | TCP:631 + Unix socket | 5 Mach/XPC services | 1 Mach service (host port) |
| **Network** | Yes (localhost:631, mDNS) | Yes (IEEE 802.1 AVB/Ethernet) | No |
| **Unprivileged reach** | HIGH | MEDIUM | LOW-MEDIUM |
| **Currently running** | Depends on print activity | Not running | Not running |
| **Parser complexity** | HIGH (IPP/HTTP/PPD) | HIGH (IEEE 1722.1/AVDECC) | MEDIUM (Mach msg) |

## Research Priority

1. **cupsd** - Highest priority. Root, no sandbox, network-accessible, complex parsers, known CVE history, reachable from any local user. The IPP attack surface from unprivileged is immediately testable.

2. **avbdeviced** - High priority. Five XPC endpoints with no visible entitlement checks, root, no sandbox. Even without AVB hardware, the XPC services may accept and process messages. Needs XPC fuzzing.

3. **uncd/kuncd** - Medium priority. Interesting trust boundary (kernel-to-user message forwarding) but harder to reach from unprivileged. The loginwindow agent port registration race and entitlement validation bypass are the most promising angles.

All three daemons share the critical property: **root with no sandbox and no entitlements**. This is the highest-risk configuration class.
