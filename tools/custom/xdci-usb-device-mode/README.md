# XDCI USB Device Mode Tools

Tools for enabling USB device mode on MacBook Neo (A18 Pro) for kernel debugging.

## Tools

### xdci_switch.c
Probe tool that dumps IOAccessoryManager, XDCI, and UVDM properties. Enumerates all user client selectors to find available external methods.

```bash
clang -o xdci_switch xdci_switch.c -framework IOKit -framework CoreFoundation -Wall -O2
sudo ./xdci_switch --all
```

### xdci_mode.c
Sets USB-C port mode via IOAccessoryManagerUserClient selector 1 (`extConfigureUSBMode`).

```bash
clang -o xdci_mode xdci_mode.c -framework IOKit -framework CoreFoundation -Wall -O2
sudo ./xdci_mode --query          # show current port state
sudo ./xdci_mode 1 0              # set port 0 to device mode (mode=1)
```

Known mode values:
- 0 = none
- 1 = device
- 2 = host (default)
- 4 = USB 2.0 only port
- 5 = observed after replug in device mode

### XDCIEnable.c
Kext that patches `usb-device-disable` property in IODeviceTree from 1→0, then triggers XDCI driver re-probe. Build with the KernelProbe Makefile (change KEXT_NAME).

### KernelProbe.c
Ring buffer logging kext for kernel event capture. Creates `/dev/kprobe` char device. Uses kauth listeners for process/file monitoring. Controlled via sysctl `kprobe.enabled`, `kprobe.log_exec`, `kprobe.log_fileop`.

### kprobe_reader.c
Userspace reader for the KernelProbe ring buffer.

```bash
clang -o kprobe_reader kprobe_reader.c -Wall -O2
sudo ./kprobe_reader -f            # follow mode
sudo ./kprobe_reader -t 0x01       # filter by exec events
sudo ./kprobe_reader -r            # reset ring buffer
```

## Build (kexts)

```bash
make                    # build kext
sudo make load          # load kext (needs kext consent approval)
sudo make unload        # unload kext
```

## Required Boot-Args

```bash
sudo nvram boot-args="-v debug=0x44 serial=3 usb=0xFFFF force-usb-device wdt=-1"
```

- `-v` — verbose boot
- `debug=0x44` — kernel debug (DB_ARP + DB_KERN_DUMP_ON_NMI)
- `serial=3` — enable serial I/O
- `usb=0xFFFF` — max USB debug logging
- `force-usb-device` — force XHCI ports to device role
- `wdt=-1` — disable watchdog

## Status

- Port role switching via IOAccessoryManager: **WORKS**
- XDCI activation: **BLOCKED** by `usb-device-disable=1` in device tree (set by iBoot)
- XDCIEnable kext: **NOT YET TESTED** — patches device tree property at runtime
