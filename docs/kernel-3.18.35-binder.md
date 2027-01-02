# Newer Binder on ZTE's 3.18.35 kernel

Step 3B, 2027-01-01. Binder is the kernel driver that Android apps and services use to talk to each other.

**Status: three kernels build and pass the static checks. The new Binder works in an emulator, with both protocols. Nothing has been run on the phone.**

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

## Emulator test

[`tools/qemu-binder/run.sh`](../tools/qemu-binder/run.sh) builds the same source for QEMU's `vexpress-a9` board (ARMv7, 4 cores) and runs [`binder_test.c`](../tools/qemu-binder/binder_test.c) as the only program.

| Test | 32-bit protocol (7) | 64-bit protocol (8) |
|---|---|---|
| `binder`, `hwbinder`, `vndbinder`: 49 checks each | all pass | all pass |
| Kernel warnings, with lock and memory checking on | none | none |
| Binder objects left after all processes ended | none | none |
| Driver's own allocator self-test | passed | passed |

The self-test tries 750,000 combinations of buffer sizes and release orders. It ran without lock and memory checking, which would make it far too slow. It takes about 10 minutes.

The checks cover calls up to 8,000 bytes, callbacks, passing file descriptors, scatter-gather buffers with descriptor arrays (this uses the casts fixed in patch 0005), malformed requests, 200 one-way calls, clients killed in the middle of a call, threads that exit while being polled, four parallel callers while kernel caches are dropped, and the death of a service.

```sh
tools/qemu-binder/run.sh /workspace/A520_kernel-3.18.35-dev 7 functional   # or 8, or selftest
```

### Limits

- The emulated board has a Cortex-A9 and none of the phone's hardware. This tests the Binder code, not whether the kernel boots on the phone.
- The emulator kernel has a different configuration from the phone kernels, including SELinux, which is off. The Binder security hooks and Android 11's security-context feature were not tested.
- No Android library was involved. The test program talks to the driver directly.

### Dummy symbols

ZTE and MediaTek call board-only code from generic kernel files, so the source does not link for another board. [`stubs.c`](../tools/qemu-binder/stubs.c) supplies ten dummies. They are linked only into the emulator kernel; the kernel source and the phone kernels do not contain them.

Two of the ten, `met_show_clk_tree` and `mrdump_rsvmem`, are weak symbols. The linker does not report those as missing but replaces the call with a `nop`. In `__clk_disable()` that made the kernel crash while starting. The phone kernels do not contain that function, and their list of missing weak symbols is the same with and without the new Binder.

`CONFIG_DEBUG_PAGEALLOC` does not compile in ZTE's source, with or without these patches.

## Behaviour change: death notices

Binder can tell a program when a service it uses has died. ZTE's driver gives that notice to any thread that reads from Binder. The new driver gives it only to threads registered as Binder workers (`BC_ENTER_LOOPER` or `BC_REGISTER_LOOPER`).

Android's normal Binder thread pool registers its threads, so this is expected to be harmless. It has not been checked against RR or the vendor programs. Look here first if a program on RR stops noticing that a service has restarted.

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
- Whether the new Binder works with RR and the vendor programs.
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
