#include <stdio.h>

#include "screen_canvas.h"
#include "screen_icon.h"
#include "screen_page_draw.h"
#include "screen_text.h"
#include "screen_text_block.h"

#define TIME_SIZE 16

static const screen_text_size_t NAME_SIZES[] = {
    {SCREEN_FONT_BOLD_30, 1},
    {SCREEN_FONT_BOLD_26, 1},
    {SCREEN_FONT_BOLD_22, 1},
    {SCREEN_FONT_BOLD_19, 2},
    {SCREEN_FONT_BOLD_17, 2},
};

static const screen_text_size_t UPRIGHT_NAME_SIZES[] = {
    {SCREEN_FONT_BOLD_26, 1},
    {SCREEN_FONT_BOLD_22, 1},
    {SCREEN_FONT_BOLD_19, 2},
    {SCREEN_FONT_BOLD_17, 3},
    {SCREEN_FONT_BOLD_15, 3},
};

static const screen_text_size_t NOTE_SIZES[] = {
    {SCREEN_FONT_THIN_16, 2},
    {SCREEN_FONT_THIN_15, 2},
};

static const screen_text_size_t MESSAGE_SIZES[] = {
    {SCREEN_FONT_BOLD_19, 2},
};

/**
 * @brief Write how long ago something was, like "2 min".
 */
static void write_time(int seconds, char text[TIME_SIZE])
{
    int minutes = seconds / 60;
    int hours = minutes / 60;

    if (minutes < 1)
    {
        snprintf(text, TIME_SIZE, "now");
    }
    else if (hours < 1)
    {
        snprintf(text, TIME_SIZE, "%d min", minutes);
    }
    else if (hours < 48)
    {
        snprintf(text, TIME_SIZE, "%d h", hours);
    }
    else
    {
        snprintf(text, TIME_SIZE, "%d days", hours / 24);
    }
}

static bool is_paired(const screen_state_t* state)
{
    return state->sync != SYNC_STATE_NOT_PAIRED && state->sync != SYNC_STATE_PAIRING &&
           state->sync != SYNC_STATE_REMOVED;
}

/**
 * @brief Draw the machine and a server that is not connected to it.
 */
static void draw_no_server(void)
{
    bool is_upright = screen_canvas_is_upright();
    screen_canvas_clear(is_upright, SCREEN_COLOR_PURPLE);

    screen_icon_draw(
        SCREEN_ICON_USB_STICK, is_upright ? 19 : 8, is_upright ? 2 : 10, SCREEN_COLOR_INK
    );
    screen_icon_draw(
        SCREEN_ICON_SERVER, is_upright ? 19 : 110, is_upright ? 72 : 10, SCREEN_COLOR_INK
    );
    screen_icon_draw_cross(
        is_upright ? 40 : 80, is_upright ? 59 : 32, SCREEN_COLOR_INK, SCREEN_COLOR_PURPLE
    );

    const screen_text_place_t place = {
        is_upright ? 40 : 80,
        is_upright ? 134 : 65,
        is_upright ? 78 : 154,
        SCREEN_ALIGN_CENTER,
        SCREEN_COLOR_INK,
    };
    screen_text_block_draw(
        &place, MESSAGE_SIZES, SCREEN_TEXT_SIZE_COUNT(MESSAGE_SIZES), "No server yet"
    );
}

static screen_color_t get_color(const screen_state_t* state)
{
    switch (state->sync)
    {
        case SYNC_STATE_NO_ANSWER:
            return SCREEN_COLOR_RED;
        case SYNC_STATE_OFFLINE:
            return SCREEN_COLOR_ORANGE;
        default:
            return SCREEN_COLOR_TEAL;
    }
}

/**
 * @brief Draw how long ago the last sync was, with an icon before it.
 *
 * @param[in] x The right side in a wide picture, or the middle in an upright one
 * @param[in] y The bottom of the letters
 */
static void draw_last_sync(const screen_state_t* state, int x, int y)
{
    const int icon_width = 28;
    char text[TIME_SIZE];
    write_time(state->seconds_since_sync, text);

    int text_width = screen_text_get_width(SCREEN_FONT_BOLD_22, text);
    int right = screen_canvas_is_upright() ? x + (icon_width + text_width) / 2 : x;

    screen_icon_draw(
        SCREEN_ICON_SMALL_SYNC, right - text_width - icon_width, y - 20, SCREEN_COLOR_INK
    );
    screen_text_draw(SCREEN_FONT_BOLD_22, right, y, SCREEN_ALIGN_RIGHT, SCREEN_COLOR_INK, text);
}

/**
 * @brief Draw the colored part at the top.
 */
static void draw_top(const screen_state_t* state)
{
    bool is_upright = screen_canvas_is_upright();
    bool has_problem = state->sync == SYNC_STATE_NO_ANSWER || state->sync == SYNC_STATE_OFFLINE;
    screen_color_t color = get_color(state);

    if (is_upright)
    {
        screen_canvas_fill(0, 0, 80, 80, color);
        screen_icon_draw(SCREEN_ICON_SERVER, 19, 5, SCREEN_COLOR_INK);
    }
    else
    {
        screen_canvas_fill(0, 0, 160, 36, color);
        screen_icon_draw(SCREEN_ICON_SMALL_SERVER, 6, 1, SCREEN_COLOR_INK);
    }

    if (has_problem && is_upright)
    {
        screen_icon_draw_cross(57, 38, SCREEN_COLOR_INK, color);
    }
    else if (has_problem)
    {
        screen_icon_draw_small_cross(38, 26, SCREEN_COLOR_INK, color);
    }

    int x = is_upright ? 40 : 154;
    int y = is_upright ? 72 : 26;
    screen_align_t align = is_upright ? SCREEN_ALIGN_CENTER : SCREEN_ALIGN_RIGHT;

    if (state->sync == SYNC_STATE_NO_ANSWER)
    {
        screen_text_draw(
            is_upright ? SCREEN_FONT_BOLD_19 : SCREEN_FONT_BOLD_22,
            x,
            y,
            align,
            SCREEN_COLOR_INK,
            "No answer"
        );
    }
    else if (state->seconds_since_sync >= 0)
    {
        draw_last_sync(state, x, y);
    }
    else
    {
        const char* text = has_problem ? "Offline" : "Connecting";
        screen_text_draw(SCREEN_FONT_BOLD_19, x, y - 1, align, SCREEN_COLOR_INK, text);
    }
}

void screen_page_draw_server(const screen_state_t* state)
{
    if (!is_paired(state))
    {
        draw_no_server();
        return;
    }

    draw_top(state);

    bool is_upright = screen_canvas_is_upright();
    bool has_note = state->sync == SYNC_STATE_NO_ANSWER;
    screen_text_place_t name = {
        80, has_note ? 48 : 56, 154, SCREEN_ALIGN_CENTER, SCREEN_COLOR_TEXT
    };
    screen_text_place_t note = {80, 68, 154, SCREEN_ALIGN_CENTER, SCREEN_COLOR_GREY};

    if (is_upright)
    {
        name = (screen_text_place_t){
            40, has_note ? 102 : 117, 78, SCREEN_ALIGN_CENTER, SCREEN_COLOR_TEXT
        };
        note = (screen_text_place_t){40, 139, 78, SCREEN_ALIGN_CENTER, SCREEN_COLOR_GREY};
        screen_text_block_draw(
            &name, UPRIGHT_NAME_SIZES, SCREEN_TEXT_SIZE_COUNT(UPRIGHT_NAME_SIZES), state->server
        );
    }
    else
    {
        // With a note below it, there is only room for one line.
        int skip = has_note ? 1 : 0;
        int count = has_note ? 2 : SCREEN_TEXT_SIZE_COUNT(NAME_SIZES);
        screen_text_block_draw(&name, &NAME_SIZES[skip], count, state->server);
    }

    if (has_note)
    {
        screen_text_block_draw(
            &note, NOTE_SIZES, SCREEN_TEXT_SIZE_COUNT(NOTE_SIZES), "Check the address"
        );
    }
}
