// Wi-Fi: off unless somebody has set it up. One small page and /values for a home system.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "logic.h"

typedef struct { char ssid[33], password[65]; uint16_t altitude; float offset; } settings_t;
typedef struct { reading_t r; bool valid; uint32_t age_s; } status_t;
typedef enum { RADIO_OFF, RADIO_STATION, RADIO_SETUP } radio_mode_t;

void radio_init(void);
void radio_want(radio_mode_t m);
radio_mode_t radio_wanted(void);        // goes back from RADIO_SETUP by itself after five minutes
bool radio_is_off(void);

// what the radio needs from the rest (main.c)
bool air_take(uint32_t wait_ms);        // asks for the sensor to be stopped; true once sending is allowed
void air_give(void);
void status_get(status_t *out);
void settings_get(settings_t *out);
bool settings_set(const settings_t *in);
