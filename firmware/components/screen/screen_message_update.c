#include "screen_message_update.h"

#include <stdio.h>

#include "screen_canvas.h"
#include "screen_icon.h"
#include "screen_text.h"

#define NUMBER_SIZE 16
#define BAR_HEIGHT  10
#define MAX_PIECES  30 // more files than this get a bar without pieces
#define PIECE_GAP   2

/**
 * @brief Draw a bar at the bottom, with a piece for every file.
 */
static void draw_bar(int done_count, int total_count)
{
    const int width = screen_canvas_get_width();
    const int y = screen_canvas_get_height() - BAR_HEIGHT;

    if (total_count > MAX_PIECES)
    {
        int done_width = (int)((int64_t)width * done_count / total_count);
        screen_canvas_fill(0, y, width, BAR_HEIGHT, SCREEN_COLOR_DARK_ORANGE);
        screen_canvas_fill(0, y, done_width, BAR_HEIGHT, SCREEN_COLOR_INK);
        return;
    }

    for (int i = 0; i < total_count; i++)
    {
        int left = (width + PIECE_GAP) * i / total_count;
        int right = (width + PIECE_GAP) * (i + 1) / total_count - PIECE_GAP;
        screen_color_t color = i < done_count ? SCREEN_COLOR_INK : SCREEN_COLOR_DARK_ORANGE;
        screen_canvas_fill(left, y, right - left, BAR_HEIGHT, color);
    }
}

/**
 * @brief Draw "5/12", with a large first number if there is room.
 */
static void draw_numbers(int done_count, int total_count, bool is_upright)
{
    char done[NUMBER_SIZE];
    char total[NUMBER_SIZE];
    snprintf(done, sizeof(done), "%d", done_count);
    snprintf(total, sizeof(total), "/%d", total_count);

    if (is_upright)
    {
        screen_font_t font = done_count < 1000 ? SCREEN_FONT_BOLD_44 : SCREEN_FONT_BOLD_30;
        screen_text_draw(font, 40, 98, SCREEN_ALIGN_CENTER, SCREEN_COLOR_INK, done);
        screen_text_draw(
            SCREEN_FONT_BOLD_22, 40, 120, SCREEN_ALIGN_CENTER, SCREEN_COLOR_INK, total
        );
        return;
    }

    // "123/456" doesn't fit with the largest letters.
    bool is_large = total_count < 100;
    screen_font_t done_font = is_large ? SCREEN_FONT_BOLD_44 : SCREEN_FONT_BOLD_30;
    screen_font_t total_font = is_large ? SCREEN_FONT_BOLD_26 : SCREEN_FONT_BOLD_19;
    const int x = 66;
    const int y = 40;
    int done_width = screen_text_get_width(done_font, done);

    screen_text_draw(done_font, x, y, SCREEN_ALIGN_LEFT, SCREEN_COLOR_INK, done);
    screen_text_draw(total_font, x + done_width + 2, y, SCREEN_ALIGN_LEFT, SCREEN_COLOR_INK, total);
}

/**
 * @brief Draw the version of the new firmware.
 */
static void draw_firmware(const char* version, bool is_upright)
{
    screen_canvas_clear(is_upright, SCREEN_COLOR_ORANGE);

    if (is_upright)
    {
        screen_icon_draw(SCREEN_ICON_DOWNLOAD, 14, 6, SCREEN_COLOR_INK);
        screen_text_draw(
            SCREEN_FONT_BOLD_26, 40, 104, SCREEN_ALIGN_CENTER, SCREEN_COLOR_INK, version
        );
        screen_text_draw(
            SCREEN_FONT_THIN_15, 40, 141, SCREEN_ALIGN_CENTER, SCREEN_COLOR_INK, "Don't unplug"
        );
        return;
    }

    screen_icon_draw(SCREEN_ICON_DOWNLOAD, 5, 14, SCREEN_COLOR_INK);
    screen_text_draw(SCREEN_FONT_BOLD_30, 66, 40, SCREEN_ALIGN_LEFT, SCREEN_COLOR_INK, version);
    screen_text_draw(
        SCREEN_FONT_BOLD_17, 66, 64, SCREEN_ALIGN_LEFT, SCREEN_COLOR_INK, "Don't unplug"
    );
}

void screen_message_update_draw_busy(const screen_state_t* state, bool is_upright)
{
    // There is no number when files are only moved or removed.
    bool has_numbers = state->download_count > 0;

    if (state->is_firmware_busy)
    {
        draw_firmware(state->firmware_version, is_upright);
        return;
    }

    screen_canvas_clear(is_upright, SCREEN_COLOR_ORANGE);

    if (is_upright)
    {
        screen_icon_draw(SCREEN_ICON_DOWNLOAD, 14, has_numbers ? 6 : 40, SCREEN_COLOR_INK);
        screen_text_draw(
            SCREEN_FONT_THIN_15, 40, 141, SCREEN_ALIGN_CENTER, SCREEN_COLOR_INK, "Don't unplug"
        );
    }
    else if (has_numbers)
    {
        screen_icon_draw(SCREEN_ICON_DOWNLOAD, 5, 6, SCREEN_COLOR_INK);
        screen_text_draw(
            SCREEN_FONT_BOLD_17, 66, 62, SCREEN_ALIGN_LEFT, SCREEN_COLOR_INK, "Don't unplug"
        );
    }
    else
    {
        screen_icon_draw(SCREEN_ICON_DOWNLOAD, 54, 0, SCREEN_COLOR_INK);
        screen_text_draw(
            SCREEN_FONT_BOLD_19, 80, 72, SCREEN_ALIGN_CENTER, SCREEN_COLOR_INK, "Don't unplug"
        );
    }

    if (has_numbers)
    {
        draw_numbers(state->downloaded_count, state->download_count, is_upright);
        draw_bar(state->downloaded_count, state->download_count);
    }
}

/**
 * @brief Get the largest letters that fit next to the file icon.
 */
static screen_font_t get_number_font(int number)
{
    if (number < 100)
    {
        return SCREEN_FONT_BOLD_44;
    }

    return number < 1000 ? SCREEN_FONT_BOLD_30 : SCREEN_FONT_BOLD_19;
}

void screen_message_update_draw_done(const screen_state_t* state, bool is_upright)
{
    screen_canvas_clear(is_upright, SCREEN_COLOR_GREEN);

    if (state->downloaded_count == 0)
    {
        screen_icon_draw(
            SCREEN_ICON_CHECK, is_upright ? 13 : 53, is_upright ? 54 : 14, SCREEN_COLOR_INK
        );
        return;
    }

    char number[NUMBER_SIZE];
    snprintf(number, sizeof(number), "%d", state->downloaded_count);
    screen_font_t font = get_number_font(state->downloaded_count);

    screen_icon_draw(
        SCREEN_ICON_CHECK, is_upright ? 13 : 4, is_upright ? 18 : 14, SCREEN_COLOR_INK
    );
    screen_text_draw(
        font,
        is_upright ? 42 : 112,
        is_upright ? 126 : 55,
        SCREEN_ALIGN_RIGHT,
        SCREEN_COLOR_INK,
        number
    );
    screen_icon_draw(
        SCREEN_ICON_FILE, is_upright ? 41 : 115, is_upright ? 92 : 21, SCREEN_COLOR_INK
    );
}
