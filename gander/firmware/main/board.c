#include "app.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_system.h"
#include "esp_psram.h"
#include "hal/usb_serial_jtag_ll.h"
#include "esp_private/periph_ctrl.h"

void usb_data(bool enabled)
{
    PERIPH_RCC_ATOMIC() {
        usb_serial_jtag_ll_enable_bus_clock(true);
        usb_serial_jtag_ll_phy_enable_pad(enabled);
        usb_serial_jtag_ll_enable_bus_clock(enabled);
    }
}

static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t cal[9];
static bool held, aux, release_bell;

void hold_bell(void)
{
    ESP_ERROR_CHECK(gpio_hold_en(21));
}

static void level(int pin, bool on)
{
    ESP_ERROR_CHECK(gpio_set_level(pin, on));
}

static void output(int pin, bool on)
{
    level(pin, on);
    ESP_ERROR_CHECK(gpio_set_direction(pin, GPIO_MODE_OUTPUT));
}

static void set_aux(bool on)
{
    output(38, on);
    ESP_ERROR_CHECK(gpio_hold_dis(38));
    level(38, on);
    ESP_ERROR_CHECK(gpio_hold_en(38));
    held = true;
    aux = on;
}

void board_init(void)
{
    usb_data(false);
    // Preload the latch without releasing a held alarm until the guard drives it.
    output(21, false);
    release_bell = esp_reset_reason() != ESP_RST_POWERON;
    if (!release_bell) ESP_ERROR_CHECK(gpio_hold_dis(21));
    output(41, false);
    output(42, false);
    output(46, false);
    output(15, false);
    output(14, true);
    output(43, true);
    if (esp_reset_reason() == ESP_RST_POWERON) set_aux(false);
    if (!esp_psram_is_initialized()) service_error();
    gpio_config_t in = {.pin_bit_mask = (1ULL<<39) | (1ULL<<40) | (1ULL<<44),
                        .mode = GPIO_MODE_INPUT};
    ESP_ERROR_CHECK(gpio_config(&in));
    level(10, true);
    ESP_ERROR_CHECK(gpio_set_direction(10, GPIO_MODE_INPUT_OUTPUT_OD));

    // MLT-8530 p2, rated square wave.
    ledc_timer_config_t timer = {.speed_mode = LEDC_LOW_SPEED_MODE, .freq_hz = 2700,
        .duty_resolution = LEDC_TIMER_8_BIT, .timer_num = LEDC_TIMER_0, .clk_cfg = LEDC_AUTO_CLK};
    ledc_channel_config_t tone = {.gpio_num = 46, .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0, .timer_sel = LEDC_TIMER_0};
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    ESP_ERROR_CHECK(ledc_channel_config(&tone));
    adc_oneshot_unit_init_cfg_t unit = {.unit_id = ADC_UNIT_1};
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit, &adc));
    adc_oneshot_chan_cfg_t chan = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    for (int i = 0; i < 9; ++i) {
        ESP_ERROR_CHECK(adc_oneshot_config_channel(adc, i, &chan));
        adc_cali_curve_fitting_config_t cfg = {.unit_id = ADC_UNIT_1, .chan = i,
            .atten = chan.atten, .bitwidth = chan.bitwidth};
        if (adc_cali_create_scheme_curve_fitting(&cfg, &cal[i]) != ESP_OK) service_error();
    }
}

static int millivolts(int ch)
{
    int raw, samples[9];
    if (!cal[ch] || adc_oneshot_read(adc, ch, &raw) != ESP_OK) return -1;
    for (int i = 0; i < 9; ++i) {
        if (adc_oneshot_read(adc, ch, &raw) != ESP_OK || raw >= 4095 ||
            adc_cali_raw_to_voltage(cal[ch], raw, &samples[i]) != ESP_OK) return -1;
    }
    return median(samples);
}

void key_release(void)
{
    level(10, true);
}

Inputs scan(void)
{
    Inputs in = {.key = !gpio_get_level(10), .lid = gpio_get_level(44),
                 .bell_fault = !gpio_get_level(39), .aux_ok = gpio_get_level(40)};
    int ref = millivolts(2);
    in.rail = (ref * 122 + 50) / 100;
    for (int i = 0; i < NZONE; ++i) in.mv[i] = millivolts(i < 2 ? i : i+1);
    return in;
}

void drive(const View *v)
{
    level(21, v->bell);
    if (release_bell) {
        ESP_ERROR_CHECK(gpio_hold_dis(21));
        release_bell = false;
    }
    level(41, v->gate);
    level(42, v->light);
    level(43, !v->power_led);
    level(10, !v->arm_led);
    if (!held || aux != v->aux) set_aux(v->aux);
    if (ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, v->chirp ? 128 : 0) ||
        ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0)) service_error();
}
