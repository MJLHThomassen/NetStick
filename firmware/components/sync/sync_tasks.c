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
#include "sync_upload.h"
#include "web_page.h"

#define US_PER_SECOND      1000000LL
#define MAX_WAIT_S         25   // the server doesn't wait longer
#define WAIT_AFTER_ERROR_S 3600 // an older server doesn't know this request
#define ANSWER_SIZE        8192
#define ID_SIZE            33
#define URL_SIZE           (sizeof("/api/device/tasks/") + ID_SIZE)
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
static char s_lost_id[ID_SIZE]; // the task where the connection was lost
static int s_lost_count;

// ---- Tell the server the result

/**
 * @brief Tell the server that a task is done.
 *
 * @param[in] url_path The address of the task
 * @param[in] problem A message for the user, or NULL if it worked
 */
static void send_result(const char* url_path, const char* problem)
{
    cJSON* json = cJSON_CreateObject();
    if (problem != NULL)
    {
        cJSON_AddStringToObject(json, "error", problem);
    }
    char* text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (text == NULL)
    {
        return;
    }

    // If this fails, the server sends the task again.
    const server_client_request_t request = {
        .path = url_path,
        .json = text,
        .expected_status = SERVER_CLIENT_NO_CONTENT,
    };
    server_client_send(&request);
    cJSON_free(text);
}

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

static void do_send_file(const char* id, const char* url_path, const cJSON* task)
{
    const char* path = cJSON_GetStringValue(cJSON_GetObjectItem(task, "path"));
    if (path == NULL)
    {
        send_result(url_path, DONT_UNDERSTAND);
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
                send_result(url_path, message);
            }
            break;

        default:
            send_result(url_path, message);
            break;
    }
}

// ---- Change the settings

static void do_settings(const char* url_path, const cJSON* task)
{
    bool needs_restart = false;
    const char* problem = sync_change_settings(task, &needs_restart);
    send_result(url_path, problem);

    if (needs_restart)
    {
        server_client_close();
        storage_restart_when_safe();
    }
}

// ---- Open the web page of the stick

/**
 * @brief Remember the code of a browser that comes from the dashboard.
 */
static void do_open_page(const char* url_path, const cJSON* task)
{
    const char* code = cJSON_GetStringValue(cJSON_GetObjectItem(task, "code"));
    bool ok = code != NULL && web_page_allow_code(code);
    send_result(url_path, ok ? NULL : DONT_UNDERSTAND);
}

// ---- All tasks

static void do_task(const cJSON* task)
{
    const char* id = cJSON_GetStringValue(cJSON_GetObjectItem(task, "id"));
    const char* type = cJSON_GetStringValue(cJSON_GetObjectItem(task, "type"));
    if (id == NULL || type == NULL || strlen(id) >= ID_SIZE)
    {
        return;
    }

    char url_path[URL_SIZE];
    snprintf(url_path, sizeof(url_path), "/api/device/tasks/%s", id);
    ESP_LOGI(TAG, "task %s: %s", id, type);

    if (strcmp(type, "send-file") == 0)
    {
        do_send_file(id, url_path, task);
    }
    else if (strcmp(type, "settings") == 0)
    {
        do_settings(url_path, task);
    }
    else if (strcmp(type, "open-page") == 0)
    {
        do_open_page(url_path, task);
    }
    else
    {
        send_result(url_path, "The stick can't do this yet. Update the firmware.");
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
