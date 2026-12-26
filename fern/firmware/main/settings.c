#include "fern.h"
#include "nvs_flash.h"
#include "esp_crc.h"
#include <string.h>

typedef struct { uint32_t version; Settings data; uint32_t crc; } Record;
static int32_t low, high;

static uint32_t checksum(const Record *r)
{
    return esp_crc32_le(0, (const uint8_t *)r, offsetof(Record, crc));
}

bool load_settings(Settings *s)
{
    nvs_handle_t h;
    if (nvs_flash_init_partition("identity") == ESP_OK &&
        nvs_open_from_partition("identity", "fern", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_i32(h, "mv3500", &low);
        nvs_get_i32(h, "mv4200", &high);
        nvs_close(h);
    }
    if (nvs_flash_init() != ESP_OK || nvs_open("fern", NVS_READONLY, &h) != ESP_OK)
        return false;
    Record r;
    size_t size = sizeof r;
    esp_err_t result = nvs_get_blob(h, "settings", &r, &size);
    nvs_close(h);
    if (result || size != sizeof r || r.version != 1 || r.crc != checksum(&r) ||
        !valid_settings(&r.data)) return false;
    *s = r.data;
    return true;
}

bool store_settings(const Settings *s)
{
    nvs_handle_t h;
    if (!valid_settings(s) || nvs_open("fern", NVS_READWRITE, &h)) return false;
    Record r = {.version = 1, .data = *s};
    r.crc = checksum(&r);
    bool ok = !nvs_set_blob(h, "settings", &r, sizeof r) && !nvs_commit(h);
    nvs_close(h);
    return ok;
}

bool setup_key(char key[17])
{
    nvs_handle_t h;
    size_t size = 17;
    if (nvs_open_from_partition("identity", "fern", NVS_READONLY, &h)) return false;
    esp_err_t err = nvs_get_str(h, "key", key, &size);
    nvs_close(h);
    if (err || size != 17) return false;
    for (int i = 0; i < 16; ++i)
        if (key[i] < 33 || key[i] > 126) return false;
    return true;
}

int corrected_mv(int mv)
{
    if (low < 3300 || low > 3700 || high < 4000 || high > 4400) return mv;
    return 3500 + (mv - low) * 700 / (high - low);
}
