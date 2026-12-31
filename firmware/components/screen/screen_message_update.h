#ifndef SCREEN_MESSAGE_UPDATE_H
#define SCREEN_MESSAGE_UPDATE_H

#include <stdbool.h>

#include "screen_state.h"

/**
 * @brief Draw that the stick is changing the drive, with the number of new files.
 *
 * @param[in] state The state of the stick
 * @param[in] is_upright true for 80 x 160 pixels
 */
void screen_message_update_draw_busy(const screen_state_t* state, bool is_upright);

/**
 * @brief Draw that the update is done.
 *
 * @param[in] state The state of the stick
 * @param[in] is_upright true for 80 x 160 pixels
 */
void screen_message_update_draw_done(const screen_state_t* state, bool is_upright);

#endif // SCREEN_MESSAGE_UPDATE_H
