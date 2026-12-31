// The power can be cut at any moment. Before a dangerous step, the stick writes in the list what it
// is going to do. If that is still the last line after a restart, the step has to be finished here.
#include "sync_recovery.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "storage_files.h"
#include "sync_file.h"
#include "sync_list.h"
#include "sync_move.h"
#include "sync_path.h"

static bool file_exists(const char* full_path)
{
    struct stat info;
    return stat(full_path, &info) == 0;
}

/**
 * @brief Finish sync_list_replace().
 *
 * @param[out] line Memory for one line
 */
static void finish_new_list(char* line)
{
    storage_files_remove_twin(SYNC_PATH_LIST, SYNC_PATH_NEW_LIST);

    // If the old list is gone and the new one is complete, it only has to get its name.
    if (!file_exists(SYNC_PATH_LIST) && sync_list_read_end(SYNC_PATH_NEW_LIST, line))
    {
        rename(SYNC_PATH_NEW_LIST, SYNC_PATH_LIST);
        storage_files_hide(SYNC_PATH_LIST);
    }

    unlink(SYNC_PATH_NEW_LIST);
}

/**
 * @brief Finish giving a downloaded file its real name.
 *
 * @param[in] entry The line from the list, without the first letter: "<sha> <path>"
 */
static void finish_rename(const char* entry)
{
    const size_t path_start = SYNC_FILE_SHA_LENGTH + 1;
    if (strlen(entry) <= path_start)
    {
        return;
    }

    char sha[SYNC_FILE_SHA_LENGTH + 1];
    strlcpy(sha, entry, sizeof(sha));
    const char* path = &entry[path_start];
    if (!sync_path_is_safe(path))
    {
        return;
    }

    char full_path[SYNC_PATH_FULL_SIZE];
    sync_path_get_full(path, full_path);

    bool is_renamed;
    if (file_exists(SYNC_PATH_DOWNLOAD))
    {
        // If both names have the same data, only the old name has to go. If the data is different,
        // the real name still has the old version of the file.
        is_renamed = storage_files_remove_twin(full_path, SYNC_PATH_DOWNLOAD);
    }
    else
    {
        is_renamed = file_exists(full_path);
    }

    if (is_renamed)
    {
        sync_list_add_synced(sha, path);
    }
}

/**
 * @brief Finish removing a file or folder.
 *
 * @param[in] short_path The path with the short name
 */
static void finish_remove(const char* short_path)
{
    char full_path[SYNC_MOVE_PATH_SIZE + STORAGE_FILES_SHORT_NAME_SIZE];
    int length = snprintf(full_path, sizeof(full_path), STORAGE_FOLDER "/%s", short_path);

    if ((size_t)length < sizeof(full_path))
    {
        unlink(full_path);
    }
}

void sync_recovery_run(void)
{
    char* line = malloc(SYNC_FILE_LINE_SIZE);
    if (line == NULL)
    {
        return;
    }

    finish_new_list(line);
    sync_list_read_end(SYNC_PATH_LIST, line);

    if (line[0] == '*')
    {
        finish_rename(&line[1]);
    }
    else if (line[0] == '~')
    {
        finish_remove(&line[1]);
    }
    else if (line[0] == '>')
    {
        sync_move_finish(&line[1]);
    }

    free(line);
    unlink(SYNC_PATH_DOWNLOAD);
    unlink(SYNC_PATH_MANIFEST);
}
