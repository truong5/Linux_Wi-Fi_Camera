#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../.." && pwd)"

OVERRIDE_DIR="$REPO_ROOT/si917_firmware/code_override"

WISECONNECT_DIR="$(slt where wiseconnect)"
WISECONNECT_DIR="$(cd "$WISECONNECT_DIR" && pwd)"

NETWORK_MANAGER_SOURCE="$WISECONNECT_DIR/components/service/network_manager/src/sl_net_for_dual_stack.c"

SDIO_SECONDARY_SOURCE="$WISECONNECT_DIR/components/device/silabs/si91x/mcu/drivers/unified_api/src/sl_si91x_sdio_secondary.c"

NETWORK_MANAGER_OVERRIDE="$OVERRIDE_DIR/sl_net_for_dual_stack.c"
SDIO_SECONDARY_OVERRIDE="$OVERRIDE_DIR/sl_si91x_sdio_secondary.c"

check_file() {
    if [[ ! -f "$1" ]]; then
        echo "ERROR: Required file not found: $1" >&2
        exit 1
    fi
}

check_file "$NETWORK_MANAGER_OVERRIDE"
check_file "$SDIO_SECONDARY_OVERRIDE"
check_file "$NETWORK_MANAGER_SOURCE"
check_file "$SDIO_SECONDARY_SOURCE"

echo "Applying WiseConnect source overrides..."

cp "$NETWORK_MANAGER_OVERRIDE" "$NETWORK_MANAGER_SOURCE"
cp "$SDIO_SECONDARY_OVERRIDE" "$SDIO_SECONDARY_SOURCE"

cmp -s "$NETWORK_MANAGER_OVERRIDE" "$NETWORK_MANAGER_SOURCE"
cmp -s "$SDIO_SECONDARY_OVERRIDE" "$SDIO_SECONDARY_SOURCE"

echo "PASS: sl_net_for_dual_stack.c"
echo "PASS: sl_si91x_sdio_secondary.c"
echo "WiseConnect overrides applied successfully."

