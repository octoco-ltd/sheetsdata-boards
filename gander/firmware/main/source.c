#include "rules.h"

// Revision B measures the 12 V terminals and the USB socket before their
// switches. U11 and U10 keep current from flowing back, so both may be on.
// The adapter is taken first: it is wired in for good, a USB cable often is not.
//
// v holds three readings of the 12 V terminals, about 2 and 3 ms apart. On an
// alternating voltage of 50 or 60 Hz they cannot all agree.
//
// fed: the charger sees a supply behind the switches.
Feed choose(Adapter *a, const int v[3], int usb, bool fed, uint64_t now)
{
    int lo = v[0], hi = v[0];
    for (int i = 1; i < 3; ++i) {
        if (v[i] < lo) lo = v[i];
        if (v[i] > hi) hi = v[i];
    }
    bool steady = hi - lo <= 600;
    // U11 opens at 10.9 V at the latest and lets go at 10.0 V. These readings are up to
    // 2.5 % off. A small adapter is held near 10.9 V here by the charger, and stays.
    if (lo < 3000 || (fed && usb < 3000)) a->dead = false;
    // Unplugged for five seconds: what comes next starts afresh.
    if (lo >= 3000) a->seen = now;
    else if (now - a->seen >= 5000) { a->falls = 0; a->rest = 0; }
    if (a->ok && now - a->fell >= 600000) a->falls = 0;
    bool rests = now < a->rest && usb >= 4000;
    bool good = steady && !a->dead && !a->wrong && !rests &&
                lo >= (a->ok ? 10200 : 11000) && hi <= (a->ok ? 14600 : 14300);
    // A siren that starts can pull the line down for a moment. It takes three poor passes in a row.
    if (good) a->poor = 0;
    else if (a->ok && !a->dead && lo >= 8000 && hi <= 14600 && ++a->poor < 3) good = true;
    if (!good) {
        // Three times taken and lost, never good for ten minutes: too weak, or a loose wire.
        // USB takes over for an hour if it is there.
        if (a->ok) {
            if (a->falls < 3) ++a->falls;
            a->fell = now;
            if (a->falls == 3) a->rest = now + 3600000;
        }
        a->ok = false;
        a->since = now;
    } else if (now - a->since >= 500) a->ok = true;
    // One odd reading is a plug going in. Ten are the wrong supply. A mains wave
    // can hide in its negative half for a while, so ask for a quiet minute.
    if (hi - lo > 2000 || hi > 15500) {
        if (a->odd < 10) ++a->odd;
        a->last = now;
    } else if (now - a->last >= 60000) a->odd = 0;
    a->wrong = a->odd >= 10;
    // A 9 V or a 15 V adapter does no harm. Ten seconds of it deserve a message.
    if (good || lo < 3000) a->fits = now;
    a->outside = now - a->fits >= 10000;
    // 12 V at the terminals and none behind U11: USB comes back. Trying again would
    // cut the power each time, so that waits for the adapter to be unplugged.
    if (!a->ok || fed) a->lit = now;
    else if (now - a->lit >= 1500) {
        a->dead = true;
        a->ok = false;
        a->since = now;
    }
    if (!a->ok) a->both = now;
    return a->ok ? ADAPTER : usb >= 4000 ? USB : NEITHER;
}

// Bits for U13: 4 switches the adapter off, 8 switches USB off. Never both.
uint8_t switches(const Adapter *a, Feed feed, uint64_t now)
{
    if (a->wrong) return 4;
    if (feed == USB) return 4;
    // Let the adapter take over before USB goes.
    return feed == ADAPTER && now - a->both >= 100 ? 8 : 0;
}

// Revision B also sees the voltage at the siren. With the siren off the two
// resistors there hold the line near 2 V. A cut lets it rise, a short pulls it down.
// A siren that draws a little at 2 V pulls it down too: 400 mV allows for 420 ohm.
// Once reported, the line has to come back a little further, or a fault on the limit chatters.
bool siren_wire(const Sample *s, bool on, bool fault, bool cut)
{
    if (!s->valid || !s->rev_b) return fault;
    return fault || (on ? s->bell < 8000 : s->bell > (cut ? 5500 : 6000) || s->bell < (cut ? 500 : 400));
}
