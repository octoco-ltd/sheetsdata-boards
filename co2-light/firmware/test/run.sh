#!/bin/sh
# tests the rules, and the whole program in a made-up world, on this computer
cd "$(dirname "$0")" && T=$(mktemp -d) && F="-std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -O1"
cc $F -o "$T/a" test_logic.c ../main/logic.c -lm && "$T/a" && cc $F -Wno-missing-field-initializers -Wno-clobbered -Wno-unknown-warning-option -Ifake -I../main -o "$T/b" test_main.c ../main/logic.c -lm && "$T/b" "$@"; R=$?; rm -rf "$T"; exit $R
