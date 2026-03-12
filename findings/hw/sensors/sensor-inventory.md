# Sensor Inventory — MacBook Neo (A18 Pro)

## Date: 2026-03-12
## Phase: 3.1 External Interfaces

---

## Summary

The MacBook Neo has a rich sensor array inherited from the iPhone 16 Pro's t8140 SoC, managed primarily through the AOP (Always-On Processor). The AOP handles low-power sensor fusion with dedicated SPU (Sensor Processing Unit) endpoints for each sensor type. The MacBook Neo includes sensors not typically found on previous Mac laptops (liquid detection, proximity) due to its iPhone-derived architecture.

**Total sensor subsystems identified: 14+**

---

## Sensor Inventory

### 1. Ambient Light Sensor (ALS)
- **IORegistry node:** `als` (class `AppleSPUHIDInterface`)
- **AOP endpoint:** `spu_als`, `aop_threshold_als`
- **Driver:** `AppleSPUHIDDevice` → `AppleSPUCT817`
- **Bus:** AOP SPU (via HID transport)
- **Color support:** `als-supports-color = 0x00000000` (no color temperature sensing)
- **UserClient:** `AppleSPUUserClient`
- **Product ID:** 10
- **Latency:** AOP ~5505 MATUs, AP ~183 MATUs
- **Security note:** ALS data via HID — ambient light readings accessible through IOHIDInterface. CT817 is likely a specific AMS/OSRAM or similar ALS chip.

### 2. Touch ID / Biometric Sensor (Mesa)
- **IORegistry:** `biosensor,mesa` (class `AppleMesaSensor`)
- **AOP endpoint:** `spu_mesa_reset`, `spu_platinum` (Platinum = Touch ID processor)
- **Driver:** `AppleBiometricSensor.kext`
- **UserClient:** `AppleMesaUserClient`
- **SensorID:** 13142
- **Bus:** SPI (with clock phase 3), interrupt-driven
- **State:** `mesa-state = 1` (active)
- **Self-test:** `MesaSelfTest = "OK"`
- **Plugin:** `AppleMesaLib.plugin` (CFUUID `3F3B04CC-A07A-46A5-9DDF-78768C966771`)
- **Opened by:** Event system (`DeviceOpenedByEventSystem = Yes`)
- **Monitoring:** Power monitoring with 1.8V current threshold, ESD reset tracking
- **Report groups:** Power state, total resets, ESD resets, total interrupts, spurious interrupts, SPI errors, captured images
- **Security note:** Direct SPI interface to biometric sensor. The AppleMesaUserClient provides a kernel-level interface. Platinum sub-processor in AOP handles secure biometric processing independently of main CPU.

### 3. Accelerometer
- **AOP endpoint:** `Accel reports` in AOP report legend
- **AOP SPU:** Dedicated accelerometer data channel
- **Bus:** AOP SPI → HID
- **Security note:** Always-on accelerometer data processed by AOP. Accessible via CoreMotion framework. Could be used for side-channel attacks (keystroke inference from vibration patterns).

### 4. Gyroscope
- **AOP endpoint:** `Gyro reports` in AOP report legend
- **Bus:** AOP SPI → HID
- **Security note:** Same as accelerometer — combined IMU data. AOP fusion reduces AP involvement but creates AOP attack surface.

### 5. Compass / Magnetometer
- **AOP endpoint:** `Compass reports` in AOP report legend
- **Bus:** AOP SPI → HID
- **Security note:** Can detect magnetic field changes — potential for proximity detection or NFC interference.

### 6. Liquid Detection Sensor
- **Daemon:** `liquiddetectiond` (`/System/Library/CoreServices/liquiddetectiond.app/liquiddetectiond`)
- **IORegistry:** `IOPortFeatureLDCM` with `LiquidDetected = No`, `LDCM_LiquidDetected = No`
- **Trigger:** IOKit matching on `IOPortFeatureLDCM` property changes and `IOPort` events
- **Mach service:** `com.apple.ldcm.ldcm-server`
- **Poll interval:** 3600s (hourly maintenance check)
- **Port coverage:** Detected on **both USB-C ports** (2 separate LDCM instances)
- **Run mode:** On-demand (not KeepAlive), activated by IOKit port events
- **Security note:** First Mac with liquid detection sensors in USB-C ports. iPhone heritage feature. `liquiddetectiond` activates on IOPort events — USB insertion triggers liquid check before charging.

### 7. Temperature Sensors (SMC)
- **IORegistry node:** `smctempsensor0` (class `AppleSMCSensorDispatcher`)
- **Compatible:** `smc-tempsensor`
- **Sensor channels:** `mTPLmTLL` (multi-point thermal: P-core/L-core temperatures)
- **Timer interval:** 1000ms (0x3E8)
- **UserClient:** `AppleSMCSensorDispatcherUserClient`
- **Additional:** `AppleEmbeddedNVMeTemperatureSensor` for SSD thermal monitoring
- **PMU power sensors:** 20+ `AppleARMPMUPowerSensor` instances (voltage/current/power rails)

### 8. Camera (ISP)
- **Driver:** `AppleH16CamIn` (H16-specific camera driver)
- **Daemon:** `appleh16camerad` (new for MacBook Neo)
- **ISP:** 67MB MMIO region, 7 DART units (documented in Phase 1.2)
- **Security note:** Camera is highest-complexity sensor. Exclave-native ISP with firmware loaded pre-kernel.

### 9. Microphone Array
- **AOP endpoints:** `aop-audio`, `aop-voicetrigger`, `aop-audprov`, `LPMicInjection`
- **Always-on:** Voice trigger (Hey Siri) processing in AOP
- **Low-Power Mic Injection:** `LPMicInjection` class (`AppleExternalSecondaryAudio`) — external audio path for low-power listening
- **AOP reports:** Audio, voice trigger, audio environment dosimetry, sound analysis
- **Security note:** `LPMicInjection` is a secondary audio path that injects audio in low-power mode. `sound_analysis` AOP endpoint analyzes audio patterns. `audio_env_dosimetry` monitors environmental audio levels.

### 10. Proximity Sensor
- **AOP endpoint:** `aop_prox`
- **Purpose:** Lid proximity / wake-on-approach
- **Security note:** iPhone heritage sensor. On Mac, likely used for Display sleep/wake proximity detection.

### 11. Lid / Clamshell Sensor
- **AOP endpoint:** `aop_smart_cover` (smart cover = lid detection)
- **Purpose:** Clamshell close detection, sleep trigger
- **Uses:** Hall effect sensor (magnetic)

### 12. Trackpad (Multi-Touch Processor - MTP)
- **Driver:** `AppleMtpHIDDevice` (via MTP coprocessor)
- **Force Touch:** Pressure-sensitive trackpad with haptic feedback
- **AOP:** `spu_touch`, `spu_gesture` — touch/gesture events processed by AOP
- **Bus:** SPI to dedicated MTP chip
- **Security note:** MTP is a separate coprocessor with its own firmware. Force Touch data includes pressure levels — potential input inference.

### 13. Activity/Motion Sensors (Centauri/AOP)
- **AOP endpoints:** `spu_activity_alarm`, `spu_sedentary_alarm`, `aop_workout_detected`, `aop_ped_fence`, `aop_impact`
- **Daemon:** `aonsensed` (Always-On Sensor Daemon)
- **aonsensed entitlements:** ARKit, CoreML neural engine, camera, Bluetooth, Exclave conclave-host, unsandboxed
- **Purpose:** Activity classification, step counting, fall/impact detection, workout detection
- **Security note:** `aonsensed` is **unsandboxed** with Exclave conclave-host + CoreML neural engine access. This is an unusual privilege combination for a sensor daemon. Compromising aonsensed provides wide system access.

### 14. Wireless Charging Detection
- **AOP endpoint:** `aop_wireless_chrg`
- **Purpose:** MagSafe / wireless charging detection
- **Related:** `aop_romeo_unplug_detected`, `aop_juliet_unplug_detected` (accessory connect/disconnect)

---

## AOP Sensor Codenames Decoded

| Codename | Sensor/Function |
|----------|----------------|
| **Platinum** | Touch ID biometric processor |
| **Mesa** | Touch ID fingerprint sensor hardware |
| **Lisa** | Unknown sensor (dedicated AOP report channel) |
| **Osmium** | Unknown sensor (dedicated AOP report channel) |
| **Grape** | Unknown sensor (dedicated AOP report channel) |
| **Opal** | Unknown sensor (has reset capability) |
| **Rose** | UWB controller (stub — no hardware) |
| **Romeo** | Accessory unplug detection |
| **Juliet** | Secondary accessory unplug detection |
| **Brook** | Unknown AOP function |
| **Eclipse** | Unknown AOP function |
| **Wombat** | Unknown AOP function |
| **CT817** | ALS chip identifier |
| **CBLite** | Cable/connector light event |
| **TTW** | Tap-to-Wake |

---

## AOP SPU Functions

| SPU Function | Category |
|-------------|----------|
| `spu_als` | Ambient light |
| `spu_mesa_reset` | Touch ID reset |
| `spu_platinum` | Touch ID processing |
| `spu_activity_alarm` | Activity detection |
| `spu_sedentary_alarm` | Sedentary detection |
| `spu_gesture` | Gesture recognition |
| `spu_touch` | Touch events |
| `spu_rtp_hr` | Real-time processing - heart rate (stub?) |
| `spu_rtp_lisa` | Real-time processing - Lisa sensor |
| `spu_rtp_optical` | Real-time processing - optical sensor |
| `spu_rtp_ctrl` | Real-time processing - control |
| `spu_opal_reset` | Opal sensor reset |
| `spu_osmium` | Osmium sensor data |
| `spu_sshb` | Unknown (Secure Session Heartbeat?) |
| `spu_SCMHIDDebug` | **Debug interface** — SCM HID debug in production |

---

## Security Findings

### High Priority
1. **`aonsensed` is unsandboxed with wide privileges** — Exclave conclave-host + CoreML neural engine + camera + Bluetooth + ARKit. Most dangerous sensor daemon on the system.

2. **`spu_SCMHIDDebug` in production AOP** — Debug endpoint for SCM (Sensor Coprocessor Manager) HID subsystem. Present in AOP report legend, may be accessible for sensor data interception or injection.

3. **AOP as sensor trust root** — ALL motion/environment sensors route through AOP. AOP compromise = total sensor data control (accelerometer, gyro, compass, ALS, proximity, touch, gesture, activity, audio).

4. **Liquid detection on USB-C ports** — New attack surface. `liquiddetectiond` activates on USB port events. Could potentially be confused or used to trigger/prevent charging.

5. **20+ PMU power sensors** — Fine-grained power telemetry accessible via `AppleARMPMUPowerSensor`. Power analysis side-channels possible if UserClient access is permissive.

### Medium Priority
6. **nfc.log = Yes** — NFC debug logging enabled in production. Transaction data could be captured in system logs.

7. **Touch ID on SPI** — `AppleMesaUserClient` provides kernel interface to biometric sensor. Entitlement gated by `com.apple.stockholm.kext.entitlement` but worth verifying enforcement.

8. **iPhone sensor stubs in AOP firmware** — Heart rate (`spu_rtp_hr`), optical (`spu_rtp_optical`), workout detection, wireless charging detection — these are Watch/iPhone sensor features with code paths in AOP firmware on Mac. Even without physical sensors, the AOP code is present and potentially exploitable.

### Notable
9. **CT817 ALS chip** — Specific chip model exposed via IORegistry class name. Model identification enables targeted firmware analysis.

10. **LPMicInjection** — Low-power microphone injection path (`AppleExternalSecondaryAudio`) is always available for voice trigger. Secondary audio input path is a potential eavesdropping vector if AOP is compromised.

---

## Commands Used
```bash
system_profiler SPSensorsDataType
ioreg -l -w0 | grep -i 'sensor|accelero|gyro|ambient.?light|als|baro|magneto'
ioreg -r -c AppleSPUHIDInterface
ioreg -r -c AppleSPUHIDDevice
ioreg -r -c AppleSPUCT817
ioreg -l -w0 | grep "biosensor,mesa"
ioreg -r -n smctempsensor0
ioreg -l -w0 | grep -i liquid
ioreg -l -w0 | grep -o '"aop_[a-z_]*"' | sort -u
ioreg -l -w0 | grep -o '"spu_[a-z_A-Z]*"' | sort -u
ps aux | grep -i 'nfc\|aonsensed\|liquid'
codesign -d --entitlements - /usr/libexec/aonsensed
plutil -p /System/Library/LaunchDaemons/com.apple.liquiddetectiond.plist
```
