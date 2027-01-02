#!/bin/sh
# Verify Waveshare BSP 2.0.0 display patches apply cleanly without manual edits.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/../../.." && pwd)
cd "$ROOT"
FIX="$ROOT/firmware/tests/bsp_patches/fixture"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

mkdir -p "$WORK/firmware/managed_components/waveshare__esp32_s3_touch_amoled_2_06/include/bsp"
cp "$FIX/esp32_s3_touch_amoled_2_06.c" \
   "$WORK/firmware/managed_components/waveshare__esp32_s3_touch_amoled_2_06/"
cp "$FIX/display.h" \
   "$WORK/firmware/managed_components/waveshare__esp32_s3_touch_amoled_2_06/include/bsp/display.h"

# Old drifted context must be gone.
if grep -q 'buff_dma = true,   /\* 2026-10-11 patch' firmware/patches/fixed_portrait_memory.patch; then
    echo "FAIL: fixed_portrait_memory.patch still depends on the pre-2.0.0 buff_dma comment" >&2
    exit 1
fi

(
    cd "$WORK"
    git apply --check "$ROOT/firmware/patches/qspi_flush_completion.patch"
    git apply "$ROOT/firmware/patches/qspi_flush_completion.patch"
    git apply --check "$ROOT/firmware/patches/fixed_portrait_memory.patch"
    git apply "$ROOT/firmware/patches/fixed_portrait_memory.patch"
    git apply --check "$ROOT/firmware/patches/panel_handle_access.patch"
    git apply "$ROOT/firmware/patches/panel_handle_access.patch"
)

BSP_C="$WORK/firmware/managed_components/waveshare__esp32_s3_touch_amoled_2_06/esp32_s3_touch_amoled_2_06.c"
grep -q '\.sw_rotate = false' "$BSP_C"
grep -q 'lvgl_port_add_disp(&disp_cfg)' "$BSP_C"
grep -q 'bsp_display_get_panel_io' "$BSP_C"
echo "PASS: BSP 2.0.0 patches apply cleanly (QSPI completion, sw_rotate=false, panel handles)"
