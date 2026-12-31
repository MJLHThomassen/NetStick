// How to open the page of the stick, and the name of the stick.
#include <stdio.h>

#include "screen_canvas.h"
#include "screen_icon.h"
#include "screen_page_draw.h"
#include "screen_qr.h"
#include "screen_text.h"
#include "screen_text_block.h"

#define ADDRESS_SIZE 32

static const screen_text_size_t NAME_SIZES[] = {
    {SCREEN_FONT_BOLD_35, 2},
    {SCREEN_FONT_BOLD_30, 2},
    {SCREEN_FONT_BOLD_26, 2},
    {SCREEN_FONT_BOLD_22, 3},
    {SCREEN_FONT_BOLD_19, 3},
};

void screen_page_draw_open(const screen_state_t* state)
{
    // The code has the IP address, because names with ".local" don't work on every phone.
    char address[ADDRESS_SIZE];
    snprintf(address, sizeof(address), "HTTP://%s", state->ip);
    screen_qr_draw(address, SCREEN_QR_SMALL);

    bool is_upright = screen_canvas_is_upright();
    int x = is_upright ? 40 : 118;
    int y = is_upright ? 80 : 0;
    screen_icon_draw(SCREEN_ICON_SMALL_PHONE, x - 15, y + 1, SCREEN_COLOR_TEXT);
    screen_text_draw_short(
        SCREEN_FONT_THIN_15,
        x,
        y + 45,
        SCREEN_ALIGN_CENTER,
        SCREEN_COLOR_GREY,
        is_upright ? 78 : 80,
        state->hostname
    );
    screen_text_draw(
        SCREEN_FONT_THIN_15, x, y + 57, SCREEN_ALIGN_CENTER, SCREEN_COLOR_GREY, ".local"
    );
    screen_text_draw(
        SCREEN_FONT_THIN_15, x, y + 72, SCREEN_ALIGN_CENTER, SCREEN_COLOR_TEXT, state->ip
    );
}

void screen_page_draw_name(const screen_state_t* state)
{
    bool is_upright = screen_canvas_is_upright();
    screen_canvas_clear(is_upright, SCREEN_COLOR_LIME);

    const char* name = state->stick_name[0] != '\0' ? state->stick_name : state->hostname;
    const screen_text_place_t place = {
        is_upright ? 40 : 80,
        is_upright ? 78 : 38,
        is_upright ? 78 : 154,
        SCREEN_ALIGN_CENTER,
        SCREEN_COLOR_INK,
    };
    screen_text_block_draw(&place, NAME_SIZES, SCREEN_TEXT_SIZE_COUNT(NAME_SIZES), name);
}
