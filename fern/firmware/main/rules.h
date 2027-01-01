#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { SESSION_MS = 6100, STOP_MARGIN_MS = 650, JOIN_MS = 2200, LOGIN_MS = 2000,
       RECONNECT_MS = 100, ATTEMPTS = 2, PERIOD = 900000, ENTITIES = 10, BODY_SIZE = 1536 };
typedef struct { double value, spread; bool set; } Endpoint;
typedef struct {
    char ssid[33], pass[64], host[254], user[65], password[129], name[49];
    uint16_t port;
    bool resistive;
    Endpoint dry, wet;
} Settings;

typedef enum {
    NO_ERROR, RESET_FAULT, RADIO_ERROR, JOIN_ERROR, AUTH_ERROR, DHCP_ERROR,
    DNS_ERROR, BROKER_ERROR, LOGIN_ERROR, ACK_ERROR, TIMEOUT_ERROR, SETUP_ERROR
} Failure;
const char *explain(Failure error);

typedef struct {
    Failure error;
    uint64_t next, air_after, brown_until;
    uint32_t seq, session;
    unsigned failures, skip, daily;
    bool low, inhibit, usb, locked, discovery, fault_wait;
} Cycle;
typedef enum { NONE, TAP, HOLD } Gesture;
typedef struct {
    uint32_t changed, start;
    bool raw, down, locked;
    Gesture event;
} Key;
void key_update(Key *k, uint32_t now, bool pressed);
typedef enum { INVALID_BAT, EMPTY, LIMITED, READY } Power;
typedef struct { uint64_t ms; bool key, cable; } Sleep;
int pack_mv(int pin, int low, int high);
int checked_battery(int (*read_mv)(void));
void fault_pause(Cycle *c, uint64_t now);
Power protect(Cycle *c, uint64_t now, int mv, bool brownout);
bool cable_change(Cycle *c, uint64_t now, bool usb);
Sleep sleep_plan(const Cycle *c, uint64_t now, Power power);
bool scheduled(Cycle *c, uint64_t now);
bool eligible(Cycle *c, bool regular, bool manual);
void sampled(Cycle *c, bool regular, uint32_t random);
void reported(Cycle *c, bool ack);
unsigned flashes(const Cycle *c, Power p, bool attempted, bool ack);

uint8_t crc8(uint16_t word);
bool air_decode(const uint8_t data[6], double *temp, double *rh);
int battery(int mv);
double lux(uint16_t raw, int range, double window);
int next_range(int range, uint16_t raw);
bool calibrated(const Settings *s);
double moisture(const Settings *s, int soil, int bat);
double believable(double soil_pct, bool usb);
Endpoint endpoint(double readings[5]);
typedef enum { GOOD, UNSTABLE, ZERO, FAILED } Probe;
typedef struct {
    int64_t ts;
    int bat, soil, raw, range, rssi;
    double temp, rh, light, pct;
    Probe probe;
    bool air_inhibit, uncalibrated;
} Sample;

typedef struct { char topic[96], body[768]; } Message;
bool state_message(Message *m, const char *id, const Cycle *c, const Sample *s);
bool discovery(Message *m, const char *id, const char *name, unsigned index);

typedef bool (*Publish)(void *ctx, const Message *m, int qos, bool retain);
bool send_report(Publish send, void *ctx, Cycle *c, const Sample *s, const char *id,
                 const char *name);

typedef enum { INVALID, STALE, DRY, WET, SAVE, CANCEL } Action;
bool valid_text(const char *s, size_t cap);
bool valid_settings(const Settings *s);
Action parse_form(const char *body, size_t len, const char *nonce,
                  const Settings *saved, Settings *draft);
