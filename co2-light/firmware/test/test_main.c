// The whole program of main/main.c in a small made-up world: port, lid, sensor, radio. Runs on any computer: test/run.sh
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../main/main.c"

int loud, loader_flag; static int done, failed; static const char *story;
#define CHECK(x) do { done++; if (!(x)) { failed++; printf("FAIL %s, line %d at %u ms: %s\n", story, __LINE__, now_ms, #x); } } while (0)

// ---- the world
static jmp_buf out; static uint32_t now_ms, end_ms; static uint8_t kept_starts, kept_bright, kept_unaired; static size_t kept_size; static bool flash_full, sensor_off_first; static uint64_t inputs; static settings_t kept; static bool kept_any; static esp_reset_reason_t why;
static struct { bool supply, measuring, dead, silent, deaf_to_stop, deaf_to_start, hangs, no_recal, asc, co2_hangs; int recals, true_ppm_error; uint32_t silent_from; uint32_t since, off_since, stopped, last; uint32_t aired_from, aired_to; int ppm, readings, ons, starts; uint16_t altitude; } sensor;
static struct { bool on; uint32_t on_since; rgb_t l[LIGHTS]; int shows; } light;
static struct { radio_mode_t mode; bool ready, sending; uint32_t until; int sent; } radio;
static struct { uint32_t frames_from, frames_to, frames_again, lid_from, lid_to, limit_from, limit_to; int offer, offer_later; uint32_t offer_at, hang_at, no_wdt_since; bool radio_asks, radio_keeps, set_while_starting; int press_ppm; uint32_t last_ask; uint32_t restarted, skip_at; int skips; } plan;
static bool watched; static uint32_t fed;
#define A_MONTH 0x90000000u     // 28 days, more than half of what the clock can count; the tests skip a third of it at a time
static bool frames(void) { return (now_ms >= plan.frames_from && now_ms < plan.frames_to) || now_ms >= plan.frames_again; }

int port_millivolts(void) { return plan.offer_at && now_ms >= plan.offer_at ? plan.offer_later : plan.offer; }
static void world(uint32_t ms_) {
    for (uint32_t i = 0; i < ms_; i++) {
        now_ms++; if (plan.skips && now_ms == plan.skip_at) { plan.skips--; fed = now_ms += A_MONTH / 3; plan.skip_at = now_ms + 1000; }
        if (now_ms >= end_ms) longjmp(out, 1);
        if (plan.radio_asks && radio.mode == RADIO_STATION && !radio.sending && now_ms - plan.last_ask > 700) { plan.last_ask = now_ms; if (!radio_users && rand() % 3 == 0) radio_users = 1; }
        if (radio_users && may_send && !radio.sending) { radio.sending = true; radio.until = now_ms + 50 + (uint32_t)(rand() % 900); radio.sent++; }
        if (radio.sending) {
            if (port_millivolts() < OFFER_FROM_MV) { CHECK(!(sensor.supply && sensor.measuring)); CHECK(!sensor.supply || now_ms - sensor.stopped >= 500 || !sensor.starts); }     // the rule that all this is for
            if (now_ms >= radio.until && !plan.radio_keeps) { radio.sending = false; radio_users = 0; }
        }
    }
}
void vTaskDelay(uint32_t t) { world(t); }
void port_init(void) {}
esp_err_t esp_task_wdt_add(void *t) { (void)t; watched = true; fed = now_ms; return ESP_OK; }
esp_err_t esp_task_wdt_reset(void) { CHECK(watched); CHECK(now_ms - fed < 5000); fed = now_ms; return ESP_OK; }       // half of its ten seconds at most
int64_t esp_timer_get_time(void) { return (int64_t)now_ms * 1000; }
esp_err_t gpio_config(const gpio_config_t *c) { CHECK(c->mode == GPIO_MODE_INPUT && !c->pull_up_en && !c->pull_down_en); inputs |= c->pin_bit_mask; return ESP_OK; }
int gpio_get_level(int pin) { CHECK(inputs >> pin & 1); return pin == PIN_LID ? !(now_ms >= plan.lid_from && now_ms < plan.lid_to) : pin == PIN_LIMIT_N ? !(now_ms >= plan.limit_from && now_ms < plan.limit_to) : 1; }
bool usb_serial_jtag_is_connected(void) { return frames(); }
esp_reset_reason_t esp_reset_reason(void) { return why; }
void esp_restart(void) { plan.restarted = now_ms; longjmp(out, 2); }
esp_err_t nvs_open(const char *n, int m, nvs_handle_t *h) { (void)n; (void)m; *h = 1; return ESP_OK; }
static int writes;
esp_err_t nvs_get_u8(nvs_handle_t h, const char *k, uint8_t *v) { (void)h; *v = !strcmp(k, "starts") ? kept_starts : !strcmp(k, "unaired") ? kept_unaired : kept_bright; return ESP_OK; }
esp_err_t nvs_set_u8(nvs_handle_t h, const char *k, uint8_t v) { (void)h; if (!strcmp(k, "starts")) kept_starts = v; else if (!strcmp(k, "unaired")) { kept_unaired = v; writes++; } else kept_bright = v; return ESP_OK; }
esp_err_t nvs_get_blob(nvs_handle_t h, const char *k, void *v, size_t *n) { (void)h; (void)k; if (!kept_any) return ESP_FAIL; if (kept_size > *n) return ESP_FAIL; if (kept_size) *n = kept_size; memcpy(v, &kept, *n); return ESP_OK; }
esp_err_t nvs_commit(nvs_handle_t h) { (void)h; return flash_full ? ESP_FAIL : ESP_OK; }
esp_err_t nvs_set_blob(nvs_handle_t h, const char *k, const void *v, size_t n) { (void)h; (void)k; memcpy(&kept, v, n); kept_any = true; return ESP_OK; }

void scd41_off(void) { sensor_off_first = true; if (sensor.supply) sensor.off_since = now_ms; sensor.supply = sensor.measuring = false; sensor.starts = 0; }
esp_err_t scd41_on(uint16_t alt, bool asc) { CHECK(!sensor.supply); if (sensor.ons) CHECK(now_ms - sensor.off_since >= 1000); sensor.supply = true; sensor.ons++; sensor.altitude = alt; sensor.asc = asc; world(110); if (plan.set_while_starting) { plan.set_while_starting = false; const settings_t s = {.altitude = 1234, .offset = 12}; settings_set(&s); } return sensor.dead ? ESP_FAIL : ESP_OK; }
esp_err_t scd41_start(void) { CHECK(!may_send || port_millivolts() >= OFFER_FROM_MV); CHECK(sensor.supply && !sensor.measuring); if (sensor.deaf_to_start) return ESP_FAIL; sensor.measuring = true; sensor.starts++; sensor.since = now_ms; return ESP_OK; }
esp_err_t scd41_stop(void) { world(13); if (sensor.deaf_to_stop) return ESP_FAIL; sensor.measuring = false; sensor.stopped = now_ms; return ESP_OK; }   // the bus and the scheduler take longer than one round of the loop
esp_err_t scd41_recalibrate(int *by) { CHECK(sensor.supply && !sensor.measuring && now_ms - sensor.stopped >= 500); CHECK(sensor.readings >= CAL_READINGS && radio_is_off()); world(400); if (sensor.no_recal) return ESP_FAIL; sensor.recals++; *by = -sensor.true_ppm_error; sensor.true_ppm_error = 0; return ESP_OK; }
bool scd41_read(reading_t *r) {
    if (!sensor.measuring || sensor.silent || (sensor.silent_from && now_ms >= sensor.silent_from) || now_ms - sensor.since < 5000) return false;
    sensor.since = now_ms; sensor.readings++;
    const int air = now_ms >= sensor.aired_from && now_ms < sensor.aired_to ? 430 : sensor.ppm + (sensor.hangs || sensor.co2_hangs ? 0 : sensor.readings / 40 % 2) + (plan.press_ppm && now_ms >= plan.lid_from && now_ms < plan.lid_to + 1400 ? plan.press_ppm : 0);      // real air moves
    *r = (reading_t){air + sensor.true_ppm_error, 34.0f + (sensor.hangs ? 0 : .003f * (float)(sensor.readings % 5)), 25.0f}; return true;
}
esp_err_t lights_init(void) { CHECK(sensor_off_first); light.on = false; return ESP_OK; }
void lights_power(bool on) { if (on == light.on) return; light.on = on; light.on_since = now_ms; if (on) world(20); }
bool lights_on(void) { return light.on; }
uint32_t lights_on_since(void) { return light.on_since; }
static bool saw_on, saw_off, saw_more;             // of the first light and the others, in the last five seconds
static void watch(void) {
    if (now_ms + 5000 < end_ms) { saw_on = saw_off = saw_more = false; return; }
    if (light.l[0].r || light.l[0].g) saw_on = true; else saw_off = true;
    for (int i = 1; i < LIGHTS; i++) if (light.l[i].r || light.l[i].g || light.l[i].b) saw_more = true;
}
void lights_show(const rgb_t l[LIGHTS]) { CHECK(light.on); CHECK(lights_current(l) <= BUDGET_DAY_UA); memcpy(light.l, l, sizeof light.l); light.shows++; watch(); world(1); }
void radio_init(void) { CHECK(!radio.ready); radio.ready = true; }
void radio_want(radio_mode_t m) { CHECK(m == RADIO_OFF || kept_any || settings.ssid[0] || m == RADIO_SETUP); radio.mode = m; }
radio_mode_t radio_wanted(void) { return radio.mode; }
bool radio_is_off(void) { return radio.mode == RADIO_OFF && !radio.sending; }

static int lit(void) { int n = 0; for (int i = 0; i < LIGHTS; i++) n += light.l[i].r || light.l[i].g || light.l[i].b; return n; }
static void fresh(const char *name) {              // a new board, just plugged into a computer
    story = name; now_ms = 0; memset(&sensor, 0, sizeof sensor); memset(&light, 0, sizeof light); memset(&radio, 0, sizeof radio); memset(&plan, 0, sizeof plan);
    sensor.ppm = 600; plan.frames_from = 300; plan.frames_to = plan.frames_again = plan.lid_from = plan.limit_from = 0xFFFFFFFF; loader_flag = 0; why = ESP_RST_POWERON;
    kept_starts = kept_bright = 0; kept_any = false; kept_unaired = 0; writes = 0; watched = false; calibration_asked = false; unaired_h = 0; plan.offer = -1; settings = (settings_t){.altitude = 0, .offset = WARMTH_OFFSET}; kept_size = 0; flash_full = sensor_off_first = false; inputs = 0; latest = (reading_t){0}; value = (value_t){0}; radio_users = 0; may_send = settings_changed = false;
}
static int run_until(uint32_t t) { end_ms = t; const int r = setjmp(out); if (!r) app_main(); return r; }
static bool blinks_first(void) { return saw_on && saw_off && !saw_more; }

int main(int argc, char **argv) {
    (void)argv; loud = argc > 1; srand(1);
    fresh("computer"); run_until(1200); CHECK(!light.on && !sensor.supply && !radio.ready);
    fresh("computer"); run_until(20000); CHECK(light.on && sensor.measuring && lit() == 3 && !radio.ready); CHECK(light.l[0].g && !light.l[0].r); CHECK(kept_starts == 1); CHECK(watched);
    fresh("computer, bad air"); sensor.ppm = 2300; run_until(70000); CHECK(lit() == 20 && light.l[19].r && !light.l[19].g); CHECK(kept_starts == 0); CHECK(sensor.readings >= 12);
    fresh("charger"); plan.frames_from = 0xFFFFFFFF; run_until(1900); CHECK(!light.on && !sensor.supply); fresh("charger"); plan.frames_from = 0xFFFFFFFF; run_until(9000); CHECK(light.on && sensor.measuring);
    fresh("lid held while plugging in"); plan.lid_from = 0; plan.lid_to = 3000; CHECK(run_until(60000) == 2); CHECK(loader_flag == 1); CHECK(plan.restarted < 3100); CHECK(!light.on && !sensor.supply);
    fresh("lid jammed from the start"); plan.lid_from = 0; plan.lid_to = 0xFFFFFFFF; CHECK(run_until(60400) == 1); CHECK(!loader_flag); CHECK(sensor.readings > 5 && value.state == VALUE_GOOD); { bool off_ = false, on_ = false; for (int k = 0; k < 2; k++) { fresh("lid jammed from the start"); plan.lid_from = 0; plan.lid_to = 0xFFFFFFFF; run_until(60400 + 500u * (uint32_t)k); if (light.l[20].b) on_ = true; else off_ = true; } CHECK(on_ && off_); }
    fresh("lid jams later"); plan.lid_from = 20000; plan.lid_to = 0xFFFFFFFF; sensor.ppm = 900; run_until(28000); CHECK(value.state == VALUE_GOOD); const uint32_t at = value.at; CHECK(at < 21600); fresh("lid jams later"); plan.lid_from = 20000; plan.lid_to = 0xFFFFFFFF; run_until(60000); CHECK(value.at > 50000);
    fresh("three short starts"); kept_starts = 3; kept = (settings_t){.ssid = "home"}; kept_any = true; plan.radio_asks = true; run_until(50000); CHECK(!radio.ready && radio.mode == RADIO_OFF); CHECK(kept_starts == 4); { bool on_ = false, off_ = false; for (uint32_t k = 0; k < 4; k++) { fresh("three short starts"); kept_starts = 3; run_until(50000 + 500 * k); if (light.l[10].b == 20) on_ = true; else off_ = true; } CHECK(on_ && off_); } fresh("three short starts"); kept_starts = 3; kept = (settings_t){.ssid = "home"}; kept_any = true; plan.radio_asks = true; run_until(50000); CHECK(light.on && sensor.readings > 5);
    fresh("restarted by a computer"); why = ESP_RST_SW; kept_starts = 1; run_until(5000); CHECK(kept_starts == 1);
    fresh("computer sleeps and wakes"); plan.frames_to = 30000; plan.frames_again = 90000; kept = (settings_t){.ssid = "home"}; kept_any = true; plan.radio_asks = true; run_until(40000); CHECK(!light.on && !sensor.supply && radio.mode == RADIO_OFF && !radio.sending); CHECK(light.on_since > 33000 && light.on_since < 33100);
    fresh("computer sleeps and wakes"); plan.frames_to = 30000; plan.frames_again = 90000; kept = (settings_t){.ssid = "home"}; kept_any = true; plan.radio_asks = true; run_until(130000); CHECK(light.on && sensor.supply && radio.mode == RADIO_STATION); CHECK(value.at > 95000); CHECK(light.on_since >= 90000 && light.on_since < 90200);
    fresh("a page every moment, for two hours"); kept = (settings_t){.ssid = "home", .altitude = 1400}; kept_any = true; plan.radio_asks = true; run_until(7200000); CHECK(radio.sent > 300); CHECK(sensor.readings > 300); CHECK(sensor.altitude == 1400); CHECK(sensor.ons == 1); CHECK(writes <= 2); printf("   in two hours: %d answers sent, %d readings\n", radio.sent, sensor.readings);
    fresh("sensor deaf to stop"); kept = (settings_t){.ssid = "home"}; kept_any = true; plan.radio_asks = true; sensor.deaf_to_stop = true; run_until(300000); CHECK(radio.sent > 5); CHECK(sensor.ons > 3); CHECK(sensor.readings > 5);
    fresh("sensor dead"); sensor.dead = true; run_until(62000); CHECK(sensor.ons >= 5 && sensor.ons <= 7); CHECK(light.on && value.state == VALUE_FAULT); CHECK(blinks_first());
    fresh("sensor falls silent"); sensor.silent = true; run_until(100000); CHECK(sensor.ons >= 4 && sensor.ons <= 6);
    fresh("sensor falls silent later"); sensor.ppm = 1900; sensor.silent_from = 30000; run_until(45000); CHECK(value.state == VALUE_GOOD && lit() == 16);
    fresh("sensor falls silent later"); sensor.ppm = 1900; sensor.silent_from = 30000; run_until(58000); CHECK(value.state == VALUE_FAULT); CHECK(blinks_first()); { status_t s; status_get(&s); CHECK(s.state == VALUE_FAULT); }
    fresh("sensor deaf to start"); sensor.deaf_to_start = true; run_until(40000); CHECK(value.state == VALUE_FAULT && blinks_first()); CHECK(sensor.ons >= 3 && sensor.ons <= 5);
    fresh("held for 15 seconds while plugging in"); plan.lid_from = 0; plan.lid_to = 15000; run_until(40000); CHECK(!radio.ready && radio.mode == RADIO_OFF); CHECK(!loader_flag); CHECK(kept_bright == BRIGHT_DAY && lit() == 3);
    fresh("height above sea level"); run_until(9000); CHECK(sensor.altitude == 0); fresh("height above sea level"); kept = (settings_t){.altitude = 1400}; kept_any = true; run_until(9000); CHECK(sensor.altitude == 1400);
    fresh("night"); plan.lid_from = 20000; plan.lid_to = 20300; kept_bright = BRIGHT_EVENING; run_until(30000); CHECK(kept_bright == BRIGHT_OFF && !light.on && sensor.measuring);
    fresh("evening"); kept_bright = BRIGHT_EVENING; sensor.ppm = 1400; run_until(30000); CHECK(lit() == 11 && lights_current(light.l) <= BUDGET_EVENING_UA);
    fresh("limiter"); sensor.ppm = 2000; plan.limit_from = 20000; plan.limit_to = 20040; run_until(30000); CHECK(lights_current(light.l) <= lights_budget(BRIGHT_DAY, 1) && lit() == 17); fresh("limiter"); sensor.ppm = 2000; plan.limit_from = 20000; plan.limit_to = 20040; run_until(1300000); CHECK(lights_current(light.l) > BUDGET_DAY_UA / 2);
    fresh("limiter in the evening"); kept_bright = BRIGHT_EVENING; sensor.ppm = 2400; plan.limit_from = 20000; plan.limit_to = 20040; run_until(30000); CHECK(lit() == 21 && lights_current(light.l) <= lights_budget(BRIGHT_EVENING, 1));
    fresh("set-up"); plan.lid_from = 20000; plan.lid_to = 24000; run_until(26000); CHECK(radio.ready && radio.mode == RADIO_SETUP); CHECK(lit() == 1 && light.l[now_ms / 250 % LIGHTS].r == 0);
    // what the port offers
    fresh("a port with 1.5 A"); plan.offer = 930; plan.frames_from = 0xFFFFFFFF; run_until(1000); CHECK(light.on && sensor.supply);                 // no waiting
    fresh("a port with 1.5 A, the computer sleeps"); plan.offer = 930; plan.frames_to = 30000; kept = (settings_t){.ssid = "home"}; kept_any = true; plan.radio_asks = true; run_until(600000); CHECK(light.on && radio.mode == RADIO_STATION && radio.sent > 50); CHECK(sensor.starts == 1 && sensor.readings > 115);      // and the radio never stops the sensor
    fresh("the lid while the computer sleeps"); plan.frames_to = 30000; plan.frames_again = 90000; plan.lid_from = 50000; plan.lid_to = 50200; run_until(100000); CHECK(kept_bright == BRIGHT_DAY && light.on && lit() == 3);
    fresh("a computer that sleeps for a month"); plan.frames_to = 30000; plan.skip_at = 40000; plan.skips = 3; plan.frames_again = A_MONTH + 50000; run_until(A_MONTH + 48000); CHECK(!light.on && !sensor.supply); fresh("a computer that sleeps for a month"); plan.frames_to = 30000; plan.skip_at = 40000; plan.skips = 3; plan.frames_again = A_MONTH + 50000; run_until(A_MONTH + 70000); CHECK(light.on && value.state == VALUE_GOOD && lit() == 3 && value.at > A_MONTH + 60000);
    fresh("a port with the USB standard"); plan.offer = 600; plan.frames_to = 30000; run_until(40000); CHECK(!light.on && !sensor.supply && light.on_since > 33000 && light.on_since < 33100);
    fresh("a charger that takes its offer back"); plan.offer = 930; plan.offer_later = 420; plan.offer_at = 60000; plan.frames_from = 0xFFFFFFFF; kept = (settings_t){.ssid = "home"}; kept_any = true; plan.radio_asks = true; run_until(300000); CHECK(light.on && sensor.readings > 30 && value.state == VALUE_GOOD); CHECK(sensor.starts > 2);
    fresh("a computer that sleeps and takes its offer back"); plan.offer = 930; plan.offer_later = 420; plan.offer_at = 60000; plan.frames_to = 30000; run_until(59000); CHECK(light.on && sensor.supply); fresh("a computer that sleeps and takes its offer back"); plan.offer = 930; plan.offer_later = 420; plan.offer_at = 60000; plan.frames_to = 30000; run_until(300000); CHECK(!light.on && !sensor.supply && light.on_since < 64000);
    fresh("a computer that takes its offer back and is awake"); plan.offer = 930; plan.offer_later = 420; plan.offer_at = 60000; run_until(300000); CHECK(light.on && value.state == VALUE_GOOD);
    // a press shakes the sensor: what it reads then doesn't count
    fresh("a press of the lid"); sensor.ppm = 700; plan.press_ppm = 2300; plan.lid_from = 20000; plan.lid_to = 20600; for (uint32_t k = 20000; k < 27000; k += 500) { fresh("a press of the lid"); sensor.ppm = 700; plan.press_ppm = 2300; plan.lid_from = 20000; plan.lid_to = 20600; kept_bright = BRIGHT_OFF; run_until(k); CHECK(latest.ppm >= 700 && latest.ppm <= 701); }
    // new settings that come while the sensor starts are not lost
    fresh("settings while the sensor starts"); plan.set_while_starting = true; run_until(30000); CHECK(sensor.altitude == 1234);
    // a sensor that lies
    fresh("sensor hangs"); sensor.ppm = 700; sensor.hangs = true; run_until(899000); CHECK(value.state == VALUE_GOOD); fresh("sensor hangs"); sensor.ppm = 700; sensor.hangs = true; run_until(1200000); CHECK(value.state == VALUE_FAULT && sensor.ons > 10 && sensor.ons < 25 && blinks_first());
    fresh("only its CO2 hangs"); sensor.ppm = 700; sensor.co2_hangs = true; run_until(3590000); CHECK(value.state == VALUE_GOOD && sensor.ons == 1); fresh("only its CO2 hangs"); sensor.ppm = 700; sensor.co2_hangs = true; run_until(4000000); CHECK(value.state == VALUE_FAULT && blinks_first());
    fresh("reads far too low"); sensor.ppm = 150; kept = (settings_t){.altitude = 0}; kept_any = true; run_until(30000); CHECK(value.state == VALUE_NONE && lit() == 1 && light.l[0].r == light.l[0].g); fresh("reads far too low"); sensor.ppm = 150; run_until(90000); CHECK(value.state == VALUE_LOW); CHECK(!light.l[0].g && !light.l[0].r && lit() <= 1); fresh("reads far too low, and says so in blue"); sensor.ppm = 150; { bool blue = false, other = false; for (uint32_t k = 0; k < 4; k++) { fresh("reads far too low, and says so in blue"); sensor.ppm = 150; run_until(90000 + 750 * k); blue |= light.l[0].b == 60; other |= light.l[0].r || light.l[0].g; } CHECK(blue && !other); }
    { bool off_ = false, on_ = false; for (uint32_t k = 0; k < 4; k++) { fresh("reads far too low"); sensor.ppm = 150; run_until(90000 + 750 * k); if (light.l[0].b) on_ = true; else off_ = true; } CHECK(on_ && off_); }
    // the radio takes the air and never gives it back: no number stays, and after a quarter of an hour the light starts again
    fresh("the radio hangs"); kept = (settings_t){.ssid = "home", .altitude = 10}; kept_any = true; plan.radio_asks = plan.radio_keeps = true; run_until(300000); CHECK(!light.l[0].g == !light.l[0].r && value.state != VALUE_GOOD && lit() == 1);
    fresh("the radio hangs"); kept = (settings_t){.ssid = "home", .altitude = 10}; kept_any = true; plan.radio_asks = plan.radio_keeps = true; CHECK(run_until(1200000) == 2); CHECK(plan.restarted > 900000 && plan.restarted < 960000);
    // a light that is on for two hours a day gets round to asking for a window too
    fresh("two hours a day"); sensor.ppm = 900; kept_unaired = 100; run_until(7300000); CHECK(kept_unaired == 102 && writes == 2);
    // a room that is never aired, and one that is
    fresh("never aired"); sensor.ppm = 900; kept_unaired = 136; run_until(7u * 3600000); CHECK(sensor.asc && sensor.ons == 1 && lit() == 6 && !light.l[0].b == !light.l[1].b); CHECK(kept_unaired >= 140);
    fresh("never aired"); sensor.ppm = 900; kept_unaired = 136; run_until(9u * 3600000); CHECK(!sensor.asc && sensor.ons == 2 && sensor.measuring); { status_t s; status_get(&s); CHECK(s.unaired_h == 144); }
    fresh("never aired"); sensor.ppm = 900; kept_unaired = 136; run_until(33u * 3600000); CHECK(lit() == 6 && light.l[0].b == 60 && !light.l[0].g && light.l[1].g); CHECK(writes >= 31 && writes <= 33);
    fresh("never aired, then a window"); sensor.ppm = 900; kept_unaired = 200; sensor.aired_from = 3600000; sensor.aired_to = 4200000; run_until(7000000); CHECK(sensor.asc && kept_unaired == 0 && light.l[0].g); CHECK(writes == 2);
    // calibration in fresh air
#define CALIBRATE(name) fresh(name); sensor.ppm = 430; sensor.true_ppm_error = 240; kept = (settings_t){.ssid = "home"}; kept_any = true; plan.radio_asks = true; kept_unaired = 200; calibration_asked = true
    CALIBRATE("calibration"); run_until(150000); CHECK(lit() > 5 && lit() < 12 && light.l[0].b && !light.l[0].g && radio.mode == RADIO_OFF); CALIBRATE("calibration"); run_until(340000); CHECK(sensor.recals == 1 && !sensor.true_ppm_error && kept_unaired == 0); CHECK(radio.mode == RADIO_STATION && value.state == VALUE_GOOD && lit() == 1 && light.l[0].g);
    CALIBRATE("calibration in a stale room"); sensor.ppm = 1200; run_until(890000); CHECK(!sensor.recals); CALIBRATE("calibration in a stale room"); sensor.ppm = 1200; run_until(930000); CHECK(!sensor.recals && light.l[0].b && light.l[1].r && radio.mode == RADIO_STATION); CALIBRATE("calibration in a stale room"); sensor.ppm = 1200; kept_unaired = 0; run_until(1000000); CHECK(!light.l[0].b);
    CALIBRATE("calibration in a room that is only so-so"); sensor.ppm = 520; run_until(950000); CHECK(!sensor.recals && light.l[0].b);
    CALIBRATE("calibration refused by the sensor"); sensor.no_recal = true; run_until(400000); CHECK(!sensor.recals && kept_unaired > 0 && sensor.readings > 70 && sensor.ons >= 2 && value.state == VALUE_GOOD);
    CALIBRATE("calibration, deaf to stop"); sensor.deaf_to_stop = true; run_until(400000); CHECK(!sensor.recals && kept_unaired > 0 && value.state == VALUE_GOOD);
    CALIBRATE("a calibration that failed says so"); sensor.ppm = 1200; kept_unaired = 0; run_until(930000); CHECK(!sensor.recals && light.l[0].b && !light.l[0].g && !light.l[0].r && light.l[1].r);
    // what is stored, and what isn't
    fresh("nobody has set the height"); settings.altitude = ALTITUDE_UNKNOWN; run_until(5500); CHECK(lit() == 2 && light.l[20].b == 10); fresh("nobody has set the height"); settings.altitude = ALTITUDE_UNKNOWN; run_until(60000); CHECK(lit() == 4 && light.l[20].b == 10 && light.l[2].g && sensor.altitude == 0);
    fresh("the height is zero"); run_until(60000); CHECK(lit() == 3 && !light.l[20].b); fresh("no height, and all lights on"); settings.altitude = ALTITUDE_UNKNOWN; sensor.ppm = 2420; run_until(60000); CHECK(lit() == 21 && light.l[20].r && !light.l[20].b);
    fresh("height not given yet"); kept = (settings_t){.altitude = ALTITUDE_UNKNOWN, .offset = 3}; kept_any = true; run_until(9000); CHECK(sensor.ons == 1 && sensor.altitude == 0 && settings.offset == 3);
    fresh("settings of another version"); memset(&kept, 'x', sizeof kept); kept_any = true; kept_size = sizeof kept - 4; run_until(9000); CHECK(sensor.ons == 1 && sensor.altitude == 0 && settings.offset == WARMTH_OFFSET && !radio.ready);
    fresh("a brightness that doesn't exist"); kept_bright = 77; run_until(20000); CHECK(light.on && lit() == 3);
    fresh("new settings"); { const settings_t s = {.altitude = 900, .offset = 5}; flash_full = true; CHECK(!settings_set(&s)); CHECK(settings.altitude == 0 && !settings_changed); flash_full = false; CHECK(settings_set(&s) && settings.altitude == 900 && settings_changed); }
    { static const esp_reset_reason_t bad[] = {ESP_RST_POWERON, ESP_RST_PANIC, ESP_RST_INT_WDT, ESP_RST_TASK_WDT, ESP_RST_WDT, ESP_RST_BROWNOUT, ESP_RST_PWR_GLITCH, ESP_RST_CPU_LOCKUP}; for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) { fresh("every kind of crash counts"); why = bad[i]; kept_starts = 1; run_until(5000); CHECK(kept_starts == 2); } }
    // who asks for the air gives it back; how old a number is; the set-up in the dark and on a weak supply
    fresh("the air is not free"); end_ms = 100000; CHECK(!air_take(200) && !radio_users); may_send = true; radio.sending = true; radio.until = 99999; CHECK(air_take(200) && radio_users == 1); air_give(); CHECK(!radio_users);
    fresh("how old the number is"); sensor.silent_from = 30000; run_until(45000); { status_t s; status_get(&s); CHECK(s.state == VALUE_GOOD && s.age_s >= 14 && s.age_s <= 20); }
    fresh("set-up in the dark"); kept_bright = BRIGHT_OFF; plan.lid_from = 20000; plan.lid_to = 24000; run_until(26000); CHECK(radio.mode == RADIO_SETUP && light.on && lit() == 1);
    fresh("set-up on a weak supply"); kept_starts = 3; plan.lid_from = 20000; plan.lid_to = 24000; run_until(26000); CHECK(!radio.ready && radio.mode == RADIO_OFF);
    // the light's own warmth
    fresh("warmth"); run_until(10000); CHECK(latest.celsius > 33.5f); fresh("warmth"); sensor.ppm = 850; run_until(3 * 3600000); CHECK(latest.celsius > 21.5f && latest.celsius < 22.5f && latest.humidity > 48 && latest.humidity < 52 && latest.ppm >= 850 && latest.ppm <= 851);
    fresh("warmth at night"); sensor.ppm = 850; kept_bright = BRIGHT_OFF; run_until(3 * 3600000); CHECK(latest.celsius > 24 && latest.celsius < 25.2f);
    fresh("cold again after a sleep"); sensor.ppm = 850; plan.frames_to = 2 * 3600000; plan.frames_again = 5 * 3600000; run_until(5 * 3600000 + 9000); CHECK(value.state == VALUE_GOOD && latest.celsius > 33);
    printf("%d checks, %d failed\n", done, failed); return failed != 0;
}
