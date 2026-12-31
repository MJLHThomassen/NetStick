#ifndef STORAGE_FAT_MISSING_H
#define STORAGE_FAT_MISSING_H

#include <stdbool.h>
#include <stdint.h>

#include <ff.h>

// Very small internal flash says that it is larger than it is, see drive_flash.c. FAT divides a
// drive into clusters: small blocks that hold the files. It has a table with a number for every
// cluster, and a special number for a broken one. The clusters that don't exist get that number, so
// the machine and the stick don't put files there.

/**
 * @brief Mark the clusters that don't exist as broken. Do this after every mount, because the marks
 *        are gone if someone formats the drive on a PC.
 *
 * @param[in] fat The mounted drive. The stick has to be the owner of the drive.
 *
 * @return true if something changed. Then the machine has to read the drive again.
 */
bool storage_fat_missing_mark(const FATFS* fat);

/**
 * @brief Get the size of the part that doesn't exist.
 *
 * @param[in] fat The mounted drive
 *
 * @return The number of bytes, or 0 for a normal drive
 */
uint64_t storage_fat_missing_get_bytes(const FATFS* fat);

#endif // STORAGE_FAT_MISSING_H
