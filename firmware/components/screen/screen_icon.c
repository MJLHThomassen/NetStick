#include "screen_icon.h"

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#include "screen_canvas.h"
#include "screen_mask.h"

#define TABLE_COUNT 1
#define WIFI_ARCS   3

#define CARD_WIDTH       44
#define CONTACT_COUNT    3
#define CONTACT_WIDTH    4
#define CONTACT_HEIGHT   8
#define CONTACT_DISTANCE 8

#define FULL_CIRCLE (2.0F * (float)M_PI)

extern const uint8_t s_file[] asm("_binary_icons_bin_start");

static void draw_rows(screen_icon_t icon, int x, int y, int first_row, screen_color_t color)
{
    screen_mask_t mask = screen_mask_read(s_file, TABLE_COUNT, icon);
    screen_mask_draw(s_file, &mask, x, y, first_row, color);
}

/**
 * @brief Draw a dot and three arcs. Their icons come after each other in screen_icon_t.
 */
static void draw_arcs(
    screen_icon_t dot, int x, int y, int arcs, screen_color_t color, screen_color_t off_color
)
{
    screen_icon_draw(dot, x, y, color);

    for (int i = 1; i <= WIFI_ARCS; i++)
    {
        screen_icon_draw(dot + i, x, y, i <= arcs ? color : off_color);
    }
}

/**
 * @brief Get where a pixel is on the ring.
 *
 * @return From 0.0 at the top, and then to the right, to 1.0 at the top again
 */
static float get_ring_position(int x, int y)
{
    float angle = atan2f((float)x + 0.5F, -(float)y - 0.5F);
    return angle < 0.0F ? angle / FULL_CIRCLE + 1.0F : angle / FULL_CIRCLE;
}

void screen_icon_draw(screen_icon_t icon, int x, int y, screen_color_t color)
{
    draw_rows(icon, x, y, 0, color);
}

void screen_icon_draw_cross(int x, int y, screen_color_t color, screen_color_t background)
{
    screen_icon_draw(SCREEN_ICON_CROSS_EDGE, x, y, background);
    screen_icon_draw(SCREEN_ICON_CROSS, x, y, color);
}

void screen_icon_draw_small_cross(int x, int y, screen_color_t color, screen_color_t background)
{
    screen_icon_draw(SCREEN_ICON_SMALL_CROSS_EDGE, x, y, background);
    screen_icon_draw(SCREEN_ICON_SMALL_CROSS, x, y, color);
}

void screen_icon_draw_wifi(int x, int y, int arcs, screen_color_t color, screen_color_t off_color)
{
    draw_arcs(SCREEN_ICON_WIFI_DOT, x, y, arcs, color, off_color);
}

void screen_icon_draw_small_wifi(
    int x, int y, int arcs, screen_color_t color, screen_color_t off_color
)
{
    draw_arcs(SCREEN_ICON_SMALL_WIFI_DOT, x, y, arcs, color, off_color);
}

void screen_icon_draw_large_wifi(
    int x, int y, int arcs, screen_color_t color, screen_color_t off_color
)
{
    draw_arcs(SCREEN_ICON_LARGE_WIFI_DOT, x, y, arcs, color, off_color);
}

void screen_icon_draw_storage(int x, int y, float used_part)
{
    screen_icon_draw(SCREEN_ICON_SD_CARD, x, y, SCREEN_COLOR_INK);
    screen_icon_draw(SCREEN_ICON_SD_CARD_INSIDE, x, y, SCREEN_COLOR_YELLOW);

    screen_mask_t inside = screen_mask_read(s_file, TABLE_COUNT, SCREEN_ICON_SD_CARD_INSIDE);
    int empty_rows = (int)lroundf((1.0F - used_part) * inside.height);
    draw_rows(SCREEN_ICON_SD_CARD_INSIDE, x, y, empty_rows, SCREEN_COLOR_DARK_YELLOW);

    for (int i = 0; i < CONTACT_COUNT; i++)
    {
        int contact_x = x + 8 + i * CONTACT_DISTANCE;
        screen_canvas_fill(contact_x, y + 8, CONTACT_WIDTH, CONTACT_HEIGHT, SCREEN_COLOR_INK);
    }
}

void screen_icon_draw_ring(int x, int y, float part, screen_color_t color, screen_color_t off_color)
{
    screen_mask_t ring = screen_mask_read(s_file, TABLE_COUNT, SCREEN_ICON_RING);
    screen_mask_reader_t reader;
    screen_mask_reader_start(&reader, s_file, &ring);

    for (int row = 0; row < ring.height; row++)
    {
        screen_mask_reader_next_row(&reader);

        for (int column = 0; column < ring.width; column++)
        {
            int ring_x = ring.left + column;
            int ring_y = ring.top + row;
            bool is_on = get_ring_position(ring_x, ring_y) < part;
            screen_canvas_mix(
                x + ring_x, y + ring_y, is_on ? color : off_color, reader.row[column]
            );
        }
    }
}
