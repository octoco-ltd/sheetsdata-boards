// Run app_main through the actual RTC save and wake-source calls on each boot.
#include "fern.h"
#include <assert.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef enum { ESP_RST_POWERON, ESP_RST_DEEPSLEEP, ESP_RST_EXT, ESP_RST_USB,
               ESP_RST_JTAG, ESP_RST_BROWNOUT, ESP_RST_WDT, ESP_RST_PANIC } esp_reset_reason_t;
static esp_reset_reason_t reason;
static jmp_buf asleep;
static uint64_t clock_ms, timer_us, mask;
static bool pressed, usb, bouncing, broker = true;
static int64_t us, vbus_gone;
static int voltage = 3850, sag;
static Gesture input;
static unsigned reports, setups, lights, waits, checks;
static time_t wall;
static bool finger;           // stays on WAKE while setup closes
static Retained sent;
// USB pads as they are after reset. The pull-up on D+ keeps VBUS alive without a cable.
enum { USB_SERIAL_JTAG_USB_PAD_ENABLE = 1, USB_SERIAL_JTAG_DP_PULLUP = 2,
       USB_SERIAL_JTAG_PAD_PULL_OVERRIDE = 4, USB_PADS = 3 };
static unsigned pads = USB_PADS;
static bool level[22];
static uint64_t outputs;

#define RTC_NOINIT_ATTR
#define ESP_ERROR_CHECK(call) ((void)(call))
#define BIT(n) (1u << (n))
#define esp_log_level_set(...) ((void)0)
#define esp_reset_reason() reason
#define esp_sleep_get_wakeup_cause() (input != NONE)
#define ESP_SLEEP_WAKEUP_GPIO 1
#define esp_sleep_get_gpio_wakeup_status() (input ? BIT(4) : 0)
#define esp_sleep_disable_wakeup_source(source) (mask = timer_us = 0)
enum { ESP_GPIO_WAKEUP_GPIO_LOW, ESP_GPIO_WAKEUP_GPIO_HIGH };
#define esp_deep_sleep_enable_gpio_wakeup(pins, mode) \
    (assert((mode) == ESP_GPIO_WAKEUP_GPIO_LOW), mask = (pins))
#define esp_sleep_enable_timer_wakeup(us) (timer_us = (us))
#define esp_deep_sleep_start() longjmp(asleep, 1)
#define esp_restart() abort()
#define esp_random() 42
#define esp_read_mac(out, type) memcpy(out, "\xaa\xbb\xcc\xdd\x03\xaf", 6)
#define time(out) (wall)
#define esp_task_wdt_add(task) ((void)0)
#define esp_task_wdt_delete(task) ((void)0)
#define esp_rtc_get_time_us() (clock_ms * 1000)
#define vTaskDelay(ticks) ((void)(ticks), assert(++waits < 100000))
#define pdMS_TO_TICKS(ms) (ms)
#define REG_CLR_BIT(reg, bits) (pads &= ~(unsigned)(bits))
#define REG_SET_BIT(reg, bits) (pads |= (bits))
#define gpio_set_level(pin, on) ((void)((pin) == LED && (on) && ++lights), level[pin] = (on))
#define gpio_config(cfg) ((cfg)->mode == GPIO_MODE_OUTPUT ? (void)(outputs |= (cfg)->pin_bit_mask) : (void)0)
typedef enum { GPIO_MODE_OUTPUT, GPIO_MODE_DISABLE, GPIO_MODE_INPUT } gpio_mode_t;
typedef struct { uint64_t pin_bit_mask; gpio_mode_t mode; } gpio_config_t;
typedef int portMUX_TYPE, esp_timer_handle_t;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(lock) ((void)(lock))
#define portEXIT_CRITICAL(lock) ((void)(lock))
typedef struct {
    void (*callback)(void *);
    const char *name;
    bool skip_unhandled_events;
} esp_timer_create_args_t;
#define esp_timer_create(cfg, timer) ((void)(cfg), *(timer) = 1)
#define esp_timer_start_periodic(timer, period) ((void)(timer), key.event = input)
static int64_t esp_timer_get_time(void)
{
    return us += 1000;
}
// USB_N stays low while the cable is in, until VBUS is empty, or while the plug bounces.
static int gpio_get_level(int pin)
{
    if (pin == 4) return !pressed;
    if (pads & USB_SERIAL_JTAG_DP_PULLUP) vbus_gone = us + 55000;
    return !(usb || us < vbus_gone || (bouncing && us/10000 % 2));
}

#include "main.c"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"  // poll_key timer argument
#include "power.c"
#pragma GCC diagnostic pop

int read_battery(void)
{
    if (pads & USB_SERIAL_JTAG_USB_PAD_ENABLE) ++checks;
    return voltage - (checks > 2 ? sag : 0);
}
static const Key *meanwhile;  // what the button has done at the end of a measurement
bool load_settings(Settings *s) { (void)s; return true; }
void measure(Sample *s, const Settings *cfg, bool ready)
{
    (void)s; (void)cfg;
    assert(ready == (voltage >= 3600 && !rtc.cycle.brown_until));  // the probe rests too
    if (meanwhile) {
        key = *meanwhile;
        pressed = key.raw;
        meanwhile = NULL;
    }
}
bool publish(Retained *r, const Settings *cfg, const char *name)
{
    (void)cfg;
    assert(!strcmp(name, "aabbccdd03af"));
    sent = *r;
    ++reports;
    r->cycle.error = broker ? NO_ERROR : BROKER_ERROR;
    return broker;
}
bool setup(Cycle *c, Settings *s, const char *name)
{
    (void)c; (void)s;
    assert(!strcmp(name, "Fern-03AF"));
    pressed = finger;
    ++setups;
    return true;
}

static void boot(esp_reset_reason_t reset, uint64_t now, Gesture action)
{
    reason = reset;
    clock_ms = now;
    input = action;
    rtc = (Retained){0};
    key = (Key){0};
    configured = false;
    reports = setups = lights = waits = checks = 0;
    pads = USB_PADS;
    outputs = 0;
    if (!setjmp(asleep)) {
        app_main();
        abort();
    }
    assert(memory.crc == checksum());
    assert(pads == USB_SERIAL_JTAG_PAD_PULL_OVERRIDE);
    assert((outputs & BIT(1)) && !level[1] && !level[LED]);
}

static void seed(Cycle c, uint64_t sync)
{
    memory = (Memory){.version = 2, .data = {.cycle = c, .sync_after = sync}};
    memory.crc = checksum();
}

static void deadlines(void)
{
    const uint64_t high = 6000000000ULL;
    seed((Cycle){.next=high+100, .air_after=high+200, .brown_until=high+300}, high+400);
    for (unsigned i = 0; i < 6; ++i) {
        uint64_t now = 5000 - 1000*i;
        boot(i % 2 ? ESP_RST_PANIC : ESP_RST_WDT, now, NONE);
        Cycle c = memory.data.cycle;
        assert(c.air_after == now + PERIOD);
        assert(c.brown_until == now + 3600000);
        assert(memory.data.sync_after == 0);
        assert(c.next == now + PERIOD && !reports && !setups);
        assert(c.error == RESET_FAULT && c.failures == (i < 4 ? i+1 : 4));
        assert(c.skip == (1u << (i < 4 ? i : 3)) - 1);
        assert(protect(&c,now+3599999,4000,false) == LIMITED);
        assert(protect(&c,now+3600000,3749,false) == LIMITED);
        assert(protect(&c,now+3600000,3750,false) == READY);
    }
    // A running RTC preserves short waits. Deep sleep also keeps the sync deadline.
    seed((Cycle){.next=high+100, .air_after=high+200, .brown_until=high+300}, high+400);
    boot(ESP_RST_DEEPSLEEP, high, NONE);
    assert(memory.data.sync_after == high+400 && rtc.cycle.next == high+100);
    boot(ESP_RST_PANIC, high+50, NONE);
    assert(rtc.cycle.air_after == high+200 && rtc.cycle.brown_until == high+300);
    assert(!rtc.sync_after && rtc.cycle.next == high+50+PERIOD);
    boot(ESP_RST_WDT, high+301, NONE);
    assert(rtc.cycle.air_after == high+200 && !rtc.cycle.brown_until);
    seed((Cycle){.usb=true}, high);
    boot(ESP_RST_BROWNOUT, 23, NONE);
    assert(rtc.cycle.air_after == 23+PERIOD && rtc.cycle.brown_until == 3600023);
    assert(!rtc.sync_after);
}

// After a cold start nobody knows whether Fern was charging a moment ago.
static void cold(void)
{
    const esp_reset_reason_t cold_starts[] = {ESP_RST_POWERON, ESP_RST_EXT, ESP_RST_USB, ESP_RST_JTAG};
    for (unsigned i = 0; i < 4; ++i) {
        seed((Cycle){.usb=true}, 0);
        boot(cold_starts[i], 1000, NONE);
        assert(reports == 1 && rtc.latest.air_inhibit && rtc.cycle.air_after == 1000+PERIOD);
        boot(ESP_RST_DEEPSLEEP, 1000+PERIOD-1, TAP);
        assert(reports == 1 && rtc.latest.air_inhibit);
        boot(ESP_RST_DEEPSLEEP, 1000+PERIOD, NONE);
        assert(reports == 1 && !rtc.latest.air_inhibit);
    }
    // A wake with its history intact measures the air at once.
    seed((Cycle){.next=5000}, 0);
    boot(ESP_RST_DEEPSLEEP, 5000, NONE);
    assert(reports == 1 && !rtc.latest.air_inhibit);
}

// VBUS is a little over 1 uF on 10k. Be late by nearly five time constants.
static void cable(void)
{
    int64_t start = us;
    vbus_gone = us + 55000;
    assert(!read_cable() && us - start < 90000);
    usb = true;
    start = us;
    assert(read_cable() && us - start < 90000);
    usb = false;
    bouncing = true;
    start = us;
    assert(read_cable() && us - start > 500000 && us - start < 530000);
    usb_enable(true);
    assert(!(pads & USB_PADS));  // no USB on a plug that still bounces
    bouncing = false;
    assert(!read_cable());
    usb_enable(true);
    assert(!(pads & USB_PADS));
    // With USB on, its pull-up hides that the cable is gone.
    usb = true;
    assert(read_cable());
    usb_enable(true);
    assert((pads & USB_PADS) == USB_PADS);
    usb = false;
    assert(attached() && !read_cable());
    blink(1);
    assert(!level[LED]);
}

// A new cable opens USB for a minute, with a look at the cell every five seconds.
static void service(void)
{
    for (sag = 0; sag <= 300; sag += 300) {
        seed((Cycle){.next=PERIOD}, 0);
        usb = true;
        int64_t start = us;
        boot(ESP_RST_DEEPSLEEP, 1, NONE);
        assert(checks == (sag ? 3 : 11));
        assert(us - start < (sag ? 17000000 : 62000000));
        usb = false;
    }
    sag = 0;
}

static void memory_tests(void)
{
    Retained r;
    seed((Cycle){.next=5000, .seq=41}, 7);
    assert(restore(&r) && r.cycle.seq == 41 && r.sync_after == 7);
    for (size_t i = 0; i < offsetof(Memory, crc); ++i) {
        ((unsigned char *)&memory)[i] ^= 16;
        assert(!restore(&r));
        ((unsigned char *)&memory)[i] ^= 16;
    }
    memory.version = 1;  // another layout with a good checksum
    memory.crc = checksum();
    assert(!restore(&r));
}

static void contents(void)
{
    // No air value while Fern charges, and no time before the clock was set.
    for (unsigned i = 0; i < 2; ++i) {
        seed((Cycle){.usb=i}, 0);
        usb = i;
        wall = 1704067199 + i;
        boot(ESP_RST_DEEPSLEEP, 5000, NONE);
        assert(sent.latest.air_inhibit == usb && sent.latest.ts == (i ? 1704067200 : 0));
    }
    usb = false;
    // Saved settings count at once: new names, a full scan and a new clock. WAKE still held
    // doesn't open setup again.
    memory = (Memory){.version = 2, .data = {.cycle.next = PERIOD, .channel = 6, .sync_after = PERIOD}};
    memory.crc = checksum();
    finger = true;
    boot(ESP_RST_DEEPSLEEP, 1, HOLD);
    assert(setups == 1 && reports == 1 && rtc.cycle.locked && mask == BIT(5) && timer_us == 30000000);
    assert(rtc.cycle.discovery && !rtc.channel && !rtc.sync_after);
    finger = pressed = false;
}

static void button(void)
{
    seed((Cycle){0}, 0);
    boot(ESP_RST_WDT, 0, NONE);
    assert(mask == BIT(4) && timer_us == 900000000);
    voltage = 3500;
    boot(ESP_RST_BROWNOUT, 0, NONE);
    assert(mask == BIT(4) && timer_us == 900000000);
    pressed = true;
    boot(ESP_RST_WDT, 0, NONE);
    assert(!mask && timer_us == 900000000);
    pressed = false;
    seed((Cycle){.locked=true}, 0);
    boot(ESP_RST_PANIC, 0, NONE);
    assert(!mask && timer_us == 900000000);
    seed((Cycle){0}, 0);
    usb = true;
    boot(ESP_RST_WDT, 0, NONE);
    assert(mask == BIT(4) && timer_us == 900000000);
    usb = false;
    key = (Key){.raw=true};
    assert(key_used());
    key = (Key){.raw=true, .down=true};
    assert(key_used());
    key = (Key){.raw=true, .down=true, .locked=true};
    assert(!key_used());
    voltage = 3850;
    // Letting go of WAKE while Fern measures costs no report. A tap is answered with a fresh one.
    seed((Cycle){.locked=true}, 0);
    pressed = true;
    meanwhile = &(Key){0};
    boot(ESP_RST_DEEPSLEEP, 5000, NONE);
    assert(reports == 1 && rtc.cycle.seq == 1 && !rtc.cycle.locked && mask == (BIT(4) | BIT(5)));
    seed((Cycle){0}, 0);
    meanwhile = &(Key){.event=TAP};
    boot(ESP_RST_DEEPSLEEP, 5000, NONE);
    assert(reports == 1 && rtc.cycle.seq == 2);
    voltage = 3200;
    boot(ESP_RST_WDT, 0, NONE);
    assert(mask == BIT(5) && !timer_us);
    voltage = -1;
    boot(ESP_RST_WDT, 0, NONE);
    assert(mask == BIT(5) && timer_us == 10800000000ULL);
}

static void pause_tests(void)
{
    seed((Cycle){0}, 0);
    boot(ESP_RST_WDT, 120, NONE);
    boot(ESP_RST_DEEPSLEEP, 120+PERIOD-1, TAP);
    assert(!reports && lights == 2 && rtc.cycle.next == 120+PERIOD && timer_us == 1000);
    boot(ESP_RST_DEEPSLEEP, 120+PERIOD-1, HOLD);
    assert(!setups && !reports && lights == 2);
    boot(ESP_RST_DEEPSLEEP, 120+PERIOD, HOLD);
    assert(setups == 1 && reports == 1);
    boot(ESP_RST_DEEPSLEEP, 121+PERIOD, TAP);
    assert(reports == 1 && rtc.cycle.next == 120+2*PERIOD);
    seed((Cycle){.next=PERIOD, .skip=3, .error=BROKER_ERROR}, 1000);
    boot(ESP_RST_DEEPSLEEP, 1, TAP);
    assert(reports == 1 && rtc.cycle.next == PERIOD);
    for (int i = 4; i >= 0; --i) boot(ESP_RST_PANIC, i, NONE);
    for (int slot = 1; slot <= 7; ++slot) {
        boot(ESP_RST_DEEPSLEEP, slot*PERIOD, TAP);
        assert(!reports && rtc.cycle.skip == 7u-slot && rtc.cycle.seq == (unsigned)slot);
    }
    boot(ESP_RST_DEEPSLEEP, 8*PERIOD-1, HOLD);
    assert(!setups && !reports);
    boot(ESP_RST_DEEPSLEEP, 8*PERIOD, NONE);
    assert(reports == 1);
    boot(ESP_RST_BROWNOUT, 100, NONE);
    boot(ESP_RST_DEEPSLEEP, 3600099, TAP);
    assert(!reports);
    boot(ESP_RST_DEEPSLEEP, 3600100, TAP);
    assert(reports == 1);
    // A press on USB gets one attempt. Without one Fern keeps the pause.
    for (int i = 0; i < 2; ++i) {
        broker = i;
        seed((Cycle){.failures=2}, 0);
        boot(ESP_RST_PANIC, 100, NONE);
        usb = true;
        boot(ESP_RST_DEEPSLEEP, 200, NONE);
        assert(!reports && !setups && rtc.cycle.fault_wait);
        boot(ESP_RST_DEEPSLEEP, 300, i ? HOLD : TAP);
        assert(reports == 1 && setups == (unsigned)i && !lights && !rtc.cycle.fault_wait);
        assert(rtc.cycle.next == 100+PERIOD && rtc.cycle.failures == (i ? 0 : 4));
        usb = false;
        boot(ESP_RST_DEEPSLEEP, 400, TAP);
        assert(reports == 1);
    }
    // The hour after a brownout holds on USB too.
    usb = true;
    boot(ESP_RST_BROWNOUT, 100, NONE);
    boot(ESP_RST_DEEPSLEEP, 200, TAP);
    assert(!reports);
    boot(ESP_RST_DEEPSLEEP, 200, HOLD);
    assert(!reports && !setups);
    usb = false;
    // A blocked press and an inhibited sample share one low warning.
    voltage = 3500;
    seed((Cycle){.failures=1}, 0);
    boot(ESP_RST_WDT, 0, NONE);
    boot(ESP_RST_DEEPSLEEP, PERIOD, TAP);
    assert(lights == 3 && !reports && rtc.cycle.seq == 1 && rtc.cycle.fault_wait);
    voltage = 3850;
    // The pause also ends if the battery is too low for the due attempt.
    seed((Cycle){0}, 0);
    boot(ESP_RST_WDT, 0, NONE);
    voltage = 3500;
    boot(ESP_RST_DEEPSLEEP, PERIOD, NONE);
    assert(!reports && !rtc.cycle.fault_wait);
    voltage = 3850;
    boot(ESP_RST_DEEPSLEEP, PERIOD+1, TAP);
    assert(reports == 1);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    if (!strcmp(argv[1], "deadlines")) deadlines();
    else if (!strcmp(argv[1], "cold")) cold();
    else if (!strcmp(argv[1], "cable")) cable();
    else if (!strcmp(argv[1], "button")) button();
    else if (!strcmp(argv[1], "pause")) pause_tests();
    else if (!strcmp(argv[1], "service")) service();
    else if (!strcmp(argv[1], "memory")) memory_tests();
    else if (!strcmp(argv[1], "contents")) contents();
    else abort();
}
