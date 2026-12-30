// Protects the internal flash against power cuts.
//
// A page has to be erased before it can be written. If the power is cut in between, the page is
// empty, and that can be a page with the names of all files. So a copy is saved in the journal
// first. After a power cut, the page is written again from that copy.
//
// The journal has two pages:
//   1. The copy.
//   2. A list of entries. The last entry tells which page the copy belongs to.
#include "drive_flash_journal.h"

#include <string.h>

#include <esp_log.h>
#include <esp_rom_crc.h>

#include "drive_flash_pages.h"

static const char* TAG = "drive_flash_journal";

typedef struct journal_entry_s
{
    uint32_t page;     // the page that the copy belongs to
    uint32_t copy_crc; // checksum of the copy
    uint32_t check;    // checksum of this entry
    uint32_t unused;
} journal_entry_t;

#define ENTRY_COUNT  (DRIVE_FLASH_PAGE_SIZE / sizeof(journal_entry_t))
#define COMPARE_SIZE 512

static uint32_t s_copy_page;
static uint32_t s_list_page;
static uint32_t s_next_entry;

static uint32_t get_entry_check(const journal_entry_t* entry)
{
    return ~(entry->page ^ entry->copy_crc);
}

/**
 * @brief Check if nothing was written to this entry since the page was erased.
 */
static bool is_entry_empty(const journal_entry_t* entry)
{
    const uint32_t erased = UINT32_MAX;

    return entry->page == erased && entry->copy_crc == erased && entry->check == erased &&
           entry->unused == erased;
}

/**
 * @brief Find the last entry in the list.
 *
 * @param[out] last Gets the entry
 * @param[out] buffer Memory for one page
 * @param[out] found Gets true if there is an entry
 *
 * @return true if the list can be read
 */
static bool read_last_entry(journal_entry_t* last, uint8_t* buffer, bool* found)
{
    *found = false;
    s_next_entry = 0;

    if (!drive_flash_pages_read(s_list_page, 0, buffer, DRIVE_FLASH_PAGE_SIZE))
    {
        return false;
    }

    const journal_entry_t* entries = (const journal_entry_t*)buffer;
    for (uint32_t i = 0; i < ENTRY_COUNT; i++)
    {
        if (!is_entry_empty(&entries[i]))
        {
            *last = entries[i];
            *found = true;
            s_next_entry = i + 1;
        }
    }

    return true;
}

/**
 * @brief Write the copy to its page, if the page is different.
 */
static bool repair_page(uint32_t page, const uint8_t* copy)
{
    uint8_t current[COMPARE_SIZE];

    for (uint32_t offset = 0; offset < DRIVE_FLASH_PAGE_SIZE; offset += COMPARE_SIZE)
    {
        if (!drive_flash_pages_read(page, offset, current, COMPARE_SIZE))
        {
            return false;
        }

        if (memcmp(current, &copy[offset], COMPARE_SIZE) != 0)
        {
            ESP_LOGW(TAG, "repairing page %lu after a power cut", (unsigned long)page);
            return drive_flash_pages_write(page, copy);
        }
    }

    return true;
}

bool drive_flash_journal_open(uint32_t first_page, uint8_t* buffer)
{
    s_copy_page = first_page;
    s_list_page = first_page + 1;

    journal_entry_t last;
    bool found;
    if (!read_last_entry(&last, buffer, &found))
    {
        return false;
    }

    // If the entry is not complete, the power was cut before the page was erased.
    if (!found || last.page >= first_page || last.check != get_entry_check(&last))
    {
        return true;
    }

    if (!drive_flash_pages_read(s_copy_page, 0, buffer, DRIVE_FLASH_PAGE_SIZE))
    {
        return false;
    }

    // If the copy is not complete, the power was cut while it was saved. The page is still fine.
    if (esp_rom_crc32_le(0, buffer, DRIVE_FLASH_PAGE_SIZE) != last.copy_crc)
    {
        return true;
    }

    return repair_page(last.page, buffer);
}

bool drive_flash_journal_save(uint32_t page, const uint8_t* data)
{
    if (!drive_flash_pages_write(s_copy_page, data))
    {
        return false;
    }

    if (s_next_entry == ENTRY_COUNT)
    {
        // The list is full, so start again.
        if (!drive_flash_pages_erase(s_list_page))
        {
            return false;
        }
        s_next_entry = 0;
    }

    journal_entry_t entry = {
        .page = page,
        .copy_crc = esp_rom_crc32_le(0, data, DRIVE_FLASH_PAGE_SIZE),
    };
    entry.check = get_entry_check(&entry);

    uint32_t offset = s_next_entry * sizeof(entry);
    s_next_entry++;
    return drive_flash_pages_append(s_list_page, offset, &entry, sizeof(entry));
}
