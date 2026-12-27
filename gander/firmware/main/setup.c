#include "rules.h"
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

bool parse_settings(char *p, Settings *s, char code[9])
{
    *s = (Settings){0};
#define TEXT(x) take(&p, x, sizeof(x))
#define NUMBER(x, lo, hi) do { int val = number(&p, lo, hi); if (val < 0) return false; x = val; } while (0)
    if (!TEXT(s->ssid) || !*s->ssid || !TEXT(s->wifi) || strlen(s->wifi) < 8 ||
        !TEXT(s->host) || !*s->host || s->host[strspn(s->host,
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")]) return false;
    NUMBER(s->port, 1, 65535);
    if (!TEXT(s->user) || !TEXT(s->password) || (!*s->user && *s->password) ||
        !take(&p, code, 9) || !digits(code) || !TEXT(s->country) ||
        strspn(s->country, "ABCDEFGHIJKLMNOPQRSTUVWXYZ") != 2) return false;
    NUMBER(s->exit_s, 0, 300);
    NUMBER(s->entry_s, 0, 300);
    NUMBER(s->gate_ms, 100, 5000);
    NUMBER(s->dc_only, 0, 1);
    NUMBER(s->sag_mv, 50, 800);
    NUMBER(s->recovery_mv, 10, 300);
    NUMBER(s->radio, 0, 1);
    if (s->radio && (!hex(&p, 8, NULL, &s->join_eui) ||
                     !hex(&p, 8, NULL, &s->dev_eui) || !s->dev_eui ||
                     !hex(&p, 16, s->app_key, NULL) ||
                     !memcmp(s->app_key, (uint8_t[16]){0}, 16))) return false;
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
