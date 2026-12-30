// The internal flash as a disk.
//
// Flash can only be erased in pages of 4096 bytes. If the power is cut between erasing and writing, the
// page is empty, and that can be a page with the names of all files. So a page is first saved in the
// journal. After a power cut, flash_disk_open() writes it again.
//
// The last two pages of the partition are the journal: one with the data, and one with a list of
// entries. Only the last entry counts, and only if its checksum matches the data.
#include "flash_disk.h"

#include <string.h>

#include "diskio_impl.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "wear_levelling.h"

static const char *TAG = "flash";

#define PAGE     4096
#define SECTORS  (PAGE / FLASH_SECTOR)
#define ENTRIES  (PAGE / sizeof(entry_t))
#define NO_PAGE  UINT32_MAX

typedef struct {
    uint32_t page;
    uint32_t crc;   // of the data
    uint32_t check; // of this entry
    uint32_t unused;
} entry_t;

static wl_handle_t s_wl = WL_INVALID_HANDLE;
static uint32_t s_pages;      // without the journal
static uint32_t s_next_entry;
static uint32_t s_cached = NO_PAGE;
static bool s_dirty;
static uint8_t s_cache[PAGE] __attribute__((aligned(4)));

static bool write_page(uint32_t page, const void *data)
{
    return wl_erase_range(s_wl, page * PAGE, PAGE) == ESP_OK && wl_write(s_wl, page * PAGE, data, PAGE) == ESP_OK;
}

static uint32_t entry_check(const entry_t *entry)
{
    return ~(entry->page ^ entry->crc);
}

/** Save the cached page in the journal. */
static bool write_journal(void)
{
    const uint32_t list = s_pages + 1;
    if (!write_page(s_pages, s_cache)) {
        return false;
    }
    if (s_next_entry == ENTRIES) {
        if (wl_erase_range(s_wl, list * PAGE, PAGE) != ESP_OK) {
            return false;
        }
        s_next_entry = 0;
    }
    entry_t entry = {.page = s_cached, .crc = esp_rom_crc32_le(0, s_cache, PAGE), .unused = 0};
    entry.check = entry_check(&entry);
    return wl_write(s_wl, list * PAGE + s_next_entry++ * sizeof entry, &entry, sizeof entry) == ESP_OK;
}

/** Write the last page again if the power was cut while it was written. */
static bool replay_journal(void)
{
    entry_t last = {.page = NO_PAGE};
    bool used = false;
    if (wl_read(s_wl, (s_pages + 1) * PAGE, s_cache, PAGE) != ESP_OK) {
        return false;
    }
    const entry_t *entries = (const entry_t *)s_cache;
    s_next_entry = 0;
    for (uint32_t i = 0; i < ENTRIES; i++) {
        const uint32_t *words = (const uint32_t *)&entries[i];
        if ((words[0] & words[1] & words[2] & words[3]) != UINT32_MAX) {
            s_next_entry = i + 1;
            last = entries[i];
            used = true;
        }
    }
    if (!used || last.page >= s_pages || last.check != entry_check(&last)) {
        return true;
    }
    if (wl_read(s_wl, s_pages * PAGE, s_cache, PAGE) != ESP_OK) {
        return false;
    }
    if (esp_rom_crc32_le(0, s_cache, PAGE) != last.crc) {
        return true;
    }
    uint8_t sector[FLASH_SECTOR];
    for (uint32_t i = 0; i < PAGE; i += FLASH_SECTOR) {
        if (wl_read(s_wl, last.page * PAGE + i, sector, FLASH_SECTOR) != ESP_OK) {
            return false;
        }
        if (memcmp(sector, s_cache + i, FLASH_SECTOR) != 0) {
            ESP_LOGW(TAG, "repairing page %lu after a power cut", (unsigned long)last.page);
            return write_page(last.page, s_cache);
        }
    }
    return true;
}

bool flash_disk_flush(void)
{
    if (s_dirty) {
        if (!write_journal() || !write_page(s_cached, s_cache)) {
            ESP_LOGE(TAG, "can't write page %lu", (unsigned long)s_cached);
            return false;
        }
        s_dirty = false;
    }
    return true;
}

bool flash_disk_read(uint32_t sector, uint32_t count, uint8_t *data)
{
    for (; count > 0; sector++, count--, data += FLASH_SECTOR) {
        if (sector / SECTORS == s_cached) {
            memcpy(data, s_cache + sector % SECTORS * FLASH_SECTOR, FLASH_SECTOR);
        } else if (wl_read(s_wl, sector * FLASH_SECTOR, data, FLASH_SECTOR) != ESP_OK) {
            return false;
        }
    }
    return true;
}

bool flash_disk_write(uint32_t sector, uint32_t count, const uint8_t *data)
{
    for (; count > 0; sector++, count--, data += FLASH_SECTOR) {
        const uint32_t page = sector / SECTORS;
        if (page != s_cached) {
            // The pages have to be written in the same order as the sectors.
            if (!flash_disk_flush()) {
                return false;
            }
            s_cached = NO_PAGE;
            if (wl_read(s_wl, page * PAGE, s_cache, PAGE) != ESP_OK) {
                return false;
            }
            s_cached = page;
        }
        uint8_t *cached = s_cache + sector % SECTORS * FLASH_SECTOR;
        if (memcmp(cached, data, FLASH_SECTOR) != 0) {
            memcpy(cached, data, FLASH_SECTOR);
            s_dirty = true;
        }
    }
    return true;
}

// ---- FatFs

static DSTATUS disk_ready(BYTE pdrv)
{
    return 0;
}

static DRESULT fat_read(BYTE pdrv, BYTE *data, uint32_t sector, UINT count)
{
    return flash_disk_read(sector, count, data) ? RES_OK : RES_ERROR;
}

static DRESULT fat_write(BYTE pdrv, const BYTE *data, uint32_t sector, UINT count)
{
    return flash_disk_write(sector, count, data) ? RES_OK : RES_ERROR;
}

static DRESULT fat_ioctl(BYTE pdrv, BYTE command, void *data)
{
    switch (command) {
    case CTRL_SYNC:
        return flash_disk_flush() ? RES_OK : RES_ERROR;
    case GET_SECTOR_COUNT:
        *(DWORD *)data = s_pages * SECTORS;
        return RES_OK;
    case GET_SECTOR_SIZE:
        *(WORD *)data = FLASH_SECTOR;
        return RES_OK;
    case GET_BLOCK_SIZE:
        *(DWORD *)data = SECTORS;
        return RES_OK;
    default:
        return RES_PARERR;
    }
}

uint32_t flash_disk_open(BYTE pdrv)
{
    static const ff_diskio_impl_t functions = {
        .init = disk_ready, .status = disk_ready, .read = fat_read, .write = fat_write, .ioctl = fat_ioctl};
    const esp_partition_t *part =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "storage");
    if (!part || wl_mount(part, &s_wl) != ESP_OK) {
        ESP_LOGE(TAG, "can't open the storage partition");
        return 0;
    }
    s_pages = wl_size(s_wl) / PAGE - 2;
    if (!replay_journal()) {
        ESP_LOGE(TAG, "can't read the journal");
        return 0;
    }
    ff_diskio_register(pdrv, &functions);
    return s_pages * SECTORS;
}
