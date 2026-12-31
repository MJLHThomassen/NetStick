#pragma once

typedef const char* SemaphoreHandle_t;

#define xSemaphoreCreateMutex()     "lock"
#define xSemaphoreTake(LOCK, TICKS) ((void)(LOCK))
#define xSemaphoreGive(LOCK)        ((void)(LOCK))
