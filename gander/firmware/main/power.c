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
    bool temperature = !b.outside && !(s->ts_status & ~6);
    Limit proposed = contract(s, p->held);
    bool droop = s->status & 0xc0;
    bool sane = b.mains && s->sys >= 5800 && !b.floor && !s->fault[0] && !s->fault[1] &&
                !(s->status & 0x60) && proposed.ma > 350;
    // While the adapter feeds the board, neither USB's offer nor a pulled pack starts this afresh.
    uint32_t key = s->feed == ADAPTER ? ADAPTER : ((uint32_t)s->pd0 << 24) | (s->pd1 << 16) | proposed.ma;
    if (!sane || key != p->source) {
        p->source = sane ? key : 0;
        p->since = now;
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
    // POWER watch 5.02 W, charge 4.98 W. Reserve conversion and transient margin.
    b.slow = tested != PASSED || b.low;
    // A pack that failed its test only gets back out of deep discharge.
    b.charge = b.qualified && !b.deficit && !alarm && !droop && temperature && s->guarded &&
               s->bat >= 5800 && s->bat <= 8455 && (tested != FAILED || s->bat < 7200) &&
               s->bus * b.limit.ma >= 14000000 && s->ibus >= 0 && s->ibus < b.limit.ma;
    return b;
}
