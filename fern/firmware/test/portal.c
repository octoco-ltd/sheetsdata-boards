// Run setup.c with a browser that calls its handlers, from the first page to the radio's stop.
#include "fern.h"
#include <assert.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

typedef int esp_err_t, SemaphoreHandle_t;
typedef void *httpd_handle_t;
typedef struct httpd_req {
    size_t content_len;
    const char *host, *in, *status;
    char out[BODY_SIZE];
} httpd_req_t;
typedef struct {
    int stack_size, max_open_sockets, recv_wait_timeout, send_wait_timeout, lru_purge_enable;
    void *uri_match_fn;
} httpd_config_t;
typedef struct { const char *uri; int method; esp_err_t (*handler)(httpd_req_t *); } httpd_uri_t;
enum { ESP_FAIL = -1, HTTP_GET, HTTP_POST, portMAX_DELAY };
#define HTTPD_DEFAULT_CONFIG() {0}
#define httpd_uri_match_wildcard NULL
#define httpd_start(server, cfg) ((void)(cfg), *(server) = "", 0)
#define httpd_stop(server) ((void)(server))
#define httpd_register_uri_handler(server, route) ((void)(route), 0)
#define httpd_resp_set_hdr(req, key, value) ((void)0)
#define httpd_resp_set_type(req, type) ((void)0)
#define httpd_resp_set_status(req, text) ((req)->status = (text))
#define xSemaphoreCreateMutex() 1
#define xSemaphoreGive(lock) ((void)0)
#define vSemaphoreDelete(lock) ((void)0)
#define socket(family, type, protocol) 3
#define bind(fd, addr, size) ((void)(addr), 0)
#define recvfrom(fd, q, size, flags, from, len) ((void)(fd), (void)(len), -1)  // no DNS here
#define sendto(...) ((void)0)
#define close(fd) ((void)(fd))

static int64_t us;
static int voltage, soil, noise;
static unsigned stored, seeds;
static bool radio, full, visited;
static Settings flash;
static void (*visit)(void);

static bool xSemaphoreTake(SemaphoreHandle_t lock, int ticks) { return lock && ticks >= 0; }
static int64_t esp_timer_get_time(void) { return ++us; }
uint32_t esp_random(void) { return ++seeds * 2654435761u; }
static int httpd_req_get_hdr_value_str(httpd_req_t *req, const char *key, char *out, size_t size)
{
    assert(!strcmp(key, "Host"));
    return (size_t)snprintf(out, size, "%s", req->host) >= size;
}
static int httpd_req_recv(httpd_req_t *req, char *out, size_t size)
{
    memcpy(out, req->in, size);
    return size;
}
static esp_err_t httpd_resp_send(httpd_req_t *req, const char *text, size_t size)
{
    assert(size < sizeof req->out);
    memcpy(req->out, text, size);
    req->out[size] = 0;
    return 0;
}
static esp_err_t httpd_resp_sendstr(httpd_req_t *req, const char *text)
{
    return httpd_resp_send(req, text, strlen(text));
}
void delay_ms(unsigned ms)
{
    us += 1000*ms;
    if (ms == 10 && !visited) {
        visited = true;
        if (visit) visit();
    }
}
uint64_t now_ms(void) { return us/1000; }
int read_battery(void) { return voltage; }
Probe read_probe(bool resistive, int *mv)
{
    (void)resistive;
    *mv = soil;
    return noise ? UNSTABLE : GOOD;
}
void blink(unsigned count) { (void)count; }
bool setup_key(char key[17]) { strcpy(key, "setup-key-012345"); return true; }
bool start_ap(const char *name, const char *key)
{
    assert(!strcmp(name, "Fern-03AF") && !strcmp(key, "setup-key-012345"));
    return radio = true;
}
void radio_off(void) { radio = false; }
bool store_settings(const Settings *s)
{
    if (full) return false;
    flash = *s;
    ++stored;
    return true;
}
const char page_text[] asm("_binary_setup_html_start") = "<!doctype html>";
#include "setup.c"

#define HOST "192.168.4.1"
static Cycle cycle_state;
static Settings cfg;
static const Settings before = {.ssid="net", .pass="wifi-secret", .host="broker", .port=1883,
                                .user="me", .password="mqtt-secret", .name="Pot"};

static bool post(const char *host, const char *token, const char *fields)
{
    char text[BODY_SIZE];
    size_t size = snprintf(text, sizeof text, "nonce=%s&%s", token, fields);
    httpd_req_t req = {.content_len = size, .host = host, .in = text};
    return !action(&req) && !req.status;
}

static bool session(void (*browser)(void), int64_t *took)
{
    int64_t start = us;
    visit = browser;
    visited = false;
    cfg = before;
    cycle_state = (Cycle){0};
    stored = 0;
    bool saved_now = setup(&cycle_state, &cfg, "Fern-03AF");
    assert(!radio);  // the access point never outlives setup
    if (took) *took = us - start;
    return saved_now;
}

#define FORM "mode=sen&ssid=net&pass=&host=broker&port=1883&user=me&password=&name=Fig&action=save"
static char first[33];
static void look(void)
{
    httpd_req_t req = {.host = HOST};
    assert(!status(&req) && !strncmp(req.out, "nonce=", 6) && strlen(nonce) == 32);
    assert(!memcmp(req.out + 6, nonce, 32) && strcmp(nonce, first));
    strcpy(first, nonce);
    assert(!strstr(req.out, "secret") && !strstr(req.out, "736563726574") &&
           !strstr(req.out, "%73%65%63%72%65%74") && !strstr(req.out, "setup-key"));
    req = (httpd_req_t){.host = "evil.example"};
    assert(status(&req) && !page(&req) && !strcmp(req.status, "302 Found"));
}
static void strangers(void)
{
    assert(!post("evil.example", nonce, FORM) && !post(HOST, "0", FORM));
    httpd_req_t req = {.content_len = BODY_SIZE, .host = HOST, .in = ""};
    assert(action(&req) && !stored);
}
static void save(void)
{
    assert(post(HOST, nonce, FORM));
}
static void save_fails(void)
{
    assert(!post(HOST, nonce, FORM));
}
static void cancel(void)
{
    assert(post(HOST, nonce, "mode=sen&action=dry") && post(HOST, nonce, "action=cancel"));
}
static void marks(void)
{
    soil = 1300;
    assert(!post(HOST, nonce, "mode=sen&action=wet") && post(HOST, nonce, "mode=sen&action=dry"));
    soil = 1260;
    assert(!post(HOST, nonce, "mode=sen&action=wet") && !draft.wet.set);
    soil = 700;
    noise = 1;
    assert(!post(HOST, nonce, "mode=sen&action=wet") && !draft.wet.set);
    noise = 0;
    assert(post(HOST, nonce, "mode=sen&action=wet") && draft.wet.value == 700);
    soil = 1310;
    assert(post(HOST, nonce, "mode=sen&action=dry"));
    save();
}
static void sag(void)
{
    voltage = 3500;
}

int main(void)
{
    int64_t took;
    voltage = 3850;
    assert(!session(look, &took) && took > 299000000 && took < 301000000);
    assert(!session(look, NULL));  // with another nonce
    assert(!session(strangers, NULL) && !memcmp(&cfg, &before, sizeof cfg));
    assert(session(save, &took) && stored == 1 && took < 1000000);
    assert(!strcmp(cfg.name, "Fig") && !strcmp(cfg.pass, "wifi-secret") && !strcmp(cfg.password, "mqtt-secret"));
    assert(!memcmp(&cfg, &flash, sizeof cfg));
    full = true;
    assert(!session(save_fails, NULL) && !memcmp(&cfg, &before, sizeof cfg));
    full = false;
    soil = 1300;
    assert(!session(cancel, &took) && !stored && took < 10000000 && !memcmp(&cfg, &before, sizeof cfg));
    assert(session(marks, NULL) && cfg.dry.value == 1310 && !cfg.wet.set);
    assert(!session(sag, &took) && took < 6000000);
    return 0;
}
