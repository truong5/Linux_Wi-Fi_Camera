#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../.." && pwd)"

STAGING_DIR="${1:-$REPO_ROOT/build/si917_staging}"

mkdir -p "$(dirname "$STAGING_DIR")"
STAGING_DIR="$(cd "$(dirname "$STAGING_DIR")" && pwd)/$(basename "$STAGING_DIR")"

if [[ "$STAGING_DIR" == "/" || "$STAGING_DIR" == "$REPO_ROOT" ]]; then
    echo "ERROR: Unsafe staging directory: $STAGING_DIR" >&2
    exit 1
fi

cd "$REPO_ROOT"

echo "========================================"
echo "Step 1: Prepare Silicon Labs toolchain"
echo "========================================"

if [[ "${SILABS_PREINSTALLED:-0}" != "1" ]]; then
    slt --non-interactive install \
        --check-updates=false \
        -f pkg.slt
else
    echo "Using preinstalled Silicon Labs dependencies."
fi

# Resolve installed package paths through SLT
GCC_DIR="$(slt where gcc-arm-none-eabi)"
NINJA_DIR="$(slt where ninja)"
CMAKE_DIR="$(slt where cmake)"
SLC_DIR="$(slt where slc-cli)"
CMD_DIR="$(slt where commander)"

JAVA_LOCATION_FILE="$SLC_DIR/slc_java_loc.txt"

if [[ ! -f "$JAVA_LOCATION_FILE" ]]; then
    echo "ERROR: Java location file not found: $JAVA_LOCATION_FILE" >&2
    exit 1
fi

JAVA_BIN="$(cat "$JAVA_LOCATION_FILE")"
JAVA_DIR="$(dirname "$JAVA_BIN")"

export JAVA_HOME="$(dirname "$JAVA_DIR")"
export PATH="$JAVA_DIR:$GCC_DIR/bin:$NINJA_DIR:$CMAKE_DIR/bin:$SLC_DIR:$CMD_DIR:$PATH"

# Verify required commands
for tool in java arm-none-eabi-gcc ninja cmake slc commander; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "ERROR: Required tool not found: $tool" >&2
        exit 1
    fi
done

echo "Java: $(java -version 2>&1 | head -1)"
echo "GCC: $(arm-none-eabi-gcc --version | head -1)"
echo "CMake: $(cmake --version | head -1)"
echo "Ninja: $(ninja --version)"
echo "SLC: $(slc --version)"

SLCONF="${SILABS_SLCONF:-$REPO_ROOT/user.slconf}"

if [[ ! -f "$SLCONF" ]]; then
    echo "ERROR: SLC configuration not found: $SLCONF" >&2
    exit 1
fi

echo "SLC configuration: $SLCONF"

echo "========================================"
echo "Step 2: Apply WiseConnect overrides"
echo "========================================"

"$SCRIPT_DIR/apply_code_overrides.sh"

echo "========================================"
echo "Step 3: Prepare staging directory"
echo "========================================"

rm -rf "$STAGING_DIR"
mkdir -p "$STAGING_DIR"

echo "========================================"
echo "Step 4: Generate project with SLC"
echo "========================================"

slc generate \
    --slconf="$SLCONF" \
    --project-file=si917_firmware/sl_si91x_ncp.slcp \
    --destination="$STAGING_DIR" \
    --output-type=cmake \
    --no-copy \
    --verbose=INFO

echo "========================================"
echo "Step 5: Apply custom linker script"
echo "========================================"

"$SCRIPT_DIR/apply_linker_overrides.sh" "$STAGING_DIR"

echo "========================================"
echo "Step 6: Copy custom application sources"
echo "========================================"

"$SCRIPT_DIR/copy_custom_sources.sh" "$STAGING_DIR"

echo "========================================"
echo "Step 7: Configure CMake"
echo "========================================"

cd "$STAGING_DIR/cmake_gcc"
cmake --preset project

echo "========================================"
echo "Step 8: Build firmware"
echo "========================================"

cmake --build --preset default_config

BUILD_DIR="$STAGING_DIR/cmake_gcc/build"

echo "========================================"
echo "Step 9: Verify firmware artifacts"
echo "========================================"

ARTIFACTS=(
    sl_si91x_ncp.out
    sl_si91x_ncp.bin
    sl_si91x_ncp.hex
    sl_si91x_ncp.s37
    sl_si91x_ncp.rps
    sl_si91x_ncp_isp.bin
)

for artifact in "${ARTIFACTS[@]}"; do
    if find "$BUILD_DIR" -type f -name "$artifact" -print -quit | grep -q .; then
        echo "PASS: $artifact"
    else
        echo "ERROR: Missing artifact: $artifact" >&2
        exit 1
    fi
done

echo "========================================"
echo "Firmware build completed successfully."
echo "Build directory: $BUILD_DIR"
echo "========================================"
