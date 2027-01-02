#include "sync_state.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#define US_PER_SECOND 1000000LL
#define NEVER         (-1)

static const char* TAG = "sync_state";

static volatile sync_state_t s_state = SYNC_STATE_CONNECTING;
static char s_message[SYNC_MESSAGE_SIZE];
static char s_new_message[SYNC_MESSAGE_SIZE];
static volatile int s_downloaded_count;
static volatile int s_download_count;
static volatile bool s_is_drive_full;
static volatile int64_t s_synced_at_us = NEVER;

// Makes sure that nobody reads the message while it changes.
static SemaphoreHandle_t s_lock;

static bool is_problem(sync_state_t state)
{
    return state == SYNC_STATE_NO_ANSWER || state == SYNC_STATE_REMOVED ||
           state == SYNC_STATE_OFFLINE || state == SYNC_STATE_FAILED;
}

void sync_state_start(void)
{
    s_lock = xSemaphoreCreateMutex();
}

void sync_state_set(sync_state_t state, const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);

    xSemaphoreTake(s_lock, portMAX_DELAY);
    vsnprintf(s_new_message, sizeof(s_new_message), format, arguments);

    // The stick syncs every minute, so only log what is new.
    if (state != s_state || strcmp(s_new_message, s_message) != 0)
    {
        esp_log_level_t level = is_problem(state) ? ESP_LOG_WARN : ESP_LOG_INFO;
        ESP_LOG_LEVEL(level, TAG, "%s", s_new_message);
    }

    s_state = state;
    strcpy(s_message, s_new_message);
    xSemaphoreGive(s_lock);

    va_end(arguments);
}

void sync_state_set_download_count(int total_count)
{
    s_downloaded_count = 0;
    s_download_count = total_count;
}

void sync_state_add_download(void)
{
    s_downloaded_count = s_downloaded_count + 1;
}

void sync_state_set_drive_full(bool is_full)
{
    s_is_drive_full = is_full;
}

void sync_state_set_synced(void)
{
    s_synced_at_us = esp_timer_get_time();
}

void sync_get_download_progress(int* done_count, int* total_count)
{
    *done_count = s_downloaded_count;
    *total_count = s_download_count;
}

bool sync_is_drive_full(void)
{
    return s_is_drive_full;
}

int sync_get_seconds_since_sync(void)
{
    if (s_synced_at_us == NEVER)
    {
        return -1;
    }

    return (int)((esp_timer_get_time() - s_synced_at_us) / US_PER_SECOND);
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
