#include "rules.h"

static const Limit safe = {350, 43};

Limit contract(const Sample *s)
{
    if (!s->valid || (s->status & 9) != 9) return safe;
    bool dc = s->bus >= 11300 && s->bus <= 13800;
    if (s->dc_only && dc && !s->usb) return (Limit){1600, 106};
    if (!s->usb || !(s->pd1 & 64)) return safe;

    // HUSB238 register information pp3–4, tables 2–3.
    unsigned response = (s->pd1 >> 3) & 7;
    unsigned v = s->pd0 >> 4, i = s->pd0 & 15;
    bool five = s->bus >= 4400 && s->bus <= 5500;
    if (!response && !s->pd0 && (s->pd1 & 4) && five) {
        const unsigned ceilings[] = {350, 1450, 1850, 1850};
        return (Limit){ceilings[s->pd1 & 3], 43};
    }
    if (response != 1 || i < 4) return safe;
    if (v == 1 && five) return (Limit){i >= 6 ? 1850 : 1450, 43};
    if (s->pd1 & 4) return safe;
    if (v == 2 && s->bus >= 8100 && s->bus <= 9900) return (Limit){1450, 76};
    if ((v == 3 && s->bus >= 10800 && s->bus <= 13200) ||
        (v == 4 && s->bus >= 13900 && s->bus <= 15750)) return (Limit){1450, 106};
    return safe;
}

Budget budget(Supply *p, const Sample *s, uint64_t now, bool alarm, bool proven)
{
    Budget b = {.limit = safe, .floor = true, .deficit = true};
    if (!s->valid || now - s->at > 450) {
        *p = (Supply){0};
        return b;
    }
    b.mains = (s->status & 9) == 9;
    b.floor = s->sys > 0 && s->sys < 5800;
    b.low = s->bat < 7000;
    // Vishay NTCLE100E3 pp2,4. Narrower than nominal 10–35 C for bead tolerance.
    b.pack = s->bat >= 6600 && s->bat <= 8455;
    bool temperature = s->ts >= 500 && s->ts <= 654 &&
             !s->ts_status;
    Limit proposed = contract(s);
    bool droop = s->status & 0xc0;
    bool sane = b.mains && s->sys >= 5800 && !b.floor && !s->fault[0] && !s->fault[1] &&
                !(s->status & 0x60) && proposed.ma > 350;
    uint32_t key = ((uint32_t)s->pd0 << 24) | (s->pd1 << 16) | proposed.ma;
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
    b.qualified = sane && now - p->since >= 500;
    if (b.qualified) b.limit = proposed;
    // POWER watch 5.02 W, charge 4.98 W. Reserve conversion and transient margin.
    b.slow = !proven || b.low;
    b.charge = b.qualified && !b.deficit && !alarm && !droop && temperature &&
               ((proven && b.pack) || (s->bat >= 5800 && s->bat < 7200)) &&
               s->bus * b.limit.ma >= 14000000 && s->ibus >= 0 && s->ibus < b.limit.ma;
    return b;
}
