#pragma once
#include "esp_err.h"
#include "logic.h"
void scd41_off(void);                                         // supply off, its pins without any level
esp_err_t scd41_on(uint16_t altitude_m, float offset_celsius);// supply on, settings written; takes about 0.1 s
esp_err_t scd41_start(void);
esp_err_t scd41_stop(void);                                   // the sensor needs SENSOR_STOP_MS afterwards
bool scd41_read(reading_t *out);                              // true once for every new reading
