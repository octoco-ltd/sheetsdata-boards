#!/bin/sh
# Run from the firmware directory after exporting ESP-IDF. Keep the ELF for GDB.
set -eu
export IDF_TARGET=esp32s3 IDF_COMPONENT_MANAGER=0 CMAKE_BUILD_PARALLEL_LEVEL=2
export SOURCE_DATE_EPOCH=1700000000 PYTHONDONTWRITEBYTECODE=1
: "${1:?supply an empty absolute work directory outside the project}"
for b in "$1/first" "$1/second"; do
    mkdir "$b"
    idf.py -G 'Unix Makefiles' -B "$b" -DSDKCONFIG="$b/sdkconfig" reconfigure
    cmake --build "$b" --parallel 2
    (cd "$b" && python -m esptool --chip esp32s3 merge_bin -o gander-esp32s3.bin @flash_args)
done
for f in gander.bin gander-esp32s3.bin; do
    cmp "$1/first/$f" "$1/second/$f"
    shasum -a 256 "$1/first/$f"
done
