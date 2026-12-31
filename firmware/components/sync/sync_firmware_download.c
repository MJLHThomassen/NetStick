#include "sync_firmware_download.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sdkconfig.h>

#include "firmware_update.h"
#include "github_client.h"
#include "server_client.h"
#include "storage.h"

#define MAX_ATTEMPTS      4
#define RETRY_DELAY_MS    3000
#define PATH_SIZE         128
#define PROGRESS_SIZE     40
#define PROGRESS_EVERY_US (5 * 1000000LL)

typedef enum result_e
{
    RESULT_OK,
    RESULT_LOST,    // the connection was lost. Try again.
    RESULT_MISSING, // GitHub doesn't have the file
    RESULT_FAILED,  // the stick can't write it
    RESULT_DAMAGED,
} result_t;

// The dashboard shows how far the download is.
static const char* s_task_id; // or "" if the server doesn't have to know
static int64_t s_progress_at_us;

// ---- Tell the server how far it is

static void send_progress(void)
{
    char path[PATH_SIZE];
    char json[PROGRESS_SIZE];
    snprintf(path, sizeof(path), "/api/device/tasks/%s/progress", s_task_id);
    snprintf(
        json, sizeof(json), "{\"bytesDone\":%" PRIu32 "}", firmware_update_image_get_written()
    );

    const server_client_request_t request = {
        .path = path,
        .json = json,
        .expected_status = SERVER_CLIENT_NO_CONTENT,
    };
    if (server_client_send(&request) == SERVER_CLIENT_NO_ANSWER)
    {
        s_task_id = ""; // don't wait for the server again, the download is more important
    }
}

static void send_progress_if_needed(void)
{
    int64_t now_us = esp_timer_get_time();
    if (s_task_id[0] != '\0' && now_us - s_progress_at_us >= PROGRESS_EVERY_US)
    {
        send_progress();
        s_progress_at_us = esp_timer_get_time();
    }
}

// ---- Download

static bool receive(void* argument, const char* data, size_t size)
{
    if (!firmware_update_image_write(data, size))
    {
        return false;
    }

    send_progress_if_needed();
    return true;
}

/**
 * @brief Download the part that is still missing.
 */
static result_t download_part(const firmware_update_image_t* image, uint32_t start)
{
    char path[PATH_SIZE];
    snprintf(
        path,
        sizeof(path),
        "download/firmware-v%s/netstick-%s-update.bin",
        image->version,
        CONFIG_NETSTICK_BOARD_ID
    );

    const github_client_request_t request = {
        .path = path,
        .start = start,
        .receive = receive,
    };

    switch (github_client_download(&request))
    {
        case GITHUB_CLIENT_OK:
        case GITHUB_CLIENT_PARTIAL:
            return RESULT_OK;

        case GITHUB_CLIENT_NO_ANSWER:
            return RESULT_LOST;

        default:
            return RESULT_MISSING;
    }
}

static result_t try_download(const firmware_update_image_t* image)
{
    uint32_t written;
    if (!firmware_update_image_open(image, &written))
    {
        return RESULT_FAILED;
    }

    result_t result = written < image->size ? download_part(image, written) : RESULT_OK;
    if (result != RESULT_OK)
    {
        return result;
    }

    return firmware_update_image_finish() ? RESULT_OK : RESULT_DAMAGED;
}

static result_t download(const firmware_update_image_t* image)
{
    // After a power cut, it can already be there.
    if (firmware_update_image_is_complete(image))
    {
        return RESULT_OK;
    }

    // The secure connection to GitHub needs a lot of memory.
    server_client_close();

    result_t result = try_download(image);
    for (int attempt = 1; attempt < MAX_ATTEMPTS && result == RESULT_LOST; attempt++)
    {
        vTaskDelay(pdMS_TO_TICKS(RETRY_DELAY_MS));
        result = try_download(image);
    }
    return result;
}

static const char* get_message(result_t result)
{
    switch (result)
    {
        case RESULT_OK:
            return NULL;
        case RESULT_LOST:
            return "The stick can't reach GitHub.";
        case RESULT_MISSING:
            return "GitHub doesn't have this firmware.";
        case RESULT_DAMAGED:
            return "The new firmware arrived damaged.";
        default:
            return "The stick can't write the new firmware.";
    }
}

const char* sync_firmware_download(const firmware_update_image_t* image, const char* id)
{
    const char* message = firmware_update_image_check(image);
    if (message == NULL && !storage_is_ok())
    {
        message = "The stick can't read its drive.";
    }
    if (message != NULL)
    {
        return message;
    }

    s_task_id = id;
    s_progress_at_us = 0;
    firmware_update_set_loading(image->version);

    message = get_message(download(image));
    if (message != NULL)
    {
        firmware_update_clear();
        return message;
    }

    return firmware_update_set_ready(id, image->version) ? NULL : "The stick can't save this.";
}
