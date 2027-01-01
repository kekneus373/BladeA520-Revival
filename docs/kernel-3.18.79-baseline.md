# 3.18.79 baseline and vendor library compatibility

Date: 2027-01-01. Labels: **[V]** verified, **[I]** inference, **[U]** unknown.

## Result

Toshofan's 3.18.79 kernel builds, but it is a **recovery kernel, not a complete
phone kernel**: its source has no Wi-Fi, Bluetooth, GPS or FM driver. It also
rejects some commands that the stock Nougat libraries use for display, sensors,
alarms and the GPU helper.

**Recommendation for step 3B:** use ZTE's 3.18.35 as the base and bring over the
newer Binder code that Android 11 needs, instead of bringing ZTE's drivers over
to 3.18.79. Neither rebuilt kernel has been booted.

## Build

- Source: `ALPS_8.1_V2.71_kernel-3.18_zte_P637F10`, commit `8dc97f04`, copied to
  `/workspace/A520_kernel-3.18.79-dev`.
- Compiler: AOSP `arm-linux-androideabi-4.9`, commit `0390252b6bcc`.
- Config: `zte6737m_35g_n_defconfig`. Options are the same as in
  [kernel-3.18.35-rebuild.md](kernel-3.18.35-rebuild.md), plus a private folder at
  the front of `PATH` where `python` is Python 2: `scripts/drvgen/drvgen.mk` calls
  plain `python`. The wrapper is `/workspace/out/a520-3.18.79/mk.sh`.

[V] The unmodified tree builds without source changes.

| | TWRP kernel | Baseline | With fixes |
|---|---|---|---|
| Unpacked size | 15,380,480 | 15,385,712 | 15,385,712 |
| Packed size with DTB | 5,754,283 | 5,775,027 | 5,763,251 |

[V] The baseline device tree is identical to TWRP's. 38,118 functions exist in
both kernels and 90% have the same size. TWRP used a different GCC 4.9 build and
a slightly different config. All sizes fit the 16 MiB boot partition with the
2 MB stock ramdisk.

## Fixes

In `patches/3.18.79/`. They apply cleanly to the original commit, and the result
builds.

| Patch | Change |
|---|---|
| `0001-gpu-use-mali-r12p1` | GPU driver matches the stock library; ZTE's reset setting |
| `0002-dts-stock-tuning-values` | battery gauge and proximity values from stock |
| `0003-flashlight-restore-zte-limit` | maximum flash level 11 instead of 16 |

[V] After the fixes, the device tree differs from stock only by an extra
`fan5405` node and its symbol entry.

## Do the stock libraries match this kernel?

`tools/check_ioctls.py` asks the compiler for the number of every driver command
in each kernel, then searches the stock vendor libraries for those numbers. The
3.18.35 rebuild is the reference.

[V] Commands with an argument that were found in the stock libraries:

| Result on 3.18.79 | Count |
|---|---|
| Same number | 294 |
| Different number | 10 |
| Not present | 95 |

| Area | Affected | Detail |
|---|---|---|
| Wi-Fi, Bluetooth, GPS, FM | 68 missing | drivers are not in the source; MediaTek's Makefile says "move to standalone repo" |
| Sensors | 7 missing | the stock library also expects Linux input events, which are gone |
| Compass programs | 20 missing | irrelevant: this phone reports no compass |
| Display | 5 changed | used by `hwcomposer.mt6735.so` |
| Display processing | 1 changed | `CMDQ_IOCTL_QUERY_DTS`, used by `libdpframework.so` |
| Alarm/clock | 3 changed | power-on alarm and power-off charging |
| GPU helper | 1 changed | used by `libged.so` |
| Camera, video, JPEG, modem | none | |

Limits: this misses commands that a library computes, structures that changed
without changing size, and interfaces other than ioctls. "Same" means the
command is accepted by number, not that the feature works. How each library
reacts to a rejected command is [U].

## Other findings

- [V] The S5K4H9 camera sources match ZTE's apart from a build flag.
- [V] The LTR559 driver here ignores `ps_3cm_delta` and `ps_5cm_delta`, so the
  proximity half of patch 2 has no effect until ZTE's driver is used.
- [V] ZTE's sensor code stores calibration in the `ztecfg` partition. This tree
  lacks that code.
- [V] Touch uses MediaTek's generic driver, not ZTE's. [U] Gestures and the
  firmware update that ZTE's driver supports.
- [V] The charger driver binds to `fan5405`, but that node sits under `/soc`, not
  on the I2C bus; the driver also registers its own I2C device at the same
  address. ZTE's driver uses the `swithing_charger` node on the bus.
  [U] Whether charging is controlled correctly. Check before a full ROM uses it.

## Routes for step 3B

| | A: old drivers onto 3.18.79 | B: new Binder onto 3.18.35 |
|---|---|---|
| Hardware support | must be restored: connectivity, sensors, display, alarm, charger | already there, matches stock closely |
| Stock libraries | need the fixes above | match by construction |
| Android 11 needs | Binder is ready | add Binder and per-app I/O statistics |
| Link check | connectivity: 297 functions needed, only 3 common helpers missing | Binder: 143 needed, only `mmput_async` and hardening or copy helpers missing |
| Stable and security fixes | 3.18.79 | 3.18.35; later fixes must be added |
| First test | many unknowns at once | almost the kernel the phone already runs |

[V] 3.18.35 lacks multiple Binder devices, scatter-gather and security contexts,
which the 3.18.79 tree has. Both lack cgroup BPF, so both stop at Android 11.

[I] B is less work and less risky. The link checks compare function names only;
changed function arguments could still need work. Other Android 11 kernel
requirements have not been fully audited.
