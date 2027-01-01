#include "fern.h"
#include "esp_http_server.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "lwip/sockets.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

static char nonce[33], body[BODY_SIZE];
static int64_t closes;
static Settings draft, *saved;
static Cycle *cycle;
static atomic_bool done;
static bool committed;
static SemaphoreHandle_t lock;

static bool active(void)
{
    return !done && esp_timer_get_time() < closes;
}

static bool powered(void)
{
    if (!active()) return false;
    if (protect(cycle, now_ms(), read_battery(), false) == READY) return true;
    done = true;
    return false;
}

static bool local_host(httpd_req_t *req)
{
    char host[20];
    return !httpd_req_get_hdr_value_str(req, "Host", host, sizeof host) &&
           (!strcmp(host, "192.168.4.1") || !strcmp(host, "192.168.4.1:80"));
}

static esp_err_t page(httpd_req_t *req)
{
    if (!local_host(req)) {
        httpd_resp_set_status(req, "302 Found");
        httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
        return httpd_resp_sendstr(req, "");
    }
    extern const char html[] asm("_binary_setup_html_start");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "X-Frame-Options", "DENY");
    return httpd_resp_sendstr(req, html);
}

static esp_err_t status(httpd_req_t *req)
{
    if (!local_host(req)) return ESP_FAIL;
    const char *fields[] = {saved->ssid, saved->host, saved->user, saved->name};
    const char *keys[] = {"ssid", "host", "user", "name"};
    int left = (int)((closes - esp_timer_get_time()) / 1000000);
    int n = snprintf(body, sizeof body, "nonce=%s&left=%d&port=%u&mode=%s&error=%s&points=%s",
                     nonce, left, saved->port, draft.resistive ? "res" : "sen", explain(cycle->error),
                     draft.wet.set ? "Both readings taken." :
                     draft.dry.set ? "Dry reading taken." : "No calibration yet.");
    for (int i = 0; i < 4; ++i) {
        if (n < 0 || n + 10 + 3*strlen(fields[i]) >= sizeof body) return ESP_FAIL;
        n += snprintf(body+n, sizeof body-n, "&%s=", keys[i]);
        for (const char *p = fields[i]; *p; ++p)
            n += snprintf(body+n, sizeof body-n, "%%%02X", (unsigned char)*p);
    }
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, body, n);
}

static const char *capture(Settings *candidate, Action action)
{
    double values[5];
    for (int i = 0; i < 5; ++i) {
        if (i) delay_ms(501);
        int bat = read_battery(), soil;
        if (protect(cycle, now_ms(), bat, false) != READY) done = true;
        if (!active() || read_probe(candidate->resistive, &soil) != GOOD)
            return "Check power and the probe. No reading saved.";
        values[i] = candidate->resistive ? (double)soil/bat : soil;
        if (candidate->resistive && values[i] > .5) return "Check the shunt and wiring.";
    }
    Endpoint e = endpoint(values);
    if (action == DRY) {
        candidate->dry = e;
        candidate->wet = (Endpoint){0};
    } else {
        candidate->wet = e;
        if (!calibrated(candidate)) return "The readings are too close or noisy. Check the probe's plug, then try Wet again.";
    }
    snprintf(body, sizeof body, "%s median %.4f, spread %.4f %s. Press Save to keep it.",
             action == DRY ? "Dry" : "Wet", e.value, e.spread,
             candidate->resistive ? "V/V" : "mV");
    return NULL;
}

static esp_err_t action(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/plain");
    if (!local_host(req) || !req->content_len || req->content_len >= sizeof body) return ESP_FAIL;
    size_t n = 0;
    int64_t limit = esp_timer_get_time() + 2500000;
    while (n < req->content_len) {
        if (!active() || esp_timer_get_time() > limit) return ESP_FAIL;
        int got = httpd_req_recv(req, body+n, req->content_len-n);
        if (got <= 0) return ESP_FAIL;
        n += got;
    }
    Settings candidate = draft;
    Action act = parse_form(body, n, nonce, saved, &candidate);
    memset(body, 0, sizeof body);
    xSemaphoreTake(lock, portMAX_DELAY);
    const char *error = NULL;
    if (!powered()) error = "Setup closed.";
    else if (act == STALE) error = "Reload this page to start a new setup session.";
    else if (act == CANCEL) {
        snprintf(body, sizeof body, "Cancelled. Your old settings are unchanged.");
        done = true;
    } else if (act == SAVE) {
        if (active() && store_settings(&candidate)) {
            *saved = candidate;
            committed = true;
            snprintf(body, sizeof body, "Saved. Fern will try to report now.");
            done = true;
        } else error = "Could not store the settings.";
    } else if (act == DRY || act == WET) {
        error = capture(&candidate, act);
        if (!error && active()) draft = candidate;
    } else error = "Check the network, passwords, address and port. Take Dry before Wet.";
    if (error) httpd_resp_set_status(req, "400 Bad Request");
    esp_err_t result = httpd_resp_sendstr(req, error ? error : body);
    xSemaphoreGive(lock);
    return result;
}

static void dns_reply(int fd)
{
    uint8_t q[512];
    struct sockaddr_in client;
    socklen_t len = sizeof client;
    int n = recvfrom(fd, q, sizeof q, MSG_DONTWAIT, (struct sockaddr *)&client, &len);
    if (n < 17 || (q[2] & 0xf8) || q[4] || q[5] != 1) return;
    int i = 12;
    while (i < n && q[i] && q[i] <= 63) i += q[i]+1;
    if (i + 5 > n || i > 267 || q[i]) return;
    bool a = !q[i+1] && q[i+2] == 1 && !q[i+3] && q[i+4] == 1;
    q[2] = 0x81;
    memset(q+3, 0, 9);
    q[5] = 1;
    q[7] = a;
    i += 5;
    if (a) {
        const uint8_t answer[] = {0xc0,12, 0,1, 0,1, 0,0,0,0, 0,4, 192,168,4,1};
        memcpy(q+i, answer, sizeof answer);
        i += sizeof answer;
    }
    sendto(fd, q, i, 0, (struct sockaddr *)&client, len);
}

static bool serve(httpd_handle_t *server)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 7168;
    cfg.max_open_sockets = 3;
    cfg.recv_wait_timeout = cfg.send_wait_timeout = 1;
    cfg.lru_purge_enable = true;
    cfg.uri_match_fn = httpd_uri_match_wildcard;
    const httpd_uri_t routes[] = {
        {.uri = "/status", .method = HTTP_GET, .handler = status},
        {.uri = "/action", .method = HTTP_POST, .handler = action},
        {.uri = "/*", .method = HTTP_GET, .handler = page}
    };
    if (httpd_start(server, &cfg)) return false;
    for (size_t i = 0; i < sizeof routes/sizeof routes[0]; ++i)
        if (httpd_register_uri_handler(*server, &routes[i])) return false;
    return true;
}

bool setup(Cycle *c, Settings *cfg, const char *ap)
{
    char key[17];
    if (!setup_key(key) || !start_ap(ap, key)) {
        c->error = SETUP_ERROR;
        puts(explain(c->error));
        radio_off();
        blink(2);
        return false;
    }
    closes = esp_timer_get_time() + 300000000;
    for (int i = 0; i < 4; ++i)
        snprintf(nonce + 8*i, 9, "%08lx", (unsigned long)esp_random());
    done = committed = false;
    cycle = c;
    saved = cfg;
    draft = *cfg;
    lock = xSemaphoreCreateMutex();
    httpd_handle_t server = NULL;
    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in addr = {.sin_family = AF_INET, .sin_port = htons(53)};
    if (lock && fd >= 0 && !bind(fd, (struct sockaddr *)&addr, sizeof addr) && serve(&server)) {
        int64_t next_bat = 0, next_led = 0;
        while (active()) {
            dns_reply(fd);
            int64_t now = esp_timer_get_time();
            if (xSemaphoreTake(lock, 0)) {
                if (now >= next_bat) {
                    powered();
                    next_bat = now + 5000000;
                }
                if (active() && !c->usb && now >= next_led) {
                    blink(1);
                    next_led = now + 2000000;
                }
                xSemaphoreGive(lock);
            }
            delay_ms(10);
        }
    } else {
        c->error = SETUP_ERROR;
        puts(explain(c->error));
        blink(2);
    }
    done = true;
    if (server) httpd_stop(server);
    if (committed) delay_ms(100);
    if (fd >= 0) close(fd);
    if (lock) vSemaphoreDelete(lock);
    radio_off();
    return committed;
}
