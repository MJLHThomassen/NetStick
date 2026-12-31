#ifndef SCREEN_PANEL_H
#define SCREEN_PANEL_H

#include <stdbool.h>
#include <stdint.h>

// The screen itself: a panel of 160 x 80 pixels with an ST7735 chip.

/**
 * @brief Start the panel. The light stays off until screen_panel_turn_on_light().
 *
 * @return true if it worked
 */
bool screen_panel_start(void);

/**
 * @brief Send a picture to the panel, and wait until it is sent.
 *
 * @param[in,out] pixels The picture from screen_canvas_get_pixels(). The bytes in it are swapped.
 * @param[in] turn 0, 90, 180 or 270 degrees. For 90 and 270 the picture is upright.
 */
void screen_panel_show(uint16_t* pixels, int turn);

/**
 * @brief Turn on the light behind the panel.
 */
void screen_panel_turn_on_light(void);

#endif // SCREEN_PANEL_H
