#pragma once
#include "esp_err.h"
#include "logic.h"
void scd41_off(void);                                         // supply off, its pins without any level
esp_err_t scd41_on(uint16_t altitude_m, bool self_calibrate); // supply on, settings written; takes about 0.1 s
esp_err_t scd41_start(void);
esp_err_t scd41_stop(void);                                   // the sensor needs SENSOR_STOP_MS afterwards
bool scd41_read(reading_t *out);                              // true once for every new reading
esp_err_t scd41_recalibrate(int *correction_ppm);              // this is outdoor air; only SENSOR_STOP_MS after a stop, and after minutes of measuring
#define FRESH_AIR_PPM 430                                     // what self-calibration takes the freshest air of a week for: outdoor air of 2026
