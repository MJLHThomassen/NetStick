#ifndef SCREEN_ICON_H
#define SCREEN_ICON_H

#include "assets/screen_assets.h"
#include "screen_color.h"

/**
 * @brief Draw an icon.
 *
 * @param[in] icon The icon
 * @param[in] x The left side. For a cross, the ring and the factory reset it is the middle.
 * @param[in] y The top, or the middle
 * @param[in] color The color
 */
void screen_icon_draw(screen_icon_t icon, int x, int y, screen_color_t color);

/**
 * @brief Draw an icon with a round cross on it, for a problem.
 *
 * @param[in] x The middle of the cross
 * @param[in] y The middle of the cross
 * @param[in] color The color of the cross
 * @param[in] background The color behind the icon, for an edge around the cross
 */
void screen_icon_draw_cross(int x, int y, screen_color_t color, screen_color_t background);

/**
 * @brief Draw a smaller cross, for an icon in the bar at the top.
 */
void screen_icon_draw_small_cross(int x, int y, screen_color_t color, screen_color_t background);

/**
 * @brief Draw the Wi-Fi icon with a number of arcs.
 *
 * @param[in] x The left side
 * @param[in] y The top
 * @param[in] arcs How many arcs have the color, from 0 to 3
 * @param[in] color The color
 * @param[in] off_color The color of the other arcs
 */
void screen_icon_draw_wifi(int x, int y, int arcs, screen_color_t color, screen_color_t off_color);

/**
 * @brief Draw a small Wi-Fi icon with a number of arcs, for the bar at the top.
 */
void screen_icon_draw_small_wifi(
    int x, int y, int arcs, screen_color_t color, screen_color_t off_color
);

/**
 * @brief Draw a large Wi-Fi icon with a number of arcs.
 */
void screen_icon_draw_large_wifi(
    int x, int y, int arcs, screen_color_t color, screen_color_t off_color
);

/**
 * @brief Draw an SD card that shows how full it is.
 *
 * @param[in] x The left side
 * @param[in] y The top
 * @param[in] used_part From 0.0 (empty) to 1.0 (full)
 */
void screen_icon_draw_storage(int x, int y, float used_part);

/**
 * @brief Draw a ring that shows how much time is left.
 *
 * @param[in] x The middle
 * @param[in] y The middle
 * @param[in] part The part that has the color, from 0.0 to 1.0. It starts at the top.
 * @param[in] color The color
 * @param[in] off_color The color of the rest
 */
void screen_icon_draw_ring(
    int x, int y, float part, screen_color_t color, screen_color_t off_color
);

#endif // SCREEN_ICON_H
