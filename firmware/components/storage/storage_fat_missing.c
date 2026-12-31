#include "storage_fat_missing.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include <esp_log.h>

#include "drive.h"

#define FIRST_CLUSTER 2 // FAT starts to count at 2
#define BROKEN_FAT12  0xFF7
#define BROKEN_FAT16  0xFFF7

static const char* TAG = "storage_fat";

/**
 * @brief Find the first cluster that doesn't exist.
 *
 * @return Its number, or the number after the last cluster if all of them exist
 */
static uint32_t find_first_missing(const FATFS* fat)
{
    const uint32_t real_sectors = drive_get_real_sector_count();
    if (real_sectors >= drive_get_sector_count() || real_sectors <= fat->database)
    {
        return fat->n_fatent;
    }

    uint32_t first_missing = FIRST_CLUSTER + (real_sectors - fat->database) / fat->csize;
    return first_missing < fat->n_fatent ? first_missing : fat->n_fatent;
}

/**
 * @brief Mark a cluster in a FAT16 table. Every cluster has 2 bytes.
 */
static void mark_fat16(uint8_t* table, uint32_t cluster)
{
    uint8_t* entry = &table[cluster * 2];
    bool is_free = entry[0] == 0 && entry[1] == 0;

    if (is_free)
    {
        entry[0] = BROKEN_FAT16 & 0xFF;
        entry[1] = BROKEN_FAT16 >> 8;
    }
}

/**
 * @brief Mark a cluster in a FAT12 table. Two clusters share 3 bytes, so each one has 1.5 bytes.
 */
static void mark_fat12(uint8_t* table, uint32_t cluster)
{
    uint8_t* entry = &table[cluster + cluster / 2];
    const int shift = cluster % 2 == 0 ? 0 : 4;
    uint16_t two_bytes = (uint16_t)(entry[0] | entry[1] << 8);
    bool is_free = (two_bytes >> shift & 0xFFF) == 0;

    if (is_free)
    {
        two_bytes |= (uint16_t)(BROKEN_FAT12 << shift);
        entry[0] = two_bytes & 0xFF;
        entry[1] = two_bytes >> 8;
    }
}

/**
 * @brief Write the sectors of the table that changed.
 */
static bool write_changes(
    uint32_t first_sector, const uint8_t* old, const uint8_t* new, uint32_t count
)
{
    const uint32_t size = drive_get_sector_size();

    for (uint32_t i = 0; i < count; i++)
    {
        if (memcmp(&old[i * size], &new[i * size], size) != 0 &&
            !drive_write(DRIVE_USER_STICK, first_sector + i, 1, &new[i * size]))
        {
            return false;
        }
    }

    return drive_flush();
}

/**
 * @brief Mark the clusters in one table. A drive has two copies of the table.
 *
 * @param[in] fat The drive
 * @param[in] first_sector Where the table starts
 * @param[in] first_missing The first cluster that doesn't exist
 * @param[out] tables Memory for two tables
 *
 * @return true if something changed
 */
static bool mark_table(
    const FATFS* fat, uint32_t first_sector, uint32_t first_missing, uint8_t* tables
)
{
    const size_t table_size = fat->fsize * drive_get_sector_size();
    uint8_t* old = tables;
    uint8_t* new = &tables[table_size];

    if (!drive_read(DRIVE_USER_STICK, first_sector, fat->fsize, old))
    {
        return false;
    }
    memcpy(new, old, table_size);

    for (uint32_t cluster = first_missing; cluster < fat->n_fatent; cluster++)
    {
        if (fat->fs_type == FS_FAT12)
        {
            mark_fat12(new, cluster);
        }
        else
        {
            mark_fat16(new, cluster);
        }
    }

    return memcmp(old, new, table_size) != 0 && write_changes(first_sector, old, new, fat->fsize);
}

bool storage_fat_missing_mark(const FATFS* fat)
{
    const uint32_t first_missing = find_first_missing(fat);
    if (first_missing == fat->n_fatent)
    {
        return false;
    }

    uint8_t* tables = malloc(2 * fat->fsize * drive_get_sector_size());
    if (tables == NULL)
    {
        return false;
    }

    bool has_changes = false;
    for (int i = 0; i < fat->n_fats; i++)
    {
        uint32_t first_sector = fat->fatbase + i * fat->fsize;
        has_changes = mark_table(fat, first_sector, first_missing, tables) || has_changes;
    }
    free(tables);

    if (has_changes)
    {
        ESP_LOGI(TAG, "marked the part of the drive that doesn't exist");
    }
    return has_changes;
}

uint64_t storage_fat_missing_get_bytes(const FATFS* fat)
{
    uint32_t cluster_count = fat->n_fatent - find_first_missing(fat);
    return (uint64_t)cluster_count * fat->csize * drive_get_sector_size();
}
