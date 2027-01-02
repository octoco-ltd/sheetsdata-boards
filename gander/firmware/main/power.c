#include "rules.h"

static const Limit safe = {350, 43};

// Revision A: nothing on the board says which input feeds IN. HUSB238 register information
// pp3–4, tables 2–3, says what USB agreed to, and BQ25798 measures IN.
Limit contract(const Sample *s, bool held)
{
    if (!s->valid || (s->status & 9) != 9) return safe;
    unsigned response = (s->pd1 >> 3) & 7;
    unsigned v = s->pd0 >> 4, i = s->pd0 & 15;
    if (s->rev_b && !s->deaf) {
        // Measured before U11, so only the drop to IN is left: 0.25 ohm and the fuse.
        // Without a pack USB stays on beside the adapter (charger.c), and its 15 V then feed IN.
        bool both = s->bat < 6600;
        if (s->feed == ADAPTER)
            return s->bus >= 10200 && s->bus <= (both ? 15750 : 14600) ? (Limit){both ? 1450 : 1600, 106} : safe;
        if (s->feed != USB) return safe;
    } else if ((s->dc_only || s->deaf) && s->bus >= (held ? 10800 : 11000) && s->bus <= 13800) {
        // USB chip silent: no USB power, so the adapter carries it.
        if (!s->usb) return (Limit){1600, 106};
        // USB at 12 V or more may be the one that feeds IN. It has to allow 1.5 A too.
        return v > 4 || (v >= 3 && (response != 1 || i < 4)) ? safe : (Limit){1450, 106};
    }
    if (!s->usb || !(s->pd1 & 64)) return safe;

    bool five = s->bus >= 4400 && s->bus <= 5500;
    if (!response && !s->pd0 && (s->pd1 & 4) && five) {
        const unsigned ceilings[] = {350, 1450, 1850, 1850};
        return (Limit){ceilings[s->pd1 & 3], 43};
    }
    if (response != 1 || i < 4) return safe;
    if (v == 1 && five) return (Limit){i >= 6 ? 1850 : 1450, 43};
    if (s->pd1 & 4) return safe;
    if (v == 2 && s->bus >= 8100 && s->bus <= 9900) return (Limit){1450, 76};
    // A long cable loses up to 0.8 V between 0.35 A and 1.45 A.
    if ((v == 3 && s->bus >= 10800 && s->bus <= 13200) ||
        (v == 4 && s->bus >= (held ? 12600 : 13400) && s->bus <= 15750)) return (Limit){1450, 106};
    return safe;
}

// TS code = 1024 × TS/REGN with 6.34 kΩ above and 36.5 kΩ beside the bead,
// Vishay NTCLE100E3 p4, material A. The temperatures are nominal. Bead (5 %),
// B value and resistors (1 %) together move them by up to 2.6 °C.
static uint8_t warmth(uint8_t was, const Sample *s)
{
    if (s->ts >= 840 || s->ts <= 90) return NO_SENSOR; // open 872, short 0
    if (s->ts <= (was == HOT ? 370 : 355) || s->ts_status & 1) return HOT;    // 49 °C, back at 47 °C
    if (s->ts >= (was == COLD ? 737 : 750) || s->ts_status & 8) return COLD;  // 0 °C, back at 2 °C
    return FINE;
}

// The charger can't say whether there is a pack. With charging on and no pack it holds BAT
// up itself. With charging off BAT falls to about 2.5 V (BQ25798 p33). A pack whose
// protection has tripped looks like none until a current flows into it. So:
//
// SINK: charging stays off and the charger draws 30 mA out of BAT for a second. A pack
// doesn't notice. Two capacitors are empty at once. This is done when charging is on and
// nothing has flowed into the pack for a minute, and then every quarter of an hour.
//
// WAKE: BAT is low. Charge slowly for five seconds. Only a pack takes 50 mA or more. Without
// one it is the 30 mA that the charger drains itself on overvoltage. If current flows, go on
// until the pack is back at 5.8 V. If not, empty the line and try again later.
//
// A pack that turns out to be full rests until it is down at 8.1 V. With charging off a pulled
// plug shows at once. If BAT jumps while a pack is there, its protection has stopped the charge
// because one cell is full. Leave it alone for a while.
//
// Until the answer is there, bat stays what it was before the question.
void find_pack(Pack *p, Sample *s, const Budget *was, bool alarm, uint64_t now)
{
    enum { PAUSE = 900000, HOUR = 3600000, WHOLE_DAY = 86400000 };
    s->bat = s->raw;
    s->look = REST;
    if (!s->valid || !was->mains) {
        *p = (Pack){.flow = now, .low = now};
        return;
    }
    bool flows = s->ibat >= 50, over = (s->fault[0] & 32) || (s->fault[1] & 64);
    uint8_t next = p->look;
    if (p->look == REST) {
        if (s->raw < 8100) p->full = false;
        bool quiet = was->charge || p->full;
        if (flows || !quiet || s->expired) p->flow = now;
        if (s->raw >= 5800 || !was->qualified || was->outside || alarm) p->low = now;
        if ((was->charge && over) || (quiet && !alarm && now >= p->probe && now - p->flow >= 60000)) next = SINK;
        else if (now >= p->wake && now - p->low >= 30000) {
            next = WAKE;
            p->masked = p->woke = true;
            p->before = s->raw;
        }
        p->began = now;
        p->over = over;
    } else if (p->look == SINK) {
        if (s->at >= p->since + 700) {
            next = REST;
            p->masked = false;
            p->flow = p->low = now;
            p->probe = now + PAUSE;
            if (p->woke) p->wake = now + (now - p->began >= HOUR ? WHOLE_DAY : PAUSE);
            p->woke = false;
            p->full = s->raw >= (p->full ? 8100 : 8150);
            if (p->over && s->raw >= 5800) p->hold = now + PAUSE;
        }
    } else {
        if (flows && s->at >= p->since + 2500) {
            p->masked = false;
            p->flow = now;
        }
        p->over = over;
        if (over) next = SINK;
        else if (!p->masked && s->raw >= 5800) next = REST;
        else if (alarm || now - p->since >= 2*HOUR ||
                 (p->masked ? now - p->since >= 5000 : now - p->flow >= 3000)) next = SINK;
    }
    if (next != p->look) p->since = now;
    p->look = s->look = next;
    if (next == REST && (now < p->hold || p->full)) s->look = HOLD;
    if (next != REST) {
        // What the question itself brings about is no fault.
        s->fault[0] &= ~32;
        s->fault[1] &= ~64;
    }
    if (p->masked) s->bat = p->before;
}

Budget budget(Supply *p, const Sample *s, uint64_t now, bool alarm, uint8_t tested)
{
    Budget b = {.limit = safe, .floor = true, .deficit = true};
    if (!s->valid || now - s->at > 450) {
        *p = (Supply){0};
        return b;
    }
    b.mains = (s->status & 9) == 9;
    b.floor = s->sys > 0 && s->sys < 5800;
    b.low = s->bat < 7000;
    b.pack = s->bat >= 6600 && s->bat <= 8455;
    b.warmth = p->warmth = warmth(p->warmth, s);
    // Charge from 10 to 42 °C, at most 44.4 °C with every tolerance. Come back 2 °C inside.
    p->outside = s->ts < (p->outside ? 433 : 415) || s->ts > (p->outside ? 672 : 685);
    b.outside = p->outside;
    // Above 37 °C the charger itself lowers voltage and current. That may go on.
    // No battery (32) is what a wake call is for.
    bool temperature = !b.outside && !(s->ts_status & ~(s->look == WAKE ? 38 : 6));
    Limit proposed = contract(s, p->held);
    bool droop = s->status & 0xc0;
    // Too much voltage at BAT or SYS is the pack being pulled. It ends the charge, not the supply.
    bool sane = b.mains && s->sys >= 5800 && !b.floor && !(s->fault[0] & ~32) && !(s->fault[1] & ~64) &&
                !(s->status & 0x60) && proposed.ma > 350;
    // While the adapter feeds the board, neither USB's offer nor a pulled pack starts this afresh.
    uint32_t key = s->feed == ADAPTER ? ADAPTER : ((uint32_t)s->pd0 << 24) | (s->pd1 << 16) | proposed.ma;
    if (!sane || key != p->source) {
        // Without a pack even half a second at 350 mA would be a power cut.
        if (!(sane && p->held && s->bat < 6600)) p->since = now;
        p->source = sane ? key : 0;
    }
    if (!b.mains || droop || !sane) {
        p->good_since = now;
        if (!droop || !p->dip_since) {
            p->dip_since = now;
            p->baseline = s->bat;
        }
        if (!b.mains || !sane ||
            (now - p->dip_since >= 1000 && s->bat < p->baseline - 20)) p->deficit = true;
    } else {
        p->dip_since = 0;
        if (now - p->good_since >= 5000) p->deficit = false;
    }
    b.deficit = p->deficit;
    b.qualified = p->held = sane && now - p->since >= 500;
    if (b.qualified) b.limit = proposed;
    // POWER watch 5.02 W, charge 4.98 W. Reserve conversion and transient margin. That needs
    // 12 V or more. 9 V, or 5 V at 1.85 A, still give 1 W for a slow charge. 5 V at 1.45 A do not.
    int power = s->bus * b.limit.ma;
    b.weak = !b.qualified || power >= 15000000 ? 0 : power >= 8000000 ? 1 : 2;
    b.slow = tested != PASSED || b.low || b.weak;
    // A pack that failed its test gets so far that a second test means something.
    b.charge = b.qualified && !b.deficit && !alarm && !droop && temperature && s->guarded &&
               !s->fault[0] && !s->fault[1] &&
               (s->look == WAKE || (s->look == REST && s->bat >= 5800 && s->bat <= 8455)) &&
               (tested != FAILED || s->bat < 7800) &&
               b.weak < 2 && s->ibus >= 0 && s->ibus < b.limit.ma;
    return b;
}
