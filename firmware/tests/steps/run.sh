#!/bin/sh
set -eu
cd "$(dirname "$0")/../../.."
if [ -n "${TMPDIR:-}" ]; then out=$TMPDIR/mini-steps-test
elif [ -d /private/tmp ]; then out=/private/tmp/mini-steps-test
else out=/tmp/mini-steps-test
fi
clang -Wall -Wextra -Werror -Ifirmware/tests/steps/stubs -Ifirmware/main firmware/tests/steps/test.c firmware/main/watch_step_algorithm.c firmware/main/third_party/bangle_stepcount/stepcount.c -lm -o "$out"
"$out"
clang -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -Ifirmware/main \
 firmware/tests/steps/algorithm.c firmware/main/watch_step_algorithm.c \
 firmware/main/third_party/bangle_stepcount/stepcount.c -lm -o "$out-algorithm"
"$out-algorithm"
python3 firmware/tests/steps/replay.py
