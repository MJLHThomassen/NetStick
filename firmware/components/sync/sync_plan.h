#ifndef SYNC_PLAN_H
#define SYNC_PLAN_H

#include <stdint.h>

#include "sync_file.h"
#include "sync_list.h"

// Decides what has to be done for a file from the server.

typedef enum sync_plan_e
{
    SYNC_PLAN_NOTHING,   // the drive already has this version
    SYNC_PLAN_CHECK_OWN, // there is a file with this name that the stick didn't put there
    SYNC_PLAN_DOWNLOAD,  // the file is missing, or it has to be replaced
} sync_plan_t;

/**
 * @brief Decide what to do for a file.
 *
 * @param[in] file The file from the manifest
 * @param[in] synced The same file in the list of synced files, or NULL
 * @param[out] old_size Gets the size of the file on the drive, or 0 if there is none
 *
 * @return What to do
 */
sync_plan_t sync_plan_get(
    const sync_file_t* file, const sync_list_item_t* synced, uint32_t* old_size
);

#endif // SYNC_PLAN_H
