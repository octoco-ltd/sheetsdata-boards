#pragma once
#include "esp_event.h"
typedef struct { uint32_t ip; } fake_ip_t;
typedef struct { struct { fake_ip_t ip; } ip_info; } ip_event_got_ip_t;
typedef int esp_netif_t;
static const char IP_EVENT[] = "ip";
#define IP_EVENT_STA_GOT_IP 1
#define IPSTR "%u"
#define IP2STR(x) (unsigned)(x)->ip
static inline esp_err_t esp_netif_init(void) { return ESP_OK; }
static inline esp_netif_t *esp_netif_create_default_wifi_sta(void) { return NULL; }
static inline esp_netif_t *esp_netif_create_default_wifi_ap(void) { return NULL; }
static inline esp_err_t esp_netif_set_hostname(esp_netif_t *n, const char *h) { (void)n; (void)h; return ESP_OK; }
