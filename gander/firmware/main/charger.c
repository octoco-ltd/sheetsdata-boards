#include "app.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static unsigned word(const uint8_t *p)
{
    return p[0] * 256u + p[1];
}

// BQ25798 pp54–58. Multi-byte fields start with the high byte.
static bool field(uint8_t reg, unsigned mask, unsigned value)
{
    size_t n = mask > 255 ? 2 : 1;
    uint8_t buf[3] = {reg};
    if (!bus_read(0x6b, reg, buf+1, n)) return false;
    unsigned was = n == 2 ? word(buf+1) : buf[1];
    unsigned want = (was & ~mask) | value;
    if (was == want) return true;
    buf[1] = n == 2 ? want >> 8 : want;
    buf[2] = want;
    if (!bq_write(buf, n+1) || !bus_read(0x6b, reg, buf+1, n)) return false;
    unsigned got = n == 2 ? word(buf+1) : buf[1];
    if (reg == 0x10) mask &= ~8u;
    if (reg == 0x06 && value == 35) return (got & mask) <= value;
    return (got & mask) == (want & mask);
}

static bool inhibit(void)
{
    bool off = field(0x0f, 0x21, 0);
    bool low = field(0x06, 511, 35);
    return field(0x14, 0x26, 0x26) && off && low;
}

// p65 table 7-20: with STOP_WD_CHG set the charger stops charging when its
// watchdog runs out, so a processor that is gone cannot leave it at 8.4 V and 1 A.
// p82 table 7-33: from about 37 °C at the bead use 100 mV and 60 % less, below
// 8 °C 80 % less. The reset value of 400 mV less can trip battery overvoltage on
// a full pack (pp45, 52), which looks like a power cut.
static bool guard_charge(void)
{
    return field(9, 0x60, 0x20) && field(0x17, 0xfe, 0xd2);
}

static bool configure(void)
{
    // SLUSDV2C pp60–63,69–75,78,83,113–115. CELL=01 selects 2S.
    uint8_t cells;
    return inhibit() && field(0x11, 0xfe, 0) && field(0x12, 0x40, 0) &&
           bus_read(0x6b, 0x0a, &cells, 1) && (cells >> 6) == 1 &&
           field(0x18, 1, 0) && field(1, 2047, 830) && field(3, 511, 60) &&
           field(0x10, 63, 13) && field(0x2f, 0xfe, 0x02) &&
           field(0x30, 0xf0, 0xf0) && field(0x2e, 0xfc, 0xc0);
}

static bool apply(Budget b)
{
    if (!inhibit() || !field(5, 255, b.limit.dpm)) return false;
    if (b.limit.ma > 350 &&
        (!field(0x14, 0x26, 0x24) || !field(6, 511, b.limit.ma / 10))) return false;
    return !b.charge || (field(8, 63, 3) && field(3, 511, b.slow ? 12 : 60) &&
                         field(0x0f, 0x21, 0x20));
}

static bool adc(Sample *s, uint64_t now)
{
    // SLUSDV2C pp47,90,113–123. Only a one-shot gives a completion indication.
    uint8_t ctrl, data[16];
    if (!bus_read(0x6b, 0x2e, &ctrl, 1)) return false;
    if (now - s->at > 450) return false;
    if (ctrl & 128) return true;
    if (!bus_read(0x6b, 0x31, data, sizeof data)) return false;
    s->ibus = (int16_t)word(data);
    s->ibat = (int16_t)word(data+2);
    s->bus = word(data+4);
    s->bat = word(data+10);
    s->sys = word(data+12);
    s->ts = word(data+14);
    s->at = now;
    s->valid = true;
    return field(0x2e, 0xfc, 0xc0);
}

void power_task(void *arg)
{
    (void)arg;
    bus_init();
    Power power = {0};
    Sample *s = &power.sample;
    Supply supply = {0};
    uint64_t feed = 0;
    bool configured = false;
    bool had_source = false, first = true;
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        uint64_t now = time_ms();
        uint8_t st[7], flags[2];
        View v = snapshot();
        if (!bus_read(0x6b, 0x1b, st, sizeof st)) goto failed;
        s->status = st[0];
        s->phase = st[1] >> 5;
        // TS bits, then thermal regulation and no battery.
        s->ts_status = (st[4] & 15) | (st[2] & 4) << 2 | (st[2] & 1 ? 0 : 32);
        if (!bus_read(0x6b, 0x26, flags, 2)) goto failed;
        if (first) flags[0] = flags[1] = 0;
        first = false;
        s->fault[0] = st[5] | flags[0];
        s->fault[1] = st[6] | flags[1];
        bool present = (s->status & 9) == 9;
        if (!configured || (s->status & 32) || present != had_source) {
            had_source = present;
            if (!configure()) goto failed;
            configured = true;
            s->guarded = guard_charge();
            if (!s->guarded) service_error();
            power.budget = (Budget){.limit = {350, 43}};
            supply = (Supply){0};
            if (!s->valid) s->at = now;
            feed = now;
        }
        s->dc_only = settings.dc_only;
        s->pd0 = s->pd1 = 0;
        s->usb = bus_read(8, 1, &s->pd1, 1);
        if (s->usb && !bus_read(8, 0, &s->pd0, 1)) {
            s->pd0 = 0xff; // an unknown contract, never taken for none
            s->pd1 = 0;
        }
        if (!adc(s, now)) goto failed;
        Budget b = budget(&supply, s, now, v.mode == ALARM || v.bell || v.floor, v.tested);
        if (b.limit.ma != power.budget.limit.ma || b.limit.dpm != power.budget.limit.dpm ||
            b.slow != power.budget.slow || b.charge != power.budget.charge || b.mains != power.budget.mains) {
            if (!apply(b)) goto failed;
        }
        if (now - feed >= 10000) {
            uint8_t cells;
            if (!loop_alive() || !bus_read(0x6b, 10, &cells, 1) || (cells >> 6) != 1 ||
                !field(0x18, 1, 0) || !field(1, 2047, 830) || !field(3, 511, b.slow && b.charge ? 12 : 60) ||
                !field(0x10, 63, 13)) goto failed;
            s->guarded = guard_charge();
            if (!s->guarded) service_error();
            feed = now;
        }
        power.budget = b;
        power.failed = false;
        post_power(power);
        xTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
        continue;
failed:
        power.failed = true;
        s->valid = configured = false;
        power.budget = (Budget){.floor = true, .deficit = true};
        post_power(power);
        inhibit();
        bus_reset();
        pause_ms(100);
        wake = xTaskGetTickCount();
    }
}
