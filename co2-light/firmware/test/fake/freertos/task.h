#pragma once
#include <stdint.h>
typedef uint32_t TickType_t;
void vTaskDelay(uint32_t ms);
TickType_t xTaskGetTickCount(void);
static inline int xTaskCreate(void (*f)(void *), const char *n, uint32_t stack, void *a, int p, void *h) { (void)f; (void)n; (void)stack; (void)a; (void)p; (void)h; return 1; }
