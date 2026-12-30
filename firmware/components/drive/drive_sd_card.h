#ifndef DRIVE_SD_CARD_H
#define DRIVE_SD_CARD_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Open the SD card. The pins are set in Kconfig.projbuild.
 *
 * @return true if there is a card that works
 */
bool drive_sd_card_open(void);

uint32_t drive_sd_card_get_sector_count(void);
uint32_t drive_sd_card_get_sector_size(void);

/**
 * @brief Read sectors.
 *
 * @return true if it worked
 */
bool drive_sd_card_read(uint32_t first_sector, uint32_t count, void* data);

/**
 * @brief Write sectors.
 *
 * @return true if it worked
 */
bool drive_sd_card_write(uint32_t first_sector, uint32_t count, const void* data);

#endif // DRIVE_SD_CARD_H
