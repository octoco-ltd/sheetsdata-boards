#include "rules.h"

bool guarded(Mode state)
{
    return state == AWAY || state == HOME || state == ENTRY;
}

static void trigger(Machine *m, unsigned zone)
{
    if (m->panel.mode == ALARM) return;
    if (m->panel.mode != ENTRY || zone) m->panel.trigger = zone;
    m->panel.mode = ALARM;
    m->panel.spent = 0;
    m->test = 0;
}

void step(Machine *m, const Settings *s, Action a, unsigned zone, bool ready, uint64_t now)
{
    Panel *p = &m->panel;
    if (!ready || now >= m->gate) m->gate = 0;
    if (!ready || now >= m->light) m->light = 0;
    if (now >= m->test) m->test = 0;
    switch (a) {
    case RESET:
        m->test = m->gate = m->light = 0;
        m->deadline = now;
        return;
    case DISARM:
        p->mode = OFF;
        p->home = false;
        m->test = 0;
        return;
    case ARM_AWAY:
    case ARM_HOME:
        if (p->mode == OFF && ready) {
            p->mode = EXITING;
            p->home = a == ARM_HOME;
            m->deadline = now + s->exit_s * 1000u;
            m->test = 0;
        }
        break;
    case ROUND_CLOCK:
        trigger(m, zone);
        break;
    case TAMPER:
        if (p->mode == EXITING || guarded(p->mode)) trigger(m, zone);
        break;
    case INSTANT:
        if (guarded(p->mode)) trigger(m, zone);
        break;
    case DELAYED:
        if (p->mode == AWAY || p->mode == HOME) {
            p->mode = ENTRY;
            p->trigger = zone;
            m->deadline = now + s->entry_s * 1000u;
        }
        break;
    case GATE:
        if (ready && !m->gate) m->gate = now + s->gate_ms;
        break;
    case LIGHT_ON:
        if (ready && !m->light) m->light = now + 3600000;
        break;
    case LIGHT_OFF:
        m->light = 0;
        break;
    case TEST_BELL:
        if (ready && p->mode == OFF && !m->test) m->test = now + 1000;
        break;
    case CLEAR: case DETAILS: case USB_ON: case USB_OFF:
    case DENIED:
    case TICK:
        break;
    }
    if (now >= m->deadline) {
        if (p->mode == EXITING) p->mode = p->home ? HOME : AWAY;
        if (p->mode == ENTRY) trigger(m, 0);
    }
}

bool bell_allowed(const Machine *m, uint64_t now)
{
    return (m->panel.mode == ALARM && m->panel.spent < 15) ||
           (m->panel.mode == OFF && now < m->test);
}
