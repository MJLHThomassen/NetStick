#ifndef DRIVE_H
#define DRIVE_H

#include <stdbool.h>
#include <stdint.h>

// The drive is the SD card or the internal flash. This component only knows sectors: small blocks
// of bytes with a number. The storage component knows about files and folders.

/**
 * @brief Who wants to use the drive.
 */
typedef enum drive_user_e
{
    DRIVE_USER_STICK,   // our own code
    DRIVE_USER_MACHINE, // the embroidery machine or PC, over USB
} drive_user_t;

/**
 * @brief Open the SD card. If there is none, open the internal flash.
 *
 * The stick is the owner of the drive after this.
 *
 * @return true if the drive can be used
 */
bool drive_open(void);

/**
 * @brief Check if the drive is an SD card.
 *
 * @return true for an SD card, false for the internal flash
 */
bool drive_is_sd_card(void);

/**
 * @brief Get the name of the drive for the user.
 *
 * @return "SD card" or "Internal flash"
 */
const char* drive_get_name(void);

/**
 * @brief Get the size of the drive.
 *
 * @return The number of sectors
 */
uint32_t drive_get_sector_count(void);

/**
 * @brief Get how many sectors really exist.
 *
 * Very small internal flash says that it is larger. The sectors after this number can't be used.
 *
 * @return The number of sectors
 */
uint32_t drive_get_real_sector_count(void);

/**
 * @brief Get the place of the drive in the internal flash. Only use this if it is not an SD card.
 *
 * @return The address
 */
uint32_t drive_get_flash_address(void);

/**
 * @brief Get the size of one sector.
 *
 * @return The number of bytes
 */
uint32_t drive_get_sector_size(void);

/**
 * @brief Choose who may write to the drive. Waits until a running read or write is finished.
 *
 * Two users that write at the same time would destroy the files. The machine can't even read
 * while the stick is the owner. The stick can always read.
 *
 * @param[in] owner The new owner
 */
void drive_set_owner(drive_user_t owner);

/**
 * @brief Get the user that may write to the drive.
 *
 * @return The owner
 */
drive_user_t drive_get_owner(void);

/**
 * @brief Read sectors.
 *
 * @param[in] user Who wants to read
 * @param[in] first_sector Number of the first sector
 * @param[in] count Number of sectors
 * @param[out] data Gets the bytes
 *
 * @return true if it worked, false if it failed or if this user may not read now
 */
bool drive_read(drive_user_t user, uint32_t first_sector, uint32_t count, void* data);

/**
 * @brief Write sectors. Call drive_flush() after the last one.
 *
 * @param[in] user Who wants to write
 * @param[in] first_sector Number of the first sector
 * @param[in] count Number of sectors
 * @param[in] data The bytes to write
 *
 * @return true if it worked, false if it failed or if this user is not the owner
 */
bool drive_write(drive_user_t user, uint32_t first_sector, uint32_t count, const void* data);

/**
 * @brief Write everything that is still in memory to the drive.
 *
 * @return true if it worked
 */
bool drive_flush(void);

#endif // DRIVE_H
