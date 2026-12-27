#include "rules.h"

int median(int a[9])
{
    for (int i = 1; i < 9; ++i) {
        int x = a[i], j = i;
        while (j && a[j-1] > x) {
            a[j] = a[j-1];
            --j;
        }
        a[j] = x;
    }
    return a[4];
}

Line classify(int mv, int rail)
{
    if (rail < 3100 || rail > 3480 || mv < 0 || mv > 2900) return INVALID;
    int v = (mv * 3300 + rail / 2) / rail;
    if (v <= 750) return SHORTED;
    if (v >= 950 && v <= 1430) return CLOSED;
    if (v >= 1550 && v <= 2040) return OPEN;
    if (v >= 2230 && v <= 2900) return CUT;
    return UNKNOWN;
}

Line filter(Filter *f, Line value, uint64_t now)
{
    if (!f->changing) {
        f->changing = true;
        f->changed = now;
    }
    if (value != f->last) f->streak = 0;
    f->last = value;
    if (f->streak < 3) ++f->streak;
    if (value != UNKNOWN && f->streak == 3) {
        f->stable = value;
        f->changing = false;
    } else if (now - f->changed >= 500) {
        f->stable = INVALID;
    }
    return f->stable;
}

Action sense(const Zone *z, Line line, bool available, bool home)
{
    if (z->kind == UNUSED) return TICK;
    if (line == SHORTED || line == CUT || line == INVALID) return TAMPER;
    if (line != OPEN) return TICK;
    if (z->kind == ALWAYS) return ROUND_CLOCK;
    if ((home && !z->home) || (z->kind == MOTION && !available)) return TICK;
    return z->delay ? DELAYED : INSTANT;
}
