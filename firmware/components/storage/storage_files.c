#include "storage_files.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <esp_log.h>
#include <esp_vfs_fat.h>
#include <ff.h>

#include "storage.h"
#include "storage_fat.h"

// FatFs uses this bit for a file that has changes. It is not in its header file.
#define FAT_FILE_CHANGED 0x40

static const char* TAG = "storage_files";

static uint64_t s_total_bytes;
static uint64_t s_free_bytes;

static bool open_fat_file(FIL* file, const char* path, BYTE mode)
{
    char fat_path[STORAGE_FAT_PATH_SIZE];
    storage_fat_convert_path(path, fat_path, sizeof(fat_path));
    return f_open(file, fat_path, mode) == FR_OK;
}

/**
 * @brief Find out where the data of a file starts.
 *
 * @param[in] file Memory for an open file
 * @param[in] path Path of the file
 * @param[out] start Gets the place on the drive
 *
 * @return false if the file doesn't exist
 */
static bool get_data_start(FIL* file, const char* path, DWORD* start)
{
    if (!open_fat_file(file, path, FA_READ))
    {
        return false;
    }

    *start = file->obj.sclust;
    f_close(file);
    return true;
}

/**
 * @brief Make a file empty if its data starts at this place. The data itself stays on the drive.
 *
 * @return true if the file is empty now
 */
static bool detach_data(FIL* file, const char* path, DWORD start)
{
    if (!open_fat_file(file, path, FA_READ | FA_WRITE))
    {
        return false;
    }

    bool is_same = file->obj.sclust == start;
    if (is_same)
    {
        file->obj.sclust = 0;
        file->obj.objsize = 0;
        file->flag |= FAT_FILE_CHANGED;
    }

    f_close(file);
    return is_same;
}

void storage_files_get_space(uint64_t* total_bytes, uint64_t* free_bytes)
{
    *total_bytes = 0;
    *free_bytes = 0;
    esp_vfs_fat_info(STORAGE_FOLDER, total_bytes, free_bytes);

    s_total_bytes = *total_bytes;
    s_free_bytes = *free_bytes;
}

void storage_files_get_known_space(uint64_t* total_bytes, uint64_t* free_bytes)
{
    *total_bytes = s_total_bytes;
    *free_bytes = s_free_bytes;
}

void storage_files_hide(const char* path)
{
    char fat_path[STORAGE_FAT_PATH_SIZE];
    storage_fat_convert_path(path, fat_path, sizeof(fat_path));
    f_chmod(fat_path, AM_HID, AM_HID);
}

bool storage_files_get_short_name(const char* path, char* name, size_t size)
{
    char fat_path[STORAGE_FAT_PATH_SIZE];
    storage_fat_convert_path(path, fat_path, sizeof(fat_path));

    FILINFO* info = malloc(sizeof(*info));
    if (info == NULL)
    {
        return false;
    }

    bool found = f_stat(fat_path, info) == FR_OK && info->altname[0] != '\0';
    if (found)
    {
        strlcpy(name, info->altname, size);
    }

    free(info);
    return found;
}

bool storage_files_remove_twin(const char* keep, const char* twin)
{
    // FatFs frees the buffer in here if it is not NULL, so the memory has to start with zeros.
    FIL* file = calloc(1, sizeof(*file));
    if (file == NULL)
    {
        return false;
    }

    DWORD start;
    bool is_twin = get_data_start(file, keep, &start) && detach_data(file, twin, start);
    free(file);

    if (is_twin)
    {
        ESP_LOGW(TAG, "%s was not renamed completely", twin);
        unlink(twin);
    }

    return is_twin;
}
