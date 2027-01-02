// One pending write. Only a commit makes the new blob readable.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
typedef int nvs_handle_t;
typedef int esp_err_t;
enum { NVS_READONLY, NVS_READWRITE, ESP_OK = 0 };
static unsigned char pending[1024], committed[1024];
static size_t pending_size, stored_size;
static unsigned writes;
static bool full;  // the commit fails
static int32_t marks[2];
static const char *identity;
static int nvs_flash_init(void) { return 0; }
static int nvs_flash_init_partition(const char *part) { return strcmp(part, "identity"); }
static int nvs_open_from_partition(const char *part, const char *ns, int mode, int *h)
{
    *h = mode;
    return strcmp(part, "identity") || strcmp(ns, "fern") || (!identity && !marks[0]);
}
static int nvs_get_i32(int h, const char *key, int32_t *out)
{
    int i = !strcmp(key, "mv4200");
    assert(h == NVS_READONLY && (i || !strcmp(key, "mv3500")));
    if (!marks[i]) return 1;
    *out = marks[i];
    return 0;
}
static int nvs_get_str(int h, const char *key, char *out, size_t *size)
{
    assert(h == NVS_READONLY && !strcmp(key, "key"));
    if (!identity || strlen(identity) >= *size) return 1;
    *size = strlen(identity) + 1;
    memcpy(out, identity, *size);
    return 0;
}
static int nvs_open(const char *ns, int mode, int *h)
{
    *h = mode;
    return strcmp(ns, "fern");
}
static void nvs_close(int h) { (void)h; pending_size = 0; }
static int nvs_set_blob(int h, const char *key, const void *data, size_t n)
{
    assert(h == NVS_READWRITE && n <= sizeof pending && !strcmp(key,"settings"));
    memcpy(pending,data,n);
    pending_size = n;
    ++writes;
    return 0;
}
static inline int nvs_commit(int h)
{
    assert(h == NVS_READWRITE && pending_size);
    if (full) return 1;
    memcpy(committed,pending,pending_size);
    stored_size = pending_size;
    return 0;
}
static int nvs_get_blob(int h, const char *key, void *data, size_t *n)
{
    assert(h == NVS_READONLY && *n >= stored_size && !strcmp(key,"settings"));
    memcpy(data,committed,stored_size);
    *n = stored_size;
    return !stored_size;
}
