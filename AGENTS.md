# ZTE Blade A520 (P637F10) project instructions

## Goal and working style

- Target device: ZTE Blade A520, exact model P637F10; verify board-specific assumptions.
- Goal: investigate and develop a device-specific Android 11+ port; assess ARM32, ARM64 and Treble separately.
- Primary kernel reference: https://github.com/mosya234/ALPS_8.1_V2.71_kernel-3.18_zte_P637F10
- Sibling reference only: https://github.com/Programier/android_kernel_3.18.119_leagoo_m8_pro
- The Leagoo M8 Pro is related MediaTek hardware, not an identical board; never transplant drivers or DTS blindly.
- Current working RR 5.8.5 / Android 7.1.2 reports Linux 3.18.35.
- Verified: RR's 3.18.35 kernel is ZTE's unmodified stock kernel (B12, built 2017-08-03).
- ZTE's published 3.18.35 source (March 2017) is archived in `/workspace/STOCK/zte-opensource-3.18.35/`. It builds and closely matches stock, but is not the exact revision; the rebuild has not been booted. See `docs/kernel-3.18.35-rebuild.md` in BladeA520-Revival.
- Linux 3.18.79-o1 is Toshofan's experimental TWRP kernel, not established stock-kernel source.
- The TWRP kernel described as Oreo/Omni-derived is a separate recovery kernel; do not conflate these kernels.
- Device facts: MT6737M/MT6737, four Cortex-A53 cores, 2 GB RAM, 16 GB eMMC, 720x1280 display.
- Current installed system/kernel are 32-bit; Cortex-A53 supports ARMv8, but 64-bit boot and userspace remain unproven.
- The live device tree is legacy MediaTek, non-Treble, with no separate vendor partition.
- Treat the ZTE source and the device's live DTS/stock backup as primary evidence; use Leagoo as comparative evidence.
- Preserve evidence and distinguish verified facts, hypotheses, donor-device observations, and unknowns.
- Do not claim every DTS I2C/sensor entry is physically populated; some entries may be alternatives.
- Do not remove or resize reserved-memory regions, modem allocations, or boot-critical nodes without evidence.
- Work in the remote `/workspace` bind mount; build tools run in the Ubuntu container on the Arch desktop
- If reported terminal host differs, ask me to fix the connection. Never waste tokens forcing your way in.
- ADB client is available inside the Ubuntu container.
- The phone may be reachable from the container over Wi-Fi using an owner-provided IP and ADB TCP port (standart 5555).
- USB connected to the NixOS laptop is not automatically forwarded to the remote desktop/container.
- Use ADB for diagnostics or pulling requested logs only when the owner asks; first check `adb devices -l`.
- If the phone is not listed, ask the owner to establish/authorize ADB-over-Wi-Fi; never scan the LAN for it.
- Do not assume ADB connectivity, the phone IP, root authorization, or that a diagnostic command succeeded.
- Read-only collection (for example `getprop`, `dmesg`, `logcat`, `cat`, and `adb pull`) is allowed only within the owner's request.
- Never run `adb push/install/uninstall`, `adb remount`, `adb root`, `adb tcpip`, `fastboot`, or device-side write commands without explicit, step-specific approval.
- Never flash, sideload, wipe, format, repartition, unlock/relock, erase, reboot, or write any partition without explicit approval for that exact action.
- Treat `su` and root shell access as high-risk; use only the minimum read-only commands requested.
- Keep stock backups and especially NVRAM, NVdata, protect, calibration, modem and identity data untouched.
- Redact IMEI, serial numbers, MAC addresses, account data, and other identifiers from shared logs and reports.
- No autopilot: present a plan for multi-step work and wait for the owner's direction before proceeding.
- Explain proposed destructive or device-changing actions before asking for approval; approval is not implied by a general task request.
- Do not create commits, push branches, publish repositories, upload source, or expose device dumps without explicit permission.
- `workspace/` is a dir containing Git repositories: `./BladeA520-Revival`, kernels and future clones.
- Do not delete source trees, backups, build outputs, or caches as cleanup without checking with the owner first.
- Prefer small, reviewable changes; report exact files changed, commands run, results, and remaining uncertainty.

## Updating project documentation

When a finding is **verified**:

1.  Add the evidence and context to `worspace/BladeA520-Revival/docs/`.
2.  Update `AGENTS.md` if it changes the workflow and/or safety constraints.
3.  Keep unresolved questions explicitly unresolved.
4.  Never replace a verified observation with an inference.
