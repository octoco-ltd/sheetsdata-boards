#pragma once
#include <stdio.h>
extern int loud;
#define SAY(t, ...) do { if (loud) { printf("   %s: ", t); printf(__VA_ARGS__); puts(""); } } while (0)
#define ESP_LOGI(t, ...) SAY(t, __VA_ARGS__)
#define ESP_LOGW(t, ...) SAY(t, __VA_ARGS__)
#define ESP_LOGE(t, ...) SAY(t, __VA_ARGS__)
