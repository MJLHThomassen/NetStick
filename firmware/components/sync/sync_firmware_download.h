#ifndef SYNC_FIRMWARE_DOWNLOAD_H
#define SYNC_FIRMWARE_DOWNLOAD_H

#include "firmware_update_image.h"

// Downloads new firmware from GitHub to the slot that is not used. The machine can keep using the
// drive.

/**
 * @brief Download new firmware. sync_firmware_run() starts it later.
 *
 * @param[in] image The firmware
 * @param[in] id The id of the task from the server, or "" if the user started this on the stick
 *
 * @return NULL if it is on the stick, or a message for the user
 */
const char* sync_firmware_download(const firmware_update_image_t* image, const char* id);

#endif // SYNC_FIRMWARE_DOWNLOAD_H
