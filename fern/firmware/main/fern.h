#pragma once
#include "rules.h"

typedef struct {
    Cycle cycle;
    Sample latest;
    uint64_t sync_after;
    uint8_t bssid[6], channel;
} Retained;

void watch_key(bool locked);
void finish_setup_key(Cycle *c);
uint64_t now_ms(void);
void delay_ms(unsigned ms);
void pins_init(void);
bool read_cable(void);
void usb_enable(bool enable);
Gesture gesture(Cycle *c, bool wake);
bool key_pending(const Cycle *c);
bool key_used(void);
void blink(unsigned count);
bool restore(Retained *r);
void sleep_if_idle(Retained *r, Power p, bool fault);

bool load_settings(Settings *s);
bool store_settings(const Settings *s);
bool setup_key(char key[17]);
int corrected_mv(int pin);

int read_battery(void);
Probe read_probe(bool resistive, int *mv);
void measure(Sample *s, const Settings *cfg, bool power_ok);

bool start_ap(const char *name, const char *key);
void radio_off(void);
bool publish(Retained *r, const Settings *cfg, const char *id);
bool setup(Cycle *c, Settings *cfg, const char *ap);
