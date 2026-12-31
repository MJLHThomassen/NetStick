#ifndef SCREEN_TEXT_BLOCK_H
#define SCREEN_TEXT_BLOCK_H

#include "screen_text.h"

#define SCREEN_TEXT_BLOCK_MAX_LINES 3

/**
 * @brief A way to show a text: a font, and how many lines it can use.
 */
typedef struct screen_text_size_s
{
    screen_font_t font;
    int max_lines;
} screen_text_size_t;

// The number of sizes in a list.
#define SCREEN_TEXT_SIZE_COUNT(SIZES) ((int)(sizeof(SIZES) / sizeof((SIZES)[0])))

/**
 * @brief Where a block of text goes.
 */
typedef struct screen_text_place_s
{
    int x;
    int middle_y; // the lines are around this height
    int width;    // the room for every line
    screen_align_t align;
    screen_color_t color;
} screen_text_place_t;

/**
 * @brief Draw a text as large as possible, on one or more lines.
 *
 * It uses the first size that fits. If none fits, it uses the last one and leaves out the middle.
 *
 * @param[in] place Where to draw it
 * @param[in] sizes The sizes to try, the best one first
 * @param[in] size_count The number of sizes
 * @param[in] text The text
 */
void screen_text_block_draw(
    const screen_text_place_t* place,
    const screen_text_size_t* sizes,
    int size_count,
    const char* text
);

#endif // SCREEN_TEXT_BLOCK_H
