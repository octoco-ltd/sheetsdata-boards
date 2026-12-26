#include "rules.h"
#include <string.h>

static int hex(unsigned char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool decode(char *out, size_t cap, const char *p, const char *end)
{
    while (p < end) {
        unsigned char c = *p++;
        if (c == '+') c = ' ';
        else if (c == '%') {
            if (end - p < 2 || hex(p[0]) < 0 || hex(p[1]) < 0) return false;
            c = hex(p[0]) * 16 + hex(p[1]);
            p += 2;
        }
        if (c < 32 || c == 127 || cap <= 1) return false;
        *out++ = c;
        --cap;
    }
    *out = 0;
    return true;
}

static bool host_ok(const char *s)
{
    bool numeric = strspn(s, "0123456789.") == strlen(s);
    unsigned labels = 0;
    for (;;) {
        size_t n = strcspn(s, ".");
        if (n == 0 || n > 63 || *s == '-' || s[n-1] == '-') return false;
        int octet = 0;
        if (numeric && (n > 3 || (n > 1 && *s == '0'))) return false;
        for (size_t i = 0; i < n; ++i) {
            char c = s[i];
            if (numeric) octet = 10*octet + c - '0';
            if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'z') &&
                !(c >= 'A' && c <= 'Z') && c != '-') return false;
        }
        if (octet > 255) return false;
        ++labels;
        if (!s[n]) return !numeric || labels == 4;
        s += n + 1;
    }
}

// Validate complete UTF-8 scalars, excluding C0/C1 controls and surrogates.
bool valid_text(const char *s, size_t cap)
{
    const unsigned char *p = (const unsigned char *)s;
    for (size_t i = 0; i < cap;) {
        unsigned c = p[i++];
        if (!c) return true;
        if (c < 32 || c == 127) return false;
        if (c < 128) continue;
        if (c < 0xc2 || c > 0xf4) return false;
        unsigned extra = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
        unsigned value = c & (0x3f >> extra);
        if (cap - i < extra) return false;
        for (unsigned j = 0; j < extra; ++j) {
            unsigned b = p[i++];
            if ((b & 0xc0) != 0x80) return false;
            value = value * 64 + (b & 63);
        }
        if (value < 0xa0 || (extra == 2 && value < 0x800) ||
            (extra == 3 && value < 0x10000) || value > 0x10ffff ||
            (value >= 0xd800 && value <= 0xdfff)) return false;
    }
    return false;
}

static bool printable(const char *s, size_t cap)
{
    for (size_t i = 0; i < cap; ++i) {
        if (!s[i]) return true;
        if (s[i] < 32 || s[i] > 126) return false;
    }
    return false;
}

bool valid_settings(const Settings *s)
{
#define FIELD_OK(k) printable(s->k, sizeof s->k)
    return valid_text(s->ssid, sizeof s->ssid) && valid_text(s->name, sizeof s->name) &&
           FIELD_OK(pass) && FIELD_OK(host) &&
           FIELD_OK(user) && FIELD_OK(password) && *s->ssid && strlen(s->pass) >= 8 &&
           s->name[strspn(s->name, " ")] && host_ok(s->host) && s->port &&
           (*s->user || !*s->password) && (!s->wet.set || calibrated(s));
#undef FIELD_OK
}

Action parse_form(const char *body, size_t len, const char *nonce,
                  const Settings *saved, Settings *draft)
{
    if (!len || len >= BODY_SIZE || body[len-1] == '&') return INVALID;
    Settings s = {0};
    char token[33] = "", action[7] = "", mode[4] = "", port[6] = "", clear[2] = "";
    struct field { const char *key; char *dest; size_t size; };
#define FIELD(k, v) {k, v, sizeof v}
    const struct field fields[] = {
        FIELD("nonce", token), FIELD("action", action), FIELD("mode", mode),
        FIELD("ssid", s.ssid), FIELD("pass", s.pass), FIELD("host", s.host),
        FIELD("port", port), FIELD("user", s.user), FIELD("password", s.password),
        FIELD("name", s.name), FIELD("clear", clear)
    };
#undef FIELD
    const unsigned count = sizeof fields / sizeof fields[0];
    unsigned seen = 0;
    const char *p = body, *end = p + len;
    while (p < end) {
        const char *stop = memchr(p, '&', end-p);
        if (!stop) stop = end;
        const char *eq = memchr(p, '=', stop-p);
        if (!eq) return INVALID;
        unsigned i = 0;
        for (; i < count; ++i) {
            size_t n = strlen(fields[i].key);
            if ((size_t)(eq-p) == n && !memcmp(p, fields[i].key, n)) break;
        }
        if (i == count || (seen & (1u << i)) ||
            !decode(fields[i].dest, fields[i].size, eq+1, stop)) return INVALID;
        seen |= 1u << i;
        p = stop == end ? end : stop+1;
    }
    if (!*token) return INVALID;
    if (strcmp(token, nonce)) return STALE;
    if (!strcmp(action, "cancel")) return CANCEL;
    if (strcmp(mode, "sen") && strcmp(mode, "res")) return INVALID;
    s.resistive = !strcmp(mode, "res");
    if (s.resistive == draft->resistive) {
        s.dry = draft->dry;
        s.wet = draft->wet;
    }
    if (!strcmp(action, "dry") || !strcmp(action, "wet")) {
        if (*action == 'w' && !s.dry.set) return INVALID;
        *draft = s;
        return *action == 'd' ? DRY : WET;
    }
    unsigned required = (1u << (count - 1)) - 1;
    if (strcmp(action, "save") || (seen & required) != required) return INVALID;
    unsigned number = 0;
    for (char *d = port; *d; ++d) {
        if (*d < '0' || *d > '9') return INVALID;
        number = number*10 + *d - '0';
    }
    if (number > 65535 || (*port && !number)) return INVALID;
    s.port = *port ? number : 1883;
    if (!*s.pass && !strcmp(saved->ssid, s.ssid))
        memcpy(s.pass, saved->pass, sizeof s.pass);
    if (*clear) {
        if (strcmp(clear, "1")) return INVALID;
        memset(s.user, 0, sizeof s.user);
        memset(s.password, 0, sizeof s.password);
    } else if (!*s.password && !strcmp(s.user, saved->user) &&
               !strcmp(s.host, saved->host) && s.port == saved->port) {
        memcpy(s.password, saved->password, sizeof s.password);
    }
    if (!valid_settings(&s)) return INVALID;
    *draft = s;
    return SAVE;
}
