#include "sync_synced.h"

#include <stdlib.h>

#include "storage_list.h"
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
 * @brief Stop the list at the first file from the server.
 */
static bool is_own_entry(void* argument, const storage_list_entry_t* entry)
{
    const sync_synced_t* synced = argument;
    return entry->is_folder || !sync_synced_has_file(synced, entry->path, NULL);
}

bool sync_synced_has_files_in(const sync_synced_t* synced, const char* path)
{
    return !storage_list_run(path, is_own_entry, (void*)synced);
}
