#include "logic.h"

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
    // up to 1000 ppm (7 lights) green, up to 2000 (17) amber, above red; the length says the same
    const rgb_t green = {0, 255, 30}, amber = {255, 100, 0}, red = {255, 0, 0}, dark = {0, 0, 0};
    const rgb_t c = count <= 7 ? green : count <= 17 ? amber : red;
    for (int i = 0; i < LIGHTS; i++) out[i] = b != BRIGHT_OFF && i < count ? c : dark;
    lights_fit(out, b == BRIGHT_EVENING ? BUDGET_EVENING_UA : BUDGET_DAY_UA);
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

// ---- start
start_t start_choice(uint32_t held_ms) {
    if (held_ms >= STUCK_AFTER_MS) return START_LID_STUCK;      // nobody holds it that long: run as usual and show it
    return held_ms >= LOADER_FROM_MS ? START_LOADER : START_RUN;
}

// ---- lid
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
void power_init(power_t *p, uint32_t now) { *p = (power_t){POWER_WAIT, false, now}; }
power_state_t power_step(power_t *p, bool frames, uint32_t now) {
    if (frames != p->frames) { p->frames = frames; p->since = now; }
    const uint32_t t = passed(now, p->since);
    switch (p->state) {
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
        // ms() rounds down. Wait past the boundary to allow a full 500 ms.
        if (passed(now, a->since) > SENSOR_STOP_MS) { a->state = AIR_QUIET; a->since = a->wanted = now; }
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
bool health_step(health_t *h, bool measuring, bool new_reading, uint32_t now) {
    if (!measuring || new_reading) { h->last_good = now; return false; }
    if (passed(now, h->last_good) < SENSOR_SILENT_MS) return false;
    h->last_good = now;
    return true;
}

// ---- limiter
bool limit_step(limit_t *l, bool line_low, uint32_t lights_on_since, uint32_t now) {
    if (!line_low || passed(now, lights_on_since) < LIMIT_IGNORE_MS) { l->low = false; return false; }
    if (!l->low) { l->low = true; l->since = now; return false; }
    if (passed(now, l->since) < LIMIT_REAL_MS) return false;
    l->low = false;
    return true;
}
