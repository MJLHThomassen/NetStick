#ifndef SYNC_NEW_FIRMWARE_H
#define SYNC_NEW_FIRMWARE_H

#include <stdbool.h>
#include <stddef.h>

#include "settings.h"
#include "sync.h"

// Asks the server if there is new firmware, and starts the update if the user wants it. The sync
// task sends the requests, so that the web page doesn't have to wait.

/**
 * @brief What the stick knows about new firmware.
 */
typedef struct sync_new_firmware_s
{
    char version[SETTINGS_FIRMWARE_VERSION_SIZE]; // or "" if the stick has the newest firmware
    char error[SYNC_MESSAGE_SIZE];                // why the last update failed, or ""
    bool is_starting; // the user wants it, but the download didn't start
} sync_new_firmware_t;

/**
 * @brief Get what the stick knows about new firmware.
 *
 * @param[out] firmware Gets the version and the state
 */
void sync_new_firmware_get(sync_new_firmware_t* firmware);

/**
 * @brief Get the answer of the server, with the version and what is new.
 *
 * @return JSON, or NULL if there is no new firmware. Free it with free().
 */
char* sync_new_firmware_copy_answer(void);

/**
 * @brief Ask the server for new firmware soon. Does nothing if that was just done.
 */
void sync_new_firmware_check(void);

/**
 * @brief Start the update. This returns right away.
 *
 * @param[in] version The version that the user saw
 *
 * @return false if this version is not available
 */
bool sync_new_firmware_install(const char* version);

#endif // SYNC_NEW_FIRMWARE_H
