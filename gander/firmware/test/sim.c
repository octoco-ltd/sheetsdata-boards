#include "app.h"
#include "esp_eth.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "esp_netif.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

static _Atomic(TaskHandle_t) stopped;
static uint64_t stall_start;
static atomic_bool opened, entry, motion, lid, cut, aux, bus, flash, cold, outage, sag, floor_mv, flat;
bool sim_flash_error(void) { return flash; }
void usb_data(bool enabled) { printf("USB %d\n",enabled); }
void board_init(void) {}
void hold_bell(void) {}
void key_release(void) {}

void sim_settings(void)
{
    strcpy(settings.host, "10.0.2.2");
    settings.port = 18883;
    settings.zones[0] = (Zone){"Hall", CONTACT, false, true, 0};
    settings.zones[1] = (Zone){"Front", CONTACT, true, true, 0};
    settings.exit_s = 2;
    settings.entry_s = 10;
    settings.gate_ms = 500;
    settings.radio = true;
    settings.zones[2] = (Zone){"Motion", MOTION, false, false, 0};
    const uint8_t digest[32] = {67,174,50,73,88,17,232,42,181,223,153,253,51,225,227,118,90,245,137,208,194,130,104,106,108,88,86,102,200,58,125,32};
    memcpy(settings.hash, digest, sizeof digest);
}

void sim_input(const char *s)
{
    if (!strcmp(s, "!stall")) {
        TaskHandle_t task = xTaskGetHandle("net");
        configASSERT(task);
        vTaskSuspend(task);
        stall_start = time_ms();
        atomic_store(&stopped, task);
        atomic_store(&opened, true);
        printf("GUARD network suspended with broker connected\n");
    }
    if (!strcmp(s, "!entry")) entry = true;
    if (!strcmp(s, "!noentry")) entry = false;
    if (!strcmp(s, "!motion")) motion = true;
    if (!strcmp(s, "!nomotion")) motion = false;
    if (!strcmp(s, "!lid")) lid = true;
    if (!strcmp(s, "!nolid")) lid = false;
    if (!strcmp(s, "!cut")) cut = true;
    if (!strcmp(s, "!nocut")) cut = false;
    if (!strcmp(s, "!aux")) aux = true;
    if (!strcmp(s, "!noaux")) aux = false;
    if (!strcmp(s, "!bus")) bus = true;
    if (!strcmp(s, "!nobus")) bus = false;
    if (!strcmp(s, "!flash")) flash = true;
    if (!strcmp(s, "!noflash")) flash = false;
    if (!strcmp(s, "!cold")) cold = true;
    if (!strcmp(s, "!nocold")) cold = false;
    if (!strcmp(s, "!outage")) outage = true;
    if (!strcmp(s, "!nooutage")) outage = false;
    if (!strcmp(s, "!sag")) sag = true;
    if (!strcmp(s, "!nosag")) sag = false;
    if (!strcmp(s, "!floor_mv")) floor_mv = true;
    if (!strcmp(s, "!nofloor_mv")) floor_mv = false;
    if (!strcmp(s, "!flat")) flat = true;
    if (!strcmp(s, "!noflat")) flat = false;
    if (!strcmp(s, "!crash")) abort();
    if (!strcmp(s, "!open")) atomic_store(&opened, true);
    if (!strcmp(s, "!close")) atomic_store(&opened, false);
    if (!strcmp(s, "!entry")) atomic_store(&entry, true);
}

Inputs scan(void)
{
    return (Inputs){.rail = 3300, .mv = {atomic_load(&opened) ? 1800 : 1200, atomic_load(&entry) ? 1800 : 1200, motion ? 1800 : 1200},
                    .aux_ok = !aux, .lid = lid, .bell_fault = cut};
}

void drive(const View *v)
{
    static int state = -1;
    int value = v->tx*10000 + v->aux*1000 + v->mode * 100 + v->bell * 10 + v->gate;
    if (state != value) {
        printf("GUARD %llu ms %s bell=%d gate=%d trigger=%u tx=%u aux=%u\n", time_ms(),
               mode_name(v->mode), v->bell, v->gate, v->trigger, v->tx, v->aux);
        fflush(stdout);
        state = value;
    }
}

static uint8_t registers[0x50] = {
    [0x09] = 5, [0x17] = 0x7a, [0x0a] = 0x40, [0x0f] = 0x20, [0x11] = 0x40, [0x14] = 6,
    [0x1b] = 9, [0x1d] = 1, [0x35] = 0x3a, 0x98, [0x3b] = 0x1f, 0x40,
    0x1f, 0x40, 0x02, 0x30
};
static uint64_t done;
void bus_init(void) {}
void bus_reset(void) {}

bool bus_read(int addr, uint8_t reg, uint8_t *data, size_t len)
{
    if (bus) return false;
    registers[0x1b] = outage ? 0 : 9;
    registers[0x3f] = 2;
    registers[0x40] = cold ? 224 : 48;
    int bat = flat ? 6100 : sag ? 6550 : 8000;
    int sys = floor_mv ? 5700 : bat;
    registers[0x3b] = bat>>8;
    registers[0x3c] = bat;
    registers[0x3d] = sys>>8;
    registers[0x3e] = sys;
    if (addr == 8) {
        data[0] = reg ? 0x48 : 0x44;
        return true;
    }
    if (time_ms() >= done) registers[0x2e] &= ~128;
    memcpy(data, registers+reg, len);
    return true;
}

bool bq_write(uint8_t *buf, size_t len)
{
    memcpy(registers+buf[0], buf+1, len-1);
    if (buf[0] == 0x2e) done = time_ms()+144;
    if (buf[0] == 0x10) registers[0x10] &= ~8;
    if (registers[0x0f] & 32) {
        configASSERT(registers[1] == 3 && registers[2] == 62 && (registers[4] == 60 || registers[4] == 12));
        configASSERT(registers[7] == 145 && registers[5] == 106);
        configASSERT((registers[9] & 0x60) == 0x20 && registers[0x17] == 0xd2);
    }
    return true;
}

void radio_task(void *arg)
{
    (void)arg;
    for (;;) {
        Event e;
        if (time_ms() > 6000 && fallback() && pending(&e)) {
            printf("RADIO fake confirmed %s %lu\n", reason_name(e.reason), (unsigned long)e.seq);
            fflush(stdout);
            delivery(e.seq);
            if (e.reason == TRIGGER && atomic_load(&stopped)) {
                configASSERT(snapshot().rescue);
                printf("RADIO guard fallback after %llu ms\n", time_ms()-stall_start);
                fflush(stdout);
                pause_ms(100);
                vTaskResume(atomic_exchange(&stopped, NULL));
            }
        }
        pause_ms(250);
    }
}

void sim_network(void)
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
    esp_eth_handle_t eth;
    ESP_ERROR_CHECK(esp_eth_driver_install(&cfg, &eth));
    ESP_ERROR_CHECK(esp_netif_attach(iface, esp_eth_new_netif_glue(eth)));
    ESP_ERROR_CHECK(esp_eth_start(eth));
}
