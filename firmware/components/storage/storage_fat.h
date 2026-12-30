#ifndef STORAGE_FAT_H
#define STORAGE_FAT_H

#include <stdbool.h>
#include <stddef.h>

// Connects FatFs to the drive. FatFs is the library that reads and writes files on a FAT drive.

// Room for a path in FatFs.
#define STORAGE_FAT_PATH_SIZE 160

typedef enum storage_fat_result_e
{
    STORAGE_FAT_OK,
    STORAGE_FAT_NOT_FORMATTED,
    STORAGE_FAT_FAILED,
} storage_fat_result_t;

/**
 * @brief Tell FatFs how to use the drive. Call this once, after drive_open().
 */
void storage_fat_start(void);

/**
 * @brief Open the files on the drive.
 *
 * @return STORAGE_FAT_OK if it worked
 */
storage_fat_result_t storage_fat_mount(void);

/**
 * @brief Close the files on the drive.
 */
void storage_fat_unmount(void);

/**
 * @brief Make an empty drive. This removes all files.
 *
 * @return true if it worked
 */
bool storage_fat_format(void);

/**
 * @brief Get the number of the drive in FatFs. Every path in FatFs starts with this.
 *
 * @return For example "0:"
 */
const char* storage_fat_get_prefix(void);

/**
 * @brief Turn a normal path into a path for FatFs.
 *
 * @param[in] path For example "/store/Flowers/Tulip.pes"
 * @param[out] fat_path Gets for example "0:/Flowers/Tulip.pes"
 * @param[in] size Size of fat_path
 */
void storage_fat_convert_path(const char* path, char* fat_path, size_t size);

#endif // STORAGE_FAT_H
