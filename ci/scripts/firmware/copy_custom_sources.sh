#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../.." && pwd)"

if [[ $# -ne 1 ]]; then
    echo "Usage: $0 <staging_dir>" >&2
    exit 1
fi

STAGING_DIR="$(cd "$1" && pwd)"

SOURCE_DIR="$REPO_ROOT/si917_firmware"
CMAKE_SOURCE_DIR="$SOURCE_DIR/cmake_gcc"
CMAKE_TARGET_DIR="$STAGING_DIR/cmake_gcc"

if [[ ! -d "$CMAKE_TARGET_DIR" ]]; then
    echo "ERROR: Generated cmake_gcc directory not found: $CMAKE_TARGET_DIR" >&2
    exit 1
fi

for file in CMakeLists.txt CMakePresets.json toolchain.cmake; do
    if [[ ! -f "$CMAKE_SOURCE_DIR/$file" ]]; then
        echo "ERROR: Missing custom CMake file: $CMAKE_SOURCE_DIR/$file" >&2
        exit 1
    fi
done

for file in \
    sdio.c \
    sdio.h \
    wifi.c \
    wifi.h \
    ioctl_t31.h \
    sl_speed_optimized_memcpy_memset.c
do
    if [[ ! -f "$SOURCE_DIR/$file" ]]; then
        echo "ERROR: Missing application source: $SOURCE_DIR/$file" >&2
        exit 1
    fi
done

if [[ ! -d "$SOURCE_DIR/serial_api" ]]; then
    echo "ERROR: Missing serial_api directory." >&2
    exit 1
fi

cp "$CMAKE_SOURCE_DIR/CMakeLists.txt" "$CMAKE_TARGET_DIR/"
cp "$CMAKE_SOURCE_DIR/CMakePresets.json" "$CMAKE_TARGET_DIR/"
cp "$CMAKE_SOURCE_DIR/toolchain.cmake" "$CMAKE_TARGET_DIR/"

cp \
    "$SOURCE_DIR/sdio.c" \
    "$SOURCE_DIR/sdio.h" \
    "$SOURCE_DIR/wifi.c" \
    "$SOURCE_DIR/wifi.h" \
    "$SOURCE_DIR/ioctl_t31.h" \
    "$SOURCE_DIR/sl_speed_optimized_memcpy_memset.c" \
    "$STAGING_DIR/"

rm -rf "$STAGING_DIR/serial_api"
cp -R "$SOURCE_DIR/serial_api" "$STAGING_DIR/"

echo "PASS: Custom CMake files copied."
echo "PASS: Application source files copied."
echo "PASS: serial_api copied."
echo "Custom sources are ready in $STAGING_DIR"
