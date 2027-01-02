#!/bin/sh
# Unified verification pipeline: host unit tests (ASan/UBSan) + headless visual
# regression + HIL analyzer self-tests + firmware asset/build & live USB HIL audit.
#
# Usage:
#   sh firmware/tests/run_all.sh                   # Full local regression (auto-detects USB watch)
#   sh firmware/tests/run_all.sh --update-baseline # Refresh visual regression golden frames
#   sh firmware/tests/run_all.sh --require-device  # Require live USB watch HIL pass (pre-release)
#   sh firmware/tests/run_all.sh --reset           # Hardware-reset connected watch for full boot HIL
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"

PY=/usr/bin/python3
if [ ! -x "$PY" ]; then PY=python3; fi

VIS_ARGS=""
HIL_ARGS="--audit-build --port auto --report $ROOT/build/hil_report.json"
for arg in "$@"; do
    case "$arg" in
        --update-baseline) VIS_ARGS="$VIS_ARGS --update-baseline" ;;
        --require-device)  HIL_ARGS="$HIL_ARGS --require-device" ;;
        --reset)           HIL_ARGS="$HIL_ARGS --reset" ;;
        *)
            echo "Unknown option: $arg" >&2
            exit 2
            ;;
    esac
done

echo "=== [1/5] Core vector runtime host tests (ASan + UBSan + -Werror) ==="
SFX_SRC=""
if [ -f firmware/main/chick_vec/chick_sfx.c ]; then
    SFX_SRC="firmware/main/chick_vec/chick_sfx.c"
fi
# shellcheck disable=SC2086
clang -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
    -Ifirmware/main/chick_vec \
    firmware/tests/chick_vec/test_host.c \
    firmware/main/chick_vec/chick_pack.c \
    firmware/main/chick_vec/chick_fsm.c \
    firmware/main/chick_vec/chick_touch.c \
    firmware/main/chick_vec/chick_frame_prof.c \
    $SFX_SRC \
    -lz -lm -o /tmp/chick_vec_host_asan
/tmp/chick_vec_host_asan | tail -n 12
"$PY" firmware/tests/anim_gate/clips.py

if [ ! -f "$ROOT/lvgl-simulator/build/lvgl/liblvgl.a" ]; then
    echo "Missing lvgl-simulator/build/lvgl/liblvgl.a; building LVGL library first..."
    PREVIEW_BUILD_ONLY=1 sh "$ROOT/lvgl-simulator/tools/run_status_preview.sh"
fi
. "$ROOT/firmware/tests/host_env.sh"
clang -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
    -DLV_CONF_INCLUDE_SIMPLE -DCHICK_PREVIEW_ASSET_DIR="\"$ROOT/firmware/assets_vec\"" \
    -Ifirmware/main/chick_vec -Ifirmware/tests/settings_ui/stubs -Ilvgl-simulator -Ilvgl-simulator/lvgl \
    firmware/tests/chick_vec/test_perf.c \
    firmware/main/chick_vec/chick_bg.c \
    firmware/main/chick_vec/chick_pack.c \
    firmware/main/chick_vec/chick_frame_prof.c \
    lvgl-simulator/build/lvgl/liblvgl.a \
    lvgl-simulator/build/lvgl/liblvgl_thorvg.a \
    $(host_sdl_lib_flags "$ROOT") -lSDL2 -lz -lpthread -lm \
    $(if [ "$(uname -s)" = Darwin ]; then echo "-lc++"; else echo "-lstdc++"; fi) \
    -o /tmp/chick_vec_perf_asan
host_run "$ROOT" /tmp/chick_vec_perf_asan
sh firmware/tests/bsp_patches/run.sh

echo ""
echo "=== [2/5] Firmware subsystem host tests (settings_ui / panel / steps / power / weather / idle_diag / battery_log) ==="
sh firmware/tests/chick_battle/run.sh
sh firmware/tests/settings_ui/run.sh
sh firmware/tests/panel/run.sh
sh firmware/tests/steps/run.sh
sh firmware/tests/power/run.sh
sh firmware/tests/weather/run.sh
sh firmware/tests/idle_diag/run.sh >/dev/null && echo "PASS: idle_diag"
clang -std=c11 -Wall -Wextra -Werror -I firmware/main firmware/tests/battery_log/format.c -o /tmp/mini_bat_fmt
/tmp/mini_bat_fmt
"$PY" - <<'PY'
import runpy
parse = runpy.run_path("firmware/tools/export_battery_log.py")["parse"]
s = "BATLOG_BEGIN,1\nBATLOG,2,0,180,4100,100,1,2,0,0,0,0\nBATLOG,1,0,0,4200,100,1,0,50,0,0,0\nBATLOG_END\n"
assert [r["seq"] for r in parse(s)] == [1, 2]
print("PASS: battery_log format & export parser")
PY

echo ""
echo "=== [3/5] Headless LVGL visual regression (13 scenes + safe area + contrast + golden diff) ==="
# shellcheck disable=SC2086
sh firmware/tests/visual_regression/run.sh $VIS_ARGS

echo ""
echo "=== [4/5] HIL self-check unit tests ==="
"$PY" firmware/tests/hil/test_hil_check.py

echo ""
echo "=== [5/5] Firmware build/asset audit & Hardware-in-the-Loop (HIL) self-check ==="
# shellcheck disable=SC2086
"$PY" firmware/tools/hil_check.py $HIL_ARGS

echo ""
echo "ALL GATES COMPLETED."
