#include "sync_update.h"

#include <errno.h>
#include <stdbool.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

#include <esp_log.h>

#include "storage_files.h"
#include "sync_conflicts.h"
#include "sync_download.h"
#include "sync_list.h"
#include "sync_manifest.h"
#include "sync_move.h"
#include "sync_path.h"
#include "sync_plan.h"
#include "sync_progress.h"
#include "sync_remove.h"
#include "sync_state.h"

// Extra room to keep free, for folders and for the stick's own files.
#define EXTRA_ROOM (64 * 1024)

static const char* TAG = "sync_update";

typedef enum file_result_e
{
    FILE_RESULT_SAME,    // the file was already on the drive
    FILE_RESULT_ADDED,   // the file is new, or has new data
    FILE_RESULT_PROBLEM, // only this file has a problem
    FILE_RESULT_STOP,    // the update can't continue
} file_result_t;

// ---- One file

/**
 * @brief Handle a file that is on the drive, but was not put there by the stick.
 *
 * It belongs to the user, so never overwrite it. But if the data is the same, there is no problem.
 */
static file_result_t adopt_file(const sync_file_t* file, const char* full_path, sync_error_t* error)
{
    if (!sync_file_matches(full_path, file))
    {
        sync_conflicts_add(file->path);
        sync_error_set(
            error, "%s is already on the stick and was not put there by NetStick", file->path
        );
        return FILE_RESULT_PROBLEM;
    }

    if (!sync_list_add_synced(file->sha, file->path))
    {
        sync_error_set_write_failed(error);
        return FILE_RESULT_STOP;
    }

    return FILE_RESULT_SAME;
}

static bool has_room(uint64_t needed_bytes)
{
    uint64_t total_bytes;
    uint64_t free_bytes;
    storage_files_get_space(&total_bytes, &free_bytes);
    return free_bytes >= needed_bytes;
}

/**
 * @brief Make sure that the new version of a file fits. Removes the old version if that is needed.
 *
 * @param[in] file The new version
 * @param[in] full_path The full path
 * @param[in] old_size The size of the old version, or 0 if there is none
 *
 * @return true if it fits
 */
static bool make_room(const sync_file_t* file, const char* full_path, uint32_t old_size)
{
    uint64_t needed_bytes = (uint64_t)file->size + EXTRA_ROOM;
    if (has_room(needed_bytes))
    {
        return true;
    }

    bool removing_helps = needed_bytes <= old_size || has_room(needed_bytes - old_size);
    if (old_size == 0 || !removing_helps)
    {
        return false;
    }

    return sync_remove_path(full_path) && has_room(needed_bytes);
}

/**
 * @brief Make all folders in a path.
 */
static void make_folders(const char* full_path)
{
    char folder[SYNC_PATH_FULL_SIZE];
    strlcpy(folder, full_path, sizeof(folder));

    char* slash = strchr(&folder[strlen(STORAGE_FOLDER "/")], '/');
    while (slash != NULL)
    {
        *slash = '\0'; // cut the path after this folder
        mkdir(folder, 0777);
        *slash = '/';
        slash = strchr(slash + 1, '/');
    }
}

/**
 * @brief Give the downloaded file the date it has on the server.
 */
static void set_download_date(const sync_file_t* file)
{
    if (file->changed == 0)
    {
        return;
    }

    const struct utimbuf times = {
        .actime = (time_t)file->changed,
        .modtime = (time_t)file->changed,
    };
    if (utime(SYNC_PATH_DOWNLOAD, &times) != 0)
    {
        // The file is fine without it, it only has the date of today.
        ESP_LOGW(TAG, "can't set the date of %s: %s", file->path, strerror(errno));
    }
}

/**
 * @brief Give the downloaded file its real name.
 */
static file_result_t move_download(
    const sync_file_t* file, const char* full_path, sync_error_t* error
)
{
    set_download_date(file);
    make_folders(full_path);

    if (!sync_remove_path(full_path))
    {
        sync_error_set(error, "The stick can't replace %s", file->path);
        return FILE_RESULT_PROBLEM;
    }

    // If the power is cut during the rename, sync_recovery.c finishes it.
    if (!sync_list_add_renaming(file->sha, file->path))
    {
        sync_error_set_write_failed(error);
        return FILE_RESULT_STOP;
    }

    if (rename(SYNC_PATH_DOWNLOAD, full_path) != 0)
    {
        ESP_LOGE(TAG, "can't rename to %s: %s", full_path, strerror(errno));
        sync_error_set(error, "The stick can't save %s", file->path);
        return FILE_RESULT_PROBLEM;
    }

    if (!sync_list_add_synced(file->sha, file->path))
    {
        sync_error_set_write_failed(error);
        return FILE_RESULT_STOP;
    }

    return FILE_RESULT_ADDED;
}

/**
 * @brief Give the old version of a file another name if the user changed it.
 *
 * @param[in] file The new version
 * @param[in] synced The old version in the list of synced files
 * @param[in] full_path The full path
 * @param[out] old_size Gets 0 if there is no old version with this name anymore
 * @param[out] error Gets the reason if it doesn't work
 *
 * @return false if the user's changes would be lost
 */
static bool keep_user_changes(
    const sync_file_t* file,
    const sync_list_item_t* synced,
    const char* full_path,
    uint32_t* old_size,
    sync_error_t* error
)
{
    if (!sync_move_changed_file(full_path, synced->sha_hash))
    {
        sync_error_set(error, "The stick can't replace %s", file->path);
        return false;
    }

    struct stat info;
    if (stat(full_path, &info) != 0)
    {
        *old_size = 0;
    }

    return true;
}

/**
 * @brief Put one file on the drive, if it is not there yet.
 *
 * @param[in] file The file
 * @param[in] synced The same file in the list of synced files, or NULL
 * @param[out] error Gets the reason if there is a problem
 */
static file_result_t update_file(
    const sync_file_t* file, const sync_list_item_t* synced, sync_error_t* error
)
{
    char full_path[SYNC_PATH_FULL_SIZE];
    sync_path_get_full(file->path, full_path);

    uint32_t old_size;
    sync_plan_t plan = sync_plan_get(file, synced, &old_size);

    if (plan == SYNC_PLAN_NOTHING)
    {
        return FILE_RESULT_SAME;
    }

    if (plan == SYNC_PLAN_CHECK_OWN)
    {
        return adopt_file(file, full_path, error);
    }

    if (synced != NULL && !keep_user_changes(file, synced, full_path, &old_size, error))
    {
        return FILE_RESULT_PROBLEM;
    }

    if (!make_room(file, full_path, old_size))
    {
        sync_error_set(error, "Not enough room for %s", file->path);
        sync_state_set_drive_full(true);
        return FILE_RESULT_PROBLEM;
    }

    if (!sync_download_run(file, error))
    {
        unlink(SYNC_PATH_DOWNLOAD);
        return FILE_RESULT_STOP;
    }

    file_result_t result = move_download(file, full_path, error);
    if (result == FILE_RESULT_PROBLEM)
    {
        unlink(SYNC_PATH_DOWNLOAD);
    }

    return result;
}

// ---- All files

/**
 * @brief Read the next file from the manifest and put it on the drive.
 */
static file_result_t update_next_file(
    FILE* manifest_file, const sync_list_t* list, sync_error_t* error
)
{
    char line[SYNC_FILE_LINE_SIZE];
    sync_file_t file;

    if (!sync_file_read_line(manifest_file, line) || !sync_manifest_parse_file(line, &file))
    {
        sync_error_set(error, "The stick can't read its drive.");
        return FILE_RESULT_STOP;
    }

    const sync_list_item_t* synced = sync_list_find(list, sync_path_hash(file.path));
    return update_file(&file, synced, error);
}

/**
 * @brief Put all files from the manifest on the drive.
 *
 * @param[in] manifest_file The manifest, after its first line
 * @param[in] file_count The number of files in the manifest
 * @param[in] list The synced files
 * @param[out] error Gets the reason of the first problem, or why the update stopped
 */
static sync_update_result_t update_files(
    FILE* manifest_file, int file_count, const sync_list_t* list, sync_error_t* error
)
{
    int added_count = 0;
    int problem_count = 0;

    for (int i = 0; i < file_count; i++)
    {
        sync_error_t file_error;
        file_result_t result = update_next_file(manifest_file, list, &file_error);

        switch (result)
        {
            case FILE_RESULT_SAME:
                break;

            case FILE_RESULT_ADDED:
                added_count++;
                sync_state_add_download();
                sync_state_set(
                    SYNC_STATE_UPDATING, "Updating: %d of %d files checked", i + 1, file_count
                );
                break;

            case FILE_RESULT_PROBLEM:
                // Show the first problem, but still sync the other files.
                if (problem_count == 0)
                {
                    *error = file_error;
                }
                problem_count++;
                break;

            case FILE_RESULT_STOP:
                *error = file_error;
                return SYNC_UPDATE_FAILED;
        }
    }

    ESP_LOGI(TAG, "%d files added, %d problems", added_count, problem_count);
    return problem_count == 0 ? SYNC_UPDATE_OK : SYNC_UPDATE_FILE_PROBLEM;
}

/**
 * @brief Open the saved manifest and put its files on the drive.
 */
static sync_update_result_t add_new_files(
    const sync_manifest_t* manifest, const sync_list_t* list, sync_error_t* error
)
{
    sync_error_set(error, "The stick can't read its drive.");

    FILE* file = sync_file_open(SYNC_PATH_MANIFEST, "rb");
    if (file == NULL)
    {
        return SYNC_UPDATE_FAILED;
    }

    sync_update_result_t result = SYNC_UPDATE_FAILED;
    char header_line[SYNC_FILE_LINE_SIZE];
    if (sync_file_read_line(file, header_line))
    {
        result = update_files(file, manifest->header.file_count, list, error);
    }

    fclose(file);
    return result;
}

/**
 * @brief Change the drive, so that it has the files from the manifest.
 */
static sync_update_result_t apply_manifest(
    const sync_manifest_t* manifest, const sync_list_t* list, sync_error_t* error
)
{
    sync_conflicts_clear();

    // From now on the drive is different from the old version.
    sync_list_clear_version();

    // Remove files first, to make room for new ones.
    if (!sync_remove_old_files(list, manifest))
    {
        sync_error_set_write_failed(error);
        return SYNC_UPDATE_FAILED;
    }

    sync_progress_send(list);

    sync_update_result_t result = add_new_files(manifest, list, error);
    if (result != SYNC_UPDATE_OK)
    {
        return result;
    }

    sync_list_version_t version;
    strlcpy(version.etag, manifest->etag, sizeof(version.etag));
    strlcpy(version.revision, manifest->header.revision, sizeof(version.revision));
    if (!sync_list_replace(&version))
    {
        sync_error_set_write_failed(error);
        return SYNC_UPDATE_FAILED;
    }

    return SYNC_UPDATE_OK;
}

sync_update_result_t sync_update_run(sync_error_t* error)
{
    sync_update_result_t result = SYNC_UPDATE_FAILED;
    sync_manifest_t manifest;
    sync_list_t list;

    if (sync_manifest_download(&manifest, error))
    {
        if (sync_list_read(&list, sync_path_hash))
        {
            result = apply_manifest(&manifest, &list, error);
        }
        else
        {
            sync_error_set(error, "There are too many files for this stick.");
        }

        sync_list_free(&list);
        sync_manifest_free(&manifest);
    }

    unlink(SYNC_PATH_MANIFEST);
    return result;
}
