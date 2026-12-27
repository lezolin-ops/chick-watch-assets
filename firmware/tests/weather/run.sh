#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/../../.." && pwd)
out=${TMPDIR:-/private/tmp}/mini-weather-test
cd "$root"
clang -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -Ifirmware/main -Ifirmware/main/chick_vec \
  firmware/tests/weather/test_weather.c firmware/main/watch_weather_core.c -lm -o "$out"
"$out"
