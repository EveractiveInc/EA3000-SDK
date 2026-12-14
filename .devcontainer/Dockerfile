# EA3000 SDK — slim devcontainer for external developers.
# Build toolchain only (no Everactive internal Python packages).

FROM --platform=linux/amd64 ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive TZ=Etc/UTC
ENV LANG=C.UTF-8 LC_ALL=C.UTF-8

RUN apt-get update -y && apt-get install -y --no-install-recommends \
    ca-certificates \
    bzip2 \
    cmake \
    ninja-build \
    git \
    python3 \
    python3-pip \
    python-is-python3 \
    usbutils \
    wget \
    xz-utils \
    rsync \
    unzip \
    && rm -rf /var/lib/apt/lists/*

RUN pip3 install --no-cache-dir --break-system-packages pyyaml

# ARM GCC 10-2020-q4 (matches EA3000 product builds)
RUN wget -q https://developer.arm.com/-/media/Files/downloads/gnu-rm/10-2020q4/gcc-arm-none-eabi-10-2020-q4-major-x86_64-linux.tar.bz2 && \
    tar -xjf gcc-arm-none-eabi-10-2020-q4-major-x86_64-linux.tar.bz2 --no-same-owner --directory /usr/share && \
    rm gcc-arm-none-eabi-10-2020-q4-major-x86_64-linux.tar.bz2

ENV PATH="/usr/share/gcc-arm-none-eabi-10-2020-q4-major/bin:${PATH}"
ENV EA3000_TOOLCHAIN_PATH="/usr/share/gcc-arm-none-eabi-10-2020-q4-major/bin/"

# GDB in v10 toolchain needs libncurses5 on Ubuntu 24.04
RUN wget -q http://ftp.de.debian.org/debian/pool/main/n/ncurses/libncurses5_6.4-4_amd64.deb \
           http://ftp.de.debian.org/debian/pool/main/n/ncurses/libtinfo5_6.4-4_amd64.deb && \
    dpkg -i ./libtinfo5_6.4-4_amd64.deb ./libncurses5_6.4-4_amd64.deb && \
    rm libtinfo5_6.4-4_amd64.deb libncurses5_6.4-4_amd64.deb

# SEGGER J-Link command-line tools (SWD flash). On WSL, attach USB via usbipd-win.
# apt-get update is required here: the base image layer clears apt lists, and J-Link
# pulls in X11 libs that apt cannot resolve without a fresh index.
RUN apt-get update -y && \
    wget -q --post-data "accept_license_agreement=accepted&submit=Download+software" \
    https://www.segger.com/downloads/jlink/JLink_Linux_x86_64.deb && \
    apt-get install -y ./JLink_Linux_x86_64.deb || true && \
    rm -f /var/lib/dpkg/info/jlink.postinst && \
    apt-get install -yf && \
    rm JLink_Linux_x86_64.deb && \
    rm -rf /var/lib/apt/lists/*

# postinst is skipped above; create the /opt/SEGGER/JLink symlink manually
RUN JDIR="$(ls -d /opt/SEGGER/JLink_V* 2>/dev/null | sort -V | tail -1)" && \
    test -n "${JDIR}" && ln -sfn "${JDIR}" /opt/SEGGER/JLink && \
    test -f /opt/SEGGER/JLink/libjlinkarm.so

COPY .devcontainer/99-jlink.rules /etc/udev/rules.d/99-jlink.rules

# ea3000-flash (pyOCD + sign/program-boot); rebuilt on postCreate when bind-mounted
COPY packages/ea3000-flash /opt/ea3000-flash
RUN pip3 install --no-cache-dir --break-system-packages /opt/ea3000-flash

WORKDIR /ws/ea3000-sdk

CMD ["/bin/bash"]
