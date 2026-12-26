#pragma once
#include "esp_err.h"
#include "logic.h"
esp_err_t lights_init(void);
void lights_power(bool on);                // switches their supply; off means: no idle current either
bool lights_on(void);
uint32_t lights_on_since(void);            // milliseconds
void lights_show(const rgb_t l[LIGHTS]);
