#!/bin/sh
set -eu
power_root=$(CDPATH= cd -- "$(dirname "$0")/../../.." && pwd)
. "$power_root/firmware/tests/host_env.sh"
cd "$power_root"
power_out=${WATCH_POWER_TEST_OUTPUT:-$(host_tmp_dir)/mini-power-tests}
mkdir -p "$power_out"
cxx_lib=-lc++
[ "$(uname -s)" = Darwin ] || cxx_lib=-lstdc++
clang -Wno-deprecated-declarations -DLV_CONF_INCLUDE_SIMPLE -DWATCH_CPU_MIN_MHZ=80 -DWATCH_CPU_MAX_MHZ=240 \
 -Ifirmware/tests/power/stubs -Ifirmware/tests/settings_ui/stubs -Ilvgl-simulator -Ilvgl-simulator/lvgl -Ifirmware/main \
 firmware/tests/power/policy.c lvgl-simulator/build/lvgl/liblvgl.a lvgl-simulator/build/lvgl/liblvgl_thorvg.a \
 $(host_sdl_lib_flags "$power_root") -lSDL2 -lpthread -lm $cxx_lib -o "$power_out/policy"
clang -Wno-deprecated-declarations -Wno-unused-variable -DLV_CONF_INCLUDE_SIMPLE -DCHICK_USE_VEC_PET=0 \
 -Ifirmware/tests/power/stubs -Ifirmware/tests/steps/stubs -Ifirmware/tests/settings_ui/stubs \
 -Ilvgl-simulator -Ilvgl-simulator/lvgl -Ifirmware/main \
 firmware/tests/power/deep_idle.c lvgl-simulator/build/lvgl/liblvgl.a lvgl-simulator/build/lvgl/liblvgl_thorvg.a \
 $(host_sdl_lib_flags "$power_root") -lSDL2 -lpthread -lm $cxx_lib -o "$power_out/deep_idle"
host_run "$power_root" "$power_out/policy"
host_run "$power_root" "$power_out/deep_idle"
