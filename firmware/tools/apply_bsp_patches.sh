#!/bin/sh
# Apply Waveshare BSP display patches after a clean component resolve.
# Safe to re-run: already-applied patches are detected and skipped.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
BSP_C="firmware/managed_components/waveshare__esp32_s3_touch_amoled_2_06/esp32_s3_touch_amoled_2_06.c"
if [ ! -f "$BSP_C" ]; then
    echo "BSP component not resolved yet: $BSP_C" >&2
    exit 1
fi

apply_one() {
    patch_file=$1
    if git apply --reverse --check "$patch_file" >/dev/null 2>&1; then
        echo "OK: already applied $(basename "$patch_file")"
        return 0
    fi
    if git apply --check "$patch_file"; then
        git apply "$patch_file"
        echo "OK: applied $(basename "$patch_file")"
        return 0
    fi
    echo "FAIL: $(basename "$patch_file") does not apply to the resolved BSP" >&2
    return 1
}

apply_one firmware/patches/qspi_flush_completion.patch
apply_one firmware/patches/fixed_portrait_memory.patch
apply_one firmware/patches/panel_handle_access.patch

# Confirm the portrait/QSPI invariants even if a future BSP rewrite lands nearby.
if ! grep -q '\.sw_rotate = false' "$BSP_C"; then
    echo "FAIL: .sw_rotate is not false after patching" >&2
    exit 1
fi
if ! grep -q 'lvgl_port_add_disp(&disp_cfg)' "$BSP_C"; then
    echo "FAIL: QSPI completion path lvgl_port_add_disp is missing" >&2
    exit 1
fi
echo "ALL BSP PATCHES READY"
