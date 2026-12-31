#ifndef SCREEN_FIRMWARE_H
#define SCREEN_FIRMWARE_H

#include <stdbool.h>

#include "screen_state.h"

// Shows an update of the firmware: first the download, then the wait until the machine doesn't use
// the drive, and then the restart.

/**
 * @brief Draw the download, with a bar that shows how much is done.
 *
 * @param[in] state The state of the stick
 * @param[in] is_upright true for 80 x 160 pixels
 */
void screen_firmware_draw_loading(const screen_state_t* state, bool is_upright);

/**
 * @brief Draw that the new firmware waits until the machine doesn't use the drive.
 */
void screen_firmware_draw_waiting(const screen_state_t* state, bool is_upright);

/**
 * @brief Draw that the stick restarts with the new firmware, or that the new firmware checks itself.
 */
void screen_firmware_draw_busy(const screen_state_t* state, bool is_upright);

#endif // SCREEN_FIRMWARE_H
