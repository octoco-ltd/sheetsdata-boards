#pragma once
#include "esp_err.h"
#define GPIO_MODE_INPUT 1
#define GPIO_MODE_OUTPUT 2
#define GPIO_PULLUP_ENABLE 1
typedef struct { uint64_t pin_bit_mask; int mode, pull_up_en, pull_down_en; } gpio_config_t;
int gpio_get_level(int pin);
esp_err_t gpio_set_level(int pin, uint32_t level);
esp_err_t gpio_config(const gpio_config_t *c);
