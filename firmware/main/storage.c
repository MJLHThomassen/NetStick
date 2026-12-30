// The drive. Only one side can use it at a time: the machine over USB, or the stick itself.
// Based on Embroidery Connect, see THIRD-PARTY-NOTICES.md.
#include "storage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "diskio_impl.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "flash_disk.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "settings.h"
#include "tusb.h"
#include "usb.h"
#if CONFIG_NETSTICK_SD
#include "driver/sdmmc_host.h"
#include "sdmmc_cmd.h"
#endif

static const char *TAG = "storage";

static SemaphoreHandle_t s_io_lock;
static volatile bool s_taken = true;
static volatile bool s_ejected;
static volatile int64_t s_last_io;
static volatile int64_t s_last_write;
static volatile uint32_t s_writes; // by the machine
static bool s_ok;
static bool s_usb_started;
static bool s_is_sd;
static uint32_t s_sector_count;
static uint32_t s_sector_size;
static FATFS *s_fs;
static char s_drive[3] = "0:";
#if CONFIG_NETSTICK_SD
static sdmmc_card_t s_card;
#endif

#if CONFIG_NETSTICK_SD
static bool open_sd(void)
{
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.clk = CONFIG_NETSTICK_SD_CLK;
    slot.cmd = CONFIG_NETSTICK_SD_CMD;
    slot.d0 = CONFIG_NETSTICK_SD_D0;
    slot.width = 1;
#if CONFIG_NETSTICK_SD_4BIT
    slot.d1 = CONFIG_NETSTICK_SD_D1;
    slot.d2 = CONFIG_NETSTICK_SD_D2;
    slot.d3 = CONFIG_NETSTICK_SD_D3;
    slot.width = 4;
#else
    host.flags = SDMMC_HOST_FLAG_1BIT;
#endif

    if (sdmmc_host_init() != ESP_OK) {
        return false;
    }
    esp_err_t err = sdmmc_host_init_slot(host.slot, &slot);
    if (err == ESP_OK) {
        err = sdmmc_card_init(&host, &s_card);
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "no SD card: %s", esp_err_to_name(err));
        sdmmc_host_deinit();
        return false;
    }
    s_sector_count = s_card.csd.capacity;
    s_sector_size = s_card.csd.sector_size;
    s_is_sd = true;
    return true;
}
#endif

/** Read or write sectors. The caller needs s_io_lock. */
static bool access_drive(uint32_t sector, uint32_t count, void *data, bool write)
{
#if CONFIG_NETSTICK_SD
    if (s_is_sd) {
        esp_err_t err = write ? sdmmc_write_sectors(&s_card, data, sector, count)
                              : sdmmc_read_sectors(&s_card, data, sector, count);
        return err == ESP_OK;
    }
#endif
    return write ? flash_disk_write(sector, count, data) : flash_disk_read(sector, count, data);
}

static bool flush_drive(void)
{
    return s_is_sd || flash_disk_flush();
}

// The functions below are called by FatFs. They use the lock, because the machine can read the drive
// at the same time after storage_borrow().

static DSTATUS fat_status(BYTE pdrv)
{
    return 0;
}

static DRESULT fat_read(BYTE pdrv, BYTE *data, uint32_t sector, UINT count)
{
    xSemaphoreTake(s_io_lock, portMAX_DELAY);
    bool ok = access_drive(sector, count, data, false);
    xSemaphoreGive(s_io_lock);
    return ok ? RES_OK : RES_ERROR;
}

static DRESULT fat_write(BYTE pdrv, const BYTE *data, uint32_t sector, UINT count)
{
    if (!s_taken) {
        return RES_WRPRT; // only the machine can write now
    }
    xSemaphoreTake(s_io_lock, portMAX_DELAY);
    bool ok = access_drive(sector, count, (void *)data, true);
    xSemaphoreGive(s_io_lock);
    return ok ? RES_OK : RES_ERROR;
}

static DRESULT fat_ioctl(BYTE pdrv, BYTE command, void *data)
{
    bool ok = true;
    switch (command) {
    case CTRL_SYNC:
        if (s_taken) {
            xSemaphoreTake(s_io_lock, portMAX_DELAY);
            ok = flush_drive();
            xSemaphoreGive(s_io_lock);
        }
        return ok ? RES_OK : RES_ERROR;
    case GET_SECTOR_COUNT:
        *(DWORD *)data = s_sector_count;
        return RES_OK;
    case GET_SECTOR_SIZE:
        *(WORD *)data = (WORD)s_sector_size;
        return RES_OK;
    case GET_BLOCK_SIZE:
        *(DWORD *)data = 8; // flash is erased in pages of 8 sectors
        return RES_OK;
    default:
        return RES_PARERR;
    }
}

static FRESULT mount(void)
{
    FRESULT result = FR_INT_ERR;
    for (int i = 0; i < 3 && result != FR_OK; i++) {
        if (i > 0) {
            vTaskDelay(pdMS_TO_TICKS(150));
        }
        result = f_mount(s_fs, s_drive, 1);
    }
    if (result != FR_OK) {
        ESP_LOGE(TAG, "can't mount the drive (%d)", (int)result);
        f_mount(NULL, s_drive, 0);
    }
    return result;
}

static bool format_flash(void)
{
    ESP_LOGW(TAG, "first start, formatting the internal flash");
    void *work = malloc(4096);
    // Clusters of 512 bytes, so that a small drive becomes FAT16.
    const MKFS_PARM options = {FM_ANY, 0, 0, 0, 512};
    FRESULT result = work ? f_mkfs(s_drive, &options, work, 4096) : FR_NOT_ENOUGH_CORE;
    free(work);
    return result == FR_OK;
}

bool storage_init(void)
{
    s_io_lock = xSemaphoreCreateMutex();
    BYTE pdrv = 0;
    ESP_ERROR_CHECK(ff_diskio_get_drive(&pdrv));
    s_drive[0] = (char)('0' + pdrv);

    bool open = false;
#if CONFIG_NETSTICK_SD
    open = open_sd();
#endif
    if (!open) {
        s_sector_size = FLASH_SECTOR;
        s_sector_count = flash_disk_open();
        if (s_sector_count == 0) {
            s_taken = false;
            return false;
        }
    }
    static const ff_diskio_impl_t functions = {
        .init = fat_status, .status = fat_status, .read = fat_read, .write = fat_write, .ioctl = fat_ioctl};
    ff_diskio_register(pdrv, &functions);
    const esp_vfs_fat_conf_t config = {.base_path = STORAGE_MOUNT, .fat_drive = s_drive, .max_files = 5};
    ESP_ERROR_CHECK(esp_vfs_fat_register(&config, &s_fs));

    FRESULT result = mount();
    if (!s_is_sd) {
        // Only format flash that was never used. Never format a drive that may have files on it.
        char formatted[4];
        bool used = settings_get(SET_FORMATTED, formatted, sizeof formatted);
        if (result == FR_NO_FILESYSTEM && !used && format_flash()) {
            result = mount();
        }
        if (result == FR_OK && !used) {
            settings_set(SET_FORMATTED, "yes");
        }
    }
    s_ok = result == FR_OK;
    if (!s_ok) {
        s_taken = false;
    }
    ESP_LOGI(TAG, "%s, %lu sectors, %s", storage_name(), (unsigned long)s_sector_count, s_ok ? "ok" : "unreadable");
    return s_ok;
}

void storage_start_usb(void)
{
    if (!s_ok) {
        return;
    }
    f_mount(NULL, s_drive, 0);
    s_last_io = esp_timer_get_time();
    s_taken = false;
    usb_start();
    s_usb_started = true;
}

bool storage_ok(void)
{
    return s_ok;
}

const char *storage_name(void)
{
    return s_is_sd ? "SD card" : "Internal flash";
}

bool storage_host_connected(void)
{
    return s_usb_started && tud_mounted();
}

int64_t storage_idle_ms(void)
{
    if (!storage_host_connected() || s_ejected) {
        return INT64_MAX;
    }
    return (esp_timer_get_time() - s_last_io) / 1000;
}

bool storage_taken(void)
{
    return s_taken;
}

bool storage_take(void)
{
    if (!s_ok) {
        return false;
    }
    // The lock makes sure that a running USB read or write is finished.
    xSemaphoreTake(s_io_lock, portMAX_DELAY);
    s_taken = true;
    xSemaphoreGive(s_io_lock);
    if (mount() != FR_OK) {
        s_taken = false;
        return false;
    }
    return true;
}

void storage_give(bool changed)
{
    f_mount(NULL, s_drive, 0);
    // Many machines only read the drive again after a reconnect.
    bool reconnect = changed && storage_host_connected();
    if (reconnect) {
        tud_disconnect();
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    s_last_io = esp_timer_get_time();
    s_ejected = false;
    s_taken = false;
    if (reconnect) {
        tud_connect();
    }
}

bool storage_borrow(void)
{
    if (!s_ok || (s_writes > 0 && esp_timer_get_time() - s_last_write < CONFIG_NETSTICK_IDLE_SECONDS * 1000000LL)) {
        return false;
    }
    return mount() == FR_OK;
}

void storage_return(void)
{
    f_mount(NULL, s_drive, 0);
}

uint32_t storage_writes(void)
{
    return s_writes;
}

typedef struct {
    char path[512]; // for FatFs, starts with s_drive
    FILINFO info;
    storage_found_t found;
    void *arg;
} walk_t;

/** @return true for files that the user doesn't need to see */
static bool is_hidden(const FILINFO *info, int depth)
{
    return (info->fattrib & (AM_HID | AM_SYS)) || info->fname[0] == '.' ||
           strcasecmp(info->fname, "System Volume Information") == 0 ||
           (depth == 0 && strncasecmp(info->fname, "NETSTICK.", 9) == 0);
}

/** List the files in walk->path and in all folders below it. */
static bool walk_folder(walk_t *walk, int depth)
{
    FF_DIR folder;
    if (f_opendir(&folder, walk->path) != FR_OK) {
        return false;
    }
    const size_t length = strlen(walk->path);
    bool ok = true;
    while (ok) {
        ok = f_readdir(&folder, &walk->info) == FR_OK;
        if (!ok || walk->info.fname[0] == '\0') {
            break;
        }
        if (is_hidden(&walk->info, depth)) {
            continue;
        }
        const size_t room = sizeof walk->path - length;
        if ((size_t)snprintf(walk->path + length, room, "/%s", walk->info.fname) < room) {
            if (!(walk->info.fattrib & AM_DIR)) {
                ok = walk->found(walk->arg, walk->path + strlen(s_drive) + 1, (uint32_t)walk->info.fsize);
            } else if (depth < 16) {
                ok = walk_folder(walk, depth + 1);
            }
        }
        walk->path[length] = '\0';
    }
    f_closedir(&folder);
    return ok;
}

bool storage_list(storage_found_t found, void *arg)
{
    walk_t *walk = malloc(sizeof *walk);
    if (!walk) {
        return false;
    }
    strlcpy(walk->path, s_drive, sizeof walk->path);
    walk->found = found;
    walk->arg = arg;
    bool ok = walk_folder(walk, 0);
    free(walk);
    return ok;
}

void storage_space(uint64_t *total, uint64_t *free)
{
    *total = 0;
    *free = 0;
    esp_vfs_fat_info(STORAGE_MOUNT, total, free);
}

void storage_hide(const char *name)
{
    char path[32];
    snprintf(path, sizeof path, "%s/%s", s_drive, name);
    f_chmod(path, AM_HID, AM_HID);
}

/** Turn a path that starts with STORAGE_MOUNT into a path for FatFs. */
static void fat_path(char *raw, size_t size, const char *path)
{
    snprintf(raw, size, "%s%s", s_drive, path + strlen(STORAGE_MOUNT));
}

static bool open_raw(FIL *file, const char *path, BYTE mode)
{
    char raw[160];
    fat_path(raw, sizeof raw, path);
    return f_open(file, raw, mode) == FR_OK;
}

bool storage_short_name(const char *path, char *name, size_t size)
{
    char raw[160];
    fat_path(raw, sizeof raw, path);
    FILINFO *info = malloc(sizeof *info);
    bool found = info && f_stat(raw, info) == FR_OK && info->altname[0];
    if (found) {
        strlcpy(name, info->altname, size);
    }
    free(info);
    return found;
}

bool storage_remove_twin(const char *keep, const char *twin)
{
    // FatFs frees the buffer in here if it is not NULL, so it has to start with zeros.
    FIL *file = calloc(1, sizeof *file);
    bool same = false;
    if (file && open_raw(file, keep, FA_READ)) {
        DWORD start = file->obj.sclust;
        f_close(file);
        if (open_raw(file, twin, FA_READ | FA_WRITE)) {
            same = file->obj.sclust == start;
            if (same) {
                // Make it an empty file. FA_MODIFIED (0x40) makes FatFs save this.
                file->obj.sclust = 0;
                file->obj.objsize = 0;
                file->flag |= 0x40;
            }
            f_close(file);
        }
    }
    free(file);
    if (same) {
        ESP_LOGW(TAG, "%s was not renamed completely", twin);
        unlink(twin);
    }
    return same;
}

// The functions below are called by TinyUSB when the machine uses the drive.

static bool drive_ready(uint8_t lun)
{
    if (s_taken || s_ejected) {
        tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3A, 0x00); // no medium
        return false;
    }
    return true;
}

static int32_t transfer(uint8_t lun, uint32_t lba, uint32_t offset, void *buffer, uint32_t size, bool write)
{
    if (offset != 0 || size % s_sector_size != 0 || lba + size / s_sector_size > s_sector_count) {
        return -1;
    }
    int32_t done = -1;
    xSemaphoreTake(s_io_lock, portMAX_DELAY);
    if (drive_ready(lun)) {
        if (write) {
            s_writes++;
        }
        if (access_drive(lba, size / s_sector_size, buffer, write) && (!write || flush_drive())) {
            done = (int32_t)size;
        } else {
            ESP_LOGE(TAG, "USB %s failed", write ? "write" : "read");
            tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, write ? 0x0C : 0x11, 0x00);
        }
        if (write) {
            s_last_write = esp_timer_get_time();
        }
        s_last_io = esp_timer_get_time();
    }
    xSemaphoreGive(s_io_lock);
    return done;
}

int32_t tud_msc_read10_cb(uint8_t lun, uint32_t lba, uint32_t offset, void *buffer, uint32_t bufsize)
{
    return transfer(lun, lba, offset, buffer, bufsize, false);
}

int32_t tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t bufsize)
{
    return transfer(lun, lba, offset, buffer, bufsize, true);
}

bool tud_msc_test_unit_ready_cb(uint8_t lun)
{
    return drive_ready(lun);
}

void tud_msc_capacity_cb(uint8_t lun, uint32_t *block_count, uint16_t *block_size)
{
    *block_count = s_sector_count;
    *block_size = (uint16_t)s_sector_size;
}

void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor_id[8], uint8_t product_id[16], uint8_t product_rev[4])
{
    memcpy(vendor_id, "NetStick", 8);
    memcpy(product_id, "USB Drive       ", 16);
    memcpy(product_rev, "1.0 ", 4);
}

bool tud_msc_start_stop_cb(uint8_t lun, uint8_t power_condition, bool start, bool load_eject)
{
    if (load_eject) {
        s_ejected = !start;
    }
    return true;
}

int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const scsi_cmd[16], void *buffer, uint16_t bufsize)
{
    if (scsi_cmd[0] == SCSI_CMD_PREVENT_ALLOW_MEDIUM_REMOVAL) {
        return 0;
    }
    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0x00); // unknown command
    return -1;
}

void tud_mount_cb(void)
{
    s_ejected = false;
    s_last_io = esp_timer_get_time();
}

void tud_umount_cb(void)
{
}
