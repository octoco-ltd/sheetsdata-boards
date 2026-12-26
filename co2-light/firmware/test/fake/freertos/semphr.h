#pragma once
typedef int SemaphoreHandle_t;
static inline SemaphoreHandle_t xSemaphoreCreateMutex(void) { return 1; }
#define xSemaphoreTake(l, t) ((void)(l), (void)(t))
#define xSemaphoreGive(l) ((void)(l))
