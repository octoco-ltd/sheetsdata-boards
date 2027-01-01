#include "fern.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

enum { SENSE = 1, SCL = 6, SDA = 7, TIMEOUT = 20 };
static const adc_channel_t SOIL = ADC_CHANNEL_0, BAT = ADC_CHANNEL_3;
static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t calibration[4];
static esp_timer_handle_t cutoff;
static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t als, sht;
static bool recovered;
static int64_t last_off;

static void probe_off(void *arg)
{
    (void)arg;
    gpio_set_level(SENSE, 0);
}

static bool adc_input(adc_channel_t pin, adc_atten_t atten)
{
    adc_oneshot_chan_cfg_t channel = {.atten = atten, .bitwidth = ADC_BITWIDTH_12};
    adc_cali_curve_fitting_config_t curve = {
        .unit_id = ADC_UNIT_1, .atten = atten, .bitwidth = ADC_BITWIDTH_12
    };
    return !adc_oneshot_config_channel(adc, pin, &channel) &&
           !adc_cali_create_scheme_curve_fitting(&curve, &calibration[pin]);
}

// ESP32-C3 datasheet v2.5, p. 57: within 10 mV up to 1300 mV at 6 dB, 35 mV up to 2500 mV at 12 dB.
static bool adc_ready(void)
{
    if (adc) return calibration[SOIL] && calibration[BAT];
    adc_oneshot_unit_init_cfg_t unit = {.unit_id = ADC_UNIT_1};
    return !adc_oneshot_new_unit(&unit, &adc) &&
           adc_input(SOIL, ADC_ATTEN_DB_12) && adc_input(BAT, ADC_ATTEN_DB_6);
}

static void wait_until(int64_t us)
{
    while (us - esp_timer_get_time() > 1500) delay_ms(1);
    int64_t left = us - esp_timer_get_time();
    if (left > 0) esp_rom_delay_us(left);
}

static int median(adc_channel_t channel, int spacing_us)
{
    int v[15], raw, mv;
    if (adc_oneshot_read(adc, channel, &raw)) return -1;
    int64_t start = esp_timer_get_time();
    for (int i = 0; i < 15; ++i) {
        wait_until(start + i*spacing_us);
        if (adc_oneshot_read(adc, channel, &raw) || raw >= 4095 || raw < 0) return -1;
        int j = i;
        while (j && raw < v[j-1]) {
            v[j] = v[j-1];
            --j;
        }
        v[j] = raw;
    }
    return adc_cali_raw_to_voltage(calibration[channel], v[7], &mv) || mv > 2500 ? -1 : mv;
}

static int battery_once(void)
{
    if (!adc_ready()) return -1;
    int mv = median(BAT, 1000);
    return mv < 0 ? -1 : corrected_mv(mv);
}

int read_battery(void)
{
    return checked_battery(battery_once);
}

Probe read_probe(bool resistive, int *mv)
{
    *mv = -1;
    esp_timer_create_args_t timer = {.callback = probe_off, .name = "probe"};
    if (!adc_ready() || (!cutoff && esp_timer_create(&timer, &cutoff))) return FAILED;
    if (last_off) wait_until(last_off + 500000);
    if (esp_timer_start_once(cutoff, 250000)) return FAILED;
    gpio_set_level(SENSE, 1);
    int64_t start = esp_timer_get_time();
    wait_until(start + (resistive ? 26000 : 150000));
    int a = median(SOIL, resistive ? 180 : 1000);
    int b = a;
    if (a >= 0 && resistive) wait_until(start + 30000);
    if (a >= 0 && !resistive) {
        wait_until(start + 170000);
        b = median(SOIL, 1000);
    }
    probe_off(NULL);
    last_off = esp_timer_get_time();
    esp_timer_stop(cutoff);
    if (a < 0 || b < 0 || last_off - start >= (resistive ? 31000 : 249000)) return FAILED;
    *mv = b;
    if (abs(a-b) > 30) return UNSTABLE;
    return !resistive && a < 10 && b < 10 ? ZERO : GOOD;
}

static void device(unsigned addr, i2c_master_dev_handle_t *handle)
{
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr, .scl_speed_hz = 100000
    };
    if (i2c_master_bus_add_device(bus, &cfg, handle)) *handle = NULL;
}

static void open_bus(void)
{
    i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0, .scl_io_num = SCL, .sda_io_num = SDA,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7
    };
    recovered = false;
    if (i2c_new_master_bus(&cfg, &bus)) return;
    device(0x10, &als);
    device(0x44, &sht);
}

static void recover(void)
{
    if (bus && !recovered) {
        recovered = true;
        i2c_master_bus_reset(bus);
    }
}

// Vishay 84286, pp. 4, 6–8, low byte first and registers 00h, 03h, 04h.
static bool write_word(uint8_t reg, uint16_t word)
{
    uint8_t data[] = {reg, word & 255, word >> 8};
    return als && !i2c_master_transmit(als, data, sizeof data, TIMEOUT);
}

static void sensors_off(void)
{
    probe_off(NULL);
    if (!bus) return;
    if (als) {
        if (!write_word(0, 1)) {
            recover();
            if (!write_word(0, 1)) puts("Fern: light shutdown not acknowledged");
        }
        i2c_master_bus_rm_device(als);
        als = NULL;
    }
    if (sht) {
        i2c_master_bus_rm_device(sht);
        sht = NULL;
    }
    i2c_del_master_bus(bus);
    bus = NULL;
    gpio_config_t release = {.pin_bit_mask = BIT(SCL) | BIT(SDA), .mode = GPIO_MODE_INPUT};
    gpio_config(&release);
}

static bool read_air(Sample *s)
{
    uint8_t cmd = 0xfd, data[6];
    if (!sht || i2c_master_transmit(sht, &cmd, 1, TIMEOUT)) return false;
    // SHT4x p. 10, high repeatability maximum 8.3 ms.
    wait_until(esp_timer_get_time() + 10000);
    return !i2c_master_receive(sht, data, sizeof data, TIMEOUT) &&
           air_decode(data, &s->temp, &s->rh);
}

static bool start_light(int range)
{
    static const uint16_t gain[] = {0x1000, 0x1800, 0};
    return write_word(0, gain[range] | 1) && write_word(3, 0) && write_word(0, gain[range]);
}

static void light(Sample *s, bool started, int64_t start)
{
    int range = 0;
    for (int step = 0; step < 4; ++step) {
        uint8_t reg = 4, data[2];
        bool ok = false;
        for (int attempt = 0; attempt < 2 && !ok; ++attempt) {
            if (attempt) recover();
            if (attempt || step) {
                started = start_light(range);
                start = esp_timer_get_time();
            }
            if (!started) continue;
            // Vishay 84323 pp. 3, 5, 2.5 ms wake plus two 100 ms integrations.
            wait_until(start + 220000);
            ok = !i2c_master_transmit_receive(als, &reg, 1, data, 2, TIMEOUT);
        }
        if (!ok) return;
        uint16_t raw = data[0] | data[1] << 8;
        int next = next_range(range, raw);
        if (next < 0 || (step && !range)) {
            s->raw = raw;
            s->range = range;
            s->light = lux(raw, range, 1);
            return;
        }
        range = next;
    }
}

void measure(Sample *s, const Settings *cfg, bool power_ok)
{
    s->temp = s->rh = s->light = s->pct = NAN;
    s->raw = s->soil = -1;
    s->probe = FAILED;
    s->uncalibrated = !calibrated(cfg);
    open_bus();
    bool started = start_light(0);
    int64_t start = esp_timer_get_time();
    if (!s->air_inhibit && !read_air(s)) {
        recover();
        if (!read_air(s)) puts("Fern: air unavailable");
    }
    if (power_ok) {
        s->probe = read_probe(cfg->resistive, &s->soil);
        if (s->probe == GOOD) s->pct = moisture(cfg, s->soil, s->bat);
    }
    light(s, started, start);
    if (s->raw < 0) puts("Fern: light unavailable");
    sensors_off();
}
