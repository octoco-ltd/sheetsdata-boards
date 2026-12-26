#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cc -std=c11 -Wall -Wextra -Werror -g -O1 -fno-omit-frame-pointer \
    -fsanitize=address,undefined -fno-sanitize-recover=all -Imain -Itest \
    main/rules.c main/form.c main/messages.c main/settings.c test/test.c -lm -o "$work/test"
"$work/test" > "$work/messages"
python3 test/broker.py < "$work/messages"
