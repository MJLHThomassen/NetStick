#ifndef FIRMWARE_UPDATE_H
#define FIRMWARE_UPDATE_H

#include <stdbool.h>
#include <stddef.h>

#include "settings.h"

// Replaces the firmware of the stick with a newer version.
//
// The flash has two places for firmware, called slots. The stick runs from one slot, and the new
// firmware is written to the other one, see firmware_update_image.h. After the restart, the new
// firmware has to reach the server within a few minutes. If it can't, the old firmware starts again.

/**
 * @brief How far the update is. This is saved, so the stick still knows it after a restart.
 */
typedef enum firmware_update_state_e
{
    FIRMWARE_UPDATE_NONE,     // there is no update
    FIRMWARE_UPDATE_LOADING,  // the new firmware is being downloaded. This is not saved.
    FIRMWARE_UPDATE_READY,    // the new firmware is in the other slot, but not started yet
    FIRMWARE_UPDATE_CHECKING, // the new firmware runs, and checks if everything works
    FIRMWARE_UPDATE_FAILED,   // the old firmware started again
} firmware_update_state_t;

/**
 * @brief Find out how far the update is. Call this early, right after settings_start().
 *
 * If this firmware is new, this also starts the check.
 */
void firmware_update_start(void);

/**
 * @brief Get how far the update is.
 *
 * @return The state
 */
firmware_update_state_t firmware_update_get_state(void);

/**
 * @brief Check if the stick is restarting with new firmware, or if new firmware checks itself.
 *
 * @return true if the user should wait
 */
bool firmware_update_is_busy(void);

/**
 * @brief Get the version of the new firmware.
 *
 * @param[out] version Gets the version, or "" if there is no update. Has room for
 *                     SETTINGS_FIRMWARE_VERSION_SIZE bytes.
 */
void firmware_update_get_version(char* version);

/**
 * @brief Get the id of the task from the server that started this update.
 *
 * @param[out] id Gets the id, or "" if the user started it on the stick. Has room for SETTINGS_FIRMWARE_TASK_SIZE bytes.
 */
void firmware_update_get_task(char* id);

/**
 * @brief Get the reason why the update failed.
 *
 * @param[out] message Gets a message for the user
 * @param[in] size Size of message. Use SETTINGS_FIRMWARE_ERROR_SIZE.
 */
void firmware_update_get_error(char* message, size_t size);

/**
 * @brief Remember that the download starts. This forgets an older update that didn't start yet.
 *
 * @param[in] version The new version
 */
void firmware_update_set_loading(const char* version);

/**
 * @brief Remember that the new firmware is in the other slot.
 *
 * @param[in] id The id of the task from the server, or "" if the user started it on the stick
 * @param[in] version The new version
 *
 * @return false if this can't be saved
 */
bool firmware_update_set_ready(const char* id, const char* version);

/**
 * @brief Restart with the new firmware. Only returns if that is not possible.
 *
 * @return A message for the user
 */
const char* firmware_update_install(void);

/**
 * @brief Keep this firmware, because it works. Does nothing if it isn't new.
 *
 * Call this when the stick can still get other firmware over Wi-Fi.
 *
 * @return true if the stick won't go back to the old firmware anymore
 */
bool firmware_update_confirm(void);

/**
 * @brief Forget the update.
 */
void firmware_update_clear(void);

#endif // FIRMWARE_UPDATE_H
