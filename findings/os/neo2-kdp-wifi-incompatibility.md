# KDP is architecturally unreachable on MacBook Neo (A18 Pro)

**Date:** 2026-04-19 (updated with DriverKit root cause same day)
**Target:** MacBook Neo #2 (Mac17,5, A18 Pro t8140)
**macOS:** 26.4.1 (25E253)
**Severity:** Research blocker / platform observation

**TL;DR:** Interactive KDP kernel debugging is impossible on MacBook Neo
without Apple-internal hardware. Not fixable by swapping network interfaces.
Both WiFi (MT7932) and third-party USB-C Ethernet dongles use DriverKit
(userspace) drivers, which freeze when the kernel halts for KDP. The Neo
has no Thunderbolt, so Apple's TB-native in-kernel Ethernet drivers are
unavailable. Must use passive `.panic` file capture instead.

## Summary

Network-based kernel debugging (KDP) over the MacBook Neo's WiFi interface
is unreliable. Kernel panics or hangs on Neo result in complete network
silence — no KDP UDP packets on port 41139, no ARP replies from the KDP
responder, no DHCP activity indicating reboot. This makes interactive
`kdp-remote` impossible and blocks passive panic notification over the
network.

## Configuration

Boot-args set on Neo #2:
```
debug=0x144 wdt=-1 kdp_match_name=en0 -v
```

- `debug=0x144`: DB_HALT + DB_ARP + DB_NMI
- `wdt=-1`: watchdog disabled
- `kdp_match_name=en0`: bind KDP to WiFi interface
- `-v`: verbose boot

SIP disabled on Neo #2 so NVRAM modifications are allowed.

## Observations

### Hang pattern

With the boot-args above, Neo #2 consistently becomes unreachable within
a few minutes of boot, *without* any deliberate crash-triggering activity:

1. Boot succeeds, SSH accessible for ~30-60 seconds
2. System load appears high (`load averages: 138 32 14` immediately post-boot)
3. Network drops silently
4. `ping` fails, SSH connection times out
5. `kdp-remote 10.10.10.85` returns `KDP_REATTACH failed`
6. Wireshark on peer shows **zero traffic** from 10.10.10.85 after the drop
7. Physical intervention (hold power button) required to recover

### Why KDP fails

The KDP responder lives inside the kernel, but the packet transmission
path still relies on the interface driver. On Neo, the WiFi interface
(`en0`) is the MediaTek MT7932 "IZUBA/Sunrise" DEXT (DriverKit userspace
driver). When MT7932 wedges or its userspace process dies, the kernel
has no way to emit KDP traffic:

- Normal kernel → MT7932 DEXT → WiFi MAC → wire: all broken if DEXT dies
- No fallback interface (Neo has no Ethernet, USB-C doesn't create a CDC-NCM peer)
- DART/IOMMU isolation means kernel can't DMA directly to WiFi silicon

### Correlates with known MT7932 instability

Neo #1 has been running a dmesg tap on the MT7932 firmware console for
over four days and logged:

- 20,141 anomalies (across `parsed-20260415-225941.jsonl`)
- Ambient V-053 double-free (`Potential risk of double release: 0x9463cc`)
- AWDL/AWSF aborts
- Firmware CMD sequence gaps (up to 28 dropped commands)
- Invalid PM state transitions

The same firmware/driver instability that we've been observing on Neo #1
is killing the network path on Neo #2 before KDP can fire.

## USB-C cable is not a workaround

The MacBook Neo has **no Thunderbolt** — USB-C is backed by Synopsys DWC3
(AppleT8140USBXHCI). Connecting two Neos via USB-C:

- Produces no `bridge0` / `en1` interface (no automatic Thunderbolt Bridge)
- Negotiates as "USB 2.0 Hub" at best, intermittently
- Does not expose a CDC-NCM / CDC-EEM network class device
- Does not provide a KDP fallback path

Confirmed via `ioreg -p IOUSB` and `ifconfig -a` across multiple replug cycles.

## USB-C Ethernet dongle ALSO does not work

Tested with a Realtek RTL8153-based USB-C→Gigabit Ethernet adapter:

| Layer | Neo #1 | Neo #2 |
|-------|--------|--------|
| Dongle (identical model) | en5 @ 192.168.100.10/16 | en2 @ 192.168.100.20/16 |
| Link state | UP, 1000baseT full-duplex | UP |
| Ping latency (normal) | 1.1ms | 1.1ms |
| SSH works | yes | yes |
| KDP works | **NO** | **NO** |

Boot-args set on Neo #2: `debug=0x144 kdp_match_name=en2 -v`.

When kernel panics / halts for KDP, Wireshark on Neo #1 shows **ARP
"Who-has 192.168.100.20" requests going unanswered**. The dongle's
MAC is in the ARP cache, ping fails, kdp-remote returns `KDP_REATTACH
failed`. This is distinct from the "total silence" pattern seen with
the MT7932 WiFi — ARP reaches the dongle, but the dongle's driver
cannot reply.

## Root cause: DriverKit userspace drivers

Every third-party USB-to-Ethernet adapter on Apple Silicon runs via
**DriverKit** — Apple's mandatory sandboxed userspace driver framework.
For our specific Realtek dongle:

```
$ kmutil showloaded | grep realtek
com.apple.driver.usb.realtek8153patcher (5.0.0)  # chipset patcher
com.apple.iokit.IOUserEthernet (1.0.1)           # generic user-ethernet shim
```

`IOUserEthernet` is the giveaway — "User" means DriverKit userspace
driver. The actual packet TX/RX path is:

```
kernel → IOUserEthernet (DriverKit shim) → userspace DEXT process → USB bus → wire
```

When the kernel halts at `debug=0x144`, the DriverKit process also
stops scheduling (userspace can't run while the kernel is in debug
halt). ARP replies and KDP packets never get sent. The in-kernel ARP
responder that KDP relies on is only useful when there's an in-kernel
driver to actually transmit — there isn't.

## WiFi hits the same wall

MT7932 WiFi is also a DriverKit driver:
```
MTK_driverkit-290.14 + test-driver entitlement (see Report #2)
```

So neither WiFi (MT7932/DEXT) nor Ethernet (Realtek/DEXT) can carry
KDP on Neo, for the same architectural reason.

## What WOULD work (but isn't available on Neo)

- **Apple Thunderbolt Ethernet adapter** — uses in-kernel
  `AppleThunderboltIPDriver`. But Neo has no Thunderbolt.
- **Built-in Ethernet on some Macs (Mac Studio, Mac Pro)** — in-kernel
  driver. Neo doesn't have built-in Ethernet.
- **KanziCable** — Apple-internal serial debug over USB-C. Not
  publicly available.
- **Internal UART-1** (`/dev/cu.debug-console` on AppleSamsungSerial)
  — accessible only via board-level probe of test points.

## Conclusion: KDP is structurally impossible on Neo without Apple internals

The MacBook Neo (first A-series Mac laptop) has a specific combination
of constraints that makes interactive kernel debugging impossible for
public researchers:

1. No Thunderbolt → no Apple in-kernel Ethernet path
2. No built-in Ethernet → no motherboard in-kernel Ethernet path
3. Any USB or WiFi network interface uses DriverKit → userspace
   driver freezes with kernel
4. Apple Silicon boot process locks NVRAM boot-args behind SIP →
   can modify args, but they can't enable anything that bypasses (3)

This is a platform-wide regression for research. Older Intel MacBooks
had gigabit Ethernet with in-kernel drivers that made KDP trivial;
the Neo's form factor and SoC choices eliminate that.

## Only reliable paths

1. **~~USB-C → Ethernet adapter~~** (external dongle): **TESTED, DOES
   NOT WORK.** See "USB-C Ethernet dongle ALSO does not work" section
   below. DriverKit userspace driver freezes with kernel halt.
2. **Passive `.panic` file capture**: kernel writes panic log to
   `/Library/Logs/DiagnosticReports/` on reboot. No KDP required. This
   is what we'll use.
3. **Internal UART-1 debug console** (`AppleSamsungSerial` on
   `uart-1,samsung`, exposed as `/dev/cu.debug-console`): accessible
   only via board-level probing (test points on logic board). Future
   hardware-phase research.

## Implications for Apple Silicon research broadly

On any Apple Silicon Mac without Thunderbolt (Neo is the first
A-series Mac laptop — a trend that will likely continue for low-end
models), WiFi-only KDP is fragile. If the WiFi driver is the subject
of research OR is the source of instability, interactive kernel
debugging requires either:

- A Thunderbolt model (expensive, not the target)
- An external network interface
- Board-level serial access

This is a regression vs. older Intel Macs where Ethernet was standard
on laptops.

## Artifacts referenced

- `artifacts/mt7932-dmesg/anomalies-20260415-225941.log` (5,016 anomaly
  entries including V-053 double-free)
- `scripts/kdp-attach-neo2.sh` (staged lldb+kernelcache attach script)
- `artifacts/kernelcache-25E253-arm64e.macho` (matching kernelcache for
  both Neos on build 25E253)

## Status

- Ethernet dongle ordered 2026-04-19
- Neo #2 in hung state awaiting physical recovery
- Will retry KDP via wired interface on dongle arrival
