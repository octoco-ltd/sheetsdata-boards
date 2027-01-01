// The rules of the light, without a chip: every decision that can be tested on a computer is here.
// Times are milliseconds from any clock that wraps at 32 bits; currents are microamperes.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LIGHTS 21

// ---- dial -------------------------------------------------------------------------------------
typedef struct { uint8_t r, g, b; } rgb_t;
typedef enum { BRIGHT_DAY, BRIGHT_EVENING, BRIGHT_OFF, BRIGHT_COUNT } bright_t;
#define BUDGET_DAY_UA     50000   // average for all lights, their idle current included (design notes, L6)
#define BUDGET_EVENING_UA 16000
#define EVENING_PART         32   // of 255: every light is about an eighth as bright as by day
#define LIGHT_IDLE_UA       500   // SK6805-EC20 p.6
#define LIGHT_CHANNEL_UA   5000   // per colour, fully on, p.6

int  dial_count(int ppm);                             // one light per 100 ppm: 400 -> 1, 2400 -> 21
int  dial_count_calm(int before, int ppm);            // the same, but it takes 20 ppm to step back or forth
void dial_draw(int count, bright_t b, rgb_t out[LIGHTS]);
uint32_t lights_current(const rgb_t l[LIGHTS]);
void lights_fit(rgb_t l[LIGHTS], uint32_t limit_ua);  // darker, never another colour, until the budget holds
uint32_t lights_budget(bright_t b, unsigned darker);  // halved for every report of a limiter; the idle current stays, it can't be saved

// ---- start ------------------------------------------------------------------------------------
typedef enum { START_RUN, START_LOADER, START_LID_STUCK } start_t;
#define LOADER_FROM_MS  1000
#define STUCK_AFTER_MS 10000
start_t start_choice(uint32_t held_ms);               // how long the lid was held from the first moment on
#define SHORT_STARTS_MAX 3
static inline bool start_carefully(unsigned short_starts) { return short_starts >= SHORT_STARTS_MAX; }

// ---- lid --------------------------------------------------------------------------------------
typedef enum { LID_NOTHING, LID_PRESSED_SHORT, LID_WANTS_SETUP, LID_STUCK, LID_FREED } lid_event_t;
typedef struct { bool raw, down, stuck; uint32_t raw_since, down_since; } lid_t;
void lid_init(lid_t *l, bool closed, start_t start, uint32_t now);   // a lid that was held through the start counts as stuck until it is let go
lid_event_t lid_step(lid_t *l, bool closed, uint32_t now);

// ---- power: may the light draw more than 100 mA? ------------------------------------------------
typedef enum { POWER_WAIT, POWER_COMPUTER, POWER_CHARGER, POWER_ASLEEP } power_state_t;
typedef struct { power_state_t state; bool frames; uint32_t since; } power_t;
#define FRAMES_FOR_MS    1000   // USB frames for this long: a computer
#define NO_FRAMES_FOR_MS 2000   // none for this long after the start: a charger
#define QUIET_FOR_MS     3000   // the computer went quiet: it sleeps
void power_init(power_t *p, uint32_t now);
power_state_t power_step(power_t *p, bool frames, uint32_t now);

// ---- air: sensor and radio never at their peak together ------------------------------------------
typedef enum { AIR_IDLE, AIR_MEASURING, AIR_STOPPING, AIR_QUIET } air_state_t;
typedef enum { AIR_DO_NOTHING, AIR_START_SENSOR, AIR_STOP_SENSOR } air_action_t;
typedef struct { air_state_t state; bool fresh; uint32_t since, wanted; } air_t;
#define SENSOR_STOP_MS   500    // stop_periodic_measurement, SCD4x v1.7 p.8
#define RADIO_LINGER_MS 1000    // the last packets leave after the page was handed over
#define READING_WAIT_MS 15000   // a page waits for the next reading, but not for ever
air_action_t air_step(air_t *a, bool sensor_on, bool radio_wants, bool new_reading, uint32_t now);
static inline bool air_may_send(const air_t *a) { return a->state == AIR_QUIET || a->state == AIR_IDLE; }

// ---- sensor -----------------------------------------------------------------------------------
typedef struct { int ppm; float celsius, humidity; } reading_t;
uint8_t  scd_crc(const uint8_t two[2]);
bool     scd_parse(const uint8_t nine[9], reading_t *out);     // false if a checksum is wrong
uint16_t scd_offset_word(float celsius);
typedef struct { uint32_t last_good; } health_t;
#define SENSOR_SILENT_MS 20000  // four readings missing: switch its supply off for a second
bool health_step(health_t *h, bool measuring, bool new_reading, uint32_t now);   // true: restart the sensor

// ---- value: what may be shown -------------------------------------------------------------------
typedef enum { VALUE_NONE, VALUE_GOOD, VALUE_FAULT } value_state_t;
typedef struct { value_state_t state; uint32_t at; } value_t;
#define VALUE_OLD_MS 60000      // the sensor rested longer than this, for the Wi-Fi: the last number isn't today's air any more
value_state_t value_step(value_t *v, bool reading, bool failed, uint32_t now);   // failed: no answer, or silent for SENSOR_SILENT_MS
int values_text(char *to, size_t size, value_state_t state, const reading_t *r, uint32_t age_s);   // the JSON of /values

// ---- radio: short messages, so that the sensor can go on measuring --------------------------------
// The port carries a message of 0.5 ms every 20 ms even while the sensor is at its peak (calc/power.txt). So /values and the page
// leave in pieces that short, and the sensor isn't stopped: its self-calibration needs four hours in one piece (SCD4x v1.7 p.13).
#define MESSAGE_MAX     240     // bytes of one piece
#define MESSAGE_GAP_MS   25
#define JOIN_PAUSE_MS     30000
#define JOIN_PAUSE_MAX 18000000 // five hours: joining does stop the sensor
uint32_t message_us(size_t bytes);                      // time in the air at 6 Mbit/s, the slowest without 802.11b
uint32_t join_pause(uint32_t before, uint32_t online_ms);   // how long to wait before the network is joined again

// ---- settings and the page that asks for them -----------------------------------------------------
#define ALTITUDE_UNKNOWN 0xFFFF
typedef struct { char ssid[33], password[65]; uint16_t altitude; float offset; } settings_t;
bool form_field(const char *body, const char *name, char *to, size_t size);   // one field of a form, decoded
const char *settings_from_form(const char *body, const settings_t *old, settings_t *to);   // NULL if all is well, else what to tell the person
int  setup_text(char *to, size_t size, const char *html, const settings_t *s);             // the page with what is stored; never the password

// ---- limiter ----------------------------------------------------------------------------------
typedef struct { bool low; uint32_t since; } limit_t;
#define LIMIT_IGNORE_MS 20      // C44 fills up after the lights are switched on
#define LIMIT_REAL_MS   10
bool limit_step(limit_t *l, bool line_low, uint32_t lights_on_since, uint32_t now);   // true once per event: go darker
