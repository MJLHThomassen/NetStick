#ifndef DRIVE_FLASH_H
#define DRIVE_FLASH_H

#include <stdbool.h>
#include <stdint.h>

#define DRIVE_FLASH_SECTOR_SIZE 512

/**
 * @brief Open the "storage" partition of the internal flash.
 *
 * @return The number of sectors, or 0 if it doesn't work
 */
uint32_t drive_flash_open(void);

/**
 * @brief Get how many sectors really exist.
 *
 * A very small drive says that it is larger, see drive_flash.c.
 *
 * @return The number of sectors
 */
uint32_t drive_flash_get_real_sector_count(void);

/**
 * @brief Get the place of the "storage" partition.
 *
 * @return The address in the flash
 */
uint32_t drive_flash_get_address(void);

/**
 * @brief Read sectors.
 *
 * @return true if it worked
 */
bool drive_flash_read(uint32_t first_sector, uint32_t count, void* data);

/**
 * @brief Write sectors. The last ones can stay in memory until drive_flash_flush().
 *
 * @return true if it worked
 */
bool drive_flash_write(uint32_t first_sector, uint32_t count, const void* data);

/**
 * @brief Write the sectors that are still in memory to the flash.
 *
 * @return true if it worked
 */
bool drive_flash_flush(void);

#endif // DRIVE_FLASH_H
