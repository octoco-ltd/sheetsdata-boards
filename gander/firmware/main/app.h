#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include "rules.h"

typedef struct {
    bool lid, key, bell_fault, aux_ok;
    int rail, mv[NZONE];
} Inputs;
typedef struct {
    Budget budget;
    Sample sample;
    bool failed;
} Power;

extern Settings settings;
extern char unit_key[17], device[13];
uint64_t time_ms(void);
uint64_t logical_ms(void);
void pause_ms(unsigned ms);
View snapshot(void);
bool request(Action action);
void service_error(void);
// A part that will not come back by itself: 4 the LoRa radio, 5 the network.
void part_error(uint8_t which);
bool broker_online(void);
void delivery(uint32_t id);
bool pending(Event *e);
bool fallback(void);
void silent_radio(bool quiet);
bool can_transmit(void);
void start_network(void);
void start_web(void);
void expire_web(void);
void radio_task(void *arg);
void bus_init(void);
void bus_reset(void);
bool bus_read(int addr, uint8_t reg, uint8_t *data, size_t len);
bool bq_write(uint8_t *buf, size_t len);
// TLA2528 at 0x10, revision B only
bool ext_write(uint8_t reg, uint8_t value);
bool ext_read(uint8_t reg, uint8_t *value);
bool ext_adc(int channel, int *code);
bool board_known(void);
void board_learn(void);
void power_task(void *arg);
void post_power(Power p);
void board_init(void);
Inputs scan(void);
void drive(const View *v);
void key_release(void);
bool read_history(Event events[16]);
bool store_init(Journal *j);
void checkpoint(Journal *j);
void retain_journal(Journal *j);
bool radio_pending(Event *e, unsigned reported);
void hold_bell(void);
uint32_t committed(void);
bool write_data(const char *key, const void *data, size_t len);
bool read_data(const char *key, void *data, size_t len, bool *empty);
bool hash_code(Settings *s, const char *code);
Action authenticate_ha(char *body);
Action authenticate(char *body, uint32_t sender);
void usb_data(bool enabled);
void notify_network(void);
bool setup_save(char *body);
bool begin_test(void);
bool loop_alive(void);
bool radio_quiet(void);
bool setup_network(void);
int signal_dbm(void);

#ifdef GANDER_SIM
void sim_network(void);
void sim_input(const char *s);
#endif
#ifdef __cplusplus
}
#endif
