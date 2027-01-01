// The whole program of main/main.c in a small made-up world: port, lid, sensor, radio. Runs on any computer: test/run.sh
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../main/main.c"

int loud, loader_flag; static int done, failed; static const char *story;
#define CHECK(x) do { done++; if (!(x)) { failed++; printf("FAIL %s, line %d at %u ms: %s\n", story, __LINE__, now_ms, #x); } } while (0)

// ---- the world
static jmp_buf out; static uint32_t now_ms, end_ms; static uint8_t kept_starts, kept_bright; static settings_t kept; static bool kept_any; static esp_reset_reason_t why;
static struct { bool supply, measuring, dead, silent, deaf_to_stop, deaf_to_start; uint32_t silent_from; uint32_t since, off_since, stopped, last; int ppm, readings, ons, starts; uint16_t altitude; } sensor;
static struct { bool on; uint32_t on_since; rgb_t l[LIGHTS]; int shows; } light;
static struct { radio_mode_t mode; bool ready, sending; uint32_t until; int sent; } radio;
static struct { uint32_t frames_from, frames_to, frames_again, lid_from, lid_to, limit_from, limit_to; bool radio_asks; uint32_t last_ask; int slept; uint32_t restarted; } plan;
static bool frames(void) { return (now_ms >= plan.frames_from && now_ms < plan.frames_to) || now_ms >= plan.frames_again; }

static void world(uint32_t ms_) {
    for (uint32_t i = 0; i < ms_; i++) {
        now_ms++;
        if (now_ms >= end_ms) longjmp(out, 1);
        if (plan.radio_asks && radio.mode == RADIO_STATION && !radio.sending && now_ms - plan.last_ask > 700) { plan.last_ask = now_ms; if (!radio_users && rand() % 3 == 0) radio_users = 1; }
        if (radio_users && may_send && !radio.sending) { radio.sending = true; radio.until = now_ms + 50 + (uint32_t)(rand() % 900); radio.sent++; }
        if (radio.sending) {
            CHECK(!(sensor.supply && sensor.measuring)); CHECK(!sensor.supply || now_ms - sensor.stopped >= 500 || !sensor.starts);     // the rule that all this is for
            if (now_ms >= radio.until) { radio.sending = false; radio_users = 0; }
        }
    }
}
void vTaskDelay(uint32_t t) { world(t); }
int64_t esp_timer_get_time(void) { return (int64_t)now_ms * 1000; }
int gpio_get_level(int pin) { return pin == PIN_LID ? !(now_ms >= plan.lid_from && now_ms < plan.lid_to) : pin == PIN_LIMIT_N ? !(now_ms >= plan.limit_from && now_ms < plan.limit_to) : 1; }
bool usb_serial_jtag_is_connected(void) { return frames(); }
void esp_sleep_enable_timer_wakeup(uint64_t us) { CHECK(us == 1000000); }
int esp_light_sleep_start(void) { CHECK(!light.on && !sensor.supply && radio.mode == RADIO_OFF && !radio.sending); CHECK(now_ms > 5000); plan.slept++; world(1000); return 0; }
esp_reset_reason_t esp_reset_reason(void) { return why; }
void esp_restart(void) { plan.restarted = now_ms; longjmp(out, 2); }
esp_err_t nvs_open(const char *n, int m, nvs_handle_t *h) { (void)n; (void)m; *h = 1; return ESP_OK; }
esp_err_t nvs_get_u8(nvs_handle_t h, const char *k, uint8_t *v) { (void)h; *v = !strcmp(k, "starts") ? kept_starts : kept_bright; return ESP_OK; }
esp_err_t nvs_set_u8(nvs_handle_t h, const char *k, uint8_t v) { (void)h; if (!strcmp(k, "starts")) kept_starts = v; else kept_bright = v; return ESP_OK; }
esp_err_t nvs_get_blob(nvs_handle_t h, const char *k, void *v, size_t *n) { (void)h; (void)k; if (!kept_any) return ESP_FAIL; memcpy(v, &kept, *n); return ESP_OK; }
esp_err_t nvs_set_blob(nvs_handle_t h, const char *k, const void *v, size_t n) { (void)h; (void)k; memcpy(&kept, v, n); kept_any = true; return ESP_OK; }

void scd41_off(void) { if (sensor.supply) sensor.off_since = now_ms; sensor.supply = sensor.measuring = false; sensor.starts = 0; }
esp_err_t scd41_on(uint16_t alt, float o) { (void)o; CHECK(!sensor.supply); if (sensor.ons) CHECK(now_ms - sensor.off_since >= 1000); sensor.supply = true; sensor.ons++; sensor.altitude = alt; world(110); return sensor.dead ? ESP_FAIL : ESP_OK; }
esp_err_t scd41_start(void) { CHECK(sensor.supply && !sensor.measuring); if (sensor.deaf_to_start) return ESP_FAIL; sensor.measuring = true; sensor.starts++; sensor.since = now_ms; return ESP_OK; }
esp_err_t scd41_stop(void) { if (sensor.deaf_to_stop) return ESP_FAIL; sensor.measuring = false; sensor.stopped = now_ms; return ESP_OK; }
bool scd41_read(reading_t *r) {
    if (!sensor.measuring || sensor.silent || (sensor.silent_from && now_ms >= sensor.silent_from) || now_ms - sensor.since < 5000) return false;
    sensor.since = now_ms; sensor.readings++; *r = (reading_t){sensor.ppm, 22.0f, 45.0f}; return true;
}
esp_err_t lights_init(void) { light.on = false; return ESP_OK; }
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
    kept_starts = kept_bright = 0; kept_any = false; settings = (settings_t){.offset = 4.0f}; latest = (reading_t){0}; value = (value_t){0}; radio_users = 0; may_send = settings_changed = false;
}
static int run_until(uint32_t t) { end_ms = t; const int r = setjmp(out); if (!r) app_main(); return r; }
static bool blinks_first(void) { return saw_on && saw_off && !saw_more; }

int main(int argc, char **argv) {
    (void)argv; loud = argc > 1; srand(1);
    fresh("computer"); run_until(1200); CHECK(!light.on && !sensor.supply && !radio.ready);
    fresh("computer"); run_until(20000); CHECK(light.on && sensor.measuring && lit() == 3 && !radio.ready); CHECK(light.l[0].g && !light.l[0].r); CHECK(kept_starts == 1);
    fresh("computer, bad air"); sensor.ppm = 2300; run_until(70000); CHECK(lit() == 20 && light.l[19].r && !light.l[19].g); CHECK(kept_starts == 0); CHECK(sensor.readings >= 12);
    fresh("charger"); plan.frames_from = 0xFFFFFFFF; run_until(1900); CHECK(!light.on && !sensor.supply); fresh("charger"); plan.frames_from = 0xFFFFFFFF; run_until(9000); CHECK(light.on && sensor.measuring); CHECK(!plan.slept);
    fresh("lid held while plugging in"); plan.lid_from = 0; plan.lid_to = 3000; CHECK(run_until(60000) == 2); CHECK(loader_flag == 1); CHECK(plan.restarted < 3100); CHECK(!light.on && !sensor.supply);
    fresh("lid jammed from the start"); plan.lid_from = 0; plan.lid_to = 0xFFFFFFFF; CHECK(run_until(60400) == 1); CHECK(!loader_flag); CHECK(sensor.readings > 5 && value.state == VALUE_GOOD); { bool off_ = false, on_ = false; for (int k = 0; k < 2; k++) { fresh("lid jammed from the start"); plan.lid_from = 0; plan.lid_to = 0xFFFFFFFF; run_until(60400 + 500u * (uint32_t)k); if (light.l[20].b) on_ = true; else off_ = true; } CHECK(on_ && off_); }
    fresh("lid jams later"); plan.lid_from = 20000; plan.lid_to = 0xFFFFFFFF; sensor.ppm = 900; run_until(28000); CHECK(value.state == VALUE_GOOD); const uint32_t at = value.at; CHECK(at < 21600); fresh("lid jams later"); plan.lid_from = 20000; plan.lid_to = 0xFFFFFFFF; run_until(60000); CHECK(value.at > 50000);
    fresh("three short starts"); kept_starts = 3; kept = (settings_t){.ssid = "home"}; kept_any = true; plan.radio_asks = true; run_until(50000); CHECK(!radio.ready && radio.mode == RADIO_OFF); CHECK(kept_starts == 4); CHECK(light.on && sensor.readings > 5);
    fresh("restarted by a computer"); why = ESP_RST_SW; kept_starts = 1; run_until(5000); CHECK(kept_starts == 1);
    fresh("computer sleeps and wakes"); plan.frames_to = 30000; plan.frames_again = 90000; kept = (settings_t){.ssid = "home"}; kept_any = true; plan.radio_asks = true; run_until(40000); CHECK(!light.on && !sensor.supply && radio.mode == RADIO_OFF); CHECK(plan.slept >= 4);
    fresh("computer sleeps and wakes"); plan.frames_to = 30000; plan.frames_again = 90000; kept = (settings_t){.ssid = "home"}; kept_any = true; plan.radio_asks = true; run_until(130000); CHECK(light.on && sensor.supply && radio.mode == RADIO_STATION); CHECK(value.at > 95000); CHECK(plan.slept < 65);
    fresh("a page every moment, for two hours"); kept = (settings_t){.ssid = "home", .altitude = 1400}; kept_any = true; plan.radio_asks = true; run_until(7200000); CHECK(radio.sent > 300); CHECK(sensor.readings > 300); CHECK(sensor.altitude == 1400); CHECK(sensor.ons == 1); printf("   in two hours: %d answers sent, %d readings\n", radio.sent, sensor.readings);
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
    printf("%d checks, %d failed\n", done, failed); return failed != 0;
}
