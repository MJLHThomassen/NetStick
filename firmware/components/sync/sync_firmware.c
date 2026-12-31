#include "sync_firmware.h"

#include <stdio.h>
#include <string.h>

#include <esp_log.h>

#include "firmware_update.h"
#include "server_client.h"
#include "sync.h"
#include "sync_new_firmware_task.h"
#include "sync_task_answer.h"
#include "usb_drive.h"

#define URL_SIZE       96
#define NEEDED_IDLE_MS (60 * 1000) // a restart takes longer than an update of the files

static const char* TAG = "sync_firmware";

/**
 * @brief Ask the server if the user still wants the update.
 *
 * @return The HTTP status code. SERVER_CLIENT_NO_CONTENT means yes, SERVER_CLIENT_NOT_FOUND no.
 */
static int request_start(const char* id)
{
    char url[URL_SIZE];
    snprintf(url, sizeof(url), "/api/device/tasks/%s/start", id);

    const server_client_request_t request = {
        .path = url,
        .json = "{}",
        .expected_status = SERVER_CLIENT_NO_CONTENT,
    };
    return server_client_send(&request);
}

/**
 * @brief Install an update that the user started on the web page of the stick.
 */
static void start_own_update(void)
{
    const char* problem = firmware_update_install();
    if (problem != NULL)
    {
        sync_new_firmware_set_error(problem);
    }
}

/**
 * @brief Install an update that the user started in the dashboard.
 */
static void start_task(const char* id)
{
    switch (request_start(id))
    {
        case SERVER_CLIENT_NO_CONTENT:
            break;

        case SERVER_CLIENT_NOT_FOUND:
            ESP_LOGI(TAG, "the user cancelled the update");
            firmware_update_clear();
            return;

        default:
            return; // try again later
    }

    server_client_close();
    const char* problem = firmware_update_install();
    sync_task_answer_send(id, problem);
}

static void start_update(const char* id, bool is_own)
{
    if (is_own)
    {
        start_own_update();
    }
    else
    {
        start_task(id);
    }
}

static bool is_quiet(void)
{
    // Files come first. This state means that there are new ones.
    return sync_get_state() != SYNC_STATE_WAITING && usb_drive_get_idle_ms() >= NEEDED_IDLE_MS;
}

/**
 * @brief Tell the user that the old firmware started again.
 */
static void report_failure(const char* id, bool is_own)
{
    char message[SETTINGS_FIRMWARE_ERROR_SIZE];
    firmware_update_get_error(message, sizeof(message));

    if (is_own || sync_task_answer_send(id, message) != SERVER_CLIENT_NO_ANSWER)
    {
        sync_new_firmware_set_error(message);
        firmware_update_clear();
    }
}

void sync_firmware_run(bool has_server)
{
    char id[SETTINGS_FIRMWARE_TASK_SIZE];
    firmware_update_get_task(id);
    bool is_own = id[0] == '\0';

    // Without its server, the stick can't ask if the user still wants the update.
    if (!is_own && !has_server)
    {
        return;
    }

    switch (firmware_update_get_state())
    {
        case FIRMWARE_UPDATE_READY:
            if (is_quiet())
            {
                start_update(id, is_own);
            }
            break;

        case FIRMWARE_UPDATE_FAILED:
            report_failure(id, is_own);
            break;

        default:
            break;
    }
}
