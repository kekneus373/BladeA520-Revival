# Rebuilding ZTE's 3.18.35 kernel

Date: 2027-01-01. Labels: **[V]** verified, **[I]** inference, **[U]** unknown.

## Result

ZTE's published source builds without source changes and is a close match for
the stock kernel, but it is **not the exact revision**. Stock contains later
camera, touch and tuning changes. The rebuilt kernel has **not been booted**.

## Inputs

| Item | Value |
|---|---|
| Source | ZTE archive, SHA-256 `66ae16dae7cde959083956466fe595b65ee56de66dc41cdc63fd8eaf1db7a9a1` |
| Config | `zte6737m_35g_n_defconfig`, unmodified |
| Compiler | AOSP `arm-eabi-4.8`, commit `26e93f6af47f7bd3a9beb5c102a5f45e19bfa38a` |
| Host | Ubuntu 22.04, plus the `python2` package |
| Reference 1 | B12 stock kernel, 2017-08-03 (also the RR 5.8.5 kernel) |
| Reference 2 | kernel in the TWRP boot backup, 2017-10-20 |

## Build

```sh
SRC=/workspace/ZTE_A520_kernel-3.18.35
OUT=/workspace/out/zte-3.18.35/obj
m() { PYTHONDONTWRITEBYTECODE=1 make -C $SRC O=$OUT ARCH=arm \
  CROSS_COMPILE=/workspace/toolchains/arm-eabi-4.8/bin/arm-eabi- \
  python=python2 TARGET_BUILD_VARIANT=user \
  HOSTCFLAGS="-Wall -Wmissing-prototypes -Wstrict-prototypes -O2 -fomit-frame-pointer -std=gnu89 -fcommon" "$@"; }
m zte6737m_35g_n_defconfig
m -j4 zImage-dtb
```

- `python=python2`: the pin generator `tools/dct/DrvGen.py` is Python 2.
- `-fcommon`: lets the old host `dtc` link with GCC 10 or newer.
- To build only the DTB, run `m drvgen` before `m zte6737m_35g_n.dtb`.
- The board's DWS is in an old format, so `DrvGen.py` calls the closed 32-bit
  tool `tools/dct/old_dct/DrvGen` shipped in the source.
- The correct DWS is `mach/mt6735/zte6737m_35g_n/dct/dct/codegen.dws`, which the
  build selects. `dws/mt6735/zte6737m_35g_n.dws` has different touch, sensor and
  charger entries; do not use it.

[V] The build took 3 min 16 s on 4 cores. All 56,175 source files still match
their checksums afterwards.

## Device tree

[V] The August and October stock DTBs are identical. The rebuilt DTB is the same
size (64,279 bytes) and differs in three values:

| Property | Stock | Rebuilt |
|---|---|---|
| `car_tune_value` (battery gauge) | `0x66` | `0x60` |
| `ps_3cm_delta` (proximity) | `0x55` | `0x37` |
| `ps_5cm_delta` (proximity) | `0x32` | `0x21` |

Everything else matches, including memory, reserved memory, pins, interrupts,
I2C and regulators. Use the stock values in later kernels.

## Kernel image

Compared with `tools/compare_kernel.py`, which reads each kernel's symbol table.

| | Stock, August | Rebuilt |
|---|---|---|
| Unpacked size | 18,101,256 | 17,955,704 (0.8% smaller) |
| Packed size with DTB | 6,595,991 | 6,494,439 |
| Symbols | 54,562 | 54,589 |
| Symbols missing from the other | 2 | 29 |

[V] 40,109 functions exist in both; 35,124 (88%) have the same size. For scale,
ZTE's own August and October builds differ in 57 functions.

[I] Much of the 12% is probably a slightly different GCC 4.8 build. Size changes
appear in generic code such as `des_ekey` and the `vfp_double_*` functions, and
those two source files are identical in the 3.18.79 tree. Most changes are
16 bytes or less. Equal size does not prove equal code.

### Real source differences

- [V] **Camera:** stock S5K4H8/S5K4H8C drivers have extra stream start/stop
  checks. The `otp_update_*` calibration functions exist only in the rebuild.
- [V] **Touch:** stock knows two more FocalTech module vendors, "helitai" and
  "lianchuang". This phone's Skyworth module is not one of them.
- [V] **Panel:** stock has display names for Holitech and HSD modules that the
  source lacks.
- [V] **ION memory:** stock has `pass_to_user` and `user_ion_free_nolock`, which
  the source lacks. [I] Probably a later security fix.
- [V] **RPMB:** the source builds `emmc_rpmb.c`; stock does not contain it.

[V] Stock's embedded build path contains `P637F10_RU_code_20170803`, confirming
the board and date.

### Drivers

[V] Present in both: ILI9881C Skyworth, `ft5x0x`, N2DM, LTR559, LM3642, FAN5405,
S5K4H8, S5K4H9 and Mali r12p1.

## Open questions

- [U] Whether the rebuilt kernel boots, and whether its cameras work as well as
  stock.
- [U] The exact compiler build and source revision ZTE used.
- Later security fixes are missing: this is a 2017 kernel. Use it as a reference
  and for testing, not as the final kernel for the port.
