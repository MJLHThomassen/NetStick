#ifndef SCREEN_TEXT_H
#define SCREEN_TEXT_H

#include "assets/screen_assets.h"
#include "screen_color.h"

/**
 * @brief Where a text is compared to its x.
 */
typedef enum screen_align_e
{
    SCREEN_ALIGN_LEFT,   // the text starts at x
    SCREEN_ALIGN_CENTER, // the middle is at x
    SCREEN_ALIGN_RIGHT,  // the text ends at x
} screen_align_t;

/**
 * @brief Get the width of a text.
 *
 * @param[in] font The font
 * @param[in] text The text
 *
 * @return The number of pixels
 */
int screen_text_get_width(screen_font_t font, const char* text);

/**
 * @brief Draw a text on one line.
 *
 * @param[in] font The font
 * @param[in] x The place, see align
 * @param[in] y The bottom of the letters, without the part of letters like "g" that is lower
 * @param[in] align Where the text is compared to x
 * @param[in] color The color
 * @param[in] text The text
 */
void screen_text_draw(
    screen_font_t font, int x, int y, screen_align_t align, screen_color_t color, const char* text
);

/**
 * @brief Draw a text on one line. If it is too long, "…" replaces its middle.
 *
 * @param[in] max_width The room in pixels
 */
void screen_text_draw_short(
    screen_font_t font,
    int x,
    int y,
    screen_align_t align,
    screen_color_t color,
    int max_width,
    const char* text
);

#endif // SCREEN_TEXT_H
