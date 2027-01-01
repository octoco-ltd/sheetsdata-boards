#include "rules.h"
#include <stdio.h>
#include <string.h>

bool digits(const char *s)
{
    size_t n = strlen(s);
    return n >= 6 && n <= 8 && strspn(s, "0123456789") == n;
}

Action command(char *body, char code[9])
{
    char *pin = strchr(body, ' ');
    if (!pin || !digits(pin+1)) return DENIED;
    *pin++ = 0;
    strcpy(code, pin);
    if (!strcmp(body, "ARM_AWAY")) return ARM_AWAY;
    if (!strcmp(body, "ARM_HOME")) return ARM_HOME;
    if (!strcmp(body, "DISARM")) return DISARM;
    if (!strcmp(body, "CLEAR")) return CLEAR;
    if (!strcmp(body, "DETAILS")) return DETAILS;
    if (!strcmp(body, "GATE")) return GATE;
    if (!strcmp(body, "LIGHT_ON")) return LIGHT_ON;
    if (!strcmp(body, "LIGHT_OFF")) return LIGHT_OFF;
    return DENIED;
}

static bool take(char **p, char *dest, size_t cap)
{
    char *end = strchr(*p, '\n');
    if (!end || (size_t)(end - *p) >= cap) return false;
    for (char *c = *p; c < end; ++c) if (*c < 32 || *c > 126) return false;
    *end = 0;
    strcpy(dest, *p);
    *p = end+1;
    return true;
}

static int number(char **p, int min, int max)
{
    char str[6];
    if (!take(p, str, sizeof str) || !*str) return -1;
    int v = 0;
    for (char *c = str; *c; ++c) {
        if (*c < '0' || *c > '9') return -1;
        v = v * 10 + *c - '0';
    }
    return v >= min && v <= max ? v : -1;
}

static bool hex(char **p, size_t n, uint8_t *dest, uint64_t *eui)
{
    char str[33];
    if (!take(p, str, sizeof str) || strlen(str) != n*2) return false;
    const char *alphabet = "0123456789abcdef";
    for (size_t i = 0; i < n*2; ++i) {
        char c = str[i];
        if (c >= 'A' && c <= 'F') c += 'a' - 'A';
        const char *d = strchr(alphabet, c);
        if (!d) return false;
        unsigned value = d - alphabet;
        if (dest) dest[i/2] = dest[i/2] * 16 + value;
        if (eui) *eui = *eui * 16 + value;
    }
    return true;
}

// The page never gets a stored secret, so an empty field means unchanged. That
// counts only while the name it belongs to is unchanged as well.
bool parse_settings(char *p, const Settings *stored, Settings *s, char code[9])
{
    *s = (Settings){0};
    bool known = stored->port;
#define TEXT(x) take(&p, x, sizeof(x))
#define NUMBER(x, lo, hi) do { int val = number(&p, lo, hi); if (val < 0) return false; x = val; } while (0)
    if (!TEXT(s->ssid) || !*s->ssid || !TEXT(s->wifi)) return false;
    if (known && !*s->wifi && !strcmp(s->ssid, stored->ssid)) strcpy(s->wifi, stored->wifi);
    if (strlen(s->wifi) < 8 || !TEXT(s->host) || !*s->host || s->host[strspn(s->host,
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")]) return false;
    NUMBER(s->port, 1, 65535);
    if (!TEXT(s->user) || !TEXT(s->password) || (!*s->user && *s->password) ||
        !take(&p, code, 9) || !(digits(code) || (known && !*code))) return false;
    if (known && !*s->password && *s->user && !strcmp(s->user, stored->user) &&
        !strcmp(s->host, stored->host)) strcpy(s->password, stored->password);
    if (!*code) {
        memcpy(s->salt, stored->salt, sizeof s->salt);
        memcpy(s->hash, stored->hash, sizeof s->hash);
    }
    if (!TEXT(s->country) ||
        strspn(s->country, "ABCDEFGHIJKLMNOPQRSTUVWXYZ") != 2) return false;
    if (!strcmp(s->country, "UK")) strcpy(s->country, "GB");
    NUMBER(s->exit_s, 0, 300);
    NUMBER(s->entry_s, 0, 300);
    NUMBER(s->gate_ms, 100, 5000);
    NUMBER(s->dc_only, 0, 1);
    NUMBER(s->sag_mv, 50, 800);
    NUMBER(s->recovery_mv, 10, 300);
    NUMBER(s->radio, 0, 1);
    if (s->radio) {
        if (!hex(&p, 8, NULL, &s->join_eui) ||
            !hex(&p, 8, NULL, &s->dev_eui) || !s->dev_eui) return false;
        if (*p == '\n' && known && stored->radio && s->dev_eui == stored->dev_eui) {
            ++p;
            memcpy(s->app_key, stored->app_key, 16);
        } else if (!hex(&p, 16, s->app_key, NULL) ||
                   !memcmp(s->app_key, (uint8_t[16]){0}, 16)) return false;
    }
    bool used = false;
    for (int i = 0; i < NZONE; ++i) {
        Zone *z = &s->zones[i];
        if (!TEXT(z->name) || strpbrk(z->name, "\"\\{}%")) return false;
        NUMBER(z->kind, 0, 3);
        NUMBER(z->delay, 0, 1);
        NUMBER(z->home, 0, 1);
        NUMBER(z->warm, 0, 240);
        if (z->kind && !z->name[strspn(z->name, " ")]) return false;
        used |= z->kind != UNUSED;
    }
    return used && !*p;
#undef TEXT
#undef NUMBER
}

static size_t quote(char *dst, size_t cap, const char *s)
{
    size_t n = 0;
    if (cap < 4) return cap;
    dst[n++] = '"';
    for (; *s; ++s) {
        if (n+4 > cap) return cap;
        if (*s == '"' || *s == '\\') dst[n++] = '\\';
        dst[n++] = *s;
    }
    dst[n++] = '"';
    dst[n] = 0;
    return n;
}

// The values of the setup form in its own order, with empty secrets. Empty before the first setup.
int settings_json(char *dst, size_t cap, const Settings *s)
{
    size_t n = 0;
#define PUT(...) do { int len = snprintf(dst+n, cap-n, __VA_ARGS__); \
        if (len < 0 || (size_t)len >= cap-n) return -1; \
        n += len; } while (0)
#define QUOTE(x) do { size_t len = quote(dst+n, cap-n, x); \
        if (len >= cap-n) return -1; \
        n += len; } while (0)
    PUT("[");
    if (s->port) {
        QUOTE(s->ssid);
        PUT(",\"\",");
        QUOTE(s->host);
        PUT(",%u,", s->port);
        QUOTE(s->user);
        PUT(",\"\",\"\",\"%s\",%u,%u,%u,%d,%u,%u,%d,\"%016llx\",\"%016llx\",\"\"", s->country,
            s->exit_s, s->entry_s, s->gate_ms, s->dc_only, s->sag_mv, s->recovery_mv, s->radio,
            (unsigned long long)s->join_eui, (unsigned long long)s->dev_eui);
        for (int i = 0; i < NZONE; ++i) {
            const Zone *z = &s->zones[i];
            PUT(",");
            QUOTE(z->name);
            PUT(",%u,%u,%u,%u", z->kind, z->delay, z->home, z->warm);
        }
    }
    PUT("]");
    return n;
#undef PUT
#undef QUOTE
}
