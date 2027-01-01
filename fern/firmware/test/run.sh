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
mkdir "$work/driver" "$work/freertos" "$work/soc" "$work/esp_adc"
for header in esp_log esp_mac esp_random esp_sleep esp_system esp_task_wdt esp_timer \
              esp_rom_sys driver/i2c_master esp_adc/adc_cali_scheme esp_adc/adc_oneshot \
              driver/gpio esp_rtc_time freertos/FreeRTOS freertos/task soc/usb_serial_jtag_reg
do
    touch "$work/$header.h"
done
cc -std=c11 -Wall -Wextra -Werror -g -O1 -fno-omit-frame-pointer \
    -fsanitize=address,undefined -fno-sanitize-recover=all -Imain -Itest -I"$work" \
    main/rules.c test/reset.c -lm -o "$work/reset"
for scenario in deadlines cold cable button pause
do
    "$work/reset" "$scenario" >/dev/null
done
cc -std=c11 -Wall -Wextra -Werror -g -O1 -fno-omit-frame-pointer \
    -fsanitize=address,undefined -fno-sanitize-recover=all -Imain -Itest -I"$work" \
    main/rules.c main/form.c main/settings.c test/adc.c -lm -o "$work/adc"
"$work/adc" >/dev/null
echo "ADC ranges, dividers, reset deadlines, cold starts, cable, wake pins and radio pause passed."
