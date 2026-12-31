#ifndef SCREEN_MASK_H
#define SCREEN_MASK_H

#include <stddef.h>
#include <stdint.h>

#include "screen_color.h"

// Letters and icons are masks: small pictures that say how much color every pixel gets.
// tools/screen_assets.py makes them. A file with masks has:
//   - the number of masks in every table (2 bytes each)
//   - all masks (screen_mask_t)
//   - the pixels of all masks, two in every byte. Every row starts with a new byte.

typedef struct screen_mask_s
{
    uint32_t offset;  // where its pixels are in the file
    uint16_t code;    // the number of the letter in Unicode
    uint16_t advance; // the space that the letter needs, in 1/64 pixel
    uint8_t width;
    uint8_t height;
    int8_t left; // where the mask starts, from the point where it is drawn
    int8_t top;
} screen_mask_t;

/**
 * @brief Read a mask from a file.
 *
 * @param[in] file The file
 * @param[in] table_count The number of tables in the file
 * @param[in] index The number of the mask, counted from the first table
 *
 * @return The mask
 */
screen_mask_t screen_mask_read(const uint8_t* file, size_t table_count, size_t index);

/**
 * @brief Get how much color a pixel of a mask gets.
 *
 * @param[in] file The file
 * @param[in] mask The mask
 * @param[in] column The column in the mask
 * @param[in] row The row in the mask
 *
 * @return From 0 (nothing) to 15 (all)
 */
int screen_mask_get_amount(const uint8_t* file, const screen_mask_t* mask, int column, int row);

/**
 * @brief Draw some rows of a mask.
 *
 * @param[in] file The file
 * @param[in] mask The mask
 * @param[in] x Where to draw it
 * @param[in] y Where to draw it
 * @param[in] first_row The first row to draw. Use 0 to draw everything.
 * @param[in] color The color
 */
void screen_mask_draw(
    const uint8_t* file,
    const screen_mask_t* mask,
    int x,
    int y,
    int first_row,
    screen_color_t color
);

#endif // SCREEN_MASK_H
