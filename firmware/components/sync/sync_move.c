#include "sync_move.h"

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include <esp_log.h>

#include "storage_files.h"
#include "storage_path.h"
#include "sync_file.h"
#include "sync_list.h"
#include "sync_path.h"

static const char* TAG = "sync_move";

/**
 * @brief Check if a file still has the data that it had when it was synced.
 */
static bool is_unchanged(const char* full_path, uint64_t sha_hash)
{
    char sha[SYNC_FILE_SHA_LENGTH + 1];
    return sync_file_get_sha(full_path, sha) && sync_path_hash(sha) == sha_hash;
}

bool sync_move_path(const char* old_path, const char* new_path)
{
    if (strlen(old_path) >= SYNC_MOVE_PATH_SIZE || strlen(new_path) >= SYNC_MOVE_PATH_SIZE)
    {
        return false;
    }

    if (!sync_list_add_moving(sync_path_from_full(old_path), sync_path_from_full(new_path)))
    {
        return false;
    }

    if (rename(old_path, new_path) != 0)
    {
        ESP_LOGE(TAG, "can't move %s to %s: %s", old_path, new_path, strerror(errno));
        return false;
    }

    return true;
}

void sync_move_finish(const char* entry)
{
    const char* separator = strchr(entry, '|');
    if (separator == NULL)
    {
        return;
    }

    char old_path[SYNC_MOVE_PATH_SIZE];
    char new_path[SYNC_MOVE_PATH_SIZE];
    int old_length = (int)(separator - entry);
    snprintf(old_path, sizeof(old_path), STORAGE_FOLDER "/%.*s", old_length, entry);
    snprintf(new_path, sizeof(new_path), STORAGE_FOLDER "/%s", separator + 1);

    if (strcasecmp(old_path, new_path) == 0)
    {
        return; // for the drive this is one file, so there is nothing to remove
    }

    // If both names have the same data, only the old name has to go.
    storage_files_remove_twin(new_path, old_path);
}

bool sync_move_changed_file(const char* full_path, uint64_t sha_hash)
{
    struct stat info;
    if (stat(full_path, &info) != 0 || is_unchanged(full_path, sha_hash))
    {
        return true;
    }

    char new_path[SYNC_MOVE_PATH_SIZE];
    if (!storage_path_find_free(full_path, new_path, sizeof(new_path)) ||
        !sync_move_path(full_path, new_path))
    {
        return false;
    }

    ESP_LOGW(TAG, "%s was changed by the user, it is now %s", full_path, new_path);
    return true;
}
