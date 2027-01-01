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
// A USB-C port that offers 1.5 A or 3 A says so by the voltage on a CC contact. Then nobody has to be asked, and nothing has to sleep.
#define OFFER_FROM_MV     660   // between 0.61 V, the most of a port that gives the USB standard, and 0.70 V, the least at 1.5 A (TUSB320 p.6)
#define OFFER_FOR_MS      200
#define OFFER_GONE_MS      30   // less than that again for this long: believe it
typedef struct { bool plenty, above; uint32_t since; } offer_t;
bool offer_step(offer_t *o, int millivolts, uint32_t now);   // -1: this board can't measure it

typedef enum { POWER_WAIT, POWER_COMPUTER, POWER_CHARGER, POWER_ASLEEP, POWER_PLENTY } power_state_t;
typedef struct { power_state_t state; bool frames, computer; uint32_t since; } power_t;      // computer: one was seen at this port
#define FRAMES_FOR_MS    1000   // USB frames for this long: a computer
#define NO_FRAMES_FOR_MS 2000   // none for this long after the start: a charger
#define QUIET_FOR_MS     3000   // the computer went quiet: it sleeps
void power_init(power_t *p, uint32_t now);
power_state_t power_step(power_t *p, bool frames, bool plenty, uint32_t now);

// ---- air: sensor and radio never at their peak together, unless the port offers plenty ----------------
// Together they take up to 468 mA (calc/power.txt): the board carries it, but a port of 500 mA would have little left.
typedef enum { AIR_IDLE, AIR_MEASURING, AIR_STOPPING, AIR_QUIET } air_state_t;
typedef enum { AIR_DO_NOTHING, AIR_START_SENSOR, AIR_STOP_SENSOR } air_action_t;
typedef struct { air_state_t state; bool fresh; uint32_t since, wanted; } air_t;
#define SENSOR_STOP_MS   500    // stop_periodic_measurement, SCD4x v1.7 p.8
#define RADIO_LINGER_MS 1000    // the last packets leave after the page was handed over
#define QUIET_TOO_LONG_MS 900000 // setting up takes five minutes at most: after a quarter of an hour the radio hangs
#define READING_WAIT_MS 15000   // a page waits for the next reading, but not for ever
air_action_t air_step(air_t *a, bool sensor_on, bool radio_wants, bool new_reading, uint32_t now);
static inline bool air_may_send(const air_t *a) { return a->state == AIR_QUIET || a->state == AIR_IDLE; }

// ---- sensor -----------------------------------------------------------------------------------
typedef struct { int ppm; float celsius, humidity; } reading_t;
uint8_t  scd_crc(const uint8_t two[2]);
bool     scd_parse(const uint8_t nine[9], reading_t *out);     // false if a checksum is wrong
uint16_t scd_offset_word(float celsius);
// A sensor that lies must never look like good air
#define BELIEF_LOW_PPM   300    // outdoor air has 430; the sensor is off by 61 at most there (SCD4x v1.7 p.3). Less than this can't be true
#define BELIEF_LOW_TIMES  12    // for a minute: say so
#define BELIEF_SAME_TIMES 180   // a quarter of an hour the same to the last digit, all three values: it hangs
#define BELIEF_SAME_PPM   720   // an hour the same CO2, whatever the rest does: that half of it hangs. Real air moves, and the sensor repeats to 10 ppm only (p.3)
typedef enum { BELIEF_GOOD, BELIEF_DOUBT, BELIEF_LOW, BELIEF_STUCK } belief_state_t;
typedef struct { reading_t last; int same, same_ppm, low; } belief_t;
belief_state_t belief_step(belief_t *b, const reading_t *raw);

// ---- fresh air: self-calibration takes the freshest air of a week for outdoor air. In a room that is never aired it would
// slowly turn stale air into good air. So it is on only while the light has met fresh air within the last six days of measuring.
#define FRESH_BELOW_PPM   580   // 430 outdoors, a city, and the sensor's own error
#define FRESH_READINGS     36   // three minutes in a row (SCD4x v1.7 p.13)
#define ASC_PERIOD_H      156   // the sensor corrects itself after so many hours of measuring, p.22
#define ASC_UNTIL_H       144   // off before that, if there was no fresh air
#define UNAIRED_H         168   // a week: ask for a window
typedef struct { uint32_t hours, part_ms, last; int calm; } aired_t;
void aired_step(aired_t *a, bool measuring, bool reading, int ppm, uint32_t now);
static inline bool aired_asc(const aired_t *a) { return a->hours < ASC_UNTIL_H; }
bool aired_store(uint32_t stored, uint32_t hours);      // worth a write to the flash? Every hour: a light that is used for two hours a day has to count them too

// ---- calibration in fresh air, when somebody asks for it: five quiet minutes, then the sensor is told that this is outdoor air
#define CAL_READINGS 60
#define CAL_SPREAD   60         // ppm between the lowest and the highest of the last three minutes
#define CAL_MAX_PPM  700        // more than this is no fresh air: 430 outdoors, a city, and 200 for an old sensor
#define CAL_GIVE_UP_MS 900000
typedef enum { CAL_OFF, CAL_RUNNING, CAL_READY, CAL_FAILED } cal_state_t;
typedef struct { cal_state_t state; int n, ring[FRESH_READINGS]; uint32_t since; } cal_t;
void cal_start(cal_t *c, uint32_t now);
cal_state_t cal_step(cal_t *c, bool reading, int ppm, uint32_t now);

// ---- warmth: the light warms its own sensor (design notes and calc/warmth.txt). CO2 doesn't depend on it, temperature and humidity do
#define WARMTH_OFFSET   12.0f   // K, once everything is warm: 5 green lights, radio off
#define WARMTH_RING_K   14.0f   // K for each watt in the lights more or less than
#define WARMTH_RING_W    0.19f
#define WARMTH_RADIO_K  15.0f   // and for each watt in the module and its regulator more or less than
#define WARMTH_RADIO_W   0.14f
#define WARMTH_ONLINE_W  0.19f  // asleep between beacons
#define WARMTH_LAG_MS 600000.0f
typedef struct { float share, more; uint32_t last; } warmth_t;   // how much of the offset is there yet; what lights and radio add
void  warmth_init(warmth_t *w, bool cold, uint32_t now);
float warmth_step(warmth_t *w, float offset, uint32_t lights_ua, bool radio, bool awake, uint32_t now);      // K to take off; asleep it cools down
void  warmth_correct(reading_t *r, float kelvin);                // the same air, colder: humidity rises
typedef struct { uint32_t last_good; } health_t;
#define SENSOR_SILENT_MS 20000  // four readings missing: switch its supply off for a second
bool health_step(health_t *h, bool measuring, bool new_reading, uint32_t now);   // true: restart the sensor

// ---- value: what may be shown -------------------------------------------------------------------
typedef enum { VALUE_NONE, VALUE_GOOD, VALUE_FAULT, VALUE_LOW } value_state_t;
typedef struct { value_state_t state; uint32_t at; } value_t;
#define VALUE_OLD_MS 60000      // the sensor rested longer than this, for the Wi-Fi: the last number isn't today's air any more
value_state_t value_step(value_t *v, bool reading, bool failed, bool low, uint32_t now);   // failed: no answer, silent for SENSOR_SILENT_MS, or it hangs; low: less than air can have
int values_text(char *to, size_t size, value_state_t state, const reading_t *r, uint32_t age_s, uint32_t unaired_h);   // the JSON of /values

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
bool form_asks_calibration(const char *body);
int  setup_text(char *to, size_t size, const char *html, const settings_t *s);             // the page with what is stored; never the password

// ---- limiter ----------------------------------------------------------------------------------
typedef struct { bool low; uint32_t since; } limit_t;
#define LIMIT_IGNORE_MS 20      // C44 fills up after the lights are switched on
#define LIMIT_REAL_MS   10
bool limit_step(limit_t *l, bool line_low, uint32_t lights_on_since, uint32_t now);   // true once per event: go darker
