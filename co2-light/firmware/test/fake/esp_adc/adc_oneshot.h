#pragma once
#include "esp_err.h"
typedef struct fake_adc *adc_oneshot_unit_handle_t;
typedef struct fake_scale *adc_cali_handle_t;
typedef enum { ADC_UNIT_1 } adc_unit_t;
typedef enum { ADC_CHANNEL_0, ADC_CHANNEL_1, ADC_CHANNEL_2, ADC_CHANNEL_3, ADC_CHANNEL_4, ADC_CHANNEL_5, ADC_CHANNEL_6 } adc_channel_t;      // on this chip channel n is IOn
typedef enum { ADC_ATTEN_DB_0, ADC_ATTEN_DB_2_5, ADC_ATTEN_DB_6, ADC_ATTEN_DB_12 } adc_atten_t;
#define ADC_BITWIDTH_DEFAULT 0
typedef struct { adc_unit_t unit_id; } adc_oneshot_unit_init_cfg_t;
typedef struct { adc_atten_t atten; int bitwidth; } adc_oneshot_chan_cfg_t;
typedef struct { adc_unit_t unit_id; adc_channel_t chan; adc_atten_t atten; int bitwidth; } adc_cali_curve_fitting_config_t;
esp_err_t adc_oneshot_new_unit(const adc_oneshot_unit_init_cfg_t *c, adc_oneshot_unit_handle_t *u);
esp_err_t adc_oneshot_config_channel(adc_oneshot_unit_handle_t u, adc_channel_t ch, const adc_oneshot_chan_cfg_t *c);
esp_err_t adc_cali_create_scheme_curve_fitting(const adc_cali_curve_fitting_config_t *c, adc_cali_handle_t *s);
esp_err_t adc_oneshot_get_calibrated_result(adc_oneshot_unit_handle_t u, adc_cali_handle_t s, adc_channel_t ch, int *mv);
