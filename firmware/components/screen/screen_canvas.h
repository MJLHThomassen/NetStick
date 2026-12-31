#ifndef SCREEN_CANVAS_H
#define SCREEN_CANVAS_H

#include <stdbool.h>
#include <stdint.h>

#include "screen_color.h"

// The picture for the screen. We first draw it in memory, and then send it to the screen.
// The point (0, 0) is at the top left.

#define SCREEN_CANVAS_LONG_SIDE   160
#define SCREEN_CANVAS_SHORT_SIDE  80
#define SCREEN_CANVAS_PIXEL_COUNT (SCREEN_CANVAS_LONG_SIDE * SCREEN_CANVAS_SHORT_SIDE)

/**
 * @brief Start a new picture with one color.
 *
 * @param[in] is_upright true for 80 x 160 pixels, false for 160 x 80 pixels
 * @param[in] color The color
 */
void screen_canvas_clear(bool is_upright, screen_color_t color);

/**
 * @brief Check if the picture is higher than it is wide.
 *
 * @return true for 80 x 160 pixels
 */
bool screen_canvas_is_upright(void);

/**
 * @brief Get the width of the picture.
 *
 * @return The number of pixels
 */
int screen_canvas_get_width(void);

/**
 * @brief Get the height of the picture.
 *
 * @return The number of pixels
 */
int screen_canvas_get_height(void);

/**
 * @brief Draw a box. Parts outside the picture are ignored.
 *
 * @param[in] x The left side
 * @param[in] y The top
 * @param[in] width The width in pixels
 * @param[in] height The height in pixels
 * @param[in] color The color
 */
void screen_canvas_fill(int x, int y, int width, int height, screen_color_t color);

/**
 * @brief Mix a color into one pixel.
 *
 * @param[in] x The column
 * @param[in] y The row
 * @param[in] color The color
 * @param[in] amount From 0 (keep the old color) to 15 (only the new color)
 */
void screen_canvas_mix(int x, int y, screen_color_t color, int amount);

/**
 * @brief Get the finished picture. The panel can change it. After that, start a new picture.
 *
 * @return All pixels, row by row. Every pixel has 5 bits red, 6 bits green and 5 bits blue.
 */
uint16_t* screen_canvas_get_pixels(void);

#endif // SCREEN_CANVAS_H
