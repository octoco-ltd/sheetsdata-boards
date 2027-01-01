#include "app.h"
#include "esp_http_server.h"
#include "esp_system.h"
#include "lwip/sockets.h"
#include "mbedtls/platform_util.h"
#include <string.h>

#include <stdio.h>
static uint64_t expires[FD_SETSIZE];
static httpd_handle_t server;

static void prune(void *arg)
{
    int clients[3];
    size_t n = 3;
    if (httpd_get_client_list(server, &n, clients) != ESP_OK) return;
    for (size_t i=0; i<n; ++i) {
        int fd = clients[i];
        if (fd >= 0 && fd < FD_SETSIZE && time_ms() >= expires[fd])
            httpd_sess_trigger_close(server, fd);
    }
}

void expire_web(void)
{
    static uint64_t next;
    if (server && time_ms() >= next) {
        next = time_ms()+1000;
        httpd_queue_work(server, prune, NULL);
    }
}

static int bounded_recv(httpd_handle_t hd, int fd, char *buf, size_t len, int flags)
{
    (void)hd;
    if (time_ms() >= expires[fd]) return HTTPD_SOCK_ERR_FAIL;
    int got = recv(fd, buf, len, flags);
    return got < 0 ? HTTPD_SOCK_ERR_FAIL : got;
}

static esp_err_t opened(httpd_handle_t hd, int fd)
{
    if (fd < 0 || fd >= FD_SETSIZE) return ESP_FAIL;
    expires[fd] = time_ms() + 5000;
    return httpd_sess_set_recv_override(hd, fd, bounded_recv);
}

static uint32_t peer(httpd_req_t *r)
{
    struct sockaddr_storage a;
    socklen_t len = sizeof a;
    if (getpeername(httpd_req_to_sockfd(r), (struct sockaddr *)&a, &len)) return 0;
    if (a.ss_family == AF_INET) return ((struct sockaddr_in *)&a)->sin_addr.s_addr;
    if (a.ss_family != AF_INET6) return 0;
    struct in6_addr *ip = &((struct sockaddr_in6 *)&a)->sin6_addr;
    uint32_t sender;
    memcpy(&sender, ip->s6_addr+12, sizeof sender);
    return IN6_IS_ADDR_V4MAPPED(ip) ? sender : 0;
}

static esp_err_t details(httpd_req_t *r, char *body, size_t cap)
{
    View v = snapshot();
    int used = state_json(body, cap, &v);
    if (used < 1) return ESP_FAIL;
    Event events[16] = {0};
    read_history(events);
    used--;
    used += snprintf(body+used, cap-used, ",\"log\":[");
    bool comma = false;
    for (unsigned i = 0; i < 16; ++i) {
        Event e = events[i];
        if (!e.seq || e.reason > DUE) continue;
        int len = snprintf(body+used, cap-used, "%s[%lu,\"%s\",%u]",
            comma ? "," : "", (unsigned long)e.seq, reason_name(e.reason), e.zone);
        if (len < 0 || (size_t)len+3 >= cap-used) return ESP_FAIL;
        used += len;
        comma = true;
    }
    strcpy(body+used, "]}");
    httpd_resp_set_type(r, "application/json");
    return httpd_resp_sendstr(r, body);
}

extern const char setup_page[] asm("_binary_setup_html_start");
extern const char control_page[] asm("_binary_control_html_start");

static bool local(httpd_req_t *r, bool setup)
{
    struct sockaddr_storage addr;
    socklen_t len = sizeof addr;
    char host[20], ip[16];
    if (getsockname(httpd_req_to_sockfd(r), (struct sockaddr *)&addr, &len)) return false;
    const void *address = &((struct sockaddr_in *)&addr)->sin_addr;
    if (addr.ss_family == AF_INET6) {
        struct in6_addr *ipv6 = &((struct sockaddr_in6 *)&addr)->sin6_addr;
        if (!IN6_IS_ADDR_V4MAPPED(ipv6)) return false;
        address = &ipv6->s6_addr[12];
    }
    if (!inet_ntop(AF_INET, address, ip, sizeof ip) ||
        httpd_req_get_hdr_value_str(r, "Host", host, sizeof host) != ESP_OK ||
        strcmp(host, ip)) return false;
    return setup == (setup_network() && !strcmp(ip, "192.168.4.1"));
}

static esp_err_t page(httpd_req_t *r)
{
    View v = snapshot();
    bool setup = v.setup && local(r, true);
    if (!setup && !local(r, false)) return httpd_resp_send_404(r);
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    httpd_resp_set_hdr(r, "X-Frame-Options", "DENY");
    if (!strcmp(r->uri, "/state")) {
        char data[768];
        snprintf(data, sizeof data, "{\"panel\":\"%s\"}", mode_name(v.mode));
        httpd_resp_set_type(r, "application/json");
        return httpd_resp_sendstr(r, data);
    }
    return httpd_resp_sendstr(r, setup ? setup_page : control_page);
}

bool setup_save(char *body)
{
    Settings next;
    char code[9] = {0};
    bool ok = parse_settings(body, &settings, &next, code) && (!*code || hash_code(&next, code));
    View v = snapshot();
    ok = ok && setup_network() && v.setup && v.mode == OFF && !v.testing && !v.bell && committed() &&
         write_data("settings1", &next, sizeof next);
    mbedtls_platform_zeroize(code, sizeof code);
    mbedtls_platform_zeroize(&next, sizeof next);
    return ok;
}

static esp_err_t post(httpd_req_t *r)
{
    View v = snapshot();
    char marker[4], body[1536];
    bool setup = v.setup && local(r, true);
    if ((!setup && !local(r, false)) || !r->content_len || r->content_len >= sizeof body ||
        httpd_req_get_hdr_value_str(r, "X-Gander", marker, sizeof marker) != ESP_OK ||
        strcmp(marker, "1")) return httpd_resp_send_404(r);
    size_t n = 0;
    while (n < r->content_len) {
        int got = httpd_req_recv(r, body+n, r->content_len-n);
        if (got <= 0) return ESP_FAIL;
        n += got;
    }
    body[n] = 0;
    bool ok = false, saved = false, show = false, form = false, test = false;
    if (!memchr(body, 0, n)) {
        if (!setup && n < 32) {
            uint32_t sender = peer(r);
            Action a = sender ? authenticate(body, sender) : DENIED;
            show = a == DETAILS;
            ok = a != DENIED;
        } else if (setup && snapshot().setup && snapshot().mode == OFF) {
            if (!strcmp(body, "details")) show = ok = true;
            else if (!strcmp(body, "settings")) form = ok = true;
            else if (!strcmp(body, "usb-on")) ok = request(USB_ON);
            else if (!strcmp(body, "usb-off")) ok = request(USB_OFF);
            else if (!strcmp(body, "bell")) ok = request(TEST_BELL);
            else if (!strcmp(body, "gate")) ok = request(GATE);
            else if (!strcmp(body, "light")) ok = request(LIGHT_ON);
            else if (!strcmp(body, "off")) ok = request(LIGHT_OFF);
            else if (!strcmp(body, "check")) test = true, ok = begin_test();
            else saved = ok = setup_save(body);
        }
    }
    mbedtls_platform_zeroize(body, sizeof body);
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    if (show) return details(r, body, sizeof body);
    if (form && settings_json(body, sizeof body, &settings) > 0) {
        httpd_resp_set_type(r, "application/json");
        return httpd_resp_sendstr(r, body);
    }
    if (!ok) httpd_resp_set_status(r, "403 Forbidden");
    esp_err_t result = httpd_resp_sendstr(r, !ok && test ? "Not now. The battery test needs saved settings, "
        "the power unplugged, a battery above 7.6 V and the siren connected. Wait ten seconds after unplugging." :
        !ok ? "Refused. Check what you typed, or wait a minute." :
        saved ? "Saved. Gander will restart." : "Sent. Check the state above.");
    if (saved) {
        pause_ms(300);
        esp_restart();
    }
    return result;
}

void start_web(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 10240;
    cfg.recv_wait_timeout = cfg.send_wait_timeout = 1;
    cfg.open_fn = opened;
    cfg.max_open_sockets = 3;
    cfg.lru_purge_enable = true;
    if (httpd_start(&server, &cfg) != ESP_OK) { service_error(); return; }
    const httpd_uri_t routes[] = {
        {.uri = "/", .method = HTTP_GET, .handler = page},
        {.uri = "/state", .method = HTTP_GET, .handler = page},
        {.uri = "/do", .method = HTTP_POST, .handler = post}
    };
    for (int i = 0; i < 3; ++i) if (httpd_register_uri_handler(server, &routes[i]) != ESP_OK) service_error();
}
