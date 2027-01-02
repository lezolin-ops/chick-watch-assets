# Portable host-test helpers for macOS and Linux.
# Source from firmware/tests/*/run.sh after ROOT/task_root is known.

host_tmp_dir() {
    if [ -n "${TMPDIR:-}" ]; then
        printf '%s\n' "$TMPDIR"
    elif [ -d /private/tmp ]; then
        printf '%s\n' /private/tmp
    else
        printf '%s\n' /tmp
    fi
}

host_sdl_lib_flags() {
    root=$1
    if [ -d "$root/tools/sdl2-prefix/lib" ]; then
        printf '%s\n' "-L$root/tools/sdl2-prefix/lib"
    fi
}

host_run() {
    root=$1
    shift
    if [ "$(uname -s)" = Darwin ] && [ -d "$root/tools/sdl2-prefix/lib" ]; then
        DYLD_LIBRARY_PATH="$root/tools/sdl2-prefix/lib${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}" "$@"
    else
        "$@"
    fi
}
