#ifndef STORAGE_LIST_H
#define STORAGE_LIST_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief A function that gets one file from the list.
 *
 * @param[in] argument The argument of storage_list_files()
 * @param[in] path Path from the top of the drive, like "Flowers/Tulip.pes"
 * @param[in] size Size of the file in bytes
 *
 * @return false to stop
 */
typedef bool (*storage_list_callback_t)(void* argument, const char* path, uint32_t size);

/**
 * @brief List all files on the drive, except hidden files and the stick's own files.
 *
 * Call storage_take() or storage_borrow() first.
 *
 * @param[in] callback Is called for every file
 * @param[in] argument Is passed to the callback
 *
 * @return false if it stopped early
 */
bool storage_list_files(storage_list_callback_t callback, void* argument);

#endif // STORAGE_LIST_H
