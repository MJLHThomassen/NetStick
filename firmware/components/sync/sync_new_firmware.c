#include "sync_new_firmware.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cJSON.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "server_client.h"
#include "sync_new_firmware_task.h"

#define PATH           "/api/device/firmware"
#define US_PER_SECOND  1000000LL
#define CHECK_EVERY_S  (24 * 60 * 60)
#define MIN_PAUSE_S    120 // the server doesn't look on GitHub more often
#define CHECK_WAIT_S   10  // the server asks GitHub first
#define INSTALL_WAIT_S 60  // the server gets the firmware from GitHub first
#define START_WAIT_S   60  // the server sends the task right after it has the firmware
#define ANSWER_SIZE    8192
#define JSON_SIZE      64

static const char* TAG = "sync_new_firmware";

typedef struct answer_s
{
    size_t length;
    char text[ANSWER_SIZE];
} answer_t;

// The web page, the screen and the sync task use these. Only use them between lock() and unlock().
static SemaphoreHandle_t s_lock;
static sync_new_firmware_t s_firmware;
static char* s_answer; // the JSON from the server, or NULL
static bool s_is_check_needed = true;
static bool s_is_install_needed;
static int64_t s_checked_at_us;
static int64_t s_installed_at_us; // when the server was asked to install

static void lock(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
}

static void unlock(void)
{
    xSemaphoreGive(s_lock);
}

static bool was_checked_in_last(int seconds)
{
    return s_checked_at_us > 0 && esp_timer_get_time() - s_checked_at_us < seconds * US_PER_SECOND;
}

// ---- Ask the server

/**
 * @brief Keep the answer. Stops if it is too long.
 */
static bool receive_answer(void* argument, const char* data, size_t size)
{
    answer_t* answer = argument;
    if (size >= sizeof(answer->text) - answer->length)
    {
        return false;
    }

    memcpy(&answer->text[answer->length], data, size);
    answer->length += size;
    answer->text[answer->length] = '\0';
    return true;
}

/**
 * @brief Remember the answer of the server.
 *
 * @param[in] text The JSON, or "" if there is no new firmware
 */
static void save_answer(const char* text)
{
    cJSON* json = cJSON_Parse(text);
    const char* version = cJSON_GetStringValue(cJSON_GetObjectItem(json, "version"));
    bool is_new = version != NULL && strlen(version) < sizeof(s_firmware.version);

    lock();
    if (!is_new || strcmp(version, s_firmware.version) != 0)
    {
        s_firmware.error[0] = '\0'; // it was about another version
    }
    strlcpy(s_firmware.version, is_new ? version : "", sizeof(s_firmware.version));
    free(s_answer);
    s_answer = is_new ? strdup(text) : NULL;
    unlock();

    ESP_LOGI(TAG, "new firmware: %s", is_new ? version : "none");
    cJSON_Delete(json);
}

static void check(void)
{
    answer_t* answer = calloc(1, sizeof(*answer));
    if (answer == NULL)
    {
        return;
    }

    const server_client_request_t request = {
        .path = PATH,
        .expected_status = SERVER_CLIENT_OK,
        .receive = receive_answer,
        .argument = answer,
        .wait_seconds = CHECK_WAIT_S,
    };
    int status = server_client_send(&request);

    if (status == SERVER_CLIENT_OK || status == SERVER_CLIENT_NO_CONTENT)
    {
        save_answer(answer->text);
    }
    free(answer);

    // Without an answer, try again after the next sync.
    if (status != SERVER_CLIENT_NO_ANSWER)
    {
        lock();
        s_is_check_needed = false;
        s_checked_at_us = esp_timer_get_time();
        unlock();
    }
}

static void install(const char* version)
{
    char json[JSON_SIZE];
    snprintf(json, sizeof(json), "{\"version\":\"%s\"}", version);

    const server_client_request_t request = {
        .path = PATH,
        .json = json,
        .expected_status = SERVER_CLIENT_NO_CONTENT,
        .wait_seconds = INSTALL_WAIT_S,
    };

    int status = server_client_send(&request);
    s_installed_at_us = esp_timer_get_time();

    if (status != SERVER_CLIENT_NO_CONTENT)
    {
        sync_new_firmware_set_error(server_client_get_error());
        lock();
        s_is_check_needed = true; // maybe there is a newer version now
        unlock();
    }
}

// ---- Functions for the sync task

void sync_new_firmware_prepare(void)
{
    s_lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_lock != NULL ? ESP_OK : ESP_ERR_NO_MEM);
}

void sync_new_firmware_run(void)
{
    char version[SETTINGS_FIRMWARE_VERSION_SIZE];

    lock();
    bool is_install_needed = s_is_install_needed;
    bool is_check_needed = s_is_check_needed || !was_checked_in_last(CHECK_EVERY_S);
    s_is_install_needed = false;
    if (!is_install_needed &&
        esp_timer_get_time() - s_installed_at_us > START_WAIT_S * US_PER_SECOND)
    {
        s_firmware.is_starting = false; // the server didn't send the task
    }
    strlcpy(version, s_firmware.version, sizeof(version));
    unlock();

    if (is_install_needed)
    {
        install(version);
    }
    else if (is_check_needed)
    {
        check();
    }
}

void sync_new_firmware_set_error(const char* message)
{
    lock();
    s_firmware.is_starting = false;
    strlcpy(s_firmware.error, message, sizeof(s_firmware.error));
    unlock();
}

void sync_new_firmware_reset(void)
{
    lock();
    s_firmware = (sync_new_firmware_t){0};
    free(s_answer);
    s_answer = NULL;
    s_is_check_needed = true;
    s_is_install_needed = false;
    unlock();
}

// ---- Functions for other components

void sync_new_firmware_get(sync_new_firmware_t* firmware)
{
    lock();
    *firmware = s_firmware;
    unlock();
}

char* sync_new_firmware_copy_answer(void)
{
    lock();
    char* copy = s_answer != NULL ? strdup(s_answer) : NULL;
    unlock();
    return copy;
}

void sync_new_firmware_check(void)
{
    lock();
    bool is_needed = !was_checked_in_last(MIN_PAUSE_S);
    s_is_check_needed = s_is_check_needed || is_needed;
    unlock();

    if (is_needed)
    {
        sync_wake();
    }
}

bool sync_new_firmware_install(const char* version)
{
    lock();
    bool ok = version[0] != '\0' && strcmp(version, s_firmware.version) == 0;
    if (ok)
    {
        s_is_install_needed = true;
        s_firmware.is_starting = true;
        s_firmware.error[0] = '\0';
    }
    unlock();

    if (ok)
    {
        sync_wake();
    }
    return ok;
}
