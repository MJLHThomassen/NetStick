#ifndef DRIVE_FLASH_PAGES_H
#define DRIVE_FLASH_PAGES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DRIVE_FLASH_PAGE_SIZE 4096

/**
 * @brief Open the "storage" partition.
 *
 * @return true if it worked
 */
bool drive_flash_pages_open(void);

/**
 * @brief Get the place of the pages. Call this after drive_flash_pages_open().
 *
 * @return The address in the flash
 */
uint32_t drive_flash_pages_get_address(void);

/**
 * @brief Get the number of pages in the partition.
 *
 * @return The number of pages
 */
uint32_t drive_flash_pages_get_count(void);

/**
 * @brief Read a part of a page.
 *
 * @param[in] page Number of the page
 * @param[in] offset Where to start in the page
 * @param[out] data Gets the bytes
 * @param[in] size Number of bytes
 *
 * @return true if it worked
 */
bool drive_flash_pages_read(uint32_t page, uint32_t offset, void* data, size_t size);

/**
 * @brief Erase a page. All bytes become 0xFF.
 *
 * @return true if it worked
 */
bool drive_flash_pages_erase(uint32_t page);

/**
 * @brief Write to a part of a page that is still erased.
 *
 * @param[in] page Number of the page
 * @param[in] offset Where to start in the page
 * @param[in] data The bytes to write
 * @param[in] size Number of bytes
 *
 * @return true if it worked
 */
bool drive_flash_pages_append(uint32_t page, uint32_t offset, const void* data, size_t size);

/**
 * @brief Erase a page and write it again.
 *
 * @param[in] page Number of the page
 * @param[in] data The new page of DRIVE_FLASH_PAGE_SIZE bytes
 *
 * @return true if it worked
 */
bool drive_flash_pages_write(uint32_t page, const void* data);

#endif // DRIVE_FLASH_PAGES_H
