#include "sync_plan.h"

#include <stdbool.h>
#include <sys/stat.h>

#include "sync_path.h"

sync_plan_t sync_plan_get(
    const sync_file_t* file, const sync_list_item_t* synced, uint32_t* old_size
)
{
    char full_path[SYNC_PATH_FULL_SIZE];
    sync_path_get_full(file->path, full_path);

    struct stat info;
    bool exists = stat(full_path, &info) == 0;
    *old_size = exists ? (uint32_t)info.st_size : 0;

    if (!exists)
    {
        return SYNC_PLAN_DOWNLOAD;
    }

    if (synced == NULL)
    {
        return SYNC_PLAN_CHECK_OWN;
    }

    bool is_same = synced->sha_hash == sync_path_hash(file->sha) && *old_size == file->size;
    return is_same ? SYNC_PLAN_NOTHING : SYNC_PLAN_DOWNLOAD;
}
