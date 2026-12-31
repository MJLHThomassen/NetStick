#include "sync_own_change.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "storage_files.h"
#include "storage_path.h"
#include "sync.h"
#include "sync_list.h"
#include "sync_move.h"
#include "sync_move_folder.h"
#include "sync_own_files.h"
#include "sync_path.h"
#include "sync_remove.h"
#include "sync_report.h"
#include "sync_synced.h"

static bool is_path_ok(const char* path)
{
    return strlen(path) < SYNC_OWN_CHANGE_PATH_SIZE && storage_path_is_safe(path);
}

static void get_full_path(const char* path, char* full_path)
{
    snprintf(full_path, SYNC_MOVE_PATH_SIZE, STORAGE_FOLDER "/%s", path);
}

/**
 * @brief Check if something is or has a file from the server.
 */
static bool is_from_server(const char* path, bool is_folder)
{
    sync_synced_t* synced = sync_synced_read();
    if (synced == NULL)
    {
        return true; // not sure, so don't change it
    }

    bool result = is_folder ? sync_synced_has_files_in(synced, path)
                            : sync_synced_has_file(synced, path, NULL);
    sync_synced_free(synced);
    return result;
}

/**
 * @brief Check if the user may change a file or folder.
 *
 * @param[in] path The path
 * @param[out] full_path Gets the full path. Has room for SYNC_MOVE_PATH_SIZE bytes.
 * @param[out] is_folder Gets true if it is a folder
 */
static sync_own_change_result_t check_existing(const char* path, char* full_path, bool* is_folder)
{
    if (!is_path_ok(path))
    {
        return SYNC_OWN_CHANGE_BAD_NAME;
    }

    get_full_path(path, full_path);
    struct stat info;
    // Another way to write the path could hide that the file is from the server.
    if (!storage_files_is_exact_path(full_path) || stat(full_path, &info) != 0)
    {
        return SYNC_OWN_CHANGE_NOT_FOUND;
    }

    *is_folder = S_ISDIR(info.st_mode);
    return is_from_server(path, *is_folder) ? SYNC_OWN_CHANGE_FROM_SERVER : SYNC_OWN_CHANGE_OK;
}

/**
 * @brief Check if a path is inside a folder. The drive ignores capitals.
 */
static bool is_inside(const char* path, const char* folder)
{
    size_t length = strlen(folder);
    return strncasecmp(path, folder, length) == 0 && path[length] == '/';
}

/**
 * @brief Check if the folder of a new file or folder exists.
 */
static bool has_folder(const char* full_path)
{
    char folder[SYNC_MOVE_PATH_SIZE];
    strlcpy(folder, full_path, sizeof(folder));
    *strrchr(folder, '/') = '\0';

    bool is_top = strcmp(folder, STORAGE_FOLDER) == 0;
    return is_top || storage_files_is_exact_path(folder);
}

static bool move(const char* old_full_path, const char* new_full_path, bool is_folder)
{
    return is_folder ? sync_move_folder(old_full_path, new_full_path)
                     : sync_move_path(old_full_path, new_full_path);
}

/**
 * @brief Change only the capitals in a name.
 *
 * For the drive, the old and the new name are the same. So give it a free name in between.
 */
static bool change_capitals(const char* old_full_path, const char* new_full_path, bool is_folder)
{
    char free_path[SYNC_MOVE_PATH_SIZE];
    return storage_path_find_free(old_full_path, free_path, sizeof(free_path)) &&
           move(old_full_path, free_path, is_folder) && move(free_path, new_full_path, is_folder);
}

/**
 * @brief Finish a change, and make the result for the caller.
 */
static sync_own_change_result_t finish_change(bool ok)
{
    // The change can be the first thing in the list, so make sure that the user doesn't see it.
    storage_files_hide(SYNC_PATH_LIST);

    bool is_written = sync_list_add_version();
    return ok && is_written ? SYNC_OWN_CHANGE_OK : SYNC_OWN_CHANGE_FAILED;
}

sync_own_change_result_t sync_own_change_check_new(const char* path)
{
    if (!is_path_ok(path))
    {
        return SYNC_OWN_CHANGE_BAD_NAME;
    }

    char full_path[SYNC_MOVE_PATH_SIZE];
    get_full_path(path, full_path);
    if (!has_folder(full_path))
    {
        return SYNC_OWN_CHANGE_NOT_FOUND;
    }

    struct stat info;
    return stat(full_path, &info) == 0 ? SYNC_OWN_CHANGE_EXISTS : SYNC_OWN_CHANGE_OK;
}

sync_own_change_result_t sync_own_change_add_upload(const char* path)
{
    sync_own_change_result_t result = sync_own_change_check_new(path);
    if (result != SYNC_OWN_CHANGE_OK)
    {
        return result;
    }

    char full_path[SYNC_MOVE_PATH_SIZE];
    get_full_path(path, full_path);
    return finish_change(sync_move_path(SYNC_OWN_CHANGE_UPLOAD, full_path));
}

sync_own_change_result_t sync_own_change_make_folder(const char* path)
{
    sync_own_change_result_t result = sync_own_change_check_new(path);
    if (result != SYNC_OWN_CHANGE_OK)
    {
        return result;
    }

    char full_path[SYNC_MOVE_PATH_SIZE];
    get_full_path(path, full_path);
    return mkdir(full_path, 0777) == 0 ? SYNC_OWN_CHANGE_OK : SYNC_OWN_CHANGE_FAILED;
}

sync_own_change_result_t sync_own_change_move(const char* old_path, const char* new_path)
{
    char old_full_path[SYNC_MOVE_PATH_SIZE];
    bool is_folder;
    sync_own_change_result_t result = check_existing(old_path, old_full_path, &is_folder);
    if (result != SYNC_OWN_CHANGE_OK)
    {
        return result;
    }

    // For the drive, a name with other capitals is the same name. So then it always exists.
    bool is_same_name = strcasecmp(old_path, new_path) == 0;
    result = sync_own_change_check_new(new_path);
    if (result != SYNC_OWN_CHANGE_OK && !(is_same_name && result == SYNC_OWN_CHANGE_EXISTS))
    {
        return result;
    }

    if (is_folder && is_inside(new_path, old_path))
    {
        return SYNC_OWN_CHANGE_BAD_NAME; // a folder can't be inside itself
    }

    char new_full_path[SYNC_MOVE_PATH_SIZE];
    get_full_path(new_path, new_full_path);
    return finish_change(
        is_same_name ? change_capitals(old_full_path, new_full_path, is_folder)
                     : move(old_full_path, new_full_path, is_folder)
    );
}

sync_own_change_result_t sync_own_change_remove(const char* path)
{
    char full_path[SYNC_MOVE_PATH_SIZE];
    bool is_folder;
    sync_own_change_result_t result = check_existing(path, full_path, &is_folder);
    if (result != SYNC_OWN_CHANGE_OK)
    {
        return result;
    }

    return finish_change(is_folder ? sync_remove_folder(full_path) : sync_remove_path(full_path));
}

void sync_own_change_report(void)
{
    sync_own_files_request();
    sync_report_request();

    // The change can solve the problem, like a file with the same name or a full drive.
    if (sync_get_state() == SYNC_STATE_FAILED)
    {
        sync_run_now();
    }
}
