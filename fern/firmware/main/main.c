#include "fern.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_random.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

static Retained rtc;
static Settings settings;
static char id[13], ap[10];
static bool configured;

static void report(int mv, Power p, bool regular, bool manual, bool already_warned)
{
    Cycle *c = &rtc.cycle;
    bool attempt = eligible(c, regular, manual) && configured && p == READY;
    bool ack = false;
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    if (regular || (manual && configured)) {
        time_t now = time(NULL);
        Sample *s = &rtc.latest;
        *s = (Sample){.bat = mv, .ts = now >= 1704067200 ? now : 0,
                      .air_inhibit = c->usb || now_ms() < c->air_after};
        sampled(c, regular, esp_random());
        measure(s, &settings, p == READY);
        if (key_used()) attempt = false;  // answer the press first
        if (attempt) {
            ack = publish(&rtc, &settings, id);
            reported(c, ack);
        }
    }
    ESP_ERROR_CHECK(esp_task_wdt_delete(NULL));
    bool warn_low = regular && p == LIMITED && c->low && !already_warned;
    blink(flashes(c, p, attempt || manual || warn_low, ack));
}

void app_main(void)
{
    pins_init();
    esp_log_level_set("*", ESP_LOG_NONE);
    Cycle *c = &rtc.cycle;
    esp_reset_reason_t reset = esp_reset_reason();
    bool wake = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_GPIO &&
                (esp_sleep_get_gpio_wakeup_status() & BIT(4));
    bool fault = reset != ESP_RST_DEEPSLEEP && reset != ESP_RST_POWERON &&
                 reset != ESP_RST_EXT && reset != ESP_RST_USB && reset != ESP_RST_JTAG;
    bool retained = (fault || reset == ESP_RST_DEEPSLEEP) && restore(&rtc);
    if (!retained || fault) {
        c->seq = 0;
        c->session = esp_random();
        c->next = now_ms();
        c->discovery = true;
    }
    // After a cold start Fern may still be warm from charging.
    if (!retained) c->air_after = c->next + PERIOD;
    if (fault) {
        bool usb = read_cable();
        int mv = read_battery();
        uint64_t now = now_ms();
        // RTC memory can survive a restart of the RTC clock.
        if (c->air_after > now + PERIOD) c->air_after = now + PERIOD;
        if (c->brown_until > now + 3600000) c->brown_until = now + 3600000;
        rtc.sync_after = 0;
        cable_change(c, now, usb);
        Power power = protect(c, now, mv, reset == ESP_RST_BROWNOUT);
        fault_pause(c, now);
        puts("Fern: unexpected reset, sleeping before retry");
        sleep_if_idle(&rtc, power, true);
        esp_restart(); // Fail closed if sleep ever returns.
    }
    watch_key(c->locked);
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
    snprintf(id, sizeof id, "%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    snprintf(ap, sizeof ap, "Fern-%02X%02X", mac[4], mac[5]);
    configured = load_settings(&settings);
    puts(configured ? "Fern: settings loaded" : "Fern: no valid settings");
    if (!configured) {
        settings.port = 1883;
        memcpy(settings.name, ap, sizeof ap);
    }

    bool attached = read_cable();
    int64_t service_end = 0;
    for (;;) {
        bool inserted = cable_change(c, now_ms(), attached);
        int mv = read_battery();
        Power power = protect(c, now_ms(), mv, false);
        printf("Fern: BAT %d mV, USB %d\n", mv, c->usb);
        if (power <= EMPTY) {
            service_end = 0;
            puts(power == INVALID_BAT ? "Fern: invalid battery, retry in three hours" :
                                        "Fern: empty battery, waiting for USB");
            sleep_if_idle(&rtc, power, false);
            attached = read_cable();
            continue;
        }

        Gesture action = gesture(c, wake);
        wake = false;
        if (action != NONE) {
            mv = read_battery();
            power = protect(c, now_ms(), mv, false);
            if (power <= EMPTY) continue;
        }
        // On battery neither a tap nor the setup AP may bypass the fault retry delay.
        bool paused = action != NONE &&
                      !c->usb && c->fault_wait && now_ms() < c->next + c->skip * PERIOD;
        if (paused) {
            blink(flashes(c, power, true, false));
            action = NONE;
        }
        bool service = power == READY && c->usb && (inserted || action == TAP);
        bool manual = action == TAP;
        if (action == HOLD && power == READY) {
            if (setup(c, &settings, ap)) {
                configured = manual = c->discovery = true;
                rtc.channel = 0;
                rtc.sync_after = 0;
            }
            finish_setup_key(c);
            attached = read_cable();
            service = cable_change(c, now_ms(), attached) || (service && attached);
            mv = read_battery();
            power = protect(c, now_ms(), mv, false);
            if (power <= EMPTY) continue;
        } else if (action == HOLD) {
            blink(flashes(c, power, true, false));
        }

        bool regular = scheduled(c, now_ms());
        if (regular || manual) report(mv, power, regular, manual, paused);
        if (service) service_end = esp_timer_get_time() + 60000000;
        if (!c->usb || power != READY) service_end = 0;
        if (esp_timer_get_time() < service_end) {
            usb_enable(true);
            int64_t check = esp_timer_get_time() + 5000000;
            while (esp_timer_get_time() < service_end && now_ms() < c->next) {
                delay_ms(20);
                if (key_pending(c)) break;
                if (esp_timer_get_time() >= check) {
                    if (protect(c, now_ms(), read_battery(), false) != READY) {
                        service_end = 0;
                        break;
                    }
                    check += 5000000;
                }
            }
            usb_enable(false);
        } else {
            sleep_if_idle(&rtc, power, false);
        }
        attached = read_cable();
    }
}
