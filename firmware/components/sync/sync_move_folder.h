#ifndef SYNC_MOVE_FOLDER_H
#define SYNC_MOVE_FOLDER_H

#include <stdbool.h>

/**
 * @brief Move or rename a folder with everything in it.
 *
 * This makes a new folder and moves the files one by one. If the power is cut, some files are in
 * the old folder and some in the new one, but no file is lost. With rename() a power cut can leave
 * two folders with the same data. Deleting one of them would then destroy the other.
 *
 * @param[in] old_path The full path
 * @param[in] new_path The new full path. Nothing may exist there, also not with other capitals.
 *
 * @return true if everything was moved
 */
bool sync_move_folder(const char* old_path, const char* new_path);

#endif // SYNC_MOVE_FOLDER_H
