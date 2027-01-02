#include "logic.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t passed(uint32_t now, uint32_t since) { return now - since; }

// ---- dial
int dial_count(int ppm) {
    int n = (ppm - 400) / 100 + 1;
    if (ppm < 400) n = 1;
    return n > LIGHTS ? LIGHTS : n;
}
int dial_count_calm(int before, int ppm) {
    int n = dial_count(ppm);
    if (before < 1 || before > LIGHTS) return n;
    if (n > before && dial_count(ppm - 20) <= before) return before;
    if (n < before && dial_count(ppm + 20) >= before) return before;
    return n;
}
void dial_draw(int count, bright_t b, rgb_t out[LIGHTS]) {
    // below 1000 ppm (6 lights) green, from 1000 amber, from 2000 (17 lights) red, as Germany's environment agency divides indoor air
    const rgb_t green = {0, 255, 30}, amber = {255, 100, 0}, red = {255, 0, 0}, dark = {0, 0, 0};
    rgb_t c = count <= 6 ? green : count <= 16 ? amber : red;
    if (b == BRIGHT_EVENING) c = (rgb_t){c.r * EVENING_PART / 255, c.g * EVENING_PART / 255, c.b * EVENING_PART / 255};
    for (int i = 0; i < LIGHTS; i++) out[i] = b != BRIGHT_OFF && i < count ? c : dark;
    lights_fit(out, lights_budget(b, 0));
}
uint32_t lights_current(const rgb_t l[LIGHTS]) {
    uint32_t sum = 0;
    for (int i = 0; i < LIGHTS; i++) sum += l[i].r + l[i].g + l[i].b;
    return LIGHTS * LIGHT_IDLE_UA + (sum * LIGHT_CHANNEL_UA + 254) / 255;
}
void lights_fit(rgb_t l[LIGHTS], uint32_t limit_ua) {
    const uint32_t idle = LIGHTS * LIGHT_IDLE_UA, now = lights_current(l) - idle;
    const uint32_t room = limit_ua > idle ? limit_ua - idle : 0;
    if (now <= room) return;
    for (int i = 0; i < LIGHTS; i++) {          // rounding down keeps the sum below the limit
        l[i].r = (uint8_t)((uint64_t)l[i].r * room / now);
        l[i].g = (uint8_t)((uint64_t)l[i].g * room / now);
        l[i].b = (uint8_t)((uint64_t)l[i].b * room / now);
    }
}

uint32_t lights_budget(bright_t b, unsigned darker) {
    const uint32_t idle = LIGHTS * LIGHT_IDLE_UA;
    return idle + (((b == BRIGHT_EVENING ? BUDGET_EVENING_UA : BUDGET_DAY_UA) - idle) >> darker);
}

// ---- start
start_t start_choice(uint32_t held_ms) {
    if (held_ms >= STUCK_AFTER_MS) return START_LID_STUCK;      // nobody holds it that long: run as usual and show it
    return held_ms >= LOADER_FROM_MS ? START_LOADER : START_RUN;
}

// ---- lid
void lid_init(lid_t *l, bool closed, start_t start, uint32_t now) {
    const bool stuck = closed && start == START_LID_STUCK;
    *l = (lid_t){.raw = closed, .down = stuck, .stuck = stuck, .raw_since = now, .down_since = now};
}
lid_event_t lid_step(lid_t *l, bool closed, uint32_t now) {
    if (closed != l->raw) { l->raw = closed; l->raw_since = now; }
    if (l->raw != l->down && passed(now, l->raw_since) >= 30) {   // 30 ms the same: it means it
        l->down = l->raw;
        if (l->down) { l->down_since = now; return LID_NOTHING; }
        if (l->stuck) { l->stuck = false; return LID_FREED; }
        const uint32_t held = passed(now, l->down_since);
        return held < 1000 ? LID_PRESSED_SHORT : held >= 3000 ? LID_WANTS_SETUP : LID_NOTHING;
    }
    if (l->down && !l->stuck && passed(now, l->down_since) >= STUCK_AFTER_MS) { l->stuck = true; return LID_STUCK; }
    return LID_NOTHING;
}

// ---- power
bool offer_step(offer_t *o, int mv, uint32_t now) {
    const bool above = mv >= OFFER_FROM_MV;
    if (above != o->above) { o->above = above; o->since = now; }
    if (o->above != o->plenty && passed(now, o->since) >= (above ? OFFER_FOR_MS : OFFER_GONE_MS)) o->plenty = above;
    return o->plenty;
}
void power_init(power_t *p, uint32_t now) { *p = (power_t){.state = POWER_WAIT, .since = now}; }
power_state_t power_step(power_t *p, bool frames, bool plenty, uint32_t now) {
    if (frames != p->frames) { p->frames = frames; p->since = now; }
    const uint32_t t = passed(now, p->since);
    if (frames && t >= FRAMES_FOR_MS) p->computer = true;
    if (plenty) return p->state = POWER_PLENTY;
    switch (p->state) {
    case POWER_PLENTY:                           // the port offers less from now on. A computer may do that when it goes to sleep, and is no charger then
        if (p->computer) p->state = POWER_COMPUTER; else { p->state = POWER_WAIT; p->since = now; }
        break;
    case POWER_WAIT:
        if (frames && t >= FRAMES_FOR_MS) p->state = POWER_COMPUTER;
        if (!frames && t >= NO_FRAMES_FOR_MS) p->state = POWER_CHARGER;
        break;
    case POWER_CHARGER:  if (frames && t >= FRAMES_FOR_MS) p->state = POWER_COMPUTER; break;    // a slow computer
    case POWER_COMPUTER: if (!frames && t >= QUIET_FOR_MS) p->state = POWER_ASLEEP; break;
    case POWER_ASLEEP:   if (frames) p->state = POWER_COMPUTER; break;
    }
    return p->state;
}

// ---- air
air_action_t air_step(air_t *a, bool sensor_on, bool radio_wants, bool new_reading, uint32_t now) {
    if (!sensor_on) { a->state = AIR_IDLE; a->since = now; return AIR_DO_NOTHING; }
    if (new_reading) a->fresh = true;
    if (radio_wants) a->wanted = now;
    switch (a->state) {
    case AIR_IDLE:
        if (radio_wants) { a->state = AIR_QUIET; a->since = now; return AIR_DO_NOTHING; }
        a->state = AIR_MEASURING; a->since = now; a->fresh = false; return AIR_START_SENSOR;
    case AIR_MEASURING:                          // between two pages there is always a reading, however often somebody asks
        if (radio_wants && (a->fresh || passed(now, a->since) >= READING_WAIT_MS)) {
            a->state = AIR_STOPPING; a->since = now; return AIR_STOP_SENSOR;
        }
        break;
    case AIR_STOPPING:
        if (passed(now, a->since) > SENSOR_STOP_MS) {   // milliseconds round down: one more, so that it is the whole time
            a->state = AIR_QUIET; a->since = a->wanted = now;
        }
        break;
    case AIR_QUIET:
        if (!radio_wants && passed(now, a->wanted) >= RADIO_LINGER_MS) {
            a->state = AIR_MEASURING; a->since = now; a->fresh = false; return AIR_START_SENSOR;
        }
        break;
    }
    return AIR_DO_NOTHING;
}

// ---- sensor
uint8_t scd_crc(const uint8_t two[2]) {          // CRC-8, polynomial 0x31, start 0xFF (SCD4x v1.7, section 3.12)
    uint8_t crc = 0xFF;
    for (int i = 0; i < 2; i++) {
        crc ^= two[i];
        for (int b = 0; b < 8; b++) crc = crc & 0x80 ? (uint8_t)(crc << 1 ^ 0x31) : (uint8_t)(crc << 1);
    }
    return crc;
}
bool scd_parse(const uint8_t n[9], reading_t *out) {
    for (int i = 0; i < 9; i += 3) if (scd_crc(n + i) != n[i + 2]) return false;
    out->ppm = n[0] << 8 | n[1];
    out->celsius = -45.0f + 175.0f * (float)(n[3] << 8 | n[4]) / 65535.0f;
    out->humidity = 100.0f * (float)(n[6] << 8 | n[7]) / 65535.0f;
    return true;
}
uint16_t scd_offset_word(float celsius) {
    if (celsius < 0) celsius = 0;
    if (celsius > 20) celsius = 20;
    return (uint16_t)(celsius * 65535.0f / 175.0f + 0.5f);
}
belief_state_t belief_step(belief_t *b, const reading_t *r) {
    const bool same = r->ppm == b->last.ppm && r->celsius == b->last.celsius && r->humidity == b->last.humidity;
    b->same_ppm = r->ppm == b->last.ppm ? b->same_ppm + 1 : 1;
    b->last = *r;
    b->same = same ? b->same + 1 : 1;
    b->low = r->ppm < BELIEF_LOW_PPM ? b->low + 1 : 0;
    if (b->same >= BELIEF_SAME_TIMES) { b->same = BELIEF_SAME_TIMES; return BELIEF_STUCK; }     // until something moves
    if (b->same_ppm >= BELIEF_SAME_PPM) { b->same_ppm = BELIEF_SAME_PPM; return BELIEF_STUCK; }
    return !b->low ? BELIEF_GOOD : b->low < BELIEF_LOW_TIMES ? BELIEF_DOUBT : BELIEF_LOW;
}

// ---- fresh air
void aired_step(aired_t *a, bool measuring, bool reading, int ppm, uint32_t now) {
    if (measuring) a->part_ms += passed(now, a->last);
    a->last = now;
    if (!measuring) a->calm = 0;
    while (a->part_ms >= 3600000) { a->part_ms -= 3600000; a->hours++; }
    if (!reading) return;
    a->calm = ppm >= BELIEF_LOW_PPM && ppm <= FRESH_BELOW_PPM ? a->calm + 1 : 0;
    if (a->calm >= FRESH_READINGS) { a->hours = a->part_ms = 0; }
}
bool aired_store(uint32_t stored, uint32_t hours) { return (hours < 250 ? hours : 250) != stored; }

// ---- calibration
void cal_start(cal_t *c, uint32_t now) { *c = (cal_t){.state = CAL_RUNNING, .since = now}; }
cal_state_t cal_step(cal_t *c, bool reading, int ppm, uint32_t now) {
    if (c->state != CAL_RUNNING) return c->state;
    if (reading) c->ring[c->n++ % FRESH_READINGS] = ppm;
    if (reading && c->n >= CAL_READINGS) {
        int lo = ppm, hi = ppm;
        for (int i = 0; i < FRESH_READINGS; i++) { if (c->ring[i] < lo) lo = c->ring[i]; if (c->ring[i] > hi) hi = c->ring[i]; }
        if (hi - lo <= CAL_SPREAD && hi <= CAL_MAX_PPM) return c->state = CAL_READY;
    }
    if (passed(now, c->since) >= CAL_GIVE_UP_MS) c->state = CAL_FAILED;
    return c->state;
}

// ---- warmth
void warmth_init(warmth_t *w, bool cold, uint32_t now) { *w = (warmth_t){.share = cold ? 0 : 1, .last = now}; }
float warmth_step(warmth_t *w, float offset, uint32_t lights_ua, bool radio, bool awake, uint32_t now) {
    const float part = 1 - expf(-(float)passed(now, w->last) / WARMTH_LAG_MS);
    const float more = WARMTH_RING_K * ((float)lights_ua * 5e-6f - WARMTH_RING_W) + (radio ? WARMTH_RADIO_K * (WARMTH_ONLINE_W - WARMTH_RADIO_W) : 0);
    w->last = now;
    w->share += part * ((awake ? 1 : 0) - w->share);
    w->more += part * ((awake ? more : 0) - w->more);
    const float k = offset * w->share + w->more;
    return k > 0 ? k : 0;
}
static float saturation(float c) { return expf(17.62f * c / (243.12f + c)); }      // Magnus, over water
void warmth_correct(reading_t *r, float k) {
    const float air = r->celsius - k, h = r->humidity * saturation(r->celsius) / saturation(air);
    r->celsius = air;
    r->humidity = h > 100 ? 100 : h;
}
bool health_step(health_t *h, bool measuring, bool new_reading, uint32_t now) {
    if (!measuring || new_reading) { h->last_good = now; return false; }
    if (passed(now, h->last_good) < SENSOR_SILENT_MS) return false;
    h->last_good = now;
    return true;
}

// ---- value
value_state_t value_step(value_t *v, bool reading, bool failed, bool low, uint32_t now) {
    if (reading) { v->state = VALUE_GOOD; v->at = now; }
    else if (failed) v->state = VALUE_FAULT;
    else if (low) v->state = VALUE_LOW;
    else if (v->state == VALUE_GOOD && passed(now, v->at) >= VALUE_OLD_MS) v->state = VALUE_NONE;
    return v->state;
}
int values_text(char *to, size_t size, value_state_t state, const reading_t *r, uint32_t age_s, uint32_t unaired_h) {
    if (state != VALUE_GOOD) return snprintf(to, size, "{\"state\":\"%s\",\"co2_ppm\":null}\n", state == VALUE_FAULT ? "sensor fault" : state == VALUE_LOW ? "reads too low" : "no reading yet");
    return snprintf(to, size, "{\"state\":\"ok\",\"co2_ppm\":%d,\"temperature_c\":%.1f,\"humidity_percent\":%.0f,\"age_s\":%u,\"unaired_h\":%u}\n", r->ppm, r->celsius, r->humidity, (unsigned)age_s, (unsigned)unaired_h);
}

// ---- radio
uint32_t message_us(size_t bytes) {              // 94 bytes round it: Wi-Fi 46, LLC 8, IP and TCP 40. Symbols of 4 us carry 24 bits
    return 20 + 4 * (uint32_t)((22 + 8 * (bytes + 94) + 23) / 24);
}
uint32_t join_pause(uint32_t before, uint32_t online_ms) {
    if (!before || online_ms >= 4 * 3600000u) return JOIN_PAUSE_MS;
    return before >= JOIN_PAUSE_MAX / 2 ? JOIN_PAUSE_MAX : 2 * before;
}

// ---- settings
bool form_field(const char *body, const char *name, char *to, size_t size) {
    const size_t w = strlen(name);
    for (const char *p = body; p; p = strchr(p, '&'), p = p ? p + 1 : NULL) {
        if (strncmp(p, name, w) || p[w] != '=') continue;
        size_t n = 0;
        for (p += w + 1; *p && *p != '&'; p++) {
            char c = *p == '+' ? ' ' : *p;
            if (*p == '%') {
                if (!isxdigit((unsigned char)p[1]) || !isxdigit((unsigned char)p[2])) return false;
                c = (char)strtol((char[]){p[1], p[2], 0}, NULL, 16); p += 2;
            }
            if (!c || n + 1 >= size) return false;
            to[n++] = c;
        }
        to[n] = 0;
        return true;
    }
    return false;
}
const char *settings_from_form(const char *body, const settings_t *old, settings_t *to) {
    char number[16], *end; *to = (settings_t){0};
    if (!form_field(body, "ssid", to->ssid, sizeof to->ssid)) return "The name of the network can have 32 characters at most.";
    if (!form_field(body, "password", to->password, sizeof to->password)) return "The password can have 63 characters at most.";
    const size_t l = strlen(to->password);
    if ((l && l < 8) || l > 63) return "The password must have 8 to 63 characters.";
    if (!l && !strcmp(to->ssid, old->ssid)) memcpy(to->password, old->password, sizeof to->password);     // left empty: keep the stored one
    if (!form_field(body, "altitude", number, sizeof number) || !isdigit((unsigned char)number[0])) return "Please give your height above sea level in metres, 0 to 3000.";
    const long a = strtol(number, &end, 10);
    if (*end || a > 3000) return "The height above sea level must be a whole number of metres, 0 to 3000.";
    to->altitude = (uint16_t)a;
    if (!form_field(body, "offset", number, sizeof number) || !isdigit((unsigned char)number[0])) return "The temperature correction must be 0 to 20 degrees.";
    to->offset = strtof(number, &end);
    return *end || to->offset > 20 ? "The temperature correction must be 0 to 20 degrees." : NULL;
}
bool form_asks_calibration(const char *body) { char v[4]; return form_field(body, "fresh", v, sizeof v) && !strcmp(v, "1"); }
int setup_text(char *to, size_t size, const char *html, const settings_t *s) {
    char name[6 * 32 + 1], height[8] = "", *w = name;              // a network can have any name, also one that looks like HTML
    for (const char *p = s->ssid; *p; p++) {
        if (strchr("&<>\"'", *p)) w += snprintf(w, sizeof name - (size_t)(w - name), "&#%d;", *p); else *w++ = *p;
    }
    *w = 0;
    if (s->altitude != ALTITUDE_UNKNOWN) snprintf(height, sizeof height, "%u", s->altitude);
    return snprintf(to, size, html, height, name, s->password[0] ? "stored; leave empty to keep it" : "", s->offset);
}

// ---- limiter
bool limit_step(limit_t *l, bool line_low, uint32_t lights_on_since, uint32_t now) {
    if (!line_low || passed(now, lights_on_since) < LIMIT_IGNORE_MS) { l->low = false; return false; }
    if (!l->low) { l->low = true; l->since = now; return false; }
    if (passed(now, l->since) < LIMIT_REAL_MS) return false;
    l->low = false;
    return true;
}
