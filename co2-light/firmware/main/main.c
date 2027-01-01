// Air dial: a light that shows how stale the air is. Board revision 0.6.
// The decisions are in logic.c and tested on a computer; this file joins them to the pins.
#include <stdatomic.h>
#include <string.h>
#include "board.h"
#include "driver/gpio.h"
#include "driver/usb_serial_jtag.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lights.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "radio.h"
#include "scd41.h"
#include "soc/lp_aon_reg.h"
#include "soc/soc.h"

static const char *TAG = "dial";
static nvs_handle_t store;
static SemaphoreHandle_t lock;                     // guards the two below
static settings_t settings = {.altitude = ALTITUDE_UNKNOWN, .offset = 4.0f};     // 4 degrees is the sensor's own default
static reading_t latest;
static value_t value;                              // whether it may be shown, and since when
static _Atomic int radio_users;
static _Atomic bool may_send;
static _Atomic bool settings_changed;

static uint32_t ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }
static bool lid_closed(void) { return !gpio_get_level(PIN_LID); }

// ---- what the radio asks for (radio.h)
bool air_take(uint32_t wait_ms) {
    radio_users++;
    for (uint32_t t = ms(); ms() - t < wait_ms; vTaskDelay(pdMS_TO_TICKS(10))) if (may_send) return true;
    radio_users--;
    return false;
}
void air_give(void) { radio_users--; }
void status_get(status_t *out) {
    xSemaphoreTake(lock, portMAX_DELAY); *out = (status_t){.r = latest, .state = value.state, .age_s = (ms() - value.at) / 1000}; xSemaphoreGive(lock);
}
void settings_get(settings_t *out) { xSemaphoreTake(lock, portMAX_DELAY); *out = settings; xSemaphoreGive(lock); }
bool settings_set(const settings_t *in) {
    if (nvs_set_blob(store, "settings", in, sizeof *in) != ESP_OK || nvs_commit(store) != ESP_OK) return false;
    xSemaphoreTake(lock, portMAX_DELAY); settings = *in; xSemaphoreGive(lock);
    settings_changed = true;
    return true;
}

// ---- start
static void to_the_loader(void) {                  // lid held while plugging in: wait for new firmware over USB
    ESP_LOGW(TAG, "waiting for new firmware; unplug and plug in again afterwards");
    REG_SET_BIT(LP_AON_SYS_CFG_REG, LP_AON_FORCE_DOWNLOAD_BOOT);
    esp_restart();
}
static unsigned count_this_start(void) {           // starts that lasted less than a minute, one after the other
    uint8_t n = 0; nvs_get_u8(store, "starts", &n);
    const unsigned before = n;
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON: case ESP_RST_BROWNOUT: case ESP_RST_PANIC: case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: case ESP_RST_PWR_GLITCH:
        if (n < 200) n++;
        nvs_set_u8(store, "starts", n); nvs_commit(store); break;
    default: break;                                // restarted by a computer or by ourselves
    }
    return before;
}

// ---- the computer sleeps: everything off, look for USB frames once a second
static void sleep_until_awake(void) {
    ESP_LOGI(TAG, "the computer sleeps, so do we");
    esp_sleep_enable_timer_wakeup(1000000);
    do { esp_light_sleep_start(); vTaskDelay(pdMS_TO_TICKS(10)); } while (!usb_serial_jtag_is_connected());
}

void app_main(void) {
    // both supplies off first, whatever the chip did before
    scd41_off();
    ESP_ERROR_CHECK(lights_init());
    ESP_ERROR_CHECK(gpio_config(&(gpio_config_t){.pin_bit_mask = 1ULL << PIN_LID | 1ULL << PIN_LIMIT_N, .mode = GPIO_MODE_INPUT}));

    const uint32_t begin = ms();
    while (lid_closed() && ms() - begin < STUCK_AFTER_MS) vTaskDelay(pdMS_TO_TICKS(10));
    const start_t start = start_choice(ms() - begin);
    if (start == START_LOADER) to_the_loader();                          // held for one to ten seconds, then let go

    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) { ESP_ERROR_CHECK(nvs_flash_erase()); e = nvs_flash_init(); }
    ESP_ERROR_CHECK(e);
    ESP_ERROR_CHECK(nvs_open("light", NVS_READWRITE, &store));
    lock = xSemaphoreCreateMutex();
    settings_t s; size_t size = sizeof s;
    if (nvs_get_blob(store, "settings", &s, &size) == ESP_OK && size == sizeof s) settings = s;
    uint8_t bright = BRIGHT_DAY; nvs_get_u8(store, "bright", &bright); if (bright >= BRIGHT_COUNT) bright = BRIGHT_DAY;

    const unsigned before = count_this_start(); bool counted = true;
    const bool careful = start_carefully(before);
    if (careful) ESP_LOGW(TAG, "%u short starts in a row: a weak port? The radio stays off", before);
    ESP_LOGI(TAG, "start, reason %d", esp_reset_reason());

    lid_t lid; lid_init(&lid, lid_closed(), start, ms()); power_t power; power_init(&power, ms());
    air_t air = {0}; health_t health = {0}; limit_t limit = {0};
    bool radio_ready = false, sensor_on = false, measuring = false;
    uint32_t sensor_retry = ms(), lid_moved = 0, last_poll = 0, last_draw = 0, limited_at = 0; int count = 0; unsigned darker = 0;

    for (;; vTaskDelay(pdMS_TO_TICKS(10))) {
        const uint32_t now = ms();

        // may we draw more than 100 mA yet?
        const power_state_t p = power_step(&power, usb_serial_jtag_is_connected(), now);
        const bool go = p == POWER_COMPUTER || p == POWER_CHARGER;

        // the lid: short press: day, evening, off. Held for three seconds: set up Wi-Fi
        switch (lid_step(&lid, lid_closed(), now)) {
        case LID_PRESSED_SHORT:
            bright = (uint8_t)((bright + 1) % BRIGHT_COUNT); nvs_set_u8(store, "bright", bright); nvs_commit(store); last_draw = 0; break;
        case LID_WANTS_SETUP: if (go && !careful) { radio_want(RADIO_SETUP); if (bright == BRIGHT_OFF) bright = BRIGHT_EVENING; } break;
        case LID_STUCK: ESP_LOGW(TAG, "the lid is stuck"); break;
        default: break;
        }
        if ((lid.down || lid.raw) && !lid.stuck) lid_moved = now;       // a press shakes the sensor; a stuck lid doesn't

        // the radio: off unless a network is stored or being set up
        if (p == POWER_ASLEEP) radio_want(RADIO_OFF);
        if (go && !careful && settings.ssid[0] && radio_wanted() == RADIO_OFF) radio_want(RADIO_STATION);
        if (!radio_ready && radio_wanted() != RADIO_OFF) { radio_init(); radio_ready = true; }

        // the sensor and its supply
        bool failed = false, good = false;
        if (go && !sensor_on && (int32_t)(now - sensor_retry) >= 0) {
            settings_t t; settings_get(&t);
            sensor_on = scd41_on(t.altitude == ALTITUDE_UNKNOWN ? 0 : t.altitude, t.offset) == ESP_OK;
            if (!sensor_on) { scd41_off(); failed = true; sensor_retry = ms() + 10000; ESP_LOGE(TAG, "no answer from the sensor"); }
            settings_changed = false; health.last_good = ms();
        }
        bool fresh = false;
        if (measuring && now - last_poll >= 100) {
            reading_t r; last_poll = now;
            if (scd41_read(&r)) {
                fresh = true;
                if (now - lid_moved < 1500 && lid_moved) ESP_LOGI(TAG, "reading thrown away: the lid was pressed");
                else {
                    good = true; xSemaphoreTake(lock, portMAX_DELAY); latest = r; xSemaphoreGive(lock);
                    count = dial_count_calm(count, r.ppm);
                    ESP_LOGI(TAG, "%d ppm, %.1f C, %.0f %%", r.ppm, r.celsius, r.humidity);
                }
            }
        }
        const bool silent = health_step(&health, measuring, fresh, now);
        if (sensor_on && (silent || !go || settings_changed)) {          // silent, asleep or new settings: off for a second
            scd41_off(); sensor_on = measuring = false; sensor_retry = now + 1000;
        }

        // sensor or radio, never both at their peak
        switch (air_step(&air, sensor_on, radio_users > 0, fresh, now)) {
        case AIR_START_SENSOR:
            measuring = scd41_start() == ESP_OK; health.last_good = now;
            if (!measuring) { scd41_off(); sensor_on = false; failed = true; sensor_retry = now + 10000; }
            break;
        case AIR_STOP_SENSOR:
            measuring = false;
            if (scd41_stop() != ESP_OK) { scd41_off(); sensor_on = false; sensor_retry = now + 1000; }   // it didn't hear us: take its supply away
            break;
        default: break;
        }
        may_send = go && air_may_send(&air);

        // an old number is never shown: without a new one the arc goes out
        xSemaphoreTake(lock, portMAX_DELAY); const value_state_t shown = value_step(&value, good, failed || silent, now); xSemaphoreGive(lock);
        if (shown != VALUE_GOOD) count = 0;

        // the lights
        lights_power(go && bright != BRIGHT_OFF);
        if (lights_on() && limit_step(&limit, !gpio_get_level(PIN_LIMIT_N), lights_on_since(), now)) {
            limited_at = now; if (darker < 2) darker++;
            last_draw = 0; ESP_LOGW(TAG, "a current limiter is limiting: darker");
        }
        if (darker && now - limited_at > 600000) { darker--; limited_at = now; }
        if (lights_on() && (!last_draw || now - last_draw >= 250)) {
            rgb_t l[LIGHTS]; const bool blink = now / 500 % 2, slow = now / 1500 % 2; last_draw = now | 1;
            dial_draw(count, (bright_t)bright, l);
            if (!count) l[0] = (rgb_t){10, 10, 10};                                                    // no reading yet: one pale light
            if (shown == VALUE_FAULT) l[0] = slow ? (rgb_t){0} : (rgb_t){20, 20, 20};                  // no answer from the sensor: it blinks slowly
            if (careful && blink) l[10] = l[10].r || l[10].g ? (rgb_t){0} : (rgb_t){20, 20, 20};       // weak supply: the middle one blinks
            if (lid.stuck && blink) l[20] = l[20].r || l[20].g ? (rgb_t){0} : (rgb_t){20, 20, 20};     // lid stuck: the last one blinks
            if (radio_wanted() == RADIO_SETUP) { memset(l, 0, sizeof l); l[now / 250 % LIGHTS] = (rgb_t){0, 0, 120}; }     // setting up: a blue dot runs round
            lights_fit(l, lights_budget((bright_t)bright, darker));
            lights_show(l);
        }

        if (counted && now - begin > 60000) { counted = false; nvs_set_u8(store, "starts", 0); nvs_commit(store); }
        if (p == POWER_ASLEEP && !sensor_on && !lights_on() && now - begin > 5000 && (!radio_ready || radio_is_off())) {
            sleep_until_awake(); last_draw = 0;
        }
    }
}
