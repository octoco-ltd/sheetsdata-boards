#!/bin/sh
set -eu
export PYTHONDONTWRITEBYTECODE=1
cd "$(dirname "$0")/.."
b=${1:-$(mktemp -d)}
if [ "$#" -eq 0 ]; then trap 'rm -rf "$b"' EXIT; fi
src=components/RadioLib/src
mkdir -p "$b"
touch "$b/esp_attr.h" "$b/esp_system.h" "$b/esp_crc.h"
cmake -S components/RadioLib -B "$b" -DCMAKE_CXX_FLAGS="-DRADIOLIB_STATIC_ONLY=1" > "$b/config.log" 2>&1
cmake --build "$b" --parallel 2 > "$b/build.log" 2>&1
cc -std=c11 -Imain -c main/messages.c -o "$b/messages.o"
c++ -std=c++20 -DRADIOLIB_STATIC_ONLY=1 -Itest -I"$b" -Imain -I"$src" test/radio.cpp "$b/messages.o" "$b/libRadioLib.a" -o "$b/radio"
"$b/radio"
"$b/radio" online
"$b/radio" offline
for scenario in listen quiet outage hang dead flaky alarm tamper lost limits disarm warm cold reserve rx-reset air-crc; do
    "$b/radio" "$scenario"
done
python3 test/day.py "$b"
if [ "${GANDER_MUTANTS:-}" = --mutants ]; then python3 test/radio_mutants.py "$b"; fi
if [ -n "${2:-}" ]; then
    cc -std=c11 -I"$2/main" -c "$2/main/messages.c" -o "$b/old.o"
    c++ -std=c++20 -DOLD -DRADIOLIB_STATIC_ONLY=1 -Itest -I"$2/main" -I"$src" test/radio.cpp "$b/old.o" "$b/libRadioLib.a" -o "$b/old"
    if "$b/old" online > "$b/old.log" 2>&1; then exit 1; fi
    cat "$b/old.log"
    grep -q 'joins==1' "$b/old.log"
fi
