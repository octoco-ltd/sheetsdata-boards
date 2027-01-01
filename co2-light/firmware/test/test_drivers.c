// main/scd41.c, main/lights.c and main/port.c against made-up parts that keep to the rules of their datasheets. Runs on any computer: test/run.sh
// The numbers here are typed in from the datasheets and the net list a second time, not taken from main/: a slip there must show.
// It can't show what a real bus, a real converter or a real light does.
#include <stdio.h>
#include <string.h>
#include "esp_timer.h"
#define TAG tag_sensor
#include "../main/scd41.c"
#undef TAG
#include "../main/lights.c"
#define TAG tag_port
#include "../main/port.c"
#undef TAG

int loud; static int done, failed;
#define CHECK(x) do { done++; if (!(x)) { failed++; printf("FAIL test_drivers line %d: %s\n", __LINE__, #x); } } while (0)

static uint64_t now_us = 1000000;
int64_t esp_timer_get_time(void) { return (int64_t)now_us; }
void vTaskDelay(uint32_t t) { now_us += t ? t * 1000ull - 999 : 0; }       // the shortest that so many ticks can be

// ---- pins
static int level[32], mode[32], up[32]; static bool rev_open; static uint64_t supply_since;
static struct { bool on, measuring, offset_0; uint64_t busy, began, read_at; uint16_t altitude, target, first_h, asc; uint8_t out[9]; size_t n; int recals, told, unwanted; bool absent, bad_crc; int status, answer; uint8_t data[9]; } s;
static void sensor_power(bool on) {
    if (on && !s.on) { s.on = true; supply_since = now_us; s.busy = now_us + 30000; s.measuring = false; s.offset_0 = false; s.altitude = 0; s.target = 400; s.first_h = 44; s.asc = 1; s.n = 0; }      // p.6, and what it starts with: p.11, 14, 21
    if (!on) s.on = s.measuring = false;
}
static void pins(void) { sensor_power(mode[0] == GPIO_MODE_OUTPUT && level[0]); }
esp_err_t gpio_set_level(int pin, uint32_t l) { level[pin] = (int)l; pins(); return ESP_OK; }
int gpio_get_level(int pin) { CHECK(pin == 23); return rev_open ? up[pin] : 0; }
esp_err_t gpio_config(const gpio_config_t *c) {
    for (int i = 0; i < 32; i++) if (c->pin_bit_mask >> i & 1) { mode[i] = c->mode; up[i] = c->pull_up_en; CHECK(!c->pull_down_en && i != 12 && i != 13 && (i != 23 || c->mode == GPIO_MODE_INPUT)); }       // 12 and 13 are USB
    pins(); return ESP_OK;
}

// ---- the sensor, after SCD4x v1.7
static struct fake_bus { bool open; } bus_; static struct fake_dev { bool open; } dev_;
static uint8_t crc(uint8_t a, uint8_t b) { uint8_t c = 0xFF; const uint8_t v[2] = {a, b}; for (int i = 0; i < 2; i++) { c ^= v[i]; for (int k = 0; k < 8; k++) c = (uint8_t)(c & 0x80 ? c << 1 ^ 0x31 : c << 1); } return c; }
static void word(size_t i, int w) { s.out[3 * i] = (uint8_t)(w >> 8); s.out[3 * i + 1] = (uint8_t)w; s.out[3 * i + 2] = crc((uint8_t)(w >> 8), (uint8_t)w); s.n = 3 * i + 3; }
esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t *c, i2c_master_bus_handle_t *b) { CHECK(!bus_.open && s.on && c->sda_io_num == 6 && c->scl_io_num == 7 && !c->flags.enable_internal_pullup); bus_.open = true; *b = &bus_; return ESP_OK; }
esp_err_t i2c_del_master_bus(i2c_master_bus_handle_t b) { CHECK(b->open && !dev_.open); b->open = false; return ESP_OK; }
esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t b, const i2c_device_config_t *c, i2c_master_dev_handle_t *d) { CHECK(b->open && !dev_.open && c->device_address == 0x62 && c->scl_speed_hz <= 400000); dev_.open = true; *d = &dev_; return ESP_OK; }
esp_err_t i2c_master_bus_rm_device(i2c_master_dev_handle_t d) { CHECK(d->open); d->open = false; return ESP_OK; }
esp_err_t i2c_master_transmit(i2c_master_dev_handle_t d, const uint8_t *b, size_t n, int ms) {
    CHECK(d && d->open && ms > 0 && ms <= 100); if (!s.on || s.absent) return ESP_FAIL;
    CHECK(now_us >= s.busy); if (now_us < s.busy) return ESP_FAIL;
    CHECK(n == 2 || n == 5); if (n == 5) { CHECK(b[4] == crc(b[2], b[3])); if (b[4] != crc(b[2], b[3])) return ESP_OK; }
    const int c = b[0] << 8 | b[1], w = n == 5 ? b[2] << 8 | b[3] : -1; int takes = 1; s.n = 0;
    if (c == 0xe4b8 && n == 2) word(0, s.status >= 0 ? s.status : s.measuring && now_us - s.began >= 5000000 && now_us - s.read_at >= 5000000 ? 0x8006 : 0x8000);
    else if (c == 0xec05 && n == 2) { memcpy(s.out, s.data, 9); s.n = 9; s.read_at = now_us; }
    else if (c == 0x3f86 && n == 2) { CHECK(s.measuring); s.measuring = false; takes = 500; }
    else {
        CHECK(!s.measuring);                                             // p.8: everything else only while it is idle
        if (s.measuring) return ESP_FAIL;
        if (c == 0x3682 && n == 2) { word(0, 0xf896); word(1, 0x9f07); word(2, 0x3bbe); }
        else if (c == 0x21b1 && n == 2) { s.measuring = true; s.began = s.read_at = now_us; takes = 0; }
        else if (c == 0x241d && n == 5) s.offset_0 = !w;
        else if (c == 0x2427 && n == 5) { CHECK(w <= 3000); s.altitude = (uint16_t)w; }
        else if (c == 0x243a && n == 5) s.target = (uint16_t)w;
        else if (c == 0x2445 && n == 5) { CHECK(w % 4 == 0); s.first_h = (uint16_t)w; }
        else if (c == 0x2416 && n == 5) { CHECK(w <= 1); s.asc = (uint16_t)w; }
        else if (c == 0x362f && n == 5) { s.recals++; s.told = w; word(0, s.answer); takes = 400; }
        else { CHECK(!"a command that the datasheet doesn't have"); s.unwanted++; }
    }
    s.busy = now_us + (uint64_t)takes * 1000; return ESP_OK;
}
esp_err_t i2c_master_receive(i2c_master_dev_handle_t d, uint8_t *b, size_t n, int ms) {
    CHECK(d && d->open && ms > 0); if (!s.on || s.absent) return ESP_FAIL;
    CHECK(now_us >= s.busy && n == s.n); if (now_us < s.busy) return ESP_FAIL;
    memcpy(b, s.out, n); if (s.bad_crc) b[2] ^= 1;
    s.n = 0; return ESP_OK;
}
static bool is_off(void) { return !s.on && !bus_.open && !dev_.open && mode[6] == GPIO_MODE_INPUT && mode[7] == GPIO_MODE_INPUT && !up[6] && !up[7]; }
static void sensor(void) {
    reading_t r = {0}; int by = 99; s.status = -1; static const uint8_t data[9] = {0x01, 0xF4, 0x33, 0x66, 0x67, 0xA2, 0x5E, 0xB9, 0x3C}; memcpy(s.data, data, 9);       // the datasheet's example, p.9
    up[6] = up[7] = 1; scd41_off(); CHECK(is_off());
    CHECK(scd41_on(1400, true) == ESP_OK); CHECK(s.on && s.offset_0 && s.altitude == 1400 && s.target == 430 && s.first_h == 156 && s.asc == 1);
    CHECK(scd41_start() == ESP_OK && s.measuring); CHECK(!scd41_read(&r)); now_us += 4900000; CHECK(!scd41_read(&r)); now_us += 200000;
    CHECK(scd41_read(&r) && r.ppm == 500); CHECK(!scd41_read(&r));                                          // once for every reading
    now_us += 5000000; s.bad_crc = true; CHECK(!scd41_read(&r)); s.bad_crc = false; CHECK(scd41_read(&r)); // a checksum of the status
    for (int i = 0; i < 9; i++) { now_us += 5000000; s.data[i] ^= 4; r.ppm = -1; CHECK(!scd41_read(&r) && r.ppm == -1); s.data[i] ^= 4; }
    s.status = 0xF800; CHECK(!scd41_read(&r)); s.status = 0x0001; CHECK(scd41_read(&r)); s.status = -1;     // only the lower 11 bits count, p.16
    now_us += 180000000; CHECK(scd41_stop() == ESP_OK && !s.measuring); vTaskDelay(SENSOR_STOP_MS + 10);
    s.answer = 0x7fce; CHECK(scd41_recalibrate(&by) == ESP_OK && s.recals == 1 && s.told == 430 && by == -50);      // p.13
    CHECK(scd41_start() == ESP_OK); scd41_stop(); vTaskDelay(SENSOR_STOP_MS + 10); s.answer = 0xffff; CHECK(scd41_recalibrate(&by) != ESP_OK); s.answer = 0x7fce; s.bad_crc = true; CHECK(scd41_recalibrate(&by) != ESP_OK); s.bad_crc = false;
    scd41_off(); CHECK(is_off()); CHECK(scd41_start() != ESP_OK && scd41_stop() != ESP_OK && !scd41_read(&r));      // without supply nobody is asked
    now_us += 1000000; CHECK(scd41_on(9999, false) == ESP_OK && s.altitude == 3000 && s.asc == 0); scd41_start(); s.absent = true; now_us += 6000000; CHECK(!scd41_read(&r)); CHECK(scd41_stop() != ESP_OK);
    scd41_off(); CHECK(is_off()); CHECK(scd41_on(0, true) != ESP_OK); scd41_off(); CHECK(is_off()); s.absent = false; now_us += 1000000; CHECK(scd41_on(0, true) == ESP_OK && !s.altitude); scd41_off();
}

// ---- the lights, after SK6805-EC20 p.7 and p.9
static struct fake_line { bool open, enabled; double tick_us; } line_; static struct fake_bits { rmt_bytes_encoder_config_t c; } bits_; static uint8_t seen[LIGHTS * 3]; static int messages;
esp_err_t rmt_new_tx_channel(const rmt_tx_channel_config_t *c, rmt_channel_handle_t *l) { CHECK(c->gpio_num == 2 && c->mem_block_symbols >= 48 && c->mem_block_symbols % 2 == 0); line_.open = true; line_.tick_us = 1e6 / c->resolution_hz; *l = &line_; return ESP_OK; }
esp_err_t rmt_new_bytes_encoder(const rmt_bytes_encoder_config_t *c, rmt_encoder_handle_t *e) { bits_.c = *c; *e = &bits_; return ESP_OK; }
esp_err_t rmt_enable(rmt_channel_handle_t l) { l->enabled = true; return ESP_OK; }
esp_err_t rmt_transmit(rmt_channel_handle_t l, rmt_encoder_handle_t e, const void *b, size_t n, const rmt_transmit_config_t *c) {
    CHECK(l->enabled && n == sizeof seen && !c->loop_count && !c->flags.eot_level && level[3]); messages++;
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 8; k++) {                                            // what the lights make of it
        const int bit = ((const uint8_t *)b)[i] >> (e->c.flags.msb_first ? 7 - k : k) & 1; const rmt_symbol_word_t w = bit ? e->c.bit1 : e->c.bit0;
        const double high = w.duration0 * l->tick_us, low = w.duration1 * l->tick_us; CHECK(w.level0 && !w.level1 && high + low >= .9 && high + low <= 20);
        CHECK(high < .5 ? high > .2 && high < .4 && low >= .7 : high >= .7 && low >= .2); seen[i] = (uint8_t)(seen[i] << 1 | (high >= .7));
    }
    now_us += n * 8 * 12 / 10; return ESP_OK;
}
esp_err_t rmt_tx_wait_all_done(rmt_channel_handle_t l, int ms) { CHECK(l->enabled && ms > 0 && ms < 1000); return ESP_OK; }
static void lights(void) {
    rgb_t l[LIGHTS] = {0}; l[0] = (rgb_t){0x12, 0x34, 0x56}; l[20] = (rgb_t){0xFF, 1, 0x80};
    level[3] = 1; CHECK(lights_init() == ESP_OK); CHECK(!level[3] && mode[3] == GPIO_MODE_OUTPUT && !lights_on()); lights_show(l); CHECK(!messages);
    const uint64_t before = now_us; lights_power(true); CHECK(level[3] && lights_on() && lights_on_since() == before / 1000); CHECK(now_us - before >= 11000);      // C44 needs 5.4 ms, U5 may complain for 11
    lights_show(l); CHECK(messages == 1 && seen[0] == 0x34 && seen[1] == 0x12 && seen[2] == 0x56 && !seen[3] && seen[60] == 1 && seen[61] == 0xFF && seen[62] == 0x80);
    lights_power(true); CHECK(lights_on_since() == before / 1000); lights_power(false); CHECK(!level[3] && !lights_on()); lights_show(l); CHECK(messages == 1);
}

// ---- what the port offers: IO4 and IO5, and IO23 that tells the revision
static struct fake_adc { int units; } adc_; static struct fake_scale { adc_atten_t a; adc_channel_t ch; } scale_[8]; static int set[8], volts[8], broken, no_scale = -1;
esp_err_t adc_oneshot_new_unit(const adc_oneshot_unit_init_cfg_t *c, adc_oneshot_unit_handle_t *u) { (void)c; adc_.units++; *u = &adc_; return ESP_OK; }
esp_err_t adc_oneshot_config_channel(adc_oneshot_unit_handle_t u, adc_channel_t ch, const adc_oneshot_chan_cfg_t *c) { CHECK(u == &adc_ && (ch == 4 || ch == 5)); set[ch] = (int)c->atten + 1; return ESP_OK; }
esp_err_t adc_cali_create_scheme_curve_fitting(const adc_cali_curve_fitting_config_t *c, adc_cali_handle_t *k) { if ((int)c->chan == no_scale) return ESP_FAIL; scale_[c->chan] = (struct fake_scale){c->atten, c->chan}; *k = &scale_[c->chan]; return ESP_OK; }
esp_err_t adc_oneshot_get_calibrated_result(adc_oneshot_unit_handle_t u, adc_cali_handle_t k, adc_channel_t ch, int *mv) {
    static const int most[] = {1000, 1300, 1900, 3300}; CHECK(u == &adc_ && k && k->ch == ch && set[ch] == (int)k->a + 1);
    if (broken) return ESP_FAIL;
    *mv = volts[ch] < most[k->a] ? volts[ch] : most[k->a]; return ESP_OK;
}
static void port(void) {
    rev_open = true; port_init(); CHECK(!adc_.units && port_millivolts() == -1 && !up[23]);                 // 0.6: nothing to measure
    rev_open = false; port_init(); CHECK(adc_.units == 1 && !up[23]);
    volts[4] = 930; CHECK(port_millivolts() == 930); volts[4] = 0; volts[5] = 410; CHECK(port_millivolts() == 410); volts[5] = 1680; CHECK(port_millivolts() == 1300);      // the plug either way round
    CHECK(set[4] == ADC_ATTEN_DB_2_5 + 1 && set[5] == ADC_ATTEN_DB_2_5 + 1);                                 // 12 mV off at most; the next one 23, too much for 660 mV
    broken = 1; CHECK(port_millivolts() == -1); broken = 0; no_scale = 4; volts[4] = 1000; volts[5] = 600; port_init(); CHECK(port_millivolts() == 600);
}
static void others(void) { CHECK(PIN_LIMIT_N == 1 && PIN_LID == 14); }                                        // used by main.c only; the rest is checked where it is used

int main(void) { sensor(); lights(); port(); others(); printf("%d checks, %d failed\n", done, failed); return failed != 0; }
