#include "radio.h"
#include <ctype.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "radio";
static _Atomic int wanted = RADIO_OFF;
static _Atomic bool off = true, online, refused, saved;
extern const char page_html[] asm("_binary_page_html_start"), setup_html[] asm("_binary_setup_html_start");

void radio_want(radio_mode_t m) { wanted = m; }
radio_mode_t radio_wanted(void) { return wanted; }
bool radio_is_off(void) { return off && wanted == RADIO_OFF; }

// ---- the page. Every answer waits until the sensor has stopped: both at their peak would be more than the port may give
static esp_err_t busy(httpd_req_t *q) {
    httpd_resp_set_status(q, "503 Service Unavailable");
    httpd_resp_set_hdr(q, "Retry-After", "20");
    return httpd_resp_sendstr(q, "The sensor is busy, please try again.\n");
}
static esp_err_t get_page(httpd_req_t *q) {
    if (!air_take(READING_WAIT_MS + 2000)) return busy(q);
    status_t s; status_get(&s);
    char *b = malloc(2048); esp_err_t e = ESP_FAIL;
    if (b) {
        char ppm[12] = "...", c[12] = "...", h[12] = "...";
        if (s.valid) { snprintf(ppm, sizeof ppm, "%d", s.r.ppm); snprintf(c, sizeof c, "%.1f", s.r.celsius); snprintf(h, sizeof h, "%.0f", s.r.humidity); }
        snprintf(b, 2048, page_html, ppm, c, h, (unsigned)s.age_s);
        httpd_resp_set_type(q, "text/html; charset=utf-8");
        e = httpd_resp_sendstr(q, b); free(b);
    }
    air_give();
    return e;
}
static esp_err_t get_values(httpd_req_t *q) {
    if (!air_take(READING_WAIT_MS + 2000)) return busy(q);
    status_t s; status_get(&s); char b[128];
    if (s.valid) snprintf(b, sizeof b, "{\"co2_ppm\":%d,\"temperature_c\":%.1f,\"humidity_percent\":%.0f,\"age_s\":%u}\n", s.r.ppm, s.r.celsius, s.r.humidity, (unsigned)s.age_s);
    else snprintf(b, sizeof b, "{\"co2_ppm\":null}\n");
    httpd_resp_set_type(q, "application/json");
    const esp_err_t e = httpd_resp_sendstr(q, b);
    air_give();
    return e;
}
// ---- setting up: an open network of its own, five minutes at most, only after somebody held the lid
static esp_err_t get_setup(httpd_req_t *q) { httpd_resp_set_type(q, "text/html; charset=utf-8"); return httpd_resp_sendstr(q, setup_html); }
static bool field(const char *body, const char *name, char *to, size_t size) {
    char raw[200];                                     // 65 characters, each up to three long
    if (httpd_query_key_value(body, name, raw, sizeof raw) != ESP_OK) return false;
    size_t n = 0;
    for (const char *p = raw; *p; p++) {
        char c = *p == '+' ? ' ' : *p;
        if (*p == '%') {
            if (!isxdigit((unsigned char)p[1]) || !isxdigit((unsigned char)p[2])) return false;
            c = (char)strtol((char[]){p[1], p[2], 0}, NULL, 16); p += 2;
        }
        if (!c || n + 1 >= size) return false;
        to[n++] = c;
    }
    to[n] = 0;
    return true;
}
static esp_err_t post_setup(httpd_req_t *q) {
    char body[700], number[16]; size_t n = 0;
    if (q->content_len >= sizeof body) return httpd_resp_send_err(q, HTTPD_400_BAD_REQUEST, "Too long");
    while (n < q->content_len) { const int r = httpd_req_recv(q, body + n, q->content_len - n); if (r <= 0) return ESP_FAIL; n += (size_t)r; }
    body[n] = 0;
    settings_t s = {0};
    const bool names = field(body, "ssid", s.ssid, sizeof s.ssid) && field(body, "password", s.password, sizeof s.password);
    if (field(body, "altitude", number, sizeof number)) { const long a = strtol(number, NULL, 10); s.altitude = (uint16_t)(a < 0 ? 0 : a > 3000 ? 3000 : a); }
    if (field(body, "offset", number, sizeof number)) { const float o = strtof(number, NULL); s.offset = o > 0 && o <= 20 ? o : 0; }
    const size_t l = strlen(s.password);
    if (!names || (l && l < 8) || l > 63) return httpd_resp_send_err(q, HTTPD_400_BAD_REQUEST, "The password must have 8 to 63 characters, or none");
    if (!settings_set(&s)) return httpd_resp_send_err(q, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not be stored");
    const esp_err_t e = httpd_resp_sendstr(q, "Stored. The light leaves this network now.\n");
    saved = true;
    return e;
}
static httpd_handle_t serve(bool setup) {
    httpd_handle_t h = NULL; httpd_config_t c = HTTPD_DEFAULT_CONFIG(); c.stack_size = 8192; c.max_open_sockets = 3; c.lru_purge_enable = true;
    if (httpd_start(&h, &c) != ESP_OK) return NULL;
    if (setup) {
        httpd_register_uri_handler(h, &(httpd_uri_t){.uri = "/", .method = HTTP_GET, .handler = get_setup});
        httpd_register_uri_handler(h, &(httpd_uri_t){.uri = "/", .method = HTTP_POST, .handler = post_setup});
    } else {
        httpd_register_uri_handler(h, &(httpd_uri_t){.uri = "/", .method = HTTP_GET, .handler = get_page});
        httpd_register_uri_handler(h, &(httpd_uri_t){.uri = "/values", .method = HTTP_GET, .handler = get_values});
    }
    return h;
}

// ---- Wi-Fi
static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) { online = false; refused = true; }
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) { ESP_LOGI(TAG, "page: http://" IPSTR, IP2STR(&((ip_event_got_ip_t *)data)->ip_info.ip)); online = true; }
}
static bool up(const settings_t *s) {                  // s == NULL: a network of its own
    const wifi_interface_t i = s ? WIFI_IF_STA : WIFI_IF_AP;
    wifi_config_t c = {0};
    if (s) {
        memcpy(c.sta.ssid, s->ssid, strlen(s->ssid)); memcpy(c.sta.password, s->password, strlen(s->password));
        c.sta.listen_interval = 5;
    } else {
        strcpy((char *)c.ap.ssid, "Air dial"); c.ap.channel = 6; c.ap.max_connection = 2; c.ap.authmode = WIFI_AUTH_OPEN;
    }
    off = false; online = refused = false;
    if (esp_wifi_set_mode(s ? WIFI_MODE_STA : WIFI_MODE_AP) != ESP_OK) return false;
    if (esp_wifi_config_11b_rate(i, true) != ESP_OK) return false;                    // no 802.11b: long messages, highest current
    if (esp_wifi_set_config(i, &c) != ESP_OK || esp_wifi_start() != ESP_OK) return false;
    if (esp_wifi_set_max_tx_power(60) != ESP_OK) return false;                        // 15 dBm, in quarters; sdkconfig says it as well
    if (s) { esp_wifi_set_ps(WIFI_PS_MAX_MODEM); return esp_wifi_connect() == ESP_OK; }
    return true;
}
static void down(void) { esp_wifi_stop(); online = false; off = true; }
static void wait_while(radio_mode_t m, uint32_t ms) { for (uint32_t t = 0; t < ms && wanted == (int)m; t += 100) vTaskDelay(pdMS_TO_TICKS(100)); }

static void station(uint32_t *pause_ms) {
    settings_t s; settings_get(&s);
    if (!s.ssid[0]) { wanted = RADIO_OFF; return; }
    if (!air_take(20000)) return;                                                     // joining a network is a lot of sending: sensor first
    bool ok = up(&s);
    for (int t = 0; ok && !online && !refused && t < 15000 && wanted == RADIO_STATION; t += 100) vTaskDelay(pdMS_TO_TICKS(100));
    air_give();
    httpd_handle_t h = online ? serve(false) : NULL;
    if (h) { *pause_ms = 30000; while (online && wanted == RADIO_STATION) vTaskDelay(pdMS_TO_TICKS(200)); httpd_stop(h); }
    down();
    memset(&s, 0, sizeof s);
    wait_while(RADIO_STATION, *pause_ms);                                             // not again and again: the air comes first
    if (*pause_ms < 1800000) *pause_ms *= 2;
}
static void setup(void) {
    if (!air_take(20000)) return;
    saved = false;
    httpd_handle_t h = up(NULL) ? serve(true) : NULL;
    for (int t = 0; h && !saved && t < 300000 && wanted == RADIO_SETUP; t += 100) vTaskDelay(pdMS_TO_TICKS(100));
    if (saved) vTaskDelay(pdMS_TO_TICKS(1000));                                       // let the answer leave
    if (h) httpd_stop(h);
    down(); air_give();
    int was = RADIO_SETUP; atomic_compare_exchange_strong(&wanted, &was, RADIO_STATION);
}
static void task(void *arg) {
    (void)arg; uint32_t pause_ms = 30000;
    for (;;) {
        switch (wanted) {
        case RADIO_STATION: station(&pause_ms); break;
        case RADIO_SETUP: setup(); pause_ms = 30000; break;
        default: break;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
void radio_init(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_t *n = esp_netif_create_default_wifi_sta(); esp_netif_create_default_wifi_ap(); esp_netif_set_hostname(n, "air-dial");
    const wifi_init_config_t c = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&c));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    xTaskCreate(task, "radio", 6144, NULL, 4, NULL);
}
