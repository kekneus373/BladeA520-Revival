# Newer Binder on ZTE's 3.18.35 kernel

Step 3B, 2027-01-01. Binder is the kernel driver that Android apps and services use to talk to each other.

**Status: three kernels build and pass the static checks. The new Binder has never been run, in an emulator or on the phone.**

## Result

The Binder driver from the 3.18.79 tree (commit `8dc97f04`) was moved to ZTE's published 3.18.35 source as six patches in [`patches/3.18.35/`](../patches/3.18.35/). They apply in order, without fuzz, to ZTE's original source.

| Patch | Change |
|---|---|
| 0001 | Stock (B12) values for `car_tune_value`, `ps_3cm_delta`, `ps_5cm_delta` |
| 0002 | Adds `mmput_async()` and `mmget_still_valid()`, which the new Binder needs |
| 0003 | Replaces Binder; adds the `hwbinder` and `vndbinder` devices |
| 0004 | Makes the 32-bit protocol a selectable option, on by default |
| 0005 | Three cast fixes for the 64-bit protocol |
| 0006 | Config fragment for an Android 11 userspace |

Patch 0003 also brings the `POLLFREE` fix. It removes the MediaTek debug log and real-time priority code of ZTE's Binder; the new driver has its own priority handling.

## Kernels built

| | Close to stock | Nougat | Android 11 |
|---|---|---|---|
| Patches | 0001 | 0001–0005 | 0001–0006 |
| Binder protocol | 7 (32-bit) | 7 (32-bit) | 8 (64-bit) |
| `zImage-dtb` size in bytes | 6,495,487 | 6,502,623 | 6,502,327 |

Stock is 6,595,991 bytes. With the 2 MB ramdisk, each fits the 16 MiB boot partition.

"Android 11" means only that Binder uses the protocol Android 11 needs. Other required options are still off (see below).

## Checks

| Check | Result |
|---|---|
| Device tree | all three byte-identical to the one in the stock boot image |
| Close to stock → Nougat | 40,109 functions in both, 40,077 the same size. The other changes are Binder (including a priority helper from ZTE's `binder.c`), the new helpers, and 4-byte differences in two unrelated functions |
| Nougat → Android 11 | only Binder functions changed, apart from linker section markers |
| Stock library commands | 0 changed, 0 missing, 512 the same (plus 175 weak matches) |
| Protocol | 7 and 8, read from the compiled `binder_ioctl` code |
| RR's own Binder library | uses the 32-bit protocol in both RR 5.8.5 ZIPs (20180623 and 20181214), so it matches the Nougat kernel |
| ZTE's original source | unchanged, all 56,175 files |

Function size is an indicator, not proof of identical code. `check_ioctls.py` cannot see a structure that changed without changing size.

## Emulator test: not possible with config changes alone

[`tools/binder_test.c`](../tools/binder_test.c) covers calls, callbacks, file descriptors, scatter-gather buffers, one-way calls, killed clients, dead services and parallel callers. It compiles for both protocols but **has not been run**.

The source compiles for QEMU's `vexpress-a9` board, with two options of the phone config passed on the command line. It does not link. ZTE and MediaTek call these board-only symbols directly from generic code:

`aee_excp_regs`, `aee_stop_nested_panic`, `aee_kernel_warning_api`, `ddr_density`, `get_devinfo_with_index`, `rtc_read_pwron_alarm`, `sec_schip_enabled`, `strobe_turnonoff`

A small file with dummy versions, used only for the emulator, might be enough. That is untested.

`CONFIG_DEBUG_PAGEALLOC` does not compile in ZTE's source, with or without these patches.

## What else Android 11 needs (input for step 3C)

ZTE's config was compared with Google's [kernel/configs](https://android.googlesource.com/kernel/configs/), branch `android11-release`. Google's last list for 3.18 is Oreo's. The Android 11 lists start at 4.14, so **3.18 is not an officially supported Android 11 kernel** and the second column is only a guide.

| | Oreo list for 3.18 | Android 11 list for 4.14 |
|---|---|---|
| Options listed | 151 | 250 |
| Already met by ZTE's config | 113 | 155 |

- **Off, but in the source:**
  - storage and accounting: `QUOTA`, `QFMT_V2`, `TASKSTATS`, `TASK_XACCT`, `TASK_IO_ACCOUNTING`, `DM_VERITY`
  - network: `BPF_SYSCALL`, `NETFILTER_XT_MATCH_BPF`, `NETFILTER_XT_MATCH_OWNER`, `NETFILTER_XT_TARGET_CT`, `IP6_NF_MATCH_RPFILTER`, `INET_UDP_DIAG`, `NET_CLS_BPF`, and several conntrack helpers
  - system: `NAMESPACES`, `NET_NS`, `IKCONFIG`, `MODULES`, `USB_CONFIGFS` and its functions
- **Not in this source:** `UID_SYS_STATS`, `CGROUP_BPF`, `PSI`, `ANDROID_BINDERFS`, `FS_ENCRYPTION`, `FS_VERITY`, `SYNC_FILE`, `HARDENED_USERCOPY`, `XFRM_INTERFACE`, `MEMBARRIER`

Which of these Android 11 really needs in order to start on this phone is **unresolved**.

## Still unknown

- Whether any of the three kernels boots on the phone.
- Whether the new Binder works, including with RR.
- Whether losing MediaTek's Binder priority code affects audio or smoothness.

## Rebuild

Work copy: `/workspace/A520_kernel-3.18.35-dev`. Output and logs: `/workspace/out/a520-3.18.35/`. The toolchain and options are those in [kernel-3.18.35-rebuild.md](kernel-3.18.35-rebuild.md).

```sh
cd /workspace/out/a520-3.18.35
D=/workspace/A520_kernel-3.18.35-dev
./build.sh $D nougat 4
./build.sh $D android11 4 $D/arch/arm/configs/zte6737m_35g_n_android11.cfg
```

The close-to-stock kernel needs a source copy with only patch 0001 applied.
