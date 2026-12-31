#include "sync_firmware.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "firmware_update.h"
#include "firmware_update_image.h"
#include "server_client.h"
#include "storage.h"
#include "sync.h"
#include "sync_new_firmware_task.h"
#include "sync_task_answer.h"
#include "usb_drive.h"

#define MAX_ATTEMPTS   4
#define RETRY_DELAY_MS 3000
#define URL_SIZE       96
#define RANGE_SIZE     32
#define NEEDED_IDLE_MS (60 * 1000) // a restart takes longer than an update of the files

static const char* TAG = "sync_firmware";

// ---- Download

/**
 * @brief Copy a text from the task.
 *
 * @return false if it is missing or too long
 */
static bool copy_text(const cJSON* task, const char* name, char* text, size_t size)
{
    const char* value = cJSON_GetStringValue(cJSON_GetObjectItem(task, name));
    return value != NULL && value[0] != '\0' && strlcpy(text, value, size) < size;
}

static bool parse_task(const cJSON* task, firmware_update_image_t* image)
{
    const cJSON* size = cJSON_GetObjectItem(task, "size");
    if (!cJSON_IsNumber(size) || size->valueint <= 0)
    {
        return false;
    }

    image->size = (uint32_t)size->valueint;
    return copy_text(task, "version", image->version, sizeof(image->version)) &&
           copy_text(task, "sha256", image->sha, sizeof(image->sha)) &&
           copy_text(task, "signature", image->signature, sizeof(image->signature));
}

static bool receive(void* argument, const char* data, size_t size)
{
    return firmware_update_image_write(data, size);
}

/**
 * @brief Download the part that is still missing.
 *
 * @return The HTTP status code, or SERVER_CLIENT_NO_ANSWER
 */
static int request_firmware(const firmware_update_image_t* image, uint32_t start)
{
    char url[URL_SIZE];
    char range[RANGE_SIZE];
    snprintf(url, sizeof(url), "/api/device/firmware/%s", image->sha);
    snprintf(range, sizeof(range), "bytes=%" PRIu32 "-", start);

    server_client_request_t request = {
        .path = url,
        .expected_status = SERVER_CLIENT_OK,
        .receive = receive,
    };

    if (start > 0)
    {
        request.header_name = "Range";
        request.header_value = range;
        request.expected_status = SERVER_CLIENT_PARTIAL;
    }

    return server_client_send(&request);
}

static sync_firmware_result_t try_download(
    const firmware_update_image_t* image, const char** message
)
{
    uint32_t written;
    if (!firmware_update_image_open(image, &written))
    {
        *message = "The stick can't write the new firmware.";
        return SYNC_FIRMWARE_FAILED;
    }

    int status = written < image->size ? request_firmware(image, written) : SERVER_CLIENT_OK;
    if (status == SERVER_CLIENT_NO_ANSWER)
    {
        return SYNC_FIRMWARE_LOST;
    }

    if (status != SERVER_CLIENT_OK && status != SERVER_CLIENT_PARTIAL)
    {
        *message = server_client_get_error();
        return SYNC_FIRMWARE_FAILED;
    }

    if (!firmware_update_image_finish())
    {
        *message = "The new firmware arrived damaged.";
        return SYNC_FIRMWARE_FAILED;
    }

    return SYNC_FIRMWARE_READY;
}

sync_firmware_result_t sync_firmware_download(const cJSON* task, const char** message)
{
    firmware_update_image_t image;
    *message = parse_task(task, &image) ? firmware_update_image_check(&image)
                                        : "The stick doesn't understand this update.";
    if (*message == NULL && !storage_is_ok())
    {
        *message = "The stick can't read its drive.";
    }
    if (*message != NULL)
    {
        return SYNC_FIRMWARE_FAILED;
    }

    firmware_update_set_loading(image.version);

    // After a power cut, it can already be there.
    sync_firmware_result_t result =
        firmware_update_image_is_complete(&image) ? SYNC_FIRMWARE_READY : SYNC_FIRMWARE_LOST;

    for (int attempt = 0; attempt < MAX_ATTEMPTS && result == SYNC_FIRMWARE_LOST; attempt++)
    {
        if (attempt > 0)
        {
            vTaskDelay(pdMS_TO_TICKS(RETRY_DELAY_MS));
        }
        result = try_download(&image, message);
    }

    const char* id = cJSON_GetStringValue(cJSON_GetObjectItem(task, "id"));
    if (result != SYNC_FIRMWARE_READY)
    {
        firmware_update_clear();
    }
    else if (!firmware_update_set_ready(id, image.version))
    {
        *message = "The stick can't save this.";
        return SYNC_FIRMWARE_FAILED;
    }

    return result;
}

// ---- Start the new firmware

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

static void start_if_quiet(const char* id)
{
    // Files come first. This state means that there are new ones.
    if (sync_get_state() == SYNC_STATE_WAITING || usb_drive_get_idle_ms() < NEEDED_IDLE_MS)
    {
        return;
    }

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

static void report_failure(const char* id)
{
    char message[SETTINGS_FIRMWARE_ERROR_SIZE];
    firmware_update_get_error(message, sizeof(message));

    int status = sync_task_answer_send(id, message);
    if (status != SERVER_CLIENT_NO_ANSWER)
    {
        sync_new_firmware_set_error(message);
        firmware_update_clear();
    }
}

void sync_firmware_run(void)
{
    char id[SETTINGS_FIRMWARE_TASK_SIZE];
    firmware_update_get_task(id);

    switch (firmware_update_get_state())
    {
        case FIRMWARE_UPDATE_READY:
            start_if_quiet(id);
            break;

        case FIRMWARE_UPDATE_CHECKING:
            firmware_update_confirm(); // the server answered, so everything works
            break;

        case FIRMWARE_UPDATE_FAILED:
            report_failure(id);
            break;

        default:
            break;
    }
}
