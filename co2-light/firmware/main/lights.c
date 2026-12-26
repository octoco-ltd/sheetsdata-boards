#include "lights.h"
#include "board.h"
#include "driver/gpio.h"
#include "driver/rmt_tx.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static rmt_channel_handle_t line;
static rmt_encoder_handle_t bits;
static bool on;
static uint32_t since;

esp_err_t lights_init(void) {
    ESP_ERROR_CHECK(gpio_config(&(gpio_config_t){.pin_bit_mask = 1ULL << PIN_LED_EN, .mode = GPIO_MODE_OUTPUT}));
    gpio_set_level(PIN_LED_EN, 0);
    const rmt_tx_channel_config_t ch = {.gpio_num = PIN_LED_DATA, .clk_src = RMT_CLK_SRC_DEFAULT, .resolution_hz = 10000000, .mem_block_symbols = 64, .trans_queue_depth = 1};
    ESP_ERROR_CHECK(rmt_new_tx_channel(&ch, &line));
    // SK6805-EC20 p.7: a 0 is high for 0.2 to 0.4 us, a 1 for 0.7 us or more; ticks of 0.1 us
    const rmt_bytes_encoder_config_t enc = {
        .bit0 = {.level0 = 1, .duration0 = 3, .level1 = 0, .duration1 = 9},
        .bit1 = {.level0 = 1, .duration0 = 9, .level1 = 0, .duration1 = 3},
        .flags.msb_first = 1};
    ESP_ERROR_CHECK(rmt_new_bytes_encoder(&enc, &bits));
    return rmt_enable(line);
}
void lights_power(bool wanted) {
    if (wanted == on) return;
    on = wanted;
    gpio_set_level(PIN_LED_EN, on);
    since = (uint32_t)(esp_timer_get_time() / 1000);
    if (on) vTaskDelay(pdMS_TO_TICKS(LIMIT_IGNORE_MS));      // C44 needs 5.4 ms; the lights start dark by themselves (p.3)
}
bool lights_on(void) { return on; }
uint32_t lights_on_since(void) { return since; }
void lights_show(const rgb_t l[LIGHTS]) {
    static uint8_t grb[LIGHTS * 3];
    if (!on) return;
    for (int i = 0; i < LIGHTS; i++) { grb[3 * i] = l[i].g; grb[3 * i + 1] = l[i].r; grb[3 * i + 2] = l[i].b; }    // p.9: green first
    if (rmt_transmit(line, bits, grb, sizeof grb, &(rmt_transmit_config_t){0}) == ESP_OK) rmt_tx_wait_all_done(line, 20);
    vTaskDelay(1);                                            // 200 us of low ends the message (p.7)
}
