
#!/usr/bin/env bash
set -Eeuo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"

KERNEL_RELEASE="6.18.65+rpt-rpi-v8"
KERNEL_DIR="/usr/src/linux-headers-${KERNEL_RELEASE}"

ARTIFACT_DIR="${ROOT_DIR}/build/artifacts"
JOBS="${JOBS:-$(nproc)}"

echo "======================================"
echo " SI917 Linux Build"
echo "======================================"

echo "[INFO] Root: ${ROOT_DIR}"
echo "[INFO] Kernel: ${KERNEL_DIR}"
echo "[INFO] Jobs: ${JOBS}"

# 1. Verify build environment
test -d "${KERNEL_DIR}"
test -f "${KERNEL_DIR}/Module.symvers"
test -x "${KERNEL_DIR}/scripts/basic/fixdep"

ACTUAL_KERNEL_RELEASE="$(make -s -C "${KERNEL_DIR}" kernelrelease)"

if [[ "${ACTUAL_KERNEL_RELEASE}" != "${KERNEL_RELEASE}" ]]; then
    echo "[ERROR] Kernel release mismatch"
    echo "Expected: ${KERNEL_RELEASE}"
    echo "Actual:   ${ACTUAL_KERNEL_RELEASE}"
    exit 1
fi

# 2. Prepare clean artifact directory
rm -rf "${ARTIFACT_DIR}"
mkdir -p "${ARTIFACT_DIR}"

# 3. Build generic_command
echo ""
echo "===== Build generic_command ====="

make -C "${ROOT_DIR}/app/generic_command" clean
make -C "${ROOT_DIR}/app/generic_command" -j"${JOBS}"

# 4. Build streaming
echo ""
echo "===== Build streaming ====="

make -C "${ROOT_DIR}/app/streaming" clean
make -C "${ROOT_DIR}/app/streaming" CROSS_COMPILE= -j"${JOBS}"

# 5. Build DHCP client
echo ""
echo "===== Build DHCP client ====="

make -C "${ROOT_DIR}/app/dhcp" clean
make -C "${ROOT_DIR}/app/dhcp" CROSS_COMPILE= -j"${JOBS}"

# 6. Build Wi-Fi applications
echo ""
echo "===== Build Wi-Fi applications ====="

make -C "${ROOT_DIR}/app/wifi_app" clean
make -C "${ROOT_DIR}/app/wifi_app" -j"${JOBS}"

# 7. Build Si917 Linux driver
echo ""
echo "===== Build Si917 driver ====="

make -C "${ROOT_DIR}/driver/si917" \
    KERNEL_SRC="${KERNEL_DIR}" \
    ARCH=arm64 \
    clean

make -C "${ROOT_DIR}/driver/si917" \
    KERNEL_SRC="${KERNEL_DIR}" \
    ARCH=arm64 \
    modules

# 8. Verify driver
DRIVER_KO="${ROOT_DIR}/driver/si917/si917.ko"

test -f "${DRIVER_KO}"

VERMAGIC="$(modinfo -F vermagic "${DRIVER_KO}")"

echo "[INFO] Driver vermagic: ${VERMAGIC}"

if [[ "${VERMAGIC}" != "${KERNEL_RELEASE}"* ]]; then
    echo "[ERROR] Driver vermagic does not match target kernel"
    exit 1
fi

# 9. Collect artifacts
echo ""
echo "===== Collect artifacts ====="

mkdir -p \
    "${ARTIFACT_DIR}/generic_command/lib" \
    "${ARTIFACT_DIR}/streaming" \
    "${ARTIFACT_DIR}/dhcp" \
    "${ARTIFACT_DIR}/wifi_app" \
    "${ARTIFACT_DIR}/driver"

cp "${ROOT_DIR}/app/generic_command/lib/libgeneric_command.so" \
   "${ARTIFACT_DIR}/generic_command/lib/"

cp "${ROOT_DIR}/app/streaming/streaming" \
   "${ARTIFACT_DIR}/streaming/"

cp "${ROOT_DIR}/app/dhcp/dhcp_client" \
   "${ARTIFACT_DIR}/dhcp/"

cp "${ROOT_DIR}/app/wifi_app/wifi_scan" \
   "${ARTIFACT_DIR}/wifi_app/"

cp "${ROOT_DIR}/app/wifi_app/wifi_connect" \
   "${ARTIFACT_DIR}/wifi_app/"

cp "${DRIVER_KO}" \
   "${ARTIFACT_DIR}/driver/"

# 10. Build summary
echo ""
echo "===== Build completed ====="

find "${ARTIFACT_DIR}" -type f -exec ls -lh {} \;
