#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/../../.." && pwd)
. "$root/firmware/tests/host_env.sh"
cd "$root"
out=$(host_tmp_dir)/mini-panel-test
cxx_lib=-lc++
[ "$(uname -s)" = Darwin ] || cxx_lib=-lstdc++
clang -Wno-deprecated-declarations -DLV_CONF_INCLUDE_SIMPLE -Ifirmware/tests/panel/stubs -Ilvgl-simulator -Ilvgl-simulator/lvgl -Ifirmware/main firmware/tests/panel/test.c lvgl-simulator/build/lvgl/liblvgl.a lvgl-simulator/build/lvgl/liblvgl_thorvg.a $(host_sdl_lib_flags "$root") -lSDL2 -lpthread -lm $cxx_lib -o "$out"
host_run "$root" "$out"
