// Sensirion SCD41. Commands and times: SCD4x datasheet v1.7, p.8 to p.14
#include "scd41.h"
#include "board.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "scd41";
static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t dev;

static esp_err_t command(uint16_t c) {
    if (!dev) return ESP_ERR_INVALID_STATE;
    return i2c_master_transmit(dev, (uint8_t[]){c >> 8, c & 0xFF}, 2, 50);
}
static esp_err_t write_word(uint16_t c, uint16_t w) {
    uint8_t m[5] = {c >> 8, c & 0xFF, w >> 8, w & 0xFF, 0};
    m[4] = scd_crc(m + 2);
    ESP_RETURN_ON_ERROR(i2c_master_transmit(dev, m, sizeof m, 50), TAG, "command %04x", c);
    vTaskDelay(pdMS_TO_TICKS(2));
    return ESP_OK;
}
static esp_err_t read_words(uint16_t c, uint8_t *to, size_t n) {
    esp_err_t e = command(c);
    if (e != ESP_OK) return e;
    vTaskDelay(pdMS_TO_TICKS(2));
    return i2c_master_receive(dev, to, n, 50);
}
void scd41_off(void) {
    if (dev) { i2c_master_bus_rm_device(dev); dev = NULL; }
    if (bus) { i2c_del_master_bus(bus); bus = NULL; }
    // no pull-up of the chip's own towards a sensor without supply
    gpio_config(&(gpio_config_t){.pin_bit_mask = 1ULL << PIN_SDA | 1ULL << PIN_SCL, .mode = GPIO_MODE_INPUT});
    gpio_set_level(PIN_SENSOR_EN, 0);
    gpio_config(&(gpio_config_t){.pin_bit_mask = 1ULL << PIN_SENSOR_EN, .mode = GPIO_MODE_OUTPUT});
}
esp_err_t scd41_on(uint16_t altitude_m, bool self_calibrate) {
    gpio_set_level(PIN_SENSOR_EN, 1);
    vTaskDelay(pdMS_TO_TICKS(100));
    const i2c_master_bus_config_t b = {.i2c_port = I2C_NUM_0, .sda_io_num = PIN_SDA, .scl_io_num = PIN_SCL, .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7};
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&b, &bus), TAG, "bus");
    const i2c_device_config_t d = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x62, .scl_speed_hz = 100000};
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &d, &dev), TAG, "device");
    uint8_t s[9];
    ESP_RETURN_ON_ERROR(read_words(0x3682, s, sizeof s), TAG, "no answer");                      // get_serial_number
    ESP_LOGI(TAG, "serial number %02x%02x%02x%02x%02x%02x", s[0], s[1], s[3], s[4], s[6], s[7]);
    ESP_RETURN_ON_ERROR(write_word(0x241d, 0), TAG, "offset");                                  // set_temperature_offset: none, main.c takes the warmth off
    ESP_RETURN_ON_ERROR(write_word(0x2427, altitude_m > 3000 ? 3000 : altitude_m), TAG, "altitude");
    ESP_RETURN_ON_ERROR(write_word(0x243a, FRESH_AIR_PPM), TAG, "target");                       // set_automatic_self_calibration_target, p.14; 400 without it
    ESP_RETURN_ON_ERROR(write_word(0x2445, ASC_PERIOD_H), TAG, "first period");                  // set_automatic_self_calibration_initial_period, p.21: 44 h without it
    return write_word(0x2416, self_calibrate);                                                   // set_automatic_self_calibration_enabled, p.13
}
esp_err_t scd41_start(void) { return command(0x21b1); }
esp_err_t scd41_stop(void) { return command(0x3f86); }
esp_err_t scd41_recalibrate(int *ppm) {                                                          // perform_forced_recalibration, p.13
    uint8_t a[3];
    ESP_RETURN_ON_ERROR(write_word(0x362f, FRESH_AIR_PPM), TAG, "recalibration");
    vTaskDelay(pdMS_TO_TICKS(400));
    ESP_RETURN_ON_ERROR(i2c_master_receive(dev, a, sizeof a, 50), TAG, "recalibration");
    if (scd_crc(a) != a[2] || (a[0] == 0xFF && a[1] == 0xFF)) return ESP_FAIL;
    *ppm = (a[0] << 8 | a[1]) - 0x8000;
    return ESP_OK;
}
bool scd41_read(reading_t *out) {
    uint8_t s[3], m[9];
    if (read_words(0xe4b8, s, sizeof s) != ESP_OK || scd_crc(s) != s[2] || !((s[0] << 8 | s[1]) & 0x07FF)) return false;   // get_data_ready_status
    return read_words(0xec05, m, sizeof m) == ESP_OK && scd_parse(m, out);
}
