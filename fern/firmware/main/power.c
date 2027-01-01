#include "fern.h"
#include "driver/gpio.h"
#include "esp_crc.h"
#include "esp_rtc_time.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "soc/usb_serial_jtag_reg.h"
#include <stdio.h>

enum { KEY = 4, USB_N = 5, LED = 10 };
typedef struct { uint32_t version; Retained data; uint32_t crc; } Memory;
static RTC_NOINIT_ATTR Memory memory;
static Key key;
static bool cable_stable;
static portMUX_TYPE key_lock = portMUX_INITIALIZER_UNLOCKED;

uint64_t now_ms(void)
{
    return esp_rtc_get_time_us()/1000;
}

void delay_ms(unsigned ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

void usb_enable(bool enable)
{
    if (enable && cable_stable && !gpio_get_level(USB_N)) {
        REG_CLR_BIT(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_PAD_PULL_OVERRIDE);
        REG_SET_BIT(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_USB_PAD_ENABLE |
                    USB_SERIAL_JTAG_DP_PULLUP);
    } else {
        REG_CLR_BIT(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_USB_PAD_ENABLE |
                    USB_SERIAL_JTAG_DP_PULLUP);
        REG_SET_BIT(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_PAD_PULL_OVERRIDE);
    }
}

static void configure(uint64_t mask, gpio_mode_t mode)
{
    gpio_config_t cfg = {.pin_bit_mask = mask, .mode = mode};
    ESP_ERROR_CHECK(gpio_config(&cfg));
}

void pins_init(void)
{
    usb_enable(false);
    gpio_set_level(1, 0);
    gpio_set_level(LED, 0);
    configure(BIT(1) | BIT(LED), GPIO_MODE_OUTPUT);
    configure(BIT(0) | BIT(3) | BIT(18) | BIT(19), GPIO_MODE_DISABLE);
    configure(BIT(2) | BIT(KEY) | BIT(USB_N) | BIT(6) | BIT(7) | BIT(8) | BIT(9),
              GPIO_MODE_INPUT);
}

static bool held(void)
{
    return !gpio_get_level(KEY);
}

static void poll_key(void *arg)
{
    portENTER_CRITICAL(&key_lock);
    key_update(&key, esp_timer_get_time()/1000, held());
    portEXIT_CRITICAL(&key_lock);
}

void watch_key(bool locked)
{
    key.locked = key.down = key.raw = locked;
    poll_key(NULL);
    esp_timer_handle_t timer;
    esp_timer_create_args_t cfg = {.callback = poll_key, .name = "key", .skip_unhandled_events = true};
    ESP_ERROR_CHECK(esp_timer_create(&cfg, &timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, 5000));
}

bool key_pending(const Cycle *c)
{
    portENTER_CRITICAL(&key_lock);
    bool pending = key.event != NONE || key.raw != c->locked || key.down != c->locked;
    portEXIT_CRITICAL(&key_lock);
    return pending;
}

// A press that is going on or that waits for its answer. Letting go after a long hold is neither.
bool key_used(void)
{
    portENTER_CRITICAL(&key_lock);
    bool used = key.event != NONE || (!key.locked && (key.raw || key.down));
    portEXIT_CRITICAL(&key_lock);
    return used;
}

void finish_setup_key(Cycle *c)
{
    portENTER_CRITICAL(&key_lock);
    bool down = held();
    key = (Key){.raw = down, .down = down, .locked = down};
    c->locked = down;
    portEXIT_CRITICAL(&key_lock);
}

Gesture gesture(Cycle *c, bool wake)
{
    for (;;) {
        portENTER_CRITICAL(&key_lock);
        bool deciding = (key.down && !key.locked) || key.raw != key.down;
        Gesture action = key.event;
        if (!deciding) {
            key.event = NONE;
            c->locked = key.locked;
        }
        portEXIT_CRITICAL(&key_lock);
        if (!deciding) return wake && !c->locked && action == NONE ? TAP : action;
        delay_ms(5);
    }
}

static bool attached(void)
{
    return !gpio_get_level(USB_N);
}

// The pull-up on D+ feeds VBUS through D2. With it off, R23 empties C1 and C13 (10k and
// 1.1 uF, 11 ms). After five of these IO5 shows the cable.
bool read_cable(void)
{
    usb_enable(false);
    cable_stable = false;
    int64_t start = esp_timer_get_time();
    while (esp_timer_get_time() - start < 60000) delay_ms(5);
    bool level = attached();
    int64_t since = esp_timer_get_time();
    while (esp_timer_get_time() - since < 20000) {
        delay_ms(2);
        if (attached() != level) {
            level = attached();
            since = esp_timer_get_time();
        }
        if (since - start > 500000) return true;
    }
    cable_stable = true;
    return level;
}

void blink(unsigned count)
{
    for (unsigned i = 0; i < count && !attached(); ++i) {
        if (i) delay_ms(150);
        if (attached()) break;
        gpio_set_level(LED, 1);
        delay_ms(50);
        gpio_set_level(LED, 0);
    }
}

static uint32_t checksum(void)
{
    return esp_crc32_le(0, (const uint8_t *)&memory, offsetof(Memory, crc));
}

bool restore(Retained *r)
{
    if (memory.version != 2 || memory.crc != checksum()) return false;
    *r = memory.data;
    return true;
}

void sleep_if_idle(Retained *r, Power power, bool fault)
{
    Cycle *c = &r->cycle;
    gpio_set_level(1, 0);
    gpio_set_level(LED, 0);
    usb_enable(false);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    Sleep plan = sleep_plan(c, now_ms(), power);
    // A fault must reach sleep even with a key held or a bouncing cable.
    if (fault && power > EMPTY)
        plan = (Sleep){.ms = PERIOD, .key = plan.key && !held()};
    uint64_t pins = (plan.key ? BIT(KEY) : 0) | (plan.cable ? BIT(USB_N) : 0);
    if (!fault && (attached() != c->usb ||
        (power > EMPTY && (held() != c->locked || key_pending(c))))) return;
    if (pins) ESP_ERROR_CHECK(esp_deep_sleep_enable_gpio_wakeup(pins, ESP_GPIO_WAKEUP_GPIO_LOW));
    if (plan.ms) ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(plan.ms * 1000));
    memory.version = 2;
    memory.data = *r;
    memory.crc = checksum();
    printf("Fern: deep sleep, timer %llu ms, GPIO mask 0x%02x\n",
           (unsigned long long)plan.ms, (unsigned)pins);
    if (!fault && (attached() != c->usb ||
        (power > EMPTY && (held() != c->locked || key_pending(c))))) return;
    esp_deep_sleep_start();
}
