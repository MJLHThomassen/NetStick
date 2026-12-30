#ifndef SYNC_LIST_H
#define SYNC_LIST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sync_file.h"

// The list of files that the stick has put on the drive. All other files belong to the user.
//
// The list is a hidden file on the drive, so it always matches the drive or SD card. Every line is
// a change:
//   +<sha> <path>        this file was synced
//   -<path>              this file was removed
//   *<sha> <path>        this file is about to get its real name
//   ~<short path>        this file or folder is about to be removed
//   ><old path>|<new path>   this file is about to be moved
//   =<etag> <revision>   everything above is up to date with the server
//
// The lines with *, ~ and > help sync_recovery.c after a power cut. A line that is not complete is
// ignored.

#define SYNC_LIST_ETAG_SIZE     96
#define SYNC_LIST_REVISION_SIZE 65

/**
 * @brief The version of the files on the drive. The server sends these two.
 */
typedef struct sync_list_version_s
{
    char etag[SYNC_LIST_ETAG_SIZE];         // to ask the server if there is something new
    char revision[SYNC_LIST_REVISION_SIZE]; // to tell the server what the stick has
} sync_list_version_t;

/**
 * @brief A file in the list. It has hashes, because there can be thousands of files.
 */
typedef struct sync_list_item_s
{
    uint64_t path_hash;
    uint64_t sha_hash;
    long position; // where the line starts in the list
} sync_list_item_t;

/**
 * @brief The files in the list. Free it with sync_list_free().
 */
typedef struct sync_list_s
{
    sync_list_item_t* items;
    size_t count;
    size_t room; // number of items that fit in the memory
} sync_list_t;

/**
 * @brief A function that makes a hash of a path. See sync_path.h.
 */
typedef uint64_t (*sync_list_hash_t)(const char* path);

/**
 * @brief Read all files in the list.
 *
 * @param[out] list Gets the files. Always free it, also if this fails.
 * @param[in] hash_path Makes the hashes of the paths
 *
 * @return false if there is not enough memory
 */
bool sync_list_read(sync_list_t* list, sync_list_hash_t hash_path);

/**
 * @brief Free the memory of a list.
 *
 * @param[in] list The list
 */
void sync_list_free(sync_list_t* list);

/**
 * @brief Find a file.
 *
 * @param[in] list The list
 * @param[in] path_hash The hash of the path
 *
 * @return The file, or NULL if it is not in the list
 */
const sync_list_item_t* sync_list_find(const sync_list_t* list, uint64_t path_hash);

/**
 * @brief Read the path of a file from the drive, because the memory only has its hash.
 *
 * @param[in] item The file
 * @param[out] path Gets the path. Has room for SYNC_PATH_SIZE bytes.
 *
 * @return false if the list is damaged
 */
bool sync_list_read_path(const sync_list_item_t* item, char* path);

/**
 * @brief Write down that a file was synced.
 *
 * @return true if it was written
 */
bool sync_list_add_synced(const char* sha, const char* path);

/**
 * @brief Write down that a file was removed.
 *
 * @return true if it was written
 */
bool sync_list_add_removed(const char* path);

/**
 * @brief Write down that a downloaded file is about to get its real name.
 *
 * @return true if it was written
 */
bool sync_list_add_renaming(const char* sha, const char* path);

/**
 * @brief Write down that a file or folder is about to be removed.
 *
 * @param[in] short_path The path with the short name
 *
 * @return true if it was written
 */
bool sync_list_add_removing(const char* short_path);

/**
 * @brief Write down that a file is about to be moved.
 *
 * @return true if it was written
 */
bool sync_list_add_moving(const char* old_path, const char* new_path);

/**
 * @brief Write the current version at the end of the list again.
 *
 * Call this after a change to the user's own files. Without the version in the last line, the stick
 * checks all files again after a restart.
 *
 * @return true if it was written
 */
bool sync_list_add_version(void);

/**
 * @brief Replace the list with the files from the manifest.
 *
 * @param[in] version The version of the manifest
 *
 * @return true if it was written
 */
bool sync_list_replace(const sync_list_version_t* version);

/**
 * @brief Read the last line of a list. Removes it if it is not complete.
 *
 * If the last line has a version, this becomes the current version.
 *
 * @param[in] full_path SYNC_PATH_LIST or SYNC_PATH_NEW_LIST
 * @param[out] line Gets the last line. Has room for SYNC_FILE_LINE_SIZE bytes.
 *
 * @return true if the last line has a version
 */
bool sync_list_read_end(const char* full_path, char* line);

/**
 * @brief Get the version of the files on the drive.
 *
 * @return The version. The texts in it are empty if the drive is not up to date.
 */
const sync_list_version_t* sync_list_get_version(void);

/**
 * @brief Forget the version. Call this before the files on the drive change.
 */
void sync_list_clear_version(void);

#endif // SYNC_LIST_H
