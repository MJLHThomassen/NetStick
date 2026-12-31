#include <stdio.h>

#include "screen_canvas.h"
#include "screen_icon.h"
#include "screen_page_draw.h"
#include "screen_text.h"

#define SIZE_TEXT_SIZE 24
#define UNIT           1024   // Windows and the dashboards count like this too
#define MAX_NUMBER     999.5F // there is no room for 4 numbers, so 1000 MB becomes 1.0 GB

/**
 * @brief Write a size, like "24 GB" or "2.4 MB".
 */
static void write_size(uint64_t bytes, char text[SIZE_TEXT_SIZE])
{
    static const char* const UNITS[] = {"KB", "MB", "GB", "TB"};
    float size = (float)bytes / UNIT;
    int unit = 0;

    while (size >= MAX_NUMBER && unit < 3)
    {
        size /= UNIT;
        unit++;
    }

    int decimals = size < 9.95F && unit > 0 ? 1 : 0;
    snprintf(text, SIZE_TEXT_SIZE, "%.*f %s", decimals, size, UNITS[unit]);
}

void screen_page_draw_space(const screen_state_t* state)
{
    bool is_upright = screen_canvas_is_upright();
    char free_text[SIZE_TEXT_SIZE];
    char total_text[SIZE_TEXT_SIZE];
    char line[SIZE_TEXT_SIZE + 16];
    char count[16];
    write_size(state->free_bytes, free_text);
    write_size(state->total_bytes, total_text);
    snprintf(line, sizeof(line), "free of %s", total_text);
    snprintf(count, sizeof(count), "%d", state->files.count);

    float used_part = 1.0F - (float)state->free_bytes / (float)state->total_bytes;

    if (is_upright)
    {
        screen_canvas_fill(0, 0, 80, 80, SCREEN_COLOR_YELLOW);
        screen_icon_draw_storage(18, 9, used_part);
        screen_text_draw(
            SCREEN_FONT_BOLD_30, 40, 107, SCREEN_ALIGN_CENTER, SCREEN_COLOR_TEXT, free_text
        );
        screen_text_draw(
            SCREEN_FONT_THIN_15, 40, 124, SCREEN_ALIGN_CENTER, SCREEN_COLOR_TEXT, line
        );
        screen_icon_draw(SCREEN_ICON_SMALL_FILE, 12, 132, SCREEN_COLOR_GREY);
        screen_text_draw(SCREEN_FONT_BOLD_22, 36, 149, SCREEN_ALIGN_LEFT, SCREEN_COLOR_TEXT, count);
        return;
    }

    screen_canvas_fill(0, 0, 70, 76, SCREEN_COLOR_YELLOW);
    screen_icon_draw_storage(13, 6, used_part);
    screen_text_draw(SCREEN_FONT_BOLD_30, 77, 29, SCREEN_ALIGN_LEFT, SCREEN_COLOR_TEXT, free_text);
    screen_text_draw(SCREEN_FONT_THIN_16, 78, 47, SCREEN_ALIGN_LEFT, SCREEN_COLOR_TEXT, line);
    screen_icon_draw(SCREEN_ICON_SMALL_FILE, 77, 52, SCREEN_COLOR_GREY);
    screen_text_draw(SCREEN_FONT_BOLD_19, 100, 69, SCREEN_ALIGN_LEFT, SCREEN_COLOR_TEXT, count);
}
