#ifndef USB_DRIVE_ACTIVITY_H
#define USB_DRIVE_ACTIVITY_H

#include <stdbool.h>

// Remembers when the machine used the drive. The public functions are in include/usb_drive.h.

/**
 * @brief Call this when the machine has read something.
 */
void usb_drive_activity_add_read(void);

/**
 * @brief Call this before the machine writes something.
 */
void usb_drive_activity_start_write(void);

/**
 * @brief Call this when the machine has written something.
 */
void usb_drive_activity_end_write(void);

/**
 * @brief Remember if the machine ejected the drive.
 *
 * @param[in] ejected true if it was ejected
 */
void usb_drive_activity_set_ejected(bool ejected);

/**
 * @brief Check if the machine ejected the drive.
 *
 * @return true if it was ejected
 */
bool usb_drive_activity_is_ejected(void);

#endif // USB_DRIVE_ACTIVITY_H
