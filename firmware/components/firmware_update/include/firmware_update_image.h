#ifndef FIRMWARE_UPDATE_IMAGE_H
#define FIRMWARE_UPDATE_IMAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "settings.h"

// Writes new firmware to the slot that is not used now. The machine can use the drive meanwhile.

#define FIRMWARE_UPDATE_SHA_SIZE       65 // 64 hex letters
#define FIRMWARE_UPDATE_SIGNATURE_SIZE 89 // 88 letters of base64

/**
 * @brief New firmware, as described by GitHub or the server.
 */
typedef struct firmware_update_image_s
{
    char version[SETTINGS_FIRMWARE_VERSION_SIZE];
    uint32_t size;
    char sha[FIRMWARE_UPDATE_SHA_SIZE];
    char signature[FIRMWARE_UPDATE_SIGNATURE_SIZE];
} firmware_update_image_t;

/**
 * @brief Check if a version is newer than the firmware on this stick.
 *
 * @param[in] version For example "1.2.3"
 *
 * @return true if it is newer
 */
bool firmware_update_image_is_new(const char* version);

/**
 * @brief Check if this stick may install the firmware: it has to be real, new, and for this board.
 *
 * @param[in] image The firmware
 *
 * @return NULL if it may, or a message for the user
 */
const char* firmware_update_image_check(const firmware_update_image_t* image);

/**
 * @brief Check if the complete firmware is in the free slot.
 *
 * @param[in] image The firmware
 *
 * @return true if it is there and has the right SHA-256
 */
bool firmware_update_image_is_complete(const firmware_update_image_t* image);

/**
 * @brief Start to write. If the same firmware was only partly written, this continues there.
 *
 * @param[in] image The firmware
 * @param[out] written Gets the number of bytes that are already written
 *
 * @return false if it can't be written
 */
bool firmware_update_image_open(const firmware_update_image_t* image, uint32_t* written);

/**
 * @brief Write the next part.
 *
 * @param[in] data The bytes
 * @param[in] size Number of bytes
 *
 * @return false if it can't be written, or if there are too many bytes
 */
bool firmware_update_image_write(const void* data, size_t size);

/**
 * @brief Get how much of the firmware is written.
 *
 * @return From 0 to 100
 */
int firmware_update_image_get_percent(void);

/**
 * @brief Get the number of bytes that are written.
 *
 * @return Number of bytes
 */
uint32_t firmware_update_image_get_written(void);

/**
 * @brief Finish writing, and forget what was written if it is not complete or not right.
 *
 * @return true if the firmware is ready
 */
bool firmware_update_image_finish(void);

#endif // FIRMWARE_UPDATE_IMAGE_H
