#include "screen_canvas.h"

#include <esp_attr.h>

#define MAX_AMOUNT 15

// DMA: the hardware reads this memory by itself while it sends the picture.
static DMA_ATTR uint16_t s_pixels[SCREEN_CANVAS_PIXEL_COUNT];
static int s_width = SCREEN_CANVAS_LONG_SIDE;
static int s_height = SCREEN_CANVAS_SHORT_SIDE;

/**
 * @brief Make a color smaller, so that it fits in 16 bits.
 */
static uint16_t pack_color(screen_color_t color)
{
    return (uint16_t)(((color >> 8) & 0xF800) | ((color >> 5) & 0x07E0) | ((color >> 3) & 0x001F));
}

/**
 * @brief Mix one part of a color: the red, the green or the blue.
 */
static uint32_t mix_part(uint32_t old_part, uint32_t new_part, int amount)
{
    return (old_part * (MAX_AMOUNT - amount) + new_part * amount + MAX_AMOUNT / 2) / MAX_AMOUNT;
}

void screen_canvas_clear(bool is_upright, screen_color_t color)
{
    s_width = is_upright ? SCREEN_CANVAS_SHORT_SIDE : SCREEN_CANVAS_LONG_SIDE;
    s_height = is_upright ? SCREEN_CANVAS_LONG_SIDE : SCREEN_CANVAS_SHORT_SIDE;
    screen_canvas_fill(0, 0, s_width, s_height, color);
}

bool screen_canvas_is_upright(void)
{
    return s_height > s_width;
}

int screen_canvas_get_width(void)
{
    return s_width;
}

int screen_canvas_get_height(void)
{
    return s_height;
}

void screen_canvas_fill(int x, int y, int width, int height, screen_color_t color)
{
    const uint16_t packed = pack_color(color);
    const int left = x > 0 ? x : 0;
    const int top = y > 0 ? y : 0;
    const int right = x + width < s_width ? x + width : s_width;
    const int bottom = y + height < s_height ? y + height : s_height;

    for (int row = top; row < bottom; row++)
    {
        for (int column = left; column < right; column++)
        {
            s_pixels[row * s_width + column] = packed;
        }
    }
}

void screen_canvas_mix(int x, int y, screen_color_t color, int amount)
{
    if (amount == 0 || x < 0 || y < 0 || x >= s_width || y >= s_height)
    {
        return;
    }

    uint16_t* pixel = &s_pixels[y * s_width + x];
    const uint16_t new_color = pack_color(color);

    uint32_t red = mix_part(*pixel >> 11, new_color >> 11, amount);
    uint32_t green = mix_part((*pixel >> 5) & 0x3F, (new_color >> 5) & 0x3F, amount);
    uint32_t blue = mix_part(*pixel & 0x1F, new_color & 0x1F, amount);
    *pixel = (uint16_t)(red << 11 | green << 5 | blue);
}

uint16_t* screen_canvas_get_pixels(void)
{
    return s_pixels;
}
