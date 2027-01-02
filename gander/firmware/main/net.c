#include "app.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "esp_heap_caps.h"
#include "mqtt_client.h"
#include "nvs_flash.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

static atomic_bool online, announce, degraded, quiet, ap_running;
bool setup_network(void) { return atomic_load(&ap_running); }
static atomic_int rssi;
static char availability[48], state[48], commands[48], ha_commands[48], events[48];
static esp_mqtt_client_handle_t client;
static QueueHandle_t published;
static TaskHandle_t worker;
static void *reserve;
void notify_network(void) { if (worker) xTaskNotifyGive(worker); }
static int inflight;
static uint32_t sequence;
static uint64_t sent;
static Reporter reporter;

bool fallback(void) { return !atomic_load(&online) || atomic_load(&degraded) || snapshot().rescue; }
int signal_dbm(void) { return atomic_load(&rssi); }
bool broker_online(void) { return atomic_load(&online); }
bool radio_quiet(void) { return atomic_load(&quiet); }
bool can_transmit(void)
{
    View v = snapshot();
    return v.tx && loop_alive();
}

void silent_radio(bool on)
{
    atomic_store(&quiet, on);

}

static void mqtt(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    esp_mqtt_event_handle_t e = data;
    if (id == MQTT_EVENT_CONNECTED) {
        atomic_store(&announce, true);
        atomic_store(&online, true);
    } else if (id == MQTT_EVENT_DISCONNECTED) {
        atomic_store(&online, false);
    } else if (id == MQTT_EVENT_PUBLISHED) {
        xQueueSend(published, &e->msg_id, 0);
    } else if (id == MQTT_EVENT_DATA) {
        bool ha = e->topic_len == (int)strlen(ha_commands) && e->topic_len &&
                  !memcmp(e->topic, ha_commands, e->topic_len);
        if (!accept_command(e->retain, e->dup, e->current_data_offset,
                e->total_data_len, e->data_len, e->data, ha ? ha_commands : commands,
                e->topic_len, e->topic)) return;
        char body[32] = {0};
        memcpy(body, e->data, e->data_len);
#ifdef GANDER_SIM
        if (*body == '!') { sim_input(body); return; }
#endif
        if (ha) authenticate_ha(body);
        else authenticate(body, 0);
        memset(body, 0, sizeof body);
    }
}

static void connect_broker(void)
{
    snprintf(ha_commands, sizeof ha_commands, "gander/%s/ha", device);
    snprintf(commands, sizeof commands, "gander/%s/set", device);
    snprintf(events, sizeof events, "gander/%s/event", device);
    snprintf(state, sizeof state, "gander/%s/state", device);
    snprintf(availability, sizeof availability, "gander/%s/availability", device);
    esp_mqtt_client_config_t cfg = {
        .broker.address = {.hostname = settings.host, .port = settings.port,
                           .transport = MQTT_TRANSPORT_OVER_TCP},
        .credentials = {.client_id = device, .username = *settings.user ? settings.user : NULL,
                        .authentication.password = *settings.password ? settings.password : NULL},
        .session = {.keepalive = 15, .last_will = {.topic = availability, .msg = "offline",
                     .qos = 1, .retain = true}, .message_retransmit_timeout = 10000},
        .network = {.timeout_ms = 3000, .reconnect_timeout_ms = 10000},
        .outbox.limit = 24576, .task.stack_size = 8192
    };
    client = esp_mqtt_client_init(&cfg);
    if (!client || esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt, NULL) != ESP_OK ||
        esp_mqtt_client_start(client) != ESP_OK) {
        if (client) esp_mqtt_client_destroy(client);
        client = NULL;
        service_error();
    }
}

static int publish(const char *topic, const char *body, bool retain)
{
    return esp_mqtt_client_enqueue(client, topic, body, strlen(body), 1, retain, true);
}

static void send_updates(View v)
{
    char body[832], topic[128];
    bool connected = atomic_exchange(&announce, false);
    if (connected) {
        sequence = 0;
        inflight = 0;
    }
    int id;
    while (xQueueReceive(published, &id, 0)) {
        if (inflight && id == inflight) {
            delivery(sequence);
            inflight = 0;
            atomic_store(&degraded, false);
        }
    }
    uint64_t now = time_ms();
    Event e;
    if (!pending(&e)) {
        sequence = 0;
        atomic_store(&degraded, false);
    } else {
        if (sequence == e.seq && now - sent >= 5000) atomic_store(&degraded, true);
        if (sequence != e.seq || now - sent >= (inflight < 0 ? 1000 : 30000)) {
            snprintf(body, sizeof body, "{\"seq\":%lu,\"event\":\"%s\",\"zone\":%u,"
                     "\"panel\":\"%s\",\"battery\":%u,\"flags\":%u}",
                     (unsigned long)e.seq, reason_name(e.reason), e.zone, mode_name(e.mode),
                     e.battery, e.flags);
            sequence = e.seq;
            sent = now;
            if (e.reason <= SABOTAGE) {
                // Keep working space for the MQTT outbox and TCP under pressure.
                free(reserve);
                reserve = NULL;
                inflight = esp_mqtt_client_publish(client, events, body, 0, 1, false);
                if (inflight < 0) {
                    // QoS 0 needs no outbox entry. Keep the event until a real ACK.
                    esp_mqtt_client_publish(client, events, body, 0, 0, false);
                }
            } else inflight = publish(events, body, false);
            if (inflight < 0) atomic_store(&degraded, true);
        }
    }
    if (!reserve && v.mode != ALARM) reserve = heap_caps_malloc(8192, MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    static int discovery = 20;
    static uint64_t advertise;
    if (connected) {
        if (esp_mqtt_client_subscribe_single(client, ha_commands, 1) < 0 ||
            esp_mqtt_client_subscribe_single(client, commands, 1) < 0 ||
            publish(availability, "online", true) < 0) {
            atomic_store(&announce, true);
            atomic_store(&degraded, true);
            return;
        }
        if (now >= advertise) discovery = 0;
        reporter.previous[0] = 0;
    }
    if (discovery < 20 && esp_mqtt_client_get_outbox_size(client) < 16000 &&
        discover(topic, sizeof topic, body, sizeof body, device, &settings, discovery) >= 0 &&
        publish(topic, body, true) > 0 && ++discovery == 20) advertise = now + 3600000;
    if (state_update(&reporter, v, now, body, sizeof body) && publish(state, body, true) < 0)
        reporter.previous[0] = 0;
}

#if !defined GANDER_SIM || defined TEST_WIFI
static bool wifi(int desired, bool running)
{
    wifi_config_t ap = {0}, sta = {0};
    snprintf((char *)ap.ap.ssid, sizeof ap.ap.ssid, "Gander-%.4s", device+8);
    memcpy(ap.ap.password, unit_key, sizeof unit_key);
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap.ap.max_connection = 1;
    memcpy(sta.sta.ssid, settings.ssid, strlen(settings.ssid));
    memcpy(sta.sta.password, settings.wifi, strlen(settings.wifi));
    sta.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    if (!desired) return esp_wifi_stop() == ESP_OK;
    wifi_mode_t mode = desired == 1 ? WIFI_MODE_STA : settings.port ? WIFI_MODE_APSTA : WIFI_MODE_AP;
    if (esp_wifi_set_mode(mode) != ESP_OK) return false;
    if (settings.port && !running) {
        // The driver knows a list of countries only. Any other gets what is allowed everywhere.
        // Nothing stored may keep the setup network from starting, or nobody could correct it.
        if (esp_wifi_set_country_code(settings.country, false) != ESP_OK)
            esp_wifi_set_country_code("01", true);
        if (esp_wifi_set_config(WIFI_IF_STA, &sta) != ESP_OK && desired == 1) return false;
    }
    if (desired == 2 && esp_wifi_set_config(WIFI_IF_AP, &ap) != ESP_OK) return false;
    return running || esp_wifi_start() == ESP_OK;
}
#endif

static void network(void *arg)
{
    (void)arg;
    if (esp_netif_init() || esp_event_loop_create_default()) goto failed;
    published = xQueueCreate(48, sizeof(int));
    if (!published) goto failed;
#ifndef GANDER_SIM
    esp_netif_inherent_config_t sta = ESP_NETIF_INHERENT_DEFAULT_WIFI_STA();
    esp_netif_inherent_config_t ap = ESP_NETIF_INHERENT_DEFAULT_WIFI_AP();
    esp_netif_config_t sta_cfg = {.base=&sta, .stack=ESP_NETIF_NETSTACK_DEFAULT_WIFI_STA};
    esp_netif_config_t ap_cfg = {.base=&ap, .stack=ESP_NETIF_NETSTACK_DEFAULT_WIFI_AP};
    esp_netif_t *station = esp_netif_new(&sta_cfg), *access = esp_netif_new(&ap_cfg);
    if (!station || !access || esp_netif_attach_wifi_station(station) || esp_netif_attach_wifi_ap(access) ||
        esp_wifi_set_default_wifi_sta_handlers() || esp_wifi_set_default_wifi_ap_handlers()) goto failed;
    // The name under which the router lists it.
    char host[13];
    snprintf(host, sizeof host, "Gander-%.4s", device+8);
    esp_netif_set_hostname(station, host);
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    init.nvs_enable = false;
    if (esp_wifi_init(&init) || esp_wifi_set_storage(WIFI_STORAGE_RAM)) goto failed;
    int active = 0;
    uint64_t join = 0;
#else
    sim_network();
#endif
    start_web();
    for (;;) {
        View v = snapshot();
        expire_web();
        bool stop = !v.tx;
#ifndef GANDER_SIM
        int desired = stop ? 0 : v.setup ? 2 : settings.port ? 1 : 0;
        if (desired != active) {
            atomic_store(&ap_running, false);
            if (!wifi(desired, active != 0)) {
                service_error();
                pause_ms(1000);
                continue;
            }
            active = desired;
            atomic_store(&ap_running, active == 2);
            join = 0;
        }
        wifi_ap_record_t info;
        if (active && settings.port) {
            if (esp_wifi_sta_get_ap_info(&info) == ESP_OK) atomic_store(&rssi, info.rssi);
            else if (time_ms() >= join) {
                atomic_store(&online, false);
                esp_wifi_connect();
                // Each try searches all channels and disturbs the phone on the setup network.
                join = time_ms() + (active == 2 ? 60000 : 10000);
            }
        }
#endif
        if (!stop && settings.port) {
            if (!client) connect_broker();
            if (atomic_load(&online)) send_updates(v);
        }
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
    }
failed:
    part_error(5);
    worker = NULL;
    vTaskDelete(NULL);
}

void start_network(void)
{
    if (xTaskCreate(network, "net", 8192, NULL, 3, &worker) != pdPASS) part_error(5);
}
