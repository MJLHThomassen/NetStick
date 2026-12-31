#include "sync_synced.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "sync_file.h"
#include "sync_list.h"
#include "sync_path.h"

struct sync_synced_s
{
    sync_list_t list; // with hashes for any case
};

sync_synced_t* sync_synced_read(void)
{
    sync_synced_t* synced = calloc(1, sizeof(*synced));

    if (synced != NULL && !sync_list_read(&synced->list, sync_path_hash_any_case))
    {
        sync_synced_free(synced);
        return NULL;
    }

    return synced;
}

void sync_synced_free(sync_synced_t* synced)
{
    if (synced != NULL)
    {
        sync_list_free(&synced->list);
        free(synced);
    }
}

bool sync_synced_has_file(const sync_synced_t* synced, const char* path, uint32_t* version)
{
    const sync_list_item_t* item = sync_list_find(&synced->list, sync_path_hash_any_case(path));

    if (item != NULL && version != NULL)
    {
        *version = (uint32_t)item->sha_hash;
    }

    return item != NULL;
}

/**
 * @brief Check if a line of the list is a file in a folder, that is still on the drive.
 *
 * @param[in] synced The synced files
 * @param[in] line The line
 * @param[in] position Where the line starts in the list
 * @param[in] folder Path of the folder
 */
static bool is_file_in(
    const sync_synced_t* synced, const char* line, long position, const char* folder
)
{
    const size_t path_start = 1 + SYNC_FILE_SHA_LENGTH + 1;
    const size_t length = strlen(folder);
    if (line[0] != '+' || strlen(line) <= path_start)
    {
        return false;
    }

    // The drive ignores capitals.
    const char* path = &line[path_start];
    if (strncasecmp(path, folder, length) != 0 || path[length] != '/')
    {
        return false;
    }

    // An older line for the same file is not important anymore.
    const sync_list_item_t* item = sync_list_find(&synced->list, sync_path_hash_any_case(path));
    if (item == NULL || item->position != position || !sync_path_is_safe(path))
    {
        return false;
    }

    char full_path[SYNC_PATH_FULL_SIZE];
    struct stat info;
    sync_path_get_full(path, full_path);
    return stat(full_path, &info) == 0;
}

bool sync_synced_has_files_in(const sync_synced_t* synced, const char* path)
{
    if (synced->list.count == 0)
    {
        return false;
    }

    // Read the paths from the list, because the list of the drive leaves out hidden files.
    FILE* file = sync_file_open(SYNC_PATH_LIST, "rb");
    if (file == NULL)
    {
        return true; // not sure, so say yes
    }

    char line[SYNC_FILE_LINE_SIZE];
    long position = 0;
    bool is_found = false;

    while (!is_found && sync_file_read_line(file, line))
    {
        is_found = is_file_in(synced, line, position, path);
        position = ftell(file);
    }

    bool is_complete = is_found || feof(file);
    fclose(file);
    return is_found || !is_complete;
}
