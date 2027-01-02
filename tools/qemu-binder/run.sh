#!/bin/bash
# Build the kernel for an emulated ARM board and test Binder in QEMU.
#
#   run.sh KERNEL_SOURCE 7|8 functional|selftest
#
# 7 = 32-bit Binder protocol (Nougat), 8 = 64-bit protocol (Android 11).
# functional: binder_test.c, with lock and memory checking on.
# selftest:   the driver's own exhaustive allocator test, without the slow checks.
#
# Needs qemu-system-arm, gcc-arm-linux-gnueabi and python2 (Ubuntu packages).
# QEMU_EXTRA adds QEMU options, e.g. "-gdb tcp:127.0.0.1:1237" to look inside.
# The result is an emulator kernel. Never put it on a phone.
set -e
src=$(realpath "$1"); proto=$2; mode=$3
here=$(dirname "$(realpath "$0")")
case "$proto-$mode" in [78]-functional|[78]-selftest) ;; *) sed -n '2,14p' "$0"; exit 2 ;; esac
out=${OUT:-/workspace/out/qemu-binder}/$mode$proto; obj=$out/obj
cross=${CROSS:-/workspace/toolchains/arm-eabi-4.8/bin/arm-eabi-}
mkdir -p "$obj"; cd "$out"

cat "$here/kernel.cfg" > test.cfg
[ "$mode" = selftest ] && echo CONFIG_ANDROID_BINDER_IPC_SELFTEST=y >> test.cfg || cat "$here/debug.cfg" >> test.cfg
[ "$proto" = 7 ] && flag=-DBINDER_IPC_32BIT || { flag=; echo "# CONFIG_ANDROID_BINDER_IPC_32BIT is not set" >> test.cfg; }

"${cross}gcc" -Wall -O2 -marm -march=armv7-a -mfloat-abi=soft -mabi=aapcs-linux \
	-mno-thumb-interwork -ffreestanding -fno-common -c "$here/stubs.c" -o stubs.o
arm-linux-gnueabi-gcc -static -O2 -Wall -I"$src/drivers/staging/android/uapi" $flag "$here/binder_test.c" -o init

export REAL_LD=${cross}ld STUBS_O=$out/stubs.o PYTHONDONTWRITEBYTECODE=1
# The two -D options are on in the phone config, but Kconfig hides them for this board.
mk() { make -C "$src" O="$obj" ARCH=arm CROSS_COMPILE="$cross" LD="$here/ld-with-stubs.sh" python=python2 \
	HOSTCFLAGS="-O2 -fomit-frame-pointer -std=gnu89 -fcommon" \
	KCFLAGS="-DCONFIG_MTK_CPU_HOTPLUG_DEBUG_2=1 -DCONFIG_PROFILE_CPU=1" "$@"; }
{ mk vexpress_defconfig
  (cd "$obj" && "$src/scripts/kconfig/merge_config.sh" -m .config ../test.cfg)
  mk olddefconfig
  mk -j"${JOBS:-4}" zImage vexpress-v2p-ca9.dtb; } > build.log 2>&1 || { tail -20 build.log; exit 1; }

# A weak symbol that is still missing can crash the kernel, see stubs.c.
echo "missing weak symbols: $("${cross}nm" "$obj/vmlinux" | awk '$1=="w"{printf "%s ", $2}')"
printf 'dir /dev 0755 0 0\nnod /dev/console 0600 0 0 c 5 1\nfile /init init 0755 0 0\n' > initramfs.list
"$obj/usr/gen_init_cpio" initramfs.list | gzip -1 > initramfs.gz
[ "$mode" = selftest ] && arg=selftest limit=1800 || arg= limit=400
timeout $limit qemu-system-arm -M vexpress-a9 -audiodev none,id=a0 -serial mon:stdio -display none \
	-smp 4 -m 512 -no-reboot -kernel "$obj/arch/arm/boot/zImage" \
	-dtb "$obj/arch/arm/boot/dts/vexpress-v2p-ca9.dtb" -initrd initramfs.gz \
	-append "console=ttyAMA0 panic=5 loglevel=7 rdinit=/init $arg" $QEMU_EXTRA < /dev/null > run.log 2>&1 || true

ok=1
if [ "$mode" = selftest ]; then grep -aq "binder_alloc_selftest: PASSED" run.log || ok=0
else grep -aq "^BINDER-TEST PASSED" run.log || ok=0; fi
if grep -anE "WARNING:|BUG:|Oops|Unable to handle|INFO:|EMU-STUB|Kernel panic" run.log; then ok=0; fi
grep -aE "checks,|reports protocol|active [^0]|selftest:" run.log || true
[ $ok = 1 ] && echo "RESULT $mode protocol $proto: PASSED" || { echo "RESULT $mode protocol $proto: FAILED, see $out/run.log"; exit 1; }
