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
static enum { NORMAL, WRONG_CELLS, STALE, BAD_WRITE, LOST_BUS, STALLED, FLAT, UNGUARDED, GONE, SILENT, EXPANDER } scenario;
static uint8_t ext[32];
static unsigned learned, ext_lost, dc_mv, usb_mv;
static bool was_known;

uint64_t time_ms(void) { return now; }
TickType_t xTaskGetTickCount(void) { return now; }
bool loop_alive(void) { return scenario != STALLED; }
void bus_reset(void) { ++reset_count; }
void service_error(void) { assert(scenario == UNGUARDED || scenario >= SILENT); ++service; }
void post_power(Power p) { report = p; }
View snapshot(void)
{
    return (View){.rail = (now >= 1020 && now < 1100) || (now >= 6500 && now < 6920) ? 3450 : 0, .tested = scenario==FLAT ? UNTESTED : PASSED, .mode = now >= 10000 ? ALARM : OFF, .sounding = now == 11000 && scenario != GONE};
}

void bus_init(void)
{
    if (scenario == EXPANDER && now) return;
    memset(reg, 0, sizeof reg);
    reg[1] = 0xf8;
    reg[6] = 1;
    reg[7] = 44;
    reg[9] = 5;
    reg[0x17] = 0x7a;
    reg[10] = scenario == WRONG_CELLS ? 0x80 : 0x40;
    reg[14] = 0x3d;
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

bool board_known(void) { return was_known; }
void board_learn(void) { ++learned; was_known = true; }
bool ext_read(uint8_t r, uint8_t *v)
{
    if (scenario != EXPANDER || ext_lost) return false;
    *v = r ? r == 13 ? 32 : ext[r] : 0x81;
    return true;
}
bool ext_write(uint8_t r, uint8_t v)
{
    if (scenario != EXPANDER || ext_lost) return false;
    // CE goes high before it becomes an output, and both supplies never go together.
    if (r == 7) assert(ext[11] & 16 && ext[9] == 12);
    if (r == 5) assert(ext[7] == 28);
    if (r == 11) assert((v & 12) != 12 && !(v & ~28));
    if (r == 11 && !(v & 16)) assert(reg[15] & 32);
    ext[r] = v;
    return true;
}
bool ext_adc(int ch, int *code)
{
    if (!ext_write(17, ch)) return false;
    *code = (ch == 0 ? dc_mv : ch == 1 ? usb_mv : ch == 7 ? 2000 : 0) * 4096 / 11 / 3300;
    return true;
}

bool bus_read(int addr, uint8_t r, uint8_t *dst, size_t n)
{
    if (addr == 8) {
        assert(n == 1 && r < 2);
        *dst = r ? 0x48 : 0x44;
        return now != 11400 || scenario == GONE;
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
    if (scenario == EXPANDER) { assert(ms == 100 && now < 30000); now += 100; return; }
    if (scenario == WRONG_CELLS) assert(!now);
    assert(ms == 100 && report.failed && report.budget.floor && reset_count == 1);
    assert(scenario != NORMAL);
    if (scenario != LOST_BUS) assert(!(reg[15]&32) && reg[7] <= 35);
    if (scenario == STALLED) assert(kicks == 1 && now == 10000);
    longjmp(end, 1);
}

void xTaskDelayUntil(TickType_t *wake, TickType_t ticks)
{
    if (scenario == SILENT) {
        // A known revision B whose U13 never answered since the start.
        if (now == 1000) { assert(service == 1 && report.sample.rev_b && report.sample.feed == NEITHER && report.sample.bell == 2000 && !(reg[15]&32)); longjmp(end, 1); }
        *wake += ticks;
        now += ticks;
        return;
    }
    if (scenario == GONE) {
        // The pack is pulled out, and the charger holds BAT up as if it were there.
        bool charging = reg[15] & 32, sink = reg[15] & 64;
        assert(!(charging && sink) && !report.failed && (!now || reg[7] == (now < 520 ? 35 : 145) || now < 700));
        if (now == 1000) assert(charging && (reg[14]&6) == 4 && report.budget.pack);
        if (now == 60000) assert(charging);
        if (now == 61000) { assert(sink && !charging); reg[0x3b] = 9; reg[0x3c] = 0xc4; }   // 2.5 V
        if (now == 63000) { assert(!sink && !charging && report.sample.bat == 2500 && !report.budget.pack); }
        if (now == 91000) assert(!charging);
        if (now == 94000) { assert(charging && (reg[14]&6) == 6 && reg[4] == 12 && reg[8] == 3); reg[0x3b] = 0x21; reg[0x3c] = 0xfc; reg[0x26] = 32; }  // 8.7 V
        if (now == 94100) { assert(sink && !charging && report.sample.bat == 2500 && !report.sample.fault[0]); reg[0x3b] = 9; reg[0x3c] = 0xc4; }
        if (now == 96000) { assert(!sink && !charging && report.sample.bat == 2500); longjmp(end, 1); }
        *wake += ticks;
        now += ticks;
        return;
    }
    if (scenario == EXPANDER) {
        static unsigned step;
        assert(ticks == 20);
        if (!now) step = 0;
        bool charging = reg[15] & 32;
        assert(charging == !(ext[11] & 16) || ext_lost);          // CE follows EN_CHG
        if (now == 1000) { assert(step++ == 0 && learned == 1 && charging && reg[7] == 145 && (ext[11]&12) == 4 && report.sample.feed == USB && report.sample.wall && report.sample.bell/100 == 19); dc_mv = 11300; }
        if (now == 1060) assert(report.sample.bell/10 == 208);    // against the rail as it is
        if (now == 1400) assert((ext[11]&12) == 4);               // not trusted yet
        if (now == 1560) assert(!(ext[11]&12));                   // both on while it takes over
        if (now == 1700) { assert((ext[11]&12) == 8 && report.sample.feed == ADAPTER && reg[7] == 35); reg[0x35] = 0x2f; reg[0x36] = 0xa8; }
        if (now == 2400) assert(reg[7] == 160 && reg[5] == 106);
        if (now == 6500) dc_mv = 10000;                          // 10.4 V against a rail of 3.45 V
        if (now == 6900) { assert(report.sample.feed == ADAPTER); dc_mv = 11300; }
        if (now == 7000) { assert(charging); reg[0x1f] = 1; }    // too hot, says the charger
        if (now == 7100) { assert(!charging); reg[0x1f] = 0; }
        if (now == 8000) { assert(charging); dc_mv = 0; }
        if (now == 8020) { assert((ext[11]&12) == 4 && reg[7] == 35 && !charging); reg[0x35] = 0x3a; reg[0x36] = 0x98; }
        if (now == 9000) { assert(reg[7] == 145); ext[5] = 0; }   // U13 had a brown-out
        if (now == 9400) { assert(ext[5] == 124 && !service && reset_count == 1); ext_lost = 1; }
        if (now == 9800) { assert(service && report.sample.rev_b && report.sample.feed == NEITHER && !report.failed); assert(reg[7] == 35 && !(reg[15]&32)); ext_lost = 0; }
        if (now == 24000) { assert(ext[5] == 124 && report.sample.feed == USB && !(ext[11]&16)); dc_mv = 11300; }
        if (now == 25000) { assert((ext[11]&12) == 8 && !report.sample.wrong); reg[0x1b] = 0; }  // nothing behind U11
        if (now == 26600) { assert((ext[11]&12) == 4 && report.sample.feed == USB && report.sample.wrong); dc_mv = 0; reg[0x1b] = 9; reg[0x3b] = reg[0x3c] = 0; }
        // No pack: the adapter counts, and USB stays on beside it.
        if (now == 26700) dc_mv = 11300;
        if (now == 28000) { assert(!(ext[11]&12) && report.sample.feed == ADAPTER && reg[7] == 145 && reg[5] == 106); longjmp(end, 1); }
        *wake += ticks;
        now += ticks;
        return;
    }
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
        assert(reg[4]==12 && reg[8]==3 && (reg[15]&32) && (reg[14]&6)==6);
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
    for (scenario = NORMAL; scenario <= EXPANDER; ++scenario) {
        kicks = reset_count = done = now = service = 0;
        was_known = scenario == SILENT;
        ext_lost = dc_mv = learned = 0;
        usb_mv = 15000;
        memset(ext, 0, sizeof ext);
        if (!setjmp(end)) power_task(NULL);
    }
    puts("Charger register model passed, including six injected failures and revision B.");
}
