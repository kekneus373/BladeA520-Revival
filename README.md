# ZTE Blade A520 --- Android 11+ Bring-up Research

> **Status:** Early reconnaissance / feasibility investigation.\
> **Device:** ZTE Blade A520, hardware/model code **P637F10**.\
> **Current working ROM:** Unofficial Resurrection Remix 5.8.5 (Android
> 7.1.2).

This repository documents reverse-engineering and custom-ROM research
for the ZTE Blade A520. The long-term goal is to determine whether a
modern AOSP-based Android release (initially Android 11 or newer) can be
brought up on the device.

**This is a research goal, not a confirmed feasibility result.** The
device currently has a legacy MediaTek software stack, no reported
Treble support, and a 3.18 kernel. Do not assume that a Generic System
Image (GSI) can be flashed or that an Android 11 build will boot.

## Project principles

-   Preserve the currently working phone and its known-good Resurrection
    Remix installation.
-   Make and verify backups before any partition-writing or flashing
    operation.
-   Prefer read-only reconnaissance until the boot chain, partition
    layout, kernel sources, and vendor components are understood.
-   Keep proprietary device data private. Never publish IMEI, serial
    numbers, NVRAM/NVDATA, calibration data, or personal backups.
-   Separate verified observations from hypotheses and unverified
    community claims.
-   Respect upstream source licenses and redistribution restrictions for
    proprietary binaries.

## Device overview

 | Item | Observed value |
|---|---|
| Marketing name | ZTE Blade A520 |
| Hardware/model code | P637F10 |
| Product/device property | `A520` |
| SoC | MediaTek MT6737M family (legacy BSP naming also reports MT6735) |
| CPU | 4 × ARM Cortex-A53 |
| Current userspace ABI | `armeabi-v7a,armeabi` (32-bit) |
| GPU | ARM Mali family (`ro.hardware.egl=mali`) |
| RAM | 2 GB physical (observed `MemTotal` about 1,989,576 kB) |
| Internal storage | 16 GB eMMC nominal |
| Kernel | Linux 3.18.35, ARMv7 build |
| Current Android | 7.1.2 |
| Stock base fingerprint | Android 7.0 / `NRD90M` |
| Treble property | `ro.treble.enabled=false` |
| Security patch on current build | `2018-06-05` |
| Baseband | MediaTek `MOLY.LR9...` family, 2017-era |

The Cortex-A53 CPU core supports AArch64 architecturally, but the
currently observed boot chain, kernel, vendor libraries, and userspace
are 32-bit. Do not infer 64-bit Android support from the CPU core alone.
Treat **ARM32 as the initial investigation target** unless further
evidence proves otherwise.

### Build identifiers observed

-   Stock fingerprint:
    `ZTE/P637F10_RU/P637F10:7.0/NRD90M/20170803.205313:user/release-keys`
-   Current RR build identifier: `NJH47F-RR5.8.5-ZTE-A520`
-   RR package filename: `RR-N-v5.8.5-20180623-A520-Unofficial.zip`

The stock fingerprint identifies a 2017 Android 7.0 base; the currently
installed RR system reports Android 7.1.2.

## Partition and boot observations

Observed block-device aliases under:

`/dev/block/platform/mtk-msdc.0/11230000.msdc0/by-name`

  Partition    Block device   Approximate size / note
  ------------ -------------- ---------------------------------------------
  `boot`       `mmcblk0p7`    16 MiB
  `recovery`   `mmcblk0p8`    16 MiB
  `lk`         `mmcblk0p5`    MediaTek Little Kernel bootloader partition
  `system`     `mmcblk0p21`   About 3 GB
  `cache`      `mmcblk0p22`   About 400 MB
  `userdata`   `mmcblk0p23`   About 11 GB
  `nvram`      `mmcblk0p2`    Sensitive device-specific data
  `nvdata`     `mmcblk0p19`   Sensitive device-specific data
  `proinfo`    `mmcblk0p1`    Sensitive device-specific data
  `protect1`   `mmcblk0p3`    Sensitive device-specific data
  `protect2`   `mmcblk0p4`    Sensitive device-specific data
  `metadata`   `mmcblk0p20`   Metadata

Other secure/vendor-specific partitions are present. This list is not a
complete partition map and should be revalidated against the actual
device before any operation.

There is no separate `vendor` partition in the observed layout. The
device reports `ro.treble.enabled=false`. A GSI is therefore **not a
straightforward installation path**. A legacy, device-specific bring-up
or a carefully engineered Treble conversion would need investigation;
neither is established as feasible.

Observed boot arguments included `androidboot.hardware=mt6735`, a
MediaTek console, and a serial-number parameter. Do not copy
serial-bearing boot arguments into public logs or documentation.

## Current software and development environment

-   Bootloader: unlocked.
-   Recovery: TWRP installed and working.
-   Root: Magisk / full root shell available.
-   Working custom ROM: unofficial Resurrection Remix 5.8.5, Android
    7.1.2.
-   Host machine: NixOS i5-5300U laptop.
-   Remote build station: Arch + Ubuntu 22.04 in Docker
    (i5-4670, 8 GB RAM, 750 GB HDD)
-   Device connection: USB ADB on host + ADB-over-Wi-Fi on remote.
-   A full stock TWRP backup, The stock firmware archive and RR ZIP
    are in place
-   VS Code with Claude extenions

### Firmware leads

-   [Stock firmware information/download page](https://firmwarefile.com/zte-blade-a520/)
-   Reported package filename:
    `ZTE_Blade_A520_MT6737M_V1.0.0B12_03082017.zip`
-   RR package: `RR-N-v5.8.5-20180623-A520-Unofficial.zip`,
    `RR-N-v5.8.5-20181214-ZTE-Blade-A520.zip`

## Device Tree reconnaissance

The live Device Tree filesystem is available on the rooted phone at:

`/sys/firmware/devicetree/base`

Observed facts:

-   `/sys/firmware/fdt` was not present.
-   A full live device tree was extracted from the phone:

    - 2,334 files, 481 directories; decompiled DTS is about 3,297 lines.
    - Four Cortex-A53 CPU nodes.
    - Memory map describes approximately 2,035 MiB.
    - MediaTek display pipeline includes MTKFB, DSI, DISPSYS,
      DISP_OVL, DISP_RDMA and related nodes.
    - Generic "lcm" node exists, but the exact panel/LCM driver
      has not yet been identified.
    - Touch configuration:
      resolution 720x1280,
      compatible "mediatek,mt6735-touch",
      maximum five touch points,
      three touch keys.
    - I2C bus 1 has:
      cap_touch at address 0x38,
      i2c_lcd_bias at address 0x3e.
    - The exact touchscreen IC and LCD panel are still unknown.
    - DTS contains several alternative sensor entries; do not assume
      every listed sensor is physically present.
    - Reserved memory includes ATF, pstore, RAM console, modem and
      connectivity allocations. Preserve these contracts when adapting
      the device tree.

## IMPORTANT SOURCE REPOSITORIES

**1. Original ZTE P637F10 kernel source:**

https://github.com/mosya234/ALPS_8.1_V2.71_kernel-3.18_zte_P637F10

This is the buildable TWRP Oreo kernel source crafted by a 4PDA developer
Toshodan. Whether it can run an actual ROM is unknown (the guy vanished).

**2. Leagoo M8 Pro sibling kernel:**

https://github.com/Programier/android_kernel_3.18.119_leagoo_m8_pro

The Leagoo M8 Pro is a close MediaTek platform sibling, but has
some different physical components. A developer called Programier
reportedly built a working 64-bit Android Pie port for it, which
was said to run smoothly. Investigate this project carefully:
it may provide useful ARM64 kernel, platform, and device-porting
changes, but do not blindly copy its board configuration.

See the [Leagoo M8 Pro](#interesting-lead-leagoo-m8-pro) section below.

## Known technical gotchas

1.  **Kernel age:** Linux 3.18.35 is substantially older than kernels
    commonly used by modern Android releases. Compatibility work may be
    extensive.
2.  **MediaTek BSP dependence:** Camera, audio, radio/RIL, GPU, power,
    sensors, connectivity, and other functions may depend on proprietary
    MediaTek HALs and vendor libraries.
3.  **No Treble:** The current software reports Treble disabled and has
    no observed separate vendor partition.
4.  **32-bit stack:** The installed system is ARM32. AArch64 CPU
    capability does not establish a working 64-bit boot chain or vendor
    stack.
5.  **Memory/performance:** 2 GB RAM is more workable than 1 GB, but
    modern Android may still be constrained by bandwidth.
6.  **Source availability:** Availability and licensing of the exact
    kernel source, device tree, and vendor components have not yet been
    established.
7.  **Boot image details:** Boot image format, ramdisk contents, DTB
    placement, and bootloader behavior still need inspection.
8.  **Hardware bring-up:** Wi-Fi, Bluetooth, GPS, cellular radio,
    camera, audio, sensors, display, charging, suspend, and power
    management all need individual validation.

## Interesting lead: Leagoo M8 Pro

**1. Initial Finding: Potential Hardware Platform Connection**
The ZTE Blade A520 and Leagoo M8 Pro may share a motherboard or closely related hardware platform, which could enable reuse of Leagoo device tree, kernel configuration, and vendor research rather than starting from scratch.

**2. Critical Distinction: Bluetooth Name is Not Proof**
A Bluetooth device name of "M8 pro" is a clue, not confirmation of shared hardware. Bluetooth names are configurable software properties, and a ROM port can retain the original device's Bluetooth name even after being adapted to another phone.

**3. Leagoo M8 Pro / F5C Specifications**
- Platform: MT6737M
- FreemeOS Android 6.0
- Internal project: droi6737t
- Firmware identifier: F5C62WE1
- Source: Community firmware archive information (gsmforum.ru)

**4. Different Project Identifiers Indicate Different BSP Configurations**
Both devices are in the same MediaTek platform family, but the different project identifiers (zte6737m vs. droi6737t) suggest different device-specific BSP configurations, even if they share lower-level MediaTek components.

**5. Three Levels of Hardware Relationship**
- **Same SoC** (MT6737M): Confirmed for both devices
- **Shared board design** (same PCB or closely related hardware): Unconfirmed
- **Same device with different branding** (Leagoo M8 Pro is essentially the A520): Not established

**6. What Sharing a SoC Does NOT Guarantee**
Even with the same SoC, devices may differ in display panel, touch controller, camera sensors, modem configuration, memory layout, or bootloader.

**7. Evidence of ROM Community Connection**
The Leagoo M8 Pro firmware discussion lists Resurrection Remix 5.8.5 among its custom ROMs, making the relationship between ROM communities worth investigating. Potential reuse includes:

- MediaTek common kernel components
- Some MT6737M hardware configuration
- Shared proprietary libraries (if interfaces and hardware dependencies match)
- Existing Android 7.x porting knowledge

**8. What NOT to Do Blindly**
Do not transplant the entire device tree or boot image without verification.

**9. Key Research Question**
Is the A520's RR 5.8.5 build actually derived from the Leagoo M8 Pro's RR 5.8.5 build? If established, this would provide a much better starting point for tracing the existing port and understanding which hardware differences were already handled.

**Overall Assessment:** This is a promising lead—potentially a very useful one—but not a guaranteed shortcut. Further investigation is needed to confirm the actual relationship between these devices.

## Proposed investigation roadmap (follow or not depends on situation)

1.  Extract and inspect the stock boot image, recovery image, ramdisk,
    and DTB.
2.  Identify the exact kernel source/BSP and applicable license
    obligations.
3.  Extract and inventory proprietary blobs from the stock
    firmware/backup without publishing device-specific secrets.
4.  Map the existing Android 7.x device configuration, init scripts,
    fstab, SELinux policy, HALs, and proprietary dependencies.
5.  Decide whether a legacy device-specific Android build or a
    Treble-conversion experiment is technically justified.
6.  Only after a reproducible build strategy exists, attempt a minimal
    bootable image.
7.  Bring up hardware incrementally and maintain a tested compatibility
    matrix.
8.  Fully document reproducible build steps, known failures, recovery
    procedures, and licensing.
9.  GitHub release after full human test.

## Safety and backup rules

-   Keep the known-good RR installation and stock backup intact.
-   Verify recovery access and a tested restore path before flashing
    anything.
-   Never write to `preloader`, `lk`, `nvram`, `nvdata`, `proinfo`,
    `protect*`, calibration, or other device-specific partitions as part
    of casual experiments.
-   Do not publish raw dumps of NVRAM/NVDATA, modem calibration, unique
    identifiers, or personal userdata.
-   Prefer read-only commands and checksums for reconnaissance.
-   Never assume a partition name, offset, or image from another MT6737
    device matches this A520.
-   Do not flash a GSI merely because the CPU architecture appears
    compatible.

## Evidence status

This document consolidates observations reported during initial
reconnaissance. It is not a substitute for fresh command output from the
device. Re-check measurements and partition mappings before acting, and
**update this README** when new evidence supersedes an observation.
