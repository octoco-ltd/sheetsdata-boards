#include "app.h"
#include "esp_random.h"
#include "mbedtls/constant_time.h"
#include "mbedtls/pkcs5.h"
#include "mbedtls/platform_util.h"
#include <stdatomic.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_rtc_time.h"

typedef struct {
    uint64_t retry, trusted;
    uint32_t sender, delay;
} Attempt;

// HTTP is serialized by httpd. MQTT has no publisher address and gets a
// separate bucket, owned by its own task. RTC deadlines survive warm resets.
static RTC_NOINIT_ATTR Attempt web[16], owners[16], broker, assistant, radio;
static RTC_NOINIT_ATTR uint64_t reopen;
static RTC_NOINIT_ATTR unsigned failures;
#define MONTH (30ULL * 86400000)

static Attempt *owner(uint32_t sender, uint64_t now, bool create)
{
    Attempt *oldest = owners;
    for (unsigned i = 0; i < 16; ++i) {
        if (owners[i].sender == sender && owners[i].trusted > now &&
            owners[i].trusted - now <= MONTH) return &owners[i];
        if (owners[i].trusted < oldest->trusted) oldest = &owners[i];
    }
    if (!create) return NULL;
    *oldest = (Attempt){.sender = sender};
    return oldest;
}

static Attempt *bucket(uint32_t sender)
{
    if (sender == UINT32_MAX) return &radio;
    if (!sender) return &broker;
    Attempt *oldest = web;
    for (unsigned i = 0; i < 16; ++i) {
        if (web[i].sender == sender) return &web[i];
        if (web[i].retry < oldest->retry) oldest = &web[i];
    }
    *oldest = (Attempt){.sender = sender};
    return oldest;
}

static bool derive(const char *code, const uint8_t *salt, uint8_t result[32])
{
    return mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256,
        (const unsigned char *)code, strlen(code), salt, 16, 20000, 32, result) == 0;
}

bool hash_code(Settings *s, const char *code)
{
    esp_fill_random(s->salt, sizeof s->salt);
    return digits(code) && derive(code, s->salt, s->hash);
}

static Action verify(char *body, uint32_t sender, bool ha)
{
    if (!settings.port) return DENIED;
    uint64_t now = esp_rtc_get_time_us()/1000;
    bool http = sender && sender != UINT32_MAX;
    Attempt *known = http ? owner(sender, now, false) : NULL;
    bool guest = http && !known;
    if (guest && reopen > now && reopen - now <= 64000) return DENIED;
    Attempt *b = ha ? &assistant : known ? known : bucket(sender);
    if (b->retry > now && b->retry - now <= 32000) return DENIED;
    char code[9] = {0};
    uint8_t hash[32];
    Action a = command(body, code);
    if (a != DENIED && derive(code, settings.salt, hash) &&
        mbedtls_ct_memcmp(hash, settings.hash, sizeof hash) == 0) {
        if (http) owner(sender, now, true)->trusted = now + MONTH;
        b->delay = 0;
        b->retry = 0;
        if (a != DETAILS && !request(a)) a = DENIED;
    } else {
        b->delay = !b->delay || b->delay > 32000 ? 2000 :
                   b->delay >= 16000 ? 32000 : b->delay * 2;
        if (guest) {
            if (failures > 8 || (now >= reopen && now - reopen >= 600000)) failures = 0;
            if (failures < 8) ++failures;
            if (failures == 8) {
                // HTTP only. Account for the check before starting the cooldown.
                reopen = now + 64000;
                uint64_t elapsed = esp_rtc_get_time_us()/1000 - now;
                if (elapsed < 4000) pause_ms(4000 - elapsed);
            } else reopen = now;
        }
        b->retry = esp_rtc_get_time_us()/1000 + b->delay;
        request(DENIED);
        a = DENIED;
    }
    mbedtls_platform_zeroize(code, sizeof code);
    mbedtls_platform_zeroize(hash, sizeof hash);
    return a;
}

Action authenticate(char *body, uint32_t sender)
{
    return verify(body, sender, false);
}

// Give discovery commands an independently ACL-controlled broker topic.
Action authenticate_ha(char *body)
{
    return verify(body, 0, true);
}
