// The web pages of main/radio.c with a made-up web server. Runs on any computer: test/run.sh
#include <stdio.h>
#include <string.h>
#include "../main/radio.c"

int loud; static int done, failed;
#define CHECK(x) do { done++; if (!(x)) { failed++; printf("FAIL test_radio line %d: %s\n", __LINE__, #x); } } while (0)
// the pages as the build puts them in: the file, then a zero
__asm__(".data\n.globl _binary_page_html_start\n_binary_page_html_start:\n.incbin \"../main/page.html\"\n.byte 0\n.globl _binary_setup_html_start\n_binary_setup_html_start:\n.incbin \"../main/setup.html\"\n.byte 0\n.text\n");

static uint32_t clock_ms = 1000, last_sent, shortest_gap; static char got[8192]; static size_t got_n, longest; static int pieces, stops, joins, nodelay, error; static const char *form;
static settings_t kept = {.ssid = "Tom & Ann's", .password = "a secret 1", .altitude = ALTITUDE_UNKNOWN, .offset = 4}; static status_t now_;
static int online_for;                              // how long the made-up network lasts, ms; 0: there is none

void vTaskDelay(uint32_t t) { clock_ms += t; if (online && online_for && (online_for -= (int)t) <= 0) { online_for = 0; online = false; } }
TickType_t xTaskGetTickCount(void) { return clock_ms; }
int fake_setsockopt(int fd, int level, int name, const void *v, unsigned n) { (void)n; nodelay = fd == 7 && level == IPPROTO_TCP && name == TCP_NODELAY && *(const int *)v; return 0; }
int httpd_req_to_sockfd(httpd_req_t *q) { (void)q; return 7; }
int httpd_send(httpd_req_t *q, const char *b, size_t n) {
    (void)q; if (pieces || last_sent) { const uint32_t g = clock_ms - last_sent; if (g < shortest_gap) shortest_gap = g; }
    last_sent = clock_ms; memcpy(got + got_n, b, n); got_n += n; got[got_n] = 0; pieces++; if (n > longest) longest = n; CHECK(nodelay); return (int)n;
}
esp_err_t httpd_resp_set_type(httpd_req_t *q, const char *t) { (void)q; (void)t; return ESP_OK; }
esp_err_t httpd_resp_set_status(httpd_req_t *q, const char *t) { (void)q; (void)t; return ESP_OK; }
esp_err_t httpd_resp_set_hdr(httpd_req_t *q, const char *k, const char *v) { (void)q; (void)k; (void)v; return ESP_OK; }
esp_err_t httpd_resp_sendstr(httpd_req_t *q, const char *s) { (void)q; snprintf(got, sizeof got, "%s", s); return ESP_OK; }
esp_err_t httpd_resp_send_err(httpd_req_t *q, httpd_err_code_t e, const char *s) { (void)q; error = e; snprintf(got, sizeof got, "%s", s); return ESP_OK; }
int httpd_req_recv(httpd_req_t *q, char *to, size_t n) { (void)q; const size_t half = n > 9 ? n / 2 : n; memcpy(to, form, half); form += half; return (int)half; }    // it comes in parts
esp_err_t httpd_start(httpd_handle_t *h, const httpd_config_t *c) { (void)c; *h = &kept; return ESP_OK; }
esp_err_t httpd_stop(httpd_handle_t h) { (void)h; return ESP_OK; }
esp_err_t httpd_register_uri_handler(httpd_handle_t h, const httpd_uri_t *u) { (void)h; (void)u; return ESP_OK; }
esp_err_t esp_wifi_start(void) { return ESP_OK; }
esp_err_t esp_wifi_stop(void) { return ESP_OK; }
esp_err_t esp_wifi_connect(void) { joins++; if (online_for) online = true; return ESP_OK; }
bool air_take(uint32_t w) { (void)w; stops++; return true; }
void air_give(void) {}
void status_get(status_t *out) { *out = now_; }
static int calibrations; void calibrate_soon(void) { calibrations++; }
void settings_get(settings_t *out) { *out = kept; }
bool settings_set(const settings_t *in) { kept = *in; return true; }

static void ask(esp_err_t (*page)(httpd_req_t *)) { httpd_req_t q = {0}; got_n = 0; pieces = 0; error = 0; longest = 0; shortest_gap = 1000000; nodelay = 0; CHECK(page(&q) == ESP_OK); }
static void post(const char *f) { httpd_req_t q = {strlen(f)}; form = f; error = 0; saved = false; CHECK(post_setup(&q) == ESP_OK); }
static const char *body(void) { const char *b = strstr(got, "\r\n\r\n"); return b ? b + 4 : ""; }

int main(void) {
    // /values and the page: never a stop of the sensor, only short pieces with air between them
    now_ = (status_t){.r = {1234, 21.5f, 45}, .state = VALUE_GOOD, .age_s = 3, .unaired_h = 12};
    for (int i = 0; i < 100; i++) { ask(get_values); CHECK(pieces == 1 && longest <= MESSAGE_MAX && shortest_gap >= MESSAGE_GAP_MS); }
    CHECK(!strcmp(body(), "{\"state\":\"ok\",\"co2_ppm\":1234,\"temperature_c\":21.5,\"humidity_percent\":45,\"age_s\":3,\"unaired_h\":12}\n"));
    now_.state = VALUE_FAULT; ask(get_values); CHECK(!strcmp(body(), "{\"state\":\"sensor fault\",\"co2_ppm\":null}\n"));
    ask(get_page); CHECK(pieces > 2 && longest <= MESSAGE_MAX && shortest_gap >= MESSAGE_GAP_MS); CHECK(message_us(longest) <= 500);
    unsigned length = 0; const char *l = strstr(got, "Content-Length: "); CHECK(l && sscanf(l, "Content-Length: %u", &length) == 1); CHECK(length == strlen(page_html) && !strcmp(body(), page_html));
    CHECK(strstr(page_html, "fetch(\"/values\")")); CHECK(!strstr(page_html, "http-equiv")); CHECK(stops == 0);
    printf("   the page: %u bytes in %d pieces of %u bytes at most, %u us in the air each; /values: one piece. The sensor was stopped %d times\n", length, pieces, (unsigned)longest, (unsigned)message_us(longest), stops);
    // the set-up page: shows what is stored, never the password, and keeps it
    ask(get_setup); CHECK(strstr(got, "value=\"Tom &#38; Ann&#39;s\"")); CHECK(!strstr(got, "secret")); CHECK(strstr(got, "stored; leave empty to keep it")); CHECK(strstr(got, "max=\"3000\" required value=\"\"")); CHECK(strstr(got, "width:100%;"));
    post("altitude=&ssid=Tom+%26+Ann%27s&password=&offset=4.0"); CHECK(error == 400 && !saved && kept.altitude == ALTITUDE_UNKNOWN);
    post("altitude=1400&ssid=Tom+%26+Ann%27s&password=&offset=4.0"); CHECK(!error && saved); CHECK(kept.altitude == 1400 && !strcmp(kept.password, "a secret 1") && !strcmp(kept.ssid, "Tom & Ann's"));
    ask(get_setup); CHECK(strstr(got, "required value=\"1400\"")); CHECK(!calibrations);
    post("altitude=1400&ssid=Tom+%26+Ann%27s&password=&offset=12.0&fresh=1"); CHECK(!error && saved && calibrations == 1 && strstr(got, "five minutes")); CHECK(strstr(setup_html, "name=\"fresh\" type=\"checkbox\" value=\"1\""));
    post("altitude=&ssid=&password=&offset=4&fresh=1"); CHECK(error == 400 && calibrations == 1);
    // joining: a network that is away, one that keeps dropping out, one that holds
    stops = joins = 0; wanted = RADIO_STATION; uint32_t pause = 0; const uint32_t a = clock_ms; while (clock_ms - a < 86400000u) station(&pause);
    CHECK(joins <= 16); CHECK(stops == joins); printf("   a day without the network: %d attempts to join\n", joins);
    joins = 0; pause = 0; const uint32_t b = clock_ms; while (clock_ms - b < 86400000u) { online_for = 600000; station(&pause); } CHECK(joins <= 16);
    pause = JOIN_PAUSE_MAX; online_for = 5 * 3600000; station(&pause); CHECK(pause == JOIN_PAUSE_MS);
    printf("%d checks, %d failed\n", done, failed); return failed != 0;
}
