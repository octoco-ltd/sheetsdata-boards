#pragma once
#include "FreeRTOS.h"
TickType_t xTaskGetTickCount(void);
void xTaskDelayUntil(TickType_t *wake, TickType_t ticks);
