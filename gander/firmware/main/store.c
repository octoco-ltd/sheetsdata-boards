#include "app.h"
#include "esp_attr.h"
#include "esp_crc.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <stdatomic.h>
#include <string.h>

Settings settings;
char unit_key[17];
static nvs_handle_t storage;
static QueueHandle_t writes, outgoing, history, emergencies;
typedef struct { Event events[24]; unsigned count; } Emergencies;
static RTC_NOINIT_ATTR Settings cached;
static RTC_NOINIT_ATTR uint32_t settings_crc;
static atomic_uint saved;
static RTC_NOINIT_ATTR Journal mirror;
static RTC_NOINIT_ATTR uint32_t checksum;

bool read_data(const char *key, void *data, size_t len, bool *empty)
{
    size_t got = len;
    esp_err_t err = nvs_get_blob(storage, key, data, &got);
    *empty = err == ESP_ERR_NVS_NOT_FOUND;
    return err == ESP_OK && got == len;
}

bool write_data(const char *key, const void *data, size_t len)
{
#ifdef GANDER_SIM
    extern bool sim_flash_error(void);
    if (sim_flash_error()) return false;
#endif
    return storage && nvs_set_blob(storage, key, data, len) == ESP_OK && nvs_commit(storage) == ESP_OK;
}

// Once a board has shown that it is a revision B, a silent U13 is a fault.
bool board_known(void)
{
    uint8_t rev = 0;
    bool empty;
    return storage && read_data("board", &rev, 1, &empty) && rev == 2;
}

void board_learn(void)
{
    const uint8_t rev = 2;
    if (!write_data("board", &rev, 1)) service_error();
}

static void writer(void *arg)
{
    (void)arg;
    Journal next;
    for (;;) {
        if (xQueueReceive(writes, &next, portMAX_DELAY) != pdTRUE) continue;
        while (!write_data("guard2", &next, sizeof next)) {
            service_error();
            pause_ms(500);
            xQueueReceive(writes, &next, 0);
        }
        atomic_store(&saved, next.revision);

    }
}

bool pending(Event *e)
{
    return outgoing && xQueuePeek(outgoing, e, 0) == pdTRUE && e->seq != 0;
}

uint32_t committed(void)
{
    return atomic_load(&saved);
}

bool radio_pending(Event *e, unsigned reported)
{
    Emergencies batch;
    if (emergencies && xQueuePeek(emergencies, &batch, 0) == pdTRUE) {
        for (unsigned i = 0; i < batch.count; ++i) {
            Event candidate = batch.events[i];
            if (candidate.zone <= NZONE+3 && !(reported & (1u << candidate.zone))) {
                *e = candidate;
                return true;
            }
        }
    }
    return pending(e);
}

void retain_journal(Journal *j)
{
    mirror = *j;
    checksum = esp_crc32_le(0, (uint8_t *)&mirror, sizeof mirror);
    const Event *event = priority(j);
    Event head = event ? *event : (Event){0};
    if (outgoing) xQueueOverwrite(outgoing, &head);
    if (history) xQueueOverwrite(history, j->history);
    if (emergencies) {
        Emergencies batch = {0};
        if (head.reason == TRIGGER || head.reason == SABOTAGE) {
            batch.events[batch.count++] = head;
            for (unsigned i = 0; i < j->count && batch.count < 24; ++i) {
                Event e = j->events[i];
                if (e.seq != head.seq && (e.reason == TRIGGER || e.reason == SABOTAGE))
                    batch.events[batch.count++] = e;
            }
        }
        xQueueOverwrite(emergencies, &batch);
    }
}

void checkpoint(Journal *j)
{
    ++j->revision;
    retain_journal(j);
    if (writes) xQueueOverwrite(writes, j);
}

static bool valid(const Journal *j)
{
    for (int i = 0; i < j->count && i < QUEUE_SIZE; ++i)
        if (j->events[i].reason > DUE || j->events[i].mode > ALARM) return false;
    return j->panel.mode <= ALARM && j->panel.spent <= 15 && j->pack_test <= FAILED &&
           j->head < QUEUE_SIZE && j->count <= QUEUE_SIZE && j->revision != UINT32_MAX;
}

bool read_history(Event events[16])
{
    return history && xQueuePeek(history, events, 0) == pdTRUE;
}

bool store_init(Journal *j)
{
    emergencies = xQueueCreate(1, sizeof(Emergencies));
    outgoing = xQueueCreate(1, sizeof(Event));
    history = xQueueCreate(1, sizeof j->history);
    bool warm = esp_reset_reason() != ESP_RST_POWERON;
    bool retained = warm && checksum == esp_crc32_le(0, (uint8_t *)&mirror, sizeof mirror)
                    && valid(&mirror) && mirror.format == 2;
    bool opened = nvs_flash_init_partition("journal") == ESP_OK &&
        nvs_open_from_partition("journal", "gander", NVS_READWRITE, &storage) == ESP_OK;
    bool empty = false;
    bool configured = opened && read_data("settings1", &settings, sizeof settings, &empty);
    if (!configured && !empty) {
        if (warm && settings_crc == esp_crc32_le(0, (uint8_t *)&cached, sizeof cached))
            settings = cached;
        if (retained) *j = mirror;
        return false;
    }
    cached = settings;
    settings_crc = esp_crc32_le(0, (uint8_t *)&cached, sizeof cached);
    bool found = read_data("guard2", j, sizeof *j, &empty);
    if (!found && !empty)
        found = read_data("guard2", j, offsetof(Journal, due), &empty);
    if (!found && !empty)
        found = read_data("guard2", j, offsetof(Journal, last_edge), &empty);
    if (!found && empty) {
        found = read_data("guard1", j, offsetof(Journal, format), &empty);
        if (found && valid(j)) {
            Event old[QUEUE_SIZE];
            memcpy(old, j->events, sizeof old);
            for (int i = 0; i < j->count; ++i) j->events[i] = old[(j->head+i)%QUEUE_SIZE];
            j->head = 0;
            if (j->panel.mode == ALARM) j->until = 1 + 58000*(15-j->panel.spent);
        }
    }
    if (retained && (!found || mirror.revision >= j->revision)) *j = mirror;
    else if (!found && (!empty || configured)) return false;
    if (!valid(j) || (j->installed && !configured)) return false;
    j->format = 2;
    if (!configured) settings.gate_ms = 500;
    atomic_store(&saved, found && !retained ? j->revision : 0);

#ifndef GANDER_SIM
    nvs_handle_t id;
    size_t len = sizeof unit_key;
    if (nvs_flash_init_partition("identity") == ESP_OK &&
        nvs_open_from_partition("identity", "gander", NVS_READONLY, &id) == ESP_OK) {
        if (nvs_get_str(id, "key", unit_key, &len) != ESP_OK || len != sizeof unit_key)
            unit_key[0] = 0;
        nvs_close(id);
    }
    if (!unit_key[0]) service_error();
#endif
    j->installed = configured;
    writes = xQueueCreate(1, sizeof *j);
    if (!writes || !outgoing || xTaskCreate(writer, "store", 6144, NULL, 5, NULL) != pdPASS)
        return false;
    return true;
}
