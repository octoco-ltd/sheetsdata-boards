#include "app.h"
#include "esp_mac.h"
#include "esp_rtc_time.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

char device[13];
static QueueHandle_t commands, receipts, views, samples;
static atomic_bool test_start, disarm;
static atomic_uchar service; // 2 just reported, 1 known, 0 none
static uint64_t aux_retry, usb_end, triple, origin, healthy, fault_since;
static bool aux_fault, bus_fault, bell_fault;
static unsigned faults;
static atomic_uint heartbeat;
static Journal journal;
static Machine machine;
static View view;
static Power power;
static uint64_t pair_end, confirm_end, aux_start, bell_change;
static bool storage_ok, cold; // cold: this start began without power
static const uint64_t day = 86400000;

uint64_t time_ms(void) { return esp_timer_get_time() / 1000; }
uint64_t logical_ms(void) { return origin + time_ms(); }
void pause_ms(unsigned ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }
void service_error(void) { atomic_store(&service, 2); }
static atomic_uchar part;
void part_error(uint8_t which) { atomic_store(&part, which); service_error(); }
bool loop_alive(void) { return (uint32_t)time_ms() - atomic_load(&heartbeat) < 200; }
bool request(Action a)
{
    if (a == DISARM) {
        atomic_store(&disarm, true);
        return true;
    }
    return xQueueSend(commands, &a, 0) == pdTRUE;
}
void delivery(uint32_t seq) { xQueueSend(receipts, &seq, 0); }
void post_power(Power p) { xQueueOverwrite(samples, &p); }

View snapshot(void)
{
    View v = {0};
    xQueuePeek(views, &v, 0);
    return v;
}

static void pairing(uint64_t now, bool pressed)
{
    static uint64_t start;
    static bool released;
    if (!pressed) released = true;
    // The memory was unreadable at the start: there is an alarm, and no code to end it.
    bool lost = !settings.port && machine.panel.mode == ALARM;
    if (!pressed || !released || (machine.panel.mode != OFF && !lost)) start = 0;
    else if (!start) start = now;
    else if (lost) {
        if (now - start >= 5000) {
            atomic_store(&disarm, true);
            released = false;
        }
    }
    else if (now - start >= 5000 && unit_key[0]) {
        // The first setup stays open until its settings are saved.
        pair_end = settings.port ? now + 600000 : UINT64_MAX;
        released = false;
    }
    if (machine.panel.mode != OFF) pair_end = 0;
    view.setup = now < pair_end;
}

bool begin_test(void)
{
    View v = snapshot();
    if (!v.setup || v.mode != OFF || !settings.port || !v.pack || v.mains ||
        v.bat < 7600 || v.low || v.testing || v.bell || v.cut) return false;
    atomic_store(&test_start, true);
    return true;
}

static void pack_check(uint64_t now)
{
    static uint64_t start;
    static int baseline;
    static uint8_t before;
    static bool loaded, rang;
    if (atomic_exchange(&test_start, false) && view.setup && !view.mains && view.pack) {
        start = now;
        baseline = view.bat;
        loaded = rang = false;
        view.small = 0;
        // Failed until proven, in case the panel goes down with a bad battery.
        before = journal.pack_test;
        journal.pack_test = FAILED;
        step(&machine, &settings, TEST_BELL, 0, true, now);
    }
    if (start) {
        if (view.mains || !view.setup) {
            journal.pack_test = before; // broken off, so it says nothing
            start = 0;
        } else if (now - start >= 3000 && !loaded) {
            // A small siren, or one that stayed silent over another fault, says nothing about the battery.
            journal.pack_test = before;
            view.small = rang ? 1 : 2;
            start = 0;
        } else if (!view.pack || view.low || view.cut || bell_fault ||
                   baseline - view.bat > settings.sag_mv) start = 0;
        else if (now - start >= 3000) {
            if (baseline - view.bat <= settings.recovery_mv) {
                journal.pack_test = PASSED;
                journal.due = origin + now + 30*day;
                journal.reminded = 0;
            }
            start = 0;
        } else if (now - start >= 500 && view.bell) {
            rang = true;
            // 0.15 A at 12 V and the board itself.
            if (view.ibat <= -250) loaded = true;
        }
    }
    view.testing = start != 0;
    // Unplugged or run flat. Whatever comes next needs its own test.
    if (!start && power.sample.valid && (view.bat < 6000 || view.bat > 8500) &&
        (view.mains || journal.pack_test != FAILED)) journal.pack_test = UNTESTED;
    view.tested = start ? before : journal.pack_test;
    view.proof = view.tested == PASSED;
    uint64_t left = journal.due > origin + now ? journal.due - origin - now : 0;
    view.days = view.proof ? (left + day - 1) / day : 0;
    unsigned stage = !view.proof ? 0 : !left ? 2 : left <= 7*day;
    if (journal.reminded < stage) {
        journal.reminded = stage;
        record(&journal, DUE, view.days, &view);
    }
}

static bool bare, lazy; // no pack; the charger does not start
static void observe_power(uint64_t now, Inputs in)
{
    static uint64_t asked;
    static uint64_t stable, blind, idle;
    static int bad_aux;
    static uint8_t previous_fault;
    xQueuePeek(samples, &power, 0);
    Sample s = power.sample;
    Budget b = power.budget;
    if (power.failed || (now >= s.at && now - s.at > 450)) s.valid = false;
    power.sample.valid = s.valid;
    if (!s.valid) {
        bus_fault = true;
        fault_since = now;
        if (!blind) blind = now;
        b = (Budget){.deficit = true};
    } else {
        blind = 0;
        if (now - fault_since >= 3000) bus_fault = false;
    }
    view.rail = in.rail;
    view.bat = s.valid ? s.bat : 0;
    view.ibat = s.valid ? s.ibat : 0;
    view.phase = s.phase;
    view.feed = s.valid ? s.feed : NEITHER;
    view.wrong_supply = s.valid && s.wrong;
    if (s.valid) view.rev_b = s.rev_b;
    bare = s.valid && s.bat < 6000;
    if (!s.valid || !b.charge || s.phase || s.bat >= 7900) asked = now;
    lazy = now - asked >= 60000;
    view.ill = !s.valid ? 1 : s.deaf ? 2 : lazy ? 3 : atomic_load(&part);
    view.mains = b.mains;
    view.pack = b.pack;
    view.low = s.valid ? s.bat < (journal.low ? 7150 : 7000) : journal.low;
    // Only a reading can lift the siren's low-voltage limit. Losing them says nothing.
    if (s.valid && s.sys > 0) journal.floor = b.floor || (journal.floor && s.sys < 6100);
    view.floor = journal.floor;
    if (s.valid) {
        // Four hours too warm or too cold to charge a battery that needs it.
        if (!b.mains || !b.outside || s.bat >= 8000) idle = now;
        view.warmth = b.warmth ? b.warmth : now - idle >= 14400000 ? IDLE : FINE;
    }
    view.weak = b.weak;
    view.limited = !s.valid || (b.mains && (!b.qualified || b.deficit));
    if (s.fault[0] || s.fault[1]) {
        journal.faults[0] |= s.fault[0];
        journal.faults[1] |= s.fault[1];
        if (!previous_fault && faults < 3) ++faults;
        if (faults >= 3 || (s.fault[0] & ~4) || s.fault[1]) journal.service = true;
    }
    previous_fault = s.fault[0] | s.fault[1];
    memcpy(view.flags, journal.faults, sizeof view.flags);
    // In an alarm the battery may help the supply out. That is no power cut.
    bool gone = !b.mains || !b.qualified || (b.deficit && !view.sounding);
    if (s.valid && (!gone || !b.mains || now > 6000)) {
        if (gone) {
            stable = 0;
            if (!journal.outage) {
                journal.outage = true;
                journal.lost = origin + now;
                record(&journal, LOST, 0, &view);
            }
        } else {
            if (!stable) stable = now;
            if (now - stable >= 5000) {
                if (journal.outage) record(&journal, RESTORED, 0, &view);
                journal.outage = journal.shed = false;
            }
        }
        if (journal.outage && view.bat < 6600) journal.shed = true;
        if (view.low && !journal.low) record(&journal, LOW, 0, &view);
        journal.low = view.low;
    }
    // The clock keeps running without readings. If the readings stop first,
    // nobody knows whether the mains is there, so count from that moment.
    if ((journal.outage && (!journal.lost || origin + now - journal.lost >= 895000)) ||
        (blind && now - blind >= 895000)) journal.shed = true;
    bool reserve = b.pack && view.proof;
    bool aux = !view.floor && now >= aux_retry && !journal.shed &&
               ((b.qualified && !b.deficit) || reserve || machine.panel.mode != OFF ||
                (view.aux && !s.valid)) &&
               // Without a pack the supply carries the siren or the detectors, not both.
               !(bare && (!b.qualified || view.sounding));
    if (!aux || !view.aux) {
        aux_start = now;
        bad_aux = 0;
    }
    if (aux && now - aux_start >= 250) {
        if (in.aux_ok) aux_fault = false;
        bad_aux = in.aux_ok ? 0 : bad_aux + 1;
        if (bad_aux >= 3) {
            aux_fault = journal.aux_failed = true;
            aux_retry = now + 30000;
            aux = false;
        }
    }
    view.aux = aux;
}

static bool immediate_save;
static void emergency(Reason why, unsigned zone, uint64_t now)
{
    if (zone > NZONE+3) zone = 0;
    uint64_t *last = &journal.last_edge[why == SABOTAGE][zone];
    if (*last && now < *last + 10000) return;
    if (!*last || now >= *last + 60000) immediate_save = true;
    *last = now;
    View event = view;
    if (why == TRIGGER) event.mode = ALARM;
    record(&journal, why, zone, &event);
}

static void lines(uint64_t now, Inputs in)
{
    static Filter filters[NZONE];
    static unsigned lid, wall = 1, samples_seen;
    if (samples_seen < 3) ++samples_seen;
    view.unavailable = 0;
    lid = ((lid << 1) | in.lid) & 7;
    // Revision B: the lid and the contact towards the wall raise the same alarm.
    // The contact counts from the first time the magnet in the wall was there.
    Sample s = power.sample;
    bool sees = s.valid && s.rev_b && !s.deaf;
    // The sensor looks up to 13 times a second only, so ask for a third of a second.
    if (s.valid && !s.deaf) wall = ((wall << 1) | (s.rev_b && s.wall)) & 0xffff;
    if (sees && !wall) journal.walled = true;
    if (wall == 0xffff && journal.walled) view.wall = true;
    if (!wall || !journal.walled) view.wall = false;
    view.magnet = journal.walled;
    if (lid == 7 || view.wall) view.tamper |= 256;
    // After a start the wall takes a third of a second to answer. Until then an old tamper stays.
    bool asking = journal.walled && wall && !(s.valid && (s.deaf || !s.rev_b));
    if (!lid && !view.wall && samples_seen == 3 && !asking) view.tamper &= ~256;
    view.ready = settings.port && view.pack && view.proof && !view.low &&
                 (view.warmth == FINE || view.warmth == IDLE) &&
                 !view.testing && !view.floor && !bus_fault && !aux_fault && !bell_fault &&
                 !view.cut && !power.sample.fault[0] && !power.sample.fault[1] &&
                 in.rail >= 3100 && in.rail <= 3480 && storage_ok;
    if (aux_fault) view.tamper |= 512;
    else view.tamper &= ~512;
    if (view.cut || bell_fault) view.tamper |= 1024;
    else view.tamper &= ~1024;
    for (int i = 0; i < NZONE; ++i) {
        Zone z = settings.zones[i];
        if (!z.kind) {
            view.tamper &= ~(1u<<i); // switched off in setup, and its old fault with it
            continue;
        }
        Line line = filter(&filters[i], classify(in.mv[i], in.rail), now);
        view.lines[i] = line;
        bool available = z.kind != MOTION ||
            (view.aux && in.aux_ok && now - aux_start >= 250 + z.warm*1000u);
        if (!available) view.unavailable |= 1u<<i;
        // A detector switched off to save the battery is bypassed, like an open door.
        if ((!available && !journal.shed) || (line != CLOSED && line != OPEN) || filters[i].changing)
            view.ready = false;
        if (sense(&z, line, available, false) == TAMPER) view.tamper |= 1u<<i;
        else if (line != UNKNOWN) view.tamper &= ~(1u<<i);
    }
    if (view.tamper) view.ready = false;
    for (int i = 0; i <= NZONE+2; ++i) {
        if ((view.tamper & ~journal.tamper) & (1u<<i)) {
            emergency(SABOTAGE, i+1, origin + now);
            confirm_end = now + 200;
        }
    }
    journal.tamper = view.tamper;
}

static void clear_faults(void)
{
    faults = 0;
    journal.service = journal.overflow = false;
    journal.aux_failed = aux_fault;
    journal.bell_failed = bell_fault;
    memset(journal.faults, 0, sizeof journal.faults);
    atomic_store(&service, 0);
    record(&journal, CLEARED, 0, &view);
}

// The event source field carries the refusal reason for REFUSED events.
static unsigned refusal(bool home)
{
    if (machine.panel.mode != OFF) return 1;
    if (!settings.port || !storage_ok) return 2;
    bool watches = false;
    for (int i = 0; i < NZONE; ++i) {
        Zone z = settings.zones[i];
        watches |= z.kind && (!home || (z.home && z.kind != ALWAYS));
    }
    // Armed, and every door open to anyone. In Arm home a panic button doesn't change that.
    if (!watches) return 9;
    if (view.warmth && view.warmth != IDLE) return 8;
    if (!view.proof || view.low || !view.pack) return 3;
    if (view.tamper) return 4;
    if (view.testing || machine.test) return 5;
    if (!view.ready) return 6;
    for (int i = 0; i < NZONE; ++i) {
        Zone z = settings.zones[i];
        if ((z.kind == ALWAYS || (z.kind == CONTACT && !z.delay && (!home || z.home))) &&
            view.lines[i] == OPEN)
            return 7;
    }
    return 0;
}

static bool control(uint64_t now)
{
    static bool setup_light;
    bool loads = view.mains && !view.limited && !view.floor && !journal.service &&
                 !atomic_load(&service);
    if (setup_light && !view.setup) machine.light = 0;
    if (!machine.light) setup_light = false;
    Action a = TICK;
    if (atomic_exchange(&disarm, false)) {
        xQueueReset(commands);
        a = DISARM;
    } else xQueueReceive(commands, &a, 0);
    bool arm = a == ARM_AWAY || a == ARM_HOME;
    if (arm) {
        view.refusal = refusal(a == ARM_HOME);
        if (view.refusal) {
            record(&journal, REFUSED, view.refusal, &view);
            confirm_end = now + 400;
        }
    }
    if (a == CLEAR) {
        // Off the wall for good, or on the bench: wait until the magnet is there again.
        if (view.wall && machine.panel.mode == OFF) journal.walled = false;
        clear_faults();
    }
    if (view.setup && a == USB_ON) usb_end = now + 600000;
    if (a == USB_OFF) usb_end = 0;
    if (a == LIGHT_ON && view.setup) setup_light = true;
    if (a == TEST_BELL && !view.setup) a = TICK;
    if (a == DENIED) {
        confirm_end = now + 300;
        record(&journal, WRONG, 0, &view);
    }
    Mode before = machine.panel.mode;
    step(&machine, &settings, a, 0, arm ? !view.refusal : loads, now);
    bool leaving = (before == EXITING || (arm && before == OFF)) &&
                   guarded(machine.panel.mode);
    // An unsettled filter on reboot is not a closure of a retained contact.
    uint16_t active = 0;
    if (machine.panel.mode == OFF) journal.bypass = 0;
    for (int i = 0; i < NZONE+3; ++i) {
        unsigned bit = 1u<<i;
        Action signal = TICK;
        if (view.tamper & bit) signal = TAMPER;
        else if (i < NZONE) {
            Zone z = settings.zones[i];
            if (view.lines[i] == UNKNOWN) active |= journal.active & bit;
            bool off = view.unavailable & bit;
            if (view.lines[i] == CLOSED && !off) journal.bypass &= ~bit;
            if (leaving && (view.lines[i] == OPEN || off) && z.kind != ALWAYS &&
                (!machine.panel.home || z.home)) {
                record(&journal, BYPASS, i+1, &view);
                triple = now + 750;
                journal.bypass |= bit;
            }
            if (!(journal.bypass & bit))
                signal = sense(&z, view.lines[i], !off, machine.panel.home);
        }
        if (signal == TICK) continue;
        active |= bit;
        // A held 24-hour contact cannot prevent an authenticated silence.
        if (signal == ROUND_CLOCK && (a == DISARM || (machine.panel.mode == OFF &&
            (journal.active & bit)))) continue;
        step(&machine, &settings, signal, i+1, loads, now);
    }
    view.mode = machine.panel.mode;
    view.bypass = journal.bypass;
    if (view.mode != OFF) {
        usb_end = pair_end = 0;
        view.setup = false;
    }
    if (view.usb != (now < usb_end)) {
        view.usb = now < usb_end;
        usb_data(view.usb);
    }
    if (view.mode != journal.panel.mode) {
        confirm_end = now + 100;
        if (view.mode == OFF) record(&journal, UNSET, 0, &view);
        if (view.mode == HOME || view.mode == AWAY) record(&journal, ARMED, 0, &view);
    }
    bool fresh = view.mode == ALARM && journal.panel.mode != ALARM;
    if (fresh && machine.panel.trigger <= NZONE+3)
        journal.deferred |= 1u << machine.panel.trigger;
    // Even a disarm and new alarm inside the rate window still owes an event.
    if (journal.deferred) {
        for (unsigned zone = 0; zone <= NZONE+3; ++zone) {
            if (!(journal.deferred & (1u << zone))) continue;
            uint32_t previous = journal.sequence;
            emergency(TRIGGER, zone, origin + now);
            if (previous != journal.sequence) journal.deferred &= ~(1u << zone);
        }
    }
    uint16_t edges = active & ~journal.active;
    if (view.mode == ALARM) {
        for (int i = 0; i < NZONE+3; ++i) {
            if (!(edges & (1u<<i)) || (fresh && machine.panel.trigger == i+1)) continue;
            emergency(TRIGGER, i+1, origin + now);
            machine.panel.trigger = i+1;
        }
    }
    journal.active = active;
    view.trigger = machine.panel.trigger;
    view.gate = machine.gate != 0;
    view.light = machine.light != 0;
    journal.panel = machine.panel;
    return siren_window(&journal, fresh || edges, origin + now);
}

static void supervise_bell(uint64_t now, bool fault)
{
    static unsigned bad, good;
    if (now - bell_change < (view.bell ? 250 : 3000)) return; // the siren's capacitor
    bad = fault ? bad + 1 : 0;
    good = fault ? 0 : good + 1;
    if (bad >= 3) {
        if (view.bell) bell_fault = journal.bell_failed = true;
        else view.cut = true;
    }
    if (good >= 3) {
        bell_fault = false;
        if (!view.bell) view.cut = false;
    }
}

// One escalation schedule for the unconfirmed incident, even if the queue
// head changes or an input chatters. Keep the restart cap until silence.
static bool recover_delivery(uint64_t now)
{
    const Event *e = priority(&journal);
    view.rescue = false;
    if (!e || (e->reason != TRIGGER && e->reason != SABOTAGE)) {
        journal.unconfirmed = journal.restart_at = 0;
        if (view.mode != ALARM && !view.tamper) journal.restarts = 0;
        return false;
    }
    if (!journal.unconfirmed) {
        journal.unconfirmed = now;
        journal.restart_at = now + 60000;
    }
    view.rescue = now >= journal.unconfirmed + 5000;
    // A restart would cut a running delay short or close the setup page.
    if (journal.restarts >= 4 || now < journal.restart_at || !settings.port || view.setup ||
        view.usb || view.mode == EXITING || view.mode == ENTRY) return false;
    static const unsigned delays[] = {300000, 900000, 3600000, 0};
    journal.restart_at = now + delays[journal.restarts++];
    return true;
}

static void cycle(uint64_t now, Inputs in)
{
    Journal before = journal;
    immediate_save = false;
    bool was_trouble = view.trouble;
    uint32_t id;
    if (xQueueReceive(receipts, &id, 0)) acknowledge(&journal, id);
    pairing(now, in.key);
    observe_power(now, in);
    pack_check(now);
    supervise_bell(now, siren_wire(&power.sample, view.bell, in.bell_fault, view.cut));
    bool live = view.floor || view.cut || aux_fault || bell_fault || bus_fault ||
                power.sample.fault[0] || power.sample.fault[1] || !storage_ok ||
                power.sample.deaf || lazy || atomic_load(&part);
    // A fault that keeps coming back is over ten minutes after the last time, not after the first.
    unsigned char fresh = 2;
    bool again = atomic_compare_exchange_strong(&service, &fresh, 1);
    if (live || again || committed() != journal.revision || journal.count >= 40 ||
        (!before.overflow && journal.overflow) || journal.faults[0]!=before.faults[0] ||
        journal.faults[1]!=before.faults[1]) healthy = now;
    else if (now - healthy >= 600000 && (journal.aux_failed || journal.bell_failed ||
             journal.service || journal.overflow || atomic_load(&service) ||
             journal.faults[0] || journal.faults[1])) clear_faults();
    view.trouble = live || journal.aux_failed || journal.bell_failed || journal.service ||
        journal.overflow || atomic_load(&service) || !view.pack || !view.proof || view.low ||
        !view.days || view.warmth || view.wrong_supply || (view.weak == 2 && view.bat < 7900) ||
        (view.mains && !view.limited && !view.aux);
    lines(now, in);
    bool alarm = control(now);
    view.sounding = alarm;
    // Give the network task a scheduling opportunity before the first
    // rising edge. Never wait on a socket, storage, or a successful send.
    static uint64_t start;
    if (!alarm) start = 0;
    else if (!start) start = now;
    // Without a pack the siren waits for the supply, but not for long. If the supply may be too
    // small for it, the message goes out first. Nobody knows yet whether there is a pack when
    // the power has only just come.
    static bool met, rung;
    if (power.sample.valid) met = true;
    bool wait = (cold && !met && now < 3000) ||
                (bare && ((!power.budget.qualified && now < 3000) ||
                          (power.budget.weak && !rung && view.pending && now - start < 30000)));
    bool bell = !view.floor && !wait && ((alarm && (now-start >= 100 || view.bell)) ||
                              (machine.test && !live && view.setup));
    rung = bell;
    if (bell != view.bell) bell_change = now;
    view.bell = bell;
    if ((view.trouble && !was_trouble) || journal.faults[0] != before.faults[0] ||
        journal.faults[1] != before.faults[1] || journal.aux_failed != before.aux_failed ||
        journal.bell_failed != before.bell_failed) record(&journal, FAULT, 0, &view);
    bool restart = recover_delivery(origin + now);
    bool changed = memcmp(&before, &journal, sizeof journal) ||
        (alarm && origin + now - journal.clock >= 60000);
    // Publish every revision to RAM and RTC. Only batch contact edges,
    // their repeats and receipts. A mode, fault or deadline change wins.
    static uint64_t flush;
    bool durable = restart || immediate_save || journal.until != before.until ||
        journal.panel.mode != before.panel.mode || journal.outage != before.outage ||
        journal.shed != before.shed || journal.low != before.low ||
        journal.bypass != before.bypass || journal.pack_test != before.pack_test ||
        journal.due != before.due || journal.reminded != before.reminded ||
        (journal.sequence != before.sequence &&
         journal.history[(journal.cursor+15)%16].reason > SABOTAGE);
    if (changed || (flush && now >= flush)) {
        journal.clock = origin + now;
        journal.rtc = esp_rtc_get_time_us()/1000;
        if (durable || (flush && now >= flush) || journal.clock - before.clock >= 60000) {
            checkpoint(&journal);
            flush = 0;
        } else {
            retain_journal(&journal);
            if (!flush) flush = now + 30000;
        }
    }
    view.seq = journal.sequence;
    view.pending = journal.count;
    view.rssi = signal_dbm();
    view.online = broker_online();
    indications(&view, now, now < confirm_end);
    if (now < triple) view.chirp = (triple-now)%250 > 150;
    view.tx = settings.port || view.mode != OFF || view.pending || view.setup ||
        (view.mains && !view.limited) || view.pack;
    bool wake = changed || view.bell != snapshot().bell;
    xQueueOverwrite(views, &view);
    if (wake) notify_network();
    drive(&view);
    if (restart) {
        if (view.bell) hold_bell();
        esp_restart();
    }
}

static void guard(void *arg)
{
    (void)arg;
    esp_task_wdt_config_t watchdog = {.timeout_ms = 1000, .trigger_panic = true};
    ESP_ERROR_CHECK(esp_task_wdt_reconfigure(&watchdog));
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        key_release();
        pause_ms(2);
        Inputs in = scan();
        uint64_t now = time_ms();
        atomic_store(&heartbeat, now);
        cycle(now, in);
        ESP_ERROR_CHECK(esp_task_wdt_reset());
        xTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
    }
}

void app_main(void)
{
    commands = xQueueCreate(8, sizeof(Action));
    receipts = xQueueCreate(4, sizeof(uint32_t));
    views = xQueueCreate(1, sizeof(View));
    samples = xQueueCreate(1, sizeof(Power));
    configASSERT(commands && receipts && views && samples);
    board_init();
    storage_ok = store_init(&journal);
    if (!storage_ok) {
        service_error();
        if (journal.format != 2) journal = (Journal){.panel.mode = ALARM, .service = true};
        record(&journal, SABOTAGE, 0, &view);
    }
    uint64_t rtc = esp_rtc_get_time_us()/1000;
    cold = esp_reset_reason() == ESP_RST_POWERON;
    if (cold) {
        // Both supplies were gone. The battery may have been changed or run flat.
        journal.pack_test = UNTESTED;
        journal.floor = false;
    }
    if (esp_reset_reason() == ESP_RST_POWERON || rtc < journal.rtc) journal.lost = 0;
    uint64_t resumed = resume_clock(&journal, rtc, esp_reset_reason() != ESP_RST_POWERON);
    origin = resumed > time_ms() ? resumed - time_ms() : 0;
    machine.panel = journal.panel;
    view.bell = view.sounding = machine.panel.mode == ALARM && journal.until > resumed;
    view.tamper = journal.tamper;
    view.mode = machine.panel.mode;
    step(&machine, &settings, RESET, 0, false, time_ms());
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
    for (int i = 0; i < 6; ++i) snprintf(device+2*i, 3, "%02x", mac[i]);
#ifdef GANDER_SIM
    extern void sim_settings(void);
    sim_settings();
    journal.pack_test = PASSED;
    journal.due = origin + time_ms() + 30*day;
#endif
    journal.clock = origin + time_ms();
    journal.rtc = rtc;
    if (view.mode == ALARM && !journal.until) record(&journal, TRIGGER, 0, &view);
    checkpoint(&journal);
    if (xTaskCreatePinnedToCore(power_task, "source", 6144, NULL, 14, NULL, 0) != pdPASS) abort();
    pause_ms(250);
    if (xTaskCreatePinnedToCore(guard, "guard", 8192, NULL, 22, NULL, 1) != pdPASS) abort();
    if (!storage_ok && !settings.port) return;
    start_network();
    if (settings.radio && xTaskCreate(radio_task, "lora", 12288, NULL, 4, NULL) != pdPASS)
        part_error(4);
}
