// Test build only. Replace Wi-Fi calls with QEMU OpenETH, leaving network.c intact.
#include "fern.h"
#include "esp_eth.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <string.h>

static esp_eth_handle_t eth;
static int64_t started;
static unsigned joins;

static esp_netif_t *ethernet(void)
{
    esp_netif_config_t net = ESP_NETIF_DEFAULT_ETH();
    esp_netif_t *iface = esp_netif_new(&net);
    eth_mac_config_t mac = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t phy = ETH_PHY_DEFAULT_CONFIG();
    phy.reset_gpio_num = -1;
    phy.autonego_timeout_ms = 100;
    esp_eth_mac_t *driver = esp_eth_mac_new_openeth(&mac);
    esp_eth_phy_t *link = esp_eth_phy_new_dp83848(&phy);
    esp_eth_config_t cfg = ETH_DEFAULT_CONFIG(driver, link);
    cfg.check_link_period_ms = 50;
    ESP_ERROR_CHECK(esp_eth_driver_install(&cfg, &eth));
    ESP_ERROR_CHECK(esp_netif_attach(iface, esp_eth_new_netif_glue(eth)));
    return iface;
}

static esp_err_t start(void)
{
    started = esp_timer_get_time();
    return ESP_OK;
}

static esp_err_t connect_eth(void)
{
    ++joins;
    ESP_ERROR_CHECK(esp_event_post(WIFI_EVENT, WIFI_EVENT_STA_CONNECTED, NULL, 0, portMAX_DELAY));
    return esp_eth_start(eth);
}

static esp_err_t stop(void)
{
    ESP_ERROR_CHECK(esp_eth_stop(eth));
    printf("TEST radio_us=%lld joins=%u\n", (long long)(esp_timer_get_time()-started), joins);
    return ESP_OK;
}

// The networks that Fern opens and joins, as the driver would get them.
static esp_err_t set_config(wifi_interface_t iface, const wifi_config_t *w)
{
    bool ok = iface == WIFI_IF_AP ?
        !strcmp((const char *)w->ap.ssid, "Fern-03AF") && w->ap.authmode == WIFI_AUTH_WPA2_PSK &&
        !strcmp((const char *)w->ap.password, "setup-key-012345") && w->ap.max_connection == 1 :
        !strcmp((const char *)w->sta.ssid, "testnet") && !strcmp((const char *)w->sta.password, "testpass") &&
        w->sta.threshold.authmode == WIFI_AUTH_WPA2_PSK;
    printf("TEST %s %s\n", iface == WIFI_IF_AP ? "AP" : "station", ok ? "right" : "wrong");
    return ESP_OK;
}

#define esp_netif_create_default_wifi_sta() ethernet()
#define esp_netif_create_default_wifi_ap() ((esp_netif_t *)1)
#define esp_wifi_init(cfg) ((void)(cfg), ESP_OK)
#define esp_wifi_set_storage(x) ESP_OK
#define esp_wifi_set_mode(x) ESP_OK
#define esp_wifi_set_config(x, y) set_config(x, y)
#define esp_wifi_start() start()
#define esp_wifi_connect() connect_eth()
#define esp_wifi_sta_get_ap_info(x) (*(x) = (wifi_ap_record_t){.primary=1,.rssi=-61}, ESP_OK)
#define esp_wifi_disconnect() ESP_FAIL
#define esp_wifi_stop() stop()
#define IP_EVENT_STA_GOT_IP IP_EVENT_ETH_GOT_IP
#include "network.c"

bool load_settings(Settings *s)
{
    *s = (Settings){.host="10.0.2.2", .port=TEST_PORT, .user="mock", .password="test",
                    .name="Plant", .ssid="testnet", .pass="testpass"};
    return start_ap("Fern-03AF", "setup-key-012345");
}
void measure(Sample *s, const Settings *cfg, bool ready)
{
    s->soil = 870;
    s->pct = 54;
    s->light = 432.8;
    s->raw = 805;
}
uint64_t now_ms(void) { return esp_timer_get_time()/1000; }
int read_battery(void) { return 3850; }
void pins_init(void) {}
void watch_key(bool locked) {}
bool read_cable(void) { return false; }
bool key_pending(const Cycle *c) { return false; }
bool key_used(void) { return false; }
Gesture gesture(Cycle *c, bool wake) { return NONE; }
bool setup(Cycle *c, Settings *cfg, const char *ap) { return false; }
void finish_setup_key(Cycle *c) {}
void blink(unsigned count) {}
void delay_ms(unsigned ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }
void usb_enable(bool on) {}
bool restore(Retained *r) { return false; }
void sleep_if_idle(Retained *r, Power power, bool fault)
{
    printf("TEST sleep failures=%u error=%s\n", r->cycle.failures, explain(r->cycle.error));
    fflush(stdout);
    vTaskSuspend(NULL);
}
