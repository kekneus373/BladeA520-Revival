# P637F10 Android 11+ feasibility report

Date: 2027-01-01. Method: source and firmware analysis, plus read-only ADB
queries (root only to read `lk`, `tee1` and `tee2`). Nothing was flashed
or changed on the phone. Updated the same day after the 3.18.35 rebuild.

Labels: **[V]** verified from files or the device, **[I]** inference,
**[U]** unknown.

## Conclusions

1. Android 11 on a 32-bit userspace is the realistic target. Expect a long
   HAL/blob effort; the kernel is not the only obstacle.
2. The bootloader and TEE installed on the phone contain a 64-bit kernel boot
   path. A 64-bit kernel is plausible but has not been booted on this phone.
3. 64-bit userspace is not currently practical: stock has no 64-bit blobs.
4. Android 12+ is not realistic on 3.18 (no cgroup eBPF). It would need the
   4.9 kernel, which supports MT6735M only as ARM32 in the available tree.
5. ZTE's 3.18.35 source, believed lost, is still downloadable from ZTE.

## Kernel sources

| Tree | Version | P637F10 support |
|---|---|---|
| ZTE official release (March 2017) | 3.18.35 | `zte6737m_35g_n`, ARM32 |
| `ALPS_8.1_V2.71_kernel-3.18_zte_P637F10` (Toshofan) | 3.18.79-o1 | `zte6737m_35g_n`, ARM32 |
| `android_kernel_3.18.119_leagoo_m8_pro` | 3.18.119 | none; `m8_pro`, ARM32 and ARM64 |
| `Leagoo_M8_Pro_kernel-4.9` | 4.9.188 | none; `m8_pro`, ARM32 only |

### ZTE official source

- URL: `http://download.ztedevices.com/device/global/support/opensource/2/20170323_02/ZTE_BLADE_A520_kernel.tar.gz`
- Archived locally at `/workspace/STOCK/zte-opensource-3.18.35/` (not in Git).
- SHA-256 as downloaded: `66ae16dae7cde959083956466fe595b65ee56de66dc41cdc63fd8eaf1db7a9a1`.
  It is gzipped twice.
- [V] All 954 source paths embedded in the stock kernel binary exist in this
  tree, and it has the `zte6737m_35g_n` defconfig, DTS and DWS.
- [I] It is the source line of the running kernel. It predates that binary by
  about five months.
- [V] It builds unmodified and closely matches stock, but is not the exact
  revision. See [kernel-3.18.35-rebuild.md](kernel-3.18.35-rebuild.md).
- [V] RR 5.8.5 (20181214) uses the unmodified stock kernel: its decompressed
  image is byte-identical to the one in the stock B12 firmware.

## Hardware

| Part | Finding | Evidence |
|---|---|---|
| Panel | ILI9881C, Skyworth module: `ili9881c_dsi_vdo_skyworth_hd720` [V] | name passed by LK in live `atag,videolfb` |
| Touch | FocalTech, I2C 1-0038, driver `ft5x0x` [V]; probably FT3327 [I] | bound driver; source pairs "chuangwei" (Skyworth) with FT3327 firmware |
| Accelerometer | N2DM, 2-0008 [V] | bound driver |
| Light/proximity | LTR559, 2-0023 [V] | bound driver |
| Gyro, compass, NFC | nodes exist, no driver bound; no such sensors reported [V] | sysfs, sensorservice |
| Cameras | S5K4H8 (CAM1), S5K4H9 (CAM2) [V] | `/proc/driver/camera_info` |
| Flash LED | LM3642, 2-0063 [V] | bound driver |
| Charger | switching charger at 2-006a [V]; FAN5405-compatible [I] | bound driver; ZTE defconfig |
| Wi-Fi/BT/GPS/FM | MT6735 CONSYS, MT6627 FM firmware [V] | defconfig, blobs |
| Modem | ECCCI, MD1 [V] | defconfig, properties |
| Audio | MediaTek `mt_soc_audio_v3`, `mt-snd-card` [V] | binary paths, `/proc/asound` |
| GPU | Mali-T720, kernel driver and blob both r12p1 [V] | DTB, binary strings |

Other A520 units may have a different panel: LK and the kernel support five.

Corrections to earlier notes: `boot` and `recovery` are 16 MiB each, not 8.

## 64-bit feasibility

[V] From the 2017-08-03 B12 firmware files:

- TrustZone image: AArch64 ATF for mt6735, including
  `bl31_plat_get_next_kernel64_ep_info` and a "Kernel is 64Bit" path.
- LK disassembly: it reads the **third** field of `bootopt=`. `64` selects the
  64-bit path, which ends in an SMC after printing `[LK]jump to K64`. Stock
  uses `64S3,32N2,32N2`; a 64-bit kernel needs `64S3,32N2,64N2`.
- LK halts on that path unless the boot header's kernel address has its low
  19 bits clear. The stock address `0x40008000` fails; `0x40080000` passes.
- A limit of `0x1c00000` (28 MiB) is passed to the kernel decompressor.

### Installed bootloader compared with B12

[V] The phone's LK and TEE are a later build than B12: both are stamped
2017-10-20, the same date as the kernel in the TWRP backup.

| Partition | SHA-256 of the whole partition |
|---|---|
| `lk` | `66a051d3ef1ba97a995efdd27bf470848f3101f506a86313ed2950001a95df76` |
| `tee1`, `tee2` (identical) | `fa47710dc134c6c7b5ef53e28ba54302b0e7ebd016338613dc16af26f152d8b4` |

- [V] TEE: the 64,512-byte ATF image differs from B12 only in the build
  timestamp and one block of about 256 bytes near the start, probably a
  signature or hash [I]. The 64-bit kernel path is present.
- [V] LK: 84 bytes smaller than B12. In the boot code (`0x1a100`-`0x1b200`) the
  `bootopt` parser, 64-bit branch, 19-bit alignment test and 28 MiB limit are
  all present at the same offsets. The differences there look like relocated
  branch targets and literals [I]. The rest of LK was not compared in detail.
- [U] Whether this path works: no 64-bit kernel has been booted on the phone.
- The installed firmware is newer than the B12 package, so B12 is not an exact
  restore image for this phone's `lk` or `tee1/2`.

| Layer | Status |
|---|---|
| CPU, ATF, LK | support present in the installed firmware [V]; untested |
| Platform kernel | `ARCH_MT6735M` exists for ARM64 in all three 3.18 trees [V] |
| P637F10 ARM64 board files | none; must be written [V] |
| 64-bit vendor blobs | none in stock: zero `lib64` entries [V] |

ZTE's release has an ARM64 project, `zte6737m_65_n`, but its panel, touch,
cameras and 512 MiB memory map are not the A520's. Treat it as a template, not
proof that ZTE ran 64-bit.

## What the Leagoo work provides

- [V] `ARCH_MT6735M` in `arch/arm64/Kconfig` is identical to the ZTE-side
  tree. Base power, SPM, M4U and `eccci1` code is also identical.
- [V] The "x64" commit `3cd49fed` mostly adds a board DTS and defconfig, edits
  `mt6735m.dts`, and adds an ARM64 GSL touch binary. MediaTek had already
  supplied the ARM64 platform port.
- Reusable: build fixes (`1133114f`), the structure of `m8_pro.dts` and
  `leagoo_defconfig`, and 3.18.119 updates.
- Do not copy: RM68200 panel, GSL touch, MXC400x accelerometer, BQ24157
  charger, fingerprint, GalaxyCore/SuperPix cameras, battery tables, DWS/GPIO.
- [U] The reported 64-bit Pie ROM. No device or vendor tree was found among
  Programier's public repositories.

## Gaps in the 3.18.79 tree

- [V] No N2DM driver. It exists in ZTE's source at
  `drivers/misc/mediatek/accelerometer/n2dm-new`, written for the older sensor
  framework, so it needs porting to `sensors-1.0`.
- [V] Its configured Mali driver is r18p0; the stock blob is r12p1. These
  generally have to match [I]. The tree also contains r12p1, so this is a config
  change; five r12p1 files differ from ZTE's copy.
- [V] Not a gap (corrected): `CONFIG_LEDS_LM3642` is off in ZTE's own 3.18.35
  config too. The flash is driven by `constant_flashlight`.
- [V] The TWRP build enables `ANDROID_BINDER_IPC_32BIT`, and so does ZTE's
  3.18.35 config. Keep it for tests under Nougat; disable it for Android 11.
- [V] No Wi-Fi, Bluetooth, GPS or FM driver in the source, and the stock Nougat
  libraries use display, sensor and alarm commands it rejects. See
  [kernel-3.18.79-baseline.md](kernel-3.18.79-baseline.md).
- [V] It has booted as a recovery. Modem, camera, audio, Wi-Fi and suspend
  under a full ROM are [U].

## Routes

| Route | For | Against | Verdict |
|---|---|---|---|
| ARM32 legacy, Android 11 | matches every existing blob | Nougat HALs need shims or newer donors | **Recommended** |
| ARM64 kernel, 32-bit userspace | firmware path exists; keeps 32-bit blobs | new DTS; driver compat-ioctl bugs; little user benefit | Side experiment |
| Full ARM64 | runs 64-bit apps | no blobs; more RAM use on 2 GB | Not now |
| Treble conversion | could allow GSIs | needs HIDL HALs, VNDK and a vendor partition | Later, if Android 11 HALs work |
| ARM32 4.9 kernel | has cgroup-BPF code for Android 12+ | no A520 panel, S5K4H9, N2DM or LTR559 driver | Long term |

For Treble, the 400 MiB `cache` partition is a possible `/vendor` without
repartitioning [I]. Its fit has not been checked.

LineageOS states that in-kernel eBPF became a hard requirement with Android 12
and that 3.18 lacks it: <https://lineageos.org/Sunsetting-LineageOS-18.1/>

### Possible HAL donor

`mosya234/ALPS_p0_zte_a476` is an ARM32 Android 9 project for the related ZTE
Blade A476, with 3.18 and 4.9 kernel board files. It is an overlay on a
MediaTek BSP, not a complete tree. Hardware match, completeness and licensing
are [U].

## Plan

Each stage needs the owner's go-ahead. Flashing needs separate approval.

1. **Preserve and verify. Done 2027-01-01.** Archive ZTE's tarball. Hash the phone's `lk` and
   `tee1` against B12 (read-only, needs root).
   *Pass:* hashes match, or the differing images are analysed.
2. **Rebuild 3.18.35 ARM32. Done 2027-01-01**, not booted. GCC 4.8/4.9 `arm-eabi`,
   `zte6737m_35g_n_defconfig`.
   *Pass:* clean build; DTB and symbols compared with stock.
3. **Choose the ROM kernel.** Step 3A (2027-01-01) recommended 3.18.35 plus newer
   Binder code, and the owner chose that route the same day. Step 3B built it
   (2027-01-01); the new Binder passes its emulator tests but has not run on
   the phone, see
   [kernel-3.18.35-binder.md](kernel-3.18.35-binder.md). Superseded plan:
   **make 3.18.79 ROM-ready.** Port N2DM, select Mali r12p1, check charger, touch
   and LTR559 settings. Keep the DTS and reserved memory as they are.
   *Pass:* clean build, explained DTB diff, image under 16 MiB.
4. **Test that kernel with the current Nougat ROM.** This separates kernel
   faults from Android 11 faults.
   *Pass:* display, touch, GPU, Wi-Fi, calls, audio, cameras, charging, suspend.
5. **Android 11 device tree (LineageOS 18.1, ARM32).** Order: boot to ADB,
   display, touch, storage, Wi-Fi/BT, audio, RIL, camera. SELinux stays
   permissive until boot is stable, then enforcing.
6. **Optional ARM64 kernel.** Start from `k37mv1_64_bsp_defconfig`; derive the
   DTS from the live A520 tree.
   *Pass before any boot test:* `bootopt`, load address, size and DTB verified.

### Build prerequisites

- ARM32 GCC 4.8 is in `/workspace/toolchains`. AArch64 GCC 4.9 is not installed.
- The build host has 4 cores and 8 GB RAM. That is fine for kernels, but a full
  Android 11 build will probably need 16 GB or more, or a rented builder.

### Recovery requirements before any flash

- Known-good `boot` and `recovery` images with checksums, and a tested restore.
- [V] `nvram`, `nvdata`, `protect1/2` and `proinfo` were read with root under
  Android on 2027-01-01 (the TWRP used does not expose them), plus `lk` and
  `tee1`. Each copy matches the on-device hash. `nvdata` and `protect1/2` were
  mounted at the time. Restoring them has not been tested.
- These copies hold the IMEI and calibration data: keep them private, never in
  Git, with a second copy off the build machine.
- Never write `preloader`, `lk`, `tee1/2` or identity partitions.
