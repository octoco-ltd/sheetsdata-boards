// Runs on any computer: test/run.sh. Tests the rules of main/logic.c, not the chip.
#include "../main/logic.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int done, failed;
#define CHECK(x) do { done++; if (!(x)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static void dial(void) {
    CHECK(dial_count(0) == 1); CHECK(dial_count(399) == 1); CHECK(dial_count(400) == 1); CHECK(dial_count(499) == 1);
    CHECK(dial_count(500) == 2); CHECK(dial_count(1000) == 7); CHECK(dial_count(1400) == 11); CHECK(dial_count(2000) == 17);
    CHECK(dial_count(2300) == 20); CHECK(dial_count(2400) == 21); CHECK(dial_count(40000) == 21);
    CHECK(dial_count_calm(6, 1005) == 6); CHECK(dial_count_calm(6, 1025) == 7); CHECK(dial_count_calm(7, 985) == 7); CHECK(dial_count_calm(7, 975) == 6);
    CHECK(dial_count_calm(0, 1005) == 7); CHECK(dial_count_calm(3, 2400) == 21);
    for (int ppm = 0; ppm <= 6000; ppm += 7) for (int b = 0; b < BRIGHT_COUNT; b++) {
        rgb_t l[LIGHTS]; const int n = dial_count(ppm); dial_draw(n, (bright_t)b, l); int on = 0;
        for (int i = 0; i < LIGHTS; i++) { on += l[i].r || l[i].g || l[i].b; if (i >= n) CHECK(!l[i].r && !l[i].g && !l[i].b); }
        CHECK(on == (b == BRIGHT_OFF ? 0 : n));
        CHECK(lights_current(l) <= (b == BRIGHT_EVENING ? BUDGET_EVENING_UA : BUDGET_DAY_UA));
        if (b == BRIGHT_DAY) { const bool green = !l[0].r && l[0].g, red = l[0].r && !l[0].g, amber = l[0].r && l[0].g; CHECK(ppm < 1000 ? green : ppm < 2000 ? amber : red); }
    }
    for (int n = 1; n <= LIGHTS; n++) {                          // evening: every light much darker than by day, none of them gone, the same colour
        rgb_t d[LIGHTS], e[LIGHTS]; dial_draw(n, BRIGHT_DAY, d); dial_draw(n, BRIGHT_EVENING, e);
        const uint32_t idle = LIGHTS * LIGHT_IDLE_UA; CHECK((lights_current(e) - idle) * 5 < lights_current(d) - idle);
        for (int i = 0; i < n; i++) { CHECK(e[i].r || e[i].g); CHECK(!d[i].r == !e[i].r && !d[i].g == !e[i].g); }
        for (unsigned darker = 0; darker <= 2; darker++) for (int b = 0; b < BRIGHT_OFF; b++) {      // a limiter reported once or twice: darker, but still there
            rgb_t l[LIGHTS]; dial_draw(n, (bright_t)b, l); lights_fit(l, lights_budget((bright_t)b, darker)); CHECK(l[0].r || l[0].g); CHECK(l[n - 1].r || l[n - 1].g);
        }
    }
    CHECK(lights_budget(BRIGHT_DAY, 0) == BUDGET_DAY_UA); CHECK(lights_budget(BRIGHT_DAY, 1) < 31000); CHECK(lights_budget(BRIGHT_EVENING, 0) == BUDGET_EVENING_UA);
    rgb_t white[LIGHTS]; memset(white, 255, sizeof white); CHECK(lights_current(white) == 21 * 500 + 21 * 15000);
    lights_fit(white, 50000); CHECK(lights_current(white) <= 50000 && lights_current(white) > 45000 && white[0].r == white[0].g && white[0].g == white[0].b);
    memset(white, 255, sizeof white); lights_fit(white, 5000); CHECK(white[0].r == 0);      // less than the idle current: dark
}
static void start(void) {
    CHECK(start_choice(0) == START_RUN); CHECK(start_choice(900) == START_RUN); CHECK(start_choice(1000) == START_LOADER);
    CHECK(start_choice(9999) == START_LOADER); CHECK(start_choice(10000) == START_LID_STUCK);
    CHECK(!start_carefully(0)); CHECK(!start_carefully(2)); CHECK(start_carefully(3)); CHECK(start_carefully(200));
}
static lid_event_t hold(lid_t *l, uint32_t *t, bool closed, uint32_t ms) {
    lid_event_t last = LID_NOTHING;
    for (uint32_t e = *t + ms; *t != e; *t += 10) { const lid_event_t x = lid_step(l, closed, *t); if (x) last = x; }
    return last;
}
static void lid(void) {
    lid_t l = {0}; uint32_t t = 0xFFFFF000u;                    // the clock wraps during the test
    CHECK(hold(&l, &t, false, 500) == LID_NOTHING);
    CHECK(hold(&l, &t, true, 20) == LID_NOTHING); CHECK(hold(&l, &t, false, 200) == LID_NOTHING);      // a bounce
    CHECK(hold(&l, &t, true, 300) == LID_NOTHING); CHECK(l.down); CHECK(hold(&l, &t, false, 200) == LID_PRESSED_SHORT);
    hold(&l, &t, true, 2000); CHECK(hold(&l, &t, false, 200) == LID_NOTHING);                          // undecided: nothing
    hold(&l, &t, true, 4000); CHECK(hold(&l, &t, false, 200) == LID_WANTS_SETUP);
    CHECK(hold(&l, &t, true, 11000) == LID_STUCK); CHECK(l.stuck); CHECK(hold(&l, &t, true, 60000) == LID_NOTHING);
    CHECK(hold(&l, &t, false, 200) == LID_FREED); CHECK(!l.stuck);                                      // freed: not a press
    CHECK(hold(&l, &t, true, 100) == LID_NOTHING); CHECK(hold(&l, &t, false, 100) == LID_PRESSED_SHORT);
}
static void lid_through_the_start(void) {
    lid_t l; uint32_t t = 10000; lid_init(&l, true, START_LID_STUCK, t); CHECK(l.stuck);                // held for ten seconds and longer: never the set-up
    CHECK(hold(&l, &t, true, 8000) == LID_NOTHING); CHECK(hold(&l, &t, false, 200) == LID_FREED);
    hold(&l, &t, true, 3500); CHECK(hold(&l, &t, false, 200) == LID_WANTS_SETUP);                       // afterwards it works as always
    lid_init(&l, false, START_RUN, t); CHECK(!l.stuck && !l.down); CHECK(hold(&l, &t, false, 5000) == LID_NOTHING);
}
static void values(void) {
    value_t v = {0}; const reading_t r = {1234, 21.46f, 45.2f}; char b[160];
    CHECK(value_step(&v, false, false, false, 0) == VALUE_NONE); CHECK(value_step(&v, true, false, false, 1000) == VALUE_GOOD); CHECK(value_step(&v, false, false, false, 60999) == VALUE_GOOD);
    CHECK(value_step(&v, false, false, false, 61000) == VALUE_NONE); CHECK(value_step(&v, true, false, false, 70000) == VALUE_GOOD); CHECK(value_step(&v, false, true, false, 90000) == VALUE_FAULT);
    CHECK(value_step(&v, false, false, false, 95000) == VALUE_FAULT); CHECK(value_step(&v, true, false, false, 0xFFFFFFFFu) == VALUE_GOOD); CHECK(value_step(&v, false, false, false, 5000) == VALUE_GOOD);    // over the end of the clock
    values_text(b, sizeof b, VALUE_GOOD, &r, 3, 12); CHECK(!strcmp(b, "{\"state\":\"ok\",\"co2_ppm\":1234,\"temperature_c\":21.5,\"humidity_percent\":45,\"age_s\":3,\"unaired_h\":12}\n"));
    values_text(b, sizeof b, VALUE_FAULT, &r, 3, 12); CHECK(!strcmp(b, "{\"state\":\"sensor fault\",\"co2_ppm\":null}\n"));
    values_text(b, sizeof b, VALUE_NONE, &r, 3, 12); CHECK(!strcmp(b, "{\"state\":\"no reading yet\",\"co2_ppm\":null}\n"));
    CHECK(value_step(&v, false, false, true, 6000) == VALUE_LOW); CHECK(value_step(&v, false, false, false, 90000) == VALUE_LOW); CHECK(value_step(&v, true, false, false, 90001) == VALUE_GOOD);
    values_text(b, sizeof b, VALUE_LOW, &r, 3, 12); CHECK(!strcmp(b, "{\"state\":\"reads too low\",\"co2_ppm\":null}\n"));
}
static void messages(void) {
    CHECK(message_us(MESSAGE_MAX) <= 500); CHECK(message_us(MESSAGE_MAX) > 400); CHECK(message_us(600) > 900); CHECK(MESSAGE_GAP_MS >= 20);        // the limits of calc/power.txt
    uint32_t p = 0; int joins = 0; for (uint64_t t = 0; t < 86400000u * 7ull; t += p) { p = join_pause(p, 0); joins++; } CHECK(p == JOIN_PAUSE_MAX); CHECK(joins < 50);    // a week without the network
    CHECK(JOIN_PAUSE_MAX > 4 * 3600000); CHECK(join_pause(JOIN_PAUSE_MAX, 5 * 3600000u) == JOIN_PAUSE_MS); CHECK(join_pause(0, 0) == JOIN_PAUSE_MS);
}
static void form(void) {
    const settings_t old = {.ssid = "home", .password = "a secret 1", .altitude = 1400, .offset = 4}; settings_t s; char b[2560], v[8];
    CHECK(!settings_from_form("altitude=1400&ssid=home&password=&offset=3.5", &old, &s)); CHECK(!strcmp(s.password, "a secret 1") && s.altitude == 1400 && s.offset == 3.5f);
    CHECK(!settings_from_form("altitude=0&ssid=other&password=&offset=4", &old, &s)); CHECK(!s.password[0] && !s.altitude && !strcmp(s.ssid, "other"));      // another network never gets the old password
    CHECK(!settings_from_form("altitude=12&ssid=caf%C3%A9+1&password=%26%3D%25+1234&offset=0", &old, &s)); CHECK(!strcmp(s.ssid, "caf\xc3\xa9 1") && !strcmp(s.password, "&=% 1234"));
    CHECK(!settings_from_form("altitude=12&ssid=&password=&offset=0", &old, &s)); CHECK(!s.ssid[0] && !s.password[0] && s.altitude == 12);
    CHECK(settings_from_form("ssid=home&password=&offset=4", &old, &s)); CHECK(settings_from_form("altitude=&ssid=home&password=&offset=4", &old, &s)); CHECK(settings_from_form("altitude=3001&ssid=home&password=&offset=4", &old, &s));
    CHECK(settings_from_form("altitude=12x&ssid=home&password=&offset=4", &old, &s)); CHECK(settings_from_form("altitude=12&ssid=home&password=&offset=4x", &old, &s)); CHECK(settings_from_form("altitude=-5&ssid=home&password=&offset=4", &old, &s)); CHECK(settings_from_form("altitude=5&ssid=home&password=short&offset=4", &old, &s)); CHECK(settings_from_form("altitude=5&ssid=home&password=&offset=21", &old, &s));
    CHECK(settings_from_form("altitude=5&ssid=123456789012345678901234567890123&password=&offset=4", &old, &s)); CHECK(!form_field("ssidx=1", "ssid", v, sizeof v)); CHECK(!form_field("a=%4", "a", v, sizeof v)); CHECK(!form_field("a=%00", "a", v, sizeof v));
    const char *page = "h=%s n=%s p=%s o=%.1f";
    CHECK(form_asks_calibration("altitude=5&fresh=1&offset=12")); CHECK(!form_asks_calibration("altitude=5&offset=12")); CHECK(!form_asks_calibration("fresh=0")); CHECK(!form_asks_calibration("fresh=11111111"));
    setup_text(b, sizeof b, page, &old); CHECK(!strcmp(b, "h=1400 n=home p=stored; leave empty to keep it o=4.0")); CHECK(!strstr(b, "secret"));
    const settings_t odd = {.ssid = "\"><b>&'", .altitude = ALTITUDE_UNKNOWN}; setup_text(b, sizeof b, page, &odd); CHECK(!strcmp(b, "h= n=&#34;&#62;&#60;b&#62;&#38;&#39; p= o=0.0"));
}
static power_state_t run(power_t *p, uint32_t *t, bool frames, uint32_t ms) { for (uint32_t e = *t + ms; *t != e; *t += 10) power_step(p, frames, false, *t); return p->state; }
static void power(void) {
    power_t p; uint32_t t = 5000; power_init(&p, t);
    CHECK(run(&p, &t, false, 1500) == POWER_WAIT); CHECK(run(&p, &t, true, 900) == POWER_WAIT); CHECK(run(&p, &t, true, 200) == POWER_COMPUTER);
    CHECK(run(&p, &t, false, 2900) == POWER_COMPUTER); CHECK(run(&p, &t, false, 200) == POWER_ASLEEP); CHECK(run(&p, &t, false, 100000) == POWER_ASLEEP);
    CHECK(run(&p, &t, true, 20) == POWER_COMPUTER);
    power_init(&p, t); CHECK(run(&p, &t, false, 1990) == POWER_WAIT); CHECK(run(&p, &t, false, 50) == POWER_CHARGER); CHECK(run(&p, &t, false, 1000000) == POWER_CHARGER);
    CHECK(run(&p, &t, true, 1100) == POWER_COMPUTER);
}
static void offer(void) {
    offer_t o = {0}; uint32_t t = 0xFFFFFF00u; bool p = false;                                       // over the end of the clock
#define FOR(mv, ms) for (uint32_t e = t + (ms); t != e; t += 10) p = offer_step(&o, mv, t)
    FOR(-1, 5000); CHECK(!p); FOR(0, 1000); CHECK(!p); FOR(610 + 12, 5000); CHECK(!p);               // the most of a port with the USB standard, and the converter's error
    FOR(700 - 12, 190); CHECK(!p); FOR(700 - 12, 30); CHECK(p); FOR(1300, 1000); CHECK(p);            // the least at 1.5 A
    FOR(400, 20); CHECK(p); FOR(900, 20); CHECK(p); FOR(400, 50); CHECK(!p);                          // a needle, and a port that takes it back
    FOR(900, 150); FOR(400, 20); FOR(900, 150); CHECK(!p);
#undef FOR
    power_t w; power_init(&w, 0); CHECK(power_step(&w, false, true, 10) == POWER_PLENTY); CHECK(power_step(&w, true, true, 5000) == POWER_PLENTY);
    for (uint32_t k = 5000; k < 50000; k += 10) CHECK(power_step(&w, false, true, k) == POWER_PLENTY);         // the computer sleeps: with plenty nobody has to
    CHECK(power_step(&w, false, false, 50000) == POWER_WAIT); uint32_t k = 50000; while (power_step(&w, false, false, k) == POWER_WAIT && k < 60000) k += 10;
    CHECK(w.state == POWER_CHARGER && k >= 52000 && k < 52100);
}
static void belief(void) {
    belief_t b = {0}; belief_state_t s = BELIEF_GOOD; reading_t r = {800, 30, 40};
    for (int i = 1; i < 1000; i++) { s = belief_step(&b, &r); CHECK((s == BELIEF_STUCK) == (i >= BELIEF_SAME_TIMES)); }        // a sensor that hangs
    for (int i = 0; i < 1000; i++) { r.celsius += i % 2 ? .01f : -.01f; r.ppm = 810 + i / 700; CHECK(belief_step(&b, &r) == BELIEF_GOOD); }
    for (int i = 0; i < 1000; i++) { r.humidity = 40 + (float)(i % 2); r.ppm = 850 + i / 700; CHECK(belief_step(&b, &r) == BELIEF_GOOD); }                                            // one of the three is enough
    r.ppm = 900; for (int i = 1; i < 2000; i++) { r.celsius += i % 2 ? .01f : -.01f; CHECK((belief_step(&b, &r) == BELIEF_STUCK) == (i >= BELIEF_SAME_PPM)); } r.ppm = 901; CHECK(belief_step(&b, &r) == BELIEF_GOOD);      // warm and alive, but its CO2 stands still
    r.ppm = 299; for (int i = 1; i <= 30; i++) { r.celsius += .01f; CHECK(belief_step(&b, &r) == (i < BELIEF_LOW_TIMES ? BELIEF_DOUBT : BELIEF_LOW)); }
    r.ppm = 300; CHECK(belief_step(&b, &r) == BELIEF_GOOD); r.ppm = 0; CHECK(belief_step(&b, &r) == BELIEF_DOUBT);
}
static void fresh_air(void) {
    aired_t a = {.last = 0xFFFF0000u}; uint32_t t = 0xFFFF0000u; CHECK(aired_asc(&a));
#define AIR(ppm, n, m) for (int i = 0; i < (n); i++) { t += 5000; aired_step(&a, m, m, ppm, t); }
    AIR(900, 720 * 100, true); CHECK(a.hours == 100 && aired_asc(&a)); AIR(0, 7200, false); CHECK(a.hours == 100);      // only measuring counts
    AIR(900, 720 * 44, true); CHECK(a.hours == 144 && !aired_asc(&a));                                                  // off before its 156 hours are over
    AIR(580, 35, true); AIR(581, 1, true); AIR(580, 35, true); CHECK(a.hours == 144); AIR(580, 1, true); CHECK(!a.hours && aired_asc(&a));
    AIR(900, 720, true); AIR(430, 30, true); AIR(0, 1, false); AIR(430, 30, true); CHECK(a.hours == 1); AIR(430, 6, true); CHECK(!a.hours);      // three minutes without a break
    AIR(900, 720 * 10, true); AIR(250, 100, true); CHECK(a.hours == 10);                                                // too low is no fresh air
#undef AIR
    CHECK(ASC_UNTIL_H < ASC_PERIOD_H && ASC_PERIOD_H % 4 == 0); CHECK(!aired_store(3, 3)); CHECK(aired_store(0, 1)); CHECK(aired_store(8, 0)); CHECK(aired_store(3, 0)); CHECK(!aired_store(0, 0)); CHECK(!aired_store(250, 252));
    cal_t c = {0}; CHECK(cal_step(&c, true, 430, 0) == CAL_OFF); cal_start(&c, 1000); for (int i = 1; i < CAL_READINGS; i++) CHECK(cal_step(&c, true, 480 + i % 50, 1000 + 5000u * (unsigned)i) == CAL_RUNNING);
    CHECK(cal_step(&c, true, 500, 400000) == CAL_READY);
    cal_start(&c, 0); cal_state_t s = CAL_RUNNING; uint32_t k = 0; for (; s == CAL_RUNNING && k < 2000000; k += 5000) s = cal_step(&c, true, 430 + (k / 5000 % 30) * 5, k); CHECK(s == CAL_FAILED && k <= CAL_GIVE_UP_MS + 5000);   // it doesn't keep still
    cal_start(&c, 0); s = CAL_RUNNING; for (k = 0; s == CAL_RUNNING && k < 2000000; k += 5000) s = cal_step(&c, true, 1100, k); CHECK(s == CAL_FAILED);                     // a stale room
    cal_start(&c, 0); s = CAL_RUNNING; for (k = 0; s == CAL_RUNNING && k < 600000; k += 5000) s = cal_step(&c, true, k < 200000 ? 900 : 480, k); CHECK(s == CAL_READY && k > 200000 + 5000 * (FRESH_READINGS - 2));     // carried outside first
    cal_start(&c, 0); CHECK(cal_step(&c, false, 0, CAL_GIVE_UP_MS) == CAL_FAILED);                                                                                      // no sensor
}
static void warmth(void) {
    warmth_t w; warmth_init(&w, true, 0); CHECK(warmth_step(&w, 12, 38000, false, true, 0) < .1f);                       // just plugged in: nothing is warm yet
    float k = 0; for (uint32_t t = 1000; t <= 600000; t += 1000) k = warmth_step(&w, 12, 38000, false, true, t);
    CHECK(fabsf(k - 12 * .632f) < .1f); for (uint32_t t = 601000; t <= 6000000; t += 1000) k = warmth_step(&w, 12, 38000, false, true, t);
    CHECK(fabsf(k - 12) < .1f); for (uint32_t t = 6001000; t <= 12000000; t += 1000) { k = warmth_step(&w, 12, 0, false, true, t); } CHECK(fabsf(k - (12 - 14 * .19f)) < .1f);
    for (uint32_t t = 12001000; t <= 18000000; t += 1000) { k = warmth_step(&w, 12, 50000, true, true, t); } CHECK(fabsf(k - (12 + 14 * .06f + 15 * .05f)) < .1f);
    CHECK(fabsf(warmth_step(&w, 10, 50000, true, true, 18000000) - (k - 2)) < .01f);                                      // somebody corrects the offset: at once
    warmth_step(&w, 0, 0, false, false, 18000000 + 7200000); CHECK(warmth_step(&w, 12, 0, false, true, 25200000) < .2f);   // two hours asleep: cold again
    warmth_init(&w, false, 0); CHECK(warmth_step(&w, 12, 38000, false, true, 0) == 12); CHECK(warmth_step(&w, 0, 0, false, true, 600000) == 0);          // never warmer than the sensor says
    reading_t r = {800, 34, 25}; warmth_correct(&r, 12); CHECK(r.celsius == 22 && r.ppm == 800); CHECK(fabsf(r.humidity - 50.3f) < .3f);                    // 53.2 hPa at 34 C, 26.4 at 22 C
    r = (reading_t){800, 34, 60}; warmth_correct(&r, 12); CHECK(r.humidity == 100);
}
// A small world: the sensor needs 5 s for a reading; the radio wants to send in a random pattern. Never both.
static void air(void) {
    air_t a = {0}; bool sensor = false; uint32_t s_since = 0, stopped = 0, seed = 1; int readings = 0, sent = 0, wait = 0, longest = 0, between = 0, starved = 0; bool wants = false;
    for (uint32_t t = 0; t < 3600000; t += 10) {
        seed = seed * 1103515245u + 12345u; if ((seed >> 16) % 300 == 0) wants = !wants;
        bool r = false; if (sensor && t - s_since >= 5000) { r = true; s_since = t; readings++; between++; }
        switch (air_step(&a, true, wants, r, t)) {
        case AIR_START_SENSOR: CHECK(!sensor); sensor = true; s_since = t; between = 0; break;
        case AIR_STOP_SENSOR: CHECK(sensor); sensor = false; stopped = t; if (!between) starved++; break;
        default: break;
        }
        if (wants && air_may_send(&a)) { sent++; CHECK(!sensor); if (stopped) CHECK(t - stopped > SENSOR_STOP_MS); wait = 0; }
        else if (wants) { wait += 10; if (wait > longest) longest = wait; } else wait = 0;
    }
    CHECK(readings > 200); CHECK(sent > 1000); CHECK(starved == 0); CHECK(longest <= READING_WAIT_MS + SENSOR_STOP_MS + 20);
    a = (air_t){0}; CHECK(air_step(&a, true, false, false, 0) == AIR_START_SENSOR);             // a silent sensor doesn't block the page for ever
    air_action_t x = AIR_DO_NOTHING; uint32_t t = 10; for (; t < 60000 && x != AIR_STOP_SENSOR; t += 10) x = air_step(&a, true, true, false, t);
    CHECK(x == AIR_STOP_SENSOR && t <= READING_WAIT_MS + 20);
    CHECK(air_step(&a, false, true, false, t) == AIR_DO_NOTHING); CHECK(air_may_send(&a));      // sensor without supply: the radio is free
}
static void sensor(void) {
    CHECK(scd_crc((const uint8_t[]){0xBE, 0xEF}) == 0x92);                                       // the datasheet's own examples: p.23, p.9, p.10
    const uint8_t good[9] = {0x01, 0xF4, 0x33, 0x66, 0x67, 0xA2, 0x5E, 0xB9, 0x3C}; reading_t r = {0};
    CHECK(scd_parse(good, &r)); CHECK(r.ppm == 500); CHECK(fabsf(r.celsius - 25.0f) < .01f); CHECK(fabsf(r.humidity - 37.0f) < .01f);
    for (int i = 0; i < 72; i++) { uint8_t bad[9]; memcpy(bad, good, 9); bad[i / 8] ^= 1 << i % 8; CHECK(!scd_parse(bad, &r)); }
    CHECK(scd_offset_word(5.4f) == 0x07E6); CHECK(scd_offset_word(6.2f) == 0x0912); CHECK(scd_offset_word(-3) == 0); CHECK(scd_offset_word(99) == scd_offset_word(20));
    health_t h = {0}; int restarts = 0; for (uint32_t t = 0; t < 60000; t += 10) { restarts += health_step(&h, true, t < 30000 && t % 5000 == 0, t); } CHECK(restarts == 1);
    h.last_good = 0; CHECK(!health_step(&h, false, false, 500000)); CHECK(!health_step(&h, true, false, 500010));
}
static void limiter(void) {
    limit_t l = {0}; int n = 0; for (uint32_t t = 1000; t < 1015; t++) { n += limit_step(&l, true, 1000, t); } CHECK(n == 0);     // C44 fills
    for (uint32_t t = 1015; t < 1025; t++) { n += limit_step(&l, false, 1000, t); } CHECK(n == 0);
    for (uint32_t t = 2000; t < 2005; t++) { n += limit_step(&l, true, 1000, t); } limit_step(&l, false, 1000, 2005); CHECK(n == 0);  // a needle
    for (uint32_t t = 3000; t < 3012; t++) { n += limit_step(&l, true, 1000, t); } CHECK(n == 1);
}
int main(void) { dial(); start(); lid(); lid_through_the_start(); values(); messages(); form(); power(); offer(); belief(); fresh_air(); warmth(); air(); sensor(); limiter(); printf("%d checks, %d failed\n", done, failed); return failed != 0; }
