#ifndef SYNC_RELEASE_H
#define SYNC_RELEASE_H

#include <stdbool.h>

#include <cJSON.h>

#include "firmware_update_image.h"

// Reads firmware.json, which describes the newest release on GitHub. tools/sign.mjs makes it.

/**
 * @brief The newest firmware for this board.
 */
typedef struct sync_release_s
{
    firmware_update_image_t image; // the version is "" if the stick has the newest firmware
    char* news;                    // JSON for the web page, or NULL. Free it with free().
} sync_release_t;

/**
 * @brief Ask GitHub for the newest release.
 *
 * @param[out] release Gets the release
 *
 * @return false if there was no good answer
 */
bool sync_release_get(sync_release_t* release);

/**
 * @brief Read the size, SHA-256 and signature of firmware.
 *
 * @param[in] json The description, from firmware.json or from the task of the server
 * @param[in] version The version of this firmware, or NULL
 * @param[out] image Gets the description
 *
 * @return false if something is missing
 */
bool sync_release_parse_image(
    const cJSON* json, const char* version, firmware_update_image_t* image
);

#endif // SYNC_RELEASE_H
