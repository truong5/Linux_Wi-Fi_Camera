FROM debian:13

ENV DEBIAN_FRONTEND=noninteractive

ENV KERNEL_RELEASE=6.18.65+rpt-rpi-v8
ENV KERNEL_DIR=/usr/src/linux-headers-6.18.65+rpt-rpi-v8

# Install Linux build dependencies
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    gcc \
    g++ \
    make \
    cmake \
    ninja-build \
    git \
    pkg-config \
    python3 \
    perl \
    bc \
    bison \
    flex \
    libssl-dev \
    libelf-dev \
    dwarves \
    file \
    kmod \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/*

# Copy Raspberry Pi kernel build environment
COPY kernel/rpi4-kernel-build-6.18.65.tar.gz /tmp/kernel-build.tar.gz

# Extract kernel headers and Kbuild tools
RUN tar -xzpf /tmp/kernel-build.tar.gz -C / \
    && rm /tmp/kernel-build.tar.gz

# Verify kernel build environment
RUN test "$(make -s -C ${KERNEL_DIR} kernelrelease)" = "${KERNEL_RELEASE}" \
    && test -f "${KERNEL_DIR}/Module.symvers" \
    && test -x "${KERNEL_DIR}/scripts/basic/fixdep"

WORKDIR /workspace

CMD ["/bin/bash"]


