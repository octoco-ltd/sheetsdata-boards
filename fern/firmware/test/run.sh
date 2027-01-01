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

# Compile both boot and sleep paths with the hardware calls supplied by reset.c.
mkdir "$work/driver" "$work/freertos" "$work/soc"
for header in esp_log esp_mac esp_random esp_sleep esp_system esp_task_wdt esp_timer \
              driver/gpio esp_rtc_time freertos/FreeRTOS freertos/task soc/usb_serial_jtag_reg
do
    touch "$work/$header.h"
done
cc -std=c11 -Wall -Wextra -Werror -g -O1 -fno-omit-frame-pointer \
    -fsanitize=address,undefined -fno-sanitize-recover=all -Imain -Itest -I"$work" \
    main/rules.c test/reset.c -lm -o "$work/reset"
for scenario in deadlines cold button pause
do
    "$work/reset" "$scenario" >/dev/null
done
echo "Reset deadlines, cold starts, wake pins and radio pause passed."
