#ifndef SYNC_MOVE_H
#define SYNC_MOVE_H

#include <stdbool.h>
#include <stdint.h>

// Room for the full path of a file that is moved.
#define SYNC_MOVE_PATH_SIZE 264

/**
 * @brief Move or rename a file. Use sync_move_folder() for a folder.
 *
 * If the power is cut while a file is moved, sync_recovery.c finishes it.
 *
 * @param[in] old_path The full path
 * @param[in] new_path The new full path. Nothing may exist there, also not with other capitals.
 *
 * @return true if it worked
 */
bool sync_move_path(const char* old_path, const char* new_path);

/**
 * @brief Finish moving a file after a power cut.
 *
 * @param[in] entry The line from the list, without the first letter: "<old path>|<new path>"
 */
void sync_move_finish(const char* entry);

/**
 * @brief Give a file another name if the machine changed it after it was synced.
 *
 * The stick is about to replace or remove the file. It must not lose the user's changes. The file
 * with the new name belongs to the user.
 *
 * @param[in] full_path The full path
 * @param[in] sha_hash The hash of the SHA-256 that the file had when it was synced
 *
 * @return false if the file was changed and can't get another name
 */
bool sync_move_changed_file(const char* full_path, uint64_t sha_hash);

#endif // SYNC_MOVE_H
