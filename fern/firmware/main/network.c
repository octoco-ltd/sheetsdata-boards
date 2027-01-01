#include "fern.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "lwip/dns.h"
#include "lwip/tcpip.h"
#include "mqtt_client.h"
#include <stdio.h>
#include <stdatomic.h>
#include <string.h>

enum { UP = 1, DOWN = 2, RESOLVED = 4, SYNCED = 8, STOP = 16, STOPPED = 32,
       JOINED = 64, AUTH_FAILED = 128 };
static EventGroupHandle_t events;
static QueueHandle_t receipts;
static esp_netif_t *station;
static bool initialized;
static int64_t deadline;
static char hostname[254], address[16];
static _Atomic unsigned query;

static TickType_t remaining(void);

static void radio_guard(void *arg)
{
    TickType_t budget = remaining() + pdMS_TO_TICKS(STOP_MARGIN_MS);
    xEventGroupWaitBits(events, STOP, true, false, budget);
    radio_off();
    xEventGroupSetBits(events, STOPPED);
    vTaskDelete(NULL);
}

static TickType_t remaining(void)
{
    int64_t us = deadline - esp_timer_get_time();
    return us > 0 ? pdMS_TO_TICKS(us/1000) : 0;
}

static void wifi_event(void *ctx, esp_event_base_t base, int32_t type, void *data)
{
    if (base == IP_EVENT) xEventGroupSetBits(events, UP);
    else if (type == WIFI_EVENT_STA_CONNECTED) xEventGroupSetBits(events, JOINED);
    else {
        wifi_event_sta_disconnected_t *event = data;
        int reason = event->reason;
        bool auth = reason == WIFI_REASON_AUTH_FAIL || reason == WIFI_REASON_HANDSHAKE_TIMEOUT ||
                    reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT;
        xEventGroupSetBits(events, DOWN | (auth ? AUTH_FAILED : 0));
    }
}

static bool initialize(void)
{
    if (initialized) return true;
    events = xEventGroupCreate();
    receipts = xQueueCreate(4, sizeof(int));
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    cfg.nvs_enable = false;
    if (!events || !receipts || esp_netif_init() || esp_event_loop_create_default()) return false;
    station = esp_netif_create_default_wifi_sta();
    if (!station || !esp_netif_create_default_wifi_ap() || esp_wifi_init(&cfg) ||
        esp_wifi_set_storage(WIFI_STORAGE_RAM) ||
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, NULL) ||
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_CONNECTED, wifi_event, NULL) ||
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, wifi_event, NULL))
        return false;
    initialized = true;
    return true;
}

void radio_off(void)
{
    if (initialized) esp_wifi_stop();
}

bool start_ap(const char *name, const char *key)
{
    wifi_config_t wifi = {.ap = {.channel = 1, .max_connection = 1,
                                .authmode = WIFI_AUTH_WPA2_PSK}};
    memcpy(wifi.ap.ssid, name, strlen(name));
    memcpy(wifi.ap.password, key, 16);
    return initialize() && !esp_wifi_set_mode(WIFI_MODE_AP) &&
           !esp_wifi_set_config(WIFI_IF_AP, &wifi) && !esp_wifi_start();
}

static bool associate(Retained *r, const Settings *s, bool cached)
{
    wifi_config_t wifi = {0};
    memcpy(wifi.sta.ssid, s->ssid, strlen(s->ssid));
    memcpy(wifi.sta.password, s->pass, strlen(s->pass));
    wifi.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    wifi.sta.bssid_set = cached;
    if (cached) {
        memcpy(wifi.sta.bssid, r->bssid, 6);
        wifi.sta.channel = r->channel;
    } else {
        wifi.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
        wifi.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    }
    r->channel = 0;
    r->cycle.error = JOIN_ERROR;
    xEventGroupClearBits(events, UP | DOWN | JOINED | AUTH_FAILED);
    if (esp_wifi_set_config(WIFI_IF_STA, &wifi) || esp_wifi_connect()) return false;
    TickType_t ticks = remaining();
    if (cached && ticks > pdMS_TO_TICKS(JOIN_MS)) ticks = pdMS_TO_TICKS(JOIN_MS);
    EventBits_t result = xEventGroupWaitBits(events, UP | DOWN, true, false, ticks);
    wifi_ap_record_t ap;
    if (!(result & UP) || esp_wifi_sta_get_ap_info(&ap)) {
        if (!(result & DOWN) && !esp_wifi_disconnect())
            xEventGroupWaitBits(events, DOWN, true, false, pdMS_TO_TICKS(50));
        if (result & AUTH_FAILED) r->cycle.error = AUTH_ERROR;
        else if ((result & JOINED) && !(result & DOWN)) {
            puts("Fern: Wi-Fi joined");
            r->cycle.error = DHCP_ERROR;
        }
        return false;
    }
    puts("Fern: Wi-Fi joined");
    puts("Fern: DHCP lease received");
    r->channel = ap.primary;
    memcpy(r->bssid, ap.bssid, 6);
    r->latest.rssi = ap.rssi;
    return true;
}

static void resolved(const char *name, const ip_addr_t *ip, void *arg)
{
    if ((uintptr_t)arg != query) return;
    if (!ip || !ipaddr_ntoa_r(ip, address, sizeof address)) address[0] = 0;
    xEventGroupSetBits(events, RESOLVED);
}

static void resolve(void *arg)
{
    ip_addr_t ip;
    err_t err = dns_gethostbyname_addrtype(hostname, &ip, resolved, arg, LWIP_DNS_ADDRTYPE_IPV4);
    if (err != ERR_INPROGRESS) resolved(hostname, err == ERR_OK ? &ip : NULL, arg);
}

static bool lookup(const Settings *s)
{
    ++query;
    memcpy(hostname, s->host, sizeof hostname);
    xEventGroupClearBits(events, RESOLVED);
    if (tcpip_callback(resolve, (void *)(uintptr_t)query) != ERR_OK) return false;
    return (xEventGroupWaitBits(events, RESOLVED, true, false, remaining()) & RESOLVED) &&
           address[0];
}

static void synced(struct timeval *tv)
{
    xEventGroupSetBits(events, SYNCED);
}

static bool start_clock(void)
{
    esp_netif_ip_info_t info;
    if (esp_netif_get_ip_info(station, &info) || !info.gw.addr) return false;
    ip_addr_t gateway;
    IP_ADDR4(&gateway, esp_ip4_addr1(&info.gw), esp_ip4_addr2(&info.gw),
             esp_ip4_addr3(&info.gw), esp_ip4_addr4(&info.gw));
    xEventGroupClearBits(events, SYNCED);
    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setserver(0, &gateway);
    esp_sntp_set_time_sync_notification_cb(synced);
    esp_sntp_init();
    return true;
}

static void mqtt_event(void *ctx, esp_event_base_t base, int32_t type, void *data)
{
    esp_mqtt_event_handle_t e = data;
    int receipt;
    switch (type) {
    case MQTT_EVENT_CONNECTED: receipt = 0; break;
    case MQTT_EVENT_PUBLISHED: receipt = e->msg_id; break;
    case MQTT_EVENT_DISCONNECTED: receipt = -1; break;
    case MQTT_EVENT_ERROR:
        receipt = e->error_handle &&
                  e->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED ? -2 : -1;
        break;
    default: return;
    }
    xQueueSend(receipts, &receipt, 0);
}

static bool received(int expected, Failure *error)
{
    int receipt;
    while (expected >= 0 && xQueueReceive(receipts, &receipt, remaining())) {
        if (receipt == -2 && error) *error = LOGIN_ERROR;
        if (receipt < 0) return false;
        if (receipt == expected) return true;
    }
    return false;
}

static bool send_message(void *client, const Message *m, int qos, bool retain)
{
    if (!remaining()) return false;
    int packet = esp_mqtt_client_enqueue(client, m->topic, m->body, 0, qos, retain, true);
    return packet > 0 && received(packet, NULL);
}

static bool exchange(Retained *r, const Settings *s, const char *id)
{
    char client_id[18];
    snprintf(client_id, sizeof client_id, "fern-%s", id);
    esp_mqtt_client_config_t cfg = {
        .broker.address = {.hostname = address, .port = s->port, .transport = MQTT_TRANSPORT_OVER_TCP},
        .credentials = {.client_id = client_id, .username = *s->user ? s->user : NULL,
                        .authentication.password = *s->password ? s->password : NULL},
        .session = {.protocol_ver = MQTT_PROTOCOL_V_3_1_1, .keepalive = 15,
                    .disable_clean_session = false, .message_retransmit_timeout = 1200},
        .network = {.disable_auto_reconnect = true, .timeout_ms = LOGIN_MS,
                    .reconnect_timeout_ms = RECONNECT_MS}
    };
    r->cycle.error = BROKER_ERROR;
    xQueueReset(receipts);
    esp_mqtt_client_handle_t client = esp_mqtt_client_init(&cfg);
    if (!client) return false;
    bool ok = !esp_mqtt_client_register_event(client, MQTT_EVENT_ANY, mqtt_event, NULL) &&
              !esp_mqtt_client_start(client) && received(0, &r->cycle.error);
    if (ok) {
        puts("Fern: broker login accepted");
        r->cycle.error = ACK_ERROR;
        bool discovery_due = r->cycle.discovery;
        ok = send_report(send_message, client, &r->cycle, &r->latest, id, s->name);
        if (discovery_due && !r->cycle.discovery) puts("Fern: discovery confirmed");
        if (ok) {
            puts("Fern: report confirmed");
            r->cycle.error = NO_ERROR;
        }
    }
    esp_mqtt_client_destroy(client);
    return ok;
}

bool publish(Retained *r, const Settings *cfg, const char *id)
{
    deadline = esp_timer_get_time() + SESSION_MS * 1000;
    r->cycle.error = RADIO_ERROR;
    bool ok = false, clock = false, linked = false;
    if (!initialize() || !remaining()) goto failed;
    xEventGroupClearBits(events, STOP | STOPPED);
    if (xTaskCreate(radio_guard, "radio stop", 3072, NULL, 6, NULL) != pdPASS) goto failed;
    if (!esp_wifi_set_mode(WIFI_MODE_STA) && !esp_wifi_start()) {
        // A wait can end a tick early. That tick is no second attempt, and its error would hide the real one.
        for (int i = 0; i < ATTEMPTS && !ok && remaining() > pdMS_TO_TICKS(500); ++i) {
            printf("Fern: network attempt %d\n", i+1);
            if (!linked || (xEventGroupGetBits(events) & DOWN))
                linked = associate(r, cfg, !i && r->channel);
            if (linked) {
                r->cycle.error = TIMEOUT_ERROR;
                if (remaining()) {
                    if (!clock && now_ms() >= r->sync_after) clock = start_clock();
                    if (!lookup(cfg)) r->cycle.error = DNS_ERROR;
                    else {
                        puts("Fern: broker lookup complete");
                        if (remaining() > pdMS_TO_TICKS(500)) ok = exchange(r, cfg, id);
                    }
                }
            }
            if (!ok) printf("Fern: %s\n", explain(r->cycle.error));
        }
    }
    if (clock) {
        esp_sntp_stop();
        bool synced_now = xEventGroupGetBits(events) & SYNCED;
        if (synced_now) r->sync_after = now_ms() + 86400000;
        puts(synced_now ? "Fern: clock set" : "Fern: clock unanswered");
    }
    xEventGroupSetBits(events, STOP);
    xEventGroupWaitBits(events, STOPPED, true, false, portMAX_DELAY);
    puts("Fern: radio stopped");
    if (r->cycle.error != RADIO_ERROR) return ok;
failed:
    printf("Fern: %s\n", explain(r->cycle.error));
    return false;
}
