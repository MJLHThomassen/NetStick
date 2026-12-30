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

static const char* TAG = "sync_missing";

/**
 * @brief The files that are missing. Every file has the hash of its path.
 */
typedef struct missing_files_s
{
    uint64_t* hashes;
    size_t count;
} missing_files_t;

/**
 * @brief The synced files, and which of them are on the drive.
 */
typedef struct search_s
{
    sync_list_t synced; // with hashes for any case
    bool* is_found;     // one for every synced file
} search_t;

static bool s_is_checked;              // false until the first check after the stick starts
static uint32_t s_checked_write_count; // usb_drive_get_write_count() at the last check
static missing_files_t s_known;        // files that were already missing

// ---- Search

/**
 * @brief Mark a file from the drive as found.
 */
static bool mark_found(void* argument, const storage_list_entry_t* entry)
{
    search_t* search = argument;
    if (entry->is_folder)
    {
        return true;
    }

    uint64_t path_hash = sync_path_hash_any_case(entry->path);
    const sync_list_item_t* item = sync_list_find(&search->synced, path_hash);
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
 * @brief Collect the files that are not on the drive.
 *
 * @param[in] search The synced files. Memory for the marks is already there.
 * @param[in,out] missing Gets the files. Has memory for all synced files.
 *
 * @return false if the drive can't be read
 */
static bool collect_missing(search_t* search, missing_files_t* missing)
{
    if (!storage_list_run("", mark_found, search))
    {
        return false;
    }

    for (size_t i = 0; i < search->synced.count; i++)
    {
        const sync_list_item_t* item = &search->synced.items[i];
        if (!search->is_found[i] && is_missing(item))
        {
            missing->hashes[missing->count] = item->path_hash;
            missing->count++;
        }
    }

    return true;
}

/**
 * @brief Find the synced files that are not on the drive.
 *
 * @param[out] missing Gets the files. Always free the hashes, also if this fails.
 *
 * @return false if it doesn't work
 */
static bool find_missing(missing_files_t* missing)
{
    *missing = (missing_files_t){0};
    search_t search = {0};
    bool ok = false;

    if (sync_list_read(&search.synced, sync_path_hash_any_case))
    {
        size_t room = search.synced.count + 1; // + 1, because calloc(0) can return NULL
        search.is_found = calloc(room, sizeof(*search.is_found));
        missing->hashes = calloc(room, sizeof(*missing->hashes));

        ok =
            search.is_found != NULL && missing->hashes != NULL && collect_missing(&search, missing);
    }

    free(search.is_found);
    sync_list_free(&search.synced);
    return ok;
}

// ---- Compare with the last time

static bool is_known(uint64_t path_hash)
{
    for (size_t i = 0; i < s_known.count; i++)
    {
        if (s_known.hashes[i] == path_hash)
        {
            return true;
        }
    }

    return false;
}

static bool has_new_file(const missing_files_t* missing)
{
    for (size_t i = 0; i < missing->count; i++)
    {
        if (!is_known(missing->hashes[i]))
        {
            return true;
        }
    }

    return false;
}

/**
 * @brief Remember the missing files for the next check. Don't free the hashes after this.
 */
static void set_known(const missing_files_t* missing)
{
    free(s_known.hashes);
    s_known = *missing;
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

    missing_files_t missing;
    bool ok = find_missing(&missing);
    storage_return();

    // If the machine wrote something in the meantime, the result can be wrong.
    if (!ok || usb_drive_get_write_count() != write_count)
    {
        free(missing.hashes);
        return false;
    }

    bool has_new = has_new_file(&missing);
    if (has_new)
    {
        ESP_LOGI(TAG, "%u synced files are missing", (unsigned)missing.count);
    }

    s_is_checked = true;
    s_checked_write_count = write_count;
    set_known(&missing);
    return has_new;
}

void sync_missing_remember(void)
{
    missing_files_t missing;
    if (find_missing(&missing))
    {
        set_known(&missing);
    }
    else
    {
        free(missing.hashes);
    }
}
