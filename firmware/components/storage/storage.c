// Decides who can use the drive: the machine over USB, or the stick itself.
// Based on Embroidery Connect, see THIRD-PARTY-NOTICES.md.
#include "storage.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <esp_log.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <sdkconfig.h>

#include "drive.h"
#include "settings.h"
#include "storage_fat.h"
#include "usb_drive.h"

#define RECONNECT_DELAY_MS 1000
#define RESTART_CHECK_MS   200
#define IDLE_MS            (CONFIG_NETSTICK_IDLE_SECONDS * 1000)

// Where the drive was before version 0.9.0.
#if CONFIG_ESPTOOLPY_FLASHSIZE_16MB
#define OLD_FLASH_ADDRESS 0x310000
#else
#define OLD_FLASH_ADDRESS 0x190000
#endif

static const char* TAG = "storage";

static bool s_is_ok;
static volatile uint32_t s_change_count;
static bool s_has_new_marks; // the machine has to read the drive again

// Only one task can use the files at a time. Others wait until it is done.
static SemaphoreHandle_t s_files_lock;

/**
 * @brief Check if the internal flash was never used, so that it may be formatted.
 *
 * When a drive is formatted, the stick saves its place in the flash. In newer firmware the drive can
 * be in another place, and that part was never used as a drive.
 */
static bool is_flash_new(void)
{
    char saved[SETTINGS_FORMATTED_SIZE];
    if (!settings_read(SETTINGS_KEY_FORMATTED, saved, sizeof(saved)))
    {
        return true;
    }

    // Before version 0.9.0, the setting was "yes" instead of the place.
    bool is_old = strcmp(saved, "yes") == 0;
    uint32_t used_address = is_old ? OLD_FLASH_ADDRESS : strtoul(saved, NULL, 16);
    return used_address != drive_get_flash_address();
}

static void save_flash_address(void)
{
    char address[SETTINGS_FORMATTED_SIZE];
    snprintf(address, sizeof(address), "0x%" PRIx32, drive_get_flash_address());
    settings_save(SETTINGS_KEY_FORMATTED, address);
}

/**
 * @brief Mount the internal flash. Format it if it was never used.
 *
 * A drive that may have files on it is never formatted.
 */
static storage_fat_result_t mount_flash(void)
{
    const bool is_new = is_flash_new();
    storage_fat_result_t result = storage_fat_mount();

    if (result == STORAGE_FAT_NOT_FORMATTED && is_new)
    {
        ESP_LOGW(TAG, "this flash was never used, formatting it");
        if (storage_fat_format())
        {
            result = storage_fat_mount();
        }
    }

    if (result == STORAGE_FAT_OK)
    {
        storage_fat_mark_missing();
        if (is_new)
        {
            save_flash_address();
        }
    }

    return result;
}

static void lock_files(void)
{
    xSemaphoreTake(s_files_lock, portMAX_DELAY);
}

static void unlock_files(void)
{
    xSemaphoreGive(s_files_lock);
}

static bool open_files(void)
{
    if (!drive_open())
    {
        return false;
    }

    storage_fat_start();
    storage_fat_result_t result = drive_is_sd_card() ? storage_fat_mount() : mount_flash();
    return result == STORAGE_FAT_OK;
}

bool storage_start(void)
{
    s_files_lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_files_lock != NULL ? ESP_OK : ESP_ERR_NO_MEM);

    s_is_ok = open_files();
    if (!s_is_ok)
    {
        drive_set_owner(DRIVE_USER_MACHINE); // the stick can't do anything with it
    }

    ESP_LOGI(
        TAG,
        "%s, %lu sectors, %s",
        drive_get_name(),
        (unsigned long)drive_get_sector_count(),
        s_is_ok ? "ok" : "unreadable"
    );
    return s_is_ok;
}

void storage_show_to_machine(void)
{
    if (!s_is_ok)
    {
        return;
    }

    storage_fat_unmount();
    usb_drive_insert();
    drive_set_owner(DRIVE_USER_MACHINE);
    usb_drive_start();
}

bool storage_is_ok(void)
{
    return s_is_ok;
}

bool storage_is_taken(void)
{
    return drive_get_owner() == DRIVE_USER_STICK;
}

bool storage_is_busy(void)
{
    TaskHandle_t user = xSemaphoreGetMutexHolder(s_files_lock);
    return user != NULL && user != xTaskGetCurrentTaskHandle();
}

uint32_t storage_get_change_count(void)
{
    return s_change_count;
}

bool storage_take(void)
{
    if (!s_is_ok)
    {
        return false;
    }

    lock_files();
    drive_set_owner(DRIVE_USER_STICK);

    if (storage_fat_mount() != STORAGE_FAT_OK)
    {
        drive_set_owner(DRIVE_USER_MACHINE);
        unlock_files();
        return false;
    }

    s_has_new_marks = storage_fat_mark_missing();
    return true;
}

void storage_give(bool changed)
{
    storage_fat_unmount();
    changed = changed || s_has_new_marks;

    // Also reconnect if no machine is connected now. It can have given up during a long update.
    if (changed)
    {
        s_change_count++;
        usb_drive_disconnect();
        vTaskDelay(pdMS_TO_TICKS(RECONNECT_DELAY_MS));
    }

    usb_drive_insert();
    drive_set_owner(DRIVE_USER_MACHINE);

    if (changed)
    {
        usb_drive_connect();
    }

    unlock_files();
}

bool storage_borrow(void)
{
    if (!s_is_ok || usb_drive_get_ms_since_write() < IDLE_MS)
    {
        return false;
    }

    lock_files();

    if (storage_fat_mount() != STORAGE_FAT_OK)
    {
        unlock_files();
        return false;
    }

    return true;
}

void storage_return(void)
{
    storage_fat_unmount();
    unlock_files();
}

void storage_restart_when_safe(void)
{
    while (storage_is_taken())
    {
        vTaskDelay(pdMS_TO_TICKS(RESTART_CHECK_MS));
    }

    esp_restart();
}
