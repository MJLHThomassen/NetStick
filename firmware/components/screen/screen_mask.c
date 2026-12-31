#include "screen_mask.h"

#include <stdbool.h>
#include <string.h>

#include "screen_canvas.h"

screen_mask_t screen_mask_read(const uint8_t* file, size_t table_count, size_t index)
{
    const size_t header_size = table_count * sizeof(uint16_t);

    screen_mask_t mask;
    memcpy(&mask, &file[header_size + index * sizeof(mask)], sizeof(mask));
    return mask;
}

/**
 * @brief Read some bits. The first bit of a byte is the highest one.
 */
static uint8_t read_bits(screen_mask_reader_t* reader, int count)
{
    uint8_t value = 0;

    for (int i = 0; i < count; i++)
    {
        const uint8_t byte = reader->bytes[reader->bit / 8];
        const uint8_t bit = (byte >> (7 - reader->bit % 8)) & 1;
        value = (uint8_t)(value << 1 | bit);
        reader->bit++;
    }

    return value;
}

void screen_mask_reader_start(
    screen_mask_reader_t* reader, const uint8_t* file, const screen_mask_t* mask
)
{
    *reader = (screen_mask_reader_t){.bytes = &file[mask->offset], .width = mask->width};
}

void screen_mask_reader_next_row(screen_mask_reader_t* reader)
{
    uint8_t before = 0;

    for (int column = 0; column < reader->width; column++)
    {
        // The row still has the pixels of the row above.
        const bool is_same_as_above = read_bits(reader, 1) == 1;
        if (!is_same_as_above)
        {
            const bool is_same_as_before = read_bits(reader, 1) == 1;
            reader->row[column] = is_same_as_before ? before : read_bits(reader, 4);
        }

        before = reader->row[column];
    }
}

void screen_mask_draw(
    const uint8_t* file,
    const screen_mask_t* mask,
    int x,
    int y,
    int first_row,
    screen_color_t color
)
{
    screen_mask_reader_t reader;
    screen_mask_reader_start(&reader, file, mask);

    for (int row = 0; row < mask->height; row++)
    {
        screen_mask_reader_next_row(&reader);

        for (int column = 0; row >= first_row && column < mask->width; column++)
        {
            int amount = reader.row[column];
            screen_canvas_mix(x + mask->left + column, y + mask->top + row, color, amount);
        }
    }
}
