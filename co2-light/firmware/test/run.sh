#!/bin/sh
# tests the rules, the drivers, the whole program in a made-up world, and the web pages, on this computer
cd "$(dirname "$0")" && T=$(mktemp -d) && F="-std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -O1"; W="-Wno-missing-field-initializers -Wno-clobbered -Wno-unknown-warning-option -Ifake -I../main"
cc $F -o "$T/a" test_logic.c ../main/logic.c -lm && "$T/a" \
&& cc $F $W -o "$T/b" test_main.c ../main/logic.c -lm && "$T/b" "$@" \
&& cc $F $W -o "$T/d" test_drivers.c ../main/logic.c -lm && "$T/d" \
&& cc $F $W -o "$T/c" test_radio.c ../main/logic.c -lm && "$T/c" \
&& { ! command -v node >/dev/null || node page.js; }; R=$?; rm -rf "$T"; exit $R
