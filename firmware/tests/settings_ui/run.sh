#!/bin/sh
set -eu
task_root=$(CDPATH= cd -- "$(dirname "$0")/../../.." && pwd)
. "$task_root/firmware/tests/host_env.sh"
test_output=${WATCH_TEST_OUTPUT:-$(host_tmp_dir)/mini-settings-test}
mkdir -p "$test_output"
cd "$task_root"
cxx_lib=-lc++
[ "$(uname -s)" = Darwin ] || cxx_lib=-lstdc++
clang -DLV_CONF_INCLUDE_SIMPLE -Ifirmware/tests/settings_ui/stubs -Ilvgl-simulator -Ilvgl-simulator/lvgl -Ifirmware/main \
  firmware/tests/settings_ui/test.c firmware/main/watch_weather_core.c firmware/main/watch_steps_font_24.c firmware/main/watch_step_numbers_30.c firmware/main/watch_pill_numbers_24.c firmware/main/watch_date_26.c firmware/main/watch_font_24.c firmware/main/watch_cartoon_68.c firmware/main/chick_vec/chick_battle_settings_font.c \
  lvgl-simulator/build/lvgl/liblvgl.a lvgl-simulator/build/lvgl/liblvgl_thorvg.a \
  $(host_sdl_lib_flags "$task_root") -lSDL2 -lpthread -lm $cxx_lib -o "$test_output/test"
WATCH_TEST_OUTPUT="$test_output" host_run "$task_root" "$test_output/test"
