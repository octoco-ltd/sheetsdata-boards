#pragma once
#include "esp_event.h"
static const char WIFI_EVENT[] = "wifi";
#define WIFI_EVENT_STA_DISCONNECTED 5
typedef enum { WIFI_IF_STA, WIFI_IF_AP } wifi_interface_t;
typedef enum { WIFI_MODE_STA, WIFI_MODE_AP } wifi_mode_t;
typedef enum { WIFI_AUTH_OPEN } wifi_auth_mode_t;
typedef enum { WIFI_PS_MAX_MODEM } wifi_ps_type_t;
typedef enum { WIFI_STORAGE_RAM } wifi_storage_t;
typedef struct { struct { uint8_t ssid[32], password[64]; int listen_interval; } sta; struct { uint8_t ssid[32]; int channel, max_connection; wifi_auth_mode_t authmode; } ap; } wifi_config_t;
typedef struct { int x; } wifi_init_config_t;
#define WIFI_INIT_CONFIG_DEFAULT() (wifi_init_config_t){0}
static inline esp_err_t esp_wifi_init(const wifi_init_config_t *c) { (void)c; return ESP_OK; }
static inline esp_err_t esp_wifi_set_storage(wifi_storage_t s) { (void)s; return ESP_OK; }
static inline esp_err_t esp_wifi_set_mode(wifi_mode_t m) { (void)m; return ESP_OK; }
static inline esp_err_t esp_wifi_config_11b_rate(wifi_interface_t i, bool off) { (void)i; (void)off; return ESP_OK; }
static inline esp_err_t esp_wifi_set_config(wifi_interface_t i, wifi_config_t *c) { (void)i; (void)c; return ESP_OK; }
static inline esp_err_t esp_wifi_set_max_tx_power(int8_t p) { (void)p; return ESP_OK; }
static inline esp_err_t esp_wifi_set_ps(wifi_ps_type_t p) { (void)p; return ESP_OK; }
esp_err_t esp_wifi_start(void);
esp_err_t esp_wifi_stop(void);
esp_err_t esp_wifi_connect(void);
