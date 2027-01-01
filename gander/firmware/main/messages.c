#include "rules.h"
#include <stdio.h>
#include <string.h>

const char *mode_name(Mode m)
{
    static const char *names[] = {"disarmed", "arming", "armed_away", "armed_home", "pending", "triggered"};
    return names[m];
}

const char *reason_name(Reason r)
{
    static const char *names[] = {"", "alarm", "tamper", "mains_lost", "battery_low", "armed",
                                  "disarmed", "wrong_code", "fault", "restored", "bypass", "refused", "cleared", "alive",
                                  "battery_test_due"};
    return names[r];
}

void encode(const Event *e, uint8_t out[FRAME_SIZE])
{
    out[0] = 0x10 | e->reason;
    out[1] = e->mode;
    out[2] = e->zone;
    out[3] = e->flags;
    for (int i = 0; i < 4; ++i) out[4+i] = e->seq >> (24-8*i);
    out[8] = e->battery >> 8;
    out[9] = e->battery;
}

Action downlink(const uint8_t *bytes, size_t len, uint32_t *last)
{
    if (len != 5 || bytes[0] < 0x11 || bytes[0] > 0x13) return DENIED;
    uint32_t counter = 0;
    for (size_t i = 1; i < len; ++i) counter = counter * 256 + bytes[i];
    if (counter <= *last) return DENIED;
    *last = counter;
    return bytes[0] == 0x11 ? ARM_AWAY : bytes[0] == 0x12 ? ARM_HOME : DISARM;
}

bool duty(Ledger *ledger, uint64_t now, unsigned ms)
{
    if (!ms || ms > 3000 || now < ledger->time) return false;
    uint64_t slot = now / 300000;
    uint64_t previous = ledger->time / 300000;
    for (uint64_t i = previous+1; i <= slot && i <= previous+13; ++i)
        ledger->air[i%13] = 0;
    unsigned sum = 0;
    for (unsigned i=0; i<13; ++i) sum += ledger->air[i];
    if (sum + ms > 33000) return false;
    ledger->time = now;
    ledger->air[slot%13] += ms;
    return true;
}

bool accept_command(bool retained, bool duplicate, int offset, int total, int length,
                    const char *data, const char *expected, int topic_len, const char *topic)
{
    return !retained && !duplicate && offset == 0 && length == total &&
           length > 0 && length < 32 && !memchr(data, 0, length) &&
           topic_len == (int)strlen(expected) && !memcmp(topic, expected, topic_len);
}

bool state_update(Reporter *r, View v, uint64_t now, char *body, size_t size)
{
    if (now < r->next && r->last == v.mode && r->bell == v.bell && r->previous[0]) return false;
    v.bat = (v.bat+25)/50*50;
    v.rail = (v.rail+10)/20*20;
    v.ibat = (v.ibat+(v.ibat < 0 ? -25 : 25))/50*50;
    v.rssi = (v.rssi-2)/5*5;
    if (now < r->analog && r->previous[0] && v.bat && r->bat && v.mode == r->last) {
        v.bat=r->bat;
        v.rail=r->rail;
        v.ibat=r->ibat;
        v.rssi=r->rssi;
    } else {
        r->bat=v.bat;
        r->rail=v.rail;
        r->ibat=v.ibat;
        r->rssi=v.rssi;
        r->analog=now+15000;
    }
    if (state_json(body,size,&v) <= 0 ||
        (now < r->refresh && !strcmp(r->previous,body))) return false;
    strcpy(r->previous,body);
    r->last = v.mode;
    r->bell = v.bell;
    r->next = now + 2000;
    r->refresh = now + 30000;
    return true;
}

int state_json(char *dst, size_t cap, const View *v)
{
    static const char *line[] = {"unknown", "short", "closed", "open", "cut", "trouble"};
    char zones[256];
    size_t used = 0;
    for (int i = 0; i < NZONE; ++i) {
        const char *state = v->unavailable & (1u<<i) &&
            (v->lines[i] == CLOSED || v->lines[i] == OPEN) ? "unavailable" : line[v->lines[i]];
        int n = snprintf(zones+used, sizeof zones-used, ",\"z%d\":\"%s\"", i+1, state);
        if (n < 0 || (size_t)n >= sizeof zones-used) return -1;
        used += n;
    }
    int n = snprintf(dst, cap,
        "{\"panel\":\"%s\",\"tamper\":%d,\"siren\":%d,\"mains\":%d,\"low\":%d,"
        "\"battery\":%d,\"trouble\":%d,\"gate\":%d,\"light\":%d,\"rssi\":%d,"
        "\"last\":%u,\"mask\":%u,\"ready\":%d,\"seq\":%lu,\"queued\":%u,"
        "\"proof\":%d,\"testing\":%d,\"ibat\":%d,\"rail\":%d,\"aux\":%d,"
        "\"cut\":%d,\"limited\":%d,\"phase\":%u,\"f0\":%u,\"f1\":%u,\"bypass\":%u,\"refusal\":%u,\"usb\":%u,"
        "\"tested\":%u,\"due\":%u,\"warmth\":%u,\"wall\":%d,\"magnet\":%d,\"feed\":%u,"
        "\"weak\":%u,\"small\":%d,\"ill\":%u,\"online\":%d,\"rev\":%d%s}",
        mode_name(v->mode), !!v->tamper, v->bell, v->mains, v->low, v->bat,
        v->trouble, v->gate, v->light, v->rssi, v->trigger, v->tamper, v->ready,
        (unsigned long)v->seq, v->pending, v->proof, v->testing, v->ibat, v->rail,
        v->aux, v->cut, v->limited, v->phase, v->flags[0], v->flags[1], v->bypass, v->refusal, v->usb,
        v->tested, v->days, v->warmth, v->wall, v->magnet, v->wrong_supply ? 3 : v->feed,
        v->weak, v->small, v->ill, v->online, v->rev_b, zones);
    return n >= 0 && (size_t)n < cap ? n : -1;
}

int discover(char *topic, size_t cap, char *body, size_t size, const char *id,
             const Settings *s, unsigned i)
{
    static const char *keys[] = {"panel","tamper","siren","mains","low","trouble","gate","light",
                                  "battery","rssi","last","z1","z2","z3","z4","z5","z6","z7","z8"};
    static const char *names[] = {"Alarm","Tamper","Siren","Mains","Low battery","Trouble",
                                  "Gate","Light","Battery","Signal","Last trigger"};
    if (i == 19) {
        int n = snprintf(topic, cap, "homeassistant/text/gander_%s_clear/config", id);
        if (n < 0 || (size_t)n >= cap) return -1;
        n = snprintf(body, size, "{\"name\":\"Clear faults with code\",\"unique_id\":\"gander_%s_clear\","
            "\"device\":{\"identifiers\":[\"gander_%s\"]},\"command_topic\":\"gander/%s/ha\","
            "\"command_template\":\"CLEAR {{ value }}\",\"mode\":\"password\",\"max\":8,"
            "\"state_topic\":\"gander/%s/state\","
            "\"value_template\":\"{{ '' }}\",\"availability_topic\":\"gander/%s/availability\","
            "\"retain\":false,\"optimistic\":false}", id,id,id,id,id);
        return n >= 0 && (size_t)n < size ? n : -1;
    }
    if (i >= sizeof keys / sizeof *keys) return -1;
    const char *key = keys[i];
    const char *kind = !i ? "alarm_control_panel" : (i < 8 || i >= 11) ? "binary_sensor" : "sensor";
    int n = snprintf(topic, cap, "homeassistant/%s/gander_%s_%s/config", kind, id, key);
    if (n < 0 || (size_t)n >= cap) return -1;
    if (i >= 11 && !s->zones[i-11].kind) {
        *body = 0;
        return 0;
    }
    char panel[256];
    snprintf(panel, sizeof panel, ",\"command_topic\":\"gander/%s/ha\","
        "\"code\":\"REMOTE_CODE\",\"command_template\":\"{{ action }} {{ code }}\","
        "\"supported_features\":[\"arm_home\",\"arm_away\"]", id);
    const char *extra = !i ? panel : i < 8 ? ",\"payload_on\":\"1\",\"payload_off\":\"0\"" :
        i == 8 ? ",\"device_class\":\"voltage\",\"unit_of_measurement\":\"mV\"" :
        i == 9 ? ",\"device_class\":\"signal_strength\",\"unit_of_measurement\":\"dBm\"" : "";
    char value[192];
    if (i >= 11) {
        extra = ",\"payload_on\":\"ON\",\"payload_off\":\"OFF\"";
        snprintf(value, sizeof value, "{{ 'OFF' if value_json.%s == 'closed' else 'ON' if value_json.%s in ['short','open','cut','trouble'] else 'None' }}", key,key);
    } else snprintf(value, sizeof value, "{{ value_json.%s }}", key);
    n = snprintf(body, size, "{\"name\":\"%s\",\"unique_id\":\"gander_%s_%s\","
        "\"device\":{\"identifiers\":[\"gander_%s\"],\"name\":\"Gander %s\"},"
        "\"state_topic\":\"gander/%s/state\",\"availability_topic\":\"gander/%s/availability\","
        "\"value_template\":\"%s\",\"qos\":1%s}",
        i < 11 ? names[i] : s->zones[i-11].name, id, key, id, id, id, id, value, extra);
    return n >= 0 && (size_t)n < size ? n : -1;
}
