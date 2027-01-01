#ifndef SCREEN_SETUP_H
#define SCREEN_SETUP_H

#include "screen_state.h"

/**
 * @brief Draw the QR code for the next step of the setup, at the top left.
 *
 * It connects a phone to the setup network. If there is a phone already, it opens the setup page.
 *
 * @param[in] state The state of the stick
 * @param[in] size SCREEN_QR_LARGE or SCREEN_QR_SMALL
 */
void screen_setup_draw_qr(const screen_state_t* state, int size);

/**
 * @brief Get the text that belongs to the QR code.
 *
 * @return The name of the setup network, or the address of the setup page
 */
const char* screen_setup_get_text(const screen_state_t* state);

#endif // SCREEN_SETUP_H
