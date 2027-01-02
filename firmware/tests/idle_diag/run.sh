#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/../../.." && pwd)
. "$root/firmware/tests/host_env.sh"
cd "$root"
out=$(host_tmp_dir)/mini-idle-diag-test
clang -Wall -Wextra -Werror -Ifirmware/tests/idle_diag/stubs -Ifirmware/main firmware/tests/idle_diag/test.c -o "$out"
"$out"
