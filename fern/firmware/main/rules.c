#include "rules.h"
#include <math.h>

void key_update(Key *k, uint32_t now, bool pressed)
{
    if (pressed != k->raw) {
        k->raw = pressed;
        k->changed = now;
    }
    if (k->raw != k->down && now - k->changed >= 20) {
        k->down = k->raw;
        if (k->down) k->start = k->changed;
        else {
            if (!k->locked && k->event == NONE)
                k->event = k->changed - k->start >= 5000 ? HOLD : TAP;
            k->locked = false;
        }
    }
    if (pressed && k->down && !k->locked && now - k->start >= 5000) {
        k->locked = true;
        k->event = HOLD;
    }
}

const char *explain(Failure error)
{
    switch (error) {
    case NO_ERROR: return "None.";
    case RESET_FAULT: return "Unexpected reset. Reports paused.";
    case RADIO_ERROR: return "Could not start the radio.";
    case JOIN_ERROR: return "Could not join Wi-Fi. Check network and signal.";
    case AUTH_ERROR: return "Wi-Fi login failed. Check the password.";
    case DHCP_ERROR: return "The router gave no address. Check DHCP.";
    case DNS_ERROR: return "Could not look up the broker. Check DNS.";
    case BROKER_ERROR: return "Broker did not answer. Check host and port.";
    case LOGIN_ERROR: return "Broker refused login. Check account and permissions.";
    case ACK_ERROR: return "Broker did not confirm the report.";
    case TIMEOUT_ERROR: return "Ran out of time before sending.";
    case SETUP_ERROR: return "Setup could not start. Check the setup password installation.";
    }
    return "Unknown error.";
}

// R15 510k and R16 200k leave 200/710 of BAT on IO3. low and high are what a meter check
// found at 3500 and 4200 mV, or 0. Revision B halves BAT and reads above 4400 here at any
// voltage. Refuse that before the correction can pull it back into the window.
int pack_mv(int pin, int low, int high)
{
    int mv = (71*pin + 10) / 20;
    if (mv < 2500 || mv > 4400) return -1;
    if (low >= 3300 && low <= 3700 && high >= 4000 && high <= 4400)
        mv = 3500 + (mv - low) * 700 / (high - low);
    return mv >= 2500 && mv <= 4400 ? mv : -1;
}

int checked_battery(int (*read_mv)(void))
{
    int mv = read_mv();
    return mv < 3700 || mv > 4400 ? read_mv() : mv;
}

void fault_pause(Cycle *c, uint64_t now)
{
    reported(c, false);
    c->next = now + PERIOD;
    c->fault_wait = true;
    c->error = RESET_FAULT;
}

Power protect(Cycle *c, uint64_t now, int mv, bool brownout)
{
    if (brownout) c->brown_until = now + 3600000;
    if (mv < 2500 || mv > 4400) {
        c->inhibit = true;
        return INVALID_BAT;
    }
    if (mv < 3700) c->low = true;
    if (mv > 3800) c->low = false;
    if (mv < 3600) c->inhibit = true;
    else if (mv >= 3700) c->inhibit = false;
    if (mv < 3300) return EMPTY;
    if (c->brown_until && (now < c->brown_until || mv < 3750)) return LIMITED;
    c->brown_until = 0;
    return c->inhibit ? LIMITED : READY;
}

bool cable_change(Cycle *c, uint64_t now, bool usb)
{
    bool inserted = usb && !c->usb;
    if (!usb && c->usb) c->air_after = now + PERIOD;
    c->usb = usb;
    return inserted;
}

Sleep sleep_plan(const Cycle *c, uint64_t now, Power p)
{
    Sleep plan = { .cable = !c->usb };
    if (p == INVALID_BAT) {
        plan.ms = 10800000;
        return plan;
    }
    if (p == EMPTY) {
        plan.ms = c->usb ? 3600000 : 0;
        return plan;
    }
    plan.key = !c->locked;
    plan.ms = c->next > now ? c->next - now : 1;
    if (c->usb && plan.ms > 60000) plan.ms = 60000;
    if (c->locked && plan.ms > 30000) plan.ms = 30000;
    return plan;
}

bool scheduled(Cycle *c, uint64_t now)
{
    if (now < c->next) return false;
    uint64_t missed = (now - c->next) / PERIOD;
    c->next = now + PERIOD - (now - c->next) % PERIOD;
    c->skip = missed >= c->skip ? 0 : c->skip - missed;
    if (!c->skip) c->fault_wait = false;
    return true;
}

bool eligible(Cycle *c, bool regular, bool manual)
{
    bool attempt = manual || (regular && !c->skip);
    if (regular && c->skip) --c->skip;
    return attempt;
}

void sampled(Cycle *c, bool regular, uint32_t random)
{
    if (++c->seq == 0) {
        c->session = random == c->session ? random + 1 : random;
        c->seq = 1;
    }
    if (regular && ++c->daily == 96) {
        c->daily = 0;
        c->discovery = true;
    }
}

void reported(Cycle *c, bool ack)
{
    c->fault_wait = false; // Fern survived the attempt. fault_pause sets it again.
    if (ack) {
        c->failures = c->skip = 0;
    } else {
        if (c->failures < 4) ++c->failures;
        c->skip = (1u << (c->failures - 1)) - 1;
    }
}

unsigned flashes(const Cycle *c, Power p, bool attempted, bool ack)
{
    if (c->usb || p <= EMPTY || !attempted) return 0;
    return c->low ? 3 : ack ? 1 : 2;
}

// SHT4x, pp. 3, 11–12, CRC table and command FDh.
uint8_t crc8(uint16_t word)
{
    uint8_t crc = 0xff;
    for (int shift = 8; shift >= 0; shift -= 8) {
        crc ^= word >> shift;
        for (int i = 0; i < 8; ++i)
            crc = (crc << 1) ^ ((crc & 0x80) ? 0x31 : 0);
    }
    return crc;
}

bool air_decode(const uint8_t data[6], double *temp, double *rh)
{
    uint16_t t = data[0] * 256 + data[1], h = data[3] * 256 + data[4];
    if (crc8(t) != data[2] || crc8(h) != data[5]) return false;
    *temp = -45 + 175.0 * t / 65535;
    *rh = fmin(100, fmax(0, -6 + 125.0 * h / 65535));
    return true;
}

int battery(int mv)
{
    static const int x[] = {3600,3700,3850,4000,4200}, y[] = {0,20,50,80,100};
    if (mv <= x[0]) return 0;
    for (int i = 1; i < 5; ++i) {
        if (mv <= x[i]) {
            int span = x[i] - x[i-1];
            return y[i-1] + ((mv - x[i-1]) * (y[i] - y[i-1]) + span/2) / span;
        }
    }
    return 100;
}

// Vishay 84323, p. 5, 100 ms row and polynomial example.
double lux(uint16_t raw, int range, double window)
{
    static const double scale[] = {0.5376, 0.2688, 0.0672};
    if (raw == UINT16_MAX || range < 0 || range > 2) return NAN;
    double x = raw * scale[range];
    if (x > 1000)
        x *= ((6.0135e-13*x - 9.3924e-9)*x + 8.1488e-5)*x + 1.0023;
    return x * window > 100000 ? NAN : x * window;
}

int next_range(int range, uint16_t raw)
{
    if (range && (raw == UINT16_MAX || (range == 2 && raw * .0672 > 100))) return 0;
    return range < 2 && raw <= 100 ? range + 1 : -1;
}

static bool valid_endpoint(Endpoint e, bool ratio)
{
    double max = ratio ? .5 : 2500;
    return e.set && e.value >= (ratio ? 0 : 10) && e.value <= max &&
           e.spread >= 0 && e.spread <= max;
}

bool calibrated(const Settings *s)
{
    double span = fabs(s->wet.value - s->dry.value);
    return valid_endpoint(s->dry, s->resistive) && valid_endpoint(s->wet, s->resistive) &&
           span + 1e-12 >= (s->resistive ? .015 : 50) &&
           span > 5 * fmax(s->dry.spread, s->wet.spread) + 1e-12;
}

double moisture(const Settings *s, int soil, int bat)
{
    if (!calibrated(s) || soil < 0 || bat <= 0) return NAN;
    double reading = s->resistive ? (double)soil/bat : soil;
    return fmin(100, fmax(0, 100*(reading - s->dry.value)/(s->wet.value - s->dry.value)));
}

// On USB Fern may lie beside its pot. A probe in the air reads at or below the dry mark,
// and nobody should water a plant because of that.
double believable(double soil_pct, bool usb)
{
    return usb && soil_pct < 5 ? NAN : soil_pct;
}

Endpoint endpoint(double readings[5])
{
    for (int i = 0; i < 5; i++) {
        if (!isfinite(readings[i]) || readings[i] < 0) return (Endpoint){0};
        for (int j = i; j && readings[j] < readings[j-1]; --j) {
            double tmp = readings[j];
            readings[j] = readings[j-1];
            readings[j-1] = tmp;
        }
    }
    return (Endpoint){readings[2], readings[4] - readings[0], true};
}
