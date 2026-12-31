#ifndef SCREEN_MASK_H
#define SCREEN_MASK_H

#include <stddef.h>
#include <stdint.h>

#include "screen_color.h"

// Letters and icons are masks: small pictures that say how much color every pixel gets.
// tools/screen_assets.py makes them. A file with masks has:
//   - the number of masks in every table (2 bytes each)
//   - all masks (screen_mask_t)
//   - the pixels of all masks. Every mask starts with a new byte.
//
// Many pixels are the same as the one above or before them, so those are only one or two bits:
//   1       the same as the pixel above
//   01      the same as the pixel before
//   00xxxx  another amount of color, from 0 (nothing) to 15 (all)
// Outside the mask, the amount is 0.

#define SCREEN_MASK_MAX_WIDTH 255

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
 * @brief Reads the pixels of a mask, one row at a time.
 */
typedef struct screen_mask_reader_s
{
    const uint8_t* bytes;
    int bit; // the number of the next bit
    int width;
    uint8_t row[SCREEN_MASK_MAX_WIDTH]; // how much color every pixel of the row gets, from 0 to 15
} screen_mask_reader_t;

/**
 * @brief Start to read the pixels of a mask.
 *
 * @param[out] reader The reader
 * @param[in] file The file
 * @param[in] mask The mask
 */
void screen_mask_reader_start(
    screen_mask_reader_t* reader, const uint8_t* file, const screen_mask_t* mask
);

/**
 * @brief Read the next row. Don't read more rows than the mask has.
 *
 * @param[in,out] reader The reader. Its row gets the pixels.
 */
void screen_mask_reader_next_row(screen_mask_reader_t* reader);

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
