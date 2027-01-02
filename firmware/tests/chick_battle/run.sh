#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/../../.." && pwd)
cd "$ROOT"
clang -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
    -Ifirmware/main/chick_vec \
    firmware/tests/chick_battle/test_host.c \
    firmware/main/chick_vec/chick_battle.c \
    firmware/main/chick_vec/chick_battle_pack.c \
    firmware/main/chick_vec/chick_pack.c \
    firmware/main/chick_vec/chick_frame_prof.c \
    -lz -lm -o /tmp/chick_battle_host_asan
/tmp/chick_battle_host_asan
