// Makes a drive with sectors of 512 bytes from the internal flash.
//
// Flash can only be erased in pages of 4096 bytes, and one page has 8 sectors. So to change one
// sector, the whole page has to be written again. This file keeps one page in memory (the cache).
// Changes go to the cache first, and the page is written when another page is needed.
//
// On boards with 4 MB of flash the drive is only 1 MB. A drive that small gets the old file system
// FAT12, and some machines can't read that. So the drive says that it is larger. The storage
// component marks the part that doesn't exist as broken, so nobody uses it.
#include "drive_flash.h"

#include <string.h>

#include <esp_log.h>

#include "drive_flash_journal.h"
#include "drive_flash_pages.h"

#define SECTORS_PER_PAGE (DRIVE_FLASH_PAGE_SIZE / DRIVE_FLASH_SECTOR_SIZE)
#define NO_PAGE          UINT32_MAX
#define MIN_SECTOR_COUNT 5120 // 2.5 MB, enough for FAT16

static const char* TAG = "drive_flash";

static uint32_t s_real_sector_count;

static uint8_t s_cache[DRIVE_FLASH_PAGE_SIZE] __attribute__((aligned(4)));
static uint32_t s_cached_page = NO_PAGE; // the page that is in s_cache
static bool s_cache_changed;             // s_cache has changes that are not in the flash yet

/**
 * @brief Put a page in the cache.
 */
static bool load_page(uint32_t page)
{
    if (page == s_cached_page)
    {
        return true;
    }

    // The pages have to be written in the same order as the sectors, so first save the old one.
    if (!drive_flash_flush())
    {
        return false;
    }

    s_cached_page = NO_PAGE;
    if (!drive_flash_pages_read(page, 0, s_cache, DRIVE_FLASH_PAGE_SIZE))
    {
        return false;
    }

    s_cached_page = page;
    return true;
}

static bool read_sector(uint32_t sector, uint8_t* data)
{
    if (sector >= s_real_sector_count)
    {
        memset(data, 0, DRIVE_FLASH_SECTOR_SIZE);
        return true;
    }

    uint32_t page = sector / SECTORS_PER_PAGE;
    uint32_t offset = (sector % SECTORS_PER_PAGE) * DRIVE_FLASH_SECTOR_SIZE;

    if (page == s_cached_page)
    {
        memcpy(data, &s_cache[offset], DRIVE_FLASH_SECTOR_SIZE);
        return true;
    }

    return drive_flash_pages_read(page, offset, data, DRIVE_FLASH_SECTOR_SIZE);
}

static bool write_sector(uint32_t sector, const uint8_t* data)
{
    if (sector >= s_real_sector_count)
    {
        return false;
    }

    uint32_t page = sector / SECTORS_PER_PAGE;
    uint32_t offset = (sector % SECTORS_PER_PAGE) * DRIVE_FLASH_SECTOR_SIZE;

    if (!load_page(page))
    {
        return false;
    }

    // Flash wears out, so don't write a sector that stays the same.
    if (memcmp(&s_cache[offset], data, DRIVE_FLASH_SECTOR_SIZE) != 0)
    {
        memcpy(&s_cache[offset], data, DRIVE_FLASH_SECTOR_SIZE);
        s_cache_changed = true;
    }

    return true;
}

uint32_t drive_flash_open(void)
{
    if (!drive_flash_pages_open())
    {
        ESP_LOGE(TAG, "can't open the storage partition");
        return 0;
    }

    // The last pages are for the journal. The rest is the drive.
    uint32_t page_count = drive_flash_pages_get_count() - DRIVE_FLASH_JOURNAL_PAGES;

    // The cache is not in use yet, so the journal can use it as memory to work with.
    if (!drive_flash_journal_open(page_count, s_cache))
    {
        ESP_LOGE(TAG, "can't read the journal");
        return 0;
    }

    s_real_sector_count = page_count * SECTORS_PER_PAGE;
    return s_real_sector_count < MIN_SECTOR_COUNT ? MIN_SECTOR_COUNT : s_real_sector_count;
}

uint32_t drive_flash_get_real_sector_count(void)
{
    return s_real_sector_count;
}

uint32_t drive_flash_get_address(void)
{
    return drive_flash_pages_get_address();
}

bool drive_flash_read(uint32_t first_sector, uint32_t count, void* data)
{
    uint8_t* bytes = data;

    for (uint32_t i = 0; i < count; i++)
    {
        if (!read_sector(first_sector + i, &bytes[i * DRIVE_FLASH_SECTOR_SIZE]))
        {
            return false;
        }
    }

    return true;
}

bool drive_flash_write(uint32_t first_sector, uint32_t count, const void* data)
{
    const uint8_t* bytes = data;

    for (uint32_t i = 0; i < count; i++)
    {
        if (!write_sector(first_sector + i, &bytes[i * DRIVE_FLASH_SECTOR_SIZE]))
        {
            return false;
        }
    }

    return true;
}

bool drive_flash_flush(void)
{
    if (!s_cache_changed)
    {
        return true;
    }

    // Save the page in the journal first, in case the power is cut while it is written.
    if (!drive_flash_journal_save(s_cached_page, s_cache) ||
        !drive_flash_pages_write(s_cached_page, s_cache))
    {
        ESP_LOGE(TAG, "can't write page %lu", (unsigned long)s_cached_page);
        return false;
    }

    s_cache_changed = false;
    return true;
}
