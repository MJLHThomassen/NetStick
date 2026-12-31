#include "storage_fat.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <diskio_impl.h>
#include <esp_log.h>
#include <esp_vfs_fat.h>
#include <ff.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "drive.h"
#include "storage.h"
#include "storage_fat_missing.h"

#define MOUNT_ATTEMPTS      3
#define MOUNT_RETRY_MS      150
#define MAX_OPEN_FILES      5
#define FORMAT_BUFFER_SIZE  4096
#define FORMAT_CLUSTER_SIZE 512 // small, so that a small drive becomes FAT16 and not FAT12
#define SECTORS_PER_ERASE   8   // flash is erased in pages of 8 sectors

static const char* TAG = "storage_fat";

static FATFS* s_fat;
static char s_prefix[] = "0:";

// ---- FatFs calls these functions to use the drive. The types and names of the parameters are
// ---- chosen by FatFs.

static DSTATUS get_status(BYTE drive_number)
{
    return 0; // always ready
}

static DRESULT read_drive(BYTE drive_number, BYTE* data, uint32_t first_sector, UINT count)
{
    return drive_read(DRIVE_USER_STICK, first_sector, count, data) ? RES_OK : RES_ERROR;
}

static DRESULT write_drive(BYTE drive_number, const BYTE* data, uint32_t first_sector, UINT count)
{
    return drive_write(DRIVE_USER_STICK, first_sector, count, data) ? RES_OK : RES_ERROR;
}

static DRESULT control_drive(BYTE drive_number, BYTE command, void* data)
{
    switch (command)
    {
        case CTRL_SYNC:
            return drive_flush() ? RES_OK : RES_ERROR;

        case GET_SECTOR_COUNT:
            *(DWORD*)data = drive_get_sector_count();
            return RES_OK;

        case GET_SECTOR_SIZE:
            *(WORD*)data = (WORD)drive_get_sector_size();
            return RES_OK;

        case GET_BLOCK_SIZE:
            *(DWORD*)data = SECTORS_PER_ERASE;
            return RES_OK;

        default:
            return RES_PARERR;
    }
}

// ---- Functions for the rest of this component

void storage_fat_start(void)
{
    static const ff_diskio_impl_t drive_functions = {
        .init = get_status,
        .status = get_status,
        .read = read_drive,
        .write = write_drive,
        .ioctl = control_drive,
    };

    BYTE drive_number = 0;
    ESP_ERROR_CHECK(ff_diskio_get_drive(&drive_number));
    ff_diskio_register(drive_number, &drive_functions);
    s_prefix[0] = (char)('0' + drive_number);

    // Make functions like fopen() work with paths that start with STORAGE_FOLDER.
    const esp_vfs_fat_conf_t config = {
        .base_path = STORAGE_FOLDER,
        .fat_drive = s_prefix,
        .max_files = MAX_OPEN_FILES,
    };
    ESP_ERROR_CHECK(esp_vfs_fat_register(&config, &s_fat));
}

storage_fat_result_t storage_fat_mount(void)
{
    FRESULT result = f_mount(s_fat, s_prefix, 1);

    for (int attempt = 1; attempt < MOUNT_ATTEMPTS && result != FR_OK; attempt++)
    {
        vTaskDelay(pdMS_TO_TICKS(MOUNT_RETRY_MS));
        result = f_mount(s_fat, s_prefix, 1);
    }

    if (result == FR_OK)
    {
        return STORAGE_FAT_OK;
    }

    ESP_LOGE(TAG, "can't mount the drive (%d)", (int)result);
    storage_fat_unmount();
    return result == FR_NO_FILESYSTEM ? STORAGE_FAT_NOT_FORMATTED : STORAGE_FAT_FAILED;
}

void storage_fat_unmount(void)
{
    f_mount(NULL, s_prefix, 0);
}

bool storage_fat_format(void)
{
    const MKFS_PARM options = {
        .fmt = FM_ANY,
        .au_size = FORMAT_CLUSTER_SIZE,
    };

    void* buffer = malloc(FORMAT_BUFFER_SIZE);
    if (buffer == NULL)
    {
        return false;
    }

    FRESULT result = f_mkfs(s_prefix, &options, buffer, FORMAT_BUFFER_SIZE);
    free(buffer);
    return result == FR_OK;
}

bool storage_fat_mark_missing(void)
{
    return storage_fat_missing_mark(s_fat);
}

uint64_t storage_fat_get_missing_bytes(void)
{
    return storage_fat_missing_get_bytes(s_fat);
}

const char* storage_fat_get_prefix(void)
{
    return s_prefix;
}

void storage_fat_convert_path(const char* path, char* fat_path, size_t size)
{
    const char* path_on_drive = path + strlen(STORAGE_FOLDER);
    snprintf(fat_path, size, "%s%s", s_prefix, path_on_drive);
}
