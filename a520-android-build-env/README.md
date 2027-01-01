# ZTE A520 Android build container

## 1. Set the workspace path

Copy `.env.example` to `.env`, then edit `ANDROID_WORKSPACE` to the absolute
path of a directory on the 1 TB drive. Set `LOCAL_UID` and `LOCAL_GID` to the
values printed by `id -u` and `id -g` on the Arch host.

Create the directory before starting Compose:

```bash
mkdir -p /path/on/1tb-drive/android-workspace
cp .env.example .env
$EDITOR .env
```

## 2. Build and start

Run these commands from this directory:

```bash
docker compose build
docker compose up -d
docker compose exec android-build bash
```

The persistent workspace is mounted at `/workspace`. Source trees, build
outputs, and ccache stored there survive container recreation.

## 3. Useful checks inside the container

```bash
id
sudo id         # shouldn't ask for password
java -version
repo version
ccache -s
```

Set a cache limit once, if desired:

```bash
ccache -M 20G
```

For an 8 GB host, start full Android builds conservatively (usually `-j1`
or `-j2`). A kernel-only build can often use more parallelism, depending on
the selected toolchain and configuration. Heavy swapping to a hard drive will
make builds extremely slow.

This image provides general host tools. Use the exact cross-compiler and
JDK expected by each legacy kernel/ROM source tree; the installed OpenJDK 11
is not a universal substitute for older projects' required Java versions.

The bind mount places the *workspace* on the 1 TB drive. Docker's own image
and layer storage remains wherever the Docker daemon stores it (normally
`/var/lib/docker`). Moving that storage is a separate host-level daemon
configuration, not a Compose volume setting.

## ADB over Wi-Fi

The image includes the Ubuntu 22.04 `adb` package. Rebuild after updating the
Dockerfile:

```bash
docker compose build android-build
docker compose up -d
```

Bootstrap ADB-over-Wi-Fi from the laptop while the phone is connected over USB
(and USB debugging is enabled), then obtain the phone's Wi-Fi IP:

```bash
adb devices
adb tcpip 5555
adb shell getprop dhcp.wlan0.ipaddress
```

From the container, connect using that owner-confirmed IP:

```bash
adb connect PHONE_IP:5555
adb devices -l
```

Approve the new host's RSA prompt on the phone if requested. The container has
its own ADB host key; USB attached to the laptop is not automatically passed
through SSH. ADB-over-Wi-Fi should be used only on a trusted network and
turned off when no longer needed. Do not expose port 5555 to the internet.
