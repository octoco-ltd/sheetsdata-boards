// What the USB-C port offers: the voltage on its CC contacts (design notes, "What the port offers")
#include "port.h"
#include "board.h"
#include "driver/gpio.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "port";
static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t scale[2];
static const adc_channel_t pin[2] = {ADC_CHANNEL_4, ADC_CHANNEL_5};     // IO4, IO5 (ESP32-C6-MINI-1 p.11)

void port_init(void) {
    // open on revision 0.6: the chip's own 45 k pulls it up. To ground since 0.7: 73 uA for a millisecond
    gpio_config(&(gpio_config_t){.pin_bit_mask = 1ULL << PIN_REVISION, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE});
    vTaskDelay(pdMS_TO_TICKS(2));
    const bool old = gpio_get_level(PIN_REVISION);
    gpio_config(&(gpio_config_t){.pin_bit_mask = 1ULL << PIN_REVISION, .mode = GPIO_MODE_INPUT});
    ESP_LOGI(TAG, "board revision %s", old ? "0.6" : "0.7 or later");
    if (old) return;
    if (adc_oneshot_new_unit(&(adc_oneshot_unit_init_cfg_t){.unit_id = ADC_UNIT_1}, &adc) != ESP_OK) { adc = NULL; return; }
    for (int i = 0; i < 2; i++) {       // 2.5 dB: 0 to 1.3 V, 12 mV off at most (ESP32-C6 datasheet v1.6, table 5-6). More than that reads as 1.3 V: enough
        const adc_cali_curve_fitting_config_t c = {.unit_id = ADC_UNIT_1, .chan = pin[i], .atten = ADC_ATTEN_DB_2_5, .bitwidth = ADC_BITWIDTH_DEFAULT};
        if (adc_oneshot_config_channel(adc, pin[i], &(adc_oneshot_chan_cfg_t){.atten = ADC_ATTEN_DB_2_5, .bitwidth = ADC_BITWIDTH_DEFAULT}) != ESP_OK
            || adc_cali_create_scheme_curve_fitting(&c, &scale[i]) != ESP_OK) scale[i] = NULL;
    }
}
int port_millivolts(void) {
    int most = -1;
    for (int i = 0; adc && i < 2; i++) {
        int sum = 0, n = 0;
        for (int k = 0; scale[i] && k < 8; k++) { int mv; if (adc_oneshot_get_calibrated_result(adc, scale[i], pin[i], &mv) == ESP_OK) { sum += mv; n++; } }
        if (n && sum / n > most) most = sum / n;
    }
    return most;
}
