#include "rules.h"
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct { char *p; size_t left; } Buffer;

#define APPEND(b, ...) do { \
    int written = snprintf((b).p, (b).left, __VA_ARGS__); \
    if (written < 0 || (size_t)written >= (b).left) return false; \
    (b).p += written; (b).left -= written; \
} while (0)

bool state_message(Message *m, const char *id, const Cycle *c, const Sample *s)
{
    Buffer topic = {m->topic, sizeof m->topic}, b = {m->body, sizeof m->body};
    APPEND(topic, "fern/%s/state", id);
    APPEND(b, "{\"v\":1,\"id\":\"%s\",\"session\":\"%08" PRIx32 "\",\"seq\":%" PRIu32
              ",\"ts\":", id, c->session, c->seq);
    if (s->ts > 0) APPEND(b, "%" PRId64, s->ts);
    else APPEND(b, "null");

    const double gain[] = {.125, .25, 1};
    bool light = s->raw >= 0 && s->range >= 0 && s->range < 3;
    bool air = !s->air_inhibit && isfinite(s->temp) && isfinite(s->rh);
    bool bat = s->bat >= 2500 && s->bat <= 4400;
    // Fern comes out of the pot to charge: a probe in the air is not a dry plant.
    const struct { const char *key; double value; int digits; } fields[] = {
        {"soil_pct", s->probe == GOOD && !s->uncalibrated && !c->usb ? s->pct : NAN, 0},
        {"soil_mv", s->soil >= 0 && s->probe != FAILED ? s->soil : NAN, 0},
        {"temp_c", air ? s->temp : NAN, 1}, {"rh_pct", air ? s->rh : NAN, 1},
        {"lux", light && s->raw != UINT16_MAX && s->light <= 100000 ? s->light : NAN, 2},
        {"als_raw", light ? s->raw : NAN, 0}, {"als_gain", light ? gain[s->range] : NAN, 3},
        {"bat_mv", bat ? s->bat : NAN, 0},
        {"bat_pct", bat && !c->usb ? battery(s->bat) : NAN, 0},
        {"rssi_dbm", s->rssi < 0 ? s->rssi : NAN, 0}
    };
    for (unsigned i = 0; i < sizeof fields/sizeof fields[0]; ++i) {
        APPEND(b, ",\"%s\":", fields[i].key);
        if (isfinite(fields[i].value)) APPEND(b, "%.*f", fields[i].digits, fields[i].value);
        else APPEND(b, "null");
    }
    APPEND(b, ",\"low\":%s,\"usb\":%s,\"flags\":[",
           c->low ? "true" : "false", c->usb ? "true" : "false");
    const struct { const char *name; bool active; } flags[] = {
        {"no_time", s->ts <= 0}, {"uncalibrated", s->uncalibrated},
        {"probe_unstable", s->probe == UNSTABLE}, {"probe_zero", s->probe == ZERO},
        {"probe_error", s->probe == FAILED}, {"air_inhibit", s->air_inhibit},
        {"air_error", !s->air_inhibit && !air}, {"light_error", !light},
        {"light_sat", light && (s->raw == UINT16_MAX || !isfinite(s->light) || s->light > 100000)}
    };
    const char *sep = "";
    for (unsigned i = 0; i < sizeof flags/sizeof flags[0]; ++i) {
        if (flags[i].active) {
            APPEND(b, "%s\"%s\"", sep, flags[i].name);
            sep = ",";
        }
    }
    APPEND(b, "]}");
    return true;
}

bool discovery(Message *m, const char *id, const char *name, unsigned index)
{
    static const struct entity { const char *key, *name, *type, *unit; } list[] = {
        {"soil_pct", "Soil moisture", "moisture", "%"},
        {"soil_mv", "Probe ADC", "voltage", "mV"},
        {"temp_c", "Temperature", "temperature", "°C"},
        {"rh_pct", "Humidity", "humidity", "%"},
        {"lux", "Illuminance", "illuminance", "lx"},
        {"bat_mv", "Battery voltage", "voltage", "mV"},
        {"bat_pct", "Battery", "battery", "%"},
        {"rssi_dbm", "Signal strength", "signal_strength", "dBm"},
        {"low", "Battery low", "battery", NULL},
        {"usb", "USB power", "plug", NULL}
    };
    _Static_assert(sizeof list/sizeof list[0] == ENTITIES, "discovery count");
    if (index >= ENTITIES) return false;
    const struct entity *e = &list[index];
    Buffer topic = {m->topic, sizeof m->topic}, b = {m->body, sizeof m->body};
    APPEND(topic, "homeassistant/%s/fern_%s_%s/config",
           e->unit ? "sensor" : "binary_sensor", id, e->key);
    APPEND(b, "{\"name\":\"%s\",\"unique_id\":\"fern_%s_%s\","
              "\"state_topic\":\"fern/%s/state\",\"qos\":1,\"expire_after\":9000,\"device_class\":\"%s\",",
           e->name, id, e->key, id, e->type);
    if (e->unit) {
        APPEND(b, "\"value_template\":\"{{ value_json.%s }}\","
                  "\"unit_of_measurement\":\"%s\",\"state_class\":\"measurement\",",
               e->key, e->unit);
    } else {
        APPEND(b, "\"value_template\":\"{{ 'ON' if value_json.%s else 'OFF' }}\","
                  "\"payload_on\":\"ON\",\"payload_off\":\"OFF\",", e->key);
    }
    APPEND(b, "\"device\":{\"identifiers\":[\"fern_%s\"],\"model\":\"Fern Rev B\",\"name\":\"", id);
    if (!valid_text(name, sizeof ((Settings *)0)->name)) return false;
    for (; *name; ++name) {
        if (*name == '"' || *name == '\\') APPEND(b, "\\");
        APPEND(b, "%c", *name);
    }
    APPEND(b, "\"}}");
    return true;
}

bool send_report(Publish send, void *ctx, Cycle *c, const Sample *s, const char *id,
                 const char *name)
{
    Message m;
    if (c->discovery) {
        for (unsigned i = 0; i < ENTITIES; ++i) {
            if (!discovery(&m, id, name, i) || !send(ctx, &m, 1, true)) return false;
        }
        c->discovery = false;
    }
    return state_message(&m, id, c, s) && send(ctx, &m, 1, true);
}
