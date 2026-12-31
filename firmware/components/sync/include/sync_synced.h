#ifndef SYNC_SYNCED_H
#define SYNC_SYNCED_H

#include <stdbool.h>
#include <stdint.h>

// Tells which files on the drive come from the server. All other files belong to the user.
// Call storage_take() or storage_borrow() first.

/**
 * @brief The files from the server. Get it with sync_synced_read().
 */
typedef struct sync_synced_s sync_synced_t;

/**
 * @brief Read which files come from the server.
 *
 * @return The files, or NULL if there is not enough memory. Free it with sync_synced_free().
 */
sync_synced_t* sync_synced_read(void);

/**
 * @brief Free the memory.
 *
 * @param[in] synced The files, or NULL
 */
void sync_synced_free(sync_synced_t* synced);

/**
 * @brief Check if a file comes from the server.
 *
 * @param[in] synced The files from the server
 * @param[in] path Path of the file, like "Flowers/Tulip.pes"
 * @param[out] version Gets a number that changes when the server sends a new version of the file.
 *                     Can be NULL.
 *
 * @return true if it comes from the server
 */
bool sync_synced_has_file(const sync_synced_t* synced, const char* path, uint32_t* version);

/**
 * @brief Check if a folder has files from the server.
 *
 * @param[in] synced The files from the server
 * @param[in] path Path of the folder
 *
 * @return true if there is at least one, or if the folder can't be read
 */
bool sync_synced_has_files_in(const sync_synced_t* synced, const char* path);

#endif // SYNC_SYNCED_H
