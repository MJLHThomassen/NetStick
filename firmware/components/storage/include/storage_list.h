#ifndef STORAGE_LIST_H
#define STORAGE_LIST_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief A file or folder on the drive.
 */
typedef struct storage_list_entry_s
{
    const char* path; // from the top of the drive, like "Flowers/Tulip.pes"
    bool is_folder;
    uint32_t size;    // in bytes, or 0 for a folder
    uint32_t changed; // when it was changed. Only useful to see if this is different from before.
} storage_list_entry_t;

/**
 * @brief A function that gets one file or folder from the list.
 *
 * @param[in] argument The argument of storage_list_run()
 * @param[in] entry The file or folder. It is only there until the function returns.
 *
 * @return false to stop
 */
typedef bool (*storage_list_callback_t)(void* argument, const storage_list_entry_t* entry);

/**
 * @brief List all files and folders in a folder, except hidden files and the stick's own files.
 *
 * The files in the folders inside it are listed too. A folder comes before its files.
 *
 * Call storage_take() or storage_borrow() first.
 *
 * @param[in] folder Path from the top of the drive, or "" for the whole drive
 * @param[in] callback Is called for every file and folder
 * @param[in] argument Is passed to the callback
 *
 * @return false if it stopped early
 */
bool storage_list_run(const char* folder, storage_list_callback_t callback, void* argument);

#endif // STORAGE_LIST_H
