#include "app.h"
#include "freertos/task.h"
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

Settings settings;
static jmp_buf end;
static unsigned now, done, kicks, reset_count, service;
static uint8_t reg[0x50];
static Power report;
static enum { NORMAL, WRONG_CELLS, STALE, BAD_WRITE, LOST_BUS, STALLED, FLAT, UNGUARDED } scenario;

uint64_t time_ms(void) { return now; }
TickType_t xTaskGetTickCount(void) { return now; }
bool loop_alive(void) { return scenario != STALLED; }
void bus_reset(void) { ++reset_count; }
void service_error(void) { assert(scenario == UNGUARDED); ++service; }
void post_power(Power p) { report = p; }
View snapshot(void)
{
    return (View){.tested = scenario==FLAT ? UNTESTED : PASSED, .mode = now == 11000 ? ALARM : OFF};
}

void bus_init(void)
{
    memset(reg, 0, sizeof reg);
    reg[1] = 0xf8;
    reg[6] = 1;
    reg[7] = 44;
    reg[9] = 5;
    reg[0x17] = 0x7a;
    reg[10] = scenario == WRONG_CELLS ? 0x80 : 0x40;
    reg[15] = 0x20;
    reg[17] = 0x40;
    reg[0x18] = 1;
    reg[0x1b] = 9;
    reg[0x1d] = 1;
    reg[0x31] = 1;
    reg[0x33] = 0xfe;
    reg[0x34] = 0x0c;
    reg[0x35] = 0x3a;
    reg[0x36] = 0x98;
    reg[0x3b] = reg[0x3d] = 0x1f;
    reg[0x3c] = reg[0x3e] = 0x40;
    reg[0x3f] = 2;
    reg[0x40] = 48;
    reg[0x10] = 0x30;
    reg[0x26] = 64;
    if(scenario==FLAT){reg[0x3b]=0x17;reg[0x3c]=0xd4;}
}

bool bus_read(int addr, uint8_t r, uint8_t *dst, size_t n)
{
    if (addr == 8) {
        assert(n == 1 && r < 2);
        *dst = r ? 0x48 : 0x44;
        return now != 11400;
    }
    assert(addr == 0x6b && r+n <= sizeof reg);
    if (scenario == LOST_BUS && now >= 1000) return false;
    if (now >= done && scenario != STALE) reg[0x2e] &= ~128;
    memcpy(dst, reg+r, n);
    if (r==0x26) reg[r]=0;
    return true;
}

bool bq_write(uint8_t *buf, size_t len)
{
    unsigned r = buf[0];
    assert(len == (r == 1 || r == 3 || r == 6 ? 3u : 2u));
    if (scenario == BAD_WRITE && r == 1) return true;
    if (scenario == UNGUARDED && r == 9) return true;
    // Never charge before the charger would stop by itself.
    if (r == 15 && (buf[1] & 32)) assert((reg[9]&0x7f) == 0x25 && reg[0x17] == 0xd2);
    if (r == 0x14 && !(buf[1] & 2)) assert(reg[7] == 35 && (buf[1] & 4));
    if (r == 6 && buf[2] > 35) assert(!(reg[0x14] & 2) && reg[5] == 106);
    memcpy(reg+r, buf+1, len-1);
    if (r == 0x10) {
        assert((reg[r]&63) == 13);
        reg[r] &= ~8;
        ++kicks;
    }
    if (r == 0x2e) {
        assert(reg[r] == 0xc0 && !(reg[0x2f] & 0xfc));
        done = now + 144;
    }
    assert(!(reg[0x12] & 0x40) && !(reg[0x11] & 6) && !(reg[9] & 64));
    return true;
}

void pause_ms(unsigned ms)
{
    assert(ms == 100 && report.failed && report.budget.floor && reset_count == 1);
    assert(scenario != NORMAL);
    if (scenario != LOST_BUS) assert(!(reg[15]&32) && reg[7] <= 35);
    if (scenario == STALLED) assert(kicks == 1 && now == 10000);
    longjmp(end, 1);
}

void xTaskDelayUntil(TickType_t *wake, TickType_t ticks)
{
    assert(ticks == 20 && *wake == now && !report.failed);
    assert(!report.sample.fault[0]);
    if (scenario == UNGUARDED) {
        assert(!(reg[15]&32) && !report.budget.charge && !report.sample.guarded);
        if (now >= 660) assert(report.sample.valid && reg[7] == 145);
        if (now == 10020) { assert(service == 2 && kicks == 2); longjmp(end, 1); }
        *wake += ticks;
        now += ticks;
        return;
    }
    if(scenario==FLAT && now>=660) {
        assert(reg[4]==12 && reg[8]==3 && (reg[15]&32));
        if(now==10020) longjmp(end,1);
        *wake += ticks;
        now += ticks;
        return;
    }
    assert(reg[1] == 0xfb && reg[2] == 62 && reg[3] == 0 && reg[4] == 60);
    assert(!(reg[0x18]&1) && !(reg[17]&64) && (reg[0x14]&36) == 36);
    if (scenario == STALE) {
        assert(!report.sample.valid && reg[7] <= 35 && !(reg[15]&32));
        *wake += ticks;
        now += ticks;
        return;
    }
    if (now >= 160) {
        assert(report.sample.ibat == -500 && report.sample.ibus == 256);
        assert(report.sample.bus == 15000 && report.sample.bat == (scenario==FLAT?6100:8000));
        assert(report.sample.ts == 560 && report.sample.sys == 8000);
    }
    if (now < 660 || now >= 11400) assert(reg[7] == 35 && !(reg[15]&32));
    else {
        assert(reg[7] == 145 && reg[5] == 106);
        assert(!!(reg[15]&32) == (now != 11000));
    }
    if (now == 11400) {
        assert(kicks == 2);
        reg[0x1b] = 0x29;
        reg[0x11] = 0x40;
        reg[0x18] = 1;
        // TI table 7-20: the watchdog resets ITERM and REG17, clears EN_CHG with this bit.
        reg[15] = reg[9] & 32 ? reg[15] & ~32 : reg[15] | 32;
        reg[9] = (reg[9] & 0x60) | 5;
        reg[0x17] = 0x7a;
    } else if (now == 11420) {
        assert(kicks == 3 && scenario == NORMAL && reg[0x17] == 0xd2 && reg[9] == 0x25);
        longjmp(end, 1);
    }
    *wake += ticks;
    now += ticks;
}

int main(void)
{
    for (scenario = NORMAL; scenario <= UNGUARDED; ++scenario) {
        kicks = reset_count = done = now = 0;
        if (!setjmp(end)) power_task(NULL);
    }
    puts("Charger register model passed, including six injected failures.");
}
