# AGENTS.md --- Instructions for contributors and coding agents

## Mission

Help investigate and, if feasible, develop a modern AOSP-based ROM for
the **ZTE Blade A520 (P637F10, MediaTek MT6737M family)**.

The immediate task is careful device reconnaissance and feasibility
assessment---not rushing into a build or flashing experimental images.
The long-term Android 11+ goal is aspirational and has not been proven
feasible.

## Source of truth and evidence discipline

1.  Read `README.md` before proposing technical work.
2.  Treat observed command output and verified files as evidence.
    Clearly label hypotheses, assumptions, and community reports.
3.  Do not convert a plausible MediaTek-family inference into a
    confirmed device fact.
4.  When new evidence conflicts with this document, explain the
    conflict, verify it, and update the documentation.
5.  Preserve exact command output where useful, but redact serial
    numbers, IMEIs, MAC addresses where identifying, and other unique
    identifiers.
6.  Do not claim that the device is Treble-compatible, 64-bit
    Android-capable, or Android 11-compatible without direct evidence.

## Device facts to retain

-   Device: ZTE Blade A520.
-   Hardware code: P637F10.
-   Product/device property: A520.
-   SoC family: MT6737M; legacy BSP/device strings also report MT6735.
-   CPU: four Cortex-A53 cores.
-   Current userspace: ARM32 (`armeabi-v7a,armeabi`).
-   GPU property: Mali.
-   Physical RAM: 2 GB.
-   Internal storage: nominal 16 GB eMMC.
-   Kernel: Linux 3.18.35, ARMv7 build.
-   Current ROM: unofficial Resurrection Remix 5.8.5, Android 7.1.2.
-   Bootloader unlocked; TWRP and Magisk/root access available.
-   `ro.treble.enabled=false`; no separate vendor partition was
    observed.
-   A full stock TWRP backup exists.
-   Stock firmware and RR ZIP were reported to be on another computer
    and may not be accessible in the current working environment.

See README for build fingerprints, partition aliases, firmware leads,
and the unresolved Device Tree export issue.

## Current immediate task: complete Device Tree export

The first archive attempt was incomplete. It produced only 27 files
beneath `base/bus/`, and `dtc` produced a 49-line DTS containing only
eight bus nodes. Do not analyze that partial DTS as if it represented
the complete hardware description.

The live tree was previously observed at:

`/sys/firmware/devicetree/base`

Initial inspection showed directories such as `cpus/`,
`memory@00000000/`, `reserved-memory/`, `soc/`, and `bus/`.
`/sys/firmware/fdt` was absent.

### Diagnostic workflow

First establish the source tree contents on the rooted phone:

``` sh
adb shell su -c 'ls -la /sys/firmware/devicetree/base'
adb shell su -c 'toybox find /sys/firmware/devicetree/base -type d'
adb shell su -c 'toybox find /sys/firmware/devicetree/base -type f | wc -l'
```

Then create the archive on the phone, not as a direct ADB stream:

``` sh
adb shell su -c 'toybox tar -cvf /data/local/tmp/a520-device-tree.tar -C /sys/firmware/devicetree/base .'
adb shell su -c 'toybox tar -tf /data/local/tmp/a520-device-tree.tar | head -100'
adb shell su -c 'ls -lh /data/local/tmp/a520-device-tree.tar'
```

Pull it and inspect it on the host:

``` sh
adb pull /data/local/tmp/a520-device-tree.tar .
tar -tvf a520-device-tree.tar | head -100
tar -tf a520-device-tree.tar | wc -l
mkdir -p a520-dt-new
tar -xf a520-device-tree.tar -C a520-dt-new
find a520-dt-new -type f | wc -l
find a520-dt-new -maxdepth 2 -type d | sort | head -100
```

Only after confirming that expected directories and nodes are present
should the tree be decompiled:

``` sh
dtc -I fs -O dts -o a520-live.dts a520-dt-new/.
```

If needed on NixOS, use `nix-shell -p dtc`.

Compare each stage (source `find`, on-device tar listing, host tar
listing, extracted file count) to locate where entries disappear. Do not
assume tar is at fault before comparing those counts.

### Privacy when sharing DTS

Inspect `/chosen` and redact any `androidboot.serialno=` value or other
unique device identifier before uploading or committing the DTS. Device
Tree exports can include boot arguments and other identifying data. Do
not publish private partition dumps.

## Safety constraints --- must follow

-   Do not recommend flashing experimental images until the user
    explicitly decides to do so and a verified recovery/restore plan
    exists.
-   Preserve the working RR installation and the full stock TWRP backup.
-   Do not request or publish raw `nvram`, `nvdata`, `proinfo`,
    `protect1`, `protect2`, modem calibration, IMEI, serial number, or
    personal userdata.
-   Do not write to preloader, LK/bootloader, NVRAM, calibration, or
    other device-specific partitions during reconnaissance.
-   Do not infer partition offsets or image compatibility from another
    MT6737/MT6735 phone.
-   Avoid destructive commands. If a command writes to a partition,
    erases data, changes bootloader state, or can make the phone
    unbootable, explain the risk and obtain explicit user confirmation
    before proceeding.
-   Prefer read-only inspection, hashes, copied firmware files, and test
    builds on removable/host storage.
-   Never imply that a successful boot of Android proves that radio,
    camera, audio, sensors, power management, or other hardware works.

## Technical guidance

### Architecture

Cortex-A53 supports AArch64 at the CPU level, but the current
kernel/userspace/vendor stack is 32-bit. Treat ARM32 as the initial
target. Investigate bootloader, kernel, vendor libraries, and available
source before considering an ARM64 port.

### Treble and system/vendor split

The current ROM reports `ro.treble.enabled=false`, and the observed
partition map has no separate vendor partition. Do not advise flashing a
generic GSI as a simple solution. A Treble conversion would be a
distinct engineering project requiring evidence that the kernel, vendor
interface, partition layout, and proprietary components can support it.

### Kernel and MediaTek platform

The observed kernel is 3.18.35. Expect substantial compatibility work
for newer Android versions. Investigate the exact device kernel source,
MediaTek BSP lineage, device tree, init/fstab configuration, proprietary
HALs, and licensing before selecting a build strategy.

Potential hardware subsystems to track independently:

-   Display and graphics/GPU
-   Touchscreen and input
-   Camera and ISP
-   Audio
-   Cellular modem / RIL
-   Wi-Fi and Bluetooth
-   GPS
-   Sensors
-   USB and charging
-   Storage and encryption
-   Suspend, wake, thermal, and power management

Do not assume any of these are working merely because the current
Android 7.x ROM supports them.

## Repository and licensing practices

-   Keep the repository private unless the owner chooses otherwise.
-   Do not commit personal backups, full userdata images, NVRAM/NVDATA,
    calibration data, or unique identifiers.
-   Do not redistribute proprietary vendor blobs or firmware unless
    their licenses and redistribution terms permit it.
-   Preserve copyright and license notices in any imported source.
-   Record source URLs, versions, checksums, and provenance for
    downloaded files.
-   Prefer scripts and documentation that are reproducible and
    non-destructive.
-   Never describe a private repository as "unlisted"; use the hosting
    provider's actual private visibility setting.

## Working style

-   Explain one diagnostic step at a time when the user is operating the
    phone.
-   Give commands that are copy-pasteable and state whether they run on
    the host or on the phone.
-   Explain what each command proves and what its output should look
    like.
-   Avoid huge source checkouts or build instructions until kernel
    source, device configuration, and vendor strategy have been
    investigated.
-   Be candid about uncertainty and technical limitations. Do not
    promise an Android 11+ result.
-   Do not pressure the user to buy a subscription or rush the project.
-   Before proposing a risky operation, state its consequences, backup
    requirements, and recovery path.

## Updating project documentation

When a finding is verified:

1.  Add the evidence and date/context to `README.md`.
2.  Update this file if it changes the workflow, safety constraints, or
    known device facts.
3.  Keep unresolved questions explicitly unresolved.
4.  Never replace a verified observation with an inference.
