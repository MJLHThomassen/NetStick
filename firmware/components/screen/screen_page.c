#include "screen_page.h"

#include "screen_canvas.h"
#include "screen_page_draw.h"

typedef void (*draw_function_t)(const screen_state_t* state);

static const draw_function_t DRAW_FUNCTIONS[SCREEN_PAGE_COUNT] = {
    [SCREEN_PAGE_PROBLEM] = screen_page_draw_problem,
    [SCREEN_PAGE_LINKS] = screen_page_draw_links,
    [SCREEN_PAGE_WIFI] = screen_page_draw_wifi,
    [SCREEN_PAGE_SETUP] = screen_page_draw_setup,
    [SCREEN_PAGE_SERVER] = screen_page_draw_server,
    [SCREEN_PAGE_SPACE] = screen_page_draw_space,
    [SCREEN_PAGE_FILE] = screen_page_draw_file,
    [SCREEN_PAGE_OPEN] = screen_page_draw_open,
    [SCREEN_PAGE_NAME] = screen_page_draw_name,
    [SCREEN_PAGE_FIRMWARE] = screen_page_draw_firmware,
};

bool screen_page_is_useful(screen_page_t page, const screen_state_t* state)
{
    switch (page)
    {
        case SCREEN_PAGE_PROBLEM:
            return screen_state_has_problem(state);

        case SCREEN_PAGE_WIFI:
            return state->has_wifi;

        case SCREEN_PAGE_SETUP:
            return state->network == NETWORK_STATE_SETUP;

        case SCREEN_PAGE_SERVER:
            return state->network == NETWORK_STATE_ONLINE && state->sync != SYNC_STATE_ALONE;

        case SCREEN_PAGE_SPACE:
            return state->total_bytes > 0;

        case SCREEN_PAGE_FILE:
            return state->files.count > 0;

        case SCREEN_PAGE_OPEN:
            return state->ip[0] != '\0';

        case SCREEN_PAGE_FIRMWARE:
            return state->is_firmware_available;

        default:
            return true;
    }
}

void screen_page_draw(screen_page_t page, const screen_state_t* state, bool is_upright)
{
    screen_canvas_clear(is_upright, SCREEN_COLOR_BACKGROUND);
    DRAW_FUNCTIONS[page](state);

    // Some pages fill the whole picture with a color.
    screen_canvas_fill(
        0,
        screen_canvas_get_height() - SCREEN_PAGE_BAR_ROOM,
        screen_canvas_get_width(),
        SCREEN_PAGE_BAR_ROOM,
        SCREEN_COLOR_BACKGROUND
    );
}
