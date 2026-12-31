#include "drive.h"

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <sdkconfig.h>

#include "drive_flash.h"
#include "drive_sd_card.h"

// Only the task that holds this lock can use the drive. The other task waits.
static SemaphoreHandle_t s_lock;

static volatile drive_user_t s_owner = DRIVE_USER_STICK;
static bool s_is_sd_card;
static uint32_t s_sector_count;
static uint32_t s_sector_size;

static void lock_drive(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
}

static void unlock_drive(void)
{
    xSemaphoreGive(s_lock);
}

static bool open_sd_card(void)
{
#if CONFIG_NETSTICK_SD
    if (drive_sd_card_open())
    {
        s_sector_count = drive_sd_card_get_sector_count();
        s_sector_size = drive_sd_card_get_sector_size();
        return true;
    }
#endif

    return false;
}

static bool open_flash(void)
{
    s_sector_count = drive_flash_open();
    s_sector_size = DRIVE_FLASH_SECTOR_SIZE;
    return s_sector_count > 0;
}

static bool read_sectors(uint32_t first_sector, uint32_t count, void* data)
{
#if CONFIG_NETSTICK_SD
    if (s_is_sd_card)
    {
        return drive_sd_card_read(first_sector, count, data);
    }
#endif

    return drive_flash_read(first_sector, count, data);
}

static bool write_sectors(uint32_t first_sector, uint32_t count, const void* data)
{
#if CONFIG_NETSTICK_SD
    if (s_is_sd_card)
    {
        return drive_sd_card_write(first_sector, count, data);
    }
#endif

    return drive_flash_write(first_sector, count, data);
}

bool drive_open(void)
{
    s_lock = xSemaphoreCreateMutex();
    s_is_sd_card = open_sd_card();
    return s_is_sd_card || open_flash();
}

bool drive_is_sd_card(void)
{
    return s_is_sd_card;
}

const char* drive_get_name(void)
{
    return s_is_sd_card ? "SD card" : "Internal flash";
}

uint32_t drive_get_sector_count(void)
{
    return s_sector_count;
}

uint32_t drive_get_real_sector_count(void)
{
    return s_is_sd_card ? s_sector_count : drive_flash_get_real_sector_count();
}

uint32_t drive_get_flash_address(void)
{
    return drive_flash_get_address();
}

uint32_t drive_get_sector_size(void)
{
    return s_sector_size;
}

void drive_set_owner(drive_user_t owner)
{
    lock_drive();
    s_owner = owner;
    unlock_drive();
}

drive_user_t drive_get_owner(void)
{
    return s_owner;
}

bool drive_read(drive_user_t user, uint32_t first_sector, uint32_t count, void* data)
{
    lock_drive();
    bool allowed = user == DRIVE_USER_STICK || user == s_owner;
    bool ok = allowed && read_sectors(first_sector, count, data);
    unlock_drive();

    return ok;
}

bool drive_write(drive_user_t user, uint32_t first_sector, uint32_t count, const void* data)
{
    lock_drive();
    bool allowed = user == s_owner;
    bool ok = allowed && write_sectors(first_sector, count, data);
    unlock_drive();

    return ok;
}

bool drive_flush(void)
{
    if (s_is_sd_card)
    {
        return true; // the SD card has no data in memory
    }

    lock_drive();
    bool ok = drive_flash_flush();
    unlock_drive();

    return ok;
}
