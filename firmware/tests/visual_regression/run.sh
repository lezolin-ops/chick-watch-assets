#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/../../.." && pwd)
cd "$ROOT"

OUT_DIR="${VISUAL_REG_OUT:-$ROOT/build/visual_regression}"
BASE_DIR="$ROOT/firmware/tests/visual_regression/baseline"
mkdir -p "$OUT_DIR/raw"

if [ ! -f "$ROOT/lvgl-simulator/build/lvgl/liblvgl.a" ]; then
    echo "Missing lvgl-simulator/build/lvgl/liblvgl.a; building LVGL library first..."
    PREVIEW_BUILD_ONLY=1 sh "$ROOT/lvgl-simulator/tools/run_status_preview.sh"
fi

# Prefer macOS system Python 3 (PATH python3 3.14 on this host may exit silently).
PY=/usr/bin/python3
if [ ! -x "$PY" ]; then PY=python3; fi

clang -O2 -Wall -Wextra -Werror \
    -DLV_CONF_INCLUDE_SIMPLE -DPET_USE_PACKED_ASSETS=0 -DCHICK_USE_VEC_PET=1 \
    -DCHICK_PREVIEW_ASSET_DIR="\"$ROOT/firmware/assets_vec\"" \
    -Ifirmware/tests/settings_ui/stubs -Ilvgl-simulator -Ilvgl-simulator/lvgl -Ifirmware/main \
    -c firmware/tests/visual_regression/capture.c -o "$OUT_DIR/capture.o"

clang -O2 -Wno-deprecated-declarations \
    -DLV_CONF_INCLUDE_SIMPLE -DPET_USE_PACKED_ASSETS=0 -DCHICK_USE_VEC_PET=1 \
    -DCHICK_DISABLE_AUTO_MEAL=1 \
    -DCHICK_PREVIEW_ASSET_DIR="\"$ROOT/firmware/assets_vec\"" \
    -Ifirmware/tests/settings_ui/stubs -Ilvgl-simulator -Ilvgl-simulator/lvgl -Ifirmware/main \
    "$OUT_DIR/capture.o" \
    firmware/main/chick_vec/chick_pack.c \
    firmware/main/chick_vec/chick_touch.c \
    firmware/main/chick_vec/chick_fsm.c \
    firmware/main/chick_vec/chick_player.c \
    firmware/main/chick_vec/chick_bg.c \
    firmware/main/chick_vec/chick_scene_coop.c \
    firmware/main/chick_vec/chick_scene.c \
    firmware/main/chick_vec/chick_wardrobe.c \
    firmware/main/chick_vec/chick_frame_prof.c \
    firmware/main/chick_vec/chick_sfx.c \
    firmware/main/chick_vec/chick_battle.c \
    firmware/main/chick_vec/chick_battle_pack.c \
    firmware/main/chick_vec/chick_battle_view.c \
    firmware/main/chick_vec/chick_battle_runtime.c \
    firmware/main/pet.c \
    firmware/main/watch_home_clock.c \
    firmware/main/watch_step_numbers_30.c \
    firmware/main/watch_pill_numbers_24.c \
    firmware/main/watch_date_26.c \
    firmware/main/watch_steps_font_24.c \
    firmware/main/watch_font_24.c \
    firmware/main/watch_cartoon_68.c \
    lvgl-simulator/build/lvgl/liblvgl.a \
    lvgl-simulator/build/lvgl/liblvgl_thorvg.a \
    $(if [ -d "$ROOT/tools/sdl2-prefix/lib" ]; then echo "-L$ROOT/tools/sdl2-prefix/lib"; fi) \
    -lSDL2 -lz -lpthread -lm \
    $(if [ "$(uname -s)" = Darwin ]; then echo "-lc++"; else echo "-lstdc++"; fi) \
    -o "$OUT_DIR/capture"

if [ "$(uname -s)" = Darwin ] && [ -d "$ROOT/tools/sdl2-prefix/lib" ]; then
    DYLD_LIBRARY_PATH="$ROOT/tools/sdl2-prefix/lib" "$OUT_DIR/capture" "$OUT_DIR"
else
    "$OUT_DIR/capture" "$OUT_DIR"
fi
"$PY" "$ROOT/firmware/tests/visual_regression/compare.py" \
    --work-dir "$OUT_DIR" \
    --baseline-dir "$BASE_DIR" \
    "$@"
