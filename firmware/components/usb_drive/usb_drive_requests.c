// Answers the machine when it uses the drive.
//
// TinyUSB calls the tud_ functions in this file. Their names are chosen by TinyUSB, and "cb" means
// callback. The machine sends SCSI commands: a standard language for drives.
#include <string.h>

#include <esp_log.h>
#include <tusb.h>

#include "drive.h"
#include "usb_drive.h"
#include "usb_drive_activity.h"

#define TRANSFER_FAILED (-1)

// Reasons from the SCSI standard, for a request that didn't work.
#define REASON_NO_MEDIUM       0x3A
#define REASON_WRITE_ERROR     0x0C
#define REASON_READ_ERROR      0x11
#define REASON_UNKNOWN_COMMAND 0x20

static const char* TAG = "usb_drive_requests";

/**
 * @brief Check if the machine can use the drive now. If not, tell it that the drive is empty.
 */
static bool check_ready(uint8_t lun)
{
    if (drive_get_owner() == DRIVE_USER_MACHINE && !usb_drive_activity_is_ejected())
    {
        return true;
    }

    tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, REASON_NO_MEDIUM, 0);
    return false;
}

/**
 * @brief Check if a request is for whole sectors that exist.
 */
static bool check_range(uint32_t first_sector, uint32_t offset, uint32_t size)
{
    uint32_t sector_size = drive_get_sector_size();

    return offset == 0 && size % sector_size == 0 &&
           first_sector + size / sector_size <= drive_get_sector_count();
}

/**
 * @brief Tell the machine why a read or write didn't work.
 */
static int32_t report_failure(uint8_t lun, uint8_t reason)
{
    // The stick may have taken the drive a moment ago. Then it is not a real error.
    if (check_ready(lun))
    {
        ESP_LOGE(TAG, "USB %s failed", reason == REASON_READ_ERROR ? "read" : "write");
        tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, reason, 0);
    }

    return TRANSFER_FAILED;
}

int32_t tud_msc_read10_cb(
    uint8_t lun, uint32_t first_sector, uint32_t offset, void* buffer, uint32_t size
)
{
    if (!check_range(first_sector, offset, size) || !check_ready(lun))
    {
        return TRANSFER_FAILED;
    }

    uint32_t count = size / drive_get_sector_size();
    if (!drive_read(DRIVE_USER_MACHINE, first_sector, count, buffer))
    {
        return report_failure(lun, REASON_READ_ERROR);
    }

    usb_drive_activity_add_read();
    return (int32_t)size;
}

int32_t tud_msc_write10_cb(
    uint8_t lun, uint32_t first_sector, uint32_t offset, uint8_t* buffer, uint32_t size
)
{
    if (!check_range(first_sector, offset, size) || !check_ready(lun))
    {
        return TRANSFER_FAILED;
    }

    uint32_t count = size / drive_get_sector_size();
    usb_drive_activity_start_write();
    bool ok = drive_write(DRIVE_USER_MACHINE, first_sector, count, buffer) && drive_flush();
    usb_drive_activity_end_write();

    return ok ? (int32_t)size : report_failure(lun, REASON_WRITE_ERROR);
}

bool tud_msc_test_unit_ready_cb(uint8_t lun)
{
    return check_ready(lun);
}

void tud_msc_capacity_cb(uint8_t lun, uint32_t* sector_count, uint16_t* sector_size)
{
    *sector_count = drive_get_sector_count();
    *sector_size = (uint16_t)drive_get_sector_size();
}

void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor[8], uint8_t product[16], uint8_t version[4])
{
    // These have a fixed length, so they are filled with spaces and have no '\0' at the end.
    memcpy(vendor, "NetStick", 8);
    memcpy(product, "USB Drive       ", 16);
    memcpy(version, "1.0 ", 4);
}

bool tud_msc_start_stop_cb(uint8_t lun, uint8_t power_condition, bool start, bool load_eject)
{
    if (load_eject)
    {
        usb_drive_activity_set_ejected(!start);
    }

    return true;
}

int32_t tud_msc_scsi_cb(uint8_t lun, const uint8_t command[16], void* buffer, uint16_t size)
{
    if (command[0] == SCSI_CMD_PREVENT_ALLOW_MEDIUM_REMOVAL)
    {
        return 0; // nothing to do, but Windows wants an answer
    }

    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, REASON_UNKNOWN_COMMAND, 0);
    return TRANSFER_FAILED;
}

void tud_mount_cb(void)
{
    // The machine has just connected.
    usb_drive_insert();
}
