#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../.." && pwd)"

OVERRIDE_FILE="$REPO_ROOT/si917_firmware/code_override/linkerfile_SoC_custom.ld"

if [[ $# -ne 1 ]]; then
    echo "Usage: $0 <staging_dir>" >&2
    exit 1
fi

STAGING_DIR="$1"
TARGET_FILE="$STAGING_DIR/autogen/linkerfile_SoC.ld"

if [[ ! -f "$OVERRIDE_FILE" ]]; then
    echo "ERROR: Custom linker script not found: $OVERRIDE_FILE" >&2
    exit 1
fi

if [[ ! -f "$TARGET_FILE" ]]; then
    echo "ERROR: Generated linker script not found: $TARGET_FILE" >&2
    exit 1
fi

cp "$OVERRIDE_FILE" "$TARGET_FILE"

cmp -s "$OVERRIDE_FILE" "$TARGET_FILE"

echo "PASS: Custom linker script is active."

