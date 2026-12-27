#include "rules.h"

void indications(View *v, uint64_t now, bool confirm)
{
    unsigned t = now % 2000;
    int flashes = v->trouble ? 3 : v->limited ? 2 : v->mains ? 0 : 1;
    v->power_led = !flashes || (t / 200 < (unsigned)flashes && t % 200 < 100);
    v->arm_led = v->mode == ALARM ? t % 250 < 125 :
                 v->setup ? t < 1000 : v->mode != OFF;
    v->chirp = confirm || (v->mode == ENTRY && t % 500 < 100) ||
               (v->mode == EXITING && t % 1000 < 80) ||
               (v->mode == ALARM && t < 500) ||
               ((v->trouble || v->tamper) && now % 10000 < 100);
}

// Logical time advances across CPU resets via the RTC. Charge the outstanding
// minute on a cold boot, where there is no way to measure the time off.
uint64_t resume_clock(const Journal *j, uint64_t rtc, bool warm)
{
    if (warm && j->rtc && rtc >= j->rtc) return j->clock + rtc - j->rtc;
    return j->clock + (j->until > j->clock ? 60000 : 0);
}

bool siren_window(Journal *j, bool new_event, uint64_t now)
{
    if (j->panel.mode != ALARM) {
        j->until = j->quiet = 0;
        return false;
    }
    if (!j->until) {
        j->until = now + 900000;
        j->quiet = j->until;
    } else if (new_event && now >= j->until) {
        if (now >= j->quiet + 600000) {
            for (unsigned i = 0; i < 4; ++i) {
                if (j->repeats[i] && now < j->repeats[i] + 86400000) continue;
                j->repeats[i] = now;
                j->until = now + 300000;
                break;
            }
        }
        j->quiet = j->until;
    }
    return now < j->until;
}
