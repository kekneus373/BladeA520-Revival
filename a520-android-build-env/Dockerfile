FROM ubuntu:22.04

ARG DEBIAN_FRONTEND=noninteractive
ARG USER_ID=1000
ARG GROUP_ID=1000

ENV DEBIAN_FRONTEND=noninteractive \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8

# General AOSP 11+ host packages plus common Linux-kernel build utilities.
# Individual legacy ROM/kernel trees may still require their own pinned JDK
# or cross-compiler; don't assume the host compiler is the target toolchain.
RUN apt-get update && apt-get install -y --no-install-recommends \
    bc \
    bison \
    build-essential \
    ca-certificates \
    adb \
    ccache \
    curl \
    device-tree-compiler \
    file \
    flex \
    fontconfig \
    g++-multilib \
    gcc-multilib \
    git \
    git-lfs \
    gnupg \
    gperf \
    imagemagick \
    lib32z1-dev \
    libc6-dev-i386 \
    libelf-dev \
    libgl1-mesa-dev \
    liblz4-tool \
    libncurses-dev \
    libssl-dev \
    libx11-dev \
    libxml2-utils \
    lzop \
    make \
    openjdk-11-jdk \
    openssh-client \
    patch \
    perl \
    pkg-config \
    python-is-python3 \
    python3 \
    python3-pip \
    python3-venv \
    repo \
    rsync \
    squashfs-tools \
    sudo \
    unzip \
    vim \
    wget \
    x11proto-core-dev \
    xsltproc \
    zip \
    zlib1g-dev \
    && git lfs install --system \
    && apt-get clean \
    && rm -rf /var/lib/apt/lists/*

# Use the host user's UID/GID for files created in the bind-mounted workspace.
RUN groupadd --gid "${GROUP_ID}" builder \
    && useradd --uid "${USER_ID}" --gid "${GROUP_ID}" \
       --create-home --shell /bin/bash builder \
    && mkdir -p /workspace \
    && chown builder:builder /workspace

RUN usermod -aG sudo builder \
    && echo 'builder ALL=(ALL) NOPASSWD:ALL' > /etc/sudoers.d/builder \
    && chmod 0440 /etc/sudoers.d/builder

USER builder
WORKDIR /workspace

CMD ["bash"]
