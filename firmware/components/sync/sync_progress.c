#include "sync_progress.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include <cJSON.h>
#include <esp_log.h>

#include "server_client.h"
#include "storage_files.h"
#include "sync_file.h"
#include "sync_manifest.h"
#include "sync_path.h"
#include "sync_plan.h"
#include "sync_state.h"

static const char* TAG = "sync_progress";

/**
 * @brief What the stick is going to download.
 */
typedef struct download_total_s
{
    int file_count;
    uint64_t bytes;
} download_total_t;

/**
 * @brief Add a file to the total, if it has to be downloaded.
 */
static void count_file(const sync_file_t* file, const sync_list_t* list, download_total_t* total)
{
    const sync_list_item_t* synced = sync_list_find(list, sync_path_hash(file->path));
    uint32_t old_size;

    if (sync_plan_get(file, synced, &old_size) == SYNC_PLAN_DOWNLOAD)
    {
        total->file_count++;
        total->bytes += file->size;
    }
}

/**
 * @brief Count all files in the manifest that have to be downloaded.
 *
 * @return false if the manifest can't be read
 */
static bool count_downloads(const sync_list_t* list, download_total_t* total)
{
    FILE* manifest = sync_file_open(SYNC_PATH_MANIFEST, "rb");
    if (manifest == NULL)
    {
        return false;
    }

    char line[SYNC_FILE_LINE_SIZE];
    sync_file_t file;

    bool ok = sync_file_read_line(manifest, line); // the first line is not a file
    while (ok && sync_file_read_line(manifest, line))
    {
        ok = sync_manifest_parse_file(line, &file);
        if (ok)
        {
            count_file(&file, list, total);
        }
    }

    fclose(manifest);
    return ok;
}

static void send_total(const download_total_t* total)
{
    cJSON* json = cJSON_CreateObject();
    cJSON_AddNumberToObject(json, "files", total->file_count);
    cJSON_AddNumberToObject(json, "bytes", (double)total->bytes);

    uint64_t total_bytes;
    uint64_t free_bytes;
    storage_files_get_space(&total_bytes, &free_bytes);
    cJSON_AddNumberToObject(json, "totalBytes", (double)total_bytes);
    cJSON_AddNumberToObject(json, "freeBytes", (double)free_bytes);

    char* text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (text == NULL)
    {
        return;
    }

    const server_client_request_t request = {
        .path = "/api/device/progress",
        .json = text,
        .expected_status = SERVER_CLIENT_NO_CONTENT,
    };

    // An older server doesn't know this request. The update also works without it.
    int status = server_client_send(&request);
    ESP_LOGI(TAG, "%d files to download, status %d", total->file_count, status);
    cJSON_free(text);
}

void sync_progress_send(const sync_list_t* list)
{
    download_total_t total = {0};

    if (count_downloads(list, &total) && total.file_count > 0)
    {
        sync_state_set_download_count(total.file_count);
        send_total(&total);
    }
}
