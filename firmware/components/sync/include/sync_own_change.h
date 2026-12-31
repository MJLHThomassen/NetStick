#ifndef SYNC_OWN_CHANGE_H
#define SYNC_OWN_CHANGE_H

#include <stdbool.h>

#include "storage.h"

// Changes the user's own files on the drive, for the web page. Files from the server can't be
// changed here, because the next sync would undo it.
//
// Call storage_take() first. A path is from the top of the drive, like "Flowers/Tulip.pes".

// The longest path that these functions can use, plus 1 for the '\0' at the end.
#define SYNC_OWN_CHANGE_PATH_SIZE 256

// Save an upload here first. Then it gets its real name when it is complete.
#define SYNC_OWN_CHANGE_UPLOAD STORAGE_FOLDER "/NETSTICK.TMP"

typedef enum sync_own_change_result_e
{
    SYNC_OWN_CHANGE_OK,
    SYNC_OWN_CHANGE_BAD_NAME,    // the drive can't have a file with this name
    SYNC_OWN_CHANGE_NOT_FOUND,   // the file or folder doesn't exist
    SYNC_OWN_CHANGE_EXISTS,      // there is already something with the new name
    SYNC_OWN_CHANGE_FROM_SERVER, // it is a file from the server, or a folder with such files
    SYNC_OWN_CHANGE_FAILED,
} sync_own_change_result_t;

/**
 * @brief Check if a new file or folder can have this path.
 *
 * @param[in] path The path
 *
 * @return SYNC_OWN_CHANGE_OK if it can
 */
sync_own_change_result_t sync_own_change_check_new(const char* path);

/**
 * @brief Give the file in SYNC_OWN_CHANGE_UPLOAD its real name.
 *
 * @param[in] path The path. The folder has to exist.
 *
 * @return SYNC_OWN_CHANGE_OK if it worked
 */
sync_own_change_result_t sync_own_change_add_upload(const char* path);

/**
 * @brief Make a folder.
 *
 * @param[in] path The path
 *
 * @return SYNC_OWN_CHANGE_OK if it worked
 */
sync_own_change_result_t sync_own_change_make_folder(const char* path);

/**
 * @brief Move or rename a file or folder.
 *
 * @param[in] old_path The path
 * @param[in] new_path The new path. The folder has to exist.
 *
 * @return SYNC_OWN_CHANGE_OK if it worked
 */
sync_own_change_result_t sync_own_change_move(const char* old_path, const char* new_path);

/**
 * @brief Remove a file, or a folder with everything in it.
 *
 * @param[in] path The path
 *
 * @return SYNC_OWN_CHANGE_OK if it worked
 */
sync_own_change_result_t sync_own_change_remove(const char* path);

/**
 * @brief Tell the server about the changes. Call this after storage_give().
 */
void sync_own_change_report(void);

#endif // SYNC_OWN_CHANGE_H
