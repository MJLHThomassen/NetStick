#ifndef SCREEN_LETTERS_H
#define SCREEN_LETTERS_H

#include <stddef.h>
#include <stdint.h>

#include "assets/screen_assets.h"
#include "screen_text.h"

// A text as a list of letters. That is easier to measure and cut than UTF-8, where one letter can
// be more than one byte.

#define SCREEN_LETTERS_MAX 256

typedef struct screen_letters_s
{
    uint16_t codes[SCREEN_LETTERS_MAX]; // the numbers of the letters in Unicode
    int count;
} screen_letters_t;

/**
 * @brief Read the letters of a text.
 *
 * @param[in] text The text in UTF-8. What doesn't fit is left out.
 * @param[out] letters Gets the letters
 */
void screen_letters_read(const char* text, screen_letters_t* letters);

/**
 * @brief Get the width of some letters.
 *
 * @param[in] font The font
 * @param[in] codes The first letter
 * @param[in] count The number of letters
 *
 * @return The number of pixels
 */
int screen_letters_get_width(screen_font_t font, const uint16_t* codes, int count);

/**
 * @brief Draw some letters on one line. See screen_text_draw().
 */
void screen_letters_draw(
    screen_font_t font,
    int x,
    int y,
    screen_align_t align,
    screen_color_t color,
    const uint16_t* codes,
    int count
);

/**
 * @brief Replace the middle by "…". The start and the end of a name say the most.
 *
 * @param[in] letters All letters
 * @param[in] keep_count How many letters to keep
 * @param[out] result Gets the shorter text
 */
void screen_letters_cut(const screen_letters_t* letters, int keep_count, screen_letters_t* result);

#endif // SCREEN_LETTERS_H
