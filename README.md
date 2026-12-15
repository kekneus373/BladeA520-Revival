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

  -----------------------------------------------------------------------
  Item                                Observed value
  ----------------------------------- -----------------------------------
  Marketing name                      ZTE Blade A520

  Hardware/model code                 P637F10

  Product/device property             `A520`

  SoC                                 MediaTek MT6737M family (legacy BSP
                                      naming also reports MT6735)

  CPU                                 4 × ARM Cortex-A53

  Current userspace ABI               `armeabi-v7a,armeabi` (32-bit)

  GPU                                 ARM Mali family
                                      (`ro.hardware.egl=mali`)

  RAM                                 2 GB physical (observed `MemTotal`
                                      about 1,989,576 kB)

  Internal storage                    16 GB eMMC nominal

  Kernel                              Linux 3.18.35, ARMv7 build

  Current Android                     7.1.2

  Stock base fingerprint              Android 7.0 / `NRD90M`

  Treble property                     `ro.treble.enabled=false`

  Security patch on current build     `2018-06-05`

  Baseband                            MediaTek `MOLY.LR9...` family,
                                      2017-era
  -----------------------------------------------------------------------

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
  `boot`       `mmcblk0p7`    8 MB
  `recovery`   `mmcblk0p8`    8 MB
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
-   Host machine: NixOS laptop.
-   Device connection: ADB.
-   A full stock TWRP backup exists.
-   The stock firmware archive and RR ZIP are currently stored on
    another computer, not available on the laptop during the initial
    reconnaissance session.

### Firmware leads

-   Stock firmware information/download page:
    <https://firmwarefile.com/zte-blade-a520/>
-   Reported package filename:
    `ZTE_Blade_A520_MT6737M_V1.0.0B12_03082017.zip`
-   RR package: `RR-N-v5.8.5-20180623-A520-Unofficial.zip` (previously
    located via 4PDA; access may be Cloudflare-gated).

Verify downloaded files, provenance, checksums where available, and
exact device compatibility before using them. A firmware package for a
similarly named device is not automatically compatible.

## Device Tree reconnaissance

The live Device Tree filesystem is available on the rooted phone at:

`/sys/firmware/devicetree/base`

Observed facts:

-   `/sys/firmware/fdt` was not present.
-   `/sys/firmware/devicetree/base` was present.
-   Initial directory inspection showed entries including `cpus/`,
    `memory@00000000/`, `reserved-memory/`, `soc/`, `bus/`, and MediaTek
    peripheral nodes.
-   `cpus/` contained `cpu@000` through `cpu@003`.
-   The tree included MediaTek peripheral descriptions such as GPIO,
    connectivity, audio, display, ISP, storage, and sensor-related
    nodes.

### Incomplete archive: current unresolved issue

An initial archive was created with:

``` sh
adb exec-out su -c 'toybox tar -C /sys/firmware/devicetree -cf - base' > a520-device-tree.tar
```

It extracted into a directory containing only 27 property files and a
small subset of nodes under `base/bus/`. The resulting decompiled DTS
was only 49 lines and contained eight bus nodes. It was **not a complete
Device Tree dump**.

The laptop-side extracted tree contained:

``` text
a520-dt/base/
└── bus/
    ├── audio@11220000/
    ├── default/
    ├── DEVAPC_AO@10007000/
    ├── DISP_COLOR@0x1400C000/
    ├── gps/
    ├── ISP_SYSR@0x15000000/
    ├── mt_soc_voip_bt_out@11220000/
    └── SLEEP@0x10006000/
```

A later proposed diagnostic procedure has **not yet been reported as
completed**:

1.  Count files and list directories directly on the phone.
2.  Create a verbose archive on-device under `/data/local/tmp/`.
3.  List the archive on-device.
4.  Pull it with `adb pull`.
5.  List and extract it on NixOS.
6.  Compare entry counts and directory trees.

Suggested commands:

``` sh
adb shell su -c 'ls -la /sys/firmware/devicetree/base'
adb shell su -c 'toybox find /sys/firmware/devicetree/base -type d'
adb shell su -c 'toybox find /sys/firmware/devicetree/base -type f | wc -l'
```

Then archive locally on the phone:

``` sh
adb shell su -c 'toybox tar -cvf /data/local/tmp/a520-device-tree.tar -C /sys/firmware/devicetree/base .'
adb shell su -c 'toybox tar -tf /data/local/tmp/a520-device-tree.tar | head -100'
adb shell su -c 'ls -lh /data/local/tmp/a520-device-tree.tar'
```

Pull and inspect on the laptop:

``` sh
adb pull /data/local/tmp/a520-device-tree.tar .
tar -tvf a520-device-tree.tar | head -100
tar -tf a520-device-tree.tar | wc -l
mkdir -p a520-dt-new
tar -xf a520-device-tree.tar -C a520-dt-new
find a520-dt-new -type f | wc -l
find a520-dt-new -maxdepth 2 -type d | sort | head -100
```

If the extracted tree is complete, decompile it:

``` sh
dtc -I fs -O dts -o a520-live.dts a520-dt-new/.
```

On NixOS, install/run the Device Tree Compiler with an appropriate Nix
package environment, for example:

``` sh
nix-shell -p dtc
```

Warnings from `dtc` about missing cells, phandles, or incomplete runtime
properties may occur. Review them rather than assuming every warning is
fatal.

**Diagnostic interpretation:**

-   If the phone-side `find` sees only a few files, investigate source
    path and Device Tree filesystem visibility.
-   If phone-side `find` sees many files but the on-device tar listing
    is short, investigate Toybox tar traversal/behavior.
-   If on-device tar lists all entries but the laptop copy does not,
    investigate transfer/archive integrity.
-   Do not proceed to hardware conclusions from the 49-line partial DTS.

Before sharing a complete DTS, inspect `/chosen` and redact
`androidboot.serialno=` or other unique identifiers.

## Known technical risks and open questions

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
    modern Android may still be constrained by memory and storage
    bandwidth.
6.  **Source availability:** Availability and licensing of the exact
    kernel source, device tree, and vendor components have not yet been
    established.
7.  **Boot image details:** Boot image format, ramdisk contents, DTB
    placement, and bootloader behavior still need inspection.
8.  **Hardware bring-up:** Wi-Fi, Bluetooth, GPS, cellular radio,
    camera, audio, sensors, display, charging, suspend, and power
    management all need individual validation.

## Proposed investigation roadmap

1.  Finish and verify a complete live Device Tree export.
2.  Preserve and inventory the stock TWRP backup and exact stock
    firmware package.
3.  Extract and inspect the stock boot image, recovery image, ramdisk,
    and DTB.
4.  Identify the exact kernel source/BSP and applicable license
    obligations.
5.  Extract and inventory proprietary blobs from the stock
    firmware/backup without publishing device-specific secrets.
6.  Map the existing Android 7.x device configuration, init scripts,
    fstab, SELinux policy, HALs, and proprietary dependencies.
7.  Decide whether a legacy device-specific Android build or a
    Treble-conversion experiment is technically justified.
8.  Only after a reproducible build strategy exists, attempt a minimal
    bootable image.
9.  Bring up hardware incrementally and maintain a tested compatibility
    matrix.
10. Document reproducible build steps, known failures, recovery
    procedures, and licensing.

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
update this README when new evidence supersedes an observation.
