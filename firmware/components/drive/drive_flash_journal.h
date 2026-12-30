#ifndef DRIVE_FLASH_JOURNAL_H
#define DRIVE_FLASH_JOURNAL_H

#include <stdbool.h>
#include <stdint.h>

#define DRIVE_FLASH_JOURNAL_PAGES 2

/**
 * @brief Open the journal, and repair the drive if the power was cut during the last write.
 *
 * @param[in] first_page The first page of the journal. The pages before it are the drive.
 * @param[out] buffer Memory to work with, of DRIVE_FLASH_PAGE_SIZE bytes
 *
 * @return true if the drive is fine
 */
bool drive_flash_journal_open(uint32_t first_page, uint8_t* buffer);

/**
 * @brief Save a copy of a page, before the page itself is written.
 *
 * @param[in] page Number of the page
 * @param[in] data The new page of DRIVE_FLASH_PAGE_SIZE bytes
 *
 * @return true if it worked
 */
bool drive_flash_journal_save(uint32_t page, const uint8_t* data);

#endif // DRIVE_FLASH_JOURNAL_H
