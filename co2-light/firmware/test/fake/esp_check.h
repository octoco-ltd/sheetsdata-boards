#pragma once
#include "esp_err.h"
#define ESP_RETURN_ON_ERROR(x, tag, ...) do { const esp_err_t e_ = (x); if (e_ != ESP_OK) { ESP_LOGE(tag, __VA_ARGS__); return e_; } } while (0)
