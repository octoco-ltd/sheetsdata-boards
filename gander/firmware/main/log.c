#include "rules.h"
#include <string.h>

// Compact on removal. The guard is the only mutator. Reserve separate capacity
// for both kinds of emergency even when one kind floods the queue.
static int rank(unsigned reason)
{
    return reason == TRIGGER ? 0 : reason == SABOTAGE ? 1 : 2;
}

const Event *priority(const Journal *j)
{
    const Event *best = NULL;
    for (unsigned i = 0; i < j->count; ++i) {
        const Event *e = &j->events[i];
        if (!best || e->reason == TRIGGER || rank(e->reason) < rank(best->reason)) best = e;
    }
    if (best && best->reason == TRIGGER && j->first_alarm)
        for (unsigned i = 0; i < j->count; ++i)
            if (j->events[i].seq == j->first_alarm && j->events[i].zone == best->zone)
                return &j->events[i];
    return best;
}

bool acknowledge(Journal *j, uint32_t seq)
{
    for (unsigned i = 0; i < j->count; ++i) {
        if (j->events[i].seq != seq) continue;
        if (j->first_alarm == seq) j->first_alarm = 0;
        --j->count;
        memmove(j->events+i, j->events+i+1, (j->count-i)*sizeof(Event));
        return true;
    }
    return false;
}

void record(Journal *j, Reason why, unsigned zone, const View *v)
{
    int group = rank(why);
    unsigned count = 0, limit = group == 2 ? 40 : 12;
    uint32_t oldest = 0;
    for (unsigned i = 0; i < j->count; ++i) {
        Event *old = &j->events[i];
        if (rank(old->reason) != group) continue;
        ++count;
        if (old->seq == j->first_alarm) continue;
        if (!oldest) oldest = old->seq;
        if (old->reason == why && old->zone == zone) {
            acknowledge(j, old->seq);
            --count;
            break;
        }
    }
    if (count >= limit || j->count == QUEUE_SIZE) {
        j->overflow = true;
        acknowledge(j, oldest ? oldest : j->events[0].seq);
    }
    if (!++j->sequence) ++j->sequence;
    Event e = {.seq = j->sequence, .reason = why, .zone = zone, .mode = v->mode,
               .battery = v->bat, .flags = v->mains | v->low << 1 | v->trouble << 2};
    if (why == TRIGGER && !j->first_alarm) j->first_alarm = e.seq;
    j->events[j->count++] = e;
    j->history[j->cursor++ % 16] = e;
}
