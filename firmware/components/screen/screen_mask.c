#include "screen_mask.h"

#include <string.h>

#include "screen_canvas.h"

screen_mask_t screen_mask_read(const uint8_t* file, size_t table_count, size_t index)
{
    const size_t header_size = table_count * sizeof(uint16_t);

    screen_mask_t mask;
    memcpy(&mask, &file[header_size + index * sizeof(mask)], sizeof(mask));
    return mask;
}

int screen_mask_get_amount(const uint8_t* file, const screen_mask_t* mask, int column, int row)
{
    const int row_size = (mask->width + 1) / 2;
    const uint8_t pair = file[mask->offset + row * row_size + column / 2];
    return column % 2 == 0 ? pair >> 4 : pair & 0x0F;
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
    for (int row = first_row; row < mask->height; row++)
    {
        for (int column = 0; column < mask->width; column++)
        {
            int amount = screen_mask_get_amount(file, mask, column, row);
            screen_canvas_mix(x + mask->left + column, y + mask->top + row, color, amount);
        }
    }
}
