#ifndef STORAGE_FILES_H
#define STORAGE_FILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Extra functions for files that C doesn't have. They only work after storage_take(). All paths
// start with STORAGE_FOLDER.

// Room for a short name, like "TULIP~1.PES".
#define STORAGE_FILES_SHORT_NAME_SIZE 16

/**
 * @brief Get the size of the drive and the free space.
 *
 * @param[out] total_bytes Gets the size, or 0 if it can't be read
 * @param[out] free_bytes Gets the free space, or 0 if it can't be read
 */
void storage_files_get_space(uint64_t* total_bytes, uint64_t* free_bytes);

/**
 * @brief Get the result of the last storage_files_get_space(). This also works without the drive.
 *
 * @param[out] total_bytes Gets the size, or 0 if it is not known
 * @param[out] free_bytes Gets the free space, or 0 if it is not known
 */
void storage_files_get_known_space(uint64_t* total_bytes, uint64_t* free_bytes);

/**
 * @brief Hide a file from the user.
 *
 * @param[in] path Path of the file
 */
void storage_files_hide(const char* path);

/**
 * @brief Get the short name of a file or folder.
 *
 * FAT keeps a second, short name for a file with a long name, like "TULIP~1.PES".
 *
 * @param[in] path Path of the file or folder
 * @param[out] name Gets the short name
 * @param[in] size Size of name
 *
 * @return false if there is no short name
 */
bool storage_files_get_short_name(const char* path, char* name, size_t size);

/**
 * @brief Check if a file or folder exists with exactly this path.
 *
 * FAT also finds a file with other capitals, or with its short name, like "TULIP~1.PES".
 *
 * @param[in] path Path of the file or folder
 *
 * @return false if it doesn't exist, or if a name in the path is written in another way
 */
bool storage_files_is_exact_path(const char* path);

/**
 * @brief Remove a file if it has the same data as another file, without losing the data.
 *
 * A power cut during a rename can leave the old and the new name behind. Both names then point to
 * the same place on the drive. Deleting one of them the normal way would destroy the other.
 *
 * @param[in] keep Path of the file to keep
 * @param[in] twin Path of the file to remove
 *
 * @return true if both files existed and had the same data
 */
bool storage_files_remove_twin(const char* keep, const char* twin);

#endif // STORAGE_FILES_H
