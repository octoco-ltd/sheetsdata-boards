#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cc -std=c11 -Wall -Wextra -Werror -g -O1 -fno-omit-frame-pointer \
    -fsanitize=address,undefined -fno-sanitize-recover=all -Imain -Itest \
    main/rules.c main/form.c main/messages.c test/test.c -lm -o "$work/test"
"$work/test" > "$work/messages"
python3 test/broker.py < "$work/messages"

# Compile both boot and sleep paths with the hardware calls supplied by reset.c.
mkdir "$work/driver" "$work/freertos" "$work/soc" "$work/esp_adc" "$work/lwip"
for header in esp_log esp_mac esp_random esp_sleep esp_system esp_task_wdt esp_timer \
              esp_rom_sys driver/i2c_master esp_adc/adc_cali_scheme esp_adc/adc_oneshot \
              driver/gpio esp_rtc_time freertos/FreeRTOS freertos/task soc/usb_serial_jtag_reg \
              esp_http_server freertos/semphr lwip/sockets
do
    touch "$work/$header.h"
done
cc -std=c11 -Wall -Wextra -Werror -g -O1 -fno-omit-frame-pointer \
    -fsanitize=address,undefined -fno-sanitize-recover=all -Imain -Itest -I"$work" \
    main/rules.c test/reset.c -lm -o "$work/reset"
for scenario in deadlines cold cable button pause service memory contents
do
    "$work/reset" "$scenario" >/dev/null
done
cc -std=c11 -Wall -Wextra -Werror -g -O1 -fno-omit-frame-pointer \
    -fsanitize=address,undefined -fno-sanitize-recover=all -Imain -Itest -I"$work" \
    main/rules.c main/form.c main/settings.c test/adc.c -lm -o "$work/adc"
"$work/adc" >/dev/null
cc -std=gnu11 -Wall -Wextra -Werror -g -O1 -fno-omit-frame-pointer \
    -fsanitize=address,undefined -fno-sanitize-recover=all -Imain -Itest -I"$work" \
    main/rules.c main/form.c test/portal.c -lm -o "$work/portal"
"$work/portal" >/dev/null
echo "ADC ranges, dividers, reset deadlines, cold starts, cable, wake pins, radio pause and setup passed."
