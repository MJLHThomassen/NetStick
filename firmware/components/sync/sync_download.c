#include "sync_download.h"

#include <inttypes.h>
#include <string.h>
#include <unistd.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "server_client.h"

#define MAX_ATTEMPTS   4
#define RETRY_DELAY_MS 2000
#define URL_SIZE       96
#define RANGE_SIZE     32

typedef enum download_result_e
{
    DOWNLOAD_COMPLETE,
    DOWNLOAD_TRY_AGAIN,
    DOWNLOAD_FAILED,
} download_result_t;

/**
 * @brief Ask the server for a file, or for the part that is still missing.
 *
 * @param[in] file The file
 * @param[in] start The number of bytes that the stick already has
 * @param[in] target Gets the data
 *
 * @return The HTTP status code
 */
static int request_file(const sync_file_t* file, uint32_t start, sync_download_target_t* target)
{
    char url[URL_SIZE];
    char range[RANGE_SIZE];
    snprintf(url, sizeof(url), "/api/device/files/%s", file->sha);
    snprintf(range, sizeof(range), "bytes=%" PRIu32 "-", start);

    server_client_request_t request = {
        .path = url,
        .expected_status = SERVER_CLIENT_OK,
        .receive = sync_download_receive,
        .argument = target,
    };

    if (start > 0)
    {
        request.header_name = "Range";
        request.header_value = range;
        request.expected_status = SERVER_CLIENT_PARTIAL;
    }

    return server_client_send(&request);
}

/**
 * @brief Try to download the file once.
 *
 * @param[in] file The file
 * @param[in,out] received The number of bytes that the stick already has
 * @param[out] error Gets the reason if it doesn't work
 */
static download_result_t try_download(
    const sync_file_t* file, uint32_t* received, sync_error_t* error
)
{
    const char* mode = *received > 0 ? "ab" : "wb"; // add to the file, or start again
    sync_download_target_t target = {
        .file = sync_file_open(SYNC_PATH_DOWNLOAD, mode),
        .room = file->size - *received,
    };
    if (target.file == NULL)
    {
        sync_error_set_write_failed(error);
        return DOWNLOAD_FAILED;
    }

    int status = request_file(file, *received, &target);
    sync_error_set(error, "%s", server_client_get_error());

    if (!sync_file_close(target.file))
    {
        sync_error_set_write_failed(error);
        return DOWNLOAD_FAILED;
    }

    *received = file->size - target.room;
    if (status == SERVER_CLIENT_NO_ANSWER)
    {
        return DOWNLOAD_TRY_AGAIN;
    }

    bool is_success = status == SERVER_CLIENT_OK || status == SERVER_CLIENT_PARTIAL;
    if (!is_success || *received != file->size)
    {
        return DOWNLOAD_FAILED; // the server refused, so trying again doesn't help
    }

    if (!sync_file_matches(SYNC_PATH_DOWNLOAD, file))
    {
        sync_error_set(error, "%s arrived damaged.", file->path);
        *received = 0;
        return DOWNLOAD_TRY_AGAIN;
    }

    return DOWNLOAD_COMPLETE;
}

bool sync_download_receive(void* argument, const char* data, size_t size)
{
    sync_download_target_t* target = argument;

    if (size > target->room)
    {
        return false;
    }

    target->room -= size;
    return fwrite(data, 1, size, target->file) == size;
}

bool sync_download_run(const sync_file_t* file, sync_error_t* error)
{
    unlink(SYNC_PATH_DOWNLOAD);

    uint32_t received = 0;
    download_result_t result = try_download(file, &received, error);

    for (int attempt = 1; attempt < MAX_ATTEMPTS && result == DOWNLOAD_TRY_AGAIN; attempt++)
    {
        vTaskDelay(pdMS_TO_TICKS(RETRY_DELAY_MS));
        result = try_download(file, &received, error);
    }

    return result == DOWNLOAD_COMPLETE;
}
