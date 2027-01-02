#include "sync_send.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "sync_send_task.h"
#include "sync_upload.h"

#define URL_START    "/api/device/files?path="
#define URL_REPLACE  "&replace=1"
#define ENCODED_SIZE (SYNC_OWN_CHANGE_PATH_SIZE * 3) // "%2F" is three letters
#define URL_SIZE     (sizeof(URL_START) + ENCODED_SIZE + sizeof(URL_REPLACE))
#define MAX_TRIES    3

// The web page and the sync task both use these. Only use them between lock() and unlock().
static SemaphoreHandle_t s_lock;
static sync_send_state_t s_state;
static sync_send_info_t s_info;
static bool s_can_replace;
static int s_try_count;

/**
 * @brief Write a path so that it can be a part of an address. "a b" becomes "a%20b".
 */
static void encode_path(const char* path, char* encoded)
{
    for (; *path != '\0'; path++)
    {
        const unsigned char letter = (unsigned char)*path;
        bool is_simple = letter < 0x80 && (isalnum(letter) || strchr("-_.~", letter) != NULL);
        encoded += sprintf(encoded, is_simple ? "%c" : "%%%02X", letter);
    }

    *encoded = '\0';
}

static void make_url(const char* path, bool can_replace, char* url)
{
    char encoded[ENCODED_SIZE];
    encode_path(path, encoded);
    snprintf(url, URL_SIZE, URL_START "%s%s", encoded, can_replace ? URL_REPLACE : "");
}

static void set_progress(uint32_t sent_bytes, uint32_t total_bytes)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_info.sent_bytes = sent_bytes;
    s_info.total_bytes = total_bytes;
    xSemaphoreGive(s_lock);
}

static void set_failed(const char* message, bool exists)
{
    s_state = SYNC_SEND_STATE_FAILED;
    s_info.exists = exists;
    strlcpy(s_info.message, message, sizeof(s_info.message));
}

/**
 * @brief Save the result, or decide to try again.
 */
static void handle_result(sync_upload_result_t result, const char* message)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);

    s_state = SYNC_SEND_STATE_WAITING;
    s_try_count += result == SYNC_UPLOAD_LOST ? 1 : 0;

    if (result == SYNC_UPLOAD_OK)
    {
        s_state = SYNC_SEND_STATE_DONE;
    }
    else if (result != SYNC_UPLOAD_BUSY && (result != SYNC_UPLOAD_LOST || s_try_count == MAX_TRIES))
    {
        set_failed(message, result == SYNC_UPLOAD_EXISTS);
    }

    xSemaphoreGive(s_lock);
}

void sync_send_prepare(void)
{
    s_lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_lock != NULL ? ESP_OK : ESP_ERR_NO_MEM);
}

bool sync_send_start(const char* path, bool can_replace)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool is_busy = s_state == SYNC_SEND_STATE_WAITING || s_state == SYNC_SEND_STATE_SENDING;
    bool ok = !is_busy && strlen(path) < sizeof(s_info.path);

    if (ok)
    {
        s_info = (sync_send_info_t){0};
        strlcpy(s_info.path, path, sizeof(s_info.path));
        s_can_replace = can_replace;
        s_try_count = 0;
        s_state = SYNC_SEND_STATE_WAITING;
    }
    xSemaphoreGive(s_lock);

    if (ok)
    {
        sync_run_now();
    }
    return ok;
}

sync_send_state_t sync_send_get(sync_send_info_t* info)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    *info = s_info;
    sync_send_state_t state = s_state;
    xSemaphoreGive(s_lock);
    return state;
}

bool sync_send_is_waiting(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool is_waiting = s_state == SYNC_SEND_STATE_WAITING;
    xSemaphoreGive(s_lock);
    return is_waiting;
}

void sync_send_give_up(const char* message)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (s_state == SYNC_SEND_STATE_WAITING)
    {
        set_failed(message, false);
    }
    xSemaphoreGive(s_lock);
}

bool sync_send_run(void)
{
    if (!sync_send_is_waiting())
    {
        return false;
    }

    char path[SYNC_OWN_CHANGE_PATH_SIZE];
    char url[URL_SIZE];

    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_state = SYNC_SEND_STATE_SENDING;
    strlcpy(path, s_info.path, sizeof(path));
    make_url(path, s_can_replace, url);
    xSemaphoreGive(s_lock);

    char message[SYNC_MESSAGE_SIZE];
    sync_upload_result_t result = sync_upload_run(path, url, set_progress, message);
    handle_result(result, message);
    return result == SYNC_UPLOAD_OK;
}
