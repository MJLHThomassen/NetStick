#ifndef SYNC_NEW_FIRMWARE_TASK_H
#define SYNC_NEW_FIRMWARE_TASK_H

// The part of sync_new_firmware.c for the sync task.

/**
 * @brief Prepare to look for new firmware. Call this once, before the other functions.
 */
void sync_new_firmware_prepare(void);

/**
 * @brief Look for new firmware or download it, if that is needed now. The stick has to be online.
 */
void sync_new_firmware_run(void);

/**
 * @brief Remember why an update failed, to show it on the web page.
 *
 * @param[in] message The message for the user
 */
void sync_new_firmware_set_error(const char* message);

#endif // SYNC_NEW_FIRMWARE_TASK_H
