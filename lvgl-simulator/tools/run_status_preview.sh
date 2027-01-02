#!/bin/sh
set -eu
preview_root=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$preview_root"
cmake_bin=${CMAKE_BIN:-$preview_root/tools/venv/lib/python3.14/site-packages/cmake/data/bin/cmake}
if [ ! -x "$cmake_bin" ]; then cmake_bin=cmake; fi
if [ ! -f lvgl-simulator/build/CMakeCache.txt ]; then
    if [ -d "$preview_root/tools/sdl2-prefix" ]; then
        "$cmake_bin" -S lvgl-simulator -B lvgl-simulator/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$preview_root/tools/sdl2-prefix"
    else
        "$cmake_bin" -S lvgl-simulator -B lvgl-simulator/build -DCMAKE_BUILD_TYPE=Release
    fi
fi
"$cmake_bin" --build lvgl-simulator/build --target main -j8
[ "${PREVIEW_BUILD_ONLY:-0}" = 1 ] && exit 0
if [ "$(uname -s)" = Darwin ] && [ -d "$preview_root/tools/sdl2-prefix/lib" ]; then
    DYLD_LIBRARY_PATH="$preview_root/tools/sdl2-prefix/lib" exec lvgl-simulator/bin/main "$@"
else
    exec lvgl-simulator/bin/main "$@"
fi
