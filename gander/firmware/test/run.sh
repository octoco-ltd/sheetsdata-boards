#!/bin/sh
set -eu
export PYTHONDONTWRITEBYTECODE=1
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cc -std=c11 -g -O1 -Wall -Wextra -Werror -fsanitize=address,undefined \
   -fno-sanitize-recover=all -fno-omit-frame-pointer -Imain test/rules.c main/zones.c \
   main/panel.c main/power.c main/source.c main/outputs.c main/setup.c main/log.c main/messages.c -lm -o "$work/check"
"$work/check" > "$work/output"
node test/check.js "$work/output"
if [ -n "${JINJA_PYTHON:-}" ]; then "$JINJA_PYTHON" test/discovery.py "$work/output"; fi
cc -std=c11 -g -O1 -Wall -Wextra -Werror -fsanitize=address,undefined \
   -fno-sanitize-recover=all -fno-omit-frame-pointer -Imain -Itest test/charger.c \
   main/charger.c main/power.c main/source.c -o "$work/charger"
"$work/charger"
python3 test/supplies.py
GANDER_MUTANTS=${1:-} python3 test/host.py
if [ "${1:-}" = --mutants ]; then python3 test/mutants.py; fi
