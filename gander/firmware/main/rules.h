#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { NZONE = 8, QUEUE_SIZE = 64, FRAME_SIZE = 10 };
typedef enum { UNKNOWN, SHORTED, CLOSED, OPEN, CUT, INVALID } Line;
typedef enum { UNUSED, CONTACT, MOTION, ALWAYS } Kind;
typedef enum { OFF, EXITING, AWAY, HOME, ENTRY, ALARM } Mode;
typedef enum {
    TICK, ARM_AWAY, ARM_HOME, DISARM, DENIED, DELAYED, INSTANT,
    ROUND_CLOCK, TAMPER, RESET, GATE, LIGHT_ON, LIGHT_OFF, TEST_BELL, CLEAR, DETAILS, USB_ON, USB_OFF
} Action;
typedef enum { TRIGGER = 1, SABOTAGE, LOST, LOW, ARMED, UNSET, WRONG, FAULT, RESTORED, BYPASS, REFUSED, CLEARED, ALIVE, DUE } Reason;
// The last battery test with the siren. A failed one stops arming, an old one only warns.
typedef enum { UNTESTED, PASSED, FAILED } Test;
// The battery at its temperature sensor. IDLE: too long outside the charging range.
typedef enum { FINE, COLD, HOT, NO_SENSOR, IDLE } Warmth;
typedef struct {
    char name[25];
    uint8_t kind, delay, home, warm;
} Zone;
typedef struct {
    Zone zones[NZONE];
    uint16_t exit_s, entry_s, gate_ms;
    char ssid[33], wifi[64], host[97], user[49], password[65];
    uint16_t port;
    uint8_t salt[16], hash[32], app_key[16];
    uint64_t join_eui, dev_eui;
    char country[3];
    uint16_t sag_mv, recovery_mv;
    bool radio, dc_only; // dc_only: a 12 V adapter is fitted, with or without USB
} Settings;
typedef struct {
    Line stable, last;
    unsigned streak;
    uint64_t changed;
    bool changing;
} Filter;
typedef struct {
    uint8_t mode, home, trigger, spent;
} Panel;
typedef struct {
    Panel panel;
    uint64_t deadline, gate, light, test;
} Machine;
typedef struct {
    uint32_t seq;
    uint8_t reason, zone, mode, flags;
    uint16_t battery;
} Event;
typedef struct {
    uint32_t revision, sequence;
    Panel panel;
    uint16_t tamper;
    uint8_t count, head, faults[2];
    bool outage, low, overflow, service, aux_failed, shed, bell_failed, installed;
    Event events[QUEUE_SIZE];
    // Keep the original journal prefix for upgrades.
    uint32_t format;
    uint64_t clock, rtc, until, quiet, repeats[4];
    uint16_t active, bypass;
    Event history[16];
    uint8_t cursor;
    uint64_t last_edge[2][NZONE+4], unconfirmed, restart_at;
    uint32_t first_alarm;
    uint8_t restarts;
    uint16_t deferred;
    uint64_t lost; // logical time of the mains failure, 0 if its age is unknown
    // Added in 1.1. Older journals end here.
    uint64_t due; // logical time of the next battery test, 0 for now
    uint8_t pack_test, reminded;
    bool floor; // SYS was too low for the siren, until a reading says otherwise
    // Added in 1.2, in the padding of 1.1, which was always zero.
    bool walled; // the wall magnet was there, so its absence means something
} Journal;
typedef struct {
    uint16_t ma, dpm;
} Limit;
// Which supply feeds the board. Revision A cannot tell and always says NEITHER.
typedef enum { NEITHER, USB, ADAPTER } Feed;
typedef struct {
    uint64_t since, both, last, fits, lit, seen, fell, rest; // rest: too weak, leave it alone until then
    uint8_t odd, falls, poor;
    bool ok, wrong, outside, dead; // wrong: switched off. outside: steady, but no 12 V. dead: nothing behind U11
} Adapter;
typedef struct {
    bool rev_b, wall, wrong, deaf; // wall: the box is off the wall. deaf: U13 is silent
    uint8_t feed;
    int bell; // at the siren terminal, mV
    bool valid, usb, dc_only, guarded; // guarded: charging ends with the charger's watchdog
    uint8_t pd0, pd1, status, phase, ts_status, fault[2];
    int bus, bat, sys, ts, ibus, ibat;
    int raw; // BAT as measured. bat is what it means: see find_pack()
    uint8_t look;
    bool expired; // the charger's own safety timer has ended the charge
    uint64_t at;
} Sample;
// Is there a pack? SINK empties the line for a second, WAKE offers it a small current.
// HOLD: the pack has had enough.
typedef enum { REST, SINK, WAKE, HOLD } Look;
typedef struct {
    uint8_t look;
    bool masked, over, woke, full;
    int before;
    uint64_t since, began, flow, low, probe, wake, hold;
} Pack;
typedef struct {
    uint64_t since, good_since, dip_since;
    uint32_t source;
    int baseline;
    bool deficit, held, outside;
    uint8_t warmth;
} Supply;
typedef struct {
    Limit limit;
    bool slow, pack, mains, charge, qualified, deficit, low, floor;
    uint8_t warmth;
    bool outside; // too warm or too cold to charge
    uint8_t weak; // this supply charges slowly (1) or not at all (2)
} Budget;
typedef struct {
    Mode mode;
    Line lines[NZONE];
    int bat, rail, rssi, ibat;
    uint16_t tamper, unavailable;
    uint8_t trigger, flags[2], phase, pending;
    uint32_t seq;
    bool bell, aux, gate, light, mains, low, trouble, ready, setup, tx, proof;
    uint16_t bypass;
    uint8_t refusal;
    bool rescue;
    bool usb, chirp, power_led, arm_led, limited, cut, testing, pack, floor;
    bool wall, magnet, wrong_supply, rev_b;
    uint8_t small; // the battery test said nothing: the siren drew too little (1) or kept silent (2)
    bool sounding; // the siren's own 15 minutes of an alarm. The alarm itself lasts until somebody disarms
    uint8_t weak, ill; // ill: the charger (1), U13 (2) do not answer, the charger does not start (3),
                       // the LoRa radio (4) or the network (5) did not start
    bool online; // the MQTT broker is there
    uint8_t feed;
    uint8_t warmth, days, tested; // days until the next battery test
} View;

int median(int values[9]);
Line classify(int mv, int rail);
Line filter(Filter *f, Line value, uint64_t now);
Action sense(const Zone *zone, Line line, bool available, bool home);
void step(Machine *m, const Settings *s, Action a, unsigned zone, bool ready, uint64_t now);
bool guarded(Mode state);
bool bell_allowed(const Machine *m, uint64_t now);
void indications(View *v, uint64_t now, bool confirm);
Feed choose(Adapter *a, const int v[3], int usb, bool fed, uint64_t now);
uint8_t switches(const Adapter *a, Feed feed, uint64_t now);
bool siren_wire(const Sample *s, bool on, bool fault, bool cut);
void find_pack(Pack *p, Sample *s, const Budget *was, bool alarm, uint64_t now);
Limit contract(const Sample *s, bool held);
Budget budget(Supply *p, const Sample *s, uint64_t now, bool alarm, uint8_t tested);
void record(Journal *j, Reason why, unsigned zone, const View *v);
const Event *priority(const Journal *j);
bool acknowledge(Journal *j, uint32_t seq);
void encode(const Event *e, uint8_t out[FRAME_SIZE]);
Action downlink(const uint8_t *bytes, size_t len, uint32_t *last);
typedef struct { uint64_t time; uint32_t air[13]; } Ledger;
typedef struct {
    char previous[832];
    uint64_t next, refresh, analog;
    int bat, ibat, rail, rssi;
    Mode last;
    bool bell;
} Reporter;
bool duty(Ledger *ledger, uint64_t now, unsigned ms);
bool accept_command(bool retained, bool duplicate, int offset, int total, int length,
                    const char *data, const char *expected, int topic_len, const char *topic);
bool state_update(Reporter *r, View v, uint64_t now, char *body, size_t size);
const char *mode_name(Mode mode);
const char *reason_name(Reason reason);
int state_json(char *dst, size_t cap, const View *v);
int discover(char *topic, size_t cap, char *body, size_t size, const char *id,
             const Settings *s, unsigned index);
bool parse_settings(char *body, const Settings *stored, Settings *settings, char code[9]);
int settings_json(char *dst, size_t cap, const Settings *settings);
Action command(char *body, char code[9]);
bool digits(const char *code);

bool siren_window(Journal *j, bool new_event, uint64_t now);
uint64_t resume_clock(const Journal *j, uint64_t rtc, bool warm);
