#ifndef SYNC_NEW_FIRMWARE_TASK_H
#define SYNC_NEW_FIRMWARE_TASK_H

// The part of sync_new_firmware.c for the sync task.

/**
 * @brief Prepare to look for new firmware. Call this once, before the other functions.
 */
void sync_new_firmware_prepare(void);

/**
 * @brief Send the requests that are needed now. Most of the time there are none.
 *
 * The server has to know the version of the stick, so call sync_about_send() first.
 */
void sync_new_firmware_run(void);

/**
 * @brief Remember why an update failed, to show it on the web page.
 *
 * @param[in] message The message for the user
 */
void sync_new_firmware_set_error(const char* message);

/**
 * @brief Forget everything, because the stick has another server or was removed.
 */
void sync_new_firmware_reset(void);

#endif // SYNC_NEW_FIRMWARE_TASK_H
