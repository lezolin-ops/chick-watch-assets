#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/../../.." && pwd)
if [ -n "${TMPDIR:-}" ]; then out=$TMPDIR/mini-weather-test
elif [ -d /private/tmp ]; then out=/private/tmp/mini-weather-test
else out=/tmp/mini-weather-test
fi
cd "$root"
clang -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -Ifirmware/main -Ifirmware/main/chick_vec \
  firmware/tests/weather/test_weather.c firmware/main/watch_weather_core.c -lm -o "$out"
"$out"
