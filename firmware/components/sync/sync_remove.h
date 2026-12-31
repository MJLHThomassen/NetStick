#ifndef SYNC_REMOVE_H
#define SYNC_REMOVE_H

#include <stdbool.h>

#include "sync_list.h"
#include "sync_manifest.h"

/**
 * @brief Remove a file or an empty folder.
 *
 * @param[in] full_path The full path
 *
 * @return true if it doesn't exist anymore
 */
bool sync_remove_path(const char* full_path);

/**
 * @brief Remove a folder with everything in it.
 *
 * @param[in] full_path The full path
 *
 * @return true if it doesn't exist anymore
 */
bool sync_remove_folder(const char* full_path);

/**
 * @brief Remove the synced files that are not in the manifest anymore.
 *
 * @param[in] list The synced files
 * @param[in] manifest The files that should be on the stick
 *
 * @return true if it worked
 */
bool sync_remove_old_files(const sync_list_t* list, const sync_manifest_t* manifest);

#endif // SYNC_REMOVE_H
