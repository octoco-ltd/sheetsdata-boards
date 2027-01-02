#pragma once
#include "esp_err.h"
typedef struct fake_line *rmt_channel_handle_t;
typedef struct fake_bits *rmt_encoder_handle_t;
#define RMT_CLK_SRC_DEFAULT 0
typedef struct { int gpio_num, clk_src; uint32_t resolution_hz; size_t mem_block_symbols, trans_queue_depth; } rmt_tx_channel_config_t;
typedef struct { unsigned duration0, level0, duration1, level1; } rmt_symbol_word_t;
typedef struct { rmt_symbol_word_t bit0, bit1; struct { uint32_t msb_first : 1; } flags; } rmt_bytes_encoder_config_t;
typedef struct { int loop_count; struct { uint32_t eot_level : 1; } flags; } rmt_transmit_config_t;
esp_err_t rmt_new_tx_channel(const rmt_tx_channel_config_t *c, rmt_channel_handle_t *l);
esp_err_t rmt_new_bytes_encoder(const rmt_bytes_encoder_config_t *c, rmt_encoder_handle_t *e);
esp_err_t rmt_enable(rmt_channel_handle_t l);
esp_err_t rmt_transmit(rmt_channel_handle_t l, rmt_encoder_handle_t e, const void *b, size_t n, const rmt_transmit_config_t *c);
esp_err_t rmt_tx_wait_all_done(rmt_channel_handle_t l, int ms);
