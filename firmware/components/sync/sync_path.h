#ifndef SYNC_PATH_H
#define SYNC_PATH_H

#include <stdbool.h>
#include <stdint.h>

#include "storage.h"

// There are two kinds of paths:
//   path        as the server sends it, for example "Flowers/Tulip.pes"
//   full path   for functions like fopen(), for example "/store/Flowers/Tulip.pes"

// The stick's own files.
#define SYNC_PATH_LIST     STORAGE_FOLDER "/NETSTICK.DAT" // the list of synced files
#define SYNC_PATH_NEW_LIST STORAGE_FOLDER "/NETSTICK.NEW" // the next list
#define SYNC_PATH_MANIFEST STORAGE_FOLDER "/NETSTICK.LST" // the file list from the server
#define SYNC_PATH_DOWNLOAD STORAGE_FOLDER "/NETSTICK.TMP" // the file that is being downloaded

#define SYNC_PATH_SIZE      96
#define SYNC_PATH_FULL_SIZE (sizeof(STORAGE_FOLDER "/") + SYNC_PATH_SIZE)

/**
 * @brief Check if a path from the server is safe to use on the drive.
 *
 * @param[in] path The path
 *
 * @return true if it is safe
 */
bool sync_path_is_safe(const char* path);

/**
 * @brief Turn a path into a full path.
 *
 * @param[in] path The path
 * @param[out] full_path Gets the full path. Has room for SYNC_PATH_FULL_SIZE bytes.
 */
void sync_path_get_full(const char* path, char* full_path);

/**
 * @brief Turn a full path into a path.
 *
 * @param[in] full_path The full path
 *
 * @return The path, which is a part of full_path
 */
const char* sync_path_from_full(const char* full_path);

/**
 * @brief Make a number from a text. The same text always gives the same number.
 *
 * There can be thousands of files. A number (a hash) needs much less memory than the path.
 *
 * @param[in] text The text
 *
 * @return The hash
 */
uint64_t sync_path_hash(const char* text);

/**
 * @brief Make a hash that is the same for upper and lower case, because FAT does the same.
 *
 * @param[in] text The text
 *
 * @return The hash
 */
uint64_t sync_path_hash_any_case(const char* text);

#endif // SYNC_PATH_H
