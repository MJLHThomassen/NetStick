#include "sync_state.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

static const char* TAG = "sync_state";

static volatile sync_state_t s_state = SYNC_STATE_CONNECTING;
static char s_message[SYNC_MESSAGE_SIZE];

// Makes sure that nobody reads the message while it changes.
static SemaphoreHandle_t s_lock;

void sync_state_start(void)
{
    s_lock = xSemaphoreCreateMutex();
}

void sync_state_set(sync_state_t state, const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);

    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_state = state;
    vsnprintf(s_message, sizeof(s_message), format, arguments);
    ESP_LOGI(TAG, "%s", s_message);
    xSemaphoreGive(s_lock);

    va_end(arguments);
}

sync_state_t sync_get_state(void)
{
    return s_state;
}

sync_state_t sync_get_message(char* message, size_t size)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    sync_state_t state = s_state;
    strlcpy(message, s_message, size);
    xSemaphoreGive(s_lock);

    return state;
}
