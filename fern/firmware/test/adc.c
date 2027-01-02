// Run sensors.c on a model of ADC1: full scale depends on the attenuation of each pin.
#include "fern.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { ADC_CHANNEL_0, ADC_CHANNEL_3 = 3 } adc_channel_t;
typedef enum { ADC_ATTEN_DB_6, ADC_ATTEN_DB_12 } adc_atten_t;
enum { ADC_UNIT_1, ADC_BITWIDTH_12 };
typedef struct { int unit_id; } adc_oneshot_unit_init_cfg_t;
typedef struct { adc_atten_t atten; int bitwidth; } adc_oneshot_chan_cfg_t;
typedef struct { int unit_id; adc_atten_t atten; int bitwidth; } adc_cali_curve_fitting_config_t;
typedef const int *adc_oneshot_unit_handle_t, *adc_cali_handle_t;
static const int full[] = {1530, 2780};  // mV at raw 4095, as the release image converts it
static adc_cali_handle_t scale[4];
static double pin[4];
static int64_t us;
static unsigned highs;
// The probe: silent for its first 145 ms, and a step in its output later on.
static int64_t on_at, off_at, cutoff_at;
static bool sensing, mute;
static int step;
static void sense(bool on);

static int adc_oneshot_new_unit(const adc_oneshot_unit_init_cfg_t *cfg, adc_oneshot_unit_handle_t *out)
{
    (void)cfg;
    *out = full;
    return 0;
}
static int adc_oneshot_config_channel(adc_oneshot_unit_handle_t adc, adc_channel_t ch,
                                      const adc_oneshot_chan_cfg_t *cfg)
{
    (void)adc;
    scale[ch] = &full[cfg->atten];
    return 0;
}
static int adc_cali_create_scheme_curve_fitting(const adc_cali_curve_fitting_config_t *cfg,
                                                adc_cali_handle_t *out)
{
    *out = &full[cfg->atten];
    return 0;
}
static int adc_oneshot_read(adc_oneshot_unit_handle_t adc, adc_channel_t ch, int *raw)
{
    (void)adc;
    double mv = pin[ch];
    if (ch == ADC_CHANNEL_0 && mute) {
        int64_t on = us - on_at;
        assert(sensing);
        mv = on < 145000 ? 0 : on < 167000 ? mv : mv + step;
    }
    double v = mv * 4095 / *scale[ch];
    *raw = v > 4095 ? 4095 : v;
    return 0;
}
static int adc_cali_raw_to_voltage(adc_cali_handle_t cal, int raw, int *mv)
{
    *mv = (raw * *cal + 2047) / 4095;
    return 0;
}

typedef int esp_timer_handle_t;
typedef struct { void (*callback)(void *); const char *name; } esp_timer_create_args_t;
#define esp_timer_create(cfg, timer) ((void)(cfg), *(timer) = 1, 0)
#define esp_timer_start_once(timer, period) ((void)(timer), cutoff_at = us + (period), 0)
#define esp_timer_stop(timer) ((void)(timer), cutoff_at = 0)
static void esp_rom_delay_us(unsigned n) { us += n; }  // wait_until has a us of its own
#define gpio_set_level(pin, level) ((void)((pin) == SENSE ? sense(level) : (void)0))
static int64_t esp_timer_get_time(void) { return ++us; }
void delay_ms(unsigned ms) { us += 1000*ms; }
static void sense(bool on)
{
    if (on) {
        assert(cutoff_at > us && cutoff_at - us <= 250000);  // armed before the probe
        assert(!off_at || us - off_at >= 500000);
        ++highs;
        on_at = us;
    } else if (sensing) off_at = us;
    sensing = on;
}

// The two I2C sensors, absent at first. bright counts the light at the lowest gain.
#define BIT(n) (1u << (n))
typedef void *i2c_master_bus_handle_t, *i2c_master_dev_handle_t;
typedef struct { int dev_addr_length; unsigned device_address; int scl_speed_hz; } i2c_device_config_t;
typedef struct { int i2c_port, scl_io_num, sda_io_num, clk_source, glitch_ignore_cnt; } i2c_master_bus_config_t;
typedef struct { unsigned pin_bit_mask; int mode; } gpio_config_t;
enum { I2C_ADDR_BIT_LEN_7, I2C_NUM_0, I2C_CLK_SRC_DEFAULT, GPIO_MODE_INPUT };
static bool present, garbled;
static unsigned bright;
static uint16_t light_reg[4];
static int64_t light_at, air_at;
#define i2c_new_master_bus(cfg, bus) ((void)(cfg), *(bus) = present ? scale : NULL, !present)
#define i2c_master_bus_add_device(bus, cfg, dev) (*(dev) = (void *)(uintptr_t)(cfg)->device_address, 0)
#define i2c_master_bus_rm_device(dev) ((void)(dev))
#define i2c_master_bus_reset(bus) ((void)(bus))
#define i2c_del_master_bus(bus) ((void)(bus))
static int i2c_master_transmit(void *dev, const uint8_t *out, size_t n, int limit)
{
    (void)limit;
    if ((uintptr_t)dev == 0x44) {
        assert(n == 1 && *out == 0xfd);
        air_at = us;
        return 0;
    }
    assert((uintptr_t)dev == 0x10 && n == 3 && (*out == 0 || *out == 3));
    light_reg[*out] = out[1] | out[2] << 8;
    light_at = us;
    return 0;
}
static int i2c_master_receive(void *dev, uint8_t *in, size_t n, int limit)
{
    (void)limit;
    assert((uintptr_t)dev == 0x44 && n == 6);
    memcpy(in, (uint8_t[]){0x66,0x66,0x93,0x80,0,0xa2}, 6);
    return us - air_at < 8300 || garbled;
}
static int i2c_master_transmit_receive(void *dev, const uint8_t *out, size_t n, uint8_t *in,
                                       size_t m, int limit)
{
    (void)limit;
    assert((uintptr_t)dev == 0x10 && n == 1 && *out == 4 && m == 2);
    assert(light_reg[0] == 0x1000 || light_reg[0] == 0x1800 || !light_reg[0]);
    unsigned gain = light_reg[0] == 0x1000 ? 1 : light_reg[0] ? 2 : 8;
    unsigned counts = us - light_at < 202500 || light_reg[3] ? 0 : gain * bright;
    if (counts > 65535) counts = 65535;
    in[0] = counts & 255;
    in[1] = counts >> 8;
    return 0;
}
#define gpio_config(cfg) ((void)(cfg))
#include "sensors.c"

// SENSE must be low again however a reading ends.
static Probe probe(bool resistive, double mv, int change)
{
    int got;
    pin[SOIL] = mv;
    step = change;
    Probe result = read_probe(resistive, &got);
    assert(!sensing && off_at - on_at < 250000 && !cutoff_at);
    return result;
}

static void probes(void)
{
    mute = true;
    assert(probe(false, 900, 0) == GOOD && probe(false, 900, 25) == GOOD);
    assert(probe(false, 900, 40) == UNSTABLE && probe(false, 900, -40) == UNSTABLE);
    assert(probe(false, 0, 0) == ZERO && probe(false, 2900, 0) == FAILED);
    mute = false;
    assert(probe(true, 0, 0) == GOOD && probe(true, 2900, 0) == FAILED);
}

static Sample sensors(unsigned light, bool bad_air)
{
    Settings none = {0};
    Sample s = {.bat = 3850};
    bright = light;
    garbled = bad_air;
    measure(&s, &none, false);
    assert(light_reg[0] & 1);  // or it draws 45 uA all night
    return s;
}

static void i2c(void)
{
    present = true;
    Sample s = sensors(50000, false);
    assert(s.raw == 50000 && s.range == 0 && s.temp == 25 && fabs(s.rh - 56.501) < .001);
    s = sensors(40, true);
    assert(s.raw == 320 && s.range == 2 && fabs(s.light - 21.504) < .001 && isnan(s.temp));
    s = sensors(51, false);
    assert(s.raw == 102 && s.range == 1);
    present = false;
}

int main(void)
{
    for (int bat = 2510; bat <= 4390; ++bat) {
        pin[BAT] = bat * 200 / 710.;
        assert(abs(read_battery() - bat) <= 4);
    }
    assert(scale[BAT] == &full[ADC_ATTEN_DB_6]);  // the range with the small error
    // Revision B halves BAT. Every voltage must be refused, saturated or not.
    for (int bat = 2500; bat <= 4400; ++bat) {
        pin[BAT] = bat / 2.;
        assert(read_battery() == -1);
    }
    // The probe keeps the wide range.
    for (int mode = 0; mode < 2; ++mode) {
        for (int want = 10; want <= 2450; want += 61) {
            int mv;
            pin[SOIL] = want;
            assert(read_probe(mode, &mv) == GOOD && abs(mv - want) <= 1);
        }
    }
    assert(highs == 2*41);
    Sample s = {.air_inhibit = true, .bat = 3850};
    Settings cfg = {.dry = {2450,1,true}, .wet = {850,1,true}};
    pin[SOIL] = 1650;
    measure(&s, &cfg, true);
    assert(s.probe == GOOD && fabs(s.pct - 50) < .1);
    measure(&s, &cfg, false);
    assert(s.probe == FAILED && isnan(s.pct) && highs == 2*41 + 1);
    probes();
    i2c();
}
