#ifndef USB_DRIVE_H
#define USB_DRIVE_H

#include <stdbool.h>
#include <stdint.h>

// Shows the drive to the machine, as a normal USB stick.

/**
 * @brief Start USB.
 */
void usb_drive_start(void);

/**
 * @brief Check if a machine or PC is connected.
 *
 * @return true if it is connected
 */
bool usb_drive_is_connected(void);

/**
 * @brief Disconnect from the machine, as if the stick is pulled out.
 */
void usb_drive_disconnect(void);

/**
 * @brief Connect to the machine again.
 */
void usb_drive_connect(void);

/**
 * @brief Forget that the machine ejected the drive, and start to count the idle time again.
 */
void usb_drive_insert(void);

/**
 * @brief Get how long ago the machine used the drive.
 *
 * @return Milliseconds, or INT64_MAX if the machine doesn't use the drive at all
 */
int64_t usb_drive_get_idle_ms(void);

/**
 * @brief Get how long ago the machine wrote something.
 *
 * @return Milliseconds, or INT64_MAX if the machine never wrote anything
 */
int64_t usb_drive_get_ms_since_write(void);

/**
 * @brief Get how often the machine wrote something. If this changes, the files can be different.
 *
 * @return The number of writes since the stick started
 */
uint32_t usb_drive_get_write_count(void);

#endif // USB_DRIVE_H
