#ifndef STORAGE_PATH_H
#define STORAGE_PATH_H

#include <stdbool.h>
#include <stddef.h>

// Checks and makes paths of files on the drive.

/**
 * @brief Check if a path is safe to use on the drive.
 *
 * @param[in] path Path from the top of the drive, like "Flowers/Tulip.pes"
 *
 * @return false if it has names that FAT doesn't allow, or if it is one of the stick's own files
 */
bool storage_path_is_safe(const char* path);

/**
 * @brief Find a name that is not used yet, like "Tulip 2.pes" for "Tulip.pes".
 *
 * Call storage_take() first.
 *
 * @param[in] full_path Path that starts with STORAGE_FOLDER
 * @param[out] free_path Gets the new path, in the same folder
 * @param[in] size Size of free_path
 *
 * @return false if there is no free name, or if it doesn't fit
 */
bool storage_path_find_free(const char* full_path, char* free_path, size_t size);

#endif // STORAGE_PATH_H
