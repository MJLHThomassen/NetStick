#include "sync_remove.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <esp_log.h>

#include "storage_files.h"
#include "sync_move.h"

#define MAX_FOLDER_PATH_SIZE 512

static const char* TAG = "sync_remove";

/**
 * @brief Write down the short name of a file, before it is removed.
 *
 * FAT can store a long name in two places. A power cut can remove only the first part. Then a file
 * with a short name like "TULIP~1.PES" stays behind. With this line, sync_recovery.c can remove it.
 *
 * @return true if it was written, or if there is no short name
 */
static bool write_down_short_name(const char* full_path)
{
    char name[STORAGE_FILES_SHORT_NAME_SIZE];
    if (!storage_files_get_short_name(full_path, name, sizeof(name)))
    {
        return true;
    }

    char short_path[SYNC_MOVE_PATH_SIZE + STORAGE_FILES_SHORT_NAME_SIZE];
    if (strlen(full_path) >= SYNC_MOVE_PATH_SIZE)
    {
        return true; // too long to write down
    }
    strlcpy(short_path, sync_path_from_full(full_path), sizeof(short_path));

    // Replace the part after the last slash with the short name.
    char* slash = strrchr(short_path, '/');
    char* name_start = slash != NULL ? slash + 1 : short_path;
    *name_start = '\0';
    strlcat(short_path, name, sizeof(short_path));

    return sync_list_add_removing(short_path);
}

static bool is_folder_empty(const char* full_path)
{
    DIR* folder = opendir(full_path);
    if (folder == NULL)
    {
        return false;
    }

    bool is_empty = readdir(folder) == NULL;
    closedir(folder);
    return is_empty;
}

/**
 * @brief Remove the folders of a file that was removed, as long as they are empty.
 *
 * @param[in,out] full_path The full path of the file. It is made shorter.
 */
static void remove_empty_folders(char* full_path)
{
    const char* top_folder_end = full_path + strlen(STORAGE_FOLDER);
    char* slash = strrchr(full_path, '/');

    while (slash > top_folder_end)
    {
        *slash = '\0'; // now it is the path of the folder

        if (!is_folder_empty(full_path) || !sync_remove_path(full_path))
        {
            return;
        }

        slash = strrchr(full_path, '/');
    }
}

static bool remove_synced_file(const sync_list_item_t* item)
{
    char path[SYNC_PATH_SIZE];
    if (!sync_list_read_path(item, path))
    {
        ESP_LOGE(TAG, "the list of synced files is damaged");
        return true; // continue with the other files
    }

    char full_path[SYNC_PATH_FULL_SIZE];
    sync_path_get_full(path, full_path);
    if (!sync_move_changed_file(full_path, item->sha_hash) || !sync_remove_path(full_path))
    {
        return false;
    }

    remove_empty_folders(full_path);
    return sync_list_add_removed(path);
}

bool sync_remove_path(const char* full_path)
{
    if (!write_down_short_name(full_path))
    {
        return false;
    }

    return unlink(full_path) == 0 || errno == ENOENT; // ENOENT: it doesn't exist
}

/**
 * @brief Remove everything in a folder, and the folder itself.
 *
 * This function calls itself for every folder that it finds.
 *
 * @param[in,out] path The full path of the folder. It is the same again afterwards.
 * @param[in] size Size of path
 */
static bool remove_folder(char* path, size_t size)
{
    DIR* folder = opendir(path);
    if (folder == NULL)
    {
        return false;
    }

    const size_t length = strlen(path);
    const struct dirent* entry = readdir(folder);
    bool ok = true;

    while (ok && entry != NULL)
    {
        bool is_folder = entry->d_type == DT_DIR;
        int name_length = snprintf(&path[length], size - length, "/%s", entry->d_name);

        ok = (size_t)name_length < size - length &&
             (is_folder ? remove_folder(path, size) : sync_remove_path(path));

        path[length] = '\0';
        entry = readdir(folder);
    }

    closedir(folder);
    return ok && sync_remove_path(path);
}

bool sync_remove_folder(const char* full_path)
{
    char* path = malloc(MAX_FOLDER_PATH_SIZE);
    if (path == NULL)
    {
        return false;
    }

    strlcpy(path, full_path, MAX_FOLDER_PATH_SIZE);
    bool ok = remove_folder(path, MAX_FOLDER_PATH_SIZE);
    free(path);
    return ok;
}

bool sync_remove_old_files(const sync_list_t* list, const sync_manifest_t* manifest)
{
    int removed_count = 0;

    for (size_t i = 0; i < list->count; i++)
    {
        const sync_list_item_t* item = &list->items[i];
        if (sync_manifest_has_file(manifest, item->path_hash))
        {
            continue;
        }

        if (!remove_synced_file(item))
        {
            return false;
        }
        removed_count++;
    }

    ESP_LOGI(TAG, "%d files removed", removed_count);
    return true;
}
