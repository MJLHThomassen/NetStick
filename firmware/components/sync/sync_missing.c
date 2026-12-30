#include "sync_missing.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/stat.h>

#include <esp_log.h>

#include "storage.h"
#include "storage_list.h"
#include "sync_list.h"
#include "sync_path.h"
#include "usb_drive.h"

#define UNKNOWN (-1)

static const char* TAG = "sync_missing";

static bool s_is_checked;              // false until the first check after the stick starts
static uint32_t s_checked_write_count; // usb_drive_get_write_count() at the last check
static int s_known_count;              // files that were already missing

/**
 * @brief The synced files, and which of them are on the drive.
 */
typedef struct search_s
{
    sync_list_t synced; // with hashes for any case
    bool* is_found;     // one for every synced file
} search_t;

/**
 * @brief Mark a file from the drive as found.
 */
static bool mark_found(void* argument, const storage_list_entry_t* entry)
{
    search_t* search = argument;

    const sync_list_item_t* item =
        entry->is_folder ? NULL
                         : sync_list_find(&search->synced, sync_path_hash_any_case(entry->path));
    if (item != NULL)
    {
        search->is_found[item - search->synced.items] = true;
    }

    return true;
}

/**
 * @brief Check one file. The list of the drive has no hidden files, so a file can still be there.
 */
static bool is_missing(const sync_list_item_t* item)
{
    char path[SYNC_PATH_SIZE];
    if (!sync_list_read_path(item, path))
    {
        return false;
    }

    char full_path[SYNC_PATH_FULL_SIZE];
    sync_path_get_full(path, full_path);

    struct stat info;
    return stat(full_path, &info) != 0;
}

/**
 * @brief Count the files that were not found.
 *
 * @return The number of files, or UNKNOWN if the drive can't be read
 */
static int count_not_found(search_t* search)
{
    if (!storage_list_run("", mark_found, search))
    {
        return UNKNOWN;
    }

    int count = 0;
    for (size_t i = 0; i < search->synced.count; i++)
    {
        if (!search->is_found[i] && is_missing(&search->synced.items[i]))
        {
            count++;
        }
    }

    return count;
}

/**
 * @brief Count the synced files that are not on the drive.
 *
 * @return The number of files, or UNKNOWN if it doesn't work
 */
static int count_missing(void)
{
    search_t search = {0};
    int count = UNKNOWN;

    if (sync_list_read(&search.synced, sync_path_hash_any_case))
    {
        search.is_found = calloc(search.synced.count + 1, sizeof(bool)); // + 1, so it is never 0
        if (search.is_found != NULL)
        {
            count = count_not_found(&search);
        }
    }

    free(search.is_found);
    sync_list_free(&search.synced);
    return count;
}

bool sync_missing_check(void)
{
    uint32_t write_count = usb_drive_get_write_count();
    if (s_is_checked && write_count == s_checked_write_count)
    {
        return false; // nothing changed
    }

    if (!storage_borrow())
    {
        return false; // try again after the next poll
    }

    int count = count_missing();
    storage_return();

    // If the machine wrote something in the meantime, the result can be wrong.
    if (count == UNKNOWN || usb_drive_get_write_count() != write_count)
    {
        return false;
    }

    bool has_new = count > s_known_count;
    if (has_new)
    {
        ESP_LOGI(TAG, "%d synced files are missing", count);
    }

    s_is_checked = true;
    s_checked_write_count = write_count;
    s_known_count = count;
    return has_new;
}

void sync_missing_remember(void)
{
    int count = count_missing();
    if (count != UNKNOWN)
    {
        s_known_count = count;
    }
}
