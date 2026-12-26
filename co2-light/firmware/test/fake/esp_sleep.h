#pragma once
#include <stdint.h>
void esp_sleep_enable_timer_wakeup(uint64_t us);
int esp_light_sleep_start(void);
