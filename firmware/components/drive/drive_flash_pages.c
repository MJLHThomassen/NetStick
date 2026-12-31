#include "drive_flash_pages.h"

#include <esp_partition.h>
#include <wear_levelling.h>

// Flash wears out if the same page is written too often. The wear levelling library moves the pages
// around, so that all of them are used equally.
static wl_handle_t s_flash = WL_INVALID_HANDLE;

static const esp_partition_t* find_partition(void)
{
    return esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "storage"
    );
}

bool drive_flash_pages_open(void)
{
    const esp_partition_t* partition = find_partition();
    return partition != NULL && wl_mount(partition, &s_flash) == ESP_OK;
}

uint32_t drive_flash_pages_get_address(void)
{
    return find_partition()->address;
}

uint32_t drive_flash_pages_get_count(void)
{
    return wl_size(s_flash) / DRIVE_FLASH_PAGE_SIZE;
}

bool drive_flash_pages_read(uint32_t page, uint32_t offset, void* data, size_t size)
{
    return wl_read(s_flash, page * DRIVE_FLASH_PAGE_SIZE + offset, data, size) == ESP_OK;
}

bool drive_flash_pages_erase(uint32_t page)
{
    return wl_erase_range(s_flash, page * DRIVE_FLASH_PAGE_SIZE, DRIVE_FLASH_PAGE_SIZE) == ESP_OK;
}

bool drive_flash_pages_append(uint32_t page, uint32_t offset, const void* data, size_t size)
{
    return wl_write(s_flash, page * DRIVE_FLASH_PAGE_SIZE + offset, data, size) == ESP_OK;
}

bool drive_flash_pages_write(uint32_t page, const void* data)
{
    return drive_flash_pages_erase(page) &&
           drive_flash_pages_append(page, 0, data, DRIVE_FLASH_PAGE_SIZE);
}
