#ifndef SCREEN_H
#define SCREEN_H

#include <stdbool.h>
#include <stdint.h>

#include "screen_settings.h"

// The small screen on the stick. It shows the state of the stick by itself. On a board without a
// screen, these functions do nothing.

#define SCREEN_PIXEL_COUNT (160 * 80)

/**
 * @brief Start the screen. It begins with the logo.
 */
void screen_start(void);

/**
 * @brief Check if the board has a screen.
 *
 * @return true if there is a screen
 */
bool screen_is_available(void);

/**
 * @brief Count down to the factory reset while the button is held.
 *
 * @param[in] seconds_left Seconds until the reset, or 0 if the button is not held
 */
void screen_set_reset_countdown(int seconds_left);

/**
 * @brief Show the address of the stick's page, so that a phone can get access.
 *
 * @param[in] seconds How long the page waits for a phone, or 0 to stop
 */
void screen_show_access(int seconds);

/**
 * @brief Draw a page for the preview in the browser. The screen itself doesn't change.
 *
 * @param[in] page The page
 * @param[in] is_upright true for 80 x 160 pixels, false for 160 x 80 pixels
 * @param[out] pixels Gets SCREEN_PIXEL_COUNT pixels, row by row. Every pixel has 5 bits red, 6 bits
 *                    green and 5 bits blue.
 *
 * @return false if the page has nothing to show now
 */
bool screen_draw_preview(screen_page_t page, bool is_upright, uint16_t* pixels);

#endif // SCREEN_H
