#include "sync_tasks.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cJSON.h>
#include <esp_log.h>
#include <esp_timer.h>

#include "server_client.h"
#include "storage.h"
#include "sync.h"
#include "sync_change_settings.h"
#include "sync_firmware.h"
#include "sync_task_answer.h"
#include "sync_upload.h"
#include "web_page.h"

#define US_PER_SECOND      1000000LL
#define MAX_WAIT_S         25   // the server doesn't wait longer
#define WAIT_AFTER_ERROR_S 3600 // an older server doesn't know this request
#define ANSWER_SIZE        8192
#define MAX_LOST_COUNT     3
#define DONT_UNDERSTAND    "The stick doesn't understand this. Update the firmware."

static const char* TAG = "sync_tasks";

/**
 * @brief The answer with the tasks.
 */
typedef struct tasks_answer_s
{
    size_t length;
    char text[ANSWER_SIZE];
} tasks_answer_t;

static int64_t s_retry_at_us;
static char s_lost_id[SYNC_TASK_ID_SIZE]; // the task where the connection was lost
static int s_lost_count;

// ---- Send a file

/**
 * @brief Count how many times the connection was lost for the same file.
 */
static bool is_lost_too_often(const char* id)
{
    if (strcmp(id, s_lost_id) != 0)
    {
        strlcpy(s_lost_id, id, sizeof(s_lost_id));
        s_lost_count = 0;
    }

    s_lost_count++;
    return s_lost_count >= MAX_LOST_COUNT;
}

static void do_send_file(const char* id, const cJSON* task)
{
    char url_path[SYNC_TASK_ANSWER_URL_SIZE];
    sync_task_answer_make_url(id, url_path);

    const char* path = cJSON_GetStringValue(cJSON_GetObjectItem(task, "path"));
    if (path == NULL)
    {
        sync_task_answer_send(id, DONT_UNDERSTAND);
        return;
    }

    char message[SYNC_MESSAGE_SIZE];
    sync_upload_result_t result = sync_upload_run(path, url_path, NULL, message);

    switch (result)
    {
        case SYNC_UPLOAD_OK:
        case SYNC_UPLOAD_BUSY: // the server sends the task again
            break;

        case SYNC_UPLOAD_LOST:
            if (is_lost_too_often(id))
            {
                sync_task_answer_send(id, message);
            }
            break;

        default:
            sync_task_answer_send(id, message);
            break;
    }
}

// ---- Change the settings

static void do_settings(const char* id, const cJSON* task)
{
    bool needs_restart = false;
    const char* problem = sync_change_settings(task, &needs_restart);
    sync_task_answer_send(id, problem);

    if (needs_restart)
    {
        server_client_close();
        storage_restart_when_safe();
    }
}

// ---- Update the firmware

static void do_install_firmware(const char* id, const cJSON* task)
{
    const char* message = NULL;

    switch (sync_firmware_download(task, &message))
    {
        case SYNC_FIRMWARE_READY:
            sync_task_answer_send(id, NULL);
            break;

        case SYNC_FIRMWARE_FAILED:
            sync_task_answer_send(id, message);
            break;

        case SYNC_FIRMWARE_LOST:
            break; // the server sends the task again
    }
}

// ---- Open the web page of the stick

/**
 * @brief Remember the code of a browser that comes from the dashboard.
 */
static void do_open_page(const char* id, const cJSON* task)
{
    const char* code = cJSON_GetStringValue(cJSON_GetObjectItem(task, "code"));
    bool ok = code != NULL && web_page_allow_code(code);
    sync_task_answer_send(id, ok ? NULL : DONT_UNDERSTAND);
}

// ---- All tasks

static void do_task(const cJSON* task)
{
    const char* id = cJSON_GetStringValue(cJSON_GetObjectItem(task, "id"));
    const char* type = cJSON_GetStringValue(cJSON_GetObjectItem(task, "type"));
    if (id == NULL || type == NULL || strlen(id) >= SYNC_TASK_ID_SIZE)
    {
        return;
    }

    ESP_LOGI(TAG, "task %s: %s", id, type);

    if (strcmp(type, "send-file") == 0)
    {
        do_send_file(id, task);
    }
    else if (strcmp(type, "settings") == 0)
    {
        do_settings(id, task);
    }
    else if (strcmp(type, "open-page") == 0)
    {
        do_open_page(id, task);
    }
    else if (strcmp(type, "install-firmware") == 0)
    {
        do_install_firmware(id, task);
    }
    else
    {
        sync_task_answer_send(id, "The stick can't do this yet. Update the firmware.");
    }
}

static void do_all_tasks(const char* text)
{
    cJSON* json = cJSON_Parse(text);
    const cJSON* task;
    cJSON_ArrayForEach(task, cJSON_GetObjectItem(json, "tasks"))
    {
        do_task(task);
    }
    cJSON_Delete(json);
}

/**
 * @brief Keep the answer. Stops if it is too long.
 */
static bool receive_answer(void* argument, const char* data, size_t size)
{
    tasks_answer_t* answer = argument;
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
 * @brief Send the request, and do the tasks in the answer.
 *
 * @return The HTTP status code
 */
static int request_tasks(int wait_seconds, bool (*should_stop)(void), tasks_answer_t* answer)
{
    char path[sizeof("/api/device/tasks?wait=") + 12];
    snprintf(path, sizeof(path), "/api/device/tasks?wait=%d", wait_seconds);

    const server_client_request_t request = {
        .path = path,
        .expected_status = SERVER_CLIENT_OK,
        .receive = receive_answer,
        .argument = answer,
        .wait_seconds = wait_seconds,
        .should_stop = should_stop,
    };
    int status = server_client_send(&request);

    if (status == SERVER_CLIENT_OK)
    {
        do_all_tasks(answer->text);
    }
    return status;
}

bool sync_tasks_run(int max_seconds, bool (*should_stop)(void))
{
    if (esp_timer_get_time() < s_retry_at_us)
    {
        return false;
    }

    tasks_answer_t* answer = calloc(1, sizeof(*answer));
    if (answer == NULL)
    {
        return false;
    }

    int wait_seconds = max_seconds < MAX_WAIT_S ? max_seconds : MAX_WAIT_S;
    int status = request_tasks(wait_seconds, should_stop, answer);
    free(answer);

    switch (status)
    {
        case SERVER_CLIENT_OK:
        case SERVER_CLIENT_NO_CONTENT:
        case SERVER_CLIENT_UNAUTHORIZED: // the next sync handles this
            return true;

        case SERVER_CLIENT_NO_ANSWER:
            return false;

        default:
            s_retry_at_us = esp_timer_get_time() + WAIT_AFTER_ERROR_S * US_PER_SECOND;
            return false;
    }
}

void sync_tasks_reset(void)
{
    s_retry_at_us = 0;
}
